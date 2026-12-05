// WraithUI 3: calendar, menu, icon grid and canvas (state and input; drawing is in WraithWidgets.cpp).
#include "WraithUI.h"
#include <string.h>
#include <stdlib.h>

static inline int16_t imin(int16_t a, int16_t b) { return a < b ? a : b; }
static inline int16_t imax(int16_t a, int16_t b) { return a > b ? a : b; }

// ---------------- calendar ----------------
uint8_t WraithUI::daysInMonth(int16_t y, uint8_t m) {
  static const uint8_t D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 30;
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
  return D[m - 1];
}
uint8_t WraithUI::weekday(int16_t y, uint8_t m, uint8_t d) {            // Sakamoto's method, 0 = Sunday
  static const int8_t T[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 1 || m > 12) m = 1;
  int32_t yy = y; if (m < 3) yy -= 1;
  int32_t r = (yy + yy / 4 - yy / 100 + yy / 400 + T[m - 1] + d) % 7;
  return (uint8_t)(r < 0 ? r + 7 : r);
}
void WraithUI::setDate(uint8_t id, int16_t year, uint8_t month, uint8_t day) {
  if (!alive(id) || _w[id].type != T_CALENDAR) return;
  W& w = _w[id];
  if (month < 1) month = 1;
  if (month > 12) month = 12;
  uint8_t dim = daysInMonth(year, month);
  if (day < 1) day = 1;
  if (day > dim) day = dim;
  if (w.mx != year || w.mn != month) w.disp = 0;                        // marks belong to the month shown
  w.mx = year; w.mn = month; w.val = day; _dirty = true;
}
int16_t WraithUI::calYear(uint8_t id) const { return alive(id) ? _w[id].mx : 0; }
uint8_t WraithUI::calMonth(uint8_t id) const { return alive(id) ? (uint8_t)_w[id].mn : 0; }
uint8_t WraithUI::calDay(uint8_t id) const { return alive(id) ? (uint8_t)_w[id].val : 0; }
void WraithUI::markDay(uint8_t id, uint8_t day, bool on) {
  if (!alive(id) || _w[id].type != T_CALENDAR || day < 1 || day > 31) return;
  if (on) _w[id].disp |= (int32_t)1 << (day - 1); else _w[id].disp &= ~((int32_t)1 << (day - 1));
  _dirty = true;
}
void WraithUI::setToday(uint8_t id, int16_t year, uint8_t month, uint8_t day) {
  if (!alive(id) || _w[id].type != T_CALENDAR) return;
  _w[id].p2 = (const void*)(((uintptr_t)(year & 0x7FFF) << 9) | ((uintptr_t)(month & 15) << 5) | (uintptr_t)(day & 31)); _dirty = true;
}
void WraithUI::calMove(uint8_t id, int days) {
  W& w = _w[id]; int y = w.mx, m = w.mn, d = w.val + days;
  while (d < 1) { m--; if (m < 1) { m = 12; y--; } d += daysInMonth((int16_t)y, (uint8_t)m); }
  while (d > daysInMonth((int16_t)y, (uint8_t)m)) { d -= daysInMonth((int16_t)y, (uint8_t)m); m++; if (m > 12) { m = 1; y++; } }
  setDate(id, (int16_t)y, (uint8_t)m, (uint8_t)d);
  emitValue(id, w.val); feedback(FB_SCROLL);
}
void WraithUI::calKey(uint8_t id, Key k) {
  W& w = _w[id];
  if (k == KEY_LEFT) calMove(id, -1);
  else if (k == KEY_RIGHT) calMove(id, 1);
  else if (k == KEY_UP) { if (w.val > 7) calMove(id, -7); else moveFocus(-1); }
  else { if (w.val + 7 <= daysInMonth(w.mx, (uint8_t)w.mn)) calMove(id, 7); else moveFocus(1); }
}

