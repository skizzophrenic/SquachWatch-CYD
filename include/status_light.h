// DSQWatch — the RGB LED on the back of the board, put to work.
//
// One light, several things that want it. The rules, highest first:
//
//   1. Off: LIGHT is OFF in settings.
//   2. A detection alert: three fast flashes, then steady for as long as the
//      alert card is up, then a one-second fade down.
//   3. Idle: off.
//
// The LED sits on GPIO 4 / 16 / 17 on the 2.8" and 3.2" CYD. Common anode, so
// the pin goes LOW to light. The 3.5" is unverified and the driver compiles to
// nothing on it: driving PWM onto a pin that turns out to be something else is
// how touch faults happen.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>

namespace StatusLight {

// What the main loop knows that the light needs. Filled in fresh every tick
// from the state machine's own variables, so the light never has to be told
// about a transition it might otherwise miss.
struct Context {
    bool     alert;         // the ALERT card is on screen
};

// True on a board whose LED pins are known. Everything below is a no-op
// elsewhere, so callers need not check.
bool available();

// Once in setup(), after Settings. Claims LEDC channels 3, 4 and 5; the
// backlight owns 0 to 2.
void begin();

// The red, green, blue sweep during the splash. Half a second.
void boot(uint32_t now);

// The settings TEST row: an alert, up and then fading, about four seconds, so
// the settings can be seen without waiting for a camera.
void test(uint32_t now);


// Every loop. Cheap: does its sums every 20 ms and nothing in between.
void tick(uint32_t now, const Context& c);

} // namespace StatusLight
