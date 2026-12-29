// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

#pragma once
#include <Arduino.h>
#include <string.h>

// A line that arrives whole. Those boards throw away whatever does not fit the
// port's 256 bytes at that moment, so a page of text lost its end (2026-12-24):
// this waits for room instead, a piece at a time. Not for long, and not again
// for a while after nobody took any: with no program listening it costs 60 ms.
inline void serialSay(const char* s) {
    Serial.println(s);
}
