// SquachWatch-CYD -- the FLYING TOASTERS background: a piece of theme.cpp, included once, inside namespace Theme.
// Wing width along its length, sampled at the 9 points the wing is built
// from. Baked rather than evaluated because the real curve is
// (1-t^5)^0.45 * (0.4 + 0.6*min(1, t/0.3)), and two powf() calls per point
// per wing per sprite per frame is a lot of transcendental for a shape
// that never changes. The profile holds its width through the middle and
// drops only at the very end -- a width that falls off linearly gives a
// spike, and the tip has to read as rounded.
static const uint8_t WING_PROFILE[9] = {     // x 256
    102, 166, 230, 255, 252, 245, 227, 185, 0
};

// One rounded bird wing: a curved lobe with a few feather divisions drawn
// back onto it. It beats by swinging about the shoulder, which is what a
// bird does -- a wing that only slides up and down reads as being dragged.
static void wingAt(KitPen& pen, int sx, int sy, int len, int ang, int width,         // places and lengths x 256, angles 65536ths of a turn
                   uint8_t ndiv, uint16_t body, uint16_t edge, int da, uint16_t shade) {
    static const uint8_t N = 8;
    int16_t tx[N + 1], ty[N + 1], bx[N + 1], by[N + 1];
    int16_t cx[N + 1], cy[N + 1];
    for (uint8_t i = 0; i <= N; i++, ang += da) {
        const int sn = isin256((uint16_t)ang), cs = icos256((uint16_t)ang);
        const int wgt = (WING_PROFILE[i] * width >> 8) * len >> 8;                   // x 256
        const int hi = wgt * 148 >> 8, lo = wgt * 113 >> 8;
        cx[i] = (int16_t)(sx >> 8);                    cy[i] = (int16_t)(sy >> 8);
        tx[i] = (int16_t)((sx - (sn * hi >> 8)) >> 8); ty[i] = (int16_t)((sy + (cs * hi >> 8)) >> 8);
        bx[i] = (int16_t)((sx + (sn * lo >> 8)) >> 8); by[i] = (int16_t)((sy - (cs * lo >> 8)) >> 8);
        sx += cs * (len >> 3) >> 8;
        sy += sn * (len >> 3) >> 8;
    }

    int16_t hx[2 * (N + 1)], hy[2 * (N + 1)];
    uint8_t n = 0;
    for (uint8_t i = 0; i <= N; i++)      { hx[n] = tx[i]; hy[n] = ty[i]; n++; }
    for (int8_t i = (int8_t)N; i >= 0; i--) { hx[n] = bx[i]; hy[n] = by[i]; n++; }
    kitPoly(pen, hx, hy, n, c8of(body));

    for (uint8_t i = 0; i < n; i++) {
        const uint8_t j = (uint8_t)((i + 1) % n);
        kitLine(pen, hx[i], hy[i], hx[j], hy[j], c8of(edge));
    }
    // Shade whichever edge actually ends up LOWER on screen, rather than
    // always the same array. The flock only ever wears wings on one flank
    // so this never showed there, but Squachy wears a mirrored pair -- and
    // mirroring flips the sign of the normal, which swaps which of top/bot
    // is the lower edge. A fixed choice therefore put the shadow under one
    // wing and over the other, which reads as one wing being upside down.
    const bool shadeTop = ty[N / 2] > by[N / 2];
    const int16_t* sxArr = shadeTop ? tx : bx;
    const int16_t* syArr = shadeTop ? ty : by;

    // 2*(N+1), not N+3. The shade polygon walks the centreline out and the
    // shaded edge back, so it holds two runs of (N-1) points -- 14 at N=8,
    // where N+3 is 11. The three-entry overflow ran off the end of shx into
    // shy, so three coordinates became garbage and fillPoly drew spans to
    // wherever they landed: stray white lines trailing off the wings.
    int16_t shx[2 * (N + 1)], shy[2 * (N + 1)];
    uint8_t sn = 0;
    for (uint8_t i = 2; i <= N; i++) { shx[sn] = cx[i]; shy[sn] = cy[i]; sn++; }
    for (int8_t i = (int8_t)N; i >= 2; i--) { shx[sn] = sxArr[i]; shy[sn] = syArr[i]; sn++; }
    kitPoly(pen, shx, shy, sn, c8of(shade));

    for (uint8_t d = 1; d <= ndiv; d++) {
        uint8_t i0 = (uint8_t)((208 + 128 * d) / 100);
        uint8_t i1 = (uint8_t)(i0 + 2);
        if (i1 > N) i1 = N;
        if (i1 <= i0) break;
        kitLine(pen, cx[i0], cy[i0], sxArr[i1], syArr[i1], c8of(edge));
    }
}
void drawWing(TFT_eSPI& t, float sx, float sy, float len, float angDeg,
              float flap, float width, uint8_t ndiv,
              uint16_t body, uint16_t edge, float curl, float lift,
              uint16_t shade) {
    KitPen pen(t);
    wingAt(pen, (int)(sx * 256.0f), (int)(sy * 256.0f), (int)(len * 256.0f), (int)((angDeg + flap * lift) * 182.04f), (int)(width * 256.0f),
           ndiv, body, edge, (int)(curl * 1365.3f), shade);
}

