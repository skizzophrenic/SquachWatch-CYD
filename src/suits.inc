// Moving parts for the clothes that used to just hang there. Included by
// squachy.cpp. Nothing here keeps state: where everything is comes off the
// clock, so a screen drawn in two halves gets the same picture in both, and it
// costs no memory. suitBack() is behind him, suitFront() last of all.

static float suitTurn(uint32_t now, uint32_t ms) { return (float)(now % ms) / (float)ms * 6.2831853f; }

// Something going round him on a tilted ring: where it is, and whether that is
// the near side.
static bool suitOrbit(float a, float rx, float ry, float& x, float& y) {
    x = cosf(a) * rx;
    y = sinf(a) * ry - x * 0.22f;
    return sinf(a) > 0.0f;
}

// How far wings may open, 0.62 to 1: up to the next one's ear and no further.
static float suitFold(float scale) {
    if (!s_neighbor) return 1.0f;
    const float k = ((float)s_neighbor / scale - 17.0f) / 38.0f;
    return k < 0.62f ? 0.62f : k > 1.0f ? 1.0f : k;
}

// A gold piece turning on its edge: a coin, or a ring.
static void suitGold(TFT_eSPI& t, int x, int y, int r, float a, bool ring) {
    using namespace Theme;
    const uint16_t gold = 0xFEC0, dark = 0xB3A0;
    int w = (int)(fabsf(cosf(a)) * (float)r);
    if (w < 2) { t.fillRect(x - 1, y - r, 3, 2 * r + 1, dark); t.drawFastVLine(x, y - r, 2 * r + 1, gold); return; }
    if (ring) {
        for (int k = 0; k < 3 && w - k > 1; k++) t.drawEllipse(x, y, w - k, r - k, k == 1 ? gold : dark);
        return;
    }
    t.fillEllipse(x, y, w + 1, r + 1, BLACK);
    t.fillEllipse(x, y, w, r, gold);
    if (w > 3) t.fillRect(x - w / 4, y - r / 2, w / 2 > 1 ? w / 2 : 1, r, dark);
}

static void suitStar(TFT_eSPI& t, int x, int y, float r, float a) {
    using namespace Theme;
    for (uint8_t i = 0; i < 4; i++, a += 1.5707963f) {
        const float c = cosf(a) * r, s = sinf(a) * r;
        fillTri(t, x + (int)c, y + (int)s, x - (int)(s * 0.38f), y + (int)(c * 0.38f),
                   x + (int)(s * 0.38f), y - (int)(c * 0.38f), (i & 1) ? 0x8410 : 0xD6BA);
    }
    t.fillCircle(x, y, 1, BLACK);
}

// A pair of moth's wings: hung down his back like a cloak, or spread. `k` is
// how far open they are, about his spine.
static void suitMoth(TFT_eSPI& t, int cx, int hy, float scale, float k, bool spread) {
    using namespace Theme;
    static const int8_t P[2][9][2] = {
        { {8, 19}, {21, 18}, {31, 27}, {34, 39}, {29, 52}, {22, 49}, {16, 54}, {8, 50}, {4, 52} },
        { {8, 21}, {21,  7}, {37,  0}, {38, 11}, {32, 25}, {34, 35}, {27, 47}, {17, 50}, {8, 42} } };
    const uint16_t wing = spread ? 0xA165 : 0x7B2F, shade = spread ? 0x5825 : 0x49CA, pale = spread ? 0xFCC0 : 0xCDD4;
    const int8_t (*p)[2] = P[spread];
    const int fy = hy + (int)(28 * scale);
    for (int sg = -1; sg <= 1; sg += 2) {
        auto X = [&](float v) { return cx + sg * (int)(v * k * scale); };
        auto Y = [&](float v) { return hy + (int)(v * scale); };
        for (uint8_t pass = 0; pass < 2; pass++)            // the ink a little bigger, then the wing
            for (uint8_t i = 0; i < 8; i++) {
                const int o = pass ? 0 : 1 + (int)(scale * 0.4f);
                auto ox = [&](uint8_t j) { return X(p[j][0]) + sg * o; };
                auto oy = [&](uint8_t j) { return Y(p[j][1]) + (p[j][1] < 28 ? -o : o); };
                fillTri(t, X(7), fy, ox(i), oy(i), ox(i + 1), oy(i + 1), pass ? (i < 4 ? wing : shade) : BLACK);
            }
        // Two pale bands that follow the edge, and an eye on each wing.
        for (uint8_t i = 1; i < 7; i++)
            wideLine(t, X(p[i][0] * 0.86f), Y(28 + (p[i][1] - 28) * 0.86f), X(p[i + 1][0] * 0.86f), Y(28 + (p[i + 1][1] - 28) * 0.86f), scale * 0.9f, pale);
        const int ex = X(spread ? 27 : 25.5f), ey = Y(spread ? 15 : 35), r = (int)(4.2f * scale);
        t.fillCircle(ex, ey, r, BLACK);
        t.fillCircle(ex, ey, r - (int)(scale * 0.8f), pale);
        t.fillCircle(ex, ey, (int)(2.2f * scale), 0xD800);
        t.fillCircle(ex, ey, (int)(1.0f * scale), BLACK);
    }
}

