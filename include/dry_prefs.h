// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// Preferences that can be told not to write. While a setting is walked round
// to read its choices (ui_settings_grid.inc), nothing is saved.
#pragma once
#include <Preferences.h>
struct DryPrefs : public Preferences {
    static bool& dry() { static bool d = false; return d; }
    size_t putUChar(const char* k, uint8_t v)    { return dry() ? 1 : Preferences::putUChar(k, v); }
    size_t putBool(const char* k, bool v)        { return dry() ? 1 : Preferences::putBool(k, v); }
    size_t putUShort(const char* k, uint16_t v)  { return dry() ? 2 : Preferences::putUShort(k, v); }
    size_t putUInt(const char* k, uint32_t v)    { return dry() ? 4 : Preferences::putUInt(k, v); }
};
