// The Legend's aura: living fire that hugs him, drawn a row at a time. Included by squachy.cpp
// inside its namespace. A pure function of `now`: banded boards draw a frame more than once.
//
// The body follows his own outline, whatever he is doing and wearing: the last drawing of him
// left it in outline_trace.h, and each colour is that outline let out a little further, reaching
// higher than it does sideways, as fire does. There is never a hole between him and it. Up it go
// the licks: each starts low on his side, climbs, curls in, and lets go near the top. Everything
// is drawFastHLine, which on every board is one short fill; the old one was ~230 triangles.
#pragma once

static const uint16_t AURA_COL[5] = { yz565(0, 36, 170), yz565(0, 109, 255), yz565(146, 255, 255), yz565(255, 255, 170), yz565(255, 182, 0) };   // against him .. the outer edge

// Half his width at rest, in tenths of a unit, every 4 units up from the floor: his outline
// until he has been drawn once, and for a second visitor standing where the first one's was kept.
static const uint8_t AURA_REST[16] = { 140, 145, 162, 190, 200, 198, 185, 178, 166, 165, 178, 172, 160, 140, 110, 60 };
static OutlineTrace::Slot s_auraWas[2];          // his, and a visitor's
// A lazy wave without sinf: -1..1, period 1, smooth enough for fire.
static float auraWave(float p) {
    p -= floorf(p);
    const float t = p < 0.5f ? p * 4.0f - 1.0f : 3.0f - p * 4.0f;
    return t * (1.5f - 0.5f * t * t);
}

// The same in whole numbers: p in 65536ths of a period, back in 4096ths. The rows of fire are
// drawn with these, hundreds of them a frame, and the C5 has no hardware for the other kind.
static int32_t auraWaveQ(int32_t p) {
    p &= 0xFFFF;
    const int32_t t = p < 0x8000 ? (p >> 2) - 4096 : 12288 - (p >> 2);
    return t * (6144 - ((t * t) >> 13)) / 4096;
}

static float auraSurge(uint32_t now) {          // 0..1: one surge every 6.4 s, up fast and down slow
    const uint32_t ph = now % 6400u;
    if (ph >= 700u) return 0.0f;
    return ph < 150u ? (float)ph / 150.0f : 1.0f - (float)(ph - 150u) / 550.0f;
}
static uint16_t auraKey(uint32_t now, Mood m) {  // his outline while it burns
    if (m == Mood::SLEEPY)  return AURA_COL[0];
    if (m == Mood::SHOCKED) return ((now / 110u) & 1u) ? AURA_COL[2] : AURA_COL[1];
    return auraSurge(now) > 0.5f ? AURA_COL[2] : AURA_COL[1];
}

// One lick: from (x, y) up `len` pixels, `hw` wide at its foot, curling to `lean`; the part below `from` has let go.
static void auraLick(TFT_eSPI& t, float x, int y, int len, float hw, float lean, float from, uint16_t rim, uint16_t heart) {
    if (len < 3) return;
    // In 4096ths from here on.
    const int32_t X = (int32_t)(x * 4096.0f), W = (int32_t)(hw * 4096.0f), L = (int32_t)(lean * 256.0f), F = (int32_t)(from * 4096.0f);
    const int32_t per = 65536 / len, fat = from > 0.0f ? (int32_t)(4096.0f / (0.35f * (1.0f - from))) : 0;
    for (int r = (int)(from * (float)len); r < len; r++) {
        const int32_t f = (r * per) >> 4;
        // Fat a third of the way up, a point at both ends once it is loose.
        int32_t w = (W >> 6) * (4096 - f) >> 6;
        if (fat) { const int32_t g = (f > F ? f - F : 0) * fat >> 12; if (g < 4096) w = (w >> 6) * g >> 6; }
        const int32_t cx = X + ((L * ((6554 * ((f * f) >> 12) - 2458 * f) >> 12)) >> 8);     // back a little, then over
        const int x0 = (int)((cx - w) / 4096), n = (int)(w >> 11) + 1;
        t.drawFastHLine(x0, y - r, n, rim);
        if (n >= 5 && f < 2867) t.drawFastHLine(x0 + n / 4, y - r, n - n / 2, heart);
    }
}

