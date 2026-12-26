// SquachWatch-CYD -- what the home-screen backgrounds share: a piece of
// theme.cpp, included once, inside namespace Theme, ahead of the first of them.

// The heavy parts of a scene are functions of their own: inside a big one the
// compiler has no registers left for them.
#define KIT_PART static __attribute__((noinline)) void

// ---- the beat -------------------------------------------------------------------
// One clock for a whole scene: it goes round to the step the motion was tuned
// at, so a frame between two beats is the last one again and not one of its rows
// has to go to the panel. Every scene starts with this, whichever screen it is
// behind. s_steps is how many beats this frame is after the last: 0 between two,
// and on the second band of a two-band board, which must not move anything
// again. s_tail is the last of them that was not 0.
static int s_steps = 1, s_tail = 1;
static uint32_t kitBeat(uint32_t now) {
    static uint32_t at = 0;
    now -= now % ANIM_REF_MS;
    const uint32_t d = now - at;
    s_steps = d >= 3 * ANIM_REF_MS ? 3 : (int)(d / ANIM_REF_MS);
    if (s_steps) s_tail = s_steps;
    at = now;
    return now;
}

// How many times every k-th beat has come round since the last frame, and the time
// at the last of them: what moves less than a pixel a beat moves on these, all
// together, and the beats between send nothing for it.
static inline int kitSteps(uint32_t now, uint32_t k) { const uint32_t b = now / ANIM_REF_MS; return (int)(b / k - (b - (uint32_t)s_steps) / k); }
static inline uint32_t kitCalm(uint32_t now, uint32_t k) { return now - now % (ANIM_REF_MS * k); }

// ---- sums in whole numbers ----------------------------------------------------
// Sine: a 16-bit turn in, -256..256 out.
int isin256(uint16_t a) {
    static const uint16_t Q[65] = {
          0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
         98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
        181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
        237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256 };
    const uint16_t q = a & 0x3FFF;
    const uint16_t i = (a & 0x4000) ? (0x3FFF - q) : q;
    const int lo = Q[i >> 8], hi = Q[(i >> 8) + 1];
    const int v  = lo + (((hi - lo) * (i & 0xFF)) >> 8);
    return (a & 0x8000) ? -v : v;
}
static inline int icos256(uint16_t a) { return isin256((uint16_t)(a + 0x4000)); }
// Radians, and a time over `divisor` ms a radian, as turns. For constants: the
// compiler works them out, and nothing here divides on the board.
static inline uint16_t turn16(float rad) { return (uint16_t)(int32_t)(rad * 10430.378f); }
static uint16_t __attribute__((noinline)) turnBy(uint32_t now, uint32_t k16) { return (uint16_t)(((uint64_t)now * k16) >> 16); }
static inline uint16_t turnOf(uint32_t now, float divisor) { return turnBy(now, (uint32_t)(4294967296.0f / (divisor * 6.2831853f))); }
static int isqrtInt(int v) {
    if (v <= 0) return 0;
    uint32_t x = (uint32_t)v, r = 0, bit = 1u << 30;
    while (bit > x) bit >>= 2;
    while (bit) {
        if (x >= r + bit) { x -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (int)r;
}

// ---- straight into the frame ----------------------------------------------------
// A colour by its place in the frame's own palette: red and green 0-7, blue 0-3.
#define C8(r, g, b) (uint8_t)((r) << 5 | (g) << 2 | (b))
static inline uint32_t rep4(uint8_t c) { return c * 0x01010101u; }
static inline uint16_t c16(uint8_t c) {                 // that byte as the 565 every call takes
    return (uint16_t)((c & 0xE0) << 8 | (c & 0x1C) << 6 | (c & 3) << 3);
}
static constexpr uint8_t c8of(uint16_t c) { return (uint8_t)((c & 0xE000) >> 8 | (c & 0x0700) >> 6 | (c & 0x0018) >> 3); }
static inline uint8_t blend8(uint16_t a, uint16_t b, int k) { return c8of(blend(a, b, (uint16_t)k)); }
// Everything here is drawn in clean flat colours: no dotted patterns. What lies
// between two of the frame's few levels is a step, and light laid over a scene
// is mixed into what is under it.
static inline uint32_t mixW(uint32_t a, uint32_t b, uint32_t m) { return (a & ~m) | (b & m); }
// Colour a on its way to b, k of 16, each part of it to its nearest level.
static uint8_t mix8(uint8_t a, uint8_t b, int k) {
    k = k < 0 ? 0 : k > 16 ? 16 : k;
    const auto at = [&](int s, int m) { return (((a >> s & m) * (16 - k) + (b >> s & m) * k + 8) >> 4) << s; };
    return (uint8_t)(at(5, 7) | at(2, 7) | at(0, 3));
}
static uint32_t flat(uint8_t a, uint8_t b, int k) { return rep4(mix8(a, b, k)); }
// Half way between two colours, four pixels at once: up to the nearest level
// for light, down to it for shade, so even the faintest of either shows.
static inline __attribute__((always_inline)) uint32_t halfUp(uint32_t a, uint32_t b) { return (a | b) - (((a ^ b) & 0xDADADADAu) >> 1); }
static inline __attribute__((always_inline)) uint32_t halfDn(uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0xDADADADAu) >> 1); }
// What is there, v, under colour c: q quarters of it, 0 to 4.
static inline uint32_t under(uint32_t v, uint32_t c, int q, bool light) {
    if (q >= 4) return c;
    const uint32_t h = light ? halfUp(v, c) : halfDn(v, c);
    return q == 2 ? h : light ? halfUp(q == 1 ? v : c, h) : halfDn(q == 1 ? v : c, h);
}

