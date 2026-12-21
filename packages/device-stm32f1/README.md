# @stm32/device-stm32f1

CMSIS Device Pack untuk STM32F1, di-vendor dari
[`STMicroelectronics/cmsis_device_f1`](https://github.com/STMicroelectronics/cmsis_device_f1)
commit `c8e9a4a4f16b6d2cb2a2083cbe5161025280fb22`. Lisensi: BSD-3-Clause
(lihat `LICENSE.md`).

Isi:
- `include/` — `stm32f1xx.h`, `stm32f103xb.h`, `system_stm32f1xx.h`
- `src/system_stm32f1xx.c` — inisialisasi clock (default HSI 8 MHz)
- `src/syscalls.c` — stub newlib untuk bare-metal
- `startup/startup_stm32f103xb.s` — vector table + Reset_Handler
- `ld/stm32f103xb.ld` — linker script; **disesuaikan ke 64 KB flash** untuk
  STM32F103C8T6 (template asli ST untuk part XB adalah 128 KB)

Diekspos sebagai CMake INTERFACE target `stm32f1_device` yang menyertakan
startup, system init, syscalls, define `STM32F103xB`, opsi linker `-T`, dan
dependensi ke `stm32_cmsis_core`.
