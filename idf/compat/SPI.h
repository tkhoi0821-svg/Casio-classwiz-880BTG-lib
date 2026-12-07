#pragma once
#include <stdint.h>
#include <stddef.h>

struct SPISettings {
  SPISettings(uint32_t clock = 1000000, uint8_t bitOrder = 1, uint8_t dataMode = 0) : clock(clock), bitOrder(bitOrder), dataMode(dataMode) {}
  uint32_t clock; uint8_t bitOrder, dataMode;
};

// SPI master on the ESP-IDF spi_master driver. Chip select is not touched (the library drives it as a GPIO).
class SPIClass {
 public:
  explicit SPIClass(uint8_t bus = 1) : _bus(bus) {}
  // Arduino order: sck, miso, mosi, ss. -1 = the default pin of the target (ESP32-S3 / S2 FSPI: 12, 13, 11); miso may stay -1.
  bool begin(int8_t sck = -1, int8_t miso = -1, int8_t mosi = -1, int8_t ss = -1);
  void end();
  void beginTransaction(SPISettings s);
  void endTransaction() {}
  uint8_t transfer(uint8_t b);                    // sends b (the answer is not read: the LCD has no MISO)
  void writeBytes(const uint8_t* data, uint32_t n);
  bool ok() const { return _ok; }
 private:
  uint8_t _bus; bool _ok = false, _busUp = false;
  void* _dev = nullptr; uint32_t _hz = 0; uint8_t _mode = 0xFF, _order = 0xFF;
  uint8_t* _dma = nullptr;
};
extern SPIClass SPI;
