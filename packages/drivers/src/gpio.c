#include "gpio.h"
#include "rcc.h"

#include "stm32f1xx.h"

static GPIO_TypeDef *gpio_port(gpio_port_t port)
{
  switch (port) {
    case GPIO_A:
      return GPIOA;
    case GPIO_B:
      return GPIOB;
    case GPIO_C:
      return GPIOC;
    case GPIO_D:
      return GPIOD;
    case GPIO_E:
      return GPIOE;
    default:
      return GPIOA;
  }
}

void gpio_clock_enable(gpio_port_t port)
{
  rcc_enable_gpio_clock(port);
}

void gpio_configure(gpio_port_t port, uint8_t pin, gpio_mode_t mode, gpio_cnf_t cnf)
{
  GPIO_TypeDef *p = gpio_port(port);
  volatile uint32_t *cr = (pin < 8U) ? &p->CRL : &p->CRH;
  uint32_t shift = (uint32_t)(pin % 8U) * 4U;
  uint32_t cfg = ((uint32_t)cnf << 2) | (uint32_t)mode;

  *cr = (*cr & ~(0xFUL << shift)) | (cfg << shift);
}

void gpio_write(gpio_port_t port, uint8_t pin, int value)
{
  GPIO_TypeDef *p = gpio_port(port);

  if (value) {
    p->BSRR = 1UL << pin;
  } else {
    p->BRR = 1UL << pin;
  }
}

int gpio_read(gpio_port_t port, uint8_t pin)
{
  GPIO_TypeDef *p = gpio_port(port);
  return (int)((p->IDR >> pin) & 1UL);
}

void gpio_toggle(gpio_port_t port, uint8_t pin)
{
  GPIO_TypeDef *p = gpio_port(port);
  p->ODR ^= 1UL << pin;
}
