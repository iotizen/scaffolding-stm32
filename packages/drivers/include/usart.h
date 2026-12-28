#ifndef STM32_DRIVERS_USART_H
#define STM32_DRIVERS_USART_H

#include <stdint.h>

/* Inisialisasi USART1 pada baudrate tertentu, format 8N1 (8 data bit,
 * tanpa parity, 1 stop bit), transmitter dan receiver aktif.
 * Baud rate dihitung dari PCLK2 = SystemCoreClock (APB2 /1 pada driver RCC ini),
 * jadi panggil setelah rcc_configure_system_clock().
 * usart1_init(): PA9 TX / PA10 RX (default, dipakai app blink).
 * usart1_init_pb6_pb7(): remap lewat AFIO_MAPR ke PB6 TX / PB7 RX,
 * dipakai app rfid-rfc522 untuk RS485 Modbus RTU. */
void usart1_init(uint32_t baudrate);
void usart1_init_pb6_pb7(uint32_t baudrate);

/* Kirim satu karakter secara blocking (menunggu flag TXE). */
void usart1_putc(char c);

/* Kirim string yang diakhiri '\0' secara blocking. */
void usart1_write(const char *str);

/* Kirim buffer biner sebanyak len byte secara blocking. */
void usart1_write_buffer(const uint8_t *data, uint32_t len);

/* Aktifkan interrupt RXNE USART1 (dipakai stack Modbus RTU). */
void usart1_enable_rx_irq(void);

/* USART2 pada PA2 TX / PA3 RX (APB1 /2). */
void usart2_init(uint32_t baudrate);
void usart2_putc(char c);
void usart2_write(const char *str);

/* USART3 pada PB10 TX / PB11 RX (default, APB1 /2): dipakai untuk
 * RS485 Modbus RTU pada app rfid-rfc522. */
void usart3_init(uint32_t baudrate);
void usart3_putc(char c);
void usart3_write_buffer(const uint8_t *data, uint32_t len);
void usart3_enable_rx_irq(void);

#endif /* STM32_DRIVERS_USART_H */
