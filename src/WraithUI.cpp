#include "WraithUI.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static inline int16_t imin(int16_t a, int16_t b) { return a < b ? a : b; }
static inline int16_t imax(int16_t a, int16_t b) { return a > b ? a : b; }
static char g_empty[1] = {0};

WraithUI::WraithUI(CasioST75256& lcd) : _lcd(lcd) {
  for (uint8_t i = 0; i < FB_COUNT; i++) _fbLast[i] = 0;
  for (uint8_t i = 0; i < ST_COUNT; i++) _sb.v[i] = 0;
  _sb.v[ST_BATTERY] = -1; _sb.v[ST_WIFI] = -1; _sb.title[0] = 0;
  for (uint8_t i = 0; i < WRAITH_MAX_MENUS; i++) { memset(&_menus[i], 0, sizeof(_menus[i])); _menus[i].owner = NONE; }
#if WRAITH_CANVAS_POOL > 0
  for (uint8_t i = 0; i < WRAITH_MAX_CANVAS; i++) { _cb[i].off = _cb[i].len = 0; _cb[i].owner = NONE; }
#endif
  for (uint8_t i = 0; i < WRAITH_I18N_LANGS; i++) { _lang[i].used = false; _lang[i].code[0] = 0; _lang[i].tbl = nullptr; _lang[i].n = 0; }
  for (uint8_t i = 0; i < WRAITH_MAX_CLASSES; i++) _cls[i].name[0] = 0;
  for (uint8_t i = 0; i < WRAITH_MAX_FONTS; i++) { _fonts[i].name[0] = 0; _fonts[i].f = nullptr; }
  _toast.text[0] = 0;
  setTheme(THEME_LIGHT);
}

// ================= theme and style =================
void WraithUI::setTheme(Theme t) {
  _theme = t;
  //            bg fg trk acc pnl bdr fbg ffg dis rad
  static const Colors L = {0, 3, 1, 3, 0, 3, 3, 0, 1, 3}, D = {3, 0, 2, 0, 3, 0, 0, 3, 2, 3},
                      G = {1, 3, 0, 3, 0, 3, 3, 0, 2, 3}, H = {3, 0, 2, 0, 3, 0, 0, 3, 2, 0};
  _c = t == THEME_DARK ? D : t == THEME_GRAY ? G : t == THEME_HAUNTED ? H : L;
  _dirty = true;
}

WraithUI::Style WraithUI::style(const W& w) const {
  Style s;
  if (w.cls && w.cls <= _nCls) s = _cls[w.cls - 1].st;
  if (const Style* o = w.style) {
    if (o->fg >= 0) s.fg = o->fg;
    if (o->bg >= 0) s.bg = o->bg;
    if (o->border >= 0) s.border = o->border;
    if (o->borderColor >= 0) s.borderColor = o->borderColor;
    if (o->radius >= 0) s.radius = o->radius;
    if (o->pad >= 0) s.pad = o->pad;
    if (o->font) s.font = o->font;
  }
  return s;
}

WraithUI::Colors WraithUI::colors(const W& w) const {
  Colors c = _c;
  if (!w.style && !w.cls) return c;
  Style s = style(w);
  if (s.fg >= 0)          { c.fg = s.fg & 3; c.accent = s.fg & 3; }
  if (s.bg >= 0)          c.panel = s.bg > 4 ? 4 : s.bg;          // 4 = transparent
  if (s.borderColor >= 0) c.border = s.borderColor & 3;
  if (s.radius >= 0)      c.radius = s.radius;
  return c;
}
int16_t WraithUI::borderPad(const W& w) const {
  if (!w.style && !w.cls) return 1 + w.pad;
  Style s = style(w);
  return (s.border >= 0 ? s.border : 1) + (s.pad >= 0 ? s.pad : w.pad);
}

// ================= text pool =================
// Widget text grows up from the start of the pool and is reclaimed when a widget is removed (compactPool); permanent strings (i18n
// keys, item lists made by setItemsText) grow down from the end.
char* WraithUI::allocText(uint16_t cap) {
  if (_poolUsed + cap > _poolTop) { if (_poolWasted) compactPool(); if (_poolUsed + cap > _poolTop) return nullptr; }
  char* p = _pool + _poolUsed; _poolUsed += cap; memset(p, 0, cap); return p;
}
char* WraithUI::allocPerm(uint16_t len) {
  if (_poolTop < len || _poolTop - len < _poolUsed) { if (_poolWasted) compactPool(); if (_poolTop < len || _poolTop - len < _poolUsed) return nullptr; }
  _poolTop -= len; return _pool + _poolTop;
}
void WraithUI::freeText(W& w) {
  if (w.txt && w.cap && inPool(w.txt) && w.txt < _pool + _poolUsed) {
    if (w.txt + w.cap == _pool + _poolUsed) _poolUsed -= w.cap; else _poolWasted += w.cap;
  }
  w.txt = nullptr; w.cap = 0;
}
void WraithUI::compactPool() {
  uint16_t dst = 0; char* limit = _pool + _poolUsed;
  for (;;) {
    W* best = nullptr;
    for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) {
      W& k = _w[i];
      if (k.type == T_FREE || !k.cap || !k.txt || k.txt < _pool + dst || k.txt >= limit) continue;
      if (!best || k.txt < best->txt) best = &k;
    }
    if (!best) break;
    if (best->txt != _pool + dst) memmove(_pool + dst, best->txt, best->cap);
    best->txt = _pool + dst; dst += best->cap;
  }
  _poolUsed = dst; _poolWasted = 0;
}
static void copyUtf8(char* d, uint16_t cap, const char* s) {
  size_t n = strlen(s);
  if (n >= cap) { n = cap - 1; while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--; }   // never cut inside a UTF-8 sequence
  memcpy(d, s, n); d[n] = 0;
}
void WraithUI::setKey(uint8_t id, const char* key) {
  W& w = _w[id];
  if ((w.f2 & F2_KEY) && w.p1 && !strcmp((const char*)w.p1, key)) return;
  size_t n = strlen(key) + 1;
  char* p = allocPerm((uint16_t)n);
  if (!p) { w.f2 &= ~F2_KEY; return; }
  memcpy(p, key, n); w.p1 = p; w.f2 |= F2_KEY;
}
void WraithUI::initText(W& w, const char* t, uint16_t cap) {
  if (!t) t = "";
  uint8_t id = (uint8_t)(&w - _w);
  const char* shown = t; uint16_t need;
  if (t[0] == '@' && t[1]) {
    setKey(id, t + 1);
    if (w.f2 & F2_KEY) { shown = this->t(t + 1); need = (uint16_t)imax((int16_t)strlen(shown), (int16_t)maxTrLen(t + 1)) + 1; }
    else need = (uint16_t)strlen(t) + 1;
  } else need = (uint16_t)strlen(t) + 1;
  if (cap == 0) cap = need < 24 ? 24 : need;
  w.txt = allocText(cap);
  if (!w.txt) { w.txt = g_empty; w.cap = 0; return; }
  w.cap = cap; copyUtf8(w.txt, cap, shown);
}
void WraithUI::refreshKeyText(uint8_t id) {
  W& w = _w[id];
  if (!(w.f2 & F2_KEY) || !w.p1 || !w.txt || !w.cap) return;
  copyUtf8(w.txt, w.cap, t((const char*)w.p1));
  if (w.type == T_INPUT) w.val = (int16_t)strlen(w.txt);
  _dirty = _layoutDirty = true;
}
void WraithUI::setTextKey(uint8_t id, const char* key) {
  if (!alive(id) || !key) return;
  W& w = _w[id];
  setKey(id, key);
  if (!(w.f2 & F2_KEY)) return;
  if (!w.txt || !w.cap) { uint16_t cap = (uint16_t)imax(24, (int16_t)(maxTrLen(key) + 1)); w.txt = allocText(cap); if (!w.txt) { w.txt = g_empty; w.cap = 0; return; } w.cap = cap; }
  refreshKeyText(id);
}
void WraithUI::setText(uint8_t id, const char* t) {
  if (!alive(id)) return;
  W& w = _w[id]; if (!t) t = "";
  if (t[0] == '@' && t[1] && w.type != T_INPUT && w.type != T_TEXTAREA) { setTextKey(id, t + 1); return; }
  w.f2 &= ~F2_KEY;
  if (!w.txt || w.cap == 0) { initText(w, t, 0); }
  else copyUtf8(w.txt, w.cap, t);
  if (w.type == T_INPUT || (w.type == T_TEXTAREA && (w.f2 & F2_EDIT))) w.val = (int16_t)strlen(w.txt);
  if (_sel.active && _sel.id == id) clearSelection();
  _dirty = _layoutDirty = true;
}
void WraithUI::setTextRef(uint8_t id, const char* t) {
  if (!alive(id)) return;
  W& w = _w[id]; freeText(w);
  w.f2 &= ~F2_KEY; w.txt = (char*)(t ? t : g_empty); w.cap = 0; _dirty = _layoutDirty = true;
}
const char* WraithUI::text(uint8_t id) const { return alive(id) && _w[id].txt ? _w[id].txt : ""; }
void WraithUI::clearText(uint8_t id) {
  if (alive(id) && _w[id].cap) { _w[id].txt[0] = 0; _w[id].top = 0; _w[id].val = 0; _w[id].flags |= F_FOLLOW; if (_sel.active && _sel.id == id) clearSelection(); _dirty = true; }
}
void WraithUI::appendText(uint8_t id, const char* t) {
  if (!alive(id) || !t || !_w[id].cap) return;
  W& w = _w[id]; size_t add = strlen(t), len = strlen(w.txt);
  if (add >= w.cap) { t += add - (w.cap - 1); while (((uint8_t)*t & 0xC0) == 0x80) t++; add = strlen(t); }
  if (len + add >= w.cap) {                                       // full: drop the oldest lines (or bytes) to make room
    size_t drop = len + add - (w.cap - 1), cut = drop;
    while (w.txt[cut] && w.txt[cut] != '\n') cut++;
    if (w.txt[cut] == '\n') cut++; else { cut = drop; while (((uint8_t)w.txt[cut] & 0xC0) == 0x80) cut++; }
    memmove(w.txt, w.txt + cut, len - cut + 1); len -= cut;
    if (w.val >= (int16_t)cut) w.val -= (int16_t)cut; else w.val = 0;
  }
  memcpy(w.txt + len, t, add); w.txt[len + add] = 0;
  _dirty = true;
}

