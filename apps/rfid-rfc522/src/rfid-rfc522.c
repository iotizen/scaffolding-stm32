// rfid-rfc522 - STM32F103C8T6 (Blue Pill) + MFRC522 (RC522/HW-868) via SPI1
//
// Wiring RFID: SDA(SS)->PA4, SCK->PA5, MISO->PA6, MOSI->PA7, IRQ->PB0, RST->PB1
//         RS485 Modbus RTU: USART3 TX PB10 / RX PB11 @115200 (auto-direction, tanpa DE)
//         Debug log: USART1 TX PA9 / RX PA10 @115200 ke USB-TTL
//         Pulse input PB4 (TIM3_CH1 partial remap, JTAG off/SWD on): counter hardware tanpa ISR
//         PWM output PB9 (TIM4_CH4, 20 kHz): duty 0-100% diatur lewat Modbus HR13
//         LED onboard PC13 aktif-low: heartbeat, menyala saat kartu terbaca
//
// Arsitektur event-driven (tanpa RTOS):
//   ISR (USART3 RX, TIM2 frame Modbus, SysTick 1 ms) hanya memposting event
//   atau menaikkan tick. Main loop menjalankan event_dispatch() + FSM RFID
//   non-blocking (rfid_fsm_poll) + task periodik. Tidak ada delay_ms/loop
//   tunggu panjang di jalur RFID-Modbus, jadi modul RFID yang macet tidak
//   menahan Modbus, pulse counter, LED, maupun log.
#include <stddef.h>

#include "delay.h"
#include "event.h"
#include "gpio.h"
#include "modbus_app.h"
#include "pulse_counter.h"
#include "pwm_pb9.h"
#include "rc522.h"
#include "rcc.h"
#include "rfid_fsm.h"
#include "serial_log.h"
#include "stm32f1xx.h"

#define CARD_LED_MS 200U

static uint8_t s_card_led_active;
static uint32_t s_card_led_until;
static uint8_t s_heartbeat_div;
static uint8_t s_offline_diag_logged;

static void append_hex_byte(char *out, uint8_t *pos, uint8_t max, uint8_t value)
{
  static const char hex[] = "0123456789ABCDEF";
  if ((*pos + 2U) <= max) {
    out[(*pos)++] = hex[(value >> 4) & 0x0FU];
    out[(*pos)++] = hex[value & 0x0FU];
  }
}

static void print_uid(const rc522_card_t *card)
{
  char uid[32];
  uint8_t pos = 0U;
  for (uint8_t i = 0U; i < card->uid_len && i < 8U; i++) {
    if ((i > 0U) && ((pos + 3U) <= (sizeof(uid) - 1U))) {
      uid[pos++] = ' ';
    }
    append_hex_byte(uid, &pos, (uint8_t)(sizeof(uid) - 1U), card->uid[i]);
  }
  uid[pos] = '\0';
  LOG_I("UID: %s  (%u byte, SAK: %02X)", uid,
        (unsigned int)card->uid_len, (unsigned int)card->sak);
}

static void print_diag_snapshot(const rfid_status_t *st)
{
  if (st->diag_valid == 0U) {
    return;
  }
  LOG_D("  ComIrqReg: 0x%02X ErrorReg: 0x%02X FIFOLevel: 0x%02X",
        (unsigned int)st->diag_com_irq, (unsigned int)st->diag_error,
        (unsigned int)st->diag_fifo);
}

/* Prioritas tertinggi (bit event paling rendah): layani frame Modbus dulu. */
static void on_modbus_frame(event_id_t ev)
{
  (void)ev;
  modbus_app_poll();
}

static void on_rc522_reinit_req(event_id_t ev)
{
  (void)ev;
  LOG_I("Re-init modul diminta via Modbus...");
  rfid_fsm_request_reinit(1);
}

static void on_rc522_online(event_id_t ev)
{
  (void)ev;
  const rfid_status_t *st = rfid_fsm_status();
  modbus_app_set_version(st->version);
  LOG_I("MFRC522 siap, VersionReg: 0x%02X", (unsigned int)st->version);
  if (st->version == 0x82U || st->version == 0x88U || st->version == 0x90U) {
    LOG_I("Chip clone/versi lama kompatibel MFRC522 terdeteksi");
  }
}

static void on_rc522_offline(event_id_t ev)
{
  (void)ev;
  const rfid_status_t *st = rfid_fsm_status();
  modbus_app_set_version(st->version);
  LOG_W("PERINGATAN: modul MFRC522 tidak merespons (VersionReg: 0x%02X), dicoba lagi nanti",
        (unsigned int)st->version);
  if (s_offline_diag_logged == 0U) {
    s_offline_diag_logged = 1U;
    print_diag_snapshot(st);
    LOG_D("  Pin idle: RST(PB1)=%u CS(PA4)=%u SCK(PA5)=%u MOSI(PA7)=%u MISO(PA6)=%u",
          (unsigned int)st->pins.rst_idle, (unsigned int)st->pins.cs_idle,
          (unsigned int)st->pins.sck_idle, (unsigned int)st->pins.mosi_idle,
          (unsigned int)st->pins.miso_idle);
    LOG_D("  MISO pull-up=%u, ikut MOSI=%u",
          (unsigned int)st->pins.miso_pullup, (unsigned int)st->pins.miso_follows_mosi);
    if (st->pins.miso_follows_mosi != 0U) {
      LOG_W("PA7(MOSI) tampak tersambung ke PA6(MISO) - lepas jumper loopback!");
    }
  }
}

