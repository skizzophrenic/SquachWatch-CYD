// SquachWatch-CYD -- see sound_kit.h.
#include "sound_kit.h"
#include <math.h>
#include <string.h>

namespace SoundKit {

// A sound is a short list of parts, played one after another unless a part is
// marked WITH, which starts it together with the part before (a clank under a
// spring); `off` nudges a part's start by that many ms, `gap` is silence after
// it. Every part has an attack (a, ms), a level held until h percent of the
// way (or a ringing fade, for a bell), a level lv in percent, and COS for a
// rounded fade instead of a straight one. The kinds:
//
//   TONE   a wave gliding through the pitches p[] (Hz, 0 = unused), with an
//          optional wobble: k0 depth, k1 rate (Hz), k2 the ms it fades over
//   NOISE  the first Sound Lab's low-passed noise burst
//   VOICE  a throat buzzing through the pitches p[], shaped by the mouth
//          vowels v[]: k0 mouth size (under 1 = a bigger creature, 0 = 1),
//          k1 breath, k2 an "h" at the start (ms), k3 vibrato depth
//   BELL   two-operator FM, carrier p[0]: k0 the modulator's ratio, k1 its
//          brightness, k2 the ring (ms), k3 how fast the brightness goes, as a
//          share of the ring (0 = half)
//   AIR    noise through a band-pass gliding through the centres p[], k0 = Q
//   PLUCK  a plucked string at p[0]: k0 how long it rings, k1 how bright
//   KALIMBA  a PLUCK with a small round bell an octave up inside it
//
// k3 on a TONE and k1 on AIR is a flutter, in Hz.
//
// Sound Labs 2 and 3 (2026-10-14, 2026-12-22) rendered these same recipes in
// the browser, sample for sample. CLASSIC is here; the five sets after it are
// in sound_sets.inc, in the order of Event.
enum : uint8_t { V_END = 0, OO, OH, AH, UH, EH, EE, IH, MM };

#define BEEP(f, to, ms, w, gap) { TONE, w, 0, 0, ms, gap, 4, 60, 100, { f, to } }
static const Part NEW_DEVICE[] = { BEEP(660, 0, 45, TRI, 25), BEEP(880, 0, 45, TRI, 25), BEEP(1100, 0, 60, TRI, 0) };
static const Part THROW[]      = { BEEP(300, 1500, 260, SIN, 0) };
static const Part LAND[]       = { { NOISE, 0, 0, 0, 30, 0, 4, 60, 100 }, BEEP(180, 70, 60, SQ, 0) };
static const Part TOAST_POP[]  = { BEEP(200, 1800, 80, SQ, 0) };
static const Part WD_FIX[]     = { BEEP(880, 0, 70, TRI, 30), BEEP(1320, 0, 110, TRI, 0) };
static const Part WD_LOST[]    = { BEEP(660, 220, 320, TRI, 0) };
static const Part WD_TICK[]    = { BEEP(1800, 0, 14, SIN, 0) };
// The show: the news sting, a commercial's jingle, the BREAKING siren, and the
// band's sign-off.
static const Part SHOW_STING[] = { BEEP(523, 0, 110, SQ, 10), BEEP(659, 0, 110, SQ, 10), BEEP(784, 0, 110, SQ, 10),
                                   { BELL, 0, 0, 0, 420, 0, 2, 0, 100, { 1047 }, {}, { 2.0f, 1.5f, 300 } } };
static const Part SHOW_JINGLE[] = { BEEP(784, 0, 90, TRI, 10), BEEP(988, 0, 90, TRI, 10), BEEP(784, 0, 90, TRI, 10),
                                    BEEP(1175, 0, 200, TRI, 40), BEEP(1047, 0, 260, TRI, 0) };
static const Part SHOW_SIREN[] = { BEEP(880, 0, 220, SAW, 0), BEEP(660, 0, 220, SAW, 0), BEEP(880, 0, 220, SAW, 0), BEEP(660, 0, 220, SAW, 0) };
static const Part SHOW_OUTRO[] = { BEEP(392, 0, 170, TRI, 10), BEEP(494, 0, 170, TRI, 10), BEEP(587, 0, 170, TRI, 10),
                                   BEEP(494, 0, 170, TRI, 10), BEEP(392, 0, 360, TRI, 0) };
// PR 80's two for the Waveshare C5 2.8", from bobsdinner-cell: a drone going
// past, and an oink.
static const Part DRONE[]      = { { AIR, 0, 0, 0, 540, 0, 30, 45, 120, { 300, 2800, 1100, 250 }, {}, { 0.8f } } };
static const Part OINK[]       = { BEEP(330, 190, 130, SAW, 45), { NOISE, 0, WITH, 0, 130, 45, 4, 60, 30 },
                                   BEEP(380, 210, 170, SAW, 0),  { NOISE, 0, WITH, 0, 170, 0, 4, 60, 30 } };
#undef BEEP
// The Bigfoot whoop, twice, echoing through the trees.
static const Part WATCH_HIT[]  = {
    { VOICE, 0, COS, 0, 520, 120, 25, 70, 100, { 240, 300, 500 }, { OO, OO, OO, OH }, { 0, 0.12f } },
    { VOICE, 0, COS, 0, 560, 0,   25, 70, 100, { 240, 300, 520 }, { OO, OO, OO, OH }, { 0, 0.12f } } };
static const Part HEADS_UP[]   = {
    { VOICE, 0, COS, 0, 560, 0,   25, 70, 100, { 240, 300, 500 }, { OO, OO, OO, OH }, { 0, 0.12f } } };
// A toy winding down: a wobble that slows and sags.
static const Part LOW_BATT[]   = { { TONE, TRI, COS, 0, 650, 0, 5, 60, 100, { 520, 110 }, {}, { 0.12f, 9, 500 } } };
// Two glass chimes, overlapping.
static const Part MESSAGE[]    = {
    { BELL, 0, 0,    0,   450, 0, 2, 0, 100, { 1568 }, {}, { 3.5f, 1, 260 } },
    { BELL, 0, WITH, 110, 520, 0, 2, 0, 100, { 2093 }, {}, { 3.5f, 1, 320 } } };
// Two wooden knocks on the cave door.
static const Part VISITOR[]    = {
    { AIR,  0,   0,    0, 35, 0,   1, 10, 120, { 950 }, {}, { 2.5f } },
    { TONE, SIN, WITH, 0, 50, 110, 1, 10, 70,  { 230, 150 } },
    { AIR,  0,   0,    0, 35, 0,   1, 10, 120, { 900 }, {}, { 2.5f } },
    { TONE, SIN, 0,    0, 55, 0,   1, 10, 70,  { 220, 140 } } };
// A doorstop spring: one flick, and it wobbles down.
static const Part CLIPPY[]     = { { TONE, SIN, 0, 0, 380, 0, 2, 15, 100, { 420 }, {}, { 0.35f, 17, 150 } } };
// A round slide with a short echo, up for the cable and down without it.
static const Part PLUG_IN[]    = { { TONE, TRI, COS, 0, 260, 0, 10, 50, 100, { 220, 880 } } };
static const Part UNPLUG[]     = { { TONE, TRI, COS, 0, 300, 0, 10, 50, 100, { 880, 220 } } };
// T0@$TY lands: a tin box on the counter, and the lever rattles.
static const Part LAND_TOASTER[] = {
    { AIR,  0,   0,    0,  25,  0, 1, 10, 80,  { 2400 }, {}, { 3 } },
    { BELL, 0,   WITH, 0,  360, 0, 2, 0,  100, { 620 },  {}, { 2.76f, 2.5f, 180 } },
    { TONE, SIN, 0,    40, 220, 0, 2, 20, 35,  { 300 },  {}, { 0.25f, 22, 120 } } };
// The yeti lands: big and grumpy, "OOF." out loud.
static const Part LAND_YETI[]  = {
    { TONE,  SIN, 0,          0, 100, 0, 1, 15, 90,  { 100, 36 } },
    { VOICE, 0,   WITH | COS, 0, 300, 0, 8, 50, 100, { 110, 98, 80 }, { OH, OO }, { 0.85f, 0.25f } } };

#define SND(a) a, (uint8_t)(sizeof(a) / sizeof(a[0]))
#include "sound_sets.inc"
#define BLIPS { SND(NEW_DEVICE), 0, 0, 0, 0, "THREE BLIPS" }
static const Recipe CLASSIC[EV_COUNT] = {
    BLIPS, BLIPS, BLIPS, BLIPS, BLIPS, BLIPS,
    { SND(WATCH_HIT), 190, 0.38f, 0.45f, 0.75f, "BIGFOOT WHOOPS" }, { SND(HEADS_UP), 190, 0.38f, 0.45f, 0.75f, "ONE WHOOP" },
    { SND(LOW_BATT), 0, 0, 0, 0, "WINDING DOWN" }, { SND(MESSAGE), 0, 0, 0, 0, "GLASS CHIMES" },
    { SND(VISITOR), 70, 0.2f, 0.25f, 0, "TWO KNOCKS" }, { SND(THROW), 0, 0, 0, 0, "RISING SLIDE" }, { SND(LAND), 0, 0, 0, 0, "SPLAT" },
    { SND(PLUG_IN), 90, 0.3f, 0.35f, 0, "WARM SWOOP" }, { SND(UNPLUG), 90, 0.3f, 0.35f, 0, "WARM FALL" },
    { SND(WD_FIX), 0, 0, 0, 0, "TWO BEEPS" }, { SND(WD_LOST), 0, 0, 0, 0, "FALLING SLIDE" },
};
#undef BLIPS
static const Recipe EXTRAS[X_COUNT] = {
    { SND(CLIPPY), 0, 0, 0, 0, "" }, { SND(TOAST_POP), 0, 0, 0, 0, "" }, { SND(LAND_TOASTER), 0, 0, 0, 0, "" },
    { SND(LAND_YETI), 0, 0, 0, 0, "" }, { SND(WD_TICK), 0, 0, 0, 0.35f, "" },
    { SND(SHOW_STING), 80, 0.25f, 0.3f, 0, "" }, { SND(SHOW_JINGLE), 0, 0, 0, 0, "" },
    { SND(SHOW_SIREN), 0, 0, 0, 0.6f, "" }, { SND(SHOW_OUTRO), 60, 0.2f, 0.25f, 0, "" },
    { SND(DRONE), 0, 0, 0, 0, "" }, { SND(OINK), 0, 0, 0, 0, "" },
};
#undef SND

const Recipe& recipe(uint8_t set, uint8_t ev) {
    if (ev >= EV_COUNT) ev = EV_OTHER;
    return set < SET_CLASSIC ? SETS[set][ev] : CLASSIC[ev];
}
const Recipe& extra(uint8_t x) { return EXTRAS[x < X_COUNT ? x : 0]; }
const char* soundName(uint8_t set, uint8_t ev) { return set == PICK_OFF ? "SILENT" : recipe(set, ev).name; }

const char* setName(uint8_t set) {
    static const char* const N[SET_COUNT] = { "SQUACHY TALKS", "DEEP WOODS", "LATE NIGHT", "TOONS", "CONTROL ROOM", "CLASSIC" };
    return set < SET_COUNT ? N[set] : "SILENT";
}

Event eventFor(DetectionType t) {
    switch (t) {
        case DetectionType::AIRTAG: case DetectionType::SAMSUNG_TAG:
        case DetectionType::GOOGLE_TAG: case DetectionType::TILE:   return EV_TRACKER;
        case DetectionType::CAMERA:
        case DetectionType::FLOCK: case DetectionType::ALPR:
        case DetectionType::RING: case DetectionType::META:         return EV_CAMERA;
        case DetectionType::AXON:                                   return EV_POLICE;   // what gets the police card
        case DetectionType::DRONE:                                  return EV_DRONE;
        case DetectionType::HACKER: case DetectionType::SKIMMER:
        case DetectionType::DEAUTH: case DetectionType::EVILTWIN:   return EV_HACKER;
        case DetectionType::MINE:                                   return EV_WATCH;   // the owner asked for this one by name
        default:                                                    return EV_OTHER;
    }
}

bool mayPlay(Gate& g, uint8_t often, Event ev, bool mustHear, uint32_t now) {
    const bool special = ev == EV_DRONE || ev == EV_HACKER;
    bool ok = mustHear || often == EVERY_ONE;
    if (!ok && often == RARE) ok = special;
    if (!ok && often == CALM && ev != EV_OTHER) {
        const bool rested = !g.kindAny[ev] || now - g.kindAt[ev] >= KIND_REST_MS;
        const bool quiet  = !g.any || now - g.lastAt >= CALM_GAP_MS;
        ok = rested && (quiet || special);
    }
    if (!ok) return false;
    g.lastAt = g.kindAt[ev] = now;
    g.any = g.kindAny[ev] = true;
    return true;
}

// ---- rendering -------------------------------------------------------------
static const float TAU_F = 6.2831853f;

// Mouth shapes: the three loudest resonances of a throat, in Hz, and their widths.
static const uint16_t VOWEL[][3] = {
    { 0, 0, 0 }, { 300, 870, 2240 }, { 570, 840, 2410 }, { 730, 1090, 2440 }, { 640, 1190, 2390 },
    { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 390, 1990, 2550 }, { 260, 1050, 2200 } };
static const float BANDW[3] = { 80, 110, 160 };
static const float FORM[3]  = { 1.0f, 0.55f, 0.28f };

// A seeded noise source, so a sound comes out the same every time: -1..1.
struct Rng { uint32_t s; float next() { s = s * 1664525u + 1013904223u; return (float)(s >> 8) / 8388608.0f - 1.0f; } };

// A band-pass with a peak of exactly 1 (the Audio EQ Cookbook's), for the
// mouth and for filtered air. c = b0, b2, a1, a2; z = x1, x2, y1, y2.
static void bpSet(float* c, float f, float bw) {
    if (f > RATE * 0.45f) f = RATE * 0.45f;
    const float w = TAU_F * f / (float)RATE, q = fmaxf(0.5f, f / bw), al = sinf(w) / (2 * q), a0 = 1 + al;
    c[0] = al / a0; c[1] = -al / a0; c[2] = -2 * cosf(w) / a0; c[3] = (1 - al) / a0;
}
static float bpRun(const float* c, float* z, float x) {
    const float y = c[0] * x + c[1] * z[1] - c[2] * z[2] - c[3] * z[3];
    z[1] = z[0]; z[0] = x; z[3] = z[2]; z[2] = y;
    return y;
}

// How many points a list holds: pitches end at the first 0, vowels at V_END.
static int pts(const uint16_t* p) { int n = 0; while (n < 4 && p[n]) n++; return n ? n : 1; }
static int pts(const uint8_t* v)  { int n = 0; while (n < 4 && v[n]) n++; return n ? n : 1; }
// Glide along the points, u = 0..1 through the part, in equal musical steps.
float along(const uint16_t* p, float u) {
    const int n = pts(p);
    if (n == 1) return (float)p[0];
    const float x = u * (n - 1);
    const int i = x >= n - 1 ? n - 2 : (int)x;
    return (float)p[i] * powf((float)p[i + 1] / (float)p[i], x - i);
}

static int attackFrames(const Part& st) { const int a = st.a * (int)RATE / 1000; return a > 0 ? a : 1; }
// Attack, then level until h percent of the way, then down to nothing.
static float envLin(const Part& st, int n, int N) {
    const int a = attackFrames(st), h = N * st.h / 100;
    if (n < a) return (float)n / a;
    if (n < h) return 1.0f;
    const float r = (float)(N - n) / (float)(N - h);
    return (st.flags & COS) ? 0.5f - 0.5f * cosf(3.1415927f * r) : r;
}
// Attack, then a ring that dies away, with a short fade at the very end.
static float envRing(const Part& st, int n, int N, float ringS) {
    const int a = attackFrames(st), tail = RATE * 12 / 1000;
    if (n < a) return (float)n / a;
    float e = expf(-(float)(n - a) / (float)RATE / ringS);
    if (n > N - tail) e *= (float)(N - n) / tail;
    return e;
}

// SQW_SOUND_INT: a chip that would have to work out every decimal by hand.
#ifndef SQW_SOUND_INT
#if defined(__riscv) && !defined(__riscv_flen)
#define SQW_SOUND_INT 1
#else
#define SQW_SOUND_INT 0
#endif
#endif
#if SQW_SOUND_INT
#include "sound_fast.inc"
#else
static void renderTone(const Part& st, float* out, int N, uint32_t& lcg, float& lp) {
    const float lv = st.lv / 100.0f;
    float ph = 0;
    for (int n = 0; n < N; n++) {
        const float t = (float)n / RATE;
        float f = along(st.p, (float)n / N);
        if (st.k[0] > 0) f *= 1 + st.k[0] * sinf(TAU_F * st.k[1] * t) * (st.k[2] > 0 ? expf(-t * 1000 / st.k[2]) : 1);
        float v;
        if (st.kind == NOISE) {
            lcg = lcg * 1664525u + 1013904223u;
            lp += 0.25f * (((int32_t)(lcg >> 8) / 8388608.0f) - 1.0f - lp);   // one-pole low-pass
            v = lp * 0.9f;
        } else switch (st.wave) {
            case SQ:  v = ph < 0.5f ? 0.35f : -0.35f; break;
            case TRI: v = (ph < 0.5f ? (ph * 4.0f - 1.0f) : (3.0f - ph * 4.0f)) * 0.7f; break;
            case SIN: v = sinf(ph * TAU_F) * 0.7f; break;
            default:  v = (ph * 2.0f - 1.0f) * 0.4f; break;
        }
        out[n] += v * (st.k[3] > 0 ? 0.5f + 0.5f * sinf(TAU_F * st.k[3] * t) : 1.0f) * envLin(st, n, N) * lv;
        ph += f / RATE;
        if (ph >= 1.0f) ph -= 1.0f;
    }
}

// A throat: a Rosenberg glottal pulse at the pitch, its slope (what the mouth
// hears) through three resonances that glide between the vowels, plus breath.
static void renderVoice(const Part& st, float* out, int N) {
    Rng r = { 777 };
    const float sz = st.k[0] > 0 ? st.k[0] : 1.0f, br = st.k[1], vd = st.k[3], lv = st.lv / 100.0f;
    const int h0 = (int)(st.k[2] * RATE / 1000);
    const int nv = pts(st.v);
    float ph = 0, prev = 0, jit = 0, c[3][4] = {}, z[3][4] = {};
    for (int n = 0; n < N; n++) {
        const float u = (float)n / N, t = (float)n / RATE;
        jit += (r.next() * 0.5f - jit) * 0.02f;
        const float f0 = along(st.p, u) * (1 + 0.012f * sinf(TAU_F * 5.2f * t) + 0.01f * jit + vd * sinf(TAU_F * 6 * t));
        ph += f0 / RATE;
        if (ph >= 1.0f) ph -= 1.0f;
        const float pu = ph < 0.4f ? 0.5f - 0.5f * cosf(3.1415927f * ph / 0.4f)
                       : ph < 0.56f ? cosf(1.5707963f * (ph - 0.4f) / 0.16f) : 0.0f;
        float e = (pu - prev) * RATE / (f0 * 7.85f);
        prev = pu;
        const float hs = n < h0 ? 1.0f - (float)n / h0 : 0.0f;    // the h of "hey"
        e = e * (1 - hs * 0.85f) + r.next() * (br * 0.35f + hs * 0.9f);
        if ((n & 15) == 0) {
            const float x = u * (nv - 1);
            const int i = nv < 2 ? 0 : (x >= nv - 1 ? nv - 2 : (int)x);
            const float fr = x - i;
            const uint16_t* A = VOWEL[st.v[i]];
            const uint16_t* B = VOWEL[st.v[nv < 2 ? i : i + 1]];
            for (int k = 0; k < 3; k++) bpSet(c[k], (A[k] + (B[k] - A[k]) * fr) * sz, BANDW[k]);
        }
        float y = 0;
        for (int k = 0; k < 3; k++) y += bpRun(c[k], z[k], e) * FORM[k];
        out[n] += y * 1.7f * envLin(st, n, N) * lv;
    }
}

static void renderBell(const Part& st, float* out, int N) {
    const float fc = st.p[0], fm = fc * st.k[0], I = st.k[1], ring = st.k[2] / 1000.0f;
    const float ie = ring * (st.k[3] > 0 ? st.k[3] : 0.5f), lv = st.lv / 100.0f;
    for (int n = 0; n < N; n++) {
        const float t = (float)n / RATE;
        const float v = sinf(TAU_F * fc * t + I * expf(-t / ie) * sinf(TAU_F * fm * t));
        out[n] += v * 0.55f * envRing(st, n, N, ring) * lv;
    }
}

static void renderAir(const Part& st, float* out, int N) {
    Rng r = { 4242 };
    const float q = st.k[0] > 0 ? st.k[0] : 1.0f, lv = st.lv / 100.0f;
    float c[4] = {}, z[4] = {};
    for (int n = 0; n < N; n++) {
        if ((n & 15) == 0) { const float fc = along(st.p, (float)n / N); bpSet(c, fc, fc / q); }
        const float am = st.k[1] > 0 ? 0.5f + 0.5f * sinf(TAU_F * st.k[1] * n / RATE) : 1.0f;
        out[n] += bpRun(c, z, r.next()) * 1.4f * am * envLin(st, n, N) * lv;
    }
}

// A plucked string (Karplus-Strong): a ring of noise one wave long, averaged
// with itself on every trip round, so it starts as a pluck and ends as a tone.
static void renderPluck(const Part& st, float* out, int N) {
    static float ring[256];                          // one caller, the sound task; 62 Hz and up
    int L = (int)((float)RATE / st.p[0] + 0.5f);
    if (L < 2) L = 2;
    if (L > 256) L = 256;
    Rng r = { 99 };
    float lp = 0;
    for (int i = 0; i < L; i++) { lp += st.k[1] * (r.next() - lp); ring[i] = lp; }
    const float lv = st.lv / 100.0f, half = st.k[0] * 0.5f;
    for (int n = 0, i = 0; n < N; n++) {
        const int j = i + 1 == L ? 0 : i + 1;
        const float v = ring[i];
        ring[i] = half * (ring[i] + ring[j]);
        i = j;
        out[n] += v * 1.1f * envLin(st, n, N) * lv;
    }
}

#endif  // SQW_SOUND_INT

float envelope(const Part& st, int n, int N) {
    if (st.kind == BELL) return envRing(st, n, N, st.k[2] / 1000.0f);
    if (st.kind == PLUCK || st.kind == KALIMBA) return envRing(st, n, N, 0.11f);
    return envLin(st, n, N);
}
float soft(float v) { const float a = fabsf(v); return a < 0.7f ? v : copysignf(0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f), v); }

