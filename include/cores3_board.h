#pragma once
#include <stdint.h>

namespace CoreS3 {
    void beginCardKB();
    uint8_t readCardKey();
    bool battery(uint8_t& percent, bool& charging);
    bool speakerPower(bool on);
}
