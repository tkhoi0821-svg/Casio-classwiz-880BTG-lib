// WraithUI 3: text editing (input, editable text area), Telex, selection, clipboard and the edit menu.
#include "WraithUI.h"
#include "WraithTelex.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static inline int16_t imin(int16_t a, int16_t b) { return a < b ? a : b; }
static inline int16_t imax(int16_t a, int16_t b) { return a > b ? a : b; }
static inline bool cont(char c) { return ((uint8_t)c & 0xC0) == 0x80; }

bool WraithUI::telex(uint8_t id) const {
  if (!alive(id)) return _telex;
  if (_w[id].f2 & F2_TELEX_ON) return true;
  if (_w[id].f2 & F2_TELEX_OFF) return false;
  return _telex;
}
void WraithUI::setTelex(uint8_t id, bool on) {
  if (!alive(id)) return;
  _w[id].f2 &= ~(F2_TELEX_ON | F2_TELEX_OFF); _w[id].f2 |= on ? F2_TELEX_ON : F2_TELEX_OFF;
}
void WraithUI::setEditable(uint8_t id, bool on) {
  if (!alive(id) || _w[id].type != T_TEXTAREA) return;
  W& w = _w[id];
  if (on) { w.f2 |= F2_EDIT; w.flags &= ~F_FOLLOW; w.flags |= F_INTERACT; w.val = (int16_t)strlen(w.txt); }
  else { w.f2 &= ~F2_EDIT; w.flags |= F_FOLLOW; if (_sel.active && _sel.id == id) clearSelection(); }
  _dirty = true;
}
int16_t WraithUI::cursor(uint8_t id) const { return alive(id) && isText(_w[id]) ? _w[id].val : 0; }
void WraithUI::setCursor(uint8_t id, int16_t pos) {
  if (!alive(id) || !isText(_w[id])) return;
  W& w = _w[id]; int16_t len = (int16_t)strlen(w.txt);
  if (pos < 0) pos = 0;
  if (pos > len) pos = len;
  while (pos > 0 && cont(w.txt[pos])) pos--;
  w.val = pos; if (_sel.active && _sel.id == id) clearSelection(); _dirty = true;
}

// ---------------- selection and clipboard ----------------
void WraithUI::clearSelection() { _sel.active = false; _sel.extending = false; _dirty = true; }
void WraithUI::setSelection(uint8_t id, int16_t from, int16_t to) {
  if (!alive(id) || !isText(_w[id])) return;
  W& w = _w[id]; int16_t len = (int16_t)strlen(w.txt);
  from = imax(0, imin(from, len)); to = imax(0, imin(to, len));
  if (from > to) { int16_t t = from; from = to; to = t; }
  while (from > 0 && cont(w.txt[from])) from--;
  while (to < len && cont(w.txt[to])) to++;
  _sel.active = true; _sel.extending = false; _sel.id = id; _sel.gen = w.gen; _sel.anchor = from; _sel.from = from; _sel.to = to;
  w.val = to; _dirty = true;
}
void WraithUI::selectAll(uint8_t id) { if (alive(id) && isText(_w[id])) setSelection(id, 0, (int16_t)strlen(_w[id].txt)); }
bool WraithUI::deleteSelection(uint8_t id) {
  if (!_sel.active || _sel.id != id || _sel.from == _sel.to || !alive(id)) return false;
  W& w = _w[id]; int16_t len = (int16_t)strlen(w.txt), a = imin(_sel.from, len), b = imin(_sel.to, len);
  memmove(w.txt + a, w.txt + b, len - b + 1); w.val = a;
  clearSelection(); _dirty = true; emitValue(id, (int16_t)strlen(w.txt));
  return true;
}
void WraithUI::setClipboard(const char* text) {
#if WRAITH_CLIP_SIZE > 0
  size_t n = text ? strlen(text) : 0;
  if (n >= WRAITH_CLIP_SIZE) { n = WRAITH_CLIP_SIZE - 1; while (n > 0 && cont(text[n])) n--; }
  if (n) memcpy(_clip, text, n);
  _clip[n] = 0;
#else
  (void)text;
#endif
}
const char* WraithUI::clipboard() const {
#if WRAITH_CLIP_SIZE > 0
  return _clip;
#else
  return "";
#endif
}
bool WraithUI::copy() {
#if WRAITH_CLIP_SIZE > 0
  uint8_t id = _sel.active ? _sel.id : _focus;
  if (!alive(id) || !isText(_w[id])) return false;
  W& w = _w[id]; int16_t len = (int16_t)strlen(w.txt), a = 0, b = len;
  if (_sel.active && _sel.id == id && _sel.from != _sel.to) { a = imin(_sel.from, len); b = imin(_sel.to, len); }
  size_t n = (size_t)(b - a);
  if (n >= WRAITH_CLIP_SIZE) { n = WRAITH_CLIP_SIZE - 1; while (n > 0 && cont(w.txt[a + n])) n--; }
  memcpy(_clip, w.txt + a, n); _clip[n] = 0;
  return n > 0;
#else
  return false;
#endif
}
bool WraithUI::cut() {
  uint8_t id = _sel.active ? _sel.id : _focus;
  if (!alive(id) || !isText(_w[id]) || !copy()) return false;
  if (!deleteSelection(id)) { _w[id].txt[0] = 0; _w[id].val = 0; _dirty = true; emitValue(id, 0); }
  return true;
}
bool WraithUI::paste() {
#if WRAITH_CLIP_SIZE > 0
  uint8_t id = _focus;
  if (alive(id) && _w[id].type == T_KEYBOARD) id = _w[id].top;
  if (!alive(id) || !isText(_w[id]) || !_clip[0]) return false;
  deleteSelection(id);
  return insertRaw(id, _clip);
#else
  return false;
#endif
}

