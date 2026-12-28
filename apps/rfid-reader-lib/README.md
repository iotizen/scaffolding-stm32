# RFID Reader (pakai library) — STM32F103C8T6 + MFRC522

Versi kedua dari `apps/rfid-reader`: perilaku, wiring, dan format log sama,
tetapi driver MFRC522 memakai **library [miguelbalboa/rfid](https://github.com/miguelbalboa/rfid)**
(v1.4.12, Unlicense) yang di-vendor di package `@stm32/mfrc522` beserta shim
Arduino minimal. Tujuannya untuk membandingkan "pakai library" vs "tanpa
library" (`apps/rfid-reader`, driver `rc522.c` buatan sendiri).

## Hardware

Sama persis dengan `apps/rfid-reader`:

| Pin modul RC522/HW-868 | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `SDA` | `PA4` | SPI chip-select (software NSS) |
| `SCK` | `PA5` | SPI1_SCK |
| `MISO` (SO) | `PA6` | SPI1_MISO |
| `MOSI` (SI) | `PA7` | SPI1_MOSI |
| `IRQ` | `PB0` | tidak dipakai (polling WUPA) |
| `RST` / RESET | `PB1` | GPIO output active-low |
| `VCC` | `3.3V` | **hanya 3.3V** |
| `GND` | `GND` | common ground |

Serial debug: PA9 TX → USB-TTL RXD, PA10 RX, 115200 8N1.

## Perilaku

Sama dengan `apps/rfid-reader`:

1. Boot: banner, `VersionReg`, status init (retry `PCD_Init()` hingga 10×
   sampai `VersionReg` dikenal), lalu `PCD_SetAntennaGain(RxGain_max)` agar
   RX gain sama dengan driver custom (`RFCfgReg = 0x70`).
2. Polling memakai `PICC_WakeupA()` (WUPA) tiap siklus, `PICC_ReadCardSerial()`
   untuk anticollision + Select, lalu `PICC_HaltA()` (HLTA). Kartu yang
   menempel dicetak ulang tiap ~500 ms (`CARD_INTERVAL_MS`).
3. Output sama: `UID: DE AD BE EF  (4 byte, SAK: 08)`; LED PC13 kedip singkat.
4. Tanpa kartu: polling tiap ~100 ms, heartbeat `Menunggu kartu...` tiap
   ~5 detik, self-heal re-init bila `VersionReg` invalid berturut-turut.
5. Gagal baca setelah kartu terdeteksi: HLTA + WUPA lalu ulang hingga 3×.

Perbedaan teknis vs `apps/rfid-reader`:

| | `rfid-reader` (custom) | `rfid-reader-lib` (library) |
| --- | --- | --- |
| Driver | `src/rc522.c` (C, CMSIS) | `MFRC522.cpp` upstream + shim `@stm32/mfrc522` (C++) |
| SPI clock | 562,5 kHz (`/128`) | 4,5 MHz (`/16`, setara default library 4 MHz) |
| Init | hard reset + soft reset + tulis register analog manual | `PCD_Init()` library + `PCD_SetAntennaGain(RxGain_max)` |
| Log | `LOG_I`/`LOG_W` (`@stm32/serial-log`) | sama |

Fungsi dump/debug `Serial` bawaan library tidak diarahkan ke serial (shim
`Serial` no-op); log aplikasi tetap lewat `@stm32/serial-log`.

## Build & flash

```powershell
pnpm install
pnpm --filter @stm32-app/rfid-reader-lib build
pnpm --filter @stm32-app/rfid-reader-lib size
pnpm --filter @stm32-app/rfid-reader-lib flash
```

Atau dari root: `pnpm build:rfid-reader-lib` / `pnpm flash:rfid-reader-lib`.
Hasil build di `apps/rfid-reader-lib/build/`.

## Struktur

- `src/rfid-reader-lib.cpp` — `main()`: init, loop WUPA → baca UID → cetak → HLTA
- `packages/mfrc522/` — vendor `MFRC522.cpp/.h` + shim `Arduino.h`/`SPI.h` + `arduino_shim.cpp`
- `packages/drivers/`, `packages/serial-log/` — driver & logging bersama
