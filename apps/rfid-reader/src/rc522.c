#include "rc522.h"

#include <stddef.h>

#include "delay.h"
#include "gpio.h"
#include "spi.h"

/* Pin wiring modul RC522 pada SPI1 (lihat rc522.h). */
#define RC522_CS_PORT GPIO_A
#define RC522_CS_PIN 4U
#define RC522_RST_PORT GPIO_B
#define RC522_RST_PIN 1U

/* Batas iterasi polling register (soft-reset, CRC, transceive).
 * Mencegah hang permanen bila modul tidak merespons. ~0,4 detik pada 72 MHz,
 * masih jauh lebih lama dari timer MFRC522 25 ms untuk transaksi kartu. */
#define RC522_POLL_TIMEOUT 2000U

/* Register MFRC522 (datasheet NXP MFRC522, bagian register). */
#define REG_CommandReg 0x01U
#define REG_ComIrqReg 0x04U
#define REG_DivIrqReg 0x05U
#define REG_ErrorReg 0x06U
#define REG_Status2Reg 0x08U
#define REG_FIFODataReg 0x09U
#define REG_FIFOLevelReg 0x0AU
#define REG_ControlReg 0x0CU
#define REG_BitFramingReg 0x0DU
#define REG_CollReg 0x0EU
#define REG_ModeReg 0x11U
#define REG_TxModeReg 0x12U
#define REG_RxModeReg 0x13U
#define REG_TxControlReg 0x14U
#define REG_TxASKReg 0x15U
#define REG_CRCResultRegH 0x21U
#define REG_CRCResultRegL 0x22U
#define REG_ModWidthReg 0x24U
#define REG_RFCfgReg 0x26U
#define REG_CWGsPReg 0x28U
#define REG_ModGsPReg 0x29U
#define REG_TModeReg 0x2AU
#define REG_TPrescalerReg 0x2BU
#define REG_TReloadRegH 0x2CU
#define REG_TReloadRegL 0x2DU
#define REG_VersionReg 0x37U

/* Command pada CommandReg. */
#define CMD_Idle 0x00U
#define CMD_CalcCRC 0x03U
#define CMD_Transceive 0x0CU
#define CMD_SoftReset 0x0FU

/* Clone RC522 (VersionReg 0x82) kadang butuh beberapa kali reset sebelum
 * oscillator & analog front-end stabil pada suplai 3,3V yang lemah. */
#define RC522_INIT_RETRIES 10U

/* Analog front-end: driver TX pada default (0x20) dan RX gain maksimum
 * 48 dB. RFCfgReg hanya bit RxGain[2:0] (bit 6..4) yang diisi; bit lain
 * reserved sehingga memakai 0x70, bukan 0x7F. */
#define RC522_TX_DRIVE 0x20U
#define RC522_RX_GAIN 0x70U

#define BIT_StartSend 0x80U
#define BIT_PowerDown 0x10U
#define IRQ_TimerIRq 0x01U
#define IRQ_RxIRq 0x20U
#define IRQ_IdleIRq 0x10U
#define IRQ_CRCIRq 0x04U
#define ERR_BufferOvfl 0x10U
#define ERR_CollErr 0x08U
#define ERR_ParityErr 0x02U
#define ERR_ProtocolErr 0x01U

static void rc522_cs_low(void)
{
  gpio_write(RC522_CS_PORT, RC522_CS_PIN, 0);
}

static void rc522_cs_high(void)
{
  gpio_write(RC522_CS_PORT, RC522_CS_PIN, 1);
}

/* Jeda setup/hold CS terhadap edge SCK pertama/terakhir (~beberapa us
 * pada 72 MHz). Transaksi register MFRC522 lewat SPI hardware STM32
 * yang dimulai segera setelah CS turun bisa melanggar waktu setup NSS
 * minimum tanpa jeda ini. */
static void rc522_cs_delay(void)
{
  /* ~100 us pada 72 MHz: memberi margin setup/hold NSS yang luas untuk
   * modul clone. */
  for (volatile uint32_t i = 0; i < 1200U; i++) {
  }
}

