# STM32 monorepo

Monorepo pnpm untuk firmware STM32 berbasis C (CMSIS-only, tanpa STM32Cube HAL).

## Struktur

```
stm32/
├─ CMakePresets.json          # preset build bersama (Ninja + toolchain ARM)
├─ cmake/
│  ├─ toolchain/              # arm-none-eabi.cmake
│  └─ stm32.cmake             # helper ELF → HEX/BIN + size
├─ scripts/
│  ├─ sync-cmake-deps.mjs     # dependency pnpm → apps/<n>/cmake/deps.cmake
│  └─ create-app.mjs          # scaffolding app baru
├─ packages/                  # LIBRARY BERSAMA (fokus utama root)
│  ├─ cmsis-core/             # @stm32/cmsis-core — CMSIS-Core 5 Cortex-M3
│  ├─ device-stm32f1/         # @stm32/device-stm32f1 — device header, startup, linker
│  ├─ drivers/                # @stm32/drivers — GPIO, RCC, delay, USART, SPI, ...
│  ├─ serial-log/             # @stm32/serial-log — logging serial berlevel + format ringan
│  └─ mfrc522/                # @stm32/mfrc522 — vendor miguelbalboa/rfid + shim Arduino minimal
└─ apps/                      # APLIKASI (hanya kode proyek)
   └─ blink/                  # @stm32-app/blink — blink LED PC13 (Blue Pill)
      ├─ src/main.c           # source aplikasi
      └─ include/             # header spesifik app
```

## Alur dependency

`package.json` adalah satu-satunya deklarasi "app ini pakai library apa":

```json
"dependencies": {
  "@stm32/drivers": "workspace:*"
}
```

`pnpm install` me-resolve dependency lewat symlink `node_modules/@stm32/*`
ke folder asli di `packages/`. Script `scripts/sync-cmake-deps.mjs`
(dijalankan otomatis via `postinstall` dan sebelum build) membaca hasil
resolusi itu lalu menulis `apps/<nama>/cmake/deps.cmake` (generated,
di-gitignore):

```cmake
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../packages/drivers" "STM32_DRIVERS")
set(STM32_APP_LIBS stm32_cmsis_core stm32f1_device stm32_drivers)
```

CMake app hanya `include()` file tersebut — tidak pernah menulis path
`node_modules` manual. Semua library memakai `INTERFACE` target +
`INTERFACE_SOURCES`, jadi source ikut terkompilasi ke firmware: perubahan di
`packages/` langsung dipakai setelah rebuild.

## Prasyarat

- Node.js 22+, pnpm 11+
- CMake 3.20+ & Ninja
- **GNU Arm Embedded Toolchain** (`arm-none-eabi-gcc`, `g++`, objcopy, size)
  - Windows: `winget install Arm.GnuArmEmbeddedToolchain`
- OpenOCD (untuk `pnpm flash`)

## Command

```powershell
pnpm install                       # hubungkan workspace + generate deps.cmake
pnpm create:app nama               # bikin app baru lengkap
pnpm build                         # build semua app
pnpm build:blink                   # build blink saja
pnpm --filter @stm32-app/blink size
pnpm flash                         # flash blink via ST-Link + OpenOCD
pnpm clean                         # bersihkan hasil build semua app
```

## Menambah app baru

Cukup satu command:

```powershell
pnpm create:app nama
```

Script membuat `apps/nama/` berisi `package.json` (dengan `workspace:*`),
`CMakePresets.json`, `CMakeLists.txt`, `src/nama.c`, dan `include/`, lalu
menjalankan `pnpm install` dan generator dependency. Lalu:

```powershell
pnpm --filter @stm32-app/nama build
```

`CMakeLists.txt` tiap app identik dan sangat pendek:

```cmake
cmake_minimum_required(VERSION 3.20)
project(nama LANGUAGES C ASM)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)
add_executable(nama src/nama.c)
target_include_directories(nama PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(nama PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(nama)
```

Untuk menambah/mengurangi library pada app, edit `dependencies` di
`package.json` app lalu `pnpm install` — `deps.cmake` diperbarui otomatis.

## Menambah library bersama baru

1. Buat `packages/<nama>/` dengan `package.json` (private, `workspace:*` bila
   bergantung package lain) yang berisi field:
   ```json
   "cmake": { "target": "nama_target_cmake" }
   ```
   dan `CMakeLists.txt` berisi INTERFACE target dengan nama tersebut.
2. Tambahkan library ke `dependencies` app yang memakainya, lalu `pnpm install`.

## Logging serial (`@stm32/serial-log`)

Untuk memakai logging di app, tambahkan `"@stm32/serial-log": "workspace:*"`
ke `dependencies` di `package.json` app lalu `pnpm install`. Inisialisasi
sekaligus mengonfigurasi pin RX/TX yang dipakai:

```c
#include "serial_log.h"

serial_log_init(115200, SERIAL_LOG_PIN_A10, SERIAL_LOG_PIN_A9); /* RX, TX */
LOG_I("Suhu: %d C, UID: %08lX", suhu, uid);
LOG_E("Modul tidak merespons");
```

Default output ke USART1 (PA9/PA10) dengan level `INFO`; level compile-time
bisa diubah lewat `target_compile_definitions(<app> PRIVATE SERIAL_LOG_LEVEL=4)`,
dan sink bisa diganti lewat `serial_log_set_writer()`. Detail lengkap ada di
`packages/serial-log/README.md`.

## Lisensi source pihak ketiga

- CMSIS-Core: Apache-2.0 — lihat `packages/cmsis-core/LICENSE`
- ST CMSIS Device Pack F1: BSD-3-Clause — lihat `packages/device-stm32f1/LICENSE.md`
- MFRC522 (miguelbalboa/rfid 1.4.12): Unlicense — lihat `packages/mfrc522/LICENSE`

File vendor diambil dari `ARM-software/CMSIS_5` tag `5.9.0` dan
`STMicroelectronics/cmsis_device_f1` (commit `c8e9a4a`), disertakan apa adanya
kecuali linker script disesuaikan ke 64 KB untuk STM32F103C8T6.
