// DSQWatch — the regulars: devices he sees day after day.
//
// A device seen on three different days gets a name from a short list --
// the Ring you pass every morning is Gary from then on -- and Squachy
// greets it like a neighbour. Thirty-two of them, kept in one small NVS blob;
// when the table is full the stranger not seen for longest makes room, and a
// named one only when there are no strangers left. Days come from the clock,
// so nothing becomes a regular until it is set.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include "state.h"

namespace Regulars {

static const uint8_t CAP        = 32;
static const uint8_t DAYS_TO_BE = 3;   // seen on this many days: a regular

void begin();
// A sighting (RAM only; called from the Bluetooth host task). Counts one
// per local day per device.
void note(const uint8_t* mac, DetectionType type);
// The same, for a given day number -- what the tests and the emulator use.
void noteOnDay(const uint8_t* mac, DetectionType type, uint32_t day);
// Writes the table back a while after it changed. From loop().
void tick(uint32_t now);

// The device's name, or null while it is not yet a regular.
const char* nameFor(const uint8_t* mac);
uint8_t     daysFor(const uint8_t* mac);
// True once, the first time a device crosses the line: it just got its name.
bool takeNewRegular(const uint8_t* mac);
uint8_t count();   // regulars (named) in the table
// The named ones, in table order, for the show's cast card: false past the end.
bool at(uint8_t i, const char*& name, uint8_t& days, DetectionType& type);

// The same one's last two weeks: bit 0 today, bit 13 the first of them.
uint16_t bitsAt(uint8_t i);
// One that was here every day of the last week and has not been seen today:
// its name and how many days it has been about. Null when nobody is missing.
const char* missing(uint8_t& days);

void reset();

}  // namespace Regulars
