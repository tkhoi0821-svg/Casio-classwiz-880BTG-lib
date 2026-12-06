#include <Arduino.h>
#include <SPI.h>
int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI; uint8_t SPIClass::transfer(uint8_t) { return 0; } void csEdge(int) {}
#include "CasioCalc.h"
int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
int main() {
  SPIClass sp; CasioST75256 lcd(14,10,11,12,13,&sp); lcd.begin();
  CasioCalc calc(lcd, 0, 0, 192, 63);
  // editing
  CHECK(calc.typeChar("1") && calc.typeChar("+") && calc.typeChar("2"));
  CHECK(strcmp(calc.line(), "1+2") == 0 && calc.cursor() == 3);
  calc.moveCursor(-1); calc.moveCursor(-1); CHECK(calc.cursor() == 1);
  CHECK(calc.typeChar("9")); CHECK(strcmp(calc.line(), "19+2") == 0 && calc.cursor() == 2);
  CHECK(calc.backspace()); CHECK(strcmp(calc.line(), "1+2") == 0 && calc.cursor() == 1);
  calc.clearLine(); CHECK(strlen(calc.line()) == 0 && calc.cursor() == 0);
  // enter / history / Ans
  calc.typeChar("3"); calc.typeChar("+"); calc.typeChar("4");
  CasioMath::Status st = calc.enter();
  CHECK(st == CasioMath::OK && strlen(calc.line()) == 0 && calc.historyCount() == 1);
  CHECK(strcmp(calc.historyInput(0), "3+4") == 0);
  CHECK(calc.math().ans() == 7);
  calc.typeChar("Ans"); calc.typeChar("*"); calc.typeChar("2"); calc.enter();
  CHECK(calc.math().ans() == 14 && calc.historyCount() == 2);
  // error entry still recorded
  calc.typeChar("1"); calc.typeChar("/"); calc.typeChar("0"); st = calc.enter();
  CHECK(st == CasioMath::MATH_ERROR && calc.historyCount() == 3);
  // history ring: more than MAX_HISTORY entries drops the oldest
  for (int i = 0; i < CasioCalc::MAX_HISTORY + 3; i++) { char b[16]; snprintf(b, sizeof(b), "%d", i + 1); calc.typeChar(b); calc.enter(); }
  CHECK(calc.historyCount() == CasioCalc::MAX_HISTORY);
  // S<>D toggle
  CHECK(calc.exact()); calc.toggleExact(); CHECK(!calc.exact()); calc.setExact(true); CHECK(calc.exact());
  // angle passthrough
  calc.setAngle(CasioMath::RAD); CHECK(calc.angle() == CasioMath::RAD);
  // draw: no crash, something is drawn, within the region only
  calc.clearHistory();
  calc.typeChar("1"); calc.typeChar("/"); calc.typeChar("2"); calc.typeChar("+"); calc.typeChar("3");
  lcd.clear(); calc.draw(); int ink=0; for(int y=0;y<63;y++)for(int x=0;x<192;x++) if(lcd.getPixel(x,y)) ink++;
  CHECK(ink > 20);
  calc.enter(); calc.typeChar("5"); calc.typeChar("*"); calc.typeChar("5"); calc.enter();
  calc.typeChar("Ans"); lcd.clear(); calc.draw();                               // history + current line, no crash
  ink=0; for(int y=0;y<63;y++)for(int x=0;x<192;x++) if(lcd.getPixel(x,y)) ink++;
  CHECK(ink > 50);
  // region clipping: nothing drawn outside a sub-region
  CasioCalc c2(lcd, 10, 10, 80, 40);
  c2.typeChar("1"); c2.typeChar("2"); c2.typeChar("3"); c2.enter();
  c2.typeChar("4"); c2.typeChar("5");
  lcd.clear(); lcd.fillRect(0,0,192,63,1); c2.draw();
  bool leaked = false; for(int y=0;y<63;y++)for(int x=0;x<192;x++) { bool inside = x>=10&&x<90&&y>=10&&y<50; if(!inside && lcd.getPixel(x,y)!=1) leaked=true; }
  CHECK(!leaked);
  // scrollBack doesn't crash with empty history
  CasioCalc c3(lcd); c3.scrollBack(5); c3.scrollBack(-5); CHECK(true);
  printf(fails ? "CALC %d FAILED\n" : "CALC OK\n", fails); return fails;
}