// ================= creation =================
uint8_t WraithUI::alloc(uint8_t type, uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h) {
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++)
    if (_w[i].type == T_FREE) {
      W& k = _w[i]; uint8_t g = k.gen; k = W(); k.gen = g;
      k.type = type; k.screen = scr; k.x = x; k.y = y; k.w = w; k.h = h;
      k.flags = F_VISIBLE | F_ENABLED; k.autosz = (w == 0 ? 1 : 0) | (h == 0 ? 2 : 0);
      _dirty = _layoutDirty = true;
      return i;
    }
  return NONE;
}
uint8_t WraithUI::panel(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h) { return alloc(T_PANEL, s, x, y, w, h); }
uint8_t WraithUI::badge(uint8_t s, int16_t x, int16_t y, const char* t, uint16_t cap) {
  uint8_t i = alloc(T_PILL, s, x, y, 0, 0); if (i != NONE) { initText(_w[i], t, cap); _w[i].align = CENTER; _w[i].val = 1; } return i;
}
uint8_t WraithUI::chip(uint8_t s, int16_t x, int16_t y, const char* t, bool sel, uint16_t cap) {
  uint8_t i = alloc(T_PILL, s, x, y, 0, 0); if (i != NONE) { initText(_w[i], t, cap); _w[i].align = CENTER; _w[i].val = sel ? 1 : 0; } return i;
}
uint8_t WraithUI::label(uint8_t s, int16_t x, int16_t y, int16_t w, const char* t, Align a, uint16_t cap) {
  uint8_t i = alloc(T_LABEL, s, x, y, w, 0); if (i != NONE) { initText(_w[i], t, cap); _w[i].align = a; } return i;
}
uint8_t WraithUI::button(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, const char* t, uint16_t cap) {
  uint8_t i = alloc(T_BUTTON, s, x, y, w, h); if (i != NONE) { initText(_w[i], t, cap); _w[i].align = CENTER; } return i;
}
uint8_t WraithUI::bar(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, int16_t v, int16_t mn, int16_t mx) {
  uint8_t i = alloc(T_BAR, s, x, y, w, h);
  if (i != NONE) { _w[i].mn = mn; _w[i].mx = mx; _w[i].val = v; _w[i].disp = (int32_t)v * 16; } return i;
}
uint8_t WraithUI::slider(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t v, int16_t st) {
  uint8_t i = alloc(T_SLIDER, s, x, y, w, 11);
  if (i != NONE) { _w[i].mn = mn; _w[i].mx = mx; _w[i].val = v; _w[i].step = st ? st : 1; _w[i].disp = (int32_t)v * 16; } return i;
}
uint8_t WraithUI::toggle(uint8_t s, int16_t x, int16_t y, bool on) {
  uint8_t i = alloc(T_TOGGLE, s, x, y, 22, 11); if (i != NONE) _w[i].val = on; return i;
}
uint8_t WraithUI::checkbox(uint8_t s, int16_t x, int16_t y, int16_t w, const char* t, bool c, uint16_t cap) {
  uint8_t i = alloc(T_CHECK, s, x, y, w, 9); if (i != NONE) { initText(_w[i], t, cap); _w[i].val = c; } return i;
}
uint8_t WraithUI::vlist(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t count, ListCb cb, void* user) {
  if (!cb) return NONE;
  VState* slot = nullptr;
  for (uint8_t i = 0; i < WRAITH_MAX_VLISTS; i++) if (_vs[i].owner == NONE) { slot = &_vs[i]; break; }
  if (!slot) return NONE;
  uint8_t i = alloc(T_LIST, s, x, y, w, h);
  if (i == NONE) return NONE;
  slot->owner = i; slot->cb = cb; slot->user = user;
  _w[i].f2 |= F2_VIRT; _w[i].n16 = count > 32767 ? 32767 : count; _w[i].p1 = nullptr;
  return i;
}
void WraithUI::setCount(uint8_t id, uint16_t count) {
  if (!alive(id) || !isVirt(_w[id])) return;
  W& w = _w[id]; if (count > 32767) count = 32767;
  w.n16 = count;
  if (w.val >= (int16_t)count) w.val = count ? count - 1 : 0;
  if (w.sy > w.val) w.sy = w.val;
  if (w.sy < 0) w.sy = 0;
  listKeepVisible(w); _dirty = true;
}
uint16_t WraithUI::count(uint8_t id) const { return (id < WRAITH_MAX_WIDGETS && _w[id].type == T_LIST) ? listCount(_w[id]) : 0; }
void WraithUI::scrollToRow(uint8_t id, uint16_t row, bool select) {
  if (!alive(id) || !isVirt(_w[id])) return;
  W& w = _w[id]; if (!w.n16) return;
  if (row >= w.n16) row = w.n16 - 1;
  if (select) w.val = (int16_t)row;
  useFont(w); int16_t rowH = _lcd.fontHeight() + 1, rows = (w.h - 2) / rowH; _lcd.clearUFonts(); if (rows < 1) rows = 1;
  int16_t t = (int16_t)row - rows / 2; int16_t maxTop = (int16_t)w.n16 - rows; if (maxTop < 0) maxTop = 0;
  w.sy = t < 0 ? 0 : t > maxTop ? maxTop : t; _dirty = true;
}
const char* WraithUI::listItem(const W& w, int16_t idx) {
  if (isVirt(w)) {
    uint8_t id = (uint8_t)(&w - _w); VState* v = vstate(id);
    if (!v || !v->cb || idx < 0 || idx >= (int16_t)w.n16) return "";
    _vbuf[0] = 0; const char* t = v->cb((uint16_t)idx, v->user, _vbuf, sizeof(_vbuf));
    return t ? t : "";
  }
  return ((const char* const*)w.p1)[idx];
}

uint8_t WraithUI::list(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* items, uint8_t n) {
  uint8_t i = alloc(T_LIST, s, x, y, w, h); if (i != NONE) { _w[i].p1 = items; _w[i].n = n; } return i;
}
uint8_t WraithUI::gauge(uint8_t s, int16_t cx, int16_t cy, int16_t r, int16_t mn, int16_t mx, int16_t v) {
  uint8_t i = alloc(T_GAUGE, s, cx, cy, r, r);
  if (i != NONE) { _w[i].mn = mn; _w[i].mx = mx; _w[i].val = v; _w[i].disp = (int32_t)v * 16; _w[i].autosz = 0; } return i;
}
uint8_t WraithUI::chart(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, int16_t* buf, uint16_t n, int16_t vmin, int16_t vmax) {
  uint8_t i = alloc(T_CHART, s, x, y, w, h);
  if (i != NONE) { _w[i].p1 = buf; _w[i].n16 = n; _w[i].mn = vmin; _w[i].mx = vmax; } return i;
}
uint8_t WraithUI::textarea(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t cap) {
  uint8_t i = alloc(T_TEXTAREA, s, x, y, w, h);
  if (i != NONE) { initText(_w[i], "", cap); _w[i].flags |= F_INTERACT | F_FOLLOW; } return i;
}
uint8_t WraithUI::input(uint8_t s, int16_t x, int16_t y, int16_t w, uint16_t cap) {
  uint8_t i = alloc(T_INPUT, s, x, y, w, 0); if (i != NONE) initText(_w[i], "", cap); return i;
}
uint8_t WraithUI::dropdown(uint8_t s, int16_t x, int16_t y, int16_t w, const char* const* items, uint8_t n) {
  uint8_t i = alloc(T_DROPDOWN, s, x, y, w, 0); if (i != NONE) { _w[i].p1 = items; _w[i].n = n; } return i;
}
uint8_t WraithUI::roller(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* items, uint8_t n) {
  uint8_t i = alloc(T_ROLLER, s, x, y, w, h); if (i != NONE) { _w[i].p1 = items; _w[i].n = n; } return i;
}
uint8_t WraithUI::spinbox(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t v, int16_t st) {
  uint8_t i = alloc(T_SPINBOX, s, x, y, w, 0); if (i != NONE) { _w[i].mn = mn; _w[i].mx = mx; _w[i].val = v; _w[i].step = st ? st : 1; } return i;
}
uint8_t WraithUI::tabview(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* tabs, uint8_t n) {
  uint8_t i = alloc(T_TABVIEW, s, x, y, w, h); if (i != NONE) { _w[i].p1 = tabs; _w[i].n = n; } return i;
}
uint8_t WraithUI::arc(uint8_t s, int16_t x, int16_t y, int16_t size, int16_t mn, int16_t mx, int16_t v, bool inter) {
  uint8_t i = alloc(T_ARC, s, x, y, size, size);
  if (i != NONE) { _w[i].mn = mn; _w[i].mx = mx; _w[i].val = v; _w[i].disp = (int32_t)v * 16; if (inter) _w[i].flags |= F_INTERACT; } return i;
}
uint8_t WraithUI::meter(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t mn, int16_t mx, int16_t v, uint8_t ticks) {
  uint8_t i = alloc(T_METER, s, x, y, w, w / 2 + 10);
  if (i != NONE) { _w[i].mn = mn; _w[i].mx = mx; _w[i].val = v; _w[i].disp = (int32_t)v * 16; _w[i].n = ticks < 2 ? 2 : ticks; } return i;
}
uint8_t WraithUI::led(uint8_t s, int16_t x, int16_t y, int16_t size, uint8_t level) {
  uint8_t i = alloc(T_LED, s, x, y, size, size); if (i != NONE) _w[i].val = level > 3 ? 3 : level; return i;
}
uint8_t WraithUI::spinner(uint8_t s, int16_t x, int16_t y, int16_t size) { return alloc(T_SPINNER, s, x, y, size, size); }
uint8_t WraithUI::image(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, const uint8_t* bmp, int16_t transparent) {
  uint8_t i = alloc(T_IMAGE, s, x, y, w, h); if (i != NONE) { _w[i].p1 = bmp; _w[i].mn = transparent; } return i;
}
uint8_t WraithUI::table(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, const char* const* cells, uint8_t cols, uint8_t rows, bool header) {
  uint8_t i = alloc(T_TABLE, s, x, y, w, h);
  if (i != NONE) { _w[i].p1 = cells; _w[i].cols = cols ? cols : 1; _w[i].n = rows; _w[i].flags |= F_INTERACT | (header ? F_HEADER : 0); } return i;
}
uint8_t WraithUI::keyboard(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t target) {
  uint8_t i = alloc(T_KEYBOARD, s, x, y, w, h); if (i != NONE) { _w[i].top = target; _w[i].val = 10; } return i;     // cursor starts on "q"
}
uint8_t WraithUI::custom(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, DrawCb draw, void* user, bool focusable) {
  uint8_t i = alloc(T_CUSTOM, s, x, y, w, h); if (i != NONE) { _w[i].p1 = (const void*)draw; _w[i].user = user; if (focusable) _w[i].flags |= F_INTERACT; } return i;
}
uint8_t WraithUI::scale(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, int16_t mn, int16_t mx, uint8_t major, uint8_t minor, bool inter) {
  uint8_t i = alloc(T_SCALE, s, x, y, w, h);
  if (i != NONE) { W& k = _w[i]; k.mn = mn; k.mx = mx > mn ? mx : mn + 1; k.val = mn; k.n = major ? major : 1; k.cols = minor; k.step = 1; if (w < h) k.flags |= F_VERT; if (inter) k.flags |= F_INTERACT; }
  return i;
}
uint8_t WraithUI::calendar(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, int16_t year, uint8_t month, uint8_t day) {
  uint8_t i = alloc(T_CALENDAR, s, x, y, w, h);
  if (i != NONE) { _w[i].disp = 0; _w[i].p2 = nullptr; setDate(i, year, month, day); }
  return i;
}
uint8_t WraithUI::menu(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, const MenuItem* items, uint8_t n, const char* title) {
  uint8_t slot = NONE;
  for (uint8_t k = 0; k < WRAITH_MAX_MENUS; k++) if (_menus[k].owner == NONE) { slot = k; break; }
  if (slot == NONE) return NONE;
  uint8_t i = alloc(T_MENU, s, x, y, w, h);
  if (i == NONE) return NONE;
  MenuState& m = _menus[slot]; memset(&m, 0, sizeof(m)); m.owner = i; m.depth = 0;
  m.lv[0].items = items; m.lv[0].n = n; m.lv[0].title = title;
  _w[i].cols = slot;
  return i;
}
uint8_t WraithUI::iconGrid(uint8_t s, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t cols, const IconItem* items, uint8_t n) {
  uint8_t i = alloc(T_ICONGRID, s, x, y, w, h);
  if (i != NONE) { _w[i].p1 = items; _w[i].n = n; _w[i].cols = cols ? cols : 1; }
  return i;
}
void WraithUI::setIcons(uint8_t id, const IconItem* items, uint8_t n) {
  if (!alive(id) || _w[id].type != T_ICONGRID) return;
  if (isVirt(_w[id])) return;                                     // a virtual list gets its rows from the callback
  _w[id].p1 = items; _w[id].n = n; if (_w[id].val >= n) _w[id].val = n ? n - 1 : 0; _w[id].top = 0; _dirty = true;
}

