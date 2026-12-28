#include "rfid_fsm.h"

#include <stddef.h>
#include <string.h>

#include "delay.h"
#include "event.h"
#include "rc522.h"

/* Semua waktu dalam milidetik (basis delay_millis / SysTick 1 ms). */
#define RESET_LOW_MS 10U
#define RESET_HIGH_MS 100U
#define SOFT_RESET_TIMEOUT_MS 50U
#define SOFT_RESET_SETTLE_MS 50U
#define ANTENNA_SETTLE_MS 5U
#define TRANSCEIVE_TIMEOUT_MS 35U /* timer internal MFRC522 ~25 ms + margin */
#define CRC_TIMEOUT_MS 10U
#define IDLE_POLL_MS 100U
#define RETRY_DELAY_MS 5U
#define CARD_COOLDOWN_MS 500U
#define OFFLINE_BACKOFF_MS 2000U

#define RC522_INIT_RETRIES 10U
#define RC522_HEALTH_RETRIES 3U
#define CARD_READ_ATTEMPTS 3U
#define HEALTH_EVERY_FAILS 10U /* tiap 10x no-card (~1 dtk) cek VersionReg */
#define HEALTH_MAX_FAILS 100U  /* ~10 dtk tanpa kartu memicu re-init */

#define REG_DIAG_COM_IRQ 0x04U
#define REG_DIAG_ERROR 0x06U
#define REG_DIAG_FIFO_LEVEL 0x0AU

typedef enum {
  ST_IDLE = 0,            /* jatuh tempo -> mulai WUPA */
  ST_DETECT_WAIT,         /* menunggu hasil WUPA (poll tiap 1 ms) */
  ST_ANTI_START,          /* mulai anticollision level s.level */
  ST_ANTI_WAIT,           /* menunggu respons anticollision */
  ST_SELCRC_WAIT,         /* menunggu CRC-A frame Select */
  ST_SELECT_START,        /* kirim Select + CRC-A */
  ST_SELECT_WAIT,         /* menunggu SAK */
  ST_SAKCRC_WAIT,         /* menunggu CRC-A SAK */
  ST_HALT_CRC_WAIT,       /* menunggu CRC-A perintah HLTA */
  ST_HALT_TX_WAIT,        /* menunggu transceive HLTA (hasil diabaikan) */
  ST_RETRY_WAIT,          /* jeda 5 ms sebelum WUPA ulang */
  ST_COOLDOWN,            /* jeda 500 ms setelah kartu / gagal */
  ST_INIT_RESET_LOW,      /* RST=0, tunggu 10 ms */
  ST_INIT_RESET_HIGH,     /* RST=1, tunggu 100 ms */
  ST_INIT_SOFT_RESET_WAIT,/* poll PowerDown clear, timeout 50 ms */
  ST_INIT_POST_RESET_WAIT,/* tunggu 50 ms lalu tulis konfigurasi + antena */
  ST_INIT_CHECK,          /* tunggu 5 ms antena, cek VersionReg + TxControl */
  ST_OFFLINE,             /* semua attempt gagal, backoff lalu coba lagi */
} fsm_state_t;

typedef enum {
  AFTER_SUCCESS = 0, /* kartu terbaca -> cooldown */
  AFTER_RETRY,       /* baca gagal, attempt tersisa -> WUPA ulang */
  AFTER_GIVEUP,      /* attempt habis -> EV_RC522_CARD_FAIL + cooldown */
} halt_after_t;

typedef struct {
  fsm_state_t state;
  uint32_t next_ms;    /* kapan fsm_step boleh dijalankan */
  uint32_t deadline;   /* batas waktu operasi yang sedang menunggu */
  uint8_t reinit_req;  /* 0 tidak ada, 1 = auto (3 attempt), 2 = penuh (HR10) */
  uint8_t init_attempts_left;
  uint8_t in_retry;
  uint8_t attempts_left;
  uint8_t after_halt;
  uint8_t bad_version_streak;
  uint8_t level;
  uint8_t uid[10];
  uint8_t uid_len;
  uint8_t frame[7];
  uint8_t crc[2];
  uint8_t rx[8];
  uint8_t rx_sak[4];
  rc522_card_t card;
  rfid_status_t status;
} rfid_ctx_t;

