// SquachWatch-CYD — the strips and the panel that say what alerts are doing
//
// Every screen that stops detection says so the same way, in gold, and says
// when it starts again. A serious catch or a watched device that turns up
// while something else has the screen gets the panel: what it is, what
// happens next, and one button.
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
// One row for screens with their own layout: ALERTS PAUSED, and why or until when.
void pausedRow(TFT_eSPI& t, int x, int y, int w, const char* until);

enum class Kind : uint8_t { NONE, WATCH, BUSY };
void show(Kind k, DetectionType icon, const char* head, const char* line, const char* btn, uint16_t col, uint32_t ms);
void clear();
Kind up(uint32_t now);
// Drawn over the screen, its bottom at `bottom`; the button is inside it.
void draw(TFT_eSPI& t, uint32_t now, int bottom);
// 0 missed it, 1 the panel (puts it away), 2 its button.
int  hit(int x, int y, uint32_t now);
bool centre(int& x, int& y);        // its button, for the stick's cursor
// The same panel without the state, for a screen that keeps its own.
void panel(TFT_eSPI& t, int bottom, DetectionType icon, const char* head, const char* line, uint16_t col, const char* btn);

}  // namespace Notice
