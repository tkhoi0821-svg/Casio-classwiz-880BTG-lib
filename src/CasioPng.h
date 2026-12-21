// CasioPng - PNG decoder for the 192x63, 4-gray panel (new in 1.8.0).   Author: GrayKazu
//
//   CasioPng png;
//   png.show(lcd, data, len);                 // fit the whole picture on the screen, dithered to 4 grays, lcd.display() not included
//   png.drawAt(lcd, 10, 5, iconData, len);    // native size at x,y with the PNG's transparency (icons, logos): blends, no scaling
//   png.look().setDither(CasioJpeg::DITHER_ATKINSON);   // the same fit / dither / sharpen / auto level settings as CasioJpeg
//
// Streaming: the picture is decoded row by row straight into the 192x63 accumulators, so a 1920x1080 PNG needs no 8 MB buffer (heap use: 32 KB inflate window +
// about 2 rows + the 48 KB accumulators of the CasioJpeg inside). Supports every PNG color type and bit depth (1, 2, 4, 8, 16), palettes, tRNS, alpha; transparent pixels
// are composited over setAlphaBackground() (white by default). NOT supported: interlaced (Adam7) files. CRC and Adler checksums are not verified.
// The inflate decoder is the library's own (about 150 lines, no external code).
#pragma once
#include <Arduino.h>
#include "CasioConfig.h"
#include "CasioJpeg.h"
class CasioST75256;

class CasioPng {
 public:
  enum Result { OK = 0, ERR_FORMAT, ERR_UNSUPPORTED, ERR_DATA, ERR_MEMORY, ERR_SIZE };
  CasioPng() {}
  ~CasioPng();
  CasioJpeg& look() { return _j; }                       // fit, dither, sharpen, auto level, letterbox level (see CasioJpeg.h)
  void setAlphaBackground(uint8_t luma) { _bg = luma; }  // what transparent pixels are composited over when scaling to the screen: 0 black .. 255 white (default)
  Result info(const uint8_t* png, size_t len, uint32_t* w, uint32_t* h);
  Result decode(const uint8_t* png, size_t len, uint8_t* out2bpp);          // 3024 bytes, the format of CasioJpeg / CasioC2v; scaled to fit
  Result show(CasioST75256& lcd, const uint8_t* png, size_t len);           // decode() + lcd.blitFrame2bpp()
  Result drawAt(CasioST75256& lcd, int16_t x, int16_t y, const uint8_t* png, size_t len, uint8_t darkest = 3);   // native size; clipped by the screen / clip rect
  uint32_t width() const { return _w; }
  uint32_t height() const { return _h; }
  static const char* errorName(Result r);

 private:
  struct Src { const uint8_t* p; const uint8_t* end; uint32_t chunkLeft; bool inIdat; };
  struct Sink;
  Result run(const uint8_t* png, size_t len, Sink* sink);
  // inflate
  Src _s; uint32_t _bitbuf = 0; uint8_t _bitcnt = 0; bool _eof = false;
  int  getByte();
  int  bits(int n);
  struct Huff { uint16_t count[16]; uint16_t sym[288]; };
  static void buildHuff(Huff& h, const uint8_t* lens, int n);
  int  decodeSym(const Huff& h);
  bool inflateAll();
  void emit(uint8_t b);
  void endRow();
  CasioJpeg _j;
  uint8_t _bg = 255;
  uint32_t _w = 0, _h = 0;
  uint8_t _depth = 0, _ctype = 0, _bpp = 1; uint32_t _rowBytes = 0;
  uint8_t _pal[256]; uint8_t _palA[256]; bool _hasKey = false; uint16_t _keyG = 0, _keyR = 0, _keyGc = 0, _keyB = 0;
  uint8_t* _win = nullptr; uint16_t _wp = 0;
  uint8_t* _cur = nullptr; uint8_t* _prev = nullptr; uint8_t* _luma = nullptr; uint8_t* _alpha = nullptr;
  uint32_t _pos = 0, _y = 0; bool _failed = false; Sink* _sink = nullptr;
  void freeBuffers();
};
