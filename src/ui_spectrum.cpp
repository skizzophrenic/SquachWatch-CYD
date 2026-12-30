#include "settings.h"
#include "ui_spectrum.h"
#include <Preferences.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "spectrum_model.h"
#include "spectrum_sigs.h"
#include "squachy.h"
#include "strip_canvas.h"
#include "fast_sprite.h"
#if defined(ESP32)
#include <esp_heap_caps.h>
#include <esp32-hal-psram.h>
#endif
// Every dot of these four pages is worked out here, forty strips a second and up:
// quick code over small code, for this file only.
#if defined(ESP32)
#pragma GCC optimize("O2")
#endif
#define SMALL __attribute__((noinline, optimize("Os")))      // for what is worked out once a picture, or is only words
using namespace SpectrumModel;
namespace Sig = SpectrumSigs;
using SK = SpectrumSigs::Kind;

// ---- colours ----
constexpr uint16_t WH = rgb(255, 255, 255), BLK = 0, CY = rgb(0, 255, 255), PK = rgb(255, 113, 206), VP = rgb(255, 45, 123), VY = rgb(255, 250, 148),
                   GR = rgb(0, 255, 0), AM = rgb(255, 166, 0), RD = rgb(255, 0, 0), SH = rgb(130, 130, 140), DK = rgb(38, 34, 50), PU = rgb(173, 130, 255),
                   VB = rgb(0, 206, 255), TB = rgb(8, 0, 24);
constexpr uint16_t U_BG = rgb(9, 8, 20), U_S1 = rgb(22, 20, 42), U_S2 = rgb(38, 35, 68), U_LN = rgb(58, 54, 96), U_MU = rgb(160, 155, 192),
                   U_TX = rgb(246, 244, 255), U_ID = rgb(92, 96, 156), U_OK = rgb(98, 222, 130), U_NO = rgb(255, 180, 60);
static const uint16_t KC[] = { rgb(255, 84, 84), rgb(255, 180, 60), rgb(255, 122, 190), rgb(72, 214, 232), rgb(112, 160, 255), rgb(98, 222, 130) };   // by Sig::Kind
static const uint16_t ICON[][9] = {
    { 0x3FC, 0x7FE, 0x4F2, 0x4F2, 0x79E, 0x3FC, 0x168, 0x168, 0x000 }, { 0x000, 0x7F8, 0xFFD, 0xE1F, 0xCCF, 0xE1F, 0xFFD, 0x7F8, 0x180 },
    { 0xFFF, 0x809, 0xBE9, 0xBEB, 0xBE9, 0xBEB, 0x809, 0xFFF, 0x606 }, { 0x0F0, 0x3FC, 0x606, 0xCF3, 0x1F8, 0x30C, 0x060, 0x0F0, 0x060 },
    { 0x060, 0x070, 0x378, 0x1F8, 0x0E0, 0x1F8, 0x378, 0x070, 0x060 }, { 0x0F0, 0x1F8, 0x3FC, 0x3FC, 0x1F8, 0x0F0, 0x0F0, 0x000, 0x0F0 },
};
// ramp(): five stops, p 0..1
static uint16_t ramp(const uint16_t* st, int n, float f) {
    if (f <= 0) return st[0];
    if (f >= .999f) return st[n - 1];
    f *= n - 1; const int k = (int)f; return mixc(st[k], st[k + 1], (int)((f - k) * 32));
}
static uint16_t heat(int v) {                  // v: 0..100
    static const uint16_t st[] = { 0, rgb(90, 0, 123), rgb(255, 0, 123), rgb(255, 194, 0), rgb(255, 255, 255) };
    return ramp(st, 5, v / 75.f);
}
static uint32_t hashi(int a, int b, int c = 0) { return ((uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u) * 2654435761u; }
static float hashf(int a, int b, int c = 0) { return (hashi(a, b, c) >> 8) / 16777216.f; }
static int hashn(int n, int a, int b, int c = 0) { return (int)((uint64_t)(hashi(a, b, c) >> 8) * (unsigned)n >> 24); }      // hashf() * n, cut to a whole number
// What is worked out for every column or every dot is worked out in whole
// numbers: the ESP32-C5 has no decimals of its own, and they were a quarter of
// every picture there. A sine, for one: once, and then turned on by as much
// again each time.
struct Spin {
    int32_t s, c, ds, dc;                      // 30 places after the point
    Spin(float at, float by) : s((int32_t)(sinf(at) * 1073741824.f)), c((int32_t)(cosf(at) * 1073741824.f)), ds((int32_t)(sinf(by) * 1073741824.f)), dc((int32_t)(cosf(by) * 1073741824.f)) {}
    void on() { const int32_t q = (int32_t)(((int64_t)s * dc + (int64_t)c * ds) >> 30); c = (int32_t)(((int64_t)c * dc - (int64_t)s * ds) >> 30); s = q; }
    int of(int n, int more) const { return (int)((((int64_t)more << 30) + (int64_t)n * s) / (1 << 30)); }      // more + n times the sine
};
constexpr float Q20 = 1048576.f;               // 20 places after the point, for a spot along a row,
constexpr int   HAIR = 200;                    // and a hair more, so that the start of a cell never falls in the one before
template <class T> static T clampv(T v, T a, T b) { return v < a ? a : v > b ? b : v; }

// ---- what the reader has set ----
enum { CITY, SCAN, SWEEP, WAVE, PAGES };
static struct {
    float   lo = 2402, span = 80, mark = -1;   // MHz; mark < 0: none
    uint8_t look = 0, page = CITY, tab = 0;
    bool    hold = false, watch = true, peak = true, sheet = false;
    int     back = 0;                          // rows ago
    float   yaw = 0; bool swing = true;
    int8_t  press = -1;                        // the key under the finger
    uint16_t pick = 0; uint32_t pickAt = 0;    // the scanner's own choice
} V;
static float bx(float mhz, int w) { return (mhz - V.lo) / V.span * w; }
static bool  seen(float mhz, float half = 0) { return mhz + half > V.lo && mhz - half < V.lo + V.span; }
static void  pan(float d) { V.lo = clampv(V.lo + d, 2402.f, 2482 - V.span); }
static void  zoom(int d, float at = -1) {      // round the marker, or `at`
    const float c = V.mark >= 0 ? V.mark : at >= 0 ? at : V.lo + V.span / 2;
    V.span = clampv(d > 0 ? V.span / 2 : V.span * 2, 10.f, 80.f);
    V.lo = clampv(c - V.span / 2, 2402.f, 2482 - V.span);
}

// ---- histories ----
constexpr int HC = 256, RC = 128, SET = 4;     // a row of the past; a wave, and the rows from one to the next
static Strip    S;
static TFT_eSPI* s_panel = nullptr;
static uint8_t* s_hist = nullptr;              // HC cells of 4 bits a row, a ring of s_histN rows
static int      s_histN = 0, s_histHead = 0, s_histHave = 0;
static uint8_t* s_ridge = nullptr;             // RC levels a wave
static int      s_ridgeN = 0, s_ridgeHead = 0, s_ridgeHave = 0;
struct Place { uint8_t magic, n; uint16_t key[Sig::MAX * 2]; uint8_t base[RC]; };
struct Say { char a[40], b[48]; uint16_t c; };
constexpr int NAMED = 24, COINS = 14, PIECES = 48;
struct Named { uint16_t key; uint8_t name; uint8_t pad; };
// Everything SPECTRUM keeps is on the heap: these screens are a boot of their
// own, and a running board has nothing to spare for them.
#if defined(TAB5) || !defined(ESP32)
constexpr int COLS = 800;                      // the widest this is drawn: the Tab5 is 640 across, the emulator goes to 800
#else
constexpr int COLS = 480;
#endif
// What he can do on a wave. From HAND on he stays on the water.
enum class Trick : uint8_t { NONE, UP, DOWN, TWICE, RING, SWAP, GRAB, SHARK, HAND, TUBE, WET };
constexpr uint16_t TRICK_PTS[] = { 0, 50, 50, 120, 60, 40, 30, 200, 80, 100, 0 };
constexpr float WET_S = 2.5f;                  // how long he is in the water
struct Work {
    uint16_t sm[BINS];                         // the level, smoothed, 8.8
    uint8_t  smv[BINS], top[BINS], usual[RC];
    uint8_t  a[COLS], b[COLS], c[COLS];
    int16_t  y[COLS], y2[COLS];           // (all the above: worked out once a frame)
    uint16_t known[Sig::MAX * 2];         // WATCH: who was here when it began
    struct {
        float x, vx, y, v, was, best; int air, since; uint32_t score;
        float hx[4], hy[4];                    // where he was, the last four rows
        float gotAt, landAt; uint8_t got, hop; // a coin, the end of a jump; the last hop heard
        struct { uint32_t id; uint8_t mhz; } coin[COINS];      // on which wave, and where
        float upAt, len, showAt, fellAt; uint16_t pts; Trick trick, show; uint8_t turn; bool poke, flip2;      // what he is doing, and what he did
    } surf;
    Named    name[NAMED];
    uint16_t lut[2][64];                  // the look's colors, and the same on a scan line; in wire order
    uint16_t seen[128]; uint8_t bright[128];   // colors met lately, and how bright each is
    uint32_t still;                       // what the keys and the words over them said last (see same())
    uint16_t sent[PIECES][8]; uint8_t next;   // what is on the glass, in eighths of a strip, and which strip goes out regardless
    Place    place;
    Say      say;
};
static Work* K = nullptr;
static uint32_t s_n = 0, s_now = 0, s_watchAt = 0;
static float    s_t = 0;
static uint32_t s_tick = 0, s_drawn = 0;       // when the last row came in, and the last frame went out
// A row comes in every 80 ms or so, whenever the listening and the drawing let
// it. What moves goes by a steady clock instead: this many rows behind the
// newest, about one of them.
static float    s_rowMs = 80, s_behind = 1;
static int      s_knownN = 0;

static const uint8_t* histRow(int ago) { return s_hist + (size_t)HC / 2 * ((s_histHead + ago) % s_histN); }
static inline int cell(const uint8_t* row, int c) { return c & 1 ? row[c >> 1] & 15 : row[c >> 1] >> 4; }   // 0..15, seven half-dB each
static const uint8_t* ridgeRow(int ago) { return s_ridge + (size_t)RC * ((s_ridgeHead + ago) % s_ridgeN); }
// SURF REPORT's sea comes in: a wave rises at the horizon when it is heard and
// is seaDeep() waves on its way to the front. What stands at the front is a
// curve through the last one to arrive and its neighbours, so nothing there
// ever jumps: not a buoy, not a surfer.
static int seaDeep() { return s_ridgeN - 3; }
static const uint8_t* seaRow(int ago) { static const uint8_t FLAT[RC] = {}; return ago < s_ridgeHave ? ridgeRow(ago) : FLAT; }
struct Curve {
    const uint8_t* q[4]; int w[4];             // the arrived one is q[1]
    Curve(int ago, float t) {
        const float a = t * t, b = a * t, f[4] = { (2 * a - b - t) / 2, (3 * b - 5 * a + 2) / 2, (4 * a - 3 * b + t) / 2, (b - a) / 2 };
        for (int i = 0; i < 4; i++) { q[i] = seaRow(ago + 1 - i); w[i] = (int)lroundf(f[i] * 256); }
    }
    int at(int k) const { const int v = q[0][k] * w[0] + q[1][k] * w[1] + q[2][k] * w[2] + q[3][k] * w[3]; return v < 0 ? 0 : v > 100 * 256 ? 100 * 256 : v; }     // 8.8
};

// ---- the names people gave ----
static const char* const NAMES[] = { "MY ROUTER", "NEIGHBOR", "MY GADGET", "WATCH THIS", "WORK STUFF", "NO IDEA" };
static const char NVS_NS[] = "sqspec";
static int nameOf(uint16_t key) { for (auto& n : K->name) if (n.key == key) return n.name; return -1; }
static void nameIt(uint16_t key, int name) {
    int at = -1;
    for (int i = 0; i < NAMED && at < 0; i++) if (K->name[i].key == key) at = i;
    for (int i = 0; i < NAMED && at < 0; i++) if (!K->name[i].key) at = i;
    if (at < 0) { memmove(K->name, K->name + 1, sizeof K->name - sizeof *K->name); at = NAMED - 1; }   // full: the oldest goes
    K->name[at].key = key; K->name[at].name = (uint8_t)name;
    Preferences p; if (p.begin(NVS_NS, false)) { p.putBytes("names", K->name, sizeof K->name); p.end(); }
}

static void sweepRow(uint32_t now);
static void placeLoad();
static void guyEnd();
static void pagesBegin();
static void pagesEnd();
static bool pagesReady();
static uint8_t s_lutLook;
// The chip's own memory first, while it leaves this much: every dot of a page is
// worked out from these, and out in PSRAM that took a 2.8" S3 twice as long.
// The radio is still to start, and the ESP32-C5's takes 38 KB of it.
#if defined(CONFIG_IDF_TARGET_ESP32C5)
constexpr size_t SPARE = 62 * 1024;
#elif defined(CONFIG_IDF_TARGET_ESP32P4)
// None of it here. The radio is a second chip, and the link to that wants all
// there is: with 28 KB left for it a Tab5's never answered, and with 120 it
// did, but no capture came through. (With all of it, 89 are free as it runs.)
constexpr size_t SPARE = 1024 * 1024;
#else
constexpr size_t SPARE = 28 * 1024;
#endif
static void* grab(size_t n) {
    void* p = nullptr;
#if defined(ESP32)
    if (psramFound()) {
        if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > n + SPARE) p = heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!p) p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    }
