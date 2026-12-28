# RFID RC522 — STM32F103C8T6 (Blue Pill) + MFRC522 (HW-868)

Aplikasi RFID reader **event-driven (tanpa RTOS)**: membaca UID kartu/tag
ISO14443A (MIFARE Classic, Ultralight, NTAG21x, dst) lewat modul MFRC522 pada
SPI1, lalu mencetak UID ke debug serial **dan** menyediakannya lewat
**Modbus RTU slave di RS485**. Mengikuti pola proyek `blink`: CMSIS-only dari
`packages/`, clock 72 MHz, LED onboard PC13 sebagai indikator.

ISR hanya memposting event / menaikkan tick; main loop menjalankan handler
event, FSM RFID non-blocking, dan task periodik. Modul RFID yang macet tidak
menahan Modbus, pulse counter, LED, maupun log.

## Hardware

| Pin modul RC522/HW-868 | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `SDA` | `PA4` | SPI chip-select (software NSS), bukan I2C |
| `SCK` | `PA5` | SPI1_SCK |
| `MISO` (SO) | `PA6` | SPI1_MISO |
| `MOSI` (SI) | `PA7` | SPI1_MOSI |
| `IRQ` | `PB0` | Input floating; belum dipakai (deteksi polling WUPA) |
| `RST` / RESET | `PB1` | GPIO output active-low |
| `VCC` | `3.3V` | **Hanya 3.3V — jangan beri 5V** |
| `GND` | `GND` | Common ground |

RS485 Modbus RTU (USART3 default, **modul auto-direction tanpa pin DE**;
rincian lihat `MODBUS.md`):

| Pin RS485 / USB-TTL | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `A` / `D+` | `PB10` | USART3_TX (default, tanpa remap) |
| `B` / `D-` | `PB11` | USART3_RX |
| `DE` / `RE` | — | Arah bus diatur otomatis oleh modul; `PB12` tidak dipakai |
| `RXD` USB-TTL (debug) | `PA9` | USART1_TX @115200 8N1 |
| `TXD` USB-TTL (debug) | `PA10` | USART1_RX |
| `GND` | `GND` | wajib common ground |

Input pulse (counter hardware TIM3 External Clock Mode 1):

| Sinyal | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `PULSE` | `PB4` | Input dengan **pull-up internal**, TIM3_CH1 / TI1FP1 (partial remap), rising edge; **0 interrupt per pulse** |

PB4 adalah pin NJTRST (JTAG) saat reset; firmware menonaktifkan JTAG-DP
(`SWJ_CFG = 010`) sambil tetap mengaktifkan SW-DP, jadi flash/debug ST-Link
via SWD (PA13/PA14) tetap jalan. Pull-up internal aktif → tegangan input
**wajib ≤ VDD + 0,3 V (~3,6 V)**; jangan sambungkan sinyal 5 V langsung
(DS5319 Table 36 catatan 3: 5 V pada pin FT hanya dengan pull-up/pull-down
internal mati). `TIM3->CNT` bertambah langsung di hardware pada tiap rising
edge; overflow 16-bit dihitung lewat polling, lalu laju pulse/detik dihitung
dari selisih count tiap jendela 1 detik (total kumulatif tidak ditampilkan).

Output PWM (TIM4_CH4, 20 kHz, aktif-high): pin **PB9**, duty 0–100% diatur
lewat Modbus HR13 (lihat di bawah); duty awal 0% saat boot dan bertahan
sampai diubah lewat HR13.

Debug serial tetap di **PA9/PA10 (USART1)** seperti semula; ST-Link yang
dipakai untuk flash **tidak** menampilkan output debug — COM port terminal
harus milik USB-TTL. Arah RS485 diatur otomatis oleh modul (tanpa DE).

SPI1: master, mode 0 (CPOL=0, CPHA=0), MSB first, prescaler /128 dari
APB2 72 MHz = 562,5 kHz.

## Arsitektur event-driven

```
ISR (USART3 RX, TIM2 frame-gap, SysTick 1 ms)
        │  event_post() / tick
        ▼
event_dispatch()  → handler: Modbus, log, LED, snapshot, permintaan re-init
event_sched_run() → task periodik 1 dtk (PPS, log status), 500 ms (heartbeat)
rfid_fsm_poll()   → satu langkah FSM MFRC522 (non-blocking, deadline tick)
```

- **Event** (`event.h`/`event.c`): bitmask 32-bit (`EV_MODBUS_FRAME` prioritas
  tertinggi, lalu `EV_RC522_*`, task periodik). `event_post()` aman dari ISR
  (PRIMASK save/restore); handler selalu jalan di konteks main loop sehingga
  antar-handler tidak perlu lock.
