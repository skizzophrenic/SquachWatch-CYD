// SquachWatch-CYD - NEWSROOM: GREETZ and CHOPPER 1337.
//
// GREETZ is a 1980s cracktro: copper bars, a chrome logo, a cube, a ball of
// dots and a scroller that thanks what the board really caught tonight. Its
// meter is the live count of radio packets. CHOPPER 1337 flies over a voxel
// landscape where each peak is a real guest, and a taller one is a stronger
// signal. Both are drawn by code: the one table here is 1 KB of hills.
#pragma once

// GREETZ_MS and CHOPPER_MS live in ui_signal.cpp, by the other lengths.

// A colour as the 8-bit frame keeps it, with a small ordered dither (d 0..3)
// so a slope of colour does not turn into steps.
inline uint8_t c332d(uint16_t c, int d) {
    int r = (c >> 11) + d, g = ((c >> 5) & 63) + 2 * d, b = (c & 31) + 2 * d;
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return (uint8_t)(((r >> 2) << 5) | ((g >> 3) << 2) | (b >> 3));
}
inline int dith(int x, int y) { return ((x ^ y) & 1) * 2 + (y & 1); }
// A row of one colour, dithered when the frame's own pixels are at hand.
void ditherRow(TFT_eSPI& t, int y, uint16_t c) {
    if (y < 0 || y >= H) return;
    if (!s_fb) { t.drawFastHLine(0, y, W, c); return; }
    uint8_t* p = s_fb + (size_t)y * s_fbW; const uint8_t a = c332d(c, dith(0, y)), b = c332d(c, dith(1, y));
    const uint32_t v = (a | b << 8) * 0x00010001u; int x = 0;
    if (!((uintptr_t)p & 3)) for (; x + 4 <= s_fbW; x += 4) *(Four*)(p + x) = v;
    for (; x < s_fbW; x++) p[x] = (x & 1) ? b : a;
}
// Round the rainbow: h in turns.
uint16_t rainbow(float h) {
    h -= floorf(h); h *= 6;
    auto ch = [](float v) { v = fabsf(fmodf(v, 6.0f) - 3.0f) - 1.0f; return (uint8_t)(255 * (v < 0 ? 0 : v > 1 ? 1 : v)); };
    return rgb(ch(h), ch(h + 4), ch(h + 2));
}

