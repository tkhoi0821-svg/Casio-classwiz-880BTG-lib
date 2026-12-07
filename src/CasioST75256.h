// CasioST75256 - driver for the 192x63 LCD of the fake Casio fx-880BTG (ST75256-compatible)
// Author: GrayKazu
//
// Screen facts (found by sniffing + replaying on a real unit):
//   * 192 visible columns, RAM columns start at offset 0x40
//   * 63 dot rows + 1 icon row (row 64 of the same RAM, page 15)
//   * 4-gray mode, 2 bits per pixel, 4 vertical pixels per byte
//   * SPI mode 0, A0 low = command, A0 high = data
#pragma once
#define CASIO_ST75256_VERSION       "1.7.0"
#define CASIO_ST75256_VERSION_MAJOR 1
#define CASIO_ST75256_VERSION_MINOR 7
#define CASIO_ST75256_VERSION_PATCH 0
#include <Arduino.h>
#include <SPI.h>
#include <Print.h>
#include <stdarg.h>
#include "CasioConfig.h"
#include "gfxfont.h"
#include "CasioUFont.h"

class CasioST75256 : public Print {
 public:
  static const int16_t WIDTH  = 192;  // physical size (rotation 0)
  static const int16_t HEIGHT = 63;   // dot rows; the 64th row is the icon row

  // cs, a0, rst = control pins.
  // sck/sda are only used on ESP32 (custom SPI pins). On other boards use the default SPI pins.
  CasioST75256(int8_t cs, int8_t a0, int8_t rst,
               int8_t sck = -1, int8_t sda = -1, SPIClass* spi = &SPI);
  ~CasioST75256();

  // Reset, init, clear, display ON. Call after setMirror()/setColumnOffset() if you change them.
  // spiHz default: 1 MHz on the lite profile, 8 MHz on the full profile (CASIO_DEFAULT_SPI_HZ, see CasioConfig.h).
  bool begin(uint32_t spiHz = CASIO_DEFAULT_SPI_HZ, bool clearScreen = true);

  // Send the framebuffer to the LCD. v0.3.0+: the buffer is diffed against what was last sent,
  // and only the changed column runs of each page are transmitted (pass true to force a full refresh).
  void display(bool all = false);
  void markAllDirty() { _forceAll = true; }
  // ---- v1.6.0: faster output ----
  // Background display task (ESP32 family, FreeRTOS). With it on, display() copies the framebuffer (3 KB) and returns at once;
  // a task diffs and sends it over SPI while your code draws the next frame. display() waits only if the previous frame is still
  // being sent. Every other call that talks to the panel (setVop, displayOn, sleep, ...) waits for the task first.
  // Use it from ONE thread (the one that draws). core -1 = any core. Returns false when not supported / out of memory.
  bool setAsync(bool on, int8_t core = -1, uint8_t priority = 2, uint16_t stackBytes = 3072);
  bool asyncEnabled() const { return _as != nullptr; }
  void waitDisplay();                                   // returns when the last display() has reached the panel (no-op when not async)
  uint32_t bytesSent() const { return _bytesSent; }     // RAM bytes sent to the panel since begin() (statistics)
  uint32_t lastFlushUs() const { return _flushUs; }     // time the last flush took (display() itself when sync, the task's work when async)
  // Fast copy of a packed 2bpp frame of exactly 192x63 (3024 bytes, the format of CasioJpeg / CasioC2v / readFrame2bpp) into the
  // framebuffer. Same result as drawBitmap2bpp(0, 0, f, 192, 63) but without a call per pixel; falls back to it when the screen
  // is rotated, clipped or inverted in software.
  void blitFrame2bpp(const uint8_t* frame);
  const uint8_t* frameBuffer() const { return &fb[0][0]; }   // 16 pages x 192 columns

  // ---- panel settings ----
  void setSpeed(uint32_t hz)        { _hz = hz; }    // change SPI clock after begin()
  void setColumnOffset(uint8_t off) { _xOff = off; }   // default 0x40
  void setMirror(bool x, bool y)    { _mirrorX = x; _mirrorY = y; }  // default x=false, y=true
  void setA0Inverted(bool inv)      { _a0Inv = inv; }  // debug only
  void setBlockWrite(bool on)       { _block = on; }   // batched SPI (one transaction per flush, CS per run). Default: on for the full profile
  void setInvertColors(bool inv)    { _invertColors = inv; }  // software: swap black/white when drawing
  void setDisplayInverse(bool inv);                    // hardware inverse (A6/A7)
  void displayOn(bool on);
  void sleep(bool on);
  void setVop(uint16_t vop);                           // contrast, 0..511, default 123 (0x7B)

