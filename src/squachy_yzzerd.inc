// ---- YZZERD: the wizard -----------------------------------------------------
// A whole costume rather than a hat: a robe under a cloak that reaches the
// floor, sleeves that hang, a forked beard round his mouth, a tall hat gone
// soft at the top, and a staff as tall as he is with his magic in the end of
// it. It stands by itself; his arm is only there to look as if it doesn't.
//
// The magic is real. The equipment is old. Every nine seconds he casts: the
// staff comes up, the word that got him the hat climbs out of the circle he
// stands on, the staff comes down, and a wheel of light opens behind him.
// One time in four he spells it wrong, and something else happens (yzThink).
// Every six minutes the big spell asks for its next disk. There are nine.
//
// The orb is a picture tube and the staff is its aerial: for two minutes it
// shows the last thing that was caught. Red, with the wheel held up as a
// shield, while a catch has him startled; dark while he naps; and with police
// gear about there is no wizard here, officer, only somebody with a mop.
//
// It is drawn in five places, in the order drawBody() reaches them:
//   yzBack()           behind him: the wheel, the circle, the far runes
//   yzCloak()          behind him, once his aura is down: the cloak, the staff
//   yzRobe()           over the torso and legs, under the arms
//   yzBehindHead()     after the arms, before the head: sleeves
//   yzFront()          from drawOutfit(), last: beard, hat, what comes out of it
// What the clothes hide of him is not drawn at all (yzBare, Look::Pen::dressed).
//
// Everything is cut a row at a time out of a few edges and colours (yzRow),
// and nothing is painted twice. Everything that moves is a pure function of
// the clock, never a stepped position: drawBody() runs more than once a frame
// on a banded board. What moves at rest moves in whole pixels on a slow beat,
// because a row that has not changed is a row the panel is not sent.
//
// Colours are all on the 8-bit panel's ramp (R and G in steps of 36, B in
// steps of 85), so the boards show what the emulator does. Sizes are half
// units: 2 is one of his units, yzU() makes pixels of them.

constexpr uint16_t yz565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static const uint16_t YZ_ROBE   = yz565(109,  0, 170);
static const uint16_t YZ_SLEEVE = yz565(146, 36, 255);
static const uint16_t YZ_CLEAR  = yz565(0, 255, 85);      // what is there already (a green nothing of his is)
// His colours by number. The first eleven change: his magic, lighter, darker,
// what it shines on, that with a light under it, whatever is asked for, and
// the hat's.
enum YzInk : uint8_t { YI_GLOW, YI_HI, YI_LO, YI_GLASS, YI_LIT, YI_PAINT, YI_HAT, YI_HATDK, YI_TRIM, YI_BRIM, YI_SPARE,
                       YI_BLACK, YI_WHITE, YI_ROBE, YI_SLEEVE, YI_DARK, YI_GOLD, YI_LINING, YI_LINDK, YI_GREY, YI_SMOKE, YI_COLD, YI_WOOD, YI_WOODDK,
                       YI_RED, YI_REDDK, YI_PINK, YI_PINKDK, YI_BREAD, YI_BLUE, YI_NONE };

struct YzMagic {
    uint16_t ink[YI_SPARE];
    bool     asleep, cop, busy;   // busy: the circle is lit
    bool     bare, ghost;
    uint8_t  odd;                 // how this spell goes wrong, or 0
    uint8_t  turn;                // which wheel
    uint8_t  dial;                // striking the hour: one more than it has struck
    uint8_t  prop, disk;          // what has come out of his hat; which disk it is
    uint8_t  pic;                 // the orb has a picture: 1, or 2 while it has lost it
    uint8_t  line;                // something to say about it, or 0
    int      lift, push;          // the staff is up, and along, by this many pixels
    int      wave, wheel, perk;   // 0..256: along the floor; how far open; the hat is pleased
    int      wind;                // 0..256: what it blows about
    int      spell, after, propAt;// ms since the runes began to climb, since the staff came down, since the hat gave it up; or 0
    int      hop;                 // his hat is off his head by this many pixels
};
static YzMagic  s_yz;
static TFT_eSPI* s_yzT = nullptr;  // what he is being drawn on
static int      s_yzK = 281;       // pixels in 256 half units
static int      s_yzGround = 0;    // the row his soles stand on
static bool     s_yzBody = false;  // the rest of him is a wizard too, not just the hat (a mix)
static uint8_t  s_yzLine = 0;      // z.line, his own and not a guest's
static int8_t   s_yzWalk = 0;      // which way he is walking, or 0
static int16_t  s_yzMoon = 0;      // how much of an oval is in shadow, and from which side (yzRoundCut)
static uint16_t s_yzFur = 0;       // his own fur, for the ends of his arms
static int      s_yzHand[2];       // where his arms ended when the sleeves went on, before his head was drawn

static __attribute__((noinline)) int yzU(int half) { return half * s_yzK >> 8; }
static uint16_t yzInk(int i) {
    static const uint16_t PAL[20] = { TFT_BLACK, TFT_WHITE, YZ_ROBE, YZ_SLEEVE, yz565(73, 0, 85), yz565(255, 219, 0), yz565(182, 0, 85), yz565(109, 0, 85),
        yz565(182, 182, 170), yz565(146, 146, 170), yz565(73, 73, 85), yz565(182, 73, 0), yz565(109, 36, 0), yz565(219, 0, 0), yz565(146, 0, 0),
        yz565(255, 109, 170), yz565(219, 36, 170), yz565(255, 219, 170), yz565(0, 73, 170), YZ_CLEAR };
    return i < YI_SPARE ? s_yz.ink[i] : PAL[i - YI_BLACK];
}
static uint32_t yzHash(uint32_t v) {
    v *= 2654435761u; v ^= v >> 15; v *= 2246822519u; v ^= v >> 13;
    return v;
}
static inline int yzMin(int a, int b) { return a < b ? a : b; }
static inline int yzMax(int a, int b) { return a > b ? a : b; }

// A flat band across a limb, between two percentages of its length, with its
// own half-width at each end. No round ends: wideLine's made cuffs that read
// as doughnuts. (OVER 9000 and SHAMBLER wear it.)
static void yzAcross(TFT_eSPI& t, int x0, int y0, int x1, int y1, int u0, int u1,
                     int h0, int h1, uint16_t c) {
    const float dx = (float)(x1 - x0), dy = (float)(y1 - y0);
    float len = sqrtf(dx * dx + dy * dy); if (len < 1.0f) len = 1.0f;
    const float nx = -dy / len, ny = dx / len;
    const float ax = x0 + dx * u0 / 100.0f, ay = y0 + dy * u0 / 100.0f;
    const float bx = x0 + dx * u1 / 100.0f, by = y0 + dy * u1 / 100.0f;
    const int a0x = (int)(ax + nx * h0), a0y = (int)(ay + ny * h0), a1x = (int)(ax - nx * h0), a1y = (int)(ay - ny * h0);
    const int b0x = (int)(bx + nx * h1), b0y = (int)(by + ny * h1), b1x = (int)(bx - nx * h1), b1y = (int)(by - ny * h1);
    fillTri(t, a0x, a0y, a1x, a1y, b0x, b0y, c);
    fillTri(t, a1x, a1y, b0x, b0y, b1x, b1y, c);
}

