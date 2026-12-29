// DSQWatch — the regulars. See regulars.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "regulars.h"
#include "cold_ram.h"
#include "clock.h"
#include "watch_list.h"   // daysAt()
#include <Preferences.h>
#include <Arduino.h>
#include <string.h>

namespace Regulars {

namespace {

// Neighbours' names. Short, so they fit a LOG row beside the type, and the
// kind of name a doorbell would have if doorbells had names.
const char* const NAMES[] = {
    "Gary", "Deborah", "Carl", "Linda", "Terry", "Pam", "Doug", "Brenda",
    "Kevin", "Sheila", "Dennis", "Marge", "Glen", "Rhonda", "Bruce", "Janet",
    "Norm", "Dot", "Clive", "Bev", "Earl", "Phyllis", "Stan", "Judy",
    "Lyle", "Barb", "Wendell", "Trish", "Roger", "Gail", "Vern", "Nadine",
    "Keith", "Lois", "Todd", "Marlene", "Wayne", "Denise", "Bob", "Carol",
    "Neil", "Sandra", "Rick", "Peggy", "Chuck", "Elaine", "Walt", "Dolores",
};
const uint8_t NAMES_N = sizeof(NAMES) / sizeof(NAMES[0]);

struct __attribute__((packed)) Entry {
    uint8_t  mac[6];
    uint8_t  type;
    uint8_t  days;
    uint16_t lastDay;   // the local day it was last counted on; 0 = empty
    uint16_t bits;      // that day in bit 0, and the thirteen before it
    uint8_t  nameIdx;
    uint8_t  fresh;     // just crossed the line; cleared by takeNewRegular()
};
struct __attribute__((packed)) OldEntry {   // up to v1.56: sixteen of these, under KEY_OLD
    uint8_t  mac[6];
    uint8_t  type;
    uint8_t  days;
    uint32_t lastDay;
    uint8_t  nameIdx;
    uint8_t  fresh;
};

COLD_RAM Entry    s_t[CAP];
COLD_CLEAR(s_t);
bool     s_dirty   = false;
uint32_t s_changed = 0;
bool     s_began   = false;
Preferences s_prefs;
const char* NS  = "regulars";
const char* KEY = "tab2";
const char* KEY_OLD = "tab";

int find(const uint8_t* mac) {
    for (uint8_t i = 0; i < CAP; i++)
        if (s_t[i].lastDay && memcmp(s_t[i].mac, mac, 6) == 0) return i;
    // Kept backwards before v1.25.0 when it was a Bluetooth address (issue
    // #22); noteOnDay() turns a match found this way round the right way.
    for (uint8_t i = 0; i < CAP; i++) {
        if (!s_t[i].lastDay) continue;
        bool same = true;
        for (int b = 0; b < 6 && same; b++) same = (s_t[i].mac[b] == mac[5 - b]);
        if (same) return i;
    }
    return -1;
}

// A name nobody in the table has, starting from a hash of the address so
// the same device gets the same name on every board that meets it.
uint8_t pickName(const uint8_t* mac) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < 6; i++) { h ^= mac[i]; h *= 16777619u; }
    for (uint8_t k = 0; k < NAMES_N; k++) {
        const uint8_t idx = (uint8_t)((h + k) % NAMES_N);
        bool taken = false;
        for (uint8_t i = 0; i < CAP; i++) if (s_t[i].lastDay && s_t[i].nameIdx == idx) taken = true;
        if (!taken) return idx;
    }
    return (uint8_t)(h % NAMES_N);
}

}  // namespace

void begin() {
    memset(s_t, 0, sizeof s_t);
    s_prefs.begin(NS, false);
    size_t have = s_prefs.getBytesLength(KEY);
    if (have > sizeof s_t) have = sizeof s_t;
    if (have >= sizeof(Entry)) s_prefs.getBytes(KEY, s_t, have - have % sizeof(Entry));
    else {
        OldEntry old[16];
        have = s_prefs.getBytesLength(KEY_OLD);
        if (have > sizeof old) have = sizeof old;
        const size_t n = s_prefs.getBytes(KEY_OLD, old, have - have % sizeof(OldEntry)) / sizeof(OldEntry);
        for (size_t i = 0; i < n; i++) {
            Entry& e = s_t[i];
            memcpy(e.mac, old[i].mac, 6);
            e.type = old[i].type; e.days = old[i].days; e.nameIdx = old[i].nameIdx; e.fresh = old[i].fresh;
            e.lastDay = (uint16_t)old[i].lastDay; e.bits = e.lastDay ? 1 : 0;
        }
        // The old table goes only once the new one is safely down.
        if (n && s_prefs.putBytes(KEY, s_t, sizeof s_t) == sizeof s_t) s_prefs.remove(KEY_OLD);
    }
    s_began = true;
}

