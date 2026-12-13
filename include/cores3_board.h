#pragma once
#include <stdint.h>

namespace CoreS3 {
    int magneticHeading(uint32_t now);  // clockwise from magnetic north, -1 if unavailable
    void beginCardKB();
    uint8_t readCardKey();
    bool battery(uint8_t& percent, bool& charging);
    bool speakerPower(bool on);
}
