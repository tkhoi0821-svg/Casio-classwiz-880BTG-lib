// WraithUI 3 - retained-mode UI toolkit for CasioST75256 (key-driven, optional pointer input, no malloc).   Author: GrayKazu
//
// Widgets : label, button, bar, slider, toggle, checkbox, list, gauge, chart, panel, textarea, input, dropdown, roller, spinbox,
//           tabview, arc, meter, led, spinner, image, table, keyboard, custom (v1/v2) and scale, calendar, menu, iconGrid, canvas (v3)
// Popups  : dropdown list, msgbox, permission dialog, context menu, queued toasts; a status bar that apps cannot draw over
// Layout  : column / row / wrapping row / grid, flex grow, content-sized containers, scrolling that follows focus
// Style   : themes (4 built in + loadable from text), style classes, per-widget Style, per-widget fonts, scrollbar indicators
// Input   : keys (up, down, left, right, ok, back), long press, key repeat, pointer / touch, Telex typing, selection + clipboard
// Logic   : per-widget callbacks or a queued event stream, animations, timers, screen stack, transitions, feedback hooks (beep / haptics)
// Text    : UTF-8 everywhere, i18n keys ("@settings.wifi"), Vietnamese Telex, fallback fonts for icons
// Fixed pools: WRAITH_MAX_WIDGETS widgets, WRAITH_TEXT_POOL bytes of text, WRAITH_MAX_ANIMS animations, WRAITH_MAX_TIMERS timers, ...
#pragma once
#include "CasioST75256.h"
#include "CasioTween.h"
// Pool sizes below follow the build profile (CasioConfig.h): the first number is the lite value, the second the full one.

#ifndef WRAITH_MAX_WIDGETS
#define WRAITH_MAX_WIDGETS CASIO_PICK(40, 200)
#endif
#ifndef WRAITH_TEXT_POOL
#define WRAITH_TEXT_POOL CASIO_PICK(2048, 16384)
#endif
#ifndef WRAITH_MAX_ANIMS
#define WRAITH_MAX_ANIMS CASIO_PICK(8, 24)
#endif
#ifndef WRAITH_MAX_TIMERS
#define WRAITH_MAX_TIMERS CASIO_PICK(4, 12)
#endif
#ifndef WRAITH_EVENT_QUEUE
#define WRAITH_EVENT_QUEUE CASIO_PICK(16, 64)          // queued events (see setDeferred)
#endif
#ifndef WRAITH_MAX_CLASSES
#define WRAITH_MAX_CLASSES CASIO_PICK(8, 16)           // style classes (defineClass)
#endif
#ifndef WRAITH_TOAST_QUEUE
#define WRAITH_TOAST_QUEUE CASIO_PICK(4, 8)
#endif
#ifndef WRAITH_CLIP_SIZE
#define WRAITH_CLIP_SIZE CASIO_PICK(96, 512)            // clipboard bytes (0 = no clipboard)
#endif
#ifndef WRAITH_CANVAS_POOL
#define WRAITH_CANVAS_POOL CASIO_PICK(4096, 32768)        // bytes for canvas widgets, 2 bits per pixel (0 = no canvas); a full screen is 3024
#endif
#ifndef WRAITH_MAX_CANVAS
#define WRAITH_MAX_CANVAS CASIO_PICK(4, 8)
#endif
#ifndef WRAITH_I18N_POOL
#define WRAITH_I18N_POOL CASIO_PICK(1024, 8192)          // bytes for languages loaded at run time (loadLanguage), 0 = static tables only
#endif
#ifndef WRAITH_I18N_MAX
#define WRAITH_I18N_MAX CASIO_PICK(40, 160)             // entries for languages loaded at run time
#endif
#ifndef WRAITH_I18N_LANGS
#define WRAITH_I18N_LANGS CASIO_PICK(4, 8)
#endif
#ifndef WRAITH_ITEM_PTRS
#define WRAITH_ITEM_PTRS CASIO_PICK(32, 128)            // item pointers for setItemsText()
#endif
#ifndef WRAITH_MAX_MENUS
#define WRAITH_MAX_MENUS CASIO_PICK(2, 6)
#endif
#ifndef WRAITH_MAX_VLISTS
#define WRAITH_MAX_VLISTS CASIO_PICK(2, 6)             // virtual lists (vlist)
#endif
#ifndef WRAITH_MAX_FONTS
#define WRAITH_MAX_FONTS CASIO_PICK(6, 12)             // fonts registered by name (registerFont)
#endif
#if WRAITH_MAX_WIDGETS > 254
#error "WRAITH_MAX_WIDGETS must be 254 or less (ids are 8 bit, 255 = none)"
#endif

class WraithUI {
 public:
  enum Key   { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_OK, KEY_BACK };
  enum Trans { TR_NONE, TR_GLITCH, TR_STATIC, TR_MELT, TR_CRT,
               TR_SLIDE_LEFT, TR_SLIDE_RIGHT, TR_SLIDE_UP, TR_SLIDE_DOWN };   // slide: the new screen pushes the old one out
  enum Align { LEFT, CENTER, RIGHT };
  // events delivered to a widget's callback (see on()); the global onEvent() handler only sees EV_CLICK and EV_VALUE
  enum Ev : uint8_t { EV_CLICK, EV_VALUE, EV_FOCUS, EV_DEFOCUS, EV_LONG, EV_CHAR, EV_OPEN, EV_CLOSE, EV_ANIM_DONE,
                      EV_CONTEXT,                                  // a context menu entry was chosen (value = entry index)
                      EV_POINTER_DOWN, EV_POINTER_MOVE, EV_POINTER_UP,   // canvas / custom widgets: value = x | (y << 8), relative to the widget
                      EV_KEY, EV_KEY_UP };                         // a focused canvas gets every key itself (value = Key), BACK excepted
  enum Layout : uint8_t { LAYOUT_NONE, LAYOUT_COLUMN, LAYOUT_ROW, LAYOUT_ROW_WRAP, LAYOUT_GRID };
  enum LongMode : uint8_t { LONG_CLIP, LONG_DOTS, LONG_WRAP, LONG_SCROLL };     // label text wider than the label
  enum Prop : uint8_t { P_X, P_Y, P_W, P_H, P_VALUE, P_SCROLL_X, P_SCROLL_Y };  // animatable properties
  enum Theme : uint8_t { THEME_LIGHT, THEME_DARK, THEME_GRAY, THEME_HAUNTED, THEME_CUSTOM };
  enum ChartType : uint8_t { CHART_LINE, CHART_BAR, CHART_AREA, CHART_STEP };
  enum ScrollbarMode : uint8_t { SB_ALWAYS, SB_AUTO_HIDE, SB_OFF };            // scroll position indicators (SB_AUTO_HIDE: fade 1.2 s after the last scroll)
  // what the HAL can make a sound / vibration for (onFeedback)
  enum Feedback : uint8_t { FB_FOCUS, FB_CLICK, FB_LONG, FB_TOGGLE, FB_VALUE, FB_SCROLL, FB_LIMIT, FB_KEY, FB_POPUP, FB_TOAST, FB_ALERT, FB_COUNT };
  enum StatusItem : uint8_t { ST_BATTERY, ST_CHARGING, ST_WIFI, ST_BLE, ST_CAMERA, ST_MIC, ST_GPS, ST_NOTIFY, ST_COUNT };
  enum PermKind : uint8_t { PK_CAMERA, PK_MIC, PK_LOCATION, PK_STORAGE, PK_NETWORK, PK_BLUETOOTH, PK_SENSORS, PK_NOTIFY, PK_OTHER };
  enum PermResult : int8_t { PR_CANCEL = -1, PR_ALLOW = 0, PR_DENY = 1, PR_ONCE = 2 };
  enum EvKind : uint8_t { Q_WIDGET, Q_MSGBOX, Q_PERMISSION, Q_MENU, Q_TIMER };   // what a queued Event is about
  enum TelexOpt : uint8_t { TELEX_MODERN_TONE = 1, TELEX_NO_INITIAL_W = 2 };
  static const uint8_t NONE = 0xFF;                       // "no widget" / "no parent" / "no tab" / pool full

