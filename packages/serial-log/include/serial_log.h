#ifndef STM32_SERIAL_LOG_H
#define STM32_SERIAL_LOG_H

#include <stdint.h>

#include "gpio.h"

/* Encoding satu pin GPIO dalam 1 byte: (port << 4) | pin (0..15).
 * Contoh: SERIAL_LOG_PIN(GPIO_A, 9) atau pakai alias SERIAL_LOG_PIN_A9.
 * Pasangan (rxpin, txpin) yang didukung serial_log_init():
 *   (A10, A9)  -> USART1 default  (PA9 TX / PA10 RX)
 *   (B7,  B6)  -> USART1 remap    (PB6 TX / PB7 RX)
 *   (A3,  A2)  -> USART2          (PA2 TX / PA3 RX)
 *   (B11, B10) -> USART3          (PB10 TX / PB11 RX) */
#define SERIAL_LOG_PIN(port, pin) \
  ((uint8_t)(((unsigned int)(port) << 4) | ((unsigned int)(pin) & 0x0FU)))

#define SERIAL_LOG_PIN_PORT(p) ((gpio_port_t)((uint8_t)(p) >> 4))
#define SERIAL_LOG_PIN_NUM(p)  ((uint8_t)((uint8_t)(p) & 0x0FU))

#define SERIAL_LOG_PIN_A2  SERIAL_LOG_PIN(GPIO_A, 2)
#define SERIAL_LOG_PIN_A3  SERIAL_LOG_PIN(GPIO_A, 3)
#define SERIAL_LOG_PIN_A9  SERIAL_LOG_PIN(GPIO_A, 9)
#define SERIAL_LOG_PIN_A10 SERIAL_LOG_PIN(GPIO_A, 10)
#define SERIAL_LOG_PIN_B6  SERIAL_LOG_PIN(GPIO_B, 6)
#define SERIAL_LOG_PIN_B7  SERIAL_LOG_PIN(GPIO_B, 7)
#define SERIAL_LOG_PIN_B10 SERIAL_LOG_PIN(GPIO_B, 10)
#define SERIAL_LOG_PIN_B11 SERIAL_LOG_PIN(GPIO_B, 11)

/* Level log, dari paling penting ke paling verbose. */
typedef enum {
  SERIAL_LOG_LEVEL_NONE  = 0,
  SERIAL_LOG_LEVEL_ERROR = 1,
  SERIAL_LOG_LEVEL_WARN  = 2,
  SERIAL_LOG_LEVEL_INFO  = 3,
  SERIAL_LOG_LEVEL_DEBUG = 4,
  SERIAL_LOG_LEVEL_TRACE = 5
} serial_log_level_t;

/* Konfigurasi compile-time (bisa di-override lewat target_compile_definitions
 * pada CMakeLists.txt aplikasi, mis. SERIAL_LOG_LEVEL=4). */
#ifndef SERIAL_LOG_ENABLE
#define SERIAL_LOG_ENABLE 1
#endif

/* Level maksimal yang ikut terkompilasi; makro di atasnya jadi no-op. */
#ifndef SERIAL_LOG_LEVEL
#define SERIAL_LOG_LEVEL SERIAL_LOG_LEVEL_INFO
#endif

/* Ukuran buffer baris sebelum di-flush ke sink (byte). */
#ifndef SERIAL_LOG_BUFFER_SIZE
#define SERIAL_LOG_BUFFER_SIZE 128U
#endif

#ifndef SERIAL_LOG_LINE_ENDING
#define SERIAL_LOG_LINE_ENDING "\r\n"
#endif

/* Set 1 untuk menyertakan __func__ dan __LINE__ di awal tiap baris. */
#ifndef SERIAL_LOG_USE_LOCATION
#define SERIAL_LOG_USE_LOCATION 0
#endif

/* Callback sink: kirim data sebanyak len byte secara blocking.
 * Argumen NULL pada serial_log_set_writer() mengembalikan sink ke USART
 * yang ditentukan saat serial_log_init(). */
typedef void (*serial_log_write_fn)(const char *data, uint32_t len);

/* Inisialisasi log: mengaktifkan clock & mengonfigurasi pin RX/TX,
 * menginisialisasi USART yang sesuai, lalu mengarahkan sink ke USART itu
 * dan mereset level ke SERIAL_LOG_LEVEL.
 * Return 0 bila pasangan pin didukung, -1 bila tidak (tidak ada pin diubah). */
int serial_log_init(uint32_t baudrate, uint8_t rxpin, uint8_t txpin);

/* Arahkan output ke callback kustom (mis. buffer ring); NULL → sink init. */
void serial_log_set_writer(serial_log_write_fn writer);

/* Filter runtime; tetap dibatasi oleh SERIAL_LOG_LEVEL saat kompilasi. */
void serial_log_set_level(uint8_t level);
uint8_t serial_log_get_level(void);

/* Inti writer, dipakai makro di bawah; sebaiknya tidak dipanggil langsung. */
void serial_log_write(uint8_t level, const char *fmt, ...);
void serial_log_write_loc(uint8_t level, const char *func, uint32_t line,
                          const char *fmt, ...);

#if SERIAL_LOG_USE_LOCATION
#define SERIAL_LOG_EMIT(level, ...) \
  serial_log_write_loc((uint8_t)(level), __func__, (uint32_t)__LINE__, __VA_ARGS__)
#else
#define SERIAL_LOG_EMIT(level, ...) \
  serial_log_write((uint8_t)(level), __VA_ARGS__)
#endif

#if SERIAL_LOG_ENABLE && (SERIAL_LOG_LEVEL >= SERIAL_LOG_LEVEL_ERROR)
#define LOG_E(...) SERIAL_LOG_EMIT(SERIAL_LOG_LEVEL_ERROR, __VA_ARGS__)
#else
#define LOG_E(...) ((void)0)
#endif

#if SERIAL_LOG_ENABLE && (SERIAL_LOG_LEVEL >= SERIAL_LOG_LEVEL_WARN)
#define LOG_W(...) SERIAL_LOG_EMIT(SERIAL_LOG_LEVEL_WARN, __VA_ARGS__)
#else
#define LOG_W(...) ((void)0)
#endif

#if SERIAL_LOG_ENABLE && (SERIAL_LOG_LEVEL >= SERIAL_LOG_LEVEL_INFO)
#define LOG_I(...) SERIAL_LOG_EMIT(SERIAL_LOG_LEVEL_INFO, __VA_ARGS__)
#else
#define LOG_I(...) ((void)0)
#endif

#if SERIAL_LOG_ENABLE && (SERIAL_LOG_LEVEL >= SERIAL_LOG_LEVEL_DEBUG)
#define LOG_D(...) SERIAL_LOG_EMIT(SERIAL_LOG_LEVEL_DEBUG, __VA_ARGS__)
#else
#define LOG_D(...) ((void)0)
#endif

#if SERIAL_LOG_ENABLE && (SERIAL_LOG_LEVEL >= SERIAL_LOG_LEVEL_TRACE)
#define LOG_T(...) SERIAL_LOG_EMIT(SERIAL_LOG_LEVEL_TRACE, __VA_ARGS__)
#else
#define LOG_T(...) ((void)0)
#endif

#endif /* STM32_SERIAL_LOG_H */
