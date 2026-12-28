#ifndef RFID_RFC522_PWM_PB9_H
#define RFID_RFC522_PWM_PB9_H

#include <stdint.h>

/* PWM hardware TIM4_CH4 di PB9 (20 kHz), polaritas normal aktif-high:
 * duty 0% -> PB9 LOW terus, duty 100% -> PB9 HIGH terus.
 *
 * Duty awal 0% saat boot dan hanya berubah lewat pwm_pb9_set_duty()
 * (dipanggil dari handler Modbus HR13 di main loop). Tidak ada ramp,
 * delay, atau timer software di sini; TIM4 menghasilkan gelombang
 * sepenuhnya di hardware setelah CCR4 ditulis (preload). */

/* Inisialisasi TIM4_CH4 + pin PB9 alternate function, duty awal 0%.
 * Panggil setelah clock 72 MHz dikonfigurasi. TIM4 tidak dipakai fungsi
 * lain di aplikasi ini (pulse counter memakai TIM3 di PB4). */
void pwm_pb9_init(void);

/* Set duty dalam persen (0..100); nilai >100 di-clamp ke 100.
 * Aman dipanggil dari konteks main loop (handler Modbus). */
void pwm_pb9_set_duty(uint8_t duty_percent);

/* Duty aktif saat ini dalam persen (0..100); nilai yang terakhir
 * diterima pwm_pb9_set_duty(), 0 sebelum init/set pertama. */
uint8_t pwm_pb9_get_duty(void);

#endif /* RFID_RFC522_PWM_PB9_H */
