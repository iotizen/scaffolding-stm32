# Panduan Wiring Kabel — `apps/dispenser-modbus-rtu`

Dokumentasi sambungan kabel antar modul ke minimum system STM32F103C8T6 (Blue Pill).

## 1. Tabel Skema Wiring

| Modul / Perangkat | Pin Modul | Pin MCU / Supply | Keterangan |
| --- | --- | --- | --- |
| **TTL-to-USB (Serial 2 Log)** | `TX` | `PA3` (RX) | Menerima data log dari MCU |
| | `RX` | `PA2` (TX) | Mengirim data log dari MCU (opsional) |
| | `GND` | `GND` MCU | **Wajib tersambung** agar data stabil |
| **Modul RS485 (Modbus)** | `DI` / `TXD` | `PA9` (USART1_TX) | Komunikasi Modbus RTU |
| | `RO` / `RXD` | `PA10` (USART1_RX) | Komunikasi Modbus RTU |
| | `VCC` | `3.3V` / `5V` | Sesuaikan modul |
| | `GND` | `GND` MCU | Common ground |
| **Flowmeter Pulse** | `SIGNAL` / `PULSE` | `PB4` (TIM3_CH1) | Input pulsa (maks 3.6V, pull-up internal aktif) |
| | `GND` | `GND` MCU | Common ground |
| **Driver Motor (PWM)** | `PWM` / `ENA` | `PB9` (TIM4_CH4) | Kontrol PWM 20 kHz (aktif-low) |
| | `GND` | `GND` MCU | Common ground |
| **Relay** | `IN` / `SIG` | `PB13` | Kontrol Relay |
| | `VCC` | `3.3V` / `5V` | Sesuaikan modul |
| | `GND` | `GND` MCU | Common ground |
| **OLED I2C (128x64)** | `SCL` | `PB6` | Software I2C SCL |
| | `SDA` | `PB7` | Software I2C SDA |
| | `VCC` | `3.3V` | Supply OLED |
| | `GND` | `GND` MCU | Common ground |
| **RC522 RFID** | `SDA` (SS) | `PA4` | SPI1 Chip Select |
| | `SCK` | `PA5` | SPI1 Clock |
| | `MOSI` | `PA7` | SPI1 Master Out Slave In |
| | `MISO` | `PA6` | SPI1 Master In Slave Out |
| | `RST` | `PA0` | Reset aktif-low |
| | `3.3V` | `3.3V` | **Jangan 5V** |
| | `GND` | `GND` MCU | Common ground |

## 2. Catatan Penting
- **Ground Bersama (Common Ground)**: Seluruh perangkat luar dan konverter TTL-to-USB wajib menyatukan pin `GND` ke `GND` STM32 untuk mencegah *floating signal* dan data korup.
- **Tegangan Logic**: Pastikan semua pin sinyal input MCU (seperti `PB4`) tidak melebihi 3,6 V.
