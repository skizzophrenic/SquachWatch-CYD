#include "spectrum_model.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace SpectrumModel {
static uint8_t  *s_level, *s_peak;      // BINS of each, on the heap from reset(): nothing is held while SPECTRUM is closed
static uint16_t* s_busy;                 // 0..65535
static uint32_t s_sweeps, s_steadySince, s_floodSince;
static uint16_t s_steadyMhz;
static Verdict  s_v;

void reset() {
    if (!s_busy) { s_busy = (uint16_t*)malloc(BINS * 4); s_level = (uint8_t*)(s_busy + BINS); s_peak = s_level + BINS; }
    memset(s_busy, 0, BINS * 4);
    s_sweeps = s_steadySince = s_floodSince = 0; s_steadyMhz = 0;
    s_v = {}; s_v.kind = Kind::LISTENING; s_v.busyCh = 1; s_v.bestCh = 1;
}
uint16_t binMhz(int b) { return (uint16_t)(2402 + (b * 10 + 5) / 64); }
int mhzBin(int mhz) { int b = (mhz - 2402) * 64 / 10; return b < 0 ? 0 : b >= BINS ? BINS - 1 : b; }

void feed(int hop, const uint8_t* lv, const uint8_t* hits, uint8_t looks) {
    if (hop < 0 || hop >= HOPS || !looks) return;
    // Quick to settle at first, then about four seconds of memory.
    const int slow = s_sweeps < 4 ? 2 : s_sweeps < 16 ? 8 : s_sweeps < 48 ? 24 : 64;
    for (int i = 0; i < hopBins(hop); i++) {
        const int b = HOP_AT[hop] + i;
        s_level[b] = lv[i];
        if (lv[i] >= s_peak[b]) s_peak[b] = lv[i];
        else if (s_peak[b]) s_peak[b]--;
        const int32_t want = (int32_t)hits[i] * 65535 / looks;
        s_busy[b] = (uint16_t)(s_busy[b] + (want - (int32_t)s_busy[b]) / slow);
    }
}
const uint8_t* level() { return s_level; }
const uint8_t* peak()  { return s_peak; }
uint8_t busyPct(int b) { return b < 0 || b >= BINS ? 0 : (uint8_t)(((uint32_t)s_busy[b] * 100 + 32767) / 65535); }

uint8_t channelPct(int ch) {
    if (ch < 1 || ch > 13) return 0;
    // The middle 16 MHz, where a WiFi signal is flat; its own skirts and a
    // neighbour's do not count.
    const int mid = 2407 + ch * 5;
    const int a = mhzBin(mid - 8), z = mhzBin(mid + 8);
    uint32_t sum = 0;
    for (int b = a; b <= z; b++) sum += s_busy[b];
    return (uint8_t)((sum / (uint32_t)(z - a + 1) * 100 + 32767) / 65535);
}

void endSweep(uint32_t now) {
    if (++s_sweeps < 12) return;
    // The channel named stays named until another is clearly ahead: two that
    // are level would otherwise swap places every sweep. 1, 6 and 11 win a
    // near tie, being where networks really are.
    uint8_t pct[14], busy = 1, best = 1;
    for (int ch = 1; ch <= 13; ch++) {
        pct[ch] = channelPct(ch);
        if (pct[ch] > pct[busy]) busy = (uint8_t)ch;
    }
    for (int ch = 1; ch <= 11; ch += 5) {
        if (pct[ch] < pct[best]) best = (uint8_t)ch;
        if (busy != 1 && busy != 6 && busy != 11 && pct[ch] + 1 + pct[busy] / 8 >= pct[busy] && ch - busy < 5 && busy - ch < 5) busy = (uint8_t)ch;
    }
    if (s_sweeps == 12 || pct[busy] > pct[s_v.busyCh] + 1 + pct[s_v.busyCh] / 8) s_v.busyCh = busy;
    if (s_sweeps == 12 || pct[best] + 1 + pct[s_v.bestCh] / 8 < pct[s_v.bestCh]) s_v.bestCh = best;
    s_v.busyPct = pct[s_v.busyCh]; s_v.bestPct = pct[s_v.bestCh];
    // Something that never stops. WiFi leaves a gap after every packet and
    // Bluetooth never stays put, so 95% of all looks for eight seconds is
    // neither. At least 2 MHz wide: a thinner line is usually the board's own
    // clock leaking into its own antenna (the S3's sits at 2448).
    int runA = -1, bestA = 0, bestLen = 0, on = 0;
    for (int b = 0; b <= BINS; b++) {
        const bool full = b < BINS && s_busy[b] > 62258;
        if (full) { on++; if (runA < 0) runA = b; }
        else if (runA >= 0) { if (b - runA > bestLen) { bestLen = b - runA; bestA = runA; } runA = -1; }
    }
    const bool flood  = on >= BINS * 3 / 4;
    const bool steady = !flood && bestLen >= 13;
    const uint16_t mhz = binMhz(bestA + bestLen / 2);
    if (!flood) s_floodSince = 0; else if (!s_floodSince) s_floodSince = now | 1;
    if (!steady || (s_steadySince && (mhz > s_steadyMhz + 4 || mhz + 4 < s_steadyMhz))) s_steadySince = 0;
    if (steady && !s_steadySince) { s_steadySince = now | 1; s_steadyMhz = mhz; }
    if (s_floodSince && now - s_floodSince > 3000)         s_v.kind = Kind::FLOODED;
    else if (s_steadySince && now - s_steadySince > 8000) { s_v.kind = Kind::STEADY; s_v.mhz = s_steadyMhz; if (steady) s_v.wide = (uint8_t)((bestLen * 10 + 32) / 64); }
    else if (s_v.busyPct >= 3)                             s_v.kind = Kind::BUSY;
    else                                                   s_v.kind = Kind::QUIET;
}
const Verdict& verdict() { return s_v; }

void headline(char* a, int an, char* b, int bn) {
    switch (s_v.kind) {
        case Kind::LISTENING:
            snprintf(a, an, "LISTENING..."); snprintf(b, bn, "Give it a second."); break;
        case Kind::QUIET:
            snprintf(a, an, "IT'S QUIET"); snprintf(b, bn, "Nobody home on 2.4 GHz."); break;
        case Kind::BUSY:
            snprintf(a, an, "BUSIEST: CH %u  %u%%", s_v.busyCh, s_v.busyPct);
            snprintf(b, bn, "Best for your router: CH %u  %u%%", s_v.bestCh, s_v.bestPct); break;
        case Kind::STEADY:
            snprintf(a, an, "NON-STOP AT %u MHz", s_v.mhz);
            snprintf(b, bn, "WiFi takes breaths. Analog camera?"); break;
        case Kind::FLOODED:
            snprintf(a, an, "THE BAND IS FLOODED");
            snprintf(b, bn, "Jammer, or something very broken."); break;
    }
}
}