// ---- cutting out ----------------------------------------------------------------
// This is most of what he costs, and what it costs is not the pixels but the
// calls: with a function for the row and one for each run in it a row took
// 6 us on the CYD. So a row is one loop with nothing called from it, the
// colours are the frame's own bytes, looked up once a shape, and it is
// compiled for speed where the rest of him is compiled for size.
#pragma GCC push_options
#pragma GCC optimize ("O2")
#define YZ_ONCE __attribute__((noinline, optimize("Os")))   // once a shape and not once a row: small will do
#if defined(ARDUINO_ARCH_ESP32)
typedef uint8_t YzCol;
static inline YzCol yzCol(uint16_t c) { return (uint8_t)((c & 0xE000) >> 8 | (c & 0x0700) >> 6 | (c & 0x0018) >> 3); }
#else
typedef uint16_t YzCol;
static inline YzCol yzCol(uint16_t c) { return c; }
#endif
#define YZ_HOLE yzCol(YZ_CLEAR)
struct YzPen {
    uint8_t* base = nullptr;                             // where row 0 is, if he is going on the frame itself
    int32_t  x0 = 0, x1 = 0, top = -32000, end = 32000, wide = 0;
    YzPen() {
#if defined(ARDUINO_ARCH_ESP32)
        if (g_frameSprite && s_yzT == static_cast<TFT_eSPI*>(g_frameSprite) && g_frameSprite->rowsUsable()) { base = g_frameSprite->rowsForWrite(top, end, x0, x1); wide = g_frameSprite->bufW(); }
#endif
    }
};
// Somewhere that is not the frame: the library's own line.
static void yzLine(int y, int a, int b, YzCol c) {
#if defined(ARDUINO_ARCH_ESP32)
    s_yzT->drawFastHLine(a, y, b - a, s_yzT->color8to16(c));
#else
    s_yzT->drawFastHLine(a, y, b - a, c);
#endif
}
// One row: from e[0] to e[1] in the first colour, on to e[2] in the next, and so
// on. An edge that falls short of the one before it is passed over. On its own,
// not inside the loop that calls it, so that all of it stays in registers, and
// two of one colour side by side are two runs: a jump costs three cycles, and
// putting them together took more of those than it saved.
static __attribute__((noinline)) void yzRow(const YzPen& pen, int y, const int* e, const YzCol* c, int n) {
    if (y < pen.top || y >= pen.end) return;
#if defined(ARDUINO_ARCH_ESP32)
    uint8_t* const row = pen.base ? pen.base + y * pen.wide : nullptr;
    const int x0 = pen.x0, x1 = pen.x1;
#endif
    const int* const last = e + n;
    int a = *e;
    do {
        const int b = *++e;
        const YzCol k = *c++;
        if (b <= a) continue;
        if (k != YZ_HOLE) {
#if defined(ARDUINO_ARCH_ESP32)
            if (row) { const int l = a < x0 ? x0 : a; run8(row + l, (b > x1 ? x1 : b) - l, k); }
            else
#endif
            yzLine(y, a, b, k);
        }
        a = b;
    } while (e != last);
}
// A whole shape, h rows from y. cut() says where row r changes colour, in e[1]
// to e[n - 1], and in e[0] which of the sets of eleven colours it is in. The
// line round it reaches as far as the rows above and below do, so it never
// breaks; a shape of eleven is in two halves and has one down the inside too.
enum : int { YZ_EDGES = 12 };
typedef void (*YzCut)(void* shape, int r, int* e);
static __attribute__((noinline)) void yzSweep(int y, int h, YzCut cut, void* shape, int n, const YzCol* col) {
    if (h < 1 || !DrawBand::has(y - 1, y + h + 1)) return;
    int buf[3][YZ_EDGES];
    int *was = buf[0], *now = buf[1], *nx = buf[2];
    cut(shape, 0, was); cut(shape, 0, now);
    const YzPen pen;
    const auto least = [&](int j) { return yzMin(now[j], yzMin(was[j], nx[j])) - 1; };
    const auto most  = [&](int j) { return yzMax(now[j], yzMax(was[j], nx[j])) + 1; };
    for (int r = -1; r <= h; r++) {
        cut(shape, yzMax(0, yzMin(r + 1, h - 1)), nx);
        const YzCol* c = col + 11 * now[0];
        YzCol line[11];
        if (n == 11) { now[5] = most(4); now[6] = least(7); }
        now[0] = least(1); now[n] = most(n - 1);
        if (r < 0 || r == h) {
            for (int j = 0; j < n; j++) line[j] = j && j < n - 1 && c[j] != YZ_HOLE && *c != YZ_HOLE ? (YzCol)TFT_BLACK : YZ_HOLE;
            c = line;
        } else OutlineTrace::mark(now[0], y + r, now[n] - now[0], 1);
        yzRow(pen, y + r, now, c, n);
        int* const old = was;
        was = now; now = nx; nx = old;
    }
}
static YZ_ONCE void yzBox(int x, int y, int w, int h, int ink) {
    const YzPen pen;
    const YzCol c = yzCol(yzInk(ink));
    const int e[2] = { x, x + w };
    for (; h > 0; h--) yzRow(pen, y++, e, &c, 1);
}
// A small thing made of boxes, about its middle.
struct YzBit { int8_t x0, y0, x1, y1; uint8_t ink; };
static YZ_ONCE void yzBits(int x, int y, const YzBit* b, int n) {
    for (; n > 0; n--, b++) {
        const int l = yzU(b->x0), u = yzU(b->y0);
        yzBox(x + l, y + u, yzU(b->x1) - l, yzU(b->y1) - u, b->ink);
    }
}

