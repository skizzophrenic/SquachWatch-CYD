// DSQWatch -- one question panel for everything worth stopping for
//
// Settings and WHAT TO DETECT each ask before a tap that costs
// something. They ask the same way: what it WILL do, what it WON'T, a button
// that goes through with it and one that does not, each saying what it does.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
class TFT_eSPI;

namespace Ask {
struct Q {
    const char* title;
    const char* body;    // lines split by '\n'; one starting '+' is a WILL, '-' a WON'T, the rest are plain
    const char* yes;
    const char* no;      // the safe one: lit, and at the reflex end
    bool        red;     // the kind that takes something away
};
enum class Tap : uint8_t { NONE, YES, NO };
void draw(TFT_eSPI& t, const Q& q);
// Against the panel draw() last drew. Outside it is NO, unless buttonsOnly
// (the boards that aim a cursor); on it but off the buttons is NONE.
Tap  hit(int x, int y, bool buttonsOnly = false);
void button(bool yes, int16_t& x, int16_t& y, int16_t& w, int16_t& h);   // where one of its two is
// Words broken at spaces to maxW, from (x, y); returns how many lines. With
// draw off it only counts. Reads the text in place, whatever its length.
int  words(TFT_eSPI& t, const char* s, int x, int y, int maxW, int lineH, int maxLines, bool draw);
}
