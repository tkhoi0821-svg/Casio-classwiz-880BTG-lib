// Include this at the END of a sketch (.ino pasted into main.cpp, or included): it provides app_main() for ESP-IDF and runs the
// sketch's setup() once and loop() forever.
#pragma once
#include "Arduino.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
void setup();
void loop();
extern "C" void app_main(void) {
  setup();
  for (;;) { loop(); vTaskDelay(1); }               // one tick per loop lets the idle task run (and feeds the watchdog)
}
