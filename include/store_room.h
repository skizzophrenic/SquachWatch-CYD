// How much room the settings store has left, and what to do when it has none.
//
// The store (NVS) is 20 KB on every board, and on one that runs Launcher it is
// shared: every firmware ever installed keeps things in it, and nothing takes
// them out again. When it is full a save fails without a sound, and settings
// are back at their defaults after every restart (issue #242). So a start that
// finds it full says so, and offers to clear what other firmware left behind.
#pragma once
#include <stdint.h>
#include "ui_ask.h"

namespace StoreRoom {
struct Room { uint16_t used, total; };     // entries of 32 bytes; total: what can really be filled
bool room(Room& r);

// SquachWatch's own, the chip's or Launcher's: never cleared. Every group the
// firmware saves in has to be in the list, and store_room_test reads the
// source to make sure of it.
bool ours(const char* group);

bool          wantAsk();                   // as good as full, and other firmware is why
const Ask::Q& question();
uint16_t      clearOthers();               // how many groups; the caller restarts the board
}