// Cloth: a short table down its height, the same on both sides, how far from
// the middle it starts and how far it reaches. in == 0 is one piece right
// across; past that it is two, and what is between them shows.
struct YzRow { int8_t y, in, out; };
struct YzDye {
    uint8_t main, shade, trim;
    int8_t  cut;           // sixteenths of the way out where the shade begins on the right (one piece),
                           // or where it ends on both sides (two). 0: none; below 0: only where it is two
    int8_t  edge;          // trim down the outer edge
    int8_t  from, to;      // trim across it, up from the bottom
    bool    open, up;      // no line along the inner edge, he is in front of it; loose at the top, not the bottom
};
// lean: how far the loose end is blown over, and flare: how much wider it is
// blown, in pixels. rows is where to stop short.
struct YzPiece { const YzRow* p; YzDye d; int x, n, first, h, edge, b0, b1, q, lean, flare, seg, y, to, in, out, inBy, outBy; };
static void yzClothCut(void* shape, int r, int* e) {
    YzPiece& s = *(YzPiece*)shape;
    while (r >= s.to && s.seg < s.n - 1) {
        const YzRow* const p = s.p + s.seg++;
        s.y = yzU(p[0].y) - s.first; s.to = yzU(p[1].y) - s.first;
        const int m = yzMax(1, s.to - s.y);
        s.in = p[0].in * s_yzK; s.out = p[0].out * s_yzK;
        s.inBy = (p[1].in * s_yzK - s.in) / m; s.outBy = (p[1].out * s_yzK - s.out) / m;
    }
    const YzDye& d = s.d;
    const int f = d.up ? s.h - r : r, w = (f * f * s.q) >> 16, c = s.x + (s.lean * w >> 8);
    const int out = ((s.out + s.outBy * (r - s.y)) >> 8) + (s.flare * w >> 8), in = yzMin(out, (s.in + s.inBy * (r - s.y)) >> 8);
    const int tr = yzMin(s.edge, out - yzMax(in, 0)), i = out - tr;
    e[1] = c - out; e[2] = c - i; e[9] = c + i + 1; e[10] = c + out + 1;
    if (in <= 0) {
        e[0] = r < s.b0 && r >= s.b1 ? 2 : 0;
        e[3] = e[4] = e[7] = c; e[8] = d.cut > 0 ? c + (i * d.cut >> 4) : e[9];
    } else {
        const int m = d.open ? s.x : c, a = in + ((i - in) * abs(d.cut) >> 4);
        e[0] = 1;
        e[3] = m - a + 1; e[4] = m - in + 1; e[7] = m + in; e[8] = m + a;
    }
}
static YZ_ONCE void yzCloth(int x, int y, const YzRow* p, int n, const YzDye& d, int lean = 0, int flare = 0, int rows = 999) {
    YzPiece s;
    memset(&s, 0, sizeof s);
    s.p = p; s.d = d; s.x = x; s.n = n; s.lean = lean; s.flare = flare;
    s.first = yzU(p->y);
    const int h = s.h = yzMin(yzU(p[n - 1].y) - s.first, rows);
    if (h < 1) return;
    s.q = (1 << 24) / (h * h);
    s.edge = d.edge ? yzMax(1, yzU(d.edge)) : 0; s.b0 = h - yzU(d.from); s.b1 = h - yzU(d.to);
    // one piece right across, two halves, and the band: ink, trim, main, shade, nothing
    static const uint8_t PART[33] = { 0, 1, 2, 2, 2, 2, 2, 2, 3, 1, 0,   0, 1, 2, 3, 0, 4, 0, 3, 2, 1, 0,   0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0 };
    const uint8_t dye[5] = { YI_BLACK, d.trim, d.main, d.shade, YI_NONE };
    YzCol col[33], pot[5];
    for (int j = 0; j < 5; j++) pot[j] = yzCol(yzInk(dye[j]));
    for (int j = 0; j < 33; j++) col[j] = pot[d.open && j > 14 && j < 18 ? 4 : PART[j]];
    yzSweep(y + s.first, h, yzClothCut, &s, 11, col);
}

// A flat piece with straight sides, any way up: a sleeve, the point of the hat.
// Past the line ux * x + uy * y = d it is in its other colour.
struct YzFlat { const int (*p)[2]; int n, top, ux, uy, d; };
static void yzFlatCut(void* shape, int r, int* e) {
    const YzFlat& s = *(const YzFlat*)shape;
    int a = 32000, b = -32000;
    r += s.top;
    for (int i = 0; i < s.n; i++) {
        const int* const p = s.p[i]; const int* const q = s.p[i + 1 < s.n ? i + 1 : 0];
        if (r < yzMin(p[1], q[1]) || r > yzMax(p[1], q[1])) continue;
        const int x = p[1] == q[1] ? q[0] : p[0] + (q[0] - p[0]) * (r - p[1]) / (q[1] - p[1]);
        a = yzMin(a, x); b = yzMax(b, x + 1);
    }
    e[0] = 0; e[1] = e[2] = a; e[3] = e[4] = b;
    const int far = s.d - s.uy * r;
    const bool ta = s.ux * a > far, tb = s.ux * (b - 1) > far;
    if (ta || tb) {
        const int m = ta && tb ? b : yzMax(a, yzMin(b, far / s.ux));
        if (ta) e[2] = m; else e[3] = m;
    }
}
static YZ_ONCE void yzPoly(const int p[][2], int n, int main, int trim = 0, int ux = 0, int uy = 0, int d = 0) {
    YzFlat s = { p, n, 32000, ux, uy, d };
    int bot = -32000;
    for (int i = 0; i < n; i++) { s.top = yzMin(s.top, p[i][1]); bot = yzMax(bot, p[i][1]); }
    const YzCol edge = yzCol(yzInk(trim ? YI_BLACK : YI_NONE)), over = yzCol(yzInk(trim)), col[5] = { edge, over, yzCol(yzInk(main)), over, edge };
    yzSweep(s.top, bot - s.top + 1, yzFlatCut, &s, 5, col);
}

// Ovals one inside another, biggest first: a ring of light, a brim, a glass
// ball. Each is so many sixteenths of the first, less so much each way, moved
// so much down. No roots taken: each row's reach is the last one's, stepped.
struct YzRing { int8_t of, ix, iy, dy; uint8_t ink; };
struct YzRound { int x, n, from; struct { uint32_t A, B; int ry, dy, w; } o[4]; };
static void yzRoundCut(void* shape, int r, int* e) {
    YzRound& s = *(YzRound*)shape;
    const int n = 2 * s.n + 1;
    int reach = 9999;
    r += s.from; e[0] = 0;
    for (int i = 0; i < s.n; i++) {
        const int d = r - s.o[i].dy;
        const uint32_t B = s.o[i].B, left = s.o[i].A * (B - (uint32_t)(d * d));
        int w = s.o[i].w;
        if (abs(d) > s.o[i].ry) {                                  // not this far up: the rest of the row is the last one's
            for (int j = i + 1; j < n - i; j++) e[j] = s.x + reach + 1;
            return;
        }
        while ((uint32_t)((w + 1) * (w + 1)) * B <= left) w++;
        while (w > 0 && (uint32_t)(w * w) * B > left) w--;
        s.o[i].w = w;
        reach = yzMin(reach, w);
        e[i + 1] = s.x - reach; e[n - 1 - i] = s.x + reach + 1;
    }
    // The moon: so much of the inner one, from one side or the other, is the outer one's.
    const int m = s_yzMoon * (2 * reach + 1) / 256;
    if (m > 0) e[2] += m; else e[3] += m;
}
static YZ_ONCE void yzOvals(int x, int y, int rx, int ry, const YzRing* g, int n, int from = -999) {
    YzRound s;
    YzCol c[11];
    if (rx < 1 || ry < 1) return;
    s.x = x; s.n = n; s.from = from = yzMax(from, -ry);
    c[0] = c[2 * n] = TFT_BLACK;
    for (int i = 0; i < n; i++, g++) {
        const int a = (rx * g->of >> 4) - yzU(g->ix), b = (ry * g->of >> 4) - yzU(g->iy);
        // half a pixel more than each radius, or there is a wart at all four ends
        s.o[i].A = (uint32_t)(a * a + a); s.o[i].B = (uint32_t)(b * b + b); s.o[i].ry = a < 1 ? -1 : b; s.o[i].dy = yzU(g->dy); s.o[i].w = 0;
        c[i + 1] = c[2 * n - 1 - i] = yzCol(yzInk(g->ink));
    }
    yzSweep(y + from, ry - from + 1, yzRoundCut, &s, 2 * n + 1, c);
}
#pragma GCC pop_options
// One colour, with its line round it: a ball, a slipper, a puff of smoke.
static YZ_ONCE void yzBall(int x, int y, int rx, int ry, int ink) {
    const YzRing one = { 16, 0, 0, 0, (uint8_t)ink };
    yzOvals(x, y, rx, ry, &one, 1);
}
// A four-pointed star with its outline, r pixels from the middle to a point.
static YZ_ONCE void yzStar(int x, int y, int r, int ink) {
    static const YzRow STAR[5] = { {-16, 0, 0}, {-5, 0, 5}, {0, 0, 16}, {5, 0, 5}, {16, 0, 0} };
    const YzDye all = { (uint8_t)ink, 0, 0, 0, 0, 0, 0, false, false };
    if (r < 4) return;
    const int k = s_yzK;
    s_yzK = r * 16;
    yzCloth(x, y, STAR, 5, all);
    s_yzK = k;
}

