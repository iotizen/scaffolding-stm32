# @stm32/serial-log

Library logging serial ringan untuk STM32F1 (CMSIS-only): level log, format
mirip `printf` tanpa `vsnprintf` dari libc, dan sink yang bisa diganti.

## Pemakaian

Tambahkan dependency ke `package.json` app lalu jalankan `pnpm install`
(`deps.cmake` diperbarui otomatis):

```json
"dependencies": {
  "@stm32/cmsis-core": "workspace:*",
  "@stm32/device-stm32f1": "workspace:*",
  "@stm32/drivers": "workspace:*",
  "@stm32/serial-log": "workspace:*"
}
```

```c
#include "serial_log.h"
#include "rcc.h"

int main(void)
{
  /* ... rcc_configure_system_clock(), delay_init() ... */
  /* RX = PA10, TX = PA9; pin & USART1 diinit otomatis, sink ikut ke USART1 */
  serial_log_init(115200, SERIAL_LOG_PIN_A10, SERIAL_LOG_PIN_A9);

  LOG_I("Boot STM32, clock %lu Hz", rcc_get_system_clock_hz());
  LOG_E("Gagal baca kartu, retry %d", 2);
  return 0;
}
```

## Pin & inisialisasi

`serial_log_init(baudrate, rxpin, txpin)` mengaktifkan clock GPIO,
mengonfigurasi pin RX/TX, menginisialisasi USART yang bersesuaian, lalu
mengarahkan sink ke USART tersebut dan mereset level ke `SERIAL_LOG_LEVEL`.
Return `0` sukses, `-1` bila pasangan pin tidak didukung (tidak ada pin yang
diubah).

Pin dikodekan dengan `SERIAL_LOG_PIN(port, pin)` = `(port << 4) | pin`
(alias `SERIAL_LOG_PIN_A9`, dst.); helper `SERIAL_LOG_PIN_PORT(p)` dan
`SERIAL_LOG_PIN_NUM(p)` untuk mengurai kembali.

| `rxpin` | `txpin` | USART | Konfigurasi pin |
| --- | --- | --- | --- |
| `SERIAL_LOG_PIN_A10` | `SERIAL_LOG_PIN_A9` | USART1 default | PA9 TX AF push-pull, PA10 RX floating |
| `SERIAL_LOG_PIN_B7` | `SERIAL_LOG_PIN_B6` | USART1 remap | PB6 TX AF push-pull, PB7 RX floating (AFIO_MAPR) |
| `SERIAL_LOG_PIN_A3` | `SERIAL_LOG_PIN_A2` | USART2 | PA2 TX AF push-pull, PA3 RX floating |
| `SERIAL_LOG_PIN_B11` | `SERIAL_LOG_PIN_B10` | USART3 | PB10 TX AF push-pull, PB11 RX floating |

## Level dan filter

| Makro | Level | Tag |
| --- | --- | --- |
| `LOG_E(...)` | `SERIAL_LOG_LEVEL_ERROR` (1) | `[E]` |
| `LOG_W(...)` | `SERIAL_LOG_LEVEL_WARN` (2) | `[W]` |
| `LOG_I(...)` | `SERIAL_LOG_LEVEL_INFO` (3) | `[I]` |
| `LOG_D(...)` | `SERIAL_LOG_LEVEL_DEBUG` (4) | `[D]` |
| `LOG_T(...)` | `SERIAL_LOG_LEVEL_TRACE` (5) | `[T]` |

- `SERIAL_LOG_LEVEL` (default `INFO`): batas compile-time; level di atasnya
  menjadi `((void)0)` sehingga argumen tidak dievaluasi dan tidak ikut
  terkompilasi. Override di `CMakeLists.txt` app:
  ```cmake
  target_compile_definitions(<nama> PRIVATE SERIAL_LOG_LEVEL=4)
  ```
- `serial_log_set_level(level)` / `serial_log_get_level()`: filter runtime,
  tetap dibatasi oleh `SERIAL_LOG_LEVEL`.
- `SERIAL_LOG_ENABLE=0`: mematikan seluruh makro log.
- `SERIAL_LOG_USE_LOCATION=1`: menambahkan `fungsi:baris: ` pada tiap baris.

## Format yang didukung

`%s` (NULL → `(null)`), `%c`, `%d`/`%i`, `%u`, `%x`, `%X`, `%p` (`0x` + 8 digit),
`%%`, flag `-` (rata kiri) dan `0` (zero-pad), lebar minimum, serta modifier
`l`. Float (`%f`) tidak didukung agar firmware tetap ringan. Baris diakhiri
`SERIAL_LOG_LINE_ENDING` (default `"\r\n"`), dan buffer `SERIAL_LOG_BUFFER_SIZE`
(default 128 byte) di-flush sekali per baris ke sink.

## Sink kustom

Sink ditentukan otomatis oleh `serial_log_init()` (USART1/2/3 sesuai pin).
Untuk mengarahkan ke callback lain, misalnya buffer ring:

```c
static void log_to_ring(const char *data, uint32_t len)
{
  /* ... */
}

serial_log_set_writer(log_to_ring);  /* NULL → kembali ke sink USART hasil init */
```

Writer bersifat blocking; bila dipanggil dari ISR, sediakan callback yang
menulis ke buffer ring non-blocking. Tidak ada lock internal — pemanggil
bertanggung jawab atas mutual exclusion bila dipakai dari beberapa konteks.

Diekspos sebagai CMake INTERFACE target `stm32_serial_log` dengan
`INTERFACE_SOURCES`, terhubung ke `stm32_drivers`.
