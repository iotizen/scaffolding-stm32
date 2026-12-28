#ifndef RFID_RFC522_RC522_H
#define RFID_RFC522_RC522_H

#include <stdint.h>

/* Driver MFRC522 (modul RC522/HW-868) lewat SPI1, non-blocking.
 *
 * Wiring default (sesuai app ini):
 *   SDA  (CS/SS) -> PA4   GPIO output, software chip-select
 *   SCK          -> PA5   SPI1_SCK alternate function
 *   MISO (SO)    -> PA6   SPI1_MISO input floating
 *   MOSI (SI)    -> PA7   SPI1_MOSI alternate function
 *   IRQ          -> PB0   tidak dipakai (deteksi kartu memakai polling WUPA)
 *   RST          -> PB1   GPIO output active-low
 *
 * Modul wajib diberi 3.3V.
 *
 * Semua operasi yang menunggu chip (transceive, CRC, soft-reset) dipecah
 * menjadi start()/poll(): poll mengembalikan 0 bila masih menunggu tanpa
 * memblokir, dan batas waktu diatur pemanggil memakai delay_millis().
 * Satu pemanggilan fungsi di sini hanya melakukan beberapa transaksi
 * register SPI singkat (skala ~0,25 ms per register), bukan loop tunggu. */

typedef struct {
  uint8_t uid[10];   /* UID lengkap, 4 (MIFARE Classic/Ultralight),
                        7 (NTAG21x dsb), atau 10 byte */
  uint8_t uid_len;   /* 4, 7, atau 10 */
  uint8_t sak;       /* Select ACK dari kartu pada cascade level terakhir */
} rc522_card_t;

/* Buffer hasil transceive; buf diisi oleh rc522_transceive_poll(). */
typedef struct {
  uint8_t *buf;
  uint8_t capacity;
  uint8_t len;
  uint8_t valid_bits;
} rc522_rx_t;

/* Snapshot level pin & uji jalur MISO (tanpa hard-reset modul). */
typedef struct {
  uint8_t rst_idle;            /* PB1 saat idle (harus 1 = modul tidak reset) */
  uint8_t cs_idle;             /* PA4 saat idle (harus 1 = tidak selected) */
  uint8_t sck_idle;            /* PA5 saat idle */
  uint8_t mosi_idle;           /* PA7 saat idle */
  uint8_t miso_idle;           /* PA6 tanpa pull-up */
  uint8_t miso_pullup;         /* PA6 dengan pull-up internal 40 kOhm */
  uint8_t miso_follows_mosi;   /* 1 = PA6 mengikuti PA7 (indikasi jumper MOSI-MISO) */
} rc522_pins_t;

/* Konfigurasi pin PA4-PA7/PB1 + SPI1 master mode 0 (562,5 kHz dari PCLK2 72 MHz).
 * Tidak melakukan reset pulse; panggil sekali sebelum urutan init FSM. */
void rc522_hw_init(void);

/* Versi yang dikenal dan kompatibel register: 0x91/0x92 (NXP),
 * 0x88 (FM17522), 0x90 (firmware lama), 0x82 (clone RC522 umum). */
int rc522_is_known_version(uint8_t version);

/* Baca register VersionReg (0x37) / satu register mentah (transaksi SPI singkat). */
uint8_t rc522_version(void);
uint8_t rc522_read_register(uint8_t reg);

/* --- Langkah-langkah init (dipanggil FSM, tanpa delay blocking) --- */
void rc522_reset_assert(void);       /* RST PB1 = 0 (modul di-reset) */
void rc522_reset_release(void);      /* RST PB1 = 1 (modul jalan) */
void rc522_soft_reset_start(void);   /* tulis CommandReg = SoftReset */
int rc522_soft_reset_done(void);     /* 1 bila bit PowerDown di CommandReg sudah bersih */
void rc522_config_apply(void);       /* tulis register konfigurasi + antena ON */
int rc522_antenna_on(void);          /* 1 bila bit Tx1RFEN/Tx2RFEN aktif */
void rc522_clear_crypto(void);       /* Status2Reg bit MFCrypto1On = 0 */

/* --- Transceive non-blocking --- */
/* Mulai transceive: tulis FIFO + StartSend. tx_valid_bits = jumlah bit valid
 * pada byte terakhir (0 = 8 bit penuh, 7 untuk WUPA/REQA). */
void rc522_transceive_start(const uint8_t *tx, uint8_t tx_len, uint8_t tx_valid_bits);

/* Cek transceive yang sedang berjalan.
 * Return 0 = masih menunggu, 1 = selesai OK (*rx terisi), -1 = error/timer chip. */
int rc522_transceive_poll(rc522_rx_t *rx);

/* Hentikan paksa transceive yang sedang berjalan (clear StartSend + Idle). */
void rc522_transceive_abort(void);

/* --- CRC-A non-blocking (coprocessor CRC internal MFRC522) --- */
void rc522_crc_start(const uint8_t *data, uint8_t len);

/* Return 0 = masih menunggu, 1 = selesai (crc[0] = byte rendah yang dikirim
 * dulu, crc[1] = byte tinggi). CommandReg di-Idle-kan sebelum membaca hasil. */
int rc522_crc_poll(uint8_t crc[2]);

/* Hentikan CalcCRC yang tidak selesai (CommandReg = Idle). */
void rc522_crc_abort(void);

/* Snapshot level pin idle, uji pull-up internal PA6, dan deteksi jumper
 * PA6<->PA7. Bounded (tanpa reset pulse / delay_ms); mengembalikan PA6 ke
 * floating. Dipakai FSM saat modul offline untuk log diagnostik. */
void rc522_pin_snapshot(rc522_pins_t *out);

#endif /* RFID_RFC522_RC522_H */
