// SquachWatch-CYD -- the inside of the alert card: what it is, how near, what
// to do about it, and, for something that came along with you, the way it took.
//
// Included by alert_skin.cpp, inside its namespace: every window style calls
// cardBody() for the space in its frame, and the plain card (alert_card_plain.h)
// for the whole panel. Everything here is in panel pixels, laid out from the
// box it is given: across, upright, or the small cut.

// ---- each kind: its icon fitted to the picture box, how serious, where to look ----
enum Look : uint8_t { L_NONE, L_BAG, L_FACE, L_PUMP, L_SKY, L_ROOM, L_DOOR, L_POCKET, L_LIST, L_SHELF, L_ROOF, L_NIGHT, L_VEST, L_POLE, L_CAR, L_LAMP };
struct Kind { uint8_t size; int8_t dx, dy; uint8_t tone; Look look; const char* where; };   // size, dx, dy: the icon, in 1/100ths of the box; tone: 0 calm, 1 worth a look, 2 serious
static const Kind& kindOf(DetectionType t) {
    static const Kind KIND[21] = {
        { 80, 0, 0, 0, L_NONE, "NOT SURE YET" },
        { 86, 3, 1, 2, L_POLE, "ON A POLE BY THE ROAD" },            // FLOCK
        { 90, -21, 11, 2, L_VEST, "ON A VEST, CHEST HIGH" },         // AXON, when it is only a guess (police_card.h otherwise)
        { 69, -3, 0, 2, L_FACE, "ON SOMEBODY'S FACE" },              // META
        { 68, 4, 9, 2, L_PUMP, "IN THE CARD SLOT" },                 // SKIMMER
        { 79, 1, 1, 2, L_LAMP, "HIGH ON A STREET LIGHT" },           // RAVEN
        { 72, -3, 9, 1, L_BAG, "BAGS, COATS, UNDER THE CAR" },       // AIRTAG
        { 66, 1, -9, 1, L_SKY, "UP. LISTEN FOR A BUZZ" },            // DRONE
        { 77, 17, -8, 2, L_CAR, "ON A CAR ROOF OR A POLE" },         // ALPR
        { 77, 0, 3, 1, L_ROOM, "SHELVES, CLOCKS, SMOKE ALARMS" },    // CAMERA
        { 92, 1, 1, 1, L_BAG, "BAGS, COATS, UNDER THE CAR" },        // SAMSUNG_TAG
        { 78, -3, 1, 1, L_BAG, "BAGS, COATS, UNDER THE CAR" },       // GOOGLE_TAG
        { 90, -1, -28, 1, L_BAG, "BAGS, COATS, UNDER THE CAR" },     // TILE
        { 91, 0, 1, 1, L_DOOR, "BESIDE A FRONT DOOR" },              // RING
        { 75, 0, 6, 2, L_POCKET, "A POCKET OR A BACKPACK" },         // DEAUTH
        { 88, -9, -26, 2, L_LIST, "IN YOUR PHONE'S WIFI LIST" },     // EVILTWIN
        { 88, 1, 39, 0, L_SHELF, "ON A STORE SHELF OR WALL" },       // IBEACON
        { 82, 0, -1, 2, L_POCKET, "A POCKET OR A BACKPACK" },        // HACKER
        { 77, 0, 17, 0, L_ROOF, "ON A ROOF OR A METER" },            // LORAWAN
        { 79, 4, 4, 1, L_LIST, "IN YOUR PHONE'S WIFI LIST" },        // MINE
        { 98, 1, -19, 1, L_NIGHT, "A SHELF OR A NIGHTSTAND" },       // LISTENER
    };
    const uint8_t i = (uint8_t)t; return KIND[i < 21 ? i : 0];
}

static uint32_t s_cardAge = 0;   // since the card came up
struct Q { uint16_t bg, text, muted, hot, good, warn, slab, tone; };   // tone: how serious, as a color
static Q qOf(const Card& c, const K& k) {
    Q q; q.bg = k.bg; q.text = k.text; q.muted = k.muted; q.hot = k.accent; q.good = k.good; q.warn = k.warn;
    const bool light = luma(k.bg) > 140;
    q.slab = light ? P.lav : mix565(k.bg, P.lav, 0.17f); if (q.slab == k.bg) q.slab = P.indigo;
    const uint8_t tn = c.verdict == Verdict::FOLLOWING ? 2 : kindOf(c.type).tone;
    q.tone = light ? (tn == 2 ? P.rose : tn ? P.mauve : P.plum2) : tn == 2 ? P.rose2 : tn ? P.gold : P.aqua;
    return q;
}

