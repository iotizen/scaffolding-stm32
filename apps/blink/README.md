# Blink — STM32F103C8T6 (Blue Pill)

Aplikasi blink LED onboard yang memakai library bersama dari `packages/`.

Source aplikasi ada di `src/main.c`; header spesifik app di `include/` (kosong
untuk sekarang, siap dipakai saat aplikasi bertambah).

## Hardware
- Board: STM32F103C8T6 "Blue Pill"
- LED onboard: **PC13**, aktif-low (LOW = nyala)
- Kecepatan pin sengaja `2 MHz` karena keterbatasan PC13 pada F1
- Clock default: HSI 8 MHz (dari `SystemInit`), belum PLL 72 MHz

## Build & flash
Dari root monorepo:

```powershell
pnpm install
pnpm --filter @stm32-app/blink build
pnpm --filter @stm32-app/blink size
pnpm --filter @stm32-app/blink flash
```

Atau dari folder `apps/blink`:

```powershell
pnpm build
```

Hasil build ada di `apps/blink/build/`: `blink.elf`, `blink.hex`, `blink.bin`, `blink.map`.

`pnpm flash` memakai ST-Link lewat OpenOCD (`interface/stlink.cfg` + `target/stm32f1x.cfg`).

## Yang dipakai dari library bersama
Dideklarasikan di `package.json` sebagai `workspace:*`; `pnpm install` me-resolve
lewat symlink lalu `scripts/sync-cmake-deps.mjs` menulis `cmake/deps.cmake`
(generated) yang di-include `CMakeLists.txt`:

- `@stm32/device-stm32f1` — device header, `system_stm32f1xx.c`, startup, linker script 64 KB
- `@stm32/drivers` — `gpio_*`, `rcc_enable_gpio_clock`, `delay_ms` (SysTick)
- `@stm32/cmsis-core` — header CMSIS-Core Cortex-M3
