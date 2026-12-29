// DSQWatch — the strips and the panel that say what alerts are doing
//
// Every screen that stops detection says so the same way, in gold, and says
// when it starts again. HUNT's offer to follow a new address gets the panel:
// what it is, what happens next, and one button.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include "state.h"

namespace Notice {

// Two lines (one on the short panels), its bottom edge at `bottom`. `frac` is
// how much of the wait is over, 0..256, or -1 for no bar. Returns its top.
int  strip(TFT_eSPI& t, int bottom, const char* head, const char* line, uint16_t col, int frac = -1);
int  stripH();
// The gold one. leftMs 0: until this screen closes.
int  paused(TFT_eSPI& t, int bottom, uint32_t leftMs, uint32_t wholeMs);

// The panel: what it is, what happened, and one button inside it.
void panel(TFT_eSPI& t, int bottom, DetectionType icon, const char* head, const char* line, uint16_t col, const char* btn);

}  // namespace Notice