int layOut(const Recipe& s, int* start) {
    int t = 0, last = 0;
    for (uint8_t i = 0; i < s.n && i < PARTS_MAX; i++) {
        const Part& st = s.p[i];
        start[i] = ((st.flags & WITH) ? last : t) + st.off;
        last = start[i];
        if (start[i] + st.ms + st.gap > t) t = start[i] + st.ms + st.gap;
    }
    return t;
}

float* render(const Recipe& snd, float mul, int& total, void* (*alloc)(size_t), void (*release)(void*)) {
    const uint8_t parts = snd.n < PARTS_MAX ? snd.n : PARTS_MAX;
    int start[PARTS_MAX];
    const int t = layOut(snd, start);
    total = (t + snd.echoMs * 6 + 30) * (int)RATE / 1000;
    float* mix = (float*)alloc((size_t)total * sizeof(float));
    if (!mix) return nullptr;
    memset(mix, 0, (size_t)total * sizeof(float));
    uint32_t lcg = 0x5EED1234u;
    float lp = 0;
    for (uint8_t i = 0; i < parts; i++) {
        Part st = snd.p[i];
        if (mul != 1.0f && st.kind != AIR && st.kind != NOISE)
            for (int k = 0; k < 4; k++) st.p[k] = (uint16_t)(st.p[k] * mul + 0.5f);
        const int at = start[i] * (int)RATE / 1000, N = st.ms * (int)RATE / 1000;
        if (at < 0 || N <= 0 || at + N > total) continue;
        switch (st.kind) {
            case VOICE: renderVoice(st, mix + at, N); break;
            case BELL:  renderBell(st, mix + at, N);  break;
            case AIR:   renderAir(st, mix + at, N);   break;
            case PLUCK: renderPluck(st, mix + at, N); break;
            case KALIMBA: {
                renderPluck(st, mix + at, N);
                Part b = { BELL, 0, 0, 0, 300, 0, 2, 0, (uint8_t)(st.lv * 35 / 100), { (uint16_t)(st.p[0] * 2) }, {}, { 1, 0.4f, 110 } };
                renderBell(b, mix + at, 300 * (int)RATE / 1000);
                break;
            }
            default:    renderTone(st, mix + at, N, lcg, lp); break;
        }
    }
    if (snd.echoMs) {
        const int D = snd.echoMs * (int)RATE / 1000;
        float* line = (float*)alloc((size_t)D * sizeof(float));
        if (line) {
            memset(line, 0, (size_t)D * sizeof(float));
            for (int n = 0, i = 0; n < total; n++) {
                const float z = line[i];
                line[i] = mix[n] + z * snd.fb;
                mix[n] += z * snd.mix;
                if (++i == D) i = 0;
            }
            release(line);
        }
    }
    return mix;
}

}  // namespace SoundKit
