#include "serial_log.h"

#include <stdarg.h>
#include <stddef.h>

#include "gpio.h"
#include "usart.h"

/* Sink di-set otomatis oleh serial_log_init() sesuai pasangan pin yang
 * dipilih; callback kustom bisa dipasang lewat serial_log_set_writer(). */
static serial_log_write_fn s_writer = NULL;
static uint8_t s_level = SERIAL_LOG_LEVEL;

#if SERIAL_LOG_ENABLE

typedef struct {
  char data[SERIAL_LOG_BUFFER_SIZE];
  uint32_t len;
} serial_log_buffer_t;

static void serial_log_writer_usart1(const char *data, uint32_t len)
{
  usart1_write_buffer((const uint8_t *)data, len);
}

static void serial_log_writer_usart2(const char *data, uint32_t len)
{
  for (uint32_t i = 0U; i < len; i++) {
    usart2_putc(data[i]);
  }
}

static void serial_log_writer_usart3(const char *data, uint32_t len)
{
  usart3_write_buffer((const uint8_t *)data, len);
}

static void buffer_flush(serial_log_buffer_t *buf)
{
  if (buf->len > 0U) {
    serial_log_write_fn writer = (s_writer != NULL) ? s_writer : serial_log_writer_usart1;
    writer(buf->data, buf->len);
    buf->len = 0U;
  }
}

static void buffer_putc(serial_log_buffer_t *buf, char c)
{
  if (buf->len >= (uint32_t)sizeof(buf->data)) {
    buffer_flush(buf);
  }
  buf->data[buf->len++] = c;
}

/* Tulis prefix + digits dengan padding lebar minimum. Zero-padding diletakkan
 * setelah prefix (tanda '-' atau "0x"), mengikuti perilaku printf. */
static void emit_padded(serial_log_buffer_t *buf,
                        const char *prefix, uint32_t prefix_len,
                        const char *digits, uint32_t digits_len,
                        uint32_t width, char pad, int left_align)
{
  uint32_t total = prefix_len + digits_len;
  if (width > 64U) {
    width = 64U; /* batasi width agar format rusak tidak memblokir terlalu lama */
  }
  if (width < total) {
    width = total;
  }

  for (uint32_t i = 0U; i < prefix_len; i++) {
    buffer_putc(buf, prefix[i]);
  }
  if (!left_align) {
    for (uint32_t i = total; i < width; i++) {
      buffer_putc(buf, pad);
    }
  }
  for (uint32_t i = 0U; i < digits_len; i++) {
    buffer_putc(buf, digits[i]);
  }
  if (left_align) {
    for (uint32_t i = total; i < width; i++) {
      buffer_putc(buf, ' ');
    }
  }
}

/* Konversi uint32 ke digit (terbalik, lalu dibalik), maksimal 10 digit. */
static uint32_t format_uint_digits(char *out, uint32_t value,
                                   uint32_t base, int uppercase)
{
  static const char lower[] = "0123456789abcdef";
  static const char upper[] = "0123456789ABCDEF";
  const char *table = uppercase ? upper : lower;
  char rev[11];
  uint32_t count = 0U;

  do {
    rev[count++] = table[value % base];
    value /= base;
  } while (value != 0U);

  for (uint32_t i = 0U; i < count; i++) {
    out[i] = rev[count - 1U - i];
  }
  return count;
}