static rfid_ctx_t s;

static int time_due(uint32_t now, uint32_t at)
{
  return ((int32_t)(now - at) >= 0) ? 1 : 0;
}

/* Snapshot 3 register diagnostik (3 transaksi SPI singkat). */
static void snapshot_diag(void)
{
  s.status.diag_com_irq = rc522_read_register(REG_DIAG_COM_IRQ);
  s.status.diag_error = rc522_read_register(REG_DIAG_ERROR);
  s.status.diag_fifo = rc522_read_register(REG_DIAG_FIFO_LEVEL);
  s.status.diag_valid = 1U;
}

static void init_begin(uint8_t attempts, uint32_t now)
{
  s.init_attempts_left = attempts;
  s.in_retry = 0U;
  s.status.online = 0U;
  rc522_reset_assert();
  s.state = ST_INIT_RESET_LOW;
  s.deadline = now + RESET_LOW_MS;
  s.next_ms = s.deadline;
}

static void init_attempt_failed(uint32_t now)
{
  if (s.init_attempts_left > 1U) {
    s.init_attempts_left--;
    rc522_reset_assert();
    s.state = ST_INIT_RESET_LOW;
    s.deadline = now + RESET_LOW_MS;
    s.next_ms = s.deadline;
    return;
  }

  s.init_attempts_left = 0U;
  s.status.online = 0U;
  s.status.version = rc522_version();
  snapshot_diag();
  rc522_pin_snapshot(&s.status.pins);
  event_post(EV_RC522_OFFLINE);
  s.state = ST_OFFLINE;
  s.deadline = now + OFFLINE_BACKOFF_MS;
  s.next_ms = s.deadline;
}

static void detect_start(uint32_t now)
{
  static const uint8_t wupa = 0x52U; /* WUPA, 7 bit valid */
  rc522_transceive_start(&wupa, 1U, 7U);
  s.deadline = now + TRANSCEIVE_TIMEOUT_MS;
  s.next_ms = now + 1U;
  s.state = ST_DETECT_WAIT;
}

static void halt_begin(halt_after_t after, uint32_t now)
{
  static const uint8_t hlta[2] = {0x50U, 0x00U};
  s.after_halt = (uint8_t)after;
  rc522_crc_start(hlta, (uint8_t)sizeof(hlta));
  s.deadline = now + CRC_TIMEOUT_MS;
  s.next_ms = now + 1U;
  s.state = ST_HALT_CRC_WAIT;
}

static void uid_attempt_failed(uint32_t now)
{
  if (s.attempts_left > 1U) {
    s.attempts_left--;
    halt_begin(AFTER_RETRY, now);
  } else {
    s.attempts_left = 0U;
    halt_begin(AFTER_GIVEUP, now);
  }
}

static void halt_finish(uint32_t now)
{
  rc522_clear_crypto();

  if (s.after_halt == AFTER_RETRY) {
    s.state = ST_RETRY_WAIT;
    s.next_ms = now + RETRY_DELAY_MS;
    return;
  }
  if (s.after_halt == AFTER_GIVEUP) {
    snapshot_diag();
    event_post(EV_RC522_CARD_FAIL);
  }
  s.state = ST_COOLDOWN;
  s.next_ms = now + CARD_COOLDOWN_MS;
}

/* Poll transceive yang sedang berjalan; jadwalkan cek ulang 1 ms bila masih
 * menunggu, atau abort bila deadline lewat (modul tidak merespons).
 * Return 0 = masih menunggu, 1 = selesai OK, -1 = error/timeout. */
static int wait_transceive(uint32_t now, rc522_rx_t *rx)
{
  int r = rc522_transceive_poll(rx);
  if (r != 0) {
    return r;
  }
  if (time_due(now, s.deadline)) {
    rc522_transceive_abort();
    return -1;
  }
  s.next_ms = now + 1U;
  return 0;
}

