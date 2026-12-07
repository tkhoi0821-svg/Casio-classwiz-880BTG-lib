# Building with plain ESP-IDF (5.x, tested design target: 5.6)

For projects that cannot use the Arduino core (for example when only a given ESP-IDF version flashes your board). The library is
added as an **ESP-IDF component** together with a small Arduino compatibility layer (`idf/compat`: `pinMode`, `digitalWrite`, `delay`, `millis`,
`micros`, `SPIClass`, `Print`, `Stream`, `Serial`, `PROGMEM`) written on the IDF drivers (`esp_driver_gpio`, `esp_driver_spi`, `esp_timer`). The library sources
are not changed. Do not put this layer and the real Arduino core into the same project.

## Commands (Windows: open the "ESP-IDF 5.6 CMD" window; Linux / macOS: `. ./export.sh`)
```bat
rem 1. unzip so that the folder is called exactly CasioST75256 (the IDF uses the folder name as the component name)
tar -xf CasioST75256-1.x.zip
cd CasioST75256\idf\example

rem 2. pick the target once, then build, flash and watch the console
idf.py set-target esp32s3
idf.py -p COM5 build flash monitor
```
Leave the monitor with `Ctrl+]`. Without `-p` the tool tries to find the port itself.

`idf/example/main/main.cpp` includes one of the Arduino sketches of the library (`examples/WraithLauncher` by default) followed by
`CasioArduinoMain.h`, which supplies `app_main()` (it runs the sketch's `setup()` once and `loop()` forever). Change the first `#include` to run another
sketch, or paste your own sketch there (`#include <CasioST75256.h>` and the others work as they are). The wiring is in the sketch:
`CasioST75256 lcd(cs, a0, rst, sck, sda, &spi)` with `SPIClass spi(FSPI)` (pins 14, 10, 11, 12, 13 in the examples: change them to your wiring).

## In your own project
```cmake
# project CMakeLists.txt, before include(project.cmake)
set(EXTRA_COMPONENT_DIRS "/path/to/CasioST75256")
```
`main` sees every component automatically; in a normal component add `REQUIRES CasioST75256`. Include the headers as in Arduino
(`#include <WraithUI.h>`), end `main.cpp` with `#include "CasioArduinoMain.h"` if you write `setup()` / `loop()`, or write your own
`extern "C" void app_main()` and call `setup`-style code from it (no Arduino `Serial.begin` is needed for `printf`).

## Things to know
- **Stack**: the UI runs in the main task. `sdkconfig.defaults` of the example sets `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192` (the default 3584 is too small). Keep large
  objects (`CasioST75256`, `WraithUI`, `CasioMath`, `CasioCalc`) global or static, as in the examples.
- **Tick rate**: `CONFIG_FREERTOS_HZ=1000` makes `delay(1)` one millisecond; at the default 100 Hz waits shorter than 10 ms busy-wait instead (still correct).
- **Serial**: `Serial.print/println/printf` go to stdout, `Serial.available/read` read stdin without blocking (the layer sets `O_NONBLOCK` in `Serial.begin`).
  For a board whose USB port is the native USB (not a UART bridge) uncomment `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` in `sdkconfig.defaults`
  (or run `idf.py menuconfig` -> Component config / ESP System Settings -> Channel for console output).
- **SPI**: the bus is `SPI2_HOST` for `FSPI` (`HSPI` = `SPI3_HOST`). `begin()` without pins uses 12 / 13 / 11 on ESP32-S3 / S2 (4 / 5 / 6 on C3); the LCD driver
  passes its own sck / sda. Frame data goes out in 1 KB DMA chunks; chip select and the A0 line are plain GPIOs driven by the library.
- **Not available**: Arduino `String`, `LittleFS` / `SD` / `WiFi` classes. Sketches that use them (`MjpegPlayer`, `C2vPlayer`, `ConsoleDemo`) need their
  file or network code rewritten with the IDF APIs; the library classes themselves (`CasioMjpegPlayer`, `CasioC2vPlayer`) only need an object with
  `available()` and `readBytes()` (`Stream` in the layer). `Fonts` needs the Adafruit GFX font headers.
- **Component names**: if the build complains that `driver` is unknown, replace `driver` by `esp_driver_gpio esp_driver_spi` in the `REQUIRES` of `CMakeLists.txt`.

## What has been checked, and what has not
Checked on a PC: the whole library compiles warning-free with `g++ -std=gnu++2b -Wall -Wextra` (the standard IDF 5.x uses); the compatibility layer was
run against a host model of the IDF calls (`extras/idf_shim_test.cpp`, `extras/idf_mock/`): the SPI bytes it produces were replayed into a model of
the ST75256 RAM and compared with the library's framebuffer (full and partial updates, a Vietnamese Telex input through WraithUI), under AddressSanitizer +
UBSan; 16 of the 20 example sketches compile unchanged through the layer.
**Not checked**: a real ESP-IDF build and a real flash. The IDF calls are written from the documented 5.x API (`gpio_config`, `spi_bus_initialize` /
`spi_bus_add_device` / `spi_device_polling_transmit`, `heap_caps_malloc(MALLOC_CAP_DMA)`); if the build or the first frame fails on your machine, send the first error line.
Run the host check with:
```
g++ -std=gnu++2b -Iextras/idf_mock -Iidf/compat -Isrc -o idf_shim_test extras/idf_shim_test.cpp extras/idf_mock/idf_mock.cpp idf/compat/casio_idf_compat.cpp src/CasioST75256.cpp src/WraithUI.cpp src/WraithWidgets.cpp src/WraithText.cpp src/WraithExtra.cpp src/WraithSys.cpp src/WraithTelex.cpp && ./idf_shim_test
```
