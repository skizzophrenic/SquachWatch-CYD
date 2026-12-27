// HUMAN SENSING's engine on a pretend room: pairs of answers every 40 ms, the
// radio's noise on each, and a person as one reflection whose path changes.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/sense_cyd/room_sense.h"
#include "test_util.h"

static uint32_t rs = 7;
static float rnd() { rs = rs * 1664525u + 1013904223u; return (rs >> 8) / 16777216.0f; }
static float gauss() { float s = 0; for (int i = 0; i < 12; i++) s += rnd(); return s - 6; }

struct Room {
    RoomSense m; uint32_t t = 1000; float path = 0, amp = 0, noise = 0.8f;
    int moving = 0, here = 0, empty = 0, ticks = 0;
    Room() { m.reset(t); }
    void one(uint32_t at, bool junk) {
        int8_t iq[128];
        for (int s = 0; s < 64; s++) {
            const int k = s < 32 ? s : s - 64;
            const float ph = 0.11f * k, g = 24 + 6 * sinf(k * 0.21f), r = amp * 24, q = path + 0.02f * k * path;
            float re = g * cosf(ph) + r * cosf(q) + gauss() * noise, im = g * sinf(ph) + r * sinf(q) + gauss() * noise;
            if (junk) { re = (rnd() - 0.5f) * 200; im = (rnd() - 0.5f) * 200; }
#if defined(ROOM_SENSE_C5)
            // The C5's shape: tones -26 to -1, 12 bits in 16, one spoiled word at the front.
            if (k < -26 || k > -1) continue;
            const int v[2] = { (int)lroundf(im * 8), (int)lroundf(re * 8) };
            for (int j = 0; j < 2; j++) { const int at2 = (k + 26) * 4 + j * 2; iq[at2] = (int8_t)(v[j] & 0xFF); iq[at2 + 1] = (int8_t)((v[j] >> 8) & 0x0F); }
            if (k == -26) { iq[0] = (int8_t)(rnd() * 255); iq[1] = 7; }
        }
        m.add(iq, 106, -60, at);
#else
            iq[s * 2] = (int8_t)lroundf(im); iq[s * 2 + 1] = (int8_t)lroundf(re);
        }
        m.add(iq, 128, -60, at);
#endif
    }
    // speed: radians a second the reflection turns (walking ~50). junkAt: a garbage reading then.
    void run(float seconds, float speed, float a, float junkEvery = 0) {
        moving = here = empty = ticks = 0; amp = a;
        const uint32_t end = t + (uint32_t)(seconds * 1000); uint32_t nextJunk = junkEvery ? t + 2000 : 0xffffffffu;
        for (; t < end; t += 10) {
            path += speed * 0.01f;
            if (t % 40 == 0) { const bool j = t >= nextJunk; if (j) nextJunk = t + (uint32_t)(junkEvery * 1000); one(t, j); one(t + 2, false); }
            if (m.tick(t)) { ticks++; moving += m.state() == RoomSense::MOVING; here += m.state() == RoomSense::HERE; empty += m.state() == RoomSense::EMPTY; }
        }
    }
};

int main() {
    suite("room sense (HUMAN SENSING, one router):");
    {
        Room r; r.run(3, 0, 0);
        ck("ready within three seconds, no standing still first", r.m.state() == RoomSense::EMPTY);
        r.run(120, 0, 0);
        ck("an empty room never moves", r.moving == 0);
        ck("and nobody is sitting in it", r.here == 0);
        r.run(4, 50, 0.10f);
        ck("somebody walking is movement", r.moving > r.ticks * 7 / 10);
        r.run(6, 0, 0.10f);
        ck("and it stops when they do", r.moving <= 5);
    }
    {   // one garbage reading at a time is not a person
        Room r; r.run(10, 0, 0); r.run(60, 0, 0, 5);
        ck("a garbage reading now and then is dropped", r.moving == 0);
    }
    {   // walks in, sits down, sways: still here. The same sway from nowhere is not.
        auto sway = [](Room& r, int& here, int& moving, int& n) {   // 40 s of leaning about
            here = moving = n = 0;
            for (int i = 0; i < 80; i++) { r.run(0.5f, i % 8 < 4 ? 0.35f : -0.35f, 0.12f); here += r.here; moving += r.moving; n += r.ticks; }
        };
        int here, moving, n;
        Room a; a.run(90, 0, 0); a.run(5, 50, 0.12f); a.run(12, 0, 0.12f);
        sway(a, here, moving, n);
        printf("    walked in: here %d, moving %d of %d (still %.3f)\n", here, moving, n, a.m.still());
        ck("somebody who walked in and sat down is still here", here > n * 8 / 10);
        Room b; b.run(90, 0, 0.12f);
        sway(b, here, moving, n);
        printf("    from nowhere: here %d, moving %d of %d (still %.3f)\n", here, moving, n, b.m.still());
        ck("nobody turns up already sitting down", here == 0 && moving == 0 && b.m.still() > 0.035f);
    }
    {   // the answers stop: it says so, and comes back
        Room r; r.run(10, 0, 0);
        for (uint32_t e = r.t + 3000; r.t < e; r.t += 10) r.m.tick(r.t);
        ck("no answers is no opinion", r.m.state() == RoomSense::LOW_DATA);
        r.run(5, 0, 0);
        ck("and it picks up again", r.m.state() == RoomSense::EMPTY);
        r.m.recal(r.t); ck("RECAL learns the room", r.m.learning());
        r.run(11, 0, 0); ck("for ten seconds", !r.m.learning() && r.m.percent(r.t) == 100);
    }
    return report();
}
