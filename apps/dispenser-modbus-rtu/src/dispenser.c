#include "delay.h"
#include "event.h"
#include "gpio.h"
#include "log_monitor.h"
#include "oled.h"
#include "pulse_counter.h"
#include "pwm_pb9.h"
#include "rcc.h"
#include "serial_log.h"
#include "stm32f1xx.h"
#include <stdint.h>

#define RC522_CS_PIN 4U
#define RC522_RST_PIN 0U
#define TTP223_PIN 14U
#define TTP223_PORT GPIO_B
#define RELAY_PORT GPIO_B
#define RELAY_PIN 13U
#define MODBUS_ID 1U
#define RFID_REGISTER 0U
#define RFID_DELETE_REGISTER 1U
#define TTP223_REGISTER 2U
#define RELAY_REGISTER 3U
#define MOTOR_REGISTER 4U
#define FLOW_REGISTER 5U

#define RC522_COMMAND 0x01U
#define RC522_COM_IRQ 0x04U
#define RC522_DIV_IRQ 0x05U
#define RC522_ERROR 0x06U
#define RC522_FIFO_DATA 0x09U
#define RC522_FIFO_LEVEL 0x0AU
#define RC522_BIT_FRAMING 0x0DU
#define RC522_MODE 0x11U
#define RC522_TX_CONTROL 0x14U
#define RC522_TX_ASK 0x15U
#define RC522_VERSION 0x37U
#define PICC_CMD_REQA 0x26U
#define PICC_CMD_SEL_CL1 0x93U
#define PICC_CMD_HLTA 0x50U
#define PCD_TRANSCEIVE 0x0CU
#define RC522_HLTA_TIMEOUT_MS 2U
#define RC522_TRANSCEIVE_TIMEOUT_MS 25U
#define RFID_LOST_CONFIRMATIONS 3U

static const uint8_t picc_hlta[4] = {PICC_CMD_HLTA, 0x00U, 0x57U, 0xCDU};

static void spi1_init(void)
{
  gpio_clock_enable(GPIO_A);
  gpio_configure(GPIO_A, 5, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_A, 6, GPIO_MODE_INPUT, GPIO_CNF_OPEN_DRAIN);
  gpio_configure(GPIO_A, 7, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_A, RC522_CS_PIN, GPIO_MODE_OUT_50MHZ, GPIO_CNF_PUSH_PULL);
  gpio_configure(GPIO_A, RC522_RST_PIN, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_A, RC522_CS_PIN, 1);
  gpio_write(GPIO_A, RC522_RST_PIN, 1);
  RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
  SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_BR_1 | SPI_CR1_BR_0 | SPI_CR1_SSM | SPI_CR1_SSI;
  SPI1->CR1 |= SPI_CR1_SPE;
}

static uint8_t spi1_transfer(uint8_t value)
{
  while (!(SPI1->SR & SPI_SR_TXE)) {}
  *(__IO uint8_t *)&SPI1->DR = value;
  while (!(SPI1->SR & SPI_SR_RXNE)) {}
  return *(__IO uint8_t *)&SPI1->DR;
}

static void rc522_write(uint8_t reg, uint8_t value)
{
  gpio_write(GPIO_A, RC522_CS_PIN, 0);
  spi1_transfer((uint8_t)((reg << 1) & 0x7E));
  spi1_transfer(value);
  gpio_write(GPIO_A, RC522_CS_PIN, 1);
}

static uint8_t rc522_read(uint8_t reg)
{
  uint8_t value;
  gpio_write(GPIO_A, RC522_CS_PIN, 0);
  spi1_transfer((uint8_t)(((reg << 1) & 0x7E) | 0x80));
  value = spi1_transfer(0);
  gpio_write(GPIO_A, RC522_CS_PIN, 1);
  return value;
}

static uint32_t rfid_register;
static uint32_t last_uid;
static int card_present;
static uint8_t missed_reads;
static uint16_t flow_pps;

#define PPS_ALPHA_SHIFT 2U
#define PPS_Q8_SHIFT    8U
#define PPS_Q8_MAX_RAW  0x00FFFFFFUL

static uint32_t s_ema_q8;
static uint8_t s_ema_ready;

typedef enum {
  RFID_WAIT_NEXT = 0,
  RFID_WAIT_REQA,
  RFID_WAIT_SELECT,
  RFID_WAIT_HLTA
} rfid_state_t;

static rfid_state_t rfid_state;
static uint32_t rfid_deadline_ms;
static uint32_t rfid_next_ms;

#define RFID_IDLE_POLL_MS 100U