// It works out once which rows and columns there are to draw on (a band of a
// two-band board, a viewport), so a row after that is a compare and a multiply.
// Where there is no such frame -- the emulator -- the same calls go through the
// library's.
typedef uint32_t __attribute__((may_alias)) KitWord;
struct KitPen {
    TFT_eSPI& t;
    const int w;
    int       y = 0;
    uint8_t*  p = nullptr;                              // the row being drawn, or nullptr: go through the calls
    uint8_t*  base = nullptr;                           // row y0
    int       y0 = 0, y1, x0 = 0, x1, stride;
    bool      even = false;                             // rows start on a word and none is clipped, so words can be stored
    explicit KitPen(TFT_eSPI& tt) : t(tt), w(tt.width()), y1(tt.height()), x1(w), stride(w) {
#if defined(ARDUINO_ARCH_ESP32)
        FastSprite* const fs = g_frameSprite;
        if (!fs || &tt != static_cast<TFT_eSPI*>(fs) || !fs->rowsUsable()) return;
        int32_t a = 0, b = w;
        while (y0 < y1 && !(base = fs->rowForWrite(y0, a, b))) y0++;
        while (y1 > y0 && !fs->rowForWrite(y1 - 1, a, b)) y1--;
        x0 = a; x1 = b; stride = fs->bufW();
        even = !(((uintptr_t)base | (uintptr_t)stride | (uintptr_t)w) & 3) && !x0 && x1 >= w;
#endif
    }
    // Nothing above row top or from row bot down.
    void clip(int top, int bot) {
        if (top > y0) { if (base) base += (top - y0) * stride; y0 = top; }
        if (bot < y1) y1 = bot;
    }
    bool row(int yy) {
        y = yy;
        if (yy < y0 || yy >= y1) return false;
        if (base) p = base + (yy - y0) * stride;
        return true;
    }
    // n pixels from x of a four-pixel pattern whose first byte is for x = 0, 4,
    // 8... The odd pixels at either end go in with a masked word each.
    void fill(int x, int n, uint32_t v) {
        int e = x + n;
        if (x < x0) x = x0;
        if (e > x1) e = x1;
        if (x >= e) return;
        if (!even) { slow(x, e, v); return; }
        KitWord* q = (KitWord*)(p + (x & ~3)); KitWord* const z = (KitWord*)(p + (e & ~3));
        const uint32_t a = 0xFFFFFFFFu << ((x & 3) * 8), b = ~(0xFFFFFFFFu << ((e & 3) * 8));
        if (q == z) { *q = mixW(*q, v, a & b); return; }
        *q = mixW(*q, v, a); q++;
        for (; z - q >= 16; q += 16) { q[0] = q[1] = q[2] = q[3] = q[4] = q[5] = q[6] = q[7] = v; q[8] = q[9] = q[10] = q[11] = q[12] = q[13] = q[14] = q[15] = v; }
        while (q < z) *q++ = v;
        if (b) *q = mixW(*q, v, b);
    }
    // n pixels of colour c laid over what is there, q quarters strong.
    void veil(int x, int n, uint8_t c, int q) {
        int e = x + n;
        if (x < x0) x = x0;
        if (e > x1) e = x1;
        if (q <= 0 || x >= e) return;
        const uint32_t v = rep4(c);
        if (q >= 4) { fill(x, e - x, v); return; }
        const bool light = (c >> 2 & 7) + (c >> 5) > 5;
        if (!even) { for (; x < e; x++) dot(x, (uint8_t)under(p ? p[x] : c8of(t.readPixel(x, y)), c, q, light)); return; }
        KitWord* z = (KitWord*)(p + (x & ~3)); KitWord* const end = (KitWord*)(p + (e & ~3));
        const uint32_t a = 0xFFFFFFFFu << ((x & 3) * 8), b = ~(0xFFFFFFFFu << ((e & 3) * 8));
        if (light && q < 3) { if (q == 1) veilRun<1>(z, end, v, a, b); else veilRun<2>(z, end, v, a, b); }
        else veilRun<0>(z, end, v, a, b, q, light);
    }
    // Q: a quarter of a light colour and a half of one, which is nearly all of it; 0, the rest.
    template <int Q> static inline __attribute__((always_inline)) uint32_t mixed(uint32_t o, uint32_t v, int q, bool light) {
        return Q == 1 ? halfUp(o, halfUp(o, v)) : Q == 2 ? halfUp(o, v) : under(o, v, q, light);
    }
    template <int Q> static void veilRun(KitWord* z, KitWord* end, uint32_t v, uint32_t a, uint32_t b, int q = 0, bool light = true) {
        if (z == end) { *z = mixW(*z, mixed<Q>(*z, v, q, light), a & b); return; }
        *z = mixW(*z, mixed<Q>(*z, v, q, light), a); z++;
        for (; z < end; z++) *z = mixed<Q>(*z, v, q, light);
        if (b) *z = mixW(*z, mixed<Q>(*z, v, q, light), b);
    }
    // A pixel at a time: rows that do not start on a word, and the emulator.
    void slow(int x, int e, uint32_t v) {
        if (!p && v == rep4((uint8_t)v)) { t.drawFastHLine(x, y, e - x, c16((uint8_t)v)); return; }
        for (; x < e; x++) dot(x, (uint8_t)(v >> ((x & 3) * 8)));
    }
    void dot(int x, uint8_t c) { if (x < x0 || x >= x1) return; if (p) p[x] = c; else t.drawPixel(x, y, c16(c)); }
    // One column four pixels wide, n rows from row yy down, a word a row out of s.
    // Past the end of s its last four words go round, so a column can be any length.
    void column(int x, int yy, const uint32_t* s, int len, int n) {
        const uint32_t* const end = s + len;
        for (; n > 0 && yy < y0; n--, yy++) if (++s == end) s -= 4;
        if (yy + n > y1) n = y1 - yy;
        if (n <= 0) return;
        if (even) {
            uint8_t* q = base + (yy - y0) * stride + x;
            const int by = stride;
            for (;;) {
                int k = (int)(end - s);
                if (k > n) k = n;
                n -= k;
                for (; k >= 4; k -= 4, s += 4) {
                    *(KitWord*)q = s[0]; q += by; *(KitWord*)q = s[1]; q += by;
                    *(KitWord*)q = s[2]; q += by; *(KitWord*)q = s[3]; q += by;
                }
                for (; k > 0; k--) { *(KitWord*)q = *s++; q += by; }
                if (n <= 0) return;
                s = end - 4;
            }
        } else for (; n > 0; n--, yy++) { if (row(yy)) fill(x, 4, *s); if (++s == end) s -= 4; }
    }
    // Row yy from x, n long, colour c laid over it, q quarters strong.
    void wash(int x, int yy, int n, uint8_t c, int q) { if (row(yy)) veil(x, n, c, q); }
    // A box of light laid over what is there, one or two quarters strong. In fours it
    // goes straight down each column, which is far cheaper than row by row.
    void shine(int x, int yy, int bw, int bh, uint8_t c, int q) {
        if (yy < y0) { bh -= y0 - yy; yy = y0; }
        if (yy + bh > y1) bh = y1 - yy;
        if (!even || ((x | bw) & 3) || x < 0 || x + bw > x1) {
            for (; bh > 0; bh--, yy++) if (row(yy)) for (int k = x > x0 ? x : x0; k < x + bw && k < x1; k++) dot(k, (uint8_t)under(p ? p[k] : c8of(t.readPixel(k, yy)), c, q, true));
            return;
        }
        const uint32_t v = rep4(c);
        const int by = stride;
        for (; bw > 0; bw -= 4, x += 4) {
            uint8_t* p4 = base + (yy - y0) * by + x;
            if (q == 2) for (int k = bh; k > 0; k--, p4 += by) *(KitWord*)p4 = halfUp(*(KitWord*)p4, v);
            else        for (int k = bh; k > 0; k--, p4 += by) { const uint32_t o = *(KitWord*)p4; *(KitWord*)p4 = halfUp(o, halfUp(o, v)); }
        }
    }
    // One column four pixels wide out of n flat pieces, one under another from row yy:
    // where each ends, and its colour.
    void stack(int x, int yy, const int* to, const uint8_t* c, int n) {
        if (!even || x + 4 > x1) { for (int i = 0; i < n; i++) if (to[i] > yy) { box(x, yy, 4, to[i] - yy, c[i]); yy = to[i]; } return; }
        if (yy < y0) yy = y0;
        const int by = stride;
        uint8_t* p4 = base + (yy - y0) * by + x;
        for (int i = 0; i < n; i++) {
            const uint32_t v = rep4(c[i]);
            for (const int e = to[i] < y1 ? to[i] : y1; yy < e; yy++, p4 += by) *(KitWord*)p4 = v;
        }
    }
    void put(int x, int yy, uint8_t c) { if (row(yy)) dot(x, c); }
    void line(int x, int yy, int n, uint8_t c) { box(x, yy, n, 1, c); }
    // The edges are looked at once, for all its rows.
    void box(int x, int yy, int bw, int bh, uint8_t c) {
        int e = x + bw;
        if (x < x0) x = x0;
        if (e > x1) e = x1;
        if (yy < y0) { bh -= y0 - yy; yy = y0; }
        if (yy + bh > y1) bh = y1 - yy;
        if (x >= e || bh <= 0) return;
        const int n = e - x, by = stride;
        if (!base) { t.fillRect(x, yy, n, bh, c16(c)); return; }
        uint8_t* q = base + (yy - y0) * by + x;
        if (even && !((x | n) & 3) && n <= 16) {
            const uint32_t v = rep4(c);
            for (; bh > 0; bh--, q += by) for (int k = n - 4; k >= 0; k -= 4) *(KitWord*)(q + k) = v;
        } else for (; bh > 0; bh--, q += by) run(q, n, c);
    }
    static inline void run(uint8_t* q, int n, uint8_t c) { if (n > 10) memset(q, c, (size_t)n); else for (; n > 0; n--) *q++ = c; }
    // One pixel wide, n rows down.
    void tall(int x, int yy, int n, uint8_t c) {
        if (x < x0 || x >= x1) return;
        if (yy < y0) { n -= y0 - yy; yy = y0; }
        if (yy + n > y1) n = y1 - yy;
        if (n <= 0) return;
        if (!base) { t.drawFastVLine(x, yy, n, c16(c)); return; }
        const int by = stride;
        for (uint8_t* q = base + (yy - y0) * by + x; n > 0; n--, q += by) *q = c;
    }
    // A small letter in its 6 x 8 cell.
    void letter(int x, int yy, char c, uint8_t fg, uint8_t bg) {
#if defined(ARDUINO_ARCH_ESP32)
        if (base && yy >= y0 && yy + 8 <= y1 && g_frameSprite->letter8(x, yy, (uint8_t)c, fg, bg)) return;
#endif
        fastLetter(t, x, yy, c, c16(fg), c16(bg));
    }
    void text(int x, int yy, const char* s, uint8_t fg, uint8_t bg) { for (; *s; s++, x += 6) letter(x, yy, *s, fg, bg); }
};

