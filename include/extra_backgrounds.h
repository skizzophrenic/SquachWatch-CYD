// SquachWatch-CYD -- WATERFALL, SERVER ROOM, ARCADE and PIPES.
//
// On the S3 boards (and the emulator) only: the classic CYDs' two-slot builds
// have no flash for them, so there they are never in the background ring
// (Settings::backgroundSelectable()) and drawExtraBackground() draws nothing.
#pragma once
#include <TFT_eSPI.h>
#include "settings.h"

// SQW_BG_PLUS is set in settings.h, next to the enum.

class DetectionEngine;

#if SQW_BG_PLUS
namespace Theme {
// The engine WATERFALL reads its channel activity from. drawActiveBackground()
// hands it over every frame; the screens that draw a background without one
// get the last one it gave.
void setExtraBackgroundEngine(const DetectionEngine* eng);
// Draws one of the four into rows [yStart, yEnd). False for any other
// background (or in a build without them), so the caller draws its own.
bool drawExtraBackground(TFT_eSPI& t, Settings::Background b, uint32_t now, int yStart, int yEnd);
// ARCADE: which cabinet is under (x, y), or -1 (none, another background, or
// not drawn in the last half second).
int arcadeCabinetAt(int x, int y, uint32_t now);
}
#else
// A build without them: nothing to draw, and nothing left in the firmware.
namespace Theme {
inline void setExtraBackgroundEngine(const DetectionEngine*) {}
inline bool drawExtraBackground(TFT_eSPI&, Settings::Background, uint32_t, int, int) { return false; }
inline int  arcadeCabinetAt(int, int, uint32_t) { return -1; }
}
#endif