static void rfid_card_lost(void)
{
  if (missed_reads < RFID_LOST_CONFIRMATIONS) missed_reads++;
  if (missed_reads >= RFID_LOST_CONFIRMATIONS) {
    if (card_present) oled_status("RFID", "NO CARD");
    card_present = 0;
  }
}

static int rc522_time_due(uint32_t now, uint32_t at)
{
  return ((int32_t)(now - at) >= 0) ? 1 : 0;
}

static void rc522_transceive_cleanup(void)
{
  rc522_write(RC522_COMMAND, 0);
  rc522_write(RC522_BIT_FRAMING, (uint8_t)(rc522_read(RC522_BIT_FRAMING) & 0x7FU));
  rc522_write(RC522_COM_IRQ, 0x7F);
  rc522_write(RC522_FIFO_LEVEL, 0x80);
}

static void rc522_transceive_begin(const uint8_t *send, uint8_t send_length, uint8_t bit_framing)
{
  rc522_write(RC522_COMMAND, 0);
  rc522_write(RC522_COM_IRQ, 0x7F);
  rc522_write(RC522_FIFO_LEVEL, 0x80);
  for (uint8_t i = 0; i < send_length; i++) rc522_write(RC522_FIFO_DATA, send[i]);
  rc522_write(RC522_COMMAND, PCD_TRANSCEIVE);
  rc522_write(RC522_BIT_FRAMING, (uint8_t)(bit_framing | 0x80U));
}

static int rc522_read_response(uint8_t *receive, uint8_t *receive_length)
{
  rc522_write(RC522_BIT_FRAMING, (uint8_t)(rc522_read(RC522_BIT_FRAMING) & 0x7FU));
  uint8_t error = rc522_read(RC522_ERROR);
  if ((error & 0x1BU) != 0U) {
    rc522_transceive_cleanup();
    return 0;
  }
  uint8_t count = (uint8_t)(rc522_read(RC522_FIFO_LEVEL) & 0x7FU);
  if (count == 0U) {
    rc522_transceive_cleanup();
    return 0;
  }
  if (count > *receive_length) count = *receive_length;
  for (uint8_t i = 0; i < count; i++) receive[i] = rc522_read(RC522_FIFO_DATA);
  *receive_length = count;
  return 1;
}

static void rfid_attempt_done(int card_lost, uint32_t now)
{
  if (card_lost) rfid_card_lost();
  rfid_state = RFID_WAIT_NEXT;
  rfid_next_ms = now + RFID_IDLE_POLL_MS;
}

static void rfid_start_reqa(uint32_t now)
{
  static const uint8_t request = PICC_CMD_REQA;
  rc522_transceive_begin(&request, 1U, 0x07U);
  rfid_deadline_ms = now + RC522_TRANSCEIVE_TIMEOUT_MS;
  rfid_state = RFID_WAIT_REQA;
}

static void rfid_handle_card(const uint8_t *response)
{
  uint32_t uid = ((uint32_t)response[0] << 24) | ((uint32_t)response[1] << 16) |
                 ((uint32_t)response[2] << 8) | response[3];
  missed_reads = 0;
  if (!card_present || uid != last_uid) {
    rfid_register = uid;
    last_uid = uid;
    card_present = 1;
    LOG_INFO("rfid: uid=%08x diterima", rfid_register);
    oled_uid(rfid_register);
  } else {
    LOG_INFO("rfid: uid=%08x ditolak, kartu masih aktif", uid);
  }
}

