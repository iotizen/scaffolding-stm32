#include "rcc.h"

#include "stm32f1xx.h"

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
