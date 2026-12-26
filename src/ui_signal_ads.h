// SquachWatch-CYD -- NEWSROOM's commercials.
// Included once, by ui_signal.cpp, inside its namespace.
//
// An ad is a list of scenes (CUT_*), each its own function of how far in it
// is. Every ad has its own opening, its own props and its own last word; what
// they share is the furniture at the top here.
#pragma once

// The signs the products wear, cut down to what fits on them.
const char* adWord(uint8_t ad) { return ad == 16 ? "BROS" : ad == 19 ? "40%" : ad == 21 ? "SAFE" : nullptr; }
// ---- furniture ----
// Upright, he is as tall as the screen says but the screen is narrow.
inline float az(float s) { return slim() ? s * 0.70f : s; }
inline bool cutIn(TFT_eSPI& t, uint32_t tt) { if (tt >= 110) return false; snow(t); return true; }
void wash(TFT_eSPI& t, int y0, int y1, uint16_t a, uint16_t b) { for (int y = y0; y < y1; y += 2) t.fillRect(0, y, W, 2, mix565(a, b, (float)(y - y0) / (y1 - y0))); }
// Words in a box of their own: the room they may use, and who says them.
void adSay(TFT_eSPI& t, const char* s, int x0, int y0, int bw, int tx, int ty, int cap = 13) {
    char b[96]; snprintf(b, sizeof b, "%s", s); for (char* p = b; *p; p++) if (*p == '|') *p = '\n';
    if (slim()) { cap = cap * 8 / 10; bw += SX(30); x0 -= SX(15); if (x0 < 4) x0 = 4; if (x0 + bw > W - 4) x0 = W - 4 - bw; }
    char w[96]; const char* ln[6]; int n = 0, ww = 0; uint8_t code = sf(F_ROUND, cap);
    for (;; code--) {
        snprintf(w, sizeof w, "%s", b); n = wrapPx(w, code, bw - 12, ln, 6); ww = 0;
        for (int i = 0; i < n; i++) { const int q = sfW(ln[i], code); if (q > ww) ww = q; }
        if (ww <= bw - 12 || ((code - 16) & 7) == 0) break;
    }
    const int lh = sfLine(code) + 1, h = n * lh + SY(9), x = x0 + (bw - ww - 14) / 2; ww += 14;
    int px = tx < x + 12 ? x + 12 : tx > x + ww - 12 ? x + ww - 12 : tx, py = y0 + h / 2;
    if (ty > y0 + h) py = y0 + h - 2; else if (ty < y0) py = y0 + 2; else px = tx < x ? x + 2 : x + ww - 2;
    const float d = sqrtf((float)((tx - px) * (tx - px) + (ty - py) * (ty - py))) + 0.01f, r = fminf(1.0f, SY(16) / d);
    const int ex = px + (int)((tx - px) * r), ey = py + (int)((ty - py) * r);
    const bool side = py == y0 + h / 2;
    t.fillRoundRect(x - 1, y0 - 1, ww + 2, h + 2, 5, C_INK); t.fillRoundRect(x, y0, ww, h, 5, C_WHITE);
    if (side) t.fillTriangle(px, py - 5, px, py + 5, ex, ey, C_WHITE); else t.fillTriangle(px - 6, py, px + 6, py, ex, ey, C_WHITE);
    coverText(x, y0, ww, h);
    for (int i = 0; i < n; i++) ftC(t, x + ww / 2, y0 + SY(5) + i * lh, ln[i], C_INK, code);
}
// A solid strip with one line on it: what a caption needs to be read.
void plate(TFT_eSPI& t, int y, int h, const char* s, uint8_t face, int cap, uint16_t c, uint16_t bg) {
    bar(t, 0, y, W, h, bg); coverText(0, y, W, h);
    const uint8_t code = sfFit(face, s, W - 14, cap); ftC(t, W / 2, y + (h - sfCap(code)) / 2, s, c, code);
}
inline int spH() { return std::max((int)SY(17), 13); }
void smallPrint(TFT_eSPI& t, const char* s) { plate(t, H - spH(), spH(), s, F_NEWS, 10, C_TEXT, C_INK); }
// The number, as big as the screen allows, its digits taking turns.
void bigNumber(TFT_eSPI& t, const char* num, int y, int h, uint32_t now) {
    bar(t, 0, y, W, h, rgb(26, 12, 64)); bar(t, 0, y, W, 2, C_YEL); coverText(0, y, W, h);
    const uint8_t code = sfFit(F_SHOUT, num, W - 20, 34); int x = (W - sfW(num, code)) / 2;
    for (int i = 0; num[i]; i++) {
        char ch[2] = { num[i], 0 }; const int b = (int)(fmaxf(0, sinf(now / 170.0f - i * 0.5f)) * 5 * K);
        ftPop(t, x, y + (h - sfCap(code)) / 2 + 2 - b, ch, C_YEL, C_INK, rgb(150, 0, 0), code); x += sfW(ch, code);
    }
}
// A lit product on its own feet, gently turning.
void hero(TFT_eSPI& t, uint8_t ai, int cx, int by, int h, uint32_t now) { adProp(t, ai, cx + (int)(sinf(now / 600.0f) * SX(4)), by, h + (int)(sinf(now / 400.0f) * SY(3)), now); }
// A frog. In a hat, when it used to be somebody.
void frog(TFT_eSPI& t, int cx, int by, int r, bool hat, uint32_t now) {
    const uint16_t g = rgb(70, 190, 70), d = rgb(34, 120, 44);
    for (int s = -1; s <= 1; s += 2) { t.fillEllipse(cx + s * r, by - r / 4, r / 2, r / 4, d); t.fillEllipse(cx + s * r * 8 / 10, by - r / 2, r / 2, r / 2, g); }
    t.fillEllipse(cx, by - r * 7 / 10, r, r * 7 / 10, g); t.fillEllipse(cx, by - r / 2, r * 6 / 10, r * 4 / 10, rgb(200, 235, 150));
    const bool shut = (now / 130) % 23 == 0;
    for (int s = -1; s <= 1; s += 2) { const int ex = cx + s * r / 2, ey = by - r * 14 / 10; t.fillCircle(ex, ey, r / 3, g); if (!shut) { t.fillCircle(ex, ey, r / 4, C_WHITE); t.fillCircle(ex, ey, r / 8 + 1, C_INK); } }
    t.drawFastHLine(cx - r / 2, by - r * 9 / 10, r, d); t.drawFastHLine(cx - r / 2, by - r * 9 / 10 + 1, r, d);
    if (hat) { const int hy = by - r * 16 / 10; t.fillEllipse(cx, hy, r * 8 / 10, r / 6 + 1, rgb(70, 30, 140)); t.fillTriangle(cx - r / 2, hy, cx + r / 2, hy, cx + r / 6, hy - r * 11 / 10, rgb(92, 44, 170)); glint(t, cx, hy - r / 2, r / 8 + 1, C_YEL); }
}
void window(TFT_eSPI& t, int x, int y, int w, int h, uint16_t glass) {
    t.fillRect(x - 3, y - 3, w + 6, h + 6, rgb(230, 220, 200)); t.fillRect(x, y, w, h, glass);
    t.fillRect(x + w / 2 - 1, y, 3, h, rgb(230, 220, 200)); t.fillRect(x, y + h / 2 - 1, w, 3, rgb(230, 220, 200));
}
void tableTop(TFT_eSPI& t, int x, int y, int w) { t.fillRect(x, y, w, SY(9), rgb(170, 110, 60)); t.drawFastHLine(x, y, w, rgb(225, 170, 110)); t.fillRect(x + SX(6), y + SY(9), SX(7), H - y, rgb(120, 74, 38)); t.fillRect(x + w - SX(13), y + SY(9), SX(7), H - y, rgb(120, 74, 38)); }
void burstDust(TFT_eSPI& t, int cx, int cy, float k, int n, uint16_t c) {
    for (int i = 0; i < n; i++) { const float a = unit(i * 13 + 5) * 6.28f, r = k * SY(20 + (i * 17) % 50); t.fillCircle(cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r * 0.6f), 1 + (int)((1 - k) * SY(9)), c); }
}
void glitterOver(TFT_eSPI& t, int x, int y, int w, int h, int n, uint32_t now) {
    static const uint16_t C[4] = { C_PINK, C_CYAN, C_YEL, C_WHITE };
    for (int i = 0; i < n; i++) { const uint32_t q = hash32(i * 977 + now / 240); t.fillRect(x + (int)(q % (uint32_t)w), y + (int)((q >> 9) % (uint32_t)h), 1 + TS, 1 + TS, C[(q >> 20) & 3]); }
}
// A gag that stands behind Squachy: somebody else's voice, from a machine.
void van(TFT_eSPI& t, int x, int by, int w, uint32_t now) {
    const int h = w * 5 / 10; t.fillRoundRect(x, by - h, w, h - SY(6), 5, rgb(214, 214, 220)); t.fillRect(x + w * 7 / 10, by - h + SY(6), w * 2 / 10, h * 4 / 10, rgb(60, 80, 110));
    t.fillRect(x, by - h / 2, w, 3, rgb(60, 90, 170)); for (int i = 0; i < 2; i++) { t.fillCircle(x + w * (2 + i * 6) / 10, by - SY(5), SY(9), C_INK); t.fillCircle(x + w * (2 + i * 6) / 10, by - SY(5), SY(4), rgb(150, 150, 160)); }
    plainC(t, F_NEWS, x + w * 35 / 100, by - h + SY(8), "FLOWERS", w * 6 / 10, 11, C_INK);
    const int dx = x + w * 3 / 10, dy = by - h - SY(10), r = SY(14), q = (int)(cosf(now / 500.0f) * r);
    t.fillRect(dx - 1, dy, 3, SY(12), rgb(120, 120, 130)); t.fillEllipse(dx, dy, abs(q) + 3, r, rgb(190, 190, 205)); t.fillEllipse(dx, dy, abs(q) * 6 / 10 + 2, r * 6 / 10, rgb(140, 140, 160)); t.fillCircle(dx + q / 2, dy, 2, C_RED);
}

// ---- what every infomercial says, and no other one does ----
struct InfoSay { const char* before; const char* after; const char* f[3]; const char* free; const char* who[2]; };
const InfoSay INFO_SAY[] = {
    { "OVERHEARD", "OVER-FOILED", { "100% FOIL", "0% HEAD INCLUDED", "DISHWASHER: NO" }, "FREE HAT FOR YOUR ROUTER", { "GARY, 1 BAR", "LINDA, 0 BARS" } },
    { "NOTHING", "NOTHING, BUT FANCY", { "12 EASY LESSONS", "11 ARE ABOUT HATS", "ONE IS A DOOR" }, "FREE WAND (A STICK)", { "TODD, EX-FROG", "DENISE, NEWT" } },
    { "BRAIN BREATH", "MINTY BRAINS", { "GENTLE ON GUMS", "IF YOU HAVE GUMS", "BRAIN FLAVOR" }, "FREE JAW", { "RAY, ALL JAW", "JUNE, FRESH" } },
    { "HEAVY", "NOT HEAVY", { "OCEAN VIEWS*", "*NO OCEAN", "PETS FLOAT FREE" }, "FREE PARKING. NO ROAD.", { "PHIL, DRIFTING", "CAROL, HIGHER" } },
    { "SHORT", "SHORT, BUT HIGHER", { "12 RUNGS", "10 OF THEM REAL", "GOES UP. ONLY UP." }, "FREE BANDAGES", { "STEVE, UP THERE", "BETH, LANDED" } },
    { "ROBBED", "ROBBED, BUT SHINY", { "ONE JAR IS FOREVER", "NOT A FIGURE OF SPEECH", "ASK MY CARPET" }, "FREE VACUUM (FULL)", { "MARGE, SHINY", "DALE, SHINIER" } },
    { "MOO", "AWOO", { "6 TAPES", "ALL THE SAME HOWL", "NEIGHBORS LEARN TOO" }, "FREE EARPLUGS, FOR THEM", { "WALT, TENOR", "ROXY, LOUD" } },
    { "0 MOTHS", "1 MOTH. HUGE.", { "60 WATTS", "ONE LARGE MOTH", "HE TAKES THE COUCH" }, "FREE EXTENSION CORD", { "IRENE, LIT", "HANK, ALSO LIT" } },
    { "POTATO", "BIGGER POTATO", { "9,000 CARATS", "1 OWNER. 0 QUESTIONS.", "DOES NOT COMPUTE" }, "FREE FORKLIFT (RENTAL)", { "EARL, RICH*", "FRAN, PINNED" } },
};
inline int infoI(uint8_t ai) { return ai > 7 ? 8 : ai; }

