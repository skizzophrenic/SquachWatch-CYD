// The 3D Squachy: pictures instead of drawing (src/squachy_star_art.h), on the
// boards with the room for them (SQW_STAR in include/settings.h). Included by
// squachy.cpp under squachy_look.h. He wears nothing: dressed, he is drawn.
#include "squachy_star_art.h"
namespace Star {
enum Frame : uint8_t { QUIET = 0, WALK = 4, ARMS_UP = 12 };

// One row of a picture, stretched to n pixels: colors into out, 0 where he is not.
static void rowOf(uint8_t f, int v, bool flip, float k, uint8_t* out, int n) {
    memset(out, 0, n);
    if (v < 0 || v >= CH) return;
    uint8_t src[CW];
    memset(src, 0, sizeof src);
    const uint8_t* p = RUNS + BASE[f] + ROW[f * CH + v];
    const uint8_t* e = f * CH + v + 1 < FRAMES * CH && v + 1 < CH ? RUNS + BASE[f] + ROW[f * CH + v + 1] : f + 1 < FRAMES ? RUNS + BASE[f + 1] : RUNS + sizeof RUNS;
    for (int x = 0; p < e && x < CW; p++) { const int c = *p >> 3, l = (*p & 7) + 1; for (int i = 0; i < l && x < CW; i++) src[x++] = (uint8_t)c; }
    for (int x = 0; x < n; x++) { const int u = (int)((float)x / k); if (u < CW) out[x] = src[flip ? CW - 1 - u : u]; }
}

// floor: where his soles stand. breath: 0 to 1. fur: 0 for his own browns, or a
// color to lean them toward, by amt of 256. lens: his shades.
void draw(TFT_eSPI& t, int cx, int floorY, float scale, uint8_t f, bool flip, float breath, uint16_t lens, uint16_t fur, uint16_t amt, uint16_t key, uint16_t ra, uint16_t rb, bool glow) {
    static uint8_t rows[3][512];
    const float k = scale / 2.62f;
    const int edge = k > 1.7f ? 2 : 1, rim = scale > 2.4f ? 2 : 1;
    const int W = Look::least((int)(CW * k) + 1, 500 - 2 * edge), ft = (int)(FOOT[f] * k + 0.5f), H = (int)(CH * k) + 1;
    const int x0 = cx - W / 2, y0 = floorY - ft;
    if (!DrawBand::has(y0 - edge, y0 + H + edge)) return;
    uint16_t pal[sizeof PAL];
    for (uint8_t i = 0; i < sizeof PAL; i++) {
        const uint8_t c = PAL[i];
        pal[i] = Look::c332(c >> 5, c >> 2 & 7, c & 3);
        if (i >= 1 && i <= 7 && amt) pal[i] = Theme::blend(pal[i], fur, amt);     // his browns
    }
    pal[LENS_DARK] = Theme::blend(TFT_BLACK, lens, 90); pal[LENS_LIT] = lens;
    if (glow) {
        const uint16_t g = Theme::blend(TFT_BLACK, ra, 72);
        const int n = (int)(scale * 2.4f), w = (int)(scale * 19.0f);
        for (int y = 0; y < n; y++) { const int h = (int)(sqrtf(1.0f - Look::sqr((float)y / (float)n)) * (float)w); t.drawFastHLine(cx - h, floorY + y, 2 * h, g); }
    }
    auto srcRow = [&](int y) -> int {                                       // he breathes from the feet up
        if (y < 0) return -1;
        const float v = (float)y / k, up = 1.0f - Look::least(1.0f, v / (float)FOOT[f]);
        return (int)(v - up * 2.4f * breath);
    };
    const int n = W + 2 * edge;
    int at = -1000;
    for (int y = -edge; y < H + edge; y++) {
        if (!DrawBand::has(y0 + y, y0 + y + 1)) continue;
        for (int i = 0; i < 3; i++) {                                       // above, here, below: shuffled along, not read again
            if (at == y - 1 && i < 2) { memcpy(rows[i], rows[i + 1], n); continue; }
            const int yy = y + (i - 1) * edge;
            memset(rows[i], 0, n);
            if (yy >= 0) rowOf(f, srcRow(yy), flip, k, rows[i] + edge, W);
        }
        at = edge == 1 ? y : -1000;
        const uint8_t *up = rows[0], *me = rows[1], *dn = rows[2];
        const bool lit = y < ft - (int)(6.0f * k);
        auto has = [&](int x) { return x >= 0 && x < n && me[x]; };
        int from = 0; uint32_t last = 0x10000;
        for (int x = 0; x <= n; x++) {
            uint32_t c = 0x10000;                                           // nothing of his here
            if (x < n) {
                if (me[x]) {
                    c = pal[me[x]];
                    if (lit) { if (!has(x + 1) || (rim > 1 && !has(x + 2))) c = ra; else if (!has(x - 1) || (rim > 1 && !has(x - 2))) c = rb; }
                } else if (has(x + 1) || has(x - 1) || (edge > 1 && (has(x + 2) || has(x - 2))) || up[x] || dn[x]) c = key;
            } else c = 0x20000;
            if (c != last) { if (last < 0x10000) t.drawFastHLine(x0 - edge + from, y0 + y, x - from, (uint16_t)last); from = x; last = c; }
        }
    }
}
}   // namespace Star