static void format_message(serial_log_buffer_t *buf, const char *fmt, va_list args)
{
  while (*fmt != '\0') {
    if (*fmt != '%') {
      buffer_putc(buf, *fmt++);
      continue;
    }
    fmt++; /* lewati '%' */

    if (*fmt == '%') {
      buffer_putc(buf, '%');
      fmt++;
      continue;
    }

    int left_align = 0;
    char pad = ' ';
    for (;;) {
      if (*fmt == '-') {
        left_align = 1;
        fmt++;
      } else if (*fmt == '0') {
        pad = '0';
        fmt++;
      } else {
        break;
      }
    }

    uint32_t width = 0U;
    while (*fmt >= '0' && *fmt <= '9') {
      if (width < 100U) {
        width = width * 10U + (uint32_t)(*fmt - '0');
      }
      fmt++;
    }

    int long_arg = 0;
    if (*fmt == 'l') {
      long_arg = 1;
      fmt++;
    }
    /* 'h' / 'll' diabaikan: pada Cortex-M3 int dan long sama-sama 32-bit. */

    char spec = *fmt;
    if (spec == '\0') {
      buffer_putc(buf, '%');
      break;
    }
    fmt++;

    switch (spec) {
    case 's': {
      const char *str = va_arg(args, const char *);
      if (str == NULL) {
        str = "(null)";
      }
      uint32_t len = 0U;
      while (str[len] != '\0') {
        len++;
      }
      emit_padded(buf, "", 0U, str, len, width, ' ', left_align);
      break;
    }
    case 'c': {
      char c = (char)va_arg(args, int);
      emit_padded(buf, "", 0U, &c, 1U, width, ' ', left_align);
      break;
    }
    case 'd':
    case 'i': {
      long value = long_arg ? va_arg(args, long) : (long)va_arg(args, int);
      const char *prefix = "";
      uint32_t prefix_len = 0U;
      uint32_t magnitude;
      if (value < 0L) {
        prefix = "-";
        prefix_len = 1U;
        /* Hindari overflow pada LONG_MIN / INT_MIN. */
        magnitude = (uint32_t)(-(value + 1L)) + 1U;
      } else {
        magnitude = (uint32_t)value;
      }
      char digits[11];
      uint32_t digits_len = format_uint_digits(digits, magnitude, 10U, 0);
      emit_padded(buf, prefix, prefix_len, digits, digits_len, width, pad, left_align);
      break;
    }
    case 'u': {
      uint32_t value = long_arg ? (uint32_t)va_arg(args, unsigned long)
                                : va_arg(args, unsigned int);
      char digits[11];
      uint32_t digits_len = format_uint_digits(digits, value, 10U, 0);
      emit_padded(buf, "", 0U, digits, digits_len, width, pad, left_align);
      break;
    }
    case 'x':
    case 'X': {
      uint32_t value = long_arg ? (uint32_t)va_arg(args, unsigned long)
                                : va_arg(args, unsigned int);
      char digits[11];
      uint32_t digits_len = format_uint_digits(digits, value, 16U, spec == 'X');
      emit_padded(buf, "", 0U, digits, digits_len, width, pad, left_align);
      break;
    }
    case 'p': {
      uint32_t value = (uint32_t)(uintptr_t)va_arg(args, void *);
      char digits[9];
      uint32_t digits_len = format_uint_digits(digits, value, 16U, 0);
      if (width == 0U) {
        width = 10U; /* "0x" + 8 digit hexa untuk alamat 32-bit */
        pad = '0';
      }
      emit_padded(buf, "0x", 2U, digits, digits_len, width, pad, left_align);
      break;
    }
    default:
      /* Specifier tidak didukung (mis. %f): tampilkan literal, tanpa
       * mengonsumsi argumen dari va_list. */
      buffer_putc(buf, '%');
      buffer_putc(buf, spec);
      break;
    }
  }
}

static void emit_header(serial_log_buffer_t *buf, uint8_t level,
                        const char *func, uint32_t line)
{
  char tag = '?';
  switch (level) {
  case SERIAL_LOG_LEVEL_ERROR: tag = 'E'; break;
  case SERIAL_LOG_LEVEL_WARN:  tag = 'W'; break;
  case SERIAL_LOG_LEVEL_INFO:  tag = 'I'; break;
  case SERIAL_LOG_LEVEL_DEBUG: tag = 'D'; break;
  case SERIAL_LOG_LEVEL_TRACE: tag = 'T'; break;
  default: break;
  }

  buffer_putc(buf, '[');
  buffer_putc(buf, tag);
  buffer_putc(buf, ']');
  buffer_putc(buf, ' ');

#if SERIAL_LOG_USE_LOCATION
  if (func != NULL) {
    for (const char *p = func; *p != '\0'; p++) {
      buffer_putc(buf, *p);
    }
    buffer_putc(buf, ':');
    char digits[11];
    uint32_t len = format_uint_digits(digits, line, 10U, 0);
    for (uint32_t i = 0U; i < len; i++) {
      buffer_putc(buf, digits[i]);
    }
    buffer_putc(buf, ':');
    buffer_putc(buf, ' ');
  }
#else
  (void)func;
  (void)line;
#endif
}

