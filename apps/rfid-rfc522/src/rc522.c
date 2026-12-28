#include "rc522.h"

#include <stddef.h>

#include "gpio.h"
#include "spi.h"

/* Pin wiring modul RC522 pada SPI1 (lihat rc522.h). */
#define RC522_CS_PORT GPIO_A
#define RC522_CS_PIN 4U
#define RC522_RST_PORT GPIO_B
#define RC522_RST_PIN 1U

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

/* Analog front-end: driver TX default (0x20) dan RX gain maksimum 48 dB.
 * RFCfgReg hanya bit RxGain[2:0] (bit 6..4) yang diisi; bit lain reserved
 * sehingga memakai 0x70, bukan 0x7F. */
#define RC522_TX_DRIVE 0x20U
#define RC522_RX_GAIN 0x70U

#define BIT_StartSend 0x80U
#define BIT_PowerDown 0x10U
#define BIT_MFCrypto1On 0x08U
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

/* Jeda setup/hold CS terhadap edge SCK pertama/terakhir. Transaksi register
 * MFRC522 lewat SPI hardware STM32 yang dimulai segera setelah CS turun bisa
 * melanggar waktu setup NSS minimum tanpa jeda ini. Nilai ~100 us pada 72 MHz
 * memberi margin luas untuk modul clone; tetap bounded (bukan delay_ms). */
static void rc522_cs_delay(void)
{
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

void rc522_hw_init(void)
{
  gpio_clock_enable(GPIO_A);
  gpio_clock_enable(GPIO_B);

  /* CS (PA4) dan RST (PB1): tulis level idle dulu saat pin masih input
   * (reset value), baru jadikan output - menghindari glitch sesaat. */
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
}

void rc522_reset_assert(void)
{
  gpio_write(RC522_RST_PORT, RC522_RST_PIN, 0);
}

void rc522_reset_release(void)
{
  gpio_write(RC522_RST_PORT, RC522_RST_PIN, 1);
}

void rc522_soft_reset_start(void)
{
  rc522_write_reg(REG_CommandReg, CMD_SoftReset);
}

int rc522_soft_reset_done(void)
{
  return (rc522_read_reg(REG_CommandReg) & BIT_PowerDown) == 0U ? 1 : 0;
}

void rc522_config_apply(void)
{
  /* Urutan register sesuai referensi PCD_Init MFRC522:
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
}

int rc522_antenna_on(void)
{
  return (rc522_read_reg(REG_TxControlReg) & 0x03U) == 0x03U ? 1 : 0;
}

void rc522_clear_crypto(void)
{
  rc522_clear_bits(REG_Status2Reg, BIT_MFCrypto1On);
}

int rc522_is_known_version(uint8_t version)
{
  return (version == 0x91U || version == 0x92U || version == 0x88U ||
          version == 0x90U || version == 0x82U) ? 1 : 0;
}

uint8_t rc522_version(void)
{
  return rc522_read_reg(REG_VersionReg);
}

uint8_t rc522_read_register(uint8_t reg)
{
  return rc522_read_reg(reg);
}

void rc522_transceive_start(const uint8_t *tx, uint8_t tx_len, uint8_t tx_valid_bits)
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
}

int rc522_transceive_poll(rc522_rx_t *rx)
{
  uint8_t irq = rc522_read_reg(REG_ComIrqReg);

  if ((irq & (IRQ_RxIRq | IRQ_IdleIRq)) != 0U) {
    /* Kartu merespons / command selesai: baca status error lalu FIFO. */
    rc522_clear_bits(REG_BitFramingReg, BIT_StartSend);

    uint8_t error = rc522_read_reg(REG_ErrorReg);
    if ((error & (ERR_BufferOvfl | ERR_CollErr | ERR_ParityErr | ERR_ProtocolErr)) != 0U) {
      return -1;
    }

    uint8_t level = (uint8_t)(rc522_read_reg(REG_FIFOLevelReg) & 0x7FU);
    if (level == 0U || rx == NULL || rx->buf == NULL || level > rx->capacity) {
      return -1;
    }

    for (uint8_t i = 0; i < level; i++) {
      rx->buf[i] = rc522_read_reg(REG_FIFODataReg);
    }
    rx->len = level;
    rx->valid_bits = (uint8_t)(rc522_read_reg(REG_ControlReg) & 0x07U);
    return 1;
  }

  if ((irq & IRQ_TimerIRq) != 0U) {
    /* Timer internal chip habis: tidak ada kartu / timeout. */
    rc522_clear_bits(REG_BitFramingReg, BIT_StartSend);
    return -1;
  }

  return 0;
}

