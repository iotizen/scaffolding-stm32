#include "rs485.h"

#include "delay.h"
#include "rcc.h"
#include "stm32f1xx.h"
#include "usart.h"

static rs485_config_t s_rs485;
static uint32_t s_char_time_us;
static rs485_uart_t s_uart;

void rs485_init(rs485_config_t cfg, uint32_t baudrate, rs485_uart_t uart)
{
  s_rs485 = cfg;
  s_uart = uart;
  /* 11 bit per karakter (1 start + 8 data + 1 parity + 1 stop). */
  s_char_time_us = (11000000UL + (baudrate / 2U)) / baudrate;

  if (cfg.de_pin != RS485_DE_NONE) {
    rcc_enable_gpio_clock(cfg.de_port);
    gpio_write(cfg.de_port, cfg.de_pin, 0);
    gpio_configure(cfg.de_port, cfg.de_pin, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  }
}

void rs485_tx_enable(void)
{
  if (s_rs485.de_pin == RS485_DE_NONE) {
    return; /* arah bus diatur otomatis oleh modul/transceiver */
  }
  gpio_write(s_rs485.de_port, s_rs485.de_pin, 1);
  delay_us(s_char_time_us);
}

void rs485_tx_disable(void)
{
  if (s_uart == RS485_UART_USART3) {
    while ((USART3->SR & USART_SR_TC) == 0U) {
      /* tunggu transmission complete sebelum transaksi dianggap selesai */
    }
  } else {
    while ((USART1->SR & USART_SR_TC) == 0U) {
      /* tunggu transmission complete sebelum transaksi dianggap selesai */
    }
  }

  if (s_rs485.de_pin == RS485_DE_NONE) {
    return;
  }
  gpio_write(s_rs485.de_port, s_rs485.de_pin, 0);
}
