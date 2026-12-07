#include "Arduino.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_random.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include <fcntl.h>
#include <unistd.h>

// ---------------- time and GPIO ----------------
unsigned long millis()  { return (unsigned long)(esp_timer_get_time() / 1000); }
unsigned long micros()  { return (unsigned long)esp_timer_get_time(); }
void delayMicroseconds(uint32_t us) { esp_rom_delay_us(us); }
void delay(uint32_t ms) {
  if (!ms) return;
  TickType_t t = pdMS_TO_TICKS(ms);
  if (t == 0) esp_rom_delay_us(ms * 1000); else vTaskDelay(t);
}
void pinMode(int pin, int mode) {
  if (pin < 0) return;
  gpio_config_t io = {};
  io.pin_bit_mask = 1ULL << pin;
  io.mode = mode == OUTPUT ? GPIO_MODE_OUTPUT : GPIO_MODE_INPUT;
  io.pull_up_en = mode == INPUT_PULLUP ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
  io.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&io);
}
void digitalWrite(int pin, int value) { if (pin >= 0) gpio_set_level((gpio_num_t)pin, value ? 1 : 0); }
int  digitalRead(int pin) { return pin >= 0 ? gpio_get_level((gpio_num_t)pin) : 0; }
long random(long max) { return max > 0 ? (long)(esp_random() % (uint32_t)max) : 0; }
long random(long lo, long hi) { return hi > lo ? lo + random(hi - lo) : lo; }
void randomSeed(unsigned long) {}

// ---------------- Print ----------------
size_t Print::printNum(long v, int base, bool neg) {
  char buf[40]; char* p = buf + sizeof(buf); *--p = 0;
  if (base < 2 || base > 16) base = 10;
  unsigned long u = neg ? (unsigned long)(-(v + 1)) + 1UL : (unsigned long)v;
  if (u == 0) *--p = '0';
  while (u) { *--p = "0123456789ABCDEF"[u % (unsigned)base]; u /= (unsigned)base; }
  if (neg) *--p = '-';
  return write(p);
}
size_t Print::print(double v, int digits) {
  char buf[48]; snprintf(buf, sizeof(buf), "%.*f", digits < 0 ? 2 : digits, v);
  return write(buf);
}
size_t Print::vprintf(const char* fmt, va_list ap) {
  char tmp[128]; va_list ap2; va_copy(ap2, ap);
  int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
  size_t r = 0;
  if (n < 0) r = 0;
  else if ((size_t)n < sizeof(tmp)) r = write((const uint8_t*)tmp, (size_t)n);
  else { char* big = (char*)malloc((size_t)n + 1); if (big) { vsnprintf(big, (size_t)n + 1, fmt, ap2); r = write((const uint8_t*)big, (size_t)n); free(big); } }
  va_end(ap2);
  return r;
}
size_t Print::printf(const char* fmt, ...) { va_list ap; va_start(ap, fmt); size_t r = vprintf(fmt, ap); va_end(ap); return r; }

// ---------------- Stream and Serial ----------------
int Stream::timedRead() {
  unsigned long start = millis();
  do { if (available() > 0) return read(); delay(1); } while (millis() - start < _timeout);
  return -1;
}
size_t Stream::readBytes(char* buf, size_t n) {
  size_t k = 0;
  while (k < n) { int c = timedRead(); if (c < 0) break; buf[k++] = (char)c; }
  return k;
}
HardwareSerial Serial;
void HardwareSerial::begin(unsigned long) {
  int fl = fcntl(fileno(stdin), F_GETFL, 0);            // reads must not block (the IDF console supports O_NONBLOCK)
  if (fl >= 0) fcntl(fileno(stdin), F_SETFL, fl | O_NONBLOCK);
}
int HardwareSerial::fetch() {
  if (_pk == -2) {
    int c = getchar();
    if (c == EOF) { clearerr(stdin); return -1; }
    _pk = c;
  }
  return _pk;
}
int HardwareSerial::available() { return fetch() >= 0 ? 1 : 0; }
int HardwareSerial::peek() { return fetch(); }
int HardwareSerial::read() { int c = fetch(); if (c >= 0) _pk = -2; return c; }
void HardwareSerial::flush() { fflush(stdout); }
size_t HardwareSerial::write(uint8_t c) { size_t r = fwrite(&c, 1, 1, stdout); fflush(stdout); return r; }
size_t HardwareSerial::write(const uint8_t* buf, size_t n) { size_t r = fwrite(buf, 1, n, stdout); fflush(stdout); return r; }

