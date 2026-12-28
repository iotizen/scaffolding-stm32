#include "delay.h"
#include "gpio.h"
#include "rcc.h"
#include "serial_log.h"

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() */
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();

  /* Log serial: RX PA10 / TX PA9 @115200 (pin & USART1 diinit otomatis) */
  serial_log_init(115200, SERIAL_LOG_PIN_A10, SERIAL_LOG_PIN_A9);
  LOG_I("Blink start, clock %lu Hz", rcc_get_system_clock_hz());

  /* LED onboard Blue Pill: PC13, aktif-low (nyala saat pin LOW) */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1); /* mulai dalam kondisi MATI */

  uint32_t tick = 0U;
  for (;;) {
    gpio_toggle(GPIO_C, 13);
    tick++;
    LOG_D("Toggle #%lu, LED %s", (unsigned long)tick,
          gpio_read(GPIO_C, 13) ? "OFF" : "ON");
    delay_ms(500);
  }
}
