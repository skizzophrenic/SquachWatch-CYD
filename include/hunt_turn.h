// Relative clockwise rotation about local vertical, from BMI270 samples.
#pragma once
#include <cmath>
#include <cstdint>

class HuntTurn {
    float bias[3] = {};
    unsigned samples = 0;
    uint32_t last = 0, start = 0;
    float angle = 0, previous = 0;
public:
    bool ready() const { return samples >= 12; }
    int turnDegrees() const { return (360 + (int)std::lround(angle)) % 360; }

    void feed(uint32_t ms, const float (&a)[3], const float (&g)[3]) {
        const uint32_t dt = ms - last;
        const float norm = std::sqrt(a[0]*a[0] + a[1]*a[1] + a[2]*a[2]);
        // Lost samples or strong linear acceleration invalidate the reference.
        if (dt > 350 || norm < 0.8f || norm > 1.2f) {
            *this = HuntTurn{};
            last = ms;
            return;
        }
        last = ms;
        if (!ready()) {
            if (std::fabs(g[0]) > 2 || std::fabs(g[1]) > 2 || std::fabs(g[2]) > 2) {
                *this = HuntTurn{};
                last = ms;
                return;
            }
            if (!samples) start = ms;
            // Spread the calibration samples across at least half a second.
            if (samples && ms - start < samples * 50) return;
            ++samples;
            for (int i = 0; i < 3; ++i) bias[i] += (g[i] - bias[i]) / samples;
            return;
        }
        float rate = 0;
        for (int i = 0; i < 3; ++i) rate -= (g[i] - bias[i]) * a[i] / norm;
        angle = std::fmod(angle + (rate + previous) * dt * 0.0005f, 360.0f);
        previous = rate;
    }
};