void noteOnDay(const uint8_t* mac, DetectionType type, uint32_t day) {
    if (!day) return;
    int i = find(mac);
    if (i < 0) {
        // The empty slot, else the one not seen for longest -- of the
        // strangers. One with a name goes only when all of them have one: a
        // busy day out used to push Gary off the end.
        int oldest = -1;
        for (uint8_t k = 0; k < CAP; k++) {
            if (!s_t[k].lastDay) { oldest = k; break; }
            if (oldest < 0) { oldest = k; continue; }
            const bool kn = s_t[k].days >= DAYS_TO_BE, on = s_t[oldest].days >= DAYS_TO_BE;
            if (kn != on ? on : s_t[k].lastDay < s_t[oldest].lastDay) oldest = k;
        }
        i = oldest;
        memset(&s_t[i], 0, sizeof(Entry));
        memcpy(s_t[i].mac, mac, 6);
        s_t[i].type    = (uint8_t)type;
        s_t[i].nameIdx = pickName(mac);
    } else if (memcmp(s_t[i].mac, mac, 6) != 0) {
        // Found the old way round: keep the name, store the address forwards.
        memcpy(s_t[i].mac, mac, 6);
        s_dirty = true;
        s_changed = millis();
    }
    if (s_t[i].lastDay == day) return;
    s_t[i].bits = (uint16_t)(WatchList::daysAt(s_t[i].bits, s_t[i].lastDay, (uint16_t)day) | 1u);
    s_t[i].lastDay = (uint16_t)day;
    if (s_t[i].days < 255) s_t[i].days++;
    if (s_t[i].days == DAYS_TO_BE) s_t[i].fresh = 1;
    s_dirty = true;
    s_changed = millis();
}

void note(const uint8_t* mac, DetectionType type) {
    if (!Clock::trusted()) return;
    noteOnDay(mac, type, Clock::localDay());
}

void tick(uint32_t now) {
    if (!s_began || !s_dirty || now - s_changed < 10000u) return;
    s_dirty = false;
    s_prefs.putBytes(KEY, s_t, sizeof s_t);
}

const char* nameFor(const uint8_t* mac) {
    const int i = find(mac);
    if (i < 0 || s_t[i].days < DAYS_TO_BE) return nullptr;
    return NAMES[s_t[i].nameIdx % NAMES_N];
}

bool at(uint8_t i, const char*& name, uint8_t& days, DetectionType& type) {
    uint8_t n = 0;
    for (uint8_t k = 0; k < CAP; k++) {
        if (!s_t[k].lastDay || s_t[k].days < DAYS_TO_BE) continue;
        if (n++ != i) continue;
        name = NAMES[s_t[k].nameIdx % NAMES_N]; days = s_t[k].days; type = (DetectionType)s_t[k].type;
        return true;
    }
    return false;
}

uint16_t bitsAt(uint8_t i) {
    uint8_t n = 0;
    for (uint8_t k = 0; k < CAP; k++) {
        if (!s_t[k].lastDay || s_t[k].days < DAYS_TO_BE || n++ != i) continue;
        return Clock::trusted() ? WatchList::daysAt(s_t[k].bits, s_t[k].lastDay, (uint16_t)Clock::localDay()) : s_t[k].bits;
    }
    return 0;
}

const char* missing(uint8_t& days) {
    if (!Clock::trusted()) return nullptr;
    const uint16_t today = (uint16_t)Clock::localDay();
    for (uint8_t k = 0; k < CAP; k++) {
        const Entry& e = s_t[k];
        if (!e.lastDay || e.days < DAYS_TO_BE || e.lastDay == today) continue;
        // Every day of the week before this one, and not today.
        if ((WatchList::daysAt(e.bits, e.lastDay, today) & 0xFE) != 0xFE) continue;
        days = e.days;
        return NAMES[e.nameIdx % NAMES_N];
    }
    return nullptr;
}

uint8_t daysFor(const uint8_t* mac) {
    const int i = find(mac);
    return i < 0 ? 0 : s_t[i].days;
}

bool takeNewRegular(const uint8_t* mac) {
    const int i = find(mac);
    if (i < 0 || !s_t[i].fresh) return false;
    s_t[i].fresh = 0;
    s_dirty = true;
    return true;
}

uint8_t count() {
    uint8_t n = 0;
    for (uint8_t i = 0; i < CAP; i++) if (s_t[i].lastDay && s_t[i].days >= DAYS_TO_BE) n++;
    return n;
}

void reset() {
    memset(s_t, 0, sizeof s_t);
    s_dirty = false;
    if (s_began) s_prefs.putBytes(KEY, s_t, sizeof s_t);
}

}  // namespace Regulars
