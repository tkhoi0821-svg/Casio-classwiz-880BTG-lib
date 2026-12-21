# CasioST75256 1.8.0

Author: GrayKazu

Arduino / ESP32 library for the 192x63 LCD (ST75256-compatible) of the fake Casio fx-880BTG and its icon row:
a 4-gray framebuffer with partial refresh, text in Vietnamese / Thai / Chinese, shapes, effects, a widget toolkit,
QR codes and video playback.

> **Status:** the author runs every release on a real unit (ESP32-S3) and reports it stable and light on resources
> through 1.0. The 1.1 and 1.2 additions (WraithUI 2, keyboard, icons, big fonts, word wrap, clip rectangle, font scanner) are verified on a host PC (unit tests,
> fuzzing, sanitizers, OpenCV, ffmpeg) and still need your run on the unit. See [Verified](#verified).

## Install
Arduino IDE: Sketch > Include Library > Add .ZIP Library, pick `CasioST75256.zip`. PlatformIO: `library.json` is included.
Needs the ESP32 Arduino core (the examples use `FSPI`, `LittleFS`, `esp_random`), **or plain ESP-IDF 5.x** with the included Arduino compatibility layer (`idf/compat`, build with `idf.py`, see `docs/IDF.md`). The driver itself also builds with
`-std=gnu++11` and on other boards that have `SPIClass` (then `sck`/`sda` arguments are ignored).

## Wiring (ESP32-S3 used in the tests)
CS=GPIO14, A0=GPIO10, RST=GPIO11, SCK=GPIO12, SDA=GPIO13. Keep the calculator's own MCU in reset while the ESP drives the LCD.

## Quick start
```cpp
#include <CasioST75256.h>
SPIClass lcdSpi(FSPI);                              // elsewhere pass &SPI
CasioST75256 lcd(14, 10, 11, 12, 13, &lcdSpi);      // cs, a0, rst, sck, sda
void setup() {
  lcd.begin();                                      // 1 MHz; lcd.begin(4000000) + lcd.setBlockWrite(true) for speed
  lcd.clear();
  lcd.setCursor(4, 4); lcd.print("Hello");
  lcd.fillCircle(150, 30, 12, 2);
  lcd.iconFill();                                   // light the icon row
  lcd.display();                                    // sends only what changed since the last call
}
void loop() {}
```

## Screen facts
- 192 columns (RAM column offset 0x40), 63 dot rows, plus the icon row (row 64 of the same RAM).
- 4 gray levels: 0 = white .. 3 = black. Coordinates are (0,0) top-left, `setRotation(0..3)` for portrait.
- Default orientation mirrorX = false, mirrorY = true (matches the unit it was tested on): `setMirror(x, y)` before `begin()`.
- `display()` keeps a copy of what the LCD holds and sends only the column runs that differ, so `clear()` + redraw every
  frame is cheap and an unchanged frame sends nothing.

## What is in the box
| Area | What you get | Header |
|---|---|---|
| Core | shapes, lines, round rects, triangles, arcs, thick lines, dithered fills, 1-bit and 2-bit bitmaps, scroll, invert, icon row (`defineIcon`), rotation, `readFrame2bpp` | `CasioST75256.h` |
| Text | built-in 5x7, Adafruit-GFX-format fonts (`setFont`), UTF-8 Unicode fonts (`addUFont`), `printCentered/printRight/getTextBounds/printf`, **word wrap** `printWrapped` (spaces, hyphens, CJK, never splits a letter from its marks), `setClipRect`, `dumpFrame` | same |
| Unicode fonts | Vietnamese, Thai, Simplified and Traditional Chinese: crisp 16 px (`CasioFont_VI.h`, `_TH`, `_ZH_CN`, `_ZH_TW`), compact antialiased 15 px with 4 lines on screen (`CasioFont_VI_15.h` ...), plus `CasioFont_VI_24.h` (24 px titles), `CasioFont_VI_15B.h` (bold) and `CasioFont_NUM_36.h` (36 px digits for clocks and readouts), and **53 vector icons** you can put inside text (`CasioFont_SYM_15.h` / `_16` / `_26`, strings `SYM_WIFI` ... in `CasioSymbols.h`, list in `docs/SYMBOLS.md`) | `CasioFont_*.h` |
| Effects | ghost trails, static, scanlines, glitch, melt, flicker, heartbeat, CRT-off, cursed text | `fx*`, `printCursed` |
| UI | **WraithUI 3**: 29 widgets (label, button, bar, slider, toggle, checkbox, list, gauge, chart, panel, textarea, input, dropdown, roller, spinbox, tabview, arc, meter, led, spinner, image, table, keyboard, custom, **scale, calendar, menu, iconGrid, canvas**), containers with column / row / wrap / **grid** layout, flex grow, content-sized panels and scrolling with position indicators, themes loadable from text, style classes, **status bar**, popups (dropdown, msgbox, **permission dialog, context menu, queued toasts**), **i18n keys** (`@key`, run-time language files), **Vietnamese Telex** typing with selection and clipboard, **pointer / touch input**, an **event queue** so slow script handlers cannot freeze drawing, feedback hooks for a buzzer, `create()/set()/build()` for scripts, a calculator view on CasioMath, events, animations, timers, screen stack, transitions | `WraithUI.h`, `WraithTelex.h`, `WraithMath.h`, `docs/WRAITHUI.md` |
| ESP-IDF | The library is also an **ESP-IDF component** (`CMakeLists.txt`) with a small Arduino compatibility layer on the IDF drivers (`pinMode`, `delay`, `millis`, `SPIClass`, `Print`, `Stream`, `Serial`...), so `idf.py -p COM5 build flash monitor` works with no Arduino core; 16 of the 20 examples build unchanged. Written from the documented IDF 5.x API and checked against a host model of the drivers, not yet built with a real IDF | `CMakeLists.txt`, `idf/`, `docs/IDF.md` |
| Calculator | **CasioMath**: expression parser/evaluator with natural-display drawing (stacked fractions, root signs, exponents) and exact results (fractions, surds, multiples of pi, special angles). **CasioCalc**: the app on top (editable line, live preview, history of 8, Ans, S<>D toggle). **WraithButtonMatrix**: an on-screen keypad for WraithUI (keys, taps). **WraithCalc**: the same calculator as a WraithUI view | `CasioMath.h`, `CasioCalc.h`, `WraithButtonMatrix.h`, `WraithMath.h`, `docs/CALCULATOR.md` |
| Console | scrolling terminal window with scrollback, UTF-8 aware | `CasioConsole.h` |
| Animation | 10 easing functions and a tween | `CasioTween.h` |
| QR codes | versions 1-10, numeric/alphanumeric/byte, all ECC levels, Wi-Fi helper | `CasioQR.h` |
| Speed (1.6) | **build profiles** (`full` on the ESP32-P4, `lite` elsewhere, picked at compile time), batched SPI, **background display task** (`setAsync`), `blitFrame2bpp`, hardware JPEG on the P4, `fromGray()`; see `docs/PERFORMANCE.md` | `CasioConfig.h`, `CasioST75256.h`, `CasioJpeg.h` |
| Images (1.8) | **`CasioPng`**: PNG decoder (all color types and depths, palette, alpha; streaming, no big buffer) - `show()` fits a picture on the screen, `drawAt()` draws icons with transparency; `tools/bin2c.py` embeds a file; badge / chip pills in WraithUI | `CasioPng.h`, `docs/PNG.md` |
| Lists (1.7) | `vlist()` virtual list of up to 32767 rows with icons, smooth round widgets, 125 PNG-based icons (`tools/icons2c.py`) | `WraithUI.h`, `docs/SYMBOLS.md` |
| Quality (1.6) | anti-aliased line / circle, smooth scaled text, 3 more dithers, sharpen, auto level, named / blinking icons | same |
| Video | `CasioJpeg` (JPEG -> 192x63 2 bpp), `CasioMjpegPlayer` (any `Stream`), `CasioC2vPlayer` (pre-baked, tiny, no JPEG decoding) | `CasioJpeg.h`, `CasioMjpeg.h`, `CasioC2v.h` |
| PC tools | `tools/img2c.py` (image -> array), `tools/font2c.py` (font -> header, 1-bit or antialiased; `--scan` keeps only the characters your sketch uses, so any size / any script costs a few hundred bytes), `tools/make_symbols.py` (icons at any size), `tools/c2vtool.py` (video/GIF -> .c2v and back), `tools/font_sizes.py` (flash cost of each font header), `tools/gen_api.py` | `tools/` |

API reference: `docs/API.md` (generated from the headers by `tools/gen_api.py`), WraithUI guide: `docs/WRAITHUI.md`,
Arduino IDE highlighting: `keywords.txt`. The examples folder has 23 sketches: `PngViewer`, `WraithIcons`, `P4Speed`, `Basic`, `Animation`, `IconSweep`, `Showcase`, `Dashboard`, `Haunted`, `Fonts`,
`UnicodeDemo`, `UnicodeCompact`, `WraithDemo`, `WraithShowcase`, `WraithKeyboard`, `WraithLauncher`, `WraithCalculator`, `WraithScripting`, `Calculator`, `ConsoleDemo`, `QrDemo`, `MjpegPlayer`, `C2vPlayer`.

### Unicode text in three lines
```cpp
#include <CasioFont_VI_15.h>
#include <CasioFont_TH_15.h>
#include <CasioFont_ZH_CN_15.h>
lcd.addUFont(&UFONT_VI_15); lcd.addUFont(&UFONT_TH_15); lcd.addUFont(&UFONT_ZH_CN_15);   // searched in this order
lcd.print("Tiếng Việt / สวัสดี / 你好");                                                      // save the sketch as UTF-8
```
Only the font headers you `#include` take flash. Vietnamese must be precomposed (NFC). Missing glyphs print `?`.
**Read `FONTS-LICENSE.md` before you distribute firmware that contains these fonts.**

### Video
```
ffmpeg -i in.mp4 -an -vf "scale=384:-2,fps=15" -c:v mjpeg -q:v 6 video.mjpeg     # MJPEG, decoded on the ESP
python tools/c2vtool.py encode in.mp4 -o clip.c2v --fps 15                         # pre-baked, a few hundred bytes/frame
```
Both players read any Arduino `Stream` (LittleFS/SD `File`, `WiFiClient`, Serial), never block, keep the frame rate by
skipping late frames, and can loop (C2V). See `examples/MjpegPlayer` and `examples/C2vPlayer`.
`CasioJpeg` decodes baseline/extended-sequential Huffman JPEG, luma only, with reduced-size IDCT for big sources; it
refuses progressive and other unsupported files with an error code and never overwrites the output on error.

## Memory (approximate, 32-bit target)
| Object | RAM |
|---|---|
| `CasioST75256` (framebuffer + diff copy + the frame handed to the display task) | 9.9 KB lite, 10.4 KB full |
| `CasioConsole` | 2 KB |
| `CasioQR` | 1.5 KB |
| `WraithUI` (40 widgets, 2 KB text pool, 4 KB canvas pool, 1 KB language pool; the slide snapshots of WraithUI 2 are gone; `WRAITH_MAX_WIDGETS`, `WRAITH_TEXT_POOL`, `WRAITH_CANVAS_POOL`, `WRAITH_I18N_POOL` shrink it) | 16.8 KB lite (about 11 KB without the canvas and language pools), 96.8 KB full (its pools are about 5x bigger). `sizeof` measured on a PC (64-bit), the 32-bit target is smaller |
| `CasioC2vPlayer` | 9.2 KB |
| `CasioJpeg` (+ 48 KB heap on the first decode) | 31 KB lite, 35 KB full |
| `CasioMjpegPlayer` (+ your frame buffer, 16-32 KB typical) | 34 KB lite, 39 KB full |

Flash for fonts (data only, glyph tables included; an unused header costs nothing, `python tools/font_sizes.py` prints this table): VI 16 px 6 KB, TH 16 px 4 KB, ZH_CN 16 px 158 KB, ZH_TW 16 px 224 KB; VI 15 px 10 KB, VI 15 px bold 10 KB, TH 15 px 8 KB, ZH_CN 15 px 270 KB, ZH_TW 15 px 383 KB, VI 24 px 24 KB, digits 36 px 24 KB, icons 3-9 KB per size.

## Verified
**On the real unit (author's report):** every release up to 1.0 runs stably and lightly on the ESP32-S3 unit.

**On a host PC** (`extras/host_test`, `./build.sh`; needs g++, Python 3, Pillow, numpy; ffmpeg and OpenCV enable the video and QR tests):
- framebuffer diffing (the fake LCD RAM always equals the framebuffer after `display()`), rotation, shapes, text, 1-bit/2-bit blending, UTF-8, Thai mark stacking, word wrap, clip rectangle
- WraithUI 2 (plus the keyboard widget and the 53 icons, each checked to draw only inside its own cell): layout positions (probed with custom widgets), scrolling that follows focus, clipping, tabs, dropdown/msgbox/toast, key repeat and long press, UTF-8 input editing, text area, table, events, animations, timers, screen stack, themes, pools; the WraithUI 1 and 2 tests still pass unchanged
- ESP-IDF layer: the SPI bytes it produces replayed into a model of the ST75256 RAM and compared with the framebuffer (full + partial updates, a Telex input through WraithUI), the whole library compiled warning-free with `-std=gnu++2b -Wall -Wextra`, 16 of 20 sketches compiled through the layer; **no real ESP-IDF build or flash yet**
- CasioMath (105 cases: arithmetic, every function, angle modes, exact results for fractions/surds/pi/special angles, all error kinds), CasioCalc (editing, history, Ans, S<>D, region clipping) and WraithButtonMatrix (navigation, key capture, taps, queue, drawing)
- CasioMath / CasioCalc: line editing (UTF-8 safe, capped), preview, enter, Ans, error statuses, the 8-entry history ring, scroll back, exact / decimal drawing, pi and times drawn with lines; the WraithCalc view (checked under AddressSanitizer + UBSan)
- WraithUI 3: the Telex engine (more than 110 typing cases, 200 000 random key sequences with no invalid UTF-8), editing / selection / clipboard, i18n and theme files with their errors, `create/set/build`, grid / flex / content-sized layout (positions checked), the event queue (collapse, overflow, stale handles, timers, popups), canvas primitives and pool, calendar (leap years, weekdays), menu, icon grid, scale, status bar (apps cannot cover it, slides keep it still), permission dialog, context menu, toast queue, pointer input (synthetic events), feedback hooks, text pool reclaim, scroll indicators; frames of the new widgets were looked at by eye on the host
- JPEG decoder against Pillow and against ffmpeg-made MJPEG, MJPEG splitter, C2V round trip and fuzzing, QR codes against OpenCV (all 40 version x ECC combinations)
- 1.6.0 (`v160_test`, lite and full profile): batched SPI gives the same panel contents as byte-wise SPI, the display task (std::thread on the host, also under ThreadSanitizer) never sends a frame drawn after `display()`, `blitFrame2bpp` equals `drawBitmap2bpp`, anti-aliasing coverage, smooth text, icon table / blink / map round trip, dither brightness, sharpen, auto level, `fromGray`, MJPEG splitter equal for every chunk size; the hardware JPEG glue against a mock only
- everything under AddressSanitizer + UBSan; sources build with `-std=gnu++11`; all 20 examples compile and run against stubs (`smoke.py`)

I have no per-feature measurements from the real unit (frame times, contrast range, SPI limits, how the 15 px fonts or a scanned
QR code look). The init sequence is copied from sniffed frames; `0x6E` and the delays around the OTP commands (E0/E3/E1) are unverified.

## Limits worth knowing
- Vietnamese capitals with two stacked marks (e.g. Ẩ Ẫ Ể Ổ at 12 px) lose the top pixel row in `CasioFont_VI_15.h`: the cell is 15 px tall so that 4 lines fit. `tools/font2c.py` prints a warning with the exact glyphs when you generate your own.
- WraithUI 3 touch input is tested with synthetic events only (no touch-panel driver is included); the Telex engine is the classic Telex (no auto-restore, no VNI); one modal popup at a time; the calculator view and the Telex rules have not been tried on the real unit.
- Unicode fonts are BMP only, no right-to-left, no automatic Thai word-breaking; marks are positioned by a fixed rule, not full shaping.
- QR codes stop at version 10 (what fits 63 px at 1 px per module).
- JPEG: baseline only, luma only (that is the point), no progressive.
- 1.6.0: `display()` blocks while it sends unless you turn on `setAsync(true)` (a task and a 3 KB copy). The SPI transfer itself is the Arduino / IDF driver's, not a hand-written DMA queue.
- 1.6.0 on the real unit: the 8 MHz default of the full profile, the display task on a P4 and the hardware JPEG engine are untested; use `lcd.begin(2000000)` if the picture breaks.

## License
Library code: see `LICENSE`. The font headers contain glyph data derived from third-party fonts with their own licenses:
`FONTS-LICENSE.md`.

History: `CHANGELOG.md`.
