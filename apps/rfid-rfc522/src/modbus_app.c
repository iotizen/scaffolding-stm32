#include "modbus_app.h"

#include <stddef.h>

#include "event.h"
#include "modbus_rtu.h"
#include "pwm_pb9.h"
#include "rs485.h"
#include "usart.h"

#define MODBUS_BAUDRATE 115200UL
#define MODBUS_DEFAULT_ADDR 1U
#define RS485_DE_PORT GPIO_B
/* Modul RS485 auto-direction: arah bus diatur otomatis, PB12 tidak dipakai. */
#define RS485_DE_PIN RS485_DE_NONE

static rc522_card_t s_card;
static volatile uint16_t s_status;
static volatile uint16_t s_event_counter;
static uint8_t s_version;
static uint16_t s_pps;

/* Callback ISR TIM2: hanya posting event; frame diproses di main loop. */
static void modbus_frame_ready_isr(void)
{
  event_post(EV_MODBUS_FRAME);
}

static int read_holding(uint16_t start, uint16_t qty, uint16_t *out)
{
  if (out == NULL || (uint32_t)start + qty > MODBUS_APP_REG_COUNT) {
    return 0;
  }

  /* Semua nilai berasal dari snapshot; TIDAK ada akses SPI di sini supaya
   * handler Modbus tidak pernah ikut menunggu modul RFID. */
  for (uint16_t i = 0; i < qty; i++) {
    uint16_t reg = (uint16_t)(start + i);
    switch (reg) {
      case 0:
        out[i] = s_status;
        break;
      case 1:
      case 2:
      case 3:
      case 4:
      case 5: {
        uint8_t idx = (uint8_t)((reg - 1U) * 2U);
        out[i] = (uint16_t)(((uint16_t)s_card.uid[idx] << 8) |
                            (uint16_t)s_card.uid[idx + 1U]);
        break;
      }
      case 6:
        out[i] = s_card.uid_len;
        break;
      case 7:
        out[i] = s_card.sak;
        break;
      case 8:
        out[i] = s_event_counter;
        break;
      case 9:
        out[i] = s_version;
        break;
      case 10:
        out[i] = 0U; /* write-only control */
        break;
      case 11:
        out[i] = modbus_rtu_get_address();
        break;
      case 12:
        out[i] = s_pps;
        break;
      case 13:
        out[i] = pwm_pb9_get_duty();
        break;
      default:
        return 0;
    }
  }
  return 1;
}

static int write_holding(uint16_t start, uint16_t qty, const uint16_t *in)
{
  if (in == NULL || (uint32_t)start + qty > MODBUS_APP_REG_COUNT) {
    return 0;
  }

  for (uint16_t i = 0; i < qty; i++) {
    uint16_t reg = (uint16_t)(start + i);
    switch (reg) {
      case 8:
        if (in[i] == 0U) {
          s_event_counter = 0U;
        }
        break;
      case 10:
        if ((in[i] & 0x01U) != 0U) {
          /* Re-init modul dijalankan FSM secara async; handler Modbus cukup
           * minta lewat event dan langsung membalas. */
          event_post(EV_RC522_REINIT_REQ);
        }
        if ((in[i] & 0x02U) != 0U) {
          s_card.uid_len = 0;
          s_status = 0U;
        }
        break;
      case 11:
        if (in[i] >= 1U && in[i] <= 247U) {
          modbus_rtu_set_address((uint8_t)in[i]);
        }
        break;
      case 13:
        /* Duty PWM PB9 dalam persen; >100 diabaikan (duty tetap),
         * sama seperti alamat slave invalid di HR 11. */
        if (in[i] <= 100U) {
          pwm_pb9_set_duty((uint8_t)in[i]);
        }
        break;
      default:
        return 0; /* register read-only */
    }
  }
  return 1;
}

void modbus_app_init(void)
{
  rs485_config_t cfg = {RS485_DE_PORT, RS485_DE_PIN};

  s_card.uid_len = 0;
  s_status = 0U;
  s_event_counter = 0U;
  s_version = 0U;
  s_pps = 0U;

  /* USART3 PB10(TX)/PB11(RX) untuk RS485 auto-direction (tanpa DE).
   * USART1 PA9/PA10 tetap dipakai sebagai log debug. */
  usart3_init(MODBUS_BAUDRATE);
  rs485_init(cfg, MODBUS_BAUDRATE, RS485_UART_USART3);
  /* Pasang callback sebelum RX IRQ/TIM2 diaktifkan di modbus_rtu_init(). */
  modbus_rtu_set_frame_callback(modbus_frame_ready_isr);
  modbus_rtu_init(MODBUS_DEFAULT_ADDR, MODBUS_BAUDRATE,
                  read_holding, write_holding);
}

void modbus_app_on_card(const rc522_card_t *card)
{
  if (card == NULL) {
    return;
  }
  s_card = *card;
  s_status = 1U;
  s_event_counter++;
}

void modbus_app_set_version(uint8_t version)
{
  s_version = version;
}

void modbus_app_set_pps(uint16_t pps)
{
  s_pps = pps;
}

void modbus_app_poll(void)
{
  modbus_rtu_poll();
}
