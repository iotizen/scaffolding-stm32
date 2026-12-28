#include "usart.h"

#include "gpio.h"
#include "rcc.h"
#include "stm32f1xx.h"

static void usart1_setup(uint32_t baudrate)
{
  rcc_enable_usart1_clock();

  USART1->CR1 = 0;
  USART1->CR2 = 0;
  USART1->CR3 = 0;

  /* BRR = PCLK2 / baudrate, oversampling 16 (nilai reset OVER8=0).
   * PCLK2 = SystemCoreClock karena APB2 prescaler /1 di rcc.c.
   * Contoh 72 MHz / 115200 = 625 = 0x271. */
  uint32_t pclk2 = rcc_get_system_clock_hz();
  USART1->BRR = (pclk2 + (baudrate / 2U)) / baudrate;

  /* 8 data bit, tanpa parity (M=0, PCE=0 adalah nilai reset), 1 stop bit,
   * transmitter + receiver aktif, lalu USART di-enable. */
  USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

void usart1_init(uint32_t baudrate)
{
  usart1_setup(baudrate);
}

void usart1_init_pb6_pb7(uint32_t baudrate)
{
  rcc_enable_afio_clock();
  rcc_enable_gpio_clock(GPIO_B);

  /* Remap USART1: TX PB6, RX PB7. Pin lama PA9/PA10 menjadi bebas. */
  AFIO->MAPR |= AFIO_MAPR_USART1_REMAP;
  gpio_configure(GPIO_B, 6, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_B, 7, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);

  usart1_setup(baudrate);
}

void usart1_enable_rx_irq(void)
{
  USART1->CR1 |= USART_CR1_RXNEIE;
  NVIC_ClearPendingIRQ(USART1_IRQn);
  NVIC_EnableIRQ(USART1_IRQn);
}

void usart1_putc(char c)
{
  while ((USART1->SR & USART_SR_TXE) == 0U) {
    /* tunggu transmit data register kosong */
  }
  USART1->DR = (uint8_t)c;
}

void usart1_write_buffer(const uint8_t *data, uint32_t len)
{
  for (uint32_t i = 0; i < len; i++) {
    usart1_putc((char)data[i]);
  }
  /* Tunggu byte terakhir benar-benar terkirim sebelum kembali. */
  while ((USART1->SR & USART_SR_TC) == 0U) {
    /* tunggu transmission complete */
  }
}

void usart1_write(const char *str)
{
  while (*str != '\0') {
    usart1_putc(*str);
    str++;
  }
  while ((USART1->SR & USART_SR_TC) == 0U) {
    /* tunggu transmission complete */
  }
}

void usart2_init(uint32_t baudrate)
{
  rcc_enable_usart2_clock();
  rcc_enable_gpio_clock(GPIO_A);

  gpio_configure(GPIO_A, 2, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_A, 3, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);

  USART2->CR1 = 0;
  USART2->CR2 = 0;
  USART2->CR3 = 0;

  /* PCLK1 = SystemCoreClock / 2 (APB1 prescaler /2 di rcc.c). */
  uint32_t pclk1 = rcc_get_system_clock_hz() / 2U;
  USART2->BRR = (pclk1 + (baudrate / 2U)) / baudrate;
  USART2->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

void usart2_putc(char c)
{
  while ((USART2->SR & USART_SR_TXE) == 0U) {
    /* tunggu transmit data register kosong */
  }
  USART2->DR = (uint8_t)c;
}

void usart2_write(const char *str)
{
  while (*str != '\0') {
    usart2_putc(*str);
    str++;
  }
  while ((USART2->SR & USART_SR_TC) == 0U) {
    /* tunggu transmission complete */
  }
}

void usart3_init(uint32_t baudrate)
{
  rcc_enable_usart3_clock();
  rcc_enable_gpio_clock(GPIO_B);

  gpio_configure(GPIO_B, 10, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_B, 11, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);

  USART3->CR1 = 0;
  USART3->CR2 = 0;
  USART3->CR3 = 0;

  /* PCLK1 = SystemCoreClock / 2 (APB1 prescaler /2 di rcc.c). */
  uint32_t pclk1 = rcc_get_system_clock_hz() / 2U;
  USART3->BRR = (pclk1 + (baudrate / 2U)) / baudrate;
  USART3->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

void usart3_enable_rx_irq(void)
{
  USART3->CR1 |= USART_CR1_RXNEIE;
  NVIC_ClearPendingIRQ(USART3_IRQn);
  NVIC_EnableIRQ(USART3_IRQn);
}

void usart3_putc(char c)
{
  while ((USART3->SR & USART_SR_TXE) == 0U) {
    /* tunggu transmit data register kosong */
  }
  USART3->DR = (uint8_t)c;
}

void usart3_write_buffer(const uint8_t *data, uint32_t len)
{
  for (uint32_t i = 0; i < len; i++) {
    usart3_putc((char)data[i]);
  }
  while ((USART3->SR & USART_SR_TC) == 0U) {
    /* tunggu transmission complete */
  }
}
