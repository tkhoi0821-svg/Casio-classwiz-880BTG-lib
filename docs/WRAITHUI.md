# WraithUI 3 guide

A small, LVGL-style retained-mode UI toolkit for the 192x63 LCD. Everything lives in fixed pools (no `malloc`). Define the
macros before including the header to change them; the defaults are:

| Macro | Default | What it sizes |
|---|---|---|
| `WRAITH_MAX_WIDGETS` | 40 | widgets (ids are 8 bit, 254 at most) |
| `WRAITH_TEXT_POOL` | 2048 | text of widgets (reclaimed when a widget is removed), i18n keys and item lists made by `setItemsText` |
| `WRAITH_MAX_ANIMS` / `WRAITH_MAX_TIMERS` | 8 / 4 | animations / timers |
| `WRAITH_EVENT_QUEUE` | 16 | queued events (`setDeferred`) |
| `WRAITH_MAX_CLASSES` / `WRAITH_MAX_FONTS` | 8 / 6 | style classes / fonts registered by name |
| `WRAITH_TOAST_QUEUE` | 4 | toasts waiting for their turn |
| `WRAITH_CLIP_SIZE` | 96 | clipboard bytes (0 = none) |
| `WRAITH_CANVAS_POOL` / `WRAITH_MAX_CANVAS` | 4096 / 4 | bytes of canvas pixels (2 bits each; a full screen is 3024) / canvases (0 = no canvas) |
| `WRAITH_I18N_POOL` / `WRAITH_I18N_MAX` / `WRAITH_I18N_LANGS` | 1024 / 40 / 4 | languages loaded at run time: bytes / entries / languages |
| `WRAITH_ITEM_PTRS` / `WRAITH_MAX_MENUS` | 32 / 2 | item pointers for `setItemsText` / menu widgets |

Full function list: `docs/API.md`. Upgrading from WraithUI 2: the API is source compatible (all tests of WraithUI 1 and 2 pass
unchanged). Differences you can see: slide transitions no longer use two 3 KB snapshots (both screens are drawn live), text of
removed widgets is reclaimed, `y = 0` is the first row below the status bar when one is on.

```cpp
#include <WraithUI.h>
WraithUI ui(lcd);
void loop() { ui.update(millis()); }          // draws and calls lcd.display() only when something changed
```

## Widgets
Create with `ui.<widget>(screen, x, y, ...)`; you get an id (`WraithUI::NONE` when the pool is full). Screens are just numbers.

| Widget | Notes |
|---|---|
| `label` `button` `checkbox` `toggle` | text widgets copy their text (`setText`); long texts: `setTextRef` (not copied) |
| `bar` `slider` `arc` `meter` `gauge` `spinbox` | numeric; `setValue/value/setRange`; bar, gauge, arc, meter and slider tween toward new values |
| `list` `dropdown` `roller` `tabview` `table` | selection widgets (`value` = selected index / tab / data row) |
| `textarea` `input` | wrapped, scrollable text / log (`setEditable`: a multi-line editor) / one-line editor |
| `panel` `tabview` | containers: layout, scrolling, clipping |
| `led` `spinner` `image` | indicators; `image` takes a 2-bit bitmap (tools/img2c.py --bits 2) |
| `chart` | line, bar, area or step (`setChartType`), grid lines and min/max labels (`setChartGrid`), auto range when `vmin == vmax` |
| `keyboard` | on-screen keyboard that types into an `input` (letters, shift, digits/symbols page, space, delete, cursor, OK) |
| `custom` | your own drawing callback, clipped to the widget box |
| `scale` | ruler with major / minor ticks, labels (thinned out when crowded) and a pointer; horizontal or vertical; optional keys |
| `calendar` | month view; arrows move by day / week and roll over months; marks, today outline; `value` = day |
| `menu` | list with sub menus (`MenuItem` tree): OK enters or sends `EV_CLICK` with the item id, BACK goes up a level |
| `iconGrid` | launcher grid: 2D navigation, icon (2-bit bitmap or symbol glyph) + label, scrolls by rows |
| `canvas` | off-screen 2-bit surface with bounds-checked drawing calls, the bridge to scripts / 3D code (see below) |

