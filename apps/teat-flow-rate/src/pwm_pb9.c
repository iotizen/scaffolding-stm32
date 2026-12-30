#include "pwm_pb9.h"

#include "gpio.h"
#include "rcc.h"
#include "stm32f1xx.h"

/* Clock timer TIM4: SYSCLK 72 MHz, APB1 /2 -> PCLK1 36 MHz, tetapi clock
 * timer TIM4 menjadi 2x PCLK1 = 72 MHz karena prescaler APB1 != 1 (RM0008). */
#define PWM_TIMER_CLK_HZ 72000000U
#define PWM_FREQ_HZ 20000U
#define PWM_ARR ((PWM_TIMER_CLK_HZ / PWM_FREQ_HZ) - 1U) /* 3599 */

static uint8_t s_duty_percent;

void pwm_pb9_init(void)
{
  s_duty_percent = 0U;

  gpio_clock_enable(GPIO_B);
  rcc_enable_tim4_clock();

  TIM4->CR1 = 0U;
  TIM4->PSC = 0U; /* counter 72 MHz */
  TIM4->ARR = PWM_ARR;
  TIM4->CCR4 = 0U; /* duty 0% */

  /* CCMR2: OC4M = PWM mode 1 (110), OC4PE = preload aktif */
  TIM4->CCMR2 = (TIM_CCMR2_OC4M_1 | TIM_CCMR2_OC4M_2 | TIM_CCMR2_OC4PE);

  /* CC4P=1 (aktif-low): driver transistor membalik logika (PB9 HIGH ->
   * transistor ON -> gate LOW -> MOSFET OFF). Duty 0% -> PB9 HIGH terus
   * (motor OFF), duty 100% -> PB9 LOW terus (motor ON penuh). */
  TIM4->CCER = TIM_CCER_CC4P;
  TIM4->SR = 0U;
  TIM4->EGR = TIM_EGR_UG; /* muat PSC/ARR/CCR dari shadow register */
  TIM4->CCER = (TIM_CCER_CC4P | TIM_CCER_CC4E);
  TIM4->CR1 = (TIM_CR1_ARPE | TIM_CR1_CEN);

  /* PB9 = TIM4_CH4, alternate function push-pull 50 MHz (default, tanpa remap) */
  gpio_configure(GPIO_B, 9U, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
}

void pwm_pb9_set_duty(uint8_t duty_percent)
{
  if (duty_percent > 100U) {
    duty_percent = 100U;
  }
  s_duty_percent = duty_percent;

  /* Duty 100% -> CCR4 = ARR+1, output OC4 aktif terus (PB9 LOW karena
   * aktif-low). Preload menahan nilai sampai update event berikutnya
   * (maks. 50 us pada 20 kHz). */
  TIM4->CCR4 = ((uint32_t)duty_percent * (PWM_ARR + 1U)) / 100U;
}

uint8_t pwm_pb9_get_duty(void)
{
  return s_duty_percent;
}
