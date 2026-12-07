// 1.7.0: every SYM_* string is valid UTF-8 for its code point, exists in all three symbol fonts, and has ink; glyph table is sorted and dense.
#include <Arduino.h>
#include <SPI.h>
#include "CasioST75256.h"
#include "CasioFont_SYM_15.h"
#include "CasioFont_SYM_16.h"
#include "CasioFont_SYM_26.h"
#include "CasioSymbols.h"
#ifndef pgm_read_word
#define pgm_read_word(p) (*(const uint16_t*)(p))
#endif
int g_a0, PIN_A0, PIN_CS; SPIClass SPI; void csEdge(int) {} uint8_t SPIClass::transfer(uint8_t) { return 0; }
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static const char* ALL[] = {
#define X(name) SYM_##name,
#include "symbols_list.inc"
#undef X
};
static uint32_t dec(const char* s) { return ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); }
static const UFont* F[3] = {&UFONT_SYM_15, &UFONT_SYM_16, &UFONT_SYM_26};
int main() {
  int n = sizeof(ALL) / sizeof(ALL[0]);
  CHECK(n >= 120);
  for (int f = 0; f < 3; f++) {
    CHECK(F[f]->count == n);
    for (int i = 0; i < n; i++) {
      CHECK(strlen(ALL[i]) == 3 && ((uint8_t)ALL[i][0] == 0xEE || (uint8_t)ALL[i][0] == 0xEF));
      uint32_t cp = dec(ALL[i]); CHECK(cp >= 0xE000 && cp <= 0xF8FF);
      const UGlyph* g = &F[f]->glyphs[i]; CHECK(pgm_read_word(&g->cp) == cp);
      if (i) CHECK(pgm_read_word(&F[f]->glyphs[i - 1].cp) < cp);
      int w = pgm_read_byte(&g->w), bpr = (w + 3) / 4, off = pgm_read_word(&g->off), ink = 0;
      for (int k = 0; k < bpr * F[f]->height; k++) ink += pgm_read_byte(&F[f]->bitmap[off + k]) != 0;
      CHECK(ink > 0);
    }
  }
  // draw a few through the text path
  SPIClass sp; CasioST75256 lcd(14, 10, 11, 12, 13, &sp); lcd.begin();
  CHECK(lcd.addUFont(&UFONT_SYM_15)); lcd.clear(); lcd.setCursor(0, 0); lcd.print(SYM_WIFI SYM_DATABASE SYM_CALCULATOR SYM_BACK);
  int ink = 0; for (int y = 0; y < 16; y++) for (int x = 0; x < 80; x++) ink += lcd.getPixel(x, y) != 0; CHECK(ink > 100);
  if (fails) { printf("SYMBOLS %d FAILED\n", fails); return 1; }
  printf("SYMBOLS OK (%d icons)\n", n); return 0;
}
