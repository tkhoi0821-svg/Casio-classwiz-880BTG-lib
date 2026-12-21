// WraithUI 3: drawing of the widget tree, every widget type, the popup layer and the status bar.
#include "WraithUI.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static inline int16_t imin(int16_t a, int16_t b) { return a < b ? a : b; }
static inline int16_t imax(int16_t a, int16_t b) { return a > b ? a : b; }
static inline const char* item(const void* p, int i) { return ((const char* const*)p)[i]; }

void WraithUI::useFont(const W& w) {
  _lcd.clearUFonts();
  const UFont* f = (w.flags & F_FONTSET) ? w.font : nullptr;
  if (!f && (w.cls || w.style)) f = style(w).font;
  if (!f) f = _defFont;
  if (!f) return;
  _lcd.addUFont(f);
  for (uint8_t i = 0; i < _nFb; i++) if (_fb[i] != f) _lcd.addUFont(_fb[i]);
}
void WraithUI::textIn(const char* s, int16_t x, int16_t y, int16_t w, Align a) {
  int16_t tw = _lcd.textWidth(s), tx = x;
  if (a == CENTER) tx = x + (w - tw) / 2; else if (a == RIGHT) tx = x + w - tw;
  _lcd.setCursor(tx, y);
  _lcd.print(s);
}
int16_t WraithUI::prefixWidth(const W& w, int bytes) {
  char tmp[160]; size_t n = bytes < 159 ? bytes : 159;
  memcpy(tmp, w.txt, n); tmp[n] = 0;
  return _lcd.textWidth(tmp);
}
WraithUI::Rect WraithUI::pushClip(int16_t x, int16_t y, int16_t w, int16_t h) {
  Rect old = _curClip, n = {imax(old.x0, x), imax(old.y0, y), imin(old.x1, (int16_t)(x + w - 1)), imin(old.y1, (int16_t)(y + h - 1))};
  _curClip = n; setClip(n);
  return old;
}

// ---------------- scroll position indicator ----------------
// A thin track with a thumb: used by containers, lists, tables, text areas, menus, icon grids and the popups.
void WraithUI::drawScrollbar(int16_t x, int16_t y, int16_t len, int16_t total, int16_t visible, int16_t pos, const Colors& c, bool vertical) {
  if (_sbMode == SB_OFF || total <= visible || visible <= 0 || len < 6) return;
  if (_sbMode == SB_AUTO_HIDE && !(_lastScroll && (uint32_t)(_now - _lastScroll) < 1200)) return;
  int16_t th = imax(4, (int16_t)((int32_t)len * visible / total)), range = total - visible;
  if (pos < 0) pos = 0;
  if (pos > range) pos = range;
  int16_t tp = (int16_t)((int32_t)(len - th) * pos / range);
  if (vertical) { _lcd.fillRect(x, y, 1, len, c.track); _lcd.fillRect(x - 1, y + tp, 3, th, c.accent); }
  else          { _lcd.fillRect(x, y, len, 1, c.track); _lcd.fillRect(x + tp, y - 1, th, 3, c.accent); }
}

// ---------------- tree ----------------
void WraithUI::drawTree(uint8_t id, int16_t ox, int16_t oy, Rect clip) {
  W& w = _w[id];
  if (!(w.flags & F_VISIBLE)) return;
  int16_t ax = ox + w.x, ay = oy + w.y; w.ax = ax; w.ay = ay;
  if (w.type != T_GAUGE && (ax > clip.x1 || ay > clip.y1 || ax + w.w - 1 < clip.x0 || ay + w.h - 1 < clip.y0)) return;   // outside the clip
  _curClip = clip; setClip(clip);
  drawWidget(id, ax, ay, id == _focus);
  if (isContainer(w)) {
    int16_t ix, iy, iw, ih; innerRect(w, &ix, &iy, &iw, &ih);
    Rect inner = {imax(clip.x0, (int16_t)(ax + ix)), imax(clip.y0, (int16_t)(ay + iy)), imin(clip.x1, (int16_t)(ax + ix + iw - 1)), imin(clip.y1, (int16_t)(ay + iy + ih - 1))};
    int16_t cx = ax + ix - w.sx, cy = ay + iy - w.sy;
    for (uint8_t c = 0; c < WRAITH_MAX_WIDGETS; c++) {
      W& k = _w[c];
      if (k.type == T_FREE || k.parent != id) continue;
      if (w.type == T_TABVIEW && k.tab != NONE && k.tab != w.val) continue;
      drawTree(c, cx, cy, inner);
    }
    _curClip = clip; setClip(clip);
    drawScrollbars(w, ax, ay);
  }
}

void WraithUI::drawScrollbars(const W& w, int16_t ax, int16_t ay) {
  if (!(w.flags & F_SCROLL)) return;
  Colors c = colors(w);
  int16_t ix, iy, iw, ih; innerRect(w, &ix, &iy, &iw, &ih);
  drawScrollbar(ax + w.w - 3, ay + iy, ih, w.ch, ih, w.sy, c, true);
  drawScrollbar(ax + ix, ay + w.h - 3, iw, w.cw, iw, w.sx, c, false);
}

