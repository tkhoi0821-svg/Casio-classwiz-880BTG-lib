#include <Arduino.h>
#include <SPI.h>
int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI; uint8_t SPIClass::transfer(uint8_t) { return 0; } void csEdge(int) {}
#include "WraithUI.h"
#include "WraithButtonMatrix.h"
int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static const char* LABELS[] = {"7","8","9","/", "4","5","6","*", "1","2","3","-", "0",".","=","+"};
static int lastIdx = -1; static char lastLabel[8];
static void onPress(uint8_t idx, const char* label, void*) { lastIdx = idx; strncpy(lastLabel, label, 7); }
int main() {
  SPIClass sp; CasioST75256 lcd(14,10,11,12,13,&sp); lcd.begin();
  WraithUI ui(lcd);
  WraithButtonMatrix mat(ui, lcd, LABELS, 4, 4);
  uint8_t id = mat.create(0, 0, 0, 160, 60);
  mat.onPress(onPress);
  CHECK(id != WraithUI::NONE);
  ui.update(1000);
  // navigation
  CHECK(mat.selected() == 0);
  mat.moveKey(WraithUI::KEY_RIGHT); CHECK(mat.selected() == 1);
  mat.moveKey(WraithUI::KEY_DOWN); CHECK(mat.selected() == 5);
  mat.moveKey(WraithUI::KEY_LEFT); CHECK(mat.selected() == 4);
  mat.moveKey(WraithUI::KEY_UP); CHECK(mat.selected() == 0);
  mat.moveKey(WraithUI::KEY_LEFT); CHECK(mat.selected() == 3);        // wraps
  mat.setSelected(10); mat.press(); CHECK(lastIdx == 10 && strcmp(lastLabel, "3") == 0);
  // drawing: something visible, no crash
  lcd.clear(); ui.draw();
  int ink=0; for(int y=0;y<63;y++)for(int x=0;x<192;x++) if(lcd.getPixel(x,y)) ink++;
  CHECK(ink > 100);
  // WraithUI focus routes clicks to this widget (custom focusable=true)
  CHECK(ui.focused() == id);
  printf(fails ? "BM %d FAILED\n" : "BM OK\n", fails); return fails;
}
