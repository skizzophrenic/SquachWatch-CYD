// SquachWatch-CYD -- the STARFIELD background: a piece of theme.cpp, included once, inside namespace Theme.
// Hue helper for the nebula and the warp tint. Only used by the
// starfield, which is the one background that wants arbitrary hues
// rather than the fixed theme palette.

// The junk that comes through the portals, in hundredths of its size, so that one
// picture covers a speck on the horizon and something filling a third of the
// screen. Each opens with a black shape a pixel over its outline: nothing else
// keeps it apart from the stars.
static const uint8_t JUNK_KINDS = 8;
#define TRI3(col, a, b, c, d, e, f) SH(SH_QUAD, col), a, b, c, d, e, f, e, f
static const int8_t JUNK_EYE[] = {
    SH(SH_DISC | FAT, 0), 0,0,100, SH(SH_DISC, 1), 0,0,100, SH(SH_DISC, 2), -6,10,94, SH(SH_DISC, 1), 0,-6,90, SH(SH_DISC, 3), 16,0,58, SH(SH_DISC, 4), 16,0,50,
    SH(SH_LINE, 5), 36,0,64,0, SH(SH_LINE, 5), 33,10,58,24, SH(SH_LINE, 5), 26,17,40,42, SH(SH_LINE, 5), 16,20,16,48, SH(SH_LINE, 5), 6,17,-8,42, SH(SH_LINE, 5), -1,10,-26,24,
    SH(SH_LINE, 5), -4,0,-32,0, SH(SH_LINE, 5), -1,-10,-26,-24, SH(SH_LINE, 5), 6,-17,-8,-42, SH(SH_LINE, 5), 16,-20,16,-48, SH(SH_LINE, 5), 26,-17,40,-42, SH(SH_LINE, 5), 33,-10,58,-24,
    SH(SH_DISC, 0), 16,0,24, SH(SH_DISC, 1), -8,-36,17, SH(SH_DISC, 1), 40,30,8,
    SH(SH_LINE, 6), -96,-34,-34,-16, SH(SH_LINE, 6), -90,44,-28,24, SH(SH_LINE, 6), -62,-62,-30,-40, 0 };
static const int8_t JUNK_FACE[] = {
    SH(SH_DISC | FAT, 0), 0,0,100, SH(SH_DISC, 2), 0,0,100, SH(SH_DISC, 3), 0,10,94, SH(SH_DISC, 2), 0,-8,86, SH(SH_DISC, 4), -60,28,20, SH(SH_DISC, 4), 60,28,20,
    SH(SH_OVAL, 0), -40,-24,23,31, SH(SH_OVAL, 0), 40,-24,23,31, SH(SH_DISC, 1), -34,-34,8, SH(SH_DISC, 1), 46,-34,8,
    SH(SH_BAR, 5), -66,-62,-18,-48,13, SH(SH_BAR, 5), 18,-48,66,-62,13, SH(SH_OVAL, 0), 0,46,42,34, SH(SH_OVAL, 6), 0,60,24,16,
    SH(SH_BOX, 1), -26,16,-9,30, SH(SH_BOX, 1), 10,16,27,30, SH(SH_DISC, 7), 92,-62,13, 0 };
static const int8_t JUNK_SAUCER[] = {
    SH(SH_QUAD, 7), -28,24,28,24,62,105,-62,105, SH(SH_OVAL | FAT, 0), 0,6,100,35, SH(SH_OVAL, 8), 0,34,80,26, SH(SH_OVAL, 9), 0,6,100,34, SH(SH_OVAL, 10), 0,-2,96,26, SH(SH_OVAL, 11), 0,-8,90,16,
    SH(SH_DISC | FAT, 0), 0,-34,44, SH(SH_DISC, 12), 0,-34,44, SH(SH_DISC, 13), 0,-32,36, SH(SH_DISC, 14), 0,-30,17, SH(SH_DISC, 0), -7,-36,6, SH(SH_DISC, 0), 7,-36,6, SH(SH_DISC, 1), -16,-48,10,
    SH(SH_DISC, 2), -72,16,11, SH(SH_DISC, 3), -36,16,11, SH(SH_DISC, 2), 0,16,11, SH(SH_DISC, 3), 36,16,11, SH(SH_DISC, 2), 72,16,11, SH(SH_BAR, 15), -30,30,-42,62,9, 0 };