#endif
    if (!p) p = malloc(n);
    if (p) memset(p, 0, n);
    return p;
}
SMALL void uiSpectrumEnd() {
    S.end(); free(s_hist); free(s_ridge); free(K); s_hist = s_ridge = nullptr; K = nullptr; pagesEnd(); guyEnd();
}
SMALL bool uiSpectrumInit(TFT_eSPI* panel, int w, int h) {
    uiSpectrumEnd();
    s_panel = panel;
#if defined(ESP32)
    const bool roomy = psramFound();
#else
    const bool roomy = true;
#endif
    s_histN = roomy ? 192 : 96; s_ridgeN = roomy ? 26 : 17;
    s_histHead = s_histHave = s_ridgeHead = s_ridgeHave = 0; s_n = s_watchAt = 0; s_knownN = 0;
    // The strip first: it is the one big piece.
    // Tall strips where there is room: the picture is painted once for each.
    if (!(w >= 640 && S.begin(panel, w, h, 40)) && !S.begin(panel, w, h, roomy && w < 480 ? 32 : 20)) return false;
#if defined(CYD35) || defined(NM_CYD_C5)
    S.halve();
#endif
    K = (Work*)grab(sizeof(Work));
    s_ridge = (uint8_t*)grab((size_t)RC * s_ridgeN);
    pagesBegin();
    s_hist = (uint8_t*)grab((size_t)HC / 2 * s_histN);     // last: big, and the least read
    if (!K || !s_hist || !s_ridge || !pagesReady()) { uiSpectrumEnd(); return false; }
    K->surf.x = .5f; for (float& x : K->surf.hx) x = .5f; s_lutLook = 255;
    s_tick = 0; s_rowMs = 80; s_behind = 1;
    memset(K->name, 0, sizeof K->name);
    placeLoad();
    Preferences p;
    if (p.begin(NVS_NS, true)) {
        p.getBytes("names", K->name, sizeof K->name);
        V.look = p.getUChar("look", 0) % 5; V.page = p.getUChar("page", 0) % PAGES; if (Settings::serious()) V.page = SWEEP;
        p.end();
    }
    return true;
}
static void keep(const char* k, uint8_t v) { Preferences p; if (p.begin(NVS_NS, false)) { p.putUChar(k, v); p.end(); } }

