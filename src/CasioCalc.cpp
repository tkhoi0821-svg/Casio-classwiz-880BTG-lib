#include "CasioCalc.h"
#include <string.h>
#include <stdio.h>

static int utf8len(uint8_t c) { return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1; }

bool CasioCalc::typeChar(const char* s) {
  if (!s || !*s) return false;
  size_t n = strlen(s), len = strlen(_line);
  if (len + n > LINE_CAP) return false;
  memmove(_line + _cur + n, _line + _cur, len - _cur + 1);
  memcpy(_line + _cur, s, n);
  _cur += n;
  return true;
}
bool CasioCalc::backspace() {
  if (_cur == 0) return false;
  int c = _cur, e = c; c--;
  while (c > 0 && ((uint8_t)_line[c] & 0xC0) == 0x80) c--;
  memmove(_line + c, _line + e, strlen(_line + e) + 1);
  _cur = c;
  return true;
}
void CasioCalc::moveCursor(int dir) {
  size_t len = strlen(_line);
  if (dir < 0) { if (_cur == 0) return; int c = _cur - 1; while (c > 0 && ((uint8_t)_line[c] & 0xC0) == 0x80) c--; _cur = c; }
  else { if (_cur >= len) return; int c = _cur + utf8len((uint8_t)_line[_cur]); if ((size_t)c > len) c = len; _cur = c; }
}
void CasioCalc::clearLine() { _line[0] = 0; _cur = 0; _hTop = 0; }

CasioMath::Status CasioCalc::enter() {
  CasioMath::Status st = _math.evaluate(_line);
  Entry& e = _hist[(_hHead + _hn) % MAX_HISTORY];
  if (_hn == MAX_HISTORY) { _hHead = (_hHead + 1) % MAX_HISTORY; } else _hn++;
  Entry& slot = _hist[(_hHead + _hn - 1) % MAX_HISTORY];
  strncpy(slot.in, _line, LINE_CAP); slot.in[LINE_CAP] = 0;
  slot.err = st != CasioMath::OK; slot.errCode = (uint8_t)st;
  if (st == CasioMath::OK) {
    _math.commitAns();
    slot.exact = _math.isExact();
    if (slot.exact) _math.exactParts(&slot.p, &slot.q, &slot.r, &slot.k);
    CasioMath::formatDecimal(_math.value(), slot.res, sizeof(slot.res));
  } else { slot.res[0] = 0; }
  (void)e;
  clearLine();
  return st;
}

void CasioCalc::scrollBack(int16_t lines) {
  int16_t maxOff = _hn > 0 ? _hn - 1 : 0;
  _hTop += lines;
  if (_hTop < 0) _hTop = 0;
  if (_hTop > maxOff) _hTop = maxOff;
}

void CasioCalc::draw(uint8_t color) {
  int16_t rw = regionW(), rh = regionH();
  _lcd.fillRect(_x, _y, rw, rh, 0);
  int16_t fh = _lcd.fontHeight();
  int16_t lineH = fh + 3;                                         // room for the current input line (natural display)
  int16_t y = _y + rh - lineH;
  _lcd.setTextColor(color);

  // ---- current input line: live preview as the user types ----
  CasioMath::Status pst = preview();
  if (_line[0] == 0) {
    _lcd.setCursor(_x + 1, y + (lineH - fh) / 2); _lcd.print("0");
  } else if (pst == CasioMath::OK) {
    auto box = _math.drawInput(_lcd, _x + 1, y, color);
    char buf[48];
    CasioMath::formatDecimal(_math.value(), buf, sizeof(buf));
    int16_t bw = _lcd.textWidth(buf);
    if (box.w + bw + 10 < rw) { _lcd.setCursor((int16_t)(_x + rw - bw - 1), (int16_t)(y + (lineH - fh) / 2)); _lcd.print(buf); }
  } else {
    _lcd.setCursor(_x + 1, y + (lineH - fh) / 2);
    _lcd.print(pst == CasioMath::SYNTAX_ERROR ? "Syntax ERROR" : pst == CasioMath::MATH_ERROR ? "Math ERROR" : "Stack ERROR");
  }
  _lcd.drawFastHLine(_x, (int16_t)(y - 1), rw, color);

  // ---- history, scrolling upward from just above the input line ----
  int16_t top = y - 1;
  for (int16_t i = _hn - 1 - _hTop; i >= 0 && top > _y; i--) {
    const Entry& e = _hist[(_hHead + i) % MAX_HISTORY];
    CasioMath hm; hm.evaluate(e.in);                                // re-parse just to get the natural-display tree for this entry
    auto ib = hm.measureInput(_lcd);
    int16_t rowH = ib.h + 2;
    int16_t ry = top - rowH;
    if (ry < _y) break;
    hm.drawInput(_lcd, _x + 1, ry, color);
    if (!e.err) {
      char buf[48];
      if (_exact && e.exact) {
        hm.evaluate(e.in);                                          // rebuild the exact result tree from the same parse
        auto rb = hm.drawResult(_lcd, (int16_t)(_x + rw - 40), ry, true, color);
        (void)rb;
      } else {
        strncpy(buf, e.res, sizeof(buf)); buf[sizeof(buf) - 1] = 0;
        int16_t bw = _lcd.textWidth(buf);
        _lcd.setCursor((int16_t)(_x + rw - bw - 1), (int16_t)(ry + (ib.h - fh) / 2));
        _lcd.print(buf);
      }
    } else {
      const char* msg = e.errCode == CasioMath::SYNTAX_ERROR ? "Syntax ERROR" : e.errCode == CasioMath::MATH_ERROR ? "Math ERROR" : "Stack ERROR";
      int16_t bw = _lcd.textWidth(msg);
      _lcd.setCursor((int16_t)(_x + rw - bw - 1), (int16_t)(ry + (ib.h - fh) / 2));
      _lcd.print(msg);
    }
    top = ry;
  }
}
