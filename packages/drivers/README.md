# @stm32/drivers

Driver C bersama untuk STM32F1 (CMSIS-only, tanpa HAL):

| Header | Fungsi |
| --- | --- |
| `gpio.h` | `gpio_clock_enable`, `gpio_configure`, `gpio_write`, `gpio_read`, `gpio_toggle` |
| `rcc.h` | `rcc_enable_gpio_clock`, `rcc_enable_spi1_clock`, `rcc_enable_usart1_clock`, `rcc_enable_afio_clock`, `rcc_configure_system_clock` (HSI 8 MHz atau PLL 72 MHz dari HSE 8 MHz), `rcc_get_system_clock_hz` |
| `delay.h` | `delay_init`, `delay_ms`, `delay_millis` (SysTick 1 ms, memakai `SystemCoreClock`) |
| `spi.h` | `spi1_init` (master, parameter mode 0–3, software NSS), `spi1_transfer`, `spi1_write`, `spi1_read` |
| `usart.h` | `usart1_init` (8N1 dari PCLK2), `usart1_putc`, `usart1_write`, `usart1_write_buffer` |
| `pulse_counter.h` | `pulse_counter_init`, `pulse_counter_poll`, `pulse_counter_get_total`, `pulse_counter_get_pps` (laju pulse per detik via TIM3 External Clock Mode 1 pada PB4/TI1FP1 partial remap, JTAG off/SWD on, filter input IC1F ~3,6 us, tanpa interrupt per pulse) |

Diekspos sebagai CMake INTERFACE target `stm32_drivers` dengan
`INTERFACE_SOURCES` — source dikompilasi langsung ke firmware aplikasi,
sehingga perubahan di sini langsung dipakai saat app di-build ulang.
