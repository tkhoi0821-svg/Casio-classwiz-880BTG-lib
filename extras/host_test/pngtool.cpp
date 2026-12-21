// Host helper for run_tests5.py:
//   pngtool png    in.png  out.bin [dither] [fit]      decode + scale to 192x63 2bpp (3024 bytes), prints "ok W H" or the error
//   pngtool gray   in.raw W H out.bin [dither] [fit]   8-bit luma image through CasioJpeg::fromGray (the reference path)
//   pngtool native in.png  out.bin x y [bgFill]        drawAt() on a screen cleared to level bgFill; writes 192*63 levels, one byte each
#include <Arduino.h>
#include <SPI.h>
#include "CasioST75256.h"
#include "CasioPng.h"
#include <stdio.h>
#include <vector>
#include <string>
#include <chrono>
int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI; void csEdge(int) {} uint8_t SPIClass::transfer(uint8_t) { return 0; }
static std::vector<uint8_t> readAll(const char* p) { std::vector<uint8_t> v; FILE* f = fopen(p, "rb"); if (!f) return v; uint8_t b[65536]; size_t n; while ((n = fread(b, 1, sizeof(b), f)) > 0) v.insert(v.end(), b, b + n); fclose(f); return v; }
int main(int argc, char** argv) {
  if (argc < 4) return 2;
  std::string mode = argv[1];
  if (mode == "png") {
    auto d = readAll(argv[2]); CasioPng png; int dith = argc > 4 ? atoi(argv[4]) : 0; int fit = argc > 5 ? atoi(argv[5]) : 1;
    png.look().setDither((CasioJpeg::Dither)dith); png.look().setFit((CasioJpeg::Fit)fit);
    static uint8_t out[3024]; auto t0 = std::chrono::steady_clock::now();
    CasioPng::Result r = png.decode(d.data(), d.size(), out);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (r != CasioPng::OK) { printf("err %d %s\n", (int)r, CasioPng::errorName(r)); return 1; }
    FILE* f = fopen(argv[3], "wb"); fwrite(out, 1, 3024, f); fclose(f); printf("ok %u %u %.1fms\n", (unsigned)png.width(), (unsigned)png.height(), ms); return 0;
  }
  if (mode == "gray") {
    auto d = readAll(argv[2]); int w = atoi(argv[3]), h = atoi(argv[4]); CasioJpeg j; int dith = argc > 6 ? atoi(argv[6]) : 0; int fit = argc > 7 ? atoi(argv[7]) : 1;
    j.setDither((CasioJpeg::Dither)dith); j.setFit((CasioJpeg::Fit)fit);
    static uint8_t out[3024]; if (j.fromGray(d.data(), w, h, w, out) != CasioJpeg::OK) { printf("err\n"); return 1; }
    FILE* f = fopen(argv[5], "wb"); fwrite(out, 1, 3024, f); fclose(f); printf("ok\n"); return 0;
  }
  if (mode == "native") {
    auto d = readAll(argv[2]); int x = atoi(argv[4]), y = atoi(argv[5]), bg = argc > 6 ? atoi(argv[6]) : 0;
    SPIClass sp; CasioST75256 lcd(14, 10, 11, 12, 13, &sp); lcd.begin(); lcd.clear((uint8_t)bg);
    CasioPng png; CasioPng::Result r = png.drawAt(lcd, x, y, d.data(), d.size());
    if (r != CasioPng::OK) { printf("err %d %s\n", (int)r, CasioPng::errorName(r)); return 1; }
    uint8_t lv[192 * 63]; for (int yy = 0; yy < 63; yy++) for (int xx = 0; xx < 192; xx++) lv[yy * 192 + xx] = lcd.getPixel(xx, yy);
    FILE* f = fopen(argv[3], "wb"); fwrite(lv, 1, sizeof(lv), f); fclose(f); printf("ok\n"); return 0;
  }
  return 2;
}