static void rfid_poll(void)
{
  uint32_t now = delay_millis();
  uint8_t irq;

  switch (rfid_state) {
    case RFID_WAIT_NEXT:
      if (rc522_time_due(now, rfid_next_ms)) rfid_start_reqa(now);
      break;

    case RFID_WAIT_REQA:
      irq = rc522_read(RC522_COM_IRQ);
      if ((irq & 0x30U) != 0U) {
        uint8_t atqa[2];
        uint8_t atqa_length = sizeof(atqa);
        if (!rc522_read_response(atqa, &atqa_length) || atqa_length < 2U) {
          rfid_attempt_done(1, now);
          break;
        }
        static const uint8_t select[2] = {PICC_CMD_SEL_CL1, 0x20U};
        rc522_transceive_begin(select, 2U, 0U);
        rfid_deadline_ms = now + RC522_TRANSCEIVE_TIMEOUT_MS;
        rfid_state = RFID_WAIT_SELECT;
      } else if (((irq & 0x01U) != 0U) || rc522_time_due(now, rfid_deadline_ms)) {
        rc522_transceive_cleanup();
        rfid_attempt_done(1, now);
      }
      break;

    case RFID_WAIT_SELECT:
      irq = rc522_read(RC522_COM_IRQ);
      if ((irq & 0x30U) != 0U) {
        uint8_t response[5];
        uint8_t response_length = sizeof(response);
        if (!rc522_read_response(response, &response_length) || response_length < 5U) {
          rfid_attempt_done(0, now);
          break;
        }
        rfid_handle_card(response);
        rc522_transceive_begin(picc_hlta, (uint8_t)sizeof(picc_hlta), 0U);
        rfid_deadline_ms = now + RC522_HLTA_TIMEOUT_MS;
        rfid_state = RFID_WAIT_HLTA;
      } else if (((irq & 0x01U) != 0U) || rc522_time_due(now, rfid_deadline_ms)) {
        rc522_transceive_cleanup();
        rfid_attempt_done(0, now);
      }
      break;

    case RFID_WAIT_HLTA:
      irq = rc522_read(RC522_COM_IRQ);
      if (((irq & 0x31U) != 0U) || rc522_time_due(now, rfid_deadline_ms)) {
        rc522_transceive_cleanup();
        rfid_attempt_done(0, now);
      }
      break;

    default:
      rc522_transceive_cleanup();
      rfid_attempt_done(0, now);
      break;
  }
}

static void rc522_init(void)
{
  gpio_write(GPIO_A, RC522_RST_PIN, 0);
  delay_ms(5);
  gpio_write(GPIO_A, RC522_RST_PIN, 1);
  delay_ms(50);
  rc522_write(RC522_COMMAND, 0x0F);
  delay_ms(50);
  rc522_write(0x2A, 0x8D);
  rc522_write(0x2B, 0x3E);
  rc522_write(0x2D, 30);
  rc522_write(0x2C, 0);
  rc522_write(RC522_TX_ASK, 0x40);
  rc522_write(RC522_MODE, 0x3D);
  rc522_write(RC522_TX_CONTROL, (uint8_t)(rc522_read(RC522_TX_CONTROL) | 0x03));
  rfid_state = RFID_WAIT_NEXT;
  rfid_next_ms = delay_millis();
}

#define USART1_RX_RING_SIZE 64U
static volatile uint8_t usart1_rx_byte[USART1_RX_RING_SIZE];
static volatile uint32_t usart1_rx_ms[USART1_RX_RING_SIZE];
static volatile uint32_t usart1_rx_head;
static volatile uint32_t usart1_rx_tail;
static volatile uint32_t usart1_ore_count;

void USART1_IRQHandler(void)
{
  if (USART1->SR & USART_SR_ORE) usart1_ore_count++;
  if (USART1->SR & USART_SR_RXNE) {
    uint8_t byte = (uint8_t)USART1->DR;
    uint32_t next = usart1_rx_head + 1U;
    if ((next - usart1_rx_tail) < USART1_RX_RING_SIZE) {
      uint32_t slot = usart1_rx_head & (USART1_RX_RING_SIZE - 1U);
      usart1_rx_byte[slot] = byte;
      usart1_rx_ms[slot] = delay_millis();
      usart1_rx_head = next;
      event_post(EV_MODBUS_RX);
    }
  }
}

static void usart1_init(void)
{
  gpio_clock_enable(GPIO_A);
  gpio_configure(GPIO_A, 9, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_A, 10, GPIO_MODE_INPUT, GPIO_CNF_OPEN_DRAIN);
  RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
  USART1->BRR = 72000000U / 115200U;
  USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE | USART_CR1_RXNEIE;
  NVIC_EnableIRQ(USART1_IRQn);
}

static int usart1_read(uint8_t *value, uint32_t *rx_ms)
{
  if (usart1_rx_tail == usart1_rx_head) return 0;
  uint32_t slot = usart1_rx_tail & (USART1_RX_RING_SIZE - 1U);
  *value = usart1_rx_byte[slot];
  *rx_ms = usart1_rx_ms[slot];
  usart1_rx_tail++;
  return 1;
}

static void usart1_write(uint8_t value)
{
  while (!(USART1->SR & USART_SR_TXE)) {}
  USART1->DR = value;
}

static uint16_t modbus_crc(const uint8_t *data, uint8_t length)
{
  uint16_t crc = 0xFFFF;
  for (uint8_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) crc = (crc & 1U) ? (crc >> 1) ^ 0xA001U : crc >> 1;
  }
  return crc;
}

#define MODBUS_FRAME_TIMEOUT_MS 5U
#define MODBUS_EXC_ILLEGAL_FUNCTION 1U
#define MODBUS_EXC_ILLEGAL_ADDRESS 2U
#define MODBUS_EXC_ILLEGAL_VALUE 3U

