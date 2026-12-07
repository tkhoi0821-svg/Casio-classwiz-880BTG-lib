// Minimal Arduino API on top of plain ESP-IDF (5.x), so CasioST75256 builds with `idf.py` and no Arduino core.   Author: GrayKazu
// Covers what the library and its examples use: pinMode / digitalWrite / delay / millis / micros, PROGMEM, SPI, Print, Stream,
// Serial (stdin / stdout of the IDF console). Not the real Arduino core: do not add both to one project.
#pragma once
#ifndef ARDUINO
#define ARDUINO 10812
#endif
#ifndef ARDUINO_ARCH_ESP32
#define ARDUINO_ARCH_ESP32 1                      // the library takes its ESP32 paths (custom SPI pins, writeBytes)
#endif
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdarg.h>
#include <algorithm>
#include "sdkconfig.h"
#include "esp_random.h"                           // esp_random() is used by some sketches

using std::min; using std::max;
#define PROGMEM
#define PGM_P const char*
#define pgm_read_byte(a)   (*(const uint8_t*)(a))
#define pgm_read_word(a)   (*(const uint16_t*)(a))
#define pgm_read_dword(a)  (*(const uint32_t*)(a))
#define pgm_read_ptr(a)    (*(void* const*)(a))
#define HIGH 1
#define LOW 0
#define INPUT 1
#define OUTPUT 2
#define INPUT_PULLUP 5
#define LSBFIRST 0
#define MSBFIRST 1
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
#define FSPI 1                                    // SPI2_HOST (the general purpose bus on ESP32-S2 / S3 / C3)
#define HSPI 2                                    // SPI3_HOST
#define constrain(a, lo, hi) ((a) < (lo) ? (lo) : ((a) > (hi) ? (hi) : (a)))
#define radians(d) ((d) * 0.017453292519943295)
#define degrees(r) ((r) * 57.29577951308232)
#define sq(x) ((x) * (x))

unsigned long millis();
unsigned long micros();
void delay(uint32_t ms);                          // short waits (under one RTOS tick) busy-wait, longer ones yield to other tasks
void delayMicroseconds(uint32_t us);
void pinMode(int pin, int mode);
void digitalWrite(int pin, int value);
int  digitalRead(int pin);
long random(long max);
long random(long min, long max);
void randomSeed(unsigned long seed);

#include "Print.h"
#include "Stream.h"
#include "SPI.h"
