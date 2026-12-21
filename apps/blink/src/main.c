#include "delay.h"
#include "gpio.h"

int main(void)
{
  delay_init();

  /* LED onboard Blue Pill: PC13, aktif-low (nyala saat pin LOW) */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1); /* mulai dalam kondisi MATI */

  for (;;) {
    gpio_toggle(GPIO_C, 13);
    delay_ms(500);
  }
}