static const int8_t JUNK_TV[] = {
    SH(SH_BAR, 9), -26,-62,-86,-127,2, SH(SH_BAR, 9), 26,-62,86,-127,2, SH(SH_DISC, 1), -86,-127,10, SH(SH_DISC, 1), 86,-127,10, SH(SH_BOX, 10), -62,72,-41,98, SH(SH_BOX, 10), 42,72,63,98,
    SH(SH_BOX | FAT, 0), -100,-66,100,74, SH(SH_BOX, 8), -100,-66,100,74, SH(SH_BOX, 9), -100,-66,100,-51, SH(SH_BOX, 10), -100,62,100,75, SH(SH_BOX, 11), -86,-52,56,56,
    SH(SH_BOX, 2), -82,-48,-55,52, SH(SH_BOX, 3), -55,-48,-28,52, SH(SH_BOX, 4), -28,-48,-1,52, SH(SH_BOX, 5), -1,-48,26,52, SH(SH_BOX, 6), 26,-48,53,52, SH(SH_BOX, 1), -82,-20,53,-9,
    SH(SH_DISC, 12), 76,-24,14, SH(SH_DISC, 9), 76,-24,7, SH(SH_DISC, 12), 76,10,14, SH(SH_DISC, 9), 76,10,7, SH(SH_BOX, 10), 66,34,88,40, SH(SH_BOX, 10), 66,45,88,51, 0 };
static const int8_t JUNK_BURGER[] = {
    SH(SH_OVAL | FAT, 0), 0,-20,100,67, SH(SH_OVAL, 2), 0,-20,100,66, SH(SH_BOX, 3), -100,-20,100,4, SH(SH_BOX, 2), -100,-36,100,-14,
    SH(SH_OVAL, 1), -62,-62,11,8, SH(SH_OVAL, 1), -20,-72,11,8, SH(SH_OVAL, 1), 24,-68,11,8, SH(SH_OVAL, 1), 62,-56,11,8, SH(SH_OVAL, 1), 2,-50,11,8,
    SH(SH_BOX, 4), -102,-16,102,1, SH(SH_DISC, 4), -90,-4,15, SH(SH_DISC, 4), -60,-4,15, SH(SH_DISC, 4), -30,-4,15, SH(SH_DISC, 4), 0,-4,15, SH(SH_DISC, 4), 30,-4,15, SH(SH_DISC, 4), 60,-4,15, SH(SH_DISC, 4), 90,-4,15,
    SH(SH_OVAL, 5), 0,6,94,15, SH(SH_OVAL, 6), 0,4,72,9, SH(SH_BOX, 7), -90,14,90,31, SH(SH_BOX, 8), -94,28,94,60, SH(SH_BOX, 9), -94,28,94,37, SH(SH_BOX, 7), -58,28,-38,46, SH(SH_BOX, 7), 34,28,54,44,
    SH(SH_OVAL, 10), 74,22,22,10, SH(SH_OVAL | FAT, 0), 0,56,94,32, SH(SH_OVAL, 2), 0,54,94,30, SH(SH_BOX, 2), -94,36,94,54, 0 };
static const int8_t JUNK_PIZZA[] = {
    TRI3(0, 0,-104, -93,85, 93,85), TRI3(2, 0,-102, -90,82, 90,82), TRI3(3, 0,-82, -72,64, 72,64), TRI3(4, 0,-66, -60,52, 60,52), TRI3(5, 0,-60, -34,10, 34,10),
    SH(SH_OVAL, 6), 0,80,94,26, SH(SH_BOX, 6), -92,66,92,83, SH(SH_DISC, 7), -55,80,10, SH(SH_DISC, 7), 0,80,10, SH(SH_DISC, 7), 55,80,10,
    SH(SH_DISC, 8), 0,-20,20, SH(SH_DISC, 9), 0,-20,14, SH(SH_DISC, 10), -6,-26,5, SH(SH_DISC, 8), -28,26,17, SH(SH_DISC, 9), -28,26,12, SH(SH_DISC, 10), -33,21,4, SH(SH_DISC, 8), 30,22,17, SH(SH_DISC, 9), 30,22,12, SH(SH_DISC, 10), 25,17,4,
    SH(SH_OVAL, 11), -14,50,10,6, SH(SH_OVAL, 11), 20,-44,10,6, SH(SH_OVAL, 11), -34,-10,10,6, 0 };