// HIGH SWEEP: chrome body, two slots, and rounded wings mounted on the
// SIDES -- far wing, then the body, then the near wing, so the body sits
// between them the way a bird's does. Shoulders are set high and both
// wings sweep upward, which is the posture that reads most like a bird
// rather than a box with fins.
//
// The chrome ramp is chosen by what it QUANTISES to, not by how it looks
// unquantised. RGB332 gives blue only four levels, so an obvious-looking
// chrome like (200,205,228) lands on (219,219,255) -- lavender. These sit
// on (182,182,170), the closest neutral available at this lightness.
// A slice of toast, flying under its own power just like the toasters --
// the signature After Dark gag. INNER CRUMB: the source draws it as an
// isometric slab with real crust thickness, not as the upright rounded
// square this used to be. Two flat tones for the face (crust rim, pale
// middle) rather than a gradient, which would band in RGB332.
//
// x,y is the top-left of the whole slab including its thickness.
// The toaster and what comes out of it, in pixels at full size. Wings are bent as
// they are drawn (wingAt); the rest are pictures.
static void drawToasterAt(KitPen& pen, int x, int y, uint32_t now, uint16_t bodyCol, int scale) {
    static const int8_t BODY[] = { SH(SH_ROUND, 0), 0,0,44,30,8, SH(SH_ROUND, 1), 1,1,43,29,7, SH(SH_BOX, 2), 4,21,40,25, SH(SH_BOX, 3), 4,25,40,28, SH(SH_BOX, 5), 7,14,36,16,
                                   SH(SH_BOX, 6), 9,5,36,9, SH(SH_BOX, 7), 11,6,34,8, SH(SH_BOX, 6), 9,12,36,16, SH(SH_BOX, 8), 11,13,34,15, SH(SH_BOX, 4), 37,14,41,24, SH(SH_BOX, 6), 38,15,40,23, 0 };
    const uint16_t dark = (uint16_t)0x3195, wh = (uint16_t)0xFFFF, wh3 = (uint16_t)0xAD77, wh2 = (uint16_t)0xD6DB;
    const uint8_t pal[9] = { c8of(0x31AC), c8of(bodyCol), blend8(bodyCol, dark, 70), blend8(bodyCol, dark, 130), blend8(bodyCol, dark, 200), c8of(0xFFDF), c8of(0x1083), c8of(0x92C3), c8of(0x6982) };
    const int flap = isin256((uint16_t)((now + (uint32_t)x * 37u) % 500u * 131u)) * 14, bx = x * 256 + 44 * scale, by = y * 256;
    wingAt(pen, bx - 13 * scale, by + 31 * scale / 2, 28 * scale, 45147 + flap, 120, 3, wh, wh3, -751, wh2);
    kitShapes(pen, BODY, x, y, scale, pal);
    wingAt(pen, bx - 17 * scale, by + 33 * scale / 2, 35 * scale, 38957 + flap, 131, 3, wh, wh3, -751, wh2);
}
static void drawToastAt(KitPen& pen, int x, int y, uint32_t now, bool hasFace, int scale, bool burnt) {
    static const int8_t SLICE[] = { SH(SH_QUAD, 0), -26,0, 0,14, 0,21, -26,7, SH(SH_QUAD, 1), 0,14, 26,0, 26,7, 0,21, SH(SH_QUAD, 2), 0,-14, 26,0, 0,14, -26,0, SH(SH_QUAD, 3), 0,-10, 18,0, 0,10, -18,0,
                                    SH(SH_LINE, 0), 0,-14,26,0, SH(SH_LINE, 0), 26,0,0,14, SH(SH_LINE, 0), 0,14,-26,0, SH(SH_LINE, 0), -26,0,0,-14, 0 };
    static const int8_t FACE[] = { SH(SH_BOX, 4), -7,-3,-4,0, SH(SH_BOX, 4), 4,-3,7,0, 0 }, FLAT[] = { SH(SH_LINE, 4), -5,5,5,5, 0 }, OH[] = { SH(SH_BOX, 4), -2,3,2,7, 0 };
    static const uint8_t PAL[2][5] = { { c8of(0x92C4), c8of(0xC427), c8of(0xEDEF), c8of(0xF6B3), c8of(0x3921) }, { c8of(0x2861), c8of(0x5181), c8of(0x7AC2), c8of(0x9383), c8of(0x3921) } };
    const int cx = x + (26 * scale >> 8), cy = y + (14 * scale >> 8);
    kitShapes(pen, SLICE, cx, cy, scale, PAL[burnt]);
    if (burnt) for (int k = 0; k < 5; k++)                        // a wisp of smoke, thinner as it goes
        pen.put(cx + isin256((uint16_t)(turnOf(now, 240.0f) + k * 9387 + x * 1356)) * k * scale / 72000, cy - ((14 + k * 7 / 2) * scale >> 8), blend8(BG, WHITE, 120 - k * 22));
    if (!hasFace) return;
    kitShapes(pen, FACE, cx, cy, scale, PAL[0]);
    kitShapes(pen, isin256((uint16_t)(turnOf(now, 500.0f) + x * 10430)) > 0 ? FLAT : OH, cx, cy, scale, PAL[0]);
}

