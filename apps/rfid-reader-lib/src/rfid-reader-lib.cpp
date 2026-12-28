// rfid-reader-lib - STM32F103C8T6 (Blue Pill) + MFRC522 (RC522/HW-868) via SPI1
//
// Versi "pakai library": driver memakai miguelbalboa/rfid (MFRC522) lewat
// package @stm32/mfrc522 (vendor + shim Arduino minimal).
//
// Wiring RFID: SDA(SS)->PA4, SCK->PA5, MISO->PA6, MOSI->PA7,
//              IRQ->PB0 (tidak dipakai), RST->PB1
// Debug log  : USART1 TX PA9 / RX PA10 @115200 ke USB-TTL
// LED onboard PC13 aktif-low: kedip saat kartu terbaca
#include <stdint.h>

extern "C" {
#include "delay.h"
#include "gpio.h"
#include "rcc.h"
#include "serial_log.h"
}

#include "Arduino.h"
#include "MFRC522.h"

/* Perilaku sama dengan app rfid-reader (driver custom) supaya bisa
 * dibandingkan langsung: kartu dibangunkan WUPA tiap siklus, UID + SAK
 * dicetak ulang tiap CARD_INTERVAL_MS selama kartu menempel. */
#define CARD_INTERVAL_MS 500U
#define IDLE_POLL_MS 100U
#define READ_RETRIES 3U
#define VERSION_CHECK_EVERY 10U
#define HEARTBEAT_EVERY 50U
#define BAD_VERSION_LIMIT 5U
#define INIT_RETRIES 10U

#define RC522_CS_PIN ARD_PIN(GPIO_A, 4)
#define RC522_RST_PIN ARD_PIN(GPIO_B, 1)

static bool rc522_is_known_version(uint8_t version)
{
  return (version == 0x91U || version == 0x92U || version == 0x88U ||
          version == 0x90U || version == 0x82U);
}

static void append_hex_byte(char *out, uint8_t *pos, uint8_t max, uint8_t value)
{
  static const char hex[] = "0123456789ABCDEF";
  if ((*pos + 2U) <= max) {
    out[(*pos)++] = hex[(value >> 4) & 0x0FU];
    out[(*pos)++] = hex[value & 0x0FU];
  }
}

static void print_card(const MFRC522::Uid &card)
{
  char uid[32];
  uint8_t pos = 0U;
  for (uint8_t i = 0U; i < card.size && i < 10U; i++) {
    if ((i > 0U) && ((pos + 3U) <= (sizeof(uid) - 1U))) {
      uid[pos++] = ' ';
    }
    append_hex_byte(uid, &pos, (uint8_t)(sizeof(uid) - 1U), card.uidByte[i]);
  }
  uid[pos] = '\0';
  LOG_I("UID: %s  (%u byte, SAK: %02X)", uid,
        (unsigned int)card.size, (unsigned int)card.sak);
}

/* PCD_Init + retry sampai VersionReg dikenal, lalu samakan RX gain dengan
 * driver custom (RFCfgReg = 0x70, 48 dB). Return true bila modul siap. */
static bool init_reader(MFRC522 &reader)
{
  for (uint8_t attempt = 0U; attempt < INIT_RETRIES; attempt++) {
    reader.PCD_Init();
    if (rc522_is_known_version(reader.PCD_ReadRegister(MFRC522::VersionReg))) {
      reader.PCD_SetAntennaGain(MFRC522::RxGain_max);
      return true;
    }
    delay_ms(100);
  }
  return false;
}

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() */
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
  LOG_I("\r\nMFRC522 RFID reader (library miguelbalboa/rfid) - STM32F103C8T6");

  MFRC522 reader(RC522_CS_PIN, RC522_RST_PIN);
  /* ODR=1 saat pin CS masih input: tidak ada glitch CS low saat PCD_Init()
   * mengubah pin menjadi output. */
  digitalWrite(RC522_CS_PIN, HIGH);
  SPI.begin();

  bool init_ok = init_reader(reader);
  LOG_I("VersionReg: 0x%02X", (unsigned int)reader.PCD_ReadRegister(MFRC522::VersionReg));
  LOG_I("Init modul: %s", init_ok ? "OK" : "GAGAL");
  if (!init_ok) {
    LOG_W("Modul belum merespons; periksa catu 3.3V, wiring SPI/CS/RST");
  }
  LOG_I("Tempelkan kartu RFID (UID + SAK dicetak tiap %u ms)...",
        (unsigned int)CARD_INTERVAL_MS);

  uint32_t idle_polls = 0U;
  uint8_t bad_version_streak = 0U;

  for (;;) {
    byte atqa[2];
    byte atqa_size = (byte)sizeof(atqa);

    if (reader.PICC_WakeupA(atqa, &atqa_size) != MFRC522::STATUS_OK) {
      /* Tidak ada kartu: polling ringan + heartbeat + self-heal modul. */
      delay_ms(IDLE_POLL_MS);
      idle_polls++;

      if ((idle_polls % VERSION_CHECK_EVERY) == 0U) {
        byte v = reader.PCD_ReadRegister(MFRC522::VersionReg);
        if (rc522_is_known_version(v)) {
          bad_version_streak = 0U;
        } else if (++bad_version_streak >= BAD_VERSION_LIMIT) {
          LOG_W("Re-inisialisasi modul... (VersionReg: 0x%02X)", (unsigned int)v);
          bool ok = init_reader(reader);
          LOG_I("Init modul: %s (VersionReg: 0x%02X)", ok ? "OK" : "GAGAL",
                (unsigned int)reader.PCD_ReadRegister(MFRC522::VersionReg));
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

    bool uid_ok = false;
    for (uint8_t attempt = 0U; attempt < READ_RETRIES; attempt++) {
      if (attempt > 0U) {
        /* Percobaan gagal bisa meninggalkan kartu di state ACTIVE/HALT:
         * HLTA dulu, lalu WUPA untuk membangunkan kembali. */
        byte atqa_retry[2];
        byte atqa_retry_size = (byte)sizeof(atqa_retry);
        reader.PICC_HaltA();
        if (reader.PICC_WakeupA(atqa_retry, &atqa_retry_size) != MFRC522::STATUS_OK) {
          break;
        }
      }
      if (reader.PICC_ReadCardSerial()) {
        uid_ok = true;
        break;
      }
      delay_ms(5);
    }

    if (uid_ok) {
      print_card(reader.uid);
      /* LED kedip singkat sebagai indikator kartu terbaca. */
      gpio_write(GPIO_C, 13, 0);
      delay_ms(30);
      gpio_write(GPIO_C, 13, 1);
    } else {
      LOG_W("Gagal membaca UID, coba tempelkan lagi");
    }

    /* Kartu kembali HALT; WUPA pada siklus berikutnya membangunkannya lagi
     * sehingga kartu yang masih menempel akan dicetak ulang. */
    reader.PICC_HaltA();
    delay_ms(CARD_INTERVAL_MS);
  }
}