// ---------------- SPI ----------------
SPIClass SPI(FSPI);
static spi_host_device_t hostOf(uint8_t bus) { return bus == HSPI ? SPI3_HOST : SPI2_HOST; }
bool SPIClass::begin(int8_t sck, int8_t miso, int8_t mosi, int8_t) {
  if (_busUp) return _ok;
#if CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32S2
  if (sck < 0 && mosi < 0) { sck = 12; miso = 13; mosi = 11; }
#elif CONFIG_IDF_TARGET_ESP32C3
  if (sck < 0 && mosi < 0) { sck = 4; miso = 5; mosi = 6; }
#endif
  spi_bus_config_t bus = {};
  bus.mosi_io_num = mosi; bus.miso_io_num = miso; bus.sclk_io_num = sck;
  bus.quadwp_io_num = -1; bus.quadhd_io_num = -1; bus.max_transfer_sz = 4096;
  _ok = spi_bus_initialize(hostOf(_bus), &bus, SPI_DMA_CH_AUTO) == ESP_OK;
  _busUp = true;
  if (!_ok) printf("SPIClass: spi_bus_initialize failed (pins sck=%d mosi=%d)\n", sck, mosi);
  return _ok;
}
void SPIClass::end() {
  if (_dev) { spi_bus_remove_device((spi_device_handle_t)_dev); _dev = nullptr; }
  if (_busUp) { spi_bus_free(hostOf(_bus)); _busUp = false; _ok = false; }
  if (_dma) { heap_caps_free(_dma); _dma = nullptr; }
}
void SPIClass::beginTransaction(SPISettings s) {
  if (!_ok) return;
  if (_dev && s.clock == _hz && s.dataMode == _mode && s.bitOrder == _order) return;
  if (_dev) { spi_bus_remove_device((spi_device_handle_t)_dev); _dev = nullptr; }
  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = (int)s.clock; dev.mode = s.dataMode; dev.spics_io_num = -1; dev.queue_size = 1;
  if (s.bitOrder == LSBFIRST) dev.flags = SPI_DEVICE_TXBIT_LSBFIRST | SPI_DEVICE_RXBIT_LSBFIRST;
  spi_device_handle_t h = nullptr;
  if (spi_bus_add_device(hostOf(_bus), &dev, &h) != ESP_OK) { printf("SPIClass: spi_bus_add_device failed\n"); return; }
  _dev = h; _hz = s.clock; _mode = s.dataMode; _order = s.bitOrder;
}
uint8_t SPIClass::transfer(uint8_t b) {
  if (!_dev) return 0;
  spi_transaction_t t = {};
  t.length = 8; t.flags = SPI_TRANS_USE_TXDATA; t.tx_data[0] = b;
  spi_device_polling_transmit((spi_device_handle_t)_dev, &t);
  return 0;
}
void SPIClass::writeBytes(const uint8_t* data, uint32_t n) {
  if (!_dev || !data) return;
  const uint32_t CH = 1024;                                  // DMA needs internal RAM: go through a small DMA-capable buffer (data may live in flash)
  if (!_dma) { _dma = (uint8_t*)heap_caps_malloc(CH, MALLOC_CAP_DMA); if (!_dma) { for (uint32_t i = 0; i < n; i++) transfer(data[i]); return; } }
  while (n) {
    uint32_t k = n < CH ? n : CH;
    memcpy(_dma, data, k);
    spi_transaction_t t = {};
    t.length = (size_t)k * 8; t.tx_buffer = _dma;
    spi_device_polling_transmit((spi_device_handle_t)_dev, &t);
    data += k; n -= k;
  }
}