// ================= properties =================
static bool isAncestor(const WraithUI* ui, uint8_t anc, uint8_t id, const void*) { (void)ui; (void)anc; (void)id; return false; }
void WraithUI::setParent(uint8_t child, uint8_t parent, uint8_t tab) {
  if (!alive(child) || !alive(parent) || child == parent || !isContainer(_w[parent])) return;
  for (uint8_t c = parent, d = 0; c != NONE && d < 10; c = _w[c].parent, d++) if (c == child) return;   // no cycles
  (void)isAncestor;
  _w[child].parent = parent; _w[child].tab = tab; _w[child].screen = _w[parent].screen;
  _dirty = _layoutDirty = true;
}
void WraithUI::setLayout(uint8_t c, Layout l, uint8_t gap, uint8_t pad) {
  if (!alive(c)) return;
  _w[c].layout = l; _w[c].gap = gap; _w[c].pad = pad; _dirty = _layoutDirty = true;
}
void WraithUI::setGrid(uint8_t c, uint8_t cols, uint8_t gap, uint8_t pad) {
  if (!alive(c)) return;
  _w[c].layout = LAYOUT_GRID; _w[c].cols = cols ? cols : 1; _w[c].gap = gap; _w[c].pad = pad; _dirty = _layoutDirty = true;
}
void WraithUI::setSpan(uint8_t c, uint8_t span) { if (alive(c)) { _w[c].span = span ? span : 1; _dirty = _layoutDirty = true; } }
void WraithUI::setGrow(uint8_t c, uint8_t f) { if (alive(c)) { _w[c].grow = f; _dirty = _layoutDirty = true; } }
void WraithUI::setScrollable(uint8_t c, bool on) {
  if (!alive(c)) return;
  if (on) _w[c].flags |= F_SCROLL; else { _w[c].flags &= ~F_SCROLL; _w[c].sx = _w[c].sy = 0; } _dirty = _layoutDirty = true;
}
void WraithUI::scrollTo(uint8_t c, int16_t x, int16_t y, uint16_t ms) {
  if (!alive(c)) return;
  if (ms) { animate(c, P_SCROLL_X, x, ms); animate(c, P_SCROLL_Y, y, ms); }
  else { _w[c].sx = x; _w[c].sy = y; clampScroll(_w[c]); _dirty = true; _lastScroll = _now; }
}
void WraithUI::setLongMode(uint8_t id, LongMode m) { if (alive(id)) { _w[id].longMode = m; _dirty = _layoutDirty = true; } }
void WraithUI::setAlign(uint8_t id, Align a) { if (alive(id)) { _w[id].align = a; _dirty = _layoutDirty = true; } }
void WraithUI::setValue(uint8_t id, int16_t v) {
  if (!alive(id)) return;
  W& w = _w[id];
  if (w.type == T_INPUT || w.type == T_TEXTAREA) return;
  if (w.type == T_CALENDAR) { setDate(id, w.mx, (uint8_t)w.mn, (uint8_t)(v < 1 ? 1 : v)); return; }
  if (w.type == T_MENU) { MenuState* m = menuState(id); if (m) { MenuLevel& L = m->lv[m->depth]; L.sel = (uint8_t)(v < 0 ? 0 : v >= L.n ? (L.n ? L.n - 1 : 0) : v); _dirty = true; } return; }
  if (isVirt(w)) { v = imax(0, imin(v, (int16_t)w.n16 - 1)); w.val = v; listKeepVisible(w); _dirty = true; return; }
  if (v < w.mn) v = w.mn;
  if (v > w.mx) v = w.mx;
  if (w.type == T_LIST || w.type == T_DROPDOWN || w.type == T_ROLLER || w.type == T_TABLE || w.type == T_ICONGRID) { v = imax(0, imin(v, (int16_t)w.n - 1 - ((w.flags & F_HEADER) ? 1 : 0))); if (w.type == T_LIST) listKeepVisible(w); }
  if (w.type == T_TABVIEW) v = imax(0, imin(v, (int16_t)w.n - 1));
  w.val = v; _dirty = true;
  if (w.type == T_TABVIEW || w.type == T_LED || w.type == T_TOGGLE || w.type == T_CHECK) _layoutDirty = true;
}
int16_t WraithUI::value(uint8_t id) const {
  if (!alive(id)) return 0;
  const W& w = _w[id];
  if (w.type == T_MENU) { for (uint8_t k = 0; k < WRAITH_MAX_MENUS; k++) if (_menus[k].owner == id) return _menus[k].lv[_menus[k].depth].sel; return 0; }
  return w.val;
}
void WraithUI::setRange(uint8_t id, int16_t mn, int16_t mx, int16_t st) {
  if (!alive(id)) return;
  _w[id].mn = mn; _w[id].mx = mx; if (st) _w[id].step = st;
  if (_w[id].val < mn) _w[id].val = mn;
  if (_w[id].val > mx) _w[id].val = mx;
  _dirty = true;
}
void WraithUI::setItems(uint8_t id, const char* const* items, uint8_t n) {
  if (!alive(id)) return;
  _w[id].p1 = items; _w[id].n = n; if (_w[id].val >= n) _w[id].val = n ? n - 1 : 0; _dirty = _layoutDirty = true;
}
bool WraithUI::setItemsText(uint8_t id, const char* joined) {
  if (!alive(id) || !joined) return false;
  uint8_t cnt = 1; size_t len = strlen(joined);
  for (size_t i = 0; i < len; i++) if (joined[i] == '|') cnt++;
  if (_ptrUsed + cnt > WRAITH_ITEM_PTRS) return fail("item pointer pool full");
  char* copy = allocPerm((uint16_t)(len + 1));
  if (!copy) return fail("text pool full");
  memcpy(copy, joined, len + 1);
  uint8_t first = _ptrUsed, k = 0; char* p = copy;
  for (;;) {
    _ptrPool[first + k++] = p;
    char* bar = strchr(p, '|');
    if (!bar) break;
    *bar = 0; p = bar + 1;
  }
  _ptrUsed += k;
  setItems(id, &_ptrPool[first], k);
  return true;
}
void WraithUI::chartPush(uint8_t id, int16_t s) {
  if (!alive(id) || _w[id].type != T_CHART || !_w[id].p1 || !_w[id].n16) return;
  int16_t* b = (int16_t*)_w[id].p1;
  memmove(b, b + 1, (_w[id].n16 - 1) * sizeof(int16_t)); b[_w[id].n16 - 1] = s; _dirty = true;
}
void WraithUI::setChartType(uint8_t id, ChartType t) { if (alive(id) && _w[id].type == T_CHART) { _w[id].top = t; _dirty = true; } }
void WraithUI::setChartGrid(uint8_t id, uint8_t dx, uint8_t dy, bool labels) {
  if (!alive(id) || _w[id].type != T_CHART) return;
  _w[id].cols = dx; _w[id].n = dy; if (labels) _w[id].f2 |= F2_LABELS; else _w[id].f2 &= ~F2_LABELS; _dirty = true;
}
void WraithUI::setVertical(uint8_t id, bool v) { if (alive(id)) { if (v) _w[id].flags |= F_VERT; else _w[id].flags &= ~F_VERT; _dirty = true; } }
void WraithUI::setVisible(uint8_t id, bool v) {
  if (!alive(id)) return;
  if (v) _w[id].flags |= F_VISIBLE;
  else _w[id].flags &= ~F_VISIBLE;
  _dirty = _layoutDirty = true;
}
void WraithUI::setEnabled(uint8_t id, bool e) {
  if (!alive(id)) return;
  if (e) _w[id].flags |= F_ENABLED; else _w[id].flags &= ~F_ENABLED; _dirty = true;
}
void WraithUI::setPos(uint8_t id, int16_t x, int16_t y) { if (alive(id)) { _w[id].x = x; _w[id].y = y; _dirty = true; if (_w[id].parent != NONE) _layoutDirty = true; } }
void WraithUI::setSize(uint8_t id, int16_t w, int16_t h) {
  if (!alive(id)) return;
  _w[id].w = w; _w[id].h = h; _w[id].autosz = (w == 0 ? 1 : 0) | (h == 0 ? 2 : 0); _dirty = _layoutDirty = true;
}
void WraithUI::setStyle(uint8_t id, const Style* s) { if (alive(id)) { _w[id].style = s; _dirty = _layoutDirty = true; } }
void WraithUI::setClass(uint8_t id, const char* cls) {
  if (!alive(id)) return;
  if (!cls || !*cls) { _w[id].cls = 0; _dirty = _layoutDirty = true; return; }
  for (uint8_t i = 0; i < _nCls; i++) if (!strcmp(_cls[i].name, cls)) { _w[id].cls = i + 1; _dirty = _layoutDirty = true; return; }
  fail("unknown class", cls);
}
void WraithUI::setName(uint8_t id, const char* name) {
  if (!alive(id)) return;
  size_t n = name ? strlen(name) : 0; if (n > 15) n = 15;
  if (n) memcpy(_w[id].name, name, n);
  _w[id].name[n] = 0;
}
uint8_t WraithUI::find(const char* name) const {
  if (!name || !*name) return NONE;
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) if (_w[i].type != T_FREE && !strcmp(_w[i].name, name)) return i;
  return NONE;
}
void WraithUI::remove(uint8_t id) {
  if (!alive(id)) return;
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) if (_w[i].type != T_FREE && _w[i].parent == id) remove(i);
  for (uint8_t a = 0; a < WRAITH_MAX_ANIMS; a++) if (_an[a].id == id) _an[a].id = NONE;
  if (_focus == id) _focus = NONE;
  if (_ddOpen == id) _ddOpen = NONE;
  if (_flashId == id) _flashId = NONE;
  if (_pressed == id) _pressed = NONE;
  if (_ctx.active && _ctx.owner == id) _ctx.active = false;
  if (_sel.active && _sel.id == id) clearSelection();
  if (_ptr.id == id) _ptr.id = NONE;
  if (_ptr.scroller == id) _ptr.scroller = NONE;
  canvasFree(id);
  for (uint8_t k = 0; k < WRAITH_MAX_VLISTS; k++) if (_vs[k].owner == id) _vs[k] = VState();
  for (uint8_t k = 0; k < WRAITH_MAX_MENUS; k++) if (_menus[k].owner == id) _menus[k].owner = NONE;
  dropEventsFor(id);
  W& w = _w[id]; freeText(w);
  uint8_t g = (uint8_t)(w.gen + 1); w = W(); w.gen = g;
  _dirty = _layoutDirty = true;
}

