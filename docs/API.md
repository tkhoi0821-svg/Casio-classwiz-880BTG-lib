# API reference

Generated from the headers in `src/` by `tools/gen_api.py` (do not edit by hand). Short guides: `README.md`, `docs/WRAITHUI.md`.

## CasioST75256 (core driver)
`#include <CasioST75256.h>`

> CasioST75256 - driver for the 192x63 LCD of the fake Casio fx-880BTG (ST75256-compatible) Author: GrayKazu Screen facts (found by sniffing + replaying on a real unit): * 192 visible columns, RAM columns start at offset 0x40 * 63 dot rows + 1 icon row (row 64 of the same RAM, page 15) * 4-gray mode, 2 bits per pixel, 4 vertical pixels per byte * SPI mode 0, A0 low = command, A0 high = data

### `class CasioST75256 : public Print `

- `static const int16_t WIDTH = 192` - physical size (rotation 0)
- `static const int16_t HEIGHT = 63` - dot rows; the 64th row is the icon row
- `CasioST75256(int8_t cs, int8_t a0, int8_t rst, int8_t sck = -1, int8_t sda = -1, SPIClass* spi = &SPI)` - cs, a0, rst = control pins. sck/sda are only used on ESP32 (custom SPI pins). On other boards use the default SPI pins.
- `~CasioST75256()`
- `bool begin(uint32_t spiHz = CASIO_DEFAULT_SPI_HZ, bool clearScreen = true)` - Reset, init, clear, display ON. Call after setMirror()/setColumnOffset() if you change them. spiHz default: 1 MHz on the lite profile, 8 MHz on the full profile (CASIO_DEFAULT_SPI_HZ, see CasioConfig.h).
- `void display(bool all = false)` - Send the framebuffer to the LCD. v0.3.0+: the buffer is diffed against what was last sent, and only the changed column runs of each page are transmitted (pass true to force a full refresh).
- `void markAllDirty()`
#### v1.6.0: faster output