Popups (drawn above everything): `dropdown` list, `msgbox`, `permissionDialog`, `contextMenu`, `toast`. Keep to one modal popup at a time.

## Containers, layout, scrolling
Children are positioned relative to the parent's content area. `setLayout` stacks them for you:
```cpp
uint8_t p = ui.panel(0, 0, 0, 192, 63);
ui.setLayout(p, WraithUI::LAYOUT_COLUMN, /*gap*/ 3, /*pad*/ 3);   // LAYOUT_ROW, LAYOUT_ROW_WRAP, or ui.setGrid(p, 3)
ui.setScrollable(p, true);                                         // scrollbars; follows the focused child
for (int i = 0; i < 8; i++) { uint8_t b = ui.button(0, 0, 0, 0, 14, names[i]); ui.setParent(b, p); }
```
Width 0 = automatic (stretches in a column, fits the text in a row); height 0 = automatic where the widget has a natural height.
`setAlign(container, CENTER)` aligns children on the cross axis. Tabs: `ui.setParent(child, tabview, tabIndex)`; only the active
tab's children are drawn and focusable.

New in 3:
- **Content-sized containers**: a panel (or tabview) with `w = 0` and/or `h = 0` measures its children and fits them, nested panels included.
  In a column / row the container still stretches on the cross axis.
- **Grid**: `setGrid(panel, cols, gap, pad)` gives equal columns; `setSpan(child, n)` makes a child cover `n` columns; row height follows the tallest child.
- **Flex grow**: `setGrow(child, factor)` in a column / row shares the free space in proportion to the factors (a `button` that fills the rest of the row).

## Status bar
```cpp
ui.statusbar(true);                                   // 9 px strip, top (or ui.statusbar(true, false) = bottom)
ui.setStatus(WraithUI::ST_BATTERY, 80);               // 0..100, -1 hides
ui.setStatus(WraithUI::ST_CHARGING, 1);  ui.setStatus(WraithUI::ST_WIFI, 3);   // wifi 0..4 (0 = off, -1 hides)
ui.setStatus(WraithUI::ST_BLE, 2);                    // 1 on, 2 connected (inverted)
ui.setStatus(WraithUI::ST_CAMERA, 1);                 // camera / mic / gps: a light pill while the sensor is in use
ui.setClock(9, 41);  ui.setStatusTitle("@title");
```
The bar is drawn after everything, so an app (a `custom` callback, a canvas, a popup) cannot cover it, and screens, popups and slide
transitions use only the area below it: `workWidth()` / `workHeight()` give its size and `y = 0` is the first free row. The icons are
drawn with primitives (no font needed).

## Permission dialog
```cpp
static const WraithUI::PermReq reqs[] = {{WraithUI::PK_CAMERA, nullptr}, {WraithUI::PK_LOCATION, "Precise location"}};
ui.permissionDialog("My App", reqs, 2, [](int8_t r, void*) { /* PR_ALLOW, PR_DENY, PR_ONCE, PR_CANCEL (BACK) */ });
```
Built from the same modal mechanism as `msgbox`: app name in a title bar, one line per permission with an icon (camera, mic, location,
storage, network, bluetooth, sensors, notifications, other; `name = nullptr` uses the language table, keys `perm.camera` ... with the
English defaults), and the buttons Allow / Deny / Only this time (keys `perm.allow`, `perm.deny`, `perm.once`). Deny is selected first.
UP/DOWN scroll more than 3 permissions. On a small work area with a big font the layout switches to a tight form; the selected button
opens up to show its whole label. Up to 6 permissions; texts are copied.

## Context menu, toasts
```cpp
static const char* items[] = {"Open", "Rename", "Delete"};
ui.setContextMenu(button, items, 3);        // holding OK on the widget opens it, EV_CONTEXT (value = index) comes back
ui.contextMenu(items, 3, [](int8_t i, void*) { /* i = -1: cancelled */ });   // or open one yourself near the focused widget
```
`input` and editable `textarea` have a built-in menu (Select, Select all, Copy, Cut, Paste, Clear; keys `edit.select` ... ). Toasts queue up
(`WRAITH_TOAST_QUEUE`) and show one after the other; `clearToasts()` drops them.

