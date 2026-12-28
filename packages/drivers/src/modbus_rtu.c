#include "modbus_rtu.h"

#include <stddef.h>

#include "rcc.h"
#include "rs485.h"
#include "stm32f1xx.h"
#include "usart.h"

static uint8_t s_frame[MODBUS_MAX_FRAME];
static volatile uint16_t s_rx_len;
static uint16_t s_frame_len;
static volatile uint8_t s_frame_ready;

static uint8_t s_address;
static uint32_t s_idle_us;
static modbus_read_regs_cb s_read_cb;
static modbus_write_regs_cb s_write_cb;
static volatile modbus_frame_ready_cb s_frame_cb;

uint16_t modbus_crc16(const uint8_t *data, uint32_t len)
{
  uint16_t crc = 0xFFFFU;
  for (uint32_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t b = 0; b < 8U; b++) {
      if ((crc & 1U) != 0U) {
        crc = (uint16_t)((crc >> 1) ^ 0xA001U);
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}

static void tim2_restart(void)
{
  TIM2->CR1 = 0;
  TIM2->CNT = 0;
  TIM2->ARR = s_idle_us;
  TIM2->SR = 0;
  TIM2->EGR = TIM_EGR_UG;
  TIM2->CR1 = TIM_CR1_CEN | TIM_CR1_OPM;
}

static void reply_frame(uint8_t *frame, uint32_t len)
{
  uint16_t crc = modbus_crc16(frame, len);
  frame[len] = (uint8_t)(crc & 0xFFU);
  frame[len + 1U] = (uint8_t)(crc >> 8);

  rs485_tx_enable();
  usart3_write_buffer(frame, len + 2U);
  rs485_tx_disable();
}

static void reply_exception(uint8_t function, uint8_t code)
{
  uint8_t frame[5];
  frame[0] = s_address;
  frame[1] = (uint8_t)(function | 0x80U);
  frame[2] = code;
  reply_frame(frame, 3U);
}

void USART3_IRQHandler(void)
{
  uint32_t sr = USART3->SR;
  if ((sr & (USART_SR_RXNE | USART_SR_ORE)) != 0U) {
    uint8_t byte = (uint8_t)USART3->DR; /* baca DR membersihkan RXNE/ORE */
    if ((sr & USART_SR_ORE) != 0U) {
      s_rx_len = 0; /* data hilang, buang frame yang tidak lengkap */
    } else if (s_rx_len < MODBUS_MAX_FRAME) {
      s_frame[s_rx_len++] = byte;
      tim2_restart();
    } else {
      s_rx_len = 0;
    }
  }
}

void TIM2_IRQHandler(void)
{
  if ((TIM2->SR & TIM_SR_UIF) != 0U) {
    TIM2->SR &= ~TIM_SR_UIF;
    TIM2->CR1 = 0;
    /* Tahan RX sampai frame selesai diproses di modbus_rtu_poll(). */
    USART3->CR1 &= ~USART_CR1_RXNEIE;
    if (s_rx_len >= 8U) {
      s_frame_len = s_rx_len;
      s_frame_ready = 1U;
      modbus_frame_ready_cb cb = s_frame_cb;
      if (cb != NULL) {
        cb();
      }
    } else {
      /* Frame terlalu pendek/noise: langsung aktifkan RX lagi agar
       * interrupt tidak pernah mati permanen. */
      USART3->CR1 |= USART_CR1_RXNEIE;
    }
    s_rx_len = 0;
  }
}

static void handle_frame(void)
{
  uint16_t crc = (uint16_t)s_frame[s_frame_len - 2U] |
                 ((uint16_t)s_frame[s_frame_len - 1U] << 8);
  if (modbus_crc16(s_frame, s_frame_len - 2U) != crc) {
    return; /* CRC salah: abaikan tanpa balasan */
  }

  uint8_t addr = s_frame[0];
  uint8_t func = s_frame[1];
  int broadcast = (addr == 0U);
  if (!broadcast && addr != s_address) {
    return; /* bukan untuk slave ini */
  }

  if (func == 0x03U) {
    if (s_frame_len != 8U) {
      return;
    }
    uint16_t start = (uint16_t)(((uint16_t)s_frame[2] << 8) | s_frame[3]);
    uint16_t qty = (uint16_t)(((uint16_t)s_frame[4] << 8) | s_frame[5]);
    if (qty == 0U || qty > 125U) {
      reply_exception(func, 0x03U);
      return;
    }
    uint16_t regs[125];
    if (s_read_cb == NULL || !s_read_cb(start, qty, regs)) {
      reply_exception(func, 0x02U);
      return;
    }
    uint8_t out[256];
    out[0] = s_address;
    out[1] = func;
    out[2] = (uint8_t)(qty * 2U);
    for (uint16_t i = 0; i < qty; i++) {
      out[3U + (i * 2U)] = (uint8_t)(regs[i] >> 8);
      out[4U + (i * 2U)] = (uint8_t)(regs[i] & 0xFFU);
    }
    reply_frame(out, 3U + ((uint32_t)qty * 2U));
  } else if (func == 0x06U) {
    if (s_frame_len != 8U) {
      return;
    }
    uint16_t start = (uint16_t)(((uint16_t)s_frame[2] << 8) | s_frame[3]);
    uint16_t value = (uint16_t)(((uint16_t)s_frame[4] << 8) | s_frame[5]);
    if (s_write_cb == NULL || !s_write_cb(start, 1U, &value)) {
      if (!broadcast) {
        reply_exception(func, 0x02U);
      }
      return;
    }
    if (!broadcast) {
      uint8_t out[8];
      for (uint8_t i = 0; i < 6U; i++) {
        out[i] = s_frame[i];
      }
      out[0] = s_address;
      reply_frame(out, 6U);
    }
  } else if (func == 0x10U) {
    if (s_frame_len < 9U) {
      return;
    }
    uint16_t start = (uint16_t)(((uint16_t)s_frame[2] << 8) | s_frame[3]);
    uint16_t qty = (uint16_t)(((uint16_t)s_frame[4] << 8) | s_frame[5]);
    uint8_t bytecount = s_frame[6];
    if (qty == 0U || qty > 123U || bytecount != (uint8_t)(qty * 2U) ||
        s_frame_len != (uint32_t)(7U + bytecount + 2U)) {
      if (!broadcast) {
        reply_exception(func, 0x03U);
      }
      return;
    }
    uint16_t regs[123];
    for (uint16_t i = 0; i < qty; i++) {
      regs[i] = (uint16_t)(((uint16_t)s_frame[7U + (i * 2U)] << 8) |
                            s_frame[8U + (i * 2U)]);
    }
    if (s_write_cb == NULL || !s_write_cb(start, qty, regs)) {
      if (!broadcast) {
        reply_exception(func, 0x02U);
      }
      return;
    }
    if (!broadcast) {
      uint8_t out[8];
      out[0] = s_address;
      out[1] = func;
      out[2] = s_frame[2];
      out[3] = s_frame[3];
      out[4] = s_frame[4];
      out[5] = s_frame[5];
      reply_frame(out, 6U);
    }
  } else {
    if (!broadcast) {
      reply_exception(func, 0x01U); /* Illegal Function */
    }
  }
}

void modbus_rtu_poll(void)
{
  if (!s_frame_ready) {
    return;
  }
  s_frame_ready = 0U;
  handle_frame();
  USART3->CR1 |= USART_CR1_RXNEIE;
}

void modbus_rtu_set_frame_callback(modbus_frame_ready_cb cb)
{
  s_frame_cb = cb;
}

void modbus_rtu_set_address(uint8_t address)
{
  s_address = address;
}

uint8_t modbus_rtu_get_address(void)
{
  return s_address;
}

void modbus_rtu_init(uint8_t address, uint32_t baudrate,
                     modbus_read_regs_cb read_cb,
                     modbus_write_regs_cb write_cb)
{
  s_address = address;
  s_read_cb = read_cb;
  s_write_cb = write_cb;
  s_rx_len = 0;
  s_frame_len = 0;
  s_frame_ready = 0U;

  /* 3,5 karakter × 11 bit = 38,5 bit; TIM2 tick 1 us (PSC = 72-1 pada 72 MHz). */
  s_idle_us = (38500000UL + (baudrate / 2U)) / baudrate;
  if (s_idle_us > 65000UL) {
    s_idle_us = 65000UL;
  }

  rcc_enable_tim2_clock();
  TIM2->CR1 = 0;
  TIM2->PSC = (rcc_get_system_clock_hz() / 1000000UL) - 1U;
  TIM2->DIER = TIM_DIER_UIE;
  NVIC_ClearPendingIRQ(TIM2_IRQn);
  NVIC_EnableIRQ(TIM2_IRQn);

  usart3_enable_rx_irq();
}