// ---- lettering (card_text.h) ----
static int tx1(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int z, int maxW = 10000) { return CardText::small(t, x, y, s, c, z, maxW); }
static int tw1(const char* s, int z) { return CardText::smallW(s, z); }
static int bigW(const char* s, int cap, int maxW) { return CardText::bigW(s, cap, maxW); }
static int bigT(TFT_eSPI& t, int x, int y, const char* s, int cap, int maxW, uint16_t c, int at = 0, int outline = 0, uint16_t oc = 0) { return CardText::big(t, x, y, s, cap, maxW, c, at, outline, oc); }
static int fitZ(const char* s, int maxW, int zMax) { int z = zMax; while (z > 1 && tw1(s, z) > maxW) z--; return z; }   // the biggest letters that fit
// Words wrapped into a box at the biggest size that fits it.
static void wrapFit(TFT_eSPI& t, int x, int y, int w, int h, const char* s, uint16_t c, int zMax) {
    for (int z = zMax; z >= 1; z--) {
        const int cols = (w + z) / (6 * z), lh = 9 * z + (z > 1 ? 1 : 0); int lines = 0; if (cols < 8) continue;
        for (int pass = 0; pass < 2; pass++) {
            const char* p = s; int n = 0;
            while (*p) { int m = (int)strlen(p); if (m > cols) { m = cols; while (m > 1 && p[m] != ' ') m--; if (m <= 1) m = cols; }
                if (pass) { char b[64]; snprintf(b, sizeof b, "%.*s", m > 63 ? 63 : m, p); if ((n + 1) * lh - 1 <= h + 1) tx1(t, x, y + (h - lines * lh) / 2 + n * lh + 1, b, c, z); }
                p += m; while (*p == ' ') p++; n++; }
            if (!pass) { lines = n; if (lines * lh - 1 > h && z > 1) break; }
        }
        if (lines * lh - 1 <= h || z == 1) return;
    }
}

