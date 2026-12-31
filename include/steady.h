// SquachWatch-CYD — steady.h
//
// Is it coming closer, or is that just radio? One rule for every screen that
// says so. Header only, plain bytes, so test/places_test.cpp can try it.
//
// The old rule held one reading against the mean of the three before it, with a
// 3 dB band. Two boards left alone on a desk for six minutes (2026-12-31): about
// one time in five it said something was moving, and for the jumpiest Bluetooth
// device three times in four. A still device wobbles by more than 3 dB.
//
// This one holds the middle of the newest three against the middle of the six
// before them, and wants 7 dB: left alone in the same spot it did not say so once,
// and someone walking up is still noticed in about sixteen seconds.
// Anything stronger than -35 dBm counts as -35: it is within arm's reach, where
// the reading hops ten dB by itself and there is no closer to come.
#pragma once
#include <stdint.h>

namespace Steady {

static const uint8_t N = 9;        // readings it looks at, four seconds apart
static const int8_t  HERE = -35;   // dBm: as close as it gets

// The middle value; sorts what it is given.
inline int middle(int8_t* v, uint8_t n) {
    for (uint8_t i = 1; i < n; i++)
        for (uint8_t j = i; j && v[j] < v[j - 1]; j--) { const int8_t t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
    return n & 1 ? v[n / 2] : (v[n / 2] + v[n / 2 - 1]) / 2;
}

// 1 closer, -1 further, 0 holding or too soon to say. `v` is newest first.
inline int8_t moving(const int8_t* v, uint8_t n) {
    if (n < 6) return 0;
    if (n > N) n = N;
    int8_t a[3], b[N - 3];
    for (uint8_t i = 0; i < n; i++) (i < 3 ? a[i] : b[i - 3]) = v[i] > HERE ? HERE : v[i];
    const int by = middle(a, 3) - middle(b, (uint8_t)(n - 3)), band = n < N ? 8 : 7;
    return by >= band ? 1 : by <= -band ? -1 : 0;
}

// The same, for a list that keeps no history of its own.
struct Ring {
    int8_t  v[N];                  // newest first, the strongest of each four seconds
    uint8_t n, at;
    void take(int8_t rssi, uint32_t nowMs) {
        const uint8_t t = (uint8_t)(nowMs >> 12);
        if (n && at == t) { if (rssi > v[0]) v[0] = rssi; return; }
        for (uint8_t i = N - 1; i; i--) v[i] = v[i - 1];
        v[0] = rssi; at = t;
        if (n < N) n++;
    }
    int8_t trend() const { return moving(v, n); }
};

}  // namespace Steady
