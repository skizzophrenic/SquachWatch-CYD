// SquachWatch-CYD -- the hill behind the SNOWFALL home screen.
//
// Not a header in the usual sense: a piece of theme.cpp, included once, inside
// namespace Theme, after the riders, the yeti and the background arena. The
// pixel art at the top is made by bake.py; edit that, not these numbers.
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

// The two heaviest parts are functions of their own: inside the big one the
// compiler has no registers left for them.
// ---- the northern lights -------------------------------------------------------
// A curtain of rays in the theme's own colours. Each ray, four pixels wide
// (eight on a wide panel), knows where its foot hangs and how bright it burns.
KIT_PART hillLights(KitPen& pen, int yStart, int bandH, uint32_t bt, int lights) {
    if (lights <= 0) return;
    const uint16_t dusk = c16(C8(1,2,2));
    const uint32_t AU[4] = { rep4(c8of(blend(GREEN, dusk, 150))), rep4(c8of(blend(GREEN, dusk, 70))),
                             rep4(c8of(blend(VAPOR_PINK, dusk, 150))), rep4(c8of(blend(VAPOR_PINK, dusk, 70))) };
    const int w = pen.w, mid = yStart + bandH * 27 / 100, top = pen.y0 > yStart ? pen.y0 : yStart, rw = w > 360 ? 8 : 4;
    for (int x = 0; x + rw <= w; x += rw) {
        const uint32_t u = (uint32_t)(w > 320 ? x * 320 / w : x);
        const int gap = isin256((uint16_t)(u * 120 - bt * 2)) + 130;              // where the curtain parts
        if (gap <= 0) continue;
        const int r = 150 + (isin256((uint16_t)(u * 1700 + bt * 9)) * 44 + isin256((uint16_t)(u * 800 - bt * 4)) * 70) / 256;
        const int ray = (r * (gap > 256 ? 256 : gap) >> 8) * lights / 16;
        const int foot = mid + (isin256((uint16_t)(u * 150 + bt * 3)) * 13 + isin256((uint16_t)(u * 390 - bt * 5)) * 5) * bandH / 205 / 256 + 5;
        const int len = ray * (256 + isin256((uint16_t)(u * 5900 + bt * 6)) / 5 + isin256((uint16_t)(u * 9700 - bt * 5)) / 7) / 256 * (bandH < 210 ? bandH : 210) / 820;
        if (len < 2) continue;
        // from the top down: faint, clearer, brightest, and the hem
        const int at[5] = { foot - len, foot - len * 66 / 100, foot - (ray > 110 ? len * (ray - 110) / 220 : 0), foot, foot + (len > 9 ? 2 : 0) };
        for (int k = 0; k < 4; k++) {
            const uint32_t v = k == 3 ? AU[2] : k == 2 ? AU[1] : AU[0];
            const int q = k == 0 ? 1 : 2;                         // the sky shows through all of it
            const int y = at[k] > top ? at[k] : top;
            pen.shine(x, y, rw, at[k + 1] - y, (uint8_t)v, q);
        }
    }
}

