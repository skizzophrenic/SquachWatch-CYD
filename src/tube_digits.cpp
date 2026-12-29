// SquachWatch-CYD -- digits in glow tubes. See tube_digits.h.
#include "tube_digits.h"
#include "theme.h"
#include <math.h>
#include <string.h>

namespace {
constexpr uint16_t C3(uint16_t r, uint16_t g, uint16_t b) {          // a color the 8-bit frame holds exactly
    return (uint16_t)((((r * 255 / 7) & 0xF8) << 8) | (((g * 255 / 7) & 0xFC) << 3) | ((b * 255 / 3) >> 3));
}

// ---- numerals as pen strokes, on a grid ten wide and sixteen tall ----------
void penLine(TFT_eSPI& t, float ax, float ay, float bx, float by, float w, uint16_t c) {
    const float dx = bx - ax, dy = by - ay, L = sqrtf(dx * dx + dy * dy);
    if (w < 1.6f || L < 0.01f) { t.drawLine((int)lroundf(ax), (int)lroundf(ay), (int)lroundf(bx), (int)lroundf(by), c); return; }
    // Row by row, from the outline of the stroke itself: triangles with a disc
    // on each joint left pimples along every curve.
    const float q = w / 2, nx = -dy / L * q, ny = dx / L * q;
    const int y0 = (int)ceilf((ay < by ? ay : by) - q), y1 = (int)floorf((ay > by ? ay : by) + q);
    for (int y = y0; y <= y1; y++) {
        float lo = 1e6f, hi = -1e6f;
        auto at = [&](float x) { if (x < lo) lo = x; if (x > hi) hi = x; };
        const float ea = y - ay, eb = y - by;
        if (fabsf(ea) <= q) { const float s = sqrtf(q * q - ea * ea); at(ax - s); at(ax + s); }
        if (fabsf(eb) <= q) { const float s = sqrtf(q * q - eb * eb); at(bx - s); at(bx + s); }
        if (fabsf(dy) > 0.01f) for (int s = -1; s <= 1; s += 2) { const float u = (y - (ay + ny * s)) / dy; if (u >= 0 && u <= 1) at(ax + nx * s + dx * u); }
        const int x0 = (int)lroundf(lo), x1 = (int)lroundf(hi);
        if (hi >= lo && x1 > x0) t.drawFastHLine(x0, y, x1 - x0, c);
    }
}
// Points of a digit, two bytes each in quarters of a grid square; 255 lifts the pen.
const uint8_t PEN[] = {
    20,4, 28,6, 33,13, 36,24, 36,40, 33,51, 28,58, 20,60, 12,58, 7,51, 4,40, 4,24, 7,13, 12,6, 20,4, 255,255,                     // 0
    10,14, 23,4, 23,60, 255,255,                                                                                                  // 1
    5,19, 7,11, 13,5, 20,4, 28,5, 34,11, 35,19, 33,27, 5,60, 36,60, 255,255,                                                      // 2
    6,11, 13,5, 20,4, 28,6, 33,12, 33,20, 28,28, 19,31, 28,33, 34,39, 35,47, 32,55, 26,59, 18,60, 10,58, 5,52, 255,255,           // 3
    28,60, 28,4, 4,44, 38,44, 255,255,                                                                                            // 4
    33,4, 9,4, 6,30, 13,25, 21,24, 29,27, 35,34, 36,43, 33,53, 26,59, 18,60, 10,58, 4,52, 255,255,                                // 5
    29,4, 14,20, 7,31, 4,42, 7,52, 13,58, 20,60, 28,58, 34,52, 36,43, 34,33, 28,27, 20,25, 12,27, 6,34, 255,255,                  // 6
    4,4, 36,4, 16,60, 255,255,                                                                                                    // 7
    20,4, 28,6, 33,12, 33,20, 28,27, 20,30, 12,27, 7,20, 7,12, 12,6, 20,4, 255,254, 20,31, 29,34, 35,40, 36,47, 33,54, 28,58, 20,60, 12,58, 7,54, 4,47, 5,40, 11,34, 20,31, 255,255,   // 8
    34,30, 28,37, 20,39, 12,37, 6,31, 4,22, 6,12, 12,6, 20,4, 27,6, 33,12, 36,22, 33,33, 26,44, 11,60, 255,255 };                 // 9
void penDigit(TFT_eSPI& t, float x, float y, float w, float h, int d, float pen, uint16_t c) {
    const uint8_t* p = PEN;
    for (int skip = d; skip > 0; p += 2) if (p[0] == 255 && p[1] == 255) skip--;
    float ax = 0, ay = 0; bool down = false;
    for (;; p += 2) {
        if (p[0] == 255) { if (p[1] == 255) return; down = false; continue; }
        const float bx = x + p[0] * w / 40, by = y + p[1] * h / 64;
        if (down) penLine(t, ax, ay, bx, by, pen, c);
        ax = bx; ay = by; down = true;
    }
}

int faceDigit(char c) { return c >= '0' && c <= '9' ? c - '0' : -1; }

// One glow tube at (x, y), its digit d lit (-1 is out) and g the one showing while it rolls.
void tubeOne(TFT_eSPI& t, int x, int y, float k, int d, int g, bool dip, bool set) {
    auto S = [&](float v) { return (int)(v * k + 0.5f); };
    const int tw = S(34), th = S(53), by = y + S(52) - S(2); const bool lit = d >= 0;
    t.fillCircle(x + tw / 2, y, S(2.2f), C3(4, 4, 3));                                                                 // the nipple it was sealed at
    t.fillRoundRect(x - 1, y - 1, tw + 2, th, S(14), C3(3, 3, 2)); t.fillRoundRect(x, y, tw, th - 2, S(13), lit ? C3(2, 0, 0) : C3(1, 0, 0));
    if (lit) t.fillRoundRect(x + S(4), y + S(6), tw - 2 * S(4), S(38), S(10), C3(3, 1, 0));                           // the glow in the gas
    const int gap = S(4) < 3 ? 3 : S(4); for (int v = x + S(4); v < x + tw - S(3); v += gap) t.drawFastVLine(v, y + S(7), S(38), lit ? C3(2, 0, 0) : C3(2, 1, 0));   // the anode's mesh
    const float dx = x + S(8.5f), dy = y + S(9), dw = tw - 2 * S(8.5f), dh = S(33);
    penDigit(t, dx + 1, dy + 1, dw, dh, (d + 3) % 10, 1, lit ? C3(4, 1, 0) : C3(2, 1, 0));                              // the numerals behind it
    if (lit) {
        const float u = k;
        penDigit(t, dx, dy, dw, dh, g, 8.4f * u, C3(4, 0, 0));
        penDigit(t, dx, dy, dw, dh, g, 5.4f * u, dip || !set ? C3(5, 1, 0) : C3(7, 2, 0));
        if (!dip) penDigit(t, dx, dy, dw, dh, g, 2.6f * u, set ? C3(7, 5, 0) : C3(6, 2, 0));
        if (!dip && set) penDigit(t, dx, dy, dw, dh, g, 1, C3(7, 7, 2));
    }
    t.fillRect(x + S(3), y + S(12), S(1.5f) < 1 ? 1 : S(1.5f), S(24), C3(6, 6, 3)); t.fillRect(x + tw - S(4), y + S(16), 1, S(14), C3(4, 4, 3));   // light on the glass
    t.fillRect(x - S(1), by - S(5), tw + 2 * S(1), S(5), Theme::BLACK); t.fillRect(x, by - S(4), tw, S(4), C3(6, 5, 1)); t.fillRect(x, by - S(2), tw, S(2), C3(4, 3, 0));   // its socket
    if (lit) t.fillRect(x + S(3), by, tw - 2 * S(3), S(2), C3(7, 4, 1));                                                 // and its light on the wood
}
}  // namespace

void tubeDigits(TFT_eSPI& t, int cx, int y, float k, const char* digits, uint32_t now) {
    const int n = (int)strlen(digits), step = (int)(38 * k + 0.5f);
    for (int i = 0; i < n; i++) {
        const uint32_t q = ((now / 70) * 2654435761u + i * 40503u) >> 16;
        const int d = faceDigit(digits[i]);
        tubeOne(t, cx - (n * step - (int)(4 * k + 0.5f)) / 2 + i * step, y, k, d, d, q % 97 == 0, true);
    }
}
