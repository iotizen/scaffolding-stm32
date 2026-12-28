// blink2 - STM32F103C8T6 (Blue Pill)
// PWM hardware TIM4_CH4 di PB9 (20 kHz), duty cycle aktif-high:
//   duty 0% -> 100% dalam 5 detik
//   tahan duty 100% selama 5 detik
//   duty 100% -> 0% dalam 5 detik
//   tahan duty 0% selama 5 detik
// berulang (total 20 detik per siklus).
// LED onboard PC13 (aktif-low) menyala hanya selama fase tahan 100%.
#include "delay.h"
#include "gpio.h"
#include "rcc.h"
#include "stm32f1xx.h"

/* Clock timer TIM4: SYSCLK 72 MHz, APB1 /2 -> PCLK1 36 MHz, tetapi clock
 * timer TIM4 menjadi 2x PCLK1 = 72 MHz karena prescaler APB1 != 1 (RM0008). */
#define PWM_TIMER_CLK_HZ 72000000U
#define PWM_FREQ_HZ 20000U
#define PWM_ARR ((PWM_TIMER_CLK_HZ / PWM_FREQ_HZ) - 1U) /* 3599 */

#define RAMP_MS 5000U /* 0% -> 100% naik, lalu 100% -> 0% turun */
#define HOLD_FULL_MS 5000U /* tahan di 100% */
#define HOLD_ZERO_MS 5000U /* tahan di 0% */
#define CYCLE_MS ((2U * RAMP_MS) + HOLD_FULL_MS + HOLD_ZERO_MS)
#define STEP_MS 10U /* duty diperbarui tiap 10 ms selama ramp */

/* Inisialisasi PB9 sebagai TIM4_CH4 PWM mode 1, polaritas normal
 * (aktif-high): duty 0% -> PB9 LOW, duty 100% -> PB9 HIGH. */
static void pwm_pb9_init(void)
{
  gpio_clock_enable(GPIO_B);
  rcc_enable_tim4_clock();

  TIM4->CR1 = 0U;
  TIM4->PSC = 0U; /* counter 72 MHz */
  TIM4->ARR = PWM_ARR;
  TIM4->CCR4 = 0U; /* duty 0% */

  /* CCMR2: OC4M = PWM mode 1 (110), OC4PE = preload aktif */
  TIM4->CCMR2 = (TIM_CCMR2_OC4M_1 | TIM_CCMR2_OC4M_2 | TIM_CCMR2_OC4PE);

  /* CC4P=0 (aktif-high) selagi output masih disable, muat shadow register,
   * baru aktifkan output channel. */
  TIM4->CCER = 0U;
  TIM4->SR = 0U;
  TIM4->EGR = TIM_EGR_UG; /* muat PSC/ARR/CCR dari shadow register */
  TIM4->CCER = TIM_CCER_CC4E;
  TIM4->CR1 = (TIM_CR1_ARPE | TIM_CR1_CEN);

  /* PB9 = TIM4_CH4, alternate function push-pull 50 MHz (default, tanpa remap) */
  gpio_configure(GPIO_B, 9U, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
}

/* Set duty dalam permille (0..1000 = 0%..100%). Nilai 1000 -> CCR4=ARR+1,
 * output aktif terus (100%). Preload menahan nilai sampai update event
 * berikutnya (maks. 50 us pada 20 kHz), jadi aman ditulis tiap 10 ms. */
static void pwm_set_permille(uint32_t permille)
{
  if (permille > 1000U) {
    permille = 1000U;
  }
  TIM4->CCR4 = (permille * (PWM_ARR + 1U)) / 1000U;
}

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() */
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();

  /* LED onboard PC13, aktif-low; awal mati */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1);

  pwm_pb9_init();

  uint32_t start_ms = delay_millis();

  for (;;) {
    uint32_t t_ms = (delay_millis() - start_ms) % CYCLE_MS;
    uint32_t permille;
    int hold_full;

    if (t_ms < RAMP_MS) {
      /* Naik: 0% -> 100% selama 5 detik */
      permille = (t_ms * 1000U) / RAMP_MS;
      hold_full = 0;
    } else if (t_ms < (RAMP_MS + HOLD_FULL_MS)) {
      /* Tahan: 100% selama 5 detik */
      permille = 1000U;
      hold_full = 1;
    } else if (t_ms < (2U * RAMP_MS + HOLD_FULL_MS)) {
      /* Turun: 100% -> 0% selama 5 detik */
      permille = 1000U - (((t_ms - RAMP_MS - HOLD_FULL_MS) * 1000U) / RAMP_MS);
      hold_full = 0;
    } else {
      /* Tahan: 0% selama 5 detik */
      permille = 0U;
      hold_full = 0;
    }

    pwm_set_permille(permille);

    /* PC13 aktif-low: menyala hanya selama fase tahan 100% */
    gpio_write(GPIO_C, 13, hold_full ? 0 : 1);

    delay_ms(STEP_MS);
  }
}
