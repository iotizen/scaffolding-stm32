// pulsein - STM32F103C8T6 (Blue Pill)
// Menghitung pulse per detik (PPS) dari PB4 = TIM3_CH1 (TI1FP1, partial remap,
// External Clock Mode 1) lalu di-smoothing dengan EMA alpha = 1/4 (fixed-point Q8).
// Hasil raw & smoothed dikirim lewat USART1 (PA9 TX / PA10 RX) @115200 tiap ~1 detik.
// LED onboard PC13 (aktif-low) berkedip tiap 500 ms sebagai heartbeat.
#include "delay.h"
#include "gpio.h"
#include "pulse_counter.h"
#include "rcc.h"
#include "serial_log.h"

#define POLL_INTERVAL_MS   10U  /* polling overflow TIM3 */
#define REPORT_INTERVAL_MS 1010U /* sedikit > jendela 1000 ms internal driver */
#define HEARTBEAT_MS       500U

/* EMA: y[n] = y[n-1] + alpha * (x[n] - y[n-1]), alpha = 1/4 (>> 2).
 * Status disimpan dalam fixed-point Q8 agar tidak memakai float. */
#define PPS_ALPHA_SHIFT 2U
#define PPS_Q8_SHIFT    8U
#define PPS_Q8_MAX_RAW  0x00FFFFFFUL /* agar raw << 8 tidak overflow 32-bit (~16,7 MHz) */

static uint32_t s_ema_q8;
static uint8_t s_ema_ready;
static uint32_t s_last_total;

static uint32_t pps_ema_update(uint32_t raw_pps)
{
  if (raw_pps > PPS_Q8_MAX_RAW) {
    raw_pps = PPS_Q8_MAX_RAW;
  }
  uint32_t raw_q8 = raw_pps << PPS_Q8_SHIFT;

  if (s_ema_ready == 0U) {
    /* Sampel pertama jadi seed: tidak ada ramp dari 0. */
    s_ema_q8 = raw_q8;
    s_ema_ready = 1U;
    return raw_pps;
  }

  /* Selisih unsigned selalu positif pada masing-masing cabang,
   * jadi tidak ada underflow maupun shift pada nilai negatif. */
  if (raw_q8 >= s_ema_q8) {
    s_ema_q8 += (raw_q8 - s_ema_q8) >> PPS_ALPHA_SHIFT;
  } else {
    s_ema_q8 -= (s_ema_q8 - raw_q8) >> PPS_ALPHA_SHIFT;
  }

  return (s_ema_q8 + (1U << (PPS_Q8_SHIFT - 1U))) >> PPS_Q8_SHIFT;
}

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() */
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();

  serial_log_init(115200U, SERIAL_LOG_PIN_A10, SERIAL_LOG_PIN_A9); /* RX, TX */

  /* LED onboard PC13, aktif-low; awal mati */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1);

  /* PB4: TIM3_CH1 external clock, JTAG-DP mati / SW-DP tetap aktif */
  pulse_counter_init();
  s_last_total = pulse_counter_get_total();

  LOG_I("\r\npulsein: PPS PB4 (TIM3_CH1) + EMA alpha=1/4 @115200");
  LOG_I("clock=%lu Hz; input PB4 <= 3,6 V (pull-up internal)",
        (unsigned long)rcc_get_system_clock_hz());

  uint32_t last_poll_ms = delay_millis();
  uint32_t last_report_ms = last_poll_ms;
  uint32_t last_led_ms = last_poll_ms;

  for (;;) {
    uint32_t now_ms = delay_millis();

    if ((now_ms - last_poll_ms) >= POLL_INTERVAL_MS) {
      pulse_counter_poll();
      last_poll_ms = now_ms;
    }

    if ((now_ms - last_led_ms) >= HEARTBEAT_MS) {
      gpio_toggle(GPIO_C, 13);
      last_led_ms = now_ms;
    }

    if ((now_ms - last_report_ms) >= REPORT_INTERVAL_MS) {
      last_report_ms = now_ms;
      uint32_t total = pulse_counter_get_total();
      uint32_t delta = total - s_last_total;
      s_last_total = total;
      uint32_t raw_pps = pulse_counter_get_pps();
      uint32_t smooth_pps = pps_ema_update(raw_pps);
      LOG_I("PB4=%c total=%lu delta=%lu | PPS raw=%lu Hz ema=%lu Hz",
            gpio_read(GPIO_B, 4U) ? 'H' : 'L',
            (unsigned long)total, (unsigned long)delta,
            (unsigned long)raw_pps, (unsigned long)smooth_pps);
    }
  }
}
