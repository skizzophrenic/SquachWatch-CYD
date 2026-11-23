// Waveshare ESP32-S3-Touch-LCD-3.5 / -C: power chip, I/O expander, RTC.
// Kept out of main.cpp on purpose: every board port edits main.cpp's shared
// #if chains, and a block this size there conflicts with the next port.
#pragma once
#include <stdint.h>

namespace Ws35 {
    void     powerUp();            // first thing in setup(), before tft.init()
    void     rtcBegin();           // after Clock::begin()
    int      batteryPercent();     // the AXP2101's own gauge, -1 if it is not answering
    bool     charging();           // read from the chip, not guessed
    uint16_t batteryMv();          // 0 with no cell connected
}
