// The 3D Squachy: pictures instead of drawing (src/squachy_star_art.h), on the
// boards with the room for them (SQW_STAR in include/settings.h). Included by
// squachy.cpp under squachy_look.h. Dressed, his pictures come out of the art
// pack (include/outfit_pack.h); without it he is drawn in his clothes.
#include "squachy_star_art.h"
namespace Star {
enum Frame : uint8_t { QUIET = 0, WALK = 4, ARMS_UP = 12 };

#if SQW_WEAR
static const Wear::Suit* s_suit = nullptr;    // what he has on in this picture
#endif
// One row of a picture, stretched to n pixels: colors into out, 0 where he is not.
static uint8_t s_from[512];                    // which pixel of the picture each pixel of the screen shows: worked out once a drawing
static void rowOf(uint8_t f, int v, bool flip, uint8_t* out, int n) {
    memset(out, 0, n);
#if SQW_WEAR
    if (s_suit) {
        const int w = s_suit->w;
        if (v < 0 || v >= s_suit->h) return;
        const uint8_t* src = s_suit->pix + ((uint32_t)f * s_suit->h + v) * w;
        while (n > 0 && s_from[n - 1] >= w) n--;
        if (flip) for (int x = 0; x < n; x++) out[x] = src[w - 1 - s_from[x]];
        else      for (int x = 0; x < n; x++) out[x] = src[s_from[x]];
        return;
    }
#endif
    if (v < 0 || v >= CH) return;
    uint8_t src[CW];
    memset(src, 0, sizeof src);
    const uint8_t* p = RUNS + BASE[f] + ROW[f * CH + v];
    const uint8_t* e = f * CH + v + 1 < FRAMES * CH && v + 1 < CH ? RUNS + BASE[f] + ROW[f * CH + v + 1] : f + 1 < FRAMES ? RUNS + BASE[f + 1] : RUNS + sizeof RUNS;
    for (int x = 0; p < e && x < CW; p++) { const int c = *p >> 3, l = (*p & 7) + 1; for (int i = 0; i < l && x < CW; i++) src[x++] = (uint8_t)c; }
    while (n > 0 && s_from[n - 1] >= CW) n--;
    if (flip) for (int x = 0; x < n; x++) out[x] = src[CW - 1 - s_from[x]];
    else      for (int x = 0; x < n; x++) out[x] = src[s_from[x]];
}

// floor: where his soles stand. breath: 0 to 1. fur: 0 for his own browns, or a
// color to lean them toward, by amt of 256. lens: his shades.
void draw(TFT_eSPI& t, int cx, int floorY, float scale, uint8_t f, bool flip, float breath, uint16_t lens, uint16_t fur, uint16_t amt, uint16_t key, uint16_t ra, uint16_t rb, bool glow) {
    static uint8_t rows[3][512], s_line[512];
    const float k = scale / 2.62f;
    const int edge = k > 1.7f ? 2 : 1, rim = scale > 2.4f ? 2 : 1;
    int cw = CW, ch = CH, foot = FOOT[f];
    const uint8_t* colors = PAL;
    uint8_t dark = LENS_DARK, shine = LENS_LIT;
#if SQW_WEAR
    if (s_suit) { cw = s_suit->w; ch = s_suit->h; foot = ch - s_suit->foot[f]; colors = s_suit->pal; dark = 1; shine = 2; amt = 0; }
#endif
    const int W = Look::least((int)(cw * k) + 1, 500 - 2 * edge), ft = (int)(foot * k + 0.5f), H = (int)(ch * k) + 1;
    const int x0 = cx - W / 2, y0 = floorY - ft;
    if (!DrawBand::has(y0 - edge, y0 + H + edge)) return;
    uint16_t pal[32];
    for (uint8_t i = 0; i < 32; i++) {
        const uint8_t c = i < sizeof PAL || colors != PAL ? colors[i] : 0;
        pal[i] = Look::c332(c >> 5, c >> 2 & 7, c & 3);
        if (i >= 1 && i <= 7 && amt) pal[i] = Theme::blend(pal[i], fur, amt);     // his browns
    }
    pal[dark] = Theme::blend(TFT_BLACK, lens, 90); pal[shine] = lens;
    if (glow) {
        const uint16_t g = Theme::blend(TFT_BLACK, ra, 72);
        const int n = (int)(scale * 2.4f), w = (int)(scale * 19.0f);
        for (int y = 0; y < n; y++) { const int h = (int)(sqrtf(1.0f - Look::sqr((float)y / (float)n)) * (float)w); t.drawFastHLine(cx - h, floorY + y, 2 * h, g); }
    }
    auto srcRow = [&](int y) -> int {                                       // he breathes from the feet up
        if (y < 0) return -1;
        const float v = (float)y / k, up = 1.0f - Look::least(1.0f, v / (float)foot);
        return (int)(v - up * 2.4f * breath);
    };
    const int n = W + 2 * edge;
    for (int x = 0; x < W; x++) { const int u = (int)((float)x / k); s_from[x] = (uint8_t)(u > 255 ? 255 : u); }
    // What a pixel can be: nothing, one of his 31 colors, the line round him, or either rim light.
    enum : uint8_t { NONE = 0, KEY = 32, RIM_A = 33, RIM_B = 34, INKS = 35 };
    uint16_t ink[INKS]; uint8_t ink8[INKS];
    memcpy(ink, pal, sizeof pal); ink[KEY] = key; ink[RIM_A] = ra; ink[RIM_B] = rb;
    for (uint8_t i = 0; i < INKS; i++) ink8[i] = (uint8_t)((ink[i] & 0xE000) >> 8 | (ink[i] & 0x0700) >> 6 | (ink[i] & 0x0018) >> 3);
#if defined(ARDUINO_ARCH_ESP32)
    // His fur changes color nearly every pixel: a call for each run of one or
    // two was 26 of his 32 ms on the S3. Whole rows go straight into the frame.
    FastSprite* const fs = g_frameSprite && &t == static_cast<TFT_eSPI*>(g_frameSprite) && g_frameSprite->rowsUsable() ? g_frameSprite : nullptr;
#endif
    uint8_t* line = s_line;
    int at = -1000;
    for (int y = -edge; y < H + edge; y++) {
        if (!DrawBand::has(y0 + y, y0 + y + 1)) continue;
        for (int i = 0; i < 3; i++) {                                       // above, here, below: shuffled along, not read again
            if (at == y - 1 && i < 2) { memcpy(rows[i], rows[i + 1], n); continue; }
            const int yy = y + (i - 1) * edge;
            memset(rows[i], 0, n);
            if (yy >= 0) rowOf(f, srcRow(yy), flip, rows[i] + edge, W);
        }
        at = edge == 1 ? y : -1000;
        const uint8_t *up = rows[0], *me = rows[1], *dn = rows[2];
        const bool lit = y < ft - (int)(6.0f * k);
        // His row, copied whole; only its ends are looked at. Inside a run of
        // his, the last pixels take one rim light and the first the other. In
        // a gap, the pixels beside a run, or over or under one, are his outline.
        for (int x = 0; x < n;) {
            const int a = x;
            if (me[x]) {
                while (x < n && me[x]) x++;
                memcpy(line + a, me + a, (size_t)(x - a));
                if (lit) {
                    const int r = rim < x - a ? rim : x - a;
                    for (int i = 0; i < r; i++) line[a + i] = RIM_B;
                    for (int i = 1; i <= r; i++) line[x - i] = RIM_A;
                }
            } else {
                for (; x < n && !me[x]; x++) line[x] = (up[x] | dn[x]) ? KEY : NONE;
                const int r = edge < x - a ? edge : x - a;
                if (a > 0) for (int i = 0; i < r; i++) line[a + i] = KEY;
                if (x < n) for (int i = 1; i <= r; i++) line[x - i] = KEY;
            }
        }
        const int left = x0 - edge;
        if (OutlineTrace::P::on) {                                          // his outline, for the fire
            int a = 0, b = n;
            while (a < b && !me[a]) a++;
            while (b > a && !me[b - 1]) b--;
            OutlineTrace::mark(left + a, y0 + y, b - a, 1);
        }
#if defined(ARDUINO_ARCH_ESP32)
        if (fs) {
            int32_t cx0 = 0, cx1 = 0;
            uint8_t* row = fs->rowForWrite(y0 + y, cx0, cx1);
            if (!row) continue;
            const int a = left < cx0 ? (int)cx0 - left : 0, b = left + n > cx1 ? (int)cx1 - left : n;
            row += left;
            for (int x = a; x < b; x++) { const uint8_t c = line[x]; if (c) row[x] = ink8[c]; }
            continue;
        }
#endif
        for (int x = 0; x < n;) {
            const uint8_t c = line[x]; const int from = x;
            while (x < n && line[x] == c) x++;
            if (c) t.drawFastHLine(left + from, y0 + y, x - from, ink[c]);
        }
    }
}

#if SQW_WEAR
// The parts of an outfit that move by themselves, drawn over the picture.
static void trimmings(TFT_eSPI& t, int cx, int floorY, float scale, uint8_t f, uint32_t now) {
    const Wear::Suit& s = *s_suit;
    const float k = scale / 2.62f;
    const int foot = s.h - s.foot[f], dot = Look::most(1, (int)(k * 2.0f));
    auto X = [&](float x) { return cx + (int)(x * k); };
    auto Y = [&](float y) { return floorY - (int)(((float)foot - y) * k); };
    if (s.id == 3) {                                        // TINFOIL: the propeller, on its pin
        const float a = (float)(now % 700u) / 700.0f * 6.2831853f, c = cosf(a) * 13.0f;
        const int y = Y((float)s.top[f] + 4.0f), h = Look::most(2, (int)(4.0f * k));
        const int x1 = X(c), x0 = X(-c), mid = X(0);
        t.fillRect(Look::least(x0, mid), y - h / 2, abs(mid - x0) + 1, h, 0x1A9F);
        t.fillRect(Look::least(x1, mid), y - h / 2, abs(mid - x1) + 1, h, 0xF945);
        t.fillRect(mid - dot, y - dot, dot * 2, dot * 2, 0xFEA3);
    } else if (s.id == 16) {                                // OVER9000: it crackles
        const uint32_t beat = now / 90u;
        for (uint32_t i = 0; i < 3; i++) {
            uint32_t r = (beat + i * 7u) * 2654435761u; r ^= r >> 15;
            if ((r & 3u) == 0) continue;
            const float side = (r >> 2 & 1u) ? 1.0f : -1.0f;
            float x = side * (float)(46u + (r >> 3) % 20u), y = (float)(s.top[0] + 40u + (r >> 9) % 110u);
            for (uint32_t j = 0; j < 4; j++) {
                const float nx = x + (float)((int)(r >> (12 + j * 3) & 7u) - 3) * 2.4f, ny = y + 8.0f;
                for (int d = 0; d < dot; d++) t.drawLine(X(x) + d, Y(y), X(nx) + d, Y(ny), j & 1u ? TFT_WHITE : 0x7FFF);
                x = nx; y = ny;
            }
        }
    } else if (s.id == 15) {                                // YZZERD: sparks off the orb
        for (uint32_t i = 0; i < 4; i++) {
            const uint32_t p = (now + i * 430u) % 1720u;
            if (p > 1300u) continue;
            const float x = -58.0f + sinf((float)(now / 260u + i * 2u)) * 7.0f, y = 128.0f - (float)p * 0.045f;
            t.fillRect(X(x + (float)i * 4.0f - 6.0f), Y(y), dot, dot, i & 1u ? 0xFEA3 : 0x7FFF);
        }
    } else if (s.id == 17) {                                // SHAMBLER: flies
        for (uint32_t i = 0; i < 2; i++) {
            const float a = (float)(now % 100000u) / (i ? 310.0f : 420.0f) + (float)i * 2.0f;
            const int x = X(cosf(a) * 52.0f), y = Y((float)s.top[0] + 24.0f + sinf(a * 1.7f) * 16.0f);
            t.fillRect(x, y, dot + 1, dot, TFT_BLACK);
            if (now / 60u & 1u) { t.drawPixel(x - 1, y - 1, 0xC618); t.drawPixel(x + dot + 1, y - 1, 0xC618); }
        }
    }
}
#endif
}   // namespace Star
