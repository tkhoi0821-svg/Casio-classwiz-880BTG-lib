// The IDF compat layer against a host model of the IDF drivers: the library draws, the SPI bytes are replayed into a model of the
// ST75256 RAM and compared with the framebuffer the library believes is on the panel.
#define private public
#include "Arduino.h"
#include "CasioST75256.h"
#include "WraithUI.h"
#undef private
#include "idf_mock/idf_mock.h"
#include "CasioFont_VI_15.h"
#include <string>
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
struct Panel {                                    // enough of the ST75256 to follow the library: page / column address + RAM write
  uint8_t ram[9][256] = {{0}}; int page = 0, c0 = 0, c1 = 255, col = 0; bool inCmd = false; uint8_t cmd = 0; int argn = 0; int bytes = 0, cmdBytes = 0;
  void feed(const std::vector<MockByte>& s) {
    for (auto& m : s) {
      if (m.cs) continue;                         // chip not selected: ignored
      bytes++;
      if (!m.a0) {                                // A0 low = command
        cmd = m.b; argn = 0; cmdBytes++; if (cmd == 0x5C) col = c0; continue;
      }
      if (cmd == 0x75) { if (argn == 0) page = m.b; argn++; }
      else if (cmd == 0x15) { if (argn == 0) c0 = col = m.b; else if (argn == 1) c1 = m.b; argn++; }
      else if (cmd == 0x5C) { if (page < 9 && col < 256) ram[page][col] = m.b; col++; }
    }
  }
};
int main() {
  g_pinA0 = 10; g_pinCS = 14;
  SPIClass spi(FSPI); CasioST75256 lcd(14, 10, 11, 12, 13, &spi);
  CHECK(lcd.begin(4000000)); CHECK(spi.ok()); CHECK(g_busInit == 1 && g_devAdd == 1 && g_clock == 4000000 && g_mode == 0);
  lcd.setBlockWrite(true);
  lcd.clear(); lcd.fillRect(10, 5, 60, 20, 3); lcd.drawCircle(100, 30, 20, 2); lcd.setCursor(5, 40); lcd.print("IDF 5.6 ok");
  g_spi.clear(); lcd.display(true);
  Panel p; p.feed(g_spi);
  CHECK(p.bytes > 1000);
  int diff = 0; for (int pg = 0; pg < 8; pg++) for (int c = 0; c < 192; c++) if (p.ram[pg][c + lcd._xOff] != lcd.fb[pg][c]) diff++;
  CHECK(diff == 0);
  CHECK(g_badDma == 0);
  CHECK(g_maxChunk > 1 && g_maxChunk <= 1024);                    // frame data goes through DMA-sized chunks, commands one byte at a time
  // partial update after a small change: only the changed columns are sent, the model stays equal
  lcd.fillRect(20, 10, 8, 8, 0); g_spi.clear(); lcd.display(); p.bytes = 0; p.feed(g_spi);
  CHECK(p.bytes > 0 && p.bytes < 400);
  diff = 0; for (int pg = 0; pg < 8; pg++) for (int c = 0; c < 192; c++) if (p.ram[pg][c + lcd._xOff] != lcd.fb[pg][c]) diff++;
  CHECK(diff == 0);
  // 1.6.0: the same through the background display task (FreeRTOS mock on std::thread)
  CHECK(lcd.setAsync(true)); lcd.fillRect(30, 12, 10, 10, 0); g_spi.clear(); lcd.display(); lcd.waitDisplay(); p.bytes = 0; p.feed(g_spi);
  CHECK(p.bytes > 0 && p.bytes < 400);
  diff = 0; for (int pg = 0; pg < 8; pg++) for (int c = 0; c < 192; c++) if (p.ram[pg][c + lcd._xOff] != lcd.fb[pg][c]) diff++;
  CHECK(diff == 0); CHECK(g_badDma == 0);
  lcd.setAsync(false); CHECK(!lcd.asyncEnabled());
  // Print / Serial
  CHECK(Serial.printf("%d-%s", 42, "x") == 4); Serial.println(); Serial.println(7u); Serial.print(3.14159, 3); Serial.println(-12); Serial.print(255, 16); Serial.println();
  CHECK(Serial.available() == 0);
  // millis / delay
  unsigned long t0 = millis(); delay(5); delay(30); CHECK(millis() >= t0); CHECK(g_delayUs >= 5000);
  // the same drawing with WraithUI 3 and a Vietnamese font
  lcd.addUFont(&UFONT_VI_15);
  WraithUI ui(lcd); ui.statusbar(true); ui.setClock(9, 41); uint8_t in = ui.input(0, 4, 4, 180); ui.setTelex(true); ui.focus(in);
  for (const char* s = "Vieejt Nam"; *s; s++) { char b[2] = {*s, 0}; ui.typeChar(b); }
  CHECK(std::string(ui.text(in)) == "Việt Nam"); g_spi.clear(); ui.update(1000); p.bytes = 0; p.feed(g_spi); CHECK(p.bytes > 0);
  diff = 0; for (int pg = 0; pg < 8; pg++) for (int c = 0; c < 192; c++) if (p.ram[pg][c + lcd._xOff] != lcd.fb[pg][c]) diff++;
  CHECK(diff == 0);
  // random / constrain / pgm_read
  for (int i = 0; i < 100; i++) { long r = random(10); CHECK(r >= 0 && r < 10); long q = random(5, 8); CHECK(q >= 5 && q < 8); }
  CHECK(constrain(15, 0, 10) == 10 && sq(3) == 9); static const uint8_t T[] = {7, 9}; CHECK(pgm_read_byte(&T[1]) == 9);
  printf(fails ? "IDFSHIM %d FAILED\n" : "IDFSHIM OK\n", fails);
  return fails;
}
