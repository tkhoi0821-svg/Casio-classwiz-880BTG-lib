// CasioCalc v0.1 - calculator "app" on top of CasioMath + CasioST75256: input editing, history, S<>D toggle.   Author: GrayKazu
//
//   CasioCalc calc(lcd);
//   calc.typeChar("2"); calc.typeChar("+"); calc.typeChar("3");
//   calc.enter();                 // evaluate, push to history, become the new "Ans"
//   calc.draw();  lcd.display();  // shows the input line, the result (exact or decimal), and scrolls the history above it
//
// Designed to be driven by a WraithUI buttonmatrix (see WraithUI::buttonmatrix) or any other key source: typeChar()
// takes the same strings a button would carry ("7", "sin(", "sqrt(", "+", "^", ".", "\xCF\x80" for pi ...).
#pragma once
#include "CasioMath.h"
#include "CasioST75256.h"

class CasioCalc {
 public:
  static const uint8_t MAX_HISTORY = 8;          // past input/result pairs kept for scrolling
  static const uint16_t LINE_CAP = CasioMath::CASIO_MAX_INPUT;

  explicit CasioCalc(CasioST75256& lcd, int16_t x = 0, int16_t y = 0, int16_t w = 0, int16_t h = 0)
      : _lcd(lcd), _x(x), _y(y), _w(w), _h(h) {}

  // ---- editing the current line (cursor-aware, UTF-8 safe) ----
  bool typeChar(const char* s);                  // insert at the cursor; rejects what would overflow the line
  bool backspace();
  void moveCursor(int dir);                      // -1 / +1, steps over whole UTF-8 characters
  void clearLine();
  const char* line() const { return _line; }
  uint16_t cursor() const { return _cur; }

  // ---- evaluating ----
  // Parses the current line live (so draw() can show a result preview before Enter); does not touch history/Ans.
  CasioMath::Status preview() { return _math.evaluate(_line); }
  // Evaluates, appends to history, commits Ans, and clears the line for the next entry. Returns the status.
  CasioMath::Status enter();
  void clearHistory() { _hn = 0; _hTop = 0; }
  uint8_t historyCount() const { return _hn; }
  const char* historyInput(uint8_t i) const { return i < _hn ? _hist[(_hHead + i) % MAX_HISTORY].in : ""; }

  // ---- display mode and settings ----
  void setExact(bool e) { _exact = e; }           // S<>D: show the exact form (fractions, surds, pi) when available
  bool exact() const { return _exact; }
  void toggleExact() { _exact = !_exact; }
  void setAngle(CasioMath::Angle a) { _math.setAngle(a); }
  CasioMath::Angle angle() const { return _math.angle(); }
  CasioMath& math() { return _math; }             // for setVar(), ans(), etc.

  // ---- rendering ----
  void setRegion(int16_t x, int16_t y, int16_t w, int16_t h) { _x = x; _y = y; _w = w; _h = h; }
  void scrollBack(int16_t lines);                 // look at older history; new input snaps back to the latest
  void draw(uint8_t color = 3);                   // clears the region and redraws; call lcd.display() yourself afterwards

 private:
  struct Entry { char in[LINE_CAP + 1]; char res[48]; bool exact; int64_t p, q, r; int8_t k; bool err; uint8_t errCode; };
  int16_t regionW() const { return _w > 0 ? _w : _lcd.width() - _x; }
  int16_t regionH() const { return _h > 0 ? _h : _lcd.height() - _y; }

  CasioST75256& _lcd; int16_t _x, _y, _w, _h;
  char _line[LINE_CAP + 1] = {0}; uint16_t _cur = 0;
  CasioMath _math; bool _exact = true;
  Entry _hist[MAX_HISTORY]; uint8_t _hHead = 0, _hn = 0; int16_t _hTop = 0;
};
