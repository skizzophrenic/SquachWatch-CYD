// SquachWatch-CYD -- the battery: a lava lamp with the percent under it. How
// long that lasts is on the BATTERY page. Included by ui_clear.cpp.
//
// Picked 2026-12-27 from "A Better Battery Meter" (the first lamp was the
// battery lab's, 2026-10-10). The wax stands as high as the charge: cyan above
// half, magenta below it, red at 15 and under. It is a quiet lamp. What it
// saves its tricks for is the cable (a cord to a wall outlet, faster wax), an
// almost empty cell (cold wax, a slow flicker, PLUG IN) and a full one (the
// wax makes a footprint, and on the cable the lamp goes rainbow).
//
// Drawn on a grid of its own, 27 x 49, straight to runs: nothing is kept
// between frames. Whole numbers throughout, for the C5s, which have no
// floating-point unit.
//
// The numbers go UNDER the lamp because a long speech bubble on a 2.8in
// covers the glass, and stops short of there. The Cardputer's go beside it.

static constexpr int LAMP_CX = 13, LAMP_ROWS = 49, LAMP_G0 = 8, LAMP_G1 = 31;   // the glass: rows 8 to 31

static uint16_t lampRainbow(uint32_t deg) {       // full strength, `deg` round the wheel
    deg %= 360;
    const uint8_t f = (uint8_t)(deg % 60 * 255 / 60), g = 255 - f;
    static const uint8_t PICK[6][3] = { { 1, 2, 0 }, { 3, 1, 0 }, { 0, 1, 2 }, { 0, 3, 1 }, { 2, 0, 1 }, { 1, 0, 3 } };
    const uint8_t v[4] = { 0, 255, f, g }, *p = PICK[deg / 60];
    return (uint16_t)((v[p[0]] & 0xF8) << 8 | (v[p[1]] & 0xFC) << 3 | v[p[2]] >> 3);
}

// Half the lamp's width at a row, in hundredths: cap, glass, waist, foot.
static int lampHalf(int y) {
    return y < 8 ? 300 + 36 * y : y <= 31 ? 560 + (y - 8) * 490 / 23 : y <= 37 ? 1050 - (y - 31) * 75 : 600 + (y - 37) * 75;
}

// One unit of the grid in HALF pixels: one pixel on the small screens, one
// and a half on the 3.5in, two on the Tab5.
static int lampUnit(TFT_eSPI& t) {
    return !Theme::large() ? 2 : (t.width() > t.height() ? t.width() : t.height()) >= 600 ? 4 : 3;
}

