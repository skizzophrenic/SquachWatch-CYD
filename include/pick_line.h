// SquachWatch-CYD — a line he has not just said
//
// A plain roll of the dice said the same thing twice running about once in
// four from a pool of four. Then twelve lines were remembered, and at one every
// half minute the same ones still came round in ten (measured 2026-12-26). Now
// it is a hundred and twenty, two bytes each, made from the line's address; a
// pool too small to have a fresh one gives the one said longest ago.
#pragma once
#include <stdint.h>

namespace PickLine {

static const uint8_t KEEP = 120;

struct Memory {
    uint16_t said[KEEP] = {};
    uint8_t  at = 0;          // where the next one goes
    static uint16_t mark(const char* s) { const uintptr_t a = (uintptr_t)s; const uint16_t m = (uint16_t)(a ^ (a >> 16)); return m ? m : 1; }
    // 0 for the newest, KEEP for one not remembered.
    uint8_t age(const char* s) const {
        const uint16_t m = mark(s);
        for (uint8_t k = 0; k < KEEP; k++) if (said[(at + KEEP - 1 - k) % KEEP] == m) return k;
        return KEEP;
    }
    void note(const char* s) { said[at] = mark(s); at = (uint8_t)((at + 1) % KEEP); }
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
