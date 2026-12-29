// SquachWatch-CYD -- the short name of each kind of device, for the live log.
// (All that is left of the SQUACHY-DEX.)
#pragma once
#include "state.h"
#include <stdint.h>

namespace Dex {
const char* shortName(DetectionType t);   // "GLASS", "STAG"

// The detection engine (detection.cpp, kept as it is) still reports every
// catch here; nothing records them any more.
inline void note(DetectionType, int8_t) {}
}  // namespace Dex
