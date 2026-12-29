// SquachWatch-CYD — the alert card, as plain data.
//
// What it is, how near, the last minute of signal, what to do, or the way it
// took with you. ui_alert.cpp fills it from the live row; ui_serious.cpp and
// police_card.cpp draw it.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "state.h"

namespace AlertSkin {

enum class Verdict : uint8_t { NEW, MET, FOLLOWING, SPAM };
struct Stop {
    int16_t pos;        // where along the line, 0..1000
    char time[8];
    char place[12];
    char dwell[10];
    char leg[10];       // the distance from the stop before, or empty
};
struct Tick { char label[12]; bool on; };
struct Card {
    Verdict verdict;
    const char* verdictWord;
    const char* typeLabel;
    const char* typeShort;
    DetectionType type;
    uint8_t gadget;     // which hacker gadget (Theme::gadgetOf), 0 for its type's icon
    char owner[18];     // the chip: "AWAY 2 H", "WITH OWNER", or empty
    bool ownerAway;
    char ownerRow[20];  // the fact row, trackers only: "WITH OWNER", "AWAY 2 H", "NOT SET UP"; empty otherwise
    char met[24];       // "MET NEVER", a regular's name, "AT NIGHT"...
    uint8_t nStops;
    bool hereLast;      // the last stop is where the board is now
    Stop stops[Detection::STOPS_N];
    Tick ticks[4];
    int8_t spark[Detection::SPARK_N];   // oldest first
    uint8_t sparkN;
    int8_t rssi;
    const char* trend;
    bool trendUp;
    char who[48];
    char match[56];     // how sure, and why: "SURE: A POLICE CAMERA RADIO"
    char seen[48];
    const char* conf;   // SURE, LIKELY or MAYBE on its own
    const char* todo;   // what to do about it, one or two short lines
    const char* range;  // VERY CLOSE, NEAR or FAR
    uint8_t confLevel;  // 0 low, 1 medium, 2 high
    uint8_t queue;      // catches waiting behind this one
    const char* btn[5];
    const char* hot[5]; // the hotkey labels (the buttons' own words)
    bool sunk[5];
    bool picking;       // the four snooze chips are up
};

}  // namespace AlertSkin