/* Sama seperti wait_transceive, untuk coprocessor CRC. */
static int wait_crc(uint32_t now)
{
  if (rc522_crc_poll(s.crc)) {
    return 1;
  }
  if (time_due(now, s.deadline)) {
    rc522_crc_abort();
    return -1;
  }
  s.next_ms = now + 1U;
  return 0;
}

static void fsm_step(uint32_t now)
{
  switch (s.state) {
    case ST_IDLE:
      detect_start(now);
      break;

    case ST_DETECT_WAIT: {
      rc522_rx_t rx = {s.rx, (uint8_t)sizeof(s.rx), 0U, 0U};
      int r = wait_transceive(now, &rx);
      if (r == 0) {
        break;
      }
      if (r == 1 && rx.len == 2U && rx.valid_bits == 0U) {
        /* Kartu merespons ATQA: mulai (atau lanjutkan retry) baca UID. */
        s.status.fails = 0U;
        s.bad_version_streak = 0U;
        if (s.in_retry == 0U) {
          s.attempts_left = CARD_READ_ATTEMPTS;
        }
        s.in_retry = 0U;
        /* Attempt baru selalu mulai dari cascade level 0 dengan UID kosong. */
        s.uid_len = 0U;
        s.level = 0U;
        s.state = ST_ANTI_START;
        s.next_ms = now;
        break;
      }

      if (s.in_retry != 0U) {
        /* Retry setelah HLTA tidak menemukan kartu: selesaikan dengan gagal. */
        s.in_retry = 0U;
        halt_begin(AFTER_GIVEUP, now);
        break;
      }

      /* Tidak ada kartu (atau respons tidak valid). */
      s.status.fails++;
      if ((s.status.fails % HEALTH_EVERY_FAILS) == 0U) {
        uint8_t version = rc522_version();
        s.status.version = version;
        snapshot_diag();
        if (rc522_is_known_version(version)) {
          s.bad_version_streak = 0U;
        } else {
          s.bad_version_streak++;
        }
        if (s.bad_version_streak >= 3U || s.status.fails >= HEALTH_MAX_FAILS) {
          event_post(EV_RC522_HEALTH_REINIT);
          s.status.fails = 0U;
          s.bad_version_streak = 0U;
          init_begin(RC522_HEALTH_RETRIES, now);
          break;
        }
      }
      s.state = ST_IDLE;
      s.next_ms = now + IDLE_POLL_MS;
      break;
    }

    case ST_ANTI_START: {
      /* Anticollision: SEL + NVB(0x20), respons 4 byte UID/CT + BCC. */
      uint8_t sel = (uint8_t)(0x93U + (uint16_t)s.level * 2U);
      uint8_t tx[2] = {sel, 0x20U};
      rc522_transceive_start(tx, (uint8_t)sizeof(tx), 0U);
      s.deadline = now + TRANSCEIVE_TIMEOUT_MS;
      s.next_ms = now + 1U;
      s.state = ST_ANTI_WAIT;
      break;
    }

    case ST_ANTI_WAIT: {
      rc522_rx_t rx = {s.rx, (uint8_t)sizeof(s.rx), 0U, 0U};
      int r = wait_transceive(now, &rx);
      if (r == 0) {
        break;
      }
      if (r < 0 || rx.len != 5U || rx.valid_bits != 0U ||
          (uint8_t)(s.rx[0] ^ s.rx[1] ^ s.rx[2] ^ s.rx[3]) != s.rx[4]) {
        uid_attempt_failed(now);
        break;
      }

      /* Byte 0x88 = cascade tag: UID berlanjut di level berikutnya. */
      int cascade = (s.rx[0] == 0x88U) ? 1 : 0;
      uint8_t copy_count = cascade ? 3U : 4U;
      uint8_t copy_offset = cascade ? 1U : 0U;
      if ((uint16_t)s.uid_len + (uint16_t)copy_count > (uint16_t)sizeof(s.uid)) {
        uid_attempt_failed(now);
        break;
      }
      for (uint8_t i = 0U; i < copy_count; i++) {
        s.uid[s.uid_len + i] = s.rx[copy_offset + i];
      }
      s.uid_len = (uint8_t)(s.uid_len + copy_count);

      /* Select frame: SEL + NVB(0x70) + 5 byte CT/UID+BCC, lalu CRC-A. */
      s.frame[0] = (uint8_t)(0x93U + (uint16_t)s.level * 2U);
      s.frame[1] = 0x70U;
      for (uint8_t i = 0U; i < 5U; i++) {
        s.frame[2U + i] = s.rx[i];
      }
      rc522_crc_start(s.frame, (uint8_t)sizeof(s.frame));
      s.deadline = now + CRC_TIMEOUT_MS;
      s.next_ms = now + 1U;
      s.state = ST_SELCRC_WAIT;
      break;
    }

    case ST_SELCRC_WAIT: {
      int r = wait_crc(now);
      if (r == 0) {
        break;
      }
      if (r < 0) {
        uid_attempt_failed(now);
        break;
      }
      s.state = ST_SELECT_START;
      s.next_ms = now;
      break;
    }

    case ST_SELECT_START: {
      uint8_t tx[9];
      memcpy(tx, s.frame, (size_t)sizeof(s.frame));
      tx[7] = s.crc[0];
      tx[8] = s.crc[1];
      rc522_transceive_start(tx, (uint8_t)sizeof(tx), 0U);
      s.deadline = now + TRANSCEIVE_TIMEOUT_MS;
      s.next_ms = now + 1U;
      s.state = ST_SELECT_WAIT;
      break;
    }

    case ST_SELECT_WAIT: {
      rc522_rx_t rx = {s.rx_sak, (uint8_t)sizeof(s.rx_sak), 0U, 0U};
      int r = wait_transceive(now, &rx);
      if (r == 0) {
        break;
      }
      if (r < 0 || rx.len != 3U || rx.valid_bits != 0U) {
        uid_attempt_failed(now);
        break;
      }
      /* Verifikasi CRC-A dari SAK (1 byte). */
      rc522_crc_start(s.rx_sak, 1U);
      s.deadline = now + CRC_TIMEOUT_MS;
      s.next_ms = now + 1U;
      s.state = ST_SAKCRC_WAIT;
      break;
    }

    case ST_SAKCRC_WAIT: {
      int r = wait_crc(now);
      if (r == 0) {
        break;
      }
      if (r < 0 || s.crc[0] != s.rx_sak[1] || s.crc[1] != s.rx_sak[2]) {
        uid_attempt_failed(now);
        break;
      }
      if ((s.rx_sak[0] & 0x04U) != 0U) {
        /* Bit cascade SAK: UID belum lengkap, lanjut level berikutnya. */
        s.level++;
        if (s.level >= 3U) {
          uid_attempt_failed(now);
          break;
        }
        s.state = ST_ANTI_START;
        s.next_ms = now;
        break;
      }

      /* Sukses: salin UID lengkap + SAK, lalu HALT kartu. */
      memset(s.card.uid, 0, sizeof(s.card.uid));
      memcpy(s.card.uid, s.uid, (size_t)s.uid_len);
      s.card.uid_len = s.uid_len;
      s.card.sak = s.rx_sak[0];
      event_post(EV_RC522_CARD);
      halt_begin(AFTER_SUCCESS, now);
      break;
    }

    case ST_HALT_CRC_WAIT: {
      int r = wait_crc(now);
      if (r == 0) {
        break;
      }
      if (r < 0) {
        halt_finish(now);
        break;
      }
      uint8_t tx[4] = {0x50U, 0x00U, s.crc[0], s.crc[1]};
      rc522_transceive_start(tx, (uint8_t)sizeof(tx), 0U);
      s.deadline = now + TRANSCEIVE_TIMEOUT_MS;
      s.next_ms = now + 1U;
      s.state = ST_HALT_TX_WAIT;
      break;
    }

    case ST_HALT_TX_WAIT: {
      rc522_rx_t rx = {s.rx, (uint8_t)sizeof(s.rx), 0U, 0U};
      int r = wait_transceive(now, &rx);
      if (r == 0) {
        break;
      }
      /* Kartu yang di-HLTA tidak merespons; hasil apa pun diabaikan. */
      halt_finish(now);
      break;
    }

    case ST_RETRY_WAIT:
      s.in_retry = 1U;
      detect_start(now);
      break;

    case ST_COOLDOWN:
      s.state = ST_IDLE;
      s.next_ms = now;
      break;

    case ST_INIT_RESET_LOW:
      rc522_reset_release();
      s.deadline = now + RESET_HIGH_MS;
      s.next_ms = s.deadline;
      s.state = ST_INIT_RESET_HIGH;
      break;

    case ST_INIT_RESET_HIGH:
      rc522_soft_reset_start();
      s.deadline = now + SOFT_RESET_TIMEOUT_MS;
      s.next_ms = now + 1U;
      s.state = ST_INIT_SOFT_RESET_WAIT;
      break;

    case ST_INIT_SOFT_RESET_WAIT:
      if (rc522_soft_reset_done()) {
        s.deadline = now + SOFT_RESET_SETTLE_MS;
        s.next_ms = s.deadline;
        s.state = ST_INIT_POST_RESET_WAIT;
      } else if (time_due(now, s.deadline)) {
        init_attempt_failed(now);
      } else {
        s.next_ms = now + 1U;
      }
      break;

    case ST_INIT_POST_RESET_WAIT:
      /* Tulis register konfigurasi + antena ON, lalu beri waktu antena stabil. */
      rc522_config_apply();
      s.next_ms = now + ANTENNA_SETTLE_MS;
      s.state = ST_INIT_CHECK;
      break;

    case ST_INIT_CHECK: {
      uint8_t version = rc522_version();
      s.status.version = version;
      if (rc522_is_known_version(version) && rc522_antenna_on()) {
        s.status.online = 1U;
        s.status.fails = 0U;
        s.status.diag_valid = 0U;
        s.bad_version_streak = 0U;
        event_post(EV_RC522_ONLINE);
        s.state = ST_IDLE;
        s.next_ms = now;
      } else {
        init_attempt_failed(now);
      }
      break;
    }

    case ST_OFFLINE:
      init_begin(RC522_HEALTH_RETRIES, now);
      break;

    default:
      init_begin(RC522_HEALTH_RETRIES, now);
      break;
  }
}