static bool known(uint16_t key) { for (int i = 0; i < s_knownN; i++) if (Sig::same(K->known[i], key)) return true; return false; }
static void watchFrom(uint32_t now) { s_watchAt = now | 1; s_knownN = 0; }

SMALL static void surferRow() {
    // The surfer: he rides the busiest channel, and goes for the coins that come
    // in near it. A coin is a hopper heard, on the wave that was new just then.
    auto& u = K->surf; const uint32_t id = s_n / SET; const int deep = seaDeep();
    if (Sig::bursts()) u.hop = (uint8_t)(Sig::burstMhz((int)(s_n % (uint32_t)Sig::bursts())) - 2402 + 1);
    if (s_n % SET == 0 && id % 2 == 0) { auto& c = u.coin[id / 2 % COINS]; c.id = u.hop ? id : 0; c.mhz = (uint8_t)(u.hop - 1); u.hop = 0; }
    const float busy = 5 + 5 * verdict().busyCh; float want = busy + 5 * sinf(s_t * .7f); int soon = 6;
    for (auto& c : u.coin) if (c.id) {
        const int left = deep - (int)(id - c.id);              // waves still to come before it is here
        if (left > 0 && left < soon && fabsf(c.mhz - busy) < 15) { soon = left; want = c.mhz; }
        if (left > 0) continue;
        if (fabsf(c.mhz / 80.f - u.x) < .1f) { u.got = u.air > 2 ? 25 : 10; u.score += u.got; u.gotAt = s_t; }
        c.id = 0;
    }
    u.vx += (want / 80 - u.x) * .014f - u.vx * .24f; u.x += u.vx;              // he leans into it, and out of it
    // What he stands on is as wide as his board. He goes off the top of a swell.
    const Curve sea(deep, (float)(s_n % SET) / SET); int sum = 0;
    for (int i = -6; i <= 6; i++) sum += sea.at(clampv((int)(u.x * RC) + i, 0, RC - 1));
    const float g = sum / (13 * 256.f), up = g - u.was; u.was = g; u.since++;
    const bool wet = u.fellAt > 0 && s_t - u.fellAt < WET_S;
    auto done = [&](bool ok) {
        u.show = ok ? u.trick : Trick::WET; u.pts = ok ? TRICK_PTS[(int)u.trick] : 0; u.score += u.pts; u.showAt = s_t;
        if (!ok) u.fellAt = s_t;
        u.trick = Trick::NONE; u.since = 0;
    };
    if (u.trick >= Trick::HAND && s_t - u.upAt > u.len) done(true);
    if (u.y <= g + .5f) {
        u.y = g; u.air = 0;
        if (wet || u.trick != Trick::NONE) u.poke = false;             // busy
        else if (u.poke || u.since > 60 || (u.since > 22 && up > -.2f && up < .15f && g > 22)) {
            u.turn++; u.since = 0; u.upAt = s_t; u.flip2 = false;
            const Verdict& vd = verdict(); const bool cam = u.turn % 2 && vd.kind == Kind::STEADY && fabsf(vd.mhz - 2402 - u.x * 80) < 16;
            if (!u.poke && !cam && u.turn % 5 == 3 && channelPct(vd.busyCh) >= 10) { u.trick = Trick::TUBE; u.len = 3.6f; }
            else if (!u.poke && !cam && u.turn % 7 == 5) { u.trick = Trick::HAND; u.len = 2.6f; }
            else {
                static const Trick JUMP[] = { Trick::UP, Trick::SWAP, Trick::DOWN, Trick::GRAB, Trick::RING };
                u.v = cam ? 9.5f : (u.poke ? 7 : 5) + hashf(s_n, 3) * (u.poke ? 2 : 4); u.y += u.v;
                u.len = u.v / .375f * s_rowMs / 1000;
                u.trick = cam ? Trick::SHARK : JUMP[(int)(hashf(u.turn, 5) * 4.99f)];
                if (u.v > 8.3f && (u.trick == Trick::UP || u.trick == Trick::DOWN)) u.trick = Trick::TWICE;
            }
            u.poke = false;
        }
    } else {
        // Another tap on his way up is another flip, if there is time for it.
        if (u.poke) { u.poke = false; if (u.trick != Trick::NONE && u.trick < Trick::SHARK && s_t - u.upAt < u.len * .6f) { u.flip2 = u.trick == Trick::DOWN; u.trick = Trick::TWICE; } }
        u.v -= .75f; u.y += u.v; u.air++; if (u.y - g > u.best) u.best = u.y - g;
        if (u.y < g) {
            if (u.air > 5) u.landAt = s_t;
            u.y = g; u.v = 0;
            // The sea comes up to meet him: with half a flip to go he goes in.
            if (u.trick != Trick::NONE && u.trick < Trick::HAND) done(s_t - u.upAt > u.len * .7f && (u.trick == Trick::SHARK || hashf(s_n, 9) > .07f));
        }
    }
    u.hx[s_n & 3] = u.x; u.hy[s_n & 3] = u.y;
}
SMALL void uiSpectrumPushRow(uint32_t now) {
    s_now = now;
    if (!K || V.hold) return;
    if (s_tick && now - s_tick < 500) s_rowMs = clampv(s_rowMs + ((float)(now - s_tick) - s_rowMs) * .08f, 20.f, 400.f);
    s_n++; s_t = now / 1000.f; s_tick = now; s_behind = fminf(s_behind + 1, 3);
    const uint8_t* lv = level(); const uint8_t* pk = peak();
    for (int b = 0; b < BINS; b++) {
        K->sm[b] = (uint16_t)(K->sm[b] + ((int)(pk[b] << 8) - (int)K->sm[b]) * 7 / 32);
        const int v = K->sm[b] >> 8; K->smv[b] = (uint8_t)(v > 100 ? 100 : v);
        if (K->smv[b] >= K->top[b]) K->top[b] = K->smv[b]; else if (!(s_n & 15) && K->top[b]) K->top[b]--;
    }
    s_histHead = (s_histHead + s_histN - 1) % s_histN; if (s_histHave < s_histN) s_histHave++;
    uint8_t* row = s_hist + (size_t)HC / 2 * s_histHead;
    for (int c = 0; c < HC; c += 2) {
        auto q = [&](int i) { int v = lv[2 * i] > lv[2 * i + 1] ? lv[2 * i] : lv[2 * i + 1]; v /= 7; return v > 15 ? 15 : v; };
        row[c >> 1] = (uint8_t)(q(c) << 4 | q(c + 1));
    }
    if (s_n % SET == 0) {
        const uint8_t* old = s_ridgeHave ? ridgeRow(0) : nullptr;
        s_ridgeHead = (s_ridgeHead + s_ridgeN - 1) % s_ridgeN; if (s_ridgeHave < s_ridgeN) s_ridgeHave++;
        uint8_t* q = s_ridge + (size_t)RC * s_ridgeHead;
        for (int i = 0; i < RC; i++) {
            int sum = 0, n = 0;
            for (int b = i * 4 - 4; b <= i * 4 + 7; b++) if (b >= 0 && b < BINS) { sum += K->smv[b]; n++; }
            q[i] = (uint8_t)(old ? (sum / n * 3 + old[i] * 2) / 5 : sum / n);      // a swell, not a splash
            // What this stretch usually does: learned fast at first, then over minutes.
            if (s_n < 240) K->usual[i] = (uint8_t)(K->usual[i] + ((int)q[i] - K->usual[i]) / (s_n < 60 ? 2 : 6));
            else if (s_n % 48 == 0 && K->usual[i] != q[i]) K->usual[i] = (uint8_t)(K->usual[i] + (q[i] > K->usual[i] ? 1 : -1));
        }
    }
    sweepRow(now);
    if (!s_watchAt) watchFrom(now);
    // Everyone heard in the first fifteen seconds of a watch was here already.
    if (now - s_watchAt < 15000) for (int i = 0; i < Sig::count(); i++) {
        const uint16_t k = Sig::key(Sig::at(i));
        if (!known(k) && s_knownN < Sig::MAX * 2) K->known[s_knownN++] = k;
    }
    surferRow();
}