void rc522_transceive_abort(void)
{
  rc522_clear_bits(REG_BitFramingReg, BIT_StartSend);
  rc522_write_reg(REG_CommandReg, CMD_Idle);
}

void rc522_crc_start(const uint8_t *data, uint8_t len)
{
  rc522_write_reg(REG_CommandReg, CMD_Idle);
  rc522_write_reg(REG_DivIrqReg, IRQ_CRCIRq); /* clear flag CRCIRq */
  rc522_write_reg(REG_FIFOLevelReg, 0x80U);   /* flush FIFO */

  for (uint8_t i = 0; i < len; i++) {
    rc522_write_reg(REG_FIFODataReg, data[i]);
  }

  rc522_write_reg(REG_CommandReg, CMD_CalcCRC);
}

int rc522_crc_poll(uint8_t crc[2])
{
  if ((rc522_read_reg(REG_DivIrqReg) & IRQ_CRCIRq) == 0U) {
    return 0;
  }

  /* Hentikan CalcCRC sebelum membaca hasil, sesuai referensi Arduino
   * (penting untuk chip clone yang mengubah FIFO saat command aktif). */
  rc522_write_reg(REG_CommandReg, CMD_Idle);

  crc[0] = rc522_read_reg(REG_CRCResultRegL);
  crc[1] = rc522_read_reg(REG_CRCResultRegH);
  return 1;
}

void rc522_crc_abort(void)
{
  rc522_write_reg(REG_CommandReg, CMD_Idle);
}

void rc522_pin_snapshot(rc522_pins_t *out)
{
  if (out == NULL) {
    return;
  }

  rc522_cs_high();
  out->rst_idle  = (uint8_t)gpio_read(RC522_RST_PORT, RC522_RST_PIN);
  out->cs_idle   = (uint8_t)gpio_read(RC522_CS_PORT, RC522_CS_PIN);
  out->sck_idle  = (uint8_t)gpio_read(GPIO_A, 5U);
  out->mosi_idle = (uint8_t)gpio_read(GPIO_A, 7U);
  out->miso_idle = (uint8_t)gpio_read(GPIO_A, 6U);

  /* Pull-up internal PA6 (~40 kOhm): bila tetap 0, ada yang menarik MISO
   * ke GND (modul aktif menarik rendah atau ada korsleting). */
  gpio_configure(GPIO_A, 6U, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN);
  gpio_write(GPIO_A, 6U, 1); /* ODR=1 pada CNF input = pull-up */
  rc522_cs_delay();
  out->miso_pullup = (uint8_t)gpio_read(GPIO_A, 6U);
  gpio_configure(GPIO_A, 6U, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);

  /* Deteksi jumper PA7(MOSI)<->PA6(MISO): dengan CS high, MISO seharusnya
   * high-Z dan tidak mengikuti level MOSI. */
  gpio_write(GPIO_A, 7U, 0);
  rc522_cs_delay();
  uint8_t miso_low = (uint8_t)gpio_read(GPIO_A, 6U);
  gpio_write(GPIO_A, 7U, 1);
  rc522_cs_delay();
  uint8_t miso_high = (uint8_t)gpio_read(GPIO_A, 6U);
  gpio_write(GPIO_A, 7U, 0);
  out->miso_follows_mosi = (miso_low == 0U && miso_high == 1U) ? 1U : 0U;
}
