// DSQWatch — HUNT MODE: how strong the hunted target is, right now
// (DetectionEngine::huntMeter, hunt_meter.h). No magnetometer on this
// hardware, so this deliberately isn't a self-orienting compass -- it's
// a strength meter you sweep by hand/body the way real fox-hunting
// works with a plain omnidirectional receiver: rotate to find where
// the signal fades, walk toward where it doesn't.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include "detection.h"

void uiHuntInit(TFT_eSPI& t);
// `advance` is false on the second of the 3.5"'s two band passes -- the
// same frame drawn again -- so anything that steps by the call rather
// than by the clock must sit still for it. Other boards draw once.
void uiHuntTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance = true);
// What each button does. Which ones there are depends on what the screen is
// showing: the gauge or the "it changed its ID?" question.
enum class HuntAct : uint8_t {
    NONE,
    BACK,       // leaves with the hunt still running
    STOP,       // ends the hunt outright (DetectionEngine::clearHunt) and leaves
    NO, YES,    // the question's answers
    OPEN,       // the card of a serious catch made during the hunt
};
struct HuntBtn { HuntAct act; int16_t x, y, w, h; };
uint8_t uiHuntButtons(int w, int h, HuntBtn out[5]);
HuntAct uiHuntHit(int x, int y, int w, int h);
// The serious catch whose card is waiting, or null: a panel says so, with a
// button to open it.
void    uiHuntSetOffer(const Detection* d);
// True while the gauge is showing CAUGHT: at arm's length for two readings
// running. The status light reads it so the catch shows from the back of the
// board too.
bool uiHuntCaught();
