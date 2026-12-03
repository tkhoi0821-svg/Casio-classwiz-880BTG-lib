// Natural-display scientific calculator (GrayKazu): CasioMath (parser + exact results) + CasioCalc (history, Ans, S<>D)
// + WraithButtonMatrix (on-screen keypad) on the 192x63 LCD. Keys from the Serial monitor: w/s/a/d move, e = OK/press,
// and typing a character sends it straight to the calculator line (digits, + - * / ^ ( ) . and 's' for sin( etc. are
// easiest from the physical keypad; use the on-screen matrix to try the full key set).
#include <CasioST75256.h>
#include <CasioCalc.h>
#include <WraithUI.h>
#include <WraithButtonMatrix.h>

SPIClass lcdSpi(FSPI);
CasioST75256 lcd(14, 10, 11, 12, 13, &lcdSpi);
CasioCalc calc(lcd, 0, 0, 192, 44);                 // top area: history + current line
WraithUI ui(lcd);
WraithButtonMatrix* mat;

// 5x4 keypad: shift/mode row, digits, operators, Enter
static const char* KEYS[] = {
  "sin(", "cos(", "tan(", "sqrt(", "^",
  "7",    "8",    "9",    "(",     ")",
  "4",    "5",    "6",    "*",     "/",
  "1",    "2",    "3",    "+",     "-",
  "S<>D", "0",    ".",    "Ans",   "="
};

void onKey(uint8_t, const char* label, void*) {
  if (strcmp(label, "=") == 0) { calc.enter(); }
  else if (strcmp(label, "S<>D") == 0) { calc.toggleExact(); }
  else { calc.typeChar(label); }
}

void setup() {
  Serial.begin(115200);
  lcd.begin(4000000); lcd.setBlockWrite(true);
  mat = new WraithButtonMatrix(ui, lcd, KEYS, 5, 5);
  mat->create(0, 0, 44, 192, 19);                   // keypad along the bottom (19 px: small but still tappable)
  mat->onPress(onKey);
}

void loop() {
  while (Serial.available()) {
    int c = Serial.read();
    switch (c) {
      case 'w': mat->moveKey(WraithUI::KEY_UP); break;
      case 's': mat->moveKey(WraithUI::KEY_DOWN); break;
      case 'a': mat->moveKey(WraithUI::KEY_LEFT); break;
      case 'd': mat->moveKey(WraithUI::KEY_RIGHT); break;
      case 'e': mat->press(); break;
      case 8: case 127: calc.backspace(); break;
      case '\r': case '\n': break;
      default: { char s[2] = {(char)c, 0}; calc.typeChar(s); break; }
    }
  }
  lcd.clear();
  calc.draw();                                      // history + current input, top 44 px
  mat->draw(0, 44, 192, 19, true);                   // keypad, bottom 19 px
  lcd.display();
}
