// What is drifting about: twenty far off, fourteen in the field, four close to.
// None of them is kept. Where each is comes from its number and the time, and
// from how far the wind has blown everything (s_ffBlow).
static const uint8_t FF_FAR = 20, FF_MID = 14, FF_NEAR = 4, FF_ALL = FF_FAR + FF_MID + FF_NEAR;
struct Fly { int16_t x, y; uint16_t ph, pk; uint8_t tone; };
namespace bgst_flies { struct State { bool inited = false; }; }
static int32_t s_ffBlow = 0;
// How bright, 0..256: k is how fast it breathes, 10681 a radian a second.
static int ffPulse(const Fly& f, uint32_t now, uint32_t k) { return 128 + isin256((uint16_t)((now * (k * f.pk >> 8) >> 10) + f.ph * 3)) / 2; }
// spd: a plane's own speed; y0..y1 the rows it keeps to; blown, x 256.
static Fly ffAt(uint32_t i, int w, int y0, int y1, int spd, int32_t blown, uint32_t now) {
    static const uint8_t GO[6] = { 16, 77, 19, 32, 0, 32 };
    const uint32_t h = kitHash(i * 3 + 11), q = kitHash(h);
    Fly f;
    f.ph = (uint16_t)q; f.pk = (uint16_t)(182 + (q >> 16) % 160u); f.tone = (uint8_t)((h >> 3) % 3u);
    const auto ang = [&](uint32_t k) { return (uint16_t)((now * k >> 10) + f.ph); };
    const uint32_t pat = h % 6u, live = now;
    now = kitCalm(now, 2);                                       // all but the darts move on every second beat
    int x = 0, y = 0;
    switch (pat) {
        case 0: x = isin256(ang(9613)) * 8; y = isin256(ang(19226)) * 4; break;       // a lazy eight
        case 1: y = isin256(ang(7477)) * 5; break;                                    // a drifter
        case 2: y = isin256(ang(23498)) * 9; break;                                   // a bobber
        case 3: x = icos256(ang(17090)) * 10; y = isin256(ang(17090)) * 6; break;     // round and round
        case 4: {                                                                     // a dart, then a rest
            const uint32_t c = (live * 183u >> 10) + f.ph / 256;
            const uint32_t a = kitHash((c >> 8) * 64u + i), b = kitHash((c >> 8) * 64u + 64u + i);
            const int k = (c & 255) < 56 ? (int)(c & 255) * 256 / 56 : 256;
            x = ((int)(a & 63) * (256 - k) + (int)(b & 63) * k) - 32 * 256; y = ((int)(a >> 8 & 31) * (256 - k) + (int)(b >> 8 & 31) * k) - 16 * 256;
            break;
        }
        default: { const int pu = ffPulse(f, now, 15258); x = pu * 3; y = -pu * 10; }   // up on each breath
    }
    // Home drifts along by itself, and with the wind, and comes in again at the other side.
    const int32_t span = (w + 8) * 256, own = ((int)((h >> 8) % 201u) - 100) * spd * GO[pat] / 1024;
    int32_t at = (int32_t)((h >> 16) % (uint32_t)(w + 8)) * 256 + (int32_t)(now / 50u % (uint32_t)span) * own + blown;
    at %= span; if (at < 0) at += span;
    f.x = (int16_t)(((at + x) >> 8) - 4);
    f.y = (int16_t)(y0 + 4 + (int)((q >> 8) % (uint32_t)(y1 - y0 - 8 > 1 ? y1 - y0 - 8 : 1)) + (y >> 8));
    return f;
}
static uint32_t s_ffLastMs = 0;
// Things that come round now and then: when next, and since when.
static uint32_t s_ffWaveAt = 0,  s_ffWaveStart = 0;
static uint32_t s_ffGustAt = 0,  s_ffGustStart = 0;
static uint32_t s_ffEyesAt = 0,  s_ffEyesStart = 0;
static uint32_t s_ffLantAt = 0,  s_ffLantStart = 0;
static int      s_ffEyesX = 0, s_ffEyesY = 0;
static uint32_t s_ffEyesDrawnAt = 0;
static int      s_ffLantY = 0;

