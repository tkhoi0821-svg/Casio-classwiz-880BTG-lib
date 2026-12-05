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
  _hTop = 0;                                       // go moi: quay ve lich su moi nhat (dung nhu mo ta trong .h)
  return true;
}
bool CasioCalc::backspace() {
  if (_cur == 0) return false;
  int c = _cur, e = c; c--;
  while (c > 0 && ((uint8_t)_line[c] & 0xC0) == 0x80) c--;
  memmove(_line + c, _line + e, strlen(_line + e) + 1);
  _cur = c;
  _hTop = 0;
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
  _lcd.setTextColor(color);

  // ---- current input line: live preview as the user types ----
  CasioMath::Status pst = preview();
  int16_t inH = lineH;                                            // chieu cao dong nhap: phai du cho phan so / can (cao hon 1 dong chu)
  if (_line[0] && pst == CasioMath::OK) {
    auto mb = _math.measureInput(_lcd);
    if (mb.h + 3 > inH) inH = mb.h + 3;
    if (inH > rh) inH = rh;
  }
  int16_t y = _y + rh - inH;
  if (_line[0] == 0) {
    _lcd.setCursor(_x + 1, y + (lineH - fh) / 2); _lcd.print("0");
  } else if (pst == CasioMath::OK) {
    auto box = _math.drawInput(_lcd, _x + 1, (int16_t)(y + (inH - _math.measureInput(_lcd).h) / 2), color);
    char buf[48];
    CasioMath::formatDecimal(_math.value(), buf, sizeof(buf));
    int16_t bw = _lcd.textWidth(buf);
    if (box.w + bw + 10 < rw) { _lcd.setCursor((int16_t)(_x + rw - bw - 1), (int16_t)(y + (inH - fh) / 2)); _lcd.print(buf); }
  } else if (pst == CasioMath::SYNTAX_ERROR) {
    // dang go do (vd "2+", "sin(", "(3"): khong bao loi, hien nguyen van dong dang go + con tro. Bao loi chi khi bam EXE.
    // Khong copy chuoi (tranh buffer lon tren stack): tam thoi chen '\0' vao _line roi tra lai.
    int16_t ty = y + (lineH - fh) / 2;
    char sv = _line[_cur]; _line[_cur] = 0;
    const char* ls = _line;
    while (*ls && _lcd.textWidth(ls) > rw - 8) ls += utf8len((uint8_t)*ls);          // dong dai: cuon de con tro luon thay duoc
    int16_t cx = (int16_t)(_x + 1 + _lcd.textWidth(ls));
    _lcd.setCursor(_x + 1, ty); _lcd.print(ls);
    _line[_cur] = sv;
    _lcd.drawFastVLine(cx, (int16_t)(ty - 1), (int16_t)(fh + 2), color);
    char* rp = _line + _cur;                                                          // phan sau con tro, cat cho vua vung ve
    size_t n = 0, rl = strlen(rp);
    while (n < rl) {
      size_t st = utf8len((uint8_t)rp[n]); if (n + st > rl) st = rl - n;
      char s2 = rp[n + st]; rp[n + st] = 0; int16_t w = _lcd.textWidth(rp); rp[n + st] = s2;
      if (cx + 2 + w > _x + rw) break;
      n += st;
    }
    char s3 = rp[n]; rp[n] = 0; _lcd.setCursor((int16_t)(cx + 2), ty); _lcd.print(rp); rp[n] = s3;
  } else {
    _lcd.setCursor(_x + 1, y + (lineH - fh) / 2);
    _lcd.print(pst == CasioMath::MATH_ERROR ? "Math ERROR" : "Stack ERROR");
  }
  _lcd.drawFastHLine(_x, (int16_t)(y - 1), rw, color);

  // ---- history, scrolling upward from just above the input line ----
  int16_t top = y - 1;
  for (int16_t i = _hn - 1 - _hTop; i >= 0 && top > _y; i--) {
    const Entry& e = _hist[(_hHead + i) % MAX_HISTORY];
    static CasioMath hm; hm.evaluate(e.in);   // static: CasioMath ~5KB, de tren stack se tran stack cua loopTask (8KB) -> reset                                // re-parse just to get the natural-display tree for this entry
    auto ib = hm.measureInput(_lcd);
    int16_t rowH = ib.h + 2;
    int16_t ry = top - rowH;
    if (ry < _y) break;
    hm.drawInput(_lcd, _x + 1, ry, color);
    if (!e.err) {
      char buf[48];
      if (_exact && e.exact) {
        auto rm = hm.measureResult(_lcd, true);                     // can phai theo chieu rong that cua ket qua (truoc day co dinh 40px)
        hm.drawResult(_lcd, (int16_t)(_x + rw - rm.w - 1), (int16_t)(ry + ib.base - rm.base), true, color);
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
