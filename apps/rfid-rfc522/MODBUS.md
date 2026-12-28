# Koneksi Modbus RTU — `apps/rfid-rfc522`

Dokumen koneksi Modbus RTU slave pada aplikasi `rfid-rfc522` (STM32F103C8T6 /
Blue Pill). Berisi wiring, parameter link, peta register, contoh frame, dan
catatan integrasi pulse PB4 dan PWM PB9.

## 1. Parameter link

| Item | Nilai | Sumber kode |
| --- | --- | --- |
| Mode | Modbus RTU slave | `modbus_rtu.c` |
| UART | USART3 (default, tanpa remap) | `usart.c`, `modbus_app.c` |
| Baudrate | 115200 8N1 | `MODBUS_BAUDRATE` di `modbus_app.c` |
| Slave address default | 1 (dapat diubah lewat HR 11, rentang 1–247) | `MODBUS_DEFAULT_ADDR`, `modbus_app.c` |
| Arah RS485 | **Auto-direction** (tanpa pin DE/RE dari MCU) | `RS485_DE_NONE` di `rs485.h` |
| CRC | CRC-16 Modbus, polinom `0xA001`, init `0xFFFF`, **low byte dikirim dulu** | `modbus_crc16()` / `reply_frame()` di `modbus_rtu.c` |
| Deteksi akhir frame | idle 3,5 karakter (≈334 µs @115200) memakai TIM2; ISR memposting event `EV_MODBUS_FRAME` | `modbus_rtu.c` |
| Function code | `0x03` Read Holding, `0x06` Write Single, `0x10` Write Multiple | `handle_frame()` di `modbus_rtu.c` |
| Broadcast | address `0` untuk write tanpa balasan | `handle_frame()` |

## 2. Wiring koneksi (modul RS485 auto-direction)

| Sinyal modul / USB-TTL | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `A` / `D+` | `PB10` | USART3_TX |
| `B` / `D-` | `PB11` | USART3_RX |
| `GND` | `GND` | **Wajib common ground** dengan master & catu |
| `DE` / `RE` | — | Ditangani otomatis oleh modul; **`PB12` tidak dipakai** |

Debug serial tetap memakai **USART1 `PA9` (TX) / `PA10` (RX) @115200 8N1** ke
USB-TTL (bukan ST-Link). Arah RS485 diatur oleh rangkaian auto-direction pada
modul transceiver, sehingga firmware tidak mengontrol GPIO DE:

- `rs485_init()` dengan `de_pin = RS485_DE_NONE` tidak mengonfigurasi pin DE.
- `rs485_tx_enable()` menjadi no-op.
- `rs485_tx_disable()` tetap menunggu flag `USART_SR_TC` (byte terakhir selesai
  dikirim) sebelum transaksi dianggap selesai.

**Catatan timing:** tanpa jeda 1 karakter sebelum TX, modul auto-direction
harus memiliki waktu switching lebih pendek dari 1 bit pada 115200 bps
(≈ 8,7 µs) agar byte pertama tidak terpotong. Untuk bus panjang/berisik,
tambahkan terminasi **120 Ω** di kedua ujung bus dan bias resistor bila modul
tidak menyediakannya.

### Wiring terkait register (pulse & PWM)

| Sinyal | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `PULSE` (input) | `PB4` | TIM3_CH1 / TI1FP1 partial remap, pull-up internal, rising edge → HR12 (PPS). Tegangan **wajib ≤ ~3,6 V**, jangan hubungkan 5 V langsung. Pin bekas NJTRST: JTAG dimatikan firmware, SWD tetap aktif untuk flash/debug. Pin lama **PB7 tidak lagi dipakai** untuk pulse. |
| `PWM` (output) | `PB9` | TIM4_CH4, 20 kHz, aktif-high, logika 3,3 V; duty diatur lewat HR13. Hubungkan ke input driver/MOSFET atau LED + resistor — bukan langsung ke beban daya (motor/lampu 12 V). GND wajib common dengan driver eksternal. |

