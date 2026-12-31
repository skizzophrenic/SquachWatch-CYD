#pragma once
// How Squachy is shaded, shaped and lit. Only squachy.cpp includes this, once,
// just above drawBody().
//
// Every part of him is drawn a row at a time from a small shape function: the
// dark outline first, then the fur, then a lighter run where the lamp lands, a
// darker one where it does not, and last a pixel or two of the room's own
// color down each side. No buffer and nothing read back from the frame, so it
// costs no RAM and comes out the same on every board and on every band.
namespace Look {
inline int   least(int a, int b)     { return a < b ? a : b; }
inline float least(float a, float b) { return a < b ? a : b; }
inline int   most(int a, int b)      { return a > b ? a : b; }
// A color as the 8-bit frame keeps it (3 bits red, 3 green, 2 blue), widened to 565.
constexpr uint16_t c332(uint16_t r, uint16_t g, uint16_t b) {
    return (uint16_t)((((r << 2) | (r >> 1)) << 11) | (((g << 3) | g) << 5) | ((b << 3) | (b << 1) | (b >> 1)));
}
constexpr uint16_t KEY = c332(1, 0, 0), BLUSH = c332(7, 3, 1), EAR_IN = c332(6, 4, 1), TONGUE = c332(6, 1, 1), DARK_FUR = c332(2, 1, 0), NOSE_HI = c332(7, 6, 2);

// Five shades of one thing, darkest first; [2] is its plain color.
struct Ramp { uint16_t c[5]; };
const Ramp FUR_L = {{ c332(2, 1, 0), c332(3, 1, 0), c332(4, 2, 0), c332(5, 3, 0), c332(6, 4, 1) }};
const Ramp FUR_M = {{ c332(1, 0, 0), c332(1, 0, 0), c332(2, 1, 0), c332(3, 1, 0), c332(4, 2, 0) }};
const Ramp SKIN  = {{ c332(5, 3, 1), c332(6, 4, 1), c332(7, 5, 1), c332(7, 6, 2), c332(7, 7, 2) }};
Ramp rampOf(uint16_t c) { return {{ Theme::blend(c, TFT_BLACK, 141), Theme::blend(c, TFT_BLACK, 77), c, Theme::blend(c, TFT_WHITE, 72), Theme::blend(c, TFT_WHITE, 128) }}; }
Ramp flat(uint16_t c) { return {{ c, c, c, c, c }}; }
Ramp tint(const Ramp& r, uint16_t c, uint16_t k) { Ramp o; for (uint8_t i = 0; i < 5; i++) o.c[i] = Theme::blend(r.c[i], c, k); return o; }

// ---- the room's light -------------------------------------------------------------------------
enum Room : uint8_t { R_RAIN, R_FIRE, R_REEF, R_MOON, R_CITY, R_GLOW };
struct Light { uint16_t a, b; uint8_t kind; };      // right side, left side, what shows in his shades
bool s_news = false;                               // NEWSROOM is on: studio light, whatever the background is
Light light() {
    if (s_news) return { c332(7, 2, 2), c332(2, 6, 3), R_CITY };
    switch (Settings::background()) {
        case Settings::Background::DIGITAL:   return { c332(0, 6, 1), c332(6, 2, 3), R_RAIN };
        case Settings::Background::TERMINAL:  return { c332(0, 6, 1), c332(0, 4, 1), R_RAIN };
        case Settings::Background::AQUARIUM:  return { c332(0, 6, 2), c332(2, 4, 3), R_REEF };
        case Settings::Background::FIRE:      return { c332(7, 4, 0), c332(7, 6, 1), R_FIRE };
        case Settings::Background::FIREFLIES: return { c332(6, 7, 1), c332(2, 4, 2), R_GLOW };
        case Settings::Background::SPECTRUM:
        case Settings::Background::SYNTHWAVE: return { c332(7, 2, 2), c332(2, 6, 3), R_CITY };
        case Settings::Background::ALLEY:     return { c332(7, 5, 1), c332(3, 3, 3), R_CITY };
        default:                              return { c332(4, 5, 3), c332(6, 6, 3), R_MOON };
    }
}

// ---- rows --------------------------------------------------------------------------------------
// What each row of him runs through is kept in RAM (LOOK_HOT). A Squachy is a
// few thousand short runs, and with two friends about, the chip spent more of
// his time fetching this code from flash over and over than drawing with it.
#if defined(CONFIG_IDF_TARGET_ESP32)
#define LOOK_HOT IRAM_ATTR
#else
#define LOOK_HOT
#endif
static LOOK_HOT __attribute__((noinline)) void hrun(TFT_eSPI& t, int x0, int x1, int y, uint16_t c) { if (x1 >= x0) fastRun(t, x0, y, x1 - x0 + 1, c); }
// The runs inside an outline: straight into the row (row_pen.h). Only the
// outline reports itself to his fire (outline_trace.h); this is all inside it.
struct Fill {
    RowPen pen;
    explicit Fill(TFT_eSPI& t) : pen(t) {}
    inline bool row(int y) { return pen.row(y); }
    inline void operator()(int a, int b, uint16_t c) { if (b >= a) pen.run(a, b - a + 1, c); }
};
// floorf() to an int, without the call.
inline int down(float v) { const int i = (int)v; return (float)i > v ? i - 1 : i; }

// A shape: how far left and right of its middle it reaches at u (0 top, 1
// bottom), in his own units. p is whatever the shape needs.
typedef void (*Shape)(const float* p, float u, float& l, float& r);
struct Span { int a, b; };
static LOOK_HOT Span at(Shape f, const float* p, float cx, float sc, int y, int n) {
    if (y < 0) y = 0;
    if (y >= n) y = n - 1;
    float l, r; f(p, (float)y / (float)(n > 1 ? n - 1 : 1), l, r);
    return { down(cx + l * sc + 0.5f), down(cx + r * sc + 0.5f) - 1 };
}
// Every row of a shape, worked out once: its outline wants each of them and so
// does its fill. One shape at a time. Taller than the table (he is right up
// against the glass), a row is worked out as it is asked for.
#if defined(CONFIG_IDF_TARGET_ESP32)
enum : int { CUT_N = 96 };
#else
enum : int { CUT_N = 240 };
#endif
struct Cut { int16_t a, b; };
Cut s_cut[CUT_N];
struct Rows {
    Shape f; const float* p; float cx, sc; int n; bool kept;
    inline Span operator[](int y) const {
        if (!kept) return at(f, p, cx, sc, y, n);
        const Cut& c = s_cut[y < 0 ? 0 : y >= n ? n - 1 : y];
        return { c.a, c.b };
    }
};
static LOOK_HOT Rows rowsOf(Shape f, const float* p, float cx, float sc, int n) {
    const Rows r = { f, p, cx, sc, n, n > 0 && n <= CUT_N };
    if (r.kept) for (int y = 0; y < n; y++) { const Span s = at(f, p, cx, sc, y, n); s_cut[y] = { (int16_t)s.a, (int16_t)s.b }; }
    return r;
}
// The outline: k bigger all round, wide enough at each row to cover the rows beside it.
static LOOK_HOT void keyRows(TFT_eSPI& t, const Rows& r, int y0, int k, uint16_t c) {
    const int n = r.n;
    Span q = r[-k - 1], m = q;
    for (int y = -k; y < n + k; y++) {
        const Span w = r[y + 1];
        const int a = least(q.a, least(m.a, w.a)), b = most(q.b, most(m.b, w.b)), in = (y < 1 - k || y > n + k - 2) ? 1 : 0;
        hrun(t, a - k + in, b + k - in, y0 + y, c);
        q = m; m = w;
    }
}
void keyShape(TFT_eSPI& t, Shape f, const float* p, float cx, float sc, int y0, int n, int k, uint16_t c) {
    if (DrawBand::has(y0 - k, y0 + n + k)) keyRows(t, rowsOf(f, p, cx, sc, n), y0, k, c);
}
inline float sqr(float v) { return v * v; }
inline float root(float v) { return v > 0.0f ? sqrtf(v) : 0.0f; }

// p: chest (how full of breath)
LOOK_HOT void torso(const float* p, float u, float& l, float& r) {
    float w = u < 0.3f ? 8.6f + u * 9.0f : u < 0.8f ? 11.3f + sinf((u - 0.3f) * 6.2831853f) * 1.7f : 11.3f - (u - 0.8f) * 2.0f;
    if (u < 0.75f) w += p[0] * sinf(u * 4.1887902f);
    w *= u < 0.12f ? 1.0f - sqr(1.0f - u / 0.12f) * 0.18f : u > 0.86f ? 1.0f - sqr((u - 0.86f) / 0.14f) * 0.22f : 1.0f;
    l = -w; r = w;
}
LOOK_HOT void head(const float*, float u, float& l, float& r) {
    const float k = u < 0.3f ? root(1.0f - sqr(1.0f - u / 0.3f) * 0.62f) : u > 0.72f ? root(1.0f - sqr((u - 0.72f) / 0.28f) * 0.62f) : 1.0f;
    r = (14.2f + u * 1.7f) * k; l = -r;
}
// p: side (-1 left, 1 right), how far the hand swings, 1 in a sleeve
LOOK_HOT void arm(const float* p, float u, float& l, float& r) {
    const float k = u < 0.16f ? root(1.0f - sqr(1.0f - u / 0.16f)) : u > 0.82f ? root(1.0f - sqr((u - 0.82f) / 0.18f)) : 1.0f;
    const float w = p[2] > 0.0f ? 3.9f * k : (3.4f + u * 1.5f) * k, o = (p[2] > 0.0f ? 0.0f : p[0] * u * 0.9f) + p[1] * u;
    l = o - w; r = o + w;
}
// p: how far the foot is ahead of the hip
LOOK_HOT void leg(const float* p, float u, float& l, float& r) { l = p[0] * u - 4.7f; r = p[0] * u + 4.7f; }
// p: toes lifted
LOOK_HOT void foot(const float*, float u, float& l, float& r) { r = 6.5f * (0.62f + 0.38f * root(least(1.0f, u * 1.5f))); l = -r; }
// p: side, inset. His shades: a flat top, the outside corner high.
LOOK_HOT void lens(const float* p, float u, float& l, float& r) {
    const float i = p[1], v = 5.4f + u * 8.2f;
    float in = v < 6.0f ? 13.0f - (v - 5.4f) * 19.3f : v < 12.2f ? 1.4f + (v - 6.0f) * 0.226f : 2.8f + (v - 12.2f) * 1.571f;
    float out = v < 11.6f ? 13.0f - (v - 5.4f) * 0.161f : 12.0f - (v - 11.6f) * 1.1f;
    in += i; out -= i;
    if (v < 5.4f + i * 0.8f || v > 13.6f - i * 0.8f || out < in) { l = r = p[0] * 7.0f; return; }
    if (p[0] > 0) { l = in; r = out; } else { l = -out; r = -in; }
}

// ---- pieces -------------------------------------------------------------------------------------
struct Pen {
    TFT_eSPI& t;
    float sc;
    int kb, rim;              // the outline and the room's light, in pixels
    bool tiny;                // too small for the fussy bits
    bool sleeves, gloves;     // arms in clothes: cut straight, no fur sticking out; or only the hands covered
    uint16_t key, ra, rb;     // outline, light from the right, light from the left
    Ramp L, M, T;             // light fur, dark fur, skin
    bool dressed;             // a brim over his brow and a beard over his jaw: only what is between them is drawn
    int S(float v) const { return (int)(v * sc); }
    void tri(float x, float y, float a, float b, float c, float d, float e, float f, uint16_t col, int ox = 0, int oy = 0) const {
        fillTri(t, (int)x + S(a) + ox, (int)y + S(b) + oy, (int)x + S(c) + ox, (int)y + S(d) + oy, (int)x + S(e) + ox, (int)y + S(f) + oy, col);
    }
};

void torsoDraw(const Pen& p, int cx, int hy, int hh, float chest, bool fur) {
    const int y0 = hy + p.S(22), n = hy + p.S(40.4f) - y0;
    if (!DrawBand::has(y0 - p.kb, y0 + n + p.kb)) return;
    keyShape(p.t, torso, &chest, (float)cx, p.sc, y0, hy + p.S(40) - y0, p.kb, p.key);     // a whole 40: the line under him is one row, not two
    const Rows R0 = rowsOf(torso, &chest, (float)cx, p.sc, n);
    Fill px(p.t);
    for (int y = 0; y < n; y++) {
        const int Y = y0 + y;
        if (!px.row(Y)) continue;
        const Span s = R0[y];
        const float u = (float)y / (float)(n - 1);
        // his chin's shadow curves with his chest, and his sides turn away from the lamp
        const float under = ((float)hh + 26.6f * p.sc - (float)Y) / (1.6f * p.sc);
        if (under >= 1.0f) { px(s.a, s.b, p.M.c[1]); }
        else {
            const int e = (int)((9.2f + sinf(u * 3.1415927f) * 0.9f) * p.sc);
            px(s.a, s.b, p.M.c[1]);
            px(most(s.a, cx - e), least(s.b, cx + e), p.M.c[2]);
            if (under > 0.0f) { const int k = (int)(root(under) * 11.0f * p.sc); px(most(s.a, cx - k), least(s.b, cx + k), p.M.c[1]); }
        }
        if (p.rim && u < 0.84f) { px(s.a, s.a + p.rim - 1, p.rb); px(s.b - p.rim + 1, s.b, p.ra); }
    }
    if (!fur) return;
    // three rows of chest fur
    static const float R[3][3] = { { 27.6f, 6.6f, 4 }, { 31.4f, 7.4f, 5 }, { 35.2f, 6.0f, 4 } };
    for (uint8_t i = 0; i < 3; i++) {
        if (p.tiny && i == 1) continue;
        const float w = R[i][1], z = 2.0f * w / R[i][2];
        p.t.fillRect(cx - p.S(w), hy + p.S(R[i][0] - 1.1f), p.S(2 * w), most(1, p.S(1.2f)), p.M.c[3]);
        for (int k = 0; k < (int)R[i][2]; k++) p.tri((float)(cx + p.S(-w + z * k)), (float)hy, 0, R[i][0], z * 0.5f, R[i][0] + 3.6f, z, R[i][0], p.M.c[3]);
    }
}

// An arm hanging at his side, sg -1 left, 1 right; swing: how far the hand is out.
void armTufts(const Pen& p, float x, int top, int sg, float swing, uint16_t c, int grow, int in) {
    if (p.sleeves) return;
    static const float Y[3] = { 3.5f, 10.0f, 14.5f };
    for (uint8_t i = 0; i < 3; i++) {
        if (p.tiny && i == 2) continue;
        const float y = p.tiny && i ? 12.0f : Y[i], e = 3.2f + y / 22.0f * 2.3f, ed = (float)sg * e + swing * y / 22.0f, g = (float)sg;
        fillTri(p.t, (int)(x + (ed - g * 1.4f) * p.sc), top + p.S(y - 2.1f) - grow, (int)(x + (ed + g * 1.9f) * p.sc) + sg * (grow - in), top + p.S(y + 2.1f) + grow, (int)(x + (ed - g) * p.sc), top + p.S(y + 2.1f) + grow, c);
    }
    if (p.gloves) return;
    static const float K[3] = { -2.4f, 0.2f, 2.6f };
    for (uint8_t i = 0; i < 3; i++) {
        const float X = x + (swing + (float)sg * 0.9f + K[i]) * p.sc;
        fillTri(p.t, (int)(X - 1.4f * p.sc) - grow, top + p.S(20.6f), (int)(X + 0.2f * p.sc), top + p.S(24.4f - fabsf(K[i]) * 0.3f) + grow, (int)(X + 1.5f * p.sc) + grow, top + p.S(20.6f), c);
    }
}
void armDraw(const Pen& p, int cx, int hy, int top, int sg, float swing) {
    const int n = p.S(22.5f);
    if (!DrawBand::has(top - p.kb, top + p.S(25) + p.kb)) return;
    const float q[3] = { (float)sg, swing, p.sleeves ? 1.0f : 0.0f };
    const float x = (float)(cx + sg * p.S(14));
    armTufts(p, x, top, sg, swing, p.key, p.kb, 0);
    const Rows R = rowsOf(arm, q, x, p.sc, n);
    keyRows(p.t, R, top, p.kb, p.key);
    const int hi = (int)x - p.S(1.6f), lo = (int)x + p.S(1.8f), lit = hy + p.S(38);
    Fill px(p.t);
    for (int y = 0; y < n; y++) {
        const int Y = top + y;
        if (!px.row(Y)) continue;
        const Span s = R[y];
        px(s.a, s.b, p.L.c[2]);
        if (Y < lit) px(s.a, least(s.b, hi - 1), p.L.c[3]);
        px(most(s.a, lo + 1), s.b, p.L.c[1]);
        if (p.rim) { if (sg < 0) px(s.a, least(s.b, s.a + p.rim - 1), p.rb); else px(most(s.a, s.b - p.rim + 1), s.b, p.ra); }
    }
    armTufts(p, x, top, sg, swing, sg < 0 ? p.rb : p.ra, 0, 0);
    armTufts(p, x, top, sg, swing, p.L.c[sg < 0 ? 3 : 1], 0, p.rim + 1);
}
// Fur along the underside of an arm held out, and at its end.
void limbTufts(const Pen& p, float x0, float y0, float x1, float y1, float w, uint16_t c, int grow) {
    if (p.sleeves) return;
    const float dx = x1 - x0, dy = y1 - y0, len = root(dx * dx + dy * dy);
    if (len < 8.0f * p.sc) return;
    const float ux = dx / len, uy = dy / len;
    float nx = -uy, ny = ux;                                   // the side facing the floor, or away from the lamp if it is upright
    if (ny < -0.2f || (ny < 0.2f && nx < 0.0f)) { nx = -nx; ny = -ny; }
    const float h = w * 0.5f, a = 1.5f * p.sc + (float)grow, o = 1.9f * p.sc + (float)grow;
    for (uint8_t i = p.tiny ? 1 : 0; i < 3; i++) {
        const float d = len * (0.42f + 0.22f * (float)i), X = x0 + ux * d + nx * (h - 1.0f), Y = y0 + uy * d + ny * (h - 1.0f);
        fillTri(p.t, (int)(X - ux * a), (int)(Y - uy * a), (int)(X + ux * a), (int)(Y + uy * a), (int)(X + ux * a + nx * o), (int)(Y + uy * a + ny * o), c);
    }
    if (p.gloves) return;
    for (int i = -1; i <= 1; i++) {
        const float X = x1 + ux * h * 0.55f + nx * h * 0.62f * (float)i, Y = y1 + uy * h * 0.55f + ny * h * 0.62f * (float)i, r = h + (i ? 0.2f : 1.0f) * p.sc + (float)grow - h * 0.5f;
        fillTri(p.t, (int)(X - nx * a), (int)(Y - ny * a), (int)(X + nx * a), (int)(Y + ny * a), (int)(X + ux * r), (int)(Y + uy * r), c);
    }
}
// An arm held out: one straight limb, lit from the top left like the rest of him.
void limbDraw(const Pen& p, int x0, int y0, int x1, int y1, int w, bool rightSide) {
    limbTufts(p, x0, y0, x1, y1, w, p.key, p.kb);
    wideLine(p.t, x0, y0, x1, y1, w + 2 * p.kb, p.key);
    if (p.rim) { const int o = rightSide ? 1 : -1; wideLine(p.t, x0 + o, y0, x1 + o, y1, w, rightSide ? p.ra : p.rb); }
    wideLine(p.t, x0, y0, x1, y1, w, p.L.c[1]);
    limbTufts(p, x0, y0, x1, y1, w, p.L.c[1], 0);
    const float o = (float)w * 0.13f;
    wideLine(p.t, x0 - o, y0 - o, x1 - o, y1 - o, w * 0.72f, p.L.c[2]);
    if (!p.tiny) wideLine(p.t, x0 - o * 1.7f, y0 - o * 1.7f, x1 - o * 1.7f, y1 - o * 1.7f, w * 0.24f, p.L.c[3]);
}

// A leg from his hip to base (the ankle), its foot dx ahead; then the foot.
void legDraw(const Pen& p, int hipX, int hy, int base, int sg, int dx, int clipTop) {
    const int y0 = most(hy + p.S(38), clipTop), y1 = base + p.S(1);
    const float x = (float)hipX + (sg < 0 ? -5.9f : 5.9f) * p.sc;
    if (y1 <= y0 || !DrawBand::has(y0 - p.kb, y1 + p.kb)) return;
    const float q[1] = { (float)dx / p.sc };
    const int n = y1 - y0;
    const Rows R = rowsOf(leg, q, x, p.sc, n);
    for (int y = 0; y < n; y++) { const Span s = R[y]; hrun(p.t, s.a - p.kb, s.b + p.kb, y0 + y, p.key); }
    const int dark = hy + p.S(41.8f);
    Fill px(p.t);
    for (int y = 0; y < n; y++) if (px.row(y0 + y)) { const Span s = R[y]; px(s.a, s.b, p.M.c[y0 + y < dark ? 1 : 2]); }
}
void footDraw(const Pen& p, int cx, int base, int sg, int dx, bool toesUp) {
    const int y0 = base - p.S(1), h = most(3, p.S(6));
    const float x = (float)cx + (sg < 0 ? -7.9f : 7.1f) * p.sc + (float)dx;
    if (!DrawBand::has(y0 - p.kb - p.S(2), y0 + h + p.kb)) return;
    const int lift = toesUp ? p.S(1.4f) : 0;
    const Rows R = rowsOf(foot, nullptr, x, p.sc, h);
    keyRows(p.t, R, y0 - lift / 2, p.kb, p.key);
    const int hi = p.S(2.6f), lo = p.S(4.4f), sole = most(1, p.S(0.7f));
    Fill px(p.t);
    for (int y = 0; y < h; y++) {
        if (!px.row(y0 + y - lift / 2)) continue;
        const Span s = R[y];
        px(s.a, s.b, y < hi ? p.L.c[3] : y >= h - sole && p.rim ? p.ra : y > lo ? p.L.c[1] : p.L.c[2]);
    }
    if (!p.tiny) for (int k = 1; k <= 2; k++) p.t.fillRect((int)(x + (-6.5f + 13.0f * k / 3.0f) * p.sc), y0 + h - p.S(3.2f) - lift / 2, most(1, p.S(0.8f)), p.S(3.2f), p.key);
}

// ---- hair ---------------------------------------------------------------------------------------
// Seven locks swept to one side. The middle point of each moves with the sway.
const int8_t LOCKS[7][6] = {   // his units times 5
    { -73, 50, -88, 28, -65, 17 }, { -63, 25, -60, -17, -32, 13 }, { -42, 15, -28, -28, -8, 12 },
    { -18, 13, 23, -42, 27, 13 }, { 17, 13, 52, -27, 49, 17 }, { 42, 17, 78, -6, 65, 30 }, { 65, 20, 87, 32, 72, 53 } };
void hairKey(const Pen& p, int hx, int hh, int sx, int sy) {
    for (uint8_t i = 0; i < 7; i++) {
        const int8_t* k = LOCKS[i];
        const int ax = hx + p.S(k[0] * 0.2f), ay = hh + p.S(k[1] * 0.2f), bx = hx + p.S(k[2] * 0.2f) + sx, by = hh + p.S(k[3] * 0.2f) + sy, cx = hx + p.S(k[4] * 0.2f), cy = hh + p.S(k[5] * 0.2f);
        fillTri(p.t, ax - p.kb, ay, bx, by - p.kb - (p.kb >> 1), cx + p.kb, cy, p.key);
        fillTri(p.t, ax - p.kb, ay + p.kb, bx - p.kb, by, bx + p.kb, by, p.key);
        fillTri(p.t, cx + p.kb, cy + p.kb, bx - p.kb, by, bx + p.kb, by, p.key);
    }
}
void hairDraw(const Pen& p, int hx, int hh, int sx, int sy) {
    for (uint8_t i = 0; i < 7; i++) {
        const int8_t* k = LOCKS[i];
        const int o = p.rim * (i < 3 ? 1 : -1), up = p.rim;
        const int ax = hx + p.S(k[0] * 0.2f), ay = hh + p.S(k[1] * 0.2f), bx = hx + p.S(k[2] * 0.2f) + sx, by = hh + p.S(k[3] * 0.2f) + sy, cx = hx + p.S(k[4] * 0.2f), cy = hh + p.S(k[5] * 0.2f);
        if (p.rim) fillTri(p.t, ax, ay, bx, by, cx, cy, i < 3 ? p.rb : p.ra);
        fillTri(p.t, ax + (i < 3 ? o : 0), ay + up, bx + o, by + up + (up >> 1), cx + (i < 3 ? 0 : o), cy + up, p.L.c[2]);
    }
}

// ---- head ----------------------------------------------------------------------------------------
void cheeks(const Pen& p, int hx, int hh, uint16_t c, int grow) {
    static const float K[2][3] = { { 17.5f, 18.2f, 0 }, { 20.5f, 16.2f, 0 } };
    for (int sg = -1; sg <= 1; sg += 2) for (uint8_t i = 0; i < 2; i++)
        fillTri(p.t, hx + sg * p.S(13.0f), hh + p.S(K[i][0] - 2.2f) - grow, hx + sg * (p.S(K[i][1]) + grow), hh + p.S(K[i][0] + 2.0f) + grow, hx + sg * p.S(12.0f), hh + p.S(K[i][0] + 1.8f) + grow, c);
}
void headKey(const Pen& p, int hx, int hh, int earUp) {
    if (!p.dressed) cheeks(p, hx, hh, p.key, p.kb);
    for (int sg = -1; sg <= 1; sg += 2) p.t.fillEllipse(hx + sg * p.S(15.6f), hh + p.S(14) - (sg > 0 ? earUp : 0), p.S(3.1f) + p.kb, p.S(3.8f) + p.kb, p.key);
    if (!p.dressed) keyShape(p.t, head, nullptr, (float)hx, p.sc, hh, p.S(24), p.kb, p.key);
}
void headDraw(const Pen& p, int hx, int hh, int earUp, bool strands) {
    const int n = p.S(24);
    if (!p.dressed) cheeks(p, hx, hh, p.L.c[2], 0);
    const float lx = (float)hx - 5.0f * p.sc, ly = 5.0f * p.sc, rx = 13.4f * p.sc, ry = 7.0f * p.sc;
    Fill px(p.t);
    for (int y = p.dressed ? n : 0; y < n; y++) {
        if (!px.row(hh + y)) continue;
        const Span s = at(head, nullptr, (float)hx, p.sc, y, n);
        px(s.a, s.b, p.L.c[y > p.S(20.6f) ? 1 : 2]);
        const float v = 1.0f - sqr(((float)y - ly) / ry);
        if (v > 0.0f) { const int k = (int)(root(v) * rx); px(most(s.a, (int)lx - k), least(s.b, (int)lx + k), p.L.c[3]); }
        if (p.rim) { px(s.a, s.a + p.rim - 1, p.rb); px(s.b - p.rim + 1, s.b, p.ra); }
    }
    for (int sg = -1; sg <= 1; sg += 2) {
        const int x = hx + sg * p.S(15.6f), y = hh + p.S(14) - (sg > 0 ? earUp : 0), a = p.S(3.1f), b = p.S(3.8f);
        if (p.rim) p.t.fillEllipse(x, y, a, b, sg < 0 ? p.rb : p.ra);
        p.t.fillEllipse(x - sg * p.rim, y, a, b, p.M.c[2]);
        p.t.fillEllipse(x + sg * p.S(0.4f), y, most(1, p.S(1.5f)), most(1, p.S(2.1f)), EAR_IN);
    }
    if (strands && !p.tiny) {
        static const float K[3][2] = { { -13.6f, 9 }, { -13.0f, 13 }, { -12.6f, 5.4f } };
        for (uint8_t i = 0; i < 3; i++) for (int sg = -1; sg <= 1; sg += 2)
            fillTri(p.t, hx + sg * p.S(K[i][0]), hh + p.S(K[i][1]), hx + sg * p.S(K[i][0] + 0.8f), hh + p.S(K[i][1] + 2.8f), hx + sg * p.S(K[i][0] + 1.7f), hh + p.S(K[i][1]), p.L.c[1]);
    }
}
// The bangs, and the face under them: hx is his head, fx his face, a touch
// further round when he is looking somewhere.
void faceDraw(const Pen& p, int hx, int fx, int hh, bool bangs, bool blush, bool chin) {
    TFT_eSPI& t = p.t;
    if (!p.dressed) {
    t.fillRoundRect(hx - p.S(12) + (fx - hx) / 2, hh + p.S(2), p.S(24), p.S(19), p.S(5), p.M.c[2]);
    if (bangs) {
        static const float K[4][3] = { { -10.6f, -6.4f, 3.6f }, { -6.0f, -0.6f, 3.0f }, { -0.2f, 5.2f, 3.4f }, { 5.6f, 10.4f, 3.8f } };
        for (uint8_t i = 0; i < 4; i++) p.tri((float)hx, (float)hh, K[i][0], 1.6f, (K[i][0] + K[i][1]) * 0.5f + 0.8f, K[i][2] + 0.6f, K[i][1], 1.6f, p.L.c[2]);
    }
    t.fillRoundRect(fx - p.S(9), hh + p.S(7), p.S(18), p.S(11), p.S(4), p.T.c[2]);
    t.fillEllipse(fx, hh + p.S(16.6f), p.S(9.6f), p.S(5.8f), p.T.c[2]);
    t.fillRect(fx - p.S(8.4f), hh + p.S(11.5f), 2 * p.S(8.4f), p.S(3.1f), p.T.c[1]);   // the shades' shadow
    if (chin && !p.tiny) {
        static const float K[4][2] = { { -4.5f, 1.8f }, { -1.4f, 2.8f }, { 1.8f, 2.6f }, { 4.8f, 1.6f } };
        for (uint8_t i = 0; i < 4; i++) p.tri((float)fx, (float)hh, K[i][0] - 1.8f, 22.4f, K[i][0], 24.4f + K[i][1], K[i][0] + 1.8f, 22.4f, p.L.c[2]);
    }
    }
    if (blush) for (int sg = -1; sg <= 1; sg += 2) t.fillEllipse(fx + sg * p.S(8.8f), hh + p.S(14.6f), p.S(2.4f), most(1, p.S(1.3f)), BLUSH);
    // his brow, one ridge right across
    const int y0 = hh + p.S(4), y1 = hh + p.S(6.6f);
    for (int y = y0; y < y1 && !p.dressed; y++) { const int k = p.S(11.6f + (float)(y - y0) / (float)most(1, y1 - y0 - 1)); hrun(t, fx - k, fx + k - 1, y, p.L.c[2]); }
}
// Between the brim and the beard: his fur, his brow right across, the dark
// round his eyes, his skin and the shadow on it, and nothing painted twice.
void wornDraw(const Pen& p, int hx, int fx, int hh) {
    const int sk = p.S(9);
    int e[10];
    const YzCol key = yzCol(p.key), fur = yzCol(p.L.c[2]), dark = yzCol(p.M.c[2]), skin = yzCol(p.T.c[2]), shut = yzCol(p.T.c[1]);
    YzCol c[9] = { key, yzCol(p.rb), yzCol(p.L.c[3]), fur, 0, fur, fur, yzCol(p.ra), key };
    e[3] = (hx + fx) / 2 - p.S(12); e[4] = e[5] = fx; e[6] = e[3] + p.S(24);
    const YzPen pen;
    for (int y = p.S(3); y < p.S(22); y++) {
        const int u = (int)((float)y / p.sc * 2.0f);          // half units down
        const Span s = at(head, nullptr, (float)hx, p.sc, y, p.S(24));
        if (u > 12) { c[3] = c[5] = dark; e[4] = fx - sk; e[5] = fx + sk; }
        if (u > 20) c[2] = fur;
        c[4] = u > 22 && u < 29 ? shut : skin;
        e[1] = s.a; e[0] = s.a - p.kb; e[2] = s.a + p.rim; e[8] = s.b + 1; e[7] = e[8] - p.rim; e[9] = e[8] + p.kb;
        const int in = u > 32 ? 4 : 0;
        yzRow(pen, hh + y, e + in, c + in, 9 - 2 * in);
    }
}
void nose(const Pen& p, int fx, int hh) {
    p.t.fillEllipse(fx, hh + p.S(13.4f), p.S(2.5f), most(1, p.S(1.7f)), DARK_FUR);
    p.t.drawFastHLine(fx - p.S(1.2f), hh + p.S(12.4f), most(1, p.S(1)), NOSE_HI);
}
void brows(const Pen& p, int fx, int hh, float tilt, float up, bool cocked) {
    for (int sg = -1; sg <= 1; sg += 2) {
        const float b = tilt == 0.0f ? (sg > 0 ? -0.6f : 0.3f) : 0.0f;
        const int y = hh + p.S(3.4f + up) - (sg > 0 && cocked ? p.S(1.6f) : 0);
        wideLine(p.t, fx + sg * p.S(10.4f), y - p.S(tilt * 0.9f) - p.S(b), fx + sg * p.S(3.8f), y + p.S(tilt * 1.3f), most(2, p.S(1.9f)), DARK_FUR);
    }
}
// His shades. shut: bit 0 the left lens is dark (a blink, a wink), bit 1 the
// right. lid: how far his eyelids are down behind them.
void shades(const Pen& p, int fx, int sy, uint16_t col, uint8_t shut, float lid, uint32_t now, uint8_t room) {
    TFT_eSPI& t = p.t;
    const int y0 = sy + p.S(5.4f), n = p.S(8.2f);
    if (!DrawBand::has(y0, y0 + n)) return;
    const uint16_t G[5] = { TFT_BLACK, Theme::blend(TFT_BLACK, col, 36), Theme::blend(TFT_BLACK, col, 72), Theme::blend(TFT_BLACK, col, 150), Theme::blend(col, TFT_WHITE, 100) };
    t.fillRect(fx - p.S(2), sy + p.S(7), p.S(4) + 1, most(1, p.S(1.8f)), TFT_BLACK);
    const int per = most(3, p.S(7)), band = p.S(3), slide = (int)((now % 5200u) / 743u) * p.S(0.5f);
    const uint16_t lit = light().a;
    for (int sg = -1; sg <= 1; sg += 2) {
        const float f0[2] = { (float)sg, 0.0f }, f1[2] = { (float)sg, 1.1f };
        const bool dark = shut & (sg < 0 ? 1 : 2);
        const int gx = fx + (sg < 0 ? -p.S(10.6f) : p.S(3.6f)) + slide + p.S(3);
        Fill px(t);
        for (int y = 0; y < n; y++) {
            if (!px.row(y0 + y)) continue;
            const Span o = at(lens, f0, (float)fx, p.sc, y, n);
            px(o.a, o.b, TFT_BLACK);
            if (dark) continue;
            const Span s = at(lens, f1, (float)fx, p.sc, y, n);
            if (s.b - s.a < 1) continue;
            const int v = y0 + y - sy;
            if (lid > 0.0f && v < p.S(5.0f + lid * 5.6f)) { px(s.a, s.b, v + 1 >= p.S(5.0f + lid * 5.6f) ? TFT_BLACK : p.L.c[1]); continue; }
            const uint8_t base = v >= p.S(10.2f) ? 3 : v < p.S(7.6f) ? 1 : 2;
            px(s.a, s.b, G[base]);
            // slanted streaks, sliding with nothing: a reflection holds still
            int off = (s.a - fx + 64 * per + v * 9 / 20) % per;
            for (int x = s.a - off; x <= s.b; x += per) px(most(s.a, x), least(s.b, x + band - 1), G[base + 1]);
            // the room in the glass
            const int u0 = s.a - fx, u1 = s.b - fx;
            if (room == R_RAIN) {
                for (int u = u0; u <= u1; u++) { const int k = ((u % 11) + 11) % 11; if ((k == 0 || k == 8) && (v + 99 - (int)((now / 60u) % 9u) + (u + 60) * 3) % 9 < 4) px(fx + u, fx + u, lit); }
            } else if (room == R_FIRE) {
                if (v > p.S(8.6f)) for (int u = u0; u <= u1; u++) { int w = (int)((u * 23 + (int)(now >> 2)) & 63); if (w > 31) w = 63 - w; if (v > p.S(9.0f) + w * p.S(2) / 31) px(fx + u, fx + u, lit); }
            } else if (room == R_REEF) {
                for (int u = u0; u <= u1; u++) { int w = (int)((u * 5 + (int)(now >> 4)) & 63); if (w > 31) w = 63 - w; if ((v * 2 + w / 5) % 9 == 0) px(fx + u, fx + u, lit); }
            }
            const int g = y0 + y - (sy + p.S(5.6f));
            if (g >= 0 && g < p.S(8)) {
                const int x = gx - (g * 3) / 5;
                px(most(s.a, x), least(s.b, x + most(1, p.S(1.3f)) - 1), TFT_WHITE);
                px(most(s.a, x + p.S(2.4f)), least(s.b, x + p.S(2.4f) + most(1, p.S(0.6f)) - 1), TFT_WHITE);
            }
        }
        if (!dark && lid == 0.0f && room >= R_MOON) t.fillCircle(fx + sg * p.S(6.6f) + p.S(1.6f), sy + p.S(10.4f), most(1, p.S(0.9f)), room == R_MOON ? (uint16_t)TFT_WHITE : lit);
    }
}
// wink: the left one is shut.
void eyes(const Pen& p, int fx, int y, int px, int py, bool wink = false) {
    for (int sg = -1; sg <= 1; sg += 2) {
        if (wink && sg < 0) {
            const int x = fx - p.S(5.9f), w = p.S(3.3f), a = y + p.S(0.9f), b = y - p.S(1.3f), k = most(2, p.S(1.6f));
            wideLine(p.t, x - w, a, x, b, k, TFT_BLACK); wideLine(p.t, x, b, x + w, a, k, TFT_BLACK);
            continue;
        }
        p.t.fillEllipse(fx + sg * p.S(5.9f), y, p.S(2.8f), p.S(2.7f), TFT_WHITE);
        p.t.fillCircle(fx + sg * p.S(5.9f) + px, y + py, most(1, p.S(1.0f)), TFT_BLACK);
    }
}

// ---- size ------------------------------------------------------------------------------------------
// His hair sits closer to his head than it used to, which left him that much
// shorter than the room every screen had made for him. Everybody draws him
// this much bigger than they ask for, from the soles up.
constexpr float GROW = 1.07f;

// ---- mouth ---------------------------------------------------------------------------------------
enum Mouth : uint8_t { M_SMILE, M_TALK, M_SMIRK, M_LAUGH, M_WAVY, M_OH, M_FLAT, M_YAWN, M_GRIN, M_FROWN };
// Flat on top, round below: one clean row of teeth, then his tongue.
void bigMouth(const Pen& p, int fx, int hh, float w, float y0, float h, float ty, float tw, float th) {
    const int n = most(3, p.S(h)), top = hh + p.S(y0), tooth = most(2, p.S(1.5f)), c = hh + p.S(ty), rx = p.S(tw), ry = p.S(th);
    Fill px(p.t);
    for (int y = 0; y < n; y++) {
        if (!px.row(top + y)) continue;
        const int a = (int)((float)p.S(w) * root(1.0f - sqr((float)y / (float)(n - 1)) * 0.94f));
        if (y < tooth) { px(fx - a, fx + a - 1, TFT_WHITE); continue; }
        px(fx - a, fx + a - 1, TFT_BLACK);
        const int d = top + y - c;
        if (ry > 0 && d >= -ry && d <= ry) { const int k = least(a - 1, (int)(root(1.0f - sqr((float)d / (float)ry)) * (float)rx)); px(fx - k, fx + k, TONGUE); }
    }
    hrun(p.t, fx - p.S(w), fx + p.S(w) - 1, top - 1, TFT_BLACK);
}
void mouth(const Pen& p, int fx, int hh, uint8_t k, uint32_t now, float open = 1.0f) {
    TFT_eSPI& t = p.t;
    const int w3 = most(2, p.S(1.2f));
    if (k == M_TALK) {
        static const uint8_t V[4] = { 0, 1, 2, 1 };
        const uint8_t v = V[(now / 120u) % 4u];
        if (v == 0) t.fillEllipse(fx, hh + p.S(18.2f), p.S(3.4f), most(1, p.S(2.2f)), TFT_BLACK);
        else if (v == 1) bigMouth(p, fx, hh, 7.6f, 15.8f, 5.0f, 20.8f, 4.6f, 1.6f);
        else bigMouth(p, fx, hh, 7.0f, 15.4f, 8.0f, 21.6f, 4.4f, 2.4f);
    } else if (k == M_SMIRK) {
        wideLine(t, fx - p.S(4), hh + p.S(18.6f), fx + p.S(2), hh + p.S(18.8f), w3, TFT_BLACK);
        wideLine(t, fx + p.S(2), hh + p.S(18.8f), fx + p.S(6.4f), hh + p.S(16.4f), w3, TFT_BLACK);
    } else if (k == M_LAUGH) bigMouth(p, fx, hh, 8.4f, 14.8f, 8.6f, 21.8f, 5.0f, 2.6f);
    else if (k == M_GRIN) bigMouth(p, fx, hh, 7.6f, 16.0f, 5.0f, 0, 0, 0);
    else if (k == M_WAVY) {
        for (int x = -p.S(5.4f); x <= p.S(5.4f); x++) t.drawFastVLine(fx + x, hh + p.S(18.6f) + (int)lroundf(sinf((float)x / p.sc * 1.5f) * 0.7f * p.sc), most(2, p.S(0.9f)), TFT_BLACK);
        t.fillEllipse(fx + p.S(12.4f), hh + p.S(2.4f) + (int)((now / 40u) % (uint32_t)most(1, p.S(4))), most(1, p.S(1)), most(1, p.S(1.5f)), c332(4, 6, 3));   // a bead of sweat
    } else if (k == M_OH || k == M_YAWN) {
        const float a = k == M_OH ? 2.8f : 4.6f * open, b = k == M_OH ? 3.6f : 4.4f * open;
        t.fillEllipse(fx, hh + p.S(18.5f), most(1, p.S(a)), most(1, p.S(b)), TFT_BLACK);
        if (b > 2.0f) t.fillEllipse(fx, hh + p.S(18.5f + b * 0.6f), most(1, p.S(a * 0.64f)), most(1, p.S(b * 0.34f)), TONGUE);
    } else if (k == M_FLAT) wideLine(t, fx - p.S(5), hh + p.S(18.4f), fx + p.S(4.6f), hh + p.S(18.4f), w3, TFT_BLACK);
    else if (k == M_FROWN) {
        wideLine(t, fx - p.S(5), hh + p.S(20), fx, hh + p.S(17.6f), w3, TFT_BLACK);
        wideLine(t, fx, hh + p.S(17.6f), fx + p.S(5), hh + p.S(20), w3, TFT_BLACK);
    } else bigMouth(p, fx, hh, 7.6f, 15.8f, 5.6f, 20.8f, 4.6f, 1.6f);
}

// ---- how he holds himself --------------------------------------------------------------------------
// Everything that moves on its own, worked out from the clock alone: a banded
// board draws him more than once a frame and must get the same Squachy each time.
struct Pose {
    float dip, chest, head, arm;                // sunk by, chest out by, head down by, arms down by (pixels, except chest)
    float hip, headX, face, hairX, hairY, ear;  // sideways shifts
    float legL, legR, stepL, stepR, swing;      // a walk: feet up, feet forward, hands
};
Pose breathing(uint32_t now, float sc, bool plain) {
    Pose q; memset(&q, 0, sizeof q);
    const float T = 6.2831853f, a = (float)(now % 3400u) / 3400.0f * T;
    q.dip   = (1.0f - cosf(a)) * 0.75f * sc;
    q.chest = (1.0f + cosf(a)) * 0.55f;
    q.head  = (1.0f - cosf(a - 0.776f)) * 0.5f * sc;
    q.arm   = (1.0f - cosf(a - 1.201f)) * 0.8f * sc;
    q.hairY = sinf(a - 1.663f) * 0.7f * sc;
    q.hairX = sinf((float)(now % 6800u) / 6800.0f * T) * 0.9f * sc;
    const uint32_t s = now % 11000u;
    if (s > 9200u) { const float k = sinf((float)(s - 9200u) / 1800.0f * 3.1415927f); q.dip += k * 1.6f * sc; q.head += k * 1.4f * sc; q.arm = k * 1.6f * sc; }   // a sigh
    if (!plain) return q;                       // dressed: his clothes are cut for him standing square
    const float w = sinf((float)(now % 9200u) / 9200.0f * T) * 2.0f;
    q.hip   = (w > 1.0f ? 1.0f : w < -1.0f ? -1.0f : w) * 1.3f * sc;
    q.headX = -q.hip * 0.5f;
    const uint32_t g = now % 7600u;             // now and then he looks around
    const float side = g > 3192u && g < 4712u ? 1.0f : g > 5624u && g < 6688u ? -1.0f : 0.0f;
    q.face = side * 1.8f * sc; q.headX += side * 0.8f * sc;
    if (now % 5200u > 4700u && (now / 90u) % 2u) q.ear = sc;
    return q;
}
Pose walking(uint32_t now, float sc, int dir, bool plain) {
    Pose q; memset(&q, 0, sizeof q);
    const float ph = (float)(now % 760u) / 760.0f * 6.2831853f, s = sinf(ph), c = cosf(ph), d = (float)dir;
    q.legL = s > 0 ? s * 5.0f * sc : 0; q.legR = s < 0 ? -s * 5.0f * sc : 0;
    q.stepL = -d * c * 5.0f * sc; q.stepR = -q.stepL;     // the foot in the air is the one going forward
    q.dip = fabsf(c) * 2.2f * sc;
    q.swing = d * c * 4.0f;                                // hands against the feet
    q.head = fabsf(cosf(ph - 0.5f)) * sc;
    q.hairX = -d * (2.2f + fabsf(c)) * sc; q.hairY = -fabsf(s) * 0.6f * sc;
    if (plain) { q.face = d * 2.4f * sc; q.headX = d * 2.0f * sc; q.hip = d * 0.6f * sc; }
    return q;
}

// Looks he pulls while nothing is going on. A small dip first, like an actor
// taking a breath, then past it and back.
enum Face : uint8_t { F_NONE, F_SMIRK, F_SUS, F_PROUD, F_PEEK, F_LAUGH, F_WORRIED };
struct Act { uint8_t face; float k, dip; };    // k: how much of it, dip: the wind-up
Act idleAct(uint32_t now) {
    const uint32_t SLOT = 19000u, HOLD = 2600u, slot = now / SLOT;
    uint32_t h = slot * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    const uint32_t from = slot * SLOT + 3000u + h % 12000u;
    Act a = { F_NONE, 0, 0 };
    if (now < from || now >= from + HOLD) return a;
    const uint32_t e = now - from;
    static const uint8_t WHICH[8] = { F_SMIRK, F_SUS, F_PROUD, F_PEEK, F_LAUGH, F_SMIRK, F_WORRIED, F_PEEK };
    if (e < 180u) { a.dip = sinf((float)e / 180.0f * 3.1415927f); return a; }
    a.face = WHICH[(h >> 21) & 7u];
    const float in = least(1.0f, (float)(e - 180u) / 380.0f), out = least(1.0f, (float)(HOLD - e) / 260.0f);
    a.k = (in < 1.0f ? 1.0f - (1.0f - in) * (1.0f - in) * (1.0f - in) * cosf(in * 7.0f) : 1.0f) * out;
    return a;
}
}   // namespace Look