## Language (i18n)
Any text starting with `@` is a key: `ui.label(0, 0, 0, 0, "@settings.wifi")`, `ui.msgbox("@title", ...)`, list / dropdown / table / tab
items, menu labels, the status title. Changing the language needs no code changes in the app:
```cpp
const WraithUI::I18nEntry EN[] = {{"settings.wifi", "Wi-Fi"}}, VI[] = {{"settings.wifi", "Mạng Wi-Fi"}};
ui.addLanguage("en", EN, 1);  ui.addLanguage("vi", VI, 1);  ui.setFallbackLanguage("en");
ui.setLanguage("vi");                                  // every "@key" widget is refreshed
ui.loadLanguage("de", "settings.wifi = WLAN\nhello = \"Hallo\\nWelt\"\n");   // run time, from a file's text (RAM pool)
ui.t("settings.wifi");                                 // the translated string, or the key when unknown
```
Widgets created with an `@key` get a text buffer sized for the longest translation. A plain `setText` makes the widget stop following the
language. A language loaded at run time overrides a static table with the same code (`clearLoadedLanguages()` forgets them).

## Themes, classes, fonts
`ui.setTheme(THEME_LIGHT | THEME_DARK | THEME_GRAY | THEME_HAUNTED)` (haunted = dark, square corners, a glitch burst on every focus change or
click). Order of precedence for a widget's look: theme, then its **class**, then its own `Style`.
```cpp
WraithUI::Style s; s.bg = 3; s.fg = 0; s.border = 0;        // -1 = inherit; levels 0 white .. 3 black, bg 4 = transparent
ui.defineClass("title", s);  ui.setClass(a, "title");  ui.setClass(b, "title");   // copied into the UI: a script need not keep it alive
ui.setStyle(id, &ownStyle);                                  // ownStyle must outlive the widget
```
**Theme from text** (one KB from a file or a string; errors say the line):
```
[theme]
base = dark              # light | dark | gray | haunted, then override any of:
bg = black               # bg fg track accent panel border focus_bg focus_fg disabled  (0..3 or white light dark black)
radius = 2
[.title]                 # a class (also "[class title]")
fg = white
bg = black
border = 2
pad = 3
font = vi15              # a font registered with ui.registerFont("vi15", &UFONT_VI_15)
```
`ui.loadTheme(text)` or `ui.loadTheme(file)` (any `Stream`); `ui.theme()` is `THEME_CUSTOM` afterwards, `setTheme` goes back to a built-in one.
Fonts: `ui.setDefaultFont(&UFONT_VI_15)`, `ui.setFont(id, &UFONT_VI_24)`, `ui.addFallbackFont(&UFONT_SYM_15)` (glyph fallback). WraithUI owns the
lcd's font selection while it draws and resets it afterwards.

**Scroll position indicators** appear on containers, lists, tables, text areas, menus and icon grids when the content is longer than the view:
`ui.setScrollbarMode(SB_ALWAYS | SB_AUTO_HIDE | SB_OFF)` (auto-hide fades 1.2 s after the last scroll).

## Input and focus
Feed keys with `ui.key(WraithUI::KEY_UP|DOWN|LEFT|RIGHT|OK|BACK)`, or `keyDown/keyUp` for long press (OK held 600 ms sends `EV_LONG` and opens
a context menu if the widget has one) and key repeat (arrow held 400 ms repeats every 90 ms on sliders, spinboxes, lists...). Up/down moves
the focus (lists, rollers, tables, menus, grids and text areas scroll first); left/right changes sliders, spinboxes, arcs, toggles, tabs, scales
and moves the cursor in an input. OK activates. BACK closes a popup, ends a selection, goes up a menu level, otherwise pops the screen stack
(`push/pop`), otherwise returns to the previous screen. A focused interactive `canvas` receives every key except BACK as `EV_KEY` / `EV_KEY_UP`; `ui.setKeyCapture(id, true)` gives any other widget (a `custom` keypad such as `WraithButtonMatrix`) the same.

