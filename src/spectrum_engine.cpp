// Captures into levels: a 256-point FFT over each stretch of samples, the
// middle 25 MHz of it kept, and the receiver's own quiet curve taken off.
#include "spectrum_engine.h"
#if SQW_SDR
#include <Arduino.h>
#include <math.h>
#include "spectrum_model.h"
#if defined(CONFIG_IDF_TARGET_ESP32C5)
#define SPEC_FIX 1                            // no decimals in this chip: spectrum_fix.h
#include "spectrum_fix.h"
#else
#define SPEC_FIX 0
#endif
namespace SpectrumEngine {
using namespace SpectrumModel;
// Four short captures a hop, not one long one: a WiFi packet is longer than a
// capture, so looks that touch only count once.
static const int N = 256, LOOKS = 4, CAPS = 4;
uint32_t sweepUs, tuneUs, lost;
#if defined(CONFIG_IDF_TARGET_ESP32)
static const float FLOOR0 = 46.0f;
#elif defined(TAB5)
static const float FLOOR0 = 37.5f;           // the ESP32-C6
#elif defined(CONFIG_IDF_TARGET_ESP32C5)
static const float FLOOR0 = 38.0f;           // measured 2026-12-30
#else
static const float FLOOR0 = 42.0f;
#endif
float floorDb = FLOOR0;
// The receive filter's own shape, dB under its middle, every 1.25 MHz from
// -12.5 to +12.5 (measured 2026-12-23, all three chips, with nothing in the way).
// Past +-10 it is falling, but the receiver's noise falls with it, so what is
// there still stands as far above the floor.
#if defined(CONFIG_IDF_TARGET_ESP32)
static const float SHAPE[21] = { 18.5f, 12.5f, 5.5f, 2.5f, 2, 1, .5f, 0, 0, 0, 0, 0, 0, .5f, 1, 1, 2, 2.5f, 5, 11.5f, 18 };
#elif defined(TAB5)
static const float SHAPE[21] = { 9, 3.7f, .5f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, .3f, .4f, .4f, .5f, .9f, 1.6f, 4.6f, 9.5f };
#elif defined(CONFIG_IDF_TARGET_ESP32C5)
static const float SHAPE[21] = { 9, 6, 2.1f, 1.2f, .5f, .4f, 0, 0, 0, 0, 0, 0, 0, .3f, .4f, .4f, .4f, 1.3f, 2.4f, 6.4f, 9.8f };
#else
static const float SHAPE[21] = { 13, 7, 1.5f, .5f, .5f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, .5f, 1, 7, 13 };
#endif
#if SPEC_FIX
struct Work { int32_t re[N], im[N]; SpectrumFix::Tables t; uint64_t mean[HOP_MAX]; uint32_t most[HOP_MAX], lim[HOP_MAX]; int16_t shape[161]; uint8_t hits[BINS], lv[BINS], heard[HOPS]; };
#else
struct Work { float re[N], im[N], win[N], c[N / 2], s[N / 2], mean[HOP_MAX], most[HOP_MAX], lim[HOP_MAX]; uint8_t rev[N], hits[BINS], lv[BINS], heard[HOPS]; };
#endif
static Work* w;
static float shapeAt(int off);

bool begin() {
    w = (Work*)heap_caps_malloc(sizeof(Work), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!w) return false;
#if SPEC_FIX
    SpectrumFix::prepare(w->t);
    for (int i = 0; i <= 160; i++) w->shape[i] = (int16_t)(shapeAt(i - 80) * 256);
#else
    for (int i = 0; i < N; i++) {
        w->win[i] = 0.5f - 0.5f * cosf(2 * PI * i / (N - 1));
        int r = 0; for (int b = 0; b < 8; b++) if (i & (1 << b)) r |= 128 >> b;
        w->rev[i] = (uint8_t)r;
    }
    for (int i = 0; i < N / 2; i++) { w->c[i] = cosf(2 * PI * i / N); w->s[i] = -sinf(2 * PI * i / N); }
#endif
    if (!SdrRadio::begin()) return false;
    // Three quarters of the gain range: the quiet floor is the receiver's own
    // noise there, and a strong signal still has 45 dB of room above it.
    SdrRadio::setGain((int)SdrRadio::gainMax() * 3 / 4);
    return true;
}

#if SPEC_FIX
static void IRAM_ATTR __attribute__((optimize("O2"))) fft() { SpectrumFix::fft(w->t, w->re, w->im); }
#else
static void IRAM_ATTR fft() {
    float *re = w->re, *im = w->im;
    for (int half = 1, step = N / 2; half < N; half <<= 1, step >>= 1)
        for (int k = 0; k < half; k++) {
            const float c = w->c[k * step], s = w->s[k * step];
            for (int i = k; i < N; i += half * 2) {
                const int h = i + half;
                const float x = re[h] * c - im[h] * s, y = re[h] * s + im[h] * c;
                re[h] = re[i] - x; im[h] = im[i] - y; re[i] += x; im[i] += y;
            }
        }
}
#endif

static float shapeAt(int off) {           // off: bins from the middle, -80..80
    const float p = (off + 80) / 8.0f;
    const int k = p >= 20 ? 19 : p < 0 ? 0 : (int)p;
    return SHAPE[k] + (SHAPE[k + 1] - SHAPE[k]) * (p - k);
}

static bool hop(int h) {
    const int bins = hopBins(h), off0 = HOP_AT[h] - (5 + 5 * HOP_CHANNEL[h]) * 64 / 10;   // the first bin, from the middle
    uint8_t* const hits = w->hits + HOP_AT[h]; uint8_t* const lvs = w->lv + HOP_AT[h];
    uint32_t t0 = micros();
    if (!SdrRadio::tune(HOP_CHANNEL[h])) return false;
    delayMicroseconds(300);
    tuneUs = micros() - t0;
    // A hit is 9 dB over the quiet curve.
#if SPEC_FIX
    const int floorQ = (int)(floorDb * 256);
    const int16_t* const shape = w->shape + 80 + off0;
#endif
    for (int i = 0; i < bins; i++) {
        w->mean[i] = 0; w->most[i] = 0; hits[i] = 0;
#if SPEC_FIX
        w->lim[i] = SpectrumFix::back(w->t, floorQ - shape[i] + 9 * 256);
#else
        w->lim[i] = powf(10.0f, (floorDb - shapeAt(off0 + i) + 9.0f) / 10.0f);
#endif
    }
    int looks = 0;
    for (int c = 0; c < CAPS; c++) {
        const uint32_t* d = SdrRadio::capture(N * LOOKS);
        if (!d) { lost++; continue; }
        for (int l = 0; l < LOOKS; l++, looks++) {
            const uint32_t* p = d + l * N;
            for (int i = 0; i < N; i++) {
                const uint32_t v = p[i];
#if SPEC_FIX
                const int r = w->t.rev[i];
                w->re[r] = SpectrumFix::point(w->t, i, (int32_t)(v << 22) >> 22);
                w->im[r] = SpectrumFix::point(w->t, i, (int32_t)(v << 12) >> 22);
#else
                const int r = w->rev[i];
                w->re[r] = (float)((int32_t)(v << 22) >> 22) * w->win[i];
                w->im[r] = (float)((int32_t)(v << 12) >> 22) * w->win[i];
#endif
            }
            fft();
            for (int i = 0; i < bins; i++) {
                // The samples come out as LO minus signal, so the spectrum is
                // mirrored: low frequencies are the positive bins.
                const int k = -(off0 + i) & (N - 1);
#if SPEC_FIX
                const uint32_t pw = SpectrumFix::power(w->re[k], w->im[k]);
#else
                const float pw = w->re[k] * w->re[k] + w->im[k] * w->im[k];
#endif
                w->mean[i] += pw;
                if (pw > w->most[i]) w->most[i] = pw;
                if (pw > w->lim[i]) hits[i]++;
            }
        }
    }
    if (!looks) return false;
    // The middle bins are the receiver's own offset, not a signal.
    const int M = -off0;
    if (M > 2 && M < bins - 3) for (int i = M - 2; i <= M + 2; i++) {
        const int from = i <= M ? M - 3 : M + 3;
        w->mean[i] = w->mean[from]; w->most[i] = w->most[from]; hits[i] = hits[from];
    }
    // The quiet floor: the lower quarter of what this hop heard, followed down
    // at once and up very slowly, and never far from the bench's figure -- a
    // jammer must not become the new normal.
    uint8_t hist[64] = { 0 };
    for (int i = 0; i < bins; i++) {
#if SPEC_FIX
        const int q = (SpectrumFix::db(w->t, w->mean[i] / (unsigned)looks) + shape[i] - (int)((FLOOR0 - 8) * 256)) >> 7;
        const int lv = (SpectrumFix::db(w->t, w->most[i]) + shape[i] - floorQ - 7 * 256) >> 7;
        hist[q < 0 ? 0 : q > 63 ? 63 : q]++;
#else
        const float db = 10.0f * log10f(w->mean[i] / looks + 1.0f) + shapeAt(off0 + i);
        const int q = (int)((db - (FLOOR0 - 8)) * 2);
        hist[q < 0 ? 0 : q > 63 ? 63 : q]++;
        const float m = 10.0f * log10f(w->most[i] + 1.0f) + shapeAt(off0 + i) - floorDb;
        // The best of 16 looks at plain noise stands about 6 dB over its mean.
        const int lv = (int)((m - 7.0f) * 2);
#endif
        lvs[i] = (uint8_t)(lv < 0 ? 0 : lv > 110 ? 110 : lv);
    }
    int n = 0, q = 0; while (q < 63 && (n += hist[q]) < bins / 4) q++;
    const float heard = FLOOR0 - 8 + q * 0.5f;
    if (heard < floorDb) floorDb += (heard - floorDb) * 0.2f; else floorDb += 0.002f;
    if (floorDb < FLOOR0 - 6) floorDb = FLOOR0 - 6;
    if (floorDb > FLOOR0 + 6) floorDb = FLOOR0 + 6;
    w->heard[h] = (uint8_t)looks;
    return true;
}

void listen() {
    const uint32_t t0 = micros();
    for (int h = 0; h < HOPS; h++) { w->heard[h] = 0; hop(h); }
    sweepUs = micros() - t0;
}
bool take(uint32_t now) {
    bool any = false;
    for (int h = 0; h < HOPS; h++) if (w->heard[h]) { feed(h, w->lv + HOP_AT[h], w->hits + HOP_AT[h], w->heard[h]); any = true; }
    if (any) endSweep(now);
    return any;
}
}
#endif
