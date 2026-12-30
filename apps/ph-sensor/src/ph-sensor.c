// ph-sensor - STM32F103C8T6 (Blue Pill)
#include "delay.h"
#include "gpio.h"
#include "rcc.h"

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() */
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();

  /* LED onboard PC13, aktif-low */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1);

  for (;;) {
    gpio_toggle(GPIO_C, 13);
    delay_ms(500);
  }
}