static uint8_t rc522_read_reg(uint8_t reg)
{
  uint8_t value;

  rc522_cs_low();
  rc522_cs_delay();
  /* Byte alamat: bit7=1 untuk read, bit6..1 = alamat register. */
  (void)spi1_transfer((uint8_t)(0x80U | ((reg << 1) & 0x7EU)));
  value = spi1_transfer(0x00U);
  rc522_cs_delay();
  rc522_cs_high();
  return value;
}

static void rc522_write_reg(uint8_t reg, uint8_t value)
{
  rc522_cs_low();
  rc522_cs_delay();
  /* Byte alamat: bit7=0 untuk write, bit6..1 = alamat register. */
  (void)spi1_transfer((uint8_t)((reg << 1) & 0x7EU));
  (void)spi1_transfer(value);
  rc522_cs_delay();
  rc522_cs_high();
}

static void rc522_clear_bits(uint8_t reg, uint8_t mask)
{
  rc522_write_reg(reg, (uint8_t)(rc522_read_reg(reg) & (uint8_t)~mask));
}

static void rc522_set_bits(uint8_t reg, uint8_t mask)
{
  rc522_write_reg(reg, (uint8_t)(rc522_read_reg(reg) | mask));
}

/* Transceive generik: kirim tx_len byte (tx_valid_bits bit valid pada byte
 * terakhir, 0 = 8 bit penuh), terima respons ke rx sampai rx_capacity byte.
 * Return 1 bila kartu merespons tanpa error (RxIRq/IdleIRq), 0 bila
 * timeout/error. */
static int rc522_transceive(const uint8_t *tx, uint8_t tx_len, uint8_t tx_valid_bits,
                            uint8_t *rx, uint8_t rx_capacity,
                            uint8_t *rx_len_out, uint8_t *valid_bits_out)
{
  rc522_write_reg(REG_CommandReg, CMD_Idle);
  rc522_write_reg(REG_ComIrqReg, 0x7FU);      /* clear semua bit IRQ */
  rc522_write_reg(REG_FIFOLevelReg, 0x80U);   /* flush FIFO */
  rc522_clear_bits(REG_CollReg, 0x80U);       /* ValuesAfterColl=0 (seperti referensi) */

  for (uint8_t i = 0; i < tx_len; i++) {
    rc522_write_reg(REG_FIFODataReg, tx[i]);
  }

  /* Urutan referensi library Arduino: atur BitFraming tanpa StartSend,
   * jalankan command Transceive, baru set StartSend untuk memulai TX. */
  rc522_write_reg(REG_BitFramingReg, (uint8_t)(tx_valid_bits & 0x07U));
  rc522_write_reg(REG_CommandReg, CMD_Transceive);
  rc522_set_bits(REG_BitFramingReg, BIT_StartSend);

  uint8_t irq = 0;
  uint32_t timeout = RC522_POLL_TIMEOUT;
  for (;;) {
    if (timeout == 0U) {
      rc522_clear_bits(REG_BitFramingReg, BIT_StartSend);
      return 0;
    }
    timeout--;
    irq = rc522_read_reg(REG_ComIrqReg);
    if ((irq & (IRQ_RxIRq | IRQ_IdleIRq)) != 0U) {
      break; /* kartu merespons */
    }
    if ((irq & IRQ_TimerIRq) != 0U) {
      rc522_clear_bits(REG_BitFramingReg, BIT_StartSend);
      return 0; /* tidak ada kartu / timeout timer MFRC522 */
    }
  }

  rc522_clear_bits(REG_BitFramingReg, BIT_StartSend);

  uint8_t error = rc522_read_reg(REG_ErrorReg);
  if ((error & (ERR_BufferOvfl | ERR_CollErr | ERR_ParityErr | ERR_ProtocolErr)) != 0U) {
    return 0;
  }

  uint8_t level = (uint8_t)(rc522_read_reg(REG_FIFOLevelReg) & 0x7FU);
  if (level == 0U || level > rx_capacity) {
    return 0;
  }

  for (uint8_t i = 0; i < level; i++) {
    rx[i] = rc522_read_reg(REG_FIFODataReg);
  }

  if (rx_len_out != NULL) {
    *rx_len_out = level;
  }
  if (valid_bits_out != NULL) {
    *valid_bits_out = (uint8_t)(rc522_read_reg(REG_ControlReg) & 0x07U);
  }
  return 1;
}

