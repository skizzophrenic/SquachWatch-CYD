#pragma once
// A screen drawn a strip of rows at a time, in full colour, for a board with
// no memory for a frame: the picture is painted once per strip, each call
// keeping only the rows in hand, and the strip goes out before the next one
// starts. Nothing is ever half drawn on the glass, so nothing flickers.
#include <TFT_eSPI.h>
#include <math.h>
#include <string.h>

constexpr uint16_t rgb(int r, int g, int b) { return (uint16_t)((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3); }
// k: 0 is all a, 32 is all b.
static inline uint16_t mixc(uint16_t a, uint16_t b, int k) {
    if (k <= 0) return a;
    if (k >= 32) return b;
    const uint32_t A = (a | (uint32_t)a << 16) & 0x07E0F81Fu, B = (b | (uint32_t)b << 16) & 0x07E0F81Fu;
    const uint32_t m = ((((B - A) * (uint32_t)k) >> 5) + A) & 0x07E0F81Fu;
    return (uint16_t)(m | m >> 16);
}
// The library keeps a 16-bit sprite in the order the wire wants it.
#if defined(ESP32)
static inline uint16_t wireOrder(uint16_t c) { return (uint16_t)(c << 8 | c >> 8); }
#else
static inline uint16_t wireOrder(uint16_t c) { return c; }
#endif

// Two pixels at a time. Plain fills were a third of a page's drawing.
typedef uint32_t __attribute__((__may_alias__)) Px2;
static inline void fillPx(uint16_t* q, int n, uint16_t c) {      // c in wire order
    if (n > 0 && ((uintptr_t)q & 2)) { *q++ = c; n--; }
    Px2* w = (Px2*)q; const uint32_t cc = c | (uint32_t)c << 16;
    for (; n >= 8; n -= 8, w += 4) { w[0] = cc; w[1] = cc; w[2] = cc; w[3] = cc; }
    for (; n >= 2; n -= 2) *w++ = cc;
    if (n > 0) *(uint16_t*)w = c;
}

struct Strip {
    TFT_eSprite* spr = nullptr;
    uint16_t* p = nullptr;                // the dot at (x, y) is p[(y - y0) * step + x]
    int W = 0, H = 0, rows = 0, y0 = 0, y1 = 0, x0 = 0, x1 = 0, step = 0;
    uint16_t* buf = nullptr;              // the memory in hand
    int half = 0;                         // pixels in one of two strips (see halve()), or 0
    uint8_t (*font)[5] = nullptr;         // the built-in font's columns, 96 letters from the space

    bool begin(TFT_eSPI* panel, int w, int h, int n) {
        end();
        W = w; H = h; rows = n; half = 0;
        spr = new TFT_eSprite(panel);
        spr->setTextFont(1);                         // see FastSprite
        spr->setColorDepth(16);
#if defined(ESP32)
        spr->setAttribute(PSRAM_ENABLE, false);      // every pixel is touched several times: keep it in fast memory
#if defined(CONFIG_IDF_TARGET_ESP32C5)
        // Or a piece this big goes to the slow memory all the same, and
        // FramePush::stripSend() cannot send from there. An S3 cannot spare it.
        heap_caps_malloc_extmem_enable(1u << 20);
#endif
#endif
        x0 = 0; x1 = step = w; p = buf = (uint16_t*)spr->createSprite(w, n);
#if defined(CONFIG_IDF_TARGET_ESP32C5)
        heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
#endif
        font = (uint8_t(*)[5])malloc(96 * 5);
        if (!p || !font) { end(); return false; }
        spr->setTextWrap(false);
        for (int c = 0; c < 96; c++) {
            spr->fillRect(0, 0, 6, 8, 0);
            spr->drawChar(0, 0, (uint16_t)(32 + c), 0xFFFF, 0, 1);
            for (int i = 0; i < 5; i++) { font[c][i] = 0; for (int j = 0; j < 8; j++) if (buf[j * w + i]) font[c][i] |= (uint8_t)(1 << j); }
        }
        return true;
    }
    void end() {
        if (spr) { spr->deleteSprite(); delete spr; spr = nullptr; }
        free(font); font = nullptr; p = buf = nullptr;
    }
    // Two strips in the memory of one, for a panel that fetches a strip by itself:
    // the next is painted while the last is on the wire. flip() once it has gone.
    void halve() { rows /= 2; half = rows * W; }
    bool lower() const { return half && buf != (uint16_t*)spr->getPointer(); }
    void flip() { if (half) buf = lower() ? buf - half : buf + half; }
    void at(int y) { x0 = 0; x1 = step = W; p = buf; y0 = y; y1 = y + rows < H ? y + rows : H; }
    // Or a column: x to e, rows y to b (what was asked of begin() has to hold it).
    void col(int x, int e, int y, int b) { x0 = x; x1 = e; step = e - x; p = buf - x; y0 = y; y1 = b; }
    bool miss(int x, int w) const { return x >= x1 || x + w <= x0; }
    bool off(int y, int h) const { return y >= y1 || y + h <= y0; }

    // ---- one pixel, a block, a block you can see through ----
    inline void dot(int x, int y, uint16_t c, int k = 32) {
        if (y < y0 || y >= y1 || x < x0 || x >= x1 || k <= 0) return;
        uint16_t& q = p[(y - y0) * step + x];
        q = k >= 32 ? wireOrder(c) : wireOrder(mixc(wireOrder(q), c, k));
    }
    void r(int x, int y, int w, int h, uint16_t c) {
        int X = x + w, Y = y + h;
        if (x < x0) x = x0;
        if (X > x1) X = x1;
        if (y < y0) y = y0;
        if (Y > y1) Y = y1;
        const int n = X - x;
        if (n <= 0 || y >= Y) return;
        c = wireOrder(c);
        uint16_t* q = p + (y - y0) * step + x;
        if (n == step) { fillPx(q, n * (Y - y), c); return; }
        if (n > 3) { for (; y < Y; y++, q += step) fillPx(q, n, c); return; }
        for (; y < Y; y++, q += step) for (int i = 0; i < n; i++) q[i] = c;
    }
    // A column two pixels wide at an even x, rows y to e.
    inline void col2(int x, int y, int e, uint16_t c) {
        if (y < y0) y = y0;
        if (e > y1) e = y1;
        if (y >= e) return;
        const uint16_t o = wireOrder(c); const uint32_t cc = o | (uint32_t)o << 16; const int on = step / 2;
        for (Px2* q = (Px2*)(p + (y - y0) * step + x); y < e; y++, q += on) *q = cc;
    }
    void a(int x, int y, int w, int h, uint16_t c, int k) {
        if (k >= 32) { r(x, y, w, h, c); return; }
        int X = x + w, Y = y + h;
        if (x < x0) x = x0;
        if (X > x1) X = x1;
        if (y < y0) y = y0;
        if (Y > y1) Y = y1;
        if (x >= X || y >= Y || k <= 0) return;
        // What is under it is mostly one color for a while: mixed once a run.
        uint16_t was = p[(y - y0) * step + x], now = wireOrder(mixc(wireOrder(was), c, k));
        for (; y < Y; y++) {
            uint16_t* q = p + (y - y0) * step + x; uint16_t* const e = q + X - x;
            for (; q < e; q++) { if (*q != was) { was = *q; now = wireOrder(mixc(wireOrder(was), c, k)); } *q = now; }
        }
    }
    void o(int x, int y, int w, int h, uint16_t c) { r(x, y, w, 1, c); r(x, y + h - 1, w, 1, c); r(x, y, 1, h, c); r(x + w - 1, y, 1, h, c); }
    void disc(int x, int y, int rad, uint16_t c) {
        if (off(y - rad, 2 * rad + 1) || miss(x - rad, 2 * rad + 1)) return;
        for (int j = -rad; j <= rad; j++) if (y + j >= y0 && y + j < y1) { const int q = (int)(sqrtf((float)(rad * rad - j * j)) + .5f); r(x - q, y + j, 2 * q + 1, 1, c); }
    }
    // Rounded corners with soft edges. How far in the edge is on row j of h:
    static float inset(int j, int h, int rad) {
        const float d = j < rad ? rad - j - .5f : j >= h - rad ? j + .5f - (h - rad) : 0;
        return d > 0 ? rad - sqrtf(fmaxf(0, rad * rad - d * d)) : 0;
    }
    void rr(int x, int y, int w, int h, int rad, uint16_t c, int k = 32) {
        if (w < 1 || h < 1 || off(y, h) || miss(x, w)) return;
        if (rad > h / 2) rad = h / 2;
        if (rad > w / 2) rad = w / 2;
        for (int j = y0 > y ? y0 - y : 0; j < h && y + j < y1; j++) {
            const float in = inset(j, h, rad); const int e = (int)ceilf(in), f = (int)((e - in) * k);
            a(x + e, y + j, w - 2 * e, 1, c, k);
            if (f > 1) { dot(x + e - 1, y + j, c, f); dot(x + w - e, y + j, c, f); }
        }
    }
    void tri(int xa, int ya, int xb, int yb, int xc, int yc, uint16_t c) {
        auto sw = [](int& m, int& n) { const int t = m; m = n; n = t; };
        if (ya > yb) { sw(xa, xb); sw(ya, yb); }
        if (yb > yc) { sw(xb, xc); sw(yb, yc); }
        if (ya > yb) { sw(xa, xb); sw(ya, yb); }
        for (int y = ya > y0 ? ya : y0; y <= yc && y < y1; y++) {
            auto edge = [y](int x1, int y1_, int x2, int y2) { return y1_ == y2 ? x1 : x1 + (x2 - x1) * (y - y1_) / (y2 - y1_); };
            int l = edge(xa, ya, xc, yc), m = y < yb || (yb == yc && ya != yb) ? edge(xa, ya, xb, yb) : edge(xb, yb, xc, yc);
            if (l > m) sw(l, m);
            r(l, y, m - l + 1, 1, c);
        }
    }
    // A ring from r0 to r1, `f` of the way round from the top in c, the rest in bg.
    void ring(int cx, int cy, int r0, int r1, float f, uint16_t c, uint16_t bg) {
        if (off(cy - r1 - 1, 2 * r1 + 3) || miss(cx - r1 - 1, 2 * r1 + 3)) return;
        // In whole numbers but for the two edges: a chip without decimals of its
        // own spent a tenth of a picture on two of these.
        const float ang = f * 6.2832f; const int64_t ex = (int64_t)(sinf(ang) * 1073741824.f), ey = (int64_t)(-cosf(ang) * 1073741824.f);
        for (int j = -r1 - 1; j <= r1 + 1; j++) {
            if (cy + j < y0 || cy + j >= y1) continue;
            for (int i = cx - r1 - 1 < x0 ? x0 - cx : -r1 - 1; i <= r1 + 1 && cx + i < x1; i++) {
                const int d2 = i * i + j * j;
                if (d2 > (r1 + 1) * (r1 + 1) || (r0 > 1 && d2 < (r0 - 1) * (r0 - 1))) continue;
                int k = 32;
                if (4 * d2 < (2 * r0 + 1) * (2 * r0 + 1) || 4 * d2 > (2 * r1 - 1) * (2 * r1 - 1)) {
                    const float d = sqrtf((float)d2), e = fminf(d - r0, r1 - d) + .5f;
                    k = e >= 1 ? 32 : (int)(e * 32);
                    if (k <= 0) continue;
                }
                const bool right = i > 0 || (i == 0 && j < 0), cw = i * ey - j * ex >= 0;
                dot(cx + i, cy + j, f >= 1 || (f <= .5f ? right && cw : right || cw) ? c : bg, k);
            }
        }
    }
    // Rows of a small picture, the leftmost of `n` pixels in the top bit.
    void bits(const uint16_t* g, int nrows, int n, int x, int y, int z, uint16_t c) {
        if (off(y, nrows * z) || miss(x, n * z)) return;
        for (int j = 0; j < nrows; j++) for (int i = 0; i < n; i++) if (g[j] >> (n - 1 - i) & 1) r(x + i * z, y + j * z, z, z, c);
    }
    // ---- words, in the font the rest of the firmware uses ----
    void t(const char* s, int x, int y, int z, uint16_t c) {
        if (off(y, 8 * z)) return;
        for (; *s && x < x1; s++, x += 6 * z) {
            const unsigned k = (uint8_t)*s - 32u;
            if (k > 95 || x + 5 * z <= x0) continue;
            if (z > 1) { for (int i = 0; i < 5; i++) for (int j = 0, b = font[k][i]; b; j++, b >>= 1) if (b & 1) r(x + i * z, y + j * z, z, z, c); continue; }
            const int lo = y < y0 ? y0 - y : 0, hi = y + 8 > y1 ? y1 - y : 8; const uint16_t o = wireOrder(c);
            for (int i = 0; i < 5; i++) if (x + i >= x0 && x + i < x1) {
                uint16_t* q = p + (y + lo - y0) * step + x + i;
                for (int j = lo, b = font[k][i] >> lo; b && j < hi; j++, b >>= 1, q += step) if (b & 1) *q = o;
            }
        }
    }
    static int tw(const char* s, int z) { return (int)strlen(s) * 6 * z; }
    void tc(const char* s, int cx, int y, int z, uint16_t c) { t(s, cx - tw(s, z) / 2 + z / 2, y, z, c); }
    void tr(const char* s, int x, int y, int z, uint16_t c)  { t(s, x - tw(s, z), y, z, c); }
    static int fits(const char* s, int max, int z, int least) { while (z > least && tw(s, z) > max) z--; return z; }
};