// ---------------- widgets ----------------
void WraithUI::drawWidget(uint8_t id, int16_t ax, int16_t ay, bool foc) {
  W& w = _w[id];
  Colors c = colors(w);
  bool dis = !(w.flags & F_ENABLED), pressed = (id == _flashId) || (_pressed == id);
  uint8_t fg = dis ? c.dis : c.fg;
  useFont(w);
  _lcd.setTextSize(1); _lcd.setTextColor(fg); _lcd.setTextWrap(false);
  int16_t fh = _lcd.fontHeight();
  const char* t = text(id);

  switch (w.type) {
    case T_LABEL: {
      if ((w.style || w.cls) && style(w).bg >= 0 && style(w).bg < 4) _lcd.fillRect(ax, ay, w.w, w.h, c.panel);
      int16_t tw = _lcd.textWidth(t);
      if (w.longMode == LONG_WRAP) _lcd.printWrapped(t, ax, ay, w.w, 0, (CasioST75256::TextAlign)w.align, false);
      else if (w.w <= 0 || tw <= w.w) textIn(t, ax, ay, w.w > 0 ? w.w : tw, (Align)w.align);
      else if (w.longMode == LONG_DOTS) {
        char tmp[100]; size_t n = strlen(t); if (n > 90) n = 90; memcpy(tmp, t, n); tmp[n] = 0;
        while (n > 0) {
          char t2[104]; memcpy(t2, tmp, n); memcpy(t2 + n, "...", 4);
          if (_lcd.textWidth(t2) <= w.w) { _lcd.setCursor(ax, ay); _lcd.print(t2); break; }
          n--; while (n > 0 && ((uint8_t)tmp[n] & 0xC0) == 0x80) n--;
        }
      } else if (w.longMode == LONG_SCROLL) {
        Rect old = pushClip(ax, ay, w.w, w.h);
        int16_t gap = 16, off = (int16_t)((_now / 35) % (uint32_t)(tw + gap));
        _lcd.setCursor(ax - off, ay); _lcd.print(t); _lcd.setCursor(ax - off + tw + gap, ay); _lcd.print(t);
        popClip(old); _needAnim = true;
      } else { Rect old = pushClip(ax, ay, w.w, w.h); _lcd.setCursor(ax, ay); _lcd.print(t); popClip(old); }
      break;
    }
    case T_PILL: {
      bool filled = w.val != 0; int16_t rr = w.h / 2;
      if (filled) { _lcd.fillRoundRect(ax, ay, w.w, w.h, rr, dis ? c.dis : c.fg); _lcd.setTextColor(c.bg < 4 ? c.bg : 0); }
      else { _lcd.drawRoundRect(ax, ay, w.w, w.h, rr, dis ? c.dis : c.border); _lcd.setTextColor(dis ? c.dis : c.fg); }
      Rect old = pushClip(ax + 1, ay, w.w - 2, w.h);
      textIn(t, ax, ay + (w.h - fh) / 2 + 1, w.w, CENTER);
      popClip(old);
      break;
    }
    case T_BUTTON: {
      bool inv = (foc || pressed) && !dis;
      if (inv) { _lcd.fillRoundRect(ax, ay, w.w, w.h, c.radius, c.fbg); _lcd.setTextColor(c.ffg); }
      else { if (c.panel < 4) _lcd.fillRoundRect(ax, ay, w.w, w.h, c.radius, c.panel); _lcd.drawRoundRect(ax, ay, w.w, w.h, c.radius, dis ? c.dis : c.border); }
      if (pressed && foc && !dis) _lcd.drawRoundRect(ax + 1, ay + 1, w.w - 2, w.h - 2, imax(0, c.radius - 1), c.ffg == 0 ? 0 : c.ffg);
      Rect old = pushClip(ax + 1, ay, w.w - 2, w.h);
      textIn(t, ax, ay + (w.h - fh) / 2, w.w, (Align)w.align);
      popClip(old);
      break;
    }
    case T_BAR: {
      _lcd.drawRect(ax, ay, w.w, w.h, fg);
      int32_t range = w.mx - w.mn; if (range <= 0) break;
      int32_t pos = w.disp - (int32_t)w.mn * 16;
      if (w.flags & F_VERT) { int32_t fill = pos * (w.h - 4) / (range * 16); if (fill < 0) fill = 0; if (fill > w.h - 4) fill = w.h - 4; _lcd.fillRect(ax + 2, ay + w.h - 2 - fill, w.w - 4, fill, dis ? c.dis : c.accent); }
      else { int32_t fill = pos * (w.w - 4) / (range * 16); if (fill < 0) fill = 0; if (fill > w.w - 4) fill = w.w - 4; _lcd.fillRect(ax + 2, ay + 2, fill, w.h - 4, dis ? c.dis : c.accent); }
      break;
    }
    case T_SLIDER: {
      int32_t range = w.mx - w.mn; if (range <= 0) range = 1;
      int32_t pos = w.disp - (int32_t)w.mn * 16;
      uint8_t acc = dis ? c.dis : c.accent;
      if (w.flags & F_VERT) {
        int16_t mx = ax + w.w / 2, ky = ay + w.h - 4 - (int16_t)(pos * (w.h - 8) / (range * 16));
        _lcd.fillRect(mx - 1, ay, 3, w.h, c.track); _lcd.fillRect(mx - 1, ky, 3, ay + w.h - ky, acc);
        sfDisc(mx, ky, 3, acc); if (foc) sfRing(mx, ky, 5, c.fg);
      } else {
        int16_t my = ay + w.h / 2, kx = ax + 4 + (int16_t)(pos * (w.w - 8) / (range * 16));
        _lcd.fillRect(ax, my - 1, w.w, 3, c.track); _lcd.fillRect(ax, my - 1, kx - ax, 3, acc);
        sfDisc(kx, my, 3, acc); if (foc) sfRing(kx, my, 5, c.fg);
      }
      break;
    }
    case T_TOGGLE: {
      bool on = w.val;
      if (on) _lcd.fillRoundRect(ax, ay, w.w, w.h, 5, dis ? c.dis : c.accent); else _lcd.drawRoundRect(ax, ay, w.w, w.h, 5, fg);
      sfDisc(on ? ax + w.w - 6 : ax + 5, ay + 5, 3, on ? c.bg : fg);
      if (foc) _lcd.drawRoundRect(ax - 2, ay - 2, w.w + 4, w.h + 4, 6, c.fg);
      break;
    }
    case T_CHECK: {
      _lcd.drawRect(ax, ay, 9, 9, fg);
      if (w.val) { _lcd.drawLine(ax + 2, ay + 4, ax + 3, ay + 6, fg); _lcd.drawLine(ax + 3, ay + 6, ax + 7, ay + 2, fg); }
      textIn(t, ax + 13, ay + (9 - fh) / 2, w.w - 13, LEFT);
      if (foc) _lcd.drawRect(ax - 2, ay - 2, w.w + 4, imax(fh, 9) + 4, c.fg);
      break;
    }
    case T_LIST: {
      int16_t rowH = fh + 1, rows = imax(1, (int16_t)((w.h - 2) / rowH));
      _lcd.drawRect(ax, ay, w.w, w.h, foc ? c.fg : c.track);
      Rect old = pushClip(ax + 1, ay + 1, w.w - 2, w.h - 2);
      int16_t cnt = (int16_t)listCount(w), top0 = listTop(w);
      for (int16_t r = 0; r < rows && top0 + r < cnt; r++) {
        int16_t idx = top0 + r, ry = ay + 1 + r * rowH;
        if (idx == w.val) { _lcd.fillRect(ax + 1, ry, w.w - 4, rowH, foc ? c.fbg : c.track); _lcd.setTextColor(foc ? c.ffg : c.fg); }
        else _lcd.setTextColor(fg);
        _lcd.setCursor(ax + 3, ry + 1); _lcd.print(tr(listItem(w, idx)));
      }
      popClip(old);
      drawScrollbar(ax + w.w - 3, ay + 1, w.h - 2, cnt, rows, top0, c, true);
      break;
    }
    case T_GAUGE: {                                           // legacy: ax, ay = centre of the half ring, w.w = radius
      int16_t r = w.w, range = w.mx - w.mn; if (range <= 0) range = 1;
      int32_t pct = ((w.disp - (int32_t)w.mn * 16) * 100) / ((int32_t)range * 16);
      if (pct < 0) pct = 0;
      if (pct > 100) pct = 100;
      sfArc(ax, ay, r - 6, r, 180, 360, c.track);
      if (pct > 0) sfArc(ax, ay, r - 6, r, 180, 180 + (int16_t)(pct * 180 / 100), c.accent);
      char b[16]; snprintf(b, sizeof(b), "%d", (int)((w.disp + 8) / 16));
      textIn(b, ax - r, ay - fh - 1, 2 * r, CENTER);
      break;
    }
    case T_CHART: drawChart(id, ax, ay, c); break;

    case T_PANEL: {
      Style st = (w.style || w.cls) ? style(w) : Style();
      int16_t b = st.border >= 0 ? st.border : 1;
      if (c.panel < 4) { if (c.radius) _lcd.fillRoundRect(ax, ay, w.w, w.h, c.radius, c.panel); else _lcd.fillRect(ax, ay, w.w, w.h, c.panel); }
      for (int16_t i = 0; i < b; i++) { if (c.radius) _lcd.drawRoundRect(ax + i, ay + i, w.w - 2 * i, w.h - 2 * i, imax(0, c.radius - i), c.border); else _lcd.drawRect(ax + i, ay + i, w.w - 2 * i, w.h - 2 * i, c.border); }
      break;
    }
    case T_TEXTAREA: {
      bool edit = (w.f2 & F2_EDIT) != 0;
      _lcd.drawRect(ax, ay, w.w, w.h, foc ? c.fg : c.border); if (foc) _lcd.drawRect(ax + 1, ay + 1, w.w - 2, w.h - 2, c.fg);
      int16_t lines = textLines(w), vis = imax(1, (int16_t)((w.h - 2) / fh)), maxTop = imax(0, lines - vis);
      if (edit) {                                                // keep the caret in view
        int16_t cl, cc, ls, ll; cursorLine(w, &cl, &cc, &ls, &ll);
        if (cl < w.top) w.top = (uint8_t)cl;
        if (cl >= w.top + vis) w.top = (uint8_t)imin((int16_t)255, (int16_t)(cl - vis + 1));
        if (w.top > maxTop) w.top = (uint8_t)maxTop;
      } else if ((w.flags & F_FOLLOW) || w.top > maxTop) w.top = (uint8_t)imin(maxTop, 255);
      Rect old = pushClip(ax + 2, ay + 1, w.w - 5, w.h - 2);
      _lcd.setTextColor(fg);
      _lcd.printWrapped(t, ax + 2, ay + 1 - w.top * fh, w.w - 5, 0, CasioST75256::ALIGN_LEFT, false);
      if (edit) {
        drawSelection(w, ax, ay, ax + 2, ay + 1 - w.top * fh);
        if (foc && ((_now / 500) & 1) == 0) {
          int16_t cl, cc, ls, ll; cursorLine(w, &cl, &cc, &ls, &ll);
          char tmp[160]; int n = imin((int16_t)(w.val - ls), (int16_t)159); if (n < 0) n = 0; memcpy(tmp, w.txt + ls, n); tmp[n] = 0;
          int16_t cx = ax + 2 + _lcd.textWidth(tmp);
          _lcd.drawFastVLine(cx, ay + 1 + (cl - w.top) * fh, fh, c.fg);
        }
        if (foc) _needAnim = true;
      }
      popClip(old);
      drawScrollbar(ax + w.w - 3, ay + 1, w.h - 2, lines, vis, w.top, c, true);
      break;
    }
    case T_INPUT: {
      _lcd.drawRoundRect(ax, ay, w.w, w.h, imin(c.radius, 2), foc ? c.fg : c.border); if (foc) _lcd.drawRoundRect(ax + 1, ay + 1, w.w - 2, w.h - 2, 0, c.fg);
      int16_t inW = w.w - 6, cwid = prefixWidth(w, w.val), off = cwid > inW - 2 ? cwid - (inW - 2) : 0;
      Rect old = pushClip(ax + 2, ay + 2, w.w - 4, w.h - 4);
      _lcd.setCursor(ax + 3 - off, ay + (w.h - fh) / 2); _lcd.print(t);
      if (_sel.active && _sel.id == id && _sel.from != _sel.to) {
        int16_t x1 = ax + 3 - off + prefixWidth(w, _sel.from), x2 = ax + 3 - off + prefixWidth(w, _sel.to);
        _lcd.invertRect(x1, ay + 2, x2 - x1, w.h - 4);
      }
      if (foc && ((_now / 500) & 1) == 0) _lcd.drawFastVLine(ax + 3 - off + cwid, ay + 3, w.h - 6, c.fg);
      popClip(old);
      if (foc) _needAnim = true;
      break;
    }
    case T_DROPDOWN: {
      bool open = _ddOpen == id;
      _lcd.drawRoundRect(ax, ay, w.w, w.h, imin(c.radius, 2), (foc || open) ? c.fg : c.border); if (foc || open) _lcd.drawRoundRect(ax + 1, ay + 1, w.w - 2, w.h - 2, 0, c.fg);
      Rect old = pushClip(ax + 2, ay + 2, w.w - 13, w.h - 4);
      _lcd.setCursor(ax + 4, ay + (w.h - fh) / 2); if (w.n) _lcd.print(tr(item(w.p1, imin(w.val, (int16_t)(w.n - 1)))));
      popClip(old);
      _lcd.fillTriangle(ax + w.w - 10, ay + w.h / 2 - 2, ax + w.w - 4, ay + w.h / 2 - 2, ax + w.w - 7, ay + w.h / 2 + 2, fg);
      break;
    }
    case T_ROLLER: {
      int16_t rowH = fh + 2, centerY = ay + w.h / 2 - rowH / 2, k = w.h / rowH / 2 + 1;
      _lcd.drawRect(ax, ay, w.w, w.h, foc ? c.fg : c.border);
      Rect old = pushClip(ax + 1, ay + 1, w.w - 2, w.h - 2);
      _lcd.fillRect(ax + 1, centerY, w.w - 2, rowH, foc ? c.fbg : c.track);
      for (int16_t r = -k; r <= k; r++) {
        int16_t idx = w.val + r; if (idx < 0 || idx >= w.n) continue;
        _lcd.setTextColor(r == 0 ? (foc ? c.ffg : c.fg) : (r == 1 || r == -1) ? c.fg : c.dis);
        const char* s = tr(item(w.p1, idx)); _lcd.setCursor(ax + (w.w - _lcd.textWidth(s)) / 2, centerY + r * rowH + 1); _lcd.print(s);
      }
      popClip(old);
      break;
    }
    case T_SPINBOX: {
      char b[12]; snprintf(b, sizeof(b), "%d", (int)w.val);
      uint8_t tc = fg;
      if (foc && !dis) { _lcd.fillRoundRect(ax, ay, w.w, w.h, imin(c.radius, 3), c.fbg); tc = c.ffg; } else _lcd.drawRoundRect(ax, ay, w.w, w.h, imin(c.radius, 3), dis ? c.dis : c.border);
      int16_t my = ay + w.h / 2;
      _lcd.fillTriangle(ax + 4, my, ax + 8, my - 3, ax + 8, my + 3, tc); _lcd.fillTriangle(ax + w.w - 5, my, ax + w.w - 9, my - 3, ax + w.w - 9, my + 3, tc);
      _lcd.setTextColor(tc); textIn(b, ax + 10, ay + (w.h - fh) / 2, w.w - 20, CENTER);
      break;
    }
    case T_TABVIEW: {
      int16_t hh = fh + 4, n = imax(1, (int16_t)w.n), tabW = w.w / n;
      for (int16_t i = 0; i < w.n; i++) {
        int16_t tx = ax + i * tabW; bool act = i == w.val; uint8_t tc = act ? fg : c.dis;
        if (act && foc && !dis) { _lcd.fillRect(tx, ay, tabW, hh - 1, c.fbg); tc = c.ffg; } else if (act) _lcd.fillRect(tx + 1, ay + hh - 3, tabW - 2, 2, c.accent);
        _lcd.setTextColor(tc); textIn(tr(item(w.p1, i)), tx, ay + (hh - fh) / 2, tabW, CENTER);
      }
      _lcd.drawRect(ax, ay + hh - 1, w.w, w.h - hh + 1, c.border);
      break;
    }
    case T_ARC: {
      int16_t r = w.w / 2, cx = ax + r, cy = ay + r, th = imax(3, (int16_t)(r / 4)), range = w.mx - w.mn; if (range <= 0) range = 1;
      int32_t pct = ((w.disp - (int32_t)w.mn * 16) * 100) / ((int32_t)range * 16);
      if (pct < 0) pct = 0;
      if (pct > 100) pct = 100;
      int16_t sweep = (int16_t)(pct * 270 / 100);
      sfArc(cx, cy, r - th, r, 135, 405, c.track);
      if (sweep > 0) sfArc(cx, cy, r - th, r, 135, 135 + sweep, dis ? c.dis : c.accent);
      if (w.flags & F_INTERACT) {
        float a = (135 + sweep) * 0.0174533f; int16_t kx = cx + (int16_t)lroundf((r - th / 2.0f) * cosf(a)), ky = cy + (int16_t)lroundf((r - th / 2.0f) * sinf(a));
        sfDisc(kx, ky, th / 2 + 1, c.fg); if (foc) sfRing(kx, ky, th / 2 + 3, c.fg);
      }
      char b[12]; snprintf(b, sizeof(b), "%d", (int)((w.disp + 8) / 16)); textIn(b, ax, cy - fh / 2, w.w, CENTER);
      break;
    }
    case T_METER: {
      int16_t r = w.w / 2 - 1, cx = ax + w.w / 2, cy = ay + r + 1, range = w.mx - w.mn; if (range <= 0) range = 1;
      int32_t pct = ((w.disp - (int32_t)w.mn * 16) * 100) / ((int32_t)range * 16);
      if (pct < 0) pct = 0;
      if (pct > 100) pct = 100;
      sfArc(cx, cy, r - 2, r, 180, 360, c.track);
      for (int i = 0; i < w.n; i++) {
        float a = (180.0f + i * 180.0f / (w.n - 1)) * 0.0174533f, ca = cosf(a), sa = sinf(a);
        _lcd.drawLine(cx + (int16_t)lroundf((r - 6) * ca), cy + (int16_t)lroundf((r - 6) * sa), cx + (int16_t)lroundf(r * ca), cy + (int16_t)lroundf(r * sa), fg);
      }
      float a = (180.0f + pct * 1.8f) * 0.0174533f;
      _lcd.drawThickLine(cx, cy, cx + (int16_t)lroundf((r - 9) * cosf(a)), cy + (int16_t)lroundf((r - 9) * sinf(a)), 2, dis ? c.dis : c.accent);
      sfDisc(cx, cy, 2, fg);
      char b[12]; snprintf(b, sizeof(b), "%d", (int)((w.disp + 8) / 16)); textIn(b, ax, cy + 3, w.w, CENTER);
      break;
    }
    case T_LED: {
      int16_t r = w.w / 2; uint8_t L = w.val > 3 ? 3 : w.val;
      uint8_t on = L == 3 ? c.accent : L == 2 ? (c.accent == 3 ? 2 : 1) : c.track;
      if (L == 0) sfRing(ax + r, ay + r, r, fg); else { sfDisc(ax + r, ay + r, r, on); sfRing(ax + r, ay + r, r, fg); }
      break;
    }
    case T_SPINNER: {
      int16_t r = w.w / 2, th = imax(2, (int16_t)(r / 3)); int16_t a = (int16_t)((_now / 3) % 360);
      sfArc(ax + r, ay + r, r - th, r, 0, 359, c.track); sfArc(ax + r, ay + r, r - th, r, a, a + 100, c.accent);
      _needAnim = true;
      break;
    }
    case T_IMAGE: if (w.p1) _lcd.drawBitmap2bpp(ax, ay, (const uint8_t*)w.p1, w.w, w.h, w.mn); break;
    case T_TABLE: {
      int16_t rowH = fh + 2, cols = w.cols ? w.cols : 1, cwid = w.w / cols;
      bool hdr = (w.flags & F_HEADER) != 0;
      int16_t dataRows = (int16_t)w.n - (hdr ? 1 : 0), vis = imax(1, (int16_t)((w.h - 2) / rowH - (hdr ? 1 : 0)));
      if (w.val < w.top) w.top = (uint8_t)w.val;
      if (w.val >= w.top + vis) w.top = (uint8_t)(w.val - vis + 1);
      _lcd.drawRect(ax, ay, w.w, w.h, foc ? c.fg : c.border);
      Rect old = pushClip(ax + 1, ay + 1, w.w - 2, w.h - 2);
      int16_t y = ay + 1;
      const char* const* cells = (const char* const*)w.p1;
      if (hdr) {
        _lcd.fillRect(ax + 1, y, w.w - 2, rowH, c.fg);
        for (int16_t cc = 0; cc < cols; cc++) { _lcd.setTextColor(c.bg); _lcd.setCursor(ax + 3 + cc * cwid, y + 1); _lcd.print(tr(cells[cc])); }
        y += rowH;
      }
      for (int16_t r = 0; r < vis && w.top + r < dataRows; r++, y += rowH) {
        int16_t row = w.top + r + (hdr ? 1 : 0); bool sel = (w.top + r) == w.val;
        if (sel) _lcd.fillRect(ax + 1, y, w.w - 4, rowH, foc ? c.fbg : c.track);
        _lcd.setTextColor(sel && foc ? c.ffg : fg);
        for (int16_t cc = 0; cc < cols; cc++) {
          Rect o2 = pushClip(ax + 1 + cc * cwid, y, cwid - 1, rowH);
          _lcd.setCursor(ax + 3 + cc * cwid, y + 1); _lcd.print(tr(cells[row * cols + cc])); popClip(o2);
        }
      }
      for (int16_t cc = 1; cc < cols; cc++) _lcd.drawFastVLine(ax + cc * cwid, ay + 1, w.h - 2, c.track);
      popClip(old);
      drawScrollbar(ax + w.w - 3, ay + 1, w.h - 2, dataRows, vis, w.top, c, true);
      break;
    }
    case T_KEYBOARD: {
      _lcd.clearUFonts();                                     // the keys always use the built-in 5x7 font
      int16_t cw = w.w / 10, chh = imax((int16_t)9, (int16_t)(w.h / 5)), sel = w.val;
      static const char* LAB[8] = {"", "", "#+=", "", "DEL", "OK", "<", ">"};
      for (int row = 0; row < 5; row++)
        for (int col = 0; col < 10; col++) {
          int s, e; kbRun(w.n, row, col, &s, &e);
          if (col != s) continue;                              // draw each (possibly wide) key once
          char code = kbCode(w.n, row, col); int16_t kx = ax + s * cw, ky = ay + row * chh, kw = (e - s + 1) * cw;
          bool cur = (sel / 10 == row) && (sel % 10 >= s && sel % 10 <= e), on = cur && foc && !dis;
          if (on) _lcd.fillRect(kx, ky, kw, chh, c.fbg); else _lcd.drawRect(kx, ky, kw + 1, chh + 1, cur ? c.fg : c.track);
          uint8_t tc = on ? c.ffg : fg; _lcd.setTextColor(tc);
          int16_t cx = kx + kw / 2, cy = ky + chh / 2;
          if ((uint8_t)code >= 32) { char s2[2] = {code, 0}; _lcd.setCursor(kx + (kw - 5) / 2 + 1, ky + (chh - 7) / 2 + 1); _lcd.print(s2); }
          else if (code == 1) { if (w.n == 1) _lcd.fillTriangle(cx - 3, cy + 2, cx + 3, cy + 2, cx, cy - 3, tc); else _lcd.drawTriangle(cx - 3, cy + 2, cx + 3, cy + 2, cx, cy - 3, tc); }
          else if (code == 3) _lcd.drawFastHLine(cx - kw / 2 + 4, cy + 1, kw - 8, tc);
          else if (code == 6) _lcd.fillTriangle(cx - 2, cy, cx + 2, cy - 3, cx + 2, cy + 3, tc);
          else if (code == 7) _lcd.fillTriangle(cx + 2, cy, cx - 2, cy - 3, cx - 2, cy + 3, tc);
          else { const char* t2 = (code == 2 && w.n == 2) ? "abc" : LAB[(uint8_t)code]; _lcd.setCursor(kx + (kw - (int16_t)(strlen(t2) * 6 - 1)) / 2, ky + (chh - 7) / 2 + 1); _lcd.print(t2); }
        }
      break;
    }
    case T_CUSTOM: {
      Rect old = pushClip(ax, ay, w.w, w.h);
      if (w.p1) ((DrawCb)w.p1)(*this, _lcd, id, ax, ay, w.w, w.h, foc, w.user);
      popClip(old);
      break;
    }
    case T_SCALE: drawScale(id, ax, ay, foc, c); break;
    case T_CALENDAR: drawCalendar(id, ax, ay, foc, c); break;
    case T_MENU: drawMenu(id, ax, ay, foc, c); break;
    case T_ICONGRID: drawIconGrid(id, ax, ay, foc, c); break;
    case T_CANVAS: if (w.p2) _lcd.drawBitmap2bpp(ax, ay, (const uint8_t*)w.p2, w.w, w.h); break;
    default: break;
  }
}

