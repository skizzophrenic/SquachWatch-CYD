// SquachWatch-CYD -- the hill behind the SNOWFALL home screen.
//
// Not a header in the usual sense: a piece of theme.cpp, included once, inside
// namespace Theme, after the riders, the yeti and the background arena. The
// pixel art at the top is made by tools/bake_snow_hill.py; edit that, not these.
// ---- SNOWFALL: the hill ----------------------------------------------
// A ski hill at night: mountains under a moon, a lodge up on the shoulder,
// lamps down the run, and the near slope where everybody lives.
//
// Two things make it cheap. It is drawn four pixels to a store, from a
// handful of patterns, straight into the frame's rows. And the screen is only
// sent a row at a time where a row changed, so everything slow -- the hill
// going by, the northern lights, the clouds, the smoke -- moves on ONE beat,
// about six times a second, and the frames in between send little but snow
// and skiers. Falling snow sits in rows of flakes that share a line, for the
// same reason: a flake costs nothing beside another on its own row.
//
// Nothing here keeps a list of trees or flakes. Where each one stands comes
// out of a scramble of its own number, so there is nothing to lay out, wrap
// or pop: State is a few counters.

// A colour by its place in the frame's own palette: red and green 0-7, blue 0-3.
#define C8(r, g, b) (uint8_t)((r) << 5 | (g) << 2 | (b))
static inline uint32_t rep4(uint8_t c) { return c * 0x01010101u; }
static inline uint16_t c16(uint8_t c) {                 // that byte as the 565 every call takes
    return (uint16_t)((c & 0xE0) << 8 | (c & 0x1C) << 6 | (c & 3) << 3);
}
static inline uint8_t c8of(uint16_t c) { return (uint8_t)((c & 0xE000) >> 8 | (c & 0x0700) >> 6 | (c & 0x0018) >> 3); }

// Ordered dither, four pixels to a word: HILL_DITHER[strength 0..16][row & 3].
static const uint32_t HILL_DITHER[17][4] = {
    { 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u },
    { 0x000000FFu, 0x00000000u, 0x00000000u, 0x00000000u },
    { 0x000000FFu, 0x00000000u, 0x00FF0000u, 0x00000000u },
    { 0x00FF00FFu, 0x00000000u, 0x00FF0000u, 0x00000000u },
    { 0x00FF00FFu, 0x00000000u, 0x00FF00FFu, 0x00000000u },
    { 0x00FF00FFu, 0x0000FF00u, 0x00FF00FFu, 0x00000000u },
    { 0x00FF00FFu, 0x0000FF00u, 0x00FF00FFu, 0xFF000000u },
    { 0x00FF00FFu, 0xFF00FF00u, 0x00FF00FFu, 0xFF000000u },
    { 0x00FF00FFu, 0xFF00FF00u, 0x00FF00FFu, 0xFF00FF00u },
    { 0x00FFFFFFu, 0xFF00FF00u, 0x00FF00FFu, 0xFF00FF00u },
    { 0x00FFFFFFu, 0xFF00FF00u, 0xFFFF00FFu, 0xFF00FF00u },
    { 0xFFFFFFFFu, 0xFF00FF00u, 0xFFFF00FFu, 0xFF00FF00u },
    { 0xFFFFFFFFu, 0xFF00FF00u, 0xFFFFFFFFu, 0xFF00FF00u },
    { 0xFFFFFFFFu, 0xFF00FFFFu, 0xFFFFFFFFu, 0xFF00FF00u },
    { 0xFFFFFFFFu, 0xFF00FFFFu, 0xFFFFFFFFu, 0xFFFFFF00u },
    { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFF00u },
    { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu },
};
static const uint8_t HILL_PINE_A[] = {   // 45x68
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
static const uint8_t HILL_PINE_B[] = {   // 37x54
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
static const uint8_t HILL_PINE_C[] = {   // 27x40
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
static const uint8_t HILL_PINE_D[] = {   // 15x22
    7,161,0,6,161,97,0,7,65,0,7,65,0,6,161,65,129,0,6,193,33,193,0,5,
    161,193,65,33,129,0,5,161,225,66,129,0,5,65,97,66,193,0,4,161,98,66,225,193,
    0,4,193,98,66,34,0,3,161,1,98,65,35,129,0,5,193,97,65,33,129,33,0,5,
    65,97,66,193,0,4,161,98,66,225,129,0,3,161,193,98,67,193,129,0,2,161,97,225,
    1,97,66,1,225,33,129,0,3,97,3,65,3,33,0,7,65,0,7,33,0,7,33,0,
    7,33,0,
};
static const uint8_t HILL_PINE_E[] = {   // 9x14
    4,161,0,4,65,0,4,33,0,4,65,0,3,161,65,193,0,4,65,33,0,4,34,0,
    3,161,65,129,0,3,193,66,0,4,65,0,4,65,0,4,33,0,4,33,0,4,33,0,
};
static const uint8_t HILL_MOON[] = {   // 31x31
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
static const uint8_t HILL_LODGE[] = {   // 40x28
    30,130,0,29,163,129,0,29,227,33,0,18,162,9,225,33,225,33,0,16,164,130,7,227,
    33,0,14,166,132,5,225,33,225,33,0,12,166,98,134,3,227,33,0,10,166,102,134,1,
    225,33,225,33,0,8,166,106,136,33,0,6,166,110,136,0,4,166,33,110,66,33,135,0,
    3,165,33,97,37,101,37,68,33,134,0,2,164,1,34,97,33,3,33,101,33,3,33,69,
    34,132,0,2,162,3,34,97,33,3,33,101,33,3,33,69,34,2,130,0,7,34,97,33,
    3,33,101,33,3,33,69,34,0,1,169,37,165,37,168,134,0,190,138,0,185,143,0,1,
    63,39,0,2,120,76,0,2,97,37,99,37,100,37,68,38,67,0,2,34,3,37,3,38,
    3,38,196,36,0,2,97,33,3,33,99,33,3,33,100,33,3,33,68,33,196,33,67,0,
    2,97,33,3,33,99,33,3,33,100,33,3,33,68,33,196,33,67,0,2,60,196,36,0,
    2,97,197,99,197,100,197,68,33,196,33,67,0,2,120,67,33,196,33,67,0,2,63,38,
    0,
};
static const uint8_t HILL_IGLOO[] = {   // 27x14
    10,167,0,7,172,129,0,6,172,131,0,5,81,0,4,167,98,161,65,161,132,65,130,0,
    3,170,98,133,65,131,0,2,166,37,161,98,132,65,130,98,0,2,67,162,39,98,73,0,
    1,165,41,98,65,131,98,65,98,0,1,165,41,98,65,130,99,65,98,0,1,165,41,98,
    65,129,100,65,98,0,1,67,162,41,98,73,0,162,65,163,41,101,65,101,65,0,162,65,
    163,41,101,65,101,65,0,
};
static const uint8_t HILL_ROCK[] = {   // 15x8
    6,163,0,4,165,130,0,3,129,163,131,98,0,2,99,130,99,66,0,1,103,68,33,0,
    1,99,65,98,69,34,0,99,72,35,0,97,71,37,0,
};
static const uint8_t HILL_STUMP[] = {   // 9x7
    1,165,130,0,166,131,0,1,98,68,33,0,1,97,65,97,66,34,0,1,98,67,34,0,
    1,97,65,97,66,34,0,98,68,35,0,
};
static const uint8_t HILL_RAMP[] = {   // 15x13
    12,162,0,11,163,129,0,9,164,130,0,8,164,130,97,0,7,164,130,98,0,6,164,130,
    99,0,5,164,131,99,0,4,164,131,99,65,0,3,164,131,99,66,0,2,164,132,99,66,
    0,1,164,132,99,67,0,164,132,99,68,0,162,133,100,68,0,
};

// Which of four neighbouring pixels on row y are on at strength k (0 none, 16 all).
static inline uint32_t dMask(int y, int k) { return k <= 0 ? 0 : HILL_DITHER[k > 16 ? 16 : k][y & 3]; }
static inline uint32_t mixW(uint32_t a, uint32_t b, uint32_t m) { return (a & ~m) | (b & m); }
static uint32_t dith(int y, uint8_t a, uint8_t b, int k) { return mixW(rep4(a), rep4(b), dMask(y, k)); }

// The frame, straight to its bytes. It works out once which rows and columns
// there are to draw on (a band of a two-band board, a viewport), so a row
// after that is a compare and a multiply. Where there is no such frame -- the
// emulator -- the same calls go through the library's.
typedef uint32_t __attribute__((may_alias)) HillWord;
struct HillPen {
    TFT_eSPI& t;
    const int w;
    int       y = 0;
    uint8_t*  p = nullptr;                              // the row being drawn, or nullptr: go through the calls
    uint8_t*  base = nullptr;                           // row y0
    int       y0 = 0, y1, x0 = 0, x1, stride;
    bool      even = false;                             // rows start on a word and none is clipped, so words can be stored
    explicit HillPen(TFT_eSPI& tt) : t(tt), w(tt.width()), y1(tt.height()), x1(w), stride(w) {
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
        if (!even) { slow(x, e, v, 0xFFFFFFFFu); return; }
        HillWord* q = (HillWord*)(p + (x & ~3)); HillWord* const z = (HillWord*)(p + (e & ~3));
        const uint32_t a = 0xFFFFFFFFu << ((x & 3) * 8), b = ~(0xFFFFFFFFu << ((e & 3) * 8));
        if (q == z) { *q = mixW(*q, v, a & b); return; }
        *q = mixW(*q, v, a); q++;
        for (; z - q >= 16; q += 16) { q[0] = q[1] = q[2] = q[3] = q[4] = q[5] = q[6] = q[7] = v; q[8] = q[9] = q[10] = q[11] = q[12] = q[13] = q[14] = q[15] = v; }
        while (q < z) *q++ = v;
        if (b) *q = mixW(*q, v, b);
    }
    // The same, only where the mask is on: a colour laid thinly over what is there.
    void over(int x, int n, uint32_t v, uint32_t m) {
        int e = x + n;
        if (x < x0) x = x0;
        if (e > x1) e = x1;
        if (!m || x >= e) return;
        if (!even) { slow(x, e, v, m); return; }
        HillWord* q = (HillWord*)(p + (x & ~3)); HillWord* const z = (HillWord*)(p + (e & ~3));
        const uint32_t a = 0xFFFFFFFFu << ((x & 3) * 8), b = ~(0xFFFFFFFFu << ((e & 3) * 8));
        if (q == z) { *q = mixW(*q, v, m & a & b); return; }
        *q = mixW(*q, v, m & a); q++;
        for (const uint32_t on = v & m, keep = ~m; q < z; q++) *q = (*q & keep) | on;
        if (b) *q = mixW(*q, v, m & b);
    }
    // A pixel at a time: rows that do not start on a word, and the emulator.
    void slow(int x, int e, uint32_t v, uint32_t m) {
        if (!p && m == 0xFFFFFFFFu && v == rep4((uint8_t)v)) { t.drawFastHLine(x, y, e - x, c16((uint8_t)v)); return; }
        for (; x < e; x++) if ((m >> ((x & 3) * 8)) & 1) dot(x, (uint8_t)(v >> ((x & 3) * 8)));
    }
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
                    *(HillWord*)q = s[0]; q += by; *(HillWord*)q = s[1]; q += by;
                    *(HillWord*)q = s[2]; q += by; *(HillWord*)q = s[3]; q += by;
                }
                for (; k > 0; k--) { *(HillWord*)q = *s++; q += by; }
                if (n <= 0) return;
                s = end - 4;
            }
        } else for (; n > 0; n--, yy++) { if (row(yy)) fill(x, 4, *s); if (++s == end) s -= 4; }
    }
    // Row y from x, n long: colour c at strength k. Add 256 to k for the pattern
    // of the next row down, where two of these lie on each other.
    void wash(int x, int yy, int n, uint8_t c, int k) { if (row(yy)) over(x, n, rep4(c), dMask(yy + (k >> 8 & 3), (int8_t)k)); }
    void dot(int x, uint8_t c) { if (x < x0 || x >= x1) return; if (p) p[x] = c; else t.drawPixel(x, y, c16(c)); }
};