// ---- the band under each column ----
// The strongest slice under a column, or between two slices when zoomed in.
static void columns(const uint8_t* v, int n, uint8_t* out, int w) {
    const float per = (float)n / 80; const int step = (int)lroundf(V.span / w * per * Q20); int p = (int)lroundf((V.lo - 2402) * per * Q20) + HAIR;
    for (int x = 0; x < w; x++, p += step) {
        if (step < (int)(.9f * Q20)) {
            const int i = clampv(p >> 20, 0, n - 1), j = i + 1 < n ? i + 1 : i;
            out[x] = (uint8_t)(v[i] + (v[j] - v[i]) * ((p - (i << 20)) >> 8) / 4096);
        } else {
            const int a = clampv(p >> 20, 0, n - 1); int e = (p + step) >> 20; if (e <= a) e = a + 1; if (e > n) e = n;
            uint8_t m = 0; for (int b = a; b < e; b++) if (v[b] > m) m = v[b];
            out[x] = m;
        }
    }
}
static void soften(uint8_t* v, uint8_t* tmp, int n, int r) {
    int s = 0; for (int i = -r; i <= r; i++) s += v[clampv(i, 0, n - 1)];
    for (int i = 0; i < n; i++) { tmp[i] = (uint8_t)(s / (2 * r + 1)); s += v[i + r + 1 < n ? i + r + 1 : n - 1] - v[i - r > 0 ? i - r : 0]; }
    memcpy(v, tmp, n);
}
static int busyAt(float mhz, int half) {       // the busiest slice round a spot, %
    const int m = mhzBin((int)(mhz + .5f)); int u = 0;
    for (int b = m - half; b <= m + half; b++) if (busyPct(b) > u) u = busyPct(b);
    return u;
}

// ---- the keys along the bottom ----
static int zOf(int w) { return w >= 480 ? 2 : 1; }
static int barH() { return S.W >= 480 ? 42 : 30; }
static uint16_t s_acc = CY;                    // the page's own colour this frame
struct Key { int16_t x, e; };
SMALL static void barKeys(Key* k) {
    static const uint8_t wt[] = { 100, 100, 100, 130, 98, 98 };
    const int z = zOf(S.W), m = z == 2 ? 8 : 5, gp = 3 * z, room = S.W - 2 * m - 4 * gp;
    int sum = 0, x = m * 626;
    for (uint8_t w : wt) sum += w;
    for (int i = 0; i < 6; i++) { const int w = room * wt[i] * 626 / sum; k[i].x = (int16_t)((x + 313) / 626); k[i].e = (int16_t)((x + w + 313) / 626); x += w + (i == 4 ? 0 : gp * 626); }
}
SMALL static void bar() {
    static const uint16_t GLY[][7] = {
        { 0x030, 0x060, 0x0C0, 0x1FF, 0x0C0, 0x060, 0x030 }, { 0 }, { 0x010, 0x038, 0x07C, 0x0FE, 0x0F6, 0x0EE, 0x07C },
        { 0x07C, 0x082, 0x139, 0x129, 0x139, 0x082, 0x07C }, { 0x1F0, 0x108, 0x144, 0x102, 0x084, 0x048, 0x030 }, { 0x038, 0x07C, 0x06C, 0x07C, 0x038, 0x010, 0x010 }, { 0x01E, 0x01C, 0x010, 0x038, 0x07C, 0x0FE, 0x1FF } };
    static const char* const TOOL[] = { "WATCH", "NAME", "LOG", "PEAK" };
    const int W = S.W, z = zOf(W), bh = barH(), y1 = S.H - bh, pg = V.page, r = (pg == CITY ? 3 : pg == SCAN ? 6 : pg == SWEEP ? 4 : 10) * z;
    if (S.off(y1, bh)) return;
    const uint16_t base = pg == CITY ? rgb(20, 10, 42) : pg == SCAN ? U_BG : pg == SWEEP ? rgb(6, 12, 18) : rgb(8, 10, 48), face = pg == CITY ? rgb(44, 22, 82) : pg == SCAN ? U_S2 : pg == SWEEP ? rgb(28, 38, 48) : rgb(20, 44, 96);
    const bool on = pg == CITY ? V.watch : pg == WAVE ? V.peak : V.sheet;
    S.r(0, y1, W, bh, base);
    if (pg == CITY) for (int q = 0; q < W; q += 2) S.a(q, y1, 2, bh, hashi(q >> 3, 7) >> 31 ? CY : PK, 2 + hashn(3, q >> 2, 3, s_n >> 4));
    if (pg == WAVE) for (int q = 0; q < W; q += 2) { const int h = K->c[q >> 1]; S.a(q, y1, 2, h, rgb(0, 200, 220), 18); S.a(q, y1 + h, 2, z, WH, 22); }
    const int Y = y1 + 2 + (pg == WAVE ? z : 0), h = bh - (z == 2 ? 4 : 5) - (pg == WAVE ? z : 0), kh = h - z;
    Key k[6]; barKeys(k);
    auto key = [&](int x, int e, bool dn, uint16_t c0, bool lit, bool pink) {
        const int yy = Y + (dn ? z : 0), w = e - x;
        if (!dn) S.rr(x, Y + z, w, h, r, mixc(base, BLK, 16));
        if (lit) S.rr(x - z, yy - z, w + 2 * z, h + z, r + z, mixc(base, s_acc, 11));
        S.rr(x, yy, w, kh, r, dn ? mixc(c0, WH, 7) : c0);
        for (int j = 0; j < h / 2; j++) { const int a = (int)ceilf(Strip::inset(j, kh, r)); S.a(x + a, yy + j, w - 2 * a, 1, WH, 3 - j * 6 / h); }
        if (pg == CITY) { const uint16_t q = lit ? WH : pink ? PK : CY; S.a(x + r, yy, w - 2 * r, z, q, 24); S.a(x + r, yy + h - 2 * z, w - 2 * r, z, q, 24); S.a(x, yy + r, z, kh - 2 * r, q, 24); S.a(e - z, yy + r, z, kh - 2 * r, q, 24); }
        return yy;
    };
    for (int i = 0; i < 4; i++) {
        const bool tool = i == 3, dn = V.press == i;
        const int yy = key(k[i].x, k[i].e, dn, tool ? (on ? s_acc : mixc(face, s_acc, 10)) : face, tool && on, i == 0 || i == 2);
        const uint16_t tx = dn ? (tool && on ? BLK : WH) : tool ? (on ? rgb(14, 10, 24) : mixc(s_acc, WH, 11)) : mixc(U_MU, U_TX, 19);
        const int cx = (k[i].x + k[i].e) / 2, tot = 17 * z - (z == 2 ? z : 0), yt = yy + (kh - tot) / 2, gx = cx - 9 * z / 2;
        if (i == 1) for (int q = 0; q < 4; q++) {                   // MODE: a square a page, the lit one is this one
            const int X = gx + (q % 2) * 5 * z, yq = yt + (q >> 1) * 4 * z;
            S.r(X, yq, 4 * z, 3 * z, q >= PAGES ? base : q == pg ? s_acc : mixc(base, tx, 14));
            if (q < PAGES && q != pg) S.r(X + z, yq + z, 2 * z, z, base);
        } else S.bits(GLY[tool ? 3 + pg : i], 7, 9, gx, yt, z, tx);
        S.tc(i == 0 ? "BACK" : i == 1 ? "MODE" : i == 2 ? "LOOK" : TOOL[pg], cx, yt + (z == 2 ? 8 : 9) * z, z, tx);
    }
    const int a = k[4].x, e = k[5].e, mid = (a + e) / 2, yy = key(a, e, false, face, false, false);
    if (V.press >= 4) { const bool L = V.press == 4; const int X = L ? a + z : mid, w = (L ? mid : e - z) - X, R = r > z ? r - z : 1; const uint16_t c = mixc(face, WH, 7); S.rr(X, yy + z, w, h - 3 * z, R, c); S.r(L ? mid - R : mid, yy + z, R, h - 3 * z, c); }
    char t[6]; snprintf(t, sizeof t, "%dx", (int)(80 / V.span + .5f));
    const int w = Strip::tw(t, z), cy = yy + kh / 2;
    S.rr(mid - w / 2 - 3 * z, cy - 6 * z, w + 5 * z, 12 * z, 6 * z, mixc(base, BLK, 11));
    S.tc(t, mid, cy - 4 * z, z, V.span < 80 ? s_acc : U_MU);
    const int s = (mid - w / 2 - 3 * z - a) / 2, q = s - 2 * z < 4 * z ? s - 2 * z : 4 * z;
    S.r(a + s - q, cy - z, 2 * q, 2 * z, V.span >= 80 ? U_LN : U_TX);
    const uint16_t pc = V.span <= 10 ? U_LN : U_TX; S.r(e - s - q, cy - z, 2 * q, 2 * z, pc); S.r(e - s - z, cy - q, 2 * z, 2 * q, pc);
}

