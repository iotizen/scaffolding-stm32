#ifndef RFID_RFC522_RFID_FSM_H
#define RFID_RFC522_RFID_FSM_H

#include <stdint.h>

#include "rc522.h"

/* State machine MFRC522 non-blocking.
 *
 * rfid_fsm_poll() dipanggil berulang dari main loop (setelah event_dispatch):
 * setiap pemanggilan hanya mengerjakan satu langkah kecil (beberapa transaksi
 * register SPI) lalu kembali; semua penantian (reset, soft-reset, transceive,
 * CRC, jeda 500 ms) dijadwalkan ulang lewat deadline delay_millis(). Dengan
 * begitu modul yang tidak merespons tidak pernah menahan modul lain.
 *
 * Event yang diposting FSM (lihat event.h):
 *   EV_RC522_ONLINE / EV_RC522_OFFLINE / EV_RC522_HEALTH_REINIT
 *   EV_RC522_CARD      -> UID diambil lewat rfid_fsm_get_card()
 *   EV_RC522_CARD_FAIL -> gagal baca UID setelah 3 percobaan
 */
void rfid_fsm_init(void);

/* Majukan FSM satu langkah bila sudah jatuh tempo (tidak pernah blocking). */
void rfid_fsm_poll(void);

/* Minta re-init modul. full_retries != 0 -> 10 attempt (seperti rc522_init),
 * 0 -> 3 attempt (self-heal). Diterapkan pada rfid_fsm_poll() berikutnya. */
void rfid_fsm_request_reinit(int full_retries);

/* Salin kartu terakhir yang berhasil dibaca. Return 1 bila ada. */
int rfid_fsm_get_card(rc522_card_t *out);

/* VersionReg terakhir yang dibaca FSM (snapshot, tanpa akses SPI). */
uint8_t rfid_fsm_version(void);

/* 1 bila modul online dan sedang menunggu/mendeteksi kartu (bukan init,
 * membaca UID, halt, atau cooldown). Dipakai heartbeat/log. */
int rfid_fsm_is_idle(void);

typedef struct {
  uint8_t version;       /* VersionReg terakhir */
  uint8_t online;        /* 1 = modul sudah init & siap */
  uint8_t diag_valid;    /* 1 = snapshot register di bawah sudah pernah diisi */
  uint8_t diag_com_irq;  /* ComIrqReg  (0x04) */
  uint8_t diag_error;    /* ErrorReg   (0x06) */
  uint8_t diag_fifo;     /* FIFOLevel  (0x0A) */
  uint32_t fails;        /* streak deteksi tanpa kartu */
  rc522_pins_t pins;     /* snapshot pin saat offline */
} rfid_status_t;

/* Snapshot status untuk log/Modbus (tanpa akses SPI). */
const rfid_status_t *rfid_fsm_status(void);

#endif /* RFID_RFC522_RFID_FSM_H */
