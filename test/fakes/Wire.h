#pragma once
#include <stdint.h>
#include <vector>

#define OUTPUT 1
#define LOW 0
#define HIGH 1
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void delay(int) {}

struct WireFake {
    std::vector<uint8_t> reply;
    unsigned at = 0;
    int status = 0;
    void begin(int, int, uint32_t) {}
    void beginTransmission(uint8_t) {}
    void write(uint8_t) {}
    int endTransmission(bool = true) { return status; }
    size_t requestFrom(uint8_t, uint8_t) { at = 0; return reply.size(); }
    int read() { return at < reply.size() ? reply[at++] : -1; }
};
inline WireFake Wire;
