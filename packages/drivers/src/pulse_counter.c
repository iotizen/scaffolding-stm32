#include "pulse_counter.h"

#include "delay.h"
#include "gpio.h"
#include "rcc.h"
#include "stm32f1xx.h"

static volatile uint32_t s_overflow;
static uint32_t s_last_count;
static uint32_t s_last_ms;
static uint32_t s_pps;
static uint8_t s_has_sample;

void pulse_counter_init(void)
{
  /* PB4: input dengan pull-up internal (CNF=10, ODR=1).
   * Pull-up aktif -> input wajib <= VDD + 0,3 V (~3,6 V), bukan 5 V. */
  rcc_enable_gpio_clock(GPIO_B);
  gpio_configure(GPIO_B, 4U, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN);
  gpio_write(GPIO_B, 4U, 1); /* ODR=1 -> pull-up */

  /* Lepaskan PB4 dari NJTRST dan remap TIM3 ke PB4/PB5.
   * SWJ_CFG = 010 (JTAGDISABLE): JTAG-DP mati, SW-DP tetap aktif sehingga
   * flash/debug via SWD (PA13/PA14) tidak terganggu. Bit SWJ_CFG write-only
   * (read=0), ditulis sekaligus bersama TIM3_REMAP=partial (CH1=PB4, CH2=PB5). */
  rcc_enable_afio_clock();
  uint32_t mapr = AFIO->MAPR;
  mapr &= ~AFIO_MAPR_TIM3_REMAP_Msk;
  mapr &= ~AFIO_MAPR_SWJ_CFG_Msk;
  mapr |= AFIO_MAPR_TIM3_REMAP_PARTIALREMAP | AFIO_MAPR_SWJ_CFG_JTAGDISABLE;
  AFIO->MAPR = mapr;

  rcc_enable_tim3_clock();

  /* Matikan TIM3 & slave mode dulu sebelum mengubah TS/SMS (RM0008). */
  TIM3->CR1 = 0;
  TIM3->SMCR = 0;
  TIM3->DIER = 0; /* tidak ada interrupt per pulse */
  TIM3->PSC = 0;  /* 1 rising edge = 1 count */
  TIM3->ARR = 0xFFFFU;
  TIM3->CNT = 0;

  /* CC1S = 01: TI1 (PB4) menjadi sumber IC1.
   * IC1F = 1111: 8 sampel berturut-turut pada fCK_INT/32 (TIM3 = 72 MHz ->
   * 2,25 MHz, ~3,6 us) menolak bounce/glitch dari sensor open-collector/NPN.
   * CC1P = 0: rising edge; CC1E = 1: aktifkan jalur input TI1FP1. */
  TIM3->CCMR1 = (TIM3->CCMR1 & ~(TIM_CCMR1_CC1S | TIM_CCMR1_IC1F)) |
                TIM_CCMR1_CC1S_0 | TIM_CCMR1_IC1F;
  TIM3->CCER &= ~(TIM_CCER_CC1P | TIM_CCER_CC1E);
  TIM3->CCER |= TIM_CCER_CC1E;

  TIM3->SR = 0;

  /* TS = 101 (TI1FP1) saat SMS = 000, lalu SMS = 111 (External clock mode 1). */
  TIM3->SMCR = TIM_SMCR_TS_2 | TIM_SMCR_TS_0;
  TIM3->SMCR |= TIM_SMCR_SMS_0 | TIM_SMCR_SMS_1 | TIM_SMCR_SMS_2;

  s_overflow = 0U;
  s_last_count = 0U;
  s_last_ms = delay_millis();
  s_pps = 0U;
  s_has_sample = 0U;

  TIM3->CR1 = TIM_CR1_CEN;
}

void pulse_counter_poll(void)
{
  if ((TIM3->SR & TIM_SR_UIF) != 0U) {
    TIM3->SR &= ~TIM_SR_UIF;
    s_overflow++;
  }
}

static uint32_t read_pulse_count(void)
{
  pulse_counter_poll();
  uint32_t hi1 = s_overflow;
  uint16_t cnt = (uint16_t)TIM3->CNT;
  uint32_t hi2 = s_overflow;
  if (hi1 != hi2) {
    /* Overflow terjadi tepat saat membaca: ambil ulang CNT dengan hi terbaru. */
    cnt = (uint16_t)TIM3->CNT;
  }
  return (hi2 << 16) | (uint32_t)cnt;
}

uint32_t pulse_counter_get_total(void)
{
  return read_pulse_count();
}

uint32_t pulse_counter_get_pps(void)
{
  uint32_t now_ms = delay_millis();
  uint32_t count = read_pulse_count();

  if (s_has_sample == 0U) {
    s_last_count = count;
    s_last_ms = now_ms;
    s_has_sample = 1U;
    s_pps = 0U;
    return 0U;
  }

  uint32_t dt = now_ms - s_last_ms;
  if (dt >= 1000U) {
    uint64_t pps64 = ((uint64_t)(count - s_last_count) * 1000ULL) / (uint64_t)dt;
    s_pps = (pps64 > 0xFFFFFFFFULL) ? 0xFFFFFFFFUL : (uint32_t)pps64;
    s_last_count = count;
    s_last_ms = now_ms;
  }
  return s_pps;
}