// The top line of the two show pages.
static int headH() { return S.W >= 480 ? 26 : 16; }
SMALL static void head(const char* name) {
    const int z = zOf(S.W), th = headH(), y = (th - 8 * z) / 2;
    if (S.off(0, th)) return;
    S.r(0, 0, S.W, th, TB); S.t(name, 4, y, z, CY);
    const char* q = V.hold ? "HOLDING" : "ALERTS PAUSED";       // nothing is being detected while this is open
    S.tr(q, S.W - 4, y, z, AM);
    if (V.span < 80) { char r[12]; snprintf(r, sizeof r, "%d-%d", (int)V.lo, (int)(V.lo + V.span)); const int l = 4 + Strip::tw(name, z), e = S.W - 4 - Strip::tw(q, z), w = Strip::tw(r, z); if (e - l > w + 8) S.t(r, (l + e - w) / 2, y, z, WH); }
}
// Channel numbers under a picture, or MHz once zoomed right in.
SMALL static void axis(int y, int z) {
    if (S.off(y, 8 * z)) return;
    char n[6];
    if (V.span <= 20) {
        const int st = V.span > 10 ? 4 : 2;
        for (int m = ((int)V.lo / st + 1) * st; m < V.lo + V.span; m += st) { snprintf(n, sizeof n, "%d", m); const int x = (int)bx(m, S.W); if (x > 12 * z && x < S.W - 12 * z) S.tc(n, x, y, z, CY); }
        return;
    }
    const int every = S.W / 16 >= 14 * z || V.span < 80 ? 1 : 5;
    for (int c = 1; c <= 13; c += every) if (seen(2407 + 5 * c)) { snprintf(n, sizeof n, "%d", c); S.tc(n, (int)bx(2407 + 5 * c, S.W), y, z, c % 5 == 1 && c < 12 ? CY : rgb(185, 103, 255)); }
}
static void markLine(int y, int h) { if (V.mark >= 0 && seen(V.mark)) for (int j = 0; j < h; j += 4) S.r((int)bx(V.mark, S.W), y + j, 1, 3, WH); }

// Squachy. He stands across four or five strips, and drawing him over again in
// each was half of a CYD's frame. So he is drawn once, 8 bits a dot as on every
// other screen, and each strip takes its rows from that. HOLE is a color no
// costume has (all 22 of them, in every pose used here).
constexpr uint8_t HOLE = 0x9A;
static int s_floor = 32767;                    // nothing of him from this row down: he is in the water
static bool s_turning = false;                 // he is in the middle of a flip: all of him is wanted, smaller if need be
static bool s_cols = false; static uint32_t s_noCols = 0;      // the picture is going out in columns; since when it cannot
struct Guy {
    FastSprite* spr; int16_t w, h, up; uint8_t box; bool there;   // box: which size he is in; 2 for neither
    int16_t kw, kh, kx, ky; bool side; uint32_t no;      // how much of him is kept (all, or a half: the top or a side), and from where; when there was last no room
    Squachy::VisitPose pose; float scale, mag; uint32_t at;     // mag: how much smaller he is kept than he is drawn
    uint16_t lut[256];                                   // his 8 bits, in the strip's 16
};
static Guy* G = nullptr;
static uint16_t of8(uint8_t c) { static const uint8_t blue[] = { 0, 11, 21, 31 }; return (uint16_t)((c & 0xE0) << 8 | (c & 0xC0) << 5 | (c & 0x1C) << 6 | (c & 0x1C) << 3 | blue[c & 3]); }
static void guyDrop() { if (G && G->spr) { G->spr->deleteSprite(); delete G->spr; G->spr = nullptr; } }
static void guyEnd() { guyDrop(); free(G); G = nullptr; }
#if defined(ESP32)
static const uint8_t* guyRow(int y) { return G->spr->buf() + (y - G->ky) * G->kw - G->kx; }
static inline bool hole(uint8_t c) { return c == HOLE; }
static inline uint16_t guyInk(uint8_t c) { return G->lut[c]; }
#else
static const uint16_t* guyRow(int y) { return (const uint16_t*)G->spr->getPointer() + (y - G->ky) * G->kw - G->kx; }
static inline bool hole(uint16_t c) { return c == of8(HOLE); }
static inline uint16_t guyInk(uint16_t c) { return c; }
#endif
static void guyPose(TFT_eSPI& t, int cx, int y, float scale, Squachy::VisitPose pose) {
    Squachy::setBobDamp(.15f);
    if (V.page == 0) Squachy::setAuraPreview(0);         // no flames on a rooftop, not even his
    Squachy::drawWaving(t, cx, y, s_now, scale, nullptr, false, 0, false, 34, false, false, false, pose);
    Squachy::setAuraPreview(-1);
    Squachy::setBobDamp(1);
}
// Something down either side: there is more of him than fits. (Over his head it
// is the tip of a spark, and that is no reason to go without.)
static bool guyCut() {
    for (int y = G->ky; y < G->ky + G->kh; y++) { const auto* r = guyRow(y); if (!hole(r[0]) || !hole(r[1])) return true; if (G->kw == G->w && (!hole(r[G->w - 2]) || !hole(r[G->w - 1]))) return true; }
    return false;
}
// The part of him that starts at (kx, ky).
static void guyFill(int kx, int ky, float scale, Squachy::VisitPose pose) {
    G->kx = (int16_t)kx; G->ky = (int16_t)ky;
    G->spr->fillRect(0, 0, G->kw, G->kh, of8(HOLE));
#if defined(ESP32)
    FastSprite* const was = g_frameSprite; g_frameSprite = G->spr;             // the quick way to draw him goes by this
#endif
    guyPose(*G->spr, G->w / 2 - kx, G->up - ky, scale, pose);
#if defined(ESP32)
    g_frameSprite = was;
#endif
    G->at = s_now; G->pose = pose; G->there = true;
}
static bool guyReady(float scale, Squachy::VisitPose pose) {
#if defined(TAB5)
    if (!s_turning) return false;      // its strips are 40 rows and it has the time
#endif
    if (!G) {
        if (!(G = (Guy*)grab(sizeof *G))) return false;
        for (int c = 0; c < 256; c++) G->lut[c] = wireOrder(of8((uint8_t)c));
    }
    if (G->spr && (G->scale != scale || (G->side != s_cols && (G->kh < G->h || G->kw < G->w)) || (s_turning ? G->kh < G->h || G->kw < G->w : G->mag < 1))) guyDrop();
    while (G->box < 2) {
        if (!G->spr) {
            if (G->no && s_now - G->no < 2000) return false;                   // look again in a while
            // Half as wide, how far up and how far down, at scale 1: measured
            // over 4500 moments of every costume. Most are in the first, the
            // three with something flying round them in the second.
            static const uint8_t BOX[2][3] = { { 50, 116, 25 }, { 81, 94, 19 } };
            auto size = [&](float mag) { const float s = scale * mag; G->mag = mag; G->w = (int16_t)((int)(BOX[G->box][0] * s) * 2); G->up = (int16_t)(BOX[G->box][1] * s); G->h = (int16_t)(G->up + (int)(BOX[G->box][2] * s)); G->kw = G->w; G->kh = G->h; };
            size(1); G->side = s_cols;
#if defined(ESP32)
            // (With PSRAM he goes there, and there is always room.) Where the
            // second is too much for a CYD he is kept a half at a time and
            // drawn twice a frame, which is still not once a strip. (The dots by
            // the seam are in both: his outline goes by the ones next to it.)
            const size_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT; auto fits = [&](size_t spare) { const size_t n = (size_t)G->kw * G->kh; return heap_caps_get_free_size(caps) >= n + spare && heap_caps_get_largest_free_block(caps) >= n + 512; };
            if (!psramFound() && !fits(20 * 1024)) { if (s_turning) size(.7f); else if (s_cols) G->kw = (int16_t)(G->w / 2 + 4); else G->kh = (int16_t)((G->h + 1) / 2 + 3); if (!fits(8 * 1024)) { G->no = s_now; return false; } }
#endif
            G->spr = new FastSprite(s_panel);
            G->spr->setColorDepth(8);
#if defined(ESP32)
            G->spr->setAttribute(PSRAM_ENABLE, psramFound());
#endif
            if (!G->spr->createSprite(G->kw, G->kh)) { guyDrop(); G->no = s_now; return false; }
            G->scale = scale; G->there = false;
        }
        if (G->there && G->pose == pose && (G->at == s_now || (G->kh == G->h && G->kw == G->w && s_now - G->at < (s_turning ? 90u : 45u)))) return true;       // 22 times a second is plenty for him
        guyFill(0, 0, scale * G->mag, pose);
        if (G->box || !guyCut()) return true;
        guyDrop(); G->box++;
    }
    return false;
}
// His feet at (cx, y), into the strip in hand.
static void squach(int cx, int y, float scale, Squachy::VisitPose pose = Squachy::VisitPose::NONE) {
    if (S.off(y - (int)(116 * scale), (int)(142 * scale)) || S.miss(cx - (int)(82 * scale), (int)(164 * scale))) return;
    if (!guyReady(scale, pose)) {
        const int tall = (int)(84 * scale);
        if (S.off(y - tall, tall + 12) || s_floor < 32767) return;
        if (s_cols) { s_noCols = s_now; return; }          // he can only be drawn into whole rows: a while without columns, then
        if (S.half) S.spr->setViewport(0, S.lower() ? S.rows : 0, S.W, S.rows);
        guyPose(*S.spr, cx, y - S.y0, scale, pose);
        if (S.half) S.spr->resetViewport();
        return;
    }
    const int left = cx - G->w / 2, top = y - G->up; int a = left < S.x0 ? S.x0 - left : 0, e = left + G->w > S.x1 ? S.x1 - left : G->w;
    for (int q = 0, first = G->kx > 0; q < (G->kw < G->w ? 2 : 1); q++) {      // kept by the side: what of him is this side of the seam, then the other
        const int p = q ^ first;
        const int m = G->w / 2, a1 = G->kw == G->w ? a : p ? (a > m ? a : m) : a, e1 = G->kw == G->w ? e : p ? e : (e < m ? e : m), kx = p ? G->w - G->kw : 0;
        if (a1 >= e1) continue;
        if (G->kw < G->w && kx != G->kx) guyFill(kx, 0, scale, pose);
        for (int j = top > S.y0 ? top : S.y0; j < top + G->h && j < S.y1 && j < s_floor; j++) {
            const int ky = G->kh == G->h || j - top < (G->h + 1) / 2 ? 0 : G->h - G->kh; if (ky != G->ky) guyFill(0, ky, scale, pose);
            const auto* r = guyRow(j - top); uint16_t* o = S.p + (j - S.y0) * S.step + left;
            for (int x = a1; x < e1; x++) if (!hole(r[x])) o[x] = guyInk(r[x]);
        }
    }
}

