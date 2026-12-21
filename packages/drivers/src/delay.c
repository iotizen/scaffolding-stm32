#include "delay.h"

#include "stm32f1xx.h"

static volatile uint32_t s_tick_ms;

void delay_init(void)
{
  /* SystemCoreClock diisi SystemInit(): 8 MHz (HSI) pada reset STM32F1 */
  SysTick_Config(SystemCoreClock / 1000U);
}

void SysTick_Handler(void)
{
  s_tick_ms++;
}

void delay_ms(uint32_t ms)
{
  uint32_t start = s_tick_ms;
  while ((s_tick_ms - start) < ms) {
    /* busy wait */
  }
}
