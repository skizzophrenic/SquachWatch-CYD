// Host test for src/sense_cyd/csi_motion_model.* on the classic ESP32's int8
// L-LTF readings: which tones it reads and in what order, the phase line it
// takes out, and a whole room -- still with the timing jitter every real
// reading carries, then someone walking through it.
#include "../src/sense_cyd/csi_motion_model.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails = 0;
static void check(bool ok, const char* what) {
    printf("  %-58s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) fails++;
}
static double urand() { return rand() / (RAND_MAX + 1.0); }
static double gauss() { return sqrt(-2 * log(urand() + 1e-12)) * cos(6.283185307 * urand()); }
static int8_t clip8(double v) { return (int8_t)(v > 127 ? 127 : (v < -128 ? -128 : lround(v))); }

// One reading in the radio's order: slot s is subcarrier s for 0..31 and
// s - 64 for 32..63, two bytes each, imaginary first.
static void reading(int8_t* buf, const double* amp, const double* ph, double slope, double common, double noise) {
    for (int s = 0; s < 64; s++) {
        const int k = s < 32 ? s : s - 64;
        const bool used = k != 0 && k >= -26 && k <= 26;
        const double a = used ? amp[s] : 0.0;
        const double p = ph[s] + slope * k + common;
        buf[s * 2]     = clip8(a * sin(p) + noise * gauss());
        buf[s * 2 + 1] = clip8(a * cos(p) + noise * gauss());
    }
}

int main() {
    srand(7);
    printf("csi motion model (classic ESP32 readings):\n");

    // ---- the tones -------------------------------------------------------
    {
        int8_t buf[128];
        for (int s = 0; s < 64; s++) { buf[s * 2] = (int8_t)s; buf[s * 2 + 1] = (int8_t)(-s); }
        float re[64], im[64], x[64];
        const size_t n = CsiMotionModel::legacyTones(buf, 128, re, im, x);
        check(n == 50, "50 data tones");
        bool order = true, values = true;
        for (size_t i = 1; i < n; i++) if (!(x[i] > x[i - 1])) order = false;
        for (size_t i = 0; i < n; i++) {
            const int k = (int)x[i], s = k < 0 ? 64 + k : k;
            if (im[i] != (float)s || re[i] != (float)(-s)) values = false;
            if (k == 0 || k == 1 || k == -1 || k < -26 || k > 26) values = false;
        }
        check(order && x[0] == -26 && x[n - 1] == 26, "in frequency order, -26 to +26");
        check(values, "each one read from its own slot, no guards, no +-1");
        check(CsiMotionModel::legacyTones(buf, 100, re, im, x) == 0, "a short reading gives none");
    }

    // ---- the phase line ----------------------------------------------------
    {
        float x[50], d[50];
        size_t n = 0;
        for (int k = -26; k <= 26; k++) if (k < -1 || k > 1) x[n++] = (float)k;
        // A steep line, wrapped into +-pi as atan2 hands it over.
        for (size_t i = 0; i < n; i++) d[i] = (float)remainder(0.9 * x[i] + 0.4, 6.283185307);
        const float flat = CsiMotionModel::phaseResidualRms(d, x, n);
        for (size_t i = 0; i < n; i++) d[i] = (float)remainder(0.9 * x[i] + 0.4 + (i >= 20 && i < 26 ? 0.8 : 0.0), 6.283185307);
        const float bump = CsiMotionModel::phaseResidualRms(d, x, n);
        printf("    line %.5f  line + a bump on six tones %.3f\n", flat, bump);
        check(flat < 1e-3f, "a wrapped straight line leaves nothing");
        check(bump > 0.15f, "a bump on a few tones still shows");
    }

    // ---- a room ----------------------------------------------------------
    // 50 readings a second. Still: the same channel every time, but each
    // reading arrives with its own timing slope and common phase (the radio's
    // clock against the router's) and a little noise. Then a person: a few
    // tones' amplitude and phase swing at walking pace.
    {
        double amp[64], ph[64];
        for (int s = 0; s < 64; s++) { amp[s] = 20 + 25 * urand(); ph[s] = urand() * 6.283; }
        CsiMotionModel m;
        uint32_t now = 1000;
        m.reset(now, 15000, 1000);
        int8_t buf[128];
        uint32_t accepted = 0;
        int stillMotion = 0, stillSecs = 0, walkMotion = 0, walkSecs = 0;
        for (int sec = 0; sec < 75; sec++) {
            const bool walking = sec >= 45;
            for (int f = 0; f < 50; f++) {
                double a2[64], p2[64];
                for (int s = 0; s < 64; s++) {
                    a2[s] = amp[s]; p2[s] = ph[s];
                    if (walking) {
                        const double t = sec + f / 50.0;
                        const double w = sin(6.283 * (0.7 * t + s * 0.37));
                        a2[s] *= 1.0 + 0.25 * w;
                        p2[s] += 0.5 * w;
                    }
                }
                reading(buf, a2, p2, (urand() - 0.5) * 0.5, urand() * 6.283, 1.2);
                m.addSample(buf, 128, -55, now, (f & 7) == 0, CsiMotionModel::SampleEncoding::SIGNED_8_IMAG_REAL);
                accepted++;
                now += 20;
            }
            m.tick(now, accepted, 0);
            if (!m.calibrated()) continue;
            const bool moving = m.motionScore() >= CsiMotionModel::kMotionThreshold;
            if (sec >= 20 && sec < 45) { stillSecs++; stillMotion += moving; }
            if (sec >= 48) { walkSecs++; walkMotion += moving; }
        }
        printf("    still: MOTION in %d of %d s   walking: MOTION in %d of %d s   tones %u\n",
               stillMotion, stillSecs, walkMotion, walkSecs, (unsigned)m.carriers());
        check(m.carriers() == 50, "the model reads 50 tones");
        check(stillSecs > 0 && stillMotion * 5 <= stillSecs, "a still room with timing jitter is mostly still");
        check(walkSecs > 0 && walkMotion * 10 >= walkSecs * 8, "someone walking reads as MOTION");
    }

    printf(fails ? "csi motion: %d FAILED\n" : "csi motion: all ok\n", fails);
    return fails ? 1 : 0;
}