  typedef void (*Handler)(uint8_t id, int16_t value);                         // global: click (button 1, list index) / value
  typedef void (*EventCb)(uint8_t id, uint8_t ev, int16_t value, void* user); // per widget, see on()
  typedef void (*DrawCb)(WraithUI& ui, CasioST75256& lcd, uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h,
                         bool focused, void* user);                          // custom widget; drawing is clipped to its box
  typedef void (*TimerCb)(void* user);
  typedef void (*MsgCb)(int8_t button, void* user);                           // msgbox result: button index, -1 = cancelled
  typedef void (*MenuCb)(int8_t index, void* user);                           // context menu result: entry index, -1 = cancelled
  typedef void (*PermCb)(int8_t result, void* user);                          // permission dialog: PR_ALLOW / PR_DENY / PR_ONCE (BACK = PR_CANCEL)
  typedef void (*FeedbackCb)(uint8_t kind, void* user);                       // see onFeedback
  // Per-widget look. -1 = inherit from the class / theme. fg/bg/borderColor are gray levels 0 (white) .. 3 (black), bg 4 = transparent.
  struct Style { int8_t fg = -1, bg = -1, border = -1, borderColor = -1, radius = -1, pad = -1; const UFont* font = nullptr; };
  // One entry of a menu widget. sub / nsub = a sub menu (opened with OK, left with BACK); id is reported by EV_CLICK.
  struct MenuItem { const char* label; const MenuItem* sub; uint8_t nsub; int16_t id; const char* icon; };
  // One cell of an iconGrid: a 2-bit bitmap (bmp, w x h) or a symbol / emoji string drawn with the fallback fonts, plus a label.
  struct IconItem { const uint8_t* bmp; uint8_t w, h; const char* symbol; const char* label; };
  struct PermReq { uint8_t kind; const char* name; };                         // name = nullptr: the localized default for the kind
  struct I18nEntry { const char* key; const char* text; };
  // A queued event (setDeferred). For widget events (Q_WIDGET) id / ev / value are those of the callback; for popups and timers
  // `user` is the pointer you passed with the request and value the result.
  struct Event { uint8_t kind, id, ev, gen; int16_t value; void (*fn)(); void* user; };
  // Declarative description for build(): type name, attribute string ("x=4 y=10 w=60 text=OK name=ok") and children.
  struct UiNode { const char* type; const char* attrs; const UiNode* kids; uint8_t nkids; };
  struct Stats { uint8_t widgets, widgetsMax, anims, timers, queued, classes, canvasBlocks; uint16_t poolUsed, poolMax, poolWasted, canvasUsed, canvasMax, i18nUsed, i18nMax, dropped; uint32_t frames, lastDrawUs; };

  explicit WraithUI(CasioST75256& lcd);

