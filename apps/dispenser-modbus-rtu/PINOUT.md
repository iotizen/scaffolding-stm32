# Pinout & Wiring — `apps/dispenser-modbus-rtu`

STM32F103C8T6 (Blue Pill). Seluruh modul memakai logika 3,3 V dan wajib common ground dengan board.

## 1. Tabel pinout MCU

| Pin | Fungsi | Mode | Keterangan |
| --- | --- | --- | --- |
| `PA0` | RC522 RST | Output push-pull 2 MHz | Idle HIGH, reset aktif-low |
| `PA2` | Serial 2 / Log TX | AF push-pull 50 MHz | USART2_TX, Log data flowmeter / Modbus |
| `PA3` | Serial 2 / Log RX | Input floating | USART2_RX |
| `PA4` | RC522 SDA / SS (CS) | Output push-pull 50 MHz | SPI1 software chip select, idle HIGH |
| `PA5` | RC522 SCK | AF push-pull 50 MHz | SPI1_SCK, mode 0 |
| `PA6` | RC522 MISO | Input floating | SPI1_MISO |
| `PA7` | RC522 MOSI | AF push-pull 50 MHz | SPI1_MOSI |
| `PA9` | USART1 TX | AF push-pull 50 MHz | Ke `DI/TXD` modul RS485 (Modbus), 115200 8N1 |
| `PA10` | USART1 RX | Input floating | Dari `RO/RXD` modul RS485 (Modbus), 115200 8N1 |
| `PA13` | SWDIO | SWD | Reserved ST-Link |
| `PA14` | SWCLK | SWD | Reserved ST-Link |
| `PB4` | Flowmeter pulse | Input pull-up, TIM3_CH1 partial remap | Rising edge = 1 pulse |
| `PB6` | OLED SCL | Output open-drain 2 MHz | Software I2C |
| `PB7` | OLED SDA | Output open-drain 2 MHz | Software I2C |
| `PB9` | Motor PWM | AF push-pull 50 MHz, TIM4_CH4 | 20 kHz, duty 0–100%, aktif-low |
| `PB13` | Relay | Output push-pull 2 MHz | Aktif-high / sesuai konfig |
| `PB14` | TTP223 touch | Input floating | `1` = tersentuh |

## 2. Catatan Penting Serial Log (TTL-to-USB) & Common Ground

- **USART2 (PA2/PA3 @ 115200)** digunakan untuk mengeluarkan log data flowmeter real-time ke Serial Monitor eksternal (TTL-to-USB).
- **Wajib Common Ground**: Pin `GND` pada konverter TTL-to-USB **harus** selalu dihubungkan ke `GND` sistem STM32. Tanpa koneksi GND yang baik, referensi level tegangan akan *floating*, menyebabkan pembacaan data pulse/sensor gagal atau berantakan saat TTL-to-USB dicabut.
