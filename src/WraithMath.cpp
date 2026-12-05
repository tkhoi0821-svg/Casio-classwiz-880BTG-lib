#include "WraithMath.h"
#include <string.h>

uint8_t WraithCalc::begin(uint8_t screen, int16_t x, int16_t y, int16_t w, int16_t h) {
  _in = _ui.input(screen, x, y, w, CasioMath::CASIO_MAX_INPUT + 1);
  if (_in == WraithUI::NONE) return WraithUI::NONE;
  int16_t eh = 13;                                                       // the editor's height for the 5x7 font (the default font may differ)
  _view = _ui.custom(screen, x, y + eh + 1, w, h - eh - 1, drawCb, this, false);
  _ui.on(_in, evCb, this);
  _ui.focus(_in);
  _have = false; _good[0] = 0; _st = CasioMath::SYNTAX_ERROR;
  return _in;
}
void WraithCalc::insert(const char* text) {
  if (_in == WraithUI::NONE || !text) return;
  _ui.focus(_in);
  for (const char* p = text; *p;) {                                      // one UTF-8 character at a time
    char ch[5] = {0}; int n = ((uint8_t)*p < 0x80) ? 1 : ((uint8_t)*p >> 5) == 6 ? 2 : ((uint8_t)*p >> 4) == 14 ? 3 : 4;
    for (int i = 0; i < n && p[i]; i++) ch[i] = p[i];
    _ui.typeChar(ch); p += n;
  }
}
void WraithCalc::ac() {
  if (_in == WraithUI::NONE) return;
  _ui.clearText(_in); _have = false; _good[0] = 0; _st = CasioMath::SYNTAX_ERROR; _committed = false; _ui.canvasChanged(_view);
}
void WraithCalc::evaluate() {
  if (_in == WraithUI::NONE) return;
  const char* t = _ui.text(_in);
  if (!*t) { _have = false; _good[0] = 0; _st = CasioMath::SYNTAX_ERROR; _ui.canvasChanged(_view); return; }
  _st = _math.evaluate(t); _errPos = _math.errorPos();
  if (_st == CasioMath::OK) { strncpy(_good, t, sizeof(_good) - 1); _good[sizeof(_good) - 1] = 0; _have = true; }
  else if (_have) _math.evaluate(_good);                                 // keep the last good picture in the engine for drawing
  _ui.canvasChanged(_view);
}
bool WraithCalc::commit() {
  evaluate();
  if (_st != CasioMath::OK) return false;
  _math.commitAns(); _committed = true;
  if (_cb) _cb(_math.value(), _math.isExact(), _user);
  _ui.canvasChanged(_view);
  return true;
}
void WraithCalc::evCb(uint8_t, uint8_t ev, int16_t, void* user) {
  WraithCalc* c = (WraithCalc*)user;
  if (ev == WraithUI::EV_VALUE) { c->_committed = false; c->evaluate(); }
  else if (ev == WraithUI::EV_CLICK) c->commit();
}
void WraithCalc::drawCb(WraithUI&, CasioST75256& lcd, uint8_t, int16_t x, int16_t y, int16_t w, int16_t h, bool, void* user) {
  ((WraithCalc*)user)->draw(lcd, x, y, w, h);
}
void WraithCalc::draw(CasioST75256& lcd, int16_t x, int16_t y, int16_t w, int16_t h) {
  lcd.clearUFonts();                                                     // the natural display brings its own 5x7 metrics
  lcd.setTextColor(3); lcd.setTextSize(1);
  const char* t = _ui.text(_in);
  if (!*t && !_have) return;
  if (_have) {
    CasioMath::Box bi = _math.measureInput(lcd);
    int16_t ix = bi.w <= w ? x + 1 : x + w - bi.w - 1;                    // too wide: show the end
    _math.drawInput(lcd, ix, y + 1);
    bool exact = _exact && _math.isExact();
    CasioMath::Box br = _math.measureResult(lcd, exact);
    int16_t ry = y + h - br.h - 1; if (ry < y + bi.h + 1) ry = y + bi.h + 1;
    _math.drawResult(lcd, x + w - br.w - 2, ry, exact);
  }
  if (_st != CasioMath::OK && *t) {                                       // the text as typed is not a complete expression
    const char* msg = _st == CasioMath::MATH_ERROR ? "Math ERROR" : _st == CasioMath::STACK_ERROR ? "Stack ERROR" : "...";
    if (_committed || _st != CasioMath::SYNTAX_ERROR || !_have) { lcd.setCursor(x + 1, y + h - 8); lcd.print(_st == CasioMath::SYNTAX_ERROR ? "Syntax ERROR" : msg); }
    else { lcd.setCursor(x + w - 8, y); lcd.print("?"); }
  }
}
