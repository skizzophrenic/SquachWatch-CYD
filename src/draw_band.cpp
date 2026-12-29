// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

#include "draw_band.h"

#if defined(CYD35)
namespace DrawBand {
// The whole screen until main() says otherwise, so a screen that has not been
// taught about bands draws exactly as it always did.
int16_t g_y0 = 0, g_y1 = 32767;
bool    g_on = true;
}
#endif
