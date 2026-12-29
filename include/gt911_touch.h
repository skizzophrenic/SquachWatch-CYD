// DSQWatch — GT911 capacitive touch, on the ESP32-2432S032C and the
// ESP32-3248S035C.
//
// A probe at boot, then a raw read that the caller feeds into TouchFit. The
// GT911 reports panel pixels, so on these boards the fit is the identity and
// nothing ever needs calibrating.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>

namespace Gt911 {
    // Begins Wire and runs the wake dance. Returns true if a GT911 answered.
    bool begin();
    bool present();
    // One contact, in panel pixels. False when no finger is down.
    bool read(uint16_t& x, uint16_t& y);
    uint8_t address();
}