// ---- pieces ----
static void bars4(TFT_eSPI& t, int x, int y, int rssi, int hh, const Q& q) {   // four phone bars, hh tall
    const int n = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -77 ? 2 : 1, bw = hh * 30 / 100 < 2 ? 2 : hh * 30 / 100;
    for (int i = 0; i < 4; i++) { const int b = hh * (i + 1) / 4; t.fillRect(x + i * (bw + (bw > 5 ? 2 : 1)), y + hh - b, bw, b, i < n ? q.tone : mix565(q.bg, q.muted, 0.5f)); }
}
static int bars4W(int hh) { const int bw = hh * 30 / 100 < 2 ? 2 : hh * 30 / 100; return 4 * bw + 3 * (bw > 5 ? 2 : 1); }
static void heroIcon(SC& s, const Card& c, int cx, int cy, int r, uint16_t bg) {
    const Kind& g = kindOf(c.type); const uint16_t keep = Theme::BG; Theme::BG = bg;
    const int ix = cx + g.dx * r / 100, iy = cy + g.dy * r / 100, is = r * g.size / 100;
    if (c.type == DetectionType::HACKER && s_gadget) Theme::drawGadgetIcon(s.t, s_gadget, ix, iy, is); else Theme::drawTypeIcon(s.t, c.type, ix, iy, is);
    Theme::BG = keep;
}
// Where to look for it: a small drawing with the spot blinking. 48 x 48.
static void lookPic(SC& s, Look lk, int cx, int y, float k, uint32_t now, const Q& q) {
    TFT_eSPI& t = s.t; const uint16_t a = mix565(q.slab, q.text, 0.42f), b = mix565(q.slab, q.text, 0.72f), d = mix565(q.slab, q.text, 0.2f); int hx = 0, hy = 24;
    auto R = [&](float x0, float y0, float w, float h, uint16_t c) { t.fillRect(cx + (int)lroundf(x0 * k), y + (int)lroundf(y0 * k), (int)fmaxf(1, lroundf(w * k)), (int)fmaxf(1, lroundf(h * k)), c); };
    auto O = [&](float x0, float y0, float w, float h, float r, uint16_t c) { t.fillRoundRect(cx + (int)lroundf(x0 * k), y + (int)lroundf(y0 * k), (int)lroundf(w * k), (int)lroundf(h * k), (int)lroundf(r * k), c); };
    auto D = [&](float x0, float y0, float r, uint16_t c) { t.fillCircle(cx + (int)lroundf(x0 * k), y + (int)lroundf(y0 * k), (int)lroundf(r * k), c); };
    auto T = [&](float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) { t.fillTriangle(cx + (int)lroundf(x0 * k), y + (int)lroundf(y0 * k), cx + (int)lroundf(x1 * k), y + (int)lroundf(y1 * k), cx + (int)lroundf(x2 * k), y + (int)lroundf(y2 * k), c); };
    switch (lk) {
        case L_BAG:    O(-7, 0, 14, 12, 6, a); O(-4, 3, 8, 8, 4, q.slab); O(-16, 7, 32, 39, 9, a); R(-16, 22, 32, 1.5f, d); O(-11, 26, 22, 15, 3, b); R(-11, 30, 22, 1.5f, a); R(-20, 18, 4, 20, d); R(16, 18, 4, 20, d); hx = 6; hy = 35; break;
        case L_FACE:   O(-15, 2, 30, 38, 13, a); R(-6, 38, 12, 8, a); O(-22, 42, 44, 8, 4, a); O(-14, 15, 12, 9, 3, d); O(2, 15, 12, 9, 3, d); R(-2, 18, 4, 2, d); R(-6, 32, 12, 2, d); hx = 13; hy = 16; break;
        case L_PUMP:   O(-15, 1, 25, 45, 3, a); R(-11, 6, 17, 11, d); R(-8, 9, 11, 1.5f, b); R(-8, 13, 7, 1.5f, b); O(-11, 22, 17, 13, 2, b); R(-8, 27, 11, 2.5f, d); R(-19, 44, 33, 4, a); R(12, 10, 3, 24, b); R(10, 32, 5, 3, b); O(9, 6, 9, 7, 2, b); hx = 3; hy = 28; break;
        case L_SKY:    T(-22, 36, 0, 24, 22, 36, b); R(-17, 35, 34, 13, a); R(-4, 38, 8, 10, d); R(-12, 38, 5, 5, d); R(8, 38, 5, 5, d); R(-20, 6, 12, 3, d); R(-16, 3, 7, 4, d); R(10, 14, 11, 3, d); hx = 3; hy = 8; break;
        case L_ROOM:   R(-22, 0, 44, 1.5f, a); O(-6, 1, 16, 5, 2, b); R(-22, 20, 24, 2.5f, a); R(-20, 9, 4, 11, d); R(-15, 11, 4, 9, a); R(-10, 8, 4, 12, d); D(-1, 14, 6, b); D(-1, 14, 4, d); O(2, 32, 20, 13, 3, a); O(-20, 32, 20, 13, 3, a); R(-22, 45, 44, 2, d); hx = ((now / 1500) & 1) ? 2 : -1; hy = ((now / 1500) & 1) ? 4 : 14; break;
        case L_DOOR:   R(-17, 1, 24, 46, a); R(-14, 4, 18, 43, d); R(-11, 8, 5, 12, a); R(-4, 8, 5, 12, a); D(1, 28, 1.6f, b); R(-22, 46, 44, 2, a); O(11, 18, 7, 13, 2, b); hx = 14; hy = 22; break;
        case L_POCKET: case L_VEST: D(0, 6, 6, a); O(-9, 13, 18, 19, 4, a); R(-8, 30, 6, 16, a); R(2, 30, 6, 16, a); R(-13, 15, 4, 15, a); R(9, 15, 4, 15, a); R(-24, 46, 48, 1.5f, d); if (lk == L_VEST) { hy = 18; break; } O(-17, 14, 9, 17, 3, b); hx = 6; hy = 31; break;
        case L_POLE:   R(-1, 4, 3, 42, a); R(-16, -1, 16, 5, b); O(2, 5, 15, 9, 2, b); R(-22, 46, 44, 2, d); hx = 14; hy = 9; break;
        case L_CAR:    O(-23, 27, 46, 12, 3, a); O(-12, 17, 24, 13, 4, a); R(-8, 20, 7, 7, d); R(1, 20, 7, 7, d); D(-13, 40, 5, b); D(13, 40, 5, b); O(-9, 11, 9, 6, 2, b); R(-22, 46, 44, 2, d); hx = -5; hy = 13; break;
        case L_LAMP:   R(8, 2, 3, 44, a); R(-12, 2, 22, 3, a); O(-16, 4, 11, 5, 2, b); O(4, 11, 12, 9, 2, b); R(-22, 46, 44, 2, d); hx = 10; hy = 15; break;
        case L_LIST:   O(-14, 0, 28, 47, 4, a); R(-11, 5, 22, 36, q.bg); for (int i = 0; i < 4; i++) { R(-9, 8 + i * 8, 12, 2.5f, i == 1 || i == 2 ? b : d); R(6, 8 + i * 8, 3, 3, i == 1 || i == 2 ? b : d); } R(-3, 43, 6, 2, d); hx = 8; hy = 26; break;
        case L_SHELF:  for (int i = 0; i < 3; i++) R(-21, 13 + i * 15, 42, 2.5f, a); { static const int8_t G[9][3] = { { -18, 5, 8 }, { -11, 7, 6 }, { 4, 4, 9 }, { -17, 20, 8 }, { -5, 22, 6 }, { 6, 20, 8 }, { -19, 36, 7 }, { -8, 35, 8 }, { 7, 37, 6 } }; for (auto& g : G) R(g[0], g[1], 5, g[2], g[0] & 1 ? b : d); } hx = 15; hy = 9; break;
        case L_ROOF:   T(-20, 26, 0, 12, 20, 26, b); R(-16, 25, 32, 21, a); R(-4, 33, 8, 13, d); R(8, 4, 1.5f, 14, b); R(-22, 46, 44, 2, d); hx = 9; hy = 4; break;
        case L_NIGHT:  R(-4, 28, 26, 3, b); R(-2, 31, 3, 15, a); R(17, 31, 3, 15, a); R(1, 34, 16, 8, d); O(-23, 24, 15, 22, 3, a); O(-23, 20, 15, 8, 3, b); T(9, 7, 3, 17, 19, 17, b); R(10, 17, 2, 11, a); O(-1, 20, 7, 8, 3, b); hx = 2; hy = 21; break;
        default: break;
    }
    const uint32_t ph = now % 1000; const int px = cx + (int)lroundf(hx * k), py = y + (int)lroundf(hy * k);
    if (ph < 700) t.drawCircle(px, py, (int)(3 * k + ph * 6 * k / 700), mix565(q.slab, q.tone, 1 - ph / 800.0f));
    t.fillCircle(px, py, (int)fmaxf(2, 3 * k), q.tone); t.fillCircle(px, py, (int)fmaxf(1, 1.3f * k), q.text);
}
// The picture box: the device, then where to look for it, three seconds each.
static void hero(SC& s, const Card& c, int x, int y, int w, int h, const Clk& ck, const Q& q) {
    TFT_eSPI& t = s.t; const uint16_t slab = luma(q.bg) > 140 ? mix565(q.slab, q.tone, 0.2f) : mix565(P.night, q.tone, 0.27f);
    t.fillRect(x, y, w, h, slab); const int z = h >= 120 ? 2 : 1; const Kind& g = kindOf(c.type);
    {   // corner marks in its color, like a viewfinder
        const int L = h / 7, th = z; for (int i = 0; i < 4; i++) { const int cx = i & 1 ? x + w - L : x, cy = i & 2 ? y + h - th : y; t.fillRect(cx, cy, L, th, q.tone); t.fillRect(i & 1 ? x + w - th : x, i & 2 ? y + h - L : y, th, L, q.tone); }
    }
    const uint32_t cyc = s_cardAge % 6400; Q q2 = q; q2.slab = slab;
    if (h >= 56 && g.look != L_NONE && cyc >= 3200) { lookPic(s, g.look, x + w / 2, y + 4 * z, (h - 17 * z) / 50.0f, ck.amb, q2); tx1(t, x + (w - tw1("LOOK HERE", z)) / 2, y + h - 10 * z, "LOOK HERE", q.tone, z); return; }
    const bool wide = (0x3C398u >> (int)c.type) & 1; const int r = wide ? (int)fminf(w * 0.47f, h * 0.62f) : (w < h ? w : h) * 46 / 100, cx = x + w / 2, cy = y + h / 2 + (c.type == DetectionType::DRONE ? (int)lroundf(sinf(ck.amb / 300.0f) * r / 14) : 0);
    { const uint32_t ph = ck.amb % 1600; for (int i = 0; i < 2; i++) { const float f = fmodf(ph / 1600.0f + i * 0.5f, 1); const int rr = (int)(r * (0.55f + f * 0.6f)); if (rr < h / 2 - 1 && rr < w / 2 - 1) t.drawCircle(cx, y + h / 2, rr, mix565(slab, q.tone, 0.5f * (1 - f))); } }
    heroIcon(s, c, cx, cy, r, slab);
}
static void graph(SC& s, const Card& c, int x, int y, int w, int h, const Clk& ck, const Q& q, int z) {
    TFT_eSPI& t = s.t; t.fillRect(x, y, w, h, q.slab);
    const int N = Detection::SPARK_N, n = c.sparkN; const uint16_t under = mix565(q.slab, q.tone, 0.34f); int ox = -1, oy = 0;
    auto Y = [&](int v) { v = v < -100 ? -100 : v > -40 ? -40 : v; return y + h - 3 - (v + 100) * (h - 17 * z) / 60; };
    if (n < 2) {   // just heard: a line at how strong it is, filling in
        const int gy = Y(c.rssi); for (int a = x + 4; a < x + w - 6; a += 6) t.fillRect(a, gy, 3, 1, under); ox = x + w - 6; oy = gy;
    } else for (int i = 0; i < n; i++) {
        const int gx = x + w - 6 - (n - 1 - i) * (w - 11) / (N - 1), gy = Y(c.spark[i]);
        if (ox >= 0) for (int a = ox; a <= gx; a++) { const int b = oy + (gy - oy) * (a - ox) / (gx > ox ? gx - ox : 1); t.drawFastVLine(a, b, y + h - b, under); t.fillRect(a, b - 1, 1, 1 + z, q.tone); }
        ox = gx; oy = gy;
    }
    t.fillCircle(ox, oy, ((ck.amb / 400) & 1) ? 3 * z : 2 * z, q.text);
    tx1(t, x + 3, y + 3, "LAST MINUTE", q.muted, z, w - 6);
}
static void sureLine(SC& s, const Card& c, int x, int y, int maxW, int zMax, const Q& q) {   // y: its bottom edge
    TFT_eSPI& t = s.t; int z = zMax; while (z > 1 && 22 * z + tw1(c.match, z) > maxW) z--; y -= 7 * z; const uint16_t on = c.confLevel >= 2 ? q.good : c.confLevel ? q.warn : q.hot;
    for (int k = 0; k < 3; k++) t.fillCircle(x + (3 + k * 7) * z, y + 3 * z, (int)(2.6f * z), k <= c.confLevel ? on : mix565(q.bg, q.muted, 0.5f));
    tx1(t, x + 23 * z, y, c.match, q.text, z, maxW - 22 * z);
}
static int chip(TFT_eSPI& t, int rx, int y, const char* w, uint16_t c, uint16_t ink, int z) {   // right-aligned, filled; returns its left edge
    const int cw = tw1(w, z) + 8 * z; t.fillRoundRect(rx - cw, y, cw, 11 * z, 3 * z, c); tx1(t, rx - cw + 4 * z, y + 2 * z, w, ink, z); return rx - cw;
}
// Where to look, and what to do, in a panel.
static void todo(SC& s, const Card& c, int x, int y, int w, int h, const Q& q, int z, int zb) {
    TFT_eSPI& t = s.t; t.fillRect(x, y, w, h, q.slab); t.fillRect(x, y, 3 * z, h, q.tone);
    const Kind& g = kindOf(c.type); const int lx = x + 8 * z, lw = w - 11 * z; int top = y + 3;
    if (h >= 28 * z && g.look != L_NONE && (w >= 160 || h >= 50)) { const int zl = h >= 60 * z ? fitZ(g.where, lw - 36 * zb, zb) : z, e = tx1(t, lx, y + 4 * z, "LOOK: ", q.muted, zl); tx1(t, e, y + 4 * z, g.where, q.tone, zl, x + w - 3 - e); top = y + 4 * z + 9 * zl; }
    wrapFit(t, lx, top, lw, y + h - 2 - top, c.todo ? c.todo : "", q.text, z + 1);
}