- `bool setAsync(bool on, int8_t core = -1, uint8_t priority = 2, uint16_t stackBytes = 3072)` - Background display task (ESP32 family, FreeRTOS). With it on, display() copies the framebuffer (3 KB) and returns at once; a task diffs and sends it over SPI while your code draws the next frame. display() waits only if the previous frame is still being sent. Every other call that talks to the panel (setVop, displayOn, sleep, ...) waits for the task first. Use it from ONE thread (the one that draws). core -1 = any core. Returns false when not supported / out of memory.
- `bool asyncEnabled() const`
- `void waitDisplay()` - returns when the last display() has reached the panel (no-op when not async)
- `uint32_t bytesSent() const` - RAM bytes sent to the panel since begin() (statistics)
- `uint32_t lastFlushUs() const` - time the last flush took (display() itself when sync, the task's work when async)
- `void blitFrame2bpp(const uint8_t* frame)` - Fast copy of a packed 2bpp frame of exactly 192x63 (3024 bytes, the format of CasioJpeg / CasioC2v / readFrame2bpp) into the framebuffer. Same result as drawBitmap2bpp(0, 0, f, 192, 63) but without a call per pixel; falls back to it when the screen is rotated, clipped or inverted in software.
- `const uint8_t* frameBuffer() const` - 16 pages x 192 columns
#### panel settings

- `void setSpeed(uint32_t hz)` - change SPI clock after begin()
- `void setColumnOffset(uint8_t off)` - default 0x40
- `void setMirror(bool x, bool y)` - default x=false, y=true
- `void setA0Inverted(bool inv)` - debug only
- `void setBlockWrite(bool on)` - batched SPI (one transaction per flush, CS per run). Default: on for the full profile
- `void setInvertColors(bool inv)` - software: swap black/white when drawing
- `void setDisplayInverse(bool inv)` - hardware inverse (A6/A7)
- `void displayOn(bool on)`
- `void sleep(bool on)`
- `void setVop(uint16_t vop)` - contrast, 0..511, default 123 (0x7B)
#### clipping (v1.1.0): every drawing call is limited to this rectangle (logical coordinates)

- `void setClipRect(int16_t x, int16_t y, int16_t w, int16_t h)`
- `void clearClipRect()`
#### rotation (software, drawing only; the icon row is not rotated)

- `void setRotation(uint8_t r)` - 0 = normal 192x63, 1 = 90 deg clockwise (63x192), 2 = 180, 3 = 270.
- `uint8_t getRotation() const`
- `int16_t width() const`
- `int16_t height() const`
#### drawing (color 0 = white .. 3 = black)

- `void clear(uint8_t color = 0)` - clears the dot area, keeps the icon row
- `void drawPixel(int16_t x, int16_t y, uint8_t color = 3)`
- `uint8_t getPixel(int16_t x, int16_t y)`
- `void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color = 3)`
- `void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color = 3)`
- `void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color = 3)`
- `void drawCircle(int16_t cx, int16_t cy, int16_t r, uint8_t color = 3)`
- `void fillCircle(int16_t cx, int16_t cy, int16_t r, uint8_t color = 3)`
- `void drawFastHLine(int16_t x, int16_t y, int16_t w, uint8_t color = 3)`
- `void drawFastVLine(int16_t x, int16_t y, int16_t h, uint8_t color = 3)`
- `void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint8_t color = 3)`
- `void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint8_t color = 3)`
- `void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color = 3)`
- `void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color = 3)`
- `void drawBitmap(int16_t x, int16_t y, const uint8_t* bmp, int16_t w, int16_t h, uint8_t color = 3, int16_t bg = -1)` - 1-bit bitmap (PROGMEM ok), rows padded to whole bytes, MSB first. bg -1 = transparent.
- `size_t readFrame2bpp(uint8_t* out)` - 2-bit (4-gray) bitmap (PROGMEM ok), 4 pixels per byte, MSB first, rows padded to whole bytes. transparent = gray value to skip (-1 = draw everything). Read the dot area back (current rotation) into a packed 2bpp buffer: ((width()+3)/4) bytes per row, height() rows. Returns the byte count (3024 for rotation 0, 3072 for 90/270). Same layout drawBitmap2bpp() reads.
- `void drawBitmap2bpp(int16_t x, int16_t y, const uint8_t* bmp, int16_t w, int16_t h, int16_t transparent = -1)`
#### v0.3.0 extras

- `void fillRectDither(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t level, uint8_t c0 = 0, uint8_t c1 = 3)` - Ordered-dither fill: level 0..16 = how many of the 16 cells in a 4x4 block use c1 (rest use c0). With real grays this gives smooth gradients: e.g. fillRectDither(x,y,w,h,8,0,3).
- `void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t percent, uint8_t color = 3)`
- `void invertRect(int16_t x, int16_t y, int16_t w, int16_t h)` - c -> 3 - c inside the rectangle
- `void drawArc(int16_t cx, int16_t cy, int16_t r, int16_t startDeg, int16_t endDeg, uint8_t color = 3)` - Arc of a circle, angles in degrees: 0 = 3 o'clock, increasing clockwise (y points down).
- `void scroll(int16_t dx, int16_t dy, uint8_t fill = 0)` - Shift the dot area by (dx,dy) pixels in current-rotation coordinates; uncovered area gets `fill`.
#### v0.4.0: UI building blocks

- `void drawThickLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t thickness, uint8_t color = 3)` - Line with a square brush of `thickness` pixels.
- `void fillArc(int16_t cx, int16_t cy, int16_t rIn, int16_t rOut, int16_t a0, int16_t a1, uint8_t color = 3)` - Filled ring segment between radii rIn..rOut and angles a0..a1 (same angle convention as drawArc). Gauges: fillArc(cx, cy, 20, 26, 180, 360) draws a half ring; draw a lighter one underneath for the track.
- `void drawGraph(int16_t x, int16_t y, int16_t w, int16_t h, const int16_t* data, uint16_t n, int16_t vmin, int16_t vmax, uint8_t color = 3)` - Line graph of n samples scaled from vmin..vmax into the box (with a frame).
- `size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3)))` - print() with a format string
- `void fadeTo(uint16_t target, uint16_t ms)` - Smoothly ramp the contrast (Vop) to `target` over about `ms` milliseconds (blocking).
- `uint16_t getVop() const`
#### v1.6.0: anti-aliased drawing (uses the 2 middle grays; coordinates may be fractional)

- `void blendPixel(int16_t x, int16_t y, uint8_t color, uint8_t coverage)` - Blend `color` over the pixel already there: coverage 0..255.
- `void drawLineAA(float x0, float y0, float x1, float y1, uint8_t color = 3)` - Wu line, 1 px wide
- `void drawCircleAA(float cx, float cy, float r, uint8_t color = 3)` - 1 px ring
- `void fillCircleAA(float cx, float cy, float r, uint8_t color = 3)`
- `void fillArcAA(float cx, float cy, float r0, float r1, float a0, float a1, uint8_t color = 3)` - Ring sector with soft edges (same angles as fillArc: 0 = right, clockwise, degrees; a1 - a0 >= 360 is a full ring). r0 = inner radius, r1 = outer.
#### text (5x7 font in a 6x8 cell, works with print()/println())

- `void setCursor(int16_t x, int16_t y)`
- `void setTextSize(uint8_t s)`
- `void setTextColor(uint8_t fg, int16_t bg = -1)` - bg -1 = transparent
- `void setTextWrap(bool w)` - default true
- `void setTextSmooth(bool on)` - v1.6.0: for text size >= 2 with the built-in 5x7 font or 1-bit Unicode fonts, scale with smoothed (grayscale) edges instead of plain pixel doubling. Default on for the full profile, off for lite.
- `bool textSmooth() const`
- `void setFont(const GFXfont* f)` - Custom font (GFXfont, see gfxfont.h). With a custom font the cursor y is the text BASELINE (like Adafruit GFX); setFont(nullptr) goes back to the built-in 5x7 font (cursor y = top).
- `bool addUFont(const UFont* f)` - Unicode fonts (v0.6.0): UTF-8 text with Vietnamese, Thai, Chinese... Include a font header and add it: #include <CasioFont_VI.h>   ->  lcd.addUFont(&UFONT_VI);   lcd.print("Tiếng Việt"); Up to 4 fonts are searched in the order they were added (so you can mix e.g. VI + TH + ZH_CN). Cursor y is the top of the cell. While a font is added it replaces the built-in 5x7 font.
- `void clearUFonts()`
- `int16_t fontHeight() const` - Line height in pixels at size 1 for the active font (8 for the built-in font).
- `void drawChar(int16_t x, int16_t y, char c, uint8_t fg, int16_t bg, uint8_t size)`
- `void getTextBounds(const char* s, int16_t x, int16_t y, int16_t* x1, int16_t* y1, uint16_t* w, uint16_t* h)` - Bounding box of `s` if printed with the cursor at (x,y) (handles '\n', current font and size).
- `int16_t textWidth(const char* s) const` - width in pixels at the current size
- `void printCentered(const char* s, int16_t y)` - horizontally centered at row y
- `void printRight(const char* s, int16_t xRight, int16_t y)` - right edge of the text at xRight
#### word wrap (v1.1.0): works with the built-in, GFX and Unicode fonts (UTF-8 aware)

- `enum TextAlign : uint8_t { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT }`
- `uint16_t printWrapped(const char* s, int16_t x, int16_t y, int16_t w, uint16_t maxLines = 0, TextAlign align = ALIGN_LEFT, bool ellipsis = false)` - Print s inside a box w pixels wide, first line at (x, y) (y = top of the line, or the baseline with a GFX font). Breaks at spaces and after '-', between any two CJK characters (never before closing punctuation such as ，。！？), never between a letter and its combining marks, and inside a word that is wider than the box. '\n' forces a break. maxLines 0 = no limit; with ellipsis the last allowed line ends in "..." when text is left over. Returns the number of lines drawn; the cursor ends up below the text.
- `uint16_t measureWrapped(const char* s, int16_t w) const` - number of lines printWrapped would use
- `const char* wrapLine(const char* p, int16_t w, const char** start, size_t* len) const` - Low level: find the next wrapped line starting at p. *start/*len = the line (trailing spaces removed). Returns where the next line begins, or nullptr when the text is exhausted.
- `size_t write(uint8_t c) override`
#### icon row (FIX, SCI, arrows ...): x is the same 0..191 column space as drawing

- `void iconClear()`
- `void iconFill()`
- `void iconSet(int16_t x0, int16_t x1, bool on = true)`
- `static const uint8_t MAX_ICONS = CASIO_MAX_ICONS` - Name your own icons once you know their columns (see the IconSweep example): lcd.defineIcon(0, 8, 15);   // id 0 = columns 8..15 lcd.icon(0, true); 32 (lite) / 64 (full)
- `void defineIcon(uint8_t id, int16_t x0, int16_t x1)`
- `void icon(uint8_t id, bool on = true)`
- `int8_t iconDefine(const char* name, int16_t x0, int16_t x1)` - v1.6.0: smarter icon row. Name an icon once, then use the name; blink it; show levels; keep the column map as text. lcd.iconDefine("FIX", 8, 15);   lcd.iconOn("FIX");   lcd.iconBlink(lcd.iconId("FIX"), 500); up to 7 characters; same name again updates it. Returns the id or -1
- `int8_t iconId(const char* name) const` - -1 when unknown
- `void iconOn(const char* name, bool on = true)`
- `void iconToggle(uint8_t id)`
- `bool iconIsOn(uint8_t id) const`
- `void iconBlink(uint8_t id, uint16_t periodMs, uint8_t dutyPercent = 50, bool onWhenStopped = false)` - Blink: period in ms, duty = percent of the period it is lit. Needs iconUpdate(millis()) in loop(). period 0 stops it and leaves `on`.
- `bool iconUpdate(uint32_t nowMs)` - returns true when something changed (display() then sends only the icon row)
- `void iconLevel(uint8_t firstId, uint8_t count, uint8_t level)` - Bars: lights ids firstId .. firstId+level-1 and clears the rest of the `count` ids (battery, signal, volume ...).
- `size_t iconMapSave(char* out, size_t cap) const` - The map as text, e.g. "FIX=8-15;SCI=16-23;#5=40-47" (unnamed icons are "#id"). Save it in a file after IconSweep, load it at boot. returns the length written (0 if cap too small)
- `uint8_t iconMapLoad(const char* text)` - returns how many icons were defined
#### HAUNTED FX (v0.5.0): effects that work on the framebuffer, call display() afterwards

- `void fxSeed(uint32_t s)` - seed the effect RNG (esp_random() etc.)
- `void fxDecay(uint8_t amount = 1)` - Fade every pixel `amount` gray levels toward white: call each frame instead of clear() for ghost trails.
- `void fxNoise(uint8_t density, uint8_t maxLevel = 3)` - TV static: density 0..255 = chance a pixel is replaced by a random gray (<= maxLevel).
- `void fxScanlines(uint8_t step = 2, uint8_t dim = 1)` - CRT look: every `step`-th row is dimmed by `dim` gray levels.
- `void fxGlitch(uint8_t intensity)` - Corrupt random horizontal bands (shifted with wrap-around, above 128 some are inverted). 0..255.
- `void fxMelt(uint8_t strength = 2)` - Every column slides down by a random 0..strength pixels. Call repeatedly: the picture melts away.
- `void fxFlicker(uint8_t times = 5, uint16_t dim = 40)` - Contrast flicker like a dying lamp (blocking; needs a working setVop).
- `void fxHeartbeat(uint8_t beats = 3, uint16_t amp = 60)` - Contrast pulse: lub-dub, lub-dub (blocking; needs a working setVop).
- `void fxCrtOff(uint16_t ms = 400)` - Old TV switching off: the picture collapses to a line, then to a dot, then nothing (blocking, clears the screen).
- `void printCursed(const char* s, uint8_t intensity = 40)` - Like print(), but letters jitter and sometimes turn into garbage. intensity 0..255.
#### screenshot over a stream (v1.1.0)

- `void dumpFrame(Print& out, bool icons = true)` - Prints the dot area (current rotation) and the icon row as text: a header line, one hex line per row (2 bits per pixel, 4 pixels per byte), an ICON line and a CRC32 trailer. Capture it from the Serial Monitor and convert it to a PNG with tools/lcdshot.py. Typical use: lcd.dumpFrame(Serial);
- `bool iconGet(int16_t x)` - is the icon-row pixel at column x lit?
#### low level

- `void writeCommand(uint8_t c)`
- `void writeData(uint8_t d)`

## WraithUI (widget toolkit)
`#include <WraithUI.h>`

> WraithUI 3 - retained-mode UI toolkit for CasioST75256 (key-driven, optional pointer input, no malloc).   Author: GrayKazu Widgets : label, button, bar, slider, toggle, checkbox, list, gauge, chart, panel, textarea, input, dropdown, roller, spinbox, tabview, arc, meter, led, spinner, image, table, keyboard, custom (v1/v2) and scale, calendar, menu, iconGrid, canvas (v3) Popups  : dropdown list, msgbox, permission dialog, context menu, queued toasts; a status bar that apps cannot draw over Layout  : column / row / wrapping row / grid, flex grow, content-sized containers, scrolling that follows focus Style   : themes (4 built in + loadable from text), style classes, per-widget Style, per-widget fonts, scrollbar indicators Input   : keys (up, down, left, right, ok, back), long press, key repeat, pointer / touch, Telex typing, selection + clipboard Logic   : per-widget callbacks or a queued 

### `class WraithUI`

- `enum Key { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_OK, KEY_BACK }`
- `enum Trans { TR_NONE, TR_GLITCH, TR_STATIC, TR_MELT, TR_CRT, TR_SLIDE_LEFT, TR_SLIDE_RIGHT, TR_SLIDE_UP, TR_SLIDE_DOWN }` - slide: the new screen pushes the old one out
- `enum Align { LEFT, CENTER, RIGHT }`
- `enum Ev : uint8_t { EV_CLICK, EV_VALUE, EV_FOCUS, EV_DEFOCUS, EV_LONG, EV_CHAR, EV_OPEN, EV_CLOSE, EV_ANIM_DONE, EV_CONTEXT, EV_POINTER_DOWN, EV_POINTER_MOVE, EV_POINTER_UP, EV_KEY, EV_KEY_UP }` - events delivered to a widget's callback (see on()); the global onEvent() handler only sees EV_CLICK and EV_VALUE a context menu entry was chosen (value = entry index) canvas / custom widgets: value = x | (y << 8), relative to the widget a focused canvas gets every key itself (value = Key), BACK excepted
- `enum Layout : uint8_t { LAYOUT_NONE, LAYOUT_COLUMN, LAYOUT_ROW, LAYOUT_ROW_WRAP, LAYOUT_GRID }`
- `enum LongMode : uint8_t { LONG_CLIP, LONG_DOTS, LONG_WRAP, LONG_SCROLL }` - label text wider than the label
- `enum Prop : uint8_t { P_X, P_Y, P_W, P_H, P_VALUE, P_SCROLL_X, P_SCROLL_Y }` - animatable properties
- `enum Theme : uint8_t { THEME_LIGHT, THEME_DARK, THEME_GRAY, THEME_HAUNTED, THEME_CUSTOM }`
- `enum ChartType : uint8_t { CHART_LINE, CHART_BAR, CHART_AREA, CHART_STEP }`
- `enum ScrollbarMode : uint8_t { SB_ALWAYS, SB_AUTO_HIDE, SB_OFF }` - scroll position indicators (SB_AUTO_HIDE: fade 1.2 s after the last scroll)
- `enum Feedback : uint8_t { FB_FOCUS, FB_CLICK, FB_LONG, FB_TOGGLE, FB_VALUE, FB_SCROLL, FB_LIMIT, FB_KEY, FB_POPUP, FB_TOAST, FB_ALERT, FB_COUNT }` - what the HAL can make a sound / vibration for (onFeedback)
- `enum StatusItem : uint8_t { ST_BATTERY, ST_CHARGING, ST_WIFI, ST_BLE, ST_CAMERA, ST_MIC, ST_GPS, ST_NOTIFY, ST_COUNT }`
- `enum PermKind : uint8_t { PK_CAMERA, PK_MIC, PK_LOCATION, PK_STORAGE, PK_NETWORK, PK_BLUETOOTH, PK_SENSORS, PK_NOTIFY, PK_OTHER }`
- `enum PermResult : int8_t { PR_CANCEL = -1, PR_ALLOW = 0, PR_DENY = 1, PR_ONCE = 2 }`
- `enum EvKind : uint8_t { Q_WIDGET, Q_MSGBOX, Q_PERMISSION, Q_MENU, Q_TIMER }` - what a queued Event is about
- `enum TelexOpt : uint8_t { TELEX_MODERN_TONE = 1, TELEX_NO_INITIAL_W = 2 }`
- `static const uint8_t NONE = 0xFF` - "no widget" / "no parent" / "no tab" / pool full
- `typedef void (*Handler)(uint8_t id, int16_t value)` - global: click (button 1, list index) / value
- `typedef void (*EventCb)(uint8_t id, uint8_t ev, int16_t value, void* user)` - per widget, see on()
- `typedef void (*DrawCb)(WraithUI& ui, CasioST75256& lcd, uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h, bool focused, void* user)` - custom widget; drawing is clipped to its box
- `typedef void (*TimerCb)(void* user)`
- `typedef void (*MsgCb)(int8_t button, void* user)` - msgbox result: button index, -1 = cancelled
- `typedef void (*MenuCb)(int8_t index, void* user)` - context menu result: entry index, -1 = cancelled
- `typedef void (*PermCb)(int8_t result, void* user)` - permission dialog: PR_ALLOW / PR_DENY / PR_ONCE (BACK = PR_CANCEL)
- `typedef void (*FeedbackCb)(uint8_t kind, void* user)` - see onFeedback
- `struct Style { int8_t fg = -1, bg = -1, border = -1, borderColor = -1, radius = -1, pad = -1; const UFont* font = nullptr; }` - Per-widget look. -1 = inherit from the class / theme. fg/bg/borderColor are gray levels 0 (white) .. 3 (black), bg 4 = transparent.
- `struct MenuItem { const char* label; const MenuItem* sub; uint8_t nsub; int16_t id; const char* icon; }` - One entry of a menu widget. sub / nsub = a sub menu (opened with OK, left with BACK); id is reported by EV_CLICK.
- `struct IconItem { const uint8_t* bmp; uint8_t w, h; const char* symbol; const char* label; }` - One cell of an iconGrid: a 2-bit bitmap (bmp, w x h) or a symbol / emoji string drawn with the fallback fonts, plus a label.
- `struct PermReq { uint8_t kind; const char* name; }` - name = nullptr: the localized default for the kind
- `struct I18nEntry { const char* key; const char* text; }`
- `struct Event { uint8_t kind, id, ev, gen; int16_t value; void (*fn)(); void* user; }` - A queued event (setDeferred). For widget events (Q_WIDGET) id / ev / value are those of the callback; for popups and timers `user` is the pointer you passed with the request and value the result.
- `struct UiNode { const char* type; const char* attrs; const UiNode* kids; uint8_t nkids; }` - Declarative description for build(): type name, attribute string ("x=4 y=10 w=60 text=OK name=ok") and children.
- `struct Stats { uint8_t widgets, widgetsMax, anims, timers, queued, classes, canvasBlocks; uint16_t poolUsed, poolMax, poolWasted, canvasUsed, canvasMax, i18nUsed, i18nMax, dropped; uint32_t frames, lastDrawUs; }`
- `explicit WraithUI(CasioST75256& lcd)`
#### creating widgets (all return the widget id, or NONE when the pool is full)

- `uint8_t panel (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h)` - scr = screen number the widget belongs to. x/y = top-left in pixels, relative to the parent's content area when the widget has a parent (see setParent). w/h = 0 means "automatic" where that makes sense (labels, buttons, panels). With a status bar (see statusbar) y = 0 is the first row below the bar. container, optional border/fill; w/h 0 = fit the content
- `uint8_t label (uint8_t scr, int16_t x, int16_t y, int16_t w, const char* text, Align a = LEFT, uint16_t cap = 0)`
- `uint8_t badge (uint8_t scr, int16_t x, int16_t y, const char* text, uint16_t cap = 0)` - 1.8.0: pills, sized to their text (like a label with w = 0). badge: filled, for counts and states ("3", "NEW"). chip: outlined tag; setValue(chip, 1) fills it (selected). Both are display only; setText() changes the text and the pill resizes. Text may start with a SYM_ icon (addFallbackFont).
- `uint8_t chip (uint8_t scr, int16_t x, int16_t y, const char* text, bool selected = false, uint16_t cap = 0)`
- `uint8_t button (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* text, uint16_t cap = 0)`
- `uint8_t bar (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t value = 0, int16_t mn = 0, int16_t mx = 100)`
- `uint8_t slider (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t value, int16_t step = 1)`
- `uint8_t toggle (uint8_t scr, int16_t x, int16_t y, bool on = false)`
- `uint8_t checkbox(uint8_t scr, int16_t x, int16_t y, int16_t w, const char* text, bool checked = false, uint16_t cap = 0)`
- `uint8_t list (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* items, uint8_t n)`
- `typedef const char* (*ListCb)(uint16_t index, void* user, char* buf, uint8_t cap)` - 1.7.0: virtual list - up to 32767 rows, nothing stored per row. The callback gives the text of row `index` when it is drawn: return a pointer that stays valid until the next call (a flash string, a table entry) or fill `buf` (cap bytes) and return it. Rows may start with a SYM_ icon (see addFallbackFont). Works like list(): keys, touch, drag, setValue / value, EV_CLICK with the row index; holding UP / DOWN for more than a second jumps faster.
- `uint8_t vlist (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t count, ListCb cb, void* user = nullptr)`
- `void setCount(uint8_t vlist, uint16_t count)` - rows changed; the selection and the view are kept inside the new range
- `uint16_t count (uint8_t vlist) const`
- `void refresh (uint8_t vlist)` - the texts changed, the count did not
- `void scrollToRow(uint8_t vlist, uint16_t row, bool select = false)` - bring a row into view (select: also make it the selected row)
- `void setSmoothShapes(bool on)` - 1.7.0: round widgets (knob, gauge, spinner, LED, slider handle, switch) with anti-aliased edges (uses the 2 middle grays). Default: on for the full profile, off for lite.
- `bool smoothShapes() const`
- `uint8_t gauge (uint8_t scr, int16_t cx, int16_t cy, int16_t r, int16_t mn, int16_t mx, int16_t value = 0)` - x,y = CENTER of the half ring
- `uint8_t chart (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t* buf, uint16_t n, int16_t vmin, int16_t vmax)` - vmin == vmax: auto range
- `uint8_t textarea(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t cap = 192)` - wrapped, scrollable text / log (setEditable: an editor)
- `uint8_t input (uint8_t scr, int16_t x, int16_t y, int16_t w, uint16_t cap = 24)` - one-line editor (typeChar/backspace)
- `uint8_t dropdown(uint8_t scr, int16_t x, int16_t y, int16_t w, const char* const* items, uint8_t n)`
- `uint8_t roller (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* items, uint8_t n)` - picker, selected row centered
- `uint8_t spinbox (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t value, int16_t step = 1)`
- `uint8_t tabview (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* tabs, uint8_t n)` - children: setParent(child, tabview, tabIndex)
- `uint8_t arc (uint8_t scr, int16_t x, int16_t y, int16_t size, int16_t mn, int16_t mx, int16_t value = 0, bool interactive = true)`
- `uint8_t meter (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t value = 0, uint8_t ticks = 5)` - dial with ticks + needle
- `uint8_t led (uint8_t scr, int16_t x, int16_t y, int16_t size, uint8_t level = 3)` - level 0 (off) .. 3
- `uint8_t spinner (uint8_t scr, int16_t x, int16_t y, int16_t size)` - loading indicator
- `uint8_t image (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const uint8_t* bmp2bpp, int16_t transparent = -1)`
- `uint8_t table (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* cells, uint8_t cols, uint8_t rows, bool header = true)`
- `uint8_t keyboard(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t targetInput = NONE)` - on-screen keyboard: 5 rows, shift / symbols / space / delete / cursor / OK
- `uint8_t custom (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, DrawCb draw, void* user = nullptr, bool focusable = false)`
#### new in WraithUI 3

- `uint8_t scale (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t mn, int16_t mx, uint8_t major = 5, uint8_t minor = 4, bool interactive = false)` - Ruler with ticks and labels (w >= h: horizontal, otherwise vertical) and a pointer at `value`. interactive: LEFT/RIGHT (UP/DOWN) change it.
- `uint8_t calendar(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t year, uint8_t month, uint8_t day)` - Month view with a selected day (arrows move by day / week and change month at the edges). value() = day of month; EV_VALUE on every change, EV_CLICK on OK.
- `uint8_t menu (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const MenuItem* items, uint8_t n, const char* title = nullptr)` - Menu with sub menus: items[] must stay valid. UP/DOWN select, OK opens a sub menu or sends EV_CLICK (value = item id), BACK goes up one level.
- `uint8_t iconGrid(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t cols, const IconItem* items, uint8_t n)` - Launcher grid: icons with labels in `cols` columns, 2D arrow navigation, scrolls by rows. EV_CLICK value = index of the item.
- `uint8_t canvas (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, bool focusable = false)` - Off-screen 2-bit drawing surface shown inside the UI. The pixels live in the canvas pool; every call is bounds checked, so scripts can draw into it safely. Returns NONE when the pool or the canvas table is full.
#### widget properties

- `void setParent(uint8_t child, uint8_t parent, uint8_t tab = NONE)` - parent = panel or tabview; tab = tab index (tabview only)
- `void setLayout(uint8_t container, Layout l, uint8_t gap = 2, uint8_t pad = 2)`
- `void setGrid(uint8_t container, uint8_t cols, uint8_t gap = 2, uint8_t pad = 2)` - LAYOUT_GRID with `cols` equal columns
- `void setSpan(uint8_t child, uint8_t colSpan)` - grid: how many columns the child covers
- `void setGrow(uint8_t child, uint8_t factor)` - column / row: share the free space in proportion to the factor
- `void setScrollable(uint8_t container, bool on)` - vertical + horizontal; follows focus; scrollbars
- `void scrollTo(uint8_t container, int16_t x, int16_t y, uint16_t animMs = 0)`
- `void setTarget(uint8_t keyboard, uint8_t input)` - which input a keyboard types into
- `void setText(uint8_t id, const char* text)` - copied; truncated to the widget's capacity. "@key" = an i18n key
- `void setTextRef(uint8_t id, const char* text)` - NOT copied: must stay valid (flash strings, long texts)
- `void setTextKey(uint8_t id, const char* key)` - text follows the active language (setLanguage); key is copied
- `const char* text(uint8_t id) const`
- `void appendText(uint8_t id, const char* text)` - textarea: add text, follow the end if the view was at the end
- `void clearText(uint8_t id)`
- `void setLongMode(uint8_t label, LongMode m)`
- `void setAlign(uint8_t id, Align a)` - text alignment (label, button, input, dropdown...) / cross-axis of layouts
- `void setValue(uint8_t id, int16_t v)` - clamped; bar/gauge/slider animate toward it
- `int16_t value(uint8_t id) const`
- `void setRange(uint8_t id, int16_t mn, int16_t mx, int16_t step = 0)`
- `void setItems(uint8_t id, const char* const* items, uint8_t n)` - list, dropdown, roller, tab titles. Items starting with '@' are i18n keys
- `bool setItemsText(uint8_t id, const char* joined)` - copies "One|Two|Three" into the pools (scripts): false when they are full
- `void chartPush(uint8_t id, int16_t sample)`
- `void setChartType(uint8_t id, ChartType t)`
- `void setChartGrid(uint8_t id, uint8_t divX, uint8_t divY, bool labels = false)` - grid lines and (labels) the min / max on the left
- `void setVertical(uint8_t id, bool v)` - bar / slider orientation
- `void setVisible(uint8_t id, bool v)`
- `void setEnabled(uint8_t id, bool e)` - disabled widgets are drawn gray and skipped by focus
- `void setPos(uint8_t id, int16_t x, int16_t y)`
- `void setSize(uint8_t id, int16_t w, int16_t h)`
- `void setStyle(uint8_t id, const Style* s)` - s must outlive the widget (nullptr = theme / class)
- `void setClass(uint8_t id, const char* cls)` - a class made with defineClass(); applied under the widget's own Style
- `void setFont(uint8_t id, const UFont* f)`
- `void setKeyCapture(uint8_t id, bool on)` - A focused widget with key capture gets every key except BACK as EV_KEY / EV_KEY_UP (value = Key) instead of moving the focus or being activated: a keypad, a game board, your own editor. A focused interactive canvas always has it. BACK still leaves.
- `void setName(uint8_t id, const char* name)` - copied (up to 15 characters); find() looks widgets up by it
- `uint8_t find(const char* name) const` - NONE when there is no widget with that name
- `void focus(uint8_t id)`
- `uint8_t focused()`
- `bool exists(uint8_t id) const`
- `void remove(uint8_t id)` - frees the slot (and children) and its text; queued events for it are dropped
- `uint16_t handle(uint8_t id) const` - Ids are slots that get reused after remove(). A handle also carries a generation, so scripts can tell a stale one:
- `uint8_t fromHandle(uint16_t h) const`
#### calendar

- `void setDate(uint8_t id, int16_t year, uint8_t month, uint8_t day)`
- `int16_t calYear(uint8_t id) const`
- `uint8_t calMonth(uint8_t id) const`
- `uint8_t calDay(uint8_t id) const`
- `void markDay(uint8_t id, uint8_t day, bool on = true)` - a dot under the day
- `void setToday(uint8_t id, int16_t year, uint8_t month, uint8_t day)` - outline for today's date
- `static uint8_t daysInMonth(int16_t year, uint8_t month)`
- `static uint8_t weekday(int16_t year, uint8_t month, uint8_t day)` - 0 = Sunday
#### menu

- `bool menuBack(uint8_t id)` - up one level; false at the top
- `uint8_t menuDepth(uint8_t id) const`
- `void menuReset(uint8_t id)`
#### canvas (all coordinates inside the canvas; colors 0 white .. 3 black; out-of-range calls are ignored)

- `uint8_t* canvasBuffer(uint8_t id, uint16_t* stride = nullptr)` - raw 2bpp pixels, 4 per byte MSB first, `stride` bytes per row; call canvasChanged() after writing
- `void canvasChanged(uint8_t id)`
- `void canvasClear(uint8_t id, uint8_t color = 0)`
- `void canvasPixel(uint8_t id, int16_t x, int16_t y, uint8_t color)`
- `int canvasGet(uint8_t id, int16_t x, int16_t y)` - -1 outside
- `void canvasLine(uint8_t id, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)`
- `void canvasRect(uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color, bool fill = false)`
- `void canvasCircle(uint8_t id, int16_t cx, int16_t cy, int16_t r, uint8_t color, bool fill = false)`
- `void canvasTriangle(uint8_t id, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color, bool fill = true)`
- `void canvasBlit(uint8_t id, int16_t x, int16_t y, const uint8_t* bmp2bpp, int16_t w, int16_t h, int16_t transparent = -1)`
- `void canvasScroll(uint8_t id, int16_t dx, int16_t dy, uint8_t fill = 0)`
#### icon grid

- `void setIcons(uint8_t id, const IconItem* items, uint8_t n)`
#### theme, classes, fonts

- `void setTheme(Theme t)`
- `Theme theme() const`
- `void setDefaultFont(const UFont* f)`
- `void addFallbackFont(const UFont* f)` - glyph fallback after a widget's own font
- `void setScrollbarMode(ScrollbarMode m)` - small position indicator on every scrollable widget
- `bool defineClass(const char* name, const Style& s)` - Style classes: one Style shared by many widgets, copied into the UI (scripts need not keep it alive). Up to WRAITH_MAX_CLASSES. redefining a name updates it
- `bool registerFont(const char* name, const UFont* f)` - Fonts by name, for themes and scripts ("font=vi15"). Up to WRAITH_MAX_FONTS.
- `bool loadTheme(const char* text, size_t len = 0)` - Theme from text. Lines "key = value", sections "[theme]" and "[.classname]", "#" comments: [theme]        base = dark | light | gray | haunted     bg fg track accent panel border focus_bg focus_fg disabled radius  (0 white .. 3 black) [.title]       fg bg border border_color radius pad font  (class "title", see setClass) Returns false on the first error (lastError() says where); everything before it stays applied.
- `bool loadTheme(Stream& s)` - reads up to 1 KB from a file / stream
- `const char* lastError() const`
#### language

- `bool addLanguage(const char* code, const I18nEntry* table, uint16_t n)` - Texts starting with '@' are keys: label(0, 0, 0, 0, "@settings.wifi"). Static tables live in flash; loadLanguage parses "key = value" text into RAM (WRAITH_I18N_POOL) and takes priority over a static table with the same code.
- `bool loadLanguage(const char* code, const char* text, size_t len = 0)`
- `bool setLanguage(const char* code)` - false if unknown; texts made with "@key" / setTextKey are refreshed
- `void setFallbackLanguage(const char* code)` - used for keys missing in the active language
- `const char* language() const`
- `const char* t(const char* key) const` - translated text, or the key itself (without '@') when unknown
- `void clearLoadedLanguages()`
#### events

- `void onEvent(Handler h)` - global, compatible with WraithUI 1
- `void on(uint8_t id, EventCb cb, void* user = nullptr)`
- `void onBack(void (*h)())` - KEY_BACK when nothing else handles it
- `void onScreenLoad(void (*h)(uint8_t screen))`
- `void setDeferred(bool on)` - Event queue: with setDeferred(true) update() / key() never run your callbacks. They are queued (WRAITH_EVENT_QUEUE, repeated EV_VALUE of one widget collapse into the last one, a timer is queued once) and you take them out when you like: a slow handler can no longer freeze drawing. Call every UI function from one task; only the queue may be drained from another.
- `bool deferred() const`
- `bool pollEvent(Event& e)` - pops the oldest event; false when empty
- `uint8_t pendingEvents() const`
- `uint8_t dispatchEvents(uint8_t maxN = 8)` - pops up to maxN events and runs the callbacks they belong to
- `uint16_t droppedEvents() const`
- `void onFeedback(FeedbackCb cb, void* user = nullptr)` - Feedback: the HAL gets a call whenever the UI wants a click, a tick, a buzz ... (mask: bit n = Feedback n, default all).
- `void setFeedbackMask(uint16_t mask)`
#### screens

- `void show(uint8_t screen, Trans t = TR_NONE, uint16_t ms = 450)`
- `void push(uint8_t screen, Trans t = TR_NONE, uint16_t ms = 450)` - remember the current screen (depth 6) ...
- `bool pop(Trans t = TR_NONE, uint16_t ms = 450)` - ... and come back to it; KEY_BACK does this by default
- `uint8_t screen() const`
#### status bar

- `void statusbar(bool on, bool top = true)` - Reserves a strip (top or bottom) that is drawn over everything: apps cannot cover it, popups stay clear of it and screens slide below it. All screen coordinates then start under the bar; use workWidth() / workHeight() for the free area.
- `bool statusbarOn() const`
- `void setStatus(StatusItem item, int16_t v)` - battery 0..100 (-1 hide), charging 0/1, wifi 0..4 (-1 hide, 0 = off), ble 0 hide 1 on 2 connected, camera / mic / gps 0/1 (shown inverted while in use), notify = count
- `int16_t status(StatusItem item) const`
- `void setStatusTitle(const char* text)` - left side (5x7 font, ASCII); "@key" is translated
- `void setClock(int8_t hour, int8_t minute)` - "HH:MM" on the right; hour < 0 hides it
- `int16_t statusHeight() const`
- `int16_t workWidth() const`
- `int16_t workHeight() const`
#### popups

- `void msgbox(const char* title, const char* text, const char* b1, const char* b2 = nullptr, const char* b3 = nullptr, MsgCb cb = nullptr, void* user = nullptr)` - modal until a button is pressed (BACK = cancel, -1)
- `bool msgboxOpen() const`
- `void permissionDialog(const char* app, const PermReq* reqs, uint8_t n, PermCb cb = nullptr, void* user = nullptr)` - Asks the user to let an app use things: app name, the permissions (icon + name) and Allow / Deny / Only this time. Texts come from the language table (keys perm.allow, perm.deny, perm.once, perm.wants, perm.camera ...). UP/DOWN scroll a long list.
- `bool permissionOpen() const`
- `void contextMenu(const char* const* items, uint8_t n, MenuCb cb, void* user = nullptr)` - Context menu: a small list near the focused widget. OK picks (cb gets the index), BACK cancels (-1). items must stay valid.
- `void setContextMenu(uint8_t id, const char* const* items, uint8_t n)` - Long press on OK over this widget opens the list; EV_CONTEXT (value = index) goes to the widget. Inputs and editable text areas have a built in menu (select, copy, cut, paste ...); call this only to replace it.
- `bool contextMenuOpen() const`
- `void toast(const char* text, uint16_t ms = 1500)` - Toasts queue up (WRAITH_TOAST_QUEUE) and show one after another.
- `void clearToasts()`
- `void closeDropdown()`
#### text editing

- `void setTelex(bool on)` - Telex: typeChar("a") then typeChar("a") gives the a-circumflex, "dd" the d-stroke, s f r x j z are tones (see WraithTelex.h). It works in every input and every editable text area, also for the on-screen keyboard; off by default.
- `void setTelex(uint8_t id, bool on)` - per widget (overrides the default above)
- `void setTelexOptions(uint8_t opts)` - TELEX_MODERN_TONE ("hòa") is the default
- `bool telex(uint8_t id) const`
- `void setEditable(uint8_t textarea, bool on)` - a text area with a cursor (typeChar / backspace / arrows); OK = EV_CLICK
- `void setCursor(uint8_t id, int16_t bytePos)` - input / editable text area
- `int16_t cursor(uint8_t id) const`
- `void setSelection(uint8_t id, int16_t from, int16_t to)` - Selection: LONG press on OK opens the edit menu; "Select" then lets LEFT / RIGHT (UP / DOWN in a text area) grow the selection.
- `void selectAll(uint8_t id)`
- `void clearSelection()`
- `bool hasSelection() const`
- `bool copy()` - selection (or whole text if none) -> clipboard
- `bool cut()`
- `bool paste()` - clipboard -> cursor, replacing the selection
- `void setClipboard(const char* text)`
- `const char* clipboard() const`
#### pointer / touch

- `void pointerDown(int16_t x, int16_t y)` - Feed screen coordinates of the current rotation (an XPT2046 driver maps to them). Tap = click, drag = scroll / slide, hold = long press.
- `void pointerMove(int16_t x, int16_t y)`
- `void pointerUp(int16_t x, int16_t y)`
- `void pointer(int16_t x, int16_t y, bool down)` - from a polled panel: call every loop; edges are detected for you
#### building from descriptions

- `uint8_t create(const char* type, uint8_t parent = NONE, uint8_t screen = 0xFE)` - create() + set() are what a script needs to build a UI from a table: every property is checked, an error returns false and lastError() says why. Types: panel column row wrap grid label button bar slider toggle checkbox list gauge textarea input dropdown roller spinbox tabview arc meter led spinner keyboard scale calendar canvas. parent = a container (or NONE); screen 0xFE = the parent's. Properties: x y w h text name class visible enabled align font grow span scroll layout gap pad cols value min max step vertical long items telex editable tab focus. Numbers may be passed as text.
- `bool set(uint8_t id, const char* key, const char* value)`
- `bool set(uint8_t id, const char* key, int32_t value)`
- `uint8_t build(const UiNode& node, uint8_t parent = NONE, uint8_t screen = 0xFE)` - NONE on error (the widgets made so far stay)
#### animation and timers

- `bool animate(uint8_t id, Prop p, int16_t to, uint16_t ms, CasioEase::Ease e = CasioEase::OUT_CUBIC)` - Move a property to `to` over `ms` milliseconds. EV_ANIM_DONE is sent to the widget when it ends. Returns false if the pool is full.
- `uint8_t timer(uint16_t periodMs, TimerCb cb, void* user = nullptr, bool repeat = true)` - returns 0..WRAITH_MAX_TIMERS-1 or NONE
- `void stopTimer(uint8_t t)`
#### input and frame loop

- `void keyDown(Key k)` - long press (OK held 600 ms -> EV_LONG) and key repeat need keyUp
- `void keyUp(Key k)`
- `void key(Key k)` - a complete press
- `bool typeChar(const char* utf8)` - into the focused input (Telex applies); returns false if nothing took it
- `bool backspace()` - deletes the selection or the character before the cursor
- `bool update(uint32_t nowMs)` - Call from loop() with millis(). Redraws and calls lcd.display() only when something changed (animations ~30 fps); returns true if a frame was sent.
- `void draw()` - render the current screen into the framebuffer only
- `Stats stats() const` - pool usage, queue, frame counter, time of the last draw (microseconds)
- `static const int16_t STATUS_H = 9` - height of the status bar

## WraithButtonMatrix (keypad widget)
`#include <WraithButtonMatrix.h>`

> WraithButtonMatrix v0.1 - a custom-drawn, key-navigable button grid for WraithUI (e.g. a calculator keypad). Built on top of WraithUI::custom().   Author: GrayKazu static const char* LABELS[] = {"7","8","9","/", "4","5","6","*", "1","2","3","-", "0",".","=","+"}; WraithButtonMatrix mat(ui, lcd, LABELS, 4, 4); mat.create(screen, x, y, w, h); mat.onPress([](uint8_t index, const char* label, void* user) { ... }, &user); With WraithUI 3 create() makes the matrix capture the keys while it has the focus (WraithUI::setKeyCapture): the arrows move over the keys (with wraparound), OK presses, BACK leaves the keypad; a tap on a key (pointer / touch) presses it. create() installs the widget's event callback, so use onPress() for the result instead of ui.on(). Without WraithUI you can still drive it yourself with moveKey() / press() / draw().

### `class WraithButtonMatrix`

- `typedef void (*PressCb)(uint8_t index, const char* label, void* user)`
- `WraithButtonMatrix(WraithUI& ui, CasioST75256& lcd, const char* const* labels, uint8_t cols, uint8_t rows)` - labels: cols*rows strings, row-major. A label starting with '\0'+something is not supported; use "" for a blank/disabled cell.
- `uint8_t create(uint8_t screen, int16_t x, int16_t y, int16_t w, int16_t h)`
- `uint8_t id() const`
- `void onPress(PressCb cb, void* user = nullptr)`
- `int16_t selected() const`
- `void setSelected(int16_t idx)`
- `void setColor(uint8_t fg, uint8_t bg, uint8_t border)`
- `bool moveKey(WraithUI::Key k)` - WraithUI reports clicks via the normal event path (ui.on(id, ...)); this fires when that click lands on a non-empty cell. It is also safe to drive the matrix yourself: call moveKey()/press() from your own key handler if you are not routing through WraithUI's focus system (e.g. a dedicated calculator screen with no other focusable widgets).
- `void press()`
- `void draw(int16_t x, int16_t y, int16_t w, int16_t h, bool focused)` - blank cell: no button drawn

## WraithTelex (Vietnamese Telex engine)
`#include <WraithTelex.h>`

> WraithTelex - Vietnamese Telex input engine (pure functions, no UI or LCD dependency).   Author: GrayKazu Typing "aa" gives a-circumflex, "dd" gives d-stroke, "uow" gives the horned pair, and s f r x j z are the tone keys. The engine works on the word before the cursor: WraithUI cuts that word out of the input, asks apply() what the typed key turns it into and puts the result back (WraithUI does this for you when Telex is on, see WraithUI::setTelex). char out[40]; int n = WraithTelex::apply("tie\xE1\xBA\xBF", 6, 'n', 0, out, sizeof(out));     // -1: "n" is just a letter Rules are checked against Vietnamese syllable structure (onset + vowel group + coda, tone limits on c/ch/p/t endings), so most English words are left alone ("first", "class"); a key that would make an impossible syllable is typed as a letter. Pressing the same key again undoes a transformation and types the key ("aaa" giv

### `class WraithTelex`

- `enum Opt : uint8_t { MODERN_TONE = 1, NO_INITIAL_W = 2 }` - tone on the second vowel of oa / oe / uy (hoa-huyen = "hòa", "thủy"); off = classic ("hoà", "thuỷ") a lone "w" stays "w" instead of becoming "ư"
- `static int apply(const char* word, size_t wordLen, char key, uint8_t opts, char* out, size_t cap)` - word = the text from the start of the current word to the cursor (UTF-8), key = the ASCII letter just typed. Returns the length of the replacement for the whole word (written to out, NUL terminated), or -1 when the key is a plain letter that the caller should insert as it is.
- `static size_t wordStart(const char* text, size_t cursor)` - Byte offset where the word before `cursor` starts (letters of the Latin / Vietnamese alphabet, at most 15).
- `static int decode(const char* s, uint32_t* cp)` - Decode one UTF-8 character at s (returns bytes used, 0 at the end of string / on bad data).
- `static bool isLetter(uint32_t cp)` - Is this code point a letter the engine understands (ASCII letter, Vietnamese vowel with marks, d-stroke)?

## WraithCalc (calculator view)
`#include <WraithMath.h>`

> WraithCalc - a calculator view for WraithUI built on CasioMath (natural display: fractions, roots, powers).   Author: GrayKazu static WraithUI ui(lcd);  static WraithCalc calc(ui); calc.begin(0, 0, 0, 192, 63);                 // an expression editor on top, the natural display below ui.typeChar("1"); ui.typeChar("/"); ...       // or an on-screen keyboard / your own keys: calc.insert("sqrt(") While you type, the expression is evaluated on every change. A complete expression shows its natural display and result (exact when CasioMath can: 1/3+1/6 gives 1/2, toggle with toggleExact()); an unfinished one keeps showing the last good result. OK in the editor commits the result to Ans and calls onResult; a wrong expression shows "Syntax ERROR" / "Math ERROR" with the position of the fault. Include this header and link WraithMath.cpp + CasioMath.cpp (the Arduino IDE does it for you).

### `class WraithCalc`

- `typedef void (*ResultCb)(double value, bool exact, void* user)`
- `explicit WraithCalc(WraithUI& ui)`
- `uint8_t begin(uint8_t screen, int16_t x, int16_t y, int16_t w, int16_t h)` - Creates the editor (a one-line input, cap = WRAITH 150 chars) and the display below it. Returns the editor's id.
- `void insert(const char* text)` - type text at the cursor ("sqrt(", "pi", "Ans" ...)
- `void ac()` - clear the expression
- `void del()`
- `void evaluate()` - evaluate the current text now (also done on every change)
- `bool commit()` - like OK: store the result in Ans, call onResult. false when the expression is not valid
- `void toggleExact()`
- `void setAngle(CasioMath::Angle a)`
- `void onResult(ResultCb cb, void* user = nullptr)`
- `CasioMath& math()`
- `CasioMath::Status status() const`
- `uint8_t editor() const`
- `uint8_t view() const`
- `bool hasResult() const`

## CasioMath (expression engine, natural display)
`#include <CasioMath.h>`

> CasioMath v0.1 - expression engine with Casio-style "natural display" for CasioST75256.   Author: GrayKazu

### `class CasioMath`

- `enum Angle : uint8_t { DEG, RAD, GRAD }`
- `enum Status : uint8_t { OK, SYNTAX_ERROR, MATH_ERROR, STACK_ERROR }`
- `static const uint16_t MAX_NODES = 176`
- `static const uint16_t CASIO_MAX_INPUT = 150`
- `Status evaluate(const char* expr)`
- `Status status() const`
- `int16_t errorPos() const`
- `double value() const`
- `bool isExact() const`
- `struct Ex { int64_t p, q, r; int8_t k; }`
- `bool exactParts(int64_t* p, int64_t* q, int64_t* r, int8_t* k) const`
- `static bool exNorm(Ex* e)`
- `void setAngle(Angle a)`
- `Angle angle() const`
- `void setVar(char name, double v)`
- `double var(char name) const`
- `void commitAns()`
- `double ans() const`
- `static void formatDecimal(double v, char* out, size_t n, uint8_t digits = 10)`
- `struct Box { int16_t w, h, base; }`
- `Box measureInput(CasioST75256& lcd)`
- `Box measureResult(CasioST75256& lcd, bool exact = true)`
- `Box drawInput(CasioST75256& lcd, int16_t x, int16_t y, uint8_t color = 3)`
- `Box drawResult(CasioST75256& lcd, int16_t x, int16_t y, bool exact = true, uint8_t color = 3)`

## CasioCalc (calculator app: editing, history, Ans)
`#include <CasioCalc.h>`

> CasioCalc v0.1 - calculator "app" on top of CasioMath + CasioST75256: input editing, history, S<>D toggle.   Author: GrayKazu CasioCalc calc(lcd); calc.typeChar("2"); calc.typeChar("+"); calc.typeChar("3"); calc.enter();                 // evaluate, push to history, become the new "Ans" calc.draw();  lcd.display();  // shows the input line, the result (exact or decimal), and scrolls the history above it Designed to be driven by a WraithUI buttonmatrix (see WraithUI::buttonmatrix) or any other key source: typeChar() takes the same strings a button would carry ("7", "sin(", "sqrt(", "+", "^", ".", "\xCF\x80" for pi ...).

### `class CasioCalc`

- `static const uint8_t MAX_HISTORY = 8` - past input/result pairs kept for scrolling
- `static const uint16_t LINE_CAP = CasioMath::CASIO_MAX_INPUT`
- `explicit CasioCalc(CasioST75256& lcd, int16_t x = 0, int16_t y = 0, int16_t w = 0, int16_t h = 0)`
#### editing the current line (cursor-aware, UTF-8 safe)

- `bool typeChar(const char* s)` - insert at the cursor; rejects what would overflow the line
- `bool backspace()`
- `void moveCursor(int dir)` - -1 / +1, steps over whole UTF-8 characters
- `void clearLine()`
- `const char* line() const`
- `uint16_t cursor() const`
#### evaluating

- `CasioMath::Status preview()` - Parses the current line live (so draw() can show a result preview before Enter); does not touch history/Ans.
- `CasioMath::Status enter()` - Evaluates, appends to history, commits Ans, and clears the line for the next entry. Returns the status.
- `void clearHistory()`
- `uint8_t historyCount() const`
- `const char* historyInput(uint8_t i) const`
#### display mode and settings

- `void setExact(bool e)` - S<>D: show the exact form (fractions, surds, pi) when available
- `bool exact() const`
- `void toggleExact()`
- `void setAngle(CasioMath::Angle a)`
- `CasioMath::Angle angle() const`
- `CasioMath& math()` - for setVar(), ans(), etc.
#### rendering

- `void setRegion(int16_t x, int16_t y, int16_t w, int16_t h)`
- `void scrollBack(int16_t lines)` - look at older history; new input snaps back to the latest
- `void draw(uint8_t color = 3)` - clears the region and redraws; call lcd.display() yourself afterwards

## CasioConsole
`#include <CasioConsole.h>`

> CasioConsole v0.1 - scrolling text terminal with scrollback for CasioST75256.   Author: GrayKazu A Print object: console.println("boot ok"); console.printf-style via snprintf is up to you. Word-wraps by pixel width using whatever font the lcd currently has (5x7, GFX font, or a Unicode UFont: UTF-8 sequences are never split). Keeps the last MAX_LINES lines; scrollBack() looks at older ones. draw() renders into the framebuffer (region cleared first); call lcd.display() afterwards.

### `class CasioConsole : public Print `

- `static const uint8_t MAX_LINES = 24` - ring of logical lines
- `static const uint8_t LINE_BYTES = 80` - bytes per line (long lines wrap earlier if needed)
- `explicit CasioConsole(CasioST75256& lcd, int16_t x = 0, int16_t y = 0, int16_t w = 0, int16_t h = 0)` - Region in logical lcd coordinates; w/h <= 0 means "to the right/bottom edge".
- `size_t write(uint8_t c) override`
- `void clear()`
- `void setColor(uint8_t fg)`
- `void showCursor(bool on)` - underscore after the last character
- `void scrollBack(int16_t lines)` - >0 = look at older lines, <0 = newer; clamped. New output snaps back to the bottom.
- `uint16_t lineCount() const`
- `const char* line(uint16_t i) const` - i = 0 oldest kept line, lineCount()-1 = current line
- `void draw()`

## CasioQR
`#include <CasioQR.h>`

> CasioQR v0.1 - QR code generator for CasioST75256 (versions 1..10, numeric / alphanumeric / byte modes).   Author: GrayKazu CasioQR qr; if (qr.encode("https://example.com")) qr.drawCentered(lcd);          // picks the biggest scale that fits 192x63 lcd.display(); Version 10 (57x57 modules, up to 271 bytes at ECC_L) is the largest that still fits the 63-pixel-high screen at 1 px per module. Short texts give bigger modules, which scan much more easily from a phone: version 1-2 (up to 32 bytes at ECC_L) is drawn at 2 px per module with a quiet zone. A Wi-Fi sign-in code: qr.wifi(ssid, password) then drawCentered().

### `class CasioQR`

- `enum Ecc : uint8_t { ECC_L = 0, ECC_M = 1, ECC_Q = 2, ECC_H = 3 }`
- `static const uint8_t MAX_VERSION = 10`
- `bool encode(const char* text, Ecc ecc = ECC_L, bool boostEcc = true, uint8_t minVersion = 1)` - Encode text (UTF-8 bytes). Picks numeric / alphanumeric / byte mode and the smallest version that fits. boostEcc: raise the error correction level for free when the chosen version has room. Returns false if the text does not fit version MAX_VERSION at the requested level.
- `bool wifi(const char* ssid, const char* password, const char* type = "WPA", Ecc ecc = ECC_M)` - "WIFI:T:WPA;S:<ssid>;P:<password>;;" with the required escaping (type: "WPA", "WEP" or "nopass").
- `uint8_t version() const` - 0 = nothing encoded
- `uint8_t size() const` - modules per side
- `Ecc ecc() const`
- `uint8_t mask() const`
- `bool module(int8_t x, int8_t y) const`
- `uint8_t bestScale(int16_t availW, int16_t availH, uint8_t quiet = 2) const` - Largest integer module size for which size()*scale + 2*quiet*scale fits in availW x availH (0 = does not fit).
- `void draw(CasioST75256& lcd, int16_t x, int16_t y, uint8_t scale, uint8_t quiet = 2, uint8_t dark = 3, uint8_t light = 0)` - Draw at (x, y), the top-left of the quiet zone. quiet = white border in modules (4 is the spec, 2 works on screens).
- `uint8_t drawCentered(CasioST75256& lcd, uint8_t quiet = 2, uint8_t dark = 3, uint8_t light = 0)` - Centered in the lcd (current rotation) with the best scale; returns the scale used (0 = too big for the screen).
- `static uint16_t capacityBytes(uint8_t version, Ecc ecc)` - Capacity in bytes (byte mode) of a version at an ECC level.

## CasioJpeg
`#include <CasioJpeg.h>`

> CasioJpeg v0.1 - baseline JPEG -> 192x63 4-gray (2 bits per pixel) decoder for CasioST75256.   Author: GrayKazu * Luma only: chroma blocks are entropy-decoded and skipped, so it is much faster than a full decoder. * Decodes at 1/1, 1/2, 1/4 or 1/8 scale (reduced IDCT) when the source is much bigger than the LCD. * Box-filter resize into 192x63 (stretch / letterbox / crop-fill), then 4-level quantisation with ordered (stable, flicker-free for video) or Floyd-Steinberg dithering. * Output = 63 rows x 48 bytes, 4 pixels per byte MSB first, 0 = white .. 3 = black: exactly what lcd.drawBitmap2bpp(0, 0, buf, 192, 63) draws. * Supports baseline / extended-sequential Huffman JPEG, 1 or 3 components, any common subsampling, restart markers, custom Huffman tables. Not supported: progressive, arithmetic coding, 12-bit, CMYK. Uses about 50 KB of heap (one 192x63 accumulator) on the first decode.

### `class CasioJpeg`

- `static const int16_t OUT_W = 192, OUT_H = 63`
- `static const size_t FRAME_BYTES = OUT_W * OUT_H / 4` - 3024
- `enum Fit : uint8_t { STRETCH, FIT, FILL }` - ignore aspect / letterbox / crop to fill
- `enum Dither : uint8_t { DITHER_NONE, DITHER_BAYER, DITHER_FLOYD, DITHER_BAYER8, DITHER_ATKINSON, DITHER_SIERRA }` - 1.6.0: 8x8 ordered (finer, still stable for video), Atkinson (crisp, keeps highlights), Sierra Lite (soft)
- `enum Result : int8_t { OK = 0, ERR_FORMAT = -1, ERR_TRUNCATED = -2, ERR_UNSUPPORTED = -3, ERR_DATA = -4, ERR_SIZE = -5, ERR_MEMORY = -6 }`
- `CasioJpeg()`
- `~CasioJpeg()`
- `Result decode(const uint8_t* jpg, size_t len, uint8_t* out)` - Decode one JPEG held in memory into `out` (FRAME_BYTES bytes). `out` is only written on success.
#### look

- `void setFit(Fit f)`
- `void setDither(Dither d)`
- `void setBrightness(int16_t b)` - -255..255 added to luma
- `void setContrast(float c)` - 1.0 = unchanged
- `void setGamma(float g)` - >1 brightens midtones
- `void setInvert(bool i)` - bright pixels -> black
- `void setBackground(uint8_t lvl)` - letterbox bars: 0 white .. 3 black
#### 1.6.0

- `void setSharpen(float amount)` - unsharp mask on the 192x63 luma before dithering; 0 = off, 0.5..1.5 typical
- `void setAutoLevel(bool on, uint8_t smooth = 0)` - Stretch each frame's brightness range (1st..99th percentile) to the full range. smooth 0 = every frame on its own (stills); 1..7 = weight in eighths of the previous frame's range, so video does not pump (5 is a good start).
- `bool useHardware(bool on)` - Decode with the ESP32-P4 hardware JPEG engine when the build has it (CASIO_HAS_HW_JPEG); a frame the engine refuses (progressive, odd sampling ...) falls back to the software decoder. Returns false when this build has no hardware decoder.
- `bool hardwareActive() const`
- `Result fromGray(const uint8_t* gray, uint16_t w, uint16_t h, size_t stride, uint8_t* out)` - Resize + dither any 8-bit luma image (a camera Y plane, a render, ...) into `out` with the same fit / look settings as decode().
- `Result grayBegin(uint16_t w, uint16_t h)` - The same, one row at a time (1.8.0): the image never has to be in memory. grayBegin(w, h); grayRow(0..h-1, row of w luma bytes) in order; grayEnd(out).
- `void grayRow(uint16_t y, const uint8_t* row)`
- `Result grayEnd(uint8_t* out)`
#### info about the last decoded frame

- `uint16_t srcWidth() const`
- `uint16_t srcHeight() const`
- `uint8_t scaleShift() const` - IDCT reduction used (0..3)
- `const uint8_t* gray() const` - 192x63 luma after brightness/contrast/gamma

## CasioMjpegReader / CasioMjpegPlayer
`#include <CasioMjpeg.h>`

> CasioMjpeg v0.1 - MJPEG stream splitter + player for CasioST75256 / CasioJpeg.   Author: GrayKazu Works with anything that is an Arduino Stream: a File on LittleFS/SD, a WiFiClient (HTTP multipart MJPEG from an ESP32-CAM...), Serial. Frames are found by walking the JPEG markers, so multipart boundaries, junk between frames and embedded EXIF thumbnails are all fine.

### `class CasioMjpegReader`

- `CasioMjpegReader(Stream& s, uint8_t* buf, size_t cap)` - buf: memory that holds one frame at a time (cap bytes: size it for your biggest frame, 16-32 KB is typical)
- `bool poll(size_t* len)` - Consume the bytes that are available. Returns true when a complete frame (SOI..EOI) is in buf; *len = its size. Never blocks: call it again later if it returns false. Oversized frames are dropped.
- `void reset()` - call after seeking the stream
- `uint32_t dropped() const`
- `uint32_t frames() const`
- `const uint8_t* buffer() const` - holds the frame after poll() returned true
### `class CasioMjpegPlayer`

- `CasioMjpegPlayer(CasioST75256& lcd, Stream& s, uint8_t* frameBuf, size_t cap)`
- `CasioJpeg& decoder()` - fit, dither, brightness, contrast, gamma...
- `void setFps(float fps)` - 0 = show frames as they arrive
- `bool update(uint32_t nowMs)` - Call from loop() with millis(). Decodes and shows at most one frame; late frames are skipped to catch up. Returns true when a frame was shown.
- `void reset()`
- `uint32_t shown() const`
- `uint32_t skipped() const` - dropped to keep the frame rate
- `uint32_t errors() const` - frames the decoder rejected
- `uint32_t lastDecodeMs() const`
- `int8_t lastResult() const`
- `const uint8_t* frame() const` - last decoded 192x63 2bpp frame

## CasioC2vPlayer
`#include <CasioC2v.h>`

> CasioC2v v0.1 - player for pre-baked 192x63 4-gray video (.c2v, made with tools/c2vtool.py).   Author: GrayKazu No JPEG decoding at all: frames are stored as delta + run-length coded 2bpp, so a frame costs microseconds to unpack and the whole clip is tiny for mostly-static scenes. Works on any Arduino Stream (LittleFS/SD File, ...), reads without blocking (data may arrive in pieces), and can loop when you give it a rewind function.

### `class CasioC2vPlayer`

- `static const size_t FRAME_BYTES = 3024`
- `typedef bool (*Rewind)(Stream&)` - e.g. [](Stream& s) { return ((File&)s).seek(0); }
- `CasioC2vPlayer(CasioST75256& lcd, Stream& s)`
- `void setLoop(bool loop, Rewind r = nullptr)`
- `void setFps(float fps)` - 0 = file's rate, <0 = no pacing, >0 = that rate
- `bool update(uint32_t nowMs)` - Call from loop() with millis(). Shows at most one frame. Late frames are unpacked (they may be deltas) but not drawn, so playback keeps its speed. Returns true when a frame was shown.
- `void reset()` - after you seeked the stream to 0 yourself
- `bool finished() const` - played everything and not looping
- `bool failed() const` - corrupt stream: call reset() after rewinding
- `uint32_t frameIndex() const` - frames consumed in the current pass
- `uint32_t frameCount() const`
- `float fps() const`
- `uint32_t shown() const`
- `uint32_t skipped() const`
- `const uint8_t* frame() const` - last unpacked frame

## CasioTween / CasioEase
`#include <CasioTween.h>`

> CasioTween - easing functions and a tiny time-based tween (no allocation).   Author: GrayKazu CasioTween t; t.start(0, 100, millis(), 400, CasioEase::OUT_BOUNCE); float v = t.value(millis());      // 0..100, exactly 100 once finished

### `struct CasioTween`

- `void start(float f, float t, uint32_t now, uint32_t ms, CasioEase::Ease e = CasioEase::OUT_CUBIC)`
- `bool done(uint32_t now) const`
- `float value(uint32_t now) const`

## UFont / UGlyph (Unicode font format)
`#include <CasioUFont.h>`

> Unicode bitmap font format used by CasioST75256 (build fonts with tools/font2c.py).

### `struct UGlyph`

### `struct UFont`


## GFXfont (Adafruit GFX font format)
`#include <gfxfont.h>`

> Font structs, binary-compatible with Adafruit GFX fonts (same include guard, so both libraries can coexist). Fonts made with Adafruit's fontconvert, or the FreeSans*/FreeMono* headers, work with CasioST75256::setFont().