static void drawLavaLamp(TFT_eSPI& t, uint32_t now, uint8_t pct, bool chg, int u2, int oy) {
    // The footprint, 11 wide from x -5, its left end the high bit.
    static const uint16_t PRINT[15] = { 0x0C0, 0x2D8, 0x6DA, 0x603, 0x073, 0x1FC, 0x3FC, 0x3FC, 0x3FC, 0x1FC, 0x1F8, 0x0F8, 0x0F8, 0x0F8, 0x070 };
    const bool low = pct <= 15 && !chg, full = pct >= 100, party = full && chg;
    const int  rows = LAMP_G1 - LAMP_G0 + 1;
    int room = (pct * rows + 50) / 100;                  // rows of wax, and never too few to see
    if (room < 4) room = 4;
    const int top = LAMP_G1 + 1 - room;

    const uint16_t MG = 0xF96F;                          // #ff2d78
    const uint16_t flick = low && now / 340 % 2 ? 115 : 0;
    const uint16_t wax = Theme::blend(party ? lampRainbow(now / 12) : low ? (uint16_t)Theme::RED : pct > 50 || chg ? (uint16_t)Theme::CYAN : MG, TFT_BLACK, flick);
    const uint16_t liq = Theme::blend(low ? 0x5843 : pct > 50 || chg ? 0x6917 : 0x7912, TFT_BLACK, 26 + flick * 4 / 5);
    const uint16_t waxLt = Theme::blend(wax, TFT_WHITE, 115), waxDk = Theme::blend(wax, TFT_BLACK, 56);
    const uint16_t liqEdge = Theme::blend(liq, TFT_BLACK, 102), liqLt = Theme::blend(liq, TFT_WHITE, 72);
    const uint16_t line = Theme::blend(wax, TFT_WHITE, 180), ring1 = Theme::blend(wax, TFT_BLACK, 77), ring2 = Theme::blend(wax, TFT_BLACK, 169);

    // Five lumps of wax that swell, stretch and join, in sixteenths of a unit.
    // Their clock is their own, so plugging in speeds them up without a jump.
    static uint32_t clock = 0, last = 0;
    const uint32_t dt = now - last;
    last = now;
    clock += (dt > 200 ? 200 : dt) * (chg ? 21 : 10) / 10;
    int bx[5], by[5], br[5], foot = 0;
    if (full) {                                          // every so often, a footprint
        const int c = (int)(now % 11000), a = c - 6200, b = 10200 - c;
        foot = (a < b ? a : b) * 256 / 900;
        foot = foot < 0 ? 0 : foot > 256 ? 256 : foot;
    }
    const int nb = low ? 0 : 5;
    for (int i = 0; i < nb; i++) {
        const int s1 = Theme::isin256((uint16_t)(clock * (uint32_t)(70 + 16 * i) / 100 * 11 / 2 + (uint32_t)i * 19818u));
        const int s2 = Theme::isin256((uint16_t)(clock * (uint32_t)(49 + 11 * i) / 100 * 11 / 2 + (uint32_t)i * 36820u));
        by[i] = (LAMP_G1 - 1) * 16 - (s1 + 256) * (room - 2) / 32;
        bx[i] = s2 * (lampHalf(by[i] >> 4) - 500) / 2000;
        br[i] = (i & 1 ? 37 : 50) * (room < 9 ? 7 : 10) / 10;
        bx[i] = bx[i] * (256 - foot) / 256;
        by[i] += ((21 + i) * 16 - by[i]) * foot / 256;
    }

    // One row of the body, from its left edge.
    uint16_t m[4];
    auto metal = [&](uint16_t c) {
        m[0] = Theme::blend(c, TFT_BLACK, 90); m[1] = Theme::blend(c, TFT_WHITE, 115);
        m[2] = c;                              m[3] = Theme::blend(c, TFT_BLACK, 108);
    };
    metal(Theme::PURPLE);
    auto body = [&](int x, int y, int hw, int a) -> uint16_t {
        const int k = x * 100;
        if (y < LAMP_G0 || y > LAMP_G1) {
            uint16_t c = m[k * 4 < -hw * 3 ? 0 : k * 4 < -hw ? 1 : k * 20 < hw * 7 ? 2 : 3];
            if (y == 7 || y == LAMP_G1 + 1) c = Theme::blend(m[2], TFT_BLACK, 154);
            if (y == 6 || y == LAMP_G1 + 2) c = Theme::blend(c, wax, 128);
            if (chg && y >= 39 && y <= 41 && x > -4 && x < 4) c = now / 500 % 2 ? 0xFB60 : 0xFD80;   // the switch, warm
            return c;
        }
        if (x >= a - 2 && (y == 26 || y == 20 || y == 14)) return TFT_WHITE;                          // a quarter, half, three quarters
        const bool edge = x == a || x == -a, shine = k * 20 < -hw * 9 && k * 10 > -hw * 7;
        if (y < top) return edge ? 0x6AB1 : shine ? 0x49AC : 0x1845;
        if (y == top && !full && !edge) return line;
        int q = 0;                                       // how much wax is here, 256 and up being wax
        if (foot >= 256) {
            const int r = y - 14;
            if (r >= 0 && r < 15 && x >= -5 && x <= 5 && PRINT[r] >> (5 - x) & 1) q = 512;
        } else for (int i = 0; i < nb; i++) {
            const int dx = x * 16 - bx[i], dy = y * 16 - by[i];
            q += br[i] * br[i] * 256 / (dx * dx + dy * dy * 185 / 256 + 77);
        }
        const int pool = low ? LAMP_G1 * 16 - 38 - Theme::isin256((uint16_t)(16384 + x * 3068)) / 10
                             : LAMP_G1 * 16 - 19 - Theme::isin256((uint16_t)(x * 4346 + now * 15)) / 16;
        if (y * 16 >= pool && (foot < 256 || y == LAMP_G1)) q += 333;
        if (q > 256) return q > 666 ? waxLt : q < 320 ? waxDk : wax;
        return edge ? liqEdge : shine ? liqLt : liq;
    };

    auto span = [&](int x, int y, int w, int h, uint16_t c) {        // in units, cut to whole pixels
        const int x0 = x * u2 >> 1, x1 = (x + w) * u2 >> 1, y0 = oy + (y * u2 >> 1), y1 = oy + ((y + h) * u2 >> 1);
        t.fillRect(x0, y0, x1 - x0, y1 - y0, c);
    };
    auto wide = [](int y) { return y < 0 || y > 44 ? -9 : lampHalf(y) / 100; };
    for (int g = 0; g < LAMP_ROWS; g++) {
        const int y = g - 2;
        if (!DrawBand::has(oy + (g * u2 >> 1), oy + ((g + 1) * u2 >> 1))) continue;
        // Two rings round it: black, but beside the lit glass the wax's own glow.
        const int a = wide(y);
        int r1 = -9, r2 = -9;
        for (int d = -2; d <= 2; d++) {
            const int w = wide(y + d);
            if (d >= -1 && d <= 1 && w + 1 > r1) r1 = w + 1;
            if (w + 2 > r2) r2 = w + 2;
        }
        const bool lit = y >= top - 1 && y <= LAMP_G1 + 1;
        const int hw = a < 0 ? 0 : lampHalf(y);
        if (party && a >= 0) metal(Theme::blend(lampRainbow(now / 6 + (uint32_t)y * 14u), Theme::PURPLE, 77));
        int from = -r2;
        uint16_t c = 0;
        for (int x = -r2; x <= r2 + 1; x++) {
            uint16_t n = 0;
            if (x <= r2) {
                const int d = x < 0 ? -x : x;
                n = d <= a ? body(x, y, hw, a) : d <= r1 ? (lit ? ring1 : (uint16_t)TFT_BLACK) : lit ? ring2 : (uint16_t)TFT_BLACK;
            }
            if (x == -r2) { c = n; continue; }
            if (x <= r2 && n == c) continue;
            span(LAMP_CX + from, g, x - from, 1, c);
            from = x; c = n;
        }
    }
    if (!chg || !DrawBand::has(oy + (39 * u2 >> 1), oy + (57 * u2 >> 1))) return;
    // The cord, a spark running along it, and a wall outlet that looks shocked.
    auto sag = [](int i) { return 45 + Theme::isin256((uint16_t)(i * 2340)) * 3 / 256; };
    for (int i = 0; i < 15; i++) span(24 + i, sag(i), 1, 2, TFT_BLACK);
    span(39, 38, 15, 15, TFT_BLACK); span(40, 39, 13, 13, 0xEEFE);
    span(43, 42, 1, 4, TFT_BLACK); span(49, 42, 1, 4, TFT_BLACK); span(45, 47, 3, 3, TFT_BLACK);
    const int k = (int)(now / 90 % 15);
    span(24 + k, sag(k), 2, 2, Theme::VAPOR_YELLOW);
}