static const int8_t JUNK_LOO[] = {
    SH(SH_BOX, 0), -78,-108,78,-84, SH(SH_BOX, 2), -76,-106,76,-87, SH(SH_BOX, 1), -76,-106,76,-98, SH(SH_BOX, 3), -76,-90,76,-84, SH(SH_BOX, 0), -68,-90,68,-18, SH(SH_BOX, 2), -66,-88,66,-20, SH(SH_BOX, 3), -66,-26,66,-15,
    SH(SH_BOX, 4), 50,-66,76,-51, SH(SH_DISC, 1), -86,-60,19, SH(SH_DISC, 3), -86,-60,7, SH(SH_OVAL | FAT, 0), 0,14,88,48, SH(SH_OVAL, 2), 0,14,88,48, SH(SH_OVAL, 1), 0,6,80,40, SH(SH_OVAL, 5), 0,10,62,30, SH(SH_OVAL, 6), 0,12,50,23, SH(SH_OVAL, 7), -14,6,22,10,
    SH(SH_BOX, 0), -32,50,32,92, SH(SH_BOX, 8), -30,52,30,92, SH(SH_BOX, 1), -30,52,-17,92, SH(SH_OVAL, 2), 0,92,56,17, 0 };
static const int8_t JUNK_DUCK[] = {
    SH(SH_OVAL, 15), -5,66,105,23, TRI3(4, -78,10, -124,-28, -66,-16), SH(SH_OVAL | FAT, 0), -8,30,94,54, SH(SH_OVAL, 2), -8,30,94,54, SH(SH_OVAL, 3), -8,16,86,36, SH(SH_OVAL, 4), -18,30,50,28,
    SH(SH_DISC, 4), -52,50,11, SH(SH_DISC, 4), -35,50,11, SH(SH_DISC, 4), -18,50,11, SH(SH_DISC, 4), -1,50,11, SH(SH_DISC, 4), 16,50,11, SH(SH_OVAL, 2), -22,22,34,17,
    SH(SH_DISC | FAT, 0), 50,-42,46, SH(SH_DISC, 2), 50,-42,46, SH(SH_DISC, 3), 44,-52,34, SH(SH_BOX, 5), 84,-38,127,-15, SH(SH_BOX, 6), 84,-24,120,-12, SH(SH_DISC, 7), 102,-34,5,
    SH(SH_DISC, 0), 56,-56,14, SH(SH_DISC, 1), 60,-60,6, SH(SH_BAR, 8), 44,-74,68,-72,7, SH(SH_DISC, 9), 26,-26,12, 0 };
#undef TRI3
static const struct { const int8_t* a; uint8_t pal[14]; } JUNK[JUNK_KINDS] = {
    { JUNK_EYE,    { c8of(0xEF1D), c8of(0x098F), c8of(0x1B9C), c8of(0x0A55), c8of(0xD104) } },
    { JUNK_FACE,   { c8of(0xFF4B), c8of(0xF623), c8of(0xF540), c8of(0x7A80), c8of(0xD189), c8of(0x7EBF) } },
    { JUNK_SAUCER, { 0, 0, 0, 0, 0, 0, c8of(0x394C), c8of(0x7C55), c8of(0xADBA), c8of(0xD71E), c8of(0x2E9F), c8of(0x9F9F), c8of(0x1B4A), c8of(0x5B30) } },
    { JUNK_TV,     { 0, 0, 0, 0, 0, 0, c8of(0x8C54), c8of(0xC63B), c8of(0x5B0E), c8of(0x1084), c8of(0x39C9) } },
    { JUNK_BURGER, { c8of(0xF5AB), c8of(0xDC87), c8of(0x3DEB), c8of(0xD9C5), c8of(0xF30A), c8of(0xFE04), c8of(0x79E2), c8of(0x9A83), c8of(0x5589) } },
    { JUNK_PIZZA,  { c8of(0xED88), c8of(0xC245), c8of(0xFE8C), c8of(0xFF32), c8of(0xDCC8), c8of(0xAB44), c8of(0x88E3), c8of(0xD1C5), c8of(0xF34A), c8of(0x2C67) } },
    { JUNK_LOO,    { c8of(0xE75E), c8of(0xBE1A), c8of(0xCD04), c8of(0x9518), c8of(0x2CFB), c8of(0x8F1F), c8of(0xDF3D) } },
    { JUNK_DUCK,   { c8of(0xFE44), c8of(0xFF0C), c8of(0xF540), c8of(0xFC62), c8of(0xDB00), c8of(0xA220), c8of(0xCC40), c8of(0xFCF6) } },
};
static void drawJunk(KitPen& pen, uint8_t kind, int x, int y, int s) {
    if (s < 4) { kitOval(pen, x, y, s, s, c8of(VAPOR_PINK)); return; }       // nothing of it would show
    uint8_t pal[16] = { 0, 0xFF };
    memcpy(pal + 2, JUNK[kind].pal, 14);
    if (kind == 2 || kind == 3) { pal[2] = c8of(PINK); pal[3] = c8of(AMBER); pal[4] = c8of(VAPOR_YELLOW); pal[5] = c8of(CYAN); pal[6] = c8of(GREEN); }
    if (kind == 2) pal[7] = blend8(BG, 0x7F96, 80);                         // the beam
    if (kind == 7) pal[15] = blend8(BG, 0x7E5F, 90);                        // what the duck floats on
    kitShapes(pen, JUNK[kind].a, x, y, s * 256 / 100, pal);
}