#endif /* SERIAL_LOG_ENABLE */

static void serial_log_vwrite(uint8_t level, const char *func, uint32_t line,
                              const char *fmt, va_list args)
{
#if !SERIAL_LOG_ENABLE
  (void)level;
  (void)func;
  (void)line;
  (void)fmt;
  (void)args;
  return;
#else
  if (level == SERIAL_LOG_LEVEL_NONE ||
      level > SERIAL_LOG_LEVEL ||
      level > s_level ||
      fmt == NULL) {
    return;
  }

  serial_log_buffer_t buf;
  buf.len = 0U;
  emit_header(&buf, level, func, line);
  format_message(&buf, fmt, args);

  static const char eol[] = SERIAL_LOG_LINE_ENDING;
  for (uint32_t i = 0U; eol[i] != '\0'; i++) {
    buffer_putc(&buf, eol[i]);
  }
  buffer_flush(&buf);
#endif
}

int serial_log_init(uint32_t baudrate, uint8_t rxpin, uint8_t txpin)
{
  s_writer = NULL;
  s_level = SERIAL_LOG_LEVEL;

#if !SERIAL_LOG_ENABLE
  (void)baudrate;
  (void)rxpin;
  (void)txpin;
  return 0;
#else
  if (rxpin == SERIAL_LOG_PIN_A10 && txpin == SERIAL_LOG_PIN_A9) {
    /* USART1 default: PA9 TX alternate-function push-pull, PA10 RX floating. */
    gpio_clock_enable(GPIO_A);
    gpio_configure(GPIO_A, 9, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
    gpio_configure(GPIO_A, 10, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);
    usart1_init(baudrate);
    s_writer = serial_log_writer_usart1;
    return 0;
  }
  if (rxpin == SERIAL_LOG_PIN_B7 && txpin == SERIAL_LOG_PIN_B6) {
    /* usart1_init_pb6_pb7() sudah melakukan remap AFIO + konfigurasi pin. */
    usart1_init_pb6_pb7(baudrate);
    s_writer = serial_log_writer_usart1;
    return 0;
  }
  if (rxpin == SERIAL_LOG_PIN_A3 && txpin == SERIAL_LOG_PIN_A2) {
    /* usart2_init() sudah mengaktifkan clock + konfigurasi PA2/PA3. */
    usart2_init(baudrate);
    s_writer = serial_log_writer_usart2;
    return 0;
  }
  if (rxpin == SERIAL_LOG_PIN_B11 && txpin == SERIAL_LOG_PIN_B10) {
    /* usart3_init() sudah mengaktifkan clock + konfigurasi PB10/PB11. */
    usart3_init(baudrate);
    s_writer = serial_log_writer_usart3;
    return 0;
  }
  return -1;
#endif
}

void serial_log_set_writer(serial_log_write_fn writer)
{
  s_writer = writer;
}

void serial_log_set_level(uint8_t level)
{
  s_level = level;
}

uint8_t serial_log_get_level(void)
{
  return s_level;
}

void serial_log_write(uint8_t level, const char *fmt, ...)
{
  va_list args;
  va_start(args, fmt);
  serial_log_vwrite(level, NULL, 0U, fmt, args);
  va_end(args);
}

void serial_log_write_loc(uint8_t level, const char *func, uint32_t line,
                          const char *fmt, ...)
{
  va_list args;
  va_start(args, fmt);
  serial_log_vwrite(level, func, line, fmt, args);
  va_end(args);
}
