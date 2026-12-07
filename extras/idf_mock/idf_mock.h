#pragma once
#include <vector>
#include <stdint.h>
struct MockByte { uint8_t a0, cs, b; };
extern std::vector<MockByte> g_spi; extern int g_gpio[64], g_pinA0, g_pinCS, g_busInit, g_devAdd, g_maxChunk, g_clock, g_mode, g_badDma; extern uint64_t g_delayUs;