// The room each infomercial opens in, and comes back to a week later.
void infoSet(TFT_eSPI& t, uint8_t ai, uint32_t now, bool later) {
    const int fl = SY(196);
    switch (ai) {
    case 0: t.fillRect(0, 0, W, fl, rgb(236, 206, 130)); for (int x = 0; x < W; x += SX(20)) t.drawFastVLine(x, 0, fl, rgb(214, 178, 100));
        t.fillRect(0, fl, W, H - fl, rgb(150, 96, 56)); window(t, SX(190), SY(28), SX(118), SY(86), rgb(140, 200, 240));
        if (clipOn(t, SX(190), SY(28), SX(118), SY(86))) { t.fillRect(SX(190), SY(98), SX(118), SY(16), rgb(110, 110, 120)); van(t, SX(212), SY(110), SX(84), now); clipOff(t); }
        t.fillRect(SX(190) + SX(118) / 2 - 1, SY(28), 3, SY(86), rgb(230, 220, 200)); break;
    case 1: t.fillRect(0, 0, W, H, rgb(200, 110, 120)); for (int x = 0; x < W; x += SX(16)) t.fillRect(x, 0, SX(8), fl, rgb(224, 140, 140)); t.fillRect(0, fl, W, H - fl, rgb(130, 84, 46)); break;
    case 2: wash(t, 0, fl, rgb(150, 96, 150), rgb(190, 130, 150)); for (int i = 0; i < 7; i++) t.fillCircle(SX(20 + i * 46), SY(26) + (i & 1) * SY(8), 3 * TS, rgb(255, 220, 120)); t.fillRect(0, fl, W, H - fl, rgb(60, 30, 34)); break;
    case 3: t.fillRect(0, 0, W, fl, rgb(170, 210, 200)); t.fillRect(0, fl, W, H - fl, rgb(140, 100, 70));
        bar(t, SX(196), SY(10), SX(118), SY(48), rgb(20, 30, 26)); t.drawRect(SX(196), SY(10), SX(118), SY(48), C_YEL); break;
    case 4: t.fillRect(0, 0, W, fl, rgb(200, 180, 220)); t.fillRect(0, fl, W, H - fl, rgb(110, 80, 60)); t.fillRect(SX(200), SY(52), SX(120), SY(8), rgb(130, 84, 46)); t.fillRect(SX(214), SY(60), SX(6), SY(12), rgb(90, 56, 30)); break;
    case 5: t.fillRect(0, 0, W, fl, rgb(120, 170, 160)); t.fillRect(0, fl, W, H - fl, rgb(90, 60, 80)); window(t, SX(18), SY(20), SX(70), SY(56), rgb(20, 24, 60)); t.fillRoundRect(SX(20), SY(140), SX(110), SY(62), 8, rgb(180, 80, 70)); break;
    case 6: wash(t, 0, H, rgb(90, 100, 180), rgb(160, 150, 210)); t.fillCircle(SX(60), SY(44), SY(26), rgb(250, 245, 210));
        t.fillRect(SX(196), SY(56), SX(124), H - SY(56), rgb(190, 120, 110)); t.fillTriangle(SX(184), SY(56), SX(324), SY(56), SX(254), SY(20), rgb(70, 36, 44));
        for (int i = 0; i < 4; i++) { const bool lit = later || now % 100000 >= 0; window(t, SX(210 + (i & 1) * 52), SY(72 + (i / 2) * 56), SX(34), SY(34), lit ? rgb(255, 220, 120) : rgb(20, 20, 40)); }
        t.fillRect(0, SY(206), W, H - SY(206), rgb(80, 140, 90)); break;
    case 7: wash(t, 0, H, rgb(70, 80, 150), rgb(130, 120, 180)); t.fillRect(SX(196), SY(40), SX(124), H - SY(40), rgb(120, 110, 90)); for (int y = SY(48); y < SY(196); y += SY(10)) t.drawFastHLine(SX(196), y, SX(124), rgb(90, 82, 66));
        t.fillRect(0, fl, W, H - fl, rgb(110, 78, 50)); for (int x = 0; x < W; x += SX(26)) t.drawFastVLine(x, fl, H - fl, rgb(70, 48, 30));
        if (later) { for (int r = 5; r > 0; r--) t.fillCircle(SX(214), SY(66), SY(8 + r * 9), mix565(rgb(110, 100, 170), rgb(255, 230, 130), 0.75f - r * 0.12f)); }
        t.fillRect(SX(206), SY(56), SX(16), SY(22), later ? C_YEL : rgb(60, 60, 70)); break;
    default: wash(t, 0, H, rgb(60, 30, 80), rgb(200, 90, 90)); t.fillRect(0, fl, W, H - fl, rgb(70, 110, 60)); t.fillCircle(SX(270), SY(150), SY(24), rgb(255, 210, 120)); break;
    }
    if (ai != 6 && ai != 7 && ai <= 7) t.drawFastHLine(0, fl, W, C_INK);
}
// 1. His problem, in black and white, where it happens to him.
void infoProblem(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt, float k) {
    infoSet(t, ai, now, false);
    const int feet = SY(204); const float z = az(2.2f); const bool b = k > 0.48f;
    switch (ai) {
    case 0: {
        squachy(t, wear(O_PLAIN), SX(76), feet, now, z, false, VP::NONE);
        for (int i = 0; i < 3; i++) t.fillCircle(SX(118 + i * 9), SY(58 - i * 8), 2 + i * 2, C_WHITE);
        t.fillEllipse(SX(158), SY(26), SX(34), SY(18), C_WHITE); coverText(SX(124), SY(8), SX(68), SY(36)); plainC(t, F_ROUND, SX(158), SY(20), b ? "TACOS?" : "TACOS.", SX(58), 13, C_INK);
        adSay(t, b ? "HE DID IT|AGAIN." : "HE'S THINKING|ABOUT TACOS.", SX(172), SY(126), SX(144), SX(236), SY(92)); break; }
    case 1: {
        squachy(t, wear(O_PLAIN), SX(90), feet, now, z, true, b ? VP::SAD : VP::CHEER);
        tableTop(t, SX(170), SY(160), SX(136)); const int hx = SX(238), hy = SY(160);
        t.fillRect(hx - SX(20), hy - SY(34), SX(40), SY(34), C_INK); t.fillRect(hx - SX(20), hy - SY(14), SX(40), SY(5), C_RED); t.fillRect(hx - SX(30), hy - SY(37), SX(60), SY(5), C_INK);
        const float up = out3(prog(tt, 1500, 2300));
        if (up > 0) { const int top = hy - SY(38) - (int)(up * SY(50)); for (int y = hy - SY(38); y > top; y -= 2) t.fillRect(hx - 2 + (int)(sinf(y / 7.0f) * 4), y, 4 * TS, 2, rgb(220, 220, 230)); t.fillRect(hx - SX(7), top - SY(16), SX(14), SY(16), rgb(230, 230, 240)); t.fillRect(hx - SX(4), top - SY(24), SX(8), SY(8), rgb(150, 150, 165)); }
        adSay(t, b ? "IT'S A CABLE.|CHARGE-ONLY." : "BEHOLD.|A RABBIT.", SX(160), SY(12), SX(154), SX(116), SY(74)); break; }
    case 2: {
        squachy(t, wear(O_SHAMBLER), SX(70), feet, now, az(2.0f), b, VP::NONE); squachy(t, wear(O_UNICORN), SX(254), feet, now + 300, az(2.0f), !b, b ? VP::COVER : VP::NONE);
        tableTop(t, SX(108), SY(166), SX(104)); t.fillRect(SX(157), SY(146), SX(6), SY(20), C_WHITE); t.fillTriangle(SX(157), SY(146), SX(163), SY(146), SX(160), SY(136) - (int)(sinf(now / 70.0f) * 2), C_YEL);
        t.fillEllipse(SX(130), SY(163), SX(12), SY(6), rgb(255, 140, 170)); t.fillEllipse(SX(190), SY(164), SX(14), SY(3), C_WHITE);
        adSay(t, b ? "IT'S A LOBE." : "YOU HAVE A|LITTLE...", b ? SX(84) : SX(92), SY(10), SX(140), b ? SX(92) : SX(232), SY(76)); break; }
    case 3: {
        int n = tt < 700 ? 0 : (int)((tt - 700) / 900) + 1; if (n > 4) n = 4;
        squachy(t, wear(O_PLAIN), SX(84), feet, now, z, true, n > 1 ? VP::COVER : VP::STARTLED);
        tableTop(t, SX(180), SY(150), SX(128));
        for (int i = 0; i < 4; i++) {   // the mug, the toast, the board, the other board
            const uint32_t a = 700 + i * 900; const float f = prog(tt, a - 420, a); const int x = SX(194 + i * 30), y = SY(140) + (int)(f * f * SY(74));
            if (i == 0) { t.fillRect(x - SX(7), y - SY(8), SX(14), SY(16), C_WHITE); t.drawCircle(x + SX(9), y, SY(4), C_WHITE); }
            else if (i == 1) { t.fillRoundRect(x - SX(9), y - SY(7), SX(18), SY(14), 3, rgb(210, 150, 80)); t.fillRect(x - SX(6), y + SY(4), SX(12), 3, C_YEL); }
            else { t.fillRect(x - SX(12), y - SY(8), SX(24), SY(16), C_YEL); t.fillRect(x - SX(9), y - SY(6), SX(18), SY(12), C_INK); }
            if (f >= 1 && tt < a + 300) burstDust(t, x, SY(212), prog(tt, a, a + 300), 6, C_WHITE);
        }
        char sc[12]; snprintf(sc, sizeof sc, "%d", 43 + n); plainC(t, F_NEWS, SX(228), SY(15), "GRAVITY", SX(56), 11, C_WHITE); plainC(t, F_NEWS, SX(286), SY(15), "YOU", SX(50), 11, C_WHITE);
        plainC(t, F_ARCADE, SX(228), SY(34), sc, SX(50), 16, C_WHITE); plainC(t, F_ARCADE, SX(286), SY(34), "0", SX(50), 16, C_WHITE);
        if (b) adSay(t, "NOT THE|GOOD BOARD.", SX(130), SY(76), SX(150), SX(112), SY(96)); break; }
    case 4: {
        const float fall = prog(tt, 2300, 3000); const int bx = SX(150);
        t.fillRoundRect(SX(240), SY(20), SX(30), SY(32), 6, rgb(200, 90, 60)); t.fillRect(SX(238), SY(16), SX(34), SY(7), rgb(150, 60, 40)); plainC(t, F_NEWS, SX(255), SY(32), "COOKIES", SX(44), 9, C_WHITE);
        static const char* const L[3] = { "CABLES", "MORE CABLES", "ONE BOARD" };
        for (int i = 0; i < 3; i++) { const int y = SY(206) - i * SY(28) + (int)(fall * fall * i * SY(28)), x = bx + (int)(sinf(now / 160.0f) * i * 2 * (1 - fall)) + (int)(fall * (i - 1) * SX(66)); bar(t, x - SX(42), y - SY(27), SX(84), SY(27), rgb(190, 140, 84)); t.drawRect(x - SX(42), y - SY(27), SX(84), SY(27), rgb(110, 74, 40)); plainC(t, F_NEWS, x, y - SY(18), L[i], SX(74), 11, C_INK); }
        if (fall < 1) squachy(t, wear(O_PLAIN), bx + (int)(sinf(now / 160.0f) * 6 * (1 - fall)), SY(122) + (int)(fall * fall * SY(150)), now, az(1.25f), true, fall > 0 ? VP::STARTLED : VP::HANDS_UP);
        else { burstDust(t, bx, SY(196), prog(tt, 3000, 3700), 14, C_WHITE); adSay(t, "I'M FINE.", SX(24), SY(110), SX(130), bx - SX(30), SY(190)); }
        if (fall <= 0) adSay(t, "ALMOST...", SX(8), SY(16), SX(104), bx - SX(12), SY(62)); break; }
    case 5: {
        const int bx = SX(330) - (int)(prog(tt, 200, 4500) * SX(240));
        squachy(t, wear(O_PLAIN), SX(76), feet, now, az(2.0f), !b, VP::POINT);
        const int gx = std::max((int)SX(206), bx); squachy(t, wear(O_STRIPES), gx, feet, now, az(2.0f), b, VP::NONE);
        t.fillRect(gx - SX(30), SY(130), SX(60), SY(42), C_INK); t.fillRect(gx - SX(25), SY(134), SX(50), SY(32), rgb(90, 120, 130)); t.drawLine(gx, SY(130), gx - SX(14), SY(112), C_INK); t.drawLine(gx, SY(130), gx + SX(14), SY(112), C_INK);
        adSay(t, b ? "...FAIR|WARNING." : "STOP. OR I'LL|SAY STOP AGAIN.", b ? SX(130) : SX(96), SY(10), SX(160), b ? gx : SX(100), SY(78)); break; }
    case 6: {
        squachy(t, wear(O_PLAIN), SX(94), feet, now, z, true, VP::HOWL);
        const float bt = prog(tt, 2500, 3100); if (bt > 0 && bt < 1) { const int x = SX(236) - (int)(bt * SX(130)), y = SY(84) - (int)(sinf(bt * 3.1f) * SY(30)) + (int)(bt * SY(20)); t.fillRect(x, y, SX(9), SY(18), rgb(150, 100, 60)); t.fillRect(x - SX(8), y + SY(12), SX(17), SY(7), rgb(150, 100, 60)); }
        if (bt >= 1 && tt < 3500) starburst(t, SX(104), SY(96), SY(20), 8, C_WHITE, 0);
        adSay(t, tt < 2500 ? "MOOOO?" : "I SAID MOO.", SX(112), SY(14), SX(110), SX(104), SY(70)); break; }
    case 7: {
        squachy(t, wear(O_PLAIN), SX(90), feet, now, z, true, VP::LOOK_AROUND);
        bar(t, SX(240), SY(64), SX(74), SY(48), C_WHITE); plainC(t, F_NEWS, SX(277), SY(69), "MOTHS TODAY", SX(68), 11, C_INK); plainC(t, F_BLOCK, SX(277), SY(88), "0", SX(60), 17, C_INK);
        const int tx = W + SX(20) - (int)(prog(tt, 900, 4300) * (W + SX(60))), ty = SY(214) - abs((int)(sinf(now / 260.0f) * SY(12))); for (int i = 0; i < 5; i++) t.drawCircle(tx + (i % 3) * 2 - 2, ty - (i / 2) * 2, SY(9) - i, rgb(190, 150, 90));
        adSay(t, b ? "DAY 412." : "ANY MINUTE|NOW.", SX(110), SY(14), SX(120), SX(108), SY(72)); break; }
    default: {
        squachy(t, wear(O_PLAIN), SX(78), feet, now, az(2.0f), b, VP::NONE); squachy(t, wear(O_UNICORN), SX(248), feet, now + 200, az(2.0f), !b, VP::STARTLED);
        const int x = SX(163), y = SY(150); t.fillRect(x - SX(18), y - SY(24), SX(36), SY(22), rgb(120, 20, 50)); t.fillRect(x - SX(18), y, SX(36), SY(18), rgb(160, 30, 70)); t.fillEllipse(x, y - SY(4), SX(12), SY(9), rgb(190, 146, 84)); t.fillRect(x - 3, y - SY(7), 2, 2, rgb(110, 76, 40)); t.fillRect(x + 4, y - SY(2), 2, 2, rgb(110, 76, 40));
        adSay(t, b ? "IT'S A NICE|POTATO." : "IS THAT|A POTATO?", SX(92), SY(10), SX(140), b ? SX(96) : SX(232), SY(76)); break; }
    }
    s_greyX0 = 0; s_greyX1 = W;
    plate(t, H - SY(30), SY(30), k > 0.78f ? "THERE HAS TO BE A BETTER WAY!" : ad.b, F_SHOUT, 17, C_WHITE, C_INK);
}
// 2. The same man, split down the middle, with something to say on each side.
void infoBefore(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    const InfoSay& S = INFO_SAY[infoI(ai)]; const float k = out3(prog(tt, 700, 1300)); const int split = W - (int)(k * W / 2), ride = split - W / 2;
    drawBg(t, ad.bg, eng, now, 0, H);
    if (clipOn(t, 0, 0, split, H)) { infoSet(t, ai, now, false); clipOff(t); coverText(split, 0, W - split, H); } else t.fillRect(0, 0, split, H, rgb(60, 60, 70));
    const int feet = H - SY(38); const float z = az(2.35f);
    squachy(t, wear(O_PLAIN), split / 2, feet, now, z, false, VP::SAD); s_greyX0 = 0; s_greyX1 = split;
    if (split < W) { squachy(t, wear(ad.outfit), W * 3 / 4 + ride, feet, now, z, true, VP::CHEER); adProp(t, ai, W - SX(24) + ride, feet + SY(4), SY(44), now); }
    bar(t, split - 2, 0, 4, H, C_WHITE);
    bar(t, 0, 0, split - 2, SY(28), C_INK); plainC(t, F_SHOUT, split / 2, SY(7), "BEFORE", W / 2 - 12, 19, C_TEXT);
    bar(t, 0, H - SY(32), split - 2, SY(32), C_INK); plainC(t, F_SHOUT, split / 2, H - SY(25), S.before, W / 2 - 12, 18, C_WHITE);
    if (k >= 1) { bar(t, split + 2, 0, W / 2, SY(28), C_RED); plainC(t, F_SHOUT, W * 3 / 4, SY(7), "AFTER", W / 2 - 12, 19, C_YEL); bar(t, split + 2, H - SY(32), W / 2, SY(32), C_RED); plainC(t, F_SHOUT, W * 3 / 4, H - SY(25), S.after, W / 2 - 12, 18, C_WHITE); }
}
// 3. The pitch: him, it, and three things about it you can read.
void infoPitch(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt, uint32_t ms) {
    const InfoSay& S = INFO_SAY[infoI(ai)]; const AdStyle& st = AD_STYLE[ai];
    drawBg(t, ad.bg, eng, now, 0, H);
    const int px = SX(236), top = SY(118);
    beam(t, px - SX(30), 0, px, top, SX(10), SX(92), tone(st.accent, -0.6f)); pedestal(t, px, top, SX(78), SY(14), rgb(150, 150, 178)); hero(t, ai, px, top, SY(68), now);
    const float z = az(2.05f) * (1.0f + 0.12f * ease(prog(tt, 400, 2200)));
    squachy(t, wear(ad.outfit), SX(70), H - SY(20), now, z, true, VP::POINT);
    bar(t, 0, 0, W, SY(36), C_INK); bar(t, 0, SY(36), W, 2, st.accent); brandTitle(t, ai, W / 2, SY(7), W - 12, 23, C_WHITE, C_BLACK, tone(st.accent, -0.3f));
    for (int i = 0; i < 3; i++) {
        const float q = out3(prog(tt, 700 + i * 1100, 1000 + i * 1100)); if (q <= 0) continue;
        const int w = SX(182), x = W - (int)(w * q), y = SY(140) + i * SY(24), h = SY(22);
        bar(t, x, y, w, h, i == 2 ? C_RED : rgb(20, 18, 60)); bar(t, x, y, 4, h, st.accent); coverText(x, y, w, h);
        const uint8_t code = sfFit(F_NEWS, S.f[i], w - 18, 16); ft(t, x + 11, y + (h - sfCap(code)) / 2, S.f[i], C_WHITE, code);
    }
    smallPrint(t, ad.legal);
}
// 4. BUT WAIT gets a card of its own, and shows you.
void infoWait(TFT_eSPI& t, const DetectionEngine& eng, uint8_t ai, const Ad& ad, uint32_t now, uint32_t tt) {
    const AdStyle& st = AD_STYLE[ai]; (void)eng;
    rays(t, W / 2, SY(140), tone(st.accent, -0.62f), tone(st.accent, -0.78f), now / 1500.0f);
    const int jx = tt < 420 ? (int)(hash32(now / 40) % 7) - 3 : 0;
    if (tt < 1300) { bigC(t, F_SHOUT, W / 2 + jx, SY(58), "BUT", W - 30, 44, C_YEL, C_INK, rgb(200, 0, 0), 4); if (tt > 450) bigC(t, F_SHOUT, W / 2, SY(118), "WAIT!", W - 30, 56, C_YEL, C_INK, rgb(200, 0, 0), 4); return; }
    const int cx = W / 2, cy = SY(118); const float pop = out3(prog(tt, 1300, 1600));
    switch (ai) {
    case 0: t.fillTriangle(cx - SX(70), cy, cx + SX(70), cy, cx, cy + SY(74), rgb(170, 176, 190)); t.fillTriangle(cx - SX(70), cy, cx - SX(20), cy, cx, cy + SY(74), rgb(214, 220, 232)); t.fillEllipse(cx, cy, SX(70), SY(12), C_WHITE);
        for (int i = 0; i < 16; i++) t.drawCircle(cx - SX(52) + (int)(unit(i) * SX(104)), cy - 3 + (int)(sinf(now / 300.0f + i) * 3), 3 * TS, i % 3 ? rgb(230, 160, 70) : C_PINK);
        for (int d = 0; d < 4; d++) t.drawLine(cx + SX(26) + d, cy, cx + SX(66) + d, cy - SY(46), rgb(200, 200, 215)); break;
    case 1: frog(t, cx, cy + SY(64), SY(46), true, now); break;
    case 2: { const int o = (int)(fabsf(sinf(now / 90.0f)) * SY(14)); for (int s = 0; s < 2; s++) { const int y = s ? cy + SY(18) + o : cy - SY(26) - o; t.fillRoundRect(cx - SX(62), y, SX(124), SY(36), 10, rgb(232, 100, 130)); for (int i = 0; i < 7; i++) t.fillRoundRect(cx - SX(55) + i * SX(16), s ? y - SY(8) : y + SY(22), SX(14), SY(22), 3, rgb(250, 250, 236)); } break; }
    case 3: t.fillCircle(cx, cy + SY(18), SY(50), C_WHITE); t.fillCircle(cx, cy + SY(18), SY(45), rgb(24, 26, 50)); { const float a = 2.5f + sinf(now / 60.0f) * 0.04f; for (int d = -1; d <= 1; d++) t.drawLine(cx + d, cy + SY(18), cx + d + (int)(cosf(a) * SY(38)), cy + SY(18) + (int)(sinf(a) * SY(38)), C_RED); } plainC(t, F_BLOCK, cx, cy + SY(30), "AIR", SX(70), 15, C_WHITE); break;
    case 4: adProp(t, ai, cx - SX(46), cy + SY(66), SY(100), now); adProp(t, ai, cx + SX(34), cy + SY(66), SY(26), now); t.drawCircle(cx + SX(34), cy + SY(52), SY(26), C_YEL); break;
    case 5: t.fillRect(cx - SX(84), cy, SX(8), SY(70), rgb(130, 84, 46)); t.fillRect(cx - SX(80), cy + SY(26), SX(160), SY(34), rgb(90, 120, 220)); t.fillRoundRect(cx - SX(74), cy + SY(12), SX(40), SY(18), 6, C_WHITE); glitterOver(t, cx - SX(80), cy + SY(4), SX(160), SY(58), 90, now); break;
    case 6: for (int i = 0; i < 3; i++) squachy(t, wear(O_WOLF), cx + (i - 1) * SX(86), cy + SY(74), now + i * 270, az(1.35f), true, VP::HOWL); break;
    case 7: for (int i = 0; i < 3; i++) Pet::drawCameo(t, (uint8_t)Squachy::PetId::MOTHMAN, cx + (i - 1) * SX(84), cy + SY(72) - (int)(fabsf(sinf(now / 260.0f + i)) * SY(8)), (int)(2 * K + 0.5f), now + i * 200, false, !petEarned((uint8_t)Squachy::PetId::MOTHMAN)); break;
    default: adProp(t, ai, cx - SX(38), cy + SY(66), SY(90), now); bar(t, cx + SX(30), cy, SX(46), SY(60), C_WHITE); plainC(t, F_BLOCK, cx + SX(53), cy + SY(8), "OFF", SX(40), 12, C_INK); plainC(t, F_BLOCK, cx + SX(53), cy + SY(38), "OFF", SX(40), 12, C_RED); break;
    }
    bigC(t, F_SHOUT, W / 2, SY(20) - (int)((1 - pop) * SY(40)), AD_OWN[ai].more, W - 20, 38, C_WHITE, C_INK, rgb(200, 0, 0), 3);
    plate(t, H - SY(30), SY(30), "ALL OF THIS IS TRUE.*", F_NEWS, 15, C_YEL, C_INK); (void)ad;
}
// 5. The price falls down the stairs.
void infoPrice(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    const InfoSay& S = INFO_SAY[infoI(ai)]; const AdStyle& st = AD_STYLE[ai]; ribs(t, 0, H, ad.pal, now);
    char p0[24], p1[24]; piece(ad.a, 0, p0, sizeof p0); piece(ad.a, 1, p1, sizeof p1);
    pedestal(t, SX(62), SY(170), SX(90), SY(16), rgb(150, 150, 178)); hero(t, ai, SX(62), SY(170), SY(96), now);
    const int x0 = SX(118), rw = W - x0 - 6, cx = x0 + rw / 2;
    plainC(t, F_NEWS, cx, SY(14), "YOU MIGHT EXPECT TO PAY", rw, 14, C_WHITE);
    const uint8_t oc = sfFit(F_SHOUT, p0, rw - 20, 26); ftC(t, cx, SY(36), p0, C_TEXT, oc);
    const float sk = prog(tt, 700, 1000); if (sk > 0) for (int d = -2; d <= 2; d++) t.drawLine(cx - sfW(p0, oc) / 2 - 6, SY(36) + sfCap(oc) + d, cx - sfW(p0, oc) / 2 - 6 + (int)((sfW(p0, oc) + 12) * sk), SY(36) + d, C_RED);
    if (tt > 1000) {
        char q[24]; snprintf(q, sizeof q, "%s", p1); const bool done = tt > 1900;
        if (!done) for (int i = 1; q[i]; i++) if (q[i] >= '0' && q[i] <= '9') q[i] = (char)('0' + hash32(now / 50 * 7 + i) % 10);
        if (done) starburst(t, cx, SY(118), SY(50) + (int)(sinf(now / 120.0f) * SY(3)), 16, C_RED, now / 1400.0f); else bar(t, x0, SY(91), rw, SY(54), C_INK);
        const uint8_t nc = sfFit(F_SHOUT, q, rw - 8, 42); ftLoud(t, cx - sfW(q, nc) / 2, SY(118) - sfCap(nc) / 2, q, done ? C_YEL : C_WHITE, C_INK, rgb(150, 0, 0), nc, 3);
    }
    if (tt > 2500) { const float q = out3(prog(tt, 2500, 2800)); bar(t, W - (int)(q * (W - x0 + 4)), SY(172), W, SY(28), st.accent); if (q >= 1) plainC(t, F_NEWS, cx, SY(179), S.free, rw - 4, 15, C_INK); }
    plate(t, H - SY(30), SY(30), tt < 2500 ? "PLUS SHIPPING. PLUS HANDLING. PLUS PLUS." : "IF YOU CALL BEFORE YOU THINK ABOUT IT.", F_NEWS, 15, C_WHITE, rgb(150, 0, 0));
}
// 6. Real customers*, one at a time, at home.
void infoPeople(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt, uint32_t ms) {
    const InfoSay& S = INFO_SAY[infoI(ai)]; static const uint16_t RM[3][2] = { { rgb(170, 120, 60), rgb(110, 70, 40) }, { rgb(60, 130, 130), rgb(30, 70, 80) }, { rgb(140, 70, 120), rgb(80, 36, 70) } };
    const int8_t cast[2] = { (int8_t)((ai & 1) ? O_SHARK : O_CAPTAIN), (int8_t)((ai & 2) ? O_PLUMBER : O_WOLF) };
    const int on = std::min(2, (int)(tt * 3 / ms)), y0 = SY(86), y1 = H - SY(20), pw = W / 3;
    t.fillRect(0, 0, W, H, C_INK);
    for (int i = 0; i < 3; i++) {
        const int x = i * pw + 2, w = pw - 4, cx = x + w / 2; if (!clipOn(t, x, y0, w, y1 - y0)) continue;
        t.fillRect(x, y0, w, y1 - y0, RM[i][0]); for (int q = x; q < x + w; q += SX(10)) t.fillRect(q, y0, SX(5), SY(110), tone(RM[i][0], -0.12f)); t.fillRect(x, SY(196), w, H, RM[i][1]);
        if (i < 2) squachy(t, wear(cast[i]), cx, y1 - SY(20), now + i * 300, 1.55f * (slim() ? 0.8f : 1.0f), on == i, on == i ? VP::CHEER : VP::NONE); else spokespet(t, ai, cx, y1 - SY(20), (int)(2 * K + 0.5f), now, on == 2);
        clipOff(t);
        bar(t, x, y1 - SY(20), w, SY(20), i == on ? C_YEL : rgb(40, 40, 70)); plainC(t, F_NEWS, cx, y1 - SY(15), i < 2 ? S.who[i] : "SPOKESPET", w - 6, 13, i == on ? C_INK : C_TEXT);
        if (i == on) for (int d = 0; d < 3; d++) t.drawRect(x + d, y0 + d, w - 2 * d, y1 - y0 - 2 * d, C_YEL);
    }
    char q[48]; if (on == 2) snprintf(q, sizeof q, "%s", petLine(ai)); else piece(ad.c, on, q, sizeof q);
    plainC(t, F_SHOUT, W / 2, SY(6), "REAL CUSTOMERS*", W - 16, 19, C_YEL);
    adSay(t, q, SX(20), SY(36), W - SX(40), on * pw + pw / 2, SY(120), 17);
    smallPrint(t, "*PAID ACTORS. MOSTLY SQUACHY. PAID IN SNACKS.");
}
// 8. The operators. They are standing by. Look at them.
void infoOperators(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    t.fillRect(0, 0, W, H, rgb(40, 44, 84)); const int phH = SY(50), base = H - phH - spH(), pw = W / 3;
    for (int i = 0; i < 3; i++) {
        const int x = i * pw, cx = x + pw / 2, dy = base - SY(34); const bool ring = ((now / 260) + i) % 5 < 2;
        t.fillRect(x + 2, SY(34), pw - 4, base - SY(34), tone(rgb(70, 80, 140), i == 1 ? 0.06f : -0.06f)); t.fillRect(x + pw - 3, SY(30), 5, base - SY(30), rgb(120, 126, 170));
        const Spk k = { cx, dy + SY(24), az(1.3f) }; bool head = true;
        if (ai == 1) { frog(t, cx, dy + 2, SY(23), i == 1, now + i * 777); head = false; }
        else if (ai == 7) { head = false; if (i == 1) Pet::drawCameo(t, (uint8_t)Squachy::PetId::MOTHMAN, cx, dy + SY(6), (int)(2 * K + 0.5f), now, true, !petEarned((uint8_t)Squachy::PetId::MOTHMAN)); else { t.fillRect(cx - SX(8), dy - SY(40), SX(16), SY(24), C_YEL); t.fillRect(cx - 1, dy - SY(16), 3, SY(16), rgb(90, 90, 100)); } }
        else if (ai == 4 && i == 1) { for (int s = 0; s < 2; s++) t.fillRect(cx - SX(16) + s * SX(28), SY(34), SX(5), base - SY(34), rgb(206, 140, 66)); for (int y = SY(40); y < base; y += SY(16)) t.fillRect(cx - SX(16), y, SX(32), 4, rgb(206, 140, 66)); head = false; }
        else squachy(t, wear(ai == 3 ? O_SPACE : ad.outfit), cx, k.baseY - (ai == 3 ? SY(8) + (int)(sinf(now / 500.0f + i * 2) * SY(8)) : 0), now + i * 340, k.sc, ((now / 900) + i) % 3 != 0, VP::NONE);
        if (head && ai != 3) { const int r = headR(k), my = headMidY(k); for (int d = 0; d < 2 + TS; d++) t.drawCircle(cx, my, r + d, C_INK); t.fillRoundRect(cx - r - SX(4), my - SY(6), SX(8), SY(13), 3, C_RED); t.fillRoundRect(cx + r - SX(4), my - SY(6), SX(8), SY(13), 3, C_RED); }
        t.fillRect(x + 4, dy, pw - 8, base - dy, rgb(150, 104, 64)); t.drawFastHLine(x + 4, dy, pw - 8, rgb(220, 170, 110));
        const int px = cx + (ring ? (int)(hash32(now / 40 + i) % 3) - 1 : 0); t.fillRoundRect(px - SX(17), dy + SY(9), SX(34), SY(16), 4, C_RED); t.fillRoundRect(px - SX(21), dy + SY(5) - (ring ? SY(3) : 0), SX(42), SY(8), 4, tone(C_RED, -0.25f));
        if (ring) for (int s = -1; s <= 1; s += 2) t.drawLine(px + s * SX(25), dy + SY(4), px + s * SX(31), dy - SY(2), C_YEL);
    }
    if (ai == 5) glitterOver(t, 0, SY(36), W, base - SY(36), 90, now);
    plate(t, 0, SY(30), AD_OWN[ai].sub, F_NEWS, 17, C_CYAN, C_INK);
    { bigNumber(t, ad.phone, H - phH - spH(), phH, now); smallPrint(t, tt > 2400 ? "NOT A REAL PHONE NUMBER. WE CHECKED." : ad.legal); }
}
// 10. One week later. In color, for better or worse.
void infoLater(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt, uint32_t ms) {
    if (tt < 1000) { t.fillRect(0, 0, W, H, C_INK); bigC(t, F_SCRIPT, W / 2, SY(104), "One Week Later", W - 30, 30, C_WHITE, C_INK, C_INK, 1); return; }
    const bool b = tt > (ms + 1000) / 2; const int feet = SY(204); const float z = az(2.2f); infoSet(t, ai, now, true);
    switch (ai) {
    case 0: squachy(t, wear(O_PLAIN), SX(76), feet, now, z, false, VP::NONE); { const int cx = SX(120), cy = SY(158); t.fillTriangle(cx - SX(26), cy, cx + SX(26), cy, cx, cy + SY(32), rgb(196, 202, 214)); t.fillEllipse(cx, cy, SX(26), SY(6), C_WHITE); for (int i = 0; i < 6; i++) t.drawCircle(cx - SX(18) + i * SX(7), cy - 1, 2 * TS, C_ORANGE); }
        adSay(t, b ? "HE'S HAPPY.|PACK IT UP." : "HE'S THINKING|ABOUT CEREAL.", SX(tiny() ? 14 : 172), SY(tiny() ? 14 : 126), SX(144), SX(236), SY(92)); break;   // the short screens: clear of the ad's number
    case 1: tableTop(t, SX(170), SY(160), SX(136)); frog(t, SX(92), feet, SY(42), true, now); t.fillRect(SX(218), SY(126), SX(40), SY(34), C_INK); t.fillRect(SX(208), SY(123), SX(60), SY(5), C_INK);
        adSay(t, b ? "WORTH IT." : "RIBBIT.", SX(150), SY(40), SX(150), SX(124), SY(150)); break;
    case 2: squachy(t, wear(O_SHAMBLER), SX(70), feet, now, az(2.0f), !b, VP::NONE); squachy(t, { O_SHAMBLER, O_UNICORN }, SX(254), feet, now + 300, az(2.0f), b, VP::NONE); tableTop(t, SX(108), SY(166), SX(104)); t.fillRect(SX(157), SY(146), SX(6), SY(20), C_WHITE); t.fillTriangle(SX(157), SY(146), SX(163), SY(146), SX(160), SY(136), C_YEL);
        adSay(t, b ? "BRAAAINS." : "YOU LOOK...|FAMILIAR.", b ? SX(100) : SX(84), SY(10), SX(140), b ? SX(232) : SX(92), SY(76)); break;
    case 3: tableTop(t, SX(180), SY(150), SX(128)); squachy(t, wear(O_SPACE), SX(92), feet - SY(14) - (int)(sinf(now / 600.0f) * SY(8)), now, z, true, VP::HANDS_UP); t.fillRect(SX(226), SY(104) + (int)(sinf(now / 500.0f) * SY(8)), SX(14), SY(16), C_WHITE); t.fillRoundRect(SX(270), SY(118) + (int)(sinf(now / 430.0f + 2) * SY(8)), SX(18), SY(14), 3, rgb(210, 150, 80));
        plainC(t, F_NEWS, SX(228), SY(15), "GRAVITY", SX(56), 11, C_WHITE); plainC(t, F_NEWS, SX(286), SY(15), "YOU", SX(50), 11, C_WHITE); plainC(t, F_ARCADE, SX(228), SY(34), "47", SX(50), 16, C_RED); plainC(t, F_ARCADE, SX(286), SY(34), "1", SX(50), 16, C_GRN);
        adSay(t, b ? "HOW DO I|GET DOWN?" : "I WIN!", SX(136), SY(64), SX(140), SX(118), SY(92)); break;
    case 4: { const int lx = SX(150); for (int s = 0; s < 2; s++) t.fillRect(lx - SX(24) + s * SX(42), SY(100), SX(6), H, rgb(206, 140, 66)); for (int y = SY(108); y < H; y += SY(18)) t.fillRect(lx - SX(24), y, SX(48), 5, rgb(180, 116, 50));
        squachy(t, wear(O_TALL), lx, SY(118), now, az(1.35f), true, b ? VP::SAD : VP::CHEER); t.fillRoundRect(SX(186), SY(84), SX(30), SY(32), 6, rgb(200, 90, 60)); t.fillRect(SX(184), SY(80), SX(34), SY(7), rgb(150, 60, 40));
        adSay(t, b ? "IT'S MORE|CABLES." : "GOT IT!", SX(6), SY(12), SX(114), lx - SX(16), SY(50)); break; }
    case 5: squachy(t, wear(O_UNICORN), SX(76), feet, now, az(2.0f), b, VP::CHEER); squachy(t, wear(O_STRIPES), SX(230), feet, now, az(2.0f), !b, VP::SAD); t.fillRect(SX(130), SY(158), SX(60), SY(42), C_INK); t.fillRect(SX(135), SY(162), SX(50), SY(32), rgb(90, 120, 130)); glitterOver(t, 0, 0, W, SY(208), 160, now);
        adSay(t, b ? "NO REFUNDS." : "TAKE IT BACK.|PLEASE.", b ? SX(84) : SX(110), SY(10), SX(150), b ? SX(98) : SX(214), SY(76)); break;
    case 6: squachy(t, wear(O_WOLF), SX(94), feet, now, z, true, VP::HOWL); for (int i = 0; i < 4; i++) plainC(t, F_ROUND, SX(227 + (i & 1) * 52), SY(82 + (i / 2) * 56) - (int)(fabsf(sinf(now / 200.0f + i)) * SY(4)), "MOO", SX(34), 11, C_INK);
        adSay(t, b ? "SO CLOSE,|EVERYBODY." : "AWOOOOO!", SX(110), SY(14), SX(124), SX(106), SY(72)); break;
    case 7: Pet::drawCameo(t, (uint8_t)Squachy::PetId::MOTHMAN, SX(180), feet, (int)(2 * K + 0.5f), now, false, !petEarned((uint8_t)Squachy::PetId::MOTHMAN)); squachy(t, wear(O_MOTH), SX(84), feet, now, z, true, VP::NONE); bar(t, SX(240), SY(64), SX(74), SY(48), C_WHITE); plainC(t, F_NEWS, SX(277), SY(69), "MOTHS TODAY", SX(68), 11, C_INK); plainC(t, F_BLOCK, SX(277), SY(88), "1", SX(60), 17, C_RED);
        adSay(t, b ? "HE HAS THE|WIFI PASSWORD." : "HE WON'T|LEAVE.", SX(100), SY(14), SX(140), SX(106), SY(74)); break;
    default: squachy(t, wear(O_ONE), SX(78), feet, now, az(2.0f), !b, b ? VP::SAD : VP::NONE); squachy(t, wear(O_UNICORN), SX(248), feet, now + 200, az(2.0f), b, VP::NONE); t.fillEllipse(SX(163), SY(208), SX(36), SY(10), C_INK); t.fillEllipse(SX(163), SY(207), SX(30), SY(7), rgb(30, 20, 20));
        adSay(t, b ? "BRING BACK|THE POTATO." : "IT WENT THROUGH|THE FLOOR.", SX(92), SY(10), SX(150), b ? SX(232) : SX(100), SY(76)); break;
    }
    bigC(t, F_NEWS, W / 2, H - std::max((int)SY(14), 13) - SY(15), ad.name, W - 20, 13, C_YEL, C_INK, C_INK, 1); plate(t, H - std::max((int)SY(14), 13), std::max((int)SY(14), 13), "A SQUACHWARE PRODUCT", F_NEWS, 10, C_TEXT, C_INK);
}

