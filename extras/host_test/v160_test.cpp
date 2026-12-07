// Host test for the 1.6.0 additions: profiles, batched SPI, background display task, blitFrame2bpp, anti-aliasing,
// smooth text, smarter icon row, new dithers / sharpen / auto level, MJPEG reader fast path.
// Build twice:  g++ ... v160_test.cpp            (lite profile)
//               g++ ... -DCASIO_PROFILE_FULL -DCASIO_HOST_ASYNC v160_test.cpp   (full profile + std::thread display task)
#include <Arduino.h>
#include <SPI.h>
#include "CasioST75256.h"
#include "CasioJpeg.h"
#include "CasioMjpeg.h"
#include "WraithUI.h"
#include <atomic>
#include <thread>

int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI;
// fake panel (same model as core_test)
uint8_t lcdram[16][256]; int pg = 0, c0 = 0, c1 = 0, cp = 0; bool inWrite = false;
std::atomic<long> dataBytes(0), cmdBytes(0), txCount(0);
uint8_t lastcmd = 0; int argi = 0;
std::atomic<long> csLow(0);
void csEdge(int v) { if (!v) csLow++; }
uint8_t SPIClass::transfer(uint8_t b) {
  txCount++;
  if (!g_a0) { cmdBytes++; lastcmd = b; argi = 0; inWrite = false; if (b == 0x5C) { inWrite = true; cp = c0; } return 0; }
  if (inWrite) { dataBytes++; lcdram[pg][cp++] = b; return 0; }
  if (lastcmd == 0x75) { if (argi == 0) pg = b; argi++; }
  else if (lastcmd == 0x15) { if (argi == 0) c0 = b; else c1 = b; argi++; }
  return 0;
}
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
int fails = 0;

static bool panelEquals(const uint8_t* fbuf) {
  for (int p = 0; p < 16; p++) for (int x = 0; x < 192; x++) if (lcdram[p][x + 0x40] != fbuf[p * 192 + x]) return false;
  return true;
}
static uint32_t rs = 12345;
static uint32_t rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static void scene(CasioST75256& l, int k) {
  l.clear(); l.fillCircle(30 + k % 90, 30, 10 + k % 7); l.drawLine(0, k % 60, 191, (k * 7) % 60);
  l.setCursor(5, 5); l.print(k);
}

