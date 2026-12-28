#ifndef STM32_DRIVERS_RS485_H
#define STM32_DRIVERS_RS485_H

#include <stdint.h>

#include "gpio.h"

/* Konfigurasi pin kontrol arah DE/RE transceiver RS485 (MAX485/SP3485).
 * DE=1 / RE=0 saat kirim, DE=0 / RE=1 saat terima (jika RE di-invert,
 * cukup satu pin GPIO yang mengontrol keduanya).
 *
 * Gunakan RS485_DE_NONE bila arah bus diatur otomatis oleh modul/transceiver
 * (auto-direction): tidak ada GPIO DE yang dikonfigurasi, tx_enable() jadi
 * no-op, dan tx_disable() tetap menunggu TC sebelum selesai. */
#define RS485_DE_NONE 0xFFU

typedef struct {
  gpio_port_t de_port;
  uint8_t de_pin;
} rs485_config_t;

typedef enum {
  RS485_UART_USART1 = 0,
  RS485_UART_USART3
} rs485_uart_t;

/* Set pin DE sebagai output push-pull dengan kondisi idle RX (LOW), atau
 * lewati konfigurasi GPIO bila de_pin == RS485_DE_NONE.
 * baudrate dipakai untuk menghitung jeda 1 karakter sebelum mengirim,
 * uart dipakai untuk menunggu flag TC saat kembali ke RX. */
void rs485_init(rs485_config_t cfg, uint32_t baudrate, rs485_uart_t uart);

/* Aktifkan driver TX (DE=1), tunggu 1 karakter agar transceiver stabil.
 * No-op bila de_pin == RS485_DE_NONE. */
void rs485_tx_enable(void);

/* Tunggu byte terakhir selesai (USART TC), lalu kembali ke RX (DE=0),
 * atau hanya menunggu TC bila de_pin == RS485_DE_NONE. */
void rs485_tx_disable(void);

#endif /* STM32_DRIVERS_RS485_H */
