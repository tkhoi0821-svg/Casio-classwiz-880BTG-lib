// WraithIcons (new in 1.7.0): a virtual list of 3000 rows with icons, plus a smooth gauge. By GrayKazu.
//   * vlist(): rows are not stored, the callback builds the text of a row when it is drawn
//   * SYM_* icons inside the row text (symbol font added as a fallback font)
//   * setSmoothShapes(): round widgets with soft edges (default on for the ESP32-P4 profile)
// Keys from the Serial monitor: w/s = up/down (hold for a second to scroll faster), e = OK. Replace readKey() with your buttons.
#include <CasioST75256.h>
#include <WraithUI.h>
#include <CasioFont_VI.h>
#include <CasioFont_SYM_15.h>
#include <CasioSymbols.h>

SPIClass lcdSpi(FSPI);
CasioST75256 lcd(14, 10, 11, 12, 13, &lcdSpi);
WraithUI ui(lcd);
uint8_t idList, idInfo, idGauge;

// the row texts: nothing is kept per row, so 3000 rows cost no RAM
const char* rowText(uint16_t i, void*, char* buf, uint8_t cap) {
  static const char* ICON[] = {SYM_WIFI, SYM_BLUETOOTH, SYM_BELL, SYM_MAIL, SYM_CLOCK, SYM_FOLDER};
  snprintf(buf, cap, "%s  Muc %u", ICON[i % 6], (unsigned)(i + 1));
  return buf;
}

void onEvent(uint8_t id, int16_t v) {
  if (id == idList) { static char msg[24]; snprintf(msg, sizeof(msg), "Chon muc %d", v + 1); ui.setText(idInfo, msg); }
}

int readKey() {
  if (!Serial.available()) return -1;
  switch (Serial.read()) { case 'w': return WraithUI::KEY_UP; case 's': return WraithUI::KEY_DOWN; case 'e': return WraithUI::KEY_OK; }
  return -1;
}

void setup() {
  Serial.begin(115200);
  lcd.begin();
  lcd.setAsync(true);                       // overlap drawing and SPI where the build supports it
  ui.addFallbackFont(&UFONT_SYM_15);        // lets row text carry SYM_ icons
  ui.onEvent(onEvent);
  idList = ui.vlist(0, 2, 2, 116, 59, 3000, rowText);
  idInfo = ui.label(0, 124, 2, 66, "Chon muc 1");
  idGauge = ui.gauge(0, 158, 54, 30, 0, 3000, 0);
  ui.setSmoothShapes(true);                 // on by default only in the full profile
}

void loop() {
  int k = readKey();
  if (k >= 0) { ui.key((WraithUI::Key)k); ui.setValue(idGauge, ui.value(idList)); }
  ui.update(millis());
  lcd.display();
}
