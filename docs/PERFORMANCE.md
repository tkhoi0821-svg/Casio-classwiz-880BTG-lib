# Performance and profiles (1.6.0)

## Profiles
`CasioConfig.h` chooses a profile when the library is compiled:

| | `lite` (ESP32-S3, ESP32, C3 ...) | `full` (ESP32-P4) |
|---|---|---|
| picked when | everything else | `CONFIG_IDF_TARGET_ESP32P4` is defined |
| `begin()` SPI default | 1 MHz | 8 MHz (not verified on the real panel) |
| SPI transfers | byte by byte (as 1.5.0) | batched (`setBlockWrite(true)`) |
| smooth text | off | on |
| icons / Unicode fonts | 32 / 4 | 64 / 8 |
| WraithUI pools | as 1.5.0 | about 5x (200 widgets, 16 KB text, 32 KB canvas ...) |
| JPEG size limit after IDCT reduction | 1024 | 2048 |
| hardware JPEG | no | yes, when the IDF has `driver/jpeg_decode.h` |

Force a profile with `-DCASIO_PROFILE_FULL` or `-DCASIO_PROFILE_LITE`; override single values with `-D`, e.g. `-DCASIO_DEFAULT_SPI_HZ=4000000`,
`-DWRAITH_MAX_WIDGETS=100`. In PlatformIO put them in `build_flags`; in the Arduino IDE use a `platform.local.txt` or edit `CasioConfig.h`.
`CASIO_PROFILE_NAME` is `"full"` or `"lite"` if you want to print it.

## Getting the speed
1. **Overlap drawing and sending:** `lcd.setAsync(true);` once after `begin()`. `display()` then copies the framebuffer and returns; call `lcd.waitDisplay()`
   only if you need to know the frame is on the panel. Draw from one thread only. Returns false where there is no background task (then nothing changes).
2. **Raise the SPI clock** if your wiring allows: `lcd.begin(8000000)` or `lcd.setSpeed(...)`. Check the picture; the panel's limit on your unit is unknown.
3. **Video:** `CasioMjpegPlayer` and `CasioC2vPlayer` already use `blitFrame2bpp`. On the P4 call `player.decoder().useHardware(true)` (software fallback is automatic).
   Use `setAutoLevel(true, 5)` and `setDither(CasioJpeg::DITHER_BAYER8)` for stable, good-looking video; `DITHER_ATKINSON` suits stills and line art.
4. **Camera or your own renderer:** `CasioJpeg::fromGray(yPlane, w, h, stride, out)` then `lcd.blitFrame2bpp(out)`.
5. Measure: `lcd.lastFlushUs()` (time of the last transfer, in the task when async) and `lcd.bytesSent()`.

## Quality
- `lcd.setTextSmooth(true)`: sizes >= 2 of the built-in font and of 1-bit Unicode fonts get grayscale edges instead of pixel doubling.
- `lcd.drawLineAA / drawCircleAA / fillCircleAA(float ...)`, `lcd.blendPixel(x, y, color, coverage)`. Only 2 intermediate grays exist, so the gain is modest on thin lines.
- Icons: `iconDefine("FIX", 8, 15)`, `iconOn("FIX")`, `iconBlink(id, 500)` + `iconUpdate(millis())`, `iconLevel(firstId, count, level)`;
  `iconMapSave` / `iconMapLoad` keep the columns you found with IconSweep as text (a file, NVS ...).

## What was and was not checked
Host only: results are identical to the byte-wise path on a model of the panel, the display task is ThreadSanitizer clean, and the hardware JPEG glue runs
against a mock of the IDF API. Not yet seen on a real P4 or a real panel: the 8 MHz clock, task timing, the hardware decoder's real output layout, and the look of
the smooth text and the new dithers.
