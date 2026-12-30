#ifndef STM32_DRIVERS_PULSE_COUNTER_H
#define STM32_DRIVERS_PULSE_COUNTER_H

#include <stdint.h>

/* Pembacaan laju pulse (pulse per detik / PPS) pada PB4 = TIM3_CH1 (TI1FP1)
 * dengan partial remap, External Clock Mode 1 (SMCR.TS = 101, SMS = 111):
 * setiap rising edge di PB4 langsung menaikkan TIM3->CNT di hardware,
 * TANPA interrupt per pulse.
 *
 * PB4 adalah pin NJTRST (JTAG) saat reset; init menonaktifkan JTAG-DP
 * sambil tetap mengaktifkan SW-DP (SWJ_CFG = 010) lewat AFIO->MAPR,
 * jadi flash/debug ST-Link via SWD (PA13/PA14) tetap jalan.
 *
 * PB4 memakai pull-up internal, sehingga tegangan input wajib
 * <= VDD + 0,3 V (~3,6 V); jangan sambungkan 5 V langsung (DS5319 Table 36
 * catatan 3: 5 V pada pin FT hanya dengan pull-up/pull-down internal mati).
 *
 * Laju dihitung dari selisih TIM3->CNT setiap jendela >= 1000 ms memakai
 * delay_millis(); overflow 16-bit dihitung dari flag UIF lewat polling.
 * IC1F = 1111 (8 sampel @ fCK_INT/32, ~3,6 us pada TIM3 72 MHz) menyaring
 * bounce/glitch dari sensor open-collector/NPN sebelum masuk clock counter. */
void pulse_counter_init(void);

/* Polling flag overflow TIM3; panggil berkala dari loop utama (mis. tiap 10 ms)
 * agar tidak ada overflow yang terlewat saat laju pulse tinggi. */
void pulse_counter_poll(void);

/* Total tepi naik yang terhitung sejak init (32-bit, termasuk overflow TIM3). */
uint32_t pulse_counter_get_total(void);

/* Jumlah pulse per detik (Hz) dari jendela 1 detik terakhir; 0 sebelum
 * jendela pertama selesai. */
uint32_t pulse_counter_get_pps(void);

#endif /* STM32_DRIVERS_PULSE_COUNTER_H */