  // ================= creating widgets (all return the widget id, or NONE when the pool is full) =================
  // scr = screen number the widget belongs to. x/y = top-left in pixels, relative to the parent's content area when
  // the widget has a parent (see setParent). w/h = 0 means "automatic" where that makes sense (labels, buttons, panels).
  // With a status bar (see statusbar) y = 0 is the first row below the bar.
  uint8_t panel   (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h);                  // container, optional border/fill; w/h 0 = fit the content
  uint8_t label   (uint8_t scr, int16_t x, int16_t y, int16_t w, const char* text, Align a = LEFT, uint16_t cap = 0);
  // 1.8.0: pills, sized to their text (like a label with w = 0). badge: filled, for counts and states ("3", "NEW"). chip: outlined tag; setValue(chip, 1) fills it
  // (selected). Both are display only; setText() changes the text and the pill resizes. Text may start with a SYM_ icon (addFallbackFont).
  uint8_t badge   (uint8_t scr, int16_t x, int16_t y, const char* text, uint16_t cap = 0);
  uint8_t chip    (uint8_t scr, int16_t x, int16_t y, const char* text, bool selected = false, uint16_t cap = 0);
  uint8_t button  (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* text, uint16_t cap = 0);
  uint8_t bar     (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t value = 0, int16_t mn = 0, int16_t mx = 100);
  uint8_t slider  (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t value, int16_t step = 1);
  uint8_t toggle  (uint8_t scr, int16_t x, int16_t y, bool on = false);
  uint8_t checkbox(uint8_t scr, int16_t x, int16_t y, int16_t w, const char* text, bool checked = false, uint16_t cap = 0);
  uint8_t list    (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* items, uint8_t n);
  // 1.7.0: virtual list - up to 32767 rows, nothing stored per row. The callback gives the text of row `index` when it is drawn: return a pointer that stays valid
  // until the next call (a flash string, a table entry) or fill `buf` (cap bytes) and return it. Rows may start with a SYM_ icon (see addFallbackFont). Works like list():
  // keys, touch, drag, setValue / value, EV_CLICK with the row index; holding UP / DOWN for more than a second jumps faster.
  typedef const char* (*ListCb)(uint16_t index, void* user, char* buf, uint8_t cap);
  uint8_t vlist   (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t count, ListCb cb, void* user = nullptr);
  void    setCount(uint8_t vlist, uint16_t count);                         // rows changed; the selection and the view are kept inside the new range
  uint16_t count  (uint8_t vlist) const;
  void    refresh (uint8_t vlist)                                          { if (alive(vlist)) _dirty = true; }   // the texts changed, the count did not
  void    scrollToRow(uint8_t vlist, uint16_t row, bool select = false);  // bring a row into view (select: also make it the selected row)
  // 1.7.0: round widgets (knob, gauge, spinner, LED, slider handle, switch) with anti-aliased edges (uses the 2 middle grays). Default: on for the full profile, off for lite.
  void    setSmoothShapes(bool on)                                         { _smoothShapes = on; _dirty = true; }
  bool    smoothShapes() const                                             { return _smoothShapes; }
  uint8_t gauge   (uint8_t scr, int16_t cx, int16_t cy, int16_t r, int16_t mn, int16_t mx, int16_t value = 0);   // x,y = CENTER of the half ring
  uint8_t chart   (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t* buf, uint16_t n, int16_t vmin, int16_t vmax);   // vmin == vmax: auto range
  uint8_t textarea(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t cap = 192);   // wrapped, scrollable text / log (setEditable: an editor)
  uint8_t input   (uint8_t scr, int16_t x, int16_t y, int16_t w, uint16_t cap = 24);               // one-line editor (typeChar/backspace)
  uint8_t dropdown(uint8_t scr, int16_t x, int16_t y, int16_t w, const char* const* items, uint8_t n);
  uint8_t roller  (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* items, uint8_t n);   // picker, selected row centered
  uint8_t spinbox (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t value, int16_t step = 1);
  uint8_t tabview (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* tabs, uint8_t n);   // children: setParent(child, tabview, tabIndex)
  uint8_t arc     (uint8_t scr, int16_t x, int16_t y, int16_t size, int16_t mn, int16_t mx, int16_t value = 0, bool interactive = true);
  uint8_t meter   (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t value = 0, uint8_t ticks = 5);   // dial with ticks + needle
  uint8_t led     (uint8_t scr, int16_t x, int16_t y, int16_t size, uint8_t level = 3);          // level 0 (off) .. 3
  uint8_t spinner (uint8_t scr, int16_t x, int16_t y, int16_t size);                             // loading indicator
  uint8_t image   (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const uint8_t* bmp2bpp, int16_t transparent = -1);
  uint8_t table   (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* cells, uint8_t cols, uint8_t rows, bool header = true);
  uint8_t keyboard(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t targetInput = NONE);   // on-screen keyboard: 5 rows, shift / symbols / space / delete / cursor / OK
  uint8_t custom  (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, DrawCb draw, void* user = nullptr, bool focusable = false);
  // --- new in WraithUI 3 ---
  // Ruler with ticks and labels (w >= h: horizontal, otherwise vertical) and a pointer at `value`. interactive: LEFT/RIGHT (UP/DOWN) change it.
  uint8_t scale   (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t mn, int16_t mx, uint8_t major = 5, uint8_t minor = 4, bool interactive = false);
  // Month view with a selected day (arrows move by day / week and change month at the edges). value() = day of month; EV_VALUE on every change, EV_CLICK on OK.
  uint8_t calendar(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, int16_t year, uint8_t month, uint8_t day);
  // Menu with sub menus: items[] must stay valid. UP/DOWN select, OK opens a sub menu or sends EV_CLICK (value = item id), BACK goes up one level.
  uint8_t menu    (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, const MenuItem* items, uint8_t n, const char* title = nullptr);
  // Launcher grid: icons with labels in `cols` columns, 2D arrow navigation, scrolls by rows. EV_CLICK value = index of the item.
  uint8_t iconGrid(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t cols, const IconItem* items, uint8_t n);
  // Off-screen 2-bit drawing surface shown inside the UI. The pixels live in the canvas pool; every call is bounds checked, so
  // scripts can draw into it safely. Returns NONE when the pool or the canvas table is full.
  uint8_t canvas  (uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, bool focusable = false);

  // ================= widget properties =================
  void    setParent(uint8_t child, uint8_t parent, uint8_t tab = NONE);   // parent = panel or tabview; tab = tab index (tabview only)
  void    setLayout(uint8_t container, Layout l, uint8_t gap = 2, uint8_t pad = 2);
  void    setGrid(uint8_t container, uint8_t cols, uint8_t gap = 2, uint8_t pad = 2);   // LAYOUT_GRID with `cols` equal columns
  void    setSpan(uint8_t child, uint8_t colSpan);                         // grid: how many columns the child covers
  void    setGrow(uint8_t child, uint8_t factor);                          // column / row: share the free space in proportion to the factor
  void    setScrollable(uint8_t container, bool on);                       // vertical + horizontal; follows focus; scrollbars
  void    scrollTo(uint8_t container, int16_t x, int16_t y, uint16_t animMs = 0);
  void    setTarget(uint8_t keyboard, uint8_t input) { if (id_ok(keyboard)) _w[keyboard].top = input; }   // which input a keyboard types into
  void    setText(uint8_t id, const char* text);                           // copied; truncated to the widget's capacity. "@key" = an i18n key
  void    setTextRef(uint8_t id, const char* text);                        // NOT copied: must stay valid (flash strings, long texts)
  void    setTextKey(uint8_t id, const char* key);                         // text follows the active language (setLanguage); key is copied
  const char* text(uint8_t id) const;
  void    appendText(uint8_t id, const char* text);                        // textarea: add text, follow the end if the view was at the end
  void    clearText(uint8_t id);
  void    setLongMode(uint8_t label, LongMode m);
  void    setAlign(uint8_t id, Align a);                                   // text alignment (label, button, input, dropdown...) / cross-axis of layouts
  void    setValue(uint8_t id, int16_t v);                                 // clamped; bar/gauge/slider animate toward it
  int16_t value(uint8_t id) const;
  void    setRange(uint8_t id, int16_t mn, int16_t mx, int16_t step = 0);
  void    setItems(uint8_t id, const char* const* items, uint8_t n);       // list, dropdown, roller, tab titles. Items starting with '@' are i18n keys
  bool    setItemsText(uint8_t id, const char* joined);                    // copies "One|Two|Three" into the pools (scripts): false when they are full
  void    chartPush(uint8_t id, int16_t sample);
  void    setChartType(uint8_t id, ChartType t);
  void    setChartGrid(uint8_t id, uint8_t divX, uint8_t divY, bool labels = false);   // grid lines and (labels) the min / max on the left
  void    setVertical(uint8_t id, bool v);                                 // bar / slider orientation
  void    setVisible(uint8_t id, bool v);
  void    setEnabled(uint8_t id, bool e);                                  // disabled widgets are drawn gray and skipped by focus
  void    setPos(uint8_t id, int16_t x, int16_t y);
  void    setSize(uint8_t id, int16_t w, int16_t h);
  void    setStyle(uint8_t id, const Style* s);                            // s must outlive the widget (nullptr = theme / class)
  void    setClass(uint8_t id, const char* cls);                           // a class made with defineClass(); applied under the widget's own Style
  void    setFont(uint8_t id, const UFont* f)  { if (id < WRAITH_MAX_WIDGETS) { _w[id].font = f; _w[id].flags |= F_FONTSET; _dirty = _layoutDirty = true; } }
  // A focused widget with key capture gets every key except BACK as EV_KEY / EV_KEY_UP (value = Key) instead of moving the focus or
  // being activated: a keypad, a game board, your own editor. A focused interactive canvas always has it. BACK still leaves.
  void    setKeyCapture(uint8_t id, bool on) { if (alive(id)) { if (on) _w[id].f2 |= F2_KEYS; else _w[id].f2 &= ~F2_KEYS; } }
  void    setName(uint8_t id, const char* name);                           // copied (up to 15 characters); find() looks widgets up by it
  uint8_t find(const char* name) const;                                    // NONE when there is no widget with that name
  void    focus(uint8_t id);
  uint8_t focused() { ensureFocus(); return _focus; }
  bool    exists(uint8_t id) const { return id < WRAITH_MAX_WIDGETS && _w[id].type != T_FREE; }
  void    remove(uint8_t id);                                              // frees the slot (and children) and its text; queued events for it are dropped
  // Ids are slots that get reused after remove(). A handle also carries a generation, so scripts can tell a stale one:
  uint16_t handle(uint8_t id) const { return exists(id) ? (uint16_t)(((uint16_t)_w[id].gen << 8) | id) : 0xFFFF; }
  uint8_t  fromHandle(uint16_t h) const { uint8_t id = (uint8_t)(h & 0xFF); return (h != 0xFFFF && exists(id) && _w[id].gen == (uint8_t)(h >> 8)) ? id : NONE; }

