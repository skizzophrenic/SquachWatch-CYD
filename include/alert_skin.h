// DSQWatch — the alert card, as plain data.
//
// What it is, how near, the last minute of signal, what to do, or the way it
// took with you. ui_alert.cpp fills it from the live row; ui_serious.cpp draws
// it.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "state.h"

namespace AlertSkin {

enum class Verdict : uint8_t { NEW, MET, FOLLOWING, SPAM };
struct Stop {
    char time[8];
    char place[12];
    char dwell[10];
};
struct Card {
    Verdict verdict;
    const char* verdictWord;
    const char* typeLabel;
    const char* typeShort;
    uint8_t nStops;
    Stop stops[Detection::STOPS_N];
    int8_t rssi;
    const char* trend;
    bool trendUp;
    char who[48];
    char seen[48];
    const char* conf;   // SURE, LIKELY or MAYBE on its own
    uint8_t confLevel;  // 0 low, 1 medium, 2 high
    uint8_t queue;      // catches waiting behind this one
    const char* btn[5];
    bool sunk[5];
    bool picking;       // the four snooze chips are up
};

}  // namespace AlertSkin
