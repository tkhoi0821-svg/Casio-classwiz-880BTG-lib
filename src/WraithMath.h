// WraithCalc - a calculator view for WraithUI built on CasioMath (natural display: fractions, roots, powers).   Author: GrayKazu
//
//   static WraithUI ui(lcd);  static WraithCalc calc(ui);
//   calc.begin(0, 0, 0, 192, 63);                 // an expression editor on top, the natural display below
//   ui.typeChar("1"); ui.typeChar("/"); ...       // or an on-screen keyboard / your own keys: calc.insert("sqrt(")
//
// While you type, the expression is evaluated on every change. A complete expression shows its natural display and result
// (exact when CasioMath can: 1/3+1/6 gives 1/2, toggle with toggleExact()); an unfinished one keeps showing the last good
// result. OK in the editor commits the result to Ans and calls onResult; a wrong expression shows "Syntax ERROR" / "Math ERROR"
// with the position of the fault. Include this header and link WraithMath.cpp + CasioMath.cpp (the Arduino IDE does it for you).
#pragma once
#include "WraithUI.h"
#include "CasioMath.h"

class WraithCalc {
 public:
  typedef void (*ResultCb)(double value, bool exact, void* user);
  explicit WraithCalc(WraithUI& ui) : _ui(ui) {}
  // Creates the editor (a one-line input, cap = WRAITH 150 chars) and the display below it. Returns the editor's id.
  uint8_t begin(uint8_t screen, int16_t x, int16_t y, int16_t w, int16_t h);
  void    insert(const char* text);          // type text at the cursor ("sqrt(", "pi", "Ans" ...)
  void    ac();                              // clear the expression
  void    del() { _ui.backspace(); }
  void    evaluate();                        // evaluate the current text now (also done on every change)
  bool    commit();                          // like OK: store the result in Ans, call onResult. false when the expression is not valid
  void    toggleExact()  { _exact = !_exact; _ui.canvasChanged(_view); }
  void    setAngle(CasioMath::Angle a)       { _math.setAngle(a); evaluate(); }
  void    onResult(ResultCb cb, void* user = nullptr) { _cb = cb; _user = user; }
  CasioMath& math()                          { return _math; }
  CasioMath::Status status() const           { return _st; }
  uint8_t editor() const                     { return _in; }
  uint8_t view() const                       { return _view; }
  bool    hasResult() const                  { return _have; }

 private:
  static void evCb(uint8_t id, uint8_t ev, int16_t v, void* user);
  static void drawCb(WraithUI& ui, CasioST75256& lcd, uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h, bool foc, void* user);
  void draw(CasioST75256& lcd, int16_t x, int16_t y, int16_t w, int16_t h);
  WraithUI& _ui; CasioMath _math; uint8_t _in = WraithUI::NONE, _view = WraithUI::NONE;
  CasioMath::Status _st = CasioMath::SYNTAX_ERROR; int16_t _errPos = 0;
  char _good[CasioMath::CASIO_MAX_INPUT + 2] = {0}; bool _have = false, _exact = true, _committed = false;
  ResultCb _cb = nullptr; void* _user = nullptr;
};
