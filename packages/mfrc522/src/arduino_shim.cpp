#include "Arduino.h"
#include "SPI.h"

/* Shim Arduino di atas driver CMSIS-only repo ini.
 * Pin dikodekan (port << 4) | pin — lihat ARD_PIN() di Arduino.h. */

static gpio_port_t shim_port(uint8_t pin)
{
  return (gpio_port_t)(pin >> 4);
}

static uint8_t shim_num(uint8_t pin)
{
  return (uint8_t)(pin & 0x0FU);
}

void pinMode(uint8_t pin, uint8_t mode)
{
  gpio_port_t port = shim_port(pin);
  uint8_t num = shim_num(pin);

  gpio_clock_enable(port);

  if (mode == OUTPUT) {
    gpio_configure(port, num, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  } else if (mode == INPUT_PULLUP) {
    gpio_write(port, num, 1); /* ODR=1 pada mode input = pull-up */
    gpio_configure(port, num, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN);
  } else {
    gpio_configure(port, num, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);
  }
}

void digitalWrite(uint8_t pin, uint8_t value)
{
  gpio_write(shim_port(pin), shim_num(pin), (value != LOW) ? 1 : 0);
}

int digitalRead(uint8_t pin)
{
  return gpio_read(shim_port(pin), shim_num(pin));
}

HardwareSerial Serial;

/* SPI1 master mode 0 (CPOL=0, CPHA=0), MSB first, PCLK2 72 MHz / 16 =
 * 4,5 MHz — mendekati MFRC522_SPICLOCK bawaan library (4 MHz). */
void SPIClass::begin(void)
{
  gpio_clock_enable(GPIO_A);
  gpio_configure(GPIO_A, 5, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  gpio_configure(GPIO_A, 6, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);
  gpio_configure(GPIO_A, 7, GPIO_MODE_OUT_50MHZ, GPIO_CNF_ALT_PUSH_PULL);
  spi1_init(SPI_PRESCALER_16, SPI_MODE_0);
}

void SPIClass::end(void)
{
}

void SPIClass::beginTransaction(const SPISettings &settings)
{
  (void)settings;
}

void SPIClass::endTransaction(void)
{
}

uint8_t SPIClass::transfer(uint8_t data)
{
  return spi1_transfer(data);
}

SPIClass SPI;
