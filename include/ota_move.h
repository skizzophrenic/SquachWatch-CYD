#pragma once
// The WiFi move: a classic board on the two-slot storage map
// (partitions_ota.csv) moves itself onto the updater layout (a small updater
// program plus one 2.75 MB SquachWatch slot, partitions_updater.csv) with no
// USB cable. Built into the classic boards' two-slot builds with
// SQW_MOVE_TO="<env>" (the build whose updater it installs).
//
//   1. The updater (<env>-updater.bin, signed for "<env>:updater") is
//      downloaded into the half of storage SquachWatch is NOT running from,
//      and checked: signature, then the image itself.
//   2. The storage map at 0x8000 is rewritten. The one dangerous moment: a
//      4 KB erase and a 3 KB write, about a tenth of a second. Power lost
//      right then leaves a board that needs a USB install from
//      squachwatch.com. The screen says so before and during.
//   3. Running from app0: map B keeps SquachWatch where it is, as the one
//      big slot, with the updater behind it. Restart, done.
//      Running from app1: map A (the flasher's) puts the updater first; the
//      board restarts into it and it downloads SquachWatch for the big slot.
//
// Before step 2 nothing is lost by a power cut: the board starts as it was.
// After it, the updater retries until it has a SquachWatch to start.
#include <Arduino.h>
#include "ota_core.h"

#if defined(SQW_MOVE_TO) && !defined(SQW_UPDATER)
#define SQW_MOVE 1
#else
#define SQW_MOVE 0
#endif

namespace OtaMove {

enum class Phase : uint8_t {
    IDLE = 0,
    DOWNLOADING,   // the updater coming down into the spare half
    CHECKING,      // its signature and image
    MAP,           // rewriting the storage map: DO NOT UNPLUG
    DONE,          // restarting onto the new layout
};

#if SQW_MOVE
// This board is on the two-slot map and can move (SquachWatch is running
// from app0 or app1 and nothing is half-done).
bool can();
const char* target();               // SQW_MOVE_TO, e.g. "cyd-fast"
Phase phase();
// True when SquachWatch will have to be downloaded after the move (running
// from app1: map A). The screen says "about 3 minutes" rather than "a minute".
bool downloadsAfter();

OtaCore::Fail begin(uint32_t size, const uint8_t* sig, uint8_t sigLen);
bool write(const uint8_t* data, size_t len);
// Signature and image checked. Nothing on the board has changed yet.
OtaCore::Fail finish();
void abort();
// Steps 2 and 3. Only after finish(). On success the board restarts shortly.
OtaCore::Fail commit(const char* ssid, const char* pass, const char* version);
#else
inline bool can() { return false; }
inline Phase phase() { return Phase::IDLE; }
inline bool downloadsAfter() { return false; }
#endif

}  // namespace OtaMove