// ---- what his magic is doing ----------------------------------------------------
enum : int { YZ_TURN = 9000, YZ_SLAM = 1800 };
enum : uint8_t { YZ_SMOKE = 1, YZ_TINY, YZ_DYED, YZ_GONE };       // the ways a spell goes wrong
enum : uint8_t { YZ_CARD = 1, YZ_DISK, YZ_TOAST };                // what comes out of the hat
constexpr uint32_t yzBit(DetectionType d) { return 1u << (int)d; }
static const uint32_t YZ_COPS = yzBit(DetectionType::AXON) | yzBit(DetectionType::FLOCK) | yzBit(DetectionType::ALPR) | yzBit(DetectionType::RAVEN);
static const uint32_t YZ_TAGS = yzBit(DetectionType::AIRTAG) | yzBit(DetectionType::SAMSUNG_TAG) | yzBit(DetectionType::GOOGLE_TAG) | yzBit(DetectionType::TILE);

static __attribute__((noinline)) int yzEase(int v, int from, int to) {     // 0..256, slow at both ends
    if (v <= from) return 0;
    if (v >= to) return 256;
    const int f = (v - from) * 256 / (to - from);
    return f * f * (768 - 2 * f) >> 16;
}
static __attribute__((noinline)) int yzHump(int v, int a, int b, int c, int d) { return yzEase(v, a, b) - yzEase(v, c, d); }      // up, and down again
static __attribute__((noinline)) int yzRipple(int ms) { return (uint32_t)ms < 620u ? 1 + ms * 53 / 128 : 0; }
// Angles are in 4096ths of the way round.
static __attribute__((noinline)) int yzSin(int a, int r) { return (int)floorf(sinf((float)a * 0.0015339808f) * (float)r + 0.5f); }
static __attribute__((noinline)) void yzTurn(int* p, int x, int y, int a, int rx, int ry) { p[0] = x + yzSin(a + 1024, rx); p[1] = y + yzSin(a, ry); }
// To and fro once in so many ms, by u sixteenths of a half unit each way.
static __attribute__((noinline)) int yzSway(uint32_t now, int per, int late, int u) { return yzSin((int)(now % (uint32_t)per) * 4096 / per - late, yzU(u)) >> 4; }

static void yzThink(TFT_eSPI& t, uint32_t now, Mood m, float scale) {
    static const uint16_t GLOW[3][4] = { { yz565(0, 255, 255), TFT_WHITE, yz565(0, 109, 255), yz565(0, 36, 85) },
                                         { yz565(255, 36, 85), yz565(255, 219, 170), yz565(182, 0, 0), yz565(73, 0, 0) },
                                         { yz565(73, 0, 85), YZ_SLEEVE, yz565(36, 0, 85), yz565(36, 0, 85) } };
    YzMagic& z = s_yz;
    const int who = s_outfitOverride >= 0 ? 1 : 0;             // his own, or a guest's
    s_yzT = &t;
    s_yzK = (int)(scale * 128.0f);
    memset(&z, 0, sizeof z);
    z.asleep = m == Mood::SLEEPY;
    const bool alarm = m == Mood::SHOCKED;
    memcpy(z.ink, GLOW[z.asleep ? 2 : alarm], sizeof GLOW[0]); z.ink[YI_LIT] = z.ink[YI_GLASS];

    // The last thing that was caught, and how long ago.
    const uint32_t ago = now - s_lastDetectionAt, what = s_haveLastDetection && !z.asleep && ago < 120000u ? yzBit(s_recentTypes[0]) & ~1u : 0u;
    if (what) {
        z.pic = 1;
        z.perk = yzHump((int)ago, 0, 300, 7000, 7900);
    }

    // Startled, the wheel goes up as a shield for as long as it lasts and
    // shuts after. When that began is one of the two things here that are remembered.
    static uint32_t seen[2] = { 0, 0 }, since[2] = { 0, 0 };
    int e, shut = 2200;                                        // ms since it all began, and when the wheel shuts
    if (alarm) {
        if (now - seen[who] > 400u) since[who] = now;
        seen[who] = now;
        e = (int)(now - since[who]); shut = 1 << 20;
    } else {
        if (seen[who]) z.wheel = 256 - yzEase((int)(now - seen[who]), 0, 260);
        if (z.asleep) return;
        if ((what & YZ_COPS) && ago < 20000u) {  // police gear: there is no wizard here
            z.cop = true; z.line = 1; z.pic = 0; z.push = yzSway(now, 2400, 0, 80);
            return;
        }
        const uint32_t at = now + (uint32_t)who * (YZ_TURN / 2), turn = at / YZ_TURN;      // two of them take turns
        const int c = (int)(at % YZ_TURN), big = (int)(turn % 360u);                       // big: 54 minutes, nine disks and what they were for
        // On the hour, by a clock that has been set, he strikes it: from the
        // end of one turn to the start of another. After midnight, one too many.
        {
            static uint32_t struck = 0;
            if (c > 4200 && now - struck > 60000u && Clock::nowEpoch() % 60u < 9u && Clock::trusted() && Clock::minute() == 0) struck = now;
            const int h = (int)(now - struck);
            if (struck && (uint32_t)h < 40000u) {
                const int hr = Clock::hour(), n = hr ? (hr + 11) % 12 + 1 : 13, i = h / 2000, f = h % 2000, over = n * 2000 + 2000;
                if (n == 13 && h > 26000) z.line = 2;
                if (h - c < over) {
                    z.dial = (uint8_t)(i + 1);
                    z.wheel = yzHump(h, 0, 600, over - 500, over);
                    if (i < n) z.lift = yzU(8) * yzHump(f, 1400, 1800, 1900, 2000) >> 8;
                    if (i && i <= n) z.wave = yzRipple(f);
                    return;
                }
            }
        }
        // One in four is spelled wrong: smoke, or one of the others in its turn.
        z.turn = (uint8_t)(turn % 5u);
        const bool toast = big == 359;
        if (big % 4 == 3 && !toast) {
            static const uint8_t ODD[6] = { YZ_SMOKE, YZ_TINY, YZ_SMOKE, YZ_DYED, YZ_SMOKE, YZ_GONE };
            z.odd = ODD[big / 4 % 6];
        }
        // What comes out of the hat, once the wheel has shut.
        if (c > 4200 && c < 8400) {
            if (toast) { z.prop = YZ_TOAST; z.line = 8; }
            else if (big % 40 == 38) { z.prop = YZ_DISK; z.disk = (uint8_t)(big / 40 + 1); z.line = 3; }
            else if (big % 20 == 9 && what) { z.prop = YZ_CARD; z.line = 4; }
            z.propAt = c - 4200;
        }
        z.lift = yzU(11) * yzHump(c, 100, 700, 1690, YZ_SLAM) >> 8;
        e = c - YZ_SLAM;
        if (e < 0) z.spell = c + 1; else z.after = e + 1;
        // The picture goes. He thumps it, and it comes back.
        if (z.pic && !z.prop && e > 3400 && e < 5600) { z.pic = 2; z.lift = yzU(6) * yzHump(e, 5000, 5400, 5500, 5600) >> 8; }
        if (z.odd) {
            z.hop = yzU(10) * yzHump(e, 0, 240, 240, 480) >> 8;
            const bool on = z.odd > YZ_SMOKE && e > 240 && e < 6700;
            z.ghost = on && z.odd == YZ_GONE;
            z.bare = z.hop || (on && z.odd == YZ_TINY);
            if (on) z.line = (uint8_t)(3 + z.odd);
            else if (e >= 0) {
                z.odd = YZ_SMOKE;                              // not yet, or no longer
                if (e < 1500) { z.ink[YI_GLOW] = z.ink[YI_LO] = yzInk(YI_COLD); z.ink[YI_HI] = yzInk(YI_SMOKE); }
            }
            return;
        }
        if (toast) shut = 6600;
    }
    z.wave = yzRipple(e); z.wind = yzHump(e, 0, 90, 300, 1000);
    z.wheel = yzMax(z.wheel, yzHump(e, 0, 240, shut - 260, shut));
    z.busy = alarm || z.spell || z.wave;
    if (z.busy) z.ink[YI_LIT] = z.ink[YI_LO];
}