## 3. Peta Holding Register (0-based)

Jumlah register: `MODBUS_APP_REG_COUNT = 14U` (HR 0–13).

| HR | Nama | Akses | Isi |
| --- | --- | --- | --- |
| `0` | Status | R | `0` = idle, `1` = kartu terbaca |
| `1..5` | UID | R | UID 4/7/10 byte, pasangan big-endian per register |
| `6` | UID length | R | Panjang UID (4/7/10) |
| `7` | SAK | R | Select ACK kartu |
| `8` | Event counter | R/W | Naik tiap kartu baru; tulis `0` untuk clear |
| `9` | VersionReg | R | Register versi MFRC522 (`0x82` pada clone ini); snapshot dari FSM, bukan akses SPI saat register dibaca |
| `10` | Control | W | bit0 = minta re-init modul secara async (dibalas langsung, reset dikerjakan FSM), bit1 = clear UID/status |
| `11` | Slave address | R/W | Alamat slave 1–247 |
| `12` | **Pulse PPS** | R | **Pulse per detik di PB4** (snapshot task periodik 1 detik, clamp `65535`) |
| `13` | **PWM duty PB9** | R/W | **Duty PWM TIM4_CH4 di PB9 dalam persen (0–100)**; tulis >100 diabaikan (duty tetap), duty awal 0% saat boot |

Catatan HR 12:

- Sumber sinyal: **PB4** = `TIM3_CH1 / TI1FP1` (partial remap),
  **External Clock Mode 1** (`TS = 101`, `SMS = 111`), **0 interrupt per pulse**;
  `TIM3->CNT` naik langsung di hardware pada setiap rising edge.
- PB4 adalah pin NJTRST (JTAG) saat reset; firmware menonaktifkan JTAG-DP
  (`SWJ_CFG = 010`) sambil tetap mengaktifkan SW-DP lewat `AFIO->MAPR`,
  jadi flash/debug ST-Link via SWD (PA13/PA14) tetap jalan.
- PB4 memakai **pull-up internal**, sehingga tegangan pulse **wajib
  ≤ VDD + 0,3 V (~3,6 V)** — jangan hubungkan 5 V langsung
  (DS5319 Table 36 catatan 3). GND wajib common.
- Laju dihitung dari selisih `TIM3->CNT` tiap jendela ≥ 1000 ms memakai
  `delay_millis()`; **total kumulatif tidak disediakan**.
- Sampling dilakukan task periodik (`EV_PULSE_SAMPLE`, 1 detik) dan disimpan
  sebagai snapshot; handler Modbus hanya membaca snapshot sehingga tidak
  bergantung pada kesibukan RFID.

Catatan HR 13 (PWM PB9):

- Output: **PB9** = `TIM4_CH4`, PWM mode 1 polaritas normal (aktif-high),
  frekuensi **20 kHz** (`PSC = 0`, `ARR = 3599` dari clock timer 72 MHz).
  Duty 0% → PB9 LOW terus; duty 100% → PB9 HIGH terus.
- Tulis HR13 mengubah `CCR4` langsung (preload, berlaku pada update event
  berikutnya ≤ 50 µs) dengan rumus `CCR4 = duty × (ARR + 1) / 100`
  (`ARR = 3599`); duty bertahan sampai diubah lagi atau reboot (boot = 0%).
  Nilai >100 diabaikan dan duty tidak berubah (tetap dibalas sukses,
  sama seperti alamat slave invalid di HR11).
- HR13 bisa ditulis dengan FC `0x06` (single) atau FC `0x10` (multiple),
  termasuk broadcast address `0` (diterapkan tanpa balasan).
- Baca HR13 mengembalikan duty aktif terakhir (0–100).

Catatan HR 9 & 10 (event-driven):