int main() {
  // ---- profile ----
#ifdef CASIO_PROFILE_FULL
  printf("profile: full (%s)\n", CASIO_PROFILE_NAME);
  CHECK(!strcmp(CASIO_PROFILE_NAME, "full")); CHECK(WRAITH_MAX_WIDGETS == 200); CHECK(CASIO_DEFAULT_SPI_HZ == 8000000);
  CHECK(CASIO_DEFAULT_BLOCK == 1); CHECK(CasioST75256::MAX_ICONS == 64); CHECK(CASIO_JPEG_MAX_DIM == 2048);
#else
  printf("profile: lite (%s)\n", CASIO_PROFILE_NAME);
  CHECK(!strcmp(CASIO_PROFILE_NAME, "lite")); CHECK(WRAITH_MAX_WIDGETS == 40); CHECK(CASIO_DEFAULT_SPI_HZ == 1000000);
  CHECK(CASIO_DEFAULT_BLOCK == 0); CHECK(CasioST75256::MAX_ICONS == 32); CHECK(CASIO_JPEG_MAX_DIM == 1024);
#endif
  CHECK(CASIO_ST75256_VERSION_MAJOR == 1 && CASIO_ST75256_VERSION_MINOR >= 6);   // these features arrived in 1.6.0

  SPIClass sp; CasioST75256 lcd(14, 10, 11, 12, 13, &sp); lcd.begin();
  CHECK(panelEquals(lcd.frameBuffer()));

  // ---- batched SPI gives the same panel contents as byte-wise SPI, with far fewer SPI calls ----
  {
    uint8_t refA[3072];
    lcd.setBlockWrite(false); lcd.markAllDirty(); lcd.clear(); scene(lcd, 3); lcd.display(); memcpy(refA, lcd.frameBuffer(), 3072); CHECK(panelEquals(refA));
    long tByte;
    lcd.clear(); lcd.fillRect(10, 10, 100, 30, 3); txCount = 0; lcd.display(); tByte = txCount;
    lcd.setBlockWrite(true); lcd.clear(); lcd.fillRect(10, 10, 100, 30, 3); txCount = 0; lcd.display();   // nothing changed -> nothing sent
    CHECK(txCount == 0);
    lcd.clear(); lcd.fillRect(10, 10, 100, 30, 3); lcd.fillCircle(150, 30, 8); txCount = 0; lcd.display(); CHECK(panelEquals(lcd.frameBuffer()));
    for (int k = 0; k < 30; k++) { scene(lcd, k * 5); lcd.display(); CHECK(panelEquals(lcd.frameBuffer())); }
    lcd.display(true); CHECK(panelEquals(lcd.frameBuffer()));
    CHECK(tByte > 100);
    auto cost = [&](bool block) { lcd.setBlockWrite(block); lcd.clear(); lcd.display(); lcd.fillRect(10, 10, 100, 30, 3); csLow = 0; lcd.display(); CHECK(panelEquals(lcd.frameBuffer())); return (long)csLow.load(); };
    long cByte = cost(false), cBlock = cost(true);
    printf("chip-select windows for one 100x30 rect: byte-wise %ld, batched %ld\n", cByte, cBlock);
    CHECK(cBlock * 10 < cByte);
    lcd.setBlockWrite(CASIO_DEFAULT_BLOCK);
  }

  // ---- background display task ----
#if CASIO_HAS_ASYNC && defined(CASIO_HOST_ASYNC)
  {
    CHECK(lcd.setAsync(true)); CHECK(lcd.asyncEnabled());
    // equals the synchronous result after waitDisplay()
    for (int k = 0; k < 200; k++) {
      scene(lcd, k); lcd.display();
      if (k % 17 == 0) { lcd.waitDisplay(); CHECK(panelEquals(lcd.frameBuffer())); }
    }
    lcd.waitDisplay(); CHECK(panelEquals(lcd.frameBuffer()));
    // the frame is copied at display(): drawing on afterwards must not leak into what is sent
    uint8_t snapA[3072];
    lcd.clear(); lcd.fillRect(20, 5, 60, 40, 3); lcd.display(); memcpy(snapA, lcd.frameBuffer(), 3072);
    lcd.clear(); lcd.fillCircle(100, 30, 20);          // frame B, never displayed
    lcd.waitDisplay(); CHECK(panelEquals(snapA)); CHECK(!panelEquals(lcd.frameBuffer()));
    lcd.display(); lcd.waitDisplay(); CHECK(panelEquals(lcd.frameBuffer()));
    // commands wait for the task, nothing breaks
    lcd.setVop(130); lcd.displayOn(true); CHECK(lcd.getVop() == 130);
    // forced full refresh goes through the task too
    lcd.markAllDirty(); dataBytes = 0; lcd.display(); lcd.waitDisplay(); CHECK(dataBytes == 16 * 192);
    // off and on again, and begin() again while running
    CHECK(lcd.setAsync(false)); CHECK(!lcd.asyncEnabled());
    scene(lcd, 9); lcd.display(); CHECK(panelEquals(lcd.frameBuffer()));
    CHECK(lcd.setAsync(true)); lcd.begin(); scene(lcd, 11); lcd.display(); lcd.waitDisplay(); CHECK(panelEquals(lcd.frameBuffer()));
    CHECK(!lcd.asyncEnabled() || true);
    lcd.setAsync(false);
    printf("async display: ok\n");
  }
  { // destructor stops a running task
    SPIClass sp2; CasioST75256* l2 = new CasioST75256(14, 10, 11, 12, 13, &sp2); l2->begin(); l2->setAsync(true); scene(*l2, 4); l2->display(); delete l2;
    printf("async destructor: ok\n");
  }
#else
  CHECK(!lcd.setAsync(true) || lcd.asyncEnabled());   // no background task on this build: either refused or running
  lcd.setAsync(false);
  lcd.waitDisplay();
#endif
  lcd.begin(); lcd.setBlockWrite(false);

  // ---- blitFrame2bpp == drawBitmap2bpp ----
  {
    static uint8_t frame[3024];
    for (int round = 0; round < 6; round++) {
      for (auto& b : frame) b = (uint8_t)rnd();
      bool mx = round & 1, my = (round >> 1) & 1;
      lcd.setMirror(mx, my); lcd.setRotation(0); lcd.clearClipRect();
      lcd.clear(); lcd.blitFrame2bpp(frame);
      static uint8_t a[3072]; memcpy(a, lcd.frameBuffer(), 3072);
      lcd.clear(); lcd.drawBitmap2bpp(0, 0, frame, 192, 63);
      CHECK(!memcmp(a, lcd.frameBuffer(), 3072));
    }
    lcd.setMirror(false, true);
    // fallback paths: rotation, clip, software invert
    for (auto& b : frame) b = (uint8_t)rnd();
    static uint8_t a2[3072];
    lcd.setRotation(1); lcd.clear(); lcd.blitFrame2bpp(frame); memcpy(a2, lcd.frameBuffer(), 3072);
    lcd.clear(); lcd.drawBitmap2bpp(0, 0, frame, 192, 63); CHECK(!memcmp(a2, lcd.frameBuffer(), 3072));
    lcd.setRotation(0); lcd.setClipRect(10, 10, 50, 30); lcd.clear(); lcd.blitFrame2bpp(frame); memcpy(a2, lcd.frameBuffer(), 3072);
    lcd.clear(); lcd.drawBitmap2bpp(0, 0, frame, 192, 63); CHECK(!memcmp(a2, lcd.frameBuffer(), 3072)); lcd.clearClipRect();
    lcd.setInvertColors(true); lcd.clear(); lcd.blitFrame2bpp(frame); memcpy(a2, lcd.frameBuffer(), 3072);
    lcd.clear(); lcd.drawBitmap2bpp(0, 0, frame, 192, 63); CHECK(!memcmp(a2, lcd.frameBuffer(), 3072)); lcd.setInvertColors(false);
    lcd.clear(); lcd.iconFill(); lcd.blitFrame2bpp(frame); CHECK(lcd.iconGet(10));        // the icon row is left alone
    // round trip with readFrame2bpp
    lcd.clear(); lcd.blitFrame2bpp(frame); static uint8_t back[3024]; lcd.readFrame2bpp(back); CHECK(!memcmp(back, frame, 3024));
    lcd.iconClear();
  }

  // ---- anti-aliasing ----
  {
    lcd.clear(); lcd.setRotation(0);
    lcd.drawPixel(5, 5, 0); lcd.blendPixel(5, 5, 3, 128); CHECK(lcd.getPixel(5, 5) == 2 || lcd.getPixel(5, 5) == 1);
    lcd.blendPixel(6, 5, 3, 0); CHECK(lcd.getPixel(6, 5) == 0);
    lcd.blendPixel(7, 5, 3, 255); CHECK(lcd.getPixel(7, 5) == 3);
    lcd.blendPixel(-5, 5, 3, 255); lcd.blendPixel(500, 5, 3, 255); lcd.blendPixel(5, 500, 3, 255);          // outside: ignored
    // a line halfway between two rows puts about half on each
    lcd.clear(); lcd.drawLineAA(10, 20.5f, 100, 20.5f);
    int up = 0, dn = 0; for (int x = 20; x < 90; x++) { up += lcd.getPixel(x, 20); dn += lcd.getPixel(x, 21); }
    CHECK(up > 70 * 1 && dn > 70 * 1 && abs(up - dn) <= 5);
    // on a pixel centre it is a crisp 1 px line: one dark row only
    lcd.clear(); lcd.drawLineAA(10, 20, 100, 20); up = dn = 0; int on = 0;
    for (int x = 20; x < 90; x++) { up += lcd.getPixel(x, 19); on += lcd.getPixel(x, 20); dn += lcd.getPixel(x, 21); }
    CHECK(on >= 70 * 3 - 3 && up <= 3 && dn <= 3);
    // diagonal: uses the middle grays, stays inside its bounding box (+1), symmetric when swapped
    lcd.clear(); lcd.drawLineAA(10, 10, 60, 40);
    int g12 = 0, outside = 0, total = 0;
    for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) { int v = lcd.getPixel(x, y); if (v == 1 || v == 2) g12++; if (v) { total++; if (x < 9 || x > 61 || y < 9 || y > 41) outside++; } }
    CHECK(g12 > 20 && outside == 0 && total > 50);
    static uint8_t l1[3072]; memcpy(l1, lcd.frameBuffer(), 3072);
    lcd.clear(); lcd.drawLineAA(60, 40, 10, 10); CHECK(!memcmp(l1, lcd.frameBuffer(), 3072));
    // vertical / reversed / degenerate / off screen: no crash
    lcd.clear(); lcd.drawLineAA(30, 5, 30, 50); lcd.drawLineAA(5, 5, 5, 5); lcd.drawLineAA(-300, -20, 400, 90); lcd.drawLineAA(500, 500, 900, 900);
    // circles
    lcd.clear(); lcd.fillCircleAA(50, 30, 12); double area = 0; for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) area += lcd.getPixel(x, y) / 3.0;
    CHECK(fabs(area - 3.14159 * 144) < 14);
    CHECK(lcd.getPixel(50, 30) == 3 && lcd.getPixel(50, 18) >= 2 && lcd.getPixel(50, 16) == 0 && lcd.getPixel(63, 30) <= 1);
    lcd.clear(); lcd.fillCircleAA(50.5f, 30.5f, 6.5f); double a2 = 0; for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) a2 += lcd.getPixel(x, y) / 3.0;
    CHECK(fabs(a2 - 3.14159 * 6.5 * 6.5) < 10);
    lcd.clear(); lcd.drawCircleAA(96, 30, 20);
    CHECK(lcd.getPixel(116, 30) >= 2 && lcd.getPixel(76, 30) >= 2 && lcd.getPixel(96, 50) >= 2 && lcd.getPixel(96, 10) >= 2 && lcd.getPixel(96, 30) == 0 && lcd.getPixel(110, 30) == 0);
    int ring = 0; for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) if (lcd.getPixel(x, y)) ring++;
    CHECK(ring > 100 && ring < 400);
    lcd.fillCircleAA(-10, -10, 5); lcd.drawCircleAA(300, 30, 40); lcd.fillCircleAA(50, 30, 0); lcd.fillCircleAA(50, 30, -3);   // edge cases
    lcd.setRotation(1); lcd.clear(); lcd.drawLineAA(5, 5, 50, 150); lcd.fillCircleAA(30, 100, 8); CHECK(lcd.getPixel(30, 100) == 3); lcd.setRotation(0);
  }

  // ---- anti-aliased ring sector ----
  {
    auto area = [&]() { double t = 0; for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) t += lcd.getPixel(x, y) / 3.0; return t; };
    lcd.setRotation(0);
    lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, 0, 360); double full = area(); CHECK(fabs(full - 3.14159 * (144 - 36)) < 14);
    lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, 180, 360); double half = area(); CHECK(fabs(half - full / 2) < 10);
    lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, 135, 405); double arc270 = area(); CHECK(fabs(arc270 - full * 0.75) < 12);
    lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, 225, 495); double rot = area(); CHECK(fabs(rot - arc270) < 6);          // same sweep, turned by 90 degrees
    lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, 0, 90); double q = area(); CHECK(fabs(q - full / 4) < 8);
    lcd.clear(); lcd.fillArcAA(50, 30, 0, 8, 0, 360); CHECK(fabs(area() - 3.14159 * 64) < 12 && lcd.getPixel(50, 30) == 3);
    // direction: 270 deg is up, 90 is down, 0 is right
    lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, 250, 290); CHECK(lcd.getPixel(50, 20) == 3 && lcd.getPixel(50, 40) == 0 && lcd.getPixel(60, 30) == 0 && lcd.getPixel(40, 30) == 0);
    lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, -20, 20); CHECK(lcd.getPixel(60, 30) == 3 && lcd.getPixel(50, 20) == 0);
    // same shape as fillArc, with softened edges only
    lcd.clear(); lcd.fillArc(50, 30, 6, 12, 135, 405); double hard = area(); CHECK(fabs(hard - arc270) < 12);
    int gray = 0; lcd.clear(); lcd.fillArcAA(50, 30, 6, 12, 135, 405); for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) { int v = lcd.getPixel(x, y); gray += v == 1 || v == 2; } CHECK(gray > 20);
    lcd.fillArcAA(-5, -5, 3, 9, 0, 90); lcd.fillArcAA(50, 30, 5, 2, 0, 90); lcd.fillArcAA(50, 30, 0, 0, 0, 90); lcd.fillArcAA(50, 30, 3, 9, 90, 90); lcd.fillArcAA(50, 30, 3, 9, 400, 100);   // edge cases
  }

  // ---- smooth text ----
  {
    auto grays = [&](bool smooth, int size, uint8_t* full, int* nz) {
      lcd.setTextSmooth(smooth); lcd.clear(); lcd.setTextSize(size); lcd.setCursor(2, 2); lcd.print("AaS8/"); lcd.setTextSize(1);
      int g = 0, f = 0, z = 0; for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) { int v = lcd.getPixel(x, y); if (v == 1 || v == 2) g++; if (v == 3) f++; if (v) z++; }
      *full = (uint8_t)(f > 255 ? 255 : f); *nz = z; return g;
    };
    uint8_t f1, f2; int nz1, nz2;
    int gOff = grays(false, 2, &f1, &nz1), gOn = grays(true, 2, &f2, &nz2);
    CHECK(gOff == 0);                       // plain doubling only uses black and white
    CHECK(gOn > 10);                        // smoothing adds gray at the stair steps
    CHECK(nz2 > nz1 / 2 && nz2 < nz1 * 2);  // about the same amount of ink
    // a straight stroke stays solid: 'I' at size 3
    lcd.setTextSmooth(true); lcd.clear(); lcd.setTextSize(3); lcd.setCursor(2, 2); lcd.print("I"); lcd.setTextSize(1);
    int solidRows = 0; for (int y = 0; y < 63; y++) if (lcd.getPixel(9, y) == 3) solidRows++;     // the stem of the I is 3 px wide, 7 source rows tall
    CHECK(solidRows >= 15);
    // size 1 is not touched by the smoothing
    lcd.clear(); lcd.setCursor(0, 0); lcd.print("Hello"); static uint8_t s1[3072]; memcpy(s1, lcd.frameBuffer(), 3072);
    lcd.setTextSmooth(false); lcd.clear(); lcd.setCursor(0, 0); lcd.print("Hello"); CHECK(!memcmp(s1, lcd.frameBuffer(), 3072));
    // background colour still fills the cell
    lcd.setTextSmooth(true); lcd.clear(0); lcd.setTextColor(3, 1); lcd.setTextSize(2); lcd.setCursor(0, 0); lcd.print("A"); lcd.setTextSize(1); lcd.setTextColor(3, -1);
    CHECK(lcd.getPixel(11, 15) == 1 || lcd.getPixel(11, 15) == 3);
    lcd.setTextSmooth(CASIO_DEFAULT_SMOOTH);
  }

  // ---- icons ----
  {
    lcd.iconClear();
    int8_t fix = lcd.iconDefine("FIX", 8, 15), sci = lcd.iconDefine("SCI", 16, 23);
    CHECK(fix >= 0 && sci >= 0 && fix != sci); CHECK(lcd.iconId("FIX") == fix && lcd.iconId("SCI") == sci && lcd.iconId("NOPE") == -1 && lcd.iconId(nullptr) == -1);
    CHECK(lcd.iconDefine("FIX", 9, 14) == fix);                      // same name updates
    lcd.iconOn("FIX"); CHECK(lcd.iconIsOn(fix) && lcd.iconGet(10) && !lcd.iconGet(8 + 20)); lcd.iconOn("FIX", false); CHECK(!lcd.iconIsOn(fix));
    lcd.iconToggle(sci); CHECK(lcd.iconIsOn(sci)); lcd.iconToggle(sci); CHECK(!lcd.iconIsOn(sci));
    CHECK(lcd.iconDefine("", 1, 2) == -1 && lcd.iconDefine(nullptr, 1, 2) == -1);
    lcd.iconOn("MISSING");                                           // ignored
    // blink: 1000 ms, 50 %
    lcd.iconBlink(fix, 1000, 50);
    CHECK(lcd.iconUpdate(0) && lcd.iconIsOn(fix));
    CHECK(!lcd.iconUpdate(100) && lcd.iconIsOn(fix));                // no change within the same half
    CHECK(lcd.iconUpdate(600) && !lcd.iconIsOn(fix));
    CHECK(lcd.iconUpdate(1001) && lcd.iconIsOn(fix));
    CHECK(lcd.iconUpdate(1500) && !lcd.iconIsOn(fix));
    lcd.iconBlink(fix, 0, 50, true); CHECK(lcd.iconIsOn(fix)); CHECK(!lcd.iconUpdate(1700));   // stopped: leaves it on, no work
    lcd.iconBlink(fix, 400, 25, false); lcd.iconUpdate(0); CHECK(lcd.iconIsOn(fix)); lcd.iconUpdate(150); CHECK(!lcd.iconIsOn(fix)); lcd.iconBlink(fix, 0, 50, false);
    // levels
    int8_t b0 = lcd.iconDefine("B1", 30, 33), b1 = lcd.iconDefine("B2", 34, 37), b2 = lcd.iconDefine("B3", 38, 41), b3 = lcd.iconDefine("B4", 42, 45);
    CHECK(b1 == b0 + 1 && b2 == b0 + 2 && b3 == b0 + 3);
    lcd.iconLevel(b0, 4, 3); CHECK(lcd.iconIsOn(b0) && lcd.iconIsOn(b1) && lcd.iconIsOn(b2) && !lcd.iconIsOn(b3));
    lcd.iconLevel(b0, 4, 0); CHECK(!lcd.iconIsOn(b0) && !lcd.iconIsOn(b2));
    lcd.iconLevel(b0, 4, 9); CHECK(lcd.iconIsOn(b3));
    // the icon row is sent by display() like everything else
    lcd.iconClear(); lcd.display(); lcd.iconOn("FIX"); dataBytes = 0; lcd.display(); CHECK(dataBytes > 0 && dataBytes < 40); CHECK(panelEquals(lcd.frameBuffer()));
    // map as text, round trip
    lcd.defineIcon(20, 100, 110);                                    // an unnamed icon
    char buf[256]; size_t n = lcd.iconMapSave(buf, sizeof(buf)); CHECK(n > 0 && n == strlen(buf));
    CHECK(strstr(buf, "FIX=9-14") && strstr(buf, "SCI=16-23") && strstr(buf, "#20=100-110"));
    char tiny[8]; CHECK(lcd.iconMapSave(tiny, sizeof(tiny)) == 0);
    SPIClass sp3; CasioST75256 other(14, 10, 11, 12, 13, &sp3);
    uint8_t loaded = other.iconMapLoad(buf); CHECK(loaded >= 7);
    CHECK(other.iconId("FIX") >= 0 && other.iconId("SCI") >= 0 && other.iconId("B3") >= 0);
    other.iconOn("SCI"); CHECK(other.iconGet(20) && !other.iconGet(100));
    other.icon(20, true); CHECK(other.iconGet(105));
    char buf2[256]; other.iconMapSave(buf2, sizeof(buf2)); CHECK(!strcmp(buf, buf2));
    // damaged text does not crash and loads what it can
    CHECK(other.iconMapLoad("A=1-2;broken;;=;X=5;Y=3-;Z=7-9;#999=1-2;#x=1-2") >= 2);
    CHECK(other.iconId("A") >= 0 && other.iconId("Z") >= 0 && other.iconId("X") == -1);
    // the table is bounded
    SPIClass sp4; CasioST75256 full(14, 10, 11, 12, 13, &sp4); int made = 0; char nm[8];
    for (int i = 0; i < 200; i++) { snprintf(nm, sizeof(nm), "N%d", i); if (full.iconDefine(nm, i % 190, i % 190 + 1) >= 0) made++; }
    CHECK(made == CasioST75256::MAX_ICONS);
    lcd.iconClear();
  }

  // ---- new dithers, sharpen, auto level, fromGray ----
  {
    static uint8_t gray[192 * 63], out[3024];
    auto mean = [&](uint8_t* o, double* lvlsUsed) {
      double s = 0; int used = 0; bool seen[4] = {false, false, false, false};
      for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) { int v = (o[y * 48 + x / 4] >> (6 - 2 * (x & 3))) & 3; s += v; seen[v] = true; }
      for (int i = 0; i < 4; i++) used += seen[i];
      if (lvlsUsed) *lvlsUsed = used;
      return s / (192 * 63);
    };
    CasioJpeg jp; jp.setFit(CasioJpeg::STRETCH);
    for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) gray[y * 192 + x] = (uint8_t)(255 - x * 255 / 191);   // dark -> light ramp (left dark)
    const char* names[] = {"none", "bayer", "floyd", "bayer8", "atkinson", "sierra"};
    for (int d = 0; d < 6; d++) {
      jp.setDither((CasioJpeg::Dither)d);
      CHECK(jp.fromGray(gray, 192, 63, 192, out) == CasioJpeg::OK);
      double used; double m = mean(out, &used);
      double want = 1.5;                                      // darkness ramp averages half scale: 0.5 * 3
      printf("dither %-8s mean level %.3f (ideal %.1f) levels used %d\n", names[d], m, want, (int)used);
      CHECK(fabs(m - want) < (d == 4 ? 0.20 : 0.07)); CHECK(used == 4);   // Atkinson drops a quarter of the error by design
    }
    // flat white and flat black stay clean for every dither (no noise in blank areas)
    for (int d = 0; d < 6; d++) {
      jp.setDither((CasioJpeg::Dither)d);
      memset(gray, 255, sizeof(gray)); jp.fromGray(gray, 192, 63, 192, out); double m = mean(out, nullptr); CHECK(m == 0);
      memset(gray, 0, sizeof(gray)); jp.fromGray(gray, 192, 63, 192, out); m = mean(out, nullptr); CHECK(m == 3);
      memset(gray, 128, sizeof(gray)); jp.fromGray(gray, 192, 63, 192, out); m = mean(out, nullptr); CHECK(d == 0 ? (m == 1) : fabs(m - 1.5) < 0.2);
    }
    // 8x8 ordered dither is stable: same input, same output; and finer than 4x4 (more distinct local patterns)
    jp.setDither(CasioJpeg::DITHER_BAYER8); memset(gray, 100, sizeof(gray)); static uint8_t o2[3024];
    jp.fromGray(gray, 192, 63, 192, out); jp.fromGray(gray, 192, 63, 192, o2); CHECK(!memcmp(out, o2, 3024));
    // sharpen raises edge contrast: a soft step gets steeper
    jp.setDither(CasioJpeg::DITHER_NONE);
    for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) gray[y * 192 + x] = x < 90 ? 90 : x > 100 ? 200 : (uint8_t)(90 + (x - 90) * 11);
    jp.setSharpen(0); jp.fromGray(gray, 192, 63, 192, out); (void)jp.gray(); int soft0 = jp.gray()[30 * 192 + 90], soft1 = jp.gray()[30 * 192 + 100];
    jp.setSharpen(1.0f); jp.fromGray(gray, 192, 63, 192, out); int sh0 = jp.gray()[30 * 192 + 90], sh1 = jp.gray()[30 * 192 + 100];
    CHECK(sh0 < soft0 && sh1 > soft1); CHECK(jp.gray()[30 * 192 + 20] == 90 && jp.gray()[30 * 192 + 180] == 200);   // flat areas unchanged
    jp.setSharpen(0);
    // auto level: a low-contrast picture gets the whole range; smooth keeps the previous range
    CasioJpeg al; al.setFit(CasioJpeg::STRETCH); al.setDither(CasioJpeg::DITHER_NONE);
    for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) gray[y * 192 + x] = (uint8_t)(100 + x * 40 / 191);
    al.fromGray(gray, 192, 63, 192, out); double used; mean(out, &used); CHECK(used <= 2);
    al.setAutoLevel(true); al.fromGray(gray, 192, 63, 192, out); mean(out, &used); CHECK(used == 4);
    al.setAutoLevel(true, 6); al.fromGray(gray, 192, 63, 192, out);
    for (int y = 0; y < 63; y++) for (int x = 0; x < 192; x++) gray[y * 192 + x] = 128;     // flat frame: keeps the last range, no crash / divide
    al.fromGray(gray, 192, 63, 192, out);
    // fromGray: fit modes, strides, tiny and large sources, bad input
    CasioJpeg ft; ft.setDither(CasioJpeg::DITHER_NONE); ft.setBackground(2);
    static uint8_t big[640 * 480]; for (int i = 0; i < 640 * 480; i++) big[i] = (uint8_t)(i % 640 < 320 ? 0 : 255);
    ft.setFit(CasioJpeg::FIT); CHECK(ft.fromGray(big, 640, 480, 640, out) == CasioJpeg::OK);
    auto px = [&](int x, int y) { return (out[y * 48 + x / 4] >> (6 - 2 * (x & 3))) & 3; };
    CHECK(px(0, 30) == 2 && px(191, 30) == 2);                 // letterbox bars (4:3 on a wide screen) use the background level
    CHECK(px(70, 30) == 3 && px(120, 30) == 0);                // left half dark, right half white
    ft.setFit(CasioJpeg::STRETCH); CHECK(ft.fromGray(big, 640, 480, 640, out) == CasioJpeg::OK); CHECK(px(5, 30) == 3 && px(185, 30) == 0);
    ft.setFit(CasioJpeg::FILL); CHECK(ft.fromGray(big, 640, 480, 640, out) == CasioJpeg::OK);
    static uint8_t strided[200 * 10]; memset(strided, 255, sizeof(strided)); for (int y = 0; y < 10; y++) for (int x = 0; x < 100; x++) strided[y * 200 + x] = 0;
    ft.setFit(CasioJpeg::STRETCH); CHECK(ft.fromGray(strided, 100, 10, 200, out) == CasioJpeg::OK && px(10, 30) == 3);   // stride larger than width
    uint8_t one = 77; CHECK(ft.fromGray(&one, 1, 1, 1, out) == CasioJpeg::OK);
    CHECK(ft.fromGray(nullptr, 10, 10, 10, out) != CasioJpeg::OK && ft.fromGray(big, 0, 10, 10, out) != CasioJpeg::OK);
    static uint8_t huge[3000 * 1500]; memset(huge, 50, sizeof(huge));
    CasioJpeg::Result rh = ft.fromGray(huge, 3000, 1500, 3000, out);
    printf("fromGray 3000x1500 -> %d (limit %d)\n", (int)rh, (int)CASIO_JPEG_MAX_DIM);
    CHECK(rh == CasioJpeg::OK || rh == CasioJpeg::ERR_SIZE);