// Boris, Berkeley Systems' cat and the deepest cut in the whole After Dark
// catalogue -- he turned up across several of their modules. He drifts
// through batting at a slice of toast that travels just ahead of him, so
// the gag is self-contained rather than needing him to find real toast to
// interact with.
//
// Drawn as a side-on silhouette in two greys: at this size a cat reads by
// outline alone -- ears, back, haunch, tail -- and any interior detail
// beyond eyes and a nose just turns him into a smudge.
static void drawBorisAt(KitPen& pen, int x, int y, uint32_t now, int scale, bool swipe) {
    static const int8_t CAT[] = { SH(SH_ROUND, 0), 4,10,28,22,5, SH(SH_ROUND, 1), 3,12,14,23,5, SH(SH_ROUND, 1), 23,4,37,16,5, SH(SH_QUAD, 1), 24,6, 26,-1, 30,5, 30,5, SH(SH_QUAD, 1), 32,5, 36,-1, 37,6, 37,6,
                                  SH(SH_QUAD, 3), 26,5, 27,1, 29,5, 29,5, SH(SH_QUAD, 3), 33,5, 35,1, 36,6, 36,6, SH(SH_BOX, 2), 27,8,30,11, SH(SH_BOX, 2), 33,8,36,11, SH(SH_BOX, 3), 37,12,38,13, SH(SH_ROUND, 1), 6,19,15,24,2, 0 };
    static const int8_t REST[] = { SH(SH_ROUND, 1), 24,18,33,23,2, 0 }, SWIPE[] = { SH(SH_ROUND, 1), 34,13,46,18,2, SH(SH_BOX, 3), 45,13,47,15, 0 };
    static const uint8_t PAL[4] = { c8of(0x630E), c8of(0x94B5), c8of(0xD72B), c8of(0xE474) };
    // The tail bends a little more at each of its three joints.
    const int sw = isin256(turnOf(now, 300.0f)) * 9, len = (7 * scale + 128) >> 8;
    int tx = x + ((4 * scale + 128) >> 8), ty = y + ((17 * scale + 128) >> 8);
    for (int k = 1; k < 4; k++) {
        const uint16_t a = (uint16_t)(34420 + sw * k);
        const int nx = tx - icos256(a) * len / 256, ny = ty - kitSway(a, len);
        kitLine(pen, tx, ty, nx, ny, PAL[0], 2);
        tx = nx; ty = ny;
    }
    kitShapes(pen, CAT, x, y, scale, PAL);
    kitShapes(pen, swipe ? SWIPE : REST, x, y, scale, PAL);
}