// A thing turned by `ang` about (cx, cy), and `cw` as wide (less than nothing is
// its back): for every dot of the strip in hand that falls on it, which of its
// own dots that is. It is u0 to u1 across and v0 to v1 down from the middle.
// Each row is cut to length first, so nothing is asked dot by dot.
template <class F> static void turned(float cx, float cy, float ang, float cw, float u0, float u1, float v0, float v1, int reach, F ink) {
    if (fabsf(cw) < .08f) cw = cw < 0 ? -.08f : .08f;
    const float ca = cosf(ang), sa = sinf(ang), ux = ca / cw, uy = sa / cw; const int top = (int)cy - reach, end = (int)cy + reach + 1;
    if (S.off(top, end - top) || S.miss((int)cx - reach, 2 * reach + 1)) return;
    for (int y = top > S.y0 ? top : S.y0; y < end && y < S.y1 && y < s_floor; y++) {
        const float dy = y - cy; float a = S.x0 > cx - reach ? S.x0 : cx - reach, e = S.x1 < cx + reach ? S.x1 : cx + reach;
        auto cut = [&](float k, float c, float lo, float hi) {          // where lo <= k * (x - cx) + c < hi
            if (fabsf(k) < 1e-4f) { if (c < lo || c >= hi) e = a - 1; return; }
            float p = (lo - c) / k + cx, q = (hi - c) / k + cx; if (p > q) { const float t = p; p = q; q = t; }
            if (p > a) a = p; if (q < e) e = q;
        };
        cut(ux, uy * dy, u0 + .01f, u1 - .01f); cut(-sa, ca * dy, v0 + .01f, v1 - .01f);
        const int x0 = (int)ceilf(a), x1 = (int)ceilf(e); if (x0 >= x1 || x0 < S.x0 || x1 > S.x1) continue;
        // (Counted from the same dot whichever strip this is, or the parts would not match.)
        const int from = (int)cx - reach; const int32_t du = (int32_t)(ux * 65536), dv = (int32_t)(-sa * 65536);
        int32_t u = (int32_t)((ux * (from - cx) + uy * dy - u0) * 65536) + du * (x0 - from), v = (int32_t)((-sa * (from - cx) + ca * dy - v0) * 65536) + dv * (x0 - from);
        uint16_t* o = S.p + (y - S.y0) * S.step + x0;
        for (int n = x1 - x0; n > 0; n--, u += du, v += dv) ink(*o++, u >> 16, v >> 16);
    }
}
// Him, turned about the middle: (cx, cy) is `mid` over his feet. Nothing from row `sea` down.
static bool squachTurned(float cx, float cy, float mid, float scale, float ang, float cw, Squachy::VisitPose pose) {
    if (!guyReady(scale, pose) || G->kw < G->w || G->kh < G->h) return false;
    const float m = G->mag, inv = 1 / m; const int w = G->w, h = G->h, pv = G->up - (int)(mid * m); const auto* const px = guyRow(0);
    // (Kept smaller, he is drawn that much bigger: a step across him is a smaller one.)
    turned(cx, cy, ang, cw, -w / 2 * inv, w / 2 * inv, -pv * inv, (h - pv) * inv, (int)((w / 2 > pv ? w / 2 : pv) * inv * 1.12f), [&](uint16_t& o, int u, int v) {
        if (m < 1) { u = (int)(u * m); v = (int)(v * m); }
        if (u < 0 || v < 0 || u >= w || v >= h) return;
        const auto c = px[v * w + u]; if (!hole(c)) o = guyInk(c);
    });
    return true;
}