// ================= visibility and focus =================
bool WraithUI::shown(uint8_t id) const {
  uint8_t c = id;
  for (uint8_t depth = 0; depth < 8 && c < WRAITH_MAX_WIDGETS; depth++) {
    const W& k = _w[c];
    if (k.type == T_FREE || !(k.flags & F_VISIBLE)) return false;
    if (k.parent == NONE) return k.screen == _screen;
    const W& p = _w[k.parent];
    if (p.type == T_TABVIEW && k.tab != NONE && k.tab != p.val) return false;
    c = k.parent;
  }
  return false;
}
bool WraithUI::focusable(uint8_t id) const {
  if (!alive(id) || !shown(id) || !(_w[id].flags & F_ENABLED)) return false;
  switch (_w[id].type) {
    case T_BUTTON: case T_SLIDER: case T_TOGGLE: case T_CHECK: case T_LIST: case T_DROPDOWN: case T_ROLLER:
    case T_SPINBOX: case T_TABVIEW: case T_INPUT: case T_KEYBOARD: case T_MENU: case T_ICONGRID: case T_CALENDAR: return true;
    case T_TEXTAREA: case T_TABLE: case T_ARC: case T_CUSTOM: case T_SCALE: case T_CANVAS: return (_w[id].flags & F_INTERACT) != 0;
    default: return false;
  }
}
void WraithUI::setFocus(uint8_t id, bool announce) {
  if (id == _focus) return;
  uint8_t old = _focus; _focus = id; _dirty = true;
  if (_sel.active && _sel.id != id) clearSelection();
  if (announce && old != NONE && alive(old)) fire(old, EV_DEFOCUS, 0);
  if (id != NONE) { ensureVisible(id); if (announce) { fire(id, EV_FOCUS, 0); feedback(FB_FOCUS); } }
  if (_theme == THEME_HAUNTED && announce) _glitchUntil = _now + 140;
}
void WraithUI::focus(uint8_t id) { if (focusable(id)) setFocus(id); }
void WraithUI::ensureFocus() {
  if (_focus != NONE && focusable(_focus)) return;
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) if (focusable(i)) { setFocus(i, false); return; }
  _focus = NONE;
}
void WraithUI::moveFocus(int dir) {
  uint8_t cur = _focus == NONE ? (dir > 0 ? WRAITH_MAX_WIDGETS - 1 : 0) : _focus;
  for (uint8_t k = 1; k <= WRAITH_MAX_WIDGETS; k++) {
    int i = ((int)cur + dir * k) % WRAITH_MAX_WIDGETS; if (i < 0) i += WRAITH_MAX_WIDGETS;
    if (focusable(i)) { setFocus(i); return; }
  }
}

// ================= events: callbacks and the queue =================
void WraithUI::runWidgetEvent(uint8_t id, uint8_t ev, int16_t v) {
  if (!alive(id)) return;
  if (_w[id].cb) _w[id].cb(id, ev, v, _w[id].user);
  if (_handler && (ev == EV_CLICK || ev == EV_VALUE)) _handler(id, v);
}
void WraithUI::fire(uint8_t id, uint8_t ev, int16_t v) {
  if (!alive(id)) return;
  if (_deferred) { Event e; e.kind = Q_WIDGET; e.id = id; e.ev = ev; e.gen = _w[id].gen; e.value = v; e.fn = nullptr; e.user = nullptr; enqueue(e); return; }
  runWidgetEvent(id, ev, v);
}
bool WraithUI::enqueue(const Event& e) {
  const uint8_t N = WRAITH_EVENT_QUEUE;
  for (uint8_t r = _qh; r != _qt; r = (uint8_t)((r + 1) % N)) {                  // collapse: the newest value of a widget wins, a timer is queued once
    Event& o = _q[r];
    if (e.kind == Q_WIDGET && e.ev == EV_VALUE && o.kind == Q_WIDGET && o.ev == EV_VALUE && o.id == e.id && o.gen == e.gen) { o.value = e.value; return true; }
    if (e.kind == Q_TIMER && o.kind == Q_TIMER && o.id == e.id) return true;
  }
  uint8_t next = (uint8_t)((_qt + 1) % N);
  if (next == _qh) { _qh = (uint8_t)((_qh + 1) % N); _qDropped++; }              // full: drop the oldest
  _q[_qt] = e; _qt = next;
  return true;
}
void WraithUI::dropEventsFor(uint8_t id) {
  const uint8_t N = WRAITH_EVENT_QUEUE; uint8_t gen = _w[id].gen, wp = _qh;
  for (uint8_t r = _qh; r != _qt; r = (uint8_t)((r + 1) % N)) {
    if (_q[r].kind == Q_WIDGET && _q[r].id == id && _q[r].gen == gen) continue;
    _q[wp] = _q[r]; wp = (uint8_t)((wp + 1) % N);
  }
  _qt = wp;
}
bool WraithUI::pollEvent(Event& e) {
  if (_qh == _qt) return false;
  e = _q[_qh]; _qh = (uint8_t)((_qh + 1) % WRAITH_EVENT_QUEUE);
  if (e.kind == Q_TIMER && e.id < WRAITH_MAX_TIMERS) _tm[e.id].queued = false;         // taken: the timer may queue its next tick
  return true;
}
void WraithUI::runEvent(const Event& e) {
  switch (e.kind) {
    case Q_WIDGET: if (alive(e.id) && _w[e.id].gen == e.gen) runWidgetEvent(e.id, e.ev, e.value); break;
    case Q_MSGBOX: if (e.fn) ((MsgCb)e.fn)((int8_t)e.value, e.user); break;
    case Q_PERMISSION: if (e.fn) ((PermCb)e.fn)((int8_t)e.value, e.user); break;
    case Q_MENU: if (e.fn) ((MenuCb)e.fn)((int8_t)e.value, e.user); break;
    case Q_TIMER: if (e.id < WRAITH_MAX_TIMERS) _tm[e.id].queued = false; if (e.fn) ((TimerCb)e.fn)(e.user); break;
  }
}
uint8_t WraithUI::dispatchEvents(uint8_t maxN) {
  uint8_t n = 0; Event e;
  while (n < maxN && pollEvent(e)) { runEvent(e); n++; }
  return n;
}
void WraithUI::popupResult(uint8_t kind, void (*fn)(), void* user, int16_t value) {
  Event e; e.kind = kind; e.id = 0; e.ev = 0; e.gen = 0; e.value = value; e.fn = fn; e.user = user;
  if (_deferred) enqueue(e); else runEvent(e);
}
void WraithUI::feedback(uint8_t kind) {
  if (!_fbCb || kind >= FB_COUNT || !(_fbMask & (1u << kind))) return;
  if ((kind == FB_VALUE || kind == FB_SCROLL || kind == FB_KEY) && _fbLast[kind] && (uint32_t)(_now - _fbLast[kind]) < 25) return;   // fast repeats would buzz
  _fbLast[kind] = _now ? _now : 1;
  _fbCb(kind, _fbUser);
}