static void auraBack(TFT_eSPI& t, int cx2, int ground, uint32_t now, Mood m, float scale) {
    typedef OutlineTrace::P Trace;
    enum : int { ROWS = OutlineTrace::ROWS };
    if (scale < 0.3f) return;
    const bool asleep = m == Mood::SLEEPY, alarm = m == Mood::SHOCKED;
    const float surge = alarm ? 1.0f : asleep ? 0.0f : auraSurge(now);
    const float sp = alarm ? 1.8f : asleep ? 0.45f : 1.0f;
    const float unit = scale;
    OutlineTrace::Slot& was = s_auraWas[s_auraOverride >= 0 ? 1 : 0];
    if (now - was.at > 600u || abs(cx2 - was.cx) > (int)(8.0f * scale)) for (int i = 0; i < ROWS; i++) {
        const int j = i >> 2;
        const int w = j < 15 ? (AURA_REST[j] * (4 - (i & 3)) + AURA_REST[j + 1] * (i & 3)) / 10 : -1;
        was.l[i] = (int8_t)(w < 0 ? 127 : -w); was.r[i] = (int8_t)(w < 0 ? -127 : w);
        if (i >= OutlineTrace::HEAD) { was.il[i - OutlineTrace::HEAD] = 127; was.ir[i - OutlineTrace::HEAD] = -127; }
    }
    was.at = now; was.cx = (int16_t)cx2;

    // His outline let out by OUT[b], in sixteenths of a unit: every row reaches the ones round
    // it by a circle's worth, and the ones above by one stretched upward.
    static const float OUT[4] = { 3.6f, 2.8f, 2.0f, 1.1f };
    enum : int { UP = 7, DOWN = 5 };
    int16_t arc[4][UP + DOWN + 1];
    int8_t from[4], to[4];                       // the rows each one can reach at all
    for (uint8_t b = 0; b < 4; b++) {
        const float o = OUT[b] + (asleep ? -0.8f : 0.9f * surge);
        from[b] = 0; to[b] = 0;
        for (int d = -UP; d <= DOWN; d++) {
            const float v = d < 0 ? (float)d * 0.72f : (float)d, q = o * o - v * v;
            if (q <= 0.0f) continue;
            arc[b][d + UP] = (int16_t)(sqrtf(q) * 16.0f);
            if (d < from[b]) from[b] = (int8_t)d;
            if (d > to[b]) to[b] = (int8_t)d;
        }
    }
    struct Reach { int l, r, il, ir; };          // il .. ir: the gap between two raised arms, if il < ir
    auto reach = [&](int row, uint8_t b) {
        Reach o = { 32000, -32000, -32000, 32000 };
        const int first = row + from[b] < 0 ? 0 : row + from[b], last = row + to[b] >= ROWS ? ROWS - 1 : row + to[b];
        for (int i = first; i <= last; i++) {
            if (was.l[i] > was.r[i]) continue;
            const int c = arc[b][i - row + UP];
            const int l = was.l[i] * 4 - c, r = was.r[i] * 4 + c;
            if (l < o.l) o.l = l;
            if (r > o.r) o.r = r;
            if (i < OutlineTrace::HEAD) { o.il = 32000; continue; }
            const int a = was.il[i - OutlineTrace::HEAD] * 4 + c, z = was.ir[i - OutlineTrace::HEAD] * 4 - c;
            if (a > o.il) o.il = a;
            if (z < o.ir) o.ir = z;
        }
        if (o.ir - o.il < 96) o.il = 32000;                               // between two tufts of hair: not a gap
        return o;
    };
    // How far out the fire stands at a height, one side or the other.
    auto side = [&](float yy, int sg) {
        const Reach o = reach((int)yy, 0);
        return o.l > o.r ? 0.0f : (float)(sg < 0 ? -o.l : o.r) * 0.0625f;
    };
    int top = ROWS - 1;
    while (top > 0 && was.l[top] > was.r[top]) top--;
    top += UP;
    const float tm = (float)(now % 60000u) * 0.001f * sp;
    const uint16_t rim = asleep ? AURA_COL[1] : AURA_COL[4], heart = asleep ? AURA_COL[2] : AURA_COL[3];

    // The light he throws on the floor.
    for (int i = 0, fy = (int)(2.6f * scale); i <= 2 * fy; i++) {
        const float v = (float)(i - fy) / (float)(fy + 1), r = 1.0f - v * v * (0.45f + 0.55f * v * v);
        const int w = (int)((22.0f + 1.5f * auraWave(tm * 0.8f)) * r * scale);
        t.drawFastHLine(cx2 - w, ground + i - fy, 2 * w, AURA_COL[0]);
        if (i & 1) t.drawFastHLine(cx2 - w * 3 / 4, ground + i - fy, w * 3 / 2, AURA_COL[1]);
    }

    // The licks up his sides: rooted in the body, so only what stands clear shows.
    for (uint8_t k = 0; k < 18; k++) {
        const int sg = (k & 1) ? -1 : 1;
        float p = tm * 0.62f + (float)(k / 2) / 9.0f + (sg < 0 ? 0.0555f : 0.0f);
        const uint32_t turn = (uint32_t)p; p -= (float)turn;
        const uint32_t h = yzHash(turn * 31u + k * 7u);
        const float yy = 2.0f + 46.0f * p;                                         // how far up him it has climbed
        const float grow = p < 0.3f ? p / 0.3f : 1.0f;
        const float ln = (9.0f + (float)(h & 3u) + 4.0f * surge) * grow * (asleep ? 0.5f : 1.0f) * scale;
        const float from = p > 0.74f ? (p - 0.74f) / 0.26f * 0.8f : 0.0f;
        const float x = (float)cx2 + (float)sg * (side(yy, sg) - 1.6f) * scale;
        const float lean = (float)sg * (3.6f - 7.0f * p + 1.5f * auraWave(tm * 0.9f + (float)k * 0.37f)) * scale;
        auraLick(t, x, ground - (int)(yy * unit), (int)ln, (2.5f + 0.7f * (float)((h >> 3) & 1u)) * grow * scale, lean, from, rim, heart);
    }
    // The crown: licks that never let go, swaying over whatever is highest there.
    int8_t peak[5] = { -1, -1, -1, -1, -1 };
    for (int row = top, left = 5; row > 20 && left; row--) {
        const Reach o = reach(row, 1);
        for (int k = 0; k < 5; k++) if (peak[k] < 0 && o.l < (k - 2) * 88 && o.r > (k - 2) * 88 && !(o.il < (k - 2) * 88 && o.ir > (k - 2) * 88)) { peak[k] = (int8_t)row; left--; }
    }
    for (uint8_t k = 0; k < 5; k++) {
        if (peak[k] < 0) continue;
        const float a = (float)k * 0.5f - 1.0f, mid = 1.0f - a * a;
        const float fl = auraWave(tm * 1.3f + (float)k * 0.41f), sw = auraWave(tm * 0.7f + (float)k * 0.23f);
        const float ln = (7.0f + 3.0f * mid + 2.5f * fl + 4.0f * surge) * (asleep ? 0.45f : 1.0f) * scale;
        auraLick(t, (float)cx2 + a * 11.0f * scale, ground - (int)((float)(peak[k] - 1) * unit), (int)ln, 3.0f * scale,
                 (a * -3.0f + 2.5f * sw) * scale, 0.0f, rim, heart);
    }

    // The body: a row at a time, the widest colour first. Its edge ripples upward, and
    // every other row the colours step in a little: at arm's length that is a soft edge.
    const uint16_t band[4] = { heart, AURA_COL[2], AURA_COL[1], AURA_COL[0] };
    Reach hi[4], lo[4];
    int at = -100;
    // A row's own sums are whole numbers: heights in 65536ths of a unit, distances in 4096ths.
    const int32_t perPx = (int32_t)(65536.0f / unit), K = (int32_t)(scale * 1024.0f + 0.5f);
    const float rise = tm * 0.75f, roll = tm * 0.5f;
    const int32_t riseQ = (int32_t)((rise - floorf(rise)) * 65536.0f), rollQ = (int32_t)((roll - floorf(roll)) * 65536.0f);
    auto lick = [](int32_t q) {                  // how far the edge licks out: q² x 1.5, cut short near the end
        q = (q & 0xFFFF) >> 4;
        int32_t v = (q * q) >> 12;
        if (q > 3523) v = v * (((4096 - q) * 7270) >> 10) >> 12;
        return v + (v >> 1) - 1229;
    };
    for (int y = ground - (int)((float)top * unit); y <= ground; y++) {
        if (!DrawBand::has(y, y + 1)) continue;
        const int32_t yy = (ground - y) * perPx;
        const int row = (int)(yy >> 16);
        if (row != at) for (uint8_t b = 0; b < 4; b++) { hi[b] = row + 1 == at ? lo[b] : reach(row + 1, b); lo[b] = reach(row, b); }
        at = row;
        const int32_t up = yy >> 6, ql = ((up * 213) >> 6) - riseQ;
        const int32_t sm = auraWaveQ(((up * 184) >> 6) - rollQ) * 1229 >> 12;
        const int32_t rl = lick(ql) + sm, rr = lick(ql + 0x8000) - sm;
        const int32_t comb = (y & 1) ? 1638 : 0, f = (yy & 0xFFFF) >> 8;
        for (uint8_t b = 0; b < 4; b++) {
            Reach p = lo[b], q = hi[b];
            if (p.l > p.r && q.l > q.r) break;
            // Past the last row it comes to a point; between two raised arms, to two stubs.
            if (q.l > q.r) { q = p; if (p.il >= p.ir) q.l = q.r = (p.l + p.r) / 2; }
            else if (p.l > p.r) { p = q; if (q.il >= q.ir) p.l = p.r = (q.l + q.r) / 2; }
            const int32_t in = comb * b, l = p.l * 256 + (q.l - p.l) * f, r = p.r * 256 + (q.r - p.r) * f;
            const int x0 = cx2 + (int)((l - rl + in) / 64 * K / 65536), x1 = cx2 + (int)((r + rr - in) / 64 * K / 65536);
            if (x1 <= x0) continue;
            const Reach& g = f < 128 ? p : q;
            const int g0 = g.il < g.ir ? cx2 + (int)(g.il * K / 16384) : 0, g1 = g.il < g.ir ? cx2 + (int)(g.ir * K / 16384) : 0;
            if (g1 > g0 + 1 && g0 > x0 && g1 < x1) { t.drawFastHLine(x0, y, g0 - x0 + 1, band[b]); t.drawFastHLine(g1, y, x1 - g1 + 1, band[b]); }
            else t.drawFastHLine(x0, y, x1 - x0 + 1, band[b]);
        }
    }

    if (alarm) for (uint8_t k = 0; k < 2; k++) {   // startled: two rings of light chasing outward along the floor
        const uint32_t ph = (now + (uint32_t)k * 260u) % 520u;
        const int rx = (int)((18.0f + (float)ph * 14.0f / 520.0f) * scale);
        t.drawEllipse(cx2, ground - 1, rx, (rx * 5) / 27, ph < 300u ? AURA_COL[3] : AURA_COL[4]);
    }
    if (!asleep) for (uint8_t i = 0; i < 10; i++) {             // embers, let go by the edge, drifting up beside him and dying
        const uint32_t tt = (alarm ? now * 2u : now) + (uint32_t)i * 163u, ph = tt % 1630u, h = yzHash(tt / 1630u * 19u + i);
        const float f = (float)ph / 1630.0f, y0 = (float)((h >> 8) % 44u);
        const int side_ = (h & 1u) ? 1 : -1;
        const int x = cx2 + side_ * (int)((side(y0, side_) + 3.0f * f + auraWave(f * 2.0f + (float)i * 0.3f)) * scale);
        const int y = ground - (int)((y0 + 22.0f * f) * unit), z = f < 0.35f ? 3 : f < 0.75f ? 2 : 1;
        t.fillRect(x, y, z, z, f < 0.5f ? AURA_COL[3] : AURA_COL[4]);
    }

    // The fire is done with it: his outline is kept afresh as he is drawn. (On the board that
    // paints in two passes, only the rows this one can.)
    for (int i = 0; i < ROWS; i++) if (DrawBand::has(ground - (int)((float)(i + 1) * unit), ground - (int)((float)i * unit) + 1)) {
        was.l[i] = 127; was.r[i] = -127;
        if (i >= OutlineTrace::HEAD) { was.il[i - OutlineTrace::HEAD] = -127; was.ir[i - OutlineTrace::HEAD] = 127; }
    }
    Trace::s = &was; Trace::cx = cx2; Trace::ground = ground; Trace::k = (int32_t)(1024.0f / scale); Trace::on = true;
}