// ---- his staff ---------------------------------------------------------------------
// It stands where it stands whatever his arms are doing, which is what a
// wizard's staff does, and nothing has to be worked out for forty poses.
// Near the left edge of the glass he pulls it in, as far as his sleeve.
static int yzStaffX(int cx2, float = 0.0f) {
    const int x = cx2 - yzU(60);
    return x + yzMax(0, yzMin(yzU(16) - x, yzU(12))) + s_yz.push;
}
static inline bool yzHolds()                          { return !s_dangle; }
static inline int  yzGripY(int hy, float)             { return hy + yzU(70) - s_yz.lift; }
static inline bool yzBare()                           { return s_yz.bare; }      // his hat is not where it hides his head
static inline bool yzGhost()                          { return s_yz.ghost; }     // nothing of him shows but what he has on

static void yzStaff(int cx2, uint32_t now) {
    const OutlineTrace::Hold hold;
    const YzMagic& z = s_yz;
    // Walking, he plants it every other step.
    const int bob = s_yzWalk ? yzU(6) * yzHump((int)(now % 760u), 0, 190, 190, 380) >> 8 : 0;
    int x = yzStaffX(cx2);
    const int foot = s_yzGround + yzU(2) - yzMax(z.lift, bob), oy = foot - yzU(124);
    // Two rods out of the top of it while there is something on.
    static const YzRow RODS[2] = { {-25, 32, 36}, {0, 0, 4} };
    static const YzDye STEEL = { YI_GREY, YI_GREY, YI_GREY, 0, 0, 0, 0, false, false };
    if (z.pic) yzCloth(x, oy, RODS, 2, STEEL);
    // A branch, not a pole: it wanders a little and is thicker at the top.
    static const YzRow POLE[6] = { {-111, 0, 5}, {-98, 0, 4}, {-80, 0, 3}, {-58, 0, 4}, {-30, 0, 3}, {0, 0, 3} };
    static const YzDye WOOD = { YI_WOOD, YI_WOODDK, YI_GOLD, 5, 0, 2, 6, false, false };
    yzCloth(x, foot, POLE, 6, WOOD);
    if (z.cop) {
        static const YzBit MOP[5] = { {-14, -14, 14, 2, YI_BLACK}, {-12, -12, 12, 0, YI_WHITE}, {-8, -12, -3, 0, YI_GREY}, {3, -12, 8, 0, YI_GREY}, {-7, -19, 7, -12, YI_LINING} };
        yzBits(x, foot, MOP, 5);
        return;
    }
    // The claw at the top of it, and the light in the claw: a glass ball, or a
    // picture tube with the last thing he caught on it.
    static const YzRing CLAW[2] = { {16, 0, 0, 0, YI_WOODDK}, {16, 1, 1, -1, YI_WOOD} };
    static const YzRing BALL[3] = { {16, 0, 0, 0, YI_LO}, {16, 1, 1, -1, YI_GLOW}, {10, 0, 0, -3, YI_HI} };
    static const YzRing TUBE[2] = { {16, 0, 0, 0, YI_GLOW}, {16, 3, 3, 0, YI_GLASS} };
    const int r = z.pic ? yzU(17) : yzU(12) + yzU(4) * z.spell / YZ_SLAM;
    yzOvals(x, oy + yzU(2), r + yzU(4), r + yzU(4), CLAW, 2, -yzU(4));
    if (z.pic) {
        if ((yzBit(s_recentTypes[0]) & YZ_TAGS) && (now & 1024u)) x += yzSway(now, 400, 0, 16);      // it wants to go home
        yzOvals(x, oy, r, r, TUBE, 2);
        if (z.pic == 1) Theme::drawTypeIcon(*s_yzT, s_recentTypes[0], x, oy, yzU(10));
        else for (int i = -2; i < 3; i++) {                         // nothing on but snow
            const int w = yzU(13 - i * i * 3 / 2), at = (int)(yzHash(now / 340u * 5u + i) % (uint32_t)(w + w)), yy = oy + yzU(i * 5 - 2), h = yzU(4);
            yzBox(x - w, yy, at, h, i & 1 ? YI_GREY : YI_LO); yzBox(x - w + at, yy, w + w - at, h, YI_WHITE);
        }
        return;
    }
    yzOvals(x, oy, r, r, BALL, r < 7 ? 2 : 3);
    if (z.odd && z.after && z.after < 1500) {                       // out: three puffs of smoke, off to the side
        for (int i = 0; i < 3; i++) {
            const int a = z.after - i * 170, p = yzU(13) * (900 - a) / 900;
            if (a > 0) yzBall(x - yzU(24) * a / 900, oy + yzU(4) * (i - 1) - yzU(18) * a / 900, p, p, YI_SMOKE);
        }
        return;
    }
    if (z.asleep) return;
    yzStar(x, oy, yzU(34) * yzHump(z.after, 1, 40, 60, 280) >> 8, YI_HI);
    yzStar(x - yzU(4), oy - yzU(4), yzU(10) * yzHump((int)(now % 3000u), 0, 80, 220, 300) >> 8, YI_WHITE);      // every few seconds a glint crosses it
}

