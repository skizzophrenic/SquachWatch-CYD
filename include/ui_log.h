// SquachWatch-CYD — log (list) screen
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

void uiLogInit(TFT_eSPI& t);
void uiLogLeave();                   // from loop() whenever the LOG is not up: lets its index go
void uiLogTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng);
void uiLogScroll(int delta);          // positive = scroll down (older)

// One row of the list, newest first, and how many rows there are. The first
// LOG_CAP of them are the engine's ring; past that they come from the black
// box, which is where the board's older sightings live now. A row read from
// flash is carried in a buffer of this screen's, so the pointer is good until
// the next call -- draw it or copy it, do not keep it.
const Detection* uiLogRow(const DetectionEngine& eng, int idx);
uint16_t         uiLogRowCount(const DetectionEngine& eng);

// Row index (0 = topmost visible, already adjusted for scroll) a tap
// at (x,y) falls within, or -1 if outside the list entirely -- used by
// main.cpp to open an entry's card. Needs a live
// TFT_eSPI& since row height depends on actual font metrics.
int uiLogRowAt(TFT_eSPI& t, int x, int y, int screenW, int screenH);