// A line, `thick` of them side by side: along the longer way, one step at a time.
static void kitLine(KitPen& pen, int ax, int ay, int bx, int by, uint8_t c, int thick = 1) {
    const bool flat = abs(bx - ax) >= abs(by - ay);
    const int  o = thick > 1 ? -(thick / 2) : 0;
    if (!pen.base) {
        for (int k = o; k < o + thick; k++) pen.t.drawLine(flat ? ax : ax + k, flat ? ay + k : ay, flat ? bx : bx + k, flat ? by + k : by, c16(c));
        return;
    }
    int a = flat ? ax : ay, e = flat ? bx : by, m = flat ? ay : ax, z = flat ? by : bx;
    if (a > e) { int k = a; a = e; e = k; k = m; m = z; z = k; }
    const int lo = flat ? pen.x0 : pen.y0, hi = flat ? pen.x1 : pen.y1, from = flat ? pen.y0 : pen.x0, span = (flat ? pen.y1 : pen.x1) - from;
    const int step = e > a ? ((z - m) * 65536) / (e - a) : 0;
    int at = (m + o - from) * 65536 + 0x8000;
    if (a < lo) { at += step * (lo - a); a = lo; }
    if (e >= hi) e = hi - 1;
    // On past what is off the glass in one go, and stop where it leaves it again.
    if (step) {
        const int in = (step > 0 ? (1 - thick) * 65536 : span * 65536 - 1), out = step > 0 ? span * 65536 - 1 : (1 - thick) * 65536;
        if (step > 0 ? at < in : at > in) { const int n = (in - at + step + (step > 0 ? -1 : 1)) / step; at += n * step; a += n; }
        if (a > e || (step > 0 ? at > out : at < out)) return;
        const int n = (out - at) / step;
        if (n < e - a) e = a + n;
    }
    const int down = flat ? 1 : pen.stride, side = flat ? pen.stride : 1;
    uint8_t* q = pen.base + (a - lo) * down + (flat ? 0 : pen.x0) + (flat ? pen.x0 : 0);
    if (thick == 1) {
        if (step || (at >= 0 && at < span * 65536)) for (; a <= e; a++, at += step, q += down) q[(at >> 16) * side] = c;
        return;
    }
    for (; a <= e; a++, at += step, q += down) {
        const int k = at >> 16;
        if (k >= 0 && k + thick <= span) { uint8_t* r = q + k * side; for (int n = thick; n; n--, r += side) *r = c; }
        else for (int n = 0; n < thick; n++) if ((unsigned)(k + n) < (unsigned)span) q[(k + n) * side] = c;
    }
}

