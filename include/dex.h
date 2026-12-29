// DSQWatch -- all that is left of the SQUACHY-DEX.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include "state.h"
#include <stdint.h>

namespace Dex {
// The detection engine (detection.cpp, kept as it is) still reports every
// catch here; nothing records them any more.
inline void note(DetectionType, int8_t) {}
}  // namespace Dex
