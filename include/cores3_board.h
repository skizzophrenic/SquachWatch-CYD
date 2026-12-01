#pragma once
#include <stdint.h>

namespace CoreS3 {
    bool battery(uint8_t& percent, bool& charging);
    bool speakerPower(bool on);
}