  // ---- clipping (v1.1.0): every drawing call is limited to this rectangle (logical coordinates) ----
  void setClipRect(int16_t x, int16_t y, int16_t w, int16_t h) { _clip[0] = x; _clip[1] = y; _clip[2] = x + w - 1; _clip[3] = y + h - 1; }
  void clearClipRect()  { _clip[0] = _clip[1] = -32768; _clip[2] = _clip[3] = 32767; }

  // ---- rotation (software, drawing only; the icon row is not rotated) ----
  // 0 = normal 192x63, 1 = 90 deg clockwise (63x192), 2 = 180, 3 = 270.
  void setRotation(uint8_t r)       { _rot = r & 3; }
  uint8_t getRotation() const       { return _rot; }
  int16_t width() const             { return (_rot & 1) ? HEIGHT : WIDTH; }
  int16_t height() const            { return (_rot & 1) ? WIDTH : HEIGHT; }

  // ---- drawing (color 0 = white .. 3 = black) ----
  void clear(uint8_t color = 0);                       // clears the dot area, keeps the icon row
  void drawPixel(int16_t x, int16_t y, uint8_t color = 3);
  uint8_t getPixel(int16_t x, int16_t y);
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color = 3);
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color = 3);
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color = 3);
  void drawCircle(int16_t cx, int16_t cy, int16_t r, uint8_t color = 3);
  void fillCircle(int16_t cx, int16_t cy, int16_t r, uint8_t color = 3);
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint8_t color = 3);
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint8_t color = 3);
  void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint8_t color = 3);
  void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint8_t color = 3);
  void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color = 3);
  void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color = 3);
  // 1-bit bitmap (PROGMEM ok), rows padded to whole bytes, MSB first. bg -1 = transparent.
  void drawBitmap(int16_t x, int16_t y, const uint8_t* bmp, int16_t w, int16_t h, uint8_t color = 3, int16_t bg = -1);
  // 2-bit (4-gray) bitmap (PROGMEM ok), 4 pixels per byte, MSB first, rows padded to whole bytes.
  // transparent = gray value to skip (-1 = draw everything).
  // Read the dot area back (current rotation) into a packed 2bpp buffer: ((width()+3)/4) bytes per row, height() rows.
  // Returns the byte count (3024 for rotation 0, 3072 for 90/270). Same layout drawBitmap2bpp() reads.
  size_t readFrame2bpp(uint8_t* out);
  void drawBitmap2bpp(int16_t x, int16_t y, const uint8_t* bmp, int16_t w, int16_t h, int16_t transparent = -1);

  // ---- v0.3.0 extras ----
  // Ordered-dither fill: level 0..16 = how many of the 16 cells in a 4x4 block use c1 (rest use c0).
  // With real grays this gives smooth gradients: e.g. fillRectDither(x,y,w,h,8,0,3).
  void fillRectDither(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t level, uint8_t c0 = 0, uint8_t c1 = 3);
  void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t percent, uint8_t color = 3);
  void invertRect(int16_t x, int16_t y, int16_t w, int16_t h);   // c -> 3 - c inside the rectangle
  // Arc of a circle, angles in degrees: 0 = 3 o'clock, increasing clockwise (y points down).
  void drawArc(int16_t cx, int16_t cy, int16_t r, int16_t startDeg, int16_t endDeg, uint8_t color = 3);
  // Shift the dot area by (dx,dy) pixels in current-rotation coordinates; uncovered area gets `fill`.
  void scroll(int16_t dx, int16_t dy, uint8_t fill = 0);
  // ---- v0.4.0: UI building blocks ----
  // Line with a square brush of `thickness` pixels.
  void drawThickLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t thickness, uint8_t color = 3);
  // Filled ring segment between radii rIn..rOut and angles a0..a1 (same angle convention as drawArc).
  // Gauges: fillArc(cx, cy, 20, 26, 180, 360) draws a half ring; draw a lighter one underneath for the track.
  void fillArc(int16_t cx, int16_t cy, int16_t rIn, int16_t rOut, int16_t a0, int16_t a1, uint8_t color = 3);
  // Line graph of n samples scaled from vmin..vmax into the box (with a frame).
  void drawGraph(int16_t x, int16_t y, int16_t w, int16_t h, const int16_t* data, uint16_t n,
                 int16_t vmin, int16_t vmax, uint8_t color = 3);
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3)));   // print() with a format string
  // Smoothly ramp the contrast (Vop) to `target` over about `ms` milliseconds (blocking).
  void fadeTo(uint16_t target, uint16_t ms);
  uint16_t getVop() const { return _vop; }

  // ---- v1.6.0: anti-aliased drawing (uses the 2 middle grays; coordinates may be fractional) ----
  // Blend `color` over the pixel already there: coverage 0..255.
  void blendPixel(int16_t x, int16_t y, uint8_t color, uint8_t coverage);
  void drawLineAA(float x0, float y0, float x1, float y1, uint8_t color = 3);          // Wu line, 1 px wide
  void drawCircleAA(float cx, float cy, float r, uint8_t color = 3);                    // 1 px ring
  void fillCircleAA(float cx, float cy, float r, uint8_t color = 3);
  // Ring sector with soft edges (same angles as fillArc: 0 = right, clockwise, degrees; a1 - a0 >= 360 is a full ring). r0 = inner radius, r1 = outer.
  void fillArcAA(float cx, float cy, float r0, float r1, float a0, float a1, uint8_t color = 3);

  // ---- text (5x7 font in a 6x8 cell, works with print()/println()) ----
  void setCursor(int16_t x, int16_t y) { _cx = x; _cy = y; }
  void setTextSize(uint8_t s)          { _ts = s ? s : 1; }
  void setTextColor(uint8_t fg, int16_t bg = -1) { _fg = fg; _bg = bg; }  // bg -1 = transparent
  void setTextWrap(bool w)             { _wrap = w; }                      // default true
  // v1.6.0: for text size >= 2 with the built-in 5x7 font or 1-bit Unicode fonts, scale with smoothed (grayscale) edges instead of
  // plain pixel doubling. Default on for the full profile, off for lite.
  void setTextSmooth(bool on)          { _smooth = on; }
  bool textSmooth() const              { return _smooth; }
  // Custom font (GFXfont, see gfxfont.h). With a custom font the cursor y is the text BASELINE
  // (like Adafruit GFX); setFont(nullptr) goes back to the built-in 5x7 font (cursor y = top).
  void setFont(const GFXfont* f)       { _font = f; }
  // Unicode fonts (v0.6.0): UTF-8 text with Vietnamese, Thai, Chinese... Include a font header and add it:
  //   #include <CasioFont_VI.h>   ->  lcd.addUFont(&UFONT_VI);   lcd.print("Tiếng Việt");
  // Up to 4 fonts are searched in the order they were added (so you can mix e.g. VI + TH + ZH_CN).
  // Cursor y is the top of the cell. While a font is added it replaces the built-in 5x7 font.
  bool addUFont(const UFont* f);
  void clearUFonts()                   { _nU = 0; _u8n = 0; }
  // Line height in pixels at size 1 for the active font (8 for the built-in font).
  int16_t fontHeight() const           { return _font ? _font->yAdvance : (_nU ? _uf[0]->height : 8); }
  void drawChar(int16_t x, int16_t y, char c, uint8_t fg, int16_t bg, uint8_t size);
  // Bounding box of `s` if printed with the cursor at (x,y) (handles '\n', current font and size).
  void getTextBounds(const char* s, int16_t x, int16_t y, int16_t* x1, int16_t* y1, uint16_t* w, uint16_t* h);
  int16_t textWidth(const char* s) const;                 // width in pixels at the current size
  void printCentered(const char* s, int16_t y);           // horizontally centered at row y
  void printRight(const char* s, int16_t xRight, int16_t y);  // right edge of the text at xRight
  // ---- word wrap (v1.1.0): works with the built-in, GFX and Unicode fonts (UTF-8 aware) ----
  enum TextAlign : uint8_t { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
  // Print s inside a box w pixels wide, first line at (x, y) (y = top of the line, or the baseline with a GFX font).
  // Breaks at spaces and after '-', between any two CJK characters (never before closing punctuation such as ，。！？),
  // never between a letter and its combining marks, and inside a word that is wider than the box. '\n' forces a break.
  // maxLines 0 = no limit; with ellipsis the last allowed line ends in "..." when text is left over.
  // Returns the number of lines drawn; the cursor ends up below the text.
  uint16_t printWrapped(const char* s, int16_t x, int16_t y, int16_t w, uint16_t maxLines = 0,
                        TextAlign align = ALIGN_LEFT, bool ellipsis = false);
  uint16_t measureWrapped(const char* s, int16_t w) const;                   // number of lines printWrapped would use
  // Low level: find the next wrapped line starting at p. *start/*len = the line (trailing spaces removed).
  // Returns where the next line begins, or nullptr when the text is exhausted.
  const char* wrapLine(const char* p, int16_t w, const char** start, size_t* len) const;
  size_t write(uint8_t c) override;
  using Print::write;

  // ---- icon row (FIX, SCI, arrows ...): x is the same 0..191 column space as drawing ----
  void iconClear();
  void iconFill();
  void iconSet(int16_t x0, int16_t x1, bool on = true);
  // Name your own icons once you know their columns (see the IconSweep example):
  //   lcd.defineIcon(0, 8, 15);   // id 0 = columns 8..15
  //   lcd.icon(0, true);
  static const uint8_t MAX_ICONS = CASIO_MAX_ICONS;   // 32 (lite) / 64 (full)
  void defineIcon(uint8_t id, int16_t x0, int16_t x1);
  void icon(uint8_t id, bool on = true);
  // v1.6.0: smarter icon row. Name an icon once, then use the name; blink it; show levels; keep the column map as text.
  //   lcd.iconDefine("FIX", 8, 15);   lcd.iconOn("FIX");   lcd.iconBlink(lcd.iconId("FIX"), 500);
  int8_t  iconDefine(const char* name, int16_t x0, int16_t x1);   // up to 7 characters; same name again updates it. Returns the id or -1
  int8_t  iconId(const char* name) const;                         // -1 when unknown
  void    iconOn(const char* name, bool on = true) { int8_t i = iconId(name); if (i >= 0) icon((uint8_t)i, on); }
  void    iconToggle(uint8_t id);
  bool    iconIsOn(uint8_t id) const;
  // Blink: period in ms, duty = percent of the period it is lit. Needs iconUpdate(millis()) in loop(). period 0 stops it and leaves `on`.
  void    iconBlink(uint8_t id, uint16_t periodMs, uint8_t dutyPercent = 50, bool onWhenStopped = false);
  bool    iconUpdate(uint32_t nowMs);                             // returns true when something changed (display() then sends only the icon row)
  // Bars: lights ids firstId .. firstId+level-1 and clears the rest of the `count` ids (battery, signal, volume ...).
  void    iconLevel(uint8_t firstId, uint8_t count, uint8_t level);
  // The map as text, e.g. "FIX=8-15;SCI=16-23;#5=40-47" (unnamed icons are "#id"). Save it in a file after IconSweep, load it at boot.
  size_t  iconMapSave(char* out, size_t cap) const;               // returns the length written (0 if cap too small)
  uint8_t iconMapLoad(const char* text);                          // returns how many icons were defined

  // ---- HAUNTED FX (v0.5.0): effects that work on the framebuffer, call display() afterwards ----
  void fxSeed(uint32_t s)            { _rng = s ? s : 1; }          // seed the effect RNG (esp_random() etc.)
  // Fade every pixel `amount` gray levels toward white: call each frame instead of clear() for ghost trails.
  void fxDecay(uint8_t amount = 1);
  // TV static: density 0..255 = chance a pixel is replaced by a random gray (<= maxLevel).
  void fxNoise(uint8_t density, uint8_t maxLevel = 3);
  // CRT look: every `step`-th row is dimmed by `dim` gray levels.
  void fxScanlines(uint8_t step = 2, uint8_t dim = 1);
  // Corrupt random horizontal bands (shifted with wrap-around, above 128 some are inverted). 0..255.
  void fxGlitch(uint8_t intensity);
  // Every column slides down by a random 0..strength pixels. Call repeatedly: the picture melts away.
  void fxMelt(uint8_t strength = 2);
  // Contrast flicker like a dying lamp (blocking; needs a working setVop).
  void fxFlicker(uint8_t times = 5, uint16_t dim = 40);
  // Contrast pulse: lub-dub, lub-dub (blocking; needs a working setVop).
  void fxHeartbeat(uint8_t beats = 3, uint16_t amp = 60);
  // Old TV switching off: the picture collapses to a line, then to a dot, then nothing (blocking, clears the screen).
  void fxCrtOff(uint16_t ms = 400);
  // Like print(), but letters jitter and sometimes turn into garbage. intensity 0..255.
  void printCursed(const char* s, uint8_t intensity = 40);

  // ---- screenshot over a stream (v1.1.0) ----
  // Prints the dot area (current rotation) and the icon row as text: a header line, one hex line per row (2 bits per
  // pixel, 4 pixels per byte), an ICON line and a CRC32 trailer. Capture it from the Serial Monitor and convert it to a
  // PNG with tools/lcdshot.py. Typical use: lcd.dumpFrame(Serial);
  void dumpFrame(Print& out, bool icons = true);
  bool iconGet(int16_t x);                                  // is the icon-row pixel at column x lit?

  // ---- low level ----
  void writeCommand(uint8_t c) { tx(c, false); }
  void writeData(uint8_t d)    { tx(d, true); }

 private:
  void tx(uint8_t b, bool data);        // waits for the display task first
  void txRaw(uint8_t b, bool data);     // the 1.5.0 byte-at-a-time transfer
  void bw(bool data, const uint8_t* p, size_t n);   // set A0, push n bytes (inside an open transaction)
  void blockCmd(uint8_t c);
  void sendRun(const uint8_t (*src)[WIDTH], uint8_t page, int16_t c0, int16_t c1);
  void flushFrom(const uint8_t (*src)[WIDTH], bool all);
  void asyncAcquire(); void asyncKick(); void asyncStop(); void asyncLoop();
  static void asyncEntry(void* self);
  void drawMaskSmooth(int16_t x, int16_t y, const uint8_t* mask, int16_t mw, int16_t mh, uint8_t size, uint8_t fg);
  void initSequence();
  void setRam(int16_t col, int16_t row, uint8_t c);
  uint8_t getRam(int16_t col, int16_t row);
  void put(int16_t x, int16_t y, uint8_t color);   // logical coords, no clipping
  const UGlyph* uFind(uint16_t cp, const UFont** fo) const;
  void putCodepoint(uint32_t cp);
  void drawUGlyph(int16_t x, int16_t y, const UFont* f, const UGlyph* g, uint8_t fg, int16_t bg, uint8_t size);
  int16_t uTextWidth(const char* s) const;
  void drawCircleQuad(int16_t cx, int16_t cy, int16_t r, uint8_t mask, uint8_t color);

  int8_t _cs, _a0, _rst, _sck, _sda;
  SPIClass* _spi;
  uint32_t _hz = 1000000;
  uint8_t _xOff = 0x40;
  uint8_t _rot = 0;
  uint16_t _vop = 123;
  int16_t _clip[4] = {-32768, -32768, 32767, 32767};
  const UFont* _uf[CASIO_MAX_UFONTS];
  uint8_t _nU = 0, _u8n = 0;
  uint32_t _u8cp = 0;
  int16_t _lastX = 0;
  bool _lastMark = false;
  uint32_t _rng = 0x1BADB002;
  uint32_t rnd() { _rng ^= _rng << 13; _rng ^= _rng >> 17; _rng ^= _rng << 5; return _rng; }
  const GFXfont* _font = nullptr;
  bool _mirrorX = false, _mirrorY = true;
  bool _a0Inv = false, _block = CASIO_DEFAULT_BLOCK, _invertColors = false, _wrap = true, _forceAll = true, _smooth = CASIO_DEFAULT_SMOOTH, _snapAll = false;
  int16_t _cx = 0, _cy = 0, _bg = -1;
  uint8_t _ts = 1, _fg = 3;
  int16_t _iconX0[MAX_ICONS], _iconX1[MAX_ICONS];
  char _iconName[MAX_ICONS][8];
  uint16_t _blinkPeriod[MAX_ICONS]; uint8_t _blinkDuty[MAX_ICONS]; bool _blinkLast[MAX_ICONS]; bool _blinkAny = false;
  struct AsyncState; AsyncState* _as = nullptr;
  uint32_t _bytesSent = 0, _flushUs = 0;
  uint8_t snap[16][WIDTH];   // frame handed to the display task
  uint8_t fb[16][WIDTH];     // [page][ram column], 4 pixels per byte
  uint8_t sent[16][WIDTH];   // what the LCD RAM currently holds (for diffing)
};