### Pointer / touch
```cpp
ui.pointer(x, y, touching);     // call every loop with a polled panel (XPT2046 ...): edges are found for you
// or: ui.pointerDown(x, y); ui.pointerMove(x, y); ui.pointerUp(x, y);   (screen coordinates of the current rotation)
```
Tap = click (buttons, toggles, list rows, dropdown and popup entries, tabs, keys of the keyboard, menu items, icons, calendar days, spinbox sides,
caret position in text), press on a slider / arc / scale sets the value and dragging follows it, dragging scrolls a scrolling container
(or moves the selection of a list / table / menu / grid / roller), holding 600 ms sends `EV_LONG` (and opens the context menu). A canvas or custom widget gets
`EV_POINTER_DOWN / MOVE / UP` with `value = x | (y << 8)` relative to the widget. Taps on the status bar are ignored. Touch is verified with synthetic
events on the host only; there is no driver for a touch panel in this library.

### Keyboard and text entry
```cpp
uint8_t in = ui.input(1, 0, 0, 192, 40);                 // y = 0, height automatic (14 px with the 5x7 font)
uint8_t kb = ui.keyboard(1, 0, 16, 192, 45, in);         // 10 columns x 5 rows, 9 px per row minimum
ui.on(kb, [](uint8_t id, uint8_t ev, int16_t v, void*) { if (ev == WraithUI::EV_CLICK) /* OK key pressed */; });
```
Keys: arrows move over the keys (a wide key such as space is one step), OK presses. Bottom row: symbols page, `<` `>` move the cursor inside the
input, space, OK. Shift is one-shot like on a phone. The keys always use the built-in 5x7 font. With a hardware keypad: `ui.typeChar("x")` /
`ui.backspace()` edit the keyboard's input even while the keyboard has the focus.

**Vietnamese Telex** works in every input and editable text area, also through the on-screen keyboard and `typeChar`:
```cpp
ui.setTelex(true);                      // everywhere, or ui.setTelex(inputId, true) for one widget (an explicit false wins over the default)
// typing  d d u w o w c j   gives   được      Vieejt Nam -> Việt Nam      aa ee oo aw ow uw dd      s f r x j = tone, z = no tone
ui.setTelexOptions(WraithUI::TELEX_MODERN_TONE | WraithUI::TELEX_NO_INITIAL_W);
```
The engine (`WraithTelex.h`, no UI dependency) works on the word before the cursor: it decodes the syllable, applies the key and writes the
word back with the tone on the right vowel (modern "hòa, thủy" or classic "hoà, thuỷ"; `uow` -> ươ; a stopped ending c/ch/p/t only takes sắc or nặng).
A key that would make an impossible syllable is typed as a letter, so most English words are untouched; pressing the same key again undoes it
(`aaa` -> `aa`, `ass` -> `as`, `ww` -> `w`). Known limits: it is the usual Telex, so `test` becomes `tét` and a lone `w` becomes `ư`
(`TELEX_NO_INITIAL_W`); there is no auto-restore of a rejected word and no VNI / VIQR mode.

**Editing**: `setEditable(textarea, true)` makes a multi-line editor (cursor, up/down by line, `OK` = `EV_CLICK`). Selection and clipboard:
hold OK in an input or editable text area -> Select (LEFT/RIGHT, or UP/DOWN in a text area, grow the selection; OK ends it), Select all, Copy, Cut,
Paste, Clear. From code: `setSelection`, `selectAll`, `copy/cut/paste`, `setClipboard`, `setCursor`. Typing or Backspace replaces / deletes the
selection. The caret blinks.