  // ---- calendar ----
  void    setDate(uint8_t id, int16_t year, uint8_t month, uint8_t day);
  int16_t calYear(uint8_t id) const;
  uint8_t calMonth(uint8_t id) const;
  uint8_t calDay(uint8_t id) const;
  void    markDay(uint8_t id, uint8_t day, bool on = true);                // a dot under the day
  void    setToday(uint8_t id, int16_t year, uint8_t month, uint8_t day);  // outline for today's date
  static uint8_t daysInMonth(int16_t year, uint8_t month);
  static uint8_t weekday(int16_t year, uint8_t month, uint8_t day);        // 0 = Sunday
  // ---- menu ----
  bool    menuBack(uint8_t id);                                            // up one level; false at the top
  uint8_t menuDepth(uint8_t id) const;
  void    menuReset(uint8_t id);
  // ---- canvas (all coordinates inside the canvas; colors 0 white .. 3 black; out-of-range calls are ignored) ----
  uint8_t* canvasBuffer(uint8_t id, uint16_t* stride = nullptr);           // raw 2bpp pixels, 4 per byte MSB first, `stride` bytes per row; call canvasChanged() after writing
  void    canvasChanged(uint8_t id) { (void)id; _dirty = true; }
  void    canvasClear(uint8_t id, uint8_t color = 0);
  void    canvasPixel(uint8_t id, int16_t x, int16_t y, uint8_t color);
  int     canvasGet(uint8_t id, int16_t x, int16_t y);                     // -1 outside
  void    canvasLine(uint8_t id, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);
  void    canvasRect(uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color, bool fill = false);
  void    canvasCircle(uint8_t id, int16_t cx, int16_t cy, int16_t r, uint8_t color, bool fill = false);
  void    canvasTriangle(uint8_t id, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color, bool fill = true);
  void    canvasBlit(uint8_t id, int16_t x, int16_t y, const uint8_t* bmp2bpp, int16_t w, int16_t h, int16_t transparent = -1);
  void    canvasScroll(uint8_t id, int16_t dx, int16_t dy, uint8_t fill = 0);
  // ---- icon grid ----
  void    setIcons(uint8_t id, const IconItem* items, uint8_t n);

  // ================= theme, classes, fonts =================
  void setTheme(Theme t);
  Theme theme() const { return _theme; }
  void setDefaultFont(const UFont* f)          { _defFont = f; _dirty = _layoutDirty = true; }
  void addFallbackFont(const UFont* f)         { if (_nFb < 2) _fb[_nFb++] = f; }   // glyph fallback after a widget's own font
  void setScrollbarMode(ScrollbarMode m)       { _sbMode = m; _dirty = true; }       // small position indicator on every scrollable widget
  // Style classes: one Style shared by many widgets, copied into the UI (scripts need not keep it alive). Up to WRAITH_MAX_CLASSES.
  bool defineClass(const char* name, const Style& s);                      // redefining a name updates it
  // Fonts by name, for themes and scripts ("font=vi15"). Up to WRAITH_MAX_FONTS.
  bool registerFont(const char* name, const UFont* f);
  // Theme from text. Lines "key = value", sections "[theme]" and "[.classname]", "#" comments:
  //   [theme]        base = dark | light | gray | haunted     bg fg track accent panel border focus_bg focus_fg disabled radius  (0 white .. 3 black)
  //   [.title]       fg bg border border_color radius pad font  (class "title", see setClass)
  // Returns false on the first error (lastError() says where); everything before it stays applied.
  bool loadTheme(const char* text, size_t len = 0);
  bool loadTheme(Stream& s);                                               // reads up to 1 KB from a file / stream
  const char* lastError() const { return _err; }

  // ================= language =================
  // Texts starting with '@' are keys: label(0, 0, 0, 0, "@settings.wifi"). Static tables live in flash; loadLanguage parses
  // "key = value" text into RAM (WRAITH_I18N_POOL) and takes priority over a static table with the same code.
  bool addLanguage(const char* code, const I18nEntry* table, uint16_t n);
  bool loadLanguage(const char* code, const char* text, size_t len = 0);
  bool setLanguage(const char* code);                                      // false if unknown; texts made with "@key" / setTextKey are refreshed
  void setFallbackLanguage(const char* code);                              // used for keys missing in the active language
  const char* language() const;
  const char* t(const char* key) const;                                    // translated text, or the key itself (without '@') when unknown
  void clearLoadedLanguages();