void rfid_fsm_init(void)
{
  memset(&s, 0, sizeof(s));
  rc522_hw_init();
  init_begin(RC522_INIT_RETRIES, delay_millis());
}

void rfid_fsm_poll(void)
{
  uint32_t now = delay_millis();

  /* Permintaan re-init (HR10 / self-heal) diterapkan di sini, bukan di
   * handler Modbus: reset modul memakan waktu dan tidak boleh memblokir. */
  if (s.reinit_req != 0U) {
    uint8_t req = s.reinit_req;
    s.reinit_req = 0U;
    s.in_retry = 0U;
    s.attempts_left = 0U;
    init_begin((req == 2U) ? RC522_INIT_RETRIES : RC522_HEALTH_RETRIES, now);
    return;
  }

  if (!time_due(now, s.next_ms)) {
    return;
  }
  fsm_step(now);
}

void rfid_fsm_request_reinit(int full_retries)
{
  s.reinit_req = (full_retries != 0) ? 2U : 1U;
}

int rfid_fsm_get_card(rc522_card_t *out)
{
  if (out == NULL || s.card.uid_len == 0U) {
    return 0;
  }
  *out = s.card;
  return 1;
}

uint8_t rfid_fsm_version(void)
{
  return s.status.version;
}

int rfid_fsm_is_idle(void)
{
  if (s.status.online == 0U || s.reinit_req != 0U) {
    return 0;
  }
  if (s.state == ST_IDLE) {
    return 1;
  }
  return (s.state == ST_DETECT_WAIT && s.in_retry == 0U) ? 1 : 0;
}

const rfid_status_t *rfid_fsm_status(void)
{
  return &s.status;
}
