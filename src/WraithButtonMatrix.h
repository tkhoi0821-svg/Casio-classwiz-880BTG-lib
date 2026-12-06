// WraithButtonMatrix v0.1 - a custom-drawn, key-navigable button grid for WraithUI (e.g. a calculator keypad).
// Built on top of WraithUI::custom().   Author: GrayKazu
//
//   static const char* LABELS[] = {"7","8","9","/", "4","5","6","*", "1","2","3","-", "0",".","=","+"};
//   WraithButtonMatrix mat(ui, lcd, LABELS, 4, 4);
//   mat.create(screen, x, y, w, h);
//   mat.onPress([](uint8_t index, const char* label, void* user) { ... }, &user);
//
// With WraithUI 3 create() makes the matrix capture the keys while it has the focus (WraithUI::setKeyCapture): the arrows move
// over the keys (with wraparound), OK presses, BACK leaves the keypad; a tap on a key (pointer / touch) presses it. create()
// installs the widget's event callback, so use onPress() for the result instead of ui.on(). Without WraithUI you can still
// drive it yourself with moveKey() / press() / draw().
#pragma once
#include "WraithUI.h"

class WraithButtonMatrix {
 public:
  typedef void (*PressCb)(uint8_t index, const char* label, void* user);

  // labels: cols*rows strings, row-major. A label starting with '\0'+something is not supported; use "" for a blank/disabled cell.
  WraithButtonMatrix(WraithUI& ui, CasioST75256& lcd, const char* const* labels, uint8_t cols, uint8_t rows)
      : _ui(ui), _lcd(lcd), _labels(labels), _cols(cols), _rows(rows) {}

  uint8_t create(uint8_t screen, int16_t x, int16_t y, int16_t w, int16_t h) {
    _id = _ui.custom(screen, x, y, w, h, &WraithButtonMatrix::drawThunk, this, true);
    if (_id != WraithUI::NONE) { _ui.setKeyCapture(_id, true); _ui.on(_id, &WraithButtonMatrix::eventThunk, this); }
    return _id;
  }
  uint8_t id() const { return _id; }
  void onPress(PressCb cb, void* user = nullptr) { _cb = cb; _user = user; }
  int16_t selected() const { return _sel; }
  void setSelected(int16_t idx) { if (idx >= 0 && idx < _cols * _rows) _sel = idx; }
  void setColor(uint8_t fg, uint8_t bg, uint8_t border) { _fg = fg; _bg = bg; _border = border; }

  // WraithUI reports clicks via the normal event path (ui.on(id, ...)); this fires when that click lands on a non-empty
  // cell. It is also safe to drive the matrix yourself: call moveKey()/press() from your own key handler if you are not
  // routing through WraithUI's focus system (e.g. a dedicated calculator screen with no other focusable widgets).
  bool moveKey(WraithUI::Key k) {
    int row = _sel / _cols, col = _sel % _cols;
    if (k == WraithUI::KEY_LEFT) col = (col + _cols - 1) % _cols;
    else if (k == WraithUI::KEY_RIGHT) col = (col + 1) % _cols;
    else if (k == WraithUI::KEY_UP) row = (row + _rows - 1) % _rows;
    else if (k == WraithUI::KEY_DOWN) row = (row + 1) % _rows;
    else return false;
    _sel = row * _cols + col;
    return true;
  }
  void press() {
    if (_sel < 0 || _sel >= _cols * _rows) return;
    const char* lb = _labels[_sel];
    if (lb && lb[0] && _cb) _cb((uint8_t)_sel, lb, _user);
  }

  void draw(int16_t x, int16_t y, int16_t w, int16_t h, bool focused) {
    _w = w; _h = h;
    int16_t cw = w / _cols, ch = h / _rows;
    _lcd.setTextSize(1);
    for (uint8_t r = 0; r < _rows; r++)
      for (uint8_t c = 0; c < _cols; c++) {
        int idx = r * _cols + c; const char* lb = _labels[idx];
        int16_t bx = x + c * cw, by = y + r * ch;
        bool sel = focused && idx == _sel;
        if (!lb || !lb[0]) continue;                                 // blank cell: no button drawn
        if (sel) { _lcd.fillRoundRect(bx + 1, by + 1, cw - 2, ch - 2, 2, _fg); _lcd.setTextColor(_bg); }
        else { _lcd.drawRoundRect(bx + 1, by + 1, cw - 2, ch - 2, 2, _border); _lcd.setTextColor(_fg); }
        int16_t tw = _lcd.textWidth(lb), fh = _lcd.fontHeight();
        _lcd.setCursor(bx + (cw - tw) / 2, by + (ch - fh) / 2);
        _lcd.print(lb);
      }
  }

 private:
  static void drawThunk(WraithUI& ui, CasioST75256& lcd, uint8_t, int16_t x, int16_t y, int16_t w, int16_t h, bool focused, void* user) {
    (void)ui; (void)lcd; ((WraithButtonMatrix*)user)->draw(x, y, w, h, focused);
  }
  // keys and taps arrive here through WraithUI (EV_KEY: value = Key; EV_CLICK from a tap: value = x | (y << 8) inside the widget)
  static void eventThunk(uint8_t, uint8_t ev, int16_t v, void* user) { ((WraithButtonMatrix*)user)->onEvent(ev, v); }
  void onEvent(uint8_t ev, int16_t v) {
    if (ev == WraithUI::EV_KEY) { if (v == WraithUI::KEY_OK) press(); else moveKey((WraithUI::Key)v); }
    else if (ev == WraithUI::EV_CLICK && _w > 0 && _h > 0) {
      int px = (uint16_t)v & 0xFF, py = ((uint16_t)v >> 8) & 0xFF, c = px / (_w / _cols), r = py / (_h / _rows);
      if (c >= _cols) c = _cols - 1;
      if (r >= _rows) r = _rows - 1;
      _sel = r * _cols + c; press();
    }
  }
  WraithUI& _ui; CasioST75256& _lcd; const char* const* _labels; uint8_t _cols, _rows; int16_t _w = 0, _h = 0;
  uint8_t _id = WraithUI::NONE; int16_t _sel = 0; uint8_t _fg = 3, _bg = 0, _border = 1;
  PressCb _cb = nullptr; void* _user = nullptr;
};
