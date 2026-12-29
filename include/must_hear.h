// DSQWatch — the catches that must never be missed
//
// Every catch used to get one chance at the screen: the main screen looked at
// the newest one, for two seconds, and a police body camera heard behind an
// AirTag, during boot, with SETTINGS open or inside the busy-place breather
// went to the LOG without a word. It stayed silent for as long as it stayed
// in range, too, because only a device that has been gone can alert again.
//
// These types are owed a card until they get one. Detection::owed carries the
// debt; the rules are here, in plain code, so the host tests can hold them.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include "state.h"

namespace MustHear {

// How much a catch matters. 2: police gear, plate readers, gunshot sensors,
// skimmers, the owner's own patterns, and a tag that has come along with you. 1: hacking gear and smart
// glasses. Both are owed a card; at a hacker meetup the 1s are a crowd, so a
// 2 always goes ahead of them. 0: everything else.
//
// The weak grades stay out where they are really somebody else's: FLOCK's low
// one is a Wi-Fi module maker's prefix, SKIMMER's a hobby part's name, and
// HACKER's an address anybody can type in.
inline uint8_t rank(DetectionType t, Confidence c) {
    switch (t) {
        case DetectionType::AXON:
        case DetectionType::RAVEN:
        case DetectionType::ALPR:
        case DetectionType::MINE:    return 2;
        case DetectionType::FLOCK:
        case DetectionType::SKIMMER: return c != Confidence::LOW_CONF ? 2 : 0;
        case DetectionType::META:    return 1;
        case DetectionType::HACKER:  return c != Confidence::LOW_CONF ? 1 : 0;
        default:                     return 0;
    }
}
// Police officers' own gear: body cameras, in-car video and the holsters and
// chargers that go with them. Its card waits less for an open menu.
// Not Flock and other plate readers or gunshot sensors, which hang on poles and
// belong to towns, shops and tow trucks (asked for 2026-12-28), and not the
// Axon prefixes that are only a guess.
inline bool police(DetectionType t, Confidence c) { return t == DetectionType::AXON && c != Confidence::LOW_CONF; }
// A tag heard with you at two places or more, unless its own advert says its
// owner is right there (your keys, a friend in the car).
inline bool alongWithYou(const Detection& d) {
    switch (d.type) {
        case DetectionType::AIRTAG: case DetectionType::SAMSUNG_TAG:
        case DetectionType::GOOGLE_TAG: case DetectionType::TILE:
            return d.stops >= 2 && d.owner != OWNER_WITH;
        default: return false;
    }
}
inline uint8_t rank(const Detection& d) { return alongWithYou(d) ? 2 : rank(d.type, d.conf); }
inline bool    is(const Detection& d)   { return rank(d) != 0; }
// The flood rule (spam_watch.h) still holds hacking gear and glasses: a
// Flipper can advertise a new one of either every second. A tag cannot fake
// having been at your last stop, and police gear is worth the false alarm.
inline bool skipsFlood(const Detection& d) { return rank(d) == 2; }

// Detection::owed: nothing, a device that came back, a device never seen.
enum : uint8_t { PAID = 0, BACK = 1, FRESH = 2 };
inline void owe(Detection& row, bool fresh) {
    if (!is(row))                row.owed = PAID;
    else if (row.owed != FRESH)  row.owed = fresh ? FRESH : BACK;
}

// Called after every sighting: a tag already on the log becomes serious the
// moment it turns up at a second place, and is owed a card for it, once.
inline void noteAlong(Detection& row) {
    if ((row.told & TOLD_ALONG) || !alongWithYou(row)) return;
    row.told |= TOLD_ALONG;
    owe(row, false);
}

// A device already on the log, matched again by something stronger: a camera
// known only by its maker's prefix says its own name. The row takes the better
// grade, and is owed the card it was too weak for. True when it did, so the
// caller announces it. Never the other way: the next nameless frame from the
// same box does not make it a guess again.
inline bool surer(Detection& row, Confidence c) {
    if ((uint8_t)c <= (uint8_t)row.conf) return false;
    row.conf = c;
    row.told |= TOLD_SURER;
    owe(row, false);
    return true;
}

// A full log writes over its oldest row. When that is a serious one still
// around, or still owed its card, the least serious of the older half goes in
// its place: the rows between move up one, so the order stays true. `head` is
// the oldest.
inline uint8_t holds(const Detection& d) { return (d.active || d.owed) && !d.restored ? rank(d) : 0; }
inline void spare(Detection* log, uint8_t cap, uint8_t head) {
    uint8_t low = holds(log[head]), at = 0;
    for (uint8_t k = 1; low && k <= cap / 2; k++) {
        const uint8_t r = holds(log[(head + k) % cap]);
        if (r < low) { low = r; at = k; }
    }
    if (!at) return;
    const Detection out = log[(head + at) % cap];
    for (uint8_t j = at; j > 0; j--) log[(head + j) % cap] = log[(head + j - 1) % cap];
    log[head] = out;   // the one that goes
}

// The line behind a card: ahead of anything less serious, behind its equals.
// Returns where it goes, or -1 for no room.
inline int linePlace(const uint8_t* ranks, uint8_t n, uint8_t cap, uint8_t r) {
    uint8_t at = 0;
    while (at < n && ranks[at] >= r) at++;
    return at < cap ? at : -1;
}

// The Wi-Fi queue holds seven frames and is emptied once a picture. The last
// two places are kept for frames some signature knows, so a busy channel's
// ordinary traffic can never fill it up in front of a camera.
inline bool queueTakes(uint8_t used, uint8_t cap, bool known) {
    return used + (known ? 1 : 3) < cap;
}

}  // namespace MustHear