## Events
```cpp
void onEv(uint8_t id, uint8_t ev, int16_t v, void* user) {
  if (ev == WraithUI::EV_CLICK) ...;   // button 1, list/table/roller row, menu item id, grid index, input submit, calendar OK
  if (ev == WraithUI::EV_VALUE) ...;   // slider, toggle, checkbox, spinbox, arc, tab, dropdown, calendar day, input length
}                                      // also EV_FOCUS, EV_DEFOCUS, EV_LONG, EV_CHAR, EV_OPEN, EV_CLOSE, EV_ANIM_DONE, EV_CONTEXT, EV_POINTER_*, EV_KEY(_UP)
ui.on(id, onEv, userPointer);
ui.onEvent(globalHandler);             // WraithUI 1 style: (id, value) for clicks and values only
```
### Event queue: slow handlers cannot freeze the screen
By default callbacks run inside `update()` / `key()`. With `ui.setDeferred(true)` nothing of yours runs there: events go to a queue (16 entries,
repeated `EV_VALUE` of one widget collapse into the latest, a timer is queued once, the oldest event is dropped when it is full and
`droppedEvents()` counts them) and you take them out when you want:
```cpp
ui.setDeferred(true);
ui.update(millis());                       // draws, animates, never calls a callback
WraithUI::Event e; if (ui.pollEvent(e)) handle(e);   // e.kind: Q_WIDGET (id, ev, value), Q_MSGBOX, Q_PERMISSION, Q_MENU, Q_TIMER (+ user pointer)
ui.dispatchEvents(4);                      // or: run up to 4 registered callbacks now
```
`remove(id)` drops the queued events of that widget, and a **handle** (`ui.handle(id)` / `ui.fromHandle(h)`) tells a script that its id was
removed and the slot reused. Call every UI function from one task; only draining the queue may happen elsewhere.

### Feedback for a buzzer / haptics
`ui.onFeedback(cb)` calls the HAL with `FB_FOCUS, FB_CLICK, FB_LONG, FB_TOGGLE, FB_VALUE, FB_SCROLL, FB_LIMIT, FB_KEY, FB_POPUP, FB_TOAST, FB_ALERT`
(permission dialog). `setFeedbackMask` picks kinds; fast repeats (value / scroll / key) are throttled to one per 25 ms. The library makes no sound itself.

## Building a UI from a description (for scripts)
`create()` + `set()` check every property; an error returns false / `NONE` and `lastError()` says why. A Lua binding is a loop:
```cpp
uint8_t id = ui.create("button", parentId);   ui.set(id, "text", "OK"); ui.set(id, "w", 60); ui.set(id, "name", "ok");   // ui.find("ok")
ui.set(id, "colour", 3);                      // false, lastError() = "unknown property 'colour'"
static const WraithUI::UiNode kids[] = {{"label", "text=\"Hello world\" w=80", nullptr, 0}, {"button", "text=Go grow=1 name=go", nullptr, 0}};
ui.build({"row", "gap=3 w=180 h=20", kids, 2});            // the same from a static tree
```
Types: `panel column row wrap grid label button bar slider toggle checkbox list gauge textarea input dropdown roller spinbox tabview arc meter led
spinner keyboard scale calendar canvas` (widgets that need a pointer to your data - image, table, chart, custom, menu, iconGrid - are created with the C++ call).
Properties: `x y w h text name class visible enabled align font grow span scroll layout gap pad cols value min max step vertical long items telex editable tab focus`;
properties that do not fit the widget type are refused. `items` takes `"A|B|C"` and copies it (`setItemsText`). Style by class instead of per widget (see Themes).
The library contains no Lua; this is the C++ seam such a binding calls. `examples/WraithScripting` shows it.

## Canvas
```cpp
uint8_t c = ui.canvas(0, 0, 13, 192, 50, /*focusable*/ true);     // pixels come from the canvas pool; NONE when it is full
ui.canvasClear(c, 0); ui.canvasLine(c, 0, 0, 191, 49, 3); ui.canvasCircle(c, 96, 25, 10, 3, true); ui.canvasBlit(c, 4, 4, sprite, 16, 16, 0);
uint16_t stride; uint8_t* px = ui.canvasBuffer(c, &stride);        // raw access for a renderer (4 pixels per byte, MSB first); then ui.canvasChanged(c)
```
Every call clips to the canvas and ignores bad ids, so scripts cannot write outside it. There is no text drawing into a canvas (draw text with widgets, or blit your own glyphs).

## Calculator (`WraithMath.h`)
```cpp
WraithCalc calc(ui);  calc.begin(0, 0, 0, 192, 63);      // editor + natural display (CasioMath): fractions, roots, powers, exact results
calc.insert("1/3+1/6");                                  // evaluated while you type: shows 1/2 and 0.5; OK stores Ans; calc.toggleExact()
```
`WraithButtonMatrix` (`WraithButtonMatrix.h`) is a keypad widget for it (keys, taps; see `docs/CALCULATOR.md`). `WraithCalc` is the WraithUI view (editor + display, one result). For a full calculator app with history use `CasioCalc` (`CasioCalc.h`: `typeChar`, `enter`, `draw`) and feed it keys yourself. Example: `examples/WraithCalculator`.

