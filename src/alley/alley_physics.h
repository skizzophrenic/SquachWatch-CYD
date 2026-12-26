#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace AlleyMotion {
struct Surface {
    int left, right, y;
};

struct Flick {
    float vx = 0, vy = 0;
    int x = 0, y = 0;
    uint32_t sampled = 0, motionAt = 0;
    void reset(int px, int py, uint32_t now) { *this = {0, 0, px, py, now, now}; }
    void sample(int px, int py, uint32_t now) {
        const uint32_t elapsed = now - sampled;
        if (elapsed < 8) return;
        if (px == x && py == y) return;
        motionAt = now;
        const float weight = elapsed > 80 ? 1.0f : 0.65f;
        const float inverse = 1000.0f / elapsed;
        vx += weight * ((px - x) * inverse - vx);
        vy += weight * ((py - y) * inverse - vy);
        x = px;
        y = py;
        sampled = now;
    }
    float releaseX(uint32_t now) const { return release(vx, now); }
    float releaseY(uint32_t now) const { return release(vy, now); }
private:
    float release(float v, uint32_t now) const {
        const auto age = now - motionAt;
        if (age >= 135 || std::abs(v) < 45.0f) return 0;
        const float gain = age <= 45 ? 1.0f : (135 - age) / 90.0f;
        return std::clamp(v * gain, -640.0f, 640.0f);
    }
};

struct Flight {
    float x = 0, y = 0, vx = 0, vy = 0;
    float impact = 0;
    uint32_t stepped = 0;
    bool bounced = false;
    void launch(int px, int py, float speedX, float speedY, uint32_t now) {
        *this = {float(px), float(py), speedX, speedY, 0, now, false};
    }
    bool tick(uint32_t now, int left, int right, int ceiling, const Surface* surfaces, unsigned count,
              float gravity, float bounceThreshold, float bounceResponsePercent,
              float wallBouncePercent, float groundFrictionPercent, int* landedSurface = nullptr) {
        constexpr uint32_t StepMs = 8;
        constexpr float dt = 0.008f;
        // A menu suspension shifts the clock explicitly. A long render stall
        // can catch up for at most 250 ms before returning to the input loop.
        if (now - stepped > 250) stepped = now - 250;
        while (now - stepped >= StepMs) {
            stepped += StepMs;
            const float oldY = y;
            x += vx * dt;
            if (x < left || x > right) {
                x = std::clamp(x, float(left), float(right));
                vx *= -wallBouncePercent / 100.0f;
            }
            y += vy * dt + 0.5f * gravity * dt * dt;
            vy += gravity * dt;
            if (y < ceiling) {
                y = ceiling;
                vy = std::max(0.0f, vy * -0.15f);
            }
            if (vy < 0) continue;
            const Surface* hit = nullptr;
            for (unsigned i = 0; i < count; ++i) {
                const auto& s = surfaces[i];
                if (x >= s.left && x <= s.right && oldY <= s.y && y >= s.y &&
                    (!hit || s.y < hit->y)) hit = &s;
            }
            if (!hit) continue;
            y = hit->y;
            impact = std::max(impact, vy);
            if (!bounced && vy > bounceThreshold) {
                bounced = true;
                vx *= groundFrictionPercent / 100.0f;
                vy = -std::min(94.0f, vy * bounceResponsePercent / 100.0f);
                continue;
            }
            vx = vy = 0;
            if (landedSurface) *landedSurface = int(hit - surfaces);
            return true;
        }
        return false;
    }
};
}
