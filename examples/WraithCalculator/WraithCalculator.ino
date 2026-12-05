// WraithCalc (GrayKazu): a Casio-style natural-display calculator inside WraithUI. The expression is evaluated while you type.
// Serial monitor: digits and + - * / ^ ( ) . are typed, = (or Enter) is OK, c = clear, r = sqrt(, p = pi, x = exact / decimal,
// m = Ans, backspace = delete.
#include <CasioST75256.h>
#include <WraithUI.h>
#include <WraithMath.h>

SPIClass lcdSpi(FSPI);
CasioST75256 lcd(14, 10, 11, 12, 13, &lcdSpi);
WraithUI ui(lcd);
WraithCalc calc(ui);

void onResult(double v, bool exact, void*) {
  char b[40]; snprintf(b, sizeof(b), "= %.10g (%s)", v, exact ? "exact" : "approx"); Serial.println(b);
}

void setup() {
  Serial.begin(115200);
  lcd.begin(4000000); lcd.setBlockWrite(true);
  calc.begin(0, 0, 0, 192, 63);                    // the editor on top, the natural display below it
  calc.onResult(onResult);
  calc.insert("1/3+1/6");                          // try it: shows 1/2
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '=' || c == '\n') ui.key(WraithUI::KEY_OK);
    else if (c == 'c') calc.ac();
    else if (c == 'r') calc.insert("sqrt(");
    else if (c == 'p') calc.insert("pi");
    else if (c == 'm') calc.insert("Ans");
    else if (c == 'x') calc.toggleExact();
    else if (c == 8 || c == 127) calc.del();
    else if ((c >= '0' && c <= '9') || strchr("+-*/^().", c)) { char s[2] = {c, 0}; calc.insert(s); }
  }
  ui.update(millis());
}
