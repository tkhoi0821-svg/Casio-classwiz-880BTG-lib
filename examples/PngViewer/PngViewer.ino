// PngViewer (new in 1.8.0): decode PNG files on the chip. By GrayKazu.
//   * png.show()   fits the whole picture on the 192x63 screen, dithered to 4 grays (any size: a 1920x1080 file needs no big buffer)
//   * png.drawAt() draws a PNG at its own size with its transparency (icons, logos)
// The pictures here are embedded arrays (python tools/bin2c.py picture.png NAME > picture.h). From a file system instead:
//   File f = LittleFS.open("/photo.png"); size_t n = f.size(); uint8_t* buf = (uint8_t*)ps_malloc(n); f.read(buf, n); png.show(lcd, buf, n);
// Interlaced PNGs are not supported (the call returns CasioPng::ERR_UNSUPPORTED).
#include <CasioST75256.h>
#include <CasioPng.h>
#include "sample_png.h"

SPIClass lcdSpi(FSPI);
CasioST75256 lcd(14, 10, 11, 12, 13, &lcdSpi);
CasioPng png;
uint8_t mode = 0;
uint32_t last = 0;

void setup() {
  Serial.begin(115200);
  lcd.begin();
  png.look().setDither(CasioJpeg::DITHER_BAYER8);      // the same look settings as CasioJpeg: dither, fit, sharpen, auto level ...
  png.look().setSharpen(0.6f);
}

void loop() {
  uint32_t now = millis();
  if (now - last < 2000 && last) return;
  last = now;
  lcd.clear();
  CasioPng::Result r;
  if (mode == 0) r = png.show(lcd, SAMPLE_PNG, SAMPLE_PNG_LEN);                    // whole picture, scaled to fit
  else { r = png.show(lcd, SAMPLE_PNG, SAMPLE_PNG_LEN); png.drawAt(lcd, 8, 8, ICON_PNG, ICON_PNG_LEN); }   // picture with an icon on top
  if (r != CasioPng::OK) { lcd.setCursor(0, 0); lcd.print(CasioPng::errorName(r)); }
  lcd.display();
  mode ^= 1;
}
