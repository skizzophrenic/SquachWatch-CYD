// SquachWatch-CYD -- KARMA: one radio going by many network names.
//
// That is what a WiFi Pineapple's PineAP does -- it answers every name a phone
// asks for, and beacons a pool of names, from its one address -- and what an
// honest access point never does: 802.11 gives each network its own BSSID, so a
// multi-SSID router shows one address per name. Four distinct names from one
// address inside two minutes is the trip.
//
// A fixed table. Eviction takes the oldest address seen with one name before
// any with two or more, so a crowd of ordinary routers cannot push out the one
// that has started to vary. No radio and no clock in here, so
// test/karma_test.cpp can walk it through a crowd. By SteamWolfAU.
#pragma once
#include <stdint.h>
#include <string.h>

class Karma {
  public:
    static const uint8_t  CAP   = 24;
    static const uint8_t  NAMES = 4;
    static const uint32_t WINDOW_MS = 120000;

    // True once this address has gone by NAMES names, and on every frame from
    // it after, while it keeps transmitting.
    bool note(const uint8_t* bssid, const char* ssid, uint32_t ms) {
        const uint32_t now = ms | 1u;   // 0 marks an empty slot
        uint32_t h = 2166136261u;
        for (const char* p = ssid; *p; p++) { h ^= (uint8_t)*p; h *= 16777619u; }
        Entry* k = nullptr;
        Entry* victim = nullptr;
        for (uint8_t i = 0; i < CAP; i++) {
            Entry& e = _t[i];
            if (e.since && memcmp(e.bssid, bssid, 6) == 0) { k = &e; break; }
            // An empty slot first; then the oldest one-name address; then the
            // oldest of anything.
            if (!e.since) { if (!victim || victim->since) victim = &e; continue; }
            if (!victim) { victim = &e; continue; }
            if (!victim->since) continue;
            const bool vOne = victim->n <= 1, eOne = e.n <= 1;
            if (eOne != vOne) { if (eOne) victim = &e; continue; }
            if (now - e.seen > now - victim->seen) victim = &e;
        }
        if (!k) {
            k = victim;
            memset(k, 0, sizeof(*k));
            memcpy(k->bssid, bssid, 6);
            k->since = now;
        } else if (now - k->seen > WINDOW_MS || (!k->flagged && now - k->since > WINDOW_MS)) {
            // Quiet for a whole window, or a window gone by without tripping:
            // count again from this name.
            k->n = 0;
            k->flagged = false;
            k->since = now;
        }
        k->seen = now;
        if (k->flagged) return true;
        for (uint8_t i = 0; i < k->n; i++) if (k->names[i] == h) return false;
        k->names[k->n++] = h;
        if (k->n < NAMES) return false;
        k->flagged = true;
        return true;
    }

  private:
    struct Entry {
        uint8_t  bssid[6];
        uint8_t  n;                    // distinct names this window
        bool     flagged;
        uint32_t since;                // window start; 0 marks an empty slot
        uint32_t seen;                 // last frame
        uint32_t names[NAMES];         // FNV-1a of each name
    };
    Entry _t[CAP] = {};
};
