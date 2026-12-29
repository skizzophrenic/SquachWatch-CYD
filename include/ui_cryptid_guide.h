// SquachWatch-CYD — the CRYPTID FIELD GUIDE, from Settings.
//
// One page for now: Mothman, undiscovered (two red eyes and a hint) or found
// (his picture, and what he gives). EQUIP puts him out as the pet once he is
// found. main.cpp owns the taps.
#pragma once
#include <TFT_eSPI.h>

enum class CryptidHit : uint8_t { NONE, BACK, EQUIP };

void uiCryptidGuideDraw(TFT_eSPI& t, uint32_t now);
CryptidHit uiCryptidGuideHit(TFT_eSPI& t, int x, int y);