namespace bgst_stars {
static const uint8_t NS = 72, NP = 2, NJ = 2, SIDES = 7;
struct State {
    uint32_t gone = 0;                                    // how far we have flown, x 16
    uint32_t warpNext = 0, tunSpin = 0, jNextAt = 0, glitchAt = 0;
    int32_t  warp = 256, tunPhase = 0;                    // x 256, and 65536ths of a ring
    int32_t  px[NP] = {};                                 // planets, x 256
    int16_t  py[NP] = {};
    uint8_t  pv[NP] = {}, pr[NP] = {}, ppal[NP] = {};
    int16_t  jx[NJ] = {}, jy[NJ] = {}, jz[NJ] = {};      // junk: how far off x 16, 0 none
    uint8_t  jkind[NJ] = {};
    bool     inited = false;
};
}  // namespace bgst_stars

// A tap on the eye counts only for one that has been seen; forgotten when the
// scene starts again.
static void bigEyesForget();

// A full colour of the rainbow, h 65536ths of the way round, at brightness v.
static uint16_t kitHue(TFT_eSPI& t, uint32_t h, int v) {
    const uint32_t h6 = (h & 0xFFFF) * 6;
    const int f = (int)(h6 >> 8 & 255), up = v * f >> 8, down = v - up;
    switch (h6 >> 16) {
        case 0:  return t.color565((uint8_t)v, (uint8_t)up, 0);
        case 1:  return t.color565((uint8_t)down, (uint8_t)v, 0);
        case 2:  return t.color565(0, (uint8_t)v, (uint8_t)up);
        case 3:  return t.color565(0, (uint8_t)down, (uint8_t)v);
        case 4:  return t.color565((uint8_t)up, 0, (uint8_t)v);
        default: return t.color565((uint8_t)v, 0, (uint8_t)down);
    }
}

static void starsPlanet(bgst_stars::State& S, int i, int yStart, int bandH) {
    S.py[i]   = (int16_t)(yStart + random(bandH / 6, bandH * 5 / 6));
    S.pr[i]   = (uint8_t)random(8, 20);
    S.pv[i]   = (uint8_t)random(26, 57);
    S.ppal[i] = (uint8_t)random(0, 3);
}

