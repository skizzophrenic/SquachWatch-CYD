// DSQWatch-Sim — I2C shim. Reports no device on the bus: the emulated board
// is the 2.8" CYD, with the resistive XPT2046.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <cstdint>
#include <cstddef>

class TwoWire {
public:
    TwoWire(uint8_t = 0) {}
    bool begin(int = -1, int = -1, uint32_t = 0) { return true; }
    void end() {}
    void setClock(uint32_t) {}
    void beginTransmission(uint8_t) {}
    uint8_t endTransmission(bool = true) { return 2; }   // 2 = NACK on address: nothing there
    size_t write(uint8_t) { return 1; }
    size_t write(const uint8_t*, size_t n) { return n; }
    uint8_t requestFrom(uint8_t, uint8_t) { return 0; }
    int available() { return 0; }
    int read() { return -1; }
};
inline TwoWire Wire;
