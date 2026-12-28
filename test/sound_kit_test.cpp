// The speaker's sounds (sound_kit.h): every one of them really makes a sound,
// at a level near the others', and HOW OFTEN keeps its promises.
#include "test_util.h"
#include "sound_kit.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>
using namespace SoundKit;
static void ck(int line, bool ok) { char n[24]; snprintf(n, sizeof n, "line %d", line); ::ck(n, ok); }

int main() {
    for (uint8_t s = 0; s < SET_COUNT; s++)
        for (uint8_t e = 0; e < EV_COUNT; e++) {
            const Recipe& r = recipe(s, e);
            ck(__LINE__, r.n > 0 && r.n <= PARTS_MAX);
            ck(__LINE__, r.name && strlen(r.name) >= 3 && strlen(r.name) <= 17);
            const float M[3] = { 1.0f, 1.122f, 0.891f };
            for (float m : M) {
                int total = 0;
                float* mix = render(r, m, total, malloc, free);
                ck(__LINE__, mix != nullptr);
                ck(__LINE__, total > (int)RATE / 20 && total < (int)RATE * 4);
                const float g = r.gain > 0 ? r.gain : 1.0f;
                // The loudest 50 ms, which is what the ear goes by.
                const int W = RATE / 20;
                double best = 0; bool finite = true;
                for (int at = 0; at + W <= total; at += W / 2) {
                    double q = 0;
                    for (int i = 0; i < W; i++) { const float v = soft(mix[at + i] * g); if (!isfinite(v) || fabsf(v) > 1.0f) finite = false; q += (double)v * v; }
                    best = std::max(best, sqrt(q / W));
                }
                ck(__LINE__, finite);
                if (best < 0.05 || best > 0.95) printf("%s / %s at %.2f: %.3f\n", setName(s), r.name, m, best);
                ck(__LINE__, best > 0.05 && best < 0.95);
                if (getenv("KIT_DUMP") && m == 1.0f) {
                    printf("REF %u.%u %d", s, e, total);
                    for (float u : { .1f, .3f, .5f, .7f }) { const int a = (int)(total * (double)u); double q = 0; for (int i = 0; i < 400; i++) q += a + i < total ? fabsf(soft(mix[a + i] * g)) : 0; printf(" %.4f", q / 400); }
                    printf("\n");
                }
                free(mix);
            }
        }
    for (uint8_t x = 0; x < X_COUNT; x++) { int n; float* f = render(extra(x), 1, n, malloc, free); ck(__LINE__, f && n > 0); free(f); }

    // Every kind of device has an event.
    ck(__LINE__, eventFor(DetectionType::AXON) == EV_POLICE);
    ck(__LINE__, eventFor(DetectionType::FLOCK) == EV_CAMERA);     // on a pole, not on an officer
    ck(__LINE__, eventFor(DetectionType::ALPR) == EV_CAMERA);
    ck(__LINE__, eventFor(DetectionType::CAMERA) == EV_CAMERA);
    ck(__LINE__, eventFor(DetectionType::AIRTAG) == EV_TRACKER);
    ck(__LINE__, eventFor(DetectionType::HACKER) == EV_HACKER);
    ck(__LINE__, eventFor(DetectionType::LORAWAN) == EV_OTHER);

    {   // CALM: a kind speaks once, then rests; eight seconds between any two.
        Gate g;
        ck(__LINE__, mayPlay(g, CALM, EV_TRACKER, false, 1000));
        ck(__LINE__, !mayPlay(g, CALM, EV_CAMERA, false, 5000));
        ck(__LINE__, mayPlay(g, CALM, EV_CAMERA, false, 9000));
        ck(__LINE__, !mayPlay(g, CALM, EV_TRACKER, false, 60000));
        ck(__LINE__, mayPlay(g, CALM, EV_TRACKER, false, 1000 + KIND_REST_MS));
        ck(__LINE__, !mayPlay(g, CALM, EV_OTHER, false, 900000));
        ck(__LINE__, mayPlay(g, CALM, EV_DRONE, false, 1000 + KIND_REST_MS + 1));   // no waiting for a drone
        ck(__LINE__, !mayPlay(g, CALM, EV_DRONE, false, 1000 + KIND_REST_MS + 9000));
    }
    {   // Police, a hundred in a row, on every setting: all hundred.
        for (uint8_t o = 0; o < OFTEN_COUNT; o++) {
            Gate g; int n = 0;
            for (int i = 0; i < 100; i++) n += mayPlay(g, o, EV_POLICE, true, 1000 + i * 50);
            ck(__LINE__, n == 100);
        }
    }
    {   Gate g;                                    // RARE
        ck(__LINE__, !mayPlay(g, RARE, EV_TRACKER, false, 1000));
        ck(__LINE__, !mayPlay(g, RARE, EV_CAMERA, false, 1000));
        ck(__LINE__, mayPlay(g, RARE, EV_DRONE, false, 1000));
        ck(__LINE__, mayPlay(g, EVERY_ONE, EV_OTHER, false, 1001));
        ck(__LINE__, mayPlay(g, EVERY_ONE, EV_OTHER, false, 1002));
    }
    {   // The clock going round does not wake a kind early or gag it for good.
        Gate g;
        ck(__LINE__, mayPlay(g, CALM, EV_TRACKER, false, 0xFFFFF000u));
        ck(__LINE__, !mayPlay(g, CALM, EV_TRACKER, false, 0x00000100u));
        ck(__LINE__, mayPlay(g, CALM, EV_TRACKER, false, 0xFFFFF000u + KIND_REST_MS));
    }
    return report();
}
