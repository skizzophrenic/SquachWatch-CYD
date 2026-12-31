// SquachWatch-CYD — the setup window: the one that says an update is out.
//
// It stands in front of the main screen on the first frame after the intro,
// whenever the boot check or a squad member turned up something newer. It
// exists because the old announcement was a line Squachy spoke, and two
// boards in the room talking to each other painted over it before it could
// be read. A window waits instead: nothing else draws until it is answered,
// or until a minute has gone by with nobody there.
//
// It was SYSTEM PROPERTIES until v2.0, with three tabs, and the one thing
// anybody wanted from it -- what is new -- was behind the second. Now it is
// one page: an old setup program, run by an actual wizard.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class SysPropsHit : uint8_t {
    NONE,       // nothing under that finger
    UPDATE_NOW, // download and install it, now
    CLOSE       // LATER, the close box, or a tap outside the window
};

void        uiSysPropsInit(TFT_eSPI& t);
void        uiSysPropsTick(TFT_eSPI& t, uint32_t now);
// Where a cursor should stop: UPDATE NOW, then LATER. For the boards with no
// touch panel.
uint8_t     uiSysPropsStops(TFT_eSPI& t, int16_t* xs, int16_t* ys, uint8_t cap);
SysPropsHit uiSysPropsTouch(TFT_eSPI& t, int x, int y);