// The art is a byte a run, colour << 5 | length, and a zero at the end of each
// row. Colour 0 leaves what is there.
static void hillArt(HillPen& pen, const uint8_t* a, int x, int y, int rows, const uint8_t* pal) {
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
static inline uint32_t hh(uint32_t a) { a *= 2654435761u; a ^= a >> 15; a *= 2246822519u; return a ^ (a >> 13); }
// sin of a place along the hill, x 256; f is how many 65536ths of a turn a pixel is.
static inline int wave(uint32_t x, uint32_t f) { return isin256((uint16_t)(x * f)); }

// The two heaviest parts are functions of their own: inside the big one the
// compiler has no registers left for them.
#define HILL_PART static __attribute__((noinline)) void
// ---- the northern lights -------------------------------------------------------
// A curtain of rays in the theme's own colours. Each ray, eight pixels wide
// (sixteen on a wide panel), knows where its foot hangs and how bright it burns.
HILL_PART hillLights(HillPen& pen, int yStart, int bandH, uint32_t bt, int lights) {
    if (lights <= 0) return;
    const uint16_t dusk = c16(C8(1,2,2));
    const uint32_t AU[4] = { rep4(c8of(blend(GREEN, dusk, 150))), rep4(c8of(blend(GREEN, dusk, 70))),
                             rep4(c8of(blend(VAPOR_PINK, dusk, 150))), rep4(c8of(blend(VAPOR_PINK, dusk, 70))) };
    const int w = pen.w, by = pen.stride, band = bandH * 30 / 1200 > 0 ? bandH * 30 / 1200 : 1, mid = yStart + bandH * 27 / 100;
    const int ya = pen.y0 > yStart ? pen.y0 : yStart + 1, yb = pen.y1, rw = w > 360 ? 16 : 8;
    for (int x = 0; x + rw <= w; x += rw) {
        const uint32_t u = (uint32_t)(w > 320 ? x * 320 / w : x);
        const int gap = isin256((uint16_t)(u * 120 - bt * 2)) + 130;              // where the curtain parts
        if (gap <= 0) continue;
        const int r = 150 + (isin256((uint16_t)(u * 1700 + bt * 9)) * 50 + isin256((uint16_t)(u * 800 - bt * 4)) * 70) / 256;
        const int ray = (r * (gap > 256 ? 256 : gap) >> 8) * lights / 16;
        int y = mid + (isin256((uint16_t)(u * 150 + bt * 3)) * 13 + isin256((uint16_t)(u * 390 - bt * 5)) * 5) * bandH / 205 / 256 + 5;
        for (int lev = -2; lev < 10 && y >= ya; lev++) {          // up from its foot: four rows of hem, then the fade
            const int k = (lev < 0 ? lev * 4 + 12 : 12 - lev) * ray >> 7;
            int e = y - (lev < 0 ? 2 : band);
            if (k <= 0) { if (lev < 0) { y = e; continue; } break; }
            if (e < ya - 1) e = ya - 1;
            if (y >= yb) y = yb - 1 > e ? yb - 1 : e;
            const uint32_t c0 = AU[lev < 0 ? 2 : 0], c1 = AU[lev < 0 ? 3 : 1];
            const bool thin = k < 14;                             // the first colour on some of the pixels, or both over all of them
            const uint32_t* const m = HILL_DITHER[thin ? k : k > 28 ? 14 : k - 14];
            if (!pen.even) {
                for (; y > e; y--) if (pen.row(y)) { if (!thin) pen.fill(x, rw, c0); pen.over(x, rw, thin ? c0 : c1, m[y & 3]); }
                continue;
            }
            for (int half = 0; half < rw; half += 8) {
                uint8_t* q = pen.base + (y - pen.y0) * by + x + half;
                if (thin) for (int j = y; j > e; j--, q -= by) {
                    HillWord* const z = (HillWord*)q;
                    const uint32_t mk = m[j & 3], v = c0 & mk;
                    z[0] = (z[0] & ~mk) | v; z[1] = (z[1] & ~mk) | v;
                } else for (int j = y; j > e; j--, q -= by) { HillWord* const z = (HillWord*)q; z[0] = z[1] = mixW(c0, c1, m[j & 3]); }
            }
            y = e;
        }
    }
}

// ---- the mountains ------------------------------------------------------------
// Placed to show either side of whoever is standing in the middle: one far off
// in the haze, then three near ones, each with a lit side, a dark side and a
// snowfield running down it.
HILL_PART hillPeaks(HillPen& pen, int foot, int bandH, int storm, int day16) {
    static const uint8_t PEAK[4][2] = { { 69, 27 }, { 4, 28 }, { 86, 30 }, { 29, 34 } };   // where, how high
    static const int8_t ZIG[16] = { 0, 1, 1, 0, -1, 0, 2, 1, 0, -1, -2, -1, 0, 1, 0, -1 };
    const int w = pen.w, high = bandH * 34 / 100;
    const uint8_t haze = storm > 7 ? C8(3,4,2) : C8(2,3,2);
    for (int y = foot - high; y < foot; y++) {
        if (!pen.row(y)) continue;
        const int fog = 13 - (foot - y) * 18 / high + storm / 2;
        const uint32_t shade = dith(y, C8(1,2,2), haze, fog);
        uint32_t lit = dith(y, C8(4,5,3), haze, fog);
        if (day16) lit = mixW(lit, dith(y + 2, C8(7,6,2), C8(7,5,2), fog), dMask(y + 1, day16));
        for (int i = 0; i < 4; i++) {
            const int cx = w * PEAK[i][0] / 100, d = y - foot + bandH * PEAK[i][1] / 100;
            if (d < 0) continue;
            const int l = cx - (d * 5 >> 2) - ZIG[d & 15], r = cx + (d * 21 >> 4) + ZIG[(d + 5) & 15];
            if (!i) { pen.fill(l, r - l, dith(y, C8(1,2,2), haze, fog + 6)); continue; }
            const int m = cx + (d * 11 >> 6) + ZIG[(d >> 1) & 15] * 2;
            pen.fill(l, m - l, lit);
            pen.fill(m, r - m, shade);
            if (d > 5) pen.fill(m + (d * 21 >> 6) + ZIG[(d >> 2) & 15], 1 + (d >> 3), lit);
        }
    }
}

// ---- the people, as boxes ------------------------------------------------------
// Each a list of boxes from where he stands: x, y, width, height, and a colour
// with, in its high four bits, which moving part it belongs to.
struct HillBox { int8_t x, y; uint8_t w, h, c; };
#define BOXES(a) a, (int)(sizeof a / sizeof *a)
static void hillBoxes(TFT_eSPI& t, int x, int y, const HillBox* b, int n, const uint8_t* pal, const int8_t (*part)[2]) {
    for (; n > 0; n--, b++) {
        const int8_t* const j = part[b->c >> 4];
        t.fillRect(x + b->x + j[0], y + b->y + j[1], b->w, b->h, c16(pal[b->c & 15]));
    }
}
enum : uint8_t { COAT, LIT, LEGS, HAT, ARM, GEAR, UNDER, BOOT, SKIN, EYE, POLE, PALE, P1 = 16, P2 = 32, P3 = 48, P4 = 64 };
// Six outfits, three on skis and three on a board. A coat keeps its colours
// through a fall, or through being picked up and looked at.
static void hillKit(uint8_t* pal, uint8_t kind, uint8_t var) {
    static const uint8_t KIT[2][3][8] = {
    { { C8(1,2,3), C8(3,5,3), C8(1,5,0), C8(7,1,0), C8(7,2,2), C8(7,6,0), C8(7,6,0), C8(1,1,0) },
      { C8(7,1,0), C8(7,4,1), C8(0,1,0), C8(7,6,0), C8(7,6,1), C8(7,6,0), C8(7,6,0), C8(1,1,0) },
      { C8(7,7,3), C8(7,7,3), C8(4,1,3), C8(1,5,0), C8(1,2,1), C8(7,6,0), C8(7,6,0), C8(1,1,0) } },
    { { C8(4,1,3), C8(6,4,3), C8(1,1,0), C8(7,6,0), C8(7,6,1), C8(7,3,0), C8(5,1,0), C8(0,0,0) },
      { C8(0,1,0), C8(3,3,1), C8(6,6,3), C8(7,3,0), C8(7,4,1), C8(1,6,2), C8(0,4,1), C8(0,0,0) },
      { C8(7,1,0), C8(7,4,1), C8(1,1,0), C8(7,7,3), C8(7,7,3), C8(7,7,0), C8(5,4,0), C8(0,0,0) } } };
    static const uint8_t ALL[4] = { C8(7,6,2), C8(1,1,0), C8(1,2,1), C8(7,7,3) };
    memcpy(pal, KIT[kind ? 1 : 0][var % 3], 8); memcpy(pal + 8, ALL, 4);
}

static void hillRider(TFT_eSPI& t, int x, int y, int carve, uint8_t trick, uint8_t kind, uint8_t var) {
    uint8_t pal[12];
    hillKit(pal, kind, var);
    const int8_t c = (int8_t)carve, part[4][2] = { { 0, 0 }, { (int8_t)(c * 4), 0 }, { (int8_t)(c * 2), 0 }, { c, 0 } };
    static const HillBox
        STAND[] = { { -9, -2, 12, 2, GEAR | P1 }, { -2, 0, 12, 2, GEAR | P1 }, { -4, -8, 4, 6, BOOT | P2 }, { 1, -8, 4, 6, BOOT | P2 },
                    { -5, -15, 10, 8, LEGS | P2 }, { -9, -23, 4, 7, ARM }, { 6, -23, 4, 7, ARM } },
        TUCK[]  = { { -10, -6, 13, 2, GEAR }, { -3, -9, 13, 2, GEAR }, { -5, -14, 11, 7, LEGS }, { -9, -23, 4, 7, ARM }, { 6, -23, 4, 7, ARM } },
        EAGLE[] = { { -13, -4, 12, 2, GEAR }, { 2, -4, 12, 2, GEAR }, { -6, -14, 12, 7, LEGS }, { -12, -25, 7, 4, ARM }, { 6, -25, 7, 4, ARM } },
        UPPER[] = { { -5, -24, 11, 10, COAT }, { -5, -24, 11, 3, LIT }, { -3, -30, 7, 6, SKIN }, { -2, -28, 2, 2, EYE }, { 1, -28, 2, 2, EYE },
                    { -4, -34, 9, 4, HAT }, { -4, -31, 9, 2, PALE }, { -1, -37, 3, 3, PALE } },
        // a backflip: a tucked ball, the skis level or on end
        FLIP[2][5] = { { { -7, -23, 15, 14, LEGS }, { -5, -21, 11, 8, COAT }, { -12, -19, 11, 3, GEAR }, { 10, -15, 11, 3, GEAR }, { -3, -25, 7, 4, HAT } },
                       { { -7, -23, 15, 14, LEGS }, { -5, -21, 11, 8, COAT }, { -3, -28, 3, 11, GEAR }, { 1, -6, 3, 11, GEAR }, { -3, -25, 7, 4, HAT } } },
        // The board: one plank, a wide stance, no poles, a beanie. At this size
        // those are the whole difference, so all of them are drawn large.
        BOARD[] = { { -13, -2, 27, 3, GEAR | P2 }, { -13, 1, 27, 1, UNDER | P2 }, { -15, -4, 3, 4, GEAR | P2 }, { 13, -4, 3, 4, GEAR | P2 },
                    { -9, -7, 6, 5, BOOT | P2 }, { 4, -7, 6, 5, BOOT | P2 } },
        RIDE[3][5] = { { { -6, -16, 13, 10, LEGS | P3 }, { -7, -26, 14, 11, COAT }, { -7, -26, 14, 3, LIT }, { -13, -25, 6, 4, COAT }, { 7, -23, 6, 4, COAT } },
                       { { -6, -15, 13, 8, LEGS }, { -6, -25, 13, 10, COAT }, { -6, -25, 13, 3, LIT }, { -12, -16, 6, 4, COAT }, { 7, -27, 5, 8, COAT } },
                       { { -6, -16, 13, 9, LEGS }, { -7, -26, 14, 11, COAT }, { -7, -26, 14, 3, LIT }, { -13, -28, 7, 4, COAT }, { 6, -20, 6, 4, COAT } } },
        FACE[]  = { { -4, -32, 9, 6, SKIN }, { -2, -30, 2, 2, EYE }, { 2, -30, 2, 2, EYE }, { -5, -36, 11, 5, HAT }, { -5, -37, 11, 2, ARM } },
        SPIN[]  = { { -7, -24, 14, 14, COAT }, { -7, -24, 14, 3, LIT }, { -5, -16, 10, 6, LEGS } },
        TURN[4] = { { -14, -13, 28, 4, GEAR }, { 5, -31, 4, 28, UNDER }, { -14, -25, 28, 4, GEAR }, { -9, -31, 4, 28, UNDER } },
        CAP[]   = { { -3, -28, 7, 4, HAT } };
    if (kind) {
        if (trick >= 3) {
            hillBoxes(t, x, y, BOXES(SPIN), pal, part); hillBoxes(t, x, y, TURN + ((trick - 3) & 3), 1, pal, part);
            hillBoxes(t, x, y, BOXES(CAP), pal, part);
            return;
        }
        hillBoxes(t, x, y, BOXES(BOARD), pal, part); hillBoxes(t, x, y, BOXES(RIDE[trick]), pal, part);
        hillBoxes(t, x, y, BOXES(FACE), pal, part);
        return;
    }
    if (trick >= 3) { hillBoxes(t, x, y, BOXES(FLIP[(trick - 3) & 1]), pal, part); return; }
    if (trick == 1)      hillBoxes(t, x, y, BOXES(TUCK), pal, part);
    else if (trick == 2) hillBoxes(t, x, y, BOXES(EAGLE), pal, part);
    else                 hillBoxes(t, x, y, BOXES(STAND), pal, part);
    hillBoxes(t, x, y, BOXES(UPPER), pal, part);
    if (!trick) {
        t.drawLine(x - 8, y - 21, x - 13, y - 1, c16(pal[POLE]));
        t.drawLine(x + 9, y - 21, x + 13, y - 1, c16(pal[POLE]));
    }
}

// Somebody who has just lost it: the tumble, his gear still leaving; then face
// down and not moving, which is the joke; then up, feeling for his head.
static void hillWreck(TFT_eSPI& t, int x, int y, uint32_t age, uint8_t kind, uint8_t var) {
    uint8_t pal[12];
    hillKit(pal, kind, var);
    const int fly = age < 420u ? (int)age * 256 / 420 : 256, d = fly * 13 >> 8, up = (256 - fly) * 14 >> 8;   // it stops where it lands
    const int8_t part[5][2] = { { 0, 0 }, { (int8_t)d, (int8_t)-up }, { (int8_t)-d, 0 }, { (int8_t)d, (int8_t)(-up / 2) }, { (int8_t)(fly >> 5), (int8_t)-up } };
    static const HillBox
        LOST[]  = { { -17, -5, 8, 1, POLE | P2 }, { 12, -7, 1, 8, POLE | P3 }, { -14, -2, 14, 2, GEAR | P2 }, { 7, -9, 3, 13, GEAR | P1 } },
        PLANK[] = { { 6, -3, 18, 3, GEAR | P1 }, { 6, 0, 18, 1, UNDER | P1 } },
        FALL[]  = { { -9, -7, 18, 6, COAT }, { -9, -7, 18, 2, LIT }, { -13, -4, 5, 3, LEGS }, { 8, -9, 6, 4, LEGS }, { -4, -11, 7, 5, SKIN }, { -6, -20, 8, 4, HAT | P4 } },
        SIT[]   = { { -8, -9, 15, 8, COAT }, { -8, -9, 15, 2, LIT }, { -12, -4, 6, 3, LEGS }, { 6, -5, 6, 4, LEGS }, { -3, -16, 8, 7, SKIN },
                    { -2, -13, 2, 1, EYE }, { 2, -13, 2, 1, EYE }, { -4, -20, 9, 4, HAT }, { 4, -22, 3, 7, COAT } };
    hillBoxes(t, x, y, LOST, kind ? 2 : 4, pal, part);
    if (kind) hillBoxes(t, x, y, BOXES(PLANK), pal, part);
    if (age < 420u) hillBoxes(t, x, y, BOXES(FALL), pal, part);
    else            hillBoxes(t, x, y, SIT, age > 900u ? 9 : 8, pal, part);
    for (int i = 0; i < 5; i++)                                   // snow coming down again where he went in
        t.fillRect(x - 12 + i * 6 + ((i & 1) ? fly : -fly) / 64, y - 14 - ((256 - fly) * 10 >> 8) + (i % 3) * 4, 2, 2, c16(fly < 128 ? C8(7,7,3) : C8(6,7,3)));
}

// The one who got caught, drawn in front of the yeti: held up, kicking, then
// hardly moving while he is looked at; tilted; then level, and in head first.
static void hillCaught(TFT_eSPI& t, int x, int y, uint32_t age, uint32_t now, uint8_t kind, uint8_t var) {
    if (age >= EAT_CHOMP) return;
    uint8_t pal[12];
    hillKit(pal, kind, var);
    const int fight = age < EAT_RAISE ? 256 : age < EAT_TURN ? 46 : 141;
    const int8_t kick = (int8_t)(isin256((uint16_t)(now * 190)) * 3 * fight / 65536), wav = (int8_t)(isin256((uint16_t)(now * 149)) * 3 * fight / 65536);
    const int8_t part[5][2] = { { 0, 0 }, { 0, kick }, { 0, (int8_t)-kick }, { 0, (int8_t)-wav }, { 0, wav } };
    static const HillBox
        HELD[] = { { -5, 12, 4, 5, LEGS }, { -5, 14, 4, 6, LEGS | P1 }, { 1, 12, 4, 5, LEGS }, { 1, 14, 4, 6, LEGS | P2 }, { -6, 19, 5, 3, BOOT | P1 }, { 1, 19, 5, 3, BOOT | P2 },
                   { -6, 0, 12, 13, COAT }, { -6, 0, 12, 3, LIT }, { -10, 2, 5, 6, COAT | P3 }, { 6, 2, 5, 6, COAT | P4 }, { -3, -7, 8, 7, SKIN }, { -4, -11, 10, 4, HAT } },
        LOOK[2][2] = { { { -2, -5, 2, 3, EYE }, { 2, -5, 2, 3, EYE } }, { { -2, -4, 2, 1, EYE }, { 2, -4, 2, 1, EYE } } },   // wide, then resigned to it
        TILT[] = { { -8, 4, 13, 9, COAT }, { -8, 4, 13, 3, LIT }, { 4, 9, 9, 7, LEGS }, { -14, -1, 8, 7, SKIN }, { -17, -3, 5, 6, HAT }, { 11, 14, 5, 3, BOOT | P1 }, { -5, 12, 5, 5, COAT | P4 },
                   { 13, 11, 11, 2, GEAR }, { 13, 16, 11, 2, GEAR } },
        LEVEL[] = { { 2, 0, 6, 5, HAT }, { 7, 2, 5, 5, SKIN }, { 10, 5, 11, 8, COAT }, { 10, 5, 11, 2, LIT }, { 12, 3, 5, 4, COAT }, { 19, 10, 9, 7, LEGS }, { 25, 15, 5, 4, BOOT | P1 }, { 25, 20, 5, 4, BOOT | P2 },
                   { 27, 13, 11, 2, GEAR | P1 }, { 27, 21, 11, 2, GEAR | P2 } },
        PLANK[2] = { { 13, 12, 14, 3, GEAR }, { 27, 16, 15, 3, GEAR } };
    y -= isin256((uint16_t)(now * 116)) * 3 / 512;
    if (age < EAT_TURN) {
        const int k = age < EAT_GRAB ? 0 : age < EAT_RAISE ? (int)((age - EAT_GRAB) * 256 / (EAT_RAISE - EAT_GRAB)) : 256;
        x += 15 + (k * 6 >> 8); y -= 26 + (k * 22 >> 8);
        hillBoxes(t, x, y, BOXES(HELD), pal, part);
        hillBoxes(t, x, y, BOXES(LOOK[age < EAT_RAISE ? 0 : 1]), pal, part);
        return;
    }
    const int k = (int)((age - EAT_TURN) * 256 / (EAT_CHOMP - EAT_TURN)), level = k < 87 ? 0 : 1;
    if (level) { x += 4 - (k - 87) * 11 / 169; y -= 42; hillBoxes(t, x, y, LEVEL, kind ? 8 : 10, pal, part); }
    else       { x += 19; y -= 46; hillBoxes(t, x, y, TILT, kind ? 7 : 9, pal, part); }
    if (kind) hillBoxes(t, x, y, PLANK + level, 1, pal, part);
}

// Powder off the uphill edge, only through the hard part of a turn. power 0..256.
static void hillSpray(TFT_eSPI& t, int x, int gy, int carve, int power, uint32_t now) {
    if (power < 115) return;
    for (int i = 0, n = 2 + power / 98; i < n; i++) {
        const int ph = (int)((now * 256u / 78u + (uint32_t)i * 538u) % 1280u), sz = ph < 563 ? 2 : 1;
        t.fillRect(x - carve * (3 + ph * 5 / 533), gy - 1 - ph / 244 - (i & 1), sz, sz, c16(i % 3 ? C8(6,7,3) : C8(7,7,3)));
    }
}

void drawSnowfall(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    bgst_snow::State& S = bgState<bgst_snow::State>(BGS_SNOW);
    HillPen pen(t);
    const int w = pen.w;
    static const int8_t STILL[1][2] = { { 0, 0 } };               // for boxes with no moving parts
    // Everything stands on the band the text leaves, not on the glass: see s_bgFloor.
    const int yBot  = ((s_bgTextTop > yStart + 40 && s_bgTextTop <= yEnd) ? s_bgTextTop : yEnd) - 1;
    const int bandH = yBot - yStart;
    if (bandH < 50) return;
    const int ridge = yStart + (bandH * 52) / 100 + 2;            // the skyline of the hill
    const int line2 = ridge + (yBot - ridge) * 32 / 100;          // the next shoulder down

    uint32_t dt = now - s_snLastMs;
    if (dt > 200u) dt = 200u;
    const bool step = now != s_snLastMs;                          // once a frame, however many bands it is drawn in
    s_snLastMs = now;
    if (!S.init) {
        S.init = true;
        S.s = 5000;
        S.beat = now;
        S.igloo = S.s + w - 36;
        S.lodge = (S.s >> 2) + w * 24 / 100;
        S.wx = 46 << 8; S.wxTo = 90 << 8;
        S.bank = 60;
        memset(S.dens, 14, sizeof S.dens);
        S.fall[0] = S.fall[1] = S.fall[2] = 4000;
        for (uint8_t i = 0; i < RIDER_N; i++) {
            s_rid[i] = Rider();
            s_rid[i].x = -40.0f; s_rid[i].kind = i == 1; s_rid[i].var = i;
            s_rid[i].next = now + 2200u + i * 5200u;
        }
        s_cSt = ChaseSt::NONE; s_chaseTgt = -1; s_cNext = now + 12000;
        s_dogX = -60.0f; s_hareX = -60.0f; s_birdAt = 0;
        s_wxNextAt = now + 9000; s_dawnAt = now;
    }

    // ---- the weather and the hour ------------------------------------------
    // The night is most of the clock; then the light comes up, stands a moment
    // and goes again.
    const uint32_t dp = (now - s_dawnAt) % DAWN_CYCLE;
    int dawn = dp < DAWN_CYCLE / 100 * 62 ? 0
             : dp < DAWN_CYCLE / 100 * 80 ? (int)((dp - DAWN_CYCLE / 100 * 62) * 256 / (DAWN_CYCLE / 100 * 18))
                                          : (int)((DAWN_CYCLE - dp) * 256 / (DAWN_CYCLE / 100 * 20));
    const int day16 = dawn / 16;
    if (step) {
        if (due(now, s_wxNextAt)) {
            const long r = random(0, 100);
            S.wxTo = (r < 50 ? random(30, 77) : r < 82 ? random(92, 154) : random(184, 250)) << 8;
            s_wxNextAt = now + (uint32_t)random(8000, 22000);
        }
        S.wx += (S.wxTo - S.wx) / 64 * (int)dt / 167;
        if (now - S.bankAt >= 400u) {                             // it lies in a storm and settles after
            S.bankAt = now;
            const int v = S.wx >> 8, b = S.bank + (v > 110 ? (v - 90) / 40 : v < 64 ? -1 : 0) - dawn / 100;
            S.bank = (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
        }
    }
    const int wx = S.wx >> 8;                                     // 0 clear .. 256 white
    const int storm = wx > 90 ? (wx - 90) / 11 : 0;               // 0..15
    const int wind = isin256((uint16_t)(now * 2)) / 2 + isin256((uint16_t)(now * 6)) * wx / 1160;   // -256..256

    // ---- the beat ----------------------------------------------------------
    if (step) {
        S.sAcc += (int)dt * 6;                                    // six pixels a second
        while (S.sAcc >= 1000) { S.sAcc -= 1000; S.s++; if (!(S.s & 1)) S.beat = now; }
        // Three depths of snow, each falling at its own rate. A depth moves
        // sideways only when it falls, so a row that is not moving is not sent.
        static const uint8_t V0[3] = { 72, 42, 20 }, V1[3] = { 110, 64, 34 }, STEP[3] = { 1, 2, 2 };
        S.blow += wind * (30 + wx / 2) * (int)dt / 1000;
        for (int l = 0; l < 3; l++) {
            S.fAcc[l] += (int)dt * (V0[l] + V1[l] * wx / 256);
            const int one = 1000 * STEP[l];
            if (S.fAcc[l] < one) continue;
            while (S.fAcc[l] >= one) { S.fAcc[l] -= one; S.fall[l] += STEP[l]; }
            S.drift[l] = S.blow >> (7 + l);
        }
    }
    const uint32_t bt = S.beat, farS = S.s >> 2, midS = S.s >> 1;

    // ---- the sky -----------------------------------------------------------
    static const uint8_t NIGHT[8] = { C8(0,0,1), C8(0,1,1), C8(1,1,1), C8(1,1,2), C8(1,2,2), C8(2,2,2), C8(2,3,2), C8(3,4,3) };
    static const uint8_t DAWN[8]  = { C8(1,1,2), C8(2,1,2), C8(3,1,2), C8(4,2,2), C8(5,2,2), C8(7,3,2), C8(7,4,1), C8(7,6,1) };
    static const uint8_t MURK[8]  = { C8(1,1,1), C8(1,2,2), C8(2,2,2), C8(2,3,2), C8(3,3,2), C8(3,4,2), C8(4,4,2), C8(5,5,3) };
    const int skyH = ridge + 6 - yStart;
    for (int y = DrawBand::top(yStart); y < DrawBand::bot(ridge + 4); y++) {
        if (!pen.row(y)) continue;
        const int L = (y - yStart) * 7 * 16 / skyH, i = L >> 4, a = L & 15;
        uint32_t v = dith(y, NIGHT[i], NIGHT[i + 1], a);
        if (storm) v = mixW(v, dith(y, MURK[i], MURK[i + 1], a), dMask(y + 2, storm));
        if (day16) v = mixW(v, dith(y, DAWN[i], DAWN[i + 1], a), dMask(y + 1, dawn * 34 / 256 - (skyH - (y - yStart)) * 18 / skyH));   // up from the horizon
        pen.fill(0, w, v);
    }
    for (int i = 0, n = 40 - storm * 3 - day16 * 3; i < n; i++) {
        const uint32_t h = hh(i + 1);
        const int x = (int)(h % (uint32_t)w), y = yStart + 2 + (int)((h >> 11) % (uint32_t)(skyH * 3 / 4));
        const bool dim = (((bt + (h >> 4)) >> 9) & 15) == (h >> 28);     // each one blinks in its own turn
        if (!pen.row(y)) continue;
        pen.dot(x, (h & 7) == 0 ? C8(7,7,3) : dim ? C8(2,2,2) : (h & 3) ? C8(4,5,3) : C8(6,6,3));
        if ((h & 15) || dim) continue;
        pen.dot(x - 1, C8(3,3,2)); pen.dot(x + 1, C8(3,3,2));
        if (pen.row(y - 1)) pen.dot(x, C8(3,3,2));
        if (pen.row(y + 1)) pen.dot(x, C8(3,3,2));
    }

    // ---- the northern lights ------------------------------------------------
    hillLights(pen, yStart, bandH, bt, 16 - storm * 2 - day16 * 2);

    // Something crossing overhead, blinking. Nobody has said what.
    if (bt % 26000u < 20800u && dawn < 128) {
        const uint32_t sp = bt % 26000u;
        if (pen.row(yStart + 8 + (int)(sp / 860u))) pen.dot((int)(sp * (uint32_t)w / 20800u), ((bt / 430u) & 1) ? C8(3,4,3) : C8(7,7,3));
    }

    // ---- the moon ------------------------------------------------------------
    if (dawn < 240) {
        const int mx = w * 16 / 100, my = yStart + bandH * 27 / 100 + dawn * bandH / 4 / 256;
        static const uint8_t DISC[2][2] = { { 31, 2 }, { 22, 5 } };                       // how far out, how strong
        int half[2] = { 31, 22 };
        for (int d = 0; d <= 31; d++) {                           // both rows this far from its middle
            for (int i = 0; i < 2; i++) while (half[i] > 0 && half[i] * half[i] + d * d > DISC[i][0] * DISC[i][0]) half[i]--;
            for (int two = d ? 0 : 1; two < 2; two++)
                for (int i = 0; i < 2 && half[i] > 0; i++) pen.wash(mx - half[i], two ? my + d : my - d, half[i] * 2, C8(3,4,3), DISC[i][1]);
        }
        static const uint8_t MP[6] = { 0, C8(3,3,2), C8(4,4,2), C8(5,5,3), C8(6,6,3), C8(7,7,3) };
        hillArt(pen, HILL_MOON, mx - 15, my - 15, 31, MP);
    }

    // Two ragged clouds, thin on a clear night and thick before a storm.
    for (int c = 0; c < 2; c++) {
        static const uint8_t LW[9] = { 34, 58, 74, 86, 94, 100, 96, 82, 56 };
        static const int8_t  LO[9] = { 9, 5, 7, 2, 0, 1, -3, 2, -5 };
        const int cw = 96 + c * 40, cy = yStart + bandH * (c ? 18 : 11) / 100;
        const int cx = (int)((bt / (c ? 260u : 380u) + (uint32_t)c * 210u + 90u) % (uint32_t)(w + 240)) - 120;
        for (int r = 0; r < 9; r++)
            pen.wash(cx + LO[r] - cw * LW[r] / 200, cy + r, cw * LW[r] / 100, day16 > 4 ? (r < 5 ? C8(5,3,2) : C8(7,4,2)) : r < 3 ? C8(3,4,2) : C8(2,2,2),
                     256 + 5 + storm / 2 + day16 / 4);
    }

    // ---- the mountains ---------------------------------------------------------
    hillPeaks(pen, ridge + 4, bandH, storm, day16);

    // Where the near slope starts, worked out first: nothing is drawn under it.
    const int rise = 26 + (bandH > 205 ? (bandH - 205) / 10 : 0), base = 6 + S.bank / 32;
    const auto ground = [&](int x) -> int {
        const int q = x < 0 ? 0 : x > w ? w : x;
        return yBot - base - (w - q) * rise / w + (wave((uint32_t)x + S.s, 420) * 3 + wave((uint32_t)x + S.s, 1130) * 2) / 256;
    };
    const int cells = (w + 3) / 4 < 200 ? (w + 3) / 4 : 200;
    const auto crest = [&](int x) { return ridge + wave((uint32_t)x + farS, 260) * 3 / 256; };
    // The three lines of the hill, every four pixels: how far up the slope
    // starts, and the skyline and the shoulder about their own rows. They only
    // change when the hill moves, about six times a second, so they are kept.
    if (S.lineS != S.s || S.lineW != w || S.lineH != yBot || S.lineB != base) {
        S.lineS = S.s; S.lineW = (int16_t)w; S.lineH = (int16_t)yBot; S.lineB = (int16_t)base;
        for (int c = 0; c < cells; c++) {
            S.line[0][c] = (uint8_t)(yBot - ground(c * 4 + 2));
            S.line[1][c] = (uint8_t)(crest(c * 4) - ridge + 8);
            S.line[2][c] = (uint8_t)(wave((uint32_t)c * 4 + midS, 300) * 6 / 256 + 8);
        }
    }
    int16_t top[200]; int hi = 0;                      // where it starts, every four pixels
    for (int c = 0; c < cells; c++) { const int g = yBot - S.line[0][c]; top[c] = (int16_t)g; if (g > hi) hi = g; }

    // ---- the middle of the hill --------------------------------------------------
    static const uint8_t SNOWC[8] = { C8(7,7,3), C8(6,7,3), C8(5,6,3), C8(4,5,3), C8(3,4,3), C8(2,3,3), C8(2,3,2), C8(1,2,2) };
    uint32_t s1[4][8], s2[4][8];                                  // strips to copy down each column: [the row it starts on & 3][how far down]
    const auto mids = [&](int y) -> uint32_t {
        const int L = 2 * 16 + (y - ridge + 3) * 3 * 16 / (yBot - ridge);
        const uint32_t v = dith(y, SNOWC[L >> 4], SNOWC[(L >> 4) + 1], L & 15);
        return day16 ? mixW(v, rep4(C8(7,5,3)), dMask(y + 1, day16 * 7 / 16 - (y - ridge) * 8 / (yBot - ridge))) : v;
    };
    for (int y = ridge + 4; y < hi; y++) if (pen.row(y)) pen.fill(0, w, mids(y));
    for (int j = 0; j < 4; j++)
        for (int d = 0; d < 8; d++) {
            s1[j][d] = d < 2 ? rep4(SNOWC[1]) : dith(j + d, SNOWC[2], SNOWC[3], 1);
            s2[j][d] = d < 1 ? dith(j + d, SNOWC[3], SNOWC[5], 9) : dith(j + d, SNOWC[1], SNOWC[3], (d - 1) * 4);
        }
    {
        for (int c = 0; c < cells; c++) { const int y = ridge - 8 + S.line[1][c]; pen.column(c * 4, y, s1[y & 3], 8, ridge + 4 - y); }
        for (int c = 0; c < cells; c++) {                         // the shoulder below, lit along its top
            const int y = line2 - 8 + S.line[2][c];
            pen.column(c * 4, y - 1, s2[(y - 1) & 3], 8, 6);
        }
    }
    uint8_t farP[8] = { 0, C8(0,1,1), C8(0,2,1), C8(1,3,1), C8(3,4,3), C8(5,6,3), C8(1,3,1), C8(1,3,1) };
    if (S.bank > 100) farP[6] = C8(4,5,3);
    if (S.bank > 170) farP[7] = C8(5,6,3);
    const int lx = (int)(S.lodge - farS);
    // ---- the wood along the skyline, and the lodge ----------------------------------
    for (uint32_t i = farS / 15; i <= (farS + w) / 15 + 1; i++) {
        const uint32_t h = hh(i * 3 + 7);
        if ((hh(i >> 3) & 3) == 0 || (h & 7) == 0) continue;
        const int x = (int)(i * 15 + (h >> 9 & 7) - farS);
        if (x > lx - 27 && x < lx + 27) continue;
        if (h & 0x300) hillArt(pen, HILL_PINE_E, x - 4, crest(x) + 2 - 13, 14, farP);
        else           hillArt(pen, HILL_PINE_D, x - 7, crest(x) + 4 - 21, 22, farP);
    }
    if (lx > -40 && lx < w + 40) {
        const int ly = crest(lx) + 2;
        static const uint8_t LP[8] = { 0, C8(1,0,0), C8(2,1,0), C8(4,2,0), C8(4,5,3), C8(6,7,3), C8(7,5,0), C8(3,3,1) };
        for (int k = 0; k < 9; k++) {                             // its light on the snow
            const int hw = 26 - k * k / 5;
            pen.wash(lx - hw, ly + k, 2 * hw, C8(6,5,2), 10 - k);
            pen.wash(lx - hw * 2 / 3, ly + k, hw * 4 / 3, C8(7,6,2), 256 + 8 - k);
        }
        hillArt(pen, HILL_LODGE, lx - 20, ly - 28, 28, LP);
        // Five windows. Each keeps its own hours, one or two flicker by a fire,
        // and one that has been knocked at stays lit.
        static const int8_t WXY[5][2] = { { -16, -7 }, { -8, -7 }, { 1, -7 }, { -9, -16 }, { 1, -16 } };
        static const uint8_t GLOW[4] = { C8(1,0,1), C8(5,2,0), C8(7,4,0), C8(7,6,1) };
        for (int i = 0; i < 5; i++) {
            const uint32_t h = hh(i + 3);
            int b = i < (int)lodgeKnocks() ? 3
                  : (hh(bt / 21000u + i * 7u) % 100u) < 22u ? 0
                  : (h & 3) == 0 ? 2 + (((bt / 140u) * 7 >> 2) & 1)
                  : 1 + (isin256((uint16_t)(bt * (2 + (h & 3)) + h)) + 256) / 220;
            t.fillRect(lx + WXY[i][0], ly + WXY[i][1], 3, 3, c16(GLOW[b]));
        }
        for (int i = 0; i < 4; i++) {           // smoke, leaning with the wind
            const int ag = (int)((bt / 125u + i * 8u) & 31);
            const int x = lx + 10 + (isin256((uint16_t)(ag * 2600)) * 2 + wind * ag / 6) / 256 + ag / 8, y = ly - 30 - ag * 5 / 8;
            for (int k = 0; k < 2 + ag / 12; k++) pen.wash(x, y + k, 2 + ag / 8, C8(5,5,3), 13 - ag / 3);
        }
        publishLodge(lx, ly, now);
    }

    // ---- the run --------------------------------------------------------------------
    // People a long way off, coming down in turns, each leaving a line behind.
    for (int k = 0; k < 3; k++) {
        const uint32_t run = 15000u + k * 3700u, at = bt + k * 6100u, h = hh(at / run * 5 + k);
        const int len = (yBot - 24 - ridge) * 2, n = (int)(at % run) / 105;       // steps down so far
        if (n - 30 > len) continue;
        const int bx = (int)((h >> 6) % (uint32_t)w) - (int)(at % run * 3 / 1000);
        int px = 0, py = 0;
        for (int j = n > 30 ? n - 30 : 0; j <= n && j <= len; j++) {
            const int z = (j + (int)(h & 31)) % 36;                              // there and back again
            px = bx + (z < 18 ? z : 36 - z) + j / 5; py = ridge + 3 + j / 2;
            if (pen.row(py)) pen.dot(px, C8(3,4,3));
        }
        if (n > len) continue;
        static const uint8_t JK[4] = { C8(7,1,0), C8(7,5,0), C8(6,1,2), C8(0,5,2) };
        t.fillRect(px, py - 3, 2, 2, c16(JK[h >> 3 & 3]));
        t.fillRect(px, py - 1, 2, 2, c16(C8(1,1,1)));
    }

    // the lamps down the run, each with its pool of light, and the wood below them
    for (uint32_t i = midS / 96 - 1; i <= (midS + w) / 96 + 1; i++) {
        const int x = (int)(i * 96 + 40 - midS), y = line2 - 6;
        for (int k = -3; k < 7; k++) {
            const int hw = 17 - (k * k) / 3, a = k < 0 ? -k : k;
            pen.wash(x - hw, y + k, 2 * hw, C8(6,6,2), 9 - a);
            pen.wash(x - hw / 2, y + k, hw, C8(7,7,2), 256 + 11 - 2 * a);
        }
        static const HillBox LAMP[] = { { 0, -17, 1, 18, 0 }, { -3, -18, 7, 1, 0 }, { -3, -17, 2, 2, 1 }, { 2, -17, 2, 2, 1 } };
        static const uint8_t LC[2] = { C8(1,1,1), C8(7,7,2) };
        hillBoxes(t, x, y, BOXES(LAMP), LC, STILL);
    }
    for (uint32_t i = midS / 21 - 1; i <= (midS + w) / 21 + 1; i++) {
        const uint32_t h = hh(i * 5 + 77);
        if ((hh((i >> 2) + 900) & 3) < 2 || (h & 7) == 0) continue;
        const int x = (int)(i * 21 + (h >> 9 & 7) - midS), y = line2 + 2 + (int)(h >> 13 & 7);
        hillArt(pen, HILL_PINE_D, x - 7, y - 21, 22, farP);
    }
    if (storm > 4)                                                // a storm comes between here and there
        for (int y = ridge - 44; y < line2 + 24; y++)
            pen.wash(0, y, w, C8(4,5,3), 256 + storm - 4 - (y < ridge - 8 ? (ridge - 8 - y) / 3 : y < line2 ? 0 : (y - line2) / 3));

    // ---- the slope ------------------------------------------------------------------
    uint32_t v[4][16];                                            // the same again: a strip for each row it may start on
    for (int d = 0; d < 16; d++) {
        const int L = d < 2 ? d * 8 : 16 + ((d < 12 ? d : 12) - 2) * 7;    // the last four rows alike
        for (int j = 0; j < 4; j++) {
            v[j][d] = dith(j + d, SNOWC[L >> 4], SNOWC[(L >> 4) + 1], L & 15);
            if (day16) v[j][d] = mixW(v[j][d], rep4(C8(7,6,3)), dMask(j + d + 1, day16 / 2 - d * 2 / 3));
        }
    }
    // A column goes down as far as the lowest start so far to its left; past that
    // the snow is all one pattern, and whole rows of it are far cheaper.
    int m = 0;
    for (int c = 0; c < cells; c++) {
        if (top[c] > m) m = top[c];
        pen.column(c * 4, top[c], v[top[c] & 3], 16, (m + 16 < yEnd ? m + 16 : yEnd) - top[c]);
    }
    for (int y = top[0] + 16, c = 0; y < yEnd; y++) {
        while (c < cells && top[c] + 16 <= y) c++;
        if (pen.row(y)) pen.fill(0, c * 4, v[y & 3][12]);
    }
    // Ski tracks, wherever somebody has been. They change before anything is
    // drawn: a board that draws in two bands must find the same ones twice.
    if (step) {
        if (now - S.trackAt >= 110u - (uint32_t)wx / 4) { S.trackAt = now; for (uint8_t& a : S.track) if (a) a--; }   // new snow fills them in
        S.track[(((S.s + w) >> 3) + 1) & 127] = 0;                // nobody has been on what is still to come
        for (const Rider& r : s_rid)
            if (r.live && !r.crashAt && r.air < 2.0f && r.x >= 0.0f && r.x < (float)w) S.track[((S.s + (uint32_t)r.x) >> 3) & 127] = 255;
    }
    for (uint32_t c = S.s >> 3; c <= (S.s + w) >> 3; c++) {
        const int a = S.track[c & 127];
        if (!a) continue;
        const int x = (int)(c * 8 - S.s), at = (x + 4) >> 2, y = top[at < 0 ? 0 : at < cells ? at : cells - 1];
        pen.wash(x, y + 4, 8, C8(2,3,3), a / 16 + 1); pen.wash(x, y + 8, 8, C8(2,3,3), a / 16 + 1);
    }

    // rocks, stumps and jumps
    static const uint8_t RP[8] = { 0, C8(1,1,1), C8(2,2,1), C8(3,3,1), C8(4,5,3), C8(6,7,3) };
    static const uint8_t TP[8] = { 0, C8(1,0,0), C8(2,1,0), C8(4,2,0), C8(4,5,3), C8(6,7,3) };
    static const uint8_t JP[8] = { 0, C8(1,2,2), C8(2,3,2), C8(3,4,3), C8(5,6,3), C8(7,7,3) };
    int rampX[14], ramps = 0;
    const int ix = (int)(S.igloo - S.s);
    for (uint32_t i = S.s / 74 - 1; i <= (S.s + w) / 74 + 1; i++) {
        const uint32_t h = hh(i * 7 + 31);
        const int x = (int)(i * 74 + (h >> 9 & 31) - S.s);
        if (x > ix - 28 && x < ix + 28) continue;
        const int y = ground(x) + 2;
        if ((h & 3) == 0)      hillArt(pen, HILL_ROCK, x - 7, y - 7, 8, RP);
        else if ((h & 3) == 1) hillArt(pen, HILL_STUMP, x - 4, y - 6, 7, TP);
        else {
            hillArt(pen, HILL_RAMP, x - 7, y - 12, 13, JP);
            if (ramps < 14) rampX[ramps++] = x + 5;
        }
    }
    // The igloo. Two eyes in the door until somebody has been in for dinner.
    if (ix > -30 && ix < w + 30) {
        static const uint8_t IP[8] = { 0, C8(1,1,1), C8(3,4,2), C8(4,5,3), C8(5,6,3), C8(7,7,3) };
        const int gy = ground(ix) + 2;
        hillArt(pen, HILL_IGLOO, ix - 13, gy - 13, 14, IP);
        if (!Squachy::meatyUnlocked()) {
            const int open = s_iglooKnocks > 2 ? 2 : s_iglooKnocks;    // wider with every knock
            for (int e = 0; e < 2; e++) {
                const int ex = ix - 6 + e * 4, ey = gy - 4 - open;
                if ((now % 3700u) < 160 && !open) { t.fillRect(ex, ey + 1, 3, 1, (uint16_t)0xFFFF); continue; }
                t.fillRect(ex, ey, 3, 2 + open, (uint16_t)0xFFFF);
                t.fillRect(ex + 1, ey + 1, 1, 1, (uint16_t)0x0000);
            }
        }
        s_iglooHitX = ix; s_iglooHitY = gy; s_iglooAt = now;
    }
    // ---- the trees ------------------------------------------------------------------
    // Each carries its own load of snow, so they whiten one by one,
    // and now and then one lets go of the lot.
    if (step && S.bank > 130 && now - S.dumpAt > 24000u) { S.dumpAt = now; S.dump = (S.s + w / 8 + (uint32_t)random(0, w * 3 / 4)) / 58; }
    for (uint32_t i = S.s / 58 - 1; i <= (S.s + w) / 58 + 1; i++) {
        const uint32_t h = hh(i * 11 + 5);
        const int k = (int)(h & 7), x = (int)(i * 58 + (h >> 9 & 31) - S.s);
        if (k == 7 || x < -23 || x > w + 23 || (x > ix - 30 && x < ix + 30)) continue;
        uint8_t P[8] = { 0, C8(0,1,1), C8(0,2,1), C8(1,3,1), C8(3,4,3), C8(6,7,3), C8(1,3,1), C8(1,3,1) };
        const uint32_t since = now - S.dumpAt;
        const bool shed = i == S.dump && S.dumpAt && since < 24000u;   // bare, then loading up again
        const int full = S.bank + (int)(h >> 16 & 127) - 64, load = shed ? full * (int)(since >> 5) / 750 : full;
        if (load > 90)  P[6] = C8(5,6,3);
        if (load > 170) P[7] = C8(6,7,3);
        const int y = ground(x) + 3;
        for (int j = 0; j < 4; j++) pen.wash(x - 6 + j * 4, y - 2 + j, 22 + (k < 5 ? 8 : 0) - j * 2, C8(2,3,3), 9);
        const int tall = k < 2 ? 68 : k < 5 ? 54 : 40;
        if (k < 2)      hillArt(pen, HILL_PINE_A, x - 22, y - 67, 68, P);
        else if (k < 5) hillArt(pen, HILL_PINE_B, x - 18, y - 53, 54, P);
        else            hillArt(pen, HILL_PINE_C, x - 13, y - 39, 40, P);
        if (shed && since < 900u)                                 // the snow coming down off it
            for (int j = 0; j < 9; j++) {
                const uint32_t q = hh(j + i);
                const int fy = y - tall * (3 + (int)(q & 7)) / 12 + (int)(since * since / 9000u);
                if (fy < y) t.fillRect(x - tall / 5 + (int)(q >> 8) % (tall * 2 / 5), fy, 2 + (q >> 20 & 1), 2, c16(C8(6,7,3)));
            }
    }
    if (step) {
        // Out of sight by enough that a tree it kept away cannot show an edge.
        if (ix < -60) { S.igloo = S.s + w + 60 + (uint32_t)random(0, 140); s_iglooKnocks = 0; }
        if (lx < -44) { S.lodge = farS + w + 40 + (uint32_t)random(0, 50); s_lodgeKnocks = 0; }
    }

    const float ds = (float)dt / 16.0f;
    const auto& groundAt = ground;

    // ---- the riders --------------------------------------------------
    if (step) {
        for (uint8_t k = 0; k < RIDER_N; k++) {
            Rider& r = s_rid[k];
            if (!r.live) {
                if (now >= r.next) {
                    r.live = true; r.x = -26.0f; r.air = 0.0f; r.vy = 0.0f; r.trick = 0;
                    r.crashAt = 0; r.say = nullptr; r.sayTil = 0;
                    // Re-rolled on every run, so the mix keeps changing
                    // instead of the same one always being the boarder.
                    r.kind = (uint8_t)((random(0, 100) < 40) ? 1 : 0);
                    r.var  = (uint8_t)random(0, 3);
                }
                continue;
            }
            // A board runs a shade slower than skis, and each rider has
            // his own pace on top of that. It is a small thing and it is
            // the whole difference between three riders and one rider
            // drawn three times.
            // Down in the snow: he does not move at all, which is the
            // point of it. The bubble comes up once the tumble is over.
            if (r.crashAt) {
                const uint32_t ca = now - r.crashAt;
                if (ca > CRASH_TUMBLE && !r.say) {
                    r.say    = CRASH_SAY[random(0, 8)];
                    r.sayTil = now + CRASH_HOLD - CRASH_TUMBLE + 200u;
                }
                if (ca > CRASH_TUMBLE + CRASH_HOLD) { r.crashAt = 0; r.say = nullptr; }
                continue;                       // no movement, no jumps, no carving
            }
            const float wasX = r.x;             // for the crossing test below
            r.x += ((r.kind ? 0.70f : 0.82f) + (float)k * 0.06f) * ds;
            if (r.air > 0.0f || r.vy != 0.0f) {
                r.vy  += 0.105f * ds;
                r.air -= r.vy * ds;
                // A spin or a flip advances through its four frames while
                // he is off the ground.
                if (r.trick >= 3) r.trick = (uint8_t)(3 + (((int)(r.air) / 7) & 3));
                if (r.air <= 0.0f) {
                    // Touchdown. One landing in four goes wrong, and the
                    // harder the trick the likelier that is -- a spin has
                    // him facing the wrong way when the snow arrives.
                    const long odds = (r.trick >= 3) ? 34 : 20;
                    r.air = 0.0f; r.vy = 0.0f;
                    if (random(0, 100) < odds) {
                        r.crashAt = now;
                        r.say = nullptr;
                        s_birdAt = now;                 // the birds go again
                        s_birdX  = r.x;
                        s_birdY  = (float)(groundAt((int)r.x) - 26);
                    }
                    r.trick = 0;
                }
            } else {
                for (int i = 0; i < ramps; i++) {
                    // A CROSSING test, not a proximity one. The ramp moves
                    // left while he moves right, so they close at about
                    // 3px a frame at 22fps -- and on a long frame, where
                    // ds is clamped at 12.5, at fourteen. A +/-3px window
                    // gets stepped clean over and the jump silently never
                    // happens, which is exactly what it was doing.
                    const float px = (float)rampX[i];
                    if (wasX <= px + 2.0f && r.x >= px) {
                        // Big launch, light gravity: eight frames of air
                        // is not long enough to read a trick at all.
                        r.vy = -3.4f; r.air = 0.1f;
                        r.trick = (uint8_t)random(1, 4);   // grab, method or spin
                        s_birdAt = now;                    // startles the birds
                        s_birdX  = r.x;
                        s_birdY  = (float)(groundAt((int)r.x) - 30);
                        break;
                    }
                }
            }
            if (r.x > (float)w + 28.0f) {
                r.live = false;
                r.next = now + (uint32_t)random(5000, 15000);
                if (s_chaseTgt == (int8_t)k) s_chaseTgt = -1;   // he got away
            }
        }
    }

    // ---- the chase ---------------------------------------------------
    if (step) {
        const uint32_t age = now - s_cAt;
        switch (s_cSt) {
            case ChaseSt::NONE: {
                // Dawn keeps him off the hill entirely.
                // Pick a rider who has only just come over the edge: he sets off
                // 74 behind, which must still be off the screen, or he would
                // be there from one frame to the next.
                int8_t pick = -1;
                if (now >= s_cNext && dawn < 40) {
                    for (uint8_t k = 0; k < RIDER_N; k++)
                        if (s_rid[k].live && s_rid[k].x > 16.0f && s_rid[k].x < 48.0f
                            && (pick < 0 || s_rid[k].x > s_rid[pick].x)) pick = (int8_t)k;
                }
                if (pick >= 0) {
                    s_chaseTgt = pick;
                    const long r = random(0, 100);
                    // Most of the time the skier gets away. The eat is the
                    // rare one, which is the only thing that makes it land.
                    s_cEnd = (r < 30) ? ChaseEnd::GIVEUP
                           : (r < 48) ? ChaseEnd::WINDED
                           : (r < 66) ? ChaseEnd::TRIP
                           : (r < 84) ? ChaseEnd::BEATEN
                                      : ChaseEnd::EAT;
                    s_cSt = ChaseSt::RUN; s_cAt = now; s_yX = s_rid[pick].x - 74.0f;
                    // He announces himself; the skier answers a beat
                    // later, from the RUN case below.
                    s_sayYetTxt = YETI_TAUNT[random(0, 6)];
                    s_sayYetTil = now + 2200u;
                    s_sayNextAt = now + 1100u;
                }
                break;
            }
            case ChaseSt::RUN: {
                if (s_chaseTgt < 0) { s_cSt = ChaseSt::LEAVE; s_cAt = now; break; }
                Rider& tg = s_rid[s_chaseTgt];
                // They trade lines the whole way down, alternating, so it
                // reads as an argument rather than as two monologues.
                if (due(now, s_sayNextAt)) {
                    if ((s_sayNextAt & 1u) != 0u) {
                        s_saySkiTxt = SKI_TAUNT[random(0, 6)];  s_saySkiTil = now + 1500u;
                    } else {
                        s_sayYetTxt = YETI_TAUNT[random(0, 6)]; s_sayYetTil = now + 1500u;
                    }
                    s_sayNextAt = now + (uint32_t)random(1300, 2100);
                }
                // A yeti who is going to lose runs slower the whole way,
                // rather than teleporting to a decision at the last frame.
                const bool fast = (s_cEnd == ChaseEnd::EAT || s_cEnd == ChaseEnd::TRIP
                                   || s_cEnd == ChaseEnd::BEATEN);
                s_yX += (fast ? 1.05f : 0.66f) * ds;
                if (s_cEnd == ChaseEnd::WINDED && age > 2600u) { s_cSt = ChaseSt::RESOLVE; s_cAt = now; }
                else if (!tg.live || s_yX > (float)w + 34.0f) { s_cSt = ChaseSt::LEAVE; s_cAt = now; }
                else if (fast && s_yX > tg.x - 13.0f) {
                    // ...but not while he is behind Squachy.
                    //
                    // The catch is the payoff of the whole chase, and it is
                    // one beat long. Squachy is the widest opaque thing on
                    // this screen and he is drawn after the background, so a
                    // catch that lands in his x range happens entirely out of
                    // sight -- the yeti goes in one side and comes out the
                    // other holding somebody, with nothing in between.
                    //
                    // Deferring rather than cancelling: the condition above
                    // stays true, so the moment he clears Squachy it fires on
                    // the very next frame. He keeps closing in the meantime,
                    // which reads as him hanging on rather than as a pause.
                    // If the rider makes it off screen first the chase ends
                    // the way it always did, one branch up.
                    int sqCx = 0, sqHalf = 0, sqTop = 0, sqBot = 0;
                    const bool behindHim =
                        Squachy::lastFootprint(sqCx, sqHalf, sqTop, sqBot) &&
                        s_yX > (float)(sqCx - sqHalf - 34) &&
                        s_yX < (float)(sqCx + sqHalf);
                    if (!behindHim) {
                        if (s_cEnd == ChaseEnd::EAT) {
                            tg.live = false;
                            tg.next = now + (uint32_t)random(9000, 20000);
                            s_eatAt = now;
                        }
                        s_cSt = ChaseSt::RESOLVE; s_cAt = now;
                    }
                }
                break;
            }
            case ChaseSt::RESOLVE:
                if (age < 60u) {
                    // The punchline, and who gets it, depends on how it
                    // went. The loser generally says less.
                    switch (s_cEnd) {
                        case ChaseEnd::WINDED:
                            s_sayYetTxt = SAY_WINDED[random(0, 2)]; s_sayYetTil = now + 1800u;
                            s_saySkiTxt = nullptr; break;
                        case ChaseEnd::TRIP:
                            s_sayYetTxt = "OOF"; s_sayYetTil = now + 1500u;
                            s_saySkiTxt = "HA";  s_saySkiTil = now + 1500u; break;
                        case ChaseEnd::BEATEN:
                            s_saySkiTxt = SAY_BEATEN[random(0, 2)]; s_saySkiTil = now + 1600u;
                            s_sayYetTxt = "ow";  s_sayYetTil = now + 1600u; break;
                        case ChaseEnd::EAT:
                            // Just the grab here. The rest of it is timed
                            // against the sequence, below.
                            s_saySkiTxt = "urk"; s_saySkiTil = now + 600u;
                            s_sayYetTxt = nullptr; break;
                        default:
                            s_sayYetTxt = SAY_GIVEUP[random(0, 2)]; s_sayYetTil = now + 1600u;
                            s_saySkiTxt = nullptr; break;
                    }
                }
                // The inspection has its own two beats to speak on, so it
                // does not get everything said at the top like the others.
                if (s_cEnd == ChaseEnd::EAT) {
                    if (age >= EAT_RAISE && age < EAT_RAISE + 70u) {
                        s_sayYetTxt = EAT_LOOK_Y[random(0, 4)]; s_sayYetTil = now + 1000u;
                        s_saySkiTxt = EAT_LOOK_S[random(0, 4)]; s_saySkiTil = now + 1000u;
                    } else if (age >= EAT_TURN && age < EAT_TURN + 70u) {
                        s_sayYetTxt = EAT_BITE_Y[random(0, 4)]; s_sayYetTil = now + 1300u;
                        s_saySkiTxt = EAT_BITE_S[random(0, 4)]; s_saySkiTil = now + 800u;
                    }
                }
                if (s_cEnd == ChaseEnd::BEATEN && age < 900u) s_yX -= 0.9f * ds;   // knocked back
                if (age > (s_cEnd == ChaseEnd::EAT ? EAT_TOTAL : 1900u)) { s_cSt = ChaseSt::LEAVE; s_cAt = now; }
                break;
            case ChaseSt::LEAVE:
                s_yX -= 1.5f * ds;
                if (s_yX < -50.0f) {
                    s_cSt = ChaseSt::NONE; s_chaseTgt = -1;
                    s_cNext = now + (uint32_t)random(16000, 34000);
                }
                break;
        }
    }
    // Drawn only now that the chase has made up its mind: a catch takes the rider
    // off the hill, and a board that draws in two bands must agree on when.
    for (uint8_t k = 0; k < RIDER_N; k++) {
        const Rider& r = s_rid[k];
        if (!r.live) continue;
        const int sx = (int)r.x;
        if (sx < -28 || sx > w + 28) continue;
        const int gy = groundAt(sx) - (int)r.air;
        if (r.crashAt) { hillWreck(t, sx, groundAt(sx), now - r.crashAt, r.kind, r.var); continue; }
        const int cs = isin256((uint16_t)(sx * 626 + k * 17732)), carve = cs > 0 ? 1 : -1;
        // Powder first, so it comes off from BEHIND him rather than
        // spraying over his own boots.
        if (r.air < 1.0f) hillSpray(t, sx, groundAt(sx), carve, cs * carve, now);
        hillRider(t, sx, gy, carve, r.trick, r.kind, r.var);
    }
    if (s_cSt != ChaseSt::NONE) {
        const int yx = (int)s_yX;
        if (yx > -34 && yx < w + 34) {
            YPose p = YPose::RUN;
            if (s_cSt == ChaseSt::RESOLVE || (s_cSt == ChaseSt::LEAVE && now - s_cAt < 400u)) {
                p = (s_cEnd == ChaseEnd::EAT)    ? YPose::EAT
                  : (s_cEnd == ChaseEnd::TRIP)   ? YPose::DOWN
                  : (s_cEnd == ChaseEnd::BEATEN) ? YPose::RECOIL
                  : (s_cEnd == ChaseEnd::WINDED) ? YPose::WINDED : YPose::RUN;
            }
            if (p == YPose::EAT) {
                // s_eatAt, not s_cAt: this pose survives the RESOLVE ->
                // LEAVE hand-over, and s_cAt restarts there.
                const uint32_t age = now - s_eatAt;
                const int bulge = (age < EAT_GULP) ? 0
                                : (age < EAT_PAT)  ? (int)(3 + (age - EAT_GULP) / 140u) : 5;
                // Where his hands are through the sequence: down at the
                // snow for the grab, up at eye level and out in front for
                // the look, then back in toward the mouth to feed him in.
                int hdx = 4, hdy = 24;
                if (age < EAT_GRAB) { hdx = 2; hdy = 24; }
                else if (age < EAT_RAISE) {
                    const uint32_t d = age - EAT_GRAB, span = EAT_RAISE - EAT_GRAB;
                    hdy = 24 - (int)(d * 16u / span);
                    hdx = 2  + (int)(d *  8u / span);
                } else if (age < EAT_TURN) { hdx = 10; hdy = 8; }
                else if (age < EAT_CHOMP) {
                    const uint32_t d = age - EAT_TURN, span = EAT_CHOMP - EAT_TURN;
                    hdx = 10 - (int)(d * 9u / span);
                    hdy = 8  - (int)(d * 6u / span);
                } else { hdx = 1; hdy = 2; }
                // The mouth stays SHUT until he has made his mind up. Using
                // the EAT pose the whole way through had him examining the
                // rider with his jaw already hanging open, which gives the
                // ending away and wastes the pause.
                const YPose face = (age < EAT_TURN) ? YPose::RUN
                                 : ((age < EAT_GULP) ? YPose::EAT : YPose::RUN);
                const bool hold = (age < EAT_CHOMP);
                // A slight lean in while he is looking. Curiosity, and it
                // stops the held beat being completely static.
                snowYeti(t, yx, groundAt(yx), now, face, bulge, hold, hdx, hdy);
                const uint8_t vk = (s_chaseTgt >= 0) ? s_rid[s_chaseTgt].kind : 0;
                const uint8_t vv = (s_chaseTgt >= 0) ? s_rid[s_chaseTgt].var  : 0;
                hillCaught(t, yx, groundAt(yx), age, now, vk, vv);
                if (age >= EAT_GULP) {
                    // A hand on the belly. One rectangle, and it lands.
                    const int py = groundAt(yx) - 26 + isin256((uint16_t)(now * 95)) * 2 / 256;
                    t.fillRect(yx - 3, py, 8, 4, (uint16_t)0xEF7E);
                }
            } else {
                snowYeti(t, yx, groundAt(yx), now, p);
            }
            // The skier turns and swings for himself.
            if (p == YPose::RECOIL && s_chaseTgt >= 0 && s_rid[s_chaseTgt].live) {
                const int sx = (int)s_rid[s_chaseTgt].x;
                t.drawLine(sx + 4, groundAt(sx) - 22, yx - 8, groundAt(yx) - 30,
                           (uint16_t)0x3A09);
            }
        }
    }

    // ---- what they are shouting at each other ------------------------
    // After both of them, so a bubble is never behind a body -- and
    // before the wildlife, which runs in front.
    // Crash bubbles first: they belong to a specific rider rather than to
    // the chase, and one of them can be up while a chase is running
    // somewhere else on the hill.
    for (uint8_t k = 0; k < RIDER_N; k++) {
        const Rider& r = s_rid[k];
        if (!r.live || !r.say || now >= r.sayTil) continue;
        const int sx = (int)r.x;
        if (sx > 8 && sx < w - 8) snowSay(t, sx, groundAt(sx) - 22, r.say);
    }
    // During the eat the rider is in the yeti's HANDS, so his bubble
    // cannot come from where he was standing -- and he is not live any
    // more either, which is what used to silence him entirely for the
    // one sequence where he has the best lines.
    const bool eating = (s_cSt == ChaseSt::RESOLVE && s_cEnd == ChaseEnd::EAT);
    if (s_saySkiTxt && now < s_saySkiTil) {
        int sx = -100, sy = 0;
        if (eating) { sx = (int)s_yX + 20; sy = groundAt((int)s_yX) - 62; }
        else if (s_chaseTgt >= 0 && s_rid[s_chaseTgt].live) {
            sx = (int)s_rid[s_chaseTgt].x; sy = groundAt(sx) - 34;
        }
        if (sx > 10 && sx < w - 10) snowSay(t, sx, sy, s_saySkiTxt);
    }
    if (s_sayYetTxt && now < s_sayYetTil && s_cSt != ChaseSt::NONE) {
        const int yx = (int)s_yX;
        // Pushed left and up during the eat so the two bubbles do not
        // land on top of each other while they are both at the yeti.
        const int bx = eating ? yx - 18 : yx;
        const int by = groundAt(yx) - (eating ? 78 : 56);
        if (bx > 10 && bx < w - 10) snowSay(t, bx, by, s_sayYetTxt);
    }

    // ---- wildlife ----------------------------------------------------
    if (step) {
        // The dog runs with the skier if he is close, otherwise trots.
        bool alongside = false;
        for (uint8_t k = 0; k < RIDER_N; k++)
            if (s_rid[k].live && fabsf(s_rid[k].x - s_dogX) < 46.0f) alongside = true;
        s_dogX += (alongside ? 0.80f : 0.30f) * ds;
        if (s_dogX > (float)w + 34.0f) s_dogX = -34.0f - (float)random(0, 1500);
        // The hare wants nothing to do with any of this.
        s_hareX -= ((s_cSt != ChaseSt::NONE) ? 1.7f : 0.55f) * ds;
        if (s_hareX < -30.0f) s_hareX = (float)w + 30.0f + (float)random(0, 2200);
    }
    if (s_dogX > -24.0f && s_dogX < (float)w + 24.0f) {
        const int dx = (int)s_dogX, dy = groundAt(dx);
        const int8_t gait = (int8_t)(isin256((uint16_t)(now * 110)) * 2 / 256), part[3][2] = { { 0, 0 }, { 0, gait }, { 0, (int8_t)-gait } };
        static const HillBox DOG[] = { { -8, -10, 15, 7, 0 }, { 5, -15, 8, 7, 0 }, { 11, -16, 3, 4, 1 }, { 12, -11, 3, 2, 2 },   // body, head, ear, nose
                                       { -11, -13, 4, 5, 1 }, { -6, -4, 3, 4, 1 | P1 }, { 2, -4, 3, 4, 1 | P2 } };             // tail up, legs
        static const uint8_t DC[3] = { C8(5,3,0), C8(4,2,0), C8(1,0,0) };
        hillBoxes(t, dx, dy, BOXES(DOG), DC, part);
    }
    if (s_hareX > -22.0f && s_hareX < (float)w + 22.0f) {
        const int hx = (int)s_hareX;
        const int hop = abs(isin256((uint16_t)(now * 87))) * (s_cSt != ChaseSt::NONE ? 9 : 4) / 256;
        static const HillBox HARE[] = { { -5, -6, 10, 5, 0 }, { 4, -9, 5, 5, 0 }, { 6, -14, 2, 6, 0 }, { 3, -14, 2, 6, 0 },       // body, head, ears laid back
                                        { -6, -3, 3, 3, 0 }, { 7, -8, 2, 2, 1 } };                                              // scut, eye
        static const uint8_t HC[2] = { C8(7,7,3), C8(5,1,0) };
        hillBoxes(t, hx, groundAt(hx) - hop, BOXES(HARE), HC, STILL);
    }
    if (s_birdAt && now - s_birdAt < 2600u) {
        // Startled off a pine by the jump. They climb and scatter.
        const float ba = (float)(now - s_birdAt) / 2600.0f;
        for (uint8_t i = 0; i < 5; i++) {
            const int bx = (int)(s_birdX + ba * (28.0f + (float)i * 13.0f));
            const int by = (int)(s_birdY - ba * (30.0f + (float)i * 6.0f)
                                 + (float)(isin256((uint16_t)(now * 116 + i * 10430)) * 3 / 256));
            if (bx < -6 || bx > w + 6 || by < yStart) continue;
            const int8_t part[2][2] = { { 0, 0 }, { 0, (int8_t)((((now / 110) + i) & 1) ? -1 : 1) } };
            static const HillBox BIRD[] = { { -3, 0, 3, 1, 0 }, { 1, 0, 3, 1, 0 }, { -3, 0, 2, 1, P1 }, { 2, 0, 2, 1, P1 } };
            static const uint8_t BC = C8(1,2,2);
            hillBoxes(t, bx, by, BOXES(BIRD), &BC, part);
        }
    } else if (s_birdAt && now - s_birdAt >= 2600u) {
        if (step) s_birdAt = 0;
    }

    // ---- the snow ----------------------------------------------------------------------
    // Rows of flakes. A row remembers how hard it was snowing when it set out,
    // so a squall comes down from the top and nothing appears in mid air.
    static const uint8_t GAP[3] = { 46, 32, 24 }, CELL[3] = { 36, 20, 13 };
    const uint8_t dull = storm < 4 ? C8(5,6,3) : C8(7,7,3);
    for (int l = 2; l >= 0; l--) {
        const uint32_t g = GAP[l], f = S.fall[l], r0 = f / g, sz = CELL[l];
        const int n = w / (int)sz + 2, M = n * (int)sz;
        S.dens[l][(r0 + 1) & 63] = (uint8_t)(6 + wx / 5);
        for (uint32_t r = r0 - (uint32_t)(yEnd - yStart) / g - 1; r != r0 + 1; r++) {
            const uint32_t hr = hh(r * 3 + l), many = S.dens[l][r & 63];
            const int y = yStart + (int)(f - r * g) - 3 + (int)(hr & 3) * (l + 1);
            if (y < yStart || y >= yEnd || !(pen.row(y) || !l)) continue;
            int bl = (S.drift[l] + (isin256((uint16_t)(f * 260 + hr)) >> (6 + l / 2))) % M;
            if (bl < 0) bl += M;
            const int in = (n * (int)many + (int)(hr >> 8 & 63)) >> 6;  // this many in the row, each in its own stretch of it
            if (!in) continue;
            const int each = M / in;
            for (int k = 0; k < in; k++) {
                const uint32_t h = hh(hr + (uint32_t)k);
                int x = k * each + (int)((h >> 6 & 255) * (uint32_t)each >> 8) + bl;
                if (x >= M) x -= M;
                if (l == 0) { t.fillRect(x, y, 2, 2, (uint16_t)0xFFFF); continue; }
                pen.dot(x, l == 2 ? dull : C8(7,7,3));
                if (l == 1 && (storm > 7 || (h >> 20 & 1))) pen.dot(x + 1, C8(7,7,3));
            }
        }
    }
}
#undef BOXES
#undef HILL_PART
#undef C8