// ---------------- chart ----------------
void WraithUI::drawChart(uint8_t id, int16_t ax, int16_t ay, const Colors& c) {
  W& w = _w[id];
  const int16_t* d = (const int16_t*)w.p1; int16_t n = (int16_t)w.n16;
  if (!d || n < 1) return;
  bool plain = w.top == CHART_LINE && !w.cols && !w.n && !(w.f2 & F2_LABELS) && w.mn != w.mx;
  if (plain) { _lcd.drawGraph(ax, ay, w.w, w.h, d, w.n16, w.mn, w.mx, c.fg); return; }
  int16_t vmin = w.mn, vmax = w.mx;
  if (vmin == vmax) { vmin = vmax = d[0]; for (int16_t i = 1; i < n; i++) { if (d[i] < vmin) vmin = d[i]; if (d[i] > vmax) vmax = d[i]; } if (vmin == vmax) vmax = vmin + 1; }
  _lcd.clearUFonts();
  int16_t lab = 0;
  if (w.f2 & F2_LABELS) { char a[8], b[8]; snprintf(a, sizeof(a), "%d", (int)vmax); snprintf(b, sizeof(b), "%d", (int)vmin); lab = imax((int16_t)strlen(a), (int16_t)strlen(b)) * 6 + 2; }
  int16_t px = ax + 1 + lab, py = ay + 1, pw = w.w - 2 - lab, ph = w.h - 2;
  if (pw < 3 || ph < 3) return;
  _lcd.drawRect(ax + lab, ay, w.w - lab, w.h, c.fg);
  if (w.f2 & F2_LABELS) {
    char a[8], b[8]; snprintf(a, sizeof(a), "%d", (int)vmax); snprintf(b, sizeof(b), "%d", (int)vmin);
    _lcd.setTextColor(c.fg); _lcd.setCursor(ax, ay); _lcd.print(a); _lcd.setCursor(ax, ay + w.h - 8); _lcd.print(b);
  }
  for (uint8_t g = 1; g <= w.cols && w.cols; g++) { int16_t gx = px + (int16_t)((int32_t)pw * g / (w.cols + 1)); for (int16_t y = py; y < py + ph; y += 2) _lcd.drawPixel(gx, y, c.track); }
  for (uint8_t g = 1; g <= w.n && w.n; g++) { int16_t gy = py + (int16_t)((int32_t)ph * g / (w.n + 1)); for (int16_t x = px; x < px + pw; x += 2) _lcd.drawPixel(x, gy, c.track); }
  int32_t span = (int32_t)vmax - vmin;
  auto yOf = [&](int16_t v) -> int16_t { int32_t k = (int32_t)(v < vmin ? vmin : v > vmax ? vmax : v) - vmin; return (int16_t)(py + ph - 1 - k * (ph - 1) / span); };
  if (w.top == CHART_BAR) {
    for (int16_t i = 0; i < n; i++) {
      int16_t x0 = px + (int16_t)((int32_t)pw * i / n), x1 = px + (int16_t)((int32_t)pw * (i + 1) / n) - (n < pw / 2 ? 1 : 0), y = yOf(d[i]);
      if (x1 < x0) x1 = x0;
      _lcd.fillRect(x0, y, x1 - x0 + 1, py + ph - y, c.accent);
    }
    return;
  }
  int16_t lx = px, ly = yOf(d[0]);
  for (int16_t i = 0; i < n; i++) {
    int16_t x = n > 1 ? px + (int16_t)((int32_t)(pw - 1) * i / (n - 1)) : px, y = yOf(d[i]);
    if (w.top == CHART_AREA) _lcd.drawFastVLine(x, y, py + ph - y, c.track);
    if (i > 0) {
      if (w.top == CHART_STEP) { _lcd.drawLine(lx, ly, x, ly, c.fg); _lcd.drawLine(x, ly, x, y, c.fg); }
      else _lcd.drawLine(lx, ly, x, y, c.fg);
    }
    lx = x; ly = y;
  }
}