// Three greens and golds, each dim, lit and at its brightest.
static const uint8_t FF_TONE[3][3] = { { C8(3,4,0), C8(5,6,0), C8(7,7,1) }, { C8(4,3,0), C8(6,5,0), C8(7,6,1) }, { C8(1,4,0), C8(3,6,0), C8(5,7,1) } };
static inline uint8_t ffTone(uint8_t k, int pu) { return FF_TONE[k][pu < 128 ? 0 : pu < 205 ? 1 : 2]; }
// A glow: a wide faint disc and a narrow bright one, laid over whatever is there.
static void ffGlow(KitPen& pen, int x, int y, int r, uint8_t c, int y0, int y1) {
    for (int k = 0; k < 2; k++, r = (r + 1) / 2)
        for (int d = -r; d <= r; d++) {
            const int half = isqrtInt(r * r + r - d * d);
            if (y + d >= y0 && y + d < y1) pen.wash(x - half, y + d, half * 2 + 1, c, k + 1);
        }
}

// The meadow: four rolls of ground, each nearer and darker than the one behind,
// a line of moonlight along every top, and mist lying in the dips between them.
static const uint8_t FF_ROLLS = 4;
static int ffRoll(int i, int x, int top, int h) {
    static const uint8_t AT[FF_ROLLS] = { 2, 20, 46, 74 }, UP[FF_ROLLS] = { 2, 4, 5, 4 };
    static const uint16_t F[FF_ROLLS] = { 260, 330, 215, 300 };
    return top + h * AT[i] / 100 + (isin256((uint16_t)(x * F[i] + i * 23000)) * UP[i] + isin256((uint16_t)(x * F[i] * 3 + i * 9000)) * 2) / 256;
}
KIT_PART ffMeadow(KitPen& pen, int top, int bot, uint32_t slow) {
    static const uint8_t COL[FF_ROLLS][4] = { { C8(2,4,2), C8(1,3,1), C8(2,3,2), C8(3,4,2) }, { C8(1,4,1), C8(0,2,1), C8(1,3,1), C8(2,3,2) },
                                              { C8(1,3,0), C8(0,2,0), C8(0,2,1), C8(1,3,1) }, { C8(0,2,0), C8(0,1,0), C8(0,1,0), C8(0,1,0) } };   // rim, ground, thin mist, thick
    const int h = bot - top;
    for (int x = 0; x < pen.w; x += 4) {
        // One column at a time, all four rolls of it, from the wood down to the text.
        int to[FF_ROLLS * 4], n = 0; uint8_t c[FF_ROLLS * 4];
        const int from = ffRoll(0, x, top, h);
        for (int i = 0, y = from; i < FF_ROLLS; i++) {
            const uint16_t go = turnOf(slow, 2600.0f + i * 700.0f);
            const bool last = i + 1 == FF_ROLLS;
            const int e = last ? bot : ffRoll(i + 1, x, top, h);
            int m = last ? 0 : h * 7 / 100 + 2 + (isin256((uint16_t)(x * 390 + go)) + isin256((uint16_t)(x * 170 - go))) * 3 / 256;
            if (m > e - y - 3) m = e - y - 3;
            if (m < 0) m = 0;
            const int ends[4] = { y + 1, e - m, e - m / 2, e };
            for (int k = 0; k < 4; k++, n++) { to[n] = ends[k]; c[n] = COL[i][k]; }
            y = e;
        }
        pen.stack(x, from, to, c, n);
    }
}
// A pond with the moon in it, broken up by the ripples.
KIT_PART ffPond(KitPen& pen, int x, int y, int rx, int ry, uint8_t sky, uint32_t slow) {
    kitOval(pen, x, y, rx + 2, ry + 1, C8(0,1,0));
    kitOval(pen, x, y, rx, ry, sky);
    for (int d = 1 - ry; d < ry; d++) {
        const int half = 3 + ((int)(kitHash((uint32_t)(d + 40) + slow / 400u * 7u) & 7) * (ry + 2 - abs(d)) >> 2);
        if ((d + ry) % 3 != 2) pen.line(x - half, y + d, half * 2, half > 6 ? C8(5,5,3) : C8(7,7,3));
    }
}
// Somebody out late, walking home behind a lantern.
KIT_PART ffWalker(KitPen& pen, int x, int y, uint32_t now) {
    const int8_t a = (int8_t)kitSway(now * 60, 2), part[3][2] = { { 0, 0 }, { a, 0 }, { (int8_t)-a, 0 } };
    static const KitBox WHO[] = { { -11, -12, 5, 9, 0 }, { -11, -16, 5, 4, 0 }, { -13, -17, 9, 1, 0 }, { -11, -19, 5, 2, 0 }, { -7, -10, 6, 2, 0 }, { -11, -3, 2, 4, 0 | 1 << 4 }, { -8, -3, 2, 4, 0 | 2 << 4 } };
    static const uint8_t INK[1] = { C8(0,0,0) };
    kitBoxes(pen, x, y + 7, BOXES(WHO), INK, part);
}