// The hood that goes with them: a moth's face on top of his own, its eyes
// smoldering, with feathered antennae and the ruff.
static void suitMothHood(TFT_eSPI& t, int cx, int hy, uint32_t now, float scale, bool spread) {
    using namespace Theme;
    auto S = [scale](float v) { return (int)(v * scale); };
    const uint16_t fur = spread ? 0x7083 : 0x5A6C, furL = spread ? 0xA165 : 0x8C12, ruff = spread ? 0xFCC0 : 0xDE97;
    const float sway = sinf(suitTurn(now, 2600));
    for (int sg = -1; sg <= 1; sg += 2) {
        float px = cx + sg * 5 * scale, py = hy - 5 * scale;
        for (uint8_t i = 1; i <= 4; i++) {
            const float nx = cx + sg * (5 + i * 2.9f) * scale, ny = hy - (5 + i * 2.6f - i * i * 0.28f + sway * i * 0.18f) * scale;
            wideLine(t, px, py, nx, ny, scale + 2, BLACK);
            wideLine(t, px, py, nx, ny, scale, furL);
            t.drawLine((int)nx, (int)ny, (int)nx + sg * S(1), (int)ny - S(3), furL);
            t.drawLine((int)nx, (int)ny, (int)nx + sg * S(2), (int)ny + S(2), furL);
            px = nx; py = ny;
        }
    }
    inked(BLACK, fur, [&](int ox, int oy, uint16_t c) { t.fillRoundRect(cx - S(15) + ox, hy - S(7) + oy, S(30), S(11), S(5), c); });
    t.fillRoundRect(cx - S(11), hy - S(6), S(22), S(2), S(1), furL);
    const uint16_t glow = blend(0x9000, 0xFA08, (uint8_t)(128 + 120 * sinf(suitTurn(now, spread ? 900 : 3000))));
    for (int sg = -1; sg <= 1; sg += 2) {
        t.fillCircle(cx + sg * S(8), hy - S(2), S(3.6f), BLACK);
        t.fillCircle(cx + sg * S(8), hy - S(2), S(2.8f), glow);
        t.fillCircle(cx + sg * S(8) - S(1), hy - S(3), S(0.8f), 0xFE99);
    }
    for (uint8_t pass = 0; pass < 2; pass++)
        for (int i = -3; i <= 3; i++) {
            const int x = cx + S(i * 3.9f), y = hy + S(21) - abs(i) * S(0.5f), o = pass ? 0 : 1;
            fillTri(t, x - S(3) - o, y - o, x + S(3) + o, y - o, x, y + S(6) + o * 2, pass ? ruff : BLACK);
        }
}