// ================= layout and scrolling =================
int16_t WraithUI::hdrH(const W& w) { useFont(w); return _lcd.fontHeight() + 4; }
void WraithUI::innerRect(const W& w, int16_t* ix, int16_t* iy, int16_t* iw, int16_t* ih) const {
  if (w.type == T_TABVIEW) {
    int16_t hh = const_cast<WraithUI*>(this)->hdrH(w);
    *ix = 1; *iy = hh; *iw = w.w - 2; *ih = w.h - hh - 1;
  } else {
    int16_t bp = borderPad(w);
    *ix = *iy = bp; *iw = w.w - 2 * bp; *ih = w.h - 2 * bp;
  }
}
void WraithUI::clampScroll(W& w) {
  if (!(w.flags & F_SCROLL)) { w.sx = w.sy = 0; return; }
  int16_t ix, iy, iw, ih; innerRect(w, &ix, &iy, &iw, &ih);
  int16_t mx = imax(0, w.cw - iw), my = imax(0, w.ch - ih);
  if (w.sx > mx) w.sx = mx;
  if (w.sx < 0) w.sx = 0;
  if (w.sy > my) w.sy = my;
  if (w.sy < 0) w.sy = 0;
}
int16_t WraithUI::naturalW(W& w) {
  if (w.w > 0 && !(w.autosz & 1)) return w.w;
  if (isContainer(w)) { int16_t mw, mh; measureContainer((uint8_t)(&w - _w), _lcd.width(), &mw, &mh); return mw; }
  useFont(w);
  switch (w.type) {
    case T_LABEL: return _lcd.textWidth(text(&w - _w));
    case T_BUTTON: return _lcd.textWidth(text(&w - _w)) + 10;
    case T_PILL: return _lcd.textWidth(text(&w - _w)) + 9;
    case T_CHECK: return _lcd.textWidth(text(&w - _w)) + 14;
    case T_TOGGLE: return 22;
    default: return w.w > 0 ? w.w : 20;
  }
}
int16_t WraithUI::naturalH(W& w, int16_t cw) {
  if (w.h > 0 && !(w.autosz & 2)) return w.h;
  if (isContainer(w)) { int16_t mw, mh; measureContainer((uint8_t)(&w - _w), cw > 0 ? cw : _lcd.width(), &mw, &mh); return mh; }
  useFont(w);
  int16_t fh = _lcd.fontHeight();
  switch (w.type) {
    case T_LABEL: return (w.longMode == LONG_WRAP && cw > 0) ? (int16_t)(_lcd.measureWrapped(text(&w - _w), cw) * fh) : fh;
    case T_BUTTON: case T_INPUT: case T_DROPDOWN: case T_SPINBOX: return fh + 6;
    case T_PILL: return fh + 3;
    case T_CHECK: return imax(9, fh);
    case T_TOGGLE: return 11;
    default: return w.h > 0 ? w.h : fh;
  }
}
void WraithUI::childNatural(W& k, int16_t limitW, int16_t* w, int16_t* h) {
  bool aw = (k.autosz & 1) != 0, ah = (k.autosz & 2) != 0;
  if (isContainer(k) && (aw || ah)) {
    int16_t mw, mh; measureContainer((uint8_t)(&k - _w), limitW, &mw, &mh);
    *w = aw ? mw : k.w; *h = ah ? mh : k.h;
  } else { *w = aw ? naturalW(k) : k.w; *h = ah ? naturalH(k, *w) : k.h; }
}
// natural (content) size of a container: what it needs to show its children without scrolling
void WraithUI::measureContainer(uint8_t pid, int16_t limitW, int16_t* mw, int16_t* mh) {
  W& p = _w[pid]; int16_t bp = p.type == T_TABVIEW ? 1 : borderPad(p), top = p.type == T_TABVIEW ? hdrH(p) : 0;
  int16_t gap = p.gap, best_w = 0, best_h = 0;
  int groups = p.type == T_TABVIEW ? p.n : 0;
  for (int g = -1; g < groups; g++) {
    uint8_t sel = g < 0 ? NONE : (uint8_t)g;
    int16_t sumW = 0, sumH = 0, maxW = 0, maxH = 0, cnt = 0, rowW = 0, rowH = 0, wrapW = 0, wrapH = 0;
    int16_t cellW = 0, cellH = 0, gridRows = 0, gridCol = 0, gridRowH = 0, gridSumH = 0;
    int16_t lim = limitW - 2 * bp;
    for (uint8_t c = 0; c < WRAITH_MAX_WIDGETS; c++) {
      W& k = _w[c]; if (k.type == T_FREE || k.parent != pid || k.tab != sel || !(k.flags & F_VISIBLE)) continue;
      int16_t kw, kh; childNatural(k, lim > 0 ? lim : limitW, &kw, &kh);
      if (p.layout == LAYOUT_NONE) { sumW = imax(sumW, (int16_t)(k.x + kw)); sumH = imax(sumH, (int16_t)(k.y + kh)); continue; }
      sumW += kw; sumH += kh; maxW = imax(maxW, kw); maxH = imax(maxH, kh); cnt++;
      if (p.layout == LAYOUT_ROW_WRAP) {
        if (rowW > 0 && rowW + kw > lim) { wrapW = imax(wrapW, rowW); wrapH += rowH + gap; rowW = 0; rowH = 0; }
        rowW += kw + (rowW > 0 ? gap : 0); rowH = imax(rowH, kh);
      } else if (p.layout == LAYOUT_GRID) {
        int16_t cols = p.cols ? p.cols : 1, span = k.span ? k.span : 1;
        cellW = imax(cellW, (int16_t)((kw - (span - 1) * gap) / span));
        if (gridCol + span > cols) { gridSumH += gridRowH + gap; gridRowH = 0; gridCol = 0; gridRows++; }
        gridRowH = imax(gridRowH, kh); gridCol += span; cellH = imax(cellH, kh);
      }
    }
    int16_t gw, gh;
    if (p.layout == LAYOUT_NONE) { gw = sumW; gh = sumH; }
    else if (p.layout == LAYOUT_COLUMN) { gw = maxW; gh = sumH + gap * imax(0, (int16_t)(cnt - 1)); }
    else if (p.layout == LAYOUT_ROW) { gw = sumW + gap * imax(0, (int16_t)(cnt - 1)); gh = maxH; }
    else if (p.layout == LAYOUT_ROW_WRAP) { wrapW = imax(wrapW, rowW); wrapH += rowH; gw = wrapW; gh = wrapH; }
    else { int16_t cols = p.cols ? p.cols : 1; gw = cols * cellW + (cols - 1) * gap; gh = gridSumH + gridRowH; }
    best_w = imax(best_w, gw); best_h = imax(best_h, gh);
  }
  *mw = best_w + 2 * bp; *mh = best_h + 2 * bp + top;
}
void WraithUI::contentExtents(uint8_t pid) {
  W& p = _w[pid]; int16_t cw = 0, ch = 0;
  for (uint8_t c = 0; c < WRAITH_MAX_WIDGETS; c++) {
    const W& k = _w[c]; if (k.type == T_FREE || k.parent != pid || !(k.flags & F_VISIBLE)) continue;
    if (k.type == T_GAUGE) continue;
    cw = imax(cw, k.x + k.w); ch = imax(ch, k.y + k.h);
  }
  p.cw = cw; p.ch = ch; clampScroll(p);
}
void WraithUI::layoutContainer(uint8_t pid) {
  W& p = _w[pid];
  int16_t ix, iy, iw, ih; innerRect(p, &ix, &iy, &iw, &ih);
  if (p.layout == LAYOUT_NONE) return;
  int groups = p.type == T_TABVIEW ? p.n : 0;
  uint8_t kids[WRAITH_MAX_WIDGETS]; int16_t kw[WRAITH_MAX_WIDGETS], kh[WRAITH_MAX_WIDGETS];
  for (int g = -1; g < groups; g++) {
    uint8_t sel = g < 0 ? NONE : (uint8_t)g; int n = 0;
    for (uint8_t c = 0; c < WRAITH_MAX_WIDGETS; c++) {
      W& k = _w[c]; if (k.type == T_FREE || k.parent != pid || k.tab != sel || !(k.flags & F_VISIBLE)) continue;
      kids[n++] = c;
    }
    if (!n) continue;
    if (p.layout == LAYOUT_COLUMN || p.layout == LAYOUT_ROW) {
      bool col = p.layout == LAYOUT_COLUMN; int16_t used = 0, growSum = 0;
      for (int i = 0; i < n; i++) {
        W& k = _w[kids[i]]; bool aw = k.autosz & 1, ah = k.autosz & 2;
        if (col) { kw[i] = aw ? iw : k.w; int16_t nw, nh; if (ah) { childNatural(k, kw[i], &nw, &nh); kh[i] = nh; } else kh[i] = k.h; used += kh[i]; }
        else { int16_t nw, nh; childNatural(k, iw, &nw, &nh); kw[i] = aw ? nw : k.w; kh[i] = ah ? (k.type == T_PANEL ? ih : nh) : k.h; used += kw[i]; }
        growSum += k.grow;
      }
      used += p.gap * (n - 1);
      int16_t freeSpace = (col ? ih : iw) - used;
      if (freeSpace > 0 && growSum > 0) {                                       // flex: hand the free space to the growing children
        int16_t left = freeSpace, seen = 0;
        for (int i = 0; i < n; i++) {
          uint8_t gr = _w[kids[i]].grow; if (!gr) continue;
          seen += gr; int16_t add = (i == n - 1 || seen == growSum) ? left : (int16_t)((int32_t)freeSpace * gr / growSum);
          if (add > left) add = left;
          left -= add;
          if (col) kh[i] += add; else kw[i] += add;
        }
      }
      int16_t pos = 0;
      for (int i = 0; i < n; i++) {
        W& k = _w[kids[i]];
        if (col) { k.x = p.align == CENTER ? (iw - kw[i]) / 2 : p.align == RIGHT ? iw - kw[i] : 0; k.y = pos; pos += kh[i] + p.gap; }
        else { k.x = pos; k.y = p.align == CENTER ? (ih - kh[i]) / 2 : p.align == RIGHT ? ih - kh[i] : 0; pos += kw[i] + p.gap; }
        k.w = kw[i]; k.h = kh[i];
      }
    } else if (p.layout == LAYOUT_ROW_WRAP) {
      int16_t cx = 0, cy = 0, rowH = 0;
      for (int i = 0; i < n; i++) {
        W& k = _w[kids[i]]; bool aw = k.autosz & 1, ah = k.autosz & 2; int16_t nw, nh; childNatural(k, iw, &nw, &nh);
        int16_t cw = aw ? nw : k.w, chh = ah ? (k.type == T_PANEL ? ih : nh) : k.h;
        if (cx > 0 && cx + cw > iw) { cx = 0; cy += rowH + p.gap; rowH = 0; }
        k.x = cx; k.y = cy; k.w = cw; k.h = chh; cx += cw + p.gap; rowH = imax(rowH, chh);
      }
    } else {                                                                     // LAYOUT_GRID
      int16_t cols = p.cols ? p.cols : 1, cellW = (iw - (cols - 1) * p.gap) / cols, col = 0, rowY = 0, rowH = 0; int rowStart = 0;
      for (int i = 0; i < n; i++) {
        W& k = _w[kids[i]]; int16_t span = k.span ? imin(k.span, cols) : 1;
        if (col + span > cols) { for (int j = rowStart; j < i; j++) _w[kids[j]].h = (_w[kids[j]].autosz & 2) ? rowH : _w[kids[j]].h; rowY += rowH + p.gap; rowH = 0; col = 0; rowStart = i; }
        int16_t spanW = span * cellW + (span - 1) * p.gap;
        k.w = (k.autosz & 1) ? spanW : k.w;
        int16_t nw, nh; childNatural(k, k.w, &nw, &nh);
        k.h = (k.autosz & 2) ? nh : k.h;
        k.x = col * (cellW + p.gap); k.y = rowY; rowH = imax(rowH, k.h); col += span;
      }
    }
  }
}
void WraithUI::layoutTree(uint8_t id) {
  W& w = _w[id];
  if (!isContainer(w)) return;
  layoutContainer(id);
  for (uint8_t c = 0; c < WRAITH_MAX_WIDGETS; c++) if (_w[c].type != T_FREE && _w[c].parent == id) layoutTree(c);
  contentExtents(id);
}
void WraithUI::layoutAll() {
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) {           // resolve automatic sizes of widgets that no layout will place
    W& k = _w[i]; if (k.type == T_FREE || !k.autosz) continue;
    if (k.autosz & 1) k.w = naturalW(k);
    if (k.autosz & 2) k.h = naturalH(k, k.w);
  }
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) if (_w[i].type != T_FREE && _w[i].parent == NONE) layoutTree(i);
  _lcd.clearUFonts();
  _layoutDirty = false;
}
void WraithUI::ensureVisible(uint8_t id) {
  if (_layoutDirty) layoutAll();
  uint8_t c = id;
  for (uint8_t depth = 0; depth < 6 && alive(c); depth++) {
    const W& k = _w[c]; uint8_t p = k.parent; if (p == NONE) break;
    W& P = _w[p];
    if (P.flags & F_SCROLL) {
      int16_t ix, iy, iw, ih; innerRect(P, &ix, &iy, &iw, &ih);
      int16_t ty = P.sy, tx = P.sx;
      if (k.y < P.sy) ty = k.y; else if (k.y + k.h > P.sy + ih) ty = k.y + k.h - ih;
      if (k.x < P.sx) tx = k.x; else if (k.x + k.w > P.sx + iw) tx = k.x + k.w - iw;
      if (ty != P.sy) animate(p, P_SCROLL_Y, ty, 140);
      if (tx != P.sx) animate(p, P_SCROLL_X, tx, 140);
    }
    c = p;
  }
}

