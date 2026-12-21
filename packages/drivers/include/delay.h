#ifndef STM32_DRIVERS_DELAY_H
#define STM32_DRIVERS_DELAY_H

#include <stdint.h>

/* Inisialisasi SysTick dengan tick 1 ms (memakai SystemCoreClock) */
void delay_init(void);

/* Delay blocking dalam milidetik */
void delay_ms(uint32_t ms);

#endif /* STM32_DRIVERS_DELAY_H */
