// SquachWatch-CYD -- SQUAD MAP and its squad words, riding on squad messages
// (meshtalk.h), so it needs no new radio format. The text
// alphabet has no symbols to spare, so each is a word with a "!" a person
// would not type first:
//
//   WATCH! <12 hex> <B|W> <name>   share a watched device: the squad's boards
//                                  add it to their watch list (named "<who>
//                                  <name>") and tell the sharer when they see it
//   SEEN! <12 hex> [<lat> <lon>]   a squad board saw a device you shared, and
//                                  where, when it has a GPS fix
//   AT! <lat> <lon>                where a squad board is: a pin on SQUAD MAP
//
// A board without this code shows them as ordinary messages, which still
// read as what they are. This one shows a line in words in their place.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace SquadShare {

void begin();
// meshtalk.cpp, on a typed message from the squad, before it is shown:
// true when it was one of ours, with `body` rewritten into words.
bool onText(const uint8_t mac[6], const char* from, char* body, size_t cap, uint32_t now);
// loop(): applies shares that came in, raises their toasts.
void tick(uint32_t now);

// Shares a watched device (WatchList index i) with the squad as WATCH!.
bool shareWatch(uint8_t i, uint32_t now);
// A watch card fired for WatchList index i: tell whoever shared it.
void watchSeen(uint8_t i, uint32_t now);
// SQUAD MAP's SHARE SPOT: this board's GPS fix, if it has one.
bool shareSpot(uint32_t now);

struct Pin {
    bool     used = false;
    bool     mine = false;      // a sighting of a device this board shared
    char     who[13] = "";
    char     what[24] = "";     // "HERE" for an AT!, else the device's name
    int32_t  lat7 = 0, lon7 = 0;
    uint32_t at = 0;
};
static const uint8_t PIN_N = 12;
const Pin* pins(uint8_t& n);

// Parsing, for the host test.
bool parseCoord(const char* s, int32_t& out7);
void formatCoord(int32_t v7, char* out, size_t n);

}  // namespace SquadShare