// ================= animation, timers =================
int16_t WraithUI::getProp(const W& w, uint8_t p) const {
  switch (p) { case P_X: return w.x; case P_Y: return w.y; case P_W: return w.w; case P_H: return w.h;
               case P_VALUE: return w.val; case P_SCROLL_X: return w.sx; default: return w.sy; }
}
void WraithUI::setProp(uint8_t id, uint8_t p, int16_t v) {
  W& w = _w[id];
  switch (p) {
    case P_X: w.x = v; break; case P_Y: w.y = v; break;
    case P_W: w.w = v; w.autosz &= ~1; _layoutDirty = true; break;
    case P_H: w.h = v; w.autosz &= ~2; _layoutDirty = true; break;
    case P_VALUE: if (v < w.mn) v = w.mn;
                  if (v > w.mx) v = w.mx;
                  w.val = v; w.disp = (int32_t)v * 16; break;
    case P_SCROLL_X: w.sx = v; clampScroll(w); _lastScroll = _now; break;
    default: w.sy = v; clampScroll(w); _lastScroll = _now; break;
  }
  _dirty = true;
}
bool WraithUI::animate(uint8_t id, Prop p, int16_t to, uint16_t ms, CasioEase::Ease e) {
  if (!alive(id)) return false;
  if (ms == 0) { setProp(id, p, to); return true; }
  int slot = -1;
  for (int a = 0; a < WRAITH_MAX_ANIMS; a++) { if (_an[a].id == id && _an[a].prop == p) { slot = a; break; } if (slot < 0 && _an[a].id == NONE) slot = a; }
  if (slot < 0) return false;
  Anim& n = _an[slot]; n.id = id; n.prop = p; n.ease = e; n.from = getProp(_w[id], p); n.to = to; n.t0 = _now; n.dur = ms;
  return true;
}
void WraithUI::stepAnims(uint32_t now) {
  for (int a = 0; a < WRAITH_MAX_ANIMS; a++) {
    Anim& n = _an[a]; if (n.id == NONE) continue;
    if (!alive(n.id)) { n.id = NONE; continue; }
    float t = (float)(now - n.t0) / (float)(n.dur ? n.dur : 1);
    if (t >= 1.0f) { uint8_t id = n.id; setProp(id, n.prop, n.to); n.id = NONE; fire(id, EV_ANIM_DONE, n.to); }
    else setProp(n.id, n.prop, (int16_t)(n.from + (n.to - n.from) * CasioEase::apply((CasioEase::Ease)n.ease, t)));
  }
}
uint8_t WraithUI::timer(uint16_t period, TimerCb cb, void* user, bool repeat) {
  for (uint8_t i = 0; i < WRAITH_MAX_TIMERS; i++) if (!_tm[i].cb) { _tm[i].cb = cb; _tm[i].user = user; _tm[i].period = period; _tm[i].repeat = repeat; _tm[i].last = _now; _tm[i].queued = false; return i; }
  return NONE;
}
void WraithUI::stepTimers(uint32_t now) {
  for (uint8_t i = 0; i < WRAITH_MAX_TIMERS; i++) {
    Tmr& t = _tm[i];
    if (t.cb && (uint32_t)(now - t.last) >= t.period) {
      TimerCb cb = t.cb; void* u = t.user; t.last = now;
      if (!t.repeat) t.cb = nullptr;
      if (_deferred) {
        if (t.queued && t.cb) continue;                                         // a repeating timer waits until its last tick was taken
        Event e; e.kind = Q_TIMER; e.id = i; e.ev = 0; e.gen = 0; e.value = 0; e.fn = (void (*)())cb; e.user = u;
        if (t.cb) t.queued = true;
        enqueue(e);
      } else cb(u);
    }
  }
}

// ================= screens =================
void WraithUI::switchScreen(uint8_t s) {
  _prev = _screen; _screen = s; _focus = NONE; _flashId = NONE; _pressed = NONE; _ddOpen = NONE; _ptr.id = NONE; _ptr.scroller = NONE;
  if (_sel.active) clearSelection();
  _dirty = _layoutDirty = true;
  ensureFocus();
  if (_loadHandler) _loadHandler(s);
}
void WraithUI::show(uint8_t s, Trans t, uint16_t ms) {
  if (s == _screen && t == TR_NONE) return;
  if (t == TR_CRT) { _lcd.fxCrtOff(ms); switchScreen(s); return; }     // blocking: the old picture collapses, then the new screen appears
  if (t >= TR_SLIDE_LEFT) {                                           // both screens are drawn live, offset, in update(): no snapshots needed
    _trOld = _screen; switchScreen(s);
    _tr = t; _trStart = _last; _trDur = ms; _trSwitched = true;
    return;
  }
  if (t == TR_MELT) { _tr = t; _trNew = s; _trStart = _last; _trDur = ms; _trSwitched = false; return; }
  if (t != TR_NONE) { _tr = t; _trStart = _last; _trDur = ms; }
  switchScreen(s);
}
void WraithUI::push(uint8_t s, Trans t, uint16_t ms) { if (_sp < 6) _stack[_sp++] = _screen; show(s, t, ms); }
bool WraithUI::pop(Trans t, uint16_t ms) { if (!_sp) return false; show(_stack[--_sp], t, ms); return true; }

// ================= popups: msgbox and toast =================
void WraithUI::msgbox(const char* title, const char* text, const char* b1, const char* b2, const char* b3, MsgCb cb, void* user) {
  Msg& m = _mb; m = Msg();
  copyUtf8(m.title, sizeof(m.title), title ? tr(title) : ""); copyUtf8(m.text, sizeof(m.text), text ? tr(text) : "");
  const char* bs[3] = {b1, b2, b3};
  for (int i = 0; i < 3; i++) if (bs[i]) { copyUtf8(m.b[m.nb], sizeof(m.b[0]), tr(bs[i])); m.nb++; }
  if (!m.nb) { copyUtf8(m.b[0], sizeof(m.b[0]), "OK"); m.nb = 1; }
  m.cb = cb; m.user = user; m.active = true; closeDropdown(); _dirty = true;
  feedback(FB_POPUP);
}
void WraithUI::closeMsg(int8_t result) {
  MsgCb cb = _mb.cb; void* u = _mb.user; _mb.active = false; _dirty = true;
  feedback(FB_POPUP);
  popupResult(Q_MSGBOX, (void (*)())cb, u, result);
}
void WraithUI::mbKey(Key k) {
  _dirty = true;
  if (k == KEY_LEFT || k == KEY_UP) { if (_mb.sel > 0) _mb.sel--; }
  else if (k == KEY_RIGHT || k == KEY_DOWN) { if (_mb.sel < (int8_t)_mb.nb - 1) _mb.sel++; }
  else if (k == KEY_OK) closeMsg(_mb.sel);
  else if (k == KEY_BACK) closeMsg(-1);
}
void WraithUI::toast(const char* text, uint16_t ms) {
  if (!text) text = "";
  if (!_toast.active) {
    copyUtf8(_toast.text, sizeof(_toast.text), tr(text)); _toast.t0 = _now; _toast.until = _now + ms; _toast.dur = ms; _toast.pending = (_last == 0); _toast.active = true; _dirty = true;
    feedback(FB_TOAST);
    return;
  }
  if (_tqn == WRAITH_TOAST_QUEUE) { memmove(&_tq[0], &_tq[1], sizeof(_tq[0]) * (WRAITH_TOAST_QUEUE - 1)); _tqn--; }   // full: the oldest waiting one goes
  copyUtf8(_tq[_tqn].text, sizeof(_tq[_tqn].text), tr(text)); _tq[_tqn].ms = ms; _tqn++;
}
void WraithUI::clearToasts() { _tqn = 0; _toast.active = false; _dirty = true; }
void WraithUI::nextToast(uint32_t now) {
  _toast.active = false; _dirty = true;
  if (!_tqn) return;
  copyUtf8(_toast.text, sizeof(_toast.text), _tq[0].text); _toast.t0 = now; _toast.until = now + _tq[0].ms; _toast.dur = _tq[0].ms; _toast.active = true;
  memmove(&_tq[0], &_tq[1], sizeof(_tq[0]) * (WRAITH_TOAST_QUEUE - 1)); _tqn--;
  feedback(FB_TOAST);
}
void WraithUI::openDropdown(uint8_t id) { _ddOpen = id; _ddSel = _w[id].val; fire(id, EV_OPEN, 0); _dirty = true; feedback(FB_POPUP); }
void WraithUI::closeDropdown() { if (_ddOpen != NONE) { uint8_t id = _ddOpen; _ddOpen = NONE; fire(id, EV_CLOSE, 0); _dirty = true; } }
void WraithUI::ddKey(Key k) {
  W& d = _w[_ddOpen]; _dirty = true;
  if (k == KEY_UP) { if (_ddSel > 0) { _ddSel--; feedback(FB_SCROLL); } else feedback(FB_LIMIT); }
  else if (k == KEY_DOWN) { if (_ddSel < (int16_t)d.n - 1) { _ddSel++; feedback(FB_SCROLL); } else feedback(FB_LIMIT); }
  else if (k == KEY_OK) { uint8_t id = _ddOpen; _w[id].val = _ddSel; closeDropdown(); emitValue(id, _w[id].val); feedback(FB_CLICK); }
  else if (k == KEY_BACK) closeDropdown();
}