// ---- the card for something that came along: the route it took with you ----
static void route(SC& s, const Card& c, int x, int y, int w, int h, const Clk& ck, const Q& q, int z) {
    TFT_eSPI& t = s.t; t.fillRect(x, y, w, h, q.slab); const int n = c.nStops; if (!n) return;
    int nx[Detection::STOPS_N], ny[Detection::STOPS_N]; const int L = x + 24 * z, R = x + w - 30 * z;
    for (int i = 0; i < n; i++) { nx[i] = n == 1 ? (L + R) / 2 : L + (R - L) * ((c.stops[i].pos * 3 + i * 1000 * 5 / (n - 1)) / 8) / 1000; ny[i] = y + h * (i & 1 ? 38 : 62) / 100; }
    const int seg = n - 1; const float walk = seg ? fminf(1.0f, (ck.amb % 5200) / 3800.0f) * seg : 0;
    auto at = [&](float p, float& px, float& py) { int i = (int)p; if (i >= seg) i = seg - 1; const float f = p - i, e = f * f * (3 - 2 * f); px = nx[i] + (nx[i + 1] - nx[i]) * f; py = ny[i] + (ny[i + 1] - ny[i]) * e; };
    for (int i = 0; i < seg; i++) {   // footprints, one side then the other
        const int len = nx[i + 1] - nx[i], m = len / (7 * z);
        for (int j = 1; j < m; j++) { const float p = i + (float)j / m; float px, py; at(p, px, py); const bool past = p <= walk; t.fillRect((int)px - z, (int)py + (j & 1 ? -2 * z : z), 3 * z, 2 * z, past ? q.tone : mix565(q.slab, q.muted, 0.55f)); }
        if (c.stops[i + 1].leg[0] && len > tw1(c.stops[i + 1].leg, z) + 24 * z) { const int mx = (nx[i] + nx[i + 1]) / 2 - tw1(c.stops[i + 1].leg, z) / 2, my = i & 1 ? y + h * 22 / 100 : y + h * 74 / 100; tx1(t, mx + (i & 1 ? 8 : 6) * z, my - 3 * z, c.stops[i + 1].leg, q.muted, z); }
    }
    for (int i = 0; i < n; i++) {
        const bool here = i == n - 1 && c.hereLast, low = !(i & 1); const uint16_t col = here ? q.tone : q.text;
        if (here) { const uint32_t ph = ck.amb % 1300; t.drawCircle(nx[i], ny[i], (5 + (int)(ph * 9 / 1300)) * z, mix565(q.slab, q.tone, 1 - ph / 1300.0f)); }
        t.fillCircle(nx[i], ny[i], 5 * z, col); t.fillCircle(nx[i], ny[i], 3 * z, q.slab); t.fillCircle(nx[i], ny[i], here ? 2 * z : z, col);
        const char* pl = here ? "YOU, NOW" : c.stops[i].place; int lx = nx[i] - tw1(pl, z) / 2; if (lx < x + 3) lx = x + 3; if (lx + tw1(pl, z) > x + w - 3) lx = x + w - 3 - tw1(pl, z);
        int tx = nx[i] - tw1(c.stops[i].time, z) / 2; if (tx + tw1(c.stops[i].time, z) > x + w - 3) tx = x + w - 3 - tw1(c.stops[i].time, z);
        const int ly = low ? ny[i] + 8 * z : ny[i] - 24 * z; tx1(t, lx, ly, pl, col, z); if (ly + 17 * z <= y + h) tx1(t, tx, ly + 9 * z, c.stops[i].time, q.muted, z);
    }
    if (seg) { float px, py; at(walk < seg ? walk : seg - 0.001f, px, py); const float hop = walk < seg ? fabsf(sinf(ck.amb / 110.0f)) * 4 * z : 0; heroIcon(s, c, (int)px, (int)(py - 11 * z - hop), 11 * z, q.slab); }
}
static void followBody(SC& s, const Card& c, int x, int y, int w, int h, const Clk& ck, const Q& q) {
    TFT_eSPI& t = s.t; const bool tall = w < h * 12 / 10, mini = !tall && h < 112; const float u = tall ? fminf(w / 232.0f, h / 220.0f) : mini ? fminf(w / 236.0f, h / 72.0f) : fminf(w / 306.0f, h / 160.0f);
    const int g = (int)fmaxf(3, 4 * u), z = u >= 1.8f ? 2 : 1, zb = u >= 1.25f ? 2 : z, rt = x + w - g; int ty = y + g; char b[40];
    const int hA = mini ? h - g : tall ? (int)(60 * u) : (int)(h * 0.29f), hC = (int)fmaxf(34 * z, h * (tall ? 0.24f : zb > z ? 0.255f : 0.21f));
    const int hw = tall ? hA * 95 / 100 : hA * 11 / 10; hero(s, c, x + g, ty, hw, hA - 2, ck, q); const int tx = x + g + hw + 2 * g, tw = rt - tx;
    const char* rg = !strncmp(c.range, "VERY ", 5) ? c.range + 5 : c.range; const uint16_t tc = c.trendUp ? q.good : q.muted;
    snprintf(b, sizeof b, "WITH YOU %s", c.ticks[2].label);
    if (tall || mini) {   // three lines, one under the other
        const int c1 = (int)(15 * u), c2 = (int)(18 * u), c3 = (int)(11 * u); bigT(t, tx, ty, c.typeLabel, c1, tw, q.text); bigT(t, tx, ty + c1 + (int)(5 * u), b, c2, tw, q.tone);
        const int yy = ty + c1 + c2 + (int)(11 * u), rw = bigW(rg, c3, tw); bigT(t, tx, yy, rg, c3, tw, q.text); bars4(t, tx + rw + g, yy, c.rssi, c3, q); tx1(t, tx + rw + g + bars4W(c3) + 2 * g, yy + c3 / 2 - 4 * z + 1, c.trend, tc, z);
    } else {
        const int rw = (int)(66 * u), bh = (int)(13 * u); bars4(t, rt - bars4W(bh), ty + 1, c.rssi, bh, q); bigT(t, rt - bars4W(bh) - g, ty + 1, rg, bh, rw, q.text, 2); tx1(t, rt - tw1(c.trend, zb), ty + bh + (int)(6 * u), c.trend, tc, zb);
        bigT(t, tx, ty + 1, c.typeLabel, (int)(15 * u), rt - rw - 2 * g - tx, q.text); bigT(t, tx, ty + (int)(21 * u), b, (int)(20 * u), tw - tw1(c.trend, zb) - 2 * g, q.tone);
    }
    if (mini) return;
    ty += hA + g - 2; const int chipY = w < 160 ? ty : ty + g; if (w < 160 && c.owner[0]) ty += 13;   // the sticks: the chip above the route, not on it
    const int rh = y + h - g - hC - g - ty; route(s, c, x + g, ty, w - 2 * g, rh, ck, q, z);
    if (c.owner[0]) { snprintf(b, sizeof b, c.ownerAway ? "OWNER %s" : "%s", c.owner); chip(t, x + 2 * g + tw1(b, z) + 8 * z, chipY, b, c.ownerAway ? q.tone : q.muted, q.bg, z); }
    todo(s, c, x + g, y + h - g - hC, w - 2 * g, hC, q, z, zb);
}