// ---------------- selection highlight in a text area ----------------
void WraithUI::drawSelection(const W& w, int16_t ax, int16_t ay, int16_t textX, int16_t textY) {
  (void)ax; (void)ay;
  if (!_sel.active || _sel.id != (uint8_t)(&w - _w) || _sel.from == _sel.to) return;
  int16_t fh = _lcd.fontHeight(), lineNo = 0; const char* p = w.txt; const char* start; size_t len;
  while (p) {
    const char* next = _lcd.wrapLine(p, w.w - 5, &start, &len);
    int16_t s = (int16_t)(start - w.txt), e = (int16_t)(s + len), a = imax(_sel.from, s), b = imin(_sel.to, (int16_t)(next ? (int16_t)(next - w.txt) : e));
    if (b > e) b = e;
    if (a < b) {
      char tmp[160]; int n = imin((int16_t)(a - s), (int16_t)159); memcpy(tmp, w.txt + s, n); tmp[n] = 0; int16_t x1 = textX + _lcd.textWidth(tmp);
      n = imin((int16_t)(b - s), (int16_t)159); memcpy(tmp, w.txt + s, n); tmp[n] = 0; int16_t x2 = textX + _lcd.textWidth(tmp);
      _lcd.invertRect(x1, textY + lineNo * fh, x2 - x1, fh);
    }
    p = next; lineNo++;
  }
}

