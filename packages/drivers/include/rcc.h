#ifndef STM32_DRIVERS_RCC_H
#define STM32_DRIVERS_RCC_H

#include "gpio.h"

/* Aktifkan clock APB2 untuk port GPIO yang diberikan */
void rcc_enable_gpio_clock(gpio_port_t port);

#endif /* STM32_DRIVERS_RCC_H */
