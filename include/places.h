// DSQWatch — places: where the board has been, as a count of stops.
//
// The alert card's trail ("it was at every stop") needs to know when you have
// moved somewhere else. What the board has to go by is
// the WiFi around it: the set of the strongest networks in earshot is a
// fingerprint of where you are, and when that set is replaced wholesale you
// have moved. A place is one such fingerprint; a new one starts when, for two
// checks in a row, fewer than a quarter of the place's anchor networks can
// still be heard.
//
// Pure arithmetic over what it is fed (host-tested): nothing here touches a
// radio. detection.cpp feeds it every beacon's BSSID and RSSI.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>

namespace Places {

static const uint8_t  CAP          = 8;      // places remembered; ids keep counting past it
static const uint8_t  ANCHOR_N     = 8;      // networks a place's fingerprint holds
static const uint32_t HEARD_MS     = 30000;  // a network heard this lately is still here
static const uint32_t CHECK_MS     = 15000;  // how often "did we move" is asked
static const uint8_t  MIN_ANCHORS  = 3;      // fewer networks than this: no fingerprint, no moving by WiFi

void begin();
// A beacon from an access point.
void noteBssid(const uint8_t* bssid, int8_t rssi, uint32_t nowMs);
// From loop(): decides whether the board has moved.
void tick(uint32_t nowMs);

// The place the board is at now: 1, 2, 3... (0 before anything was heard).
uint8_t  current();
uint32_t startMs(uint8_t id);        // when the board arrived there (0 if forgotten)
// Places begun between two minutes of uptime, inclusive: how many stops a
// device would have had to be at to be "at every stop".
uint8_t  countBetweenMin(uint16_t fromMin, uint16_t toMin);

// Bench and emulator: start a place by hand.
void forceNew(uint32_t nowMs);

void reset();

}  // namespace Places