// ---------------- scale ----------------
void WraithUI::drawScale(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c) {
  W& w = _w[id]; bool vert = (w.flags & F_VERT) != 0; bool dis = !(w.flags & F_ENABLED); uint8_t fg = dis ? c.dis : c.fg;
  _lcd.clearUFonts(); _lcd.setTextColor(fg);
  int16_t len = (vert ? w.h : w.w) - 8, major = w.n, minor = w.cols;
  int32_t range = (int32_t)w.mx - w.mn; if (range <= 0) range = 1;
  auto pos = [&](int32_t v) -> int16_t { return (int16_t)(4 + (v - w.mn) * len / range); };
  bool labels = (vert ? w.w : w.h) >= 16;
  if (!vert) {
    int16_t base = ay + 4;
    _lcd.drawFastHLine(ax + 4, base, len + 1, fg);
    int16_t every = 1;
    if (labels) {                                                // show every k-th label when they would touch
      char a[12], b[12]; snprintf(a, sizeof(a), "%d", (int)w.mn); snprintf(b, sizeof(b), "%d", (int)w.mx);
      int16_t lw = imax((int16_t)strlen(a), (int16_t)strlen(b)) * 6 + 2, stepPx = imax((int16_t)1, (int16_t)(len / major));
      every = imax((int16_t)1, (int16_t)((lw + stepPx - 1) / stepPx));
    }
    for (int i = 0; i <= major; i++) {
      int32_t v = (int32_t)w.mn + range * i / major; int16_t x = ax + pos(v);
      _lcd.drawFastVLine(x, base, 5, fg);
      if (labels && (i % every) == 0) { char b[12]; snprintf(b, sizeof(b), "%d", (int)v); int16_t tw = (int16_t)strlen(b) * 6 - 1, lx = imax(ax, imin((int16_t)(x - tw / 2), (int16_t)(ax + w.w - tw))); _lcd.setCursor(lx, base + 7); _lcd.print(b); }
      if (i < major) for (int m = 1; m <= minor; m++) { int32_t v2 = (int32_t)w.mn + range * (i * (minor + 1) + m) / (major * (minor + 1)); _lcd.drawFastVLine(ax + pos(v2), base, 3, fg); }
    }
    int16_t px = ax + pos(w.val);
    _lcd.fillTriangle(px - 3, ay, px + 3, ay, px, ay + 3, dis ? c.dis : c.accent);
    if (foc) _lcd.drawRect(ax - 1, ay - 1, w.w + 2, w.h + 2, c.fg);
  } else {
    int16_t base = ax + 4;
    _lcd.drawFastVLine(base, ay + 4, len + 1, fg);
    for (int i = 0; i <= major; i++) {
      int32_t v = (int32_t)w.mn + range * i / major; int16_t y = ay + 4 + len - (pos(v) - 4);
      _lcd.drawFastHLine(base, y, 5, fg);
      if (labels) { char b[12]; snprintf(b, sizeof(b), "%d", (int)v); _lcd.setCursor(base + 8, y - 3); _lcd.print(b); }
      if (i < major) for (int m = 1; m <= minor; m++) { int32_t v2 = (int32_t)w.mn + range * (i * (minor + 1) + m) / (major * (minor + 1)); _lcd.drawFastHLine(base, ay + 4 + len - (pos(v2) - 4), 3, fg); }
    }
    int16_t py = ay + 4 + len - (pos(w.val) - 4);
    _lcd.fillTriangle(ax, py - 3, ax, py + 3, ax + 3, py, dis ? c.dis : c.accent);
    if (foc) _lcd.drawRect(ax - 1, ay - 1, w.w + 2, w.h + 2, c.fg);
  }
}

