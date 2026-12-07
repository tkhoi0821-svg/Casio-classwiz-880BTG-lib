// Host implementation of the few ESP-IDF calls the compat layer uses. It records the SPI traffic as (A0 level, CS level, byte).
#include "idf_mock.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_random.h"
#include "esp_heap_caps.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include <stdlib.h>
#include <chrono>
std::vector<MockByte> g_spi; int g_gpio[64]; int g_pinA0 = 10, g_pinCS = 14; uint64_t g_delayUs = 0; int g_busInit = 0, g_devAdd = 0, g_maxChunk = 0, g_clock = 0, g_mode = -1, g_badDma = 0;
static uint8_t g_dmaBuf[8192];
int64_t esp_timer_get_time() { return (int64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void esp_rom_delay_us(uint32_t us) { g_delayUs += us; }
uint32_t esp_random() { return (uint32_t)rand(); }
void* heap_caps_malloc(size_t n, int) { return n <= sizeof(g_dmaBuf) ? g_dmaBuf : nullptr; }
void heap_caps_free(void*) {}
void vTaskDelay(TickType_t t) { g_delayUs += (uint64_t)t * 10000; }
esp_err_t gpio_config(const gpio_config_t*) { return ESP_OK; }
esp_err_t gpio_set_level(gpio_num_t p, uint32_t l) { if (p >= 0 && p < 64) g_gpio[p] = (int)l; return ESP_OK; }
int gpio_get_level(gpio_num_t p) { return g_gpio[p]; }
esp_err_t spi_bus_initialize(spi_host_device_t, const spi_bus_config_t* c, int) { g_busInit++; return (c->sclk_io_num >= 0 && c->mosi_io_num >= 0) ? ESP_OK : 1; }
esp_err_t spi_bus_free(spi_host_device_t) { return ESP_OK; }
esp_err_t spi_bus_add_device(spi_host_device_t, const spi_device_interface_config_t* c, spi_device_handle_t* out) { g_devAdd++; g_clock = c->clock_speed_hz; g_mode = c->mode; *out = (spi_device_handle_t)(uintptr_t)1; return c->spics_io_num == -1 ? ESP_OK : 1; }
esp_err_t spi_bus_remove_device(spi_device_handle_t) { return ESP_OK; }
esp_err_t spi_device_polling_transmit(spi_device_handle_t, spi_transaction_t* t) {
  const uint8_t* p = (t->flags & SPI_TRANS_USE_TXDATA) ? t->tx_data : (const uint8_t*)t->tx_buffer;
  size_t n = t->length / 8; if (n > (size_t)g_maxChunk) g_maxChunk = (int)n;
  if (!(t->flags & SPI_TRANS_USE_TXDATA) && (p < g_dmaBuf || p >= g_dmaBuf + sizeof(g_dmaBuf))) g_badDma++;   // the driver would reject a buffer outside DMA memory
  if (n > 4096) return 1;
  for (size_t i = 0; i < n; i++) g_spi.push_back({(uint8_t)g_gpio[g_pinA0], (uint8_t)g_gpio[g_pinCS], p[i]});
  return ESP_OK;
}