// ---- the product spots ----
struct SpotSay { const char* w3; const char* fam; const char* se[3]; const char* t0; const char* t1; };
const SpotSay SPOT_SAY[] = {   // the third word, the three kinds, the side effects, trying it, and what happens
    { "TOO TOO FAST.", "FAST|FASTER|SOUP",    { "SPEED", "MORE SPEED", "ARRIVING YESTERDAY" }, "TASTES LIKE|TUESDAY.", "I'M IN OHIO." },
    { "PAROLE.",       "REGRET|DENIAL|PINE",  { "REGRET", "STRIPES", "A LAWYER NAMED DOUG" }, "MMM. SMELLS|INNOCENT.", "SIR, THAT'S|EVIDENCE." },
    { "TOLD YOU.",     "DARK|DARKER|OFF",     { "BLINKING", "BEING BLINKED AT", "NO REFLECTION, WHICH IS FINE" }, "OH, THESE ARE|COMFY.", "WHO TURNED OFF|EVERYTHING?" },
    { "SNACK UP.",     "RED|BLUE|PLAID",      { "AWARENESS", "LONG COATS", "BENDING CUTLERY" }, "IT'S JUST|A GUMMY.", "WHERE'S THE REST|OF THE ROOM?" },
    { "MOSTLY DOWN.",  "HOT|MILD|BIRD",       { "SAUCE", "FEATHERS", "A VERY SHORT FLIGHT" }, "FINALLY.|LUNCH.", "COME BACK!|I PAID FOR YOU!" },
    { "NO PLAN.",      "LOUD|LOUDER|HR",      { "WIND", "BUGS", "WIND WITH BUGS IN IT" }, "SO WHERE'S|THE BRA-", "FOUND A TREE." },
    { "STOP COUNTING.", "9001|9002|MATH",     { "YELLING", "TALLER HAIR", "STANDING THERE FOR THREE EPISODES" }, "THE READING|IS HUGE!", "IT WAS THE|TOASTER." },
};
// A bucket of wings. The wings are included. So are the wings.
void pBucket(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int bw = h * 62 / 100, top = by - h * 62 / 100, fl = (int)(sinf(now / 110.0f) * h / 12); coverText(cx - h / 2, by - h, h, h + 2);
    for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 3; f++) t.fillTriangle(cx + s * bw * 4 / 10, top + h / 8 + f * h / 12, cx + s * (bw / 2 + h * (28 - f * 6) / 100), top - h / 10 + f * h / 9 - fl, cx + s * bw * 4 / 10, top + h / 4 + f * h / 12, f == 1 ? rgb(214, 224, 240) : C_WHITE);
    for (int i = 0; i < 4; i++) { const int x = cx - bw * 36 / 100 + i * bw * 24 / 100, y = top - h / 14 - (i & 1) * h / 12; t.fillRect(x - h / 40, y - h / 6, h / 18 + 1, h / 6, rgb(250, 240, 220)); t.fillCircle(x - h / 40, y - h / 6, h / 26 + 1, rgb(250, 240, 220)); ball(t, x, y, h / 9, rgb(214, 110, 34)); }
    for (int y = top; y < by; y++) { const float f = (float)(y - top) / (by - top); const int hw = (int)(bw / 2 * (1 - f * 0.24f)); for (int i = 0; i < 8; i++) { const int x0 = cx - hw + 2 * hw * i / 8, x1 = cx - hw + 2 * hw * (i + 1) / 8; t.drawFastHLine(x0, y, x1 - x0, tone((i & 1) ? C_WHITE : a, i > 5 ? -0.3f : i == 1 || i == 2 ? 0.12f : 0)); } }
    t.fillRect(cx - bw / 2 - 2, top - 1, bw + 4, h / 26 + 2, C_WHITE); const int lh = h * 20 / 100, ly = top + h * 20 / 100; t.fillRoundRect(cx - bw * 36 / 100, ly, bw * 72 / 100, lh, 4, c); label(t, cx, ly + lh / 2, w0, face, bw * 68 / 100, lh * 7 / 10, C_WHITE, tone(c, -0.6f));
}
bool propNew(TFT_eSPI& t, uint8_t id, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now);
// Its own way of standing there: the ones whose name sat on top of the picture.
void pChrome(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int r = h * 46 / 100, cy = by - r - 2; pHelmet(t, cx, by, h, c, a, "", face, now);
    for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 3; f++) t.fillTriangle(cx + s * r * 9 / 10, cy - r / 6 + f * r / 5, cx + s * (r + r * (6 - f) / 9), cy - r * 6 / 10 + f * r / 4, cx + s * r * 9 / 10, cy + r / 12 + f * r / 5, f == 1 ? rgb(170, 180, 200) : C_WHITE);
    label(t, cx, cy - r * 52 / 100, w0, face, r * 14 / 10, h / 7, C_RED, C_WHITE);
}
void pScouter2(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 116 / 100, x0 = cx - w / 2, ly = by - h * 88 / 100, lw = w * 58 / 100, lh = h * 56 / 100; coverText(x0, by - h, w, h + 2); (void)face;
    // The ear piece, the arm, the glass: one thing, seen from the front.
    cylLying(t, x0 + lw - 4, ly + h / 12, w - lw - h / 8, h / 9, c); const int ex = x0 + w - h / 5, ey = ly + h * 34 / 100; t.fillRoundRect(ex - h / 6, ey - h * 30 / 100, h / 3, h * 62 / 100, h / 10, tone(c, -0.35f)); t.fillRoundRect(ex - h / 6 + 2, ey - h * 30 / 100 + 1, h / 3 - 5, h * 62 / 100 - 4, h / 10, c); ball(t, ex, ey, h / 9, a); t.fillRect(ex - 1, ey - h * 48 / 100, 3, h / 5, tone(c, 0.3f)); t.fillCircle(ex, ey - h * 48 / 100, 2 + h / 50, C_RED);
    t.fillRoundRect(x0, ly, lw, lh, h / 14, tone(a, -0.72f)); for (int j = 3; j < lh - 3; j += 2) t.drawFastHLine(x0 + 3, ly + j, lw - 6, tone(a, -0.45f)); for (int d = 0; d < 2; d++) t.drawRoundRect(x0 + d, ly + d, lw - 2 * d, lh - 2 * d, h / 14, tone(c, 0.35f)); for (int d = 0; d < 4; d++) t.drawLine(x0 + lw / 6 + d, ly + lh - 5, x0 + lw / 3 + d, ly + 4, tone(a, -0.1f));
    char rd[8]; if (w0 && w0[0] > '9') snprintf(rd, sizeof rd, "%s", w0); else snprintf(rd, sizeof rd, "%u", 8990u + (unsigned)((now / 90) % 12u)); label(t, x0 + lw / 2, ly + lh / 2, rd, F_ARCADE, lw - 6, lh / 3, a, C_BLACK);
    t.fillRect(ex - h / 12, ey + h * 30 / 100, h / 6, by - ey - h * 30 / 100, tone(c, -0.45f));
}
bool propNew(TFT_eSPI& t, uint8_t id, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    if (id == PR_BUCKET) { pBucket(t, cx, by, h, c, a, w0, face, now); return true; }
    if (id == PR_HELMET) { pChrome(t, cx, by, h, c, a, w0, face, now); return true; }
    if (id == PR_SCOUTER) { pScouter2(t, cx, by, h, c, a, w0, face, now); return true; }
    return false;
}
// Where each spot is shot.
void spotWorld(TFT_eSPI& t, uint8_t ai, uint32_t now, float dim) {
    auto D = [&](uint16_t c) { return dim > 0 ? tone(c, -dim) : c; };
    const int hz = SY(130);
    switch (ai) {
    case 8:   // a track, coming at you
        wash(t, 0, hz, D(rgb(10, 20, 90)), D(rgb(60, 180, 255))); t.fillRect(0, hz, W, H - hz, D(rgb(14, 26, 70)));
        for (int i = 0; i < 6; i++) { const float z = fmodf(i / 6.0f + now / 900.0f, 1.0f), q = z * z; const int y = hz + (int)(q * (H - hz)), hw = (int)(SX(8) + q * SX(150)), th = 2 + (int)(q * SY(20)); t.fillTriangle(W / 2 - hw, y + th * 2, W / 2, y, W / 2, y + th, D(rgb(160, 255, 56))); t.fillTriangle(W / 2 + hw, y + th * 2, W / 2, y, W / 2, y + th, D(rgb(160, 255, 56))); }
        for (int i = 0; i < 10; i++) { const float a = i * 0.7f + 0.2f, z = fmodf(unit(i) + now / 700.0f, 1.0f); t.drawLine(W / 2 + (int)(cosf(a) * z * W * 0.6f), hz - (int)(fabsf(sinf(a)) * z * hz), W / 2 + (int)(cosf(a) * z * W * 0.75f), hz - (int)(fabsf(sinf(a)) * z * hz * 1.25f), D(C_WHITE)); } break;
    case 9:   // the lineup
        t.fillRect(0, 0, W, H, D(rgb(150, 150, 146))); for (int i = 0; i < 6; i++) { const int y = SY(18 + i * 30); t.fillRect(0, y, W, 2, D(rgb(90, 90, 92))); char f[4]; snprintf(f, sizeof f, "%d'", 8 - i); if (dim < 0.4f) ft(t, 4, y + 4, f, rgb(60, 60, 66), sf(F_NEWS, 13)); }
        for (int i = 0; i < 4; i++) for (int y = 0; y < SY(180); y += 2) t.fillRect(SX(100 + i * 36) + y * W / H / 3, y, SX(14), 1, D(rgb(236, 230, 190))); t.fillRect(0, SY(186), W, H - SY(186), D(rgb(90, 90, 96))); break;
    case 10:  // the dark. It has opinions
        t.fillRect(0, 0, W, H, D(rgb(10, 6, 26))); for (int i = 0; i < 40; i++) t.drawPixel((int)(unit(i) * W), (int)(unit(i + 99) * H), D(C_PURPLE));
        for (int i = 0; i < 9; i++) { const int x = SX(24 + (i % 5) * 68), y = SY(34 + (i / 5) * 92 + (i % 2) * 26); const float o = fminf(1.0f, fmaxf(0.0f, sinf(now / 700.0f + i * 1.9f) * 2 + 0.7f)); const int ry = (int)(o * SY(9)); if (ry < 1) { t.drawFastHLine(x - SX(14), y, SX(28), D(rgb(80, 50, 130))); continue; } t.fillEllipse(x, y, SX(15), ry, D(C_WHITE)); const int r = std::min(ry, (int)SY(6)), ix = x + (W / 2 - x) * SX(6) / W; t.fillCircle(ix, y, r, D(rgb(124, 40, 210))); t.fillCircle(ix, y, r / 2, C_BLACK); } break;
    case 11:  // a room that is not there
        wash(t, 0, hz, D(rgb(2, 20, 10)), D(rgb(10, 70, 40))); for (int i = 0; i < 16; i++) { const int x = SX(6 + i * 20), y = (int)((now / (9 + i % 5) + i * 71) % (uint32_t)hz); for (int q = 0; q < 6; q++) if (y - q * SY(9) > 0) t.fillRect(x, y - q * SY(9), SX(5), SY(6), D(mix565(rgb(120, 255, 150), rgb(4, 40, 20), q / 6.0f))); }
        for (int r = 0; r < 7; r++) { const int y0 = hz + (H - hz) * r * r / 49, y1 = hz + (H - hz) * (r + 1) * (r + 1) / 49; for (int y = y0; y < y1; y++) { const float w = SX(14) + (float)(y - hz) / (H - hz) * SX(44); const int c0 = (int)(W / 2 / w) + 1; for (int c = -c0; c < c0; c++) t.drawFastHLine(W / 2 + (int)(c * w), y, (int)w + 1, D(((c + r) & 1) ? rgb(230, 240, 230) : rgb(20, 40, 30))); } } break;
    case 12:  // up there
        wash(t, 0, H, D(rgb(40, 120, 220)), D(rgb(190, 230, 255))); for (int i = 0; i < 7; i++) { const int x = SX(20 + (i * 97) % 300), y = (int)((now / (22 - i % 3 * 5) + i * 59) % (uint32_t)(H + SY(50))) - SY(25), r = SY(10 + i % 3 * 5); for (int q = -1; q <= 1; q++) t.fillCircle(x + q * r, y + (q ? r / 4 : 0), q ? r * 7 / 10 : r, D(C_WHITE)); } break;
    case 13:  // the road, such as it is
        wash(t, 0, hz, D(rgb(70, 20, 90)), D(rgb(255, 140, 60))); t.fillCircle(W / 2, hz, SY(46), D(rgb(255, 220, 110))); t.fillRect(0, hz, W, H - hz, D(rgb(180, 100, 60))); t.fillTriangle(W / 2, hz, W / 2 - SX(130), H, W / 2 + SX(130), H, D(rgb(50, 46, 60)));
        for (int i = 0; i < 5; i++) { const float z = fmodf(i / 5.0f + now / 800.0f, 1.0f), q = z * z; const int y = hz + (int)(q * (H - hz)); t.fillRect(W / 2 - 1 - (int)(q * SX(5)), y, 2 + (int)(q * SX(10)), 2 + (int)(q * SY(22)), D(C_YEL)); }
        for (int s = -1; s <= 1; s += 2) { const float z = fmodf(now / 1700.0f + (s > 0 ? 0.5f : 0), 1.0f), q = z * z; const int x = W / 2 + s * (int)(SX(20) + q * SX(190)), y = hz + (int)(q * SY(90)), h = 3 + (int)(q * SY(100)); t.fillRoundRect(x - h / 10, y - h, h / 5 + 1, h, h / 10, D(rgb(40, 130, 70))); t.fillRect(x - h / 3, y - h * 6 / 10, h * 2 / 3, h / 9 + 1, D(rgb(40, 130, 70))); t.fillRect(x - h / 3, y - h * 8 / 10, h / 9 + 1, h / 4, D(rgb(40, 130, 70))); } break;
    default:  // where the shouting happens
        wash(t, 0, H, D(rgb(255, 190, 40)), D(rgb(150, 60, 20))); for (int r = 0; r < 4; r++) { const int q = (int)((now / 6 + r * 60) % 240u); for (int d = 0; d < 3; d++) t.drawCircle(W / 2, SY(150), SY(q) + d, D(rgb(255, 240, 160))); }
        t.fillRect(0, SY(182), W, H, D(rgb(120, 76, 44))); for (int i = 0; i < 6; i++) t.drawLine(W / 2, SY(182), SX(i * 64), H, D(rgb(70, 40, 24)));
        for (int i = 0; i < 12; i++) { const int x = SX(10 + i * 27), y = SY(200) - (int)((now / (10 + i % 4 * 3) + i * 43) % (uint32_t)SY(210)), r = SY(3 + i % 3 * 3); t.fillRect(x - r, y - r, 2 * r, r * 3 / 2, D(rgb(130, 90, 60))); t.fillRect(x - r, y - r, 2 * r, 2, D(rgb(210, 160, 110))); } break;
    }
}
void spotStage(TFT_eSPI& t, uint8_t ai, uint32_t now, float dim) {
    { spotWorld(t, ai, now, dim); return; }
    const AdStyle& st = AD_STYLE[ai]; const uint16_t deep = mix565(rgb(4, 6, 20), st.body, 0.22f), glow = mix565(rgb(4, 6, 20), tone(st.body, 0.15f), 0.6f);
    t.fillRect(0, 0, W, H, deep); for (int i = 0; i < 6; i++) t.fillCircle(W / 2, SY(96), SY(200) - i * SY(32), mix565(deep, glow, (i + 1) / 6.0f));
}
// 2. It arrives, each its own way, and the camera backs off to look at it.
void spotReveal(TFT_eSPI& t, uint8_t ai, uint32_t now, uint32_t tt) {
    const AdStyle& st = AD_STYLE[ai]; spotStage(t, ai, now, 0); const int top = SY(186), h1 = SY(118); const float k = out3(prog(tt, 200, 2300)), q = prog(tt, 200, 2300);
    int x = W / 2, y = top, h = h1;
    switch (ai) {
    case 8: if (q < 0.33f) x = -SX(60) + (int)(q * 3 * (W + SX(120))); else if (q < 0.66f) x = W + SX(60) - (int)((q - 0.33f) * 3 * (W + SX(120))); else x = -SX(60) + (int)(out3((q - 0.66f) * 3) * (W / 2 + SX(60))); speed(t, now, 10, SY(60), SY(190), C_WHITE); break;
    case 9: x = W + SX(60) - (int)(k * (W / 2 + SX(60))); y = top - abs((int)(sinf(q * 15) * SY(5) * (1 - q))); break;
    case 10: h = (int)(h1 * (2.6f - 1.6f * k)); y = top + (int)((1 - k) * SY(90)); break;
    case 11: h = (int)(h1 * (0.2f + 0.8f * k)); for (int i = 0; i < 12; i++) { const int py = (int)(prog(tt, 200 + i * 90, 1500 + i * 90) * (H + 20)) - 20; t.fillRoundRect(SX(10 + (i * 53) % 300), py, SX(18), SY(8), 4, i & 1 ? C_RED : rgb(40, 110, 255)); } break;
    case 12: y = q < 0.8f ? -SY(10) + (int)(ease(q / 0.8f) * (top - SY(20))) : top - SY(30) + (int)(fminf(1.0f, (q - 0.8f) * 8) * SY(30)); if (q > 0.92f && q < 1) burstDust(t, x, top, (q - 0.92f) * 12, 12, C_WHITE); break;
    case 13: h = 6 + (int)((h1 - 6) * q * q); y = SY(130) + (int)((top - SY(130)) * q * q); break;
    default: h = h1; x += q < 1 ? (int)(hash32(now / 30) % 7) - 3 : 0; if (tt < 2300 && (now / 120) & 1) starburst(t, x, y - h / 2, (int)(SY(50) + q * SY(60)), 14, C_WHITE, now / 200.0f); break;
    }
    adProp(t, ai, x, y, h, now); if (tt > 2300) glint(t, x - SX(22), y - h + SY(20), 3 + (int)((now / 90) % 5));
    if (tt > 1900) { const float p = out3(prog(tt, 1900, 2200)); bar(t, 0, 0, W, (int)(p * SY(42)), C_INK); if (p >= 1) brandTitle(t, ai, W / 2, SY(9), W - 14, 27, C_WHITE, C_BLACK, tone(st.accent, -0.3f)); }
}
// 4. Six cuts: his face, a word, it, a word, both, the last word.
void spotCuts(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt, uint32_t ms) {
    const AdStyle& st = AD_STYLE[ai]; const uint32_t one = ms / 6, c = std::min<uint32_t>(5, tt / one), ct = tt - c * one; const float k = (float)ct / one;
    if (c & 1) {
        rays(t, W / 2, H / 2, tone(st.body, -0.35f), tone(st.body, -0.55f), now / 1800.0f); char wd[20]; if (c == 5) snprintf(wd, sizeof wd, "%s", SPOT_SAY[ai - 8].w3); else piece(ad.a, c / 2, wd, sizeof wd);
        const uint8_t code = sfFit(st.face, wd, W - 20, 40 + (int)(k * 14)); ftLoud(t, W / 2 - sfW(wd, code) / 2, H / 2 - sfCap(code) / 2, wd, C_WHITE, C_BLACK, tone(st.accent, -0.3f), code, 4); return;
    }
    spotStage(t, ai, now * 2, c == 2 ? 0.35f : 0.1f);
    if (c == 0) squachy(t, wear(ad.outfit), W / 2 - SX(10) + (int)(k * SX(20)), H + SY(150), now, az(5.2f) * (1 + k * 0.08f), false, VP::NONE);
    else if (c == 2) adProp(t, ai, W / 2 + SX(16) - (int)(k * SX(32)), H + SY(40), SY(250), now);
    else { const int x = SX(70) + (int)(k * SX(120)); speed(t, now, 12, SY(40), SY(200), C_WHITE); squachy(t, wear(ad.outfit), x, H - SY(12), now, az(2.7f), true, VP::DANCE); adProp(t, ai, x + SX(94), H - SY(12), SY(78), now); }
}
// 5. The pack shot, with words the size words should be.
void spotPack(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    const AdStyle& st = AD_STYLE[ai]; spotStage(t, ai, now, 0.45f); const int cx = SX(82), top = SY(186); int hh = SY(140); while (propW(adPropId(ai), hh) > SX(158)) hh -= 4;
    beam(t, cx, 0, cx, top, SX(10), SX(110), rgb(130, 130, 150)); pedestal(t, cx, top, SX(110), SY(16), rgb(120, 120, 150)); hero(t, ai, cx, top, hh, now);
    const int rx = SX(166), rw = W - rx, rc = rx + rw / 2; const float p = out3(prog(tt, 100, 500)); bar(t, W - (int)(p * rw), 0, rw, H - spH(), tone(st.body, -0.72f)); bar(t, W - (int)(p * rw), 0, 3, H - spH(), st.accent);
    if (p >= 1) { brandTitle(t, ai, rc, SY(18), rw - 12, 24, C_WHITE, C_BLACK, tone(st.accent, -0.3f), SY(60)); if (tt > 900) textBlock(t, F_NEWS, rc, SY(82), ad.tag, rw - 14, slim() ? 13 : 16, C_WHITE, 5); if (tt > 2300) blockMid(t, F_SCRIPT, rc, SY(188), ad.c, rw - 12, SY(56), 20, C_YEL); }
    smallPrint(t, ad.legal);
}
// 7. He tries it. This is why there is fine print.
void spotTry(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt, uint32_t ms) {
    const SpotSay& S = SPOT_SAY[ai - 8]; const uint32_t half = ms * 45 / 100; const int feet = SY(216), cx = SX(92); const float z = az(2.5f); (void)eng;
    if (tt < half) { spotStage(t, ai, now, 0.2f); squachy(t, wear(ad.outfit), cx, feet, now, z, true, VP::CHEER); adProp(t, ai, cx + SX(92), feet, SY(72), now); adSay(t, S.t0, SX(146), SY(22), SX(166), cx + SX(32), SY(78), 15); return; }
    const uint32_t u = tt - half; if (cutIn(t, u)) return; const float k = prog(u, 110, ms - half);
    switch (ai) {
    case 8: spotStage(t, ai, now, 0.2f); for (int s = -1; s <= 1; s += 2) { t.fillRoundRect(cx + s * SX(18) - SX(14), feet - SY(12), SX(28), SY(12), 5, C_RED); t.fillRect(cx + s * SX(18) - SX(12), feet - SY(8), SX(24), 3, C_WHITE); for (int i = 0; i < 4; i++) t.fillCircle(cx + s * SX(18) + (int)(sinf(now / 200.0f + i) * 4), feet - SY(18) - (int)((now / 9 + i * 17) % (uint32_t)SY(60)), 3 * TS, rgb(220, 220, 230)); }
        for (int i = 0; i < 5; i++) t.fillRect(cx + SX(40), SY(120 + i * 16), (int)((1 - k) * W), 3, i & 1 ? C_CYAN : C_WHITE); adSay(t, S.t1, SX(170), SY(40), SX(136), W + SX(20), SY(56), 15); break;
    case 9: spotStage(t, ai, now, 0.1f); squachy(t, wear(ad.outfit), cx, feet, now, z, false, VP::HANDS_UP); squachy(t, wear(O_SHADOW), SX(256), feet, now, az(2.2f), true, VP::POINT); if ((now / 200) & 1) t.fillRect(0, 0, SX(12), H, C_RED); else t.fillRect(W - SX(12), 0, SX(12), H, rgb(40, 80, 255)); adSay(t, S.t1, SX(140), SY(12), SX(150), SX(240), SY(72), 15); break;
    case 10: t.fillRect(0, 0, W, H, C_BLACK); for (int s = -1; s <= 1; s += 2) if ((now / 160) % 13) { t.fillEllipse(cx + s * SX(17), SY(104), SX(12), SY(10), C_WHITE); t.fillCircle(cx + s * SX(17) + (int)(sinf(now / 300.0f) * SX(6)), SY(104), SY(5), C_BLACK); } adSay(t, S.t1, SX(140), SY(40), SX(170), cx + SX(34), SY(98), 15); break;
    case 11: t.fillRect(0, 0, W, H, rgb(70, 66, 74)); t.fillRect(0, SY(196), W, H, rgb(100, 92, 88)); for (int i = 0; i < 5; i++) t.fillRect(SX(180 + i * 30), SY(30), SX(5), SY(170), rgb(190, 146, 90)); for (int i = 0; i < 3; i++) t.fillRect(SX(176), SY(46 + i * 60), W, SY(7), rgb(170, 126, 74)); t.fillRect(0, SY(30), SX(150), SY(168), rgb(10, 70, 40)); t.fillRect(SX(150), SY(26), SX(5), SY(174), rgb(210, 170, 110));
        plainC(t, F_NEWS, SX(250), SY(150), "SET. DO NOT LEAN.", SX(120), 13, C_YEL); squachy(t, wear(ad.outfit), cx, feet, now, z, true, VP::LOOK_AROUND); adSay(t, S.t1, SX(146), SY(62), SX(170), cx + SX(32), SY(84), 15); break;
    case 12: spotStage(t, ai, now, 0.1f); squachy(t, wear(ad.outfit), cx, feet, now, z, true, VP::HANDS_UP); adProp(t, ai, cx + SX(70) + (int)(k * SX(130)), SY(190) - (int)(k * SY(130)), SY(64), now * 2); adSay(t, S.t1, SX(124), SY(136), SX(184), cx + SX(32), SY(100), 15); break;
    case 13: { spotStage(t, ai, now / 8, 0.1f); const int tx = SX(250); t.fillRect(tx - SX(10), SY(60), SX(20), SY(150), rgb(110, 70, 40)); for (int i = 0; i < 4; i++) t.fillCircle(tx + (i - 2) * SX(18) + SX(8), SY(50) - (i & 1) * SY(12), SY(24), rgb(50, 130, 60)); squachy(t, wear(ad.outfit), tx - SX(44), feet, now, az(2.0f), true, VP::HUG);
        const int wx = SX(200) - (int)(k * SX(230)); for (int d = 0; d < 5; d++) t.drawCircle(wx, SY(202), SY(18) - d, C_INK); for (int i = 0; i < 4; i++) { const float a = -k * 14 + i * 1.57f; t.drawLine(wx, SY(202), wx + (int)(cosf(a) * SY(14)), SY(202) + (int)(sinf(a) * SY(14)), C_WHITE); } adSay(t, S.t1, SX(20), SY(40), SX(150), tx - SX(62), SY(90), 15); break; }
    default: spotStage(t, ai, now, 0.25f); squachy(t, wear(ad.outfit), cx, feet, now, z, true, VP::SAD); if (u < 700) starburst(t, cx, SY(90), (int)(SY(40) + u / 8), 14, C_WHITE, now / 90.0f); for (int i = 0; i < 6; i++) t.fillCircle(cx - SX(20) + i * SX(8), SY(56) - (int)((now / 12 + i * 23) % (uint32_t)SY(50)), 3 * TS, rgb(60, 60, 66));
        Pet::drawCameo(t, P_TOASTER, SX(250), feet, (int)(2 * K + 0.5f), now, false, !petEarned(P_TOASTER)); adSay(t, S.t1, SX(140), SY(30), SX(166), cx + SX(32), SY(84), 15); break;
    }
}
// 9. Side effects, at a speed a person can read, over something nice.
void spotEffects(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    wash(t, 0, SY(150), rgb(120, 190, 250), rgb(230, 240, 255)); t.fillCircle(SX(270), SY(36), SY(18), C_YEL); t.fillEllipse(SX(60), SY(206), SX(150), SY(60), rgb(120, 200, 90)); t.fillEllipse(SX(260), SY(214), SX(150), SY(56), rgb(90, 176, 80));
    for (int i = 0; i < 26; i++) { const int x = SX((i * 47) % 316), y = SY(172 + (i * 29) % 54); t.fillCircle(x, y, 1 + TS, i % 3 ? C_WHITE : C_PINK); }
    squachy(t, wear(ad.outfit), SX(64), H - SY(24), now / 2, az(2.0f), false, VP::DANCE); adProp(t, ai, SX(118), H - SY(22), SY(38), now);
    const int x = SX(140), w = W - x - 4; bar(t, x, SY(8), w, SY(30), C_INK); plainC(t, F_NEWS, x + w / 2, SY(16), "MAY CAUSE:", w - 10, 17, C_YEL);
    for (int i = 0; i < 3; i++) if (tt > 500u + i * 1000u) { const int y = SY(44) + i * SY(44); bar(t, x, y, w, SY(40), C_WHITE); coverText(x, y, w, SY(40)); blockMid(t, F_NEWS, x + w / 2, y + SY(20), SPOT_SAY[ai - 8].se[i], w - 12, SY(34), 18, C_INK); }
    smallPrint(t, "ASK YOUR DOCTOR. THEN ASK A DIFFERENT DOCTOR.");
}
// 8. The family, on the beat, except one.
void spotFamily(TFT_eSPI& t, uint8_t ai, uint32_t now, uint32_t tt) {
    const AdStyle& st = AD_STYLE[ai]; spotStage(t, ai, now, 0.2f); static const uint16_t FC[7][3] = { { rgb(28, 92, 232), rgb(250, 60, 60), rgb(230, 130, 30) }, { rgb(64, 64, 84), rgb(150, 40, 60), rgb(30, 120, 70) }, { rgb(124, 40, 210), rgb(60, 30, 120), rgb(20, 20, 24) }, { rgb(214, 40, 40), rgb(40, 100, 240), rgb(30, 150, 80) }, { rgb(54, 86, 184), rgb(230, 170, 40), rgb(60, 170, 200) }, { rgb(190, 200, 216), rgb(230, 80, 40), rgb(90, 120, 90) }, { rgb(122, 122, 134), rgb(220, 90, 60), rgb(90, 110, 230) } };
    int hh = SY(92); while (propW(adPropId(ai), hh) * 3 > W - SX(16)) hh -= 2; const int gap = W / 3, base = SY(170);
    for (int i = 0; i < 3; i++) {
        const float in = out3(prog(tt, 150 + i * 300, 550 + i * 300)); if (in <= 0) continue; const int beat = i == 2 ? (tt > 2200 ? (int)(hash32(now / 60) % 5) - 2 : 0) : abs((int)(sinf(now / 210.0f + i * 1.57f) * SY(9)));
        const int cx = gap / 2 + i * gap + (i == 2 && tt > 2200 ? beat : 0), by = base + (int)((1 - in) * SY(120)) - (i == 2 ? 0 : beat); char f[12]; piece(SPOT_SAY[ai - 8].fam, i, f, sizeof f);
        pedestal(t, cx, base, propW(adPropId(ai), hh) * 9 / 10, SY(10), rgb(120, 120, 150)); prop(t, adPropId(ai), cx, by, hh, FC[ai - 8][i], ai == 11 ? FC[3][i] : st.accent, f, st.face, now + i * 400);
        bar(t, cx - gap / 2 + 3, SY(184), gap - 6, SY(24), i == 2 ? C_RED : C_INK); plainC(t, F_SHOUT, cx, SY(189), f, gap - 14, 15, C_WHITE);
    }
    bar(t, 0, 0, W, SY(40), C_INK); brandTitle(t, ai, W / 2, SY(9), W - 14, 24, C_WHITE, C_BLACK, tone(st.accent, -0.3f)); plate(t, H - SY(28), SY(28), AD_OWN[ai].sub, F_NEWS, 16, C_YEL, C_INK);
}
// 10. The logo, the pet, the company.
void spotTag(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    const AdStyle& st = AD_STYLE[ai]; t.fillRect(0, 0, W, H, tone(st.body, -0.86f)); const float k = out3(prog(tt, 0, 350)); for (int r = 0; r < 4; r++) t.drawCircle(W / 2, SY(70), (int)(k * SY(60 + r * 34)), tone(st.body, -0.5f - r * 0.08f));
    brandTitle(t, ai, W / 2, SY(32) + (tt < 420 ? (int)(hash32(now / 30) % 5) - 2 : 0), W - 16, 36, C_WHITE, C_BLACK, tone(st.accent, -0.2f)); if (tt > 700) plainC(t, F_SCRIPT, W / 2, SY(92), ad.c, W - 24, 18, C_YEL);
    if (tt > 1100) { t.fillCircle(W / 2, H - SY(44), SY(36), tone(st.body, 0.25f)); const int ty = spokespet(t, ai, W / 2, H - SY(18), (int)(1.5f * K + 0.5f), now, true); adSay(t, petLine(ai), SX(8), std::min((int)SY(140), ty - SY(8)), SX(128), W / 2 - SX(20), ty + SY(16), 13); }
    plate(t, H - spH(), spH(), "A SQUACHWARE PRODUCT", F_NEWS, 11, C_TEXT, C_INK);
}

