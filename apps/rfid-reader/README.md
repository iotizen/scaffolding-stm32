# RFID Reader — STM32F103C8T6 (Blue Pill) + MFRC522 (RC522 / HW-868)

Aplikasi RFID reader sederhana: membaca UID + SAK kartu/tag ISO14443A
(MIFARE Classic, Ultralight, NTAG21x, dst.) lewat modul MFRC522 di SPI1,
lalu mencetak hasilnya ke **serial log USART1** (`@stm32/serial-log`).
Tanpa Modbus/RS485 dan tanpa autentikasi/baca-tulis blok MIFARE.

## Hardware

| Pin modul RC522/HW-868 | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `SDA` | `PA4` | SPI chip-select (software NSS), bukan I2C |
| `SCK` | `PA5` | SPI1_SCK |
| `MISO` (SO) | `PA6` | SPI1_MISO |
| `MOSI` (SI) | `PA7` | SPI1_MOSI |
| `IRQ` | `PB0` | tidak dipakai (deteksi kartu memakai polling WUPA) |
| `RST` / RESET | `PB1` | GPIO output active-low |
| `VCC` | `3.3V` | **Hanya 3.3V — jangan beri 5V** |
| `GND` | `GND` | Common ground |

Serial debug (USB-TTL):

| USB-TTL | Pin Blue Pill | Keterangan |
| --- | --- | --- |
| `RXD` | `PA9` | USART1_TX @115200 8N1 |
| `TXD` | `PA10` | USART1_RX |
| `GND` | `GND` | wajib common ground |

ST-Link yang dipakai untuk flash tidak menampilkan output debug — COM port
terminal harus milik USB-TTL. SPI1: master, mode 0 (CPOL=0, CPHA=0), MSB
first, prescaler /128 dari APB2 72 MHz = 562,5 kHz.

## Perilaku

1. Boot: banner, `VersionReg`, status init di serial 115200. Nilai dikenal:
   `0x91`/`0x92` (NXP), `0x88` (FM17522), `0x90` (firmware lama), `0x82`
   (clone RC522 umum).
2. Polling memakai **WUPA (0x52)** sehingga kartu yang menempel terus
   dibaca ulang. Setelah tiap pembacaan kartu di-**HLTA (0x50)**, lalu
   siklus berikutnya (~`CARD_INTERVAL_MS`, default 500 ms) WUPA
   membangunkannya lagi.
3. Kartu terdeteksi → anticollision semua cascade level (UID 4/7/10 byte),
   validasi BCC, Select + CRC SAK, lalu tercetak:
   `UID: DE AD BE EF  (4 byte, SAK: 08)`. LED PC13 berkedip singkat.
4. Tanpa kartu: polling tiap ~100 ms, heartbeat `Menunggu kartu...` tiap
   ~5 detik, dan self-heal re-init bila `VersionReg` invalid berturut-turut.
5. Gagal membaca UID setelah kartu terdeteksi (mis. kartu bergerak): dicoba
   ulang hingga 3× dengan HLTA + WUPA baru sebelum menyerah.

## Build & flash

Dari root monorepo:

```powershell
pnpm install
pnpm --filter @stm32-app/rfid-reader build
pnpm --filter @stm32-app/rfid-reader size
pnpm --filter @stm32-app/rfid-reader flash
```

Atau dari root: `pnpm build:rfid-reader` / `pnpm flash:rfid-reader`.
Hasil build ada di `apps/rfid-reader/build/`: `rfid-reader.elf`, `.hex`,
`.bin`, `.map`. Script `flash` sudah menyertakan
`set CPUTAPID 0x2ba01477` untuk papan clone.

## Struktur

- `src/rfid-reader.c` — `main()`: clock 72 MHz, LED PC13, `serial_log_init`,
  loop polling kartu + cetak UID/SAK ke serial log
- `src/rc522.c` + `include/rc522.h` — driver MFRC522 gaya CMSIS-only:
  register SPI, init + retry, transceive FIFO, WUPA, anticollision semua
  cascade level, Select + CRC-A, HLTA
- Driver generik bersama di `packages/drivers/`: `gpio`, `rcc`, `delay`, `spi`
- Logging: `packages/serial-log/` (`LOG_I`, `LOG_W`; level default `INFO`)

## Batasan

- Hanya UID + SAK; belum ada autentikasi MIFARE / baca-tulis sektor.
- IRQ PB0 belum dipakai; deteksi kartu memakai polling.
- Satu kartu dalam medan; collision tidak di-resolve bertahap.