// ---- the floor -----------------------------------------------------------------------
// The circle he stands on: a rim of light, dark glass, and eight marks that
// light one after another. They only go round while he is casting.
static void yzFloor(int cx2, uint32_t now) {
    const YzMagic& z = s_yz;
    const int gy = s_yzGround - yzU(5), X = yzU(74), Y = yzMax(3, yzU(14));
    if (z.wave) {                                        // running out along the ground
        static const YzRing WAVE[3] = { {16, 0, 0, 0, YI_GLOW}, {15, 0, 0, 0, YI_HI}, {14, 0, 0, 0, YI_NONE} };
        const int rx = X + (yzU(76) * z.wave >> 8);
        yzOvals(cx2, gy, rx, rx * Y / X, WAVE, 3);
    }
    static const YzRing DISH[3] = { {16, 0, 0, 0, YI_GLOW}, {16, 3, 1, -1, YI_LIT}, {16, 9, 3, 0, YI_GLASS} };
    yzOvals(cx2, gy, X, Y, DISH, 3);
    if (s_yzK < 102) return;
    const int a = z.spell ? z.spell * z.spell / 791 : z.busy ? (int)(now & 4095u) : 0;      // once round by the time it comes down
    for (int i = 0; i < 8; i++) {
        int p[2];
        yzTurn(p, cx2, gy, a + i * 512 + 256, X - yzU(6), Y - yzU(3));
        yzBox(p[0] - yzU(3), p[1] - yzU(1), yzU(7), yzMax(2, yzU(3)), z.busy || i == (int)(now / 260u % 8u) ? YI_HI : YI_GOLD);
    }
}

// ---- the wheel ------------------------------------------------------------------------
// It opens behind him like an eye: two rims, and a star going round, a
// different one every time. Striking the hour it is a clock.
static void yzWheel(int cx2, int y, uint32_t now) {
    const YzMagic& z = s_yz;
    if (z.wheel < 24) return;
    static const YzRing EYE[4] = { {16, 0, 0, 0, YI_GLOW}, {16, 5, 5, 0, YI_GLASS}, {16, 10, 10, 0, YI_GOLD}, {16, 12, 12, 0, YI_NONE} };
    const int r = yzMin(250, yzU(76) * z.wheel >> 8);
    yzOvals(cx2, y, r, r, EYE, 4);
    if (s_yzK < 102) return;
    // Points, and how many on from each its line goes. Never six points, and never five in a ring: those are real people's signs.
    static const uint8_t STAR[5][2] = { {7, 3}, {8, 3}, {9, 4}, {7, 2}, {10, 3} };
    const uint8_t* s = STAR[z.turn];
    const int n = z.dial ? 12 : s[0], w = yzMax(1, yzU(2));
    int v[12][2];
    for (int i = 0; i < n; i++) yzTurn(v[i], cx2, y, z.dial ? i * 341 - 683 : (int)(now / 64u * 22u & 4095u) + i * 4096 / n, r - yzU(11), r - yzU(11));
    if (!z.dial) for (int i = 0; i < n; i++) {
        const int *p = v[i], *o = v[(i + s[1]) % n];
        const bool flat = abs(p[0] - o[0]) > abs(p[1] - o[1]);
        const int dx = flat ? 0 : w, dy = w - dx;
        const int bar[4][2] = { { p[0] - dx, p[1] - dy }, { o[0] - dx, o[1] - dy }, { o[0] + dx, o[1] + dy }, { p[0] + dx, p[1] + dy } };
        yzPoly(bar, 4, YI_GLOW);
    }
    for (int i = 0; i < n; i++) yzBall(v[i][0], v[i][1], yzU(6), yzU(6), z.dial ? (i + 1 < z.dial ? YI_HI : YI_DARK) : i & 1 ? YI_GOLD : YI_HI);
}

// ---- the runes -------------------------------------------------------------------------
// The word that got him the hat. It comes up out of the circle a letter at a
// time, stands there long enough to be read, and is gone round behind him.
// If it does not work, look at how he spelled it.
static void yzRunes(TFT_eSPI&, int cx2, float, bool front) {
    const YzMagic& z = s_yz;
    if (!z.spell || s_yzK < 102) return;
    static const uint8_t RUNE[3][5] = { { 17, 10, 4, 10, 17 }, { 17, 10, 4, 4, 4 }, { 31, 2, 4, 8, 31 } };      // X, Y, Z
    static const uint8_t WORD[2][5] = { { 0, 1, 2, 2, 1 }, { 0, 2, 1, 2, 1 } };
    const int px = yzMax(1, yzU(front ? 4 : 3)), whirl = z.odd ? 0 : yzEase(z.spell, 1250, 1850) * 11;
    for (int i = 0; i < 5; i++) {
        const int up = yzHump(z.spell - 80 - i * 190, 0, 260, YZ_SLAM - 320 - i * 190, YZ_SLAM - 80 - i * 190), a = 1877 - 427 * i + whirl;
        if (!up || (a & 2048) == (front ? 2048 : 0)) continue;
        int p[2];
        yzTurn(p, cx2 - px * 5 / 2, s_yzGround - (yzU(26) * up >> 8) - px * 5 / 2, a, yzU(84), yzU(6));
        const uint8_t* rows = RUNE[WORD[z.odd][i]];
        for (int k = 0; k < 50; k++) {
            const int r = k % 25 / 5, b = k % 5, g = k < 25;
            if (rows[r] >> (4 - b) & 1) yzBox(p[0] + b * px - g, p[1] + r * px - g, px + 2 * g, px + 2 * g, g ? YI_BLACK : YI_GLOW);
        }
    }
}

// ---- behind him --------------------------------------------------------------------------
// The circle and the staff stay on the floor while he hops, or a good part of
// it: `up` is how far off it he is.
static void yzBack(TFT_eSPI& t, int cx2, int hy, int soles, int up, uint32_t now, Mood m, float scale) {
    yzThink(t, now, m, scale);
    if (s_outfitOverride < 0) s_yzLine = s_yz.line;
    s_yzGround = soles + yzMin(yzMax(up, yzU(-6)), yzU(18));
    yzWheel(cx2, hy + yzU(34), now);
    if (s_yz.asleep || s_yz.cop) return;                 // out like a light
    yzFloor(cx2, now);
    yzRunes(t, cx2, scale, false);
}