- **Timer periodik** sederhana berbasis `delay_millis()` (SysTick 1 ms).
- **FSM RC522** (`rfid_fsm.c`): init, deteksi WUPA, baca UID (anticollision /
  CRC / Select / SAK / HALT), retry, cooldown, self-heal, offline backoff.
  Semua penantian memakai deadline tick; `rc522.c` menyediakan operasi
  `start`/`poll` untuk transceive dan CRC sehingga tidak ada loop tunggu panjang.
- **Modbus** (`modbus_app.c`) hanya membaca snapshot (UID, status, VersionReg,
  PPS); tidak ada akses SPI di handler Modbus. Permintaan re-init (HR 10 bit0)
  diposting sebagai event dan dibalas langsung; FSM yang menjalankan reset.
- **Pulse counter**: TIM3 tetap menghitung di hardware; laju PPS di-sample task
  periodik 1 detik dan disimpan sebagai snapshot untuk HR 12.
- **PWM PB9**: TIM4_CH4 menghasilkan gelombang sepenuhnya di hardware; handler
  Modbus hanya menulis `CCR4` saat HR13 ditulis (tidak ada ramp/delay otomatis).
- **Main loop** memanggil `event_sched_run()`, `event_dispatch()`,
  `rfid_fsm_poll()`, `pulse_counter_poll()`, `led_poll()`, lalu `__WFI()` bila
  tidak ada event pending (bangun tiap SysTick 1 ms atau interrupt RX/TIM2).

## Modbus RTU (slave)

- Param: **115200 8N1**, slave address default **1** (dapat diubah lewat HR 11).
- CRC-16 Modbus (polinom `0xA001`, init `0xFFFF`); frame dideteksi oleh idle
  3,5 karakter memakai TIM2 (ISR memposting `EV_MODBUS_FRAME`); RX lewat
  interrupt USART3.
- Function code: `0x03` Read Holding Registers, `0x06` Write Single Register,
  `0x10` Write Multiple Registers; broadcast address `0` untuk write tanpa balasan.
- Peta holding register (0-based):

| Register | Isi |
| --- | --- |
| `0` | Status: 0 = idle, 1 = kartu terbaca |
| `1..5` | UID (4/7/10 byte, pasangan big-endian per register) |
| `6` | Panjang UID (4/7/10) |
| `7` | SAK |
| `8` | Event counter (naik tiap kartu baru; tulis 0 untuk clear) |
| `9` | `VersionReg` MFRC522 (snapshot FSM, bukan SPI langsung) |
| `10` | Control (bit0 = minta re-init modul secara async, bit1 = clear UID/status) |
| `11` | Slave address (1..247) |
| `12` | Pulse per detik / PPS pada PB4 (snapshot task 1 detik, maks 65535) |
| `13` | PWM duty PB9 dalam persen (R/W, 0–100; tulis >100 diabaikan, duty tetap) |

Contoh baca seluruh status + UID (addr 1): `01 03 00 00 00 0C 45 CF`.
Contoh baca pulse per detik (addr 1): `01 03 00 0C 00 01 44 09`.
Contoh baca duty PWM (addr 1): `01 03 00 0D 00 01 15 C9`.
Contoh tulis duty PWM 50% (addr 1): `01 06 00 0D 00 32 99 DC`.

## Build & flash

Dari root monorepo:

```powershell
pnpm install
pnpm --filter @stm32-app/rfid-rfc522 build
pnpm --filter @stm32-app/rfid-rfc522 size
pnpm --filter @stm32-app/rfid-rfc522 flash
```

Hasil build ada di `apps/rfid-rfc522/build/`: `rfid-rfc522.elf`, `.hex`,
`.bin`, `.map`. `pnpm flash` memakai ST-Link lewat OpenOCD.

Catatan untuk papan clone (IDCODE `0x2ba01477`, bukan `0x1ba01477` ST asli):
script `flash` sudah menyertakan `-c "set CPUTAPID 0x2ba01477"` agar OpenOCD
tidak menolak chip clone. Pastikan folder `bin` xPack OpenOCD sudah masuk
`PATH` user, mis. `C:\Users\skrip\Tools\xpack-openocd-0.11.0-5\xpack-openocd-0.11.0-5\bin`,
lalu buka terminal baru sebelum menjalankan `pnpm flash:rfid-rfc522`.

## Perilaku

