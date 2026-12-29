// DSQWatch — which of the black box's kept sightings the LOG shows.
//
// The LOG is the engine's RAM ring (this boot) followed by every sighting the
// black box kept in flash. The flash has a record for every time a device was
// first seen or came back -- today's included -- so a device seen yesterday
// and again today showed twice, a grey KEPT row under its live one, and a
// device that comes and goes showed once per visit.
//
// This keeps one row per device (MAC + type): the live row if the ring has
// it, else its newest kept sighting. Built by one walk of the flash when the
// LOG opens and whenever the ring changes, at most once a second.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include "blackbox.h"

namespace LogIndex {

uint32_t key(const uint8_t* mac, uint8_t type);

// Rebuilds from the ring's keys and the black box as it is now. False when
// the memory for it could not be had; the LOG then shows every kept row, as
// it did before, rather than none.
//
// `tag` is asked about each row as it is kept, in order: three bits of the
// caller's own, so that sorting the history by kind later needs no second
// walk of the flash and no memory.
typedef uint8_t (*Tag)(uint16_t row, const BlackBox::DetRecord& r, void* ctx);
bool rebuild(const uint32_t* ringKeys, uint16_t ringN, Tag tag = nullptr, void* ctx = nullptr);

// The tag given to that row; 0 when there is none.
uint8_t tagOf(uint16_t row);

// Kept rows to show after the ring's.
uint16_t count();

// The row'th of them, as a position in the black box's newest-first list
// right now. Positions only move by records appended since the build, which
// all land at the newest end, so they stay exact between rebuilds.
bool position(uint16_t row, uint16_t& newestIdx);

// Frees the index; count() is then every kept row, unfiltered.
void release();

// Whether the last rebuild succeeded (for the fallback above).
bool filtering();

}  // namespace LogIndex