## Animation and timers
```cpp
ui.animate(id, WraithUI::P_X, 120, 300, CasioEase::OUT_BOUNCE);   // P_X P_Y P_W P_H P_VALUE P_SCROLL_X P_SCROLL_Y
uint8_t t = ui.timer(1000, [](void*) { ui.setText(clock, "tick"); });   ui.stopTimer(t);
```
Screens: `ui.show(n, WraithUI::TR_GLITCH|TR_STATIC|TR_MELT|TR_CRT|TR_SLIDE_LEFT|RIGHT|UP|DOWN, ms)`. Slides draw the old and the new screen live, so animations
and a blinking caret keep running during the move, and the status bar stays put.

## Custom widgets
```cpp
void draw(WraithUI& ui, CasioST75256& lcd, uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h, bool focused, void* user) {
  lcd.drawRect(x, y, w, h, 3); if (focused) lcd.fillRect(x + 2, y + 2, w - 4, h - 4, 3);   // clipped to the box
}
ui.custom(0, 10, 10, 60, 30, draw, nullptr, /*focusable*/ true);
```

## Limits
- RAM: `sizeof(WraithUI)` is about 16.8 KB on a 64-bit PC (about 10.7 KB with `WRAITH_CANVAS_POOL=0` and `WRAITH_I18N_POOL=0`; WraithUI 2 was 13.3 KB with
  its two slide snapshots). The ESP32's 32-bit pointers make it smaller; measure with `sizeof` on the target.
- Label / button text capacity is 24 bytes unless you pass `cap` (or use `setTextRef`; widgets made from an `@key` size themselves). Widget ids are
  slots: after `remove(id)` the slot is reused (use handles in scripts). Text of removed widgets is reclaimed (the text pool compacts when it runs out).
- Popups: one msgbox / permission dialog / context menu / open dropdown at a time (a toast may show with any). Toasts queue.
- Layout is computed when something changes; a content-sized container measures its children, it does not shrink below a child that has a fixed size.
- A `menu` has 4 levels, 2 menus exist at once (`WRAITH_MAX_MENUS`); a `permissionDialog` shows up to 6 permissions.
- Selection and context menus work on inputs and editable text areas; a `canvas` has no text drawing; i18n lookups are linear (fine for tens of keys).

## WraithUI 4 (1.7.0)

### Virtual list
`vlist()` is `list()` for long lists: up to 32767 rows and nothing stored per row. The callback gives the text of a row at draw time:
```cpp
const char* rowText(uint16_t i, void* user, char* buf, uint8_t cap) { snprintf(buf, cap, "%s  Muc %u", SYM_WIFI, i + 1); return buf; }
ui.addFallbackFont(&UFONT_SYM_15);                       // row text may carry SYM_ icons
uint8_t l = ui.vlist(0, 2, 2, 116, 59, 3000, rowText);   // screen, x, y, w, h, count, callback [, user]
ui.setCount(l, 2500);  ui.refresh(l);  ui.scrollToRow(l, 1200, true);
```
Only the rows on screen are requested. Keys, touch, drag, `value()` (the selected row), `setValue()` and `EV_CLICK` (value = row) work as in `list()`;
holding UP / DOWN for more than a second scrolls 4 rows per repeat, after 2.4 s 14 rows. A returned pointer must stay valid until the next callback call
(a table entry, a flash string, or the `buf` you were given). `setItems()` is ignored on a virtual list. The number of virtual lists is `WRAITH_MAX_VLISTS`.

### Smooth round widgets
`ui.setSmoothShapes(true)` draws knob / arc, gauge, spinner, LED, switch and slider handles with anti-aliased edges. On by default in the full profile.

### Why there are no dirty rectangles
A full redraw of a busy screen measured about 50 us on a PC, so roughly 1-2 ms on an ESP32-S3, while the SPI transfer takes tens of ms and `display()` already sends
only the changed columns. A partial redraw would add bugs for no visible gain, so WraithUI still redraws whole screens.
