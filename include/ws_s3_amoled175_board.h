// SquachWatch-CYD -- the Waveshare ESP32-S3-Touch-AMOLED-1.75C's geometry.
//
// The panel is a 466x466 round AMOLED. The app does not draw at that size:
// it draws the T-Watch's 240x240 canvas (every layout keys off tft.width()
// and tft.height(), so the watch's screens come out right with no board code
// in them), and FramePush scales that canvas up by NUM/DEN and centres it in
// the disc. At 4/3 the canvas is a 320 px square, whose corners sit 226 px
// from the centre, inside the 233 px radius: nothing is clipped, so every
// button is reachable. The ring outside the square stays black.
//
// The canvas the app draws into is bigger than the 240 the UI sees. The frame
// is CANVAS (336) px square with the UI in a 240 px viewport at INSET (48) in
// it, so the UI keeps its place and size while the BACKGROUND art, which draws
// without the viewport, runs on to the round edge instead of stopping at a hard
// square (see Theme::RoundCanvas). The push scales the whole canvas by NUM/DEN:
// 448 px, centred, leaving a rim of about 9 px at the four points of the disc.
// Its corners fall outside the glass, which is the point.
//
// This header is pure arithmetic with no Arduino includes, so the host test
// (test/ws_amoled_geometry_test.cpp) can check the mapping that the push, the
// direct draws and the touch all share: a tap has to land on the pixel that
// was drawn there.
#pragma once
#include <stdint.h>

#ifndef SQW_ROUND_NUM
#define SQW_ROUND_NUM 4
#endif
#ifndef SQW_ROUND_DEN
#define SQW_ROUND_DEN 3
#endif

namespace WsAmoled {

static const int PANEL   = 466;                       // the panel's visible frame, square
static const int LOGICAL = 240;                       // the app's canvas, square
static const int NUM     = SQW_ROUND_NUM;
static const int DEN     = SQW_ROUND_DEN;
static const int PHYS    = LOGICAL * NUM / DEN;       // the scaled canvas on the panel: 320
// Even, because the CO5300 takes its address window without rounding: an odd
// start or width smears (see co5300_qspi.h).
static const int ORIGIN  = ((PANEL - PHYS) / 2) & ~1; // 72

// The whole canvas: CANVAS px square, the UI viewport inset INSET from each side.
static const int CANVAS        = 336;
static const int INSET         = (CANVAS - LOGICAL) / 2;                  // 48
static const int CANVAS_PHYS   = CANVAS * NUM / DEN;                      // 448
static const int CANVAS_ORIGIN = ((PANEL - CANVAS_PHYS) / 2) & ~1;        // 8

// A push span is this many logical rows: whole physical rows, even on both
// edges, and (at 240 wide) whole 32-pixel bursts, which is what FramePush
// wants of a span. 6 logical rows are 8 physical at 4/3.
static const int ROW_ALIGN = (DEN % 2) ? DEN * 2 : DEN;

static_assert(LOGICAL * NUM % DEN == 0, "the scaled canvas must be a whole number of pixels");
static_assert(PHYS <= PANEL, "the scaled canvas does not fit the panel");
static_assert((ROW_ALIGN * NUM / DEN) % 2 == 0 && (ROW_ALIGN * NUM) % DEN == 0,
              "a push span must be an even number of whole physical rows");
static_assert(((LOGICAL * ROW_ALIGN) % 32) == 0, "a push span must be whole 32-pixel bursts");
static_assert(CANVAS * NUM % DEN == 0 && CANVAS_PHYS <= PANEL, "the canvas must scale to whole pixels and fit");
static_assert(CANVAS % ROW_ALIGN == 0 && ((CANVAS * ROW_ALIGN) % 32) == 0 && (CANVAS & 3) == 0,
              "the canvas must be whole push spans and bursts");
static_assert(CANVAS_ORIGIN + INSET * NUM / DEN == ((PANEL - PHYS) / 2 & ~1) &&
              (INSET * NUM) % DEN == 0,
              "the UI viewport must land on the UI's own panel origin, so touch does not move");

// A logical coordinate to its panel pixel (the first one it covers). Rounded
// UP, to agree with the push, which gives panel pixel p the logical pixel
// floor(p * DEN / NUM): logical 1 starts at panel pixel 2 at 4/3, not 1.
inline int logicalToPhys(int v) { return ORIGIN + (v * NUM + DEN - 1) / DEN; }

// The same for the whole canvas: a canvas coordinate to its panel pixel.
inline int canvasToPhys(int v) { return CANVAS_ORIGIN + (v * NUM + DEN - 1) / DEN; }

// A panel pixel to the logical pixel drawn there. False outside the canvas:
// the black ring is not a touch target.
inline bool physToLogical(int px, int py, int& lx, int& ly) {
    px -= ORIGIN;
    py -= ORIGIN;
    if (px < 0 || py < 0 || px >= PHYS || py >= PHYS) return false;
    lx = px * DEN / NUM;
    ly = py * DEN / NUM;
    return true;
}

}  // namespace WsAmoled
