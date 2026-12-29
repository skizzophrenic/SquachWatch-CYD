// SquachWatch-CYD -- digits in glow tubes: the update countdown (ui_nudge.cpp)
// and the code two boards compare when one joins a squad (ui_invite.cpp).
#pragma once
#include <TFT_eSPI.h>

// Centred on cx, top at y; one digit is 34 by 53 pixels at k = 1. Anything
// that is not a digit is a tube that is out.
void tubeDigits(TFT_eSPI& t, int cx, int y, float k, const char* digits, uint32_t now);