// ---- GREETZ --------------------------------------------------------------------
constexpr uint16_t G_BG = rgb(4, 2, 18);
// A line of show lettering in chrome: gold over pink, with a shine crossing it.
void chromeText(TFT_eSPI& t, uint8_t code, int cx, int y, const char* s, uint32_t segT) {
    const int w = sfW(s, code), h = sfCap(code) > 0 ? sfCap(code) : 1, d = std::max(1, (int)(1.5f * K));
    const int shine = (int)((segT / 6) % (uint32_t)(w + 2 * W / 3));
    sfNow(t, cx - w / 2 + d, y + d, s, C_BLACK, code, -30000, 30000);
    const ShowFonts::Size& z = sfSz(code);
    int x = cx - w / 2;
    for (const char* p = s; *p; p++) {
        const char c = sfCh(code, s, p); if (c < 32 || c >= 127) continue;
        const ShowFonts::G& g = sfG(z, c);
        if (g.w) sfRuns(z, g, [&](int r, int rx, int n) {
            const float k = (float)(g.yo + r) / h;
            const uint16_t col = k < 0.52f ? mix565(rgb(255, 250, 190), rgb(255, 150, 20), k < 0 ? 0 : k * 1.9f) : mix565(rgb(110, 10, 90), rgb(255, 70, 170), k > 0.9f ? 1.0f : (k - 0.52f) * 2.6f);
            const int gx = x + g.xo + rx, gy = y + g.yo + r;
            t.drawFastHLine(gx, gy, n, col);
            int a = cx - w / 2 + shine - r, b = a + (int)(12 * K);      // the shine leans with the letters
            if (a < gx) a = gx;
            if (b > gx + n) b = gx + n;
            if (b > a) t.drawFastHLine(a, gy, b - a, C_WHITE);
        });
        x += g.adv;
    }
}
// How busy the air is: packets in each of the last fourteen eighths of a second.
constexpr uint8_t PKT_N = 14;
uint8_t s_pkt[PKT_N]; uint8_t s_pktI = 0; uint32_t s_pktAt = 0, s_pktLast = 0;
void packetTick(uint32_t now) {
    if (now - s_pktAt < 125) return;
    const uint32_t n = wifiFramesSeen() + advertsSeen();
    uint32_t d = now - s_pktAt > 1000 ? 0 : n - s_pktLast;             // the first look: nothing to compare with
#if !defined(ESP32)
    d = (uint32_t)(30 * fabsf(sinf(now * 0.0031f) * sinf(now * 0.0013f + 1)));   // the emulator has no radio
#endif
    s_pktLast = n; s_pktAt = now;
    s_pkt[s_pktI] = (uint8_t)(d > 255 ? 255 : d); s_pktI = (uint8_t)((s_pktI + 1) % PKT_N);
}
// "GREETZ TO DRONE, AIRTAG AND DOORBELL."
void greetzLine(char* b, size_t n) {
    size_t o = (size_t)snprintf(b, n, "GREETZ TO ");
    if (!s_guestN) o += (size_t)snprintf(b + o, n - o, "NOBODY. IT'S JUST US TONIGHT");
    for (uint8_t i = 0; i < s_guestN && o + 60 < n; i++)
        o += (size_t)snprintf(b + o, n - o, "%s%s", i == 0 ? "" : i + 1 == s_guestN ? " AND " : ", ", s_guest[i].title);
    snprintf(b + o, n - o, ".   NO GREETZ TO THE CHARGE-ONLY CABLE. YOU KNOW WHAT YOU DID.   GREETZ TO EVERYBODY WHO HELD THE BOOT BUTTON TODAY.   ");
}
void segGreetz(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    const float T = segT / 1000.0f, k = std::min(W / 320.0f, H / 240.0f);
    const int sea = H - SY(34);                                         // where the water starts
    if (s_pull) s_pull();
    t.fillRect(0, 0, W, H, G_BG);
    for (int i = 0; i < 90; i++) {                                      // stars, the quick ones bright
        const float v = 0.06f + unit(i) * 0.34f;
        const int x = W - 1 - (int)(fmodf(unit(i + 500) + T * v, 1.0f) * W), y = SY(8) + (int)(unit(i + 900) * SY(154));
        t.drawPixel(x, y, mix565(rgb(40, 30, 90), C_WHITE, (v - 0.06f) * 2.9f));
    }
    // Copper bars, sliding over and under each other: the far ones first.
    static const uint16_t BAR[5] = { rgb(255, 40, 60), rgb(255, 170, 20), rgb(40, 220, 90), rgb(40, 140, 255), rgb(200, 60, 255) };
    const int half = std::max(4, (int)(8 * k));
    // The logo's place, worked out first: the bars go dim behind it, or their
    // stripes and its own could not be told apart.
    const int bob = (int)(5 * k * sinf(T * 2.2f));
    const uint8_t lc = sfFit(F_SHOUT, slim() ? "HACK THE" : "HACK THE PLANET", W - (slim() ? SX(40) : SX(30)), 34); const int lh = sfCap(lc);
    const int ly = (slim() ? (int)(16 * k) : SY(24)) + bob, lb = slim() ? (int)(22 * k) + bob + 2 * lh : ly + lh, soft = std::max(4, (int)(9 * k));
    auto lit = [&](int y) { const int away = y < ly ? ly - y : y > lb ? y - lb : 0; return away >= soft ? 1.0f : 0.16f + 0.84f * away / soft; };
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 5; i++) {
        const float a = T * 1.5f + i * 0.7f; if ((cosf(a) > 0) != (pass == 1)) continue;
        const int y = SY(70) + (int)(SY(44) * sinf(a));
        for (int j = -half; j <= half; j++) {
            const float q = 1.0f - fabsf((float)j) / (half + 1);
            t.drawFastHLine(0, y + j, W, mix565(G_BG, q > 0.8f ? mix565(BAR[i], C_WHITE, (q - 0.8f) * 3.5f) : mix565(G_BG, BAR[i], q), lit(y + j)));
        }
    }
    const int gy = SY(112), R = (int)(38 * k);
    {   // a ball of dots: the back half, then the front
        const int cx = W - SX(58);
        const float ca = cosf(T * 1.1f), sa = sinf(T * 1.1f), cb = cosf(T * 0.7f), sb = sinf(T * 0.7f);
        float at[64][3];
        for (int i = 0; i < 64; i++) {
            const float a = i * 2.399963f, y0 = 1 - 2 * (i + 0.5f) / 64, r = sqrtf(1 - y0 * y0), x0 = r * cosf(a), z0 = r * sinf(a), z1 = x0 * sa + z0 * ca;
            at[i][0] = x0 * ca - z0 * sa; at[i][1] = y0 * cb - z1 * sb; at[i][2] = y0 * sb + z1 * cb;
        }
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 64; i++) {
            const float x = at[i][0], y = at[i][1], z = at[i][2];
            if ((z > 0) != (pass == 1)) continue;
            const float q = (z + 1) / 2; const int rr = std::max(1, (int)((1 + q * 3) * k));
            t.fillCircle(cx + (int)(x * R), gy + (int)(y * R), rr, mix565(rgb(60, 10, 90), C_PINK, q));
            if (q > 0.6f) t.drawPixel(cx + (int)(x * R) - 1, gy + (int)(y * R) - 1, C_WHITE);
        }
    }
    {   // a cube, with tonight's first guest shut inside
        const int cx = SX(58); int16_t P[8][2];
        const float ca = cosf(T * 0.9f), sa = sinf(T * 0.9f), cb = cosf(T * 0.6f), sb = sinf(T * 0.6f);
        for (int i = 0; i < 8; i++) {
            const float x0 = (i & 1) ? 1 : -1, y0 = (i & 2) ? 1 : -1, z0 = (i & 4) ? 1 : -1;
            const float x = x0 * ca - z0 * sa, z1 = x0 * sa + z0 * ca, y = y0 * cb - z1 * sb, z = y0 * sb + z1 * cb, f = 92 * k / (3.6f + z);
            P[i][0] = (int16_t)(cx + x * f); P[i][1] = (int16_t)(gy + y * f);
        }
        if (s_guestN) iconFor(t, s_guest[0].type, s_guest[0].title, cx, gy, (int)(17 * k));
        for (int i = 0; i < 8; i++) for (int j = i + 1; j < 8; j++) { const int e = i ^ j; if (e != 1 && e != 2 && e != 4) continue;
            t.drawLine(P[i][0], P[i][1], P[j][0], P[j][1], C_CYAN); t.drawLine(P[i][0] + 1, P[i][1], P[j][0] + 1, P[j][1], C_CYAN); }
    }
    {   // the logo: one line, or two where the panel is narrow
        const int e = std::max(2, (int)(2 * k));                        // a black edge all round it
        auto logo = [&](int y, const char* s) {
            const int x = W / 2 - sfW(s, lc) / 2;
            for (int i = 0; i < 8; i++) { static const int8_t OX[8] = { -1, 0, 1, -1, 1, -1, 0, 1 }, OY[8] = { -1, -1, -1, 0, 0, 1, 1, 1 }; sfNow(t, x + OX[i] * e, y + OY[i] * e, s, C_BLACK, lc, -30000, 30000); }
            chromeText(t, lc, W / 2, y, s, segT);
        };
        if (slim()) { logo(ly, "HACK THE"); logo((int)(22 * k) + bob + lh, "PLANET"); }
        else logo(ly, "HACK THE PLANET");
    }
    {   // the packets, live
        packetTick(now);
        const int bw = std::max(3, (int)(8 * k)), st = bw + std::max(1, (int)(2 * k)), x0 = W / 2 - PKT_N * st / 2, base = slim() ? sea - (int)(62 * k) - 8 * TS : SY(158), seg = std::max(2, (int)(3 * k));
        int top = 8; for (uint8_t v : s_pkt) if (v > top) top = v;
        for (uint8_t i = 0; i < PKT_N; i++) {
            const int n = 1 + s_pkt[(s_pktI + i) % PKT_N] * 8 / top;
            for (int j = 0; j < n; j++) t.fillRect(x0 + i * st, base - j * seg, bw, seg - 1, j > 6 ? C_RED : j > 3 ? C_YEL : C_GRN);
        }
        if (!tiny()) txtNow(t, W / 2 - 9 * 6 * TS, base + seg + 2, "PACKETS, RIGHT NOW", C_MUTE, TS);
    }
    {   // the scroller: every letter on its own wave
        char m[300]; greetzLine(m, sizeof m);
        const uint8_t c = sf(F_ARCADE, 14); const int len = (int)strlen(m), cell = sfW("W", c) + std::max(1, (int)(2 * k)), total = (len + W / cell + 1) * cell;
        const int off = (int)(T * 96 * W / 320 * (slim() ? 1.25f : 1.0f)) % total - W;
        const int wy = sea - sfCap(c) - (int)(12 * k), d = std::max(1, (int)(1.2f * k));
        for (int i = std::max(0, off / cell - 1); i < len; i++) {
            const int x = i * cell - off; if (x > W) break;
            if (x < -cell || m[i] == ' ') continue;
            const char one[2] = { m[i], 0 }; const int y = wy + (int)(9 * k * sinf(x * 0.03f / k + T * 3.4f));
            sfNow(t, x + d, y + d, one, C_BLACK, c, -30000, 30000);
            sfNow(t, x, y, one, rainbow((float)x / W + T * 0.15f), c, -30000, 30000);
        }
    }
    // The water: the picture above it again, upside down, darker and rippling.
    t.fillRect(0, sea, W, H - sea, rgb(0, 14, 60));
    if (s_push) { s_pull(); }
    if (s_fb && s_fbW == W) for (int y = 0; sea + y < H; y++) {
        const int sy = sea - 1 - y; if (sy < 0) break;
        const uint8_t* src = s_fb + (size_t)sy * W; uint8_t* dst = s_fb + (size_t)(sea + y) * W;
        const int dx = (int)lroundf(2.5f * k * sinf(y * 0.55f / k + T * 5));
        for (int x = 0; x < W; x++) { int sx = x + dx; if (sx < 0) sx = 0; if (sx >= W) sx = W - 1; const uint8_t v = s_dim[s_dim[src[sx]]]; dst[x] = (uint8_t)((v & 3) < 1 ? v | 1 : v); }
    }
    if (s_push) s_push();
    t.drawFastHLine(0, sea, W, rgb(90, 150, 255));
}

