// DSQWatch -- how many times this board has started. Kept in NVS under
// "squachy"/"boots", where older firmware kept it; the save on the SD card
// uses it to tell which of two copies is the newer (sd_save.cpp).
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>

namespace BootCount {
void     note();    // once a start, from setup()
uint32_t get();
}