  // ================= events =================
  void onEvent(Handler h)       { _handler = h; }                          // global, compatible with WraithUI 1
  void on(uint8_t id, EventCb cb, void* user = nullptr) { if (id < WRAITH_MAX_WIDGETS) { _w[id].cb = cb; _w[id].user = user; } }
  void onBack(void (*h)())      { _backHandler = h; }                      // KEY_BACK when nothing else handles it
  void onScreenLoad(void (*h)(uint8_t screen)) { _loadHandler = h; }
  // Event queue: with setDeferred(true) update() / key() never run your callbacks. They are queued (WRAITH_EVENT_QUEUE, repeated
  // EV_VALUE of one widget collapse into the last one, a timer is queued once) and you take them out when you like: a slow
  // handler can no longer freeze drawing. Call every UI function from one task; only the queue may be drained from another.
  void setDeferred(bool on)     { _deferred = on; }
  bool deferred() const         { return _deferred; }
  bool pollEvent(Event& e);                                                // pops the oldest event; false when empty
  uint8_t pendingEvents() const { return (uint8_t)((_qt + WRAITH_EVENT_QUEUE - _qh) % WRAITH_EVENT_QUEUE); }
  uint8_t dispatchEvents(uint8_t maxN = 8);                                // pops up to maxN events and runs the callbacks they belong to
  uint16_t droppedEvents() const { return _qDropped; }
  // Feedback: the HAL gets a call whenever the UI wants a click, a tick, a buzz ... (mask: bit n = Feedback n, default all).
  void onFeedback(FeedbackCb cb, void* user = nullptr) { _fbCb = cb; _fbUser = user; }
  void setFeedbackMask(uint16_t mask) { _fbMask = mask; }

  // ================= screens =================
  void show(uint8_t screen, Trans t = TR_NONE, uint16_t ms = 450);
  void push(uint8_t screen, Trans t = TR_NONE, uint16_t ms = 450);         // remember the current screen (depth 6) ...
  bool pop(Trans t = TR_NONE, uint16_t ms = 450);                          // ... and come back to it; KEY_BACK does this by default
  uint8_t screen() const { return _screen; }

  // ================= status bar =================
  // Reserves a strip (top or bottom) that is drawn over everything: apps cannot cover it, popups stay clear of it and screens
  // slide below it. All screen coordinates then start under the bar; use workWidth() / workHeight() for the free area.
  void statusbar(bool on, bool top = true);
  bool statusbarOn() const { return _sb.on; }
  void setStatus(StatusItem item, int16_t v);                              // battery 0..100 (-1 hide), charging 0/1, wifi 0..4 (-1 hide, 0 = off), ble 0 hide 1 on 2 connected, camera / mic / gps 0/1 (shown inverted while in use), notify = count
  int16_t status(StatusItem item) const { return item < ST_COUNT ? _sb.v[item] : 0; }
  void setStatusTitle(const char* text);                                   // left side (5x7 font, ASCII); "@key" is translated
  void setClock(int8_t hour, int8_t minute);                               // "HH:MM" on the right; hour < 0 hides it
  int16_t statusHeight() const { return _sb.on ? STATUS_H : 0; }
  int16_t workWidth() const { return _lcd.width(); }
  int16_t workHeight() const { return _lcd.height() - statusHeight(); }

  // ================= popups =================
  void msgbox(const char* title, const char* text, const char* b1, const char* b2 = nullptr, const char* b3 = nullptr,
              MsgCb cb = nullptr, void* user = nullptr);                   // modal until a button is pressed (BACK = cancel, -1)
  bool msgboxOpen() const { return _mb.active; }
  // Asks the user to let an app use things: app name, the permissions (icon + name) and Allow / Deny / Only this time.
  // Texts come from the language table (keys perm.allow, perm.deny, perm.once, perm.wants, perm.camera ...). UP/DOWN scroll a long list.
  void permissionDialog(const char* app, const PermReq* reqs, uint8_t n, PermCb cb = nullptr, void* user = nullptr);
  bool permissionOpen() const { return _perm.active; }
  // Context menu: a small list near the focused widget. OK picks (cb gets the index), BACK cancels (-1). items must stay valid.
  void contextMenu(const char* const* items, uint8_t n, MenuCb cb, void* user = nullptr);
  // Long press on OK over this widget opens the list; EV_CONTEXT (value = index) goes to the widget. Inputs and editable text areas
  // have a built in menu (select, copy, cut, paste ...); call this only to replace it.
  void setContextMenu(uint8_t id, const char* const* items, uint8_t n);
  bool contextMenuOpen() const { return _ctx.active; }
  // Toasts queue up (WRAITH_TOAST_QUEUE) and show one after another.
  void toast(const char* text, uint16_t ms = 1500);
  void clearToasts();
  void closeDropdown();

  // ================= text editing =================
  // Telex: typeChar("a") then typeChar("a") gives the a-circumflex, "dd" the d-stroke, s f r x j z are tones (see WraithTelex.h).
  // It works in every input and every editable text area, also for the on-screen keyboard; off by default.
  void setTelex(bool on)                      { _telex = on; }
  void setTelex(uint8_t id, bool on);                                      // per widget (overrides the default above)
  void setTelexOptions(uint8_t opts)          { _telexOpts = opts; }       // TELEX_MODERN_TONE ("hòa") is the default
  bool telex(uint8_t id) const;
  void setEditable(uint8_t textarea, bool on);                             // a text area with a cursor (typeChar / backspace / arrows); OK = EV_CLICK
  void setCursor(uint8_t id, int16_t bytePos);                             // input / editable text area
  int16_t cursor(uint8_t id) const;
  // Selection: LONG press on OK opens the edit menu; "Select" then lets LEFT / RIGHT (UP / DOWN in a text area) grow the selection.
  void setSelection(uint8_t id, int16_t from, int16_t to);
  void selectAll(uint8_t id);
  void clearSelection();
  bool hasSelection() const { return _sel.active && _sel.from != _sel.to; }
  bool copy();                                                             // selection (or whole text if none) -> clipboard
  bool cut();
  bool paste();                                                            // clipboard -> cursor, replacing the selection
  void setClipboard(const char* text);
  const char* clipboard() const;

  // ================= pointer / touch =================
  // Feed screen coordinates of the current rotation (an XPT2046 driver maps to them). Tap = click, drag = scroll / slide, hold = long press.
  void pointerDown(int16_t x, int16_t y);
  void pointerMove(int16_t x, int16_t y);
  void pointerUp(int16_t x, int16_t y);
  void pointer(int16_t x, int16_t y, bool down);                           // from a polled panel: call every loop; edges are detected for you

  // ================= building from descriptions =================
  // create() + set() are what a script needs to build a UI from a table: every property is checked, an error returns false and
  // lastError() says why. Types: panel column row wrap grid label button bar slider toggle checkbox list gauge textarea input dropdown
  // roller spinbox tabview arc meter led spinner keyboard scale calendar canvas. parent = a container (or NONE); screen 0xFE = the parent's.
  // Properties: x y w h text name class visible enabled align font grow span scroll layout gap pad cols value min max step vertical
  //             long items telex editable tab focus. Numbers may be passed as text.
  uint8_t create(const char* type, uint8_t parent = NONE, uint8_t screen = 0xFE);
  bool    set(uint8_t id, const char* key, const char* value);
  bool    set(uint8_t id, const char* key, int32_t value);
  uint8_t build(const UiNode& node, uint8_t parent = NONE, uint8_t screen = 0xFE);   // NONE on error (the widgets made so far stay)

