#ifndef PWM_PB9_H
#define PWM_PB9_H

#include <stdint.h>

void pwm_pb9_init(void);
void pwm_pb9_set_duty(uint8_t duty_percent);
uint8_t pwm_pb9_get_duty(void);

#endif