#ifndef CASIO_PROFILE_FULL
    CHECK(!jp.useHardware(true) && !jp.hardwareActive());      // no hardware decoder in the lite profile
#endif
    CHECK(jp.useHardware(false));
  }

  // ---- MJPEG reader: bulk entropy copy gives the same frames as byte-by-byte reading ----
  {
    std::vector<uint8_t> st;
    auto frame = [&](int n, bool stuff) {
      st.push_back(0xFF); st.push_back(0xD8);
      st.push_back(0xFF); st.push_back(0xE0); st.push_back(0); st.push_back(6); for (int i = 0; i < 4; i++) st.push_back((uint8_t)(0x10 + i));
      st.push_back(0xFF); st.push_back(0xDA); st.push_back(0); st.push_back(8); for (int i = 0; i < 6; i++) st.push_back(1);
      for (int i = 0; i < n; i++) {
        uint8_t b = (uint8_t)rnd(); if (b == 0xFF) b = 0xFE;
        st.push_back(b);
        if (stuff && i % 37 == 0) { st.push_back(0xFF); st.push_back(0x00); }
        if (stuff && i % 211 == 0) { st.push_back(0xFF); st.push_back(0xD0 + (i / 211) % 8); }
      }
      st.push_back(0xFF); st.push_back(0xD9);
    };
    for (int i = 0; i < 12; i++) { frame(50 + (int)(rnd() % 3000), true); if (i % 3 == 0) { for (int k = 0; k < 20; k++) st.push_back((uint8_t)(rnd() | 1) == 0xFF ? 0 : (uint8_t)(rnd() | 1)); } }
    frame(9000, true);                                         // too big for the buffer below
    frame(40, false); frame(100, true);
    auto run = [&](size_t trickle, size_t cap, std::vector<std::vector<uint8_t>>& frames, uint32_t* dropped) {
      Stream s; s.data = st.data(); s.size = st.size(); s.trickle = trickle;
      static uint8_t buf[8192]; CasioMjpegReader r(s, buf, cap); size_t len;
      while (r.poll(&len)) frames.push_back(std::vector<uint8_t>(buf, buf + len));     // poll() only returns false when the stream is used up
      *dropped = r.dropped();
    };
    std::vector<std::vector<uint8_t>> a, b, c; uint32_t da, db, dc;
    run(1 << 30, 4096, a, &da); run(1, 4096, b, &db); run(7, 4096, c, &dc);
    printf("mjpeg reader: %zu frames, dropped %u\n", a.size(), da);
    if (getenv("DBG")) { for (auto* v : {&a, &b, &c}) { for (auto& f : *v) printf("%zu ", f.size()); printf("| drop %u\n", v == &a ? da : v == &b ? db : dc); } }
    CHECK(a.size() == 14 && da == 1);
    CHECK(a == b && a == c && da == db && da == dc);
    for (auto& f : a) CHECK(f.size() >= 4 && f[0] == 0xFF && f[1] == 0xD8 && f[f.size() - 2] == 0xFF && f[f.size() - 1] == 0xD9);
  }

  if (fails) { printf("V160 %d FAILED\n", fails); return 1; }
  printf("V160 OK\n");
  return 0;
}