// ---------------- calendar ----------------
void WraithUI::drawCalendar(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c) {
  W& w = _w[id]; int16_t year = w.mx; uint8_t month = (uint8_t)w.mn, dim = daysInMonth(year, month), first = weekday(year, month, 1);
  _lcd.clearUFonts(); _lcd.setTextSize(1);
  static const char* const MN[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  static const char* const WD[7] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
  char key[20], title[40];
  snprintf(key, sizeof(key), "cal.m%d", (int)month);
  snprintf(title, sizeof(title), "%s %d", tOr(key, MN[month - 1]), (int)year);
  int16_t rows = (first + dim + 6) / 7, hdr = 8;
  int16_t rowH = imax((int16_t)6, (int16_t)((w.h - hdr) / (rows + 1))), cellW = w.w / 7;
  _lcd.setTextColor(c.fg);
  int16_t tw = (int16_t)strlen(title) * 6 - 1;
  if (strlen(title) < 30) { _lcd.setCursor(ax + (w.w - tw) / 2, ay); _lcd.print(title); }
  _lcd.fillTriangle(ax + 3, ay + 3, ax + 6, ay, ax + 6, ay + 6, foc ? c.fg : c.dis);
  _lcd.fillTriangle(ax + w.w - 4, ay + 3, ax + w.w - 7, ay, ax + w.w - 7, ay + 6, foc ? c.fg : c.dis);
  _lcd.drawFastHLine(ax, ay + hdr - 1, w.w, c.track);
  for (int d = 0; d < 7; d++) {
    char k2[20]; snprintf(k2, sizeof(k2), "cal.d%d", d); const char* s = tOr(k2, WD[d]);
    int16_t sw = (int16_t)strlen(s) * 6 - 1; if (sw > cellW) sw = cellW;
    _lcd.setTextColor(d == 0 ? c.fg : c.dis); _lcd.setCursor(ax + d * cellW + (cellW - sw) / 2, ay + hdr + (rowH - 7) / 2); _lcd.print(s);
  }
  uint32_t marks = (uint32_t)w.disp; int16_t ty = 0; uint8_t tm = 0; int16_t tyr = 0;
  if (w.p2) { uintptr_t pk = (uintptr_t)w.p2; tyr = (int16_t)(pk >> 9); tm = (uint8_t)((pk >> 5) & 15); ty = (int16_t)(pk & 31); }
  for (uint8_t d = 1; d <= dim; d++) {
    int16_t cell = first + d - 1, col = cell % 7, row = cell / 7;
    int16_t x = ax + col * cellW, y = ay + hdr + (row + 1) * rowH; char b[4]; snprintf(b, sizeof(b), "%d", (int)d);
    bool sel = d == w.val, today = tyr == year && tm == month && ty == d;
    uint8_t tc = c.fg;
    if (sel && foc) { _lcd.fillRect(x, y, cellW, rowH, c.fbg); tc = c.ffg; }
    else if (sel) _lcd.fillRect(x, y, cellW, rowH, c.track);
    if (today) _lcd.drawRect(x, y, cellW, rowH, sel && foc ? c.ffg : c.fg);
    _lcd.setTextColor(tc);
    int16_t dw = (int16_t)strlen(b) * 6 - 1; _lcd.setCursor(x + (cellW - dw) / 2, y + (rowH - 7) / 2); _lcd.print(b);
    if (d <= 31 && (marks >> (d - 1)) & 1) _lcd.drawPixel(x + cellW / 2, y + rowH - 1, tc);
  }
}

// ---------------- menu ----------------
void WraithUI::drawMenu(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c) {
  W& w = _w[id]; MenuState* m = menuState(id); if (!m) return;
  MenuLevel& L = m->lv[m->depth]; int16_t fh = _lcd.fontHeight(), rowH = fh + 2;
  _lcd.drawRect(ax, ay, w.w, w.h, foc ? c.fg : c.track);
  int16_t y = ay + 1;
  if (L.title && L.title[0]) {
    _lcd.fillRect(ax + 1, y, w.w - 2, fh + 1, c.fg); _lcd.setTextColor(c.bg);
    if (m->depth > 0) _lcd.fillTriangle(ax + 5, y + fh / 2, ax + 8, y + fh / 2 - 3, ax + 8, y + fh / 2 + 3, c.bg);
    Rect old = pushClip(ax + 1, y, w.w - 2, fh + 1); _lcd.setCursor(ax + (m->depth > 0 ? 12 : 3), y); _lcd.print(tr(L.title)); popClip(old);
    y += fh + 1;
  }
  int16_t vis = imax(1, (int16_t)((ay + w.h - 1 - y) / rowH));
  if (L.sel < L.top) L.top = L.sel;
  if (L.sel >= L.top + vis) L.top = (uint8_t)(L.sel - vis + 1);
  Rect old = pushClip(ax + 1, y, w.w - 2, ay + w.h - 1 - y);
  for (int16_t r = 0; r < vis && L.top + r < L.n; r++) {
    int16_t idx = L.top + r, ry = y + r * rowH; const MenuItem& it = L.items[idx]; bool sel = idx == L.sel;
    if (sel) _lcd.fillRect(ax + 1, ry, w.w - 5, rowH, foc ? c.fbg : c.track);
    uint8_t tc = sel ? (foc ? c.ffg : c.fg) : c.fg; _lcd.setTextColor(tc);
    int16_t tx = ax + 3;
    if (it.icon && it.icon[0]) { _lcd.setCursor(tx, ry + 1); _lcd.print(it.icon); tx += _lcd.textWidth(it.icon) + 3; }
    _lcd.setCursor(tx, ry + 1); _lcd.print(tr(it.label));
    if (it.sub && it.nsub) { int16_t cy = ry + rowH / 2, rx = ax + w.w - 9; _lcd.fillTriangle(rx, cy - 3, rx, cy + 3, rx + 3, cy, tc); }
  }
  popClip(old);
  drawScrollbar(ax + w.w - 3, y, ay + w.h - 1 - y, L.n, vis, L.top, c, true);
}

// ---------------- icon grid ----------------
void WraithUI::gridMetrics(const W& w, int16_t* cellW, int16_t* cellH, int16_t* rows) {
  const IconItem* it = (const IconItem*)w.p1; int16_t ih = 0, fh;
  useFont(w); fh = _lcd.fontHeight();
  for (uint8_t i = 0; i < w.n; i++) { int16_t h = it[i].bmp ? it[i].h : fh; if (h > ih) ih = h; }
  if (ih < 8) ih = 8;
  *cellW = imax((int16_t)8, (int16_t)((w.w - 3) / (w.cols ? w.cols : 1)));
  *cellH = ih + fh + 5;
  *rows = imax((int16_t)1, (int16_t)(w.h / *cellH));
}
void WraithUI::drawIconGrid(uint8_t id, int16_t ax, int16_t ay, bool foc, const Colors& c) {
  W& w = _w[id]; const IconItem* it = (const IconItem*)w.p1; if (!it || !w.n) return;
  int16_t cellW, cellH, rows; gridMetrics(w, &cellW, &cellH, &rows);
  int16_t fh = _lcd.fontHeight(), cols = w.cols ? w.cols : 1, total = (w.n + cols - 1) / cols, selRow = w.val / cols;
  if (selRow < w.top) w.top = (uint8_t)selRow;
  if (selRow >= w.top + rows) w.top = (uint8_t)(selRow - rows + 1);
  int16_t iconArea = cellH - fh - 4;
  Rect old = pushClip(ax, ay, w.w, w.h);
  for (int16_t r = 0; r < rows && w.top + r < total; r++) for (int16_t k = 0; k < cols; k++) {
    int16_t idx = (w.top + r) * cols + k; if (idx >= w.n) break;
    int16_t x = ax + k * cellW, y = ay + r * cellH; bool sel = idx == w.val;
    const IconItem& I = it[idx];
    int16_t iw = I.bmp ? I.w : _lcd.textWidth(I.symbol ? I.symbol : ""), ih = I.bmp ? I.h : fh;
    int16_t ix = x + (cellW - iw) / 2, iy = y + 2 + (iconArea - ih) / 2;
    if (sel) _lcd.drawRoundRect(x + 1, y, cellW - 2, iconArea + 4, 3, foc ? c.fg : c.dis);
    if (sel && foc) _lcd.drawRoundRect(x + 2, y + 1, cellW - 4, iconArea + 2, 2, c.fg);
    if (I.bmp) _lcd.drawBitmap2bpp(ix, iy, I.bmp, I.w, I.h, 0);
    else if (I.symbol) { _lcd.setTextColor(c.fg); _lcd.setCursor(ix, iy); _lcd.print(I.symbol); }
    const char* lab = tr(I.label ? I.label : ""); int16_t lw = _lcd.textWidth(lab), ly = y + iconArea + 4;
    Rect o2 = pushClip(x, ly, cellW, fh);
    if (sel && foc) { _lcd.fillRect(x + 1, ly, cellW - 2, fh, c.fbg); _lcd.setTextColor(c.ffg); } else _lcd.setTextColor(c.fg);
    _lcd.setCursor(lw <= cellW - 2 ? x + (cellW - lw) / 2 : x + 1, ly); _lcd.print(lab);
    popClip(o2);
  }
  popClip(old);
  drawScrollbar(ax + w.w - 2, ay, w.h, total * cellH, rows * cellH, w.top * cellH, c, true);
}

// ---------------- popups ----------------
void WraithUI::dimScreen() {
  int16_t W = _lcd.width(), H = _lcd.height();
  for (int16_t y = 0; y < H; y++) for (int16_t x = (y & 1); x < W; x += 2) _lcd.drawPixel(x, y, _c.bg);
}
void WraithUI::drawPerm() {
  Perm& p = _perm; W tmp; useFont(tmp);
  Rect wr = workRect(); int16_t SW = _lcd.width(), WH = wr.y1 - wr.y0 + 1, fh = _lcd.fontHeight();
  int16_t bw = imin((int16_t)(SW - 4), (int16_t)184), bx = (SW - bw) / 2;
  int16_t titleH = fh + 2, lineH = fh + 1, btnH = fh + 5, gap1 = 2, gap2 = 3;
  int16_t maxLines = imax((int16_t)1, (int16_t)((WH - 2 - titleH - gap1 - gap2 - btnH) / lineH)), lines = imin((int16_t)p.n, imin(maxLines, (int16_t)3));
  if (2 + titleH + gap1 + lines * lineH + gap2 + btnH > WH) { titleH = fh + 1; lineH = fh; btnH = fh + 3; gap1 = gap2 = 0; }   // tight: big font on a small work area
  int16_t bh = imin(WH, (int16_t)(2 + titleH + gap1 + lines * lineH + gap2 + btnH)), by = wr.y0 + (WH - bh) / 2;
  dimScreen();
  _lcd.fillRoundRect(bx, by, bw, bh, imin(_c.radius, 3), _c.bg); _lcd.drawRoundRect(bx, by, bw, bh, imin(_c.radius, 3), _c.fg);
  _lcd.fillRect(bx + 1, by + 1, bw - 2, titleH, _c.fg); _lcd.setTextColor(_c.bg);
  { Rect old = pushClip(bx + 2, by + 1, bw - 4, titleH); int16_t tw = _lcd.textWidth(p.app); _lcd.setCursor(tw < bw - 6 ? bx + (bw - tw) / 2 : bx + 3, by + 1 + (titleH - fh) / 2); _lcd.print(p.app); popClip(old); }
  if (p.top > p.n - lines) p.top = (uint8_t)imax(0, p.n - lines);
  _lcd.setTextColor(_c.fg);
  int16_t ly0 = by + 1 + titleH + gap1;
  for (int16_t r = 0; r < lines; r++) {
    int16_t idx = p.top + r, ly = ly0 + r * lineH;
    drawGlyph(p.kind[idx], bx + 5, ly + (fh - 7) / 2, _c.fg, _c.bg);
    Rect old = pushClip(bx + 15, ly, bw - 25, lineH); _lcd.setCursor(bx + 15, ly); _lcd.print(p.name[idx]); popClip(old);
  }
  { Colors cc = _c; drawScrollbar(bx + bw - 4, ly0, lines * lineH, p.n, lines, p.top, cc, true); }
  const char* lab[3] = {t("perm.allow"), t("perm.deny"), t("perm.once")};
  int16_t avail = bw - 8, gapW = 2, wi[3], total = 0, need[3];
  for (int i = 0; i < 3; i++) { need[i] = _lcd.textWidth(lab[i]) + 8; wi[i] = need[i]; total += need[i]; }
  total += 2 * gapW;
  if (total > avail) {                                            // too wide for one row: the chosen button opens up, the others shrink around it
    int16_t sel = p.sel < 0 ? 0 : p.sel > 2 ? 2 : p.sel, minW = 24, rest0 = avail - 2 * gapW;
    int16_t selW = imin(need[sel], (int16_t)(rest0 - 2 * minW)), rest = rest0 - selW;
    int o1 = sel == 0 ? 1 : 0, o2 = sel == 2 ? 1 : 2;
    wi[sel] = selW;
    int16_t w1 = imin(need[o1], (int16_t)(rest / 2)), w2 = imin(need[o2], (int16_t)(rest - w1));
    w1 = imin(need[o1], (int16_t)(rest - w2));
    wi[o1] = w1; wi[o2] = w2;
  }
  int16_t x = bx + 4, bY = by + bh - btnH - 1 - (gap2 ? 2 : 0);
  p.bY = bY; p.bH = btnH;
  for (int i = 0; i < 3; i++) {
    p.bx[i] = x; p.bw[i] = wi[i];
    bool sel = i == p.sel;
    if (sel) { _lcd.fillRoundRect(x, bY, wi[i], btnH, imin(_c.radius, 3), _c.fbg); _lcd.setTextColor(_c.ffg); } else { _lcd.drawRoundRect(x, bY, wi[i], btnH, imin(_c.radius, 3), _c.fg); _lcd.setTextColor(_c.fg); }
    Rect old = pushClip(x + 1, bY, wi[i] - 2, btnH); int16_t tw = _lcd.textWidth(lab[i]); _lcd.setCursor(tw < wi[i] ? x + (wi[i] - tw) / 2 : x + 1, bY + (btnH - fh) / 2); _lcd.print(lab[i]); popClip(old);
    x += wi[i] + gapW;
  }
}
void WraithUI::drawContext() {
  Ctx& m = _ctx; W tmp; useFont(tmp);
  Rect wr = workRect(); int16_t SW = _lcd.width(), WH = wr.y1 - wr.y0 + 1, fh = _lcd.fontHeight(), rowH = fh + 2;
  int16_t mw = 40;
  for (uint8_t i = 0; i < m.n; i++) mw = imax(mw, (int16_t)(_lcd.textWidth(tr(m.items[i])) + 12));
  mw = imin(mw, (int16_t)(SW - 4));
  int16_t vis = imin((int16_t)m.n, imin((int16_t)6, (int16_t)((WH - 2) / rowH))); if (vis < 1) vis = 1;
  int16_t mh = vis * rowH + 2, x = (SW - mw) / 2, y = wr.y0 + (WH - mh) / 2;
  if (m.owner != NONE && alive(m.owner)) {
    const W& o = _w[m.owner]; x = imax((int16_t)2, imin(o.ax, (int16_t)(SW - mw - 2)));
    if (o.ay + o.h + mh <= wr.y1 + 1) y = o.ay + o.h; else if (o.ay - mh >= wr.y0) y = o.ay - mh;
  }
  if (m.sel < m.top) m.top = m.sel;
  if (m.sel >= m.top + vis) m.top = (uint8_t)(m.sel - vis + 1);
  m.gx = x; m.gy = y; m.gw = mw; m.gh = mh; m.rowH = rowH;
  _lcd.fillRect(x, y, mw, mh, _c.bg); _lcd.drawRect(x, y, mw, mh, _c.fg);
  Rect old = pushClip(x + 1, y + 1, mw - 2, mh - 2);
  for (int16_t r = 0; r < vis && m.top + r < m.n; r++) {
    int16_t idx = m.top + r, ry = y + 1 + r * rowH;
    if (idx == m.sel) { _lcd.fillRect(x + 1, ry, mw - 2, rowH, _c.fbg); _lcd.setTextColor(_c.ffg); } else _lcd.setTextColor(_c.fg);
    _lcd.setCursor(x + 5, ry + 1); _lcd.print(tr(m.items[idx]));
  }
  popClip(old);
  { Colors cc = _c; drawScrollbar(x + mw - 3, y + 1, mh - 2, m.n, vis, m.top, cc, true); }
}
void WraithUI::drawPopups() {
  int16_t SW = _lcd.width(); Rect wr = workRect(); int16_t H = wr.y1 + 1;
  _lcd.setTextWrap(false);
  if (_ddOpen != NONE && alive(_ddOpen)) {                       // dropdown list
    W& d = _w[_ddOpen]; Colors c = colors(d); useFont(d);
    int16_t fh = _lcd.fontHeight(), rowH = fh + 2, vis = imin((int16_t)d.n, (int16_t)4), hh = vis * rowH + 2, py = d.ay + d.h;
    if (py + hh > H) py = d.ay - hh;
    if (_ddSel < d.top) d.top = (uint8_t)_ddSel;
    if (_ddSel >= d.top + vis) d.top = (uint8_t)(_ddSel - vis + 1);
    _ddG[0] = d.ax; _ddG[1] = py; _ddG[2] = d.w; _ddG[3] = hh; _ddG[4] = rowH;
    _lcd.fillRect(d.ax, py, d.w, hh, c.bg); _lcd.drawRect(d.ax, py, d.w, hh, c.fg);
    for (int16_t r = 0; r < vis && d.top + r < d.n; r++) {
      int16_t idx = d.top + r, ry = py + 1 + r * rowH;
      if (idx == _ddSel) { _lcd.fillRect(d.ax + 1, ry, d.w - 2, rowH, c.fbg); _lcd.setTextColor(c.ffg); } else _lcd.setTextColor(c.fg);
      _lcd.setCursor(d.ax + 3, ry + 1); _lcd.print(tr(item(d.p1, idx)));
    }
    drawScrollbar(d.ax + d.w - 3, py + 1, hh - 2, d.n, vis, d.top, c, true);
  }
  if (_ctx.active) drawContext();
  if (_mb.active) {                                              // modal message box
    W tmp; useFont(tmp);
    int16_t WH = wr.y1 - wr.y0 + 1;
    int16_t fh = _lcd.fontHeight(), bw = imin((int16_t)(SW - 12), (int16_t)168), innerW = bw - 10, titleH = _mb.title[0] ? fh + 3 : 0, btnH = fh + 6;
    int16_t avail = WH - 8 - titleH - btnH - 10, maxL = imax(1, (int16_t)(avail / fh));
    int16_t lines = imin(imin((int16_t)_lcd.measureWrapped(_mb.text, innerW), maxL), (int16_t)4);
    int16_t bh = 4 + titleH + lines * fh + 4 + btnH + 4, bx = (SW - bw) / 2, by = wr.y0 + (WH - bh) / 2;
    dimScreen();
    _lcd.fillRoundRect(bx, by, bw, bh, _c.radius, _c.bg); _lcd.drawRoundRect(bx, by, bw, bh, _c.radius, _c.fg);
    _lcd.setTextColor(_c.fg);
    if (_mb.title[0]) { _lcd.setCursor(bx + (bw - _lcd.textWidth(_mb.title)) / 2, by + 3); _lcd.print(_mb.title); _lcd.drawFastHLine(bx + 4, by + 3 + fh + 1, bw - 8, _c.fg); }
    _lcd.printWrapped(_mb.text, bx + 5, by + 4 + titleH, innerW, lines, CasioST75256::ALIGN_CENTER, true);
    int16_t nb = _mb.nb, bwid = (innerW - (nb - 1) * 4) / nb, bY = by + bh - btnH - 4;
    _mb.bX = bx + 5; _mb.bY = bY; _mb.bW = bwid; _mb.bH = btnH;
    for (int i = 0; i < nb; i++) {
      int16_t x = bx + 5 + i * (bwid + 4); bool sel = i == _mb.sel;
      if (sel) { _lcd.fillRoundRect(x, bY, bwid, btnH, imin(_c.radius, 3), _c.fbg); _lcd.setTextColor(_c.ffg); } else { _lcd.drawRoundRect(x, bY, bwid, btnH, imin(_c.radius, 3), _c.fg); _lcd.setTextColor(_c.fg); }
      Rect old = pushClip(x + 1, bY, bwid - 2, btnH); int16_t tw = _lcd.textWidth(_mb.b[i]);
      _lcd.setCursor(tw < bwid ? x + (bwid - tw) / 2 : x + 1, bY + 3); _lcd.print(_mb.b[i]); popClip(old);
    }
  }
  if (_perm.active) drawPerm();
  if (_toast.active) {                                           // toast
    W tmp; useFont(tmp);
    int16_t fh = _lcd.fontHeight(), tw = imin((int16_t)(_lcd.textWidth(_toast.text) + 10), (int16_t)(SW - 8)), th = fh + 6;
    uint32_t e = _now - _toast.t0, left = _toast.until > _now ? _toast.until - _now : 0;
    float k = 1.0f;
    if (e < 120) k = CasioEase::apply(CasioEase::OUT_CUBIC, e / 120.0f); else if (left < 150) k = CasioEase::apply(CasioEase::OUT_CUBIC, left / 150.0f);
    int16_t x = (SW - tw) / 2, y = H - th - 3 + (int16_t)((1.0f - k) * (th + 6));
    _lcd.fillRoundRect(x, y, tw, th, _c.radius, _c.fg); _lcd.setTextColor(_c.bg);
    Rect old = pushClip(x + 2, y, tw - 4, th); _lcd.setCursor(x + 5, y + 3); _lcd.print(_toast.text); popClip(old);
    _needAnim = true;
  }
  _lcd.setTextWrap(true);
}

// ---------------- icons (7x7, primitives only) and the status bar ----------------
void WraithUI::drawGlyph(uint8_t g, int16_t x, int16_t y, uint8_t fg, uint8_t bg) {
  switch (g) {
    case PK_CAMERA:  _lcd.fillRect(x, y + 2, 7, 5, fg); _lcd.fillRect(x + 2, y + 1, 3, 1, fg); _lcd.fillRect(x + 2, y + 3, 3, 3, bg); _lcd.drawPixel(x + 3, y + 4, fg); break;
    case PK_MIC:     _lcd.fillRect(x + 2, y, 3, 4, fg); _lcd.drawPixel(x + 1, y + 3, fg); _lcd.drawPixel(x + 1, y + 4, fg); _lcd.drawPixel(x + 5, y + 3, fg); _lcd.drawPixel(x + 5, y + 4, fg);
                     _lcd.drawFastHLine(x + 2, y + 5, 3, fg); _lcd.drawPixel(x + 3, y + 6, fg); break;
    case PK_LOCATION:_lcd.fillCircle(x + 3, y + 2, 2, fg); _lcd.fillTriangle(x + 1, y + 3, x + 5, y + 3, x + 3, y + 6, fg); _lcd.drawPixel(x + 3, y + 2, bg); break;
    case PK_STORAGE: _lcd.fillRect(x, y + 2, 7, 5, fg); _lcd.fillRect(x, y + 1, 3, 1, fg); _lcd.drawFastHLine(x + 1, y + 3, 5, bg); break;
    case PK_NETWORK: _lcd.drawCircle(x + 3, y + 3, 3, fg); _lcd.drawFastHLine(x, y + 3, 7, fg); _lcd.drawFastVLine(x + 3, y, 7, fg); break;
    case PK_BLUETOOTH: _lcd.drawFastVLine(x + 3, y, 7, fg); _lcd.drawLine(x + 3, y, x + 6, y + 2, fg); _lcd.drawLine(x + 6, y + 2, x, y + 5, fg);
                     _lcd.drawLine(x + 3, y + 6, x + 6, y + 4, fg); _lcd.drawLine(x + 6, y + 4, x, y + 1, fg); break;
    case PK_SENSORS: _lcd.drawLine(x, y + 3, x + 1, y + 1, fg); _lcd.drawLine(x + 1, y + 1, x + 3, y + 5, fg); _lcd.drawLine(x + 3, y + 5, x + 5, y + 1, fg); _lcd.drawLine(x + 5, y + 1, x + 6, y + 3, fg); break;
    case PK_NOTIFY:  _lcd.fillRect(x + 3, y, 1, 1, fg); _lcd.fillRect(x + 2, y + 1, 3, 1, fg); _lcd.fillRect(x + 1, y + 2, 5, 2, fg); _lcd.fillRect(x, y + 4, 7, 1, fg); _lcd.fillRect(x + 3, y + 5, 1, 2, fg); break;
    default:         _lcd.fillRect(x + 2, y + 2, 3, 3, fg); break;
  }
}
void WraithUI::drawStatusbar() {
  if (!_sb.on) return;
  int16_t SW = _lcd.width(), y0 = _sb.top ? 0 : _lcd.height() - STATUS_H, H = STATUS_H;
  Rect full = {0, 0, (int16_t)(SW - 1), (int16_t)(_lcd.height() - 1)}; _curClip = full; setClip(full);
  uint8_t bg = _c.fg, fg = _c.bg;                                 // inverted strip: always readable
  _lcd.fillRect(0, y0, SW, H, bg);
  _lcd.clearUFonts(); _lcd.setTextSize(1); _lcd.setTextWrap(false);
  int16_t x = SW - 2, gy = y0 + 1;
  if (_sb.hh >= 0) {
    char b[8]; snprintf(b, sizeof(b), "%02d:%02d", _sb.hh % 100, _sb.mm % 100); x -= 29;
    _lcd.setTextColor(fg); _lcd.setCursor(x, y0 + 1); _lcd.print(b); x -= 4;
  }
  if (_sb.v[ST_BATTERY] >= 0) {                                   // battery 12 x 7
    int16_t lv = _sb.v[ST_BATTERY] > 100 ? 100 : _sb.v[ST_BATTERY]; x -= 12;
    _lcd.drawRect(x, gy, 11, 7, fg); _lcd.fillRect(x + 11, gy + 2, 1, 3, fg);
    if (_sb.v[ST_CHARGING]) { _lcd.fillRect(x + 1, gy + 1, 9, 5, fg); _lcd.drawLine(x + 6, gy + 1, x + 4, gy + 3, bg); _lcd.drawLine(x + 4, gy + 3, x + 7, gy + 3, bg); _lcd.drawLine(x + 7, gy + 3, x + 5, gy + 5, bg); }
    else { int16_t fillW = (int16_t)((7 * lv + 50) / 100); if (fillW > 0) _lcd.fillRect(x + 2, gy + 2, fillW, 3, fg); }
    x -= 3;
  }
  if (_sb.v[ST_WIFI] >= 0) {                                      // wifi 9 x 7: dot + up to 3 arcs
    int16_t lv = _sb.v[ST_WIFI]; x -= 9; int16_t cx = x + 4, cy = gy + 6;
    _lcd.drawPixel(cx, cy, fg);
    if (lv >= 2) _lcd.drawArc(cx, cy, 2, 225, 315, fg);
    if (lv >= 3) _lcd.drawArc(cx, cy, 4, 225, 315, fg);
    if (lv >= 4) _lcd.drawArc(cx, cy, 6, 225, 315, fg);
    if (lv == 0) _lcd.drawLine(x, gy + 6, x + 8, gy, fg);
    x -= 3;
  }
  if (_sb.v[ST_BLE]) {
    x -= 9; if (_sb.v[ST_BLE] >= 2) { _lcd.fillRect(x, y0, 9, H, fg); drawGlyph(PK_BLUETOOTH, x + 1, gy, bg, fg); } else drawGlyph(PK_BLUETOOTH, x + 1, gy, fg, bg);
    x -= 2;
  }
  struct { uint8_t item, kind; } pills[3] = {{ST_CAMERA, PK_CAMERA}, {ST_MIC, PK_MIC}, {ST_GPS, PK_LOCATION}};
  for (int i = 0; i < 3; i++) if (_sb.v[pills[i].item]) {         // privacy indicators: a light pill while the sensor is in use
    x -= 9; _lcd.fillRoundRect(x, y0, 9, H, 2, fg); drawGlyph(pills[i].kind, x + 1, gy, bg, fg); x -= 2;
  }
  if (_sb.v[ST_NOTIFY] > 0) {
    x -= 7 + 6; drawGlyph(PK_NOTIFY, x, gy, fg, bg); char b[4]; snprintf(b, sizeof(b), "%c", _sb.v[ST_NOTIFY] > 9 ? '+' : '0' + _sb.v[ST_NOTIFY]);
    _lcd.setTextColor(fg); _lcd.setCursor(x + 8, y0 + 1); _lcd.print(b); x -= 2;
  }
  if (_sb.title[0]) {
    Rect old = pushClip(2, y0, imax((int16_t)0, (int16_t)(x - 2)), H);
    _lcd.setTextColor(fg); _lcd.setCursor(2, y0 + 1); _lcd.print(tr(_sb.title)); popClip(old);
  }
  _lcd.clearClipRect();
}
