#ifndef STM32_DRIVERS_SPI_H
#define STM32_DRIVERS_SPI_H

#include <stdint.h>

/* Prescaler baud rate SPI1 terhadap clock PCLK2 (APB2).
 * BR[2:0] di CR1: 000=/2, 001=/4, 010=/8, 011=/16, 100=/32, 101=/64, 110=/128, 111=/256 */
typedef enum {
  SPI_PRESCALER_2 = 0,
  SPI_PRESCALER_4,
  SPI_PRESCALER_8,
  SPI_PRESCALER_16,
  SPI_PRESCALER_32,
  SPI_PRESCALER_64,
  SPI_PRESCALER_128,
  SPI_PRESCALER_256
} spi_prescaler_t;

/* Mode SPI: kombinasi CPOL (polaritas clock idle) dan CPHA (edge sampling).
 * MODE_0: CPOL=0,CPHA=0; MODE_1: CPOL=0,CPHA=1;
 * MODE_2: CPOL=1,CPHA=0; MODE_3: CPOL=1,CPHA=1. */
typedef enum {
  SPI_MODE_0 = 0,
  SPI_MODE_1,
  SPI_MODE_2,
  SPI_MODE_3
} spi_mode_t;

/* Inisialisasi SPI1 sebagai master pada mode yang dipilih, MSB first, 8-bit,
 * software NSS (SSM=1, SSI=1) supaya pin CS dikontrol manual lewat GPIO.
 * Pin SCK/MOSI/MISO harus dikonfigurasi sebagai alternate function/input
 * oleh pemanggil sebelum atau sesudah init ini. */
void spi1_init(spi_prescaler_t prescaler, spi_mode_t mode);

/* Kirim satu byte dan kembalikan byte yang diterima secara bersamaan.
 * Blocking: menunggu flag TXE lalu RXNE, dan membersihkan flag overrun bila ada. */
uint8_t spi1_transfer(uint8_t data);

/* Kirim buffer tanpa memakai isinya; byte yang diterima dibuang. */
void spi1_write(const uint8_t *data, uint32_t len);

/* Terima buffer dengan mengirim byte dummy 0x00 selama proses. */
void spi1_read(uint8_t *data, uint32_t len);

#endif /* STM32_DRIVERS_SPI_H */