static void modbus_send_exception(uint8_t function, uint8_t code)
{
  uint8_t response[5] = {MODBUS_ID, (uint8_t)(function | 0x80U), code, 0, 0};
  uint16_t crc = modbus_crc(response, 3);
  response[3] = (uint8_t)crc;
  response[4] = (uint8_t)(crc >> 8);
  for (uint8_t i = 0; i < 5; i++) usart1_write(response[i]);
  LOG_WARN("modbus: exception fc=%u code=%u", function, code);
}

static void modbus_send_register(uint8_t function, uint16_t value)
{
  uint8_t response[7] = {MODBUS_ID, function, 2, (uint8_t)(value >> 8), (uint8_t)value, 0, 0};
  uint16_t response_crc = modbus_crc(response, 5);
  response[5] = (uint8_t)response_crc;
  response[6] = (uint8_t)(response_crc >> 8);
  for (uint8_t i = 0; i < 7; i++) usart1_write(response[i]);
}

static void modbus_handle_frame(const uint8_t *frame)
{
  uint16_t crc = modbus_crc(frame, 6);
  if (frame[6] != (uint8_t)crc || frame[7] != (uint8_t)(crc >> 8)) {
    LOG_WARN("modbus: CRC error, frame dibuang");
    return;
  }

  uint8_t function = frame[1];
  uint16_t address = (uint16_t)(((uint16_t)frame[2] << 8) | frame[3]);
  uint16_t value = (uint16_t)(((uint16_t)frame[4] << 8) | frame[5]);
  LOG_INFO("modbus: fc=%u addr=%u val=%u", function, address, value);

  if (function == 3) {
    if (address == RFID_REGISTER && value == 2) {
      uint8_t response[9] = {MODBUS_ID, 3, 4, (uint8_t)(rfid_register >> 24), (uint8_t)(rfid_register >> 16), (uint8_t)(rfid_register >> 8), (uint8_t)rfid_register, 0, 0};
      uint16_t response_crc = modbus_crc(response, 7);
      response[7] = (uint8_t)response_crc;
      response[8] = (uint8_t)(response_crc >> 8);
      for (uint8_t i = 0; i < 9; i++) usart1_write(response[i]);
    } else if (address == TTP223_REGISTER && value == 1) {
      modbus_send_register(3, (uint16_t)(gpio_read(TTP223_PORT, TTP223_PIN) != 0));
    } else if (address == RELAY_REGISTER && value == 1) {
      modbus_send_register(3, (uint16_t)(gpio_read(RELAY_PORT, RELAY_PIN) != 0));
    } else if (address == MOTOR_REGISTER && value == 1) {
      modbus_send_register(3, (uint16_t)pwm_pb9_get_duty());
    } else if (address == FLOW_REGISTER && value == 1) {
      modbus_send_register(3, flow_pps);
    } else {
      int known = address == RFID_REGISTER || address == TTP223_REGISTER ||
                  address == RELAY_REGISTER || address == MOTOR_REGISTER ||
                  address == FLOW_REGISTER;
      modbus_send_exception(function, known ? MODBUS_EXC_ILLEGAL_VALUE : MODBUS_EXC_ILLEGAL_ADDRESS);
    }
  } else if (function == 6) {
    if (address == RELAY_REGISTER) {
      if (value > 1) {
        modbus_send_exception(function, MODBUS_EXC_ILLEGAL_VALUE);
      } else {
        gpio_write(RELAY_PORT, RELAY_PIN, value != 0 ? 1 : 0);
        for (uint8_t i = 0; i < 8; i++) usart1_write(frame[i]);
      }
    } else if (address == MOTOR_REGISTER) {
      if (value > 100U) {
        modbus_send_exception(function, MODBUS_EXC_ILLEGAL_VALUE);
      } else {
        pwm_pb9_set_duty((uint8_t)value);
        for (uint8_t i = 0; i < 8; i++) usart1_write(frame[i]);
      }
    } else if (address == RFID_DELETE_REGISTER) {
      if (value == 0) {
        modbus_send_exception(function, MODBUS_EXC_ILLEGAL_VALUE);
      } else {
        rfid_register = 0;
        oled_status("RFID", "DELETED");
        for (uint8_t i = 0; i < 8; i++) usart1_write(frame[i]);
      }
    } else {
      modbus_send_exception(function, MODBUS_EXC_ILLEGAL_ADDRESS);
    }
  } else {
    modbus_send_exception(function, MODBUS_EXC_ILLEGAL_FUNCTION);
  }
}

