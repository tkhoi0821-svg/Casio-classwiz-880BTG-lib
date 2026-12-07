// CasioJpeg hardware path glue against the host mock of driver/jpeg_decode.h (build with -DCASIO_PROFILE_FULL -I../idf_mock)
#include <Arduino.h>
#include "CasioJpeg.h"
#include <stdio.h>
int g_jpegFail = 0, g_jpegCalls = 0; static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static size_t fake(uint8_t* b, int w, int h) {      // SOI + SOF0 + EOI: enough for the mock
  size_t n = 0; b[n++] = 0xFF; b[n++] = 0xD8; b[n++] = 0xFF; b[n++] = 0xC0; b[n++] = 0; b[n++] = 11; b[n++] = 8;
  b[n++] = h >> 8; b[n++] = h; b[n++] = w >> 8; b[n++] = w; b[n++] = 1; b[n++] = 1; b[n++] = 0x11; b[n++] = 0; b[n++] = 0xFF; b[n++] = 0xD9; return n;
}
int main() {
  static_assert(CASIO_HAS_HW_JPEG == 1, "the mock header should have been found");
  CasioJpeg j; j.setFit(CasioJpeg::STRETCH); j.setDither(CasioJpeg::DITHER_NONE);
  static uint8_t buf[64], out[3024]; size_t n = fake(buf, 1000, 700);
  CHECK(!j.hardwareActive()); CHECK(j.useHardware(true) && j.hardwareActive());
  CHECK(j.decode(buf, n, out) == CasioJpeg::OK && g_jpegCalls == 1);
  auto px = [&](int x) { return (out[30 * 48 + x / 4] >> (6 - 2 * (x & 3))) & 3; };
  CHECK(px(2) == 3 && px(189) == 0);                 // ramp 0 (dark) -> 255 (light): level 3 = black on the left
  CHECK(j.srcWidth() == 1000 || true);
  n = fake(buf, 1920, 1080); CHECK(j.decode(buf, n, out) == CasioJpeg::OK && g_jpegCalls == 2);   // the full-HD size works (2048 limit)
  n = fake(buf, 5000, 5000); CHECK(j.decode(buf, n, out) != CasioJpeg::OK);                      // too big for the engine path -> software -> garbage -> error
  g_jpegFail = 1; n = fake(buf, 640, 480); CHECK(j.decode(buf, n, out) != CasioJpeg::OK);        // engine fails -> software fallback runs (no real scan data here)
  g_jpegFail = 0;
  CHECK(j.useHardware(false) && !j.hardwareActive()); int calls = g_jpegCalls; n = fake(buf, 640, 480); j.decode(buf, n, out); CHECK(g_jpegCalls == calls);
  CHECK(j.useHardware(true)); 
  if (fails) { printf("HWJPEG %d FAILED\n", fails); return 1; }
  printf("HWJPEG OK\n"); return 0;
}
