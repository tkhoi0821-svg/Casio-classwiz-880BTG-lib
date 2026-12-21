# PNG (CasioPng, 1.8.0)

```cpp
#include <CasioPng.h>
CasioPng png;
png.show(lcd, data, len);                  // fit the picture on the screen, 4 grays; then lcd.display()
png.drawAt(lcd, x, y, iconData, iconLen);  // native size, with the PNG's transparency
png.look().setDither(CasioJpeg::DITHER_ATKINSON);   // dither / fit / sharpen / auto level: the CasioJpeg settings
png.setAlphaBackground(255);               // what transparent pixels are composited over when scaling (255 white, 0 black)
```
Both calls return `CasioPng::OK` or an error (`CasioPng::errorName(r)` gives the text). `info(data, len, &w, &h)` reads the size only.

**Data:** a PROGMEM array (`python tools/bin2c.py logo.png LOGO_PNG > logo.h`) or a buffer read from LittleFS / SD / the network. The whole file must be in memory
(contiguous); the decoded picture never is, rows are scaled as they come out of the decoder.

**Supported:** gray, RGB, palette, gray + alpha, RGBA; 1, 2, 4, 8 and 16 bits; all filters; tRNS; several IDAT chunks. **Not supported:** interlaced (Adam7) files (`ERR_UNSUPPORTED`; re-save
without "interlaced"). CRC and Adler checksums are not verified, so a damaged file is caught only when it does not decode.

**Memory:** about 32 KB inflate window + two scanlines + `CasioJpeg`'s accumulators (48 KB, allocated on first use) while decoding; freed afterwards except the accumulators.
**Speed:** about 60 ms for 1920x1080 RGB on a PC; expect several times that on an ESP32 (not measured). Small icons are instant.

**Icons from PNG files at run time:** `drawAt()` is meant for them: it blends with the PNG's alpha over what is already on the screen, so a rounded logo keeps its shape on any background.
The compiled symbol font (`docs/SYMBOLS.md`) is faster for text; use PNG for pictures and artwork that change without recompiling.