// ================= input =================
bool WraithUI::repeatable(uint8_t t) {
  return t == T_SLIDER || t == T_ARC || t == T_SPINBOX || t == T_ROLLER || t == T_LIST || t == T_TEXTAREA || t == T_TABLE || t == T_SCALE || t == T_MENU || t == T_ICONGRID;
}
void WraithUI::listKeepVisible(W& w) {
  useFont(w);
  int16_t rowH = _lcd.fontHeight() + 1, rows = (w.h - 2) / rowH; if (rows < 1) rows = 1;
  int16_t top = listTop(w);
  if (w.val < top) top = w.val;
  if (w.val >= top + rows) top = w.val - rows + 1;
  if (isVirt(w)) { int16_t maxTop = (int16_t)w.n16 - rows; if (maxTop < 0) maxTop = 0; if (top > maxTop) top = maxTop; if (top < 0) top = 0; }
  setListTop(w, top);
  _lcd.clearUFonts();
}
int16_t WraithUI::textLines(W& w) { useFont(w); int16_t n = _lcd.measureWrapped(text(&w - _w), w.w - 5); return n; }

void WraithUI::handleKey(Key k) {
  _dirty = true;
  W* f = (_focus != NONE && alive(_focus)) ? &_w[_focus] : nullptr;
  int d = (k == KEY_UP || k == KEY_LEFT) ? -1 : 1;
  if (!f) { if (k != KEY_OK && k != KEY_BACK) moveFocus(d); return; }
  uint8_t id = _focus;
  bool vert = (k == KEY_UP || k == KEY_DOWN);
  switch (f->type) {
    case T_LIST: case T_TABLE:
      if (vert) {
        int16_t maxv = (int16_t)listCount(*f) - 1 - ((f->type == T_TABLE && (f->flags & F_HEADER)) ? 1 : 0);
        if (f->val + d >= 0 && f->val + d <= maxv) { f->val += d; if (f->type == T_LIST) listKeepVisible(*f); feedback(FB_SCROLL); _lastScroll = _now; } else moveFocus(d);
      } else moveFocus(d);
      return;
    case T_ROLLER:
      if (vert) { int16_t v = f->val + d; if (v >= 0 && v < f->n) { f->val = v; emitValue(id, v); feedback(FB_SCROLL); } else moveFocus(d); } else moveFocus(d);
      return;
    case T_TEXTAREA:
      if (f->f2 & F2_EDIT) {
        bool moved = selMove(id, d, vert);
        if (!moved && vert) moveFocus(d);
        return;
      }
      if (vert) {
        int16_t lines = textLines(*f); useFont(*f); int16_t vis = (f->h - 2) / _lcd.fontHeight(); _lcd.clearUFonts();
        int16_t maxTop = imax(0, lines - vis);
        if (d < 0 && f->top > 0) { f->top--; f->flags &= ~F_FOLLOW; _lastScroll = _now; }
        else if (d > 0 && f->top < maxTop) { f->top++; _lastScroll = _now; if (f->top >= maxTop) f->flags |= F_FOLLOW; }
        else moveFocus(d);
      } else moveFocus(d);
      return;
    case T_SLIDER: case T_ARC: case T_SPINBOX:
      if (!vert) {
        int32_t v = f->val + d * f->step; if (v < f->mn) v = f->mn; if (v > f->mx) v = f->mx;
        if (v != f->val) { f->val = (int16_t)v; emitValue(id, (int16_t)v); feedback(FB_VALUE); } else feedback(FB_LIMIT);
      } else moveFocus(d);
      return;
    case T_SCALE:
      if (f->flags & F_INTERACT) {
        bool along = (f->flags & F_VERT) ? vert : !vert;
        if (along) {
          int32_t v = f->val + d * f->step; if (v < f->mn) v = f->mn; if (v > f->mx) v = f->mx;
          if (v != f->val) { f->val = (int16_t)v; emitValue(id, (int16_t)v); feedback(FB_VALUE); } else feedback(FB_LIMIT);
          return;
        }
      }
      moveFocus(d);
      return;
    case T_TOGGLE: case T_CHECK:
      if (!vert) { f->val = !f->val; emitValue(id, f->val); feedback(FB_TOGGLE); } else moveFocus(d);
      return;
    case T_TABVIEW:
      if (!vert) { int16_t v = f->val + d; if (v >= 0 && v < f->n) { f->val = v; _layoutDirty = true; ensureFocus(); emitValue(id, v); feedback(FB_SCROLL); } } else moveFocus(d);
      return;
    case T_KEYBOARD: kbNav(*f, k); return;
    case T_MENU: menuKey(id, k); return;
    case T_ICONGRID: gridKey(id, k); return;
    case T_CALENDAR: calKey(id, k); return;
    case T_INPUT:
      if (!vert) selMove(id, d, false); else moveFocus(d);
      return;
    default: moveFocus(d); return;
  }
}

void WraithUI::activate(uint8_t id) {
  W& w = _w[id];
  if (_sel.active && _sel.extending && _sel.id == id) { _sel.extending = false; _dirty = true; feedback(FB_CLICK); return; }   // OK ends "Select"
  switch (w.type) {
    case T_BUTTON: _flashId = id; _flashUntil = _now + 120; emitClick(id, 1); feedback(FB_CLICK); break;
    case T_TOGGLE: case T_CHECK: w.val = !w.val; emitValue(id, w.val); feedback(FB_TOGGLE); break;
    case T_LIST: case T_ROLLER: case T_TABLE: case T_ICONGRID: emitClick(id, w.val); feedback(FB_CLICK); break;
    case T_DROPDOWN: openDropdown(id); break;
    case T_KEYBOARD: kbPress(id); break;
    case T_MENU: menuEnter(id); break;
    case T_CALENDAR: case T_SCALE: emitClick(id, w.val); feedback(FB_CLICK); break;
    case T_INPUT: case T_SPINBOX: case T_CUSTOM: case T_ARC: case T_CANVAS: emitClick(id, w.val); feedback(FB_CLICK); break;
    case T_TEXTAREA: if (w.f2 & F2_EDIT) emitClick(id, w.val); break;
    default: break;
  }
  if (_theme == THEME_HAUNTED) _glitchUntil = _now + 140;
}

void WraithUI::doBack() {
  if (_mb.active) { closeMsg(-1); return; }
  if (_perm.active) { closePerm(PR_CANCEL); return; }
  if (_ctx.active) { closeCtx(-1); return; }
  if (_ddOpen != NONE) { closeDropdown(); return; }
  if (_sel.active) { if (_sel.extending) _sel.extending = false; else clearSelection(); _dirty = true; return; }
  if (_focus != NONE && alive(_focus) && _w[_focus].type == T_MENU && menuBack(_focus)) { feedback(FB_CLICK); return; }
  if (_backHandler) { _backHandler(); return; }
  if (!pop()) show(_prev);
}

void WraithUI::keyDown(Key k) {
  _dirty = true;
  if (_mb.active) { mbKey(k); return; }
  if (_perm.active) { permKey(k); return; }
  if (_ctx.active) { ctxKey(k); return; }
  if (_ddOpen != NONE) { ddKey(k); return; }
  if (k == KEY_BACK) { doBack(); return; }
  if (_focus != NONE && capturesKeys(_focus)) {                                   // a game / keypad owns the keys while it has the focus
    fire(_focus, EV_KEY, (int16_t)k); return;
  }
  if (k == KEY_OK) { _pressed = _focus; _okSince = _now; _longFired = false; return; }
  _held = k; _heldSince = _now; _lastRep = _now;
  handleKey(k);
}
void WraithUI::keyUp(Key k) {
  if (_focus != NONE && capturesKeys(_focus) && k != KEY_BACK && !_mb.active && !_perm.active && !_ctx.active && _ddOpen == NONE) {
    fire(_focus, EV_KEY_UP, (int16_t)k); return;
  }
  if (k == KEY_OK) {
    if (_pressed != NONE && !_longFired && _pressed == _focus && alive(_focus)) activate(_focus);
    _pressed = NONE; _dirty = true;
  } else if ((int8_t)k == _held) _held = -1;
}
static const char* const KB_ROWS[3][5] = {
  {"1234567890", "qwertyuiop", "asdfghjkl\x04", "\x01zxcvbnm,.", "\x02\x06\x03\x03\x03\x03\x07\x05\x05\x05"},
  {"1234567890", "QWERTYUIOP", "ASDFGHJKL\x04", "\x01ZXCVBNM,.", "\x02\x06\x03\x03\x03\x03\x07\x05\x05\x05"},
  {"!@#$%^&*()", "-_=+[]{};:", "'\"/\\|<>?~\x04", "\x01`,.;:!?-+", "\x02\x06\x03\x03\x03\x03\x07\x05\x05\x05"}};
// special key codes: 1 shift, 2 symbols, 3 space, 4 delete, 5 OK, 6 cursor left, 7 cursor right (equal neighbours form one wide key)
char WraithUI::kbCode(uint8_t mode, int row, int col) { return KB_ROWS[mode > 2 ? 0 : mode][row][col]; }
void WraithUI::kbRun(uint8_t mode, int row, int col, int* s, int* e) {
  char c = kbCode(mode, row, col); int a = col, b = col;
  if ((uint8_t)c < 8) { while (a > 0 && kbCode(mode, row, a - 1) == c) a--; while (b < 9 && kbCode(mode, row, b + 1) == c) b++; }
  *s = a; *e = b;
}
void WraithUI::kbNav(W& w, Key k) {
  int row = w.val / 10, col = w.val % 10, s, e; kbRun(w.n, row, col, &s, &e);
  if (k == KEY_LEFT) { if (s > 0) col = s - 1; else { moveFocus(-1); return; } }
  else if (k == KEY_RIGHT) { if (e < 9) col = e + 1; else { moveFocus(1); return; } }
  else if (k == KEY_UP) { if (row > 0) row--; else { moveFocus(-1); return; } }
  else { if (row < 4) row++; else { moveFocus(1); return; } }
  kbRun(w.n, row, col, &s, &e);
  w.val = row * 10 + s;
}
void WraithUI::kbPress(uint8_t id) {
  W& w = _w[id]; int row = w.val / 10, col = w.val % 10; char c = kbCode(w.n, row, col); uint8_t t = w.top;
  _dirty = true;
  switch ((uint8_t)c) {
    case 1: w.n = (w.n == 0) ? 1 : 0; feedback(FB_KEY); break;
    case 2: w.n = (w.n == 2) ? 0 : 2; feedback(FB_KEY); break;
    case 3: insertText(t, " "); fire(id, EV_CHAR, ' '); break;
    case 4: backspaceIn(t); feedback(FB_KEY); break;
    case 5: emitClick(id, 1); feedback(FB_CLICK); break;
    case 6: moveCursor(t, -1, false); feedback(FB_KEY); break;
    case 7: moveCursor(t, 1, false); feedback(FB_KEY); break;
    default: { char s[2] = {c, 0}; insertText(t, s); fire(id, EV_CHAR, (int16_t)(uint8_t)c); if (w.n == 1) w.n = 0; break; }   // shift is one-shot
  }
}