// A shape with straight sides, filled. Each side is walked once down its rows,
// and leaves where it crosses each of them.
static void kitPoly(KitPen& pen, const int16_t* xs, const int16_t* ys, int n, uint8_t c) {
    static const int ROWS = 24, HITS = 6;
    int lo = 32767, hi = -32768;
    for (int i = 0; i < n; i++) { if (ys[i] < lo) lo = ys[i]; if (ys[i] > hi) hi = ys[i]; }
    if (lo < pen.y0) lo = pen.y0;
    if (hi > pen.y1) hi = pen.y1;
    for (; lo < hi; lo += ROWS) {
        int16_t hit[ROWS][HITS];
        uint8_t num[ROWS] = {};
        const int end = lo + ROWS < hi ? lo + ROWS : hi;
        for (int i = 0; i < n; i++) {
            const int j = i + 1 < n ? i + 1 : 0, up = ys[i] < ys[j] ? i : j, dn = up == i ? j : i;
            int y = ys[up]; const int z = ys[dn] < end ? ys[dn] : end;
            if (z <= lo || y >= z) continue;
            const int step = (xs[dn] - xs[up]) * 65536 / (ys[dn] - y);
            int x = xs[up] * 65536 + 0x8000;
            if (y < lo) { x += step * (lo - y); y = lo; }
            for (; y < z; y++, x += step) {
                int16_t* const h = hit[y - lo];
                int k = num[y - lo];
                if (k >= HITS) continue;
                num[y - lo]++;
                const int16_t v = (int16_t)(x >> 16);
                for (; k > 0 && h[k - 1] > v; k--) h[k] = h[k - 1];
                h[k] = v;
            }
        }
        for (int y = lo; y < end; y++) {
            const int16_t* const h = hit[y - lo];
            for (int k = 0; k + 1 < num[y - lo]; k += 2) pen.line(h[k], y, h[k + 1] - h[k] + 1, c);
        }
    }
}
static void kitTri(KitPen& pen, int ax, int ay, int bx, int by, int cx, int cy, uint8_t c) {
    const int16_t xs[3] = { (int16_t)ax, (int16_t)bx, (int16_t)cx }, ys[3] = { (int16_t)ay, (int16_t)by, (int16_t)cy };
    kitPoly(pen, xs, ys, 3, c);
}