1. Boot: banner di debug serial PA9; Modbus dan task periodik langsung aktif.
   FSM menjalankan init MFRC522 secara non-blocking (RST low 10 ms → high
   100 ms → soft reset → tunggu 50 ms → tulis konfigurasi + antena → tunggu
   5 ms → cek `VersionReg` + `TxControlReg`), hingga 10 attempt. Nilai dikenal:
   `0x91`/`0x92` (NXP), `0x88` (FM17522), `0x90` (firmware lama), `0x82`
   (clone RC522 umum). Sukses → log `MFRC522 siap, VersionReg: 0x..`.
2. Tempelkan kartu: FSM mendeteksi kartu dengan WUPA (dijeda 100 ms saat idle)
   lalu membaca UID per langkah; saat sukses UID tercetak di debug serial
   (`UID: DE AD BE EF  (4 byte, SAK: 08)`) dan register Modbus diperbarui
   (status = 1, UID, SAK, event counter naik). LED PC13 menyala ±200 ms.
   Kartu di-HALT lalu cooldown 500 ms sebelum polling berikutnya.
3. Bila modul tidak merespons/macet: setiap langkah FSM dibatasi deadline
   (transceive 35 ms, CRC 10 ms, soft-reset 50 ms); setelah semua attempt init
   gagal → log peringatan + diagnostik (ComIrqReg/ErrorReg/FIFOLevel, level pin,
   uji pull-up MISO/loopback MOSI-MISO) lalu offline backoff 2 detik sebelum
   mencoba lagi. Selama itu Modbus tetap dilayani, PPS tetap di-sample, LED
   heartbeat tetap berjalan. Saat idle, setiap ~1 detik FSM mengecek
   `VersionReg`; 3x invalid berturut-turut atau 100x deteksi tanpa kartu
   memicu re-init otomatis (3 attempt).
4. Saat idle, debug serial tiap ~1 detik mencetak `Menunggu kartu...`,
   diagnostik register, dan `Pulse PB4: <N> pulse/detik`; LED PC13 berkedip
   tiap 2 detik. HR 10 bit0 meminta re-init penuh (10 attempt) lewat event;
   balasan Modbus dikirim langsung tanpa menunggu reset selesai.
5. Blocking yang tersisa hanya TX serial debug (USART1, ±0,087 ms/karakter)
   dan TX balasan Modbus (menunggu `TC`; balasan umum < 3 ms, balasan
   maksimum 125 register ≈ 24 ms). Tidak ada `delay_ms`/loop tunggu panjang
   di jalur RFID maupun Modbus runtime.

## Struktur

- `src/rfid-rfc522.c` — `main()`: clock, LED, init `@stm32/serial-log`, daftar
  handler event, registrasi task periodik, main loop + `__WFI()`
- `src/event.c` + `include/event.h` — event bus bitmask (ISR-safe) + scheduler periodik
- `src/rfid_fsm.c` + `include/rfid_fsm.h` — state machine MFRC522 non-blocking
  (init, WUPA, baca UID semua cascade level, HLTA, retry, cooldown, self-heal, offline)
- `src/rc522.c` + `include/rc522.h` — driver MFRC522 non-blocking: register SPI,
  reset/soft-reset/config per langkah, transceive & CRC `start`/`poll`, snapshot pin
- `src/modbus_app.c` + `include/modbus_app.h` — mapping snapshot ke holding
  register Modbus + inisialisasi RS485/USART3; HR10 memposting event re-init,
  HR13 mengatur duty PWM PB9
- `src/pwm_pb9.c` + `include/pwm_pb9.h` — PWM hardware TIM4_CH4 di PB9
  (20 kHz), duty persen dari HR13
- Driver generik bersama di `packages/drivers/`: `gpio`, `rcc`, `delay`,
  `spi`, `usart` (USART1/2/3), `rs485`, `modbus_rtu` (callback frame-ready dari
  ISR TIM2), `pulse_counter` (TIM3 di PB4)

## Batasan MVP

- Baca UID saja; belum ada autentikasi MIFARE / baca-tulis sektor.
- IRQ PB0 belum dipakai; deteksi kartu memakai polling WUPA (0x52) di FSM.
- Output debug memakai `@stm32/serial-log` (`LOG_I`/`LOG_W`/`LOG_D`) dengan
  formatter ringan, bukan `printf()`, karena `_write()` stub di
  `packages/device-stm32f1` membuang output. Level default app ini `DEBUG`
  (`SERIAL_LOG_LEVEL=4` di `CMakeLists.txt`) agar diagnosa register tetap tampil.
- TX debug & balasan Modbus masih blocking bounded (lihat Perilaku poin 5);
  belum memakai ring buffer + interrupt TX.
