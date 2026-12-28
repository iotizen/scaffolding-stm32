# @stm32/mfrc522

Vendor library **[miguelbalboa/rfid](https://github.com/miguelbalboa/rfid)**
(MFRC522, versi 1.4.12, lisensi Unlicense) + shim Arduino minimal agar bisa
dipakai di app STM32F1 CMSIS-only pada monorepo ini.

## Isi

| Path | Keterangan |
| --- | --- |
| `third_party/MFRC522/` | File upstream apa adanya: `MFRC522.cpp`, `MFRC522.h`, `require_cpp11.h`, `deprecated.h` (hash blob git cocok dengan upstream `7da85c1c…` / `597c4a5d…`) |
| `include/Arduino.h` | Shim tipe & makro Arduino (`byte`, `HIGH/LOW`, `PROGMEM`, `F()`, `Print`/`Serial`, `delay`, `delayMicroseconds`, `millis`, `yield`, `pinMode`, `digitalWrite`, `digitalRead`) |
| `include/SPI.h` | Shim `SPISettings`, `SPIClass`, global `SPI` |
| `src/arduino_shim.cpp` | Implementasi shim di atas `stm32_drivers` (`gpio`, `delay`, `spi`, `rcc`) |
| `LICENSE` | Unlicense dari upstream |

## Pemetaan shim

- **Pin**: dikodekan `(port << 4) | pin`, sama seperti `@stm32/serial-log`.
  Pakai makro `ARD_PIN(GPIO_A, 4)`.
- **`pinMode`/`digitalWrite`/`digitalRead`** → `gpio_configure`/`gpio_write`/`gpio_read`.
- **`delay`/`delayMicroseconds`/`millis`** → `delay_ms`/`delay_us`/`delay_millis`
  (SysTick 1 ms dari `delay_init()`).
- **`SPI.begin()`** → SPI1 mode 0 (CPOL=0, CPHA=0), MSB first, PA5 SCK /
  PA6 MISO / PA7 MOSI, prescaler `/16` = 4,5 MHz dari PCLK2 72 MHz
  (`SPISettings` diabaikan).
- **`Serial`** hanya no-op. Fungsi dump/debug bawaan library
  (`PCD_DumpVersionToSerial`, `PICC_DumpToSerial`, …) tidak mencetak apa pun;
  log aplikasi tetap memakai `@stm32/serial-log` (`LOG_I` dkk).
- **`yield()`** no-op.

## Pemakaian

Di `package.json` app:

```json
"dependencies": {
  "@stm32/drivers": "workspace:*",
  "@stm32/serial-log": "workspace:*",
  "@stm32/mfrc522": "workspace:*"
}
```

`CMakeLists.txt` app wajib mengaktifkan C++ (source library dikompilasi
sebagai bagian target app lewat `INTERFACE_SOURCES`):

```cmake
project(nama-app LANGUAGES C CXX ASM)
add_executable(nama-app src/main.cpp)
target_link_libraries(nama-app PRIVATE ${STM32_APP_LIBS})
```

Contoh singkat:

```cpp
#include "Arduino.h"
#include "MFRC522.h"

#define CS_PIN  ARD_PIN(GPIO_A, 4)   /* SDA/CS */
#define RST_PIN ARD_PIN(GPIO_B, 1)   /* RST */

MFRC522 rfid(CS_PIN, RST_PIN);       /* setelah delay_init() / sebelum dipakai */

digitalWrite(CS_PIN, HIGH);          /* ODR=1 sebelum jadi output: tanpa glitch CS */
SPI.begin();
rfid.PCD_Init();                     /* soft/hard reset + init register */
rfid.PCD_SetAntennaGain(MFRC522::RxGain_max);

byte atqa[2];
byte atqaSize = sizeof(atqa);
if (rfid.PICC_WakeupA(atqa, &atqaSize) == MFRC522::STATUS_OK &&
    rfid.PICC_ReadCardSerial()) {
  /* rfid.uid.uidByte[0..rfid.uid.size-1], rfid.uid.size, rfid.uid.sak */
  rfid.PICC_HaltA();
}
```

## Catatan

- Butuh C++11 (`cxx_std_11`); toolchain bare-metal memakai
  `-fno-exceptions -fno-rtti -fno-threadsafe-statics` (lihat
  `cmake/toolchain/arm-none-eabi.cmake`).
- Konstruktor `MFRC522` adalah konstruktor non-trivial: buat objek sebagai
  variabel lokal di `main()` (atau pastikan `__libc_init_array` berjalan
  sebelum objek global dipakai — startup repo ini sudah memanggilnya).
- `MFRC522_SPICLOCK` (default 4 MHz) hanya informasi; kecepatan SPI asli
  ditentukan `SPI_PRESCALER_16` di `src/arduino_shim.cpp`.
- **Jangan hapus** include `../../drivers/include/spi.h` di `include/SPI.h`
  dan include `"SPI.h"` di `include/Arduino.h`: di filesystem
  case-insensitive (Windows), `spi.h` driver bentrok dengan `SPI.h` shim;
  keduanya perlu urutan include ini agar `<SPI.h>` upstream tetap benar.
- File vendor tidak dipatch (termasuk perilakunya apa adanya). Catatan
  perbandingan: `PICC_Select()` upstream mendeteksi cascade tag dari
  `buffer[2] == 0x88`, sehingga UID yang salah satu byte level cascade-nya
  bernilai `0x88` di posisi pertama bisa tersalin keliru; driver custom
  `apps/rfid-reader` mendeteksi cascade dari bit cascade di SAK.