// The lil guy, walking the same line the Mowin' Man does. He was drawn for a
// background that got shelved, and this is the whole of him that survived --
// eight frames of a walk cycle in flash (see lil_guy.h) and a cameo once every
// five minutes.
//
// He is a nod to a certain 1991 game about small people walking the wrong way,
// so he is drawn like one: three flat colours and no face. The walk is the
// art's own, pixel for pixel. All that is added is the dark line round him
// (2026-12-26), because without it he was a pale smudge beside a Squachy who
// has one. An eye and some shading were tried, and he stopped being the joke.
//
// The frame comes off the clock rather than off a frame counter, because 80 ms
// is slower than this board's own frame time and a counter would run him at
// whatever speed the rest of the scene happened to be managing.
void drawLilGuy(TFT_eSPI& t, int x, int baseY, uint32_t now, uint8_t scale, bool flip, int floorY) {   // floorY: nothing of him below it
    static const uint16_t COL[3] = { 0x07FF, 0xFE9E, 0x9A1F };   // hair, skin, body
    const uint32_t* art = LILGUY + (now / 80u) % LILGUY_FRAMES * LILGUY_H;
    const int s = scale ? scale : 2, top = baseY - LILGUY_H * s;
    // The line round him first, then him. The art faces right, so travelling
    // left is the mirrored column.
    for (int pass = 0; pass < 2; pass++) for (int r = 0; r < LILGUY_H; r++) for (int c = 0; c < LILGUY_W; c++) {
        const uint8_t k = (uint8_t)((art[r] >> (c * 2)) & 3u);
        const int o = pass ? 0 : 1;
        if (k && top + (r + 1) * s <= floorY) t.fillRect(x + (flip ? LILGUY_W - 1 - c : c) * s - o, top + r * s - o, s + o * 2, s + o * 2, pass ? COL[k - 1] : 0x0800);
    }
}

// Mowin' Man, from the module of the same name -- a small figure who walks
// the bottom edge pushing a mower. The original mowed the desktop; there
// is no desktop here, so he mows a strip of grass that grows back behind
// him, which is the same joke without needing something to destroy.
static void drawMowinManAt(KitPen& pen, int x, int baseY, uint32_t now, int scale) {
    static const int8_t LEG[] = { SH(SH_BOX, 2), 0,-9,3,0, 0 };
    static const int8_t MAN[] = { SH(SH_ROUND, 1), 4,-19,14,-8,3, SH(SH_BOX, 0), 13,-17,20,-14, SH(SH_DISC, 0), 9,-22,4, SH(SH_BOX, 5), 5,-26,14,-23, 0 };
    static const int8_t MOWER[] = { SH(SH_BAR, 4), 19,-16,27,-4,1, SH(SH_ROUND, 3), 21,-7,35,-1,2, SH(SH_DISC, 2), 23,-1,2, SH(SH_DISC, 2), 33,-1,2, 0 };
    static const uint8_t PAL[6] = { c8of(0xEDD1), c8of(0x43D9), c8of(0x39EB), c8of(0xC9E6), c8of(0x94B5), c8of(0x2947) };
    const bool step = now / 180u & 1u;
    const int by = baseY + (step ? 0 : (scale + 128) >> 8);
    kitShapes(pen, LEG, x + ((6 * scale + 128) >> 8), by, scale, PAL);
    kitShapes(pen, LEG, x + (((step ? 10 : 3) * scale + 128) >> 8), by, scale, PAL);
    kitShapes(pen, MAN, x, by, scale, PAL);
    kitShapes(pen, MOWER, x, baseY, scale, PAL);
}

// Defined further down, next to backgroundTap() which consumes it.
static void publishGoldToaster(int cx, int cy, int hw, int hh, uint32_t now);
static void publishFlockToaster(uint8_t i, int cx, int cy, int hw, int hh, uint32_t now);
static int8_t s_flockTaken = -1;     // a toaster tapped three times, to be dropped from the flock

namespace bgst_toast {
static const uint8_t N       = 6 * SQW_BG_DENSITY;
static const uint8_t NT      = 8 * SQW_BG_DENSITY;
static const uint8_t NSTAR   = 44 * SQW_BG_DENSITY;
static const uint8_t CMTRAIL = 30;                       // how many steps of the comet's path its tail is

// Places are x 256 unless it says otherwise.
struct Thing { int32_t x, y; uint16_t scale; bool gold, face, burnt; };
struct State {
    Thing    toaster[N] = {}, toast[NT] = {};
       // x 64
    int32_t  ssX = 0, ssY = 0, ssV = 0;                  // the shooting star
    uint8_t  ssAge = 0, ssLife = 0;
    int32_t  cmX = 0, cmY = 0;                           // the comet, and its tail in pixels
    int16_t  cmVX = 0, cmVY = 0, cmTurn = 0;             // x 4096, and 65536ths of a radian a step
    uint8_t  cmHn = 0;
    int32_t  boX = 0, mmX = 0, lgX = 0;
    int16_t  boY = 0;
    uint16_t boS = 256;
    bool     cmLive = false, boLive = false, mmLive = false, lgLive = false, inited = false;
    uint32_t ssNext = 0, cmNext = 0, boNext = 0, mmNext = 0, lgNext = 0;
};
}  // namespace bgst_toast

