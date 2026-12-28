#include "spi.h"

#include "rcc.h"
#include "stm32f1xx.h"

void spi1_init(spi_prescaler_t prescaler, spi_mode_t mode)
{
  uint32_t mode_bits = 0;

  if ((mode == SPI_MODE_1) || (mode == SPI_MODE_3)) {
    mode_bits |= SPI_CR1_CPHA;
  }
  if ((mode == SPI_MODE_2) || (mode == SPI_MODE_3)) {
    mode_bits |= SPI_CR1_CPOL;
  }

  rcc_enable_spi1_clock();

  /* RM0008: beri jeda 2 siklus APB2 setelah enable clock sebelum
   * mengakses register peripheral (read-back + NOP). */
  (void)RCC->APB2ENR;
  __NOP();
  __NOP();

  SPI1->CR1 = 0;
  SPI1->CR2 = 0;

  /* MSB first (LSBFIRST=0), full-duplex 8-bit (DFF=0), master,
   * software NSS selalu aktif (SSM+SSI), lalu SPI di-enable (SPE). */
  SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | mode_bits |
              (((uint32_t)prescaler << SPI_CR1_BR_Pos) & SPI_CR1_BR_Msk) |
              SPI_CR1_SPE;

  /* Buang data sisa yang mungkin tertinggal di register penerima. */
  (void)SPI1->DR;
  (void)SPI1->SR;
}

uint8_t spi1_transfer(uint8_t data)
{
  while ((SPI1->SR & SPI_SR_TXE) == 0U) {
    /* tunggu transmit buffer kosong */
  }
  SPI1->DR = data;

  while ((SPI1->SR & SPI_SR_RXNE) == 0U) {
    /* tunggu data diterima */
  }
  uint8_t rx = (uint8_t)SPI1->DR;

  /* Overrun hanya bisa terjadi bila RXNE tidak dibaca tepat waktu;
   * urutan bacaan DR lalu SR membersihkan flag-nya. */
  if ((SPI1->SR & SPI_SR_OVR) != 0U) {
    (void)SPI1->DR;
    (void)SPI1->SR;
  }

  while ((SPI1->SR & SPI_SR_BSY) != 0U) {
    /* tunggu transfer benar-benar selesai */
  }
  return rx;
}

void spi1_write(const uint8_t *data, uint32_t len)
{
  for (uint32_t i = 0; i < len; i++) {
    (void)spi1_transfer(data[i]);
  }
}

void spi1_read(uint8_t *data, uint32_t len)
{
  for (uint32_t i = 0; i < len; i++) {
    data[i] = spi1_transfer(0x00U);
  }
}