// ---- the card itself ----
static void cardBody(SC& s, const Card& c, int x, int y, int w, int h, const Q& q, const Clk& ck, bool chrome) {   // chrome: the window's own title already says NEW or MET
    TFT_eSPI& t = s.t;
    if (c.verdict == Verdict::FOLLOWING && c.nStops) { followBody(s, c, x, y, w, h, ck, q); return; }
    const bool tall = w < h * 12 / 10, mini = !tall && h < 112; const float u = tall ? fminf(w / 232.0f, h / 220.0f) : mini ? fminf(w / 236.0f, h / 76.0f) : fminf(w / 306.0f, h / 160.0f);
    const int g = (int)fmaxf(3, 4 * u), z = u >= 1.8f ? 2 : 1, zb = u >= 1.25f ? 2 : z, rt = x + w - g;
    const int hA = mini ? h - g : tall ? (int)(h * 0.36f) : (int)(h * 0.46f), hw = tall ? w * 40 / 100 : hA; int ty = y + g;
    hero(s, c, x + g, ty, hw, hA - g, ck, q); const int tx = x + g + hw + 2 * g, tw = rt - tx;
    // the tag: NEW, something worth saying about it (NOW SURE, AT NIGHT), or who it is when it has been met
    const char* tag = c.verdict == Verdict::NEW ? (strcmp(c.met, "NEVER MET") ? c.met : chrome ? "" : c.verdictWord) : c.verdict == Verdict::MET ? c.met : c.verdictWord;
    int nameW = tw; if (tag[0] && !tall) { const int cx = chip(t, rt, ty + 1, tag, c.verdict == Verdict::NEW ? q.tone : c.verdict == Verdict::MET ? q.good : q.hot, q.bg, z); nameW = cx - g - tx; }
    const char* nm = bigW(c.typeLabel, (int)(19 * u), 9999) <= nameW * 13 / 10 ? c.typeLabel : c.typeShort;
    bigT(t, tx, ty + (int)(1 * u), nm, (int)(19 * u), nameW, q.text);
    const int ry = ty + (int)(26 * u), rc = (int)((tall ? 23 : 27) * u); const int bh = (int)(22 * u), bw = bars4W(bh) + 2 * g;
    const int rgW = bigW(c.range, rc, tw - bw); bigT(t, tx, ry, c.range, rc, tw - bw, q.tone);
    bars4(t, tx + rgW + 2 * g, ry + rc - bh, c.rssi, bh, q);
    const char* tr = c.trendUp ? "GETTING CLOSER" : !strcmp(c.trend, "FARTHER") ? "GETTING FARTHER" : "HOLDING STEADY";
    if (tall) { if (tag[0]) { const int cw = tw1(tag, z) + 8 * z; chip(t, tx + cw < rt ? tx + cw : rt, ty + hA - g - 12 * z, tag, c.verdict == Verdict::MET ? q.good : q.tone, q.bg, z); } ty += hA + 1; const int zs = 22 * zb + tw1(c.match, zb) <= w - 2 * g ? zb : z; sureLine(s, c, x + g, ty + 7 * zs, w - 2 * g, zs, q); ty += 7 * zs + 5; }
    else { sureLine(s, c, tx, y + hA - 1, tw, zb, q); ty += hA; }
    if (mini) { tx1(t, tx, ry + rc + (int)(6 * u), tr, c.trendUp ? q.good : q.muted, z, tw); return; }
    const int end = y + h - g;
    const int hC = (int)((end - ty) * (tall ? 0.42f : zb > z ? 0.53f : 0.47f)), hB = end - ty - hC - g;
    const int gw = tall ? w - 2 * g : (w - 2 * g) * 55 / 100; const int gh = tall ? hB - (int)(20 * u) : hB;
    graph(s, c, x + g, ty, gw, gh, ck, q, z);
    const int bx = tall ? x + g : x + g + gw + 2 * g, bw2 = rt - bx; int by = tall ? ty + gh + 4 : ty + 1;
    const int tc = (int)((tall ? 13 : c.ownerRow[0] ? 12 : 14) * u); const bool slim = w < 160; bigT(t, bx, by, tr, tc, tall && !slim ? bw2 * 55 / 100 : bw2, c.trendUp ? q.good : q.text);
    if (slim) {}   // no room beside it for who
    else if (tall) tx1(t, rt - (tw1(c.who, z) < bw2 * 42 / 100 ? tw1(c.who, z) : bw2 * 42 / 100), by + tc / 2 - 3, c.who, q.muted, z, bw2 * 42 / 100);
    else {
        by += tc + (int)(5 * u); const int room = (ty + hB - by) / (9 * z); const char* ow = c.ownerRow[0] ? c.ownerRow : nullptr;
        if (room > 0) wrapFit(t, bx, by, bw2, room > 1 && !ow ? 18 * z : 9 * z, c.who, q.muted, ow ? z : zb);
        if (room > 1 && ow) { const int e = tx1(t, bx, by + 9 * z + 1, "OWNER ", q.muted, z); tx1(t, e, by + 9 * z + 1, ow, c.ownerAway ? q.tone : q.text, z, rt - e); }
    }
    todo(s, c, x + g, end - hC, w - 2 * g, hC, q, z, zb);
}
