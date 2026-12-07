#pragma once
// Host mock of the ESP32-P4 JPEG decoder API (names and fields as in ESP-IDF 5.4). It only parses the SOF0 size and "decodes"
// to a dark-to-light ramp, so the library glue can be tested on a PC. It is NOT a check of the real driver.
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
typedef struct { int intr_priority; int timeout_ms; } jpeg_decode_engine_cfg_t;
typedef struct jpeg_decoder_t* jpeg_decoder_handle_t;
typedef struct { uint32_t width, height; int sample_method; } jpeg_decode_picture_info_t;
typedef enum { JPEG_DEC_ALLOC_INPUT_BUFFER, JPEG_DEC_ALLOC_OUTPUT_BUFFER } jpeg_dec_buffer_alloc_direction_t;
typedef struct { jpeg_dec_buffer_alloc_direction_t buffer_direction; } jpeg_decode_memory_alloc_cfg_t;
typedef enum { JPEG_DECODE_OUT_FORMAT_RGB888, JPEG_DECODE_OUT_FORMAT_RGB565, JPEG_DECODE_OUT_FORMAT_GRAY } jpeg_dec_output_format_t;
typedef struct { jpeg_dec_output_format_t output_format; } jpeg_decode_cfg_t;
extern int g_jpegFail, g_jpegCalls;
inline esp_err_t jpeg_new_decoder_engine(const jpeg_decode_engine_cfg_t*, jpeg_decoder_handle_t* h) { *h = (jpeg_decoder_handle_t)malloc(1); return ESP_OK; }
inline esp_err_t jpeg_del_decoder_engine(jpeg_decoder_handle_t h) { free(h); return ESP_OK; }
inline esp_err_t jpeg_decoder_get_info(const uint8_t* d, uint32_t n, jpeg_decode_picture_info_t* info) {
  for (uint32_t i = 0; i + 9 < n; i++) if (d[i] == 0xFF && d[i + 1] == 0xC0) { info->height = (d[i + 5] << 8) | d[i + 6]; info->width = (d[i + 7] << 8) | d[i + 8]; return ESP_OK; }
  return ESP_FAIL;
}
inline void* jpeg_alloc_decoder_mem(size_t size, const jpeg_decode_memory_alloc_cfg_t*, size_t* actual) { *actual = (size + 63) & ~(size_t)63; return malloc(*actual); }
inline esp_err_t jpeg_decoder_process(jpeg_decoder_handle_t, const jpeg_decode_cfg_t* cfg, const uint8_t* in, uint32_t, uint8_t* out, uint32_t outCap, uint32_t* used) {
  g_jpegCalls++;
  if (g_jpegFail || cfg->output_format != JPEG_DECODE_OUT_FORMAT_GRAY) return ESP_FAIL;
  jpeg_decode_picture_info_t i = {}; jpeg_decoder_get_info(in, 1000000, &i);
  uint32_t aw = (i.width + 15) & ~15u, ah = (i.height + 15) & ~15u;
  if (aw * ah > outCap) return ESP_FAIL;
  for (uint32_t y = 0; y < ah; y++) for (uint32_t x = 0; x < aw; x++) out[y * aw + x] = (uint8_t)(x * 255 / (aw - 1));
  *used = aw * ah; return ESP_OK;
}