// ---------------- menu ----------------
WraithUI::MenuState* WraithUI::menuState(uint8_t id) {
  for (uint8_t k = 0; k < WRAITH_MAX_MENUS; k++) if (_menus[k].owner == id) return &_menus[k];
  return nullptr;
}
uint8_t WraithUI::menuDepth(uint8_t id) const {
  for (uint8_t k = 0; k < WRAITH_MAX_MENUS; k++) if (_menus[k].owner == id) return _menus[k].depth;
  return 0;
}
bool WraithUI::menuBack(uint8_t id) {
  MenuState* m = menuState(id);
  if (!m || m->depth == 0) return false;
  m->depth--; _dirty = true; return true;
}
void WraithUI::menuReset(uint8_t id) {
  MenuState* m = menuState(id); if (!m) return;
  m->depth = 0; m->lv[0].sel = 0; m->lv[0].top = 0; _dirty = true;
}
void WraithUI::menuEnter(uint8_t id) {
  MenuState* m = menuState(id); if (!m) return;
  MenuLevel& L = m->lv[m->depth]; if (!L.n) return;
  const MenuItem& it = L.items[L.sel];
  if (it.sub && it.nsub && m->depth < 3) {
    m->depth++; MenuLevel& N = m->lv[m->depth]; N.items = it.sub; N.n = it.nsub; N.sel = 0; N.top = 0; N.title = it.label;
    _dirty = true; feedback(FB_CLICK);
  } else { emitClick(id, it.id); feedback(FB_CLICK); }
}
void WraithUI::menuKey(uint8_t id, Key k) {
  MenuState* m = menuState(id); if (!m) { moveFocus(k == KEY_UP || k == KEY_LEFT ? -1 : 1); return; }
  MenuLevel& L = m->lv[m->depth]; _dirty = true;
  if (k == KEY_UP) { if (L.sel > 0) { L.sel--; feedback(FB_SCROLL); _lastScroll = _now; } else moveFocus(-1); }
  else if (k == KEY_DOWN) { if (L.sel + 1 < L.n) { L.sel++; feedback(FB_SCROLL); _lastScroll = _now; } else moveFocus(1); }
  else if (k == KEY_LEFT) { if (!menuBack(id)) moveFocus(-1); else feedback(FB_CLICK); }
  else { if (L.n && L.items[L.sel].sub && L.items[L.sel].nsub) menuEnter(id); else moveFocus(1); }
}

// ---------------- icon grid ----------------
void WraithUI::gridKey(uint8_t id, Key k) {
  W& w = _w[id]; int cols = w.cols ? w.cols : 1, n = w.n, i = w.val, ni = i;
  if (k == KEY_LEFT) { if (i % cols > 0) ni = i - 1; else { moveFocus(-1); return; } }
  else if (k == KEY_RIGHT) { if (i % cols < cols - 1 && i + 1 < n) ni = i + 1; else { moveFocus(1); return; } }
  else if (k == KEY_UP) { if (i >= cols) ni = i - cols; else { moveFocus(-1); return; } }
  else {
    if (i + cols < n) ni = i + cols;
    else if (i / cols < (n - 1) / cols) ni = n - 1;                       // the last row is shorter: land on its last icon
    else { moveFocus(1); return; }
  }
  w.val = (int16_t)ni; _dirty = true; _lastScroll = _now; feedback(FB_SCROLL);
}

