// SPECTRUM's sums in whole numbers, for a chip that has to work every decimal
// out by hand (the ESP32-C5: a sweep is 64 of these transforms). Held against
// the decimal ones in test/spectrum_test.cpp.
#pragma once
#include <stdint.h>
#include <math.h>
namespace SpectrumFix {
constexpr int N = 256;
struct Tables { int32_t c[N / 2], s[N / 2]; int16_t win[N]; uint8_t rev[N]; uint16_t log[65], exp[65]; };

inline void prepare(Tables& t) {
    const double PI2 = 6.283185307179586;
    for (int i = 0; i < N; i++) {
        t.win[i] = (int16_t)lround((0.5 - 0.5 * cos(PI2 * i / (N - 1))) * 4096);
        int r = 0; for (int b = 0; b < 8; b++) if (i & (1 << b)) r |= 128 >> b;
        t.rev[i] = (uint8_t)r;
    }
    for (int i = 0; i < N / 2; i++) { t.c[i] = (int32_t)lround(cos(PI2 * i / N) * 2147483647.0); t.s[i] = (int32_t)lround(-sin(PI2 * i / N) * 2147483647.0); }
    for (int i = 0; i <= 64; i++) { t.log[i] = (uint16_t)lround(log2(1 + i / 64.0) * 32768); t.exp[i] = (uint16_t)lround((pow(2, i / 64.0) - 1) * 32768); }
}
inline int32_t high(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 32); }

// A sample (-512..511) through the window, with twelve places after the point:
// the loudest there can be grows to 29 bits. Six were not enough, the rounding
// added up to more than a decibel near the floor.
inline int32_t point(const Tables& t, int i, int32_t v) { return v * t.win[i]; }

// In place; what goes in is in the order of rev[].
inline __attribute__((always_inline)) void fft(const Tables& t, int32_t* re, int32_t* im) {
    for (int i = 0; i < N; i += 2) {                     // the first round turns nothing
        const int32_t x = re[i + 1], y = im[i + 1];
        re[i + 1] = re[i] - x; im[i + 1] = im[i] - y; re[i] += x; im[i] += y;
    }
    for (int half = 2, step = N / 4; half < N; half <<= 1, step >>= 1)
        for (int k = 0; k < half; k++) {
            const int32_t c = t.c[k * step], s = t.s[k * step];
            for (int i = k; i < N; i += half * 2) {
                const int h = i + half;
                const int32_t x = (high(re[h], c) - high(im[h], s)) << 1, y = (high(re[h], s) + high(im[h], c)) << 1;
                re[h] = re[i] - x; im[h] = im[i] - y; re[i] += x; im[i] += y;
            }
        }
}
// A quarter of the power, so that the loudest there can be still fits.
inline uint32_t power(int32_t re, int32_t im) { return (uint32_t)(((uint64_t)((int64_t)re * re) + (uint64_t)((int64_t)im * im)) >> 26); }

// Decibels, 256 to one. db() of a power() and of a sum of them; back() is the other way.
constexpr int QUARTER = 1541;                            // 6.02 dB: power() is a quarter
inline int db(const Tables& t, uint64_t v) {
    v++;
    int e = 63 - __builtin_clzll(v);
    const uint32_t m = (uint32_t)(e >= 21 ? v >> (e - 21) : v << (21 - e)) & 0x1fffffu;       // what follows the leading one, 21 bits
    const int k = m >> 15;
    const int32_t l = (e << 15) + t.log[k] + (int32_t)(((t.log[k + 1] - t.log[k]) * (m & 0x7fff)) >> 15);
    return (int)(((int64_t)l * 98642 + (1 << 21)) >> 22) + QUARTER;     // 3.0103 * 256 / 32768
}
inline uint32_t back(const Tables& t, int q) {
    q -= QUARTER;
    if (q <= 0) return 0;
    const uint32_t l = (uint32_t)(((uint64_t)q * 2786635u) >> 16);      // log2, 15 places
    const uint32_t e = l >> 15, m = l & 0x7fff, k = m >> 9;
    if (e > 31) return 0xffffffffu;
    const uint32_t f = 32768u + t.exp[k] + (((t.exp[k + 1] - t.exp[k]) * (m & 511)) >> 9);
    return e >= 15 ? f << (e - 15) : f >> (15 - e);
}
}
