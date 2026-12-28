// rfid-reader - STM32F103C8T6 (Blue Pill) + MFRC522 (RC522/HW-868) via SPI1
//
// Wiring RFID: SDA(SS)->PA4, SCK->PA5, MISO->PA6, MOSI->PA7,
//              IRQ->PB0 (tidak dipakai), RST->PB1
// Debug log  : USART1 TX PA9 / RX PA10 @115200 ke USB-TTL
// LED onboard PC13 aktif-low: kedip saat kartu terbaca
#include <stddef.h>

#include "delay.h"
#include "gpio.h"
#include "rc522.h"
#include "rcc.h"
#include "serial_log.h"

/* Jeda antar cetak selama kartu menempel: kartu dibangunkan lagi dengan
 * WUPA tiap siklus sehingga UID + SAK dicetak berulang tiap interval ini. */
#define CARD_INTERVAL_MS 500U
/* Jeda polling WUPA saat tidak ada kartu. */
#define IDLE_POLL_MS 100U
/* Jumlah percobaan baca UID per deteksi kartu. */
#define READ_RETRIES 3U
/* Cek VersionReg tiap 10 polling idle (~1 detik); heartbeat tiap 50 (~5 detik). */
#define VERSION_CHECK_EVERY 10U
#define HEARTBEAT_EVERY 50U
#define BAD_VERSION_LIMIT 5U

static void append_hex_byte(char *out, uint8_t *pos, uint8_t max, uint8_t value)
{
  static const char hex[] = "0123456789ABCDEF";
  if ((*pos + 2U) <= max) {
    out[(*pos)++] = hex[(value >> 4) & 0x0FU];
    out[(*pos)++] = hex[value & 0x0FU];
  }
}

static void print_card(const rc522_card_t *card)
{
  char uid[32];
  uint8_t pos = 0U;
  for (uint8_t i = 0U; i < card->uid_len && i < 10U; i++) {
    if ((i > 0U) && ((pos + 3U) <= (sizeof(uid) - 1U))) {
      uid[pos++] = ' ';
    }
    append_hex_byte(uid, &pos, (uint8_t)(sizeof(uid) - 1U), card->uid[i]);
  }
  uid[pos] = '\0';
  LOG_I("UID: %s  (%u byte, SAK: %02X)", uid,
        (unsigned int)card->uid_len, (unsigned int)card->sak);
}

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() (pola blink) */
  int clock_ok = (rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ) == 0);
  delay_init();

  /* LED onboard PC13, aktif-low, mulai dalam kondisi MATI */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1);

  /* Log serial: RX PA10 / TX PA9 @115200 (pin & USART1 diinit otomatis) */
  serial_log_init(115200, SERIAL_LOG_PIN_A10, SERIAL_LOG_PIN_A9);

  if (!clock_ok) {
    LOG_W("PERINGATAN: HSE/PLL gagal, tetap jalan pada HSI 8 MHz");
  }
  LOG_I("\r\nMFRC522 RFID reader - STM32F103C8T6 (rfid-reader)");

  int init_ok = rc522_init();
  LOG_I("VersionReg: 0x%02X", (unsigned int)rc522_version());
  LOG_I("Init modul: %s", init_ok ? "OK" : "GAGAL");
  if (!init_ok) {
    LOG_W("Modul belum merespons; periksa catu 3.3V, wiring SPI/CS/RST");
  }
  LOG_I("Tempelkan kartu RFID (UID + SAK dicetak tiap %u ms)...",
        (unsigned int)CARD_INTERVAL_MS);

  uint32_t idle_polls = 0U;
  uint8_t bad_version_streak = 0U;

  for (;;) {
    if (!rc522_detect_card()) {
      /* Tidak ada kartu: polling ringan + heartbeat + self-heal modul. */
      delay_ms(IDLE_POLL_MS);
      idle_polls++;

      if ((idle_polls % VERSION_CHECK_EVERY) == 0U) {
        uint8_t v = rc522_version();
        if (rc522_is_known_version(v)) {
          bad_version_streak = 0U;
        } else if (++bad_version_streak >= BAD_VERSION_LIMIT) {
          LOG_W("Re-inisialisasi modul... (VersionReg: 0x%02X)", (unsigned int)v);
          int ok = rc522_init_attempts(3U);
          LOG_I("Init modul: %s (VersionReg: 0x%02X)", ok ? "OK" : "GAGAL",
                (unsigned int)rc522_version());
          bad_version_streak = 0U;
        }
      }
      if ((idle_polls % HEARTBEAT_EVERY) == 0U) {
        LOG_I("Menunggu kartu...");
      }
      continue;
    }

    idle_polls = 0U;
    bad_version_streak = 0U;

    rc522_card_t card;
    int uid_ok = 0;
    for (uint8_t attempt = 0U; attempt < READ_RETRIES; attempt++) {
      if (attempt > 0U) {
        /* Percobaan gagal bisa meninggalkan kartu di state ACTIVE/HALT:
         * HLTA dulu, lalu WUPA untuk membangunkan kembali. */
        rc522_halt();
        if (!rc522_detect_card()) {
          break;
        }
      }
      if (rc522_read_uid(&card)) {
        uid_ok = 1;
        break;
      }
      delay_ms(5);
    }

    if (uid_ok) {
      print_card(&card);
      /* LED kedip singkat sebagai indikator kartu terbaca. */
      gpio_write(GPIO_C, 13, 0);
      delay_ms(30);
      gpio_write(GPIO_C, 13, 1);
    } else {
      LOG_W("Gagal membaca UID, coba tempelkan lagi");
    }

    /* Kartu kembali HALT; WUPA pada siklus berikutnya membangunkannya lagi
     * sehingga kartu yang masih menempel akan dicetak ulang. */
    rc522_halt();
    delay_ms(CARD_INTERVAL_MS);
  }
}
