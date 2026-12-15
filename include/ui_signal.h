// SquachWatch-CYD -- SIGNAL MODE: the pirate broadcast as a home screen.
//
// The fourth stop on MODE (normal -> desk -> TERMINAL -> SIGNAL). A late-night
// talk show that is really the detection log told better: Squachy hosts from a
// desk, every detection is a guest on the monitor (picture in picture, tap it
// for the real INFO card), a serious catch breaks in as BREAKING, the newsreel
// along the bottom runs the log, and between stories there are bumpers,
// commercials for the outfits, the signal weather (the WiFi channels) and the
// scores. The look is the boot intro's (src/updater_screen.cpp): ribbed
// panels, static, tears, jump cuts.
//
// Nothing here is a tape. The rundown is rebuilt from the log every loop, the
// lines are templates filled from the guest, and a small no-repeat memory
// keeps the same line from coming back next loop.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

void uiSignalInit(TFT_eSPI& t);
void uiSignalTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance = true);
// A fresh catch the main loop decided may interrupt: the show cuts to it.
void uiSignalBreaking(const Detection& d, uint32_t now);
// The guest on the monitor right now: its MAC, to find the row a tap opens
// (the show keeps copies; the log moves under it). nullptr when nobody is on.
const uint8_t* uiSignalStoryMac();
// Taps. The monitor opens the card; MODE (the chip on the strip) leaves;
// the host skips to the next segment.
bool uiSignalHitMonitor(int x, int y);
bool uiSignalHitMode(int x, int y, int screenW, int screenH);
void uiSignalSkip(uint32_t now);
