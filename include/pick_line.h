// SquachWatch-CYD — a line he has not just said
//
// A plain roll of the dice said the same thing twice running about once in
// four from a pool of four. The last twelve lines are remembered, by address,
// and passed over; a pool too small to have a fresh one gives the one said
// longest ago.
#pragma once
#include <stdint.h>

namespace PickLine {

static const uint8_t KEEP = 12;

struct Memory {
    const char* said[KEEP] = {};
    uint8_t     at = 0;          // where the next one goes
    // 0 for the newest, KEEP for one not remembered.
    uint8_t age(const char* s) const {
        for (uint8_t k = 0; k < KEEP; k++) if (said[(at + KEEP - 1 - k) % KEEP] == s) return k;
        return KEEP;
    }
    void note(const char* s) { said[at] = s; at = (uint8_t)((at + 1) % KEEP); }
};

inline bool fresh(const Memory& m, const char* const* pool, int n) {
    for (int k = 0; k < n; k++) if (m.age(pool[k]) == KEEP) return true;
    return false;
}

// `roll` is any number at all; it says where in the pool to start looking.
inline const char* from(Memory& m, const char* const* pool, int n, uint32_t roll) {
    if (n <= 0) return "";
    const char* best = nullptr;
    int bestAge = -1;
    for (int k = 0; k < n; k++) {
        const char* s = pool[(roll % (uint32_t)n + (uint32_t)k) % (uint32_t)n];
        const int a = m.age(s);
        if (a > bestAge) { best = s; bestAge = a; }
        if (a == KEEP) break;
    }
    m.note(best);
    return best;
}

// How long a line stays up so it can be read to the end: a beat to notice it,
// then about seventeen letters a second.
inline uint32_t readMs(const char* s) {
    uint32_t n = 0;
    while (s && s[n]) n++;
    return 1200u + n * 60u;
}

}  // namespace PickLine