  // ================= animation and timers =================
  // Move a property to `to` over `ms` milliseconds. EV_ANIM_DONE is sent to the widget when it ends. Returns false if the pool is full.
  bool animate(uint8_t id, Prop p, int16_t to, uint16_t ms, CasioEase::Ease e = CasioEase::OUT_CUBIC);
  uint8_t timer(uint16_t periodMs, TimerCb cb, void* user = nullptr, bool repeat = true);   // returns 0..WRAITH_MAX_TIMERS-1 or NONE
  void stopTimer(uint8_t t) { if (t < WRAITH_MAX_TIMERS) _tm[t].cb = nullptr; }

  // ================= input and frame loop =================
  void keyDown(Key k);                                                     // long press (OK held 600 ms -> EV_LONG) and key repeat need keyUp
  void keyUp(Key k);
  void key(Key k) { keyDown(k); keyUp(k); }                                // a complete press
  bool typeChar(const char* utf8);                                         // into the focused input (Telex applies); returns false if nothing took it
  bool backspace();                                                        // deletes the selection or the character before the cursor
  // Call from loop() with millis(). Redraws and calls lcd.display() only when something changed (animations ~30 fps);
  // returns true if a frame was sent.
  bool update(uint32_t nowMs);
  void draw();                                                             // render the current screen into the framebuffer only
  Stats stats() const;                                                     // pool usage, queue, frame counter, time of the last draw (microseconds)

  static const int16_t STATUS_H = 9;                                       // height of the status bar

 private:
  enum Type : uint8_t { T_FREE, T_LABEL, T_BUTTON, T_BAR, T_SLIDER, T_TOGGLE, T_CHECK, T_LIST, T_GAUGE, T_CHART, T_PANEL, T_TEXTAREA,
                        T_INPUT, T_DROPDOWN, T_ROLLER, T_SPINBOX, T_TABVIEW, T_ARC, T_METER, T_LED, T_SPINNER, T_IMAGE, T_TABLE, T_CUSTOM, T_KEYBOARD,
                        T_SCALE, T_CALENDAR, T_MENU, T_ICONGRID, T_CANVAS, T_PILL };
  enum : uint8_t { F_VISIBLE = 1, F_ENABLED = 2, F_FONTSET = 4, F_SCROLL = 8, F_VERT = 16, F_FOLLOW = 32, F_INTERACT = 64, F_HEADER = 128 };
  enum : uint8_t { F2_KEY = 1, F2_TELEX_ON = 2, F2_TELEX_OFF = 4, F2_EDIT = 8, F2_CONTEXT = 16, F2_LABELS = 32, F2_KEYS = 64, F2_VIRT = 128 };
  struct W {
    uint8_t type = T_FREE, screen = 0, parent = NONE, tab = NONE, flags = 0, align = 0, longMode = 0, layout = 0;
    uint8_t gap = 0, pad = 0, n = 0, top = 0, cols = 0, autosz = 0;      // autosz: bit0 = width automatic, bit1 = height automatic
    uint8_t f2 = 0, cls = 0, gen = 0, grow = 0, span = 1, n2 = 0;
    int16_t x = 0, y = 0, w = 0, h = 0, val = 0, mn = 0, mx = 100, step = 1;
    int16_t sx = 0, sy = 0, cw = 0, ch = 0, ax = 0, ay = 0;     // scroll offset, content size, absolute position from the last draw
    int32_t disp = 0;                                           // tweened value x16 (calendar: bitmask of marked days)
    const UFont* font = nullptr; const Style* style = nullptr;
    char* txt = nullptr; uint16_t cap = 0;
    const void* p1 = nullptr; uint16_t n16 = 0;                 // items / chart buffer / bitmap / draw callback / i18n key
    const void* p2 = nullptr;                                   // context menu items / canvas pixels / calendar today
    EventCb cb = nullptr; void* user = nullptr;
    char name[16] = {0};
  };
  struct Anim { uint8_t id = NONE, prop = 0, ease = 0; int16_t from = 0, to = 0; uint32_t t0 = 0; uint16_t dur = 0; };
  struct Tmr { TimerCb cb = nullptr; void* user = nullptr; uint32_t last = 0; uint16_t period = 0; bool repeat = true; bool queued = false; };
  struct Msg { bool active = false; int8_t sel = 0; uint8_t nb = 0; char title[32], text[120], b[3][20]; MsgCb cb = nullptr; void* user = nullptr; int16_t bX = 0, bY = 0, bW = 0, bH = 0; };
  struct Perm { bool active = false; int8_t sel = 1; uint8_t n = 0, top = 0, kind[6]; char app[24]; char name[6][20]; PermCb cb = nullptr; void* user = nullptr; int16_t bx[3] = {0, 0, 0}, bw[3] = {0, 0, 0}, bY = 0, bH = 0; };
  struct Ctx { bool active = false; uint8_t n = 0, sel = 0, top = 0, owner = NONE, ownerGen = 0, mode = 0; const char* const* items = nullptr; MenuCb cb = nullptr; void* user = nullptr; const char* tmp[7]; uint8_t act[7]; int16_t gx = 0, gy = 0, gw = 0, gh = 0, rowH = 1; };
  struct Cls { char name[12]; Style st; };
  struct Colors { uint8_t bg, fg, track, accent, panel, border, fbg, ffg, dis, radius; };
  struct Rect { int16_t x0, y0, x1, y1; };                      // inclusive
  struct MenuLevel { const MenuItem* items; const char* title; uint8_t n, sel, top; };
  struct MenuState { MenuLevel lv[4]; uint8_t depth; uint8_t owner; };
  struct CanvasBlock { uint16_t off, len; uint8_t owner; };
  struct Lang { char code[8]; const I18nEntry* tbl; uint16_t n; bool used; };
  struct Dyn { const char* key; const char* text; uint8_t lang; };
  struct VState { uint8_t owner = NONE; ListCb cb = nullptr; void* user = nullptr; };
  VState  _vs[WRAITH_MAX_VLISTS]; char _vbuf[48];
  bool    _smoothShapes = CASIO_DEFAULT_SMOOTH;
  void    sfArc(int16_t cx, int16_t cy, int16_t r0, int16_t r1, int16_t a0, int16_t a1, uint8_t col) { if (_smoothShapes) _lcd.fillArcAA(cx, cy, r0 - 0.5f, r1 + 0.5f, a0, a1, col); else _lcd.fillArc(cx, cy, r0, r1, a0, a1, col); }
  void    sfDisc(int16_t x, int16_t y, int16_t r, uint8_t col)   { if (_smoothShapes) _lcd.fillCircleAA(x, y, r + 0.5f, col); else _lcd.fillCircle(x, y, r, col); }
  void    sfRing(int16_t x, int16_t y, int16_t r, uint8_t col)   { if (_smoothShapes) _lcd.drawCircleAA(x, y, r + 0.25f, col); else _lcd.drawCircle(x, y, r, col); }
  VState* vstate(uint8_t id) { for (uint8_t i = 0; i < WRAITH_MAX_VLISTS; i++) if (_vs[i].owner == id) return &_vs[i]; return nullptr; }
  bool    isVirt(const W& w) const { return w.type == T_LIST && (w.f2 & F2_VIRT); }
  uint16_t listCount(const W& w) const { return isVirt(w) ? w.n16 : w.n; }
  int16_t listTop(const W& w) const { return isVirt(w) ? w.sy : w.top; }
  void    setListTop(W& w, int16_t t) { if (isVirt(w)) w.sy = t; else w.top = (uint8_t)t; }
  const char* listItem(const W& w, int16_t idx);