// The art is a byte a run, colour << 5 | length, and a zero at the end of each
// row. Colour 0 leaves what is there.
static void kitArt(KitPen& pen, const uint8_t* a, int x, int y, int rows, const uint8_t* pal) {
    if (x >= pen.w || x + 45 <= 0) return;                        // nothing here is wider than 45
    if (!pen.base) {
        for (; rows > 0; rows--, y++) {
            const bool on = pen.row(y);
            int cx = x;
            while (const uint8_t r = *a++) { if (on && r >> 5) pen.fill(cx, r & 31, rep4(pal[r >> 5])); cx += r & 31; }
        }
        return;
    }
    for (; rows > 0 && y < pen.y0; rows--, y++) while (*a++) {}
    if (y + rows > pen.y1) rows = pen.y1 - y;
    uint8_t* line = pen.base + (y - pen.y0) * pen.stride;
    const int by = pen.stride;
    if (x >= pen.x0 && x + 45 <= pen.x1) {                        // all of it on the screen
        for (; rows > 0; rows--, line += by) {
            uint8_t* q = line + x;
            while (const uint8_t r = *a++) {
                int n = r & 31;
                if (r >> 5) { const uint8_t c = pal[r >> 5]; if (n & 1) *q++ = c; for (n >>= 1; n; n--) { *q++ = c; *q++ = c; } }
                else q += n;
            }
        }
        return;
    }
    for (; rows > 0; rows--, line += by) {
        uint8_t* q = line + x; uint8_t* const lo = line + pen.x0; uint8_t* const hi = line + pen.x1;
        while (const uint8_t r = *a++) {
            uint8_t* k = q < lo ? lo : q;
            q += r & 31;
            uint8_t* const e = q > hi ? hi : q;
            if (r >> 5) for (const uint8_t c = pal[r >> 5]; k < e; k++) *k = c;
        }
    }
}

// A scramble: the same number always gives the same tree.
static inline uint32_t kitHash(uint32_t a) { a *= 2654435761u; a ^= a >> 15; a *= 2246822519u; return a ^ (a >> 13); }
// sin of a place along the hill, x 256; f is how many 65536ths of a turn a pixel is.
static inline int kitWave(uint32_t x, uint32_t f) { return isin256((uint16_t)(x * f)); }

// k times a sine, whole: what most things here sway by.
static int __attribute__((noinline)) kitSway(uint32_t a, int k) { return isin256((uint16_t)a) * k / 256; }
// Colours as a list: each mixed out of two in `c`, and how far.
static void kitMix(uint16_t* out, const uint16_t* c, const uint8_t (*m)[3], int n) { for (; n > 0; n--, m++) *out++ = blend(c[m[0][0]], c[m[0][1]], m[0][2]); }
// The n-th of some strings that lie one after another.
static const char* kitNth(const char* s, uint32_t n) { while (n--) s += strlen(s) + 1; return s; }
// A speech bubble with its tail under `tip`, for whoever has the font on and has
// measured; the caller's font goes back on after it.
static void kitSay(TFT_eSPI& t, const char* s, int bx, int by, int bw, int bh, int tip, int in, uint16_t paper, uint16_t ink, uint8_t font) {
    t.fillRect(bx, by, bw, bh, paper);
    t.drawRect(bx, by, bw, bh, ink);
    if (tip < bx + 2)      tip = bx + 2;
    if (tip > bx + bw - 6) tip = bx + bw - 6;
    t.drawFastHLine(tip, by + bh,     4, paper);
    t.drawFastHLine(tip, by + bh + 1, 2, paper);
    t.drawPixel(tip - 1, by + bh, ink);
    t.setTextColor(ink, paper);
    t.setCursor(bx + in, by + (bh - t.fontHeight()) / 2 + 1);
    t.print(s);
    t.setTextFont(font);
    t.setTextSize(1);
}

// ---- pictures as a short list of shapes ---------------------------------------
// A byte for the shape and its colour, then where it goes, in the picture's own
// units: k of them, x 256, to a pixel. FAT is a pixel more all the way round, for
// the dark shape under a thing that keeps it apart from what is behind it.
enum { SH_DISC = 1, SH_OVAL, SH_BOX, SH_QUAD, SH_LINE, SH_BAR, SH_ROUND, FAT = 8 };   // x y r / x y rx ry / x0 y0 x1 y1 / four corners / two ends / ends, thick / box, corner
#define SH(shape, col) (int8_t)((shape) | (col) << 4)
// A box with round corners, rx wide and ry high; nothing but corners is an oval.
static void kitRound(KitPen& pen, int x, int y, int w, int h, int rx, int ry, uint8_t c) {
    pen.box(x, y + ry, w, h - 2 * ry, c);
    const uint32_t a = (uint32_t)(rx * rx), b = (uint32_t)(ry * ry + ry);
    for (int d = 1, hw = rx; d <= ry; d++) {
        while (hw > 0 && (uint32_t)(hw * hw) * b + (uint32_t)(d * d) * a > a * b) hw--;
        const int in = rx - hw;
        pen.line(x + in, y + ry - d, w - 2 * in, c); pen.line(x + in, y + h - 1 - ry + d, w - 2 * in, c);
    }
}
static void kitOval(KitPen& pen, int x, int y, int rx, int ry, uint8_t c) { kitRound(pen, x - rx, y - ry, 2 * rx + 1, 2 * ry + 1, rx, ry, c); }
static void kitShapes(KitPen& pen, const int8_t* a, int x, int y, int k, const uint8_t* pal) {
    static const uint8_t ARGS[8] = { 0, 3, 4, 4, 8, 4, 5, 5 };
    while (const uint8_t op = (uint8_t)*a++) {
        const int s = op & 7, n = ARGS[s], f = op >> 3 & 1;
        const uint8_t c = pal[op >> 4];
        int16_t v[8];
        for (int i = 0; i < n; i++) v[i] = (int16_t)(((*a++ * k + 128) >> 8) + (i > 1 && (s <= SH_OVAL || i == 4) && s != SH_QUAD ? 0 : i & 1 ? y : x));
        if (s <= SH_OVAL)       kitOval(pen, v[0], v[1], v[2] + f, v[n - 1] + f, c);
        else if (s == SH_LINE)  kitLine(pen, v[0], v[1], v[2], v[3], c);
        else if (s == SH_BAR)   kitLine(pen, v[0], v[1], v[2], v[3], c, v[4] + 1);
        else if (s == SH_QUAD)  { const int16_t xs[4] = { v[0], v[2], v[4], v[6] }, ys[4] = { v[1], v[3], v[5], v[7] }; kitPoly(pen, xs, ys, 4, c); }
        else {
            const int w = v[2] > v[0] ? v[2] - v[0] : 1, h = v[3] > v[1] ? v[3] - v[1] : 1, r = s == SH_ROUND ? v[4] : 0;
            kitRound(pen, v[0] - f, v[1] - f, w + 2 * f, h + 2 * f, r, r, c);
        }
    }
}

