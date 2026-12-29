// SquachWatch-CYD -- all that is left of the SQUACHY-DEX.
#pragma once
#include "state.h"
#include <stdint.h>

namespace Dex {
// The detection engine (detection.cpp, kept as it is) still reports every
// catch here; nothing records them any more.
inline void note(DetectionType, int8_t) {}
}  // namespace Dex
