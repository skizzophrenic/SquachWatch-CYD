// SquachWatch-CYD -- how many times this board has started. Kept in NVS under
// "squachy"/"boots", where older firmware kept it; the save on the SD card
// uses it to tell which of two copies is the newer (sd_save.cpp).
#pragma once
#include <stdint.h>

namespace BootCount {
void     note();    // once a start, from setup()
uint32_t get();
}