// ---- figures, as boxes
struct KitBox { int8_t x, y; uint8_t w, h, c; };
#define BOXES(a) a, (int)(sizeof a / sizeof *a)
static void kitBoxes(KitPen& pen, int x, int y, const KitBox* b, int n, const uint8_t* pal, const int8_t (*part)[2]) {
    for (; n > 0; n--, b++) {
        const int8_t* const j = part[b->c >> 4];
        pen.box(x + b->x + j[0], y + b->y + j[1], b->w, b->h, pal[b->c & 15]);
    }
}
// ---- art more than one scene uses
static const uint8_t KIT_MOON[] = {   // 31x31
    13,161,129,161,130,0,9,168,129,161,131,0,8,166,129,161,129,161,133,0,6,173,129,161,
    132,0,5,169,131,161,129,161,134,0,4,165,129,161,129,161,133,165,98,130,0,3,165,129,
    161,130,97,129,97,129,97,130,164,98,129,97,129,0,3,164,129,161,132,99,132,163,97,131,
    97,0,2,164,134,99,129,97,130,161,97,129,97,131,97,129,97,0,1,164,129,161,134,99,
    130,161,130,98,132,97,129,97,0,1,165,132,97,129,97,129,98,129,161,131,99,130,97,129,
    98,0,1,167,131,97,132,161,129,161,130,99,131,97,129,97,0,1,167,99,129,97,130,161,
    130,161,129,65,99,130,97,129,98,0,168,97,135,161,129,161,129,100,131,97,129,98,0,165,
    131,97,138,66,99,130,97,129,99,0,166,129,162,131,161,129,161,130,98,65,100,131,97,129,
    98,0,129,165,131,161,129,161,132,100,65,97,65,98,129,101,0,161,129,163,133,161,129,161,
    129,161,130,105,129,100,0,1,161,129,162,129,99,136,101,65,98,129,100,0,1,129,163,130,
    97,130,161,129,161,130,105,129,97,129,99,0,1,130,161,129,161,130,97,133,98,65,102,161,
    130,66,98,0,1,129,161,129,161,129,161,129,161,129,161,131,101,130,97,130,161,129,97,65,
    97,65,0,2,131,161,129,161,129,161,130,161,129,97,65,99,129,97,129,97,131,67,0,3,
    129,161,129,161,129,161,130,163,97,65,99,132,98,66,97,0,3,135,165,98,129,97,129,97,
    129,98,67,97,0,4,135,163,98,133,97,129,100,0,5,134,97,161,100,129,104,0,6,132,
    102,129,97,129,102,0,8,97,129,97,129,97,129,97,129,102,65,0,9,97,129,97,129,97,
    129,102,65,0,13,101,0,
};
static const uint8_t KIT_PINE_A[] = {   // 45x68
    22,161,0,21,161,97,0,22,65,0,22,65,0,21,193,66,0,21,193,66,0,21,193,66,
    0,20,161,225,66,129,0,20,161,97,66,129,0,20,98,66,193,0,19,161,97,197,0,20,
    161,97,66,129,0,19,161,193,97,161,65,193,129,0,19,161,225,97,66,225,129,0,18,161,
    193,98,67,194,0,18,161,225,98,67,226,0,17,161,65,99,67,34,129,0,17,161,100,67,
    34,129,0,17,193,100,67,34,193,0,16,161,225,100,67,34,225,129,0,16,161,101,67,35,
    129,0,15,193,1,101,67,225,34,193,129,0,18,97,161,97,67,129,33,3,129,0,18,161,
    97,69,33,129,0,17,162,71,130,0,17,161,193,98,69,193,129,0,16,161,65,225,98,69,
    226,129,0,15,162,100,69,33,225,130,0,14,162,193,100,69,35,129,193,0,14,161,194,100,
    69,35,194,0,13,161,226,101,69,37,129,0,14,103,193,68,225,34,193,130,0,15,161,97,
    1,193,97,161,68,129,33,2,34,0,15,97,1,161,193,71,193,129,0,16,162,73,130,0,
    15,193,161,193,99,70,193,129,193,0,14,161,195,99,70,227,129,0,13,162,102,70,35,130,
    0,12,162,193,102,70,35,193,130,0,11,162,104,70,35,226,130,0,10,162,194,103,69,195,
    36,130,0,11,194,97,2,97,161,99,227,67,129,33,2,33,129,193,0,12,97,3,161,97,
    33,67,161,67,34,129,3,33,0,15,162,193,73,193,130,0,14,162,194,98,71,226,130,0,
    12,193,162,65,225,99,72,225,33,131,0,11,163,193,101,72,34,194,130,0,10,162,65,194,
    101,72,36,193,129,193,0,8,163,193,104,72,36,227,130,0,7,162,195,104,72,225,38,131,
    0,7,161,193,2,97,161,97,2,100,72,33,2,33,129,33,2,193,129,0,7,97,4,97,
    2,193,162,97,67,161,68,130,193,2,33,4,33,0,14,163,97,74,131,0,12,163,65,194,
    73,226,33,131,0,11,163,193,101,72,225,33,193,131,0,9,163,193,65,225,101,73,33,226,
    33,131,0,7,193,163,194,103,73,36,193,131,193,0,6,163,193,106,73,36,226,33,131,0,
    4,193,162,227,105,225,73,225,38,194,130,0,3,161,3,99,2,97,161,97,2,97,161,97,
    2,193,161,65,2,65,129,33,2,33,129,33,2,33,193,129,0,8,97,4,97,4,97,1,
    68,4,65,4,33,4,225,0,20,66,34,0,20,66,34,0,20,66,34,0,20,66,34,0,
    20,66,34,0,20,66,34,0,20,66,34,0,
};
static const uint8_t KIT_PINE_B[] = {   // 37x54
    18,161,0,17,161,97,0,18,65,0,18,65,0,17,193,66,0,17,193,66,0,16,161,193,
    66,129,0,16,161,225,66,129,0,16,98,66,193,0,15,161,225,97,66,226,0,15,161,98,
    65,193,129,193,0,15,194,67,33,129,0,15,194,97,66,225,129,0,15,33,98,67,33,0,
    14,161,65,98,67,33,129,0,14,161,99,67,33,129,0,13,161,193,99,67,33,194,0,13,
    161,225,99,67,33,226,0,12,194,100,67,35,129,0,12,194,100,67,34,225,129,0,13,97,
    161,225,98,195,33,1,33,193,0,14,98,33,66,161,65,129,2,225,0,14,161,193,69,194,
    0,13,162,225,97,68,226,129,0,12,162,65,98,69,33,130,0,12,161,193,99,69,33,193,
    129,0,11,195,99,69,33,226,129,0,10,161,194,100,69,34,225,130,0,9,162,193,101,69,
    36,130,0,9,161,193,101,225,68,193,34,225,129,193,0,10,225,3,97,161,97,67,131,1,
    34,0,13,162,97,70,129,193,0,12,193,161,193,71,194,129,0,11,161,195,98,69,225,33,
    130,0,10,162,101,70,33,193,129,193,0,9,162,193,101,70,33,227,129,0,8,162,103,70,
    36,130,0,7,162,193,103,70,35,194,130,0,6,161,2,225,161,225,100,193,70,36,2,130,
    0,5,161,4,98,1,163,97,67,161,65,33,131,4,129,0,12,162,33,97,71,130,33,0,
    10,163,193,73,193,131,0,9,163,194,98,71,226,130,193,0,8,193,161,193,101,72,225,33,
    194,129,0,6,162,195,101,72,36,130,193,0,5,193,162,104,72,36,193,131,0,4,161,199,
    100,225,71,230,33,130,0,4,162,225,2,97,161,97,2,97,161,65,1,66,161,65,2,33,
    129,33,2,225,129,193,0,5,97,4,97,4,97,66,34,65,4,33,4,33,0,16,66,34,
    0,16,66,34,0,16,66,34,0,16,66,34,0,16,66,34,0,
};
static const uint8_t KIT_PINE_C[] = {   // 27x40
    13,161,0,12,161,97,0,13,65,0,13,65,0,12,161,65,129,0,12,195,0,12,227,0,
    11,161,97,66,193,0,11,193,97,66,33,0,10,164,65,130,0,11,33,67,193,0,10,161,
    68,226,0,10,193,98,67,33,0,9,161,225,98,67,33,129,0,9,193,99,67,33,193,0,
    8,194,99,67,33,225,129,0,8,101,67,34,193,0,8,101,67,34,225,0,8,97,161,99,
    161,65,34,129,33,0,9,97,161,225,68,129,33,0,9,194,69,193,129,0,8,161,33,225,
    97,68,226,129,0,8,193,65,98,68,35,0,7,161,225,99,68,35,129,0,6,161,101,68,
    35,194,0,5,161,193,101,68,37,129,0,5,194,1,97,161,98,68,33,129,33,1,33,193,
    0,5,225,3,98,33,65,161,65,35,3,225,0,8,161,193,33,69,227,0,7,195,71,225,
    33,129,0,6,161,33,225,99,69,34,193,129,0,5,161,193,101,69,34,226,129,0,4,195,
    101,69,37,129,0,3,161,104,69,37,193,129,0,2,161,193,1,97,161,97,1,97,161,97,
    1,65,161,65,1,33,129,33,1,33,226,0,2,97,3,97,3,97,1,67,3,33,3,33,
    0,12,65,33,0,12,65,33,0,12,65,33,0,12,65,33,0,
};
static const uint8_t KIT_PINE_D[] = {   // 15x22
    7,161,0,6,161,97,0,7,65,0,7,65,0,6,161,65,129,0,6,193,33,193,0,5,
    161,193,65,33,129,0,5,161,225,66,129,0,5,65,97,66,193,0,4,161,98,66,225,193,
    0,4,193,98,66,34,0,3,161,1,98,65,35,129,0,5,193,97,65,33,129,33,0,5,
    65,97,66,193,0,4,161,98,66,225,129,0,3,161,193,98,67,193,129,0,2,161,97,225,
    1,97,66,1,225,33,129,0,3,97,3,65,3,33,0,7,65,0,7,33,0,7,33,0,
    7,33,0,
};
static const uint8_t KIT_PINE_E[] = {   // 9x14
    4,161,0,4,65,0,4,33,0,4,65,0,3,161,65,193,0,4,65,33,0,4,34,0,
    3,161,65,129,0,3,193,66,0,4,65,0,4,65,0,4,33,0,4,33,0,4,33,0,
};