KIT_PART hillPeaks(KitPen& pen, int foot, int bandH, int storm, int day16) {
    static const uint8_t PEAK[4][2] = { { 69, 27 }, { 4, 28 }, { 86, 30 }, { 29, 34 } };   // where, how high
    static const int8_t ZIG[16] = { 0, 1, 1, 0, -1, 0, 2, 1, 0, -1, -2, -1, 0, 1, 0, -1 };
    const int w = pen.w, high = bandH * 34 / 100;
    const uint8_t haze = storm > 7 ? C8(3,4,2) : C8(2,3,2);
    int was = -999; uint32_t shade = 0, lit = 0, back = 0;
    for (int y = foot - high; y < foot; y++) {
        if (!pen.row(y)) continue;
        const int fog = 13 - (foot - y) * 18 / high + storm / 2;
        if (fog != was) {
            was = fog; back = flat(C8(1,2,2), haze, fog + 6);
            shade = flat(C8(1,2,2), haze, fog); lit = flat(mix8(C8(4,5,3), haze, fog), mix8(C8(7,6,2), C8(7,5,2), fog), day16);
        }
        for (int i = 0; i < 4; i++) {
            const int cx = w * PEAK[i][0] / 100, d = y - foot + bandH * PEAK[i][1] / 100;
            if (d < 0) continue;
            const int l = cx - (d * 5 >> 2) - ZIG[d & 15], r = cx + (d * 21 >> 4) + ZIG[(d + 5) & 15];
            if (!i) { pen.fill(l, r - l, back); continue; }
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

// A rider is a set of joints. A pose is where each of them is, in pixels from
// the snow under him; what is drawn is part way between two, leaned over, turned
// about his middle, and joined up. So a turn, a flip, a fall and being held up by
// the yeti are the same body all the way through.
enum : uint8_t { J_ANK, J_KNEE, J_ANK2, J_KNEE2, J_HIP, J_SHO, J_ELB, J_HAND, J_ELB2, J_HAND2, J_HEAD, J_TIP, J_TIP2, J_N };   // near side, far side; the tips are how the skis lie
struct RidePose { int8_t at[J_N][2]; };
static const RidePose RIDE[] = {
    // skis: low in the turn, up between turns, a grab, one leg out each way
    { { { 1, -4 }, { 7, -10 }, { 4, -5 }, { 10, -11 }, { -4, -13 }, { 4, -23 }, { 8, -16 }, { 13, -19 }, { 11, -18 }, { 16, -21 }, { 9, -29 }, { 14, 0 }, { 14, 0 } } },
    { { { 1, -4 }, { 5, -12 }, { 4, -5 }, { 8, -13 }, { -2, -19 }, { 3, -30 }, { 7, -23 }, { 12, -26 }, { 10, -25 }, { 15, -28 }, { 8, -36 }, { 14, 0 }, { 14, 0 } } },
    { { { 3, -8 }, { 9, -16 }, { 6, -9 }, { 12, -17 }, { -3, -16 }, { 6, -24 }, { 8, -15 }, { 7, -7 }, { 3, -32 }, { -3, -37 }, { 12, -30 }, { 13, -5 }, { 12, -7 } } },
    { { { 13, -9 }, { 7, -15 }, { -13, -8 }, { -5, -11 }, { -1, -19 }, { 2, -30 }, { 10, -31 }, { 16, -35 }, { -7, -29 }, { -13, -33 }, { 6, -36 }, { 7, -12 }, { 8, 12 } } },
    // a board: low, up, a grab, and the board kicked out behind
    { { { 8, -5 }, { 11, -11 }, { -8, -5 }, { -9, -12 }, { -1, -15 }, { 1, -26 }, { 9, -25 }, { 15, -22 }, { -8, -23 }, { -14, -19 }, { 3, -32 }, { 0, 0 }, { 0, 0 } } },
    { { { 8, -5 }, { 9, -13 }, { -8, -5 }, { -8, -13 }, { 0, -19 }, { 1, -30 }, { 9, -31 }, { 15, -28 }, { -7, -29 }, { -13, -32 }, { 3, -36 }, { 0, 0 }, { 0, 0 } } },
    { { { 8, -9 }, { 11, -17 }, { -8, -8 }, { -10, -16 }, { 0, -17 }, { 3, -26 }, { 5, -18 }, { 3, -8 }, { -5, -31 }, { -11, -37 }, { 6, -32 }, { 0, 0 }, { 0, 0 } } },
    { { { 3, -12 }, { 9, -14 }, { -13, -16 }, { -6, -12 }, { 2, -19 }, { 1, -30 }, { 9, -33 }, { 15, -38 }, { -7, -25 }, { -9, -16 }, { 4, -36 }, { 0, 0 }, { 0, 0 } } },
    // sat in the snow; and held up by the scruff, legs one way and the other
    { { { 13, -2 }, { 8, -8 }, { 10, -2 }, { 4, -6 }, { -3, -4 }, { -2, -14 }, { 5, -13 }, { 5, -20 }, { -8, -9 }, { -11, -2 }, { 1, -20 }, { 0, 0 }, { 0, 0 } } },
    { { { 6, 2 }, { 6, -6 }, { -3, -1 }, { -5, -7 }, { 0, -13 }, { 0, -24 }, { 8, -26 }, { 12, -32 }, { -8, -22 }, { -13, -17 }, { 1, -30 }, { 0, 0 }, { 0, 0 } } },
    { { { 3, -1 }, { 6, -7 }, { -7, 2 }, { -5, -6 }, { 0, -13 }, { 0, -24 }, { 8, -22 }, { 13, -17 }, { -8, -26 }, { -12, -32 }, { 1, -30 }, { 0, 0 }, { 0, 0 } } },
};
enum : uint8_t { RP_SKI = 0, RP_BOARD = 4, RP_SIT = 8, RP_HELD = 9, WITH_GEAR = 1, WITH_POLES = 2 };

// mix: how far from pose a to pose b, of 256. lean: how many pixels his head is
// off to one side. turn: 65536 is once round. air: what the scarf flies in.
KIT_PART hillFigure(KitPen& pen, int x, int y, int a, int b, int mix, int lean, uint16_t turn, uint8_t kind, uint8_t var, uint8_t with, uint32_t now) {
    uint8_t pal[12];
    hillKit(pal, kind, var);
    const int c = icos256(turn), n = isin256(turn);
    const auto spun = [&](int px, int py, int16_t* out) {
        px += lean * -py / 32; py += 17;                          // about his middle
        out[0] = (int16_t)(x + ((px * c - py * n + 128) >> 8)); out[1] = (int16_t)(y - 17 + ((px * n + py * c + 128) >> 8));
    };
    int16_t j[J_N][2]; int raw[J_N][2];
    for (int i = 0; i < J_N; i++) {
        for (int k = 0; k < 2; k++) raw[i][k] = RIDE[a].at[i][k] + (((RIDE[b].at[i][k] - RIDE[a].at[i][k]) * mix + 128) >> 8);
        spun(raw[i][0], raw[i][1], j[i]);
    }
    const auto limb = [&](int p, int q, int thick, uint8_t col) { kitLine(pen, j[p][0], j[p][1], j[q][0], j[q][1], col, thick); };
    const auto off = [&](int joint, int ax, int ay, int bx, int by, int thick, uint8_t col) {      // a line in his own frame, from a joint
        int16_t p[2], q[2];
        spun(raw[joint][0] + ax, raw[joint][1] + ay, p); spun(raw[joint][0] + bx, raw[joint][1] + by, q);
        kitLine(pen, p[0], p[1], q[0], q[1], col, thick);
    };
    const uint8_t dark = (uint8_t)halfDn(pal[LEGS], C8(0,0,1)), coatDk = (uint8_t)halfDn(pal[COAT], C8(1,0,1));
    if (kind && (with & WITH_GEAR)) {                             // the plank, its ends turned up
        const int ux = raw[J_ANK][0] - raw[J_ANK2][0], uy = raw[J_ANK][1] - raw[J_ANK2][1];
        off(J_ANK2, -ux / 2, 3 - uy / 2, ux + ux / 2, 3 + uy + uy / 2, 3, pal[GEAR]);
        off(J_ANK2, -ux / 2, 5 - uy / 2, ux + ux / 2, 5 + uy + uy / 2, 1, pal[UNDER]);
        off(J_ANK2, -ux / 2, 3 - uy / 2, -ux / 2 - 3, 0 - uy / 2, 2, pal[GEAR]);
        off(J_ANK2, ux + ux / 2, 3 + uy + uy / 2, ux + ux / 2 + 3, uy + uy / 2, 2, pal[GEAR]);
    }
    const auto ski = [&](int ank, int tip) {
        const int tx = raw[tip][0], ty = raw[tip][1];
        off(ank, -tx, 3 - ty, tx, 3 + ty, 2, pal[GEAR]);
        off(ank, tx, 3 + ty, tx + 3 + ty / 4, ty + 1 - tx / 7, 2, pal[GEAR]);
    };
    // the far side of him
    if (!kind && (with & WITH_GEAR)) ski(J_ANK2, J_TIP2);
    if (with & WITH_POLES) off(J_HAND2, 0, 0, -13, 17, 1, pal[POLE]);
    limb(J_HIP, J_KNEE2, 5, dark); limb(J_KNEE2, J_ANK2, 4, dark);
    off(J_ANK2, -2, 0, 3, 0, 4, pal[BOOT]);
    limb(J_SHO, J_ELB2, 4, coatDk); limb(J_ELB2, J_HAND2, 3, coatDk);
    off(J_HAND2, -1, 0, 1, 0, 3, pal[ARM]);
    // the scarf, behind his shoulders
    const int w1 = kitSway(now * 150, 3), w2 = kitSway(now * 150 - 14000, 4);
    off(J_SHO, -1, -2, -8, -2 + w1, 3, pal[LIT]); off(J_SHO, -8, -2 + w1, -14, -1 + w2, 2, pal[LIT]);
    // the near side
    if (!kind && (with & WITH_GEAR)) ski(J_ANK, J_TIP);
    limb(J_HIP, J_KNEE, 6, pal[LEGS]); limb(J_KNEE, J_ANK, 5, pal[LEGS]);
    off(J_ANK, -2, 0, 3, 0, 5, pal[BOOT]);
    limb(J_HIP, J_SHO, 9, pal[COAT]);
    off(J_SHO, 2, 1, 1, 7, 2, pal[LIT]);                          // the zip, and the light down it
    // his head: hat, face, goggles, and something on top
    off(J_HEAD, -4, 0, 4, 0, 7, pal[HAT]); off(J_HEAD, -3, -4, 3, -4, 2, pal[HAT]);
    off(J_HEAD, 0, 3, 4, 3, 3, pal[SKIN]);
    off(J_HEAD, 0, 0, 5, 0, 3, pal[EYE]); off(J_HEAD, 3, -1, 4, -1, 1, pal[PALE]);
    off(J_HEAD, -2, -6, 0, -6, 3, pal[PALE]);
    limb(J_SHO, J_ELB, 4, pal[COAT]); limb(J_ELB, J_HAND, 4, pal[COAT]);
    off(J_HAND, -1, 0, 1, 0, 3, pal[ARM]);
    if (with & WITH_POLES) off(J_HAND, 0, 0, -14, 16, 1, pal[POLE]);
}

// On his way down. cs is where he is in the turn, -256 to 256: low through the
// middle of it and up between two, leaning in. up: how he is going, for a flip.
static void hillRider(KitPen& pen, int x, int y, int cs, uint8_t trick, int up, uint8_t kind, uint8_t var, uint32_t now) {
    const int a = kind ? RP_BOARD : RP_SKI, with = WITH_GEAR | (kind ? 0 : WITH_POLES);
    if (!trick)          hillFigure(pen, x, y, a, a + 1, 256 - abs(cs), cs * 5 / 256, 0, kind, var, (uint8_t)with, now);
    else if (trick < 3)  hillFigure(pen, x, y, a + 1, a + 1 + trick, 256 - abs(up) / 24, 0, (uint16_t)(trick == 1 ? up * 2 / 3 : -up), kind, var, WITH_GEAR, now);
    else                 hillFigure(pen, x, y, a + 1, a + 2, 256 - abs(up) / 20, 0, (uint16_t)((kind ? 1 : -1) * (up + 3482) * 9), kind, var, WITH_GEAR, now);   // once round, and down on his feet
}

// Somebody who has just lost it: head over heels, his gear still leaving; then face
// down and not moving, which is the joke; then up, feeling for his head.
static void hillWreck(KitPen& pen, int x, int y, uint32_t age, uint8_t kind, uint8_t var, uint32_t now) {
    uint8_t pal[12];
    hillKit(pal, kind, var);
    const int fly = age < 420u ? (int)age * 256 / 420 : 256, d = fly * 13 >> 8, up = (256 - fly) * 14 >> 8;   // it stops where it lands
    const int8_t part[4][2] = { { 0, 0 }, { (int8_t)d, (int8_t)-up }, { (int8_t)-d, 0 }, { (int8_t)d, (int8_t)(-up / 2) } };
    static const KitBox
        LOST[]  = { { -17, -5, 8, 1, POLE | P2 }, { 12, -7, 1, 8, POLE | P3 }, { -14, -2, 14, 2, GEAR | P2 }, { 9, -15, 2, 17, GEAR | P1 }, { 9, -17, 4, 2, GEAR | P1 } },
        PLANK[] = { { 8, -3, 20, 3, GEAR | P1 }, { 8, 0, 20, 1, UNDER | P1 }, { 27, -5, 3, 3, GEAR | P1 } };
    if (kind) kitBoxes(pen, x, y, BOXES(PLANK), pal, part);
    else      kitBoxes(pen, x, y, BOXES(LOST), pal, part);
    if (age < 420u)      hillFigure(pen, x, y - (isin256((uint16_t)(fly * 128)) * 9 >> 8), RP_SKI, RP_SKI + 2, 256, 0, (uint16_t)(fly * 336), kind, var, 0, now);
    else if (age < 900u) hillFigure(pen, x, y + 11, RP_SKI, RP_SKI + 1, 90, 0, 20500, kind, var, 0, 0);
    else                 hillFigure(pen, x, y, RP_SIT, RP_SIT, 0, kitSway(now * 60, 2), 0, kind, var, 0, now / 4);
    for (int i = 0; i < 7; i++)                                   // snow coming down again where he went in
        pen.box(x - 16 + i * 6 + ((i & 1) ? fly : -fly) / 48, y - 14 - ((256 - fly) * 14 >> 8) + (i % 3) * 4, 3 - (i & 1), 2, fly < 128 ? C8(7,7,3) : C8(6,7,3));
}

// The one who got caught, drawn in front of the yeti: held up, kicking, then
// hardly moving while he is looked at; turned over; and in, head first.
static void hillCaught(KitPen& pen, int x, int y, uint32_t age, uint32_t now, uint8_t kind, uint8_t var) {
    if (age >= EAT_CHOMP) return;
    const int fight = age < EAT_RAISE ? 256 : age < EAT_TURN ? 46 : 141, kick = 128 + (isin256((uint16_t)(now * 190)) * fight >> 9);
    y -= isin256((uint16_t)(now * 116)) * 3 / 512;
    int turn = 0;
    if (age < EAT_TURN) {
        const int k = age < EAT_GRAB ? 0 : age < EAT_RAISE ? (int)((age - EAT_GRAB) * 256 / (EAT_RAISE - EAT_GRAB)) : 256;
        x += 15 + (k * 6 >> 8); y += 2 - (k * 22 >> 8);
    } else {
        const int k = (int)((age - EAT_TURN) * 256 / (EAT_CHOMP - EAT_TURN)), over = k < 110 ? k * 256 / 110 : 256;
        turn = -over * 66; x += 21 + (over * 4 >> 8) - (k > 110 ? (k - 110) * 9 / 146 : 0); y += -20 - (over * 5 >> 8);
    }
    hillFigure(pen, x, y, RP_HELD, RP_HELD + 1, kick, 0, (uint16_t)turn, kind, var, 0, age < EAT_RAISE ? now : now / 3);
}

// Powder off the uphill edge, only through the hard part of a turn. power 0..256.
static void hillSpray(KitPen& pen, int x, int gy, int carve, int power, uint32_t now) {
    if (power < 115) return;
    for (int i = 0, n = 2 + power / 98; i < n; i++) {
        const int ph = (int)((now * 256u / 78u + (uint32_t)i * 538u) % 1280u), sz = ph < 563 ? 2 : 1;
        pen.box(x - carve * (3 + ph * 5 / 533), gy - 1 - ph / 244 - (i & 1), sz, sz, c8of(c16(i % 3 ? C8(6,7,3) : C8(7,7,3))));
    }
}

void drawSnowfall(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    now = kitBeat(now);
    bgst_snow::State& S = bgState<bgst_snow::State>(BGS_SNOW);
    KitPen pen(t);
    const int w = pen.w;
    static const int8_t STILL[1][2] = { { 0, 0 } };               // for boxes with no moving parts
    // Everything stands on the band the text leaves, not on the glass: see s_bgFloor.
    const int yBot  = ((s_bgTextTop > yStart + 40 && s_bgTextTop <= yEnd) ? s_bgTextTop : yEnd) - 1;
    const int bandH = yBot - yStart;
    if (bandH < 50) return;
    const int ridge = yStart + (bandH * 52) / 100 + 2;            // the skyline of the hill
    const int line2 = ridge + (yBot - ridge) * 32 / 100;          // the next shoulder down

    uint32_t dt = now - S.lastMs;
    if (dt > 200u) dt = 200u;
    const bool step = now != S.lastMs;                          // once a frame, however many bands it is drawn in
    S.lastMs = now;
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
        for (int i = 0; i < RIDER_N; i++) S.rid[i].next = now + 2200u + (uint32_t)i * 5200u;
        S.cNext = now + 12000u; S.dogX = S.hareX = -60 * 256;
        S.wxNextAt = now + 9000u; S.dawnAt = now;
    }

    // ---- the weather and the hour ------------------------------------------
    // The night is most of the clock; then the light comes up, stands a moment
    // and goes again.
    const uint32_t dp = (now - S.dawnAt) % DAWN_CYCLE;
    int dawn = dp < DAWN_CYCLE / 100 * 62 ? 0
             : dp < DAWN_CYCLE / 100 * 80 ? (int)((dp - DAWN_CYCLE / 100 * 62) * 256 / (DAWN_CYCLE / 100 * 18))
                                          : (int)((DAWN_CYCLE - dp) * 256 / (DAWN_CYCLE / 100 * 20));
    const int day16 = dawn / 16;
    if (step) {
        if (due(now, S.wxNextAt)) {
            const long r = random(0, 100);
            S.wxTo = (r < 50 ? random(30, 77) : r < 82 ? random(92, 154) : random(184, 250)) << 8;
            S.wxNextAt = now + (uint32_t)random(8000, 22000);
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
        while (S.sAcc >= 1000) { S.sAcc -= 1000; S.s++; if (S.s & 1) S.beat = now; }      // the sky moves when the middle of the hill does not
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
    int lastL = -1; uint8_t shade = 0;                                // most rows are the colour of the one above
    for (int y = DrawBand::top(yStart); y < DrawBand::bot(ridge + 4); y++) {
        if (!pen.row(y)) continue;
        const int L = (y - yStart) * 7 * 16 / skyH, i = L >> 4, a = L & 15;
        if (L >> 1 != lastL) {
            lastL = L >> 1;
            shade = mix8(NIGHT[i], NIGHT[i + 1], a);
            if (storm) shade = mix8(shade, mix8(MURK[i], MURK[i + 1], a), storm);
            if (day16) shade = mix8(shade, mix8(DAWN[i], DAWN[i + 1], a), dawn * 34 / 256 - (skyH - (y - yStart)) * 18 / skyH);   // up from the horizon
        }
        pen.fill(0, w, rep4(shade));
    }
    for (int i = 0, n = 40 - storm * 3 - day16 * 3; i < n; i++) {
        const uint32_t h = kitHash(i + 1);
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
        kitMoon(pen, mx, my);
    }

    // Two ragged clouds, thin on a clear night and thick before a storm.
    for (int c = 0; c < 2; c++) {
        static const uint8_t LW[9] = { 34, 58, 74, 86, 94, 100, 96, 82, 56 };
        static const int8_t  LO[9] = { 9, 5, 7, 2, 0, 1, -3, 2, -5 };
        const int cw = 96 + c * 40, cy = yStart + bandH * (c ? 18 : 11) / 100;
        const int cx = (int)((bt / (c ? 260u : 380u) + (uint32_t)c * 210u + 90u) % (uint32_t)(w + 240)) - 120;
        for (int r = 0; r < 9; r++)
            pen.wash(cx + LO[r] - cw * LW[r] / 200, cy + r, cw * LW[r] / 100, day16 > 4 ? (r < 5 ? C8(5,3,2) : C8(7,4,2)) : r < 3 ? C8(3,4,2) : C8(2,2,2),
                     storm > 7 ? 3 : storm > 3 || day16 > 7 ? 2 : 1);
    }

    // ---- the mountains ---------------------------------------------------------
    hillPeaks(pen, ridge + 4, bandH, storm, day16);

    // Where the near slope starts, worked out first: nothing is drawn under it.
    const int rise = 26 + (bandH > 205 ? (bandH - 205) / 10 : 0), base = 6 + S.bank / 32;
    const auto ground = [&](int x) -> int {
        const int q = x < 0 ? 0 : x > w ? w : x;
        return yBot - base - (w - q) * rise / w + (kitWave((uint32_t)x + S.s, 420) * 3 + kitWave((uint32_t)x + S.s, 1130) * 2) / 256;
    };
    const int cells = (w + 3) / 4 < 200 ? (w + 3) / 4 : 200;
    const auto crest = [&](int x) { return ridge + kitWave((uint32_t)x + farS, 260) * 3 / 256; };
    int16_t top[200]; int hi = 0;
    for (int c = 0; c < cells; c++) { const int g = ground(c * 4 + 2); top[c] = (int16_t)g; if (g > hi) hi = g; }

    // ---- the middle of the hill --------------------------------------------------
    static const uint8_t SNOWC[8] = { C8(7,7,3), C8(6,7,3), C8(5,6,3), C8(4,5,3), C8(3,4,3), C8(2,3,3), C8(2,3,2), C8(1,2,2) };
    uint32_t s1[8], s2[8];                                        // strips to copy down each column
    const auto mids = [&](int y) -> uint32_t {
        const int L = 2 * 16 + (y - ridge + 3) * 3 * 16 / (yBot - ridge);
        const uint8_t v = mix8(SNOWC[L >> 4], SNOWC[(L >> 4) + 1], L & 15);
        return rep4(day16 ? mix8(v, C8(7,5,3), day16 * 7 / 16 - (y - ridge) * 8 / (yBot - ridge)) : v);
    };
    { uint32_t c = 0; for (int y = ridge + 4; y < hi; y++) { if (!(y & 1) || y == ridge + 4) c = mids(y); if (pen.row(y)) pen.fill(0, w, c); } }
    for (int d = 0; d < 8; d++) { s1[d] = rep4(SNOWC[d < 2 ? 1 : 2]); s2[d] = rep4(SNOWC[d < 1 ? 4 : d < 3 ? 1 : d < 5 ? 2 : 3]); }
    {
        for (int c = 0; c < cells; c++) { const int y = crest(c * 4); pen.column(c * 4, y, s1, 8, ridge + 4 - y); }
        for (int c = 0; c < cells; c++) {                         // the shoulder below, lit along its top
            const int y = line2 + kitWave((uint32_t)c * 4 + midS, 300) * 6 / 256;
            pen.column(c * 4, y - 1, s2, 8, 6);
        }
    }
    uint8_t farP[8] = { 0, C8(0,1,1), C8(0,2,1), C8(1,3,1), C8(3,4,3), C8(5,6,3), C8(1,3,1), C8(1,3,1) };
    if (S.bank > 100) farP[6] = C8(4,5,3);
    if (S.bank > 170) farP[7] = C8(5,6,3);
    const int lx = (int)(S.lodge - farS);
    // ---- the wood along the skyline, and the lodge ----------------------------------
    for (uint32_t i = farS / 15; i <= (farS + w) / 15 + 1; i++) {
        const uint32_t h = kitHash(i * 3 + 7);
        if ((kitHash(i >> 3) & 3) == 0 || (h & 7) == 0) continue;
        const int x = (int)(i * 15 + (h >> 9 & 7) - farS);
        if (x > lx - 27 && x < lx + 27) continue;
        if (h & 0x300) kitArt(pen, KIT_PINE_E, x - 4, crest(x) + 2 - 13, 14, farP);
        else           kitArt(pen, KIT_PINE_D, x - 7, crest(x) + 4 - 21, 22, farP);
    }
    if (lx > -40 && lx < w + 40) {
        const int ly = crest(lx) + 2;
        static const uint8_t LP[8] = { 0, C8(1,0,0), C8(2,1,0), C8(4,2,0), C8(4,5,3), C8(6,7,3), C8(7,5,0), C8(3,3,1) };
        for (int k = 0; k < 9; k++) {                             // its light on the snow
            const int hw = 26 - k * k / 5;
            pen.wash(lx - hw, ly + k, 2 * hw, C8(7,6,1), 2);
            if (k < 6) pen.wash(lx - hw * 2 / 3, ly + k, hw * 4 / 3, C8(7,7,1), 2);
        }
        kitArt(pen, HILL_LODGE, lx - 20, ly - 28, 28, LP);
        // Five windows. Each keeps its own hours, one or two flicker by a fire,
        // and one that has been knocked at stays lit.
        static const int8_t WXY[5][2] = { { -16, -7 }, { -8, -7 }, { 1, -7 }, { -9, -16 }, { 1, -16 } };
        static const uint8_t GLOW[4] = { C8(1,0,1), C8(5,2,0), C8(7,4,0), C8(7,6,1) };
        for (int i = 0; i < 5; i++) {
            const uint32_t h = kitHash(i + 3);
            int b = i < (int)lodgeKnocks() ? 3
                  : (kitHash(bt / 21000u + i * 7u) % 100u) < 22u ? 0
                  : (h & 3) == 0 ? 2 + (((bt / 140u) * 7 >> 2) & 1)
                  : 1 + (isin256((uint16_t)(bt * (2 + (h & 3)) + h)) + 256) / 220;
            t.fillRect(lx + WXY[i][0], ly + WXY[i][1], 3, 3, c16(GLOW[b]));
        }
        for (int i = 0; i < 4; i++) {           // smoke, leaning with the wind
            const int ag = (int)((bt / 125u + i * 8u) & 31);
            const int x = lx + 10 + (isin256((uint16_t)(ag * 2600)) * 2 + wind * ag / 6) / 256 + ag / 8, y = ly - 30 - ag * 5 / 8;
            for (int k = 0; k < 2 + ag / 12; k++) pen.wash(x, y + k, 2 + ag / 8, C8(5,5,3), 3 - ag / 11);
        }
        publishLodge(lx, ly, now);
    }

    // ---- the run --------------------------------------------------------------------
    // People a long way off, coming down in turns, each leaving a line behind.
    for (int k = 0; k < 3; k++) {
        const uint32_t run = 15000u + k * 3700u, at = bt + k * 6100u, h = kitHash(at / run * 5 + k);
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
            const int hw = 17 - (k * k) / 3;
            pen.wash(x - hw, y + k, 2 * hw, C8(6,6,2), 2);
            if (k > -3 && k < 4) pen.wash(x - hw / 2, y + k, hw, C8(7,7,2), 2);
        }
        static const KitBox LAMP[] = { { 0, -17, 1, 18, 0 }, { -3, -18, 7, 1, 0 }, { -3, -17, 2, 2, 1 }, { 2, -17, 2, 2, 1 } };
        static const uint8_t LC[2] = { C8(1,1,1), C8(7,7,2) };
        kitBoxes(pen, x, y, BOXES(LAMP), LC, STILL);
    }
    for (uint32_t i = midS / 21 - 1; i <= (midS + w) / 21 + 1; i++) {
        const uint32_t h = kitHash(i * 5 + 77);
        if ((kitHash((i >> 2) + 900) & 3) < 2 || (h & 7) == 0) continue;
        const int x = (int)(i * 21 + (h >> 9 & 7) - midS), y = line2 + 2 + (int)(h >> 13 & 7);
        kitArt(pen, KIT_PINE_D, x - 7, y - 21, 22, farP);
    }
    if (storm > 4)                                                // a storm comes between here and there
        for (int y = ridge - 44; y < line2 + 24; y++)
            pen.wash(0, y, w, C8(4,5,3), (storm - 1 - (y < ridge - 8 ? (ridge - 8 - y) / 3 : y < line2 ? 0 : (y - line2) / 3)) / 4);

    // ---- the slope ------------------------------------------------------------------
    uint32_t v[16];
    for (int d = 0; d < 16; d++) {
        const int L = d < 2 ? d * 8 : 16 + ((d < 12 ? d : 12) - 2) * 7;    // the last four rows alike
        const uint8_t s = mix8(SNOWC[L >> 4], SNOWC[(L >> 4) + 1], L & 15);
        v[d] = rep4(day16 ? mix8(s, C8(7,6,3), day16 / 2 - d * 2 / 3) : s);
    }
    // A column goes down as far as the lowest start so far to its left; past that
    // the snow is all one pattern, and whole rows of it are far cheaper.
    int m = 0;
    for (int c = 0; c < cells; c++) {
        if (top[c] > m) m = top[c];
        pen.column(c * 4, top[c], v, 16, (m + 16 < yEnd ? m + 16 : yEnd) - top[c]);
    }
    for (int y = top[0] + 16, c = 0; y < yEnd; y++) {
        while (c < cells && top[c] + 16 <= y) c++;
        if (pen.row(y)) pen.fill(0, c * 4, v[12]);
    }
    // Ski tracks, wherever somebody has been. They change before anything is
    // drawn: a board that draws in two bands must find the same ones twice.
    if (step) {
        if (now - S.trackAt >= 110u - (uint32_t)wx / 4) { S.trackAt = now; for (uint8_t& a : S.track) if (a) a--; }   // new snow fills them in
        S.track[(((S.s + w) >> 3) + 1) & 127] = 0;                // nobody has been on what is still to come
        for (const Rider& r : S.rid)
            if (r.live && !r.crashAt && r.air < 512 && r.x >= 0 && (r.x >> 8) < w) S.track[((S.s + (uint32_t)(r.x >> 8)) >> 3) & 127] = 255;
    }
    for (uint32_t c = S.s >> 3; c <= (S.s + w) >> 3; c++) {
        const int a = S.track[c & 127];
        if (!a) continue;
        const int x = (int)(c * 8 - S.s), at = (x + 4) >> 2, y = top[at < 0 ? 0 : at < cells ? at : cells - 1];
        pen.wash(x, y + 4, 8, C8(2,3,3), a / 70 + 1); pen.wash(x, y + 8, 8, C8(2,3,3), a / 70 + 1);
    }

    // rocks, stumps and jumps
    static const uint8_t RP[8] = { 0, C8(1,1,1), C8(2,2,1), C8(3,3,1), C8(4,5,3), C8(6,7,3) };
    static const uint8_t TP[8] = { 0, C8(1,0,0), C8(2,1,0), C8(4,2,0), C8(4,5,3), C8(6,7,3) };
    static const uint8_t JP[8] = { 0, C8(1,2,2), C8(2,3,2), C8(3,4,3), C8(5,6,3), C8(7,7,3) };
    int rampX[14], ramps = 0;
    const int ix = (int)(S.igloo - S.s);
    for (uint32_t i = S.s / 74 - 1; i <= (S.s + w) / 74 + 1; i++) {
        const uint32_t h = kitHash(i * 7 + 31);
        const int x = (int)(i * 74 + (h >> 9 & 31) - S.s);
        if (x > ix - 28 && x < ix + 28) continue;
        const int y = ground(x) + 2;
        if ((h & 3) == 0)      kitArt(pen, HILL_ROCK, x - 7, y - 7, 8, RP);
        else if ((h & 3) == 1) kitArt(pen, HILL_STUMP, x - 4, y - 6, 7, TP);
        else {
            kitArt(pen, HILL_RAMP, x - 7, y - 12, 13, JP);
            if (ramps < 14) rampX[ramps++] = x + 5;
        }
    }
    // The igloo. Two eyes in the door until somebody has been in for dinner.
    if (ix > -30 && ix < w + 30) {
        static const uint8_t IP[8] = { 0, C8(1,1,1), C8(3,4,2), C8(4,5,3), C8(5,6,3), C8(7,7,3) };
        const int gy = ground(ix) + 2;
        kitArt(pen, HILL_IGLOO, ix - 13, gy - 13, 14, IP);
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
        const uint32_t h = kitHash(i * 11 + 5);
        const int k = (int)(h & 7), x = (int)(i * 58 + (h >> 9 & 31) - S.s);
        if (k == 7 || x < -23 || x > w + 23 || (x > ix - 30 && x < ix + 30)) continue;
        uint8_t P[8] = { 0, C8(0,1,1), C8(0,2,1), C8(1,3,1), C8(3,4,3), C8(6,7,3), C8(1,3,1), C8(1,3,1) };
        const uint32_t since = now - S.dumpAt;
        const bool shed = i == S.dump && S.dumpAt && since < 24000u;   // bare, then loading up again
        const int full = S.bank + (int)(h >> 16 & 127) - 64, load = shed ? full * (int)(since >> 5) / 750 : full;
        if (load > 90)  P[6] = C8(5,6,3);
        if (load > 170) P[7] = C8(6,7,3);
        const int y = ground(x) + 3;
        for (int j = 0; j < 4; j++) pen.wash(x - 6 + j * 4, y - 2 + j, 22 + (k < 5 ? 8 : 0) - j * 2, C8(2,3,3), 2);
        const int tall = k < 2 ? 68 : k < 5 ? 54 : 40;
        if (k < 2)      kitArt(pen, KIT_PINE_A, x - 22, y - 67, 68, P);
        else if (k < 5) kitArt(pen, KIT_PINE_B, x - 18, y - 53, 54, P);
        else            kitArt(pen, KIT_PINE_C, x - 13, y - 39, 40, P);
        if (shed && since < 900u)                                 // the snow coming down off it
            for (int j = 0; j < 9; j++) {
                const uint32_t q = kitHash(j + i);
                const int fy = y - tall * (3 + (int)(q & 7)) / 12 + (int)(since * since / 9000u);
                if (fy < y) t.fillRect(x - tall / 5 + (int)(q >> 8) % (tall * 2 / 5), fy, 2 + (q >> 20 & 1), 2, c16(C8(6,7,3)));
            }
    }
    if (step) {
        // Out of sight by enough that a tree it kept away cannot show an edge.
        if (ix < -60) { S.igloo = S.s + w + 60 + (uint32_t)random(0, 140); s_iglooKnocks = 0; }
        if (lx < -44) { S.lodge = farS + w + 40 + (uint32_t)random(0, 50); s_lodgeKnocks = 0; }
    }

    const auto step16 = [&](int v) { return v * (int)dt / 16; };  // v pixels a frame of the old speed, x 256
    const auto passed = [&](uint32_t age, uint32_t at) { return age >= at && (int32_t)(age - dt) < (int32_t)at; };
    const auto say = [&](int who, int first, int n, uint32_t ms) { S.said[who] = (uint8_t)(first + random(0, n + !n)); S.til[who] = n ? now + ms : 0; };
    const auto startle = [&](int x, int up) { S.birdAt = now; S.birdX = (int16_t)x; S.birdY = (int16_t)(ground(x) - up); };

    // ---- the riders --------------------------------------------------
    if (step) for (int k = 0; k < RIDER_N; k++) {
        Rider& r = S.rid[k];
        if (!r.live) {
            // Rolled again on every run, so the mix keeps changing.
            if (now >= r.next) { r = Rider(); r.live = true; r.x = -26 * 256; r.kind = random(0, 100) < 40; r.var = (uint8_t)random(0, 3); }
            continue;
        }
        if (r.crashAt) {                        // down in the snow: he does not move at all
            if (now - r.crashAt > CRASH_TUMBLE + CRASH_HOLD) r.crashAt = 0;
            continue;
        }
        // A board runs a shade slower than skis, and each has his own pace on top.
        const int was = r.x >> 8;
        r.x += step16((r.kind ? 179 : 210) + k * 15);
        const int x = r.x >> 8;
        if (r.air || r.vy) {
            r.vy = (int16_t)(r.vy + step16(107));
            const int air = r.air - step16(r.vy) / 4;
            r.air = (int16_t)air;
            if (air <= 0) {
                // Touchdown. One in four or so goes wrong, and a spin oftener.
                if (random(0, 100) < (r.trick >= 3 ? 34 : 20)) { r.crashAt = now; r.say = (uint8_t)random(0, 8); startle(x, 26); }
                r.air = r.vy = 0; r.trick = 0;
            }
        } else for (int i = 0; i < ramps; i++) {
            // A CROSSING test, not a near one: on a long frame he and the ramp
            // close by fourteen pixels.
            if (was > rampX[i] + 2 || x < rampX[i]) continue;
            r.vy = -3482; r.air = 26;           // big launch, light gravity: time to read the trick
            r.trick = (uint8_t)random(1, 4);    // grab, method or spin
            startle(x, 30);
            break;
        }
        if (x > w + 28) {
            r.live = false;
            r.next = now + (uint32_t)random(5000, 15000);
            if (S.tgt == k) S.tgt = -1;         // he got away
        }
    }

    // ---- the chase ---------------------------------------------------
    const auto to = [&](uint8_t st) {
        // What the yeti says and what the skier says when it is settled, each: which, how many to pick from, for how long / 100.
        static const uint8_t LAST[5][6] = { { SAY_GIVEUP, 2, 16, 0, 0, 0 }, { SAY_WINDED, 2, 18, 0, 0, 0 }, { SAY_OOF, 1, 15, SAY_HA, 1, 15 },
                                            { SAY_OW, 1, 16, SAY_BEATEN, 2, 16 }, { 0, 0, 0, SAY_URK, 1, 6 } };
        if (st == (S.end == END_GIVEUP ? CHASE_LEAVE : CHASE_RESOLVE))
            for (int i = 0; i < 2; i++) say(i, LAST[S.end][i * 3], LAST[S.end][i * 3 + 1], LAST[S.end][i * 3 + 2] * 100u);
        S.st = st; S.cAt = now;
    };
    if (step) {
        const uint32_t age = now - S.cAt;
        if (S.st == CHASE_NONE) {
            // Dawn keeps him off the hill. He picks a rider who has only just come
            // over the edge: he sets off 74 behind, which must still be off the screen.
            int pick = -1;
            if (now >= S.cNext && dawn < 40)
                for (int k = 0; k < RIDER_N; k++)
                    if (S.rid[k].live && S.rid[k].x > 16 * 256 && S.rid[k].x < 48 * 256 && (pick < 0 || S.rid[k].x > S.rid[pick].x)) pick = k;
            if (pick >= 0) {
                // Most of the time the skier gets away. The eat is the rare one.
                static const uint8_t ODDS[4] = { 30, 48, 66, 84 };
                const int r = (int)random(0, 100);
                for (S.end = 0; S.end < 4 && r >= ODDS[S.end]; ) S.end++;
                S.tgt = (int8_t)pick; S.yX = S.rid[pick].x - 74 * 256;
                to(CHASE_RUN);
                say(0, SAY_YETI, 6, 2200);      // he announces himself; the skier answers a beat later
                S.sayNextAt = now + 1100u;
            }
        } else if (S.st == CHASE_RUN) {
            if (S.tgt < 0) to(CHASE_LEAVE);
            else {
                Rider& tg = S.rid[S.tgt];
                if (due(now, S.sayNextAt)) {    // they trade lines the whole way down
                    if (S.sayNextAt & 1u) say(1, SAY_SKI, 6, 1500); else say(0, SAY_YETI, 6, 1500);
                    S.sayNextAt = now + (uint32_t)random(1300, 2100);
                }
                const bool fast = S.end >= END_TRIP;
                S.yX += step16(fast ? 269 : 169);
                const int yx = S.yX >> 8;
                int cx = 0, half = 0, top0 = 0, bot0 = 0;
                if (S.end == END_WINDED && age > 2600u) to(CHASE_RESOLVE);
                else if (!tg.live || yx > w + 34) to(CHASE_LEAVE);
                // The catch is one beat long, so it waits until he is clear of Squachy,
                // who is in front of everything here and wide.
                else if (fast && S.yX > tg.x - 13 * 256 && !(Squachy::lastFootprint(cx, half, top0, bot0) && yx > cx - half - 34 && yx < cx + half)) {
                    if (S.end == END_EAT) { tg.live = false; tg.next = now + (uint32_t)random(9000, 20000); S.eatAt = now; }
                    to(CHASE_RESOLVE);
                }
            }
        } else if (S.st == CHASE_RESOLVE) {
            if (S.end == END_EAT) {             // two beats: while he looks at him, and when he decides
                if (passed(age, EAT_RAISE)) { say(0, SAY_LOOK_Y, 4, 1000); say(1, SAY_LOOK_S, 4, 1000); }
                if (passed(age, EAT_TURN))  { say(0, SAY_BITE_Y, 4, 1300); say(1, SAY_BITE_S, 4, 800); }
            }
            if (S.end == END_BEATEN && age < 900u) S.yX -= step16(230);
            if (age > (S.end == END_EAT ? EAT_TOTAL : 1900u)) S.st = CHASE_LEAVE, S.cAt = now;
        } else {
            S.yX -= step16(384);
            if (S.yX < -50 * 256) { S.st = CHASE_NONE; S.tgt = -1; S.cNext = now + (uint32_t)random(16000, 34000); }
        }
    }

    // ---- everybody, drawn ---------------------------------------------
    for (int k = 0; k < RIDER_N; k++) {
        const Rider& r = S.rid[k];
        const int sx = r.x >> 8, gy = ground(sx);
        if (!r.live || sx > w + 28) continue;
        if (r.crashAt) { hillWreck(pen, sx, gy, now - r.crashAt, r.kind, r.var, now); continue; }
        const int cs = isin256((uint16_t)(sx * 626 + k * 17732)), carve = cs > 0 ? 1 : -1;     // which way he leans, from where he is
        if (r.air < 256) hillSpray(pen, sx, gy, carve, cs * carve, now);
        hillRider(pen, sx, gy + 2 - (r.air >> 8), cs, r.trick, r.vy, r.kind, r.var, now);
    }
    const int  yx = S.yX >> 8, yGy = ground(yx);
    const bool eating = S.st == CHASE_RESOLVE && S.end == END_EAT;
    Rider* const tg = S.tgt >= 0 ? &S.rid[S.tgt] : nullptr;
    if (S.st != CHASE_NONE && yx > -34 && yx < w + 34) {
        static const YPose POSE[5] = { YPose::RUN, YPose::WINDED, YPose::DOWN, YPose::RECOIL, YPose::EAT };
        const YPose p = S.st == CHASE_RESOLVE || (S.st == CHASE_LEAVE && now - S.cAt < 400u) ? POSE[S.end] : YPose::RUN;
        if (p == YPose::EAT) {
            // Where his hands are against his own feet at each stage of it, / 2 / 20.
            static const uint8_t HANDS[6][3] = { { 0, 2, 24 }, { EAT_GRAB / 20, 2, 24 }, { EAT_RAISE / 20, 10, 8 }, { EAT_TURN / 20, 10, 8 }, { EAT_CHOMP / 20, 1, 2 }, { 255, 1, 2 } };
            const uint32_t age = now - S.eatAt;
            const int bulge = age < EAT_GULP ? 0 : age < EAT_PAT ? (int)(3 + (age - EAT_GULP) / 140u) : 5, a = age / 20 < 254 ? (int)(age / 20) : 254;
            int i = 0;
            while (a >= HANDS[i + 1][0]) i++;
            const uint8_t* const q = HANDS[i];
            const int f = (a - q[0]) * 256 / (q[3] - q[0]);
            // Mouth shut until he has decided; hands empty once it is done.
            snowYeti(t, yx, yGy, now, age >= EAT_TURN && age < EAT_GULP ? YPose::EAT : YPose::RUN, bulge, age < EAT_CHOMP, q[1] + ((q[4] - q[1]) * f >> 8), q[2] + ((q[5] - q[2]) * f >> 8));
            hillCaught(pen, yx, yGy, age, now, tg ? tg->kind : 0, tg ? tg->var : 0);
            if (age >= EAT_GULP) pen.box(yx - 3, yGy - 26 + kitSway(now * 95, 2), 8, 4, c8of(0xEF7E));      // one hand on it. he is pleased.
        } else snowYeti(t, yx, yGy, now, p);
        if (p == YPose::RECOIL && tg && tg->live) {       // the pole, arriving
            const int sx = tg->x >> 8;
            kitLine(pen, sx + 4, ground(sx) - 22, yx - 8, yGy - 30, c8of(0x3A09));
        }
    }
    // ---- wildlife ----------------------------------------------------
    if (step) {
        bool alongside = false;                 // the dog trots, and runs beside a rider
        for (const Rider& r : S.rid) if (r.live && abs(r.x - S.dogX) < 46 * 256) alongside = true;
        S.dogX += step16(alongside ? 205 : 77);
        if (S.dogX > (w + 34) * 256) S.dogX = -(34 + (int)random(0, 1500)) * 256;
        S.hareX -= step16(S.st != CHASE_NONE ? 435 : 141);        // the hare bolts from the yeti
        if (S.hareX < -30 * 256) S.hareX = (w + 30 + (int)random(0, 2200)) * 256;
    }
    static const KitBox DOG[] = { { -8, -10, 15, 7, 0 }, { 5, -15, 8, 7, 0 }, { 11, -16, 3, 4, 1 }, { 12, -11, 3, 2, 2 },
                                  { -11, -13, 4, 5, 1 }, { -6, -4, 3, 4, 1 | P1 }, { 2, -4, 3, 4, 1 | P2 } },
                        HARE[] = { { -5, -6, 10, 5, 3 }, { 4, -9, 5, 5, 3 }, { 6, -14, 2, 6, 3 }, { 3, -14, 2, 6, 3 }, { -6, -3, 3, 3, 3 }, { 7, -8, 2, 2, 4 } },
                        BIRD[] = { { -3, 0, 3, 1, 5 }, { 1, 0, 3, 1, 5 }, { -3, 0, 2, 1, 5 | P1 }, { 2, 0, 2, 1, 5 | P1 } };
    static const uint8_t WILD[6] = { C8(5,3,0), C8(4,2,0), C8(1,0,0), C8(7,7,3), C8(5,1,0), C8(1,2,2) };
    const int dx = S.dogX >> 8, hx = S.hareX >> 8;
    if (dx > -24 && dx < w + 24) {
        const int8_t gait = (int8_t)kitSway(now * 110, 2), part[3][2] = { { 0, 0 }, { 0, gait }, { 0, (int8_t)-gait } };
        kitBoxes(pen, dx, ground(dx), BOXES(DOG), WILD, part);
    }
    if (hx > -22 && hx < w + 22) kitBoxes(pen, hx, ground(hx) - abs(kitSway(now * 87, S.st != CHASE_NONE ? 9 : 4)), BOXES(HARE), WILD, STILL);
    if (S.birdAt) {
        const int age = (int)(now - S.birdAt);
        if (age >= 2600) { if (step) S.birdAt = 0; }
        else for (int i = 0; i < 5; i++) {
            const int8_t part[2][2] = { { 0, 0 }, { 0, (int8_t)(((now / 110 + (uint32_t)i) & 1) ? -1 : 1) } };
            const int by = S.birdY - age * (30 + i * 6) / 2600 + kitSway(now * 116 + (uint32_t)i * 10430u, 3);
            if (by >= yStart) kitBoxes(pen, S.birdX + age * (28 + i * 13) / 2600, by, BOXES(BIRD), WILD, part);
        }
    }

    // ---- what they say -------------------------------------------------
    const auto bubble = [&](int x, int y, int n) { if (x > 9 && x < w - 9) snowSay(t, x, y, kitNth(SAYS, n)); };
    int lastX = -999;
    for (const Rider& r : S.rid) {
        const int x = r.x >> 8;
        if (!r.live || !r.crashAt || now - r.crashAt <= CRASH_TUMBLE || now - r.crashAt >= CRASH_TUMBLE + 1280u) continue;
        bubble(x, ground(x) - (abs(x - lastX) < 70 ? 40 : 22), SAY_CRASH + r.say);      // two in one heap: one above the other
        lastX = x;
    }
    // His last words come from where he is being held, his own feet being gone.
    if (now < S.til[1] && (eating || (tg && tg->live))) { const int sx = eating ? yx + 20 : tg->x >> 8; bubble(sx, eating ? yGy - 62 : ground(sx) - 34, S.said[1]); }
    // The yeti's words go up and left of him while he has somebody in the way.
    if (now < S.til[0] && S.st != CHASE_NONE) bubble(eating ? yx - 18 : yx, yGy - (eating ? 78 : 56), S.said[0]);

    // ---- the snow ----------------------------------------------------------------------
    // Rows of flakes. A row remembers how hard it was snowing when it set out,
    // so a squall comes down from the top and nothing appears in mid air.
    static const uint8_t GAP[3] = { 46, 32, 24 }, CELL[3] = { 36, 20, 13 };
    const uint8_t dull = storm < 4 ? C8(5,6,3) : C8(7,7,3);
    for (int l = 2; l >= 0; l--) {
        const uint32_t g = GAP[l], f = S.fall[l], r0 = f / g, sz = CELL[l];
        const int n = w / (int)sz + 2, M = n * (int)sz;
        S.dens[l][(r0 + 1) & 31] = (uint8_t)(6 + wx / 5);
        for (uint32_t r = r0 - (uint32_t)(yEnd - yStart) / g - 1; r != r0 + 1; r++) {
            const uint32_t hr = kitHash(r * 3 + l), many = S.dens[l][r & 31];
            const int y = yStart + (int)(f - r * g) - 3 + (int)(hr & 3) * (l + 1);
            if (y < yStart || y >= yEnd || !(pen.row(y) || !l)) continue;
            int bl = (S.drift[l] + (isin256((uint16_t)(f * 260 + hr)) >> (6 + l / 2))) % M;
            if (bl < 0) bl += M;
            const int in = (n * (int)many + (int)(hr >> 8 & 63)) >> 6;  // this many in the row, each in its own stretch of it
            if (!in) continue;
            const int each = M / in;
            for (int k = 0; k < in; k++) {
                const uint32_t h = kitHash(hr + (uint32_t)k);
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
