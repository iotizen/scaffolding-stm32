#ifndef STM32_MFRC522_ARDUINO_H
#define STM32_MFRC522_ARDUINO_H

/* Shim Arduino minimal supaya MFRC522.cpp (miguelbalboa/rfid) bisa
 * dikompilasi di atas driver CMSIS-only repo ini (gpio/delay/spi).
 *
 * Pin Arduino dikodekan dalam 1 byte: (port << 4) | pin, sama seperti
 * encoding pin @stm32/serial-log. Contoh: ARD_PIN(GPIO_A, 4). */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif
#include "delay.h"
#include "gpio.h"
#ifdef __cplusplus
}
#endif

/* Shim SPI.h dimuat lebih dulu: di filesystem case-insensitive (Windows)
 * `#include <SPI.h>` milik MFRC522.h bisa salah resolve ke `spi.h` driver
 * (drivers/include ada sebelum mfrc522/include di include path). Setelah
 * guard shim aktif, include tersebut menjadi no-op. */
#include "SPI.h"

/* Encoding pin gaya Arduino → (port << 4) | pin. */
#ifndef ARD_PIN
#define ARD_PIN(port, pin) \
  ((uint8_t)((((unsigned int)(port)) << 4) | (((unsigned int)(pin)) & 0x0FU)))
#endif

/* Pin SS bawaan Arduino (dipakai konstruktor default MFRC522): PA4, sama
 * dengan CS modul RC522 pada wiring app ini. */
#ifndef SS
#define SS ARD_PIN(GPIO_A, 4)
#endif

typedef uint8_t byte;

#define HIGH 1
#define LOW 0

#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

#define DEC 10
#define HEX 16
#define OCT 8
#define BIN 2

/* AVR memakai PROGMEM untuk menaruh data di flash; di STM32 semua alamat
 * sudah unified, jadi makro ini kosong. */
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef PSTR
#define PSTR(s) (s)
#endif
#define pgm_read_byte(addr) (*(const uint8_t *)(addr))

class __FlashStringHelper;
#define F(string_literal) \
  (reinterpret_cast<const __FlashStringHelper *>(string_literal))

#ifdef __cplusplus
extern "C" {
#endif
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
#ifdef __cplusplus
}
#endif

inline void delay(unsigned long ms) { delay_ms((uint32_t)ms); }
inline void delayMicroseconds(unsigned int us) { delay_us((uint32_t)us); }
inline unsigned long millis(void) { return (unsigned long)delay_millis(); }
inline void yield(void) {}

/* Serial hanya dipakai fungsi dump/debug bawaan library (tidak dipanggil
 * app). Sengaja no-op: log aplikasi memakai @stm32/serial-log (LOG_I dkk). */
class HardwareSerial {
 public:
  size_t write(uint8_t c) { (void)c; return 1U; }
  size_t write(const char *s) { (void)s; return 0U; }
  size_t write(const uint8_t *buf, size_t len) { (void)buf; return len; }

  size_t print(const __FlashStringHelper *s) { (void)s; return 0U; }
  size_t print(const char *s) { (void)s; return 0U; }
  size_t print(char c) { (void)c; return 1U; }
  size_t print(unsigned char v, int base = DEC) { (void)v; (void)base; return 0U; }
  size_t print(int v, int base = DEC) { (void)v; (void)base; return 0U; }
  size_t print(unsigned int v, int base = DEC) { (void)v; (void)base; return 0U; }
  size_t print(long v, int base = DEC) { (void)v; (void)base; return 0U; }
  size_t print(unsigned long v, int base = DEC) { (void)v; (void)base; return 0U; }
  size_t print(long long v, int base = DEC) { (void)v; (void)base; return 0U; }
  size_t print(unsigned long long v, int base = DEC) { (void)v; (void)base; return 0U; }
  size_t print(double v, int digits = 2) { (void)v; (void)digits; return 0U; }

  size_t println(void) { return 2U; }
  size_t println(const __FlashStringHelper *s) { (void)s; return 2U; }
  size_t println(const char *s) { (void)s; return 2U; }
  size_t println(char c) { (void)c; return 2U; }
  size_t println(unsigned char v, int base = DEC) { (void)v; (void)base; return 2U; }
  size_t println(int v, int base = DEC) { (void)v; (void)base; return 2U; }
  size_t println(unsigned int v, int base = DEC) { (void)v; (void)base; return 2U; }
  size_t println(long v, int base = DEC) { (void)v; (void)base; return 2U; }
  size_t println(unsigned long v, int base = DEC) { (void)v; (void)base; return 2U; }
  size_t println(long long v, int base = DEC) { (void)v; (void)base; return 2U; }
  size_t println(unsigned long long v, int base = DEC) { (void)v; (void)base; return 2U; }
  size_t println(double v, int digits = 2) { (void)v; (void)digits; return 2U; }
};

extern HardwareSerial Serial;

#endif /* STM32_MFRC522_ARDUINO_H */
