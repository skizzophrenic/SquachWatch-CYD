// SquachWatch-CYD — OUTFITS: him in his own scenery, and the whole rack
// beside him. A tap on one puts it on; one that is not ours yet says what
// it takes, or that it is a secret.
#pragma once
#include <TFT_eSPI.h>

class DetectionEngine;

void uiOutfitInit(TFT_eSPI& t);
// eng is only needed so the player's chosen background can animate behind
// him -- SPECTRUM is the one background that reads live radio state.
// `advance` is false on the second of the 3.5"'s two band passes -- the
// same frame drawn again -- so anything that steps by the call rather
// than by the clock must sit still for it. Other boards draw once.
void uiOutfitTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance = true);

// What is under a point: a costume's index, one of the buttons, or -1.
enum { OUTFIT_BACK = 100, OUTFIT_RANDOM, OUTFIT_MORE };
int  uiOutfitHit(TFT_eSPI& t, int x, int y);
// Does what it says. True when the tap was BACK.
bool uiOutfitTap(TFT_eSPI& t, int x, int y);