// ================= frame loop =================
WraithUI::Rect WraithUI::workRect() const {
  Rect r = {0, 0, (int16_t)(_lcd.width() - 1), (int16_t)(_lcd.height() - 1)};
  if (_sb.on) { if (_sb.top) r.y0 = STATUS_H; else r.y1 -= STATUS_H; }
  return r;
}
void WraithUI::drawScreen(uint8_t scr, int16_t ox, int16_t oy, Rect clip) {
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++)
    if (_w[i].type != T_FREE && _w[i].parent == NONE && _w[i].screen == scr) drawTree(i, ox, oy, clip);
}
void WraithUI::draw() {
  uint32_t t0 = micros();
  if (_layoutDirty) layoutAll();
  ensureFocus();
  _needAnim = false;
  _lcd.clearClipRect();
  _lcd.clear(_c.bg);
  Rect work = workRect();
  drawScreen(_screen, work.x0, work.y0, work);
  Rect full = {0, 0, (int16_t)(_lcd.width() - 1), (int16_t)(_lcd.height() - 1)};
  _curClip = full; setClip(full);
  drawPopups();
  drawStatusbar();
  _lcd.clearClipRect(); _lcd.clearUFonts(); _lcd.setTextColor(3); _lcd.setTextSize(1);
  if (_theme == THEME_HAUNTED && _now < _glitchUntil) { _lcd.fxGlitch(90); _lcd.fxNoise(14, 2); _needAnim = true; }
  _frames++; _lastDrawUs = micros() - t0;
}

bool WraithUI::update(uint32_t now) {
  uint32_t dt = _last ? now - _last : 0;
  if (dt > 100) dt = 100;
  _last = now; _now = now;
  if (_toast.active && _toast.pending) { _toast.pending = false; _toast.t0 = now; _toast.until = now + _toast.dur; }
  stepTimers(now); stepAnims(now);
  bool anim = false;
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) {            // tween bars, sliders, gauges, arcs, meters
    W& w = _w[i];
    if (w.type != T_BAR && w.type != T_GAUGE && w.type != T_SLIDER && w.type != T_ARC && w.type != T_METER) continue;
    int32_t tgt = (int32_t)w.val * 16, diff = tgt - w.disp;
    if (!diff) continue;
    int32_t step = diff * (int32_t)(dt ? dt : 1) / 110;
    if (!step) step = diff > 0 ? 1 : -1;                         // never stall on rounding
    w.disp += step;
    if (abs(tgt - w.disp) < 8 || w.type == T_SLIDER) w.disp = tgt;
    anim = true;
  }
  if (_flashId != NONE) { if ((int32_t)(now - _flashUntil) >= 0) _flashId = NONE; anim = true; }
  if (_pressed != NONE && !_longFired && _pressed == _focus && now - _okSince >= 600) {   // long press
    _longFired = true; feedback(FB_LONG); fire(_pressed, EV_LONG, 0); openContext(_pressed); _dirty = true;
  }
  if (_ptr.down && !_ptr.dragged && !_ptr.longFired && _ptr.id != NONE && alive(_ptr.id) && now - _ptr.t0 >= 600) {   // touch and hold
    _ptr.longFired = true; feedback(FB_LONG); fire(_ptr.id, EV_LONG, 0); openContext(_ptr.id); _dirty = true;
  }
  if (_held >= 0 && _focus != NONE && alive(_focus) && repeatable(_w[_focus].type) && now - _heldSince >= 400 && now - _lastRep >= 90 && !_mb.active && !_perm.active && !_ctx.active && _ddOpen == NONE) {
    _lastRep = now; handleKey((Key)_held);
    if (_w[_focus].type == T_LIST && (_w[_focus].f2 & F2_VIRT) && now - _heldSince >= 1200)      // long lists: faster after a second
      for (uint8_t k = 0; k < (now - _heldSince >= 2400 ? 14 : 4); k++) handleKey((Key)_held);
  }
  if (_toast.active) { if ((int32_t)(now - _toast.until) >= 0) nextToast(now); else anim = true; }
  if (_theme == THEME_HAUNTED && now < _glitchUntil) anim = true;
  if (_sbMode == SB_AUTO_HIDE && _lastScroll && now - _lastScroll < 1300) anim = true;

  if (_tr != TR_NONE) {
    if (!_trStart) _trStart = now;
    float p = (float)(now - _trStart) / (float)(_trDur ? _trDur : 1);
    if (p >= 1.0f) {
      if (_tr == TR_MELT && !_trSwitched) switchScreen(_trNew);
      _tr = TR_NONE;
      draw(); _lcd.display(); _dirty = false; _lastDraw = now; return true;
    }
    float q = 1.0f - p;
    if (_tr == TR_GLITCH)      { draw(); _lcd.fxGlitch((uint8_t)(255 * q)); _lcd.fxNoise((uint8_t)(90 * q), 2); }
    else if (_tr == TR_STATIC) { draw(); _lcd.fxNoise((uint8_t)(255 * q), 3); }
    else if (_tr >= TR_SLIDE_LEFT) {                              // the old and the new screen are both drawn live, shifted, into the work area
      float e = CasioEase::apply(CasioEase::OUT_CUBIC, p);
      Rect wa = workRect(); int16_t W = wa.x1 - wa.x0 + 1, H = wa.y1 - wa.y0 + 1;
      int16_t dx = (_tr == TR_SLIDE_LEFT) ? -(int16_t)(e * W) : (_tr == TR_SLIDE_RIGHT) ? (int16_t)(e * W) : 0;
      int16_t dy = (_tr == TR_SLIDE_UP) ? -(int16_t)(e * H) : (_tr == TR_SLIDE_DOWN) ? (int16_t)(e * H) : 0;
      int16_t nx = dx + ((_tr == TR_SLIDE_LEFT) ? W : (_tr == TR_SLIDE_RIGHT) ? -W : 0);
      int16_t ny = dy + ((_tr == TR_SLIDE_UP) ? H : (_tr == TR_SLIDE_DOWN) ? -H : 0);
      if (_layoutDirty) layoutAll();
      _lcd.clearClipRect(); _lcd.clear(_c.bg);
      Rect co = {imax(wa.x0, (int16_t)(wa.x0 + dx)), imax(wa.y0, (int16_t)(wa.y0 + dy)), imin(wa.x1, (int16_t)(wa.x0 + dx + W - 1)), imin(wa.y1, (int16_t)(wa.y0 + dy + H - 1))};
      Rect cn = {imax(wa.x0, (int16_t)(wa.x0 + nx)), imax(wa.y0, (int16_t)(wa.y0 + ny)), imin(wa.x1, (int16_t)(wa.x0 + nx + W - 1)), imin(wa.y1, (int16_t)(wa.y0 + ny + H - 1))};
      if (co.x0 <= co.x1 && co.y0 <= co.y1) drawScreen(_trOld, wa.x0 + dx, wa.y0 + dy, co);
      if (cn.x0 <= cn.x1 && cn.y0 <= cn.y1) drawScreen(_screen, wa.x0 + nx, wa.y0 + ny, cn);
      Rect full = {0, 0, (int16_t)(_lcd.width() - 1), (int16_t)(_lcd.height() - 1)};
      _curClip = full; setClip(full); drawPopups(); drawStatusbar(); _lcd.clearClipRect(); _lcd.clearUFonts(); _lcd.setTextColor(3); _lcd.setTextSize(1);
    }
    else if (_tr == TR_MELT) {
      if (p < 0.5f) _lcd.fxMelt(3);                             // old picture melts away
      else {
        if (!_trSwitched) { switchScreen(_trNew); _trSwitched = true; }
        draw(); _lcd.fxNoise((uint8_t)(255 * (1.0f - (p - 0.5f) * 2)), 3);
      }
    }
    _lcd.display();
    return true;
  }
  if (!_dirty && !anim) {
    if (!(_needAnim && now - _lastDraw >= 33)) return false;     // spinner / caret / marquee: ~30 fps
  }
  draw();
  _lcd.display();
  _dirty = false; _lastDraw = now;
  return true;
}

WraithUI::Stats WraithUI::stats() const {
  Stats s; memset(&s, 0, sizeof(s));
  for (uint8_t i = 0; i < WRAITH_MAX_WIDGETS; i++) if (_w[i].type != T_FREE) s.widgets++;
  s.widgetsMax = WRAITH_MAX_WIDGETS;
  for (uint8_t i = 0; i < WRAITH_MAX_ANIMS; i++) if (_an[i].id != NONE) s.anims++;
  for (uint8_t i = 0; i < WRAITH_MAX_TIMERS; i++) if (_tm[i].cb) s.timers++;
  s.queued = pendingEvents(); s.classes = _nCls;
  s.poolUsed = (uint16_t)(_poolUsed - _poolWasted + (WRAITH_TEXT_POOL - _poolTop)); s.poolMax = WRAITH_TEXT_POOL; s.poolWasted = _poolWasted;   // used = live bytes; wasted is reclaimed when space runs out
#if WRAITH_CANVAS_POOL > 0
  for (uint8_t i = 0; i < WRAITH_MAX_CANVAS; i++) if (_cb[i].len) { s.canvasBlocks++; s.canvasUsed += _cb[i].len; }
  s.canvasMax = WRAITH_CANVAS_POOL;
#endif
#if WRAITH_I18N_POOL > 0
  s.i18nUsed = _i18nUsed; s.i18nMax = WRAITH_I18N_POOL;
#endif
  s.dropped = _qDropped; s.frames = _frames; s.lastDrawUs = _lastDrawUs;
  return s;
}