static void on_rc522_health_reinit(event_id_t ev)
{
  (void)ev;
  LOG_W("Re-inisialisasi modul... (VersionReg: 0x%02X)",
        (unsigned int)rfid_fsm_version());
}

static void on_rc522_card(event_id_t ev)
{
  (void)ev;
  rc522_card_t card;
  if (!rfid_fsm_get_card(&card)) {
    return;
  }
  print_uid(&card);
  modbus_app_on_card(&card);

  /* LED onboard PC13 aktif-low: nyala saat kartu terbaca, dimatikan led_poll(). */
  gpio_write(GPIO_C, 13, 0);
  s_card_led_active = 1U;
  s_card_led_until = delay_millis() + CARD_LED_MS;
}

static void on_rc522_card_fail(event_id_t ev)
{
  (void)ev;
  LOG_W("Gagal membaca UID, coba tempelkan lagi");
  print_diag_snapshot(rfid_fsm_status());
}

static void on_pulse_sample(event_id_t ev)
{
  (void)ev;
  uint32_t pps = pulse_counter_get_pps();
  modbus_app_set_pps((uint16_t)((pps > 0xFFFFUL) ? 0xFFFFUL : pps));
}

static void on_tick_1s(event_id_t ev)
{
  (void)ev;
  const rfid_status_t *st = rfid_fsm_status();
  modbus_app_set_version(st->version);
  if (rfid_fsm_is_idle()) {
    LOG_I("Menunggu kartu...");
    print_diag_snapshot(st);
    LOG_I("Pulse PB4: %lu pulse/detik", (unsigned long)pulse_counter_get_pps());
  }
}

static void on_tick_heartbeat(event_id_t ev)
{
  (void)ev;
  if (s_card_led_active != 0U || !rfid_fsm_is_idle()) {
    s_heartbeat_div = 0U;
    return;
  }
  s_heartbeat_div++;
  if (s_heartbeat_div >= 4U) { /* 4 x 500 ms = toggle tiap 2 dtk saat idle */
    s_heartbeat_div = 0U;
    gpio_toggle(GPIO_C, 13);
  }
}

static void led_poll(void)
{
  if (s_card_led_active != 0U &&
      (int32_t)(delay_millis() - s_card_led_until) >= 0) {
    s_card_led_active = 0U;
    gpio_write(GPIO_C, 13, 1); /* LED mati (aktif-low) */
  }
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

  /* Counter pulse hardware di PB4 (TIM3 External Clock Mode 1, tanpa ISR) */
  pulse_counter_init();

  /* PWM hardware di PB9 (TIM4_CH4, 20 kHz); duty awal 0%, diatur via HR13 */
  pwm_pb9_init();

  /* Log serial: RX PA10 / TX PA9 @115200 (pin & USART1 diinit otomatis) */
  serial_log_init(115200, SERIAL_LOG_PIN_A10, SERIAL_LOG_PIN_A9);

  if (!clock_ok) {
    LOG_W("PERINGATAN: HSE/PLL gagal, tetap jalan pada HSI 8 MHz");
  }
  LOG_I("\r\nMFRC522 RFID reader - STM32F103C8T6 (event-driven)");

  event_init();
  event_subscribe(EV_MODBUS_FRAME, on_modbus_frame);
  event_subscribe(EV_RC522_REINIT_REQ, on_rc522_reinit_req);
  event_subscribe(EV_RC522_ONLINE, on_rc522_online);
  event_subscribe(EV_RC522_OFFLINE, on_rc522_offline);
  event_subscribe(EV_RC522_HEALTH_REINIT, on_rc522_health_reinit);
  event_subscribe(EV_RC522_CARD, on_rc522_card);
  event_subscribe(EV_RC522_CARD_FAIL, on_rc522_card_fail);
  event_subscribe(EV_PULSE_SAMPLE, on_pulse_sample);
  event_subscribe(EV_TICK_1S, on_tick_1s);
  event_subscribe(EV_TICK_HEARTBEAT, on_tick_heartbeat);

  modbus_app_init();
  LOG_I("Modbus RTU slave addr 1 @115200 (PB10/PB11, auto-direction tanpa DE)");
  LOG_I("PWM PB9 duty 0 persen; atur 0-100 lewat HR13");

  event_sched_every(EV_PULSE_SAMPLE, 1000U);
  event_sched_every(EV_TICK_1S, 1000U);
  event_sched_every(EV_TICK_HEARTBEAT, 500U);

  rfid_fsm_init();
  LOG_I("Tempelkan kartu/tag RFID...");

  for (;;) {
    event_sched_run();
    event_dispatch();
    rfid_fsm_poll();
    pulse_counter_poll();
    led_poll();
    if (event_any_pending() == 0) {
      /* Tidur sampai interrupt berikutnya: SysTick 1 ms, RX USART3, atau TIM2. */
      __WFI();
    }
  }
}