// ---- CHOPPER 1337 ---------------------------------------------------------------
// The hills: 32 x 32 heights that wrap round, 8 map squares to a step.
const uint8_t LAND[32 * 32] PROGMEM = {
    4,2,0,0,0,0,0,13,20,16,9,1,0,0,0,0,0,0,3,13,20,24,26,26,25,25,24,20,17,17,15,9,
    7,5,0,0,0,0,3,13,18,16,10,4,0,0,0,0,0,0,3,9,14,19,24,26,26,25,24,21,19,19,17,11,
    12,9,3,0,0,3,9,13,15,15,15,12,8,6,3,1,1,1,2,3,4,11,19,25,28,26,24,24,22,22,21,15,
    16,13,9,7,7,10,12,14,14,16,20,21,19,16,13,9,8,5,1,0,0,7,15,24,28,28,29,28,25,23,21,17,
    14,12,10,8,9,13,15,16,17,18,23,26,25,22,18,13,11,7,0,0,1,6,15,25,29,31,32,30,26,21,17,14,
    4,3,2,3,7,11,14,17,19,20,23,24,21,18,15,10,7,6,2,0,2,10,19,26,29,29,29,24,19,13,8,5,
    0,0,0,0,3,7,10,15,19,18,18,15,9,7,7,3,1,3,5,4,6,15,24,27,28,26,20,12,4,0,0,0,
    0,0,0,0,0,2,7,13,16,13,8,2,0,0,0,0,0,0,4,8,13,20,27,29,29,23,11,0,0,0,0,0,
    0,0,0,0,0,0,6,11,14,10,2,0,0,0,0,0,0,0,2,9,17,23,29,30,30,22,6,0,0,0,0,0,
    0,0,0,0,0,4,9,13,15,11,4,0,0,0,0,0,3,2,4,9,14,20,25,26,26,19,5,0,0,0,0,0,
    0,0,0,0,4,10,15,17,17,14,10,7,3,5,8,10,10,8,6,6,7,11,16,17,17,12,2,0,0,0,0,0,
    0,0,2,8,13,16,18,19,18,18,18,17,16,17,19,17,15,13,8,2,1,1,2,3,3,3,2,2,2,0,0,0,
    5,6,10,15,17,18,18,16,15,17,20,22,23,25,26,24,21,18,11,3,0,0,0,0,0,0,0,4,7,6,5,5,
    19,18,18,19,18,15,10,7,6,9,15,20,25,28,30,32,32,27,16,6,0,0,0,0,0,0,0,2,7,10,12,17,
    37,33,28,25,20,12,2,0,0,0,10,19,27,31,34,39,42,35,21,10,0,0,0,0,0,0,0,2,8,15,22,32,
    49,47,41,33,25,14,0,0,0,0,2,18,31,37,40,44,47,39,26,15,5,0,0,0,0,0,0,2,9,20,33,44,
    52,52,48,38,29,16,0,0,0,0,0,17,33,40,43,47,49,41,28,18,9,0,0,0,0,0,0,3,10,23,39,49,
    51,50,46,35,25,15,3,0,0,0,1,18,32,37,39,41,42,37,27,20,13,3,0,0,0,0,1,5,11,23,37,47,
    47,46,41,30,19,15,9,0,0,0,9,21,32,33,29,28,27,25,23,24,22,12,2,0,0,1,4,8,14,23,34,43,
    41,40,35,27,20,16,13,9,6,9,16,25,32,29,20,13,11,12,17,25,28,20,11,3,0,1,5,9,14,21,30,38,
    36,35,31,26,23,19,17,16,16,18,21,27,31,24,11,1,0,0,10,22,28,25,19,9,3,5,8,11,14,19,26,33,
    36,33,28,23,21,20,20,24,26,26,26,26,25,16,4,0,0,0,4,18,26,28,25,19,16,15,15,16,18,20,24,31,
    36,31,22,16,15,16,20,28,34,32,28,24,18,9,0,0,0,0,1,15,24,29,32,31,29,27,23,22,21,21,23,30,
    32,27,17,8,5,11,20,30,34,32,28,24,16,6,0,0,0,0,0,11,22,30,36,39,41,37,30,25,22,21,23,29,
    29,25,16,4,0,8,21,30,33,31,27,23,16,6,0,0,0,0,0,9,21,30,36,43,46,42,33,26,22,22,24,28,
    31,25,16,8,7,14,22,29,32,31,28,22,13,2,0,0,0,0,0,5,15,23,30,36,39,35,28,22,17,18,22,28,
    32,26,18,17,21,22,24,27,28,27,25,18,8,0,0,0,0,0,0,0,3,11,16,21,24,21,16,12,9,11,17,26,
    28,27,25,27,29,28,23,21,20,19,17,14,8,0,0,0,0,0,0,0,0,0,5,7,8,6,4,2,0,4,12,22,
    24,27,30,30,32,27,20,15,13,12,9,11,9,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,8,19,
    21,22,23,22,21,20,16,13,12,10,8,7,5,0,0,0,0,0,0,0,0,0,0,1,2,1,0,1,1,3,10,18,
    15,14,11,8,6,8,11,13,14,12,7,3,0,0,0,0,0,0,0,0,2,5,6,10,12,12,11,11,12,11,13,15,
    8,6,1,0,0,0,4,13,18,14,7,1,0,0,0,0,0,0,0,8,14,17,19,21,21,21,20,18,16,16,14,11
};
// Where the guests' peaks stand on the map, round the middle of the circle he flies.
const uint8_t PEAK_AT[GUEST_CAP][2] = { { 118, 120 }, { 146, 150 }, { 100, 156 }, { 142, 116 } };
int peakH(const Guest& g) { const int h = 44 + (g.rssi + 95) * 6 / 5; return h < 36 ? 36 : h > 98 ? 98 : h; }   // the stronger, the taller
// One line of his at a time, 4.6 s each.
const char* chopperSay(uint8_t i, char* b, size_t n) {
    int8_t top = -1; for (uint8_t g = 0; g < s_guestN; g++) if (top < 0 || s_guest[g].rssi > s_guest[top].rssi) top = (int8_t)g;
    switch (i) {
        case 0:  return "Channel 1337 has a helicopter now. We made it worse. It flies.";
        case 1:  if (top < 0) return "No signals down there. Just hills. I drew the hills.";
                 if (s_guest[top].type == DetectionType::DRONE) return "That tall one is a drone. We are also a drone. Awkward.";
                 snprintf(b, n, "That tall one is %s. Tall is loud. It never stops.", s_guest[top].title); return b;
        case 2:  return "We're out of fuel. It's a drawing of fuel. We're fine.";
        default: return "Can't land. Nobody drew a place to land.";
    }
}
// The land, a row of it at a time from the near end to the far.
struct Land {
    TFT_eSPI& t;
    int step, cols, lit;
    uint8_t ph[GUEST_CAP], by[64];     // the peaks' heights, and which of them reach each eighth of the map each way
    uint16_t col[2][24][6];            // what each height looks like at six distances, plain and on a grid line
    uint8_t px[2][24][4]; int pxOf;    // at the distance pxOf, as the frame's own bytes, each way they are dithered
    int16_t yb[161];                   // how high each column has been drawn so far
};
const int LAND_TOP = 63;               // no higher than this without a peak
// A peak's shape by squared distance / 16: a bell, in 1/64ths.
const uint8_t BELL[32] = { 64, 54, 45, 38, 31, 26, 22, 18, 15, 13, 11, 9, 8, 6, 5, 4, 4, 3, 3, 2, 2, 2, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0 };
QUICK void landRow(Land& l, int32_t mx, int32_t my, int32_t sx, int32_t sy, int32_t yq, int32_t tiltQ, int32_t persQ, int fog) {
    const bool fb = s_fb && s_fbW == W;
    if (fb && l.pxOf != fog) {
        l.pxOf = fog;
        for (int g = 0; g < 2; g++) for (int h = 0; h < 24; h++) for (int d = 0; d < 4; d++) l.px[g][h][d] = c332d(l.col[g][h][fog], d);
    }
    int cell = -1, a = 0, ab = 0, b = 0, bb = 0;
    for (int c = 0; c < l.cols; c++, mx += sx, my += sy, yq += tiltQ) {
        const int wx = (mx >> 8) & 255, wy = (my >> 8) & 255; const uint8_t near = l.by[(wy >> 5) * 8 + (wx >> 5)];
        if (!near && ((yq - LAND_TOP * persQ) >> 8) >= l.yb[c]) continue;      // behind what is there already, whatever its height
        const int ix = (mx >> 11) & 31, iy = (my >> 11) & 31, fx = (mx >> 3) & 255, fy = (my >> 3) & 255;
        if (iy * 32 + ix != cell) {
            cell = iy * 32 + ix;
            const uint8_t *r0 = LAND + iy * 32, *r1 = LAND + ((iy + 1) & 31) * 32; const int ix1 = (ix + 1) & 31;
            a = pgm_read_byte(r0 + ix); ab = pgm_read_byte(r0 + ix1) - a; a *= 256;
            b = pgm_read_byte(r1 + ix); bb = pgm_read_byte(r1 + ix1) - b; b *= 256;
        }
        const int up = a + ab * fx, dn = b + bb * fx;
        int h = (up * 256 + (dn - up) * fy) >> 16; bool spot = false;
        if (near) for (uint8_t g = 0; g < GUEST_CAP; g++) if (near >> g & 1) {
            const int ddx = wx - PEAK_AT[g][0], ddy = wy - PEAK_AT[g][1], d2 = ddx * ddx + ddy * ddy;
            if (d2 < 512) { const int e = (l.ph[g] * BELL[d2 >> 4] >> 6) + h / 4; if (e > h) h = e; if (g == l.lit && d2 < 150) spot = true; }
        }
        int y = (int)((yq - h * persQ) >> 8); if (y < 0) y = 0;
        if (y >= l.yb[c]) continue;
        const bool grid = (wx & 7) == 0 || (wy & 7) == 0; const int hi = std::min(23, h / 4), x = c * l.step, n = l.yb[c] - y;
        l.yb[c] = (int16_t)y;
        uint16_t cc = l.col[grid][hi][fog];
        if (spot) cc = mix565(cc, rgb(255, 255, 200), 0.4f);
        if (!fb) { l.t.fillRect(x, y, l.step, n, cc); continue; }
        uint8_t d0 = l.px[grid][hi][dith(c, 0)], d1 = l.px[grid][hi][dith(c, 1)];
        if (spot) { d0 = c332d(cc, dith(c, 0)); d1 = c332d(cc, dith(c, 1)); }
        const int w = std::min(l.step, W - x);
        uint8_t* p = s_fb + (size_t)y * W + x;
        for (int q = 0; q < n; q++, p += W) { const uint8_t v = ((y + q) & 1) ? d1 : d0; p[0] = v; for (int i = 1; i < w; i++) p[i] = v; }
    }
}
void segChopper(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const float T = segT / 1000.0f, a = T * 0.16f + 0.6f, sn = sinf(a), cs = cosf(a);
    const float px = 122 + 78 * sn, py = 140 + 78 * cs, tilt = sinf(T * 0.55f) * 0.13f, bob = sinf(T * 1.3f) * 3;
    const int B = H - STRIP_H, hz = B * 30 / 100, F = std::max(W, H) / 2;
    const uint16_t sky0 = rgb(16, 6, 58), sky1 = rgb(170, 36, 104);
    // Sky, stars and a striped sun going down.
    const int skyB = std::min(B, hz + SY(40));
    if (skyB < B) t.fillRect(0, skyB, W, B - skyB, sky1);
    if (s_pull) s_pull();
    for (int y = 0; y < skyB; y++) { const float q = (float)y / (hz + SY(24)); ditherRow(t, y, mix565(sky0, sky1, q > 1 ? 1 : q)); }
    if (s_push) s_push();
    const int pan = (int)(a * F);
    for (int i = 0; i < 40; i++) { const int x = (int)(unit(i) * 2 * W) - pan % (2 * W); t.drawPixel((x + 2 * W) % (2 * W), (int)(unit(i + 60) * hz * 0.75f), mix565(sky0, C_WHITE, unit(i + 9))); }
    { const int R = SY(24), sx = ((int)(W * 0.95f) - pan) % (2 * W), mx = (sx + 2 * W) % (2 * W) - W / 4;
      for (int j = -R; j <= R; j++) { if (j > R / 8 && ((j * 24 / R) % 6) < 2) continue; const int q = (int)sqrtf((float)(R * R - j * j)); t.drawFastHLine(mx - q, hz - SY(6) + j, 2 * q, mix565(rgb(255, 240, 120), rgb(255, 60, 120), (float)(j + R) / (2 * R))); } }
    Land l = { t, (W + 159) / 160, 0, s_guestN ? (int)(segT / 4000) % s_guestN : -1, {}, {}, {}, {}, -1, {} };
    l.cols = (W + l.step - 1) / l.step;
    for (int h = 0; h < 24; h++) {
        const float q = h / 23.0f;
        const uint16_t c = h == 0 ? rgb(10, 30, 110) : q < 0.3f ? mix565(rgb(30, 10, 90), rgb(150, 20, 160), q * 3.3f) : q < 0.75f ? mix565(rgb(150, 20, 160), rgb(255, 80, 80), (q - 0.3f) * 2.2f) : mix565(rgb(255, 80, 80), rgb(255, 225, 120), (q - 0.75f) * 4);
        for (int f = 0; f < 6; f++) { l.col[0][h][f] = mix565(c, sky1, f * 0.18f); l.col[1][h][f] = mix565(mix565(c, C_CYAN, 0.38f), sky1, f * 0.18f); }
    }
    uint8_t* const ph = l.ph;
    for (uint8_t g = 0; g < s_guestN; g++) {      // a peak reaches 22 each way
        ph[g] = (uint8_t)peakH(s_guest[g]);
        for (int y = (PEAK_AT[g][1] - 22) >> 5; y <= (PEAK_AT[g][1] + 22) >> 5; y++) for (int x = (PEAK_AT[g][0] - 22) >> 5; x <= (PEAK_AT[g][0] + 22) >> 5; x++) l.by[y * 8 + x] |= (uint8_t)(1 << g);
    }
    for (int c = 0; c < l.cols; c++) l.yb[c] = (int16_t)B;
    // Front to back, each column keeping the highest it has drawn so far.
    if (s_pull) s_pull();
    const float edge = (float)W / (2 * F);
    float dz = 1;
    for (float z = 8; z < 170; z += dz, dz *= 1.018f) {
        const float ex = edge * z;
        const int32_t mx = (int32_t)((px - cs * ex - sn * z + 512) * 256), my = (int32_t)((py + sn * ex - cs * z + 512) * 256);
        const int32_t sx = (int32_t)(2 * cs * ex * 256 / l.cols), sy = (int32_t)(-2 * sn * ex * 256 / l.cols);
        const int fog = z < 50 ? 0 : std::min(5, (int)((z - 50) / 23) + 1);
        const float pers = F * 0.8f / z, y0 = (112 + bob) * pers + hz - SY(8);
        const int32_t persQ = (int32_t)(pers * 256), y0Q = (int32_t)(y0 * 256), tiltQ = (int32_t)(tilt * l.step * 256);
        landRow(l, mx, my, sx, sy, y0Q - tiltQ * (l.cols / 2), tiltQ, persQ, fog);
    }
    if (s_push) s_push();
    // A flag on every peak. The near ones choose first; a far one that would
    // sit on another moves up, or goes without.
    const uint32_t beat = CHOPPER_MS / 4, into = segT % beat; const uint8_t li = (uint8_t)std::min<uint32_t>(3, segT / beat);
    const bool words = into < (tiny() ? 2700u : beat), him = !tiny() || !words;
    const int dialW = tiny() || slim() ? 0 : 6 * TS * 11 + 10, dialB = 8 * TS * 2 + 24 + 2 * (8 * TS + 3);
    if (him) { uint8_t ord[GUEST_CAP], used = 0; float zs[GUEST_CAP], qs[GUEST_CAP]; int16_t box[GUEST_CAP][4];
      for (uint8_t g = 0; g < s_guestN; g++) { const float dx = PEAK_AT[g][0] - px, dy = PEAK_AT[g][1] - py; zs[g] = -dx * sn - dy * cs; qs[g] = dx * cs - dy * sn; ord[g] = g; }
      std::sort(ord, ord + s_guestN, [&](uint8_t l, uint8_t r) { return zs[l] < zs[r]; });
      const uint8_t lc = tiny() ? sf(F_NEWS, 8) : sfPx(F_ROUND, TS > 1 ? 14 : 10); const int lh = sfCap(lc) + 6, minY = 8 * TS * 2 + 20;
      for (uint8_t i = 0; i < s_guestN; i++) {
          const uint8_t g = ord[i]; if (zs[g] < 20) continue;
          const int x = W / 2 + (int)(qs[g] / zs[g] * F), y = (int)((112 + bob - ph[g]) * F * 0.8f / zs[g]) + hz - SY(8) + (int)(tilt * (x - W / 2));
          if (x < 0 || x > W) continue;
          const uint16_t c = kindOf(s_guest[g].type).c; const int lw = sfW(s_guest[g].title, lc) + 8;
          int lx = x - lw / 2; if (lx > W - lw - 2) lx = W - lw - 2; if (lx < 2) lx = 2;
          int ly = std::max(minY, y - SY(14) - lh);
          if (ly < dialB && lx < dialW) lx = dialW;
          auto clash = [&] { for (uint8_t k = 0; k < used; k++) if (lx < box[k][0] + box[k][2] + 2 && lx + lw + 2 > box[k][0] && ly < box[k][1] + lh + 2 && ly + lh + 2 > box[k][1]) return true; return false; };
          while (ly > minY && clash()) ly = std::max(minY, ly - 4);
          if (clash()) continue;
          box[used][0] = (int16_t)lx; box[used][1] = (int16_t)ly; box[used][2] = (int16_t)lw; box[used++][3] = 0;
          for (int yy = ly + lh; yy < y; yy++) { bool in = false; for (uint8_t k = 0; k + 1 < used; k++) if (x >= box[k][0] && x < box[k][0] + box[k][2] && yy >= box[k][1] && yy < box[k][1] + lh) in = true; if (!in) t.drawPixel(x, yy, c); }
          t.fillRect(lx, ly, lw, lh, C_INK); t.drawRect(lx, ly, lw, lh, c); ft(t, lx + 4, ly + 3, s_guest[g].title, c, lc);
      } }
    // The dials.
    if (!tiny() && !slim()) {
        char b[20]; const int lh = 8 * TS + 3, y0 = 8 * TS * 2 + 24;
        t.fillRect(4, y0 - 2, 6 * TS * 11 + 4, 2 * lh + 2, C_INK);
        snprintf(b, sizeof b, "HDG %03d", (int)(720 - a * 57.3f) % 360); txt(t, 6, y0, b, C_GRN, TS);
        snprintf(b, sizeof b, "ALT %d FT", 1337 + (int)(bob * 9)); txt(t, 6, y0 + lh, b, C_GRN, TS);
        for (int i = -5; i <= 5; i++) { const int x = W * 2 / 3 + SX(i * 13) - (int)(a * 130) % SX(13); t.drawFastVLine(x, 6, (i & 1) ? SY(7) : SY(4), C_GRN); }
        const int cy = B / 2 - SY(6); t.drawFastHLine(W / 2 - SX(24), cy, SX(16), C_GRN); t.drawFastHLine(W / 2 + SX(8), cy, SX(16), C_GRN); t.drawFastVLine(W / 2, cy - SY(3), SY(7), C_GRN);
    }
    live(t, now, "CHOPPER 1337", C_RED);
    tagUnder(t, tw(t, "TALLER HILL = STRONGER SIGNAL", TS) + 14 < W ? "TALLER HILL = STRONGER SIGNAL" : "TALLER = LOUDER", C_CYAN, C_INK);
    // Squachy in his seat, radio on, and what he says beside him: over his lap
    // where the panel is narrow, and on the smallest ones he and his words
    // take turns, so the ride stays in view.
    const float sc = slim() ? 0.95f : 1.35f; const int cx = W - (int)(38 * sc * K), feet = slim() && !tiny() ? B - (int)(34 * K) : B + (int)(4 * K), top = feet - (int)(70 * sc * K);
    if (him) {
        t.fillRoundRect(cx - (int)(31 * sc * K), top + (int)(16 * sc * K), (int)(62 * sc * K), B - top, (int)(12 * K), rgb(20, 14, 40));
        t.fillRoundRect(cx - (int)(27 * sc * K), top + (int)(20 * sc * K), (int)(54 * sc * K), B - top, (int)(10 * K), rgb(52, 40, 92));
        Squachy::setHeadset(true);
        squachy(t, CAST_HOST, cx, feet, now, sc, words && into < 2600, VP::NONE);
        Squachy::setHeadset(false);
        t.fillRect(0, B, W, STRIP_H, C_INK);
    }
    char b[110];
    if (words) captionWide(t, "SQUACHY", C_PINK, chopperSay(li, b, sizeof b), -1, slim() || tiny() ? 0 : W - (int)(76 * sc * K));
    strip(t, eng, now);
}