void drawStarfield(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    now = kitBeat(now);
    using namespace bgst_stars;
    State& S = bgState<State>(BGS_STARS);
    const int w     = t.width();
    const int bandH = yEnd - yStart;
    if (bandH < 8) return;
    if (!S.inited) {
        for (uint8_t i = 0; i < NP; i++) { S.px[i] = random(0, w) * 256; starsPlanet(S, i, yStart, bandH); }
        bigEyesForget();
        S.warpNext = now + (uint32_t)random(4000, 9000);
        S.jNextAt  = now + (uint32_t)random(1500, 4000);
        S.glitchAt = now + (uint32_t)random(6000, 14000);
        S.inited   = true;
    }

    // The vanishing point wanders, on a different period each way.
    const int cx = w / 2              + kitSway(turnOf(now, 2860.0f), 14);
    const int cy = yStart + bandH / 2 + icos256(turnOf(now, 2217.0f)) * 9 / 256;
    // Wide screens squash the rings a little; a tall one keeps them round.
    const int aspect = (bandH * 5 > w * 8) ? 256 : bandH * 320 / w;
    const int maxR   = isqrtInt(w * w + bandH * bandH) * 159 >> 8;

    t.fillRect(0, yStart, w, bandH, BG);
    KitPen pen(t);
    pen.clip(yStart, yEnd);

    // ---- the field, and the warp that comes over it every so often
    if (now >= S.warpNext + 1900u && now >= S.warpNext) S.warpNext = now + (uint32_t)random(6000, 14000);
    S.warp += ((now >= S.warpNext ? 7 * 256 : 256) - S.warp) * 18 * s_steps >> 8;
    const int hop = 22 + (S.warp * 30 >> 8), step = hop * s_steps, back = hop * s_tail;
    S.gone += (uint32_t)step;
    // Where a star is comes from its number: how far we have flown, and which time
    // round this is for it, which is what puts it somewhere else the next time.
    static const uint32_t DEEP = 424 * 16;
    for (uint32_t i = 0; i < NS; i++) {
        const uint32_t at = S.gone + kitHash(i) % DEEP, h = kitHash(at / DEEP * 97u + i + 500u);
        const int sz = (int)(430 * 16 - at % DEEP), sx = (int)((h & 511) * 401 >> 9) - 200, sy = (int)((h >> 9 & 511) * 321 >> 9) - 160;
        const int k = 1760 * 256 / sz;
        const int x = cx + (sx * k >> 8), y = cy + (sy * k >> 8);
        if (x < 0 || x >= w || y < yStart || y >= yEnd) continue;
        const uint8_t  bri = (uint8_t)(255 - (sz * 55 >> 11));
        const uint8_t  col = c8of(t.color565(bri, bri, bri > 235 ? 255 : bri + 20));
        if (S.warp > 410) {
            const int kp = 1760 * 256 / (sz + back);
            kitLine(pen, cx + (sx * kp >> 8), cy + (sy * kp >> 8), x, y, col);
        } else pen.put(x, y, col);
    }

    // ---- the tunnel: seven-sided rings, each a third again as wide as the one
    // behind it. The corners point the same seven ways on every ring, so those
    // are worked out once, and a ring is two multiplications a corner.
    {
        const uint32_t dt = (uint32_t)s_steps * 50u;
        const int rush = 141 + (S.warp * 115 >> 8);
        S.tunPhase = (int32_t)((S.tunPhase + (int32_t)(dt * 36u) * rush / 256) & 0x1FFFF);     // two rings: the colours alternate
        S.tunSpin += dt * 1482u * (uint32_t)rush >> 8;
        const uint16_t spin = (uint16_t)(S.tunSpin >> 8);
        const int drift = kitSway(turnOf(now, 4000.0f), 1966);
        int ux[SIDES], uy[SIDES];
        for (int k = 0; k < SIDES; k++) {
            ux[k] = icos256((uint16_t)(spin + k * 9362));
            uy[k] = kitSway(spin + k * 9362, aspect);
        }
        // e^(-0.3 * phase), then out from the far end a ring at a time.
        const uint32_t e = (uint32_t)S.tunPhase * 1229u >> 13;            // 0.3 * phase, x 32768
        const uint32_t e2 = e * e >> 15, e3 = e2 * e >> 15;
        int r = (int)((uint32_t)(maxR * 983 >> 8) * (32768u - e + e2 / 2 - e3 / 6) >> 15);
        for (int i = 14; i >= -2; i--, r += r * 1433 >> 12) {              // r x 256
            if (r < 3 * 256 || r > maxR * 486) continue;
            int d = (i * 256 + (S.tunPhase >> 8)) / 15;                   // 0 near, 256 at the back
            if (d < 0) d = 0;
            const uint8_t col = c8of((i & 1) ? kitHue(t, (uint32_t)(43254 + drift), 255 - (d * 158 >> 8))
                                         : kitHue(t, (uint32_t)(52429 + drift), 184 - (d * 107 >> 8)));
            const int lw = 1075 * (256 - d) >> 16;
            int px = cx + (r * ux[SIDES - 1] >> 16), py = cy + (r * uy[SIDES - 1] >> 16);
            for (int k = 0; k < SIDES; k++) {
                const int nx = cx + (r * ux[k] >> 16), ny = cy + (r * uy[k] >> 16);
                kitLine(pen, px, py, nx, ny, col, lw >= 2 ? lw : 1);
                px = nx; py = ny;
            }
        }
    }

    // ---- two planets, drifting over
    static const uint8_t PAL[3][9] = {
        { 200,106, 60,  224,138, 74,  168, 80, 44 },
        {  70,120,190,   96,160,220,   48, 84,150 },
        { 150, 90,180,  186,124,214,  110, 58,140 },
    };
    for (uint8_t i = 0; i < NP; i++) {
        S.px[i] += S.pv[i] * s_steps;
        if ((S.px[i] >> 8) - S.pr[i] > w) { starsPlanet(S, i, yStart, bandH); S.px[i] = -(S.pr[i] + 2) * 256; }
        const int R = S.pr[i], ox = S.px[i] >> 8, oy = S.py[i];
        if (oy - R < yStart || oy + R >= yEnd) continue;
        for (int dy = -R; dy <= R; dy++) {
            const int hw = isqrtInt(R * R - dy * dy);
            if (hw < 1) continue;
            const uint8_t* const p = PAL[S.ppal[i]] + (dy + R) * 3 / (2 * R + 1) * 3;
            const int sw = (hw * 2 + 1) / 3;
            pen.line(ox - hw, oy + dy, hw * 2 + 1 - sw, c8of(t.color565(p[0], p[1], p[2])));
            const uint8_t dark = c8of(t.color565(p[0] / 3, p[1] / 3, p[2] / 3));
            pen.line(ox + hw - sw + (sw ? 0 : 1), oy + dy, sw + 1, dark);
            pen.line(ox + hw - sw * 3 / 2, oy + dy, sw / 2, c8of(t.color565(p[0] * 2 / 3, p[1] * 2 / 3, p[2] * 2 / 3)));
        }
    }

    // ---- the junk that comes down the tunnel
    if (due(now, S.jNextAt)) {
        for (uint8_t i = 0; i < NJ; i++) {
            if (S.jz[i]) continue;
            const uint16_t a = (uint16_t)random(0, 65536);
            const int rad = random(42, 88);
            S.jz[i]    = 300 * 16;
            S.jx[i]    = (int16_t)(icos256(a) * rad >> 8);
            S.jy[i]    = (int16_t)(isin256(a) * rad * 200 >> 16);
            S.jkind[i] = (uint8_t)random(0, JUNK_KINDS);
            break;
        }
        S.jNextAt = now + (uint32_t)random(6500, 11000);
    }
    for (uint8_t i = 0; i < NJ; i++) {
        if (!S.jz[i]) continue;
        S.jz[i] = (int16_t)(S.jz[i] - ((S.jz[i] >> 5) + 6) * (256 + S.warp / 2) * s_steps / 256);
        if (S.jz[i] < 6 * 16) { S.jz[i] = 0; bigEyeGone((int8_t)i); continue; }
        const int k = 1760 * 256 / S.jz[i];
        const int x = cx + (S.jx[i] * k >> 8), y = cy + (S.jy[i] * k >> 8);
        int s = 60 * k >> 8;
        if (s < 2)  s = 2;
        if (s > 52) s = 52;
        if (x + s < 0 || x - s >= w || y + s < yStart || y - s >= yEnd) {
            // Off the side: gone for good once it is close, not when it only starts out there.
            if (S.jz[i] < 120 * 16) { S.jz[i] = 0; bigEyeGone((int8_t)i); }
            continue;
        }
        if (S.jkind[i] == 0 && s >= EYE_CATCH_MIN_R) publishBigEye(x, y, s, (int8_t)i, now);
        drawJunk(pen, S.jkind[i], x, y, s);
    }
    drawEyeCatchFx(t, now);

    // ---- a torn band or five, now and then
    if (now >= S.glitchAt + 240) S.glitchAt = now + (uint32_t)random(8000, 18000);
    else if (now >= S.glitchAt) {
        uint32_t dice = now * 2654435761u;               // the same torn bands until the next beat
        auto roll = [&](int a, int b) { dice = dice * 1664525u + 1013904223u; return a + (int)((dice >> 8) % (uint32_t)(b - a)); };
        for (int k = 0; k < 5; k++) {
            const int gy = yStart + roll(0, bandH - 6), gh = roll(2, 7), off = roll(-20, 21);
            t.fillRect(off, gy, w, gh, blend(BG, roll(0, 2) ? CYAN : VAPOR_PINK, (uint16_t)roll(90, 190)));
        }
    }
}
