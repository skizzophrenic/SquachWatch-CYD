// The whole-number sounds (src/sound_fast.inc, for chips with no decimal
// maths) against the plain ones: every sound in every set, side by side.
#define SoundKit SoundKitFast
#define SQW_SOUND_INT 1
#include "../src/sound_kit.cpp"
#undef SoundKit
#include <stdio.h>
#include <stdlib.h>

namespace SoundKit {                              // the plain ones, from their own file
struct Recipe;
const Recipe& recipe(uint8_t set, uint8_t ev);
const Recipe& extra(uint8_t x);
float* render(const Recipe& s, float mul, int& total, void* (*alloc)(size_t), void (*release)(void*));
}

static int bad = 0;
static double worst = 999;
static void hold(const char* what, int a, int b, const SoundKit::Recipe& R, const SoundKitFast::Recipe& Q, float mul) {
    int n = 0, m = 0;
    float* x = SoundKit::render(R, mul, n, malloc, free);
    float* y = SoundKitFast::render(Q, mul, m, malloc, free);
    double sig = 0, err = 0, far = 0;
    if (n == m) for (int i = 0; i < n; i++) { const double d = (double)x[i] - y[i]; sig += (double)x[i] * x[i]; err += d * d; }
    // Loudness, 20 ms at a time: no step may be off by 2% of the loudest one.
    double top = 0, off = 0;
    if (n == m) for (int i = 0; i + 320 <= n; i += 320) {
        double p = 0, q = 0;
        for (int k = 0; k < 320; k++) { p += (double)x[i + k] * x[i + k]; q += (double)y[i + k] * y[i + k]; }
        p = sqrt(p / 320); q = sqrt(q / 320);
        if (p > top) top = p;
        if (fabs(p - q) > off) off = fabs(p - q);
    }
    far = top > 0 ? off / top : 1;
    const double db = err > 0 ? 10 * log10(sig / err) : 200;
    if (db < worst) worst = db;
    // A square wave whose edge lands one sample over is 17 dB "apart" and sounds the same.
    const bool ok = n == m && sig > 0 && db > 15 && far < 0.02;
    if (!ok) bad++;
    if (!ok || getenv("SHOW")) printf("%s %s%d.%d x%.2f: %.0f dB apart, loudness off %.1f%%\n", ok ? "ok  " : "FAIL", what, a, b, mul, db, far * 100);
    free(x); free(y);
}

int main() {
    static const float M[3] = { 1.0f, 1.122f, 0.891f };
    for (int s = 0; s < SoundKitFast::SET_COUNT; s++)
        for (int e = 0; e < SoundKitFast::EV_COUNT; e++)
            for (int k = 0; k < 3; k++) hold("set", s, e, SoundKit::recipe(s, e), SoundKitFast::recipe(s, e), M[k]);
    for (int x = 0; x < SoundKitFast::X_COUNT; x++) hold("extra", x, 0, SoundKit::extra(x), SoundKitFast::extra(x), 1.0f);
    printf("sound_fast: %s, the furthest is %.0f dB apart\n", bad ? "FAILED" : "all match", worst);
    return bad ? 1 : 0;
}
