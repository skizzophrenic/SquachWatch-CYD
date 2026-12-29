// SquachWatch-CYD — Squachy's diary (companion stats) screen
#pragma once
#include <TFT_eSPI.h>
#include "detection.h"

void uiDiaryInit(TFT_eSPI& t);

// Nothing to press but BACK, and a tap anywhere else goes back too.
void uiDiaryTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng);
