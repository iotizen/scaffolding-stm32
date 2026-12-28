#ifndef STM32_MFRC522_SPI_H
#define STM32_MFRC522_SPI_H

/* Shim SPI Arduino → SPI1 STM32 (PA5 SCK, PA6 MISO, PA7 MOSI).
 * Hanya jalur yang dipakai MFRC522.cpp: begin/transfer/beginTransaction. */

#include <stdint.h>

/* Driver SPI @stm32/drivers. Sengaja lewat path relatif, bukan "spi.h" atau
 * <spi.h>: di filesystem case-insensitive (Windows) nama itu bentrok dengan
 * SPI.h shim ini sendiri. Path relatif selalu menunjuk packages/drivers. */
#ifdef __cplusplus
extern "C" {
#endif
#include "../../drivers/include/spi.h"
#ifdef __cplusplus
}
#endif

#define MSBFIRST 1
#define LSBFIRST 0

#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3

/* Setting clock/bitOrder/mode diabaikan: SPI1 selalu mode 0, MSB first,
 * 4,5 MHz (SPI_PRESCALER_16 dari PCLK2 72 MHz), lihat SPIClass::begin(). */
class SPISettings {
 public:
  SPISettings(uint32_t clock, uint8_t bitOrder, uint8_t dataMode)
  {
    (void)clock;
    (void)bitOrder;
    (void)dataMode;
  }
};

class SPIClass {
 public:
  void begin();
  void end();
  void beginTransaction(const SPISettings &settings);
  void endTransaction();
  uint8_t transfer(uint8_t data);
};

extern SPIClass SPI;

#endif /* STM32_MFRC522_SPI_H */
