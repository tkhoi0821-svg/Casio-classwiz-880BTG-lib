// WraithUI 4 (1.7.0): virtual list
#include <Arduino.h>
#include <SPI.h>
#include "WraithUI.h"
#include "CasioFont_SYM_15.h"
#include "CasioSymbols.h"
int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI; void csEdge(int) {} uint8_t SPIClass::transfer(uint8_t) { return 0; }
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static uint8_t lastId = 255; static int16_t lastVal = -1; static int events = 0;
static void h(uint8_t id, int16_t v) { lastId = id; lastVal = v; events++; }
static int calls = 0; static int minIdx = 99999, maxIdx = -1; static uint16_t total = 5000;
static const char* row(uint16_t i, void*, char* buf, uint8_t cap) { calls++; if ((int)i < minIdx) minIdx = i; if ((int)i > maxIdx) maxIdx = i; snprintf(buf, cap, "Row %u", i); return buf; }
static const char* iconRow(uint16_t i, void*, char* buf, uint8_t cap) { snprintf(buf, cap, "%s Wi-Fi %u", i & 1 ? SYM_WIFI : SYM_BLUETOOTH, i); return buf; }
static int ink(CasioST75256& l, int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += l.getPixel(x, y) != 0; return n; }
int main() {
  SPIClass sp; CasioST75256 lcd(14, 10, 11, 12, 13, &sp); lcd.begin(); WraithUI ui(lcd); ui.onEvent(h);
  uint8_t v = ui.vlist(0, 4, 4, 100, 50, 5000, row);
  CHECK(v != WraithUI::NONE); CHECK(ui.count(v) == 5000); CHECK(ui.value(v) == 0);
  ui.update(1000);
  // only the visible rows are asked for
  CHECK(calls > 0 && calls <= 12 && minIdx == 0 && maxIdx <= 8);
  CHECK(ink(lcd, 4, 4, 104, 54) > 100);
  // keys, click with the row index
  for (int i = 0; i < 3; i++) ui.key(WraithUI::KEY_DOWN);
  CHECK(ui.value(v) == 3); ui.key(WraithUI::KEY_OK); CHECK(lastId == v && lastVal == 3);
  // far selection: view follows, callback only sees rows near it
  calls = 0; minIdx = 99999; maxIdx = -1; ui.setValue(v, 4999); ui.update(1100);
  CHECK(ui.value(v) == 4999 && minIdx >= 4990 && maxIdx == 4999 && calls <= 12);
  ui.key(WraithUI::KEY_DOWN); CHECK(ui.value(v) == 4999);                  // stops at the end like list()
  ui.key(WraithUI::KEY_UP); CHECK(ui.value(v) == 4998);
  ui.setValue(v, 20000); CHECK(ui.value(v) == 4999); ui.setValue(v, -5); CHECK(ui.value(v) == 0);
  // scrollToRow
  ui.scrollToRow(v, 2500); CHECK(ui.value(v) == 0); calls = 0; minIdx = 99999; maxIdx = -1; ui.update(1200); CHECK(minIdx > 2490 && maxIdx < 2510);
  ui.scrollToRow(v, 3000, true); CHECK(ui.value(v) == 3000); ui.scrollToRow(v, 60000, true); CHECK(ui.value(v) == 4999);
  // setCount shrinks: selection and view stay valid
  ui.setValue(v, 4000); ui.setCount(v, 10); CHECK(ui.count(v) == 10 && ui.value(v) == 9);
  calls = 0; minIdx = 99999; maxIdx = -1; ui.update(1300); CHECK(maxIdx <= 9 && minIdx >= 0);
  ui.setCount(v, 0); CHECK(ui.value(v) == 0); ui.update(1400); ui.key(WraithUI::KEY_DOWN); ui.key(WraithUI::KEY_OK);   // empty list: nothing breaks
  ui.setCount(v, 40000); CHECK(ui.count(v) == 32767);
  ui.setCount(v, 300); ui.setValue(v, 0);
  // touch: click a row, drag to scroll
  ui.pointerDown(20, 4 + 1 + 9 * 2 + 3); ui.pointerUp(20, 4 + 1 + 9 * 2 + 3); CHECK(ui.value(v) >= 1);
  // long press: faster after a second
  ui.setValue(v, 0); ui.keyDown(WraithUI::KEY_DOWN); uint32_t t = 2000; ui.update(t); int a = 0;
  for (; t < 2900; t += 30) ui.update(t); a = ui.value(v);
  for (; t < 4500; t += 30) ui.update(t);
  int b = ui.value(v); ui.keyUp(WraithUI::KEY_DOWN);
  printf("after 0.9 s held: row %d, after 2.5 s: row %d\n", a, b);
  CHECK(a > 3 && b > a + 15);
  // refresh redraws, setItems ignored, other widgets keep working
  ui.refresh(v); ui.update(t + 100); static const char* it[] = {"a", "b"}; ui.setItems(v, it, 2); CHECK(ui.count(v) == 300);
  // slots: pool is limited, remove frees
  uint8_t ids[WRAITH_MAX_VLISTS + 2]; int made = 0; ids[made++] = v;
  for (int i = 0; i < WRAITH_MAX_VLISTS + 1; i++) { uint8_t x = ui.vlist(0, 0, 0, 20, 20, 5, row); if (x != WraithUI::NONE) ids[made++] = x; }
  CHECK(made == WRAITH_MAX_VLISTS);
  ui.remove(ids[1]); CHECK(ui.vlist(0, 0, 0, 20, 20, 5, row) != WraithUI::NONE);
  CHECK(ui.vlist(0, 0, 0, 20, 20, 5, nullptr) == WraithUI::NONE);
  // icons in rows through a fallback font
  WraithUI u2(lcd); uint8_t w2 = u2.vlist(0, 0, 0, 120, 40, 6, iconRow); (void)w2;
  u2.addFallbackFont(&UFONT_SYM_15); lcd.clear(); u2.update(100);
  int left = ink(lcd, 3, 1, 15, 38);
  printf("ink in the icon column: %d\n", left); CHECK(left > 40);
  // smooth shapes: round widgets get gray edges, plain ones do not
  { WraithUI u3(lcd); u3.gauge(0, 40, 50, 30, 0, 100, 60); u3.arc(0, 100, 10, 40, 0, 100, 50, false); u3.led(0, 150, 20, 12, 3);
    int g[2];
    for (int on = 0; on < 2; on++) { u3.setSmoothShapes(on); lcd.clear(); u3.update(10 + on * 100); g[on] = 0;
      for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) { int p = lcd.getPixel(x, y); g[on] += p == 1 || p == 2; } }
    printf("gray pixels: shapes plain %d, smooth %d\n", g[0], g[1]);
    CHECK(g[1] > g[0] + 20);   // the plain theme already uses a gray track, so compare, do not expect zero
    u3.setSmoothShapes(CASIO_DEFAULT_SMOOTH); }
  // badge / chip: pills sized to their text
  { WraithUI u4(lcd); uint8_t b = u4.badge(0, 10, 10, "NEW"), c = u4.chip(0, 60, 10, "Wi-Fi"), c2 = u4.chip(0, 110, 10, "On", true);
    lcd.clear(); u4.update(10);
    int fh = lcd.fontHeight(); (void)fh;
    CHECK(lcd.getPixel(10 + 4, 10 + 5) == 3 || lcd.getPixel(10 + 2, 10 + 5) == 3);           // the badge body is filled
    int wb = 0; while (wb < 60 && lcd.getPixel(10 + wb, 10 + 5) != 0 && wb < 40) wb++;
    int inkBadge = ink(lcd, 8, 8, 50, 24), inkChip = ink(lcd, 58, 8, 105, 24), inkSel = ink(lcd, 108, 8, 150, 24);
    printf("pill ink: badge %d, chip %d, selected chip %d\n", inkBadge, inkChip, inkSel);
    CHECK(inkBadge > 60 && inkChip > 40 && inkSel > inkChip);                                  // filled pills carry more ink than the outline
    u4.setValue(c, 1); lcd.clear(); u4.update(20); CHECK(ink(lcd, 58, 8, 105, 24) > inkChip);   // selecting fills the chip
    u4.setText(b, "NEW MESSAGES"); lcd.clear(); u4.update(30); CHECK(ink(lcd, 8, 8, 100, 24) > inkBadge);   // longer text, wider pill
    u4.addFallbackFont(&UFONT_SYM_15); uint8_t ib = u4.badge(0, 10, 40, SYM_BELL " 3"); (void)ib; lcd.clear(); u4.update(40); CHECK(ink(lcd, 8, 38, 60, 56) > 60); }
  if (fails) { printf("WRAITH5 %d FAILED\n", fails); return 1; }
  printf("WRAITH5 OK\n"); return 0;
}