// ---- the local ads ----
struct LocalSay { const char* was; const char* now; const char* ow; const char* map[3]; const char* fix; };
const LocalSay LOCAL_SAY[] = {
    { "$900 A FIN", "$0 A FIN", "AM I COVERED|FOR THAT?", { "LAND", "LESS LAND", "US (WET)" }, "WE SAID ZERO SHARKS. THERE IS ONE SHARK. HE OWNS THE COMPANY." },
    { "$80 A PIPE", "$0 A PIPE", "THAT WAS|LOAD-BEARING.", { "YOUR SINK", "BIGGER SINK", "GREEN PIPE" }, "THE TURTLE WANTS HIS PIPE BACK. WE HAVE DECLINED." },
    { "$300 A SEAT", "$0 A SEAT", "THAT WAS|THE ANCHOR.", { "DOCK 1", "DOCK 2", "DOCK 3-ISH" }, "THE THREE HOUR TOUR IS NOW FOUR HOURS. DORIS SAYS HELLO." },
    { "$12 A LEAF", "$0 A LEAF", "IT'S STONE.|OF COURSE.", { "SMALL TREE", "SOME TREE", "BIG TREE" }, "THAT WAS NOT A STATUE. PLEASE STOP WATERING KENJI." },
    { "$99 A COAT", "$0 A COAT", "IT WAS FROZEN.|SO AM I.", { "COLD", "COLDER", "40 BELOW" }, "FRANK HAS BEEN ASKED TO LEAVE THE PARKA. FRANK SAID MMPH." },
    { "$50 A CLUE", "$0 A CLUE", "THAT WAS|EVIDENCE.", { "THE LAWN", "THE CAR", "BOTH" }, "THE EVIDENCE WAS DELICIOUS. THE TRIAL IS THURSDAY." },
    { "$66 AN ARM", "$0 AN ARM", "IT STUCK|TO MY FOOT.", { "YOUR DOOR", "YOUR PORCH", "UNDER IT" }, "MAUREEN'S PORCH IS FINE. PLEASE STOP ASKING ABOUT THE WORLD." },
};
inline int8_t adOwner(int8_t o) { return o == O_CAPTAIN ? O_SHARK : o == O_PLUMBER ? O_TALL : o == O_TANOOKI ? O_REDWINGS : o == O_PARKA ? O_WOLF : o == O_SHADOW ? O_STRIPES : o == O_VOID ? O_MOTH : O_CAPTAIN; }
// 1 and 3. A real customer*, in his own place, with room to say it.
void localReal(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt, uint32_t ms) {
    localPlace(t, ad.outfit, ai, now); const float k = prog(tt, 0, ms); const int hx = (int)(sinf(now / 330.0f) * 2), hy = (int)(sinf(now / 270.0f + 1) * 2);
    const float z = az(2.35f) * (1.0f + 0.32f * ease(prog((uint32_t)(k * 1000), 520, 700))); const int cx = SX(78) + hx, feet = H - SY(24) + hy + ((int)(SY(34) * ease(prog((uint32_t)(k * 1000), 520, 700))));
    squachy(t, wear(ad.outfit), cx, feet, now, z, tt < 3200, (k < 0.3f ? VP::NONE : k < 0.52f ? VP::POINT : k < 0.8f ? VP::NONE : VP::SAD));
    const int px = SX(268), py = SY(188); t.fillRect(px - SX(44), py, SX(88), SY(6), rgb(120, 84, 50)); t.drawFastHLine(px - SX(44), py, SX(88), rgb(190, 144, 96)); adProp(t, ai, px, py, SY(56), now);
    if (tt > 300) {   // wrapped whole first, then typed through
        const int bx = SX(156), bw = W - bx - 6; char b[96]; snprintf(b, sizeof b, "%s", ad.a); const char* ln[7]; uint8_t code = sf(F_ROUND, 15); int nl; for (;; code--) { snprintf(b, sizeof b, "%s", ad.a); nl = wrapPx(b, code, bw - 14, ln, 7); if (nl * (sfLine(code) + 1) <= SY(78)) break; if (((code - 16) & 7) == 0) { if (code == sf(F_NEWS, 1)) break; code = sf(F_NEWS, 13) + 1; } }
        const int lh = sfLine(code) + 1, bh = nl * lh + SY(10); t.fillRoundRect(bx - 1, SY(9), bw + 2, bh + 2, 5, C_INK); t.fillRoundRect(bx, SY(10), bw, bh, 5, C_WHITE); t.fillTriangle(bx + SX(4), SY(10) + bh - 2, bx + SX(20), SY(10) + bh - 2, bx - SX(12), SY(10) + bh + SY(10), C_WHITE); coverText(bx, SY(10), bw, bh);
        size_t left = (tt - 300) / 38 + 1; for (int i = 0; i < nl && left; i++) { char p[64]; const size_t L = strlen(ln[i]), n = left < L ? left : L; snprintf(p, sizeof p, "%.*s", (int)n, ln[i]); left -= n; ft(t, bx + 8, SY(15) + i * lh, p, C_INK, code); }
    }
    for (int i = 0; i < 5; i++) starburst(t, SX(178 + i * 26), SY(116), std::min((int)SX(11), (int)SY(11)), 5, tt > 2400u + i * 160u ? C_YEL : rgb(60, 60, 80), -1.5708f);
    const int sh = SY(28), sy = H - spH() - sh; bar(t, 0, sy, W, sh, C_INK); bar(t, 0, sy, 6, sh, rgb(45, 108, 223)); coverText(0, sy, W, sh); const uint8_t nc = sf(F_BLOCK, 17); ft(t, 14, sy + (sh - sfCap(nc)) / 2, ad.word, C_WHITE, nc); const uint8_t rc = sfFit(F_NEWS, "REAL CUSTOMER*", W - sfW(ad.word, nc) - 34, 14); ft(t, 24 + sfW(ad.word, nc), sy + (sh - sfCap(rc)) / 2, "REAL CUSTOMER*", C_YEL, rc);
    char f[64]; snprintf(f, sizeof f, "%s", ad.b); for (char* p = f; *p; p++) if (*p == '|') *p = ' '; smallPrint(t, f);
}
// The lot: the shop, its sign, and whatever is wrong with it.
void localLot(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, bool sign = true) {
    const AdStyle& st = AD_STYLE[ai]; const int gy = SY(176); static const uint16_t G[7][3] = { { rgb(90, 200, 240), rgb(230, 210, 150), rgb(70, 130, 190) }, { rgb(150, 210, 250), rgb(120, 120, 126), rgb(200, 90, 70) }, { rgb(250, 180, 110), rgb(130, 90, 56), rgb(240, 240, 230) }, { rgb(150, 210, 190), rgb(90, 150, 70), rgb(150, 100, 60) }, { rgb(150, 190, 220), rgb(240, 246, 252), rgb(170, 210, 235) }, { rgb(110, 170, 230), rgb(90, 170, 70), rgb(230, 224, 200) }, { rgb(40, 30, 80), rgb(60, 80, 60), rgb(110, 90, 120) } }; const uint16_t* g = G[ai - 15];
    wash(t, 0, gy, g[0], tone(g[0], 0.4f)); t.fillRect(0, gy, W, H - gy, g[1]); const int bx = SX(132), by = SY(74), bw = SX(176);
    if (ai == 19) { t.fillEllipse(bx + bw / 2, gy, bw / 2, gy - by, g[2]); for (int r = 1; r < 5; r++) t.drawEllipse(bx + bw / 2, gy, bw / 2, (gy - by) * r / 5, C_WHITE); } else { t.fillRect(bx, by, bw, gy - by, g[2]); t.fillRect(bx, by, 3, gy - by, tone(g[2], 0.3f)); }
    t.fillRect(bx + bw - SX(48), gy - SY(58), SX(32), SY(58), C_INK); if (ai != 19) for (int i = 0; i < 8; i++) t.fillRect(bx + bw * i / 8, by + SY(6), bw / 8 + 1, SY(16), (i & 1) ? C_WHITE : C_RED);
    switch (ai) {
    case 15: { t.fillRect(0, SY(210), W, H, rgb(40, 130, 200)); const int fx = (int)((now / 14) % (uint32_t)(W + 80)) - 40; t.fillTriangle(fx, SY(212), fx + SX(26), SY(212), fx + SX(8), SY(190), rgb(80, 90, 110)); break; }
    case 16: t.fillRect(bx + SX(22), by - SY(62), SX(30), SY(24), rgb(32, 176, 62)); t.fillRect(bx + SX(17), by - SY(68), SX(40), SY(10), rgb(60, 210, 90)); for (int i = 0; i < 4; i++) t.fillCircle(bx + SX(12), by + (int)((now / 7 + i * 31) % (uint32_t)(gy - by)), 2 * TS, C_CYAN); break;
    case 17: { t.fillRect(0, SY(206), W, H, rgb(40, 130, 170)); const int y = SY(212) + (int)(sinf(now / 300.0f) * 3); t.fillTriangle(SX(150), y, SX(230), y, SX(210), y + SY(18), C_WHITE); t.fillRect(SX(186), y - SY(24), 3, SY(24), rgb(120, 80, 40)); break; }
    case 18: t.fillRect(SX(286), SY(60), SX(20), gy - SY(60), rgb(100, 64, 36)); for (int i = 0; i < 4; i++) t.fillCircle(SX(270 + i * 16), SY(56 - (i & 1) * 12), SY(20), rgb(50, 130, 60)); adProp(t, ai, SX(296), SY(48), SY(26), now); break;
    case 19: for (int i = 0; i < 34; i++) t.fillRect((int)(unit(i * 7) * W), (int)((now / 11 + i * 37) % (uint32_t)H), 1 + TS, 1 + TS, C_WHITE); break;
    case 20: { const int x = SX(150), y = SY(206); t.fillRoundRect(x, y - SY(20), SX(84), SY(20), 6, rgb(240, 240, 240)); t.fillRoundRect(x + SX(18), y - SY(36), SX(44), SY(20), 6, rgb(40, 50, 90)); t.fillRect(x + SX(34), y - SY(41), SX(6), SY(5), (now / 180) & 1 ? C_RED : rgb(80, 0, 0)); t.fillRect(x + SX(41), y - SY(41), SX(6), SY(5), (now / 180) & 1 ? rgb(0, 0, 90) : rgb(60, 100, 255)); for (int i = 0; i < 2; i++) t.fillCircle(x + SX(18 + i * 48), y, SY(8), C_INK); break; }
    default: for (int i = 0; i < 26; i++) { const float f = i / 26.0f; t.fillCircle(bx + bw - SX(32) - (int)(f * SX(80)), gy - SY(26) + (int)(sinf(f * 5 + now / 300.0f) * SY(14)) + (int)(f * SY(34)), SY(9) - i / 5, rgb(150, 70, 200)); } break;
    }
    if (sign) { bar(t, bx - SX(6), by - SY(38), bw + SX(12), SY(38), C_INK); t.drawRect(bx - SX(6), by - SY(38), bw + SX(12), SY(38), (now / 300) & 1 ? C_YEL : C_WHITE); brandTitle(t, ai, bx + bw / 2, by - SY(32), bw - 2, 17, C_WHITE, C_BLACK, tone(st.body, -0.3f), SY(28)); }
}
void comeOnDown2(TFT_eSPI& t, uint32_t now) { bar(t, 0, H - SY(30), W, SY(30), C_RED); bar(t, 0, H - SY(30), W, 2, C_YEL); coverText(0, H - SY(30), W, SY(30)); bigC(t, F_BLOCK, W / 2, H - SY(22), "COME ON DOWN!", W - 16, 18 + (((now / 250) & 1) ? 1 : 0), C_WHITE, C_BLACK, rgb(120, 0, 0), 1); }
// 4. The owner, out front of his own place.
void localOwner(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    localLot(t, ad, ai, now); const float in = out3(prog(tt, 150, 600)); const int x = SX(66) - (int)((1 - in) * SX(190)) + (int)(sinf(now / 110.0f) * 2); squachy(t, wear(adOwner(ad.outfit)), x, H - SY(32), now, az(2.3f), true, VP::HANDS_UP);
    char s1[28], s2[32]; piece(ad.c, 0, s1, sizeof s1); piece(ad.c, 1, s2, sizeof s2);
    if (tt > 700 && tt < 2500) { starburst(t, SX(222), SY(136), SY(58), 14, C_RED, now / 500.0f); blockMid(t, F_BLOCK, SX(222), SY(136), s1, SX(98), SY(58), 23, C_WHITE); }
    if (tt >= 2500) { starburst(t, SX(222), SY(136), SY(58), 14, rgb(45, 108, 223), -(float)now / 600.0f); blockMid(t, F_BLOCK, SX(222), SY(136), s2, SX(100), SY(60), 21, C_WHITE); }
    comeOnDown2(t, now);
}
// 5. He kicks the price. The price was there first.
void localKick(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    const LocalSay& S = LOCAL_SAY[ai - 15]; localLot(t, ad, ai, now, false); const int gy = H - SY(32); const bool hit = tt > 1500; const float f = hit ? sinf((tt - 1500) / 90.0f) * expf(-(float)(tt - 1500) / 500.0f) : 0; const int cx = SX(222), y0 = SY(100), sway = (int)(f * SX(16));
    t.fillRect(cx - 3, SY(150), 7, gy - SY(150), rgb(110, 74, 40)); bar(t, cx - SX(74) + sway, y0, SX(148), SY(54), hit ? C_YEL : C_WHITE); t.drawRect(cx - SX(74) + sway, y0, SX(148), SY(54), C_INK); coverText(cx - SX(74), y0, SX(148), SY(54)); plainC(t, F_SHOUT, cx + sway, y0 + SY(14), hit ? S.now : S.was, SX(136), 26, hit ? C_RED : C_INK);
    squachy(t, wear(adOwner(ad.outfit)), SX(82), gy, now, az(2.3f), true, tt < 1100 ? VP::POINT : tt < 1900 ? VP::KICK : VP::SAD); if (hit && tt < 1900) starburst(t, SX(150), SY(170), SY(26), 9, C_WHITE, 0);
    if (tt < 1300) adSay(t, "WATCH ME KICK|THE PRICE!", SX(112), SY(18), SX(190), SX(110), SY(72), 16); else if (tt > 2200) adSay(t, S.ow, SX(112), SY(18), SX(190), SX(110), SY(72), 16);
    comeOnDown2(t, now);
}
// 6. The end card, on something solid.
void localCard(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    const AdStyle& st = AD_STYLE[ai]; drawBg(t, ad.bg, eng, now, 0, H); squachy(t, wear(ad.outfit), SX(66), H - SY(52), now, az(2.2f), false, VP::CHEER);
    const int x = SX(132), w = W - x; bar(t, x, 0, w, H - SY(46), tone(st.body, -0.7f)); bar(t, x, 0, 4, H - SY(46), st.accent); const int rc = x + w / 2; brandTitle(t, ai, rc, SY(12), w - 14, 23, C_WHITE, C_BLACK, C_BLACK, SY(52)); textBlock(t, F_NEWS, rc, SY(68), ad.tag, w - 18, slim() ? 12 : 16, C_WHITE, 5); adProp(t, ai, rc, SY(188), SY(46), now);
    bigNumber(t, ad.phone, H - SY(46), SY(46), now); if (tt < 700) starOutside(t, W / 2, H / 2, SY(4) + out3(prog(tt, 0, 700)) * SY(400), now / 300.0f, rgb(255, 233, 74), 0, H);
}
// 8. The map. He drew it himself.
void localMap(TFT_eSPI& t, uint8_t ai, uint32_t now, uint32_t tt, uint32_t ms) {
    const LocalSay& S = LOCAL_SAY[ai - 15]; t.fillRect(0, 0, W, H, rgb(250, 244, 220)); for (int y = SY(20); y < H; y += SY(18)) t.drawFastHLine(0, y, W, rgb(200, 220, 240));
    static const uint16_t CR[5] = { rgb(230, 50, 50), rgb(240, 150, 30), rgb(60, 170, 70), rgb(50, 110, 230), rgb(170, 70, 200) }; const char* h = "HOW TO FIND US"; const uint8_t hc = sfFit(F_BLOCK, h, W - 24, 22); int hx = (W - sfW(h, hc)) / 2; for (int i = 0; h[i]; i++) { char c[2] = { h[i], 0 }; ft(t, hx, SY(9) + (int)(sinf(now / 220.0f + i) * 3), c, CR[i % 5], hc); hx += sfW(c, hc); }
    static const int PX[4] = { 34, 118, 196, 278 }, PY[4] = { 98, 158, 96, 164 }; const float go = prog(tt, 500, ms - 1200) * 3; int wx = SX(PX[0]), wy = SY(PY[0]);
    for (int s = 0; s < 60; s++) { const float u = s / 20.0f; if (u > go) break; const int i = std::min(2, (int)u); const float f = u - i; wx = SX(PX[i]) + (int)((SX(PX[i + 1]) - SX(PX[i])) * f); wy = SY(PY[i]) + (int)((SY(PY[i + 1]) - SY(PY[i])) * ease(f)); if (s % 3 != 2) t.fillCircle(wx, wy, 1 + TS, rgb(120, 70, 40)); }
    for (int i = 0; i < 3; i++) if (go >= i + (i ? 0.02f : 0)) { const int cx = SX(PX[i + (i == 2 ? 1 : 0)]), cy = SY(PY[i + (i == 2 ? 1 : 0)]); if (i == 2 && go < 2.95f) break; const uint16_t c = CR[(ai + i * 2) % 5];
        if (i < 2) { t.fillRect(cx - SX(14), cy - SY(14), SX(28), SY(20), c); t.fillTriangle(cx - SX(18), cy - SY(14), cx + SX(18), cy - SY(14), cx, cy - SY(30), tone(c, -0.3f)); } else for (int d = -3; d <= 3; d++) { t.drawLine(cx - SX(18) + d, cy - SY(18), cx + SX(18) + d, cy + SY(18), C_RED); t.drawLine(cx + SX(18) + d, cy - SY(18), cx - SX(18) + d, cy + SY(18), C_RED); }
        const uint8_t lc = sfFit(F_ROUND, S.map[i], SX(104), 14); int lx = cx - sfW(S.map[i], lc) / 2; if (lx < 4) lx = 4; if (lx + sfW(S.map[i], lc) > W - 4) lx = W - 4 - sfW(S.map[i], lc); ft(t, lx, i == 2 ? cy - SY(40) : cy + SY(12), S.map[i], C_INK, lc); }
    if (go < 3) squachy(t, wear(ADS[ai].outfit), wx, wy + SY(4), now, 0.62f, false, VP::DANCE);
    plate(t, H - SY(32), SY(32), AD_OWN[ai].sub, F_NEWS, 17, C_WHITE, rgb(50, 110, 230));
}
// 9. The tube man, and the man who thinks he is the tube man.
void localTube(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now) {
    const AdStyle& st = AD_STYLE[ai]; localLot(t, ad, ai, now); const int bx = SX(222), by = H - SY(50); const uint16_t c = ai == 16 ? C_ORANGE : st.body; const float sw = sinf(now / 210.0f); int tx = bx, ty = by; float ax[2], ay[2]; ax[0] = ax[1] = bx; ay[0] = ay[1] = by;
    for (int i = 0; i < 34; i++) { const float f = i / 33.0f; tx = bx + (int)(sinf(f * 3.6f + now / 210.0f) * f * SX(34)); ty = by - (int)(f * SY(128)); t.fillCircle(tx, ty, SY(12) - (int)(f * SY(2)), i % 6 == 5 ? tone(c, -0.18f) : c); if (i == 22) { ax[0] = ax[1] = tx; ay[0] = ay[1] = ty; } }
    for (int s = 0; s < 2; s++) for (int i = 0; i < 14; i++) { const float f = i / 13.0f; t.fillCircle((int)ax[s] + (s ? 1 : -1) * (int)(f * SX(48)), (int)ay[s] - (int)(sinf(f * 3 + now / 130.0f + s * 2) * SY(22) * f), SY(6) - i / 4, c); }
    for (int s = -1; s <= 1; s += 2) { t.fillCircle(tx + s * SY(4), ty + SY(2), SY(3), C_WHITE); t.fillCircle(tx + s * SY(4), ty + SY(2), 1 + SY(1), C_INK); } t.fillEllipse(tx, ty + SY(10), SY(6), SY(3), C_INK); for (int i = 0; i < 6; i++) t.drawLine(tx - SY(6) + i * SY(2), ty - SY(9), tx - SY(9) + i * SY(3) + (int)(sw * 4), ty - SY(20), C_YEL);
    t.fillRoundRect(bx - SX(20), by - SY(4), SX(40), SY(16), 4, C_INK); squachy(t, wear(ad.outfit), SX(74) + (int)(sinf(now / 210.0f + 0.6f) * SX(12)), H - SY(48), now, az(2.2f), true, VP::HANDS_UP);
    bigNumber(t, ad.phone, H - SY(46), SY(46), now);
}
// 10. The correction. Legal made them.
void localFix(TFT_eSPI& t, const Ad& ad, uint8_t ai, uint32_t now, uint32_t tt) {
    (void)now; t.fillRect(0, 0, W, H, rgb(10, 30, 120)); bigC(t, F_NEWS, W / 2, SY(32), "A CORRECTION", W - 30, 24, C_WHITE, C_INK, C_INK, 1); t.fillRect(SX(40), SY(62), W - SX(80), 2, C_WHITE);
    textBlock(t, F_NEWS, W / 2, SY(76), LOCAL_SAY[ai - 15].fix, W - SX(30), slim() ? 16 : 20, C_WHITE, 5); if (tt > 2500) { const char* s = "WE REGRET NOTHING"; bigC(t, F_BLOCK, W / 2, SY(182), s, W - 40, 20, C_RED, C_WHITE, C_INK, 1); }
    char b[64]; snprintf(b, sizeof b, "%s. A SQUACHWARE COMPANY.", ad.name); smallPrint(t, b);
}