/* Hitung CRC-A memakai coprocessor CRC internal MFRC522.
 * Hasil: crc[0] = byte rendah (dikirim pertama), crc[1] = byte tinggi.
 * Return 1 bila CRCIRq muncul sebelum timeout, 0 bila gagal/timeout
 * (CommandReg tetap di-Idle-kan dan hasil tidak dipakai pemanggil). */
static int rc522_calculate_crc(const uint8_t *data, uint8_t len, uint8_t crc[2])
{
  rc522_write_reg(REG_CommandReg, CMD_Idle);
  rc522_write_reg(REG_DivIrqReg, IRQ_CRCIRq); /* clear flag CRCIRq */
  rc522_write_reg(REG_FIFOLevelReg, 0x80U);   /* flush FIFO */

  for (uint8_t i = 0; i < len; i++) {
    rc522_write_reg(REG_FIFODataReg, data[i]);
  }

  rc522_write_reg(REG_CommandReg, CMD_CalcCRC);

  int done = 0;
  for (uint32_t timeout = RC522_POLL_TIMEOUT; timeout > 0U; timeout--) {
    if ((rc522_read_reg(REG_DivIrqReg) & IRQ_CRCIRq) != 0U) {
      done = 1;
      break;
    }
  }

  /* Hentikan CalcCRC sebelum membaca hasil, sesuai referensi Arduino
   * (penting untuk chip clone yang mengubah FIFO saat command aktif). */
  rc522_write_reg(REG_CommandReg, CMD_Idle);
  if (!done) {
    return 0;
  }

  crc[0] = rc522_read_reg(REG_CRCResultRegL);
  crc[1] = rc522_read_reg(REG_CRCResultRegH);
  return 1;
}

static void rc522_hard_reset(void)
{
  /* RST aktif rendah, lalu tunggu osilator modul clone stabil. */
  gpio_write(RC522_RST_PORT, RC522_RST_PIN, 0);
  delay_ms(10);
  gpio_write(RC522_RST_PORT, RC522_RST_PIN, 1);
  delay_ms(100);
}

int rc522_is_known_version(uint8_t version)
{
  return (version == 0x91U || version == 0x92U || version == 0x88U ||
          version == 0x90U || version == 0x82U) ? 1 : 0;
}

static int rc522_init_once(void)
{
  /* Soft reset MFRC522, tunggu bit PowerDown di CommandReg bersih.
   * Clone 0x82 baru mengembalikan VersionReg setelah soft reset ini. */
  rc522_write_reg(REG_CommandReg, CMD_SoftReset);
  uint32_t timeout = RC522_POLL_TIMEOUT;
  while (timeout > 0U) {
    timeout--;
    if ((rc522_read_reg(REG_CommandReg) & BIT_PowerDown) == 0U) {
      break;
    }
  }
  delay_ms(50);

  /* Inisialisasi register sesuai urutan referensi PCD_Init MFRC522:
   * reset baudrate & ModWidth, timer (25 us basis, reload 0x3E8 = 25 ms),
   * ASK 100%, preset CRC 0x6363. */
  rc522_write_reg(REG_TxModeReg, 0x00U);
  rc522_write_reg(REG_RxModeReg, 0x00U);
  rc522_write_reg(REG_ModWidthReg, 0x26U);
  rc522_write_reg(REG_TModeReg, 0x80U);
  rc522_write_reg(REG_TPrescalerReg, 0xA9U);
  rc522_write_reg(REG_TReloadRegH, 0x03U);
  rc522_write_reg(REG_TReloadRegL, 0xE8U);
  rc522_write_reg(REG_TxASKReg, 0x40U);
  rc522_write_reg(REG_ModeReg, 0x3DU);
  rc522_write_reg(REG_Status2Reg, 0x00U); /* MFCrypto1On mati */

  /* Atur driver TX dan RX gain (catu 3,3V lemah / modul clone). */
  rc522_write_reg(REG_CWGsPReg, RC522_TX_DRIVE);
  rc522_write_reg(REG_ModGsPReg, RC522_TX_DRIVE);
  rc522_write_reg(REG_RFCfgReg, RC522_RX_GAIN);

  /* AntennaOn: set bit Tx1RFEN/Tx2RFEN di TxControlReg. */
  uint8_t tx_control = rc522_read_reg(REG_TxControlReg);
  if ((tx_control & 0x03U) != 0x03U) {
    rc522_write_reg(REG_TxControlReg, (uint8_t)(tx_control | 0x03U));
  }
  delay_ms(5); /* tunggu osilator/antena stabil sebelum transaksi pertama */

  uint8_t version = rc522_read_reg(REG_VersionReg);
  uint8_t tx_after = rc522_read_reg(REG_TxControlReg);
  return (rc522_is_known_version(version) && (tx_after & 0x03U) == 0x03U) ? 1 : 0;
}

