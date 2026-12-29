// DSQWatch -- everything printed so far, out of the port: before a restart.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <Arduino.h>
static inline void serialFlush() {
    Serial.flush();
}