static void modbus_poll(void)
{
  static uint8_t frame[8];
  static uint8_t count;
  static uint32_t last_byte_ms;
  uint8_t byte;
  uint32_t byte_ms;

  while (usart1_read(&byte, &byte_ms)) {
    if (count > 0 && (byte_ms - last_byte_ms) >= MODBUS_FRAME_TIMEOUT_MS) count = 0;
    if (count == 0 && byte != MODBUS_ID) continue;
    frame[count++] = byte;
    last_byte_ms = byte_ms;
    if (count == 8) {
      modbus_handle_frame(frame);
      count = 0;
    }
  }

  if (count > 0 && (delay_millis() - last_byte_ms) >= MODBUS_FRAME_TIMEOUT_MS) count = 0;
}

static void on_modbus_rx(event_id_t ev)
{
  (void)ev;
  modbus_poll();
}

static void on_pulse_poll(event_id_t ev)
{
  (void)ev;
  pulse_counter_poll();
}

static void on_pulse_sample(event_id_t ev)
{
  (void)ev;
  uint32_t pps = pulse_counter_get_pps();
  uint32_t raw_pps = (pps > 0xFFFFUL) ? 0xFFFFU : pps;

  /* Jika raw_pps 0 dan sudah lama tidak ada pulsa, percepat peluruhan ke 0 */
  if (raw_pps == 0U) {
    if (s_ema_q8 > 0U) {
      s_ema_q8 = (s_ema_q8 > (1U << (PPS_Q8_SHIFT - 1U))) ? (s_ema_q8 - (1U << (PPS_Q8_SHIFT - 1U))) : 0U;
    }
  }

  if (raw_pps > PPS_Q8_MAX_RAW) {
    raw_pps = PPS_Q8_MAX_RAW;
  }
  uint32_t raw_q8 = raw_pps << PPS_Q8_SHIFT;

  uint32_t smooth_pps;
  if (s_ema_ready == 0U) {
    s_ema_q8 = raw_q8;
    s_ema_ready = 1U;
    smooth_pps = raw_pps;
  } else {
    if (raw_q8 >= s_ema_q8) {
      s_ema_q8 += (raw_q8 - s_ema_q8) >> PPS_ALPHA_SHIFT;
    } else {
      s_ema_q8 -= (s_ema_q8 - raw_q8) >> PPS_ALPHA_SHIFT;
    }
    smooth_pps = (s_ema_q8 + (1U << (PPS_Q8_SHIFT - 1U))) >> PPS_Q8_SHIFT;
  }

  flow_pps = (smooth_pps > 0xFFFFUL) ? 0xFFFFU : (uint16_t)smooth_pps;

  LOG_INFO("flow: raw=%u smoothed=%u duty=%u", (unsigned int)raw_pps,
           (unsigned int)flow_pps, (unsigned int)pwm_pb9_get_duty());
  LOG_I("[SER2] Flow Raw: %u, Smoothed (Q8 EMA): %u, Duty: %u%%", (unsigned int)raw_pps,
        (unsigned int)flow_pps, (unsigned int)pwm_pb9_get_duty());
}

int main(void)
{
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();
  gpio_clock_enable(RELAY_PORT);
  gpio_clock_enable(TTP223_PORT);
  gpio_write(RELAY_PORT, RELAY_PIN, 0);
  gpio_configure(RELAY_PORT, RELAY_PIN, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_configure(TTP223_PORT, TTP223_PIN, GPIO_MODE_INPUT, GPIO_CNF_OPEN_DRAIN);
  pwm_pb9_init();
  pulse_counter_init();
  (void)pulse_counter_get_pps();
  delay_ms(10);
  log_init();
  oled_init();
  LOG_INFO("main: mulai, clock 72 MHz");
  spi1_init();
  LOG_INFO("main: SPI1 siap");
  rc522_init();
  event_init();
  event_subscribe(EV_MODBUS_RX, on_modbus_rx);
  event_subscribe(EV_PULSE_POLL, on_pulse_poll);
  event_subscribe(EV_PULSE_SAMPLE, on_pulse_sample);
  usart1_init();
  serial_log_init(115200U, SERIAL_LOG_PIN_A3, SERIAL_LOG_PIN_A2);
  event_sched_every(EV_PULSE_POLL, 10U);
  event_sched_every(EV_PULSE_SAMPLE, 1000U);
  LOG_INFO("main: USART1 (Modbus) 115200 siap, loop event-driven jalan");
  for (;;) {
    pulse_counter_poll();
    event_sched_run();
    event_dispatch();
    rfid_poll();
    if (event_any_pending() == 0) __WFI();
  }
}
