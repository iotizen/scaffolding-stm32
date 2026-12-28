#ifndef RFID_READER_RC522_H
#define RFID_READER_RC522_H

#include <stdint.h>

/* Driver MFRC522 (modul RC522/HW-868) lewat SPI1.
 *
 * Wiring default (sesuai app ini):
 *   SDA  (CS/SS) -> PA4   GPIO output, software chip-select
 *   SCK          -> PA5   SPI1_SCK alternate function
 *   MISO (SO)    -> PA6   SPI1_MISO input floating
 *   MOSI (SI)    -> PA7   SPI1_MOSI alternate function
 *   IRQ          -> PB0   tidak dipakai (deteksi kartu memakai polling WUPA)
 *   RST          -> PB1   GPIO output active-low
 *
 * Modul wajib diberi 3.3V. */

typedef struct {
  uint8_t uid[10];   /* UID lengkap, 4 (MIFARE Classic/Ultralight),
                        7 (NTAG21x dsb), atau 10 byte */
  uint8_t uid_len;   /* 4, 7, atau 10 */
  uint8_t sak;       /* Select ACK dari kartu pada cascade level terakhir */
} rc522_card_t;

/* Konfigurasi pin PA4-PA7/PB1, init SPI1 (prescaler /128 dari APB2),
 * lalu retry hard-reset PB1 + soft-reset + inisialisasi register MFRC522
 * sampai VersionReg valid dan antena benar-benar aktif.
 * Return 1 bila modul siap, 0 bila gagal setelah beberapa percobaan.
 * Panggil setelah clock sistem dan delay_init(). */
int rc522_init(void);

/* Sama seperti rc522_init(), tetapi membatasi jumlah retry hard-reset.
 * Dipakai self-heal saat runtime agar pemulihan tidak mem-blok loop utama
 * terlalu lama saat modul tidak merespons. */
int rc522_init_attempts(uint8_t attempts);

/* Versi yang dikenal dan kompatibel register: 0x91/0x92 (NXP),
 * 0x88 (FM17522), 0x90 (firmware lama), 0x82 (clone RC522 umum). */
int rc522_is_known_version(uint8_t version);

/* Baca register VersionReg (0x37). Bila 0x00/0xFF, modul belum merespons. */
uint8_t rc522_version(void);

/* Kirim WUPA (0x52, 7 bit) untuk membangunkan kartu yang sedang IDLE
 * maupun HALT. Return 1 bila ada kartu yang merespons ATQA (2 byte penuh),
 * 0 bila tidak ada kartu / timeout. */
int rc522_detect_card(void);

/* Baca UID kartu yang sedang READY (setelah WUPA/REQA berhasil).
 * Mencakup anticollision semua cascade level (CL1/CL2/CL3), validasi BCC,
 * Select + verifikasi CRC SAK, dan penentuan cascade dari bit SAK.
 * Return 1 bila sukses dan *card terisi, 0 bila gagal. */
int rc522_read_uid(rc522_card_t *card);

/* Kirim HLTA ke kartu terpilih supaya berhenti merespons sampai kartu
 * dibangunkan lagi dengan WUPA. Aman dipanggil setelah read_uid selesai. */
void rc522_halt(void);

#endif /* RFID_READER_RC522_H */
