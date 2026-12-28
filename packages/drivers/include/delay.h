#ifndef STM32_DRIVERS_DELAY_H
#define STM32_DRIVERS_DELAY_H

#include <stdint.h>

/* Inisialisasi SysTick dengan tick 1 ms (memakai SystemCoreClock) */
void delay_init(void);

/* Delay blocking dalam milidetik */
void delay_ms(uint32_t ms);

/* Delay blocking dalam mikrodetik (kalibrasi kasar ~72 MHz, -O0) */
void delay_us(uint32_t us);

/* Jumlah tick SysTick (1 ms) sejak delay_init(); membungkus tiap ~49,7 hari.
 * Dipakai mis. shim Arduino (millis()) atau timeout non-blocking. */
uint32_t delay_millis(void);

#endif /* STM32_DRIVERS_DELAY_H */