// A collar up behind his ears, and out and down to the floor. Only what shows
// past him is there. It sways, and it blows. (Not under the 3D picture of him,
// which has its own cloak and its own staff.)
static void yzCloak(TFT_eSPI&, int cx2, int hy, int sunk, uint32_t now, float) {
    static const YzRow CLOAK[9] = { {6, 43, 46}, {14, 33, 45}, {30, 28, 41}, {42, 22, 35}, {48, 20, 36}, {60, 23, 45}, {80, 27, 51}, {98, 28, 56}, {107, 28, 57} };
    static const YzDye SILK = { YI_LINING, YI_LINDK, YI_GOLD, 7, 3, 0, 0, true, false };
    s_yzBody = true;
    yzCloth(cx2, hy, CLOAK, 9, SILK, s_yzWalk ? -s_yzWalk * yzU(8) : yzSway(now, 4600, 0, 22), yzU(14) * s_yz.wind >> 8,
            yzMax(4, yzU(101) - sunk));                  // it ends at the floor however low he crouches
    yzStaff(cx2, now);
}

// The robe: over the torso and legs, under the arms.
static void yzRobe(TFT_eSPI&, int cx2, int hy, float) {
    // A crouch sinks the body onto feet that stay where they are; the hem
    // stops at them rather than going on through the floor.
    const int top = hy + yzU(50), h = yzMin(yzU(46), yzMax(s_footLy, s_footRy) - top), m = yzU(3);
    // Slippers on the feet as drawn, toes turned out.
    yzBall(s_footLx + yzU(8), s_footLy + yzU(6), yzU(16), yzU(6), YI_DARK);
    yzBall(s_footRx + yzU(16), s_footRy + yzU(6), yzU(16), yzU(6), YI_DARK);
    static const YzRow ROBE[3] = { {0, 0, 25}, {30, 0, 30}, {46, 0, 34} };         // from under his beard down
    static const YzDye VELVET = { YI_ROBE, YI_DARK, YI_GOLD, 11, 0, 0, 6, false, false };
    yzCloth(cx2, top, ROBE, 3, VELVET, 0, yzU(6) * s_yz.wind >> 8, h);
    yzBox(cx2 - m, top, 2 * m + 1, h - yzU(6), YI_GOLD);
}

// His sleeves, on his arms wherever they are: narrow at the shoulder, hanging
// open at the wrist, a gold cuff, and the end of his arm out of it.
static __attribute__((noinline)) void yzSleeves(bool moved) {
    static const int8_t AT[4][3] = { {-1, -8, -8}, {15, -10, -10}, {15, 12, 24}, {-1, 8, 8} };       // sixteenths of the way down it, and how far to the side: the shoulder, the cuff, the armpit
    for (int k = 0; k < 2; k++) {
        const int x = k ? s_armR0x : s_armL0x, y = k ? s_armR0y : s_armL0y, dx = (k ? s_armR1x : s_armL1x) - x, dy = (k ? s_armR1y : s_armL1y) - y;
        // An arm drawn after his head, over his face, has moved since it was dressed: it gets its sleeve again.
        const int at = dx * 4096 + dy;
        if (moved && at == s_yzHand[k]) continue;
        s_yzHand[k] = at;
        const int len = (int)sqrtf((float)(dx * dx + dy * dy)) + 1;
        int nx = -dy * s_yzK / len, ny = dx * s_yzK / len;                                             // the side facing the floor
        if (ny < 0 || (!ny && nx > 0)) { nx = -nx; ny = -ny; }
        s_yz.ink[YI_PAINT] = s_yzFur;
        if (!s_yz.ghost) yzBall(x + dx * 14 / 16, y + dy * 14 / 16, yzU(7), yzU(7), YI_PAINT);         // only the round of it shows
        int arm[4][2];
        for (int i = 0; i < 4; i++) { arm[i][0] = x + ((dx * AT[i][0] >> 4) + (nx * AT[i][1] >> 8)); arm[i][1] = y + (dy * AT[i][0] >> 4) + (ny * AT[i][2] >> 8); }
        // the cuff: what is within a couple of units of the open end
        int vx = arm[2][1] - arm[1][1], vy = arm[1][0] - arm[2][0];
        if (vx * dx + vy * dy < 0) { vx = -vx; vy = -vy; }
        yzPoly(arm, 4, YI_SLEEVE, YI_GOLD, vx, vy, vx * arm[1][0] + vy * arm[1][1] - (abs(vx) + abs(vy)) * yzU(4));
    }
}
// After the arms, before the head: his head is drawn after this and so covers
// an arm that goes up behind it.
static void yzBehindHead(TFT_eSPI&, int, int, float) { yzSleeves(false); }

// The hat. December 1 to 26 (december.h) it is a Santa wizard hat: red, white
// fur, a bobble where the star was. The emblem and the gem stay.
static void yzHat(int cx2, int hh, uint32_t now) {
    const bool xmas = December::active(now);
    static const uint8_t FELT[2][4] = { { YI_ROBE, YI_DARK, YI_GOLD, YI_ROBE }, { YI_RED, YI_REDDK, YI_WHITE, YI_WHITE } };
    YzMagic& z = s_yz;
    for (int i = 0; i < 4; i++) z.ink[YI_HAT + i] = yzInk(FELT[xmas][i]);
    hh -= z.hop;
    // The point has gone soft and hangs over to one side with the star on the
    // end of it, a beat behind the rest of him. When he catches something it wags.
    const int blow = yzU(8) * z.wind >> 8, bx = cx2 + yzU(16), by = hh - yzU(44);
    const int tx = cx2 + yzU(42) + yzSway(now, 3400, 780, 19) + blow + (yzU(12) * z.perk >> 8);
    const int ty = hh - yzU(z.asleep ? 6 : 16) - blow / 2 + z.hop / 2 + ((yzSway(now, 560, 0, 144) - yzU(12)) * z.perk >> 8);
    const int point[4][2] = { { bx - yzU(10), by + yzU(4) }, { bx + yzU(6), by }, { tx, ty }, { bx, by + yzU(16) } };
    const int vx = by + yzU(8) - ty, vy = tx - bx + yzU(2);
    yzPoly(point, 4, YI_HAT, YI_HATDK, vx, vy, vx * tx + vy * ty);
    static const YzRow CONE[6] = { {-46, 0, 4}, {-43, 0, 8}, {-36, 0, 11}, {-22, 0, 15}, {-10, 0, 19}, {0, 0, 25} };
    static const YzDye CLOTH = { YI_HAT, YI_HATDK, YI_TRIM, 5, 0, 4, 11, false, true };
    yzCloth(cx2, hh, CONE, 6, CLOTH, yzU(16));
    // The brim, wide and heavy, its near edge trimmed.
    static const YzRing BRIM[2] = { {16, 0, 0, 0, YI_TRIM}, {16, 0, 0, -1, YI_BRIM} };
    yzOvals(cx2, hh + yzU(1), yzU(42), yzMax(2, yzU(7)), BRIM, 2);
    // A gem in the band and one emblem you can read from across a room: the
    // moon, as it is tonight. (A clock that has not been set makes it a thin new one.)
    yzBall(cx2, hh - yzU(7), yzU(4), yzU(4), YI_GLOW);
    {
        static const YzRing MOON[2] = { {16, 0, 0, 0, YI_DARK}, {16, 0, 0, 0, YI_GOLD} };
        const int age = (int)((Clock::nowEpoch() - 947182440u) % 2551443u / 623u), dark = 128 + yzSin(age + 1024, 128);      // since a new moon in January 2000
        s_yzMoon = (int16_t)(age < 2048 ? dark : -dark);
        yzOvals(cx2 + yzU(3), hh - yzU(25), yzU(9), yzU(9), MOON, 2);
        s_yzMoon = 0;
    }
    if (xmas) yzBall(tx, ty, yzU(7), yzU(7), YI_WHITE);
    else yzStar(tx, ty + yzU(2), yzU(10), z.asleep ? YI_GREY : YI_GOLD);
}