// The full moon, 31 across, in the light round it.
static void kitMoon(KitPen& pen, int mx, int my) {
    static const uint8_t DISC[2] = { 27, 21 };                   // how far out
    static const uint8_t MP[6] = { 0, C8(3,3,2), C8(4,4,2), C8(5,5,3), C8(6,6,3), C8(7,7,3) };
    int half[2] = { 27, 21 };
    for (int d = 0; d <= 27; d++) {                               // both rows this far from its middle
        for (int i = 0; i < 2; i++) while (half[i] > 0 && half[i] * half[i] + d * d > DISC[i] * DISC[i]) half[i]--;
        for (int two = d ? 0 : 1; two < 2; two++)
            for (int i = 0; i < 2 && half[i] > 0; i++) pen.wash(mx - half[i], two ? my + d : my - d, half[i] * 2 + 1, C8(3,4,3), 1);
    }
    kitArt(pen, KIT_MOON, mx - 15, my - 15, 31, MP);
}

// ---- small things more than one sky has
// How a colour is moved up or down on each of four rows, so that a slope of them
// is not a stair.
static const int8_t KIT_ROWS[4] = { -9, 4, 9, -4 };
// A star that comes, stays a second, fades and is gone for a while.
static void kitTwinkle(KitPen& pen, uint32_t now, int x, int y, uint8_t ph) {
    const uint32_t tw = (now / 10 + ph * 22u) % 300;
    if (tw > 220) return;
    const uint8_t b = (uint8_t)(tw < 100 ? 250 : 250 - (tw - 100) * 2);
    pen.put(x, y, c8of(pen.t.color565(b, b, b)));
}