// One of the flock starts again off the left edge, somewhere new.
static void toastThrow(bgst_toast::Thing& f, bool toaster, int x, int yStart, int yEnd) {
    f.x     = x * 256;
    f.y     = random(yStart + 12, yEnd - 14) * 256;
    f.gold  = toaster && random(0, 40) == 0;
    f.face  = random(0, 3) == 0;
    f.burnt = random(0, 7) == 0;
    f.scale = (uint16_t)((toaster ? 141 : 128) + random(0, toaster ? 115 : 102));
}

void drawFlyingToasters(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    now = kitBeat(now);
    using namespace bgst_toast;
    State& S = bgState<State>(BGS_TOASTERS);
    const int w = t.width(), bandH = yEnd - yStart;
    if (bandH < 20) return;
    const uint16_t chromeCol = (uint16_t)0xBDF2, goldCol = (uint16_t)0xFEA7;

    if (!S.inited) {
        for (uint8_t i = 0; i < N; i++)  { toastThrow(S.toaster[i], true, random(-w, w), yStart, yEnd); S.toaster[i].gold = false; }
        for (uint8_t i = 0; i < NT; i++) toastThrow(S.toast[i], false, random(-w, w), yStart, yEnd);
        S.ssNext = now + (uint32_t)random(2500, 7000);
        S.cmNext = now + (uint32_t)random(9000, 22000);
        S.boNext = now + (uint32_t)random(40000, 90000);
        S.mmNext = now + (uint32_t)random(55000, 120000);
        S.lgNext = now + 20000u;
        S.inited = true;
    }

    t.fillRect(0, yStart, w, bandH, BG);
    KitPen pen(t);

    // ---- stars, sliding slowly down and to the left, each breathing on its own
    const uint16_t t900 = turnOf(kitCalm(now, 4), 900.0f);
    const uint32_t beat = now / ANIM_REF_MS, left = (beat >> 4) % (uint32_t)w;       // they all go by a pixel together
    for (uint32_t i = 0; i < NSTAR; i++) {
        const uint32_t h = kitHash(i + 21), q = kitHash(h);
        int x = (int)(h % (uint32_t)w) - (int)left;
        if (x < 0) x += w;
        const int y = yStart + (int)((q + (beat >> 5)) % (uint32_t)bandH), mag = (h >> 24 & 7) ? 70 + (int)(q >> 24) * 80 / 256 : 200 + (int)(q >> 24) * 56 / 256;
        int b = mag + (kitSway(t900 + (h >> 16), 38));
        if (b < 24)  b = 24;
        if (b > 255) b = 255;
        const uint16_t sc = t.color565((uint8_t)b, (uint8_t)b, (uint8_t)(b > 235 ? 255 : b + 20));
        pen.put(x, y, c8of(sc));
        if (mag >= 200) {
            const uint8_t dim = blend8(BG, sc, 150);
            pen.line(x - 1, y, 3, dim); pen.put(x, y, c8of(sc));
            pen.put(x, y - 1, dim); pen.put(x, y + 1, dim);
        }
    }

    // ---- a shooting star
    if (!S.ssLife && now >= S.ssNext) {
        S.ssX    = random(w / 4, w) * 256;
        S.ssY    = random(yStart, yStart + bandH / 3) * 256;
        S.ssV    = random(5 * 256, 9 * 256);
        S.ssAge  = 0;
        S.ssLife = (uint8_t)random(16, 30);
    }
    if (S.ssLife && s_steps) {
        S.ssAge = (uint8_t)(S.ssAge + s_steps);
        if (S.ssAge >= S.ssLife || S.ssX < -20 * 256 || (S.ssY >> 8) > yEnd) { S.ssLife = 0; S.ssNext = now + (uint32_t)random(2500, 7000); }
    }
    if (S.ssLife) {
        const int vx = -S.ssV * 220 >> 8, vy = S.ssV / 2;
        S.ssX += vx * s_steps;
        S.ssY += vy * s_steps;
        const int left = S.ssLife - S.ssAge;
        int amp = S.ssAge < 4 ? 64 * (S.ssAge + 1) - 1 : 255;
        if (left < 6) amp = 42 * (left > 0 ? left : 0);
        for (int k = 0; k < 3; k++)
            t.drawLine((S.ssX - vx * k * 12 / 5) >> 8, (S.ssY - vy * k * 12 / 5) >> 8, (S.ssX - vx * (k + 1) * 12 / 5) >> 8, (S.ssY - vy * (k + 1) * 12 / 5) >> 8,
                       blend(BG, WHITE, (uint16_t)(amp * (200 - k * 62) / 255)));
        t.drawPixel(S.ssX >> 8, S.ssY >> 8, blend(BG, WHITE, (uint16_t)amp));
    }

    // ---- a comet, on a path that bends a little, its tail where it has been
    if (!S.cmLive && now >= S.cmNext) {
        S.cmLive = true;
        S.cmX    = (w + 30) * 256;
        S.cmY    = random(yStart + 4, yEnd - bandH / 3) * 256;
        S.cmVX   = (int16_t)-random(6963, 11878);
        S.cmVY   = (int16_t)random(1434, 3686);
        S.cmTurn = (int16_t)random(-87, 88);
        S.cmHn   = 0;
    }
    if (S.cmLive) {
        for (int n = s_steps; n > 0; n--) {
            const int vx = S.cmVX - (S.cmVY * S.cmTurn >> 16);
            S.cmVY = (int16_t)(S.cmVY + (S.cmVX * S.cmTurn >> 16));
            S.cmVX = (int16_t)vx;
            S.cmX += S.cmVX / 16;
            S.cmY += S.cmVY / 16;
        }
        const int hx = S.cmX >> 8, hy = S.cmY >> 8;
        if (S.cmHn < CMTRAIL) S.cmHn = (uint8_t)(S.cmHn + s_steps < CMTRAIL ? S.cmHn + s_steps : CMTRAIL);
        const uint16_t ICE = (uint16_t)0xBF1F;
        // Its tail is the way it came, worked out backwards from here.
        {
            int32_t x = S.cmX, y = S.cmY, vx = S.cmVX, vy = S.cmVY;
            for (int k = 1; k < S.cmHn; k++) {
                const int ax = x >> 8, ay = y >> 8, age = 256 - k * 256 / CMTRAIL, ox = vx + (vy * S.cmTurn >> 16);
                x -= vx / 16; y -= vy / 16;
                vy -= vx * S.cmTurn >> 16; vx = ox;
                kitLine(pen, ax, ay, x >> 8, y >> 8, blend8(BG, ICE, 20 + (200 * age >> 8) * age / 256), age > 215 ? 5 : age > 148 ? 3 : 1);
            }
        }
        const int pulse = isin256(turnOf(now, 110.0f));
        kitOval(pen, hx, hy, 3, 3, 0xFF);
        t.drawCircle(hx, hy, 4, blend(BG, ICE, (uint16_t)(170 + (pulse * 60 >> 8))));
        t.drawCircle(hx, hy, 6, blend(BG, ICE, (uint16_t)(60 + (pulse * 34 >> 8))));
        if (hx < -70 || hy > yEnd + 24 || hy < yStart - 24) { S.cmLive = false; S.cmNext = now + (uint32_t)random(9000, 22000); }
    }

    // ---- the flock
    // The flock goes forward every second beat, about a pixel, and all of it at once;
    // in between only wings move.
    const int fly = kitSteps(now, 2) * 2;
    const uint32_t calm = kitCalm(now, 2);
    for (uint8_t i = 0; i < N; i++) {
        Thing& f = S.toaster[i];
        f.x += ((154 + (i % 3) * 64) * f.scale >> 8) * fly;
        f.y -= ((38 + (i % 2) * 26) * f.scale >> 8) * fly;
        // One that has gone home with somebody comes round again as new.
        if (s_flockTaken == (int8_t)i) { s_flockTaken = -1; f.x = (w + 50) * 256; }
        if ((f.x >> 8) > w + 40 || (f.y >> 8) < yStart - 44) toastThrow(f, true, -random(0, 40) - 70, yStart, yEnd);
        const int x = f.x >> 8, y = f.y >> 8, hw = 22 * f.scale >> 8, hh = 15 * f.scale >> 8;
        Squachy::toasterNear(x, y);
        drawToasterAt(pen, x, y, now, f.gold ? goldCol : chromeCol, f.scale);
        // Only one that is all on the screen can be caught.
        if (x >= 0 && x + 2 * hw <= w) {
            if (f.gold) publishGoldToaster(x + hw, y + hh, hw, hh, now);
            else        publishFlockToaster(i, x + hw, y + hh, hw, hh, now);
        }
        if (f.gold) for (int k = 1; k <= 3; k++) t.drawPixel(x - k * 7 / 2, y + k * 9 / 10 + 6, blend(BG, goldCol, (uint16_t)(180 - k * 50)));
    }
    for (uint8_t i = 0; i < NT; i++) {
        Thing& f = S.toast[i];
        f.x += ((179 + (i % 3) * 51) * f.scale >> 8) * fly;
        f.y -= ((46 + (i % 2) * 31) * f.scale >> 8) * fly;
        if ((f.x >> 8) > w + 40 || (f.y >> 8) < yStart - 30) toastThrow(f, false, -random(0, 60) - 16, yStart, yEnd);
        drawToastAt(pen, f.x >> 8, f.y >> 8, calm, f.face, f.scale, f.burnt);
    }

    // ---- the cat, after a piece of toast of its own
    if (!S.boLive && now >= S.boNext) {
        S.boLive = true;
        S.boX    = -70 * 256;
        S.boY    = (int16_t)random(yStart + 10, yEnd - 46);
        S.boS    = (uint16_t)random(166, 269);
    }
    if (S.boLive) {
        S.boX += 282 * s_steps;
        const int x = S.boX >> 8, y = S.boY + kitSway(turnOf(now, 620.0f), 5);
        const bool swipe = now / 900u % 3u == 0u;
        drawToastAt(pen, x + (52 * S.boS >> 8) + (swipe ? 5 : 0), y - 4 + kitSway(turnOf(now, 300.0f), 3), now, false, S.boS * 141 >> 8, false);
        drawBorisAt(pen, x, y, now, S.boS, swipe);
        if (x > w + 80) { S.boLive = false; S.boNext = now + (uint32_t)random(40000, 90000); }
    }

    // ---- along the bottom: a man and his mower, or the lil guy, never both
    const int gBase = (s_bgFloor > yStart && s_bgFloor <= yEnd) ? s_bgFloor - 1 : yEnd - 1;
    if (!S.mmLive && now >= S.mmNext) {
        if (S.lgLive) S.mmNext = now + 5000u;
        else {
            S.mmLive = true;
            S.mmX    = -50 * 256;
        }
    }
    if (S.mmLive) {
        S.mmX += 218 * s_steps;
        const int mx = S.mmX >> 8;
        // The grass comes up ahead of him, is down to nothing where he has been, and
        // does not try for long after that.
        for (int i = 0, gx = 0; gx < w; i++, gx += 4) {
            const int ahead = gx - mx, h = (int)(kitHash((uint32_t)i) >> 27);
            int g = ahead > 26 ? (150 - ahead) / 4 - (h & 7) : ahead > -6 ? 1 : ahead > -110 ? 1 + (h - ahead) / 60 : 3 + (ahead + 110 - h) / 8;
            if (g > 4 + (h & 3)) g = 4 + (h & 3);
            if (g > 0) pen.tall(gx, gBase - g, g, (i & 1) ? c8of(0x3CA8) : c8of(0x2B66));
        }
        drawMowinManAt(pen, mx, gBase, now, 218);
        if (mx > w + 170) { S.mmLive = false; S.mmNext = now + (uint32_t)random(55000, 120000); }
    }
    if (!S.lgLive && now >= S.lgNext) {
        if (S.mmLive) S.lgNext = now + 5000u;
        else { S.lgLive = true; S.lgX = -(LILGUY_W * 2 + 4) * 256; }
    }
    if (S.lgLive) {
        S.lgX += 320 * s_steps;
        const int x = S.lgX >> 8;
        drawLilGuy(t, x, gBase, now, 2);
        publishLilGuy(x, gBase, LILGUY_W * 2, LILGUY_H * 2, now);
        if (x > w + 8) { S.lgLive = false; S.lgNext = now + 300000u; }
    }
}