// CHROME WING's chest: he is the toaster. The lever goes down, the light comes
// on, and suitBack() throws the toast.
static const uint32_t TOAST_MS = 9000, TOAST_POP = 6400;
static void suitToaster(TFT_eSPI& t, int cx, int hy, uint32_t now, float scale) {
    using namespace Theme;
    auto S = [scale](float v) { return (int)(v * scale); };
    const uint32_t e = now % TOAST_MS;
    const bool hot = e > 1200 && e < TOAST_POP;
    t.fillRoundRect(cx - S(11), hy + S(23), S(22), S(18), S(5), 0xC638);
    t.fillRect(cx - S(11), hy + S(33), S(22), S(4), 0x7C75);                     // the floor, reflected in him
    t.fillRect(cx - S(9), hy + S(25), S(2), S(13), 0xFFFF);
    t.fillRect(cx + S(7), hy + S(26), S(1) > 0 ? S(1) : 1, S(11), BLACK);        // the lever and its slot
    inked(BLACK, hot ? 0xFB20 : 0xF7BE, [&](int ox, int oy, uint16_t c) {
        t.fillRect(cx + S(5.5f) + ox, hy + S(hot ? 34 : 27) + oy, S(4), S(2), c); });
    t.fillCircle(cx - S(2), hy + S(31), S(3), BLACK);                            // and the dial, going round
    t.fillCircle(cx - S(2), hy + S(31), S(2.2f), 0xDEDB);
    const float a = (hot ? (float)(e - 1200) / (float)(TOAST_POP - 1200) : 0.0f) * 4.4f - 3.8f;
    t.drawLine(cx - S(2), hy + S(31), cx - S(2) + (int)(cosf(a) * 2 * scale), hy + S(31) + (int)(sinf(a) * 2 * scale), 0xD800);
}

static void suitParrot(TFT_eSPI& t, int cx, int hy, uint32_t now, Mood m, float scale) {
    using namespace Theme;
    auto S = [scale](float v) { return (int)(v * scale); };
    const bool fuss = m == Mood::SHOCKED || m == Mood::BOUNCE || m == Mood::DANCE || now % 7300 < 900;
    const int look = (now / 2300) % 3 ? 1 : -1;
    const int hop = fuss && ((now / 110) & 1) ? S(1) : 0;
    const int x = cx - S(20), y = hy + S(25) - hop;
    fillTri(t, x - S(2) - 1, y - S(3), x + S(1), y - S(2), x - S(5), y + S(8), BLACK);
    fillTri(t, x - S(2), y - S(3), x, y - S(2), x - S(4.5f), y + S(6.5f), 0x02BF);
    inked(BLACK, 0x05A0, [&](int ox, int oy, uint16_t c) {
        t.fillEllipse(x + ox, y - S(5) + oy, S(3.6f), S(5), c);
        t.fillCircle(x + ox, y - S(11) + oy, S(3.4f), c == BLACK ? BLACK : 0xD800);
        fillTri(t, x + look * S(2.4f) + ox, y - S(13) + oy, x + look * S(2.4f) + ox, y - S(9.4f) + oy, x + look * S(6) + ox, y - S(9.6f) + oy, c == BLACK ? BLACK : 0xFEC0);
    });
    if (fuss) for (int sg = -1; sg <= 1; sg += 2) {
        const int up = hop ? S(5) : -S(2);
        fillTri(t, x + sg * S(2), y - S(8), x + sg * S(2), y - S(3), x + sg * S(8), y - S(6) - up, BLACK);
        fillTri(t, x + sg * S(2), y - S(7.3f), x + sg * S(2), y - S(3.7f), x + sg * S(7), y - S(6) - up, 0xFEC0);
    } else {
        t.fillEllipse(x - look * S(1), y - S(5), S(2.2f), S(3.6f), 0x0360);
        t.drawLine(x - look * S(2), y - S(3), x - look * S(1), y - S(1), 0xFEC0);
    }
    t.fillCircle(x + look * S(1), y - S(11.6f), S(1.2f), WHITE);
    t.fillRect(x + look * S(1.3f), y - S(12), S(1) > 0 ? S(1) : 1, S(1) > 0 ? S(1) : 1, BLACK);
}

// SPACE's satellite and SHADOW's star go behind him and come out in front.
static void suitRound(TFT_eSPI& t, int cx, int hy, uint32_t now, float scale, OutfitId o, bool front) {
    using namespace Theme;
    float x, y;
    if (o == OutfitId::SPACE) {
        if (suitOrbit(suitTurn(now, 9500), 29 * scale, 8 * scale, x, y) != front) return;
        const int px = cx + (int)x, py = hy + (int)(25 * scale + y), r = (int)(2.6f * scale) + 1;
        for (int i = 0; i < 3; i++) t.drawLine(px, py, px - (int)((4 + i * 2) * scale), py + (int)((i * 4 - 5) * scale), 0xBDF7);
        t.fillCircle(px, py, r + 1, BLACK);
        t.fillCircle(px, py, r, 0xBDF7);
        t.fillCircle(px - r / 3, py - r / 3, r / 3, WHITE);
        if (now % 1000 < 180) t.fillCircle(px + r, py - r, (int)scale, 0xF800);
    } else if (o == OutfitId::SHADOW) {
        const uint32_t e = now % 8000;
        const bool out = e >= 5200;
        const float a = out ? 2.6f + (float)(e - 5200) / 2800.0f * 12.566371f : 0;
        if (out && suitOrbit(a, 27 * scale, 9 * scale, x, y) != front) return;
        if (!out) { if (!front) return; x = -6 * scale; y = 0; }
        suitStar(t, cx + (int)x, hy + (int)(34 * scale + y), (out ? 5.5f : 3.6f) * scale, out ? (float)now * 0.03f : 0.0f);
    }
}