// ---------------- insert, delete, Telex ----------------
bool WraithUI::insertRaw(uint8_t id, const char* s) {
  if (!s || !*s || !alive(id) || !isText(_w[id])) return false;
  W& w = _w[id]; size_t n = strlen(s), len = strlen(w.txt);
  if (len + n >= w.cap) return false;
  if (w.val > (int16_t)len) w.val = (int16_t)len;
  memmove(w.txt + w.val + n, w.txt + w.val, len - w.val + 1); memcpy(w.txt + w.val, s, n); w.val += (int16_t)n;
  _dirty = true; fire(id, EV_CHAR, (int16_t)(uint8_t)s[0]); emitValue(id, (int16_t)(len + n));
  return true;
}
bool WraithUI::telexKey(uint8_t id, char c) {
  W& w = _w[id]; int16_t cur = w.val; size_t len = strlen(w.txt);
  if (cur > (int16_t)len) cur = (int16_t)len;
  size_t ws = WraithTelex::wordStart(w.txt, (size_t)cur);
  char out[48];
  int r = WraithTelex::apply(w.txt + ws, (size_t)cur - ws, c, _telexOpts, out, sizeof(out));
  if (r < 0) { char s[2] = {c, 0}; return insertRaw(id, s); }
  size_t tail = len - (size_t)cur;
  if (ws + (size_t)r + tail >= w.cap) { char s[2] = {c, 0}; return insertRaw(id, s); }
  memmove(w.txt + ws + r, w.txt + cur, tail + 1); memcpy(w.txt + ws, out, (size_t)r);   // the word before the cursor becomes the transformed word
  w.val = (int16_t)(ws + r); _dirty = true;
  fire(id, EV_CHAR, (int16_t)(uint8_t)c); emitValue(id, (int16_t)strlen(w.txt));
  return true;
}
bool WraithUI::insertText(uint8_t id, const char* s) {
  if (!s || !*s || !alive(id) || !isText(_w[id])) return false;
  deleteSelection(id);
  bool ok;
  if (s[1] == 0 && ((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z')) && telex(id)) ok = telexKey(id, s[0]);
  else ok = insertRaw(id, s);
  if (ok) feedback(FB_KEY);
  return ok;
}
bool WraithUI::backspaceIn(uint8_t id) {
  if (!alive(id) || !isText(_w[id])) return false;
  if (deleteSelection(id)) return true;
  W& w = _w[id]; if (w.val == 0) return false;
  int c = w.val, e = c; c--;
  while (c > 0 && cont(w.txt[c])) c--;
  memmove(w.txt + c, w.txt + e, strlen(w.txt + e) + 1); w.val = (int16_t)c;
  _dirty = true; emitValue(id, (int16_t)strlen(w.txt));
  return true;
}
bool WraithUI::typeChar(const char* s) {
  uint8_t t = _focus;
  if (alive(t) && _w[t].type == T_KEYBOARD) t = _w[t].top;                 // a focused keyboard forwards to its input
  return insertText(t, s);
}
bool WraithUI::backspace() {
  uint8_t t = _focus;
  if (alive(t) && _w[t].type == T_KEYBOARD) t = _w[t].top;
  return backspaceIn(t);
}

// ---------------- cursor movement ----------------
// line / column of the cursor in a wrapped text area (the layout printWrapped uses)
void WraithUI::cursorLine(const W& w, int16_t* line, int16_t* col, int16_t* lineStart, int16_t* lineLen) {
  const char* p = w.txt; int16_t n = 0, len = (int16_t)strlen(w.txt);
  const char* start; size_t l;
  while (p) {
    const char* next = _lcd.wrapLine(p, w.w - 5, &start, &l);
    int16_t s = (int16_t)(start - w.txt), e = (int16_t)(s + (int16_t)l), nx = next ? (int16_t)(next - w.txt) : len;
    if (w.val <= e || !next || w.val < nx) { *line = n; *lineStart = s; *lineLen = (int16_t)l; *col = imax(0, imin((int16_t)(w.val - s), (int16_t)l)); return; }
    p = next; n++;
  }
  *line = n; *lineStart = len; *lineLen = 0; *col = 0;                      // after a final newline
}
bool WraithUI::moveCursor(uint8_t id, int dir, bool lines) {
  if (!alive(id) || !isText(_w[id])) return false;
  W& w = _w[id]; int16_t before = w.val;
  if (!lines) {
    int16_t c = w.val;
    if (dir < 0) { if (c > 0) { c--; while (c > 0 && cont(w.txt[c])) c--; } }
    else if (w.txt[c]) { c++; while (w.txt[c] && cont(w.txt[c])) c++; }
    w.val = c;
  } else if (w.type == T_TEXTAREA) {
    useFont(w);
    int16_t cl, cc, ls, ll; cursorLine(w, &cl, &cc, &ls, &ll);
    char tmp[160]; int pn = imin(cc, (int16_t)159); memcpy(tmp, w.txt + ls, pn); tmp[pn] = 0; int16_t x = _lcd.textWidth(tmp);
    int16_t target = cl + dir; bool found = false; int16_t ts = 0, tl = 0;
    if (target >= 0) {
      const char* p = w.txt; const char* start; size_t l; int16_t n = 0;
      while (p) { const char* next = _lcd.wrapLine(p, w.w - 5, &start, &l); if (n == target) { ts = (int16_t)(start - w.txt); tl = (int16_t)l; found = true; break; } p = next; n++; }
      if (!found && target == n && dir > 0 && n > 0) {                       // an empty line after a final newline
        int16_t len = (int16_t)strlen(w.txt); if (len > 0 && w.txt[len - 1] == '\n') { ts = len; tl = 0; found = true; }
      }
    }
    if (!found) { _lcd.clearUFonts(); return false; }
    int16_t best = 0, bestD = 32000, k = 0;                                 // the byte offset in that line whose x is closest
    for (;;) {
      int pn2 = imin(k, (int16_t)159); memcpy(tmp, w.txt + ts, pn2); tmp[pn2] = 0;
      int16_t d = (int16_t)abs(_lcd.textWidth(tmp) - x); if (d < bestD) { bestD = d; best = k; }
      if (k >= tl) break;
      k++; while (k < tl && cont(w.txt[ts + k])) k++;
    }
    w.val = ts + best; _lcd.clearUFonts();
  }
  _dirty = true;
  return w.val != before;
}
bool WraithUI::selMove(uint8_t id, int dir, bool lines) {
  bool ext = _sel.active && _sel.extending && _sel.id == id;
  if (!ext && _sel.active && _sel.id == id) clearSelection();
  bool moved = moveCursor(id, dir, lines);
  if (ext) { _sel.from = imin(_sel.anchor, _w[id].val); _sel.to = imax(_sel.anchor, _w[id].val); }
  if (moved) feedback(FB_KEY);
  return moved;
}

// ---------------- the built-in edit menu (long press on OK) ----------------
void WraithUI::editMenu(uint8_t id) {
  W& w = _w[id]; Ctx& m = _ctx; m = Ctx();
  bool sel = hasSelection() && _sel.id == id, hasText = w.txt && w.txt[0];
  uint8_t n = 0;
  m.tmp[n] = tOr("edit.select", "Select"); m.act[n++] = 1;
  if (hasText) { m.tmp[n] = tOr("edit.select_all", "Select all"); m.act[n++] = 2; }
  if (sel) { m.tmp[n] = tOr("edit.copy", "Copy"); m.act[n++] = 3; m.tmp[n] = tOr("edit.cut", "Cut"); m.act[n++] = 4; }
#if WRAITH_CLIP_SIZE > 0
  if (_clip[0]) { m.tmp[n] = tOr("edit.paste", "Paste"); m.act[n++] = 5; }
#endif
  if (hasText) { m.tmp[n] = tOr("edit.clear", "Clear"); m.act[n++] = 6; }
  m.items = m.tmp; m.n = n; m.owner = id; m.ownerGen = w.gen; m.mode = 2; m.active = true; _dirty = true;
  feedback(FB_POPUP);
}
void WraithUI::runEditAction(uint8_t id, uint8_t act) {
  if (!alive(id) || !isText(_w[id])) return;
  W& w = _w[id];
  switch (act) {
    case 1: _sel.active = true; _sel.extending = true; _sel.id = id; _sel.gen = w.gen; _sel.anchor = _sel.from = _sel.to = w.val; break;
    case 2: selectAll(id); break;
    case 3: copy(); clearSelection(); break;
    case 4: cut(); break;
    case 5: paste(); break;
    case 6: w.txt[0] = 0; w.val = 0; clearSelection(); _dirty = true; emitValue(id, 0); break;
  }
  _dirty = true;
}
