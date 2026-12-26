// SquachWatch-CYD -- the FIRE background: a piece of theme.cpp, included once, inside namespace Theme.
namespace bgst_fire {
static const int     CW     = 4;                     // a flame column's width
static const uint8_t NSTARS = 12;
static const uint8_t NE     = 8 * SQW_BG_DENSITY;
struct State {
    int16_t  litSmooth = 0;                          // x 4096
    uint8_t  skyX[NSTARS] = {}, skyY[NSTARS] = {}, skyPh[NSTARS] = {};
    int16_t  ex[NE] = {}, ey[NE] = {};               // the embers, x 32
    uint8_t  ev[NE] = {};
    bool     inited = false;
};
}  // namespace bgst_fire

// How high the fire burns in the column at x, x 256 of its full reach: three
// sines at different widths and speeds, and a flicker that is new eleven times a
// second. Worked out from the clock alone, so the fire keeps nothing.
static int fireLick(int x, uint32_t now) {
    const int f = 128 + ((isin256((uint16_t)(x * 469  + (now * 20294u >> 10))) * 56
                        + isin256((uint16_t)(x * 1147 - (now * 35247u >> 10))) * 41
                        + isin256((uint16_t)(x * 2816 + (now * 65155u >> 10))) * 31) >> 8);
    const uint32_t n = ((uint32_t)(x / bgst_fire::CW) * 2654435761u) ^ ((now / 90u) * 40503u);
    return f + (int)((n >> 13 & 15) * 437u >> 8);
}

