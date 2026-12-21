#ifndef STM32_DRIVERS_RCC_H
#define STM32_DRIVERS_RCC_H

#include <stdint.h>

#include "gpio.h"

/* Pilihan clock sistem. HSE diasumsikan 8 MHz (kristal standar Blue Pill). */
typedef enum {
  RCC_SYSCLK_HSI_8MHZ = 0, /* default setelah reset */
  RCC_SYSCLK_PLL_72MHZ     /* HSE 8 MHz x 9, flash 2 wait states */
} rcc_sysclk_t;

/* Aktifkan clock APB2 untuk port GPIO yang diberikan */
void rcc_enable_gpio_clock(gpio_port_t port);

/* Konfigurasi clock sistem. Return 0 bila sukses, -1 bila HSE/PLL gagal ready. */
int rcc_configure_system_clock(rcc_sysclk_t clk);

/* Frekuensi SYSCLK (HCLK) saat ini dalam Hz, dari SystemCoreClock. */
uint32_t rcc_get_system_clock_hz(void);

#endif /* STM32_DRIVERS_RCC_H */