static void suitBack(TFT_eSPI& t, int cx, int hy, uint32_t now, float scale, OutfitId o) {
    using namespace Theme;
    auto is = [o](OutfitId w) { return o == w || topIs(w); };
    const float fold = suitFold(scale);
    if (is(OutfitId::MOTH_HOOD)) suitMoth(t, cx, hy, scale, fold * (0.92f + 0.08f * sinf(suitTurn(now, 4200))), false);
    if (is(OutfitId::RED_WINGS)) {
        // Three beats, then he glides.
        const uint32_t e = now % 3600;
        suitMoth(t, cx, hy, scale, fold * (e < 1500 ? 0.84f + 0.16f * cosf((float)e / 500.0f * 6.2831853f) : 1.0f), true);
    }
    const uint32_t e = now % TOAST_MS;
    if (is(OutfitId::CHROMEWING) && e >= TOAST_POP && e < TOAST_POP + 1500) {
        const float p = (float)(e - TOAST_POP) / 1100.0f;
        for (int sg = -1; sg <= 1; sg += 2)
            Theme::toastSlice(t, cx + (int)(sg * (9 + 19 * p) * scale), hy + (int)((20 - 112 * p + 106 * p * p) * scale), (int)(13 * scale), now);
    }
    if (o == OutfitId::PLUMBER || o == OutfitId::TALLBRO) {
        const uint32_t c = (now + (o == OutfitId::TALLBRO ? 3100 : 0)) % 6200;
        const int x = cx + (int)((o == OutfitId::TALLBRO ? -23 : 23) * scale);
        if (c < 700) {
            const float p = (float)c / 700.0f;
            suitGold(t, x, hy + (int)((22 - 66 * p + 44 * p * p) * scale), (int)(4 * scale), (float)now * 0.02f, false);
        } else if (c < 950) {
            const int g = (int)((c - 700) * 5 * scale / 250) + 1;
            for (int i = -1; i <= 1; i += 2) { t.drawFastHLine(x + (i < 0 ? -g - 2 : g), hy, 3, WHITE); t.drawFastVLine(x, hy + (i < 0 ? -g - 2 : g), 3, WHITE); }
        }
    }
    suitRound(t, cx, hy, now, scale, o, false);
}

static void suitFront(TFT_eSPI& t, int cx, int hy, int ground, uint32_t now, Mood m, float scale, OutfitId o) {
    using namespace Theme;
    const OutlineTrace::Hold hold;                          // none of it is him
    if (o == OutfitId::CAPTAIN) suitParrot(t, cx, hy, now, m, scale);
    // BLUE BLUR drops his rings: out, one bounce, gone.
    const uint32_t e = now % 10500;
    if (o == OutfitId::BLUEBLUR && e < 1700 && (e < 1100 || (now / 60) & 1)) {
        const float p = (float)e / 1000.0f;
        for (int i = -2; i <= 2; i++) {
            const float v = 46.0f - 7.0f * abs(i), fall = 30.0f;                 // chest to floor, in his units
            float y = v * p - 70.0f * p * p;
            const float land = (v + sqrtf(v * v + 280.0f * fall)) / 140.0f;
            if (p > land) { const float q = p - land; y = -fall + 38.0f * q - 70.0f * q * q; if (y < -fall) y = -fall; }
            suitGold(t, cx + (int)((i * 17 + (i ? 0 : 4)) * p * scale), ground - (int)((fall + y + 3) * scale), (int)(3.4f * scale), (float)now * 0.012f + i, true);
        }
    }
    suitRound(t, cx, hy, now, scale, o, true);
}
