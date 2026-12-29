// MOVIE NIGHT's back row: the gang from behind, out of the same
// 3D models as DO NOT DISTURB's, lit by the film in front of them. Included by
// ui_signal_riff.h, which says who sits where and whose line it is.
#include "row_art.h"             // their colours, and where each sits in the shelf (art_shelf.h)
// Half as big again, for the 3.5in and up and a 2.8in stood on its end. The
// classic boards and the Marauder V8 have no room for it and stretch the usual.
#if !defined(CONFIG_IDF_TARGET_ESP32) && !defined(MARAUDER_V8)
#include "row_art_big.h"
#define ROW_BIG 1
#endif
enum class Sway : uint8_t { NONE, HAIR, KITTENS, JELLY };
static float rowEase(float t, float a, float b) { float k = (t - a) / (b - a); k = k < 0 ? 0 : k > 1 ? 1 : k; return k * k * (3 - 2 * k); }
static float rowHold(float t, float a, float b, float c, float d) { return rowEase(t, a, b) * (1 - rowEase(t, c, d)); }
uint32_t s_rowShow = 0;          // > 0: a picture with a start and an end (this ms): they come in, and go home
// One of them. `lean`: px his top is over to the right, his seat staying put;
// `vs`: how tall he is, of his usual (0: as he is). `split`: the row his neck is on; above it moves by `headY`.
struct RowPut { int x, y; float sc; bool flip; int split, headY; Sway sway; float ph, lean, vs; };
QUICK void rowArt(TFT_eSPI& t, const RowArt& a, const uint16_t* pal, const uint16_t* rim, const RowPut& p, int floorY) {
    const uint8_t* q = a.px;
    if (!q) { if (!Shelf::g_base) return; q = Shelf::g_base + a.at; }
    const int mid = p.flip ? a.w - a.mid : a.mid;
    const float vs = p.sc * (p.vs > 0 ? p.vs : 1.0f); const int py = p.y + (int)(a.h * p.sc) - (int)(a.h * vs);
    const int hh = p.split ? p.split * 4 / 3 : a.h;      // a head's worth: what sways does not reach his shoulders
    // Every colour as it goes down, worked out once. A row at a time from there:
    // where the row lands is the same for all of it, bar her ears and ponytail.
    uint16_t col[16]; uint8_t c8[16];
    for (int i = 0; i < 16; i++) col[i] = i == 1 ? (uint16_t)0 : i >= 13 ? (rim ? rim[i - 13] : pal[4]) : pal[i];
    for (int i = 0; i < 16; i++) c8[i] = RowPen::c8(col[i]);
    // Where each of his columns starts on the screen: again only when a row has
    // moved from the one above it. Two of each, for Kittens' ears and ponytail.
    const int aw = a.w;
    int16_t edgeA[aw + 1], edgeB[aw + 1]; int16_t* const edge[2] = { edgeA, edgeB }; float edgeAt[2] = { 0, 0 };
    const int32_t step = (int32_t)(p.sc * 65536.0f + 0.5f);
    auto place = [&](int k, float w) {
        if (w == edgeAt[k]) return;
        edgeAt[k] = w;
        int32_t f = (int32_t)((w - mid * p.sc) * 65536.0f); int16_t* e = edge[k] + (p.flip ? aw : 0);   // in 65536ths, added up: no fractions a column
        for (int v = aw + 1, d = p.flip ? -1 : 1; v--; e += d, f += step) *e = (int16_t)((f >> 16) - 1024);
    };
    RowPen pen(t);
    int n = 0, i = 0;
    for (int y = 0; y < a.h; y++) {
        const int top = py + (y < p.split ? p.headY : 0), sy = top + (int)(y * vs), sh = y == a.h - 1 ? floorY - sy : top + (int)((y + 1) * vs) - sy;
        const bool seen = sy < floorY && sh > 0, one = seen && sh == 1, in = one && pen.row(sy);
        float at = p.x + p.lean * (a.h - y) / a.h + 0.5f + 1024;      // + 1024: so that dropping the fraction always rounds down
        if (p.sway == Sway::HAIR) { if (y * 5 < hh) at += p.ph * (1.0f - y * 5.0f / hh) * p.sc; }
        else if (p.sway == Sway::JELLY) at += 1.3f * p.ph * sinf(y / p.sc * 0.12f) * p.sc;
        const bool ears = p.sway == Sway::KITTENS && y * 5 < a.h && fabsf(p.ph) > 0.7f, tail = p.sway == Sway::KITTENS && y * 5 >= a.h && y * 2 > a.h;
        const float swing = tail ? 1.6f * p.ph * (y * 2.0f / a.h - 1.0f) * p.sc : ears ? (p.ph > 0 ? p.sc : -p.sc) : 0;
        const bool draws = seen && (in || !one);
        if (draws) { place(0, at); if (ears || tail) place(1, at + swing); }
        for (int x = 0; x < aw; ) {
            if (!n) { const uint8_t b = *q++; i = b & 15; n = (b >> 4) + 1; }
            const int m = n < aw - x ? n : aw - x, e = x + m;
            if (i && draws) {
                const int16_t* const g = edge[(ears && (x * 2 > aw) != (p.ph < 0)) || (tail && x * 4 < aw)];
                const int sx = g[p.flip ? e : x], ex = g[p.flip ? x : e];
                if (ex > sx) { if (one) pen.runNow(sx, ex - sx, col[i], c8[i]); else t.fillRect(sx, sy, ex - sx, sh, col[i]); }
            }
            x = e; n -= m;
        }
    }
}
// What the film throws on them: the colour of the picture just now, from a
// scatter of its own pixels, eased so a cut washes over them.
uint32_t s_rowFlash = 0;     // when the picture last went suddenly bright
void filmLight(uint32_t now, uint16_t* rim) {
    static float r = 150, g = 150, b = 190; static uint32_t at = 0;
    if (now != at) {
        float R = 90, G = 90, B = 120;
        if (s_pull) s_pull();
        if (s_fb && s_fbW == W) {
            int sr = 0, sg = 0, sb = 0, n = 0;
            const int x0 = scrX(), y0 = scrY(), h = stageB() - y0;
            for (int i = 0; i < 48; i++) {
                const uint8_t v = s_fb[(size_t)(y0 + (i * 29 % 48) * h / 48) * W + x0 + (i * scrW()) / 48];
                sr += v >> 5; sg += (v >> 2) & 7; sb += v & 3; n++;
            }
            R = sr * 36.4f / n; G = sg * 36.4f / n; B = sb * 85.0f / n;
        }
        if (s_push) s_push();
        static float slow = 0; const float br = (R + G + B) / 3; if (br > slow + 55 && at) { s_rowFlash = now; slow = br; } slow += (br - slow) * 0.06f;
        const float k = now - at > 400 ? 1.0f : (now - at) / 220.0f > 1 ? 1.0f : (now - at) / 220.0f;
        r += (R - r) * k; g += (G - g) * k; b += (B - b) * k; at = now;
    }
    // Pushed away from gray, and up: it is the brightest thing in the room. A
    // film flickers a little, too.
    const float av = (r + g + b) / 3, fl = 0.93f + 0.07f * sinf(now * 0.021f) * sinf(now * 0.0083f);
    auto up = [&](float c) { float v = ((av + (c - av) * 1.9f) * 1.5f + 62) * fl; return v < 0 ? 0.0f : v > 255 ? 255.0f : v; };
    const float R = up(r), G = up(g), B = up(b);
    rim[2] = rgb((uint8_t)R, (uint8_t)G, (uint8_t)B); rim[1] = rgb((uint8_t)(R * 0.66f), (uint8_t)(G * 0.66f), (uint8_t)(B * 0.70f)); rim[0] = rgb((uint8_t)(R * 0.38f), (uint8_t)(G * 0.38f), (uint8_t)(B * 0.5f));
}
// The plasma in Robot's dome, drawn live; wild when he is the one talking.
void domePlasma(TFT_eSPI& t, int cx, int cy, float rr, uint32_t now, bool loud, int floorY, bool off = false) {
    const uint16_t COL[4] = { rgb(255, 146, 255), rgb(219, 73, 255), rgb(146, 73, 255), rgb(73, 219, 255) };
    const int arms = off ? 2 : loud ? 9 : 6; if (off) now /= 5;
    for (int i = 0; i < arms; i++) {
        if (hash32(i * 7919u + now / 90u) % 7u == 0) continue;
        const float a = i * 6.2832f / arms + 0.6f * sinf(now * 0.0011f * (1 + 0.13f * i) + i * 1.7f), dx = cosf(a), dy = sinf(a);
        int px = cx, py = cy;
        for (int k = 1; k <= 4; k++) {
            const float j = k < 4 ? ((int)(hash32(i * 977u + k * 131u + now / 70u) % 5u) - 2) * rr * (loud ? 0.09f : 0.055f) : 0, q = rr * k / 4;
            const int qx = cx + (int)(dx * q - dy * j), qy = cy + (int)(dy * q + dx * j);
            if (qy < floorY && py < floorY) t.drawLine(px, py, qx, qy, COL[k - 1]);
            px = qx; py = qy;
        }
        if (py < floorY) t.fillRect(px - 1, py - 1, 2, 2, rgb(219, 255, 255));
    }
    if (cy + 1 < floorY) t.fillCircle(cx, cy, std::max(1, (int)(rr * 0.11f)), C_WHITE);
}
// Void's own: stars streaming out through his head, down to his collar.
void orbStars(TFT_eSPI& t, int cx, int cy, int r, int yMax, uint32_t now, float sc) {
    const uint8_t phase = (uint8_t)((now / 44) & 63u);
    for (uint8_t i = 0; i < VOID_STAR_N; i++) {
        const uint8_t sk = (uint8_t)((phase + VOID_STAR_PH[i]) & 63u); const int rad = VOID_RSTEP[sk];
        const int sx = cx + (VOID_STAR_DX[i] * rad * r) / 4096, sy = cy + (VOID_STAR_DY[i] * rad * r) / 4096;
        if (sy >= yMax) continue;
        const int d = std::max(1, (int)(sk > 52 ? 2 * sc : sc)); t.fillRect(sx, sy, d, d, sk > 30 ? rgb(182, 182, 255) : rgb(109, 109, 170));
    }
}
void popBucket(TFT_eSPI& t, int x, int y, float k, const uint16_t* rim, int left = 7) {
    const int w = (int)(17 * k), h = (int)(20 * k);
    for (int i = 0; i < 6; i++) t.fillRect(x + i * w / 6, y, w / 6 + 1, h, i & 1 ? rgb(146, 146, 85) : rgb(146, 0, 0));
    for (int i = 0; i < left; i++) t.fillCircle(x + (int)((1.5f + i * 2.4f) * k), y - (int)((i & 1 ? 3.0f : 0.8f) * k), std::max(1, (int)(2.4f * k)), i % 3 ? rgb(182, 182, 85) : rim[1]);
    t.drawFastHLine(x, y, w, rim[1]);
}
void rowMug(TFT_eSPI& t, int x, int y, float k, const uint16_t* rim, uint32_t now) {
    const int w = (int)(11 * k), h = (int)(12 * k);
    t.fillRect(x, y, w, h, rgb(146, 146, 85)); t.drawRect(x + w - 1, y + (int)(2 * k), (int)(5 * k), (int)(6 * k), rgb(146, 146, 85)); t.drawFastHLine(x, y, w, rim[2]);
    for (int i = 0; i < 6; i++) t.fillRect(x + w / 2 + (int)(2 * k * sinf(now * 0.004f + i * 0.9f)), y - (int)((3 + i * 2) * k), std::max(1, (int)k), std::max(1, (int)k), i < 3 ? rim[1] : rim[0]);
}
void rowSeats(TFT_eSPI& t, int fy, const uint16_t* rim, float up) {
    const uint16_t c1 = up > 0.5f ? rgb(182, 36, 0) : rgb(109, 0, 0), c2 = up > 0.5f ? rgb(146, 0, 0) : rgb(73, 0, 0);
    for (int s = 0; s < 7; s++) {
        const int c = s < 1 ? W * 4 / 320 : s > SEAT_N ? W * 312 / 320 : W * SEAT_X[s - 1] / 320, w = SX(46), x = c - w / 2, y = fy - SY(19), r = SX(8);
        t.fillRoundRect(x, y, w, SY(19) + r, r, rim[1]);                                  // the light over the top of it
        t.fillRoundRect(x, y + std::max(1, SY(1)), w, SY(19) + r, r, c1);
        t.fillRoundRect(x + SX(3), y + SY(4), w - SX(6), SY(17) + r, r - SX(2), c2);
        for (int b = 0; b < 3; b++) t.fillCircle(c + (b - 1) * SX(12), y + SY(11), std::max(1, SX(1)), rgb(36, 0, 0));
    }
}
// What goes on between the jokes, one thing at a time: each has eight seconds.
enum : int8_t { RE_NONE = -1, RE_SLEEP, RE_PHONE, RE_BUCKET, RE_AISLE };
constexpr uint32_t RE_FROM = 4200, RE_MS = 8000;
void rowZ(TFT_eSPI& t, int x, int y, int z, uint16_t c) { t.drawFastHLine(x, y, z, c); t.drawLine(x + z - 1, y, x, y + z - 1, c); t.drawFastHLine(x, y + z - 1, z, c); if (z > 5) { t.drawFastHLine(x, y + 1, z, c); t.drawFastHLine(x, y + z - 2, z, c); } }
void rowPhone(TFT_eSPI& t, int x, int y, float k, bool found, uint32_t now) {
    const int w = (int)(15 * k), h = (int)(20 * k); const uint16_t c = found ? ((now / 160) & 1 ? rgb(255, 73, 170) : rgb(146, 0, 85)) : rgb(73, 219, 255);
    t.fillRoundRect(x, y, w, h, (int)(2 * k), rgb(36, 36, 85)); t.fillRect(x + (int)(2 * k), y + (int)(2 * k), w - (int)(4 * k), h - (int)(5 * k), c);
    if (found) t.fillRect(x + w / 2 - 1, y + (int)(4 * k), std::max(2, (int)(2 * k)), (int)(7 * k), C_WHITE), t.fillRect(x + w / 2 - 1, y + (int)(13 * k), std::max(2, (int)(2 * k)), (int)(2 * k), C_WHITE);
    else for (int i = 0; i < 3; i++) t.fillRect(x + (int)(4 * k), y + (int)((5 + i * 4) * k), (int)((3 + (hash32(now / 400 + i) % 5u)) * k), std::max(1, (int)(2 * k)), rgb(0, 73, 170));
}
// The colour half way (k of it) from one to the other.
inline uint16_t rowMix(uint16_t a, uint16_t b, float k) {
    const int r = (a >> 11) + (int)(((b >> 11) - (a >> 11)) * k), g = ((a >> 5) & 63) + (int)((((b >> 5) & 63) - ((a >> 5) & 63)) * k), c = (a & 31) + (int)(((b & 31) - (a & 31)) * k);
    return (uint16_t)(r << 11 | g << 5 | c);
}
void castRow(TFT_eSPI& t, uint32_t now, int speaker, uint32_t reactUntil, uint32_t tt, RowHead* heads) {
    const int fy = riffFloor();
    uint16_t rim[3]; filmLight(now, rim);
    // Who spoke last and when, so the rest can turn round and look.
    static int spk = -1; static uint32_t spkAt = 0;
    if (tt < spkAt) { spkAt = 0; spk = -1; }
    if (speaker >= 0 && speaker != spk) { spk = speaker; spkAt = tt; }
    int spkSeat = -1; for (uint8_t s = 0; s < SEAT_N; s++) if (SEAT_WHO[s] == spk) spkSeat = s;
    const bool laugh = tt < reactUntil;
    static uint32_t laughAt = 0; static bool was = false;
    if (laugh && !was) laughAt = tt;
    was = laugh;
    if (laughAt > tt) laughAt = 0;
    struct Kind { const RowArt *a[2], *big[2]; const uint16_t *pal, *dim; uint8_t split, lift; };
#ifdef ROW_BIG
#define RK(N) { &RA_##N##0, &RA_##N##1 }, { &RA_##N##0_BIG, &RA_##N##1_BIG }, RA_##N##_PAL, RA_##N##_DIM
#else
#define RK(N) { &RA_##N##0, &RA_##N##1 }, { nullptr, nullptr }, RA_##N##_PAL, RA_##N##_DIM
#endif
    static const Kind KIND[5] = { { RK(SQUACHY), 42, 8 }, { RK(ROBOT), 46, 0 }, { RK(VOID), 45, 0 }, { RK(MEATY), 0, 0 }, { RK(KITTY), 58, 13 } };   // by Who
#ifdef ROW_BIG
    const bool big = K > 1.25f;
#else
    const bool big = false;
#endif
    const float sc = big ? K / 1.5f : K, unitPx = big ? 1.5f : 1.0f;
    // ---- passes 11 to 20: where everyone is, and what else is going on ----
    static float lean[SEAT_N] = { 0 }; static uint32_t leanAt = 0, wokeAt = 0, lastTt = 0; static int laughs = 0; static bool counted = false;
    if (tt < lastTt) { laughs = 0; counted = false; wokeAt = 0; s_rowFlash = 0; for (float& l : lean) l = 0; }
    lastTt = tt;
    if (laugh && !counted) laughs++;
    counted = laugh;
    float walk[SEAT_N] = { 0 }, wantLean[SEAT_N] = { 0 }, sq[SEAT_N] = { 0 }; int rise[SEAT_N] = { 0 }, nod[SEAT_N] = { 0 }; bool isUp[SEAT_N] = { false }, gone[SEAT_N] = { false }; int8_t look[SEAT_N] = { 0 };   // look: -1 left, 1 right
    float lights = 0; int sleeper = -1, holder = -1, bucketLeft = 7; bool found = false; float phoneUp = 0;
    // To or from his seat, from the side `from` (-1 left, 1 right): 0 is his seat, 1 is out of the door.
    auto stroll = [&](int s, int from, float k, uint32_t at) {
        const int seat = W * SEAT_X[s] / 320, out = from < 0 ? -SX(46) : W + SX(46);
        walk[s] = (out - seat) * k; isUp[s] = true; gone[s] = k >= 1;
        rise[s] -= (int)(12 * K * rowEase(k, 0, 0.12f) + 3 * K * fabsf(sinf(at * 0.011f)) * (k > 0.02f && k < 1 ? 1 : 0));
    };
    if (s_rowShow && tt < 5000) {      // in they come, in the worst order they could
        static const uint16_t IN_AT[SEAT_N] = { 100, 650, 1150, 2100, 0 }, IN_MS[SEAT_N] = { 700, 1000, 1500, 1500, 650 };
        for (uint8_t s = 0; s < SEAT_N; s++) {
            const float e = (float)tt - IN_AT[s], k = 1 - rowEase(e, 0, IN_MS[s]);
            if (k > 0) stroll(s, s < 3 ? -1 : 1, k, tt);
            else if (e < IN_MS[s] + 500) sq[s] = -0.13f * sinf((e - IN_MS[s]) * 0.0126f) * (1 - (e - IN_MS[s]) / 500);      // and down
        }
    }
    int8_t ev = RE_NONE; float e = 0; uint32_t slot = 0;
    if (tt >= RE_FROM && (!s_rowShow || tt < s_rowShow - 300)) {
        slot = (tt - RE_FROM) / RE_MS; e = (float)((tt - RE_FROM) % RE_MS);
        ev = (int8_t)((slot + s_loop) % 4);
        // the bucket stays empty until somebody goes for more
        if (ev == RE_AISLE && e < 4600) bucketLeft = 0;
    }
    if (ev == RE_SLEEP) {
        static const uint8_t NAP[4] = { 2, 0, 3, 4 };           // Void never sleeps
        sleeper = NAP[(slot + s_loop / 2) % 4]; const int nb = sleeper < 2 ? sleeper + 1 : sleeper - 1, dir = nb > sleeper ? 1 : -1;
        if ((int)SEAT_WHO[sleeper] == speaker && e < 5600 && wokeAt == 0) wokeAt = tt;                     // his own line wakes him
        const float w = wokeAt ? (float)(tt - wokeAt) : e - 5600;
        if (w < 0) {
            const float dip = rowHold(e, 200, 900, 1000, 1150) + rowHold(e, 1500, 2300, 9000, 9001), br = sinf(e * 0.0026f);
            nod[sleeper] = (int)(8 * K * dip); wantLean[sleeper] = dir * 15 * K * rowEase(e, 1900, 3000); sq[sleeper] = 0.03f * br * dip;
            if (e > 2600) { look[nb] = (int8_t)-dir; wantLean[nb] = dir * 5 * K; }
            if (e > 5000) wantLean[nb] = dir * 9 * K;
        } else if (w < 900) { rise[sleeper] -= (int)(12 * K * fabsf(sinf(w * 0.007f)) * (1 - w / 900)); if (w > 250) look[sleeper] = (int8_t)dir; look[nb] = (int8_t)(w < 150 ? -dir : 0); }
        if (e > 7900) wokeAt = 0;
        if (w >= 0) sleeper = -1;
    } else wokeAt = 0;
    if (ev == RE_PHONE) {      // she gets her SquachWatch out. It finds something. It is Robot.
        holder = 4; phoneUp = rowHold(e, 300, 800, 6300, 6800); found = e > 2600 && e < 6300;
        if (e > 1100 && e < 6300) { look[3] = 1; wantLean[3] = 7 * K; }
        if (e > 1700 && e < 3300) look[2] = 1;
        if (e > 3300 && e < 6800) { look[1] = look[2] = look[3] = look[4] = -1; wantLean[1] = 6 * K; wantLean[3] = 0; }
        if (e > 4300 && e < 6800) { wantLean[0] = -9 * K * rowHold(e, 4300, 5000, 6300, 6800); nod[0] = (int)(7 * K * rowHold(e, 4300, 5000, 6300, 6800)); }
    }
    float bkX = 0; int bkY = 0; const bool bucketOut = ev == RE_BUCKET;
    if (bucketOut) {                                          // left to right. It has to get past Void
        const float at = std::min(4.0f, std::max(0.0f, (e - 500) / 1200.0f)), f = at - (int)at, g = (int)at + rowEase(f, 0.55f, 1);
        const int a0 = (int)g, a1 = std::min(4, a0 + 1); bkX = W * (SEAT_X[a0] + (SEAT_X[a1] - SEAT_X[a0]) * (g - a0)) / 320.0f; bkY = (int)(9 * K * fabsf(sinf((g - a0) * 3.14159f)));
        bucketLeft = e < 1700 ? 7 : e < 2700 ? 7 - (int)((e - 1700) / 180) : e < 4000 ? 2 : e < 4900 ? 1 : 0;
        for (int s = 0; s < SEAT_N; s++) { const float d = fabsf(g - s); if (d < 0.35f) nod[s] = (int)(5 * K * (0.5f + 0.5f * sinf(e * 0.016f))); }
        if (e > 5400 && e < 6300) nod[4] = (int)(7 * K);        // nothing in there
        if (e > 6300 && e < 7800) { look[4] = look[3] = look[2] = -1; look[0] = 1; wantLean[3] = wantLean[4] = -5 * K; rise[1] -= (int)(2 * K * fabsf(sinf(e * 0.012f))); }
        if (e > 6500) bkX -= (W * (SEAT_X[4] - SEAT_X[2] - 26) / 320.0f) * rowEase(e, 6500, 7700);
    }
    int runner = -1;
    if (ev == RE_AISLE) {                                     // more popcorn. In front of everybody
        runner = slot & 1 ? 2 : 3;
        const float k = rowEase(e, 200, 2300) - rowEase(e, 4600, 6900);
        if (k > 0 && !(speaker == (int)SEAT_WHO[runner] && e < 200)) stroll(runner, 1, k, tt);
        else if (e > 6900 && e < 7400) sq[runner] = -0.13f * sinf((e - 6900) * 0.0126f) * (1 - (e - 6900) / 500);
    }
    {
        for (int s = 0; s < SEAT_N; s++) {
            if (isUp[s]) for (int o = 0; o < SEAT_N; o++) if (o != s && !isUp[o]) {      // out of the way, he's standing right there
                const float d = W * SEAT_X[o] / 320.0f - (W * SEAT_X[s] / 320.0f + walk[s]), n = 1 - fabsf(d) / (58 * K);
                if (n > 0) wantLean[o] += (d < 0 ? -1 : 1) * 17 * K * n;
            }
            if (laugh && (int)SEAT_WHO[s] != speaker) wantLean[s] += 7 * K * sinf((tt - laughAt) * 0.0052f + (s & 1 ? 3.14159f : 0));      // into each other
            if ((int)SEAT_WHO[s] == speaker) wantLean[s] += (s < 2 ? 1 : s > 2 ? -1 : 0) * 7 * K;
        }
        if (speaker < 0 && !laugh && ev != RE_SLEEP) {      // nobody is on: two of them have a word
            const uint32_t q = tt % 5600; const int a = (tt / 5600) % 4; if (q > 1200 && q < 3000 && !isUp[a] && !isUp[a + 1]) { wantLean[a] += 8 * K; wantLean[a + 1] -= 8 * K; look[a] = 1; look[a + 1] = -1; }
        }
    }
    const float ease = std::min(1.0f, (now - leanAt) / 170.0f); leanAt = now;
    for (int s = 0; s < SEAT_N; s++) lean[s] += (wantLean[s] - lean[s]) * ease;
    { const float f = (float)(now - s_rowFlash); if (s_rowFlash && f < 1300) for (int s = 0; s < SEAT_N; s++) if (SEAT_WHO[s] != WH_VOID) { rise[s] += (int)(6 * K * rowHold(f, s * 25, s * 25 + 120, 500, 1200)); nod[s] += (int)(5 * K * rowHold(f, s * 25, s * 25 + 120, 500, 1200)); } }
    if (s_rowShow && tt >= s_rowShow) {      // the house lights. Everyone out, but one
        const float o = (float)(tt - s_rowShow); lights = rowEase(o, 100, 700);
        static const uint16_t OUT_AT[SEAT_N] = { 900, 1350, 0, 1500, 1000 };
        for (int s = 0; s < SEAT_N; s++) if (s != 2) { const float k = rowEase(o, OUT_AT[s], OUT_AT[s] + 1500); if (k > 0) stroll(s, s < 2 ? -1 : 1, k, tt); }
        if (o > 1700 && o < 3300) look[2] = (int8_t)(o < 2500 ? 1 : -1);
    }
    uint16_t rimR[3], rimP[3];
    { const float f = 0.34f + 0.22f * sinf(now * 0.017f) * sinf(now * 0.0061f); for (int i = 0; i < 3; i++) rimR[i] = rowMix(rim[i], i ? rgb(255, 73, 255) : rgb(109, 0, 146), f); }
    if (phoneUp > 0) { const uint16_t c = found ? rgb(255, 73, 170) : rgb(109, 219, 255); for (int i = 0; i < 3; i++) rimP[i] = rowMix(rim[i], rowMix(0, c, 0.45f + 0.27f * i), phoneUp * 0.85f); }
    if (!lights) for (int i = 0; i < 22; i++) {      // the beam, over their heads: dust going through the light
        const float q = unit(i * 5 + 3) + now * (0.00001f + 0.000013f * (i % 3)), y = q - (int)q; const int yy = fy - SY(66) - (int)(y * SY(70)); const float half = 0.10f + 0.30f * y;
        const int xx = W / 2 + (int)(W * half * (2 * unit(i * 11 + 7) - 1) + 5 * K * sinf(now * 0.0007f + i)); if (yy > scrY() && (now / 220 + i) % 5) t.fillRect(xx, yy, i % 4 ? 1 : 2, i % 4 ? 1 : 2, i % 3 ? rim[1] : rim[2]);
    }
    uint16_t lit[5][16];
    for (uint8_t turnN = 0; turnN < SEAT_N * 2; turnN++) {      // whoever is up is in front of the row, so he goes down first
        const uint8_t s = turnN % SEAT_N; if (isUp[s] != (turnN < SEAT_N)) continue;
        const uint8_t who = SEAT_WHO[s]; const int x0 = W * SEAT_X[s] / 320 + (int)walk[s];
        // Without the shelf (a CYD whose updater is behind, for now): the seats, and their voices.
        if (((s_rowSkip >> who) & 1) || gone[s] || !Shelf::g_base) { heads[who] = { std::max(SX(14), std::min(W - SX(14), x0)), fy - SY(61), !((s_rowSkip >> who) & 1) }; continue; }
        const Kind& kd = KIND[who];
        static const uint16_t BOB_MS[SEAT_N] = { 210, 170, 250, 190, 230 }, BOB_LAG[SEAT_N] = { 0, 90, 40, 130, 60 };
        static const uint8_t BOB_PX[SEAT_N] = { 2, 3, 2, 3, 2 };
        const bool mine = (int)who == speaker, joke = laugh && !mine;
        int body = 0, head = 0, dx = 0;
        if (joke) {
            const float b = sinf((float)((tt + BOB_LAG[s]) % BOB_MS[s]) / BOB_MS[s] * 3.14159f);
            // shoulders going up and down, and every head back on the big ones
            body = -(int)(BOB_PX[s] * K * b + 0.5f);
            head = (int)(3.0f * K * rowHold((float)(tt - laughAt), 60 + BOB_LAG[s], 260 + BOB_LAG[s], 900, 1300) + 1.5f * K * b);
            dx = (int)(1.5f * K * sinf(tt * 0.011f + s * 1.9f));
        } else if (mine) body = -(int)(1.4f * K * fabsf(sinf((tt + BOB_LAG[s]) * 0.0095f)) + 0.5f) - 2;
        else {
            static const uint16_t FID_MS[SEAT_N] = { 9100, 12300, 7300, 14100, 10700 }, FID_AT[SEAT_N] = { 1800, 6100, 3900, 9800, 300 };
            const uint32_t ft = (tt + FID_AT[s]) % FID_MS[s], n = (tt + FID_AT[s]) / FID_MS[s];
            if (ft < 900) { const float e = sinf(ft / 900.0f * 3.14159f); if ((n + s) & 1) dx = (int)((n & 2 ? 2 : -2) * K * e); else body = (int)(2 * K * e + 0.5f); }
        }
        // Whoever talks turns to a neighbour; and the rest look round at them.
        // Everyone turns inward, Squachy, in the middle, either way.
        bool turn = mine, flip = who == WH_SQUACHY && (tt / 3400) & 1;
        if (!mine && !laugh && spkSeat >= 0) {
            const uint32_t e = tt - spkAt, from = 350 + ((s * 37 + spkSeat * 53) % 5) * 130;
            const bool sees = s == 2 || (s < 2 ? spkSeat > s : spkSeat < s);
            if (sees && e >= from && e < from + 1300 + (s * 211) % 700) { turn = true; flip = who == WH_SQUACHY && spkSeat < s; }
        }
        // Nobody laughs like anybody else.
        float grow = 1, fezUp = 0;
        if (joke) {
            const float q = (float)(tt - laughAt), sh = sinf(q * 0.021f);
            if (who == WH_SQUACHY)      { const float d = rowHold(q, 60, 260, 800, 1050); head = (int)(6 * K * d) - (int)(5 * K * rowHold(q, 950, 1150, 1500, 1900)); sq[s] += 0.05f * sh - 0.13f * d; }      // doubled up, then right back
            else if (who == WH_ROBOT)   { fezUp = 30 * K * fabsf(sinf(std::min(q, 1900.0f) * 0.00331f)) * (q < 950 ? 1.0f : 0.35f); body = (int)(1.5f * K * sinf(q * 0.06f)); dx = (int)(1.2f * K * sinf(q * 0.083f)); }  // it shakes him; the fez leaves
            else if (who == WH_VOID)    { grow = 1 + 0.13f * fabsf(sinf(q * 0.0045f)); body = head = dx = 0; }                                                                                                            // it makes him bigger
            else if (who == WH_MEATY)   { sq[s] += 0.24f * sinf(q * 0.0105f) * (1 - std::min(1.0f, q / 2600)); body = head = 0; }
            else                        { const bool hold = q < 750; head = hold ? (int)(3 * K * rowEase(q, 0, 300)) : 0; body = hold ? 0 : -(int)(9 * K * fabsf(sinf((q - 750) * 0.0105f)) * std::max(0.25f, 1 - (q - 750) / 900)); dx = hold ? (int)(0.8f * K * sinf(q * 0.09f)) : 0; }  // she was not going to
        }
        body += rise[s]; head += nod[s];
        if (look[s] && !mine) { turn = true; flip = who == WH_SQUACHY && look[s] < 0; if ((s < 2 && look[s] < 0) || (s > 2 && look[s] > 0)) flip = true; }
        const RowArt& a = *(big ? kd.big : kd.a)[turn ? 1 : 0];
        const int top = fy - SY(19) - SY(42) + body + s_rowSink - (int)(kd.lift * K) + (who == WH_MEATY ? (int)(5 * K) : 0), x = x0 + dx;
        const float ln = lean[s], vs = 1 + sq[s]; const int hgt = (int)(a.h * sc), low = (int)(hgt * (1 - vs * grow));      // low: how far down his top is, for being shorter
        auto over = [&](float u) { return (int)(ln * (1 - u * K / hgt)); };                                                  // how far over he is, u down from his top
        RowPut p = { x, top - (int)(hgt * (grow - 1)), sc * grow, flip, (int)(kd.split * unitPx), head, Sway::NONE, 0, ln, vs };
        {
            if (who == WH_SQUACHY)      { p.sway = Sway::HAIR; p.ph = (mine || joke ? 2.2f : 1.1f) * sinf(now * (mine || joke ? 0.009f : 0.0016f)); }
            else if (who == WH_MEATY)   { p.sway = Sway::JELLY; p.ph = joke || mine ? sinf(now * 0.02f) : 0; }
            else if (who == WH_KITTENS) { p.sway = Sway::KITTENS; p.ph = mine || joke ? sinf(now * 0.008f) : ((now + 900) % 5200 < 260 ? 1.0f : (now + 3100) % 7400 < 240 ? -1.0f : 0.35f * sinf(now * 0.0013f)); }
        }
        // rows under the neck are drawn twice when the head comes up off them
        const uint16_t* pal = kd.dim; const uint16_t* rm = phoneUp > 0 && s == holder ? rimP : phoneUp > 0 && s == 3 && look[3] > 0 ? rimP : s == 1 && !lights ? rimR : rim;
        if (lights > 0) { for (int i = 0; i < 16; i++) lit[s][i] = rowMix(kd.dim[i], kd.pal[i], lights); pal = lit[s]; }
        rowArt(t, a, pal, rm, p, fy);
        const int ht = top + head + low;
        if (who == WH_ROBOT) {
            const int ex = x + (int)((turn ? (flip ? 1 : -1) : 0) * K) + over(24), ey = ht + (int)(24 * K);
            domePlasma(t, ex, ey, 21 * K, now, mine || joke || (ev == RE_PHONE && e > 3300 && e < 6300), fy, sleeper == 0);
            int hop = -(int)fezUp, sl = 0;
            const uint32_t ft = (tt + 4700) % 11300;
            if (ft < 1000 && !joke && sleeper != 0) { if ((tt + 4700) / 11300 & 1) hop = -(int)(5 * K * fabsf(sinf(ft * 0.00628f)) * (ft < 500 ? 1.0f : 0.4f)); else sl = (int)(3 * K * sinf(ft * 0.00314f)); }
#ifdef ROW_BIG
            const RowArt& fz = big ? RA_FEZ0_BIG : RA_FEZ0;
#else
            const RowArt& fz = RA_FEZ0;
#endif
            rowArt(t, fz, RA_FEZ_DIM, rim, { x + (int)(6 * K) + sl + over(-6) + (sleeper == 0 ? (int)(5 * K * rowEase(e, 2300, 3600)) : 0), ht - (int)(15 * K) + hop, sc, false, 0, 0, Sway::NONE, 0, 0, 0 }, ht + (int)(9 * K) + hop);
        }
        if (who == WH_VOID) orbStars(t, x + (turn ? (int)((flip ? -6 : 6) * K) : 0) + over(26), ht - (int)(hgt * (grow - 1)) + (int)(26 * K * grow), (int)(22 * K * grow), ht + (int)(45 * K), now, K);
        if (who == WH_VOID && turn && now % 3700 > 130) {      // his eye, just round the edge of him
            const int ex = x + (int)((flip ? -28 : 28) * K) + over(24), ey = ht + (int)(24 * K);
            t.fillRoundRect(ex - (int)(3 * K), ey - (int)(7 * K), std::max(2, (int)(4 * K)), (int)(14 * K), std::max(1, (int)(2 * K)), rgb(146, 0, 219));
            t.fillRect(ex - (int)K, ey - (int)(3 * K), std::max(1, (int)(2 * K)), (int)(6 * K), 0);
        }
        if (who != WH_VOID && laughs) {      // what got thrown and never came down
            static const int8_t BIT[5][4][2] = { { { -9, 6 }, { 8, 2 }, { 14, 15 }, { -15, 17 } }, { { 9, -5 }, { 2, -11 }, { 13, 2 }, { 6, 3 } }, { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }, { { -10, 9 }, { 12, 13 }, { 1, 5 }, { -17, 21 } }, { { -6, 17 }, { 9, 20 }, { 3, 27 }, { -13, 30 } } };
            const int n = std::min(4, laughs); const int z = std::max(2, (int)(3 * K));
            for (int i = 0; i < n; i++) if (tt - laughAt > 700 || i < n - 1) { const int bx = x + (int)((flip ? -1 : 1) * BIT[who][i][0] * K) + over(BIT[who][i][1]), by = ht + (int)(BIT[who][i][1] * K); t.fillRect(bx, by, z, z, rgb(219, 219, 170)); t.fillRect(bx + z / 2, by - z / 3, z - 1, z - 1, i & 1 ? rgb(255, 255, 255) : rgb(219, 182, 85)); }
        }
        if (s == sleeper && e > 2700) for (int i = 0; i < 3; i++) { const float q = fmodf(e * 0.00045f + i / 3.0f, 1.0f); const int z = (int)((4 + 7 * q) * K); rowZ(t, x + over(0) + (int)((8 + 16 * q + 4 * sinf(q * 9)) * K) * (sleeper < 3 ? 1 : -1), ht - (int)((2 + 34 * q) * K), z, q > 0.8f ? rim[1] : C_WHITE); }
        if (s == runner && isUp[s] && e < 7000) popBucket(t, x - (int)(28 * K), fy - SY(19) - (int)(15 * K) + rise[s] / 2, K, rim, bucketLeft);
        if (s == holder && phoneUp > 0) rowPhone(t, x + (int)(15 * K), fy - SY(19) - (int)(26 * K * phoneUp), K * 1.25f, found, now);
        heads[who] = { isUp[s] ? std::max(SX(14), std::min(W - SX(14), x0)) : x0 + (int)ln, ht, true };
    }
    {
        const int bx = (W * SEAT_X[2] + W * SEAT_X[3]) / 640 - (int)(8 * K), up = laugh ? (int)(3 * K * fabsf(sinf(tt * 0.013f))) : (tt / 700) % 9 == 0 ? (int)(6 * K) : 0, by = fy - SY(19) - (int)(14 * K) - up + s_rowSink;
        if (bucketOut) popBucket(t, (int)bkX - (int)(8 * K), fy - SY(19) - (int)(15 * K) - bkY, K, rim, bucketLeft);
        else if (runner >= 0 && isUp[runner] && e < 7000) {}      // he has it
        else if (!(isUp[2] && !lights) || tt > 5000) popBucket(t, bx, by, K, rim, lights > 0 ? 2 : bucketLeft);
        if (!isUp[4]) rowMug(t, W * 292 / 320, fy - SY(19) - (int)(9 * K) + s_rowSink, K, rim, now);
        // A good joke empties it. What passes Void goes in.
        const uint32_t le = tt - laughAt;
        if (bucketOut && e > 1700 && e < 2900) for (int i = 0; i < 9; i++) {      // and there it goes, into Void
            const float q = (e - 1700 - i * 110) / 420.0f; if (q < 0 || q > 1) continue; const float tx = W * SEAT_X[1] / 320.0f, ty = fy - SY(54), ax = bkX, ay = fy - SY(38);
            const int z = std::max(1, (int)(3.4f * K * (1 - q * 0.7f))); t.fillRect((int)(ax + (tx - ax) * q + 13 * K * sinf(q * 3.1f + i)), (int)(ay + (ty - ay) * q), z, z, i & 1 ? rgb(219, 219, 170) : C_WHITE);
        }
        if (ev == RE_SLEEP && e > 5150 && e < 5600 && !wokeAt) { const int nb = SEAT_X[0] ? (int)0 : 0; (void)nb; static const uint8_t NAP[4] = { 2, 0, 3, 4 }; const int sl = NAP[(slot + s_loop / 2) % 4], n2 = sl < 2 ? sl + 1 : sl - 1; const float q = (e - 5150) / 450, ax = W * SEAT_X[n2] / 320.0f, tx = W * SEAT_X[sl] / 320.0f + lean[sl]; const int z = std::max(2, (int)(4 * K)); t.fillRect((int)(ax + (tx - ax) * q), fy - SY(50) - (int)(26 * K * sinf(q * 3.1f)), z, z, C_WHITE); }
        if (laughAt && le < 1500) for (int i = 0; i < 12; i++) {
            const float q = le / 1000.0f, vx = (unit(i * 7 + 1) - 0.62f) * 190 * K, vy = -(90 + unit(i * 13 + 5) * 95) * K;
            float x = bx + 8 * K + vx * q, y = by + vy * q + 150 * K * q * q; if (y > fy - SY(19)) continue;
            const float hx = W * SEAT_X[1] / 320.0f, hy = fy - SY(58);
            const float d = fabsf(x - hx) + fabsf(y - hy); if (d < 60 * K && q > 0.4f) { const float g = (1 - d / (60 * K)) * 0.9f; x += (hx - x) * g; y += (hy - y) * g; if (d < 14 * K) continue; }
            const int z = std::max(2, (int)(3 * K)); t.fillRect((int)x, (int)y, z, z, i & 1 ? rgb(219, 219, 170) : rim[2]);
        }
    }
    rowSeats(t, fy, rim, lights);
    if (lights > 0) for (int i = 0; i < 26; i++) { const int z = std::max(2, (int)(3 * K)); t.fillRect((int)(unit(i * 3 + 1) * W), fy - (int)(unit(i * 7 + 2) * SY(13)) - z, z, z, i & 1 ? rgb(219, 219, 170) : C_WHITE); }      // look at this place
}
