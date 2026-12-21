# @stm32/drivers

Driver C bersama untuk STM32F1 (CMSIS-only, tanpa HAL):

| Header | Fungsi |
| --- | --- |
| `gpio.h` | `gpio_clock_enable`, `gpio_configure`, `gpio_write`, `gpio_read`, `gpio_toggle` |
| `rcc.h` | `rcc_enable_gpio_clock` (enable clock APB2 port GPIO) |
| `delay.h` | `delay_init`, `delay_ms` (SysTick 1 ms) |

Diekspos sebagai CMake INTERFACE target `stm32_drivers` dengan
`INTERFACE_SOURCES` — source dikompilasi langsung ke firmware aplikasi,
sehingga perubahan di sini langsung dipakai saat app di-build ulang.
