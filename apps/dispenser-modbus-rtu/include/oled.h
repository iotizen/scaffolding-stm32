#ifndef OLED_H
#define OLED_H

#include <stdint.h>

void oled_init(void);
void oled_clear(void);
void oled_status(const char *line1, const char *line2);
void oled_uid(uint32_t uid);

#endif