// Words with a black edge round them, centered on `cx` but never off the left.
static int lampWords(TFT_eSPI& t, const char* s, int cx, int y, int size, uint16_t col, const char* tail = nullptr) {
    t.setTextFont(1); t.setTextWrap(false);
    const int e = size > 1 ? size / 2 : 1, ts = size > 1 ? (size + 1) / 2 : 1;
    const int w = (int)strlen(s) * 6 * size - size + (tail ? size + 5 * ts : 0), up = 7 * (size - ts);
    int x = cx - w / 2;
    if (x < e + 1) x = e + 1;
    auto put = [&](int dx, int dy, uint16_t c, uint16_t c2) {
        t.setTextSize(size); t.setTextColor(c); t.setCursor(x + dx, y + dy); t.print(s);
        if (tail) { t.setTextSize(ts); t.setTextColor(c2); t.setCursor(x + dx + (int)strlen(s) * 6 * size, y + dy + up); t.print(tail); }
    };
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
        if (dx || dy) { if (size == 1 || (dx && dy)) put(dx * e, dy * e, TFT_BLACK, TFT_BLACK); }
    put(0, 0, tail ? (uint16_t)TFT_WHITE : col, col);
    return y + 8 * size;
}

static void drawBatteryLamp(TFT_eSPI& t, uint32_t now, uint8_t pct, bool chg) {
    const int u2 = lampUnit(t), oy = Theme::TITLE_ICON_BAND_H + 1, cx = (LAMP_CX * 2 + 1) * u2 >> 2, size = u2, small = (u2 + 1) / 2;
    const int yn = oy + (LAMP_ROWS * u2 >> 1) + 1 + u2, ye = yn + 8 * size + 8 * small + u2 + 2;
    if (!DrawBand::has(oy, ye)) return;
    drawLavaLamp(t, now, pct, chg, u2, oy);
    if (!DrawBand::has(yn - u2, ye)) return;
    const bool low = pct <= 15 && !chg;
    const uint16_t col = low ? (uint16_t)Theme::RED : pct > 50 || chg ? (uint16_t)Theme::CYAN : (uint16_t)Theme::VAPOR_PINK;
    char b[4];
    snprintf(b, sizeof b, "%u", (unsigned)pct);
#if defined(SQW_SMALL)
    // 135 rows: the dice stand where the number would go, so it goes beside the
    // cap instead, clear of the cord below it.
    const int y = lampWords(t, b, 33 + (int)strlen(b) * 6, oy + 6, size, col, "%") + 3;
    if (low)                    lampWords(t, "PLUG IN", 50, y, small, col);
    else if (chg && pct >= 100) lampWords(t, "FULL", 41, y, small, col);
#else
    const int y = lampWords(t, b, cx, yn, size, col, "%") + u2 / 2;
    if (low)                    lampWords(t, "PLUG IN", cx, y, small, col);
    else if (chg && pct >= 100) lampWords(t, "FULL", cx, y, small, col);
#endif
}
