// DSQWatch-Sim — SPI shim. Nothing here talks to a bus; the display
// and touch shims hold their state in memory, so every call is inert.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <cstdint>

// Bus selectors main.cpp names when constructing its own SPIClass.
#define FSPI 0
#define HSPI 2
#define VSPI 3

class SPIClass {
public:
    SPIClass(uint8_t = 0) {}
    void begin(int8_t = -1, int8_t = -1, int8_t = -1, int8_t = -1) {}
    void end() {}
    void setFrequency(uint32_t) {}
    uint8_t transfer(uint8_t v) { return v; }
    template <typename S> void beginTransaction(S) {}
    void endTransaction() {}
    void write(uint8_t) {}
    void writeBytes(const uint8_t*, uint32_t) {}
};
#define MSBFIRST  1
#define SPI_MODE0 0
struct SPISettings { SPISettings(uint32_t = 0, uint8_t = 0, uint8_t = 0) {} };
inline SPIClass SPI;