// ---- the secret one: the thing in your hand ----
void thisBoard(TFT_eSPI& t, const DetectionEngine& eng, int cx, int by, int w, uint32_t now, int deep) {
    const int h = w * 3 / 4, x = cx - w / 2, y = by - h, m = w / 14 + 2; t.fillRoundRect(x + 3, y + 4, w, h, m, C_INK); t.fillRoundRect(x, y, w, h, m, rgb(236, 196, 60)); t.fillRect(x + m, y + m, w - 2 * m, h - 2 * m, C_INK);
    for (int i = 0; i < 4; i++) t.fillCircle(x + ((i & 1) ? w - m / 2 - 1 : m / 2), y + ((i & 2) ? h - m / 2 - 1 : m / 2), m / 4 + 1, rgb(140, 110, 20));
    const int ix = x + m, iy = y + m, iw = w - 2 * m, ih = h - 2 * m; if (iw < 14 || !clipOn(t, ix, iy, iw, ih)) return;
    if (deep) { wash(t, iy, iy + ih, rgb(30, 14, 70), rgb(100, 30, 110)); clipOff(t); thisBoard(t, eng, cx - iw / 10, iy + ih - 2, iw * 72 / 100, now, deep - 1); }
    else { drawBg(t, (now / 1600) % 3 == 0 ? Settings::Background::SYNTHWAVE : (now / 1600) % 3 == 1 ? Settings::Background::DIGITAL : Settings::Background::STARFIELD, eng, now, iy, iy + ih); squachy(t, castHost(), cx, iy + ih - 2, now, ih * 0.0125f / K, true, VP::CHEER); clipOff(t); }
}
void adSecret(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t e) {
    uint32_t a = 0; auto shot = [&](uint32_t ms, uint32_t& tt) { tt = e - a; const bool in = e >= a && e < a + ms; a += ms; return in; }; uint32_t tt = 0;
    if (shot(4500, tt)) {   // the curtain (3), the board, its live screen (2)
        ribs(t, 0, H, PAL_HOT, now); beam(t, W / 2, 0, W / 2, SY(196), SX(14), SX(210), rgb(150, 60, 120)); pedestal(t, W / 2, SY(190), SX(190), SY(16), rgb(150, 150, 178)); thisBoard(t, eng, W / 2, SY(188), SX(170), now, 0);
        { const float k = ease(prog(tt, 700, 1900)); const int cw = (int)((1 - k) * W / 2); for (int s = 0; s < 2; s++) for (int x = 0; x < cw; x += SX(16)) { const int q = s ? W - x - SX(16) : x; t.fillRect(q, 0, SX(16), H - SY(34), rgb(150, 16, 40)); t.fillRect(q, 0, SX(5), H - SY(34), rgb(196, 30, 60)); } }
        bigC(t, F_SHOUT, W / 2, SY(10), tt < 1900 ? "INTRODUCING..." : "SQUACHWATCH!", W - 16, 32, C_YEL, C_INK, rgb(150, 0, 0), 3); plate(t, H - SY(34), SY(34), "THE DEVICE YOU'RE HOLDING.", F_NEWS, 19, C_WHITE, C_INK); return; }
    if (shot(4500, tt)) {   // three features you can check from where you are
        if (cutIn(t, tt)) return; ribs(t, 0, H, PAL_CAM, now); thisBoard(t, eng, SX(80), SY(180), SX(146), now, 0); static const char* const F[3] = { "HAS A SCREEN", "YOU'RE LOOKING AT IT", "IT'S LOOKING BACK" };
        for (int i = 0; i < 3; i++) if (tt > 500u + i * 1000u) { const int x = SX(162), y = SY(40) + i * SY(46); bar(t, x, y, W - x, SY(38), i == 2 ? C_RED : C_INK); bar(t, x, y, 4, SY(38), C_YEL); blockMid(t, F_NEWS, x + (W - x) / 2, y + SY(19), F[i], W - x - 16, SY(32), 18, C_WHITE); } plate(t, H - SY(34), SY(34), "ALL THREE FEATURES INCLUDED.", F_NEWS, 17, C_YEL, C_INK); return; }
    if (shot(4500, tt)) {
        if (cutIn(t, tt)) return; rays(t, W / 2, SY(110), rgb(70, 10, 60), rgb(110, 16, 90), now / 1500.0f); plainC(t, F_NEWS, W / 2, SY(20), "NOT $99. NOT $49. NOT ANYTHING.", W - 20, 18, C_WHITE); if (tt > 800) { starburst(t, W / 2, SY(122), SY(66), 18, C_RED, now / 1300.0f); bigC(t, F_SHOUT, W / 2, SY(102), "$0.00", W - 60, 48, C_YEL, C_INK, rgb(150, 0, 0), 4); } plate(t, H - SY(34), SY(34), tt > 2200 ? "YOU ALREADY BOUGHT IT." : "HOW IS THIS POSSIBLE?", F_SHOUT, 21, C_INK, C_YEL); return; }
    if (shot(4500, tt)) {
        if (cutIn(t, tt)) return; t.fillRect(0, 0, W, H, rgb(170, 120, 60)); for (int x = 0; x < W; x += SX(20)) t.fillRect(x, 0, SX(10), SY(196), rgb(150, 104, 50)); t.fillRect(0, SY(196), W, H, rgb(110, 70, 40)); squachy(t, castHost(), SX(82), H - SY(34), now, az(2.4f), true, VP::NONE); thisBoard(t, eng, SX(166), SY(196), SX(84), now, 1); adSay(t, tt < 2300 ? "I'M LOOKING AT IT|RIGHT NOW." : "SO ARE YOU.|HI.", SX(126), SY(20), SX(192), SX(112), SY(80), 15); plate(t, H - SY(34), SY(34), "YOU, REAL CUSTOMER*", F_BLOCK, 16, C_WHITE, rgb(45, 108, 223)); return; }
    if (shot(4500, tt)) {   // pull back. Keep pulling back
        const float z = fmodf(tt / 1500.0f, 1.0f); wash(t, 0, H, rgb(12, 10, 40), rgb(60, 20, 80)); const float s = 2.7f * powf(0.62f, z * 2); thisBoard(t, eng, W / 2, H / 2 + (int)(SX(130) * s * 3 / 8), (int)(SX(130) * s), now, 3); plate(t, 0, SY(28), "THIS AD IS IN THIS AD.", F_NEWS, 17, C_CYAN, C_INK); return; }
    if (shot(4000, tt)) {
        if (cutIn(t, tt)) return; ribs(t, 0, H, PAL_PURP, now); squachy(t, castHost(), W / 2, H - SY(68), now, az(1.6f), true, VP::POINT); bigC(t, F_SHOUT, W / 2, SY(8), "DON'T CALL.", W - 20, 30, C_YEL, C_INK, rgb(150, 0, 0), 3); bigNumber(t, "IT'S IN YOUR HAND", H - spH() - SY(47), SY(46), now); smallPrint(t, "OPERATORS ARE STANDING BY. IT'S YOU."); return; }
    if (cutIn(t, e - a)) return;
    t.fillRect(0, 0, W, H, rgb(6, 8, 30)); thisBoard(t, eng, W / 2, SY(136), SX(120), now, 0); bigC(t, F_SHOUT, W / 2, SY(148), "SQUACHWARE", W - 30, 34, C_WHITE, C_INK, C_PINK, 3); plainC(t, F_NEWS, W / 2, SY(192), "WE MADE THE ADS, TOO. SORRY.", W - 20, 17, C_YEL); smallPrint(t, "AD 24 OF 23. THAT'S NOT HOW NUMBERS WORK.");
}
// 7 (the spots: 6). The special scene's words, somewhere that isn't the point of it.
void sigSay(TFT_eSPI& t, uint8_t ai, const char* s, const Spk& k, int avoid) {
    static const uint8_t AT[23][3] = {   // x, y, how wide, in the 320 x 240 the scenes are drawn in, halved
        { 70, 6, 88 }, { 68, 6, 90 }, { 48, 80, 84 }, { 74, 68, 84 }, { 50, 78, 96 }, { 60, 6, 98 }, { 86, 56, 72 }, { 66, 78, 80 },
        { 60, 6, 90 }, { 66, 6, 90 }, { 60, 78, 90 }, { 60, 2, 98 }, { 62, 6, 94 }, { 4, 6, 90 }, { 70, 60, 86 },
        { 66, 72, 90 }, { 60, 68, 96 }, { 60, 78, 92 }, { 68, 6, 88 }, { 54, 78, 98 }, { 66, 6, 90 }, { 58, 78, 92 }, { 4, 88, 96 } };
    const uint8_t* a = AT[ai]; adSay(t, s, SX(a[0] * 2), SY(a[1] * 2), SX(a[2] * 2), k.cx + (SX(a[0] * 2) > k.cx ? headR(k) : -headR(k)), headMidY(k), 14);
}
inline uint32_t adSecretMs() { return 5 * 4500u + 2 * 4000u; }