// ---- art that bends -----------------------------------------------------------
// The same run-length art, stretched, turned round and swayed as it is drawn. A
// line of it is a column of the screen, nose first, for a thing that swims, or
// (up) a row, root first, for a thing that stands. across and along are how far
// apart its lines and its pixels land, x 256; across below zero runs the other
// way, and passing through zero is something turning round. Line i leans
// sin(ph + i * step) * i * amp / 65536 pixels.
static void kitWarp(KitPen& pen, const uint8_t* a, int x, int y, int lines, int across, int along, const uint8_t* pal, bool up, int ph, int step, int amp) {
    const int lo = up ? pen.x0 : pen.y0, hi = up ? pen.x1 : pen.y1, from = up ? pen.y0 : pen.x0, to = up ? pen.y1 : pen.x1;
    const int at = up ? y : x, inc = up ? 1 : pen.stride, beside = up ? pen.stride : 1;
    uint8_t* const o = pen.base ? pen.base - pen.y0 * pen.stride : nullptr;       // where 0, 0 would be
    for (int i = 0; i < lines; i++) {
        int p = at + (i * across >> 8), e = at + ((i + 1) * across >> 8);
        if (e < p) { const int k = e; e = p; p = k; }
        if (p < from) p = from;
        if (e > to) e = to;
        if (p >= e) { while (*a++) {} continue; }
        const int q = (up ? x : y) + (amp ? isin256((uint16_t)(ph + i * step)) * i * amp >> 16 : 0);
        int r = 0;
        while (const uint8_t b = *a++) {
            int s = q + (r * along >> 8);
            r += b & 31;
            if (!(b >> 5)) continue;
            int n = q + (r * along >> 8);
            if (s < lo) s = lo;
            if (n > hi) n = hi;
            if (n <= s) continue;
            const uint8_t c = pal[b >> 5];
            if (!o) { for (int k = p; k < e; k++) { if (up) pen.t.drawFastHLine(s, k, n - s, c16(c)); else pen.t.drawFastVLine(k, s, n - s, c16(c)); } continue; }
            uint8_t* line = o + p * beside + s * inc;
            for (int k = e - p; k; k--, line += beside) { uint8_t* d = line; for (int j = n - s; j; j--, d += inc) *d = c; }
        }
    }
}

// A run of colours down the rows y0..y1: n of them, c[0] at the top.
static void kitSky(KitPen& pen, int y0, int y1, const uint8_t* c, int n) {
    for (int y = y0; y < y1; y++) {
        if (!pen.row(y)) continue;
        const int L = (y - y0) * (n - 1) * 16 / (y1 - y0), i = L >> 4;
        pen.fill(0, pen.w, flat(c[i], c[i + 1], L & 15));
    }
}

// Behind a menu (see overlayDim) a scene in colours of its own goes to half.
static void kitDim(KitPen& pen, int y0, int y1) {
    if (!overlayDim()) return;
    for (int y = y0; y < y1; y++) {
        if (!pen.row(y)) continue;
        if (pen.even) { KitWord* q = (KitWord*)pen.p; for (int n = pen.w >> 2; n; n--, q++) *q = (*q >> 1) & 0x6D6D6D6Du; }
        else for (int x = 0; x < pen.w; x++) pen.dot(x, ((pen.p ? pen.p[x] : c8of(pen.t.readPixel(x, y))) >> 1) & 0x6D);
    }
}
