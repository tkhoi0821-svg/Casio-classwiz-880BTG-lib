// P4Speed (new in 1.6.0) - what the full profile adds, in one sketch. By GrayKazu.
//   * display on a background task: display() returns at once, the SPI transfer overlaps your next frame
//   * anti-aliased line / circle, smooth scaled text, named + blinking icons, frame statistics
// The library picks its profile at build time: ESP32-P4 -> "full" (8 MHz SPI, batched transfers, big pools, smooth text),
// everything else -> "lite" (the 1.5.0 behaviour). Change the pins below to the ones of your board.
// The 8 MHz default of the full profile is not verified on a real panel: if the picture breaks, use lcd.begin(2000000).
#include <CasioST75256.h>
#include <math.h>

SPIClass lcdSpi(FSPI);
CasioST75256 lcd(/*cs*/14, /*a0*/10, /*rst*/11, /*sck*/12, /*sda*/13, &lcdSpi);

bool async = false;
uint32_t frames = 0, lastStat = 0, fps = 0;

void setup() {
  lcd.begin();                       // CASIO_DEFAULT_SPI_HZ: 1 MHz lite, 8 MHz full
  async = lcd.setAsync(true);        // false on chips / builds without a background task: everything still works, just synchronously
  lcd.setTextSmooth(true);           // on by default in the full profile, off in lite
  // name the icons once (columns: see the IconSweep example), then use the names
  lcd.iconDefine("A", 4, 12);
  lcd.iconDefine("B", 20, 28);
  lcd.iconBlink(lcd.iconId("B"), 800, 50);
}

void loop() {
  uint32_t now = millis();
  float t = now / 1000.0f;
  lcd.clear();
  lcd.setTextSize(2); lcd.setCursor(4, 4); lcd.print(CASIO_PROFILE_NAME);       // "full" / "lite"
  lcd.setTextSize(1); lcd.setCursor(4, 24); lcd.print(async ? "async display" : "sync display");
  lcd.setCursor(4, 34); lcd.print(fps); lcd.print(" fps  "); lcd.print(lcd.lastFlushUs()); lcd.print(" us");
  float cx = 150 + 25 * cosf(t * 2), cy = 32 + 20 * sinf(t * 2);
  lcd.drawLineAA(110, 32, cx, cy);
  lcd.fillCircleAA(cx, cy, 6);
  lcd.drawCircleAA(150, 32, 28);
  lcd.iconOn("A", (now / 500) & 1);
  lcd.iconUpdate(now);               // drives the blinking icon
  lcd.display();                     // returns immediately when async
  frames++;
  if (now - lastStat >= 1000) { fps = frames; frames = 0; lastStat = now; }
}
