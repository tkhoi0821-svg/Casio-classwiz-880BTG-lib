// CasioConfig.h - build profile for CasioST75256 (new in 1.6.0).   Author: GrayKazu
//
// The library picks a profile when it is compiled:
//   CASIO_PROFILE_FULL  strong chips (ESP32-P4): faster SPI, batched transfers, bigger pools and buffers,
//                       smooth text and anti-aliased helpers on by default, hardware JPEG if the IDF has it.
//   CASIO_PROFILE_LITE  everything else (ESP32-S3, ESP32, C3 ...): the 1.5.0 behaviour and memory use.
// Force one with a build flag (-DCASIO_PROFILE_FULL or -DCASIO_PROFILE_LITE). Every limit below can also be
// overridden one by one with -D, for example -DCASIO_DEFAULT_SPI_HZ=4000000.
#pragma once

#if defined(__has_include)
#  if __has_include("sdkconfig.h")
#    include "sdkconfig.h"
#  endif
#endif

#if defined(CASIO_PROFILE_FULL) && defined(CASIO_PROFILE_LITE)
#  error "define only one of CASIO_PROFILE_FULL / CASIO_PROFILE_LITE"
#endif
#if !defined(CASIO_PROFILE_FULL) && !defined(CASIO_PROFILE_LITE)
#  if defined(CONFIG_IDF_TARGET_ESP32P4) || defined(ARDUINO_ESP32P4_DEV) || defined(ARDUINO_ESP32P4) || defined(ESP32P4)
#    define CASIO_PROFILE_FULL 1
#  else
#    define CASIO_PROFILE_LITE 1
#  endif
#endif

#ifdef CASIO_PROFILE_FULL
#  define CASIO_PROFILE_NAME "full"
#  define CASIO_PICK(lite, full) (full)
#else
#  define CASIO_PROFILE_NAME "lite"
#  define CASIO_PICK(lite, full) (lite)
#endif

// ---- display ----
#ifndef CASIO_DEFAULT_SPI_HZ
#define CASIO_DEFAULT_SPI_HZ  CASIO_PICK(1000000, 8000000)   // begin() default; the 8 MHz of the full profile is not verified on a real panel
#endif
#ifndef CASIO_DEFAULT_BLOCK
#define CASIO_DEFAULT_BLOCK   CASIO_PICK(0, 1)                // batched SPI transfers (one transaction per run, not per byte)
#endif
#ifndef CASIO_MAX_ICONS
#define CASIO_MAX_ICONS       CASIO_PICK(32, 64)
#endif
#ifndef CASIO_MAX_UFONTS
#define CASIO_MAX_UFONTS      CASIO_PICK(4, 8)
#endif
#ifndef CASIO_DEFAULT_SMOOTH
#define CASIO_DEFAULT_SMOOTH  CASIO_PICK(0, 1)                // smooth scaled text (setTextSmooth)
#endif

// ---- video / jpeg ----
#ifndef CASIO_JPEG_MAX_DIM
#define CASIO_JPEG_MAX_DIM    CASIO_PICK(1024, 2048)          // largest decoded (after the IDCT reduction) width / height
#endif
#ifndef CASIO_MJPEG_CHUNK
#define CASIO_MJPEG_CHUNK     CASIO_PICK(128, 1024)           // bytes read from the stream at a time
#endif

// ---- hardware JPEG decoder (ESP32-P4, ESP-IDF 5.3+) ----
#ifndef CASIO_HAS_HW_JPEG
#  if defined(CASIO_PROFILE_FULL) && defined(__has_include)
#    if __has_include("driver/jpeg_decode.h")
#      define CASIO_HAS_HW_JPEG 1
#    endif
#  endif
#endif
#ifndef CASIO_HAS_HW_JPEG
#  define CASIO_HAS_HW_JPEG 0
#endif

// ---- background display task (setAsync) ----
// FreeRTOS on ESP32 targets; on a PC the host tests define CASIO_HOST_ASYNC to use std::thread.
#ifndef CASIO_HAS_ASYNC
#  if defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM) || defined(CASIO_HOST_ASYNC)
#    define CASIO_HAS_ASYNC 1
#  else
#    define CASIO_HAS_ASYNC 0
#  endif
#endif