static void markAt(int x);
#include "ui_spectrum_scan.h"
#include "ui_spectrum_show.h"
#include "ui_spectrum_sweep.h"
// The river's columns and the waves are both worked out again every frame, and
// never on the same page: one piece of memory does for the two. A CYD has 3 KB
// left with this open, so it counts.
static uint8_t* s_page = nullptr;
static void pagesBegin() {
    N = (ScanState*)calloc(1, sizeof *N); T = (CityState*)calloc(1, sizeof *T); O = (WaveState*)calloc(1, sizeof *O); W3 = (SweepState*)calloc(1, sizeof *W3);
    const size_t waves = (size_t)(seaDeep() + 1) * (S.W / 2) * 4, river = sizeof(CityState::RiverCol) * S.W;
    s_page = (uint8_t*)grab(waves > river ? waves : river);
    if (T) T->col1 = (CityState::RiverCol*)s_page;
    if (O && s_page) O->sea = (WaveState::Bit*)s_page;
    if (W3) W3->tab = -1;
}
static bool pagesReady() { return N && T && O && W3 && s_page; }
static void pagesEnd() { free(s_page); free(N); free(T); free(O); free(W3); s_page = nullptr; N = nullptr; T = nullptr; O = nullptr; W3 = nullptr; }

// ---- LOOK: every colour through one ramp, by how bright it is ----
static void dress(int x0, int x1, int y0, int y1) {
    if (!V.look) return;
    if (s_lutLook != V.look) {
        static const uint16_t ST[][5] = {
            { rgb(0, 8, 2), rgb(0, 70, 24), rgb(20, 190, 70), rgb(170, 255, 170), 0 }, { rgb(10, 4, 0), rgb(96, 40, 0), rgb(255, 150, 0), rgb(255, 236, 170), 0 },
            { rgb(4, 2, 30), rgb(70, 0, 140), rgb(230, 30, 60), rgb(255, 190, 0), rgb(255, 255, 235) }, { rgb(0, 4, 16), rgb(0, 50, 110), rgb(0, 170, 230), rgb(235, 252, 255), 0 } };
        // The two old tubes have scan lines.
        for (int i = 0; i < 64; i++) for (int d = 0; d < 2; d++) K->lut[d][i] = wireOrder(ramp(ST[V.look - 1], V.look == 3 ? 5 : 4, (d && V.look < 3 ? i * 23 / 32 : i) / 63.f));
        memset(K->seen, 0, sizeof K->seen); memset(K->bright, 0, sizeof K->bright);      // black is black
        s_lutLook = V.look;
    }
    // A picture is mostly runs of one color, and of a few dozen colors: each is
    // worked out once, not once a dot, and a run is gone over two dots at a
    // time. What this needs is in hand and not behind K: read through K, all of
    // it was fetched again after every dot written (26 ms of a frame on the
    // 3.5" S3, now 7).
    uint16_t L[2][64]; memcpy(L, K->lut, sizeof L);
    uint16_t* const seen = K->seen; uint8_t* const bright = K->bright;
    for (int y = y0; y < y1; y++) {
        const uint16_t* const lut = L[y & 1];
        uint32_t was = 0, now = lut[0] | (uint32_t)lut[0] << 16;                // two dots of it, before and after
        auto one = [&](uint32_t w) -> uint32_t {
            if (w == (was & 0xFFFF)) return now & 0xFFFF;
            const int at = (w ^ w >> 7) & 127;
            if (seen[at] != w) {
                const uint16_t c = wireOrder((uint16_t)w); const int r = c >> 11, g = c >> 5 & 63, b = c & 31;
                int v = (r * 77 * 2 + g * 140 + b * 60 * 2) >> 8;
                int m = r * 2 > g ? r * 2 : g; if (b * 2 > m) m = b * 2;
                m = m * 5 / 8; if (m > v) v = m;
                seen[at] = (uint16_t)w; bright[at] = (uint8_t)(v > 63 ? 63 : v);
            }
            const uint32_t c = lut[bright[at]];
            was = w | w << 16; now = c | c << 16;
            return c;
        };
        uint16_t* q = S.p + (y - S.y0) * S.step + x0; uint16_t* const e = q + (x1 - x0);
        if (((uintptr_t)q & 2) && q < e) { *q = (uint16_t)one(*q); q++; }
        Px2* d = (Px2*)q;
        for (Px2* const de = d + (e - q) / 2; d < de; d++) {
            const uint32_t two = *d;
            if (two == was) { *d = now; continue; }
            const uint32_t a = one(two & 0xFFFF), b = one(two >> 16);
            *d = a | b << 16;
        }
        if ((uint16_t*)d < e) *(uint16_t*)d = (uint16_t)one(*(uint16_t*)d);
    }
}
// Which part of the strip in hand is not what the glass already shows, in
// eighths of its width (or of a column's height): `a` to `z`, or nothing.
static bool changed(int i, int& a, int& z) {
    const bool col = S.step < S.W; const int n = S.y1 - S.y0, w = col ? S.step : S.W / 8; a = 8; z = -1;
    for (int t = 0; t < 8; t++) {
        uint32_t h = 2166136261u + V.look;
        for (int y = col ? n * t / 8 : 0, e = col ? n * (t + 1) / 8 : n; y < e; y++) {
            const Px2* q = (const Px2*)(S.buf + y * S.step + (col ? 0 : t * w));
            for (int k = w / 2; k > 0; k--) h = (h ^ *q++) * 16777619u;
        }
        const uint16_t m = (uint16_t)(h ^ h >> 16);
        if (m != K->sent[i][t]) { K->sent[i][t] = m; if (t < a) a = t; z = t; }
    }
    z++;
    return z > 0;
}
// The keys and the words over them seldom change, and were a third of a frame:
// from this row down nothing is painted while they say what they said last.
static int stillFrom(bool& same) {
    const int z = zOf(S.W), pg = V.page; const bool on = pg == CITY ? V.watch : pg == WAVE ? V.peak : V.sheet;
    uint32_t h = 2166136261u; auto mix = [&](uint32_t v) { h = (h ^ v) * 16777619u; };
    mix(pg | V.look << 4 | (V.press + 1) << 8 | on << 12 | V.hold << 13); mix((uint32_t)(80 / V.span + .5f)); if (pg == CITY) mix(s_n >> 4);
    int y = S.H - barH() + (pg == WAVE ? 7 * z : 0);
    if (pg == WAVE) mix(O->say);
    mix(s_acc);
    same = h == K->still; K->still = h;
    return y;
}
static void (*const PREP[])() = { cityPrep, scanPrep, sweepPrep, wavePrep }; static void (*const PAINT[])() = { cityPaint, scanPaint, sweepPaint, wavePaint };
// One strip: painted, and out if the glass does not show it already.
static void piece(SpectrumOut out, int i, bool all) {
    PAINT[V.page]();
    bar();
    int a = 0, z = 8;
    if (!all && i < PIECES && S.W % 16 == 0) {
        if (!changed(i, a, z) && i != K->next) return;
        if (i == K->next) { a = 0; z = 8; }
    }
    if (S.step < S.W) {
        const int n = S.y1 - S.y0, y0 = n * a / 8, y1 = n * z / 8;
        dress(S.x0, S.x1, S.y0 + y0, S.y0 + y1);
        out(S.x0, S.y0 + y0, S.step, y1 - y0, S.buf + y0 * S.step);
    } else {
        const int x0 = S.W * a / 8, w = S.W * z / 8 - x0;
        dress(x0, x0 + w, S.y0, S.y1);
        if (w < S.W) for (int r = 0; r < S.y1 - S.y0; r++) memmove(S.buf + r * w, S.buf + r * S.W + x0, (size_t)w * 2);
        out(x0, S.y0, w, S.y1 - S.y0, S.buf);
    }
    S.flip();
}
// The parts of a page that move, as rows a to b, cut where nothing crosses the
// cut: at the shore, or under the graph. The rest is words and keys.
struct Band { int a, b; };
static int bandsOf(Band* q) {
    const int y1 = S.H - barH();
    switch (V.page) {
        case CITY: q[0] = { headH(), T->st + 11 * T->z }; q[1] = { q[0].b, y1 - T->ft }; return 2;
        case SCAN: q[0] = { N->gy - 2, N->cy0 }; q[1] = { N->cy0, y1 }; return 2;
        case WAVE: q[0] = { headH(), O->yb + 7 * O->z }; return 1;
        default:   q[0] = { headH(), y1 }; return 1;
    }
}
void uiSpectrumDraw(SpectrumOut out, uint32_t now, bool all, const SpectrumBeam* beam) {
    if (!K) return;
    s_now = now;
    if (!V.hold) {
        const float dt = fminf((float)(now - s_drawn), 500), want = 1 - fminf((now - s_tick) / s_rowMs, 1.5f);
        s_t = now / 1000.f; s_behind -= dt / s_rowMs; s_behind = clampv(s_behind + (want - s_behind) * fminf(dt / 700, 1), 0.f, 3.f);
    }
    s_drawn = now;
    // A panel refreshes along its long side. Lying down that is from left to
    // right, and what is sent in rows is cut across by it all the time; sent in
    // columns, and begun just behind the refresh, it never is. Only where the
    // panel can be asked: for the rest columns are just more to send.
    if (s_noCols && now - s_noCols > 2000) s_noCols = 0;
    const bool lie = S.W > S.H, sync = beam && !all && S.W < 640; s_cols = sync && lie && !s_noCols;
    s_turning = false;
    PREP[V.page]();
    Band q[2]; const int nb = sync && (s_cols || !lie) ? bandsOf(q) : 0;
    static uint8_t s_cut; const uint8_t cut = (uint8_t)(V.page << 2 | (nb ? 2 : 0) | (s_cols ? 1 : 0));
    if (cut != s_cut) { s_cut = cut; if (!all) memset(K->sent, 0, sizeof K->sent); }       // other pieces than the last time
    bool same; const int still = stillFrom(same); const int w0 = V.page == WAVE ? O->yb + 7 * O->z : S.H, w1 = S.H - barH();      // the words of the surf report
    int n[2] = { 0, 0 }, wide[2] = { 0, 0 };
    for (int k = 0; k < nb; k++) { const int h = q[k].b - q[k].a; wide[k] = s_cols ? S.rows * S.W / h & ~3 : S.rows; n[k] = ((s_cols ? S.W : h) + wide[k] - 1) / wide[k]; }
    auto part = [&](int k) {
        const bool back = beam->start(V.page * 2 + k);
        for (int j = 0; j < n[k]; j++) {
            const int at = (back ? n[k] - 1 - j : j) * wide[k];
            if (s_cols) S.col(at, at + wide[k] < S.W ? at + wide[k] : S.W, q[k].a, q[k].b);
            else { S.at(q[k].a + at); if (S.y1 > q[k].b) S.y1 = q[k].b; }
            piece(out, (k ? n[0] : 0) + at / wide[k], false);
        }
        beam->stop();
    };
    // One strip a frame goes out whatever it is, in turn, in case the glass and
    // the record ever disagree.
    auto rest = [&]() {
        int i = n[0] + n[1];
        for (int y = 0; y < S.H; y = S.y1, i++) {
            for (int k = 0; k < nb; k++) if (y == q[k].a) y = q[k].b;
            S.at(y); for (int k = 0; k < nb; k++) if (y < q[k].a && S.y1 > q[k].a) S.y1 = q[k].a;
            if (same && !all && i != K->next && (S.y0 >= still || (S.y0 >= w0 && S.y1 <= w1))) continue;
            piece(out, i, all);
        }
        if (++K->next >= i) K->next = 0;
    };
    // Squachy is drawn before anything is under way: in the middle of a part it
    // would hold that up, one time in two. (Kept by halves he takes as long every time.)
    if (nb && (V.page == CITY || V.page == WAVE) && G && G->spr && G->kw == G->w && G->kh == G->h) guyReady(G->scale, V.page == WAVE ? O->pose : G->pose);
    // Whichever can go now goes, and the words fill in a wait.
    bool left = true;
    for (int todo = (1 << nb) - 1; todo || left;) {
        int k = -1, wait = 0;
        for (int p = 0; p < nb; p++) if (todo >> p & 1) { const int w = beam->until(V.page * 2 + p); if (k < 0 || w < wait) { k = p; wait = w; } }
        if (left && (k < 0 || wait > 1500)) { rest(); left = false; continue; }
        part(k); todo &= ~(1 << k);
    }
}