int rc522_init_attempts(uint8_t attempts)
{
  gpio_clock_enable(GPIO_A);
  gpio_clock_enable(GPIO_B);

  /* CS (PA4) dan RST (PB1): tulis level idle dulu saat pin masih input
   * (reset value), baru jadikan output — menghindari glitch sesaat. */
  gpio_write(RC522_CS_PORT, RC522_CS_PIN, 1);
  gpio_configure(RC522_CS_PORT, RC522_CS_PIN, GPIO_MODE_OUT_50MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(RC522_RST_PORT, RC522_RST_PIN, 1);
  gpio_configure(RC522_RST_PORT, RC522_RST_PIN, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);

  /* MISO (PA6): input floating. IRQ (PB0) tidak dipakai. */
  gpio_configure(GPIO_A, 6, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);

  /* SCK (PA5) dan MOSI (PA7): alternate function push-pull 50 MHz. */
  gpio_configure(GPIO_A, 5, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_A, 7, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);

  /* SPI1 master mode 0 (CPOL=0, CPHA=0), PCLK2 72 MHz / 128 = 562.5 kHz. */
  spi1_init(SPI_PRESCALER_128, SPI_MODE_0);

  for (uint8_t attempt = 0; attempt < attempts; attempt++) {
    rc522_hard_reset();
    if (rc522_init_once()) {
      return 1;
    }
  }
  return 0;
}

int rc522_init(void)
{
  return rc522_init_attempts(RC522_INIT_RETRIES);
}

uint8_t rc522_version(void)
{
  return rc522_read_reg(REG_VersionReg);
}

int rc522_detect_card(void)
{
  uint8_t tx = 0x52U; /* WUPA, 7 bit valid: bangunkan kartu IDLE maupun HALT */
  uint8_t rx[4];
  uint8_t rx_len = 0;
  uint8_t valid_bits = 0;

  if (!rc522_transceive(&tx, 1, 7, rx, (uint8_t)sizeof(rx), &rx_len, &valid_bits)) {
    return 0;
  }
  /* ATQA wajib tepat 2 byte penuh (16 bit). */
  return (rx_len == 2U && valid_bits == 0U) ? 1 : 0;
}

int rc522_read_uid(rc522_card_t *card)
{
  if (card == NULL) {
    return 0;
  }

  uint8_t uid[10];
  uint8_t uid_len = 0;

  /* Cascade level 1..3: SEL = 0x93, 0x95, 0x97 (ISO14443-3). */
  for (uint8_t level = 0; level < 3U; level++) {
    uint8_t sel = (uint8_t)(0x93U + (uint16_t)level * 2U);

    /* Anticollision: SEL + NVB(0x20), respons 4 byte UID/CT + 1 byte BCC. */
    uint8_t tx_anti[2] = {sel, 0x20U};
    uint8_t rx[8];
    uint8_t rx_len = 0;
    uint8_t valid_bits = 0;
    if (!rc522_transceive(tx_anti, 2, 0, rx, (uint8_t)sizeof(rx), &rx_len, &valid_bits)) {
      return 0;
    }
    if (rx_len != 5U || valid_bits != 0U) {
      return 0;
    }
    /* Validasi BCC: XOR 4 byte pertama harus sama dengan byte ke-5. */
    if ((uint8_t)(rx[0] ^ rx[1] ^ rx[2] ^ rx[3]) != rx[4]) {
      return 0;
    }

    /* Byte 0x88 berarti cascade tag: UID berlanjut di level berikutnya
     * dan hanya 3 byte setelahnya yang menjadi bagian UID level ini. */
    int cascade_tag = (rx[0] == 0x88U);
    uint8_t copy_count = cascade_tag ? 3U : 4U;
    uint8_t copy_offset = cascade_tag ? 1U : 0U;
    if ((uint16_t)uid_len + (uint16_t)copy_count > (uint16_t)sizeof(uid)) {
      return 0;
    }
    for (uint8_t i = 0; i < copy_count; i++) {
      uid[uid_len + i] = rx[copy_offset + i];
    }
    uid_len = (uint8_t)(uid_len + copy_count);

    /* Select: SEL + NVB(0x70) + UID/CT+BCC level ini + CRC-A.
     * Respons: SAK (1 byte) + CRC-A (2 byte). */
    uint8_t frame[7] = {sel, 0x70U, rx[0], rx[1], rx[2], rx[3], rx[4]};
    uint8_t crc[2];
    if (!rc522_calculate_crc(frame, (uint8_t)sizeof(frame), crc)) {
      return 0;
    }

    uint8_t tx_select[9];
    for (uint8_t i = 0; i < (uint8_t)sizeof(frame); i++) {
      tx_select[i] = frame[i];
    }
    tx_select[7] = crc[0];
    tx_select[8] = crc[1];

    uint8_t rx_sak[4];
    uint8_t sak_len = 0;
    uint8_t sak_valid_bits = 0;
    if (!rc522_transceive(tx_select, (uint8_t)sizeof(tx_select), 0,
                          rx_sak, (uint8_t)sizeof(rx_sak), &sak_len, &sak_valid_bits)) {
      return 0;
    }
    /* SAK wajib tepat 24 bit: 1 byte SAK + 2 byte CRC-A, tanpa sisa bit. */
    if (sak_len != 3U || sak_valid_bits != 0U) {
      return 0;
    }
    uint8_t sak_crc[2];
    if (!rc522_calculate_crc(rx_sak, 1, sak_crc)) {
      return 0;
    }
    if (rx_sak[1] != sak_crc[0] || rx_sak[2] != sak_crc[1]) {
      return 0;
    }

    /* Bit cascade (0x04) di SAK: UID belum lengkap, lanjut level berikutnya.
     * Keputusan memakai SAK (ISO14443-3), bukan nilai byte UID. */
    if ((rx_sak[0] & 0x04U) != 0U) {
      continue;
    }

    for (uint8_t i = 0; i < uid_len; i++) {
      card->uid[i] = uid[i];
    }
    card->uid_len = uid_len;
    card->sak = rx_sak[0];
    return 1;
  }

  return 0; /* cascade tidak selesai dalam 3 level */
}

void rc522_halt(void)
{
  uint8_t frame[2] = {0x50U, 0x00U}; /* HLTA */
  uint8_t crc[2];
  if (!rc522_calculate_crc(frame, (uint8_t)sizeof(frame), crc)) {
    rc522_clear_bits(REG_Status2Reg, 0x08U);
    return;
  }

  uint8_t tx[4] = {frame[0], frame[1], crc[0], crc[1]};
  uint8_t rx[4];
  uint8_t rx_len = 0;
  uint8_t valid_bits = 0;

  /* Kartu yang di-HLTA tidak merespons, jadi hasil transceive diabaikan. */
  (void)rc522_transceive(tx, (uint8_t)sizeof(tx), 0, rx, (uint8_t)sizeof(rx), &rx_len, &valid_bits);

  /* Crypto MIFARE selalu mati di alur baca UID ini. */
  rc522_clear_bits(REG_Status2Reg, 0x08U);
}
