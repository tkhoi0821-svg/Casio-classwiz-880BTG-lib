// WraithCalc: the editor, live evaluation, Ans, the natural display
#include <string>
#include <Arduino.h>
#include <SPI.h>
#include "WraithMath.h"
#include "CasioCalc.h"
int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI; uint8_t SPIClass::transfer(uint8_t) { return 0; } void csEdge(int) {}
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static CasioST75256* L;
static int ink(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if (L->getPixel(x, y) != 0) n++; return n; }
static double got = -1; static bool gotExact = false; static int calls = 0;
static void onRes(double v, bool e, void*) { got = v; gotExact = e; calls++; }
int main() {
  SPIClass sp; CasioST75256 lcd(14, 10, 11, 12, 13, &sp); lcd.begin(); L = &lcd;
  WraithUI ui(lcd); WraithCalc calc(ui); calc.onResult(onRes);
  uint8_t in = calc.begin(0, 0, 0, 192, 63); CHECK(in != WraithUI::NONE && calc.view() != WraithUI::NONE);
  calc.insert("1/3+1/6"); CHECK(calc.status() == CasioMath::OK && calc.hasResult() && calc.math().value() > 0.499 && calc.math().value() < 0.501);
  ui.draw(); CHECK(ink(0, 15, 192, 63) > 20);                                           // natural display shows something below the editor
  calc.insert("+"); CHECK(calc.status() != CasioMath::OK && calc.hasResult()); ui.draw();    // unfinished: the last good result stays
  calc.insert("1"); CHECK(calc.status() == CasioMath::OK && calc.math().value() > 1.49 && calc.math().value() < 1.51);
  ui.key(WraithUI::KEY_OK); CHECK(calls == 1 && got > 1.49 && got < 1.51);
  calc.ac(); CHECK(!calc.hasResult()); calc.insert("Ans*2"); CHECK(calc.status() == CasioMath::OK && calc.math().value() > 2.99 && calc.math().value() < 3.01);
  calc.ac(); calc.insert("2^3"); CHECK(calc.math().value() == 8); calc.insert("/0"); CHECK(calc.status() == CasioMath::MATH_ERROR); CHECK(!calc.commit()); ui.draw(); CHECK(ink(0, 15, 192, 63) > 10);
  calc.ac(); calc.insert("sqrt(16)+"); CHECK(calc.status() == CasioMath::SYNTAX_ERROR); CHECK(!calc.commit()); ui.draw();
  calc.ac(); calc.insert("sin(30)"); CHECK(calc.math().value() > 0.49 && calc.math().value() < 0.51); calc.setAngle(CasioMath::RAD); CHECK(calc.math().value() < 0);
  calc.toggleExact(); ui.draw();
  // Telex must not touch maths: it is off here, and typing letters works for function names
  calc.ac(); calc.insert("cos(0)"); CHECK(calc.math().value() == 1);
  // ===== CasioCalc: line editing, history, Ans, exact / decimal, drawing =====
  { lcd.clear(); CasioCalc c(lcd);
    CHECK(c.typeChar("1") && c.typeChar("/") && c.typeChar("3") && c.typeChar("+") && c.typeChar("1") && c.typeChar("/") && c.typeChar("6")); CHECK(!strcmp(c.line(), "1/3+1/6") && c.cursor() == 7);
    CHECK(c.preview() == CasioMath::OK); c.moveCursor(-1); c.moveCursor(-1); CHECK(c.cursor() == 5); c.typeChar("2"); CHECK(!strcmp(c.line(), "1/3+12/6")); c.backspace(); CHECK(!strcmp(c.line(), "1/3+1/6"));
    c.moveCursor(1); lcd.clear(); c.draw(); lcd.display(); CHECK(ink(0, 0, 192, 63) > 20);
    CHECK(c.enter() == CasioMath::OK); CHECK(c.historyCount() == 1 && !strcmp(c.historyInput(0), "1/3+1/6") && c.line()[0] == 0); CHECK(c.math().ans() > 0.499 && c.math().ans() < 0.501);
    c.typeChar("A"); c.typeChar("n"); c.typeChar("s"); c.typeChar("*"); c.typeChar("4"); CHECK(c.enter() == CasioMath::OK && c.math().ans() > 1.99 && c.math().ans() < 2.01);
    c.typeChar("1"); c.typeChar("/"); c.typeChar("0"); CHECK(c.enter() == CasioMath::MATH_ERROR); c.typeChar("2"); c.typeChar("+"); CHECK(c.enter() == CasioMath::SYNTAX_ERROR); CHECK(c.historyCount() == 4);
    lcd.clear(); c.draw(); CHECK(ink(0, 0, 192, 63) > 40); c.scrollBack(2); c.draw(); c.scrollBack(-9); c.toggleExact(); CHECK(!c.exact()); c.draw();
    for (int i = 0; i < 12; i++) { c.typeChar("7"); c.enter(); } CHECK(c.historyCount() == CasioCalc::MAX_HISTORY);                     // the history ring drops the oldest
    for (int i = 0; i < 200; i++) c.typeChar("9"); CHECK(strlen(c.line()) == CasioCalc::LINE_CAP); CHECK(!c.typeChar("9"));                     // the line is capped
    c.clearLine(); CHECK(c.line()[0] == 0 && !c.backspace()); c.typeChar("\xCF\x80"); c.moveCursor(-1); CHECK(c.cursor() == 0); c.moveCursor(1); CHECK(c.cursor() == 2); c.draw();   // UTF-8 safe
    c.setRegion(0, 0, 100, 40); c.draw(); c.setAngle(CasioMath::RAD); CHECK(c.angle() == CasioMath::RAD);
  }
  printf(fails ? "WCALC %d FAILED\n" : "WCALC OK\n", fails);
  return fails;
}