// ---- hands ----
static void tool() {
    if (V.page == CITY) { V.watch = !V.watch; if (V.watch) watchFrom(s_now); }
    else if (V.page == SCAN) V.sheet = !V.sheet && scanHas();
    else if (V.page == SWEEP) sweepLog();
    else V.peak = !V.peak;
}
static float about() { return V.page == SWEEP && W3->live ? W3->mhz : -1; }
static bool act(int k) {
    switch (k) {
        case 0: return true;
        case 1: V.page = (uint8_t)((V.page + 1) % PAGES); V.sheet = false; keep("page", V.page); break;
        case 2: V.look = (uint8_t)((V.look + 1) % 5); keep("look", V.look); break;
        case 3: tool(); break;
        case 4: if (V.span < 80) zoom(-1, about()); break;
        case 5: if (V.span > 10) zoom(1, about()); break;
    }
    return false;
}
static void markAt(int x) {
    const float m = V.lo + (float)x / S.W * V.span;
    V.mark = V.mark >= 0 && fabsf(m - V.mark) < V.span * .03f ? -1 : m;      // the same spot again takes it off
}
static int barKeyAt(int x) {
    Key k[6]; barKeys(k); int best = 0, d = 9999;
    for (int i = 0; i < 6; i++) { const int q = x < k[i].x ? k[i].x - x : x >= k[i].e ? x - k[i].e + 1 : 0; if (q < d) { d = q; best = i; } }
    return best;
}
SMALL bool uiSpectrumTouch(bool down, int x, int y, uint32_t now) {
    static bool was = false, moved, used, scrub; static int x0, y0, lx, ly; static uint32_t t0; static float lo0, yaw0;
    if (down && !was) {
        x0 = lx = x; y0 = ly = y; t0 = now; moved = used = false; lo0 = V.lo; yaw0 = V.yaw;
        V.press = y >= S.H - barH() ? (int8_t)barKeyAt(x) : -1;
        scrub = V.page == CITY && cityScrub(y);
        was = true;
        return false;
    }
    if (down) {
        lx = x; ly = y;
        if (V.press >= 0) return false;
        const int slop = S.W >= 480 ? 12 : 8;
        if (abs(x - x0) > slop) moved = true;
        if (scrub) { cityScrubTo(x); used = true; return false; }
        if (moved && !V.sheet) {
            if (V.span < 80) { V.lo = lo0; pan((float)(x0 - x) / S.W * V.span); }
            else if (V.page == WAVE) { V.swing = false; V.yaw = clampv(yaw0 + (float)(x - x0) / S.W * 2.4f, -1.2f, 1.2f); }
        } else if (!used && now - t0 > 550) { V.hold = !V.hold; used = true; }
        return false;
    }
    if (!was) return false;
    was = false;
    const int k = V.press; V.press = -1;
    if (k >= 0) return ly >= S.H - barH() - 20 && barKeyAt(lx) == k ? act(k) : false;
    if (moved || used) return false;
    if (V.page == CITY) { if (cityScrub(y0)) cityScrubTo(x0); else markAt(x0); }
    else if (V.page == SCAN) scanTap(x0, y0);
    else if (V.page == SWEEP) sweepTap(x0, y0);
    else waveTap(x0, y0);
    return false;
}
SMALL void uiSpectrumKey(char k) {
    switch (k) {
        case 'm': act(1); break;
        case 'l': act(2); break;
        case 't': act(3); break;
        case '-': act(4); break;
        case '+': act(5); break;
        case '[': pan(-V.span / 4); break;
        case ']': pan(V.span / 4); break;
        case '0': case '1': case '2': if (V.page == SWEEP) W3->tab = k - '0'; else V.tab = (uint8_t)(k - '0'); break;
    }
}
