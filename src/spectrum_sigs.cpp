#include "spectrum_sigs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "spectrum_model.h"
namespace SpectrumSigs {
using SpectrumModel::BINS;
static int      s_n;
static uint32_t s_cellAt, s_sweeps;
static uint16_t s_heard;                 // a bit per slot: heard in this half second
// The hoppers: when each 5 MHz of the band last had a thin burst in it.
static uint16_t s_hopRate;               // bursts a sweep, x256, lately
static uint16_t s_burst[6]; static uint8_t s_burstLv[6]; static int s_bursts;
// Zigbee's sixteen channels, 2405 + 5k: thin things that keep to one of them.
static uint32_t s_zigAt;
// An oven: wide, there about half the time, and never quite in the same place.
static uint16_t s_ovenDuty; static uint16_t s_ovenMhz; static uint8_t s_ovenHalf;
static uint32_t s_ovenAt;
// The tables, on the heap from reset() on.
struct Tab { Sig sig[MAX]; uint32_t hopAt[16], zigSeen[16]; uint8_t zig[16], oven[44]; };   // oven: hits by middle, 2438 up
static Tab* A;

// ---- how well it fits ----
struct Match { const char* name; uint8_t wLo, wHi, dLo, dHi; int8_t hop, move; uint8_t best; };
static const Match M[] = {
    { "WIFI ROUTER",        14, 22,  1, 95, 0, 0, 97 },
    { "WIFI HOTSPOT",       14, 22,  1, 40, 0, 0, 55 },
    { "ANALOG CAMERA",       4, 18, 95, 100, 0, 0, 82 },
    { "VIDEO BABY MONITOR",  3, 10, 90, 100, 0, 0, 64 },
    { "MICROWAVE",           6, 40, 25, 75, 0, 1, 80 },
    { "BAD MOTOR",          10, 80, 10, 80, 0, 1, 41 },
    { "BLUETOOTH",           1,  2,  0, 60, 1, 0, 93 },
    { "WIRELESS MOUSE",      1,  2,  0, 12, 1, 0, 60 },
    { "GAME PAD",            1,  2,  4, 40, 1, 0, 50 },
    { "SMART HOME GEAR",     2,  3,  0, 20, 0, 0, 60 },
    { "JAMMER",             60, 80, 90, 100, 0, 0, 90 },
    { "BROKEN MICROWAVE",   40, 80, 60, 100, 0, 1, 40 },
};
const char* matchName(uint8_t m) { return m < sizeof M / sizeof *M ? M[m].name : ""; }
static int fit(int v, int lo, int hi, int slack) {      // % : 100 inside, down to 10 `slack` outside
    const int d = v < lo ? lo - v : v > hi ? v - hi : 0;
    const int f = 100 - d * 90 / slack;
    return f < 10 ? 10 : f;
}
static void judge(Sig& s) {
    static const uint8_t own[] = { 10, 2, 4, 0, 6, 9 };
    const int me = own[(int)s.kind], w = s.half ? s.half * 2 : 1;
    const bool hop = !s.half, move = s.kind == Kind::MICROWAVE;
    s.altPct[0] = s.altPct[1] = 0; s.alt[0] = s.alt[1] = 255;
    for (int i = 0; i < (int)(sizeof M / sizeof *M); i++) {
        int f = M[i].best * fit(w, M[i].wLo, M[i].wHi, 8) / 100 * fit(s.duty, M[i].dLo, M[i].dHi, 40) / 100;
        if ((M[i].hop != 0) != hop)   f /= 8;
        if ((M[i].move != 0) != move) f /= 4;
        if (i == me) { s.sure = (uint8_t)f; continue; }
        if (f > s.altPct[0]) { s.alt[1] = s.alt[0]; s.altPct[1] = s.altPct[0]; s.alt[0] = (uint8_t)i; s.altPct[0] = (uint8_t)f; }
        else if (f > s.altPct[1]) { s.alt[1] = (uint8_t)i; s.altPct[1] = (uint8_t)f; }
    }
    // Something else can fit nearly as well, never better: the name has the rest of the evidence behind it.
    if (s.altPct[0] >= s.sure) s.altPct[0] = s.sure ? s.sure - 1 : 0;
    if (s.altPct[1] > s.altPct[0]) s.altPct[1] = s.altPct[0];
}

// ---- the list ----
uint16_t key(const Sig& s) {
    // A camera or a bulb is told apart by where it sits, WiFi by its channel.
    const int at = s.kind == Kind::WIFI ? s.ch : s.kind == Kind::CAMERA || s.kind == Kind::ZIGBEE ? (s.mhz - 2400) / 4 + 1 : 0;
    return (uint16_t)(((int)s.kind + 1) << 8 | at);
}
bool same(uint16_t a, uint16_t b) {
    const int d = (a & 255) - (b & 255), slack = a >> 8 == (int)Kind::WIFI + 1 ? 2 : 1;
    return a >> 8 == b >> 8 && d <= slack && d >= -slack;
}
int count() { return s_n; }
const Sig& at(int i) { return A->sig[i < 0 || i >= MAX ? 0 : i]; }
int find(uint16_t k) { for (int i = 0; i < s_n; i++) if (key(A->sig[i]) == k) return i; return -1; }
void name(const Sig& s, char* out, int n) {
    static const char* const N[] = { "JAMMER", "ANALOG CAMERA", "MICROWAVE", "", "BLUETOOTH", "SMART HOME GEAR" };
    if (s.kind == Kind::WIFI) snprintf(out, n, "WIFI ON CH %u", s.ch); else snprintf(out, n, "%s", N[(int)s.kind]);
}
static void drop(int i) {
    memmove(&A->sig[i], &A->sig[i + 1], sizeof(Sig) * (size_t)(s_n - 1 - i));
    s_heard = (uint16_t)((s_heard & ((1u << i) - 1)) | ((s_heard >> (i + 1)) << i));
    s_n--;
}
static void heard(Kind k, int ch, int mhz, int half, int duty, bool here, uint32_t now) {
    Sig s = {}; s.kind = k; s.ch = (uint8_t)ch; s.mhz = (uint16_t)mhz; s.half = (uint8_t)half;
    int i = -1;
    for (int j = 0; j < s_n && i < 0; j++) {
        const int d = A->sig[j].mhz - mhz;
        if (A->sig[j].kind == k && (k == Kind::WIFI ? A->sig[j].ch == ch : k == Kind::CAMERA || k == Kind::ZIGBEE ? d > -4 && d < 4 : true)) i = j;
    }
    if (i < 0) {
        if (s_n == MAX) { if (k > Kind::MICROWAVE) return; drop(MAX - 1); }
        for (i = s_n; i > 0 && (A->sig[i - 1].kind > k || (A->sig[i - 1].kind == k && A->sig[i - 1].mhz > mhz)); i--) A->sig[i] = A->sig[i - 1];
        s_heard = (uint16_t)((s_heard & ((1u << i) - 1)) | ((s_heard >> i) << (i + 1)));
        s.since = now; A->sig[i] = s; s_n++;
    }
    Sig& o = A->sig[i];
    o.half = (uint8_t)half; o.duty = (uint8_t)duty; o.seen = now;
    if (k != Kind::CAMERA) o.mhz = (uint16_t)mhz;       // a camera keeps the spot it was found at, and its key with it
    if (here) s_heard |= (uint16_t)(1u << i);
    judge(o);
}

void reset() {
    if (!A) A = (Tab*)malloc(sizeof *A);
    memset(A, 0, sizeof *A);
    s_n = 0; s_cellAt = s_sweeps = 0; s_heard = 0; s_hopRate = 0; s_bursts = 0; s_zigAt = 0;
    s_ovenDuty = 0; s_ovenAt = 0; s_ovenMhz = 2455; s_ovenHalf = 5;
}
int bursts() { return s_bursts; }
uint16_t burstMhz(int i)  { return s_burst[i]; }
uint8_t burstLevel(int i) { return s_burstLv[i]; }

// The runs of something in this sweep: thin ones on their own are hoppers and
// bulbs, wide ones that fit no WiFi channel may be an oven.
static void runs(uint32_t now) {
    const uint8_t* v = SpectrumModel::level();
    s_bursts = 0;
    int thin = 0, wideLen = 0, wideAt = 0;
    for (int b = 0; b < BINS;) {
        if (v[b] < 22) { b++; continue; }
        const int a = b; int top = 0;
        while (b < BINS && v[b] >= 22) { if (v[b] > top) top = v[b]; b++; }
        const int len = b - a, mid = a + len / 2, mhz = SpectrumModel::binMhz(mid);
        if (len >= 3 && len <= 16) {
            // Alone: quiet a megahertz either side, or it is the edge of something wider.
            bool alone = true;
            for (int d = 6; d <= 12; d++) if ((a - d >= 0 && v[a - d] > 14) || (b + d < BINS && v[b + d] > 14)) alone = false;
            if (!alone) continue;
            thin++;
            if (s_bursts < 6) { s_burst[s_bursts] = (uint16_t)mhz; s_burstLv[s_bursts++] = (uint8_t)top; }
            A->hopAt[(mhz - 2402) / 5 & 15] = now | 1;
            const int k = (mhz - 2405 + 2) / 5, off = mhz - 2405 - k * 5;
            // 2425 and 2480 are where every Bluetooth gadget advertises: no telling a bulb there.
            if (len >= 8 && k >= 0 && k < 16 && off >= -1 && off <= 1 && k != 4 && k != 15) { if (A->zig[k] < 250) A->zig[k] += 4; A->zigSeen[k] = now; }
        } else if (len >= 32 && len < 256 && mhz >= 2438 && mhz < 2482 && len > wideLen) { wideLen = len; wideAt = mid; }
    }
    s_hopRate = (uint16_t)(s_hopRate + ((thin * 256) - (int)s_hopRate) / 48);
    if (now - s_zigAt > 2000) { s_zigAt = now; for (uint8_t& z : A->zig) if (z) z--; }
    // A WiFi channel is about 18 MHz wide and sits on its own middle.
    bool wide = wideLen > 0;
    if (wide) {
        const int mhz = SpectrumModel::binMhz(wideAt);
        const int off = (mhz - 2407 + 2) % 5 - 2;
        if (wideLen >= 90 && wideLen <= 150 && off >= -1 && off <= 1) wide = false;
        else {
            uint8_t& h = A->oven[mhz - 2438 < 0 ? 0 : mhz - 2438 > 43 ? 43 : mhz - 2438];
            if (h < 250) h += 4;
            s_ovenMhz = (uint16_t)(s_ovenMhz + (mhz - (int)s_ovenMhz) / 2);
            const int half = wideLen * 10 / 128;
            s_ovenHalf = (uint8_t)(s_ovenHalf + (half - (int)s_ovenHalf) / 2);
        }
    }
    s_ovenDuty = (uint16_t)(s_ovenDuty + ((wide ? 65535 : 0) - (int)s_ovenDuty) / 48);
    if (now - s_ovenAt > 1000) { s_ovenAt = now; for (uint8_t& h : A->oven) h -= (uint8_t)((h + 7) / 8); }
}

static int bandLevel(int mhz, int half) {     // the middle level across it, this sweep
    const uint8_t* v = SpectrumModel::level();
    const int a = SpectrumModel::mhzBin(mhz - half), z = SpectrumModel::mhzBin(mhz + half);
    int sum = 0; for (int b = a; b <= z; b++) sum += v[b];
    return sum / (z - a + 1);
}
static int bandBusy(int from, int to) {       // tenths of a percent
    int sum = 0, n = 0;
    for (int b = from; b <= to; b++, n++) sum += SpectrumModel::busyPct(b);
    return n ? sum * 10 / n : 0;
}

void endSweep(uint32_t now) {
    if (now - s_cellAt >= 500) {
        s_cellAt = now;
        for (int i = 0; i < s_n; i++) A->sig[i].cells = A->sig[i].cells << 1 | (s_heard >> i & 1);
        s_heard = 0;
    }
    runs(now);
    if (++s_sweeps < 16) return;
    const SpectrumModel::Verdict& v = SpectrumModel::verdict();
    if (v.kind == SpectrumModel::Kind::FLOODED) {
        heard(Kind::JAMMER, 0, 2442, 40, 100, true, now);
    } else {
        const bool cam = v.kind == SpectrumModel::Kind::STEADY;
        if (cam) heard(Kind::CAMERA, 0, v.mhz, v.wide < 2 ? 1 : v.wide / 2, 99, true, now);
        // An oven: many middles, none of them a favourite.
        bool oven = false;
        int sum = 0, one = 0, two = 0, spots = 0;
        for (uint8_t h : A->oven) { sum += h; if (h) spots++; if (h > one) { two = one; one = h; } else if (h > two) two = h; }
        oven = sum >= 60 && spots >= 5 && (one + two) * 10 < sum * 6 && s_ovenDuty > 13000 && s_ovenDuty < 60000;
        if (oven)
            heard(Kind::MICROWAVE, 0, s_ovenMhz, s_ovenHalf < 3 ? 3 : s_ovenHalf, s_ovenDuty / 656, bandLevel(s_ovenMhz, 3) > 14, now);
        // WiFi: the busiest channels, no two closer than four apart, each
        // busy right across its width.
        int pct[14]; bool taken[14] = { false };
        for (int c = 1; c <= 13; c++) {
            const int m = 2407 + 5 * c, a = SpectrumModel::mhzBin(m - 8), q = (SpectrumModel::mhzBin(m + 8) - a) / 4;
            int all = 0, low = 1000;
            for (int k = 0; k < 4; k++) { const int p = bandBusy(a + k * q, a + (k + 1) * q); all += p; if (p < low) low = p; }
            pct[c] = low * 5 >= all / 2 ? all / 4 : 0;            // the quietest quarter at least 40% of the rest
            if (cam && v.mhz > m - 12 && v.mhz < m + 12) pct[c] = 0;
        }
        for (;;) {
            int best = 0, sc = 15;
            for (int c = 1; c <= 13; c++) if (!taken[c]) { const int s = pct[c] + (c % 5 == 1 && pct[c] ? pct[c] / 2 + 5 : 0) + (find((uint16_t)(((int)Kind::WIFI + 1) << 8 | c)) >= 0 ? pct[c] / 3 : 0); if (s > sc) { sc = s; best = c; } }
            if (!best) break;
            for (int c = 1; c <= 13; c++) if (c > best - 4 && c < best + 4) taken[c] = true;
            // Its neighbours are the same signal, heard a little to one side.
            for (int i = s_n - 1; i >= 0; i--) if (A->sig[i].kind == Kind::WIFI && A->sig[i].ch != best && A->sig[i].ch > best - 4 && A->sig[i].ch < best + 4) drop(i);
            heard(Kind::WIFI, best, 2407 + 5 * best, 9, pct[best] / 10 ? pct[best] / 10 : 1, bandLevel(2407 + 5 * best, 7) > 14, now);
        }
        int places = 0; for (uint32_t t : A->hopAt) if (t && now - t < 5000) places++;
        if (places >= 6 && s_hopRate > 20) heard(Kind::BLUETOOTH, 0, 2442, 0, s_hopRate > 512 ? 60 : s_hopRate * 60 / 512, s_bursts > 0, now);
        int rest = 0; for (uint8_t z : A->zig) rest += z;
        for (int k = 0; k < 16; k++) if (A->zig[k] >= 16 && A->zig[k] * 3 > rest) heard(Kind::ZIGBEE, 0, 2405 + 5 * k, 1, 2, now - A->zigSeen[k] < 500, now);
    }
    // Gone: twenty seconds without it, sooner for the ones that never stop.
    for (int i = s_n - 1; i >= 0; i--)
        if (now - A->sig[i].seen > (A->sig[i].kind <= Kind::CAMERA ? 6000u : 20000u)) drop(i);
}
}
