#ifndef STM32_DRIVERS_GPIO_H
#define STM32_DRIVERS_GPIO_H

#include <stdint.h>

/* Port GPIO yang tersedia di STM32F1 */
typedef enum {
  GPIO_A = 0,
  GPIO_B,
  GPIO_C,
  GPIO_D,
  GPIO_E
} gpio_port_t;

/* Mode pin (F1: MODE[1:0] di CRL/CRH) */
typedef enum {
  GPIO_MODE_INPUT = 0,
  GPIO_MODE_OUT_10MHZ = 1,
  GPIO_MODE_OUT_2MHZ = 2,
  GPIO_MODE_OUT_50MHZ = 3
} gpio_mode_t;

/* Konfigurasi pin (F1: CNF[1:0] di CRL/CRH). Nilai CNF ini sama bitnya,
 * tapi artinya tergantung MODE:
 * - MODE != INPUT (output): 0=push-pull, 1=open-drain,
 *   2=AF push-pull, 3=AF open-drain.
 * - MODE == INPUT: 0=analog, 1=floating, 2=pull-up/pull-down, 3=reserved.
 * Karena itu ada alias khusus input di bawah; jangan pakai nama output
 * (mis. GPIO_CNF_PUSH_PULL) untuk pin input. */
typedef enum {
  GPIO_CNF_PUSH_PULL = 0,
  GPIO_CNF_OPEN_DRAIN = 1,
  GPIO_CNF_ALT_PUSH_PULL = 2,
  GPIO_CNF_ALT_OPEN_DRAIN = 3,
  /* Alias untuk MODE_INPUT (nilai bit CNF yang sama): */
  GPIO_CNF_INPUT_ANALOG = 0,
  GPIO_CNF_INPUT_FLOATING = 1,
  GPIO_CNF_INPUT_PULL_UPDOWN = 2
} gpio_cnf_t;

/* Aktifkan clock port GPIO melalui RCC (pembungkus rcc_enable_gpio_clock) */
void gpio_clock_enable(gpio_port_t port);

/* Set mode + cnf untuk satu pin */
void gpio_configure(gpio_port_t port, uint8_t pin, gpio_mode_t mode, gpio_cnf_t cnf);

/* Tulis / baca / toggle pin */
void gpio_write(gpio_port_t port, uint8_t pin, int value);
int gpio_read(gpio_port_t port, uint8_t pin);
void gpio_toggle(gpio_port_t port, uint8_t pin);

#endif /* STM32_DRIVERS_GPIO_H */