void drawFireflies(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    now = kitBeat(now);
    bgst_flies::State& S = bgState<bgst_flies::State>(BGS_FIREFLIES);
    const int w = t.width();
    // The grass stands on the text, not under it: see s_bgTextTop.
    const int yBot  = ((s_bgTextTop > yStart + 40 && s_bgTextTop <= yEnd) ? s_bgTextTop : yEnd) - 1;
    const int bandH = yBot - yStart;
    if (bandH < 40) return;
    const int horizon  = yStart + (bandH * 58) / 100;
    const int grassTop = yStart + (bandH * 78) / 100;

    if (!S.inited) {
        s_ffLastMs = 0;
        s_ffWaveAt = now + (uint32_t)random(9000, 16000);
        s_ffGustAt = now + (uint32_t)random(18000, 30000);
        s_ffEyesAt = now + (uint32_t)random(6500, 11000);
        s_ffLantAt = now + (uint32_t)random(20000, 34000);
        S.inited = true;
    }
    const bool step = now != s_ffLastMs;
    if (step) s_ffLastMs = now;

    const uint32_t slow = now - now % 200u;                 // the sky and the fog have the whole scene's fourth beat
    // Dusk comes and goes over nearly three minutes.
    const int dusk = 128 + icos256(turnOf(slow, 26000.0f)) / 2;
    int wind = kitSway(turnOf(now, 3000.0f), 31);       // x 256
    if (step) {
        if (!s_ffGustStart && now >= s_ffGustAt) s_ffGustStart = now;
        if (!s_ffWaveStart && now >= s_ffWaveAt) s_ffWaveStart = now;
        if (!s_ffEyesStart && now >= s_ffEyesAt) { s_ffEyesStart = now; s_ffEyesX = random(24, w - 24); }
        if (!s_ffLantStart && now >= s_ffLantAt) { s_ffLantStart = now; s_ffLantY = (int)random(grassTop - 10, yBot - 14); }
    }
    if (s_ffGustStart) {
        const uint32_t g = now - s_ffGustStart;
        if (g >= 3500u) { s_ffGustStart = 0; s_ffGustAt = now + (uint32_t)random(18000, 34000); }
        else wind += isin256((uint16_t)(g * 32768u / 3500u));
    }
    int waveX = -1000;                                        // a wave of light going over, left to right
    if (s_ffWaveStart) {
        const uint32_t g = now - s_ffWaveStart;
        if (g > 2760u) { s_ffWaveStart = 0; s_ffWaveAt = now + (uint32_t)random(11000, 20000); }
        else waveX = (int)g * w / 2400;
    }
    const uint32_t calm = kitCalm(now, 2);
    s_ffBlow = (s_ffBlow + (wind * 1600 >> 10) * kitSteps(now, 2)) % ((w + 8) * 256 * 5);
    Fly fly[FF_ALL];
    for (int i = 0; i < FF_ALL; i++)
        fly[i] = i < FF_FAR ? ffAt((uint32_t)i, w, horizon + 2, grassTop - 2, 13, s_ffBlow / 5, now)
               : i < FF_FAR + FF_MID ? ffAt((uint32_t)i, w, horizon - 14, yBot - 8, 41, s_ffBlow, now) : ffAt((uint32_t)i, w, horizon + 4, yBot - 6, 84, s_ffBlow * 2, now);
    const Fly* const farF = fly; const Fly* const midF = fly + FF_FAR; const Fly* const nearF = midF + FF_MID;

    // ---- the sky
    KitPen pen(t);
    // Flat bands, deeper the higher they are, and the last light of the day comes
    // and goes in the low ones.
    static const uint8_t NB = 8;
    static const uint8_t NIGHT[NB] = { C8(0,0,1), C8(0,0,1), C8(0,1,1), C8(0,1,2), C8(1,1,2), C8(1,2,2), C8(1,3,2), C8(2,4,3) },
                         DUSK[NB]  = { C8(0,0,1), C8(1,0,1), C8(1,0,2), C8(2,0,2), C8(3,1,2), C8(4,1,2), C8(6,2,2), C8(7,4,1) };
    static const uint8_t DOWN[NB] = { 18, 34, 48, 60, 71, 81, 90, 100 };   // where each ends, of 100
    const int skyH = horizon - yStart;
    uint8_t sky[NB];
    for (int i = 0; i < NB; i++) sky[i] = mix8(NIGHT[i], DUSK[i], dusk / 16);
    const auto skyAt = [&](int y) { int i = 0; while (i < NB - 1 && (y - yStart) * 100 >= DOWN[i] * skyH) i++; return c16(sky[i]); };
    for (int i = 0, y = yStart; i < NB; i++) { const int e = yStart + DOWN[i] * skyH / 100; pen.box(0, y, w, e - y, sky[i]); y = e; }

    // Stars, when it is dark enough for them.
    const int starVis = (256 - dusk) * (256 - dusk) >> 8;
    if (starVis > 10) {
        for (uint8_t i = 0; i < 26; i++) {
            const uint32_t h = kitHash(i + 5u);
            const int sx = (int)(h % (uint32_t)w);
            const int sy = yStart + 2 + (int)((h >> 11) % (uint32_t)(skyH > 24 ? skyH - 20 : 4));
            const int tw = 256 + isin256((uint16_t)(slow * (7 + (h & 7)) + i * 10430u));
            pen.put(sx, sy, blend8(skyAt(sy), WHITE, starVis * (70 + (tw * 150 >> 9)) >> 8));
        }
    }
    kitMoon(pen, w * 79 / 100, yStart + skyH * 24 / 100);
    // ---- the wood: a long way off, then nearer
    {
        static const uint8_t FAR[8] = { 0, C8(0,1,1), C8(0,1,1), C8(0,1,1), C8(1,1,1), C8(1,2,2), C8(0,1,1), C8(0,1,1) }, NEAR[8] = {};
        for (int x = -4, i = 0; x < w; x += 9, i++) kitArt(pen, KIT_PINE_E, x + (int)(kitHash(i + 70u) & 3), horizon - 14 - (int)(kitHash(i + 70u) >> 8 & 3), 14, FAR);
        for (int x = -6, i = 0; x < w; x += 17, i++) {
            const uint32_t h = kitHash(i + 40u);
            if (h & 7) kitArt(pen, KIT_PINE_D, x + (int)(h >> 4 & 7), horizon - 19 + (int)(h >> 8 & 3), 22, NEAR);
        }
        pen.box(0, horizon - 3, w, 5, C8(0,0,0));
    }
    // ---- a pair of red eyes in the trees, now and then. Green once he is found.
    s_ffEyesDrawnAt = 0;
    if (s_ffEyesStart) {
        const uint32_t age = now - s_ffEyesStart;
        if (age > 5000u) {
            s_ffEyesStart = 0;
            s_ffEyesAt = now + (uint32_t)random(9000, 16000);
        } else if (age < 2350u || age >= 2500u) {             // and a blink
            const bool found = Squachy::mothmanUnlocked();
            s_ffEyesY = horizon - 9;
            for (int side = -1; side <= 1; side += 2) {
                const int x = s_ffEyesX + 5 * side;
                kitOval(pen, x, s_ffEyesY, 3, 3, c8of(found ? 0x3243 : 0x5800));
                kitOval(pen, x, s_ffEyesY, 2, 2, c8of(found ? 0x97ED : 0xFA08));
            }
            if (!found) s_ffEyesDrawnAt = now;
        }
    }

    // ---- the meadow, on the mist's own beat, and the pond in it
    const uint32_t mist = now - now % 400u;
    pen.box(0, horizon + 1, w, 3, C8(1,3,1));
    ffMeadow(pen, horizon, yBot, mist);
    const int pondX = w * 72 / 100, pondY = ffRoll(2, pondX, horizon, yBot - horizon) + (yBot - horizon) * 15 / 100;
    ffPond(pen, pondX, pondY, w * 11 / 100, (yBot - horizon) * 5 / 100 + 2, sky[4], now);

    // ---- the far ones: points, and the brightest of them glow
    for (uint8_t i = 0; i < FF_FAR; i++) {
        const Fly& f = farF[i];
        const int pu = ffPulse(f, calm, 10681);
        if (pu < 90) continue;
        if (pu > 170) ffGlow(pen, f.x, f.y, 3, ffTone(f.tone, 128), horizon, yBot);
        pen.put(f.x, f.y, ffTone(f.tone, pu));
    }

    // ---- the grass, lit by whatever is near it
    struct Lamp { int16_t x, y, s; uint8_t tone; };
    Lamp lamps[FF_NEAR + 1];
    uint8_t nl = 0;
    for (uint8_t i = 0; i < FF_NEAR; i++) {
        const int pu = ffPulse(nearF[i], calm, 16432);
        if (pu > 102) { Lamp& L = lamps[nl++]; L.x = nearF[i].x; L.y = nearF[i].y; L.s = (int16_t)pu; L.tone = nearF[i].tone; }
    }
    int lantK = -1, lantX = 0;                                // somebody's lantern, going past
    if (s_ffLantStart) {
        const uint32_t g = now - s_ffLantStart;
        if (g >= 11000u) { s_ffLantStart = 0; s_ffLantAt = now + (uint32_t)random(24000, 40000); }
        else {
            lantK = (int)(g * 256u / 11000u);
            lantX = (int)g * (w + 60) / 11000 - 20;
            Lamp& L = lamps[nl++]; L.x = (int16_t)lantX; L.y = (int16_t)s_ffLantY; L.s = 333; L.tone = 1;
        }
    }
    if (lantK >= 0) {
        ffGlow(pen, lantX, s_ffLantY, 17, FF_TONE[1][1], horizon, yBot);
        ffWalker(pen, lantX, s_ffLantY, now);
        pen.box(lantX - 2, s_ffLantY - 3, 5, 1, C8(1,0,0)); pen.box(lantX - 1, s_ffLantY - 2, 3, 4, C8(7,7,2)); pen.box(lantX - 2, s_ffLantY + 2, 5, 1, C8(1,0,0));
    }
    // Two rows of it: one a shade off the ground, then black against that, in
    // clumps, the tall ones with a head of seed.
    for (int row = 0; row < 2; row++)
        for (int x = row * 2, gap = row ? 4 : 5; x < w; x += gap) {
            const uint32_t h = kitHash((uint32_t)x * 2 + 9 + row);
            const int clump = isin256((uint16_t)(x * (row ? 610 : 830) + row * 20000)) + 256;      // 0..512
            const int bh = (row ? 3 : 8) + (int)(h % 5u) + clump * (row ? 13 : 9) / 512;
            int best = 0; uint8_t bt = 0;
            for (uint8_t i = 0; i < nl; i++) {
                const int dx = x - lamps[i].x, dy = yBot - bh - lamps[i].y, d2 = dx * dx + dy * dy;
                if (d2 >= 900) continue;                      // too far off to light it: no root to take
                const int v = (30 - isqrtInt(d2)) * lamps[i].s / 30;
                if (v > best) { best = v; bt = lamps[i].tone; }
            }
            const uint8_t dark = row ? C8(0,0,0) : C8(0,2,0), c = best > 40 ? mix8(dark, FF_TONE[bt][1], best / 18) : dark;
            const int lean = wind * bh / 2048 + (int)(h >> 8 & 3) - 1;
            if (lean) kitLine(pen, x, yBot, x + lean, yBot - bh, c);
            else      pen.tall(x, yBot - bh, bh, c);
            if (row && bh > 13 && (h >> 12 & 1)) pen.box(x + lean, yBot - bh - 3, 2, 4, c);
        }

    // ---- the middle ones: a small cross, and a streak in a gust
    for (uint8_t i = 0; i < FF_MID; i++) {
        const Fly& f = midF[i];
        const int pu = ffPulse(f, calm, 13351);
        if (pu < 77) continue;
        const uint8_t c = ffTone(f.tone, pu);
        if (abs(wind) > 102) pen.wash(wind > 0 ? f.x - wind * 10 / 256 : f.x, f.y, abs(wind) * 10 >> 8, c, 2);
        pen.line(f.x - 1, f.y, 3, c);
        pen.tall(f.x, f.y - 1, 3, c);
    }
    // ---- the near ones
    for (uint8_t i = 0; i < FF_NEAR; i++) {
        const Fly& f = nearF[i];
        const int pu = ffPulse(f, calm, 16432);
        if (pu < 51) continue;
        ffGlow(pen, f.x, f.y, 4 + pu / 60, ffTone(f.tone, pu), horizon - 20, yBot);
        const uint8_t c = pu > 128 ? C8(7,7,3) : ffTone(f.tone, 255);
        pen.line(f.x - 1, f.y, 3, c);
        pen.tall(f.x, f.y - 1, 3, c);
    }
    // ---- the wave lights whatever it passes
    if (waveX > -1000) {
        const int near = w * 7 / 100;
        for (uint8_t i = 0; i < FF_ALL; i++) {
            const Fly& f = fly[i];
            if (abs(f.x - waveX) >= near) continue;
            if (i < FF_FAR) { t.drawPixel(f.x, f.y, WHITE); continue; }
            t.drawFastHLine(f.x - 2, f.y, 5, WHITE);
            t.drawFastVLine(f.x, f.y - 2, 5, WHITE);
        }
    }

    // Under the text the ground goes on: black there read as the scene running out.
    if (yEnd > yBot) t.fillRect(0, yBot, w, yEnd - yBot, (uint16_t)0x00E1);
}
