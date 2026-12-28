// motor-pwm - STM32F103C8T6 (Blue Pill)
// PWM hardware TIM4_CH4 di PB9 (20 kHz) untuk menggerakkan driver MOSFET 12 V.
//
// Wiring:
//   PB9 (3,3 V logic) -> input gate driver / modul MOSFET (bukan 12 V langsung)
//   Supply motor 12 V -> MOSFET + motor (dioda flyback melintang di motor)
//   GND Blue Pill, driver, dan supply 12 V wajib bersama (common ground).
//   Gunakan bench supply dengan current limit saat uji duty 100%.
//
// Perilaku saat ini (tes sederhana):
//   PB9 sebagai GPIO output statis, toggle HIGH/LOW tiap 10 detik berulang
//   (PWM dimatikan, CC4E=0). LED onboard PC13 mengikuti fase yang sama:
//   LED menyala saat PB9 HIGH (PC13 aktif-low, jadi pin PC13 ditulis LOW).
#include "delay.h"
#include "gpio.h"
#include "rcc.h"
#include "serial_log.h"
#include "stm32f1xx.h"

/* Clock timer TIM4: SYSCLK 72 MHz, APB1 /2 -> PCLK1 36 MHz, tetapi clock
 * timer TIM4 menjadi 2x PCLK1 = 72 MHz karena prescaler APB1 != 1 (RM0008). */
#define MOTOR_PWM_TIMER_CLK_HZ 72000000U
#define MOTOR_PWM_FREQ_HZ 20000U
#define MOTOR_PWM_ARR ((MOTOR_PWM_TIMER_CLK_HZ / MOTOR_PWM_FREQ_HZ) - 1U) /* 3599 */

/* Rentang duty uji dalam permille (1000 = 100%) */
#define MOTOR_PWM_DUTY_MIN_PERMILLE 0U
#define MOTOR_PWM_DUTY_MAX_PERMILLE 1000U
#define MOTOR_PWM_RAMP_MS 10000U
#define MOTOR_PWM_HOLD_MS 5000U
#define MOTOR_PWM_PERIOD_MS ((2U * MOTOR_PWM_RAMP_MS) + MOTOR_PWM_HOLD_MS)
#define MOTOR_PWM_STEP_MS 10U
#define HEARTBEAT_MS 500U
#define LOG_PERIOD_MS 500U
#define PB9_TOGGLE_MS 10000U

/* Log GPIO statis; label state mengikuti hasil baca pin aktual.
 * CCER bit12 (CC4E) harus 0: PB9 sudah bukan output timer. */
static void log_pin_state(const char *tag)
{
  int level = gpio_read(GPIO_B, 9U);
  LOG_I("%s state=%s PB9=%d CCER=%08lX CCR4=%u", tag, level ? "HIGH" : "LOW", level,
        (unsigned long)TIM4->CCER, (unsigned int)TIM4->CCR4);
}

static void motor_pwm_init(void)
{
  /* Transistor driver membalik logika: PB9 HIGH -> transistor ON -> gate LOW
   * -> MOSFET OFF. Karena itu output TIM4_CH4 dibuat active-low (CC4P=1):
   * duty 0%   -> CCR4=0    -> PB9 HIGH terus -> motor OFF
   * duty 100% -> CCR4=3600 -> PB9 LOW terus  -> motor ON penuh */
  gpio_clock_enable(GPIO_B);

  rcc_enable_tim4_clock();

  TIM4->CR1 = 0U;
  TIM4->PSC = 0U; /* counter 72 MHz */
  TIM4->ARR = MOTOR_PWM_ARR;
  TIM4->CCR4 = (MOTOR_PWM_DUTY_MIN_PERMILLE * (MOTOR_PWM_ARR + 1U)) / 1000U;

  /* CCMR2: OC4M = PWM mode 1 (110), OC4PE = preload aktif */
  TIM4->CCMR2 = (TIM_CCMR2_OC4M_1 | TIM_CCMR2_OC4M_2 | TIM_CCMR2_OC4PE);

  /* Set polarity active-low dulu selagi output masih disable, lalu muat
   * shadow register, baru aktifkan output channel. */
  TIM4->CCER = TIM_CCER_CC4P;
  TIM4->SR = 0U;
  TIM4->EGR = TIM_EGR_UG; /* muat PSC/ARR/CCR dari shadow register */
  TIM4->CCER = (TIM_CCER_CC4P | TIM_CCER_CC4E);
  TIM4->CR1 = (TIM_CR1_ARPE | TIM_CR1_CEN);

  /* PB9 = TIM4_CH4, alternate function push-pull 50 MHz (default, tanpa remap).
   * Konfigurasi pin terakhir agar timer sudah menggerakkan pin sebelum pin
   * terhubung sebagai AF (level awal active-low HIGH = motor OFF). */
  gpio_configure(GPIO_B, 9U, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);

  /* Lepas PWM, paksa PB9 sebagai GPIO output HIGH terus / ON:
   * matikan output channel 4 (CC4E=0), PB9 jadi output push-pull biasa,
   * lalu set HIGH (BSRR bit 9). Untuk LOW nanti ganti nilai 1 -> 0. */
  TIM4->CCER &= ~TIM_CCER_CC4E;
  gpio_configure(GPIO_B, 9U, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_B, 9U, 1);
}

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() */
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();

  /* Log serial USART1: PA9 TX / PA10 RX @115200 */
  serial_log_init(115200U, SERIAL_LOG_PIN_A10, SERIAL_LOG_PIN_A9);
  LOG_I("boot motor-pwm clock=%lu Hz", (unsigned long)rcc_get_system_clock_hz());

  /* LED onboard PC13, aktif-low */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1);

  motor_pwm_init();
  LOG_I("TIM4 PSC=%u ARR=%u CCMR2=%08lX CCER=%08lX CCR4=%u", (unsigned int)TIM4->PSC,
        (unsigned int)TIM4->ARR, (unsigned long)TIM4->CCMR2, (unsigned long)TIM4->CCER,
        (unsigned int)TIM4->CCR4);

  /* PB9 GPIO toggle tiap 10 detik, dibarengkan LED onboard PC13.
   * PWM dimatikan total: CC4E=0 dan PB9 bukan alternate function lagi
   * (lihat motor_pwm_init). LED PC13 aktif-low: tulis LOW = LED menyala
   * saat PB9 HIGH, tulis HIGH = LED mati saat PB9 LOW. */
  uint32_t start_ms = delay_millis();
  uint32_t last_log_ms = start_ms;
  uint32_t state_since_ms = start_ms;
  int pb9_high = 1; /* motor_pwm_init mulai dari HIGH */

  gpio_write(GPIO_C, 13U, pb9_high ? 0 : 1); /* LED menyala saat PB9 HIGH */
  log_pin_state("MULAI");

  for (;;) {
    uint32_t now_ms = delay_millis();

    if ((now_ms - state_since_ms) >= PB9_TOGGLE_MS) {
      state_since_ms = now_ms;
      pb9_high = !pb9_high;
      gpio_write(GPIO_B, 9U, pb9_high);
      gpio_write(GPIO_C, 13U, pb9_high ? 0 : 1);
      last_log_ms = now_ms;
      log_pin_state("GANTI");
    } else if ((now_ms - last_log_ms) >= LOG_PERIOD_MS) {
      last_log_ms = now_ms;
      log_pin_state("STAT");
    }

    delay_ms(MOTOR_PWM_STEP_MS);
  }
}