// In front of him: a bolt of lightning, now and then, that walks down his side for a tenth of a second.
static void auraFront(TFT_eSPI& t, int cx2, int hy, int ground, uint32_t now, Mood m, float scale) {
    (void)ground;
    if (m == Mood::SLEEPY ) return;
    auto S = [scale](int v) { return (int)(v * scale); };
    const uint32_t per = m == Mood::SHOCKED ? 450u : 1900u, ph = now % per;
    if (ph >= 130u) return;
    const uint32_t h = yzHash(now / per * 23u + 5u);
    const int side = (h & 1u) ? 1 : -1;
    int x = cx2 + side * S(12 + (int)((h >> 1) % 6u)), y = hy + S(2 + (int)((h >> 6) % 24u));
    for (uint8_t i = 0; i < 5; i++) {
        const uint32_t g = yzHash(h + i * 7u + (ph > 65u ? 3u : 0u));
        const int nx = x + ((i & 1) ? -side : side) * S(2 + (int)(g % 4u)), ny = y + S(3 + (int)((g >> 4) % 3u));
        t.drawLine(x + 1, y, nx + 1, ny, AURA_COL[2]);
        t.drawLine(x, y, nx, ny, TFT_WHITE);
        if (i == 2) t.drawLine(nx, ny, nx + side * S(5), ny + S(3), TFT_WHITE);     // a fork
        x = nx; y = ny;
    }
}