  uint8_t alloc(uint8_t type, uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h);
  void    initText(W& w, const char* t, uint16_t cap);
  char*   allocText(uint16_t cap);
  void    freeText(W& w);
  void    compactPool();
  char*   allocPerm(uint16_t len);
  bool    inPool(const char* p) const { return p >= _pool && p < _pool + WRAITH_TEXT_POOL; }
  void    setKey(uint8_t id, const char* key);
  uint16_t maxTrLen(const char* key) const;
  void    refreshKeyText(uint8_t id);
  bool    alive(uint8_t id) const { return id < WRAITH_MAX_WIDGETS && _w[id].type != T_FREE; }
  bool    id_ok(uint8_t id) const { return alive(id); }
  const char* tr(const char* s) const { return (s && s[0] == '@') ? t(s + 1) : s; }
  Style   style(const W& w) const;
  // text editing
  bool    isText(const W& w) const { return w.type == T_INPUT || (w.type == T_TEXTAREA && (w.f2 & F2_EDIT)); }
  bool    insertText(uint8_t input, const char* s);
  bool    insertRaw(uint8_t id, const char* s);
  bool    backspaceIn(uint8_t input);
  bool    deleteSelection(uint8_t id);
  bool    telexKey(uint8_t id, char c);
  bool    moveCursor(uint8_t id, int dir, bool lines);
  void    cursorLine(const W& w, int16_t* line, int16_t* col, int16_t* lineStart, int16_t* lineLen);
  bool    selMove(uint8_t id, int dir, bool lines);
  void    editMenu(uint8_t id);
  void    runEditAction(uint8_t id, uint8_t act);
  void    kbNav(W& w, Key k);
  static char kbCode(uint8_t mode, int row, int col);
  static void kbRun(uint8_t mode, int row, int col, int* s, int* e);
  void    kbPress(uint8_t id);
  bool    isContainer(const W& w) const { return w.type == T_PANEL || w.type == T_TABVIEW; }
  bool    shown(uint8_t id) const;                              // visible, on the current screen, ancestors visible, tab active
  bool    focusable(uint8_t id) const;
  bool    capturesKeys(uint8_t id) const { return alive(id) && ((_w[id].f2 & F2_KEYS) || (_w[id].type == T_CANVAS && (_w[id].flags & F_INTERACT))); }
  void    ensureFocus();
  void    moveFocus(int dir);
  void    setFocus(uint8_t id, bool announce = true);
  void    ensureVisible(uint8_t id);
  void    fire(uint8_t id, uint8_t ev, int16_t v);
  void    runWidgetEvent(uint8_t id, uint8_t ev, int16_t v);
  void    emitValue(uint8_t id, int16_t v) { fire(id, EV_VALUE, v); }
  void    emitClick(uint8_t id, int16_t v) { fire(id, EV_CLICK, v); }
  bool    enqueue(const Event& e);
  void    runEvent(const Event& e);
  void    popupResult(uint8_t kind, void (*fn)(), void* user, int16_t value);
  void    feedback(uint8_t kind);
  void    handleKey(Key k);
  void    activate(uint8_t id);
  void    doBack();
  void    mbKey(Key k);
  void    permKey(Key k);
  void    ctxKey(Key k);
  void    ddKey(Key k);
  void    closeMsg(int8_t result);
  void    closePerm(int8_t result);
  void    closeCtx(int8_t result);
  void    openContext(uint8_t id);
  void    openDropdown(uint8_t id);
  void    nextToast(uint32_t now);
  void    layoutAll();
  void    layoutTree(uint8_t id);
  void    measureContainer(uint8_t id, int16_t limitW, int16_t* mw, int16_t* mh);
  void    childNatural(W& k, int16_t limitW, int16_t* w, int16_t* h);
  int16_t borderPad(const W& w) const;
  void    drawScrollbar(int16_t x, int16_t y, int16_t h, int16_t total, int16_t visible, int16_t pos, const Colors& c, bool vertical = true);
  void    drawScrollbars(const W& w, int16_t ax, int16_t ay);
  int16_t textLines(W& w);
  int16_t prefixWidth(const W& w, int bytes);
  Rect    pushClip(int16_t x, int16_t y, int16_t w, int16_t h);
  void    popClip(const Rect& r) { _curClip = r; setClip(r); }
  static bool repeatable(uint8_t type);
  void    layoutContainer(uint8_t id);
  void    contentExtents(uint8_t id);
  void    innerRect(const W& w, int16_t* ix, int16_t* iy, int16_t* iw, int16_t* ih) const;
  int16_t hdrH(const W& w);
  int16_t naturalW(W& w);
  int16_t naturalH(W& w, int16_t cw);
  void    clampScroll(W& w);
  int16_t getProp(const W& w, uint8_t p) const;
  void    setProp(uint8_t id, uint8_t p, int16_t v);
  void    stepAnims(uint32_t now);
  void    stepTimers(uint32_t now);
  Colors  colors(const W& w) const;
  void    useFont(const W& w);
  void    textIn(const char* s, int16_t x, int16_t y, int16_t w, Align a);
  void    drawTree(uint8_t id, int16_t ox, int16_t oy, Rect clip);
  void    drawScreen(uint8_t scr, int16_t ox, int16_t oy, Rect clip);
  void    drawWidget(uint8_t id, int16_t ax, int16_t ay, bool foc);
  void    drawMenu(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c);
  void    drawIconGrid(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c);
  void    drawCalendar(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c);
  void    drawScale(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c);
  void    drawChart(uint8_t id, int16_t ax, int16_t ay, const Colors& c);
  void    drawSelection(const W& w, int16_t ax, int16_t ay, int16_t textX, int16_t textY);
  void    drawPopups();
  void    drawStatusbar();
  void    drawGlyph(uint8_t g, int16_t x, int16_t y, uint8_t color, uint8_t bg);
  void    dimScreen();
  Rect    workRect() const;
  void    listKeepVisible(W& w);
  void    switchScreen(uint8_t s);
  void    setClip(const Rect& r) { _lcd.setClipRect(r.x0, r.y0, r.x1 - r.x0 + 1, r.y1 - r.y0 + 1); }
  // menu / icon grid / calendar helpers
  MenuState* menuState(uint8_t id);
  void    menuKey(uint8_t id, Key k);
  void    menuEnter(uint8_t id);
  void    dropEventsFor(uint8_t id);
  void    calKey(uint8_t id, Key k);
  void    gridMetrics(const W& w, int16_t* cellW, int16_t* cellH, int16_t* rows);
  void    gridKey(uint8_t id, Key k);
  void    calMove(uint8_t id, int days);
  // canvas
  uint8_t* canvasPtr(const W& w) const { return (uint8_t*)w.p2; }
  bool    canvasOf(uint8_t id, W** w);
  void    canvasFree(uint8_t id);
  // pointer
  uint8_t hitTest(int16_t x, int16_t y);
  bool    hitChild(uint8_t id, int16_t x, int16_t y, uint8_t* out);
  void    pointerActivate(uint8_t id, int16_t x, int16_t y);
  void    pointerSet(uint8_t id, int16_t x, int16_t y);
  void    pointerDragScroll(int16_t dx, int16_t dy);
  bool    popupPointer(int16_t x, int16_t y, bool release);
  // language / theme
  const char* lookup(const char* key, uint8_t lang) const;
  const char* tOr(const char* key, const char* dflt) const;
  void    drawPerm();
  void    drawContext();
  int     langIndex(const char* code) const;
  bool    parseIni(const char* text, size_t len, bool (WraithUI::*line)(const char* section, const char* key, const char* value, void* ctx), void* ctx);
  bool    themeLine(const char* section, const char* key, const char* value, void* ctx);
  bool    langLine(const char* section, const char* key, const char* value, void* ctx);
  bool    fail(const char* msg, const char* detail = nullptr);
  Cls*    classRef(const char* name, bool create);
  const UFont* fontByName(const char* name) const;
  bool    parseColor(const char* s, int8_t* out);
  bool    setProp(uint8_t id, const char* key, const char* sval, bool isNum, int32_t nval);

