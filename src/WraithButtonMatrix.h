// WraithButtonMatrix v0.1 - a custom-drawn, key-navigable button grid for WraithUI (e.g. a calculator keypad).
// Built on top of WraithUI::custom(), so it needs no changes to WraithUI itself.   Author: GrayKazu
//
//   static const char* LABELS[] = {"7","8","9","/", "4","5","6","*", "1","2","3","-", "0",".","=","+"};
//   WraithButtonMatrix mat(ui, lcd, LABELS, 4, 4);
//   uint8_t id = mat.create(screen, x, y, w, h);
//   ui.on(id, [](uint8_t, uint8_t ev, int16_t v, void* user) {
//     if (ev == WraithUI::EV_CLICK) ((WraithButtonMatrix*)user)->onPress(v);   // v = button index into the labels array
//   }, &mat);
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
    (void)ui; ((WraithButtonMatrix*)user)->draw(x, y, w, h, focused);
  }
  WraithUI& _ui; CasioST75256& _lcd; const char* const* _labels; uint8_t _cols, _rows;
  uint8_t _id = WraithUI::NONE; int16_t _sel = 0; uint8_t _fg = 3, _bg = 0, _border = 1;
  PressCb _cb = nullptr; void* _user = nullptr;
};