// What comes out of it: up over the brim, out to the side to be looked at, and
// then wherever it goes: back in the hat, into the orb, into him.
static void yzProp(int cx2, int hh) {
    const YzMagic& z = s_yz;
    if (!z.prop) return;
    static const YzBit CARD[4] = { {-19, -26, 19, 26, YI_BLACK}, {-17, -24, 17, 24, YI_WHITE}, {-15, -22, -10, -16, YI_RED}, {10, 16, 15, 22, YI_RED} };
    static const YzBit DISK[4] = { {-20, -20, 20, 20, YI_BLACK}, {-18, -18, 18, 18, YI_BLUE}, {-8, -18, 11, -7, YI_GREY}, {-14, -2, 14, 18, YI_WHITE} };
    static const YzBit TOAST[6] = { {-19, -18, 19, 0, YI_BLACK}, {-16, -4, 16, 18, YI_BLACK}, {-17, -16, 17, -2, YI_WOOD}, {-14, -4, 14, 16, YI_WOOD}, {-12, -12, 12, 12, YI_BREAD}, {-5, -5, 5, 5, YI_GOLD} };
    static const int8_t WAY[3][4] = { {22, 12, -56, 60}, {22, -60, -14, 100}, {48, 8, 48, 0} };        // how low it waits, and where it goes, and how high over
    const OutlineTrace::Hold hold;
    const int8_t* w = WAY[z.prop - 1];
    const int e = z.propAt, in = yzEase(e, 0, 700), out = yzEase(e, 2900, 3500), k = s_yzK;
    int x = cx2 + yzU(12 + ((58 * in + (w[1] - 70) * out) >> 8));
    const int off = yzMax(0, x + yzU(22) - s_yzT->width());        // a tall narrow screen: as far over as there is, and that much lower
    x -= off;
    const int y = off + hh + yzU(((w[0] + 56) * in + (w[2] - w[0]) * out - (40 * in * (256 - in) + 4 * w[3] * out * (256 - out)) / 256) / 256 - 56);
    if (z.prop == YZ_TOAST) {
        if (e > 3500) s_yzK = k * yzMax(0, 3 - (e - 3300) / 250) / 3;             // three bites
        yzBits(x, y, TOAST, 6);
        s_yzK = k;
    } else if (out > 250) {
        if (z.prop == YZ_DISK && e < 3900) yzStar(x, y, yzU(26), YI_HI);          // in it goes
    } else if (z.prop == YZ_CARD) {
        yzBits(x, y, CARD, 4);
        Theme::drawTypeIcon(*s_yzT, s_recentTypes[0], x, y, yzU(14));
    } else {
        yzBits(x, y, DISK, 4);
        const int f = yzMax(1, k / 140), by = y + yzU(8) + 7 * f / 2 - 7;
        const bool of = f > 1;                                    // room to say of how many
        s_yzT->drawChar(x - (of ? 6 * f : 2), by + 7 - 7 * f, (uint16_t)('0' + z.disk), TFT_BLACK, TFT_BLACK, (uint8_t)f);
        for (int i = 0; of && i < 2; i++) s_yzT->drawChar(x + 1 + 6 * i, by, "/9"[i], TFT_BLACK, TFT_BLACK, 1);
    }
}

// Last of all, from drawOutfit(): beard, hat, and the near runes.
static void yzFront(TFT_eSPI& t, int cx2, int hh, uint32_t now, Mood m, float scale) {
    // The hat and the beard on somebody else's clothes: no sleeves, no word.
    const bool whole = s_yzBody;
    s_yzBody = false;
    if (whole) yzSleeves(true);
    else yzThink(t, now, m == Mood::SHOCKED || m == Mood::SLEEPY ? m : Mood::ACT, scale);
    const YzMagic& z = s_yz;
    // The beard: forked, and hung round his mouth rather than over it, so he
    // still talks. Then the moustache, over the top of his mouth. It is as long
    // as he has been switched on: to his belt in an hour, his knees in a day.
    static const YzRow TACHE[5] = { {26, 0, 5}, {29, 0, 13}, {32, 0, 20}, {34, 6, 22}, {38, 17, 21} };
    YzRow beard[8] = { {29, 24, 31}, {34, 19, 35}, {42, 18, 34}, {44, 0, 32}, {53, 0, 27}, {57, 0, 24}, {71, 7, 18}, {84, 12, 13} };
    YzDye dye = { YI_WHITE, YI_GREY, YI_WHITE, -5, 0, 0, 0, false, false };
    if (z.odd == YZ_DYED && z.after) { dye.main = YI_PINK; dye.shade = YI_PINKDK; }
    {
        const int g = 10 + 3 * (31 - __builtin_clz(now / 60000u + 1u));
        beard[6].y = (int8_t)(57 + g / 2); beard[7].y = (int8_t)(57 + g);
    }
    yzCloth(cx2, hh, beard, 8, dye, yzSway(now, 3400, 456, 16) + (yzU(10) * z.wind >> 8), 0, whole ? s_yzGround - hh - yzU(29) : 999);
    yzCloth(cx2, hh, TACHE, 5, dye);
    if (whole) yzProp(cx2, hh);
    const int k = s_yzK;
    if (z.odd == YZ_TINY && z.after) s_yzK = k * 2 / 5;
    yzHat(cx2, hh, now);
    s_yzK = k;
    if (!whole) return;
    const OutlineTrace::Hold hold;
    // Three stars at a time thrown up and out off the arm he is waving.
    if (m == Mood::WAVE) for (int i = 0; i < 3; i++) {
        const int p = (int)(now / 4u + (uint32_t)i * 100u) % 300;
        yzStar(s_armR1x + yzU(10 + p / 9), s_armR1y - yzU(8 + p * (375 - p) / 1125 * 2), yzU(10) * yzEase(300 - p, 0, 100) >> 8, i == 1 ? YI_GLOW : i ? YI_WHITE : YI_GOLD);
    }
    yzRunes(t, cx2, scale, true);
}

// What he says about it. tick() asks when he has nothing else on.
static void yzSays() {
    static uint8_t said = 0;
    static const char* const LINES[8] = {
        "Just mopping.",
        "Don't count that last one.",
        "Next disk, please.",
        "Is this your card?",
        "It shrank in the wash.",
        "I read that one upside down.",
        "Good. Nobody can see me.",
        "Nine disks. One slice.",
    };
    if (said == s_yzLine) return;
    said = s_yzLine;
    if (said) { s_idleRoll = true; say(LINES[said - 1], 3500); s_idleRoll = false; }
}