  CasioST75256& _lcd;
  W _w[WRAITH_MAX_WIDGETS];
  char _pool[WRAITH_TEXT_POOL]; uint16_t _poolUsed = 0, _poolTop = WRAITH_TEXT_POOL, _poolWasted = 0;   // widget text grows up from 0, permanent strings (keys, items) down from the end
  Anim _an[WRAITH_MAX_ANIMS]; Tmr _tm[WRAITH_MAX_TIMERS];
  Msg _mb; Perm _perm; Ctx _ctx;
  struct { char text[40]; uint32_t t0 = 0, until = 0; uint16_t dur = 0; bool active = false, pending = false; } _toast;   // pending: shown before the first update(), its clock starts there
  struct { char text[40]; uint16_t ms; } _tq[WRAITH_TOAST_QUEUE]; uint8_t _tqn = 0;
  struct { bool on = false, top = true; int16_t v[ST_COUNT]; char title[24]; int8_t hh = -1, mm = 0; } _sb;
  Colors _c; Theme _theme = THEME_LIGHT; Rect _curClip = {0, 0, 191, 62};
  const UFont* _defFont = nullptr; const UFont* _fb[2] = {nullptr, nullptr}; uint8_t _nFb = 0;
  Cls _cls[WRAITH_MAX_CLASSES]; uint8_t _nCls = 0;
  struct { char name[10]; const UFont* f; } _fonts[WRAITH_MAX_FONTS]; uint8_t _nFonts = 0;
  const char* _ptrPool[WRAITH_ITEM_PTRS]; uint8_t _ptrUsed = 0;
  uint8_t _screen = 0, _prev = 0, _focus = NONE, _trOld = 0, _trNew = 0, _stack[6]; uint8_t _sp = 0;
  uint8_t _ddOpen = NONE; int16_t _ddSel = 0; int16_t _ddG[5] = {0, 0, 0, 0, 1};   // dropdown popup box x, y, w, h, row height
  Handler _handler = nullptr; void (*_backHandler)() = nullptr; void (*_loadHandler)(uint8_t) = nullptr;
  bool _dirty = true, _layoutDirty = true, _trSwitched = false, _needAnim = false, _deferred = false, _telex = false;
  Trans _tr = TR_NONE;
  uint32_t _last = 0, _now = 0, _lastDraw = 0, _trStart = 0, _flashUntil = 0, _glitchUntil = 0, _okSince = 0, _heldSince = 0, _lastRep = 0, _lastScroll = 0;
  uint16_t _trDur = 0;
  uint8_t _flashId = NONE, _pressed = NONE, _telexOpts = TELEX_MODERN_TONE, _sbMode = SB_ALWAYS; int8_t _held = -1; bool _longFired = false;
  // event queue, feedback
  Event _q[WRAITH_EVENT_QUEUE]; volatile uint8_t _qh = 0, _qt = 0; uint16_t _qDropped = 0;
  FeedbackCb _fbCb = nullptr; void* _fbUser = nullptr; uint16_t _fbMask = 0xFFFF; uint32_t _fbLast[FB_COUNT];
  // selection + clipboard
  struct { bool active = false, extending = false; uint8_t id = NONE, gen = 0; int16_t anchor = 0, from = 0, to = 0; } _sel;
#if WRAITH_CLIP_SIZE > 0
  char _clip[WRAITH_CLIP_SIZE];
#endif
  // pointer
  struct { bool down = false, dragged = false, longFired = false; uint8_t id = NONE, scroller = NONE; int16_t x0 = 0, y0 = 0, lx = 0, ly = 0, sx0 = 0, sy0 = 0; uint32_t t0 = 0; bool lastDown = false; } _ptr;
  // menus, canvas
  MenuState _menus[WRAITH_MAX_MENUS];
#if WRAITH_CANVAS_POOL > 0
  uint8_t _canvasPool[WRAITH_CANVAS_POOL]; CanvasBlock _cb[WRAITH_MAX_CANVAS];
#endif
  // language
  Lang _lang[WRAITH_I18N_LANGS]; uint8_t _curLang = 0xFF, _fbLang = 0xFF;
#if WRAITH_I18N_POOL > 0
  Dyn _dyn[WRAITH_I18N_MAX]; uint8_t _nDyn = 0; char _i18nPool[WRAITH_I18N_POOL]; uint16_t _i18nUsed = 0;
#endif
  uint32_t _frames = 0, _lastDrawUs = 0;
  char _err[48] = {0};
};