- Pembacaan HR 9 tidak lagi memicu transaksi SPI; nilainya `VersionReg`
  terakhir yang dibaca FSM RFID (diperbarui saat init, health check ~1 detik,
  dan saat offline).
- Menulis HR 10 bit0 hanya memposting event re-init; balasan Modbus dikirim
  langsung dan FSM menjalankan reset modul di latar main loop tanpa menahan
  Modbus/pulse/LED.

## 4. Contoh frame (slave address 1)

Semua CRC di bawah sesuai `modbus_crc16()` (low byte dulu).

| Operasi | Request (hex) |
| --- | --- |
| Baca status + UID (HR 0–11, 12 register) | `01 03 00 00 00 0C 45 CF` |
| Baca seluruh register (HR 0–13, 14 register) | `01 03 00 00 00 0E C4 0E` |
| **Baca pulse per detik (HR 12)** | `01 03 00 0C 00 01 44 09` |
| **Baca duty PWM (HR 13)** | `01 03 00 0D 00 01 15 C9` |
| **Atur duty PWM 50% (HR 13 = 50)** | `01 06 00 0D 00 32 99 DC` |
| Atur duty PWM 0% (HR 13 = 0) | `01 06 00 0D 00 00 18 09` |
| Atur duty PWM 100% (HR 13 = 100) | `01 06 00 0D 00 64 19 E2` |
| Ubah slave address ke 2 (HR 11) | `01 06 00 0B 00 02 79 C9` |
| Control: re-init modul (HR 10 = 1) | `01 06 00 0A 00 01 68 08` |
| Clear event counter (HR 8 = 0) | `01 06 00 08 00 00 08 08` |

Contoh balasan baca HR 12 bila laju 50 pulse/detik (`0x0032`):

```
01 03 02 00 32 39 91
```

Contoh balasan baca HR 13 bila duty aktif 75% (`0x004B`):

```
01 03 02 00 4B F8 73
```

## 5. Referensi kode

| File | Peran |
| --- | --- |
| `src/modbus_app.c` + `include/modbus_app.h` | Peta HR 0–13 (snapshot), callback frame-ready → `EV_MODBUS_FRAME`, `MODBUS_BAUDRATE`, `MODBUS_DEFAULT_ADDR`, `RS485_DE_NONE` |
| `src/pwm_pb9.c` + `include/pwm_pb9.h` | PWM hardware TIM4_CH4 di PB9 (20 kHz), duty persen dari HR13 |
| `src/rfid-rfc522.c` | `main()`: init clock, pulse counter, PWM PB9, event bus, handler event, task periodik, main loop + `__WFI()` |
| `src/event.c` + `include/event.h` | Event bus bitmask ISR-safe + scheduler periodik |
| `src/rfid_fsm.c` + `include/rfid_fsm.h` | FSM MFRC522 non-blocking: init, WUPA, baca UID, HLTA, retry, self-heal, offline backoff |
| `src/rc522.c` + `include/rc522.h` | Driver MFRC522 non-blocking (transceive/CRC `start`/`poll`, init per langkah, snapshot pin) |
| `packages/drivers/src/modbus_rtu.c` + `.h` | Stack Modbus RTU slave, CRC-16, frame idle TIM2 + callback frame-ready |
| `packages/drivers/src/rs485.c` + `.h` | Abstraksi arah RS485 (mode DE atau `RS485_DE_NONE`) |
| `packages/drivers/src/usart.c` + `.h` | USART1 (debug) & USART3 (Modbus) |
| `packages/drivers/src/pulse_counter.c` + `.h` | Counter PPS hardware TIM3 di PB4 (partial remap, JTAG off/SWD on) |

Konstanta yang sering diubah: `MODBUS_BAUDRATE`, `MODBUS_DEFAULT_ADDR`,
`MODBUS_APP_REG_COUNT` (`modbus_app.c` / `modbus_app.h`), `RS485_DE_PIN`
(`modbus_app.c`), dan `PWM_FREQ_HZ` (`src/pwm_pb9.c`).
