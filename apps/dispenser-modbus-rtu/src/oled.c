#include "oled.h"
#include "delay.h"
#include "gpio.h"
#include "stm32f1xx.h"
#include <stdint.h>

#define OLED_PORT GPIO_B
#define OLED_SCL 6U
#define OLED_SDA 7U
#define OLED_ADDRESS 0x3CU
#define OLED_COLUMN_OFFSET 2U

static const uint8_t font[][5] = {
  [32] = {0, 0, 0, 0, 0}, [48] = {0x3E,0x51,0x49,0x45,0x3E}, [49] = {0,0x42,0x7F,0x40,0},
  [50] = {0x42,0x61,0x51,0x49,0x46}, [51] = {0x21,0x41,0x45,0x4B,0x31}, [52] = {0x18,0x14,0x12,0x7F,0x10},
  [53] = {0x27,0x45,0x45,0x45,0x39}, [54] = {0x3C,0x4A,0x49,0x49,0x30}, [55] = {1,0x71,9,5,3},
  [56] = {0x36,0x49,0x49,0x49,0x36}, [57] = {6,0x49,0x49,0x29,0x1E}, [65] = {0x7E,0x11,0x11,0x11,0x7E},
  [67] = {0x3E,0x41,0x41,0x41,0x22}, [68] = {0x7F,0x41,0x41,0x22,0x1C}, [69] = {0x7F,0x49,0x49,0x49,0x41},
  [70] = {0x7F,9,9,9,1}, [73] = {0x41,0x41,0x7F,0x41,0x41}, [76] = {0x7F,0x40,0x40,0x40,0x40},
  [77] = {0x7F,2,4,2,0x7F}, [79] = {0x3E,0x41,0x41,0x41,0x3E}, [82] = {0x7F,9,0x19,0x29,0x46},
  [83] = {0x46,0x49,0x49,0x49,0x31}, [84] = {1,1,0x7F,1,1}, [85] = {0x3F,0x40,0x40,0x40,0x3F},
  [87] = {0x7F,0x20,0x18,0x20,0x7F}, [88] = {0x63,0x14,8,0x14,0x63}, [89] = {3,4,0x78,4,3}
};

static void line(int high) { gpio_write(OLED_PORT, OLED_SCL, high); }
static void sda(int high) { gpio_write(OLED_PORT, OLED_SDA, high); }
static void i2c_wait(void) { for (volatile uint32_t i = 0; i < 12U; i++) __NOP(); }
static void i2c_start(void) { sda(1); line(1); sda(0); line(0); }
static void i2c_stop(void) { sda(0); line(1); sda(1); }
static void i2c_write(uint8_t value) {
  for (uint8_t bit = 0; bit < 8; bit++) { sda((value & 0x80U) != 0); line(1); i2c_wait(); line(0); value <<= 1; }
  sda(1); line(1); i2c_wait(); line(0);
}
static void command(uint8_t value) { i2c_start(); i2c_write(OLED_ADDRESS << 1); i2c_write(0); i2c_write(value); i2c_stop(); }
static void data_begin(void) { i2c_start(); i2c_write(OLED_ADDRESS << 1); i2c_write(0x40); }
static void data_end(void) { i2c_stop(); }
static void position(uint8_t page, uint8_t column) { column = (uint8_t)(column + OLED_COLUMN_OFFSET); command((uint8_t)(0xB0U | page)); command((uint8_t)(column & 0x0FU)); command((uint8_t)(0x10U | (column >> 4))); }
static void text(const char *value) {
  data_begin();
  while (*value) { uint8_t c = (uint8_t)*value++; const uint8_t *glyph = c < sizeof(font) / sizeof(font[0]) ? font[c] : font[32]; for (uint8_t i = 0; i < 5; i++) i2c_write(glyph[i]); i2c_write(0); }
  data_end();
}

static void text_center(uint8_t page, const char *value)
{
  uint8_t length = 0;
  while (value[length] != '\0') length++;
  uint8_t width = length * 6U;
  uint8_t column = width < 128U ? (uint8_t)((128U - width) / 2U) : 0U;
  position(page, column);
  text(value);
}

void oled_clear(void) { for (uint8_t page = 0; page < 8; page++) { position(page, 0); data_begin(); for (uint8_t i = 0; i < 128; i++) i2c_write(0); data_end(); } }
void oled_status(const char *line1, const char *line2) { oled_clear(); text_center(1, line1); text_center(3, line2); }
void oled_uid(uint32_t uid) { static char value[] = "UID 00000000"; for (uint8_t i = 0; i < 4; i++) { uint8_t byte = (uint8_t)(uid >> (i * 8U)); uint8_t high = (uint8_t)(byte >> 4); uint8_t low = (uint8_t)(byte & 0x0FU); value[4 + i * 2U] = high < 10 ? (char)('0' + high) : (char)('A' + high - 10); value[5 + i * 2U] = low < 10 ? (char)('0' + low) : (char)('A' + low - 10); } oled_status("RFID OK", value); }
void oled_init(void) {
  gpio_clock_enable(OLED_PORT); gpio_configure(OLED_PORT, OLED_SCL, GPIO_MODE_OUT_2MHZ, GPIO_CNF_OPEN_DRAIN); gpio_configure(OLED_PORT, OLED_SDA, GPIO_MODE_OUT_2MHZ, GPIO_CNF_OPEN_DRAIN); sda(1); line(1); delay_ms(10);
  command(0xAE); command(0xD5); command(0x80); command(0xA8); command(0x3F); command(0xD3); command(0); command(0x40); command(0xAD); command(0x8B); command(0xA1); command(0xC8); command(0xDA); command(0x12); command(0x81); command(0x7F); command(0xA4); command(0xA6); command(0xAF); oled_clear(); oled_status("DISPENSER", "READY");
}