// ---------------- canvas ----------------
#if WRAITH_CANVAS_POOL > 0
uint8_t WraithUI::canvas(uint8_t scr, int16_t x, int16_t y, int16_t w, int16_t h, bool focusable) {
  if (w <= 0 || h <= 0) return NONE;
  uint32_t stride = (uint32_t)(w + 3) / 4, len = stride * (uint32_t)h;
  if (len > WRAITH_CANVAS_POOL) return NONE;
  int slot = -1;
  for (uint8_t i = 0; i < WRAITH_MAX_CANVAS; i++) if (_cb[i].len == 0) { slot = i; break; }
  if (slot < 0) return NONE;
  uint16_t cand[WRAITH_MAX_CANVAS + 1]; uint8_t nc = 0; cand[nc++] = 0;
  for (uint8_t i = 0; i < WRAITH_MAX_CANVAS; i++) if (_cb[i].len) cand[nc++] = (uint16_t)(_cb[i].off + _cb[i].len);
  int place = -1;
  for (uint8_t c = 0; c < nc && place < 0; c++) {                         // first fit among the gaps
    uint32_t off = cand[c]; if (off + len > WRAITH_CANVAS_POOL) continue;
    bool clash = false;
    for (uint8_t i = 0; i < WRAITH_MAX_CANVAS; i++) if (_cb[i].len && off < (uint32_t)_cb[i].off + _cb[i].len && (uint32_t)_cb[i].off < off + len) { clash = true; break; }
    if (!clash) place = (int)off;
  }
  if (place < 0) return NONE;
  uint8_t id = alloc(T_CANVAS, scr, x, y, w, h);
  if (id == NONE) return NONE;
  memset(_canvasPool + place, 0, len);
  _cb[slot].off = (uint16_t)place; _cb[slot].len = (uint16_t)len; _cb[slot].owner = id;
  _w[id].p2 = _canvasPool + place;
  if (focusable) _w[id].flags |= F_INTERACT;
  return id;
}
void WraithUI::canvasFree(uint8_t id) {
  for (uint8_t i = 0; i < WRAITH_MAX_CANVAS; i++) if (_cb[i].len && _cb[i].owner == id) { _cb[i].len = 0; _cb[i].owner = NONE; }
}
bool WraithUI::canvasOf(uint8_t id, W** w) {
  if (!alive(id) || _w[id].type != T_CANVAS || !_w[id].p2) return false;
  *w = &_w[id]; return true;
}
uint8_t* WraithUI::canvasBuffer(uint8_t id, uint16_t* stride) {
  W* w; if (!canvasOf(id, &w)) return nullptr;
  if (stride) *stride = (uint16_t)((w->w + 3) / 4);
  return (uint8_t*)w->p2;
}
static inline void cvPut(uint8_t* b, int stride, int x, int y, uint8_t c) {
  uint8_t* p = b + y * stride + (x >> 2); int sh = 6 - 2 * (x & 3);
  *p = (uint8_t)((*p & ~(3 << sh)) | ((c & 3) << sh));
}
static inline int cvGet(const uint8_t* b, int stride, int x, int y) { return (b[y * stride + (x >> 2)] >> (6 - 2 * (x & 3))) & 3; }
void WraithUI::canvasClear(uint8_t id, uint8_t color) {
  W* w; if (!canvasOf(id, &w)) return;
  uint8_t c = color & 3, v = (uint8_t)(c | (c << 2) | (c << 4) | (c << 6));
  memset((void*)w->p2, v, (size_t)((w->w + 3) / 4) * w->h); _dirty = true;
}
void WraithUI::canvasPixel(uint8_t id, int16_t x, int16_t y, uint8_t color) {
  W* w; if (!canvasOf(id, &w) || x < 0 || y < 0 || x >= w->w || y >= w->h) return;
  cvPut((uint8_t*)w->p2, (w->w + 3) / 4, x, y, color); _dirty = true;
}
int WraithUI::canvasGet(uint8_t id, int16_t x, int16_t y) {
  W* w; if (!canvasOf(id, &w) || x < 0 || y < 0 || x >= w->w || y >= w->h) return -1;
  return cvGet((const uint8_t*)w->p2, (w->w + 3) / 4, x, y);
}
void WraithUI::canvasLine(uint8_t id, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color) {
  W* w; if (!canvasOf(id, &w)) return;
  uint8_t* b = (uint8_t*)w->p2; int stride = (w->w + 3) / 4;
  int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
  if (dx > 4096 || -dy > 4096) return;                                      // absurd coordinates from a script
  for (;;) {
    if (x0 >= 0 && y0 >= 0 && x0 < w->w && y0 < w->h) cvPut(b, stride, x0, y0, color);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 = (int16_t)(x0 + sx); }
    if (e2 <= dx) { err += dx; y0 = (int16_t)(y0 + sy); }
  }
  _dirty = true;
}
void WraithUI::canvasRect(uint8_t id, int16_t x, int16_t y, int16_t rw, int16_t rh, uint8_t color, bool fill) {
  W* w; if (!canvasOf(id, &w) || rw <= 0 || rh <= 0) return;
  if (!fill) { canvasLine(id, x, y, x + rw - 1, y, color); canvasLine(id, x, y + rh - 1, x + rw - 1, y + rh - 1, color); canvasLine(id, x, y, x, y + rh - 1, color); canvasLine(id, x + rw - 1, y, x + rw - 1, y + rh - 1, color); return; }
  uint8_t* b = (uint8_t*)w->p2; int stride = (w->w + 3) / 4;
  int x0 = imax(0, x), y0 = imax(0, y), x1 = imin((int16_t)(x + rw), w->w), y1 = imin((int16_t)(y + rh), w->h);
  for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) cvPut(b, stride, xx, yy, color);
  _dirty = true;
}
void WraithUI::canvasCircle(uint8_t id, int16_t cx, int16_t cy, int16_t r, uint8_t color, bool fill) {
  W* w; if (!canvasOf(id, &w) || r < 0 || r > 1000) return;
  uint8_t* b = (uint8_t*)w->p2; int stride = (w->w + 3) / 4;
  auto put = [&](int x, int y) { if (x >= 0 && y >= 0 && x < w->w && y < w->h) cvPut(b, stride, x, y, color); };
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    if (fill) { for (int xx = cx - x; xx <= cx + x; xx++) { put(xx, cy + y); put(xx, cy - y); } for (int xx = cx - y; xx <= cx + y; xx++) { put(xx, cy + x); put(xx, cy - x); } }
    else { put(cx + x, cy + y); put(cx - x, cy + y); put(cx + x, cy - y); put(cx - x, cy - y); put(cx + y, cy + x); put(cx - y, cy + x); put(cx + y, cy - x); put(cx - y, cy - x); }
    y++; if (err < 0) err += 2 * y + 1; else { x--; err += 2 * (y - x) + 1; }
  }
  _dirty = true;
}
void WraithUI::canvasTriangle(uint8_t id, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color, bool fill) {
  W* w; if (!canvasOf(id, &w)) return;
  if (!fill) { canvasLine(id, x0, y0, x1, y1, color); canvasLine(id, x1, y1, x2, y2, color); canvasLine(id, x2, y2, x0, y0, color); return; }
  uint8_t* b = (uint8_t*)w->p2; int stride = (w->w + 3) / 4;
  int minx = imax(0, imin(x0, imin(x1, x2))), maxx = imin((int16_t)(w->w - 1), imax(x0, imax(x1, x2)));
  int miny = imax(0, imin(y0, imin(y1, y2))), maxy = imin((int16_t)(w->h - 1), imax(y0, imax(y1, y2)));
  int32_t area = (int32_t)(x1 - x0) * (y2 - y0) - (int32_t)(x2 - x0) * (y1 - y0);
  if (area == 0) { canvasLine(id, x0, y0, x1, y1, color); canvasLine(id, x1, y1, x2, y2, color); return; }
  for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
    int32_t w0 = (int32_t)(x1 - x0) * (y - y0) - (int32_t)(x - x0) * (y1 - y0);
    int32_t w1 = (int32_t)(x2 - x1) * (y - y1) - (int32_t)(x - x1) * (y2 - y1);
    int32_t w2 = (int32_t)(x0 - x2) * (y - y2) - (int32_t)(x - x2) * (y0 - y2);
    bool in = area > 0 ? (w0 >= 0 && w1 >= 0 && w2 >= 0) : (w0 <= 0 && w1 <= 0 && w2 <= 0);
    if (in) cvPut(b, stride, x, y, color);
  }
  _dirty = true;
}
void WraithUI::canvasBlit(uint8_t id, int16_t x, int16_t y, const uint8_t* bmp, int16_t bw, int16_t bh, int16_t transparent) {
  W* w; if (!canvasOf(id, &w) || !bmp || bw <= 0 || bh <= 0) return;
  uint8_t* b = (uint8_t*)w->p2; int stride = (w->w + 3) / 4, sstride = (bw + 3) / 4;
  for (int sy = 0; sy < bh; sy++) {
    int dy = y + sy; if (dy < 0 || dy >= w->h) continue;
    for (int sx = 0; sx < bw; sx++) {
      int dx = x + sx; if (dx < 0 || dx >= w->w) continue;
      int c = (bmp[sy * sstride + (sx >> 2)] >> (6 - 2 * (sx & 3))) & 3;
      if (c != transparent) cvPut(b, stride, dx, dy, (uint8_t)c);
    }
  }
  _dirty = true;
}
void WraithUI::canvasScroll(uint8_t id, int16_t dx, int16_t dy, uint8_t fill) {
  W* w; if (!canvasOf(id, &w)) return;
  uint8_t* b = (uint8_t*)w->p2; int stride = (w->w + 3) / 4, W_ = w->w, H_ = w->h;
  int ys = dy > 0 ? H_ - 1 : 0, ye = dy > 0 ? -1 : H_, yd = dy > 0 ? -1 : 1, xs = dx > 0 ? W_ - 1 : 0, xe = dx > 0 ? -1 : W_, xd = dx > 0 ? -1 : 1;
  for (int y = ys; y != ye; y += yd) for (int x = xs; x != xe; x += xd) {
    int sx = x - dx, sy = y - dy;
    cvPut(b, stride, x, y, (sx >= 0 && sy >= 0 && sx < W_ && sy < H_) ? (uint8_t)cvGet(b, stride, sx, sy) : fill);
  }
  _dirty = true;
}
#else
uint8_t WraithUI::canvas(uint8_t, int16_t, int16_t, int16_t, int16_t, bool) { return NONE; }
void WraithUI::canvasFree(uint8_t) {}
bool WraithUI::canvasOf(uint8_t, W**) { return false; }
uint8_t* WraithUI::canvasBuffer(uint8_t, uint16_t*) { return nullptr; }
void WraithUI::canvasClear(uint8_t, uint8_t) {}
void WraithUI::canvasPixel(uint8_t, int16_t, int16_t, uint8_t) {}
int WraithUI::canvasGet(uint8_t, int16_t, int16_t) { return -1; }
void WraithUI::canvasLine(uint8_t, int16_t, int16_t, int16_t, int16_t, uint8_t) {}
void WraithUI::canvasRect(uint8_t, int16_t, int16_t, int16_t, int16_t, uint8_t, bool) {}
void WraithUI::canvasCircle(uint8_t, int16_t, int16_t, int16_t, uint8_t, bool) {}
void WraithUI::canvasTriangle(uint8_t, int16_t, int16_t, int16_t, int16_t, int16_t, int16_t, uint8_t, bool) {}
void WraithUI::canvasBlit(uint8_t, int16_t, int16_t, const uint8_t*, int16_t, int16_t, int16_t) {}
void WraithUI::canvasScroll(uint8_t, int16_t, int16_t, uint8_t) {}
#endif