void drawFire(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    now = kitBeat(now);
    using namespace bgst_fire;
    State& S = bgState<State>(BGS_FIRE);
    const int w = t.width(), bandH = yEnd - yStart;
    if (bandH < 20) return;
    if (!S.inited) {
        for (uint8_t i = 0; i < NSTARS; i++) {
            S.skyX[i]  = (uint8_t)random(2, w > 2 ? w - 2 : w);
            S.skyY[i]  = (uint8_t)(yStart + random(0, bandH * 2 / 3));
            S.skyPh[i] = (uint8_t)random(0, 256);
        }
        for (uint8_t i = 0; i < NE; i++) S.ey[i] = -32000;
        S.inited = true;
    }
    // The wind: three slow sines, -256..256, that the embers ride on.
    int wind = (isin256(turnOf(now, 4300.0f)) * 141 + isin256((uint16_t)(turnOf(now, 1600.0f) + 17731)) * 77 + isin256((uint16_t)(turnOf(now, 610.0f) + 32334)) * 38) >> 8;

    // The wolf's howl draws the fire up with it.
    int surge = 0;
    if (s_wolfAt) {
        const uint32_t we = now - s_wolfAt;
        const uint32_t hs = WOLF_EYES + WOLF_BODY + WOLF_HOLD + WOLF_COIL;
        const uint32_t he = WOLF_EYES + WOLF_BODY + WOLF_HOLD + WOLF_HOWL;
        if (we > hs && we < he) {
            const uint32_t hh = we - hs, tail = WOLF_HOWL - WOLF_COIL;
            surge = (hh < WOLF_RISE) ? (int)(hh * 256u / WOLF_RISE) : 256;
            if (hh > tail - 600u) surge = surge * (int)(tail > hh ? tail - hh : 0u) / 600;
        }
    }

    // The fire stands on the text, never under it: see s_bgTextTop.
    int base = yEnd;
    if (s_bgTextTop > yStart && s_bgTextTop < yEnd) base = s_bgTextTop;
    if (base < yEnd - bandH / 3) base = yEnd - bandH / 3;
    const int reach = (base - yStart) * 141 * (1024 + surge) >> 18;

    if (s_steps) {
        int lit = 0;
        for (int i = 0; i < 8; i++) lit += fireLick(w * i / 8, now);
        lit = lit / 8 + surge / 4;
        if (lit > 256) lit = 256;
        S.litSmooth = (int16_t)(S.litSmooth + (lit * 16 - S.litSmooth) / 4);
    }
    const int glow = S.litSmooth >> 4;

    KitPen pen(t);
    const int dark = yStart + bandH / 4;                          // down to here the night is only the night
    pen.box(0, yStart, w, dark - yStart, c8of(BG));
    const uint8_t GLOW[3] = { c8of(BG), blend8(BG, (uint16_t)0x7882, 80), blend8(BG, (uint16_t)0x7882, 176) };
    kitSky(pen, dark, base, GLOW, 3);
    // Stars, and the heat makes the ones over the fire dance.
    for (uint8_t i = 0; i < NSTARS; i++) {
        int x = S.skyX[i];
        if (S.skyY[i] > base - reach * 7 / 5) x += isin256((uint16_t)(turnOf(now, 90.0f) + i * 10430)) * 13 / 2048;
        if (x < 0) x = 0;
        if (x >= w) x = w - 1;
        kitTwinkle(pen, now, x, S.skyY[i], S.skyPh[i]);
    }
    // The moon. Each tap on it fills it a little more, and a full one calls the wolf.
    {
        const int mr = 9;
        const int mx = w - ROTATE_HIT_W - (mr + 7) - 4;
        const int my = yStart + 24;
        s_moonX = mx; s_moonY = my; s_moonR = mr; s_moonAt = now;
        const int bite = s_wolfAt ? 40 : 5 + (int)(s_moonTaps * 35 / MOON_TAPS_NEEDED);
        kitOval(pen, mx, my, mr, mr, c8of(0xD759));
        if (bite < 2 * mr + 4) kitOval(pen, mx + bite, my - 3, mr - 1, mr - 1, c8of(BG));
    }

    // ---- the bare tree, and the owl who lives in it
    int owlX = -1, owlY = -1;
    {
        const int tx = w / 6, groundY = yEnd - 2, trunkTopY = yStart + bandH / 6, span = groundY - trunkTopY;
        if (span > 24) {
            const uint8_t bark = c8of(0x4163);
            // Where the trunk is, u 256ths of the way up it.
            auto trunkX = [&](int u) { return tx + (isin256((uint16_t)(u * 98)) * 6 - u * 3) / 256; };
            for (int y = groundY; y >= trunkTopY; y--) {
                const int u = (groundY - y) * 256 / span;
                int halfW = (1280 - u * 922 / 256) >> 8;
                if (halfW < 1) halfW = 1;
                pen.line(trunkX(u) - halfW, y, halfW * 2 + 1, bark);
            }
            pen.line(tx - 9, groundY,     19, bark);
            pen.line(tx - 7, groundY - 1, 15, bark);
            static const struct { uint8_t u; int8_t dir; uint8_t len; } LIMB[5] = { { 128, -1, 255 }, { 161, 1, 225 }, { 192, -1, 179 }, { 218, 1, 154 }, { 238, -1, 113 } };
            for (int i = 0; i < 5; i++) {
                const int u = LIMB[i].u, d = LIMB[i].dir, L = span * 77 * LIMB[i].len >> 8;       // x 256
                int px[6] = { trunkX(u) }, py[6] = { groundY - (span * u >> 8) };
            // from, to; how far along and up, / 256: out, on, up at the end, and a twig
            static const uint8_t TWIG[5][4] = { { 0, 1, 141, 87 }, { 5, 5, 0, 0 }, { 1, 2, 108, 128 }, { 2, 3, 67, 51 }, { 1, 4, 31, 141 } };
            for (int k = 0; k < 5; k++) {
                if (k == 1) { kitLine(pen, px[0], py[0] + 1, px[1], py[1] + 1, bark); continue; }
                const uint8_t* const q = TWIG[k];
                px[q[1]] = px[q[0]] + (L * q[2] >> 16) * d; py[q[1]] = py[q[0]] - (L * q[3] >> 16);
                kitLine(pen, px[q[0]], py[q[0]], px[q[1]], py[q[1]], bark);
            }
            const int x1 = px[1], y1 = py[1];
                if (i == 2) { owlX = x1; owlY = y1 - 13; }
            }
            static const int8_t OWL[] = { SH(SH_BOX, 0), -6,0,7,13, SH(SH_BOX, 0), -4,13,6,15, SH(SH_BOX, 0), -7,-6,9,1, SH(SH_BOX, 0), -7,-9,-5,-5, SH(SH_BOX, 0), -9,-10,-7,-7, SH(SH_BOX, 0), 6,-9,8,-5, SH(SH_BOX, 0), 7,-10,9,-7, SH(SH_BOX, 1), 0,0,2,3, 0 },
                                OPEN[] = { SH(SH_BOX, 2), -6,-3,-2,1, SH(SH_BOX, 2), 3,-3,7,1, SH(SH_BOX, 1), -4,-1,-2,1, SH(SH_BOX, 1), 4,-1,6,1, 0 }, SHUT[] = { SH(SH_BOX, 1), -6,-1,-2,1, SH(SH_BOX, 1), 3,-1,7,1, 0 };
            static const uint8_t PAL[3] = { c8of(0x9C6E), c8of(0x0841), c8of(0xFE25) };
            kitShapes(pen, OWL, owlX, owlY, 256, PAL);
            kitShapes(pen, now % 4000 < 180 ? SHUT : OPEN, owlX, owlY, 256, PAL);
        }
    }

    // ---- the wolf. Shares of him run 0..256.
    int wolfSayX = -1, wolfSayY = -1, wolfSayKind = 0, wolfHowlK = 0;
    if (s_wolfAt) {
        const uint32_t e = now - s_wolfAt;
        if (e >= WOLF_TOTAL) s_wolfAt = 0;
        else {
            int eyeF = 256, bodyF = 256, howl = 0, coil = 0;
            if (e < WOLF_EYES) { eyeF = (int)(e * 256u / WOLF_EYES); bodyF = 0; }
            else if (e < WOLF_EYES + WOLF_BODY) bodyF = (int)((e - WOLF_EYES) * 256u / WOLF_BODY);
            else if (e >= WOLF_EYES + WOLF_BODY + WOLF_HOLD) {
                // He gathers himself, then throws his head back.
                const uint32_t h = e - (WOLF_EYES + WOLF_BODY + WOLF_HOLD);
                if (h < WOLF_COIL) coil = (int)(h * 256u / WOLF_COIL);
                else if (h < WOLF_COIL + WOLF_RISE) { howl = (int)((h - WOLF_COIL) * 256u / WOLF_RISE); coil = 256 - howl; }
                else howl = 256;
            }
            if (e > WOLF_TOTAL - WOLF_GONE) {
                const int k = (int)((WOLF_TOTAL - e) * 256u / WOLF_GONE);
                eyeF = eyeF * k >> 8; bodyF = bodyF * k >> 8;
            }

            const int gy = yStart + (yEnd - yStart) * 169 / 256, cx = w * 4 / 5;
            const int bob = isin256(turnOf(now, 520.0f)) / 256;
            const int lift = howl * 14 / 256 - coil * 5 / 256, rise = howl * 6 / 256 - coil * 4 / 256;
            auto Z = [](int v) { return (v * 8) / 5; };
            const int hy = gy - Z(48) + bob - lift - rise;
            if (e >= WOLF_EYES + WOLF_BODY && e < WOLF_EYES + WOLF_BODY + WOLF_HOLD) {
                wolfSayX = cx; wolfSayY = hy - Z(15); wolfSayKind = 1;
            } else if (howl > 64) {
                wolfSayX = cx; wolfSayY = hy - Z(20); wolfSayKind = 2;
                wolfHowlK = (howl - 64) * 4 / 3;
            }
            // His parts, in halves of his own units; what moves apart is a list of its own.
            static const int8_t LEGS[] = { SH(SH_BOX, 0), -20,-38,-6,-6, SH(SH_BOX, 0), 8,-38,22,-6, 0 }, PAWS[] = { SH(SH_BOX, 1), -26,-8,-4,0, SH(SH_BOX, 1), 6,-8,28,0, 0 },
                TRUNK[] = { SH(SH_BOX, 0), -22,-70,24,-36, SH(SH_BOX, 1), -10,-68,12,-40, SH(SH_BOX, 0), -30,-78,32,-66, 0 },
                HAND[] = { SH(SH_BOX, 1), -8,-4,8,6, SH(SH_BOX, 3), -8,6,-4,14, SH(SH_BOX, 3), -2,6,2,14, SH(SH_BOX, 3), 4,6,8,14, 0 },
                HEAD[] = { SH(SH_BOX, 1), -20,0,22,26, SH(SH_BOX, 2), -10,8,12,28, SH(SH_BOX, 1), -22,-8,-14,0, SH(SH_BOX, 1), -20,-14,-14,-8, SH(SH_BOX, 1), -18,-18,-14,-14, SH(SH_BOX, 1), 16,-8,24,0, SH(SH_BOX, 1), 16,-14,22,-8, SH(SH_BOX, 1), 16,-18,20,-14,
                           SH(SH_BOX, 1), -10,-4,-6,0, SH(SH_BOX, 1), -2,-6,2,0, SH(SH_BOX, 1), 6,-4,10,0, 0 },
                JAW[] = { SH(SH_BOX, 4), -10,18,12,28, SH(SH_BOX, 5), -10,26,12,29, 0 }, NOSE[] = { SH(SH_BOX, 4), -10,20,12,28, SH(SH_BOX, 1), -4,12,4,20, SH(SH_BOX, 5), -10,20,12,22, 0 },
                EYES[] = { SH(SH_BOX, 6), -16,10,-4,16, SH(SH_BOX, 6), 6,10,18,16, SH(SH_BOX, 6), -10,8,-4,11, SH(SH_BOX, 6), 6,8,12,11, 0 },
                CALM[] = { SH(SH_BOX, 7), -12,12,-8,16, SH(SH_BOX, 7), 10,12,14,16, 0 }, WILD[] = { SH(SH_BOX, 7), -14,12,-6,15, SH(SH_BOX, 7), 8,12,16,15, 0 };
            static const uint16_t COL[8] = { 0x6920, 0x4A4A, 0x9490, 0xF800, 0x9000, 0xFFFF, 0xF800, 0xFEC0 };
            uint8_t pal[8];
            for (int i = 0; i < 8; i++) pal[i] = blend8(BG, COL[i], i < 6 ? bodyF : eyeF);
            const int K = 205;
            if (bodyF > 5) {
                kitShapes(pen, LEGS, cx, gy - rise, K, pal);
                kitShapes(pen, LEGS, cx, gy, K, pal);
                kitShapes(pen, PAWS, cx, gy, K, pal);
                kitShapes(pen, TRUNK, cx, gy + bob - rise, K, pal);
                // Arms: in for the coil, out and down for the howl.
                const int shy = gy - Z(37) + bob - rise, in = coil * Z(6) / 256 - howl * Z(9) / 256;
                const int ahL = cx - Z(17) + in, ahR = cx + Z(17) - in;
                const int ahy = gy - Z(18) + bob - rise - coil * Z(4) / 256 - howl * Z(7) / 256;
                kitLine(pen, cx - Z(16), shy, ahL, ahy, pal[0], Z(6));
                kitLine(pen, cx + Z(16), shy, ahR, ahy, pal[0], Z(6));
                kitShapes(pen, HAND, ahL, ahy, K, pal);
                kitShapes(pen, HAND, ahR, ahy, K, pal);
                pen.box(cx - Z(5), hy + Z(11), Z(11), Z(8) + lift, pal[0]);
                kitShapes(pen, HEAD, cx, hy, K, pal);
                kitShapes(pen, JAW, cx, hy + howl * 8 / 256, K, pal);
                kitShapes(pen, NOSE, cx, hy, K, pal);
            }
            kitShapes(pen, EYES, cx, hy, K, pal);
            kitShapes(pen, howl > 141 ? WILD : CALM, cx, hy, K, pal);
            // The howl itself: arcs going up from his mouth.
            if (howl > 13) for (int r = 0; r < 3; r++) {
                const int k = (howl * 410 / 256 + r * 84) & 255, rad = Z(10) + (k * Z(34) >> 8);
                const uint16_t ring = blend(BG, (uint16_t)0xFEC0, (uint16_t)((256 - k * 3 / 4) * bodyF >> 8));
                int px = 0, py = 0;
                for (int i = 0; i <= 12; i++) {
                    const uint16_t a = (uint16_t)(i * 1669 - 26389);
                    const int qx = cx + icos256(a) * rad / 256, qy = hy + Z(9) + kitSway(a, rad);
                    if (i) t.drawLine(px, py, qx, qy, ring);
                    px = qx; py = qy;
                }
            }
        }
    }

    // ---- the fire: five colours a column, the hottest at the bottom
    const uint8_t c[5] = { C8(2, 0, 0), C8(5, 0, 0), C8(7, 2, 0), C8(7, 4, 0), C8(7, 7, 1) };
    for (int x = 0; x < w; x += CW) {
        static const uint8_t PART[6] = { 255, 210, 159, 102, 46, 0 };                        // x 255 of its height
        const int f = fireLick(x, now);
        int h = reach * f >> 8;
        if (h < 6) h = 6;
        for (int i = 0; i < 5; i++) {
            const int top = h * PART[i] / 255, next = h * PART[i + 1] / 255;
            if (top > next) pen.box(x, base - top, CW, top - next, c[i]);
        }
    }

    // Published, not drawn: the bubble goes over Squachy, and this is under him.
    s_wolfSayX    = wolfSayX;
    s_wolfSayY    = wolfSayY;
    s_wolfSayKind = wolfSayKind;
    s_wolfHowlK   = (float)wolfHowlK / 256.0f;
    s_wolfSayW    = w;
    s_wolfSayTop  = yStart;
    s_wolfSayAt   = now;

    if (owlX >= 0) {
        // Same deadpan surveillance-paranoia the rest of the project
        // speaks in, not owl noises. The joke is that the one thing in
        // this scene actually watching you is the bird.
        //
        // Kept short for a hard layout reason as much as a comic one:
        // the bubble is drawn by the background, and the mascot is drawn
        // over the background afterwards, so a wide bubble gets its last
        // letters clipped by Squachy. See the placement below.
        static const char QUIPS[] = "it's always DNS\0RTFM\0rm -rf /\0ROT13 twice\0allegedly\0flag{h00t}\0salt your hash\0" "0 days since\0PCBWAY!";
        static const uint8_t NQUIP = 9;
        // While the werewolf is on stage the owl has other priorities.
        // Reuses the same bubble, just a different list and without
        // waiting for the 30s slot to come round.
        static const char SCARED[] = "nope\0brb\0eep\0shh\0bye";
        const bool wolfOut = (s_wolfAt != 0);
        const uint32_t CYCLE = 30000, SHOW = 3400;
        if (wolfOut || (now % CYCLE) < SHOW) {
            // Stride of 5 against 8 entries: coprime, so it still visits
            // every line, just not in list order (2,7,4,1,6,3,0,5).
            // Straight sequential reads as a loop once you have watched
            // it a few times. Check this stays coprime if the list
            // length changes -- a stride sharing a factor with the count
            // silently hides some of the lines forever.
            //
            // Every third slot is his own line instead, WHAT REEKS?!, and a
            // tap on him while he is asking it is the SHAMBLER unlock (see
            // backgroundTap()). Every third, not one in ten like a quip:
            // once a minute and a half is findable; once in five minutes,
            // at three and a half seconds a time, is not. Once the costume
            // is earned he stops asking (setOwlAsks), and that slot goes back
            // to an ordinary quip.
            const uint32_t slot = now / CYCLE;
            const bool reek = s_owlAsks && !wolfOut && (slot % 3) == 1;
            const char* q = wolfOut
                ? kitNth(SCARED, ((now - s_wolfAt) / 1400) % 5)
                : reek ? "WHAT REEKS?!"
                : kitNth(QUIPS, (slot * 5 + 2) % NQUIP);
            // The pets' face, so FONTS > PETS sizes him with them and the
            // large panels get their bigger balloon: the 6x8 font at size 1
            // on the small boards, exactly as before. A line too wide for
            // the band steps down, as a pet's does.
            const uint8_t callerFont = t.textfont;
            petFontOn(t);
            while (t.textWidth(q) + 8 > w - 4 && petFontSmaller(t)) {}
            const int bw = t.textWidth(q) + 8;
            // Derived, not the hard-coded 11 this used to be. Squachy's
            // bubbles and the pet's both size themselves off fontHeight();
            // this one guessed, and guessed a row short -- the GLCD cell is
            // 8 rows, so at 11 with 2px of top padding the text had a single
            // pixel of clearance at the bottom and nowhere for a descender.
            // Same construction as pet.cpp's bubble() now, so the owl speaks
            // in the same voice as everything else on the screen.
            const int bh = t.fontHeight() + 5;
            // Placement has to dodge the mascot. drawFire is the
            // BACKGROUND: ui_clear draws Squachy on top of it afterwards,
            // so anything of ours reaching into the middle third gets
            // overpainted mid-word. Preferred spot is to the right of the
            // owl, back toward the centre; when the line is too wide for
            // that gap the bubble goes ABOVE the owl instead, where it
            // clears the top of his head, and only then falls back to
            // clamping against the screen edge.
            const int squachyLeft = w * 87 / 256;
            // Heights from the balloon's own: 14 and 26 at the 6x8 font.
            int bx = owlX + 10;
            int by = owlY - 1 - bh;
            if (bx + bw > squachyLeft) {
                bx = owlX - bw / 2 + 4;      // centred over the owl
                by = owlY - 2 * bh;
            }
            if (bx + bw > w - 2)    bx = w - 2 - bw;
            if (bx < 1)             bx = 1;
            if (by < yStart + 1)    by = yStart + 1;
            const uint16_t paper = (uint16_t)0xEF5B;
            const uint16_t ink   = (uint16_t)0x1061;
            kitSay(t, q, bx, by, bw, bh, owlX - 1, 4, paper, ink, callerFont);
            if (reek) {
                // Where he is and where his bubble is, for the tap.
                s_owlX = owlX; s_owlY = owlY;
                s_owlBubX = bx; s_owlBubY = by; s_owlBubW = bw; s_owlBubH = bh;
                s_owlReekAt = now ? now : 1;
            }
        }
    }

    // The fuel. Flames used to rise out of the bottom edge from
    // nothing, which is the sort of thing nobody consciously notices
    // but which stops the scene reading as a campfire. Drawn after the
    // fire so flames come off the logs rather than through them,
    // and lit by litSmooth along with the rest of the scene.
    // ---- the bed of coals, under the text
    if (base < yEnd) { pen.box(0, base, w, 3, C8(5,1,0)); pen.box(0, base + 3, w, 5, C8(3,0,0)); pen.box(0, base + 8, w, yEnd - base - 8, C8(1,0,0)); }
    // ---- the logs, and the embers under them breathing with the fire
    {
        const uint16_t logCol = t.color565((uint8_t)(30 + (glow * 62 >> 8)), (uint8_t)(16 + (glow * 26 >> 8)), (uint8_t)(10 + (glow * 10 >> 8)));
        const uint16_t logLit = t.color565((uint8_t)(150 + (glow * 105 >> 8)), (uint8_t)(40 + (glow * 90 >> 8)), (uint8_t)(10 + (glow * 20 >> 8)));
        const int cx = w / 2, gy = yEnd - 6, halfA = w / 5;
        int halfB = w / 7;
        if (halfB < 4) halfB = 4;
        t.fillRect(cx - halfA, gy,     halfA * 2, 5, logCol);
        t.fillRect(cx - halfB, gy - 4, halfB * 2, 4, logCol);
        for (int k = -2; k <= 2; k++)
            if (((now / 120) + (uint32_t)(k + 2)) % 3) t.drawFastHLine(cx + k * (halfB / 2) - 3, gy - 1, 6, logLit);
    }
    // ---- embers going up
    for (uint8_t i = 0; i < NE; i++) {
        if (S.ey[i] < yStart * 32) {
            if (s_steps && random(0, 30) == 0) {
                const int sx = random(0, w);
                if (fireLick(sx, now) < 128) continue;       // only from under a tall flame
                S.ex[i] = (int16_t)(sx * 32);
                S.ey[i] = (int16_t)((yEnd - 6) * 32);
                S.ev[i] = (uint8_t)random(19, 45);
            }
            continue;
        }
        S.ey[i] = (int16_t)(S.ey[i] - S.ev[i] * s_steps);
        S.ex[i] = (int16_t)(S.ex[i] + (wind * 27 + isin256((uint16_t)(turnOf(now, 260.0f) + i * 10430)) * 13) * s_steps / 256);
        const int x = S.ex[i] >> 5, y = S.ey[i] >> 5;
        if (S.ex[i] < 0 || x >= w) { S.ey[i] = -32000; continue; }
        if (y < yStart) continue;
        const int life = (y - yStart) * 256 / bandH;
        pen.put(x, y, life > 153 ? c8of(0xFEEA) : blend8(BG, (uint16_t)0xFBC2, life * 5 / 3));
    }
}
