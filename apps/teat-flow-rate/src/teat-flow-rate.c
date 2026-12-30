// teat-flow-rate - STM32F103C8T6 (Blue Pill)
#include "delay.h"
#include "gpio.h"
#include "pulse_counter.h"
#include "pwm_pb9.h"
#include "rcc.h"

#define RELAY_PORT GPIO_B
#define RELAY_PIN 13U
#define LOOP_PERIOD_MS 10U
#define SAMPLE_PERIOD_MS 1000U
#define LED_PERIOD_MS 500U

/* Siklus: 20 detik nyala, 60 detik mati */
#define PUMP_ON_MS  20000U
#define PUMP_OFF_MS 60000U
#define PUMP_CYCLE_MS (PUMP_ON_MS + PUMP_OFF_MS)

volatile uint16_t flow_pps;

int main(void)
{
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();

  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1);

  gpio_clock_enable(RELAY_PORT);
  gpio_write(RELAY_PORT, RELAY_PIN, 1); /* Default mati */
  gpio_configure(RELAY_PORT, RELAY_PIN, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);

  pwm_pb9_init();
  pwm_pb9_set_duty(0U); /* Mulai mati */
  pulse_counter_init();
  (void)pulse_counter_get_pps();

  uint32_t start_ms = delay_millis();
  uint32_t last_sample_ms = start_ms;
  uint32_t last_led_ms = start_ms;

  for (;;) {
    uint32_t now = delay_millis();
    pulse_counter_poll();

    /* Atur siklus nyala/mati berdasarkan waktu */
    uint32_t elapsed = (now - start_ms) % PUMP_CYCLE_MS;
    if (elapsed < PUMP_ON_MS) {
      pwm_pb9_set_duty(100U);
      gpio_write(RELAY_PORT, RELAY_PIN, 0); /* Relay Nyala (aktif-LOW) */
    } else {
      pwm_pb9_set_duty(0U);
      gpio_write(RELAY_PORT, RELAY_PIN, 1); /* Relay Mati (HIGH) */
    }

    if ((now - last_sample_ms) >= SAMPLE_PERIOD_MS) {
      last_sample_ms = now;
      uint32_t pps = pulse_counter_get_pps();
      flow_pps = (pps > 0xFFFFUL) ? 0xFFFFU : (uint16_t)pps;
    }

    if ((now - last_led_ms) >= LED_PERIOD_MS) {
      last_led_ms = now;
      gpio_toggle(GPIO_C, 13);
    }

    delay_ms(LOOP_PERIOD_MS);
  }
}