// ---- the running order ----
// o0, o1: the stretch of its own clock the ad's special scene (S_SIG) plays.
enum : uint8_t { S_PROB, S_BEF, S_PITCH, S_WAIT, S_PRICE, S_PEOPLE, S_SIG, S_OPS, S_LATER, S_REVEAL, S_CUTS, S_PACK, S_TRY, S_EFFECTS, S_FAMILY, S_TAG, S_REAL, S_OWNER, S_KICK, S_CARD, S_MAP, S_TUBE, S_FIX };
struct Sc { uint8_t id; uint16_t ms, o0, o1; };
const Sc CUT_INFO[] = {
    { S_PROB, 4600, 0, 0 }, { S_BEF, 4000, 0, 0 },
    { S_PITCH, 5000, 0, 0 }, { S_WAIT, 4000, 0, 0 }, { S_PRICE, 4200, 0, 0 },
    { S_PEOPLE, 5400, 0, 0 }, { S_SIG, 4000, 11500, 13000 }, { S_OPS, 4200, 0, 0 }, { S_LATER, 5000, 0, 0 },
};
const Sc CUT_SPOT[] = {
    { S_REVEAL, 4000, 0, 0 }, { S_CUTS, 4800, 0, 0 }, { S_PACK, 5000, 0, 0 },
    { S_SIG, 4000, 9000, 10500 }, { S_TRY, 5500, 0, 0 }, { S_EFFECTS, 4500, 0, 0 }, { S_FAMILY, 4200, 0, 0 }, { S_TAG, 4000, 0, 0 },
};
const Sc CUT_LOCAL[] = {
    { S_REAL, 5500, 0, 0 }, { S_OWNER, 4200, 0, 0 }, { S_KICK, 4500, 0, 0 }, { S_CARD, 4200, 0, 0 },
    { S_SIG, 4000, 9000, 10500 }, { S_MAP, 4800, 0, 0 }, { S_TUBE, 4000, 0, 0 }, { S_FIX, 5000, 0, 0 },
};
inline const Sc* cutOf(uint8_t f, int& n) { if (f == F_INFO) { n = sizeof CUT_INFO / sizeof(Sc); return CUT_INFO; } if (f == F_SPOT) { n = sizeof CUT_SPOT / sizeof(Sc); return CUT_SPOT; } n = sizeof CUT_LOCAL / sizeof(Sc); return CUT_LOCAL; }
inline uint16_t adCutMs(const Ad& a) { int n; const Sc* c = cutOf(a.fmt, n); uint32_t m = 0; for (int i = 0; i < n; i++) m += c[i].ms; return (uint16_t)m; }
void adCut(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint8_t ai, uint32_t now, uint32_t e) {
    int n; const Sc* c = cutOf(ad.fmt, n); int i = 0; uint32_t tt = e;
    for (; i < n && tt >= c[i].ms; i++) tt -= c[i].ms;
    if (i >= n) { i = n - 1; tt = c[i].ms - 1; }
    const Sc& s = c[i]; const uint32_t ms = s.ms;
    if (s.id == S_SIG) { adSignature(t, eng, ad, ai, now, s.o0 + (uint32_t)((uint64_t)tt * (s.o1 - s.o0) / ms), s.o0, s.o1); return; }
    if (s.id != S_CARD && s.id != S_WAIT && s.id != S_LATER && s.id != S_TAG && cutIn(t, tt)) return;
    switch (s.id) {
    case S_PROB: infoProblem(t, ad, ai, now, tt, (float)tt / ms); break;      case S_BEF: infoBefore(t, eng, ad, ai, now, tt); break;
    case S_PITCH: infoPitch(t, eng, ad, ai, now, tt, ms); break;              case S_WAIT: infoWait(t, eng, ai, ad, now, tt); break;
    case S_PRICE: infoPrice(t, ad, ai, now, tt); break;                       case S_PEOPLE: infoPeople(t, ad, ai, now, tt, ms); break;
    case S_OPS: infoOperators(t, ad, ai, now, tt); break;                     case S_LATER: infoLater(t, ad, ai, now, tt, ms); break;
    case S_REVEAL: spotReveal(t, ai, now, tt); break;          case S_CUTS: spotCuts(t, ad, ai, now, tt, ms); break;
    case S_PACK: spotPack(t, ad, ai, now, tt); break;                         case S_TRY: spotTry(t, eng, ad, ai, now, tt, ms); break;
    case S_EFFECTS: spotEffects(t, ad, ai, now, tt); break;                   case S_FAMILY: spotFamily(t, ai, now, tt); break;
    case S_TAG: spotTag(t, ad, ai, now, tt); break;                           case S_REAL: localReal(t, ad, ai, now, tt, ms); break;
    case S_OWNER: localOwner(t, ad, ai, now, tt); break;                      case S_KICK: localKick(t, ad, ai, now, tt); break;
    case S_CARD: localCard(t, eng, ad, ai, now, tt); break;                   case S_MAP: localMap(t, ai, now, tt, ms); break;
    case S_TUBE: localTube(t, ad, ai, now); break;                            default: localFix(t, ad, ai, now, tt); break;
    }
}
