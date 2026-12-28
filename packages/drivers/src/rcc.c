#include "rcc.h"

#include "stm32f1xx.h"

/* Batas iterasi polling supaya tidak hang bila osilator tidak pernah ready. */
#define RCC_TIMEOUT 0xFFFFU

void rcc_enable_gpio_clock(gpio_port_t port)
{
  switch (port) {
    case GPIO_A:
      RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
      break;
    case GPIO_B:
      RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
      break;
    case GPIO_C:
      RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;
      break;
    case GPIO_D:
      RCC->APB2ENR |= RCC_APB2ENR_IOPDEN;
      break;
    case GPIO_E:
      RCC->APB2ENR |= RCC_APB2ENR_IOPEEN;
      break;
    default:
      break;
  }
}

void rcc_enable_spi1_clock(void)
{
  RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
}

void rcc_enable_usart1_clock(void)
{
  RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
}

void rcc_enable_usart2_clock(void)
{
  RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
}

void rcc_enable_usart3_clock(void)
{
  RCC->APB1ENR |= RCC_APB1ENR_USART3EN;
}

void rcc_enable_afio_clock(void)
{
  RCC->APB2ENR |= RCC_APB2ENR_AFIOEN;
}

void rcc_enable_tim2_clock(void)
{
  RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
}

void rcc_enable_tim3_clock(void)
{
  RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
}

void rcc_enable_tim4_clock(void)
{
  RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
}

static int wait_flag(volatile uint32_t *reg, uint32_t mask)
{
  uint32_t timeout = RCC_TIMEOUT;

  while (((*reg) & mask) == 0U) {
    if (--timeout == 0U) {
      return -1;
    }
  }
  return 0;
}

int rcc_configure_system_clock(rcc_sysclk_t clk)
{
  if (clk == RCC_SYSCLK_HSI_8MHZ) {
    return 0; /* kondisi setelah reset */
  }

  if (clk != RCC_SYSCLK_PLL_72MHZ) {
    return -1;
  }

  /* 72 MHz butuh 2 wait states + prefetch buffer */
  FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

  /* HSE on (8 MHz) */
  RCC->CR |= RCC_CR_HSEON;
  if (wait_flag(&RCC->CR, RCC_CR_HSERDY) != 0) {
    RCC->CR &= ~RCC_CR_HSEON;
    return -1;
  }

  /* AHB /1, APB2 /1 (72 MHz), APB1 /2 (36 MHz, batas maksimumnya) */
  RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
  RCC->CFGR |= (RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1);

  /* PLL: sumber HSE (tanpa divider) x9 = 72 MHz */
  RCC->CFGR &= ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLXTPRE | RCC_CFGR_PLLMULL);
  RCC->CFGR |= (RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9);

  /* PLL on */
  RCC->CR |= RCC_CR_PLLON;
  if (wait_flag(&RCC->CR, RCC_CR_PLLRDY) != 0) {
    RCC->CR &= ~RCC_CR_PLLON;
    return -1;
  }

  /* Switch SYSCLK ke PLL */
  RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
  if (wait_flag(&RCC->CFGR, RCC_CFGR_SWS_PLL) != 0) {
    return -1;
  }

  /* Perbarui SystemCoreClock = 72 MHz */
  SystemCoreClockUpdate();
  return 0;
}

uint32_t rcc_get_system_clock_hz(void)
{
  return SystemCoreClock;
}
