// SquachWatch-CYD -- SIGNAL MODE's props: everything the commercials sell,
// drawn round and lit. Included once, by ui_signal.cpp, inside its namespace,
// after the text queue and before the commercials.
//
// The light comes from the upper left. Round things are shaded column by
// column in a few hard steps (a cel look: the 8-bit frame keeps hard steps
// clean where a smooth ramp would band), with a specular streak and a little
// bounce light on the dark edge. Every prop stands on (cx, by), h tall.
#pragma once

enum PropId : uint8_t {
    PR_HAT, PR_BOOK, PR_FLOSS, PR_MOON, PR_LADDER, PR_JAR, PR_VHS, PR_LAMP,          // the infomercials
    PR_CAN, PR_PERFUME, PR_SHADES, PR_PILLS, PR_HELMET, PR_SCOUTER,                   // the spots
    PR_SHIELD, PR_PIPE, PR_RING, PR_PARCEL, PR_PARKA, PR_BADGE, PR_CAMERA,            // the local lot
    PR_DIAMOND, PR_BUCKET,                                                                       // the shopping channel
};
// Each commercial's look: what it sells, its brand face, its colours, and
// (for the local ads, whose customers sell nothing) what the sign says.
struct AdStyle { uint8_t prop, face; uint16_t body, accent; const char* label; };
const AdStyle AD_STYLE[] = {
    { PR_HAT,     F_ARCADE, rgb(196, 202, 214), rgb(120, 255, 150), nullptr },    // TINFOIL HAT CO.
    { PR_BOOK,    F_SCRIPT, rgb(92, 38, 156),   rgb(255, 204, 64),  nullptr },    // YZZERD'S SCHOOL OF MAGIC
    { PR_FLOSS,   F_SHOUT,  rgb(70, 214, 168),  rgb(250, 250, 250), nullptr },    // SHAMBLER DENTAL
    { PR_MOON,    F_ROUND,  rgb(172, 172, 188), rgb(110, 228, 255), nullptr },    // MOONBASE TIMESHARES
    { PR_LADDER,  F_BLOCK,  rgb(206, 140, 66),  rgb(255, 210, 63),  nullptr },    // TALL BRO LADDER CO.
    { PR_JAR,     F_SCRIPT, rgb(255, 120, 206), rgb(255, 204, 64),  nullptr },    // GLITTER DEFENSE SYSTEMS
    { PR_VHS,     F_CREEP,  rgb(42, 30, 112),   rgb(255, 230, 120), nullptr },    // HOWLING ACADEMY
    { PR_LAMP,    F_NEWS,   rgb(150, 108, 48),  rgb(255, 222, 90),  nullptr },    // MOTH HOOD PORCH LIGHTS
    { PR_CAN,     F_SHOUT,  rgb(28, 92, 232),   rgb(160, 255, 56),  nullptr },    // BLUE BLUR ENERGY
    { PR_PERFUME, F_SCRIPT, rgb(64, 64, 84),    rgb(255, 204, 64),  nullptr },    // STRIPES: THE FRAGRANCE
    { PR_SHADES,  F_CREEP,  rgb(124, 40, 210),  rgb(28, 26, 40),    nullptr },    // VOID OPTICAL
    { PR_PILLS,   F_NEWS,   rgb(206, 112, 28),  rgb(232, 28, 40),   nullptr },    // RED PILL PHARMACY
    { PR_CAN,     F_BLOCK,  rgb(54, 86, 184),   rgb(228, 30, 44),   nullptr },    // RED WINGS DELIVERY
    { PR_HELMET,  F_ROUND,  rgb(190, 200, 216), rgb(255, 120, 20),  nullptr },    // CHROMEWING CHOPPERS
    { PR_SCOUTER, F_ARCADE, rgb(122, 122, 134), rgb(60, 255, 120),  nullptr },    // SCOUTER WORLD
    { PR_SHIELD,  F_SHOUT,  rgb(30, 80, 172),   rgb(255, 204, 64),  "FINS" },  // SHARK SUIT INSURANCE
    { PR_PIPE,    F_BLOCK,  rgb(32, 176, 62),   rgb(255, 255, 255), "BRO BROS" }, // BRO BROS PLUMBING
    { PR_RING,    F_SCRIPT, rgb(226, 40, 40),   rgb(250, 250, 250), "AHOY" },     // CAPTAIN'S CRUISES
    { PR_PARCEL,  F_ROUND,  rgb(194, 142, 80),  rgb(80, 204, 60),   "FRAGILE" },  // TANOOKI LEAF DELIVERY
    { PR_PARKA,   F_BLOCK,  rgb(244, 122, 30),  rgb(250, 250, 250), "40% OFF" },  // PARKA OUTLET
    { PR_BADGE,   F_NEWS,   rgb(232, 182, 40),  rgb(30, 60, 140),   "POLICE" },   // FREELANCE POLICE SUPPLY
    { PR_CAMERA,  F_CREEP,  rgb(222, 226, 232), rgb(150, 60, 204),  "SECURE" },   // TENTACLE HOME SECURITY
    { PR_DIAMOND, F_SCRIPT, rgb(150, 220, 255), rgb(255, 120, 200), nullptr },    // ROCK BOTTOM DIAMONDS
};
static_assert(sizeof(AD_STYLE) / sizeof(AD_STYLE[0]) == ADS_N, "one style a commercial");

// ---- the light ----
// k < 0 toward black, k > 0 toward white.
SHARED uint16_t tone(uint16_t c, float k) { return k < 0 ? mix565(c, C_BLACK, -k) : mix565(c, C_WHITE, k); }
// Across a round thing, n from -1 (left edge) to 1 (right edge): how lit, in hard steps.
inline float litAcross(float n) {
    const float d = sqrtf(fmaxf(0.0f, 1.0f - n * n));
    float k = d * 0.62f - n * 0.42f - 0.3f;
    if (k > 0.32f) k = 0.32f;
    if (k < -0.62f) k = -0.62f;
    return roundf(k * 6.0f) / 6.0f;
}
// A standing cylinder's side.
void cylSide(TFT_eSPI& t, int x0, int w, int y0, int y1, uint16_t c, float gloss = 0.72f) {
    if (w <= 0 || y1 <= y0) return;
    for (int i = 0; i < w; i++) {
        const float n = (2.0f * i + 1) / w - 1;
        uint16_t col = tone(c, litAcross(n));
        if (gloss > 0 && fabsf(n + 0.46f) < 0.09f) col = tone(c, gloss);
        else if (n > 0.84f) col = tone(c, -0.2f);
        t.drawFastVLine(x0 + i, y0, y1 - y0, col);
    }
}
// A lying cylinder's side (shaded top to bottom), for housings.
void cylLying(TFT_eSPI& t, int x0, int y0, int w, int h, uint16_t c) {
    for (int j = 0; j < h; j++) {
        const float n = (2.0f * j + 1) / h - 1;
        uint16_t col = tone(c, litAcross(n));
        if (fabsf(n + 0.46f) < 0.12f) col = tone(c, 0.7f);
        t.drawFastHLine(x0, y0 + j, w, col);
    }
}
// A ball, lit from the upper left, with its hot spot.
void ball(TFT_eSPI& t, int cx, int cy, int r, uint16_t c, bool spec = true) {
    if (r < 1) return;
    const int steps = r > 10 ? 6 : 4;
    for (int i = 0; i < steps; i++) {
        const float f = (float)i / steps;
        const int rr = (int)(r * (1 - f * 0.78f) + 0.5f), o = (int)(r * 0.34f * f);
        t.fillCircle(cx - o, cy - o, rr, tone(c, -0.5f + f * 0.82f));
    }
    if (spec) { const int s = r / 6 > 1 ? r / 6 : 1; t.fillCircle(cx - r * 4 / 10, cy - r * 4 / 10, s, tone(c, 0.85f)); }
}
// A box seen from the front and a little from the upper right.
void box3d(TFT_eSPI& t, int x, int y, int w, int h, int d, uint16_t c) {
    const uint16_t side = tone(c, -0.42f), top = tone(c, 0.3f);
    t.fillTriangle(x + w, y, x + w + d, y - d, x + w + d, y + h - d, side);
    t.fillTriangle(x + w, y, x + w + d, y + h - d, x + w, y + h, side);
    t.fillTriangle(x, y, x + d, y - d, x + w + d, y - d, top);
    t.fillTriangle(x, y, x + w + d, y - d, x + w, y, top);
    t.fillRect(x, y, w, h, c);
    t.drawFastHLine(x, y, w, tone(c, 0.5f));
    t.drawFastVLine(x, y, h, tone(c, 0.18f));
    t.drawFastVLine(x + w - 1, y, h, tone(c, -0.18f));
}
// A four-point twinkle.
void glint(TFT_eSPI& t, int x, int y, int r, uint16_t c = C_WHITE) {
    if (r < 1) { t.drawPixel(x, y, c); return; }
    t.drawFastHLine(x - r, y, 2 * r + 1, c); t.drawFastVLine(x, y - r, 2 * r + 1, c);
    if (r > 2) { t.drawPixel(x - 1, y - 1, c); t.drawPixel(x + 1, y - 1, c); t.drawPixel(x - 1, y + 1, c); t.drawPixel(x + 1, y + 1, c); }
}
// A soft contact shadow: every other pixel, so the floor shows through.
void floorShadow(TFT_eSPI& t, int cx, int by, int rx) {
    const int ry = rx / 6 > 2 ? rx / 6 : 2;
    for (int j = -ry; j <= ry; j++) {
        const float f = (float)j / ry; const int hw = (int)(rx * sqrtf(fmaxf(0.0f, 1 - f * f)));
        for (int i = -hw + ((j + 64) & 1); i <= hw; i += 2) t.drawPixel(cx + i, by + j, C_BLACK);
    }
}
// A word on a prop, as big as fits, outlined so it reads on anything.
void label(TFT_eSPI& t, int cx, int cy, const char* s, uint8_t face, int maxW, int capPx, uint16_t c, uint16_t o) {
    if (!s || !*s) return;
    uint8_t code = sf(face, (int)(capPx / K));
    while (((code - 16) & 7) > 0 && sfW(s, code) > maxW) code--;
    const int x = cx - sfW(s, code) / 2, y = cy - sfCap(code) / 2;
    ftOutline(t, x, y, s, c, o, code);
}

// ---- the infomercials' and the spots' products ----
void pCan(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 56 / 100, ry = w / 7 > 2 ? w / 7 : 2, top = by - h + ry, bot = by - ry, x0 = cx - w / 2;
    const uint16_t sil = rgb(206, 210, 220);
    coverText(x0, by - h, w, h + 2);
    t.fillEllipse(cx, bot, w / 2 - 1, ry, tone(sil, -0.4f));
    cylSide(t, x0, w, top, bot, c);
    // The brand band, wrapped round it, a light line over it, a dark one under.
    const int b0 = top + (bot - top) * 30 / 100, b1 = top + (bot - top) * 64 / 100;
    cylSide(t, x0, w, b0, b1, a, 0.5f);
    cylSide(t, x0, w, b0 - 2, b0, tone(a, 0.55f), 0);
    cylSide(t, x0, w, b1, b1 + 2, tone(c, -0.5f), 0);
    // The shoulder, the lid well, the tab.
    cylSide(t, x0 + 2, w - 4, top - 1, top + ry / 2 + 1, sil, 0.8f);
    t.fillEllipse(cx, top, w / 2 - 2, ry, tone(sil, 0.25f));
    t.fillEllipse(cx, top + 1, w / 2 - 5, ry - 2 > 1 ? ry - 2 : 1, tone(sil, -0.3f));
    t.fillRoundRect(cx - w / 8, top - ry / 3, w / 4, ry > 3 ? ry - 1 : 2, 1, tone(sil, 0.1f));
    // Condensation, sliding down.
    const int span = bot - top - 10;
    for (int i = 0; i < 8 && span > 4; i++) {
        const int x = x0 + 3 + (int)(hash32(i * 7 + 3) % (uint32_t)(w - 6));
        const int y = top + 6 + (int)((hash32(i * 11 + 1) % 97 + now / (70 + i * 23)) % (uint32_t)span);
        if (y > b0 - 3 && y < b1 + 3) continue;
        t.drawFastVLine(x, y, 2, tone(c, 0.65f)); t.drawPixel(x, y + 2, tone(c, -0.45f));
    }
    // The shine sweeping over it.
    const int sx = x0 + (int)((now / 9) % (uint32_t)(w + 40)) - 20;
    for (int r = 0; r < bot - top; r++) { const int x = sx - r / 5; if (x > x0 + 1 && x + 3 < x0 + w - 1) t.drawFastHLine(x, top + r, 3, tone(r > b0 - top && r < b1 - top ? a : c, 0.55f)); }
    label(t, cx, (b0 + b1) / 2, w0, face, w - 6, (b1 - b0) * 7 / 10, C_WHITE, tone(a, -0.7f));
}
void pPerfume(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int bh = h * 64 / 100, w = h * 62 / 100, x0 = cx - w / 2, y0 = by - bh;
    coverText(x0, by - h, w, h + 2);
    // The glass: three facets, lit, mid, dark, and the scent in it.
    const int f = w / 4;
    t.fillRect(x0, y0, f, bh, tone(c, 0.38f)); t.fillRect(x0 + f, y0, w - 2 * f, bh, c); t.fillRect(x0 + w - f, y0, f, bh, tone(c, -0.45f));
    const int lq = y0 + bh / 4;
    t.fillRect(x0 + 3, lq, f - 3, by - lq - 3, tone(a, 0.2f)); t.fillRect(x0 + f, lq, w - 2 * f, by - lq - 3, a); t.fillRect(x0 + w - f, lq, f - 3, by - lq - 3, tone(a, -0.4f));
    t.drawFastHLine(x0 + 3, lq, w - 6, tone(a, 0.6f));
    t.drawRect(x0, y0, w, bh, tone(c, -0.6f));
    t.drawFastVLine(x0 + 2, y0 + 3, bh - 6, C_WHITE);
    // The neck and the gold cap, faceted.
    const int nw = w / 4, nh = h * 8 / 100, cw = w * 3 / 5, ch = h - bh - nh;
    cylSide(t, cx - nw / 2, nw, y0 - nh, y0, tone(c, 0.2f));
    const int cy0 = y0 - nh - ch;
    t.fillRect(cx - cw / 2, cy0, cw / 3, ch, rgb(255, 226, 120));
    t.fillRect(cx - cw / 2 + cw / 3, cy0, cw / 3, ch, rgb(230, 170, 40));
    t.fillRect(cx - cw / 2 + 2 * cw / 3, cy0, cw - 2 * (cw / 3), ch, rgb(150, 100, 20));
    t.drawRect(cx - cw / 2, cy0, cw, ch, rgb(100, 64, 10));
    // The plaque.
    const int pw = w * 3 / 4, ph = bh / 3, py = y0 + bh / 2 - ph / 3;
    t.fillRoundRect(cx - pw / 2, py, pw, ph, 3, rgb(250, 240, 214)); t.drawRoundRect(cx - pw / 2, py, pw, ph, 3, rgb(190, 150, 60));
    label(t, cx, py + ph / 2, w0, face, pw - 6, ph * 7 / 10, rgb(30, 20, 20), rgb(250, 240, 214));
    const float g = (now % 1400) / 1400.0f;
    glint(t, x0 + 4, y0 + 6, (int)(sinf(g * 3.14f) * 4)); glint(t, cx + cw / 3, cy0 + 2, (int)(sinf(g * 3.14f + 1.6f) * 3 + 1));
}
void pShades(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 120 / 100, lw = w * 42 / 100, lh = h * 36 / 100, ly = by - h + h / 8;
    coverText(cx - w / 2 - 4, by - h, w + 8, h + 2);
    // The stand.
    cylSide(t, cx - 3, 6, ly + lh, by - 4, rgb(180, 180, 196));
    t.fillEllipse(cx, by - 3, w / 4, 3, rgb(120, 120, 140)); t.fillEllipse(cx, by - 4, w / 4 - 2, 2, rgb(200, 200, 216));
    // The arms, going back.
    t.fillTriangle(cx - w / 2, ly + 3, cx - w / 2 + 6, ly - h / 10, cx - w / 2 + 2, ly + 6, tone(a, 0.3f));
    t.fillTriangle(cx + w / 2, ly + 3, cx + w / 2 - 6, ly - h / 10, cx + w / 2 - 2, ly + 6, tone(a, 0.3f));
    for (int s = -1; s <= 1; s += 2) {
        const int lx = cx + s * (w / 4 + 1) - lw / 2, r = lh / 3;
        t.fillRoundRect(lx - 3, ly - 3, lw + 6, lh + 6, r + 2, a);
        // The lens: dark at the top, the colour coming up from the bottom.
        for (int j = 0; j < lh; j++) {
            int in = 0;
            if (j < r) in = r - (int)sqrtf(fmaxf(0, (float)(r * r - (r - j) * (r - j))));
            else if (j > lh - r) in = r - (int)sqrtf(fmaxf(0, (float)(r * r - (j - lh + r) * (j - lh + r))));
            t.drawFastHLine(lx + in, ly + j, lw - 2 * in, tone(c, -0.78f + 0.62f * j / lh));
        }
        // The reflection: a diagonal of sky across the lens.
        const int sh = (int)((now / 14) % (uint32_t)(lw + lh * 2)) - lh;
        for (int k = 0; k < 3; k++) { const int xa = lx + sh + k, xb = xa + lh / 2; if (xa > lx && xb < lx + lw) t.drawLine(xa, ly + lh - 2, xb, ly + 1, tone(c, 0.5f)); }
        t.drawFastHLine(lx + 3, ly + 2, lw / 3, tone(c, 0.7f));
    }
    t.fillRect(cx - w / 12, ly + 2, w / 6, 3, a);
    label(t, cx, ly + lh + (by - ly - lh) / 2, w0, face, w / 2, h / 6, C_WHITE, C_BLACK);
}
void pPills(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 52 / 100, x0 = cx - w / 2 - h / 8, capH = h / 5, top = by - h;
    coverText(x0 - 2, top, w + h / 2, h + 2);
    t.fillEllipse(x0 + w / 2, by - 3, w / 2 - 1, 3, tone(c, -0.5f));
    cylSide(t, x0, w, top + capH, by - 3, c);
    // The child-proof cap, ridged.
    cylSide(t, x0 - 2, w + 4, top, top + capH, rgb(240, 240, 240));
    for (int x = x0; x < x0 + w + 2; x += 3) t.drawFastVLine(x, top + 2, capH - 4, rgb(190, 190, 200));
    // The label.
    const int l0 = top + capH + h / 8, l1 = by - h / 6;
    cylSide(t, x0 + 1, w - 2, l0, l1, rgb(250, 250, 250), 0.3f);
    t.drawFastHLine(x0 + 3, l1 - 5, w - 6, a);
    label(t, x0 + w / 2, (l0 + l1) / 2 - 2, w0, face, w - 6, (l1 - l0) / 2, a, C_WHITE);
    // The two capsules in front, rocking.
    for (int i = 0; i < 2; i++) {
        const int px = x0 + w + h / 10 + i * h / 7, py = by - h / 12 - i * h / 5 + (int)(sinf(now / 300.0f + i) * 2), pw = h / 4, ph = h / 9 > 3 ? h / 9 : 3;
        const uint16_t col = i == 0 ? a : rgb(40, 90, 232);
        t.fillRoundRect(px - pw / 2, py - ph / 2, pw, ph, ph / 2, col);
        t.fillRoundRect(px, py - ph / 2, pw / 2, ph, ph / 2, rgb(245, 245, 245));
        t.drawFastHLine(px - pw / 2 + 2, py - ph / 2 + 1, pw - 4, C_WHITE);
        t.drawFastHLine(px - pw / 2 + 2, py + ph / 2 - 1, pw - 4, tone(col, -0.5f));
    }
}
void pHelmet(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int r = h * 46 / 100, cy = by - r - 2;
    coverText(cx - r, by - h, 2 * r, h + 2);
    // Chrome: sky above the horizon, the road below, wrapped round a ball.
    for (int j = -r; j <= r; j++) {
        const int hw = (int)sqrtf((float)(r * r - j * j)); const float v = (float)j / r;
        const uint16_t col = v < -0.05f ? mix565(rgb(120, 190, 255), rgb(235, 245, 255), (v + 1) / 0.95f) : v < 0.08f ? C_WHITE : mix565(rgb(70, 50, 40), rgb(20, 16, 20), v);
        t.drawFastHLine(cx - hw, cy + j, 2 * hw, col);
        const int e = hw / 4; t.drawFastHLine(cx + hw - e, cy + j, e, tone(col, -0.35f)); t.drawFastHLine(cx - hw, cy + j, e / 2, tone(col, -0.15f));
    }
    // The visor, and its streak.
    const int vy = cy - r / 6, vh = r / 2;
    t.fillRoundRect(cx - r * 7 / 10, vy, r * 14 / 10, vh, vh / 2, rgb(20, 22, 40));
    t.drawFastHLine(cx - r / 2, vy + 2, r / 2, rgb(120, 140, 220));
    // Flames up the side.
    for (int i = 0; i < 4; i++) { const int fx = cx - r * 6 / 10 + i * r / 5, fy = cy + r * 7 / 10; t.fillTriangle(fx, fy, fx + r / 5, fy, fx + r / 8, fy - r / 3 - (int)(sinf(now / 120.0f + i) * 2), (i & 1) ? a : rgb(255, 210, 63)); }
    glint(t, cx - r / 2, cy - r / 2, 2 + (int)((now / 200) % 3));
    (void)c;
    label(t, cx, by + 2 - h / 12, w0, face, 2 * r, h / 7, C_WHITE, C_BLACK);
}
void pScouter(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 110 / 100, x0 = cx - w / 2, y0 = by - h;
    coverText(x0, y0, w, h + 2);
    // The band round the head, the ear piece, the arm, the lens.
    t.fillEllipse(cx + w / 4, by - h / 3, w / 4, h / 4, tone(c, -0.2f)); t.fillEllipse(cx + w / 4, by - h / 3, w / 4 - 4, h / 4 - 4, tone(c, -0.6f));
    box3d(t, cx + w / 4 - h / 8, by - h / 3 - h / 8, h / 4, h / 4, h / 12, c);
    t.fillCircle(cx + w / 4, by - h / 3, h / 14, tone(a, -0.2f));
    cylLying(t, x0 + w / 8, y0 + h / 5, w / 2, h / 10, c);
    const int lx = x0, ly = y0 + h / 12, lw = w * 42 / 100, lh = h * 44 / 100;
    for (int j = 0; j < lh; j++) for (int i = (j & 1); i < lw - j / 3; i += 2) t.drawPixel(lx + i, ly + j, tone(a, -0.15f));
    t.drawRect(lx, ly, lw, lh, tone(c, 0.3f));
    // The reading, climbing.
    char rd[8]; snprintf(rd, sizeof rd, "%u", 8990u + (unsigned)((now / 90) % 12u));
    label(t, lx + lw / 2, ly + lh / 2, rd, F_ARCADE, lw - 4, lh / 3, a, C_BLACK);
    label(t, cx + w / 8, by - 4, w0, face, w / 2, h / 8, C_WHITE, C_BLACK);
}
// A brilliant cut, seen from the side: the table, the crown in bright facets,
// the pavilion down to the point in darker ones, sparkles walking across it.
void pDiamond(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 90 / 100, tw = w * 52 / 100, top = by - h, girdle = top + h * 30 / 100;
    coverText(cx - w / 2 - 2, top - 2, w + 4, h + 4);
    constexpr int N = 6;   // facets across the crown and the pavilion
    int gx[N + 1], tx[N + 1];
    for (int i = 0; i <= N; i++) { gx[i] = cx - w / 2 + w * i / N; tx[i] = cx - tw / 2 + tw * i / N; }
    // The pavilion: long triangles down to the point, dark on the right.
    for (int i = 0; i < N; i++) {
        const float k = 0.35f - 1.1f * i / N + ((i & 1) ? -0.12f : 0.1f);
        t.fillTriangle(gx[i], girdle, gx[i + 1], girdle, cx, by, tone(c, k));
    }
    for (int i = 1; i < N; i++) t.drawLine(gx[i], girdle, cx, by, tone(c, 0.55f));
    // The crown: quads from the table to the girdle, brighter.
    for (int i = 0; i < N; i++) {
        const float k = 0.6f - 0.9f * i / N + ((i & 1) ? -0.1f : 0.15f);
        t.fillTriangle(tx[i], top, tx[i + 1], top, gx[i + 1], girdle, tone(c, k));
        t.fillTriangle(tx[i], top, gx[i], girdle, gx[i + 1], girdle, tone(c, k - 0.12f));
    }
    // The table, and the girdle line.
    t.fillRect(tx[0], top, tw, 2, tone(c, 0.85f));
    t.drawFastHLine(gx[0], girdle, w, C_WHITE);
    t.drawLine(gx[0], girdle, tx[0], top, tone(c, -0.4f)); t.drawLine(gx[N], girdle, tx[N], top, tone(c, -0.6f));
    t.drawLine(gx[0], girdle, cx, by, tone(c, -0.3f)); t.drawLine(gx[N], girdle, cx, by, tone(c, -0.7f));
    // Fire: a little pink and gold caught in the pavilion.
    t.drawLine(cx - w / 6, girdle + h / 8, cx - w / 12, girdle + h / 4, a);
    t.drawLine(cx + w / 10, girdle + h / 10, cx + w / 7, girdle + h / 5, C_YEL);
    // Sparkles, walking facet to facet.
    for (int i = 0; i < 3; i++) {
        const uint32_t ph = (now / 140 + i * 4) % 12;
        if (ph < 5) { const int r = (int)(ph < 3 ? ph + 2 : 6 - ph);
            const int sx = cx - w / 3 + (int)(hash32(i + now / 1680) % (uint32_t)(w * 2 / 3)), sy = top + (int)(hash32(i * 7 + now / 1680) % (uint32_t)(h / 2));
            glint(t, sx, sy, r + h / 40); }
    }
    (void)w0; (void)face;
}
void pHat(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 84 / 100, ax = cx + h / 16, ay = by - h, ry = h / 9;
    coverText(cx - w / 2 - 2, ay - h / 6, w + 4, h + h / 6 + ry + 2);
    // The facets, apex to the front of the base, crumpled.
    constexpr int N = 7; int px[N + 1], py[N + 1];
    for (int i = 0; i <= N; i++) { const float a0 = 3.1416f * i / N; px[i] = cx - (int)(cosf(a0) * w / 2); py[i] = by - ry / 2 + (int)(sinf(a0) * ry) + (int)(hash32(i * 5) % 3) - 1; }
    for (int i = 0; i < N; i++) {
        const float k = 0.5f - 1.15f * i / N + ((i & 1) ? -0.2f : 0.12f);
        t.fillTriangle(ax, ay, px[i], py[i], px[i + 1], py[i + 1], tone(c, k));
    }
    // Crumples: short creases, a bright edge against a dark one.
    for (int i = 0; i < 14; i++) {
        const float f = 0.25f + 0.7f * unit(i * 3 + 1), g = unit(i * 5 + 2) - 0.5f;
        const int x = ax + (int)((cx + (int)(g * w) - ax) * f), y = ay + (int)((by - ay) * f), L = 2 + (int)(unit(i) * h / 10);
        const int dx = (int)((unit(i * 7) - 0.5f) * L * 2);
        t.drawLine(x, y, x + dx, y + L, tone(c, 0.7f)); t.drawLine(x + 1, y, x + dx + 1, y + L, tone(c, -0.55f));
    }
    for (int i = 1; i < N; i += 2) t.drawLine(ax, ay, px[i] + (int)(hash32(i) % 5) - 2, py[i], tone(c, 0.55f));
    // The rolled brim.
    t.fillEllipse(cx, by - ry / 3, w / 2 + 2, ry / 2 + 1, tone(c, -0.3f));
    t.fillEllipse(cx - 1, by - ry / 3 - 1, w / 2, ry / 2 - 1 > 1 ? ry / 2 - 1 : 1, tone(c, 0.25f));
    // Glints jumping facet to facet.
    for (int i = 0; i < 3; i++) { const uint32_t ph = (now / 160 + i * 5) % 12; if (ph < 4) glint(t, cx - w / 4 + (int)(hash32(i + now / 1920) % (uint32_t)(w / 2)), ay + h / 3 + (int)(hash32(i * 3 + now / 1920) % (uint32_t)(h / 2)), (int)(ph < 2 ? ph + 1 : 4 - ph)); }
    // The antenna, receiving.
    t.drawFastVLine(ax, ay - h / 6, h / 6, tone(c, -0.3f)); t.fillCircle(ax, ay - h / 6, 2, ((now / 300) & 1) ? a : tone(a, -0.5f));
    label(t, cx, by - h / 3, w0, face, w * 2 / 3, h / 7, C_WHITE, C_BLACK);
}
void pBook(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 72 / 100, d = h / 7, x = cx - w / 2 - d / 2, y = by - h + d;
    coverText(x, by - h, w + d, h + 2);
    // Pages: the side and the top, cream, ruled.
    const uint16_t pg = rgb(240, 226, 190);
    t.fillTriangle(x + w, y, x + w + d, y - d, x + w + d, by - d, pg); t.fillTriangle(x + w, y, x + w + d, by - d, x + w, by, pg);
    for (int k = 2; k < d; k += 2) t.drawLine(x + w + k, y - k + 1, x + w + k, by - k - 1, rgb(196, 176, 130));
    t.fillTriangle(x, y, x + d, y - d, x + w + d, y - d, rgb(250, 238, 206)); t.fillTriangle(x, y, x + w + d, y - d, x + w, y, rgb(250, 238, 206));
    // The cover, leather: lit down its left, its spine bands, the gold frame.
    for (int i = 0; i < w; i++) t.drawFastVLine(x + i, y, by - y, tone(c, i < w / 6 ? 0.22f : i > w * 5 / 6 ? -0.3f : 0.0f));
    t.drawFastVLine(x + 1, y, by - y, tone(c, 0.45f));
    for (int k = 0; k < 3; k++) t.drawFastHLine(x, y + (by - y) * (k + 1) / 4, 4, a);
    t.drawRect(x + w / 7, y + h / 12, w - 2 * w / 7, by - y - h / 6, a);
    // The corners, gold.
    t.fillTriangle(x, y, x + w / 6, y, x, y + w / 6, a); t.fillTriangle(x + w, by, x + w - w / 6, by, x + w, by - w / 6, tone(a, -0.3f));
    // The rune, breathing.
    const float g = 0.5f + 0.5f * sinf(now / 300.0f); const int rx = x + w / 2, ryy = y + (by - y) * 58 / 100, rr = w / 6;
    t.drawCircle(rx, ryy, rr + (int)(g * 3), tone(a, -0.4f + g * 0.4f)); t.drawCircle(rx, ryy, rr, a);
    const int s87 = rr * 87 / 100;
    t.drawLine(rx, ryy - rr, rx - s87, ryy + rr / 2, a); t.drawLine(rx - s87, ryy + rr / 2, rx + s87, ryy + rr / 2, a); t.drawLine(rx + s87, ryy + rr / 2, rx, ryy - rr, a);
    label(t, x + w / 2, y + h / 5, w0, face, w - w / 3, h / 7, a, tone(c, -0.6f));
}
void pFloss(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 64 / 100, d = h / 6, hh = h * 66 / 100, x = cx - w / 2 - d / 2, y = by - hh;
    coverText(x, by - h, w + d, h + 2);
    box3d(t, x, y, w, hh, d, c);
    for (int i = 0; i < w; i++) t.drawFastVLine(x + i, y + 1, hh - 1, tone(c, litAcross((2.0f * i + 1) / w - 1) * 0.7f));
    t.drawFastVLine(x + w / 5, y + 3, hh - 6, tone(c, 0.75f));
    // The lid, snapped shut, and the cutter.
    box3d(t, x, y - h / 8, w, h / 8, d, a);
    t.fillRect(x + w / 3, y - h / 8 - 2, w / 3, 2, rgb(150, 150, 160));
    // The thread, out and waving.
    int lx = x + w / 2, ly = y - h / 8 - 2;
    for (int i = 1; i < 14; i++) { const int nx = x + w / 2 + i * w / 14 + (int)(sinf(now / 200.0f + i * 0.7f) * 2), ny = y - h / 8 - 2 - i * h / 40; t.drawLine(lx, ly, nx, ny, C_WHITE); lx = nx; ly = ny; }
    // A grin on the box, the brand above it.
    const int gy = y + hh * 62 / 100; t.fillRoundRect(x + w / 5, gy, w * 3 / 5, hh / 6, hh / 12, C_WHITE);
    for (int k = 1; k < 5; k++) t.drawFastVLine(x + w / 5 + k * w * 3 / 25, gy, hh / 6, rgb(170, 200, 190));
    label(t, x + w / 2, y + hh / 3, w0, face, w - 6, hh / 4, C_WHITE, tone(c, -0.65f));
}
void pMoon(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int r = h * 40 / 100, cy = by - r - 2;
    coverText(cx - r - 4, by - h, 2 * r + 8, h + 2);
    ball(t, cx, cy, r, c, false);
    // Craters: dark, with their far rim lit.
    static const int8_t CR[5][3] = { { -40, -10, 18 }, { 20, -40, 12 }, { 30, 25, 20 }, { -15, 40, 10 }, { 50, -5, 9 } };
    for (int i = 0; i < 5; i++) { const int x = cx + CR[i][0] * r / 100, y = cy + CR[i][1] * r / 100, cr = CR[i][2] * r / 100; t.fillEllipse(x, y, cr, cr * 3 / 4, tone(c, -0.35f)); t.drawFastHLine(x - cr / 2, y + cr * 3 / 4, cr, tone(c, 0.4f)); }
    // The dome on top, the flag, the light blinking.
    const int dy = cy - r + r / 6;
    t.fillCircle(cx + r / 5, dy, r / 3, tone(a, -0.1f)); t.fillRect(cx + r / 5 - r / 3, dy, r * 2 / 3 + 1, r / 3, tone(c, 0.1f));
    t.drawFastHLine(cx, dy - r / 5, r / 6, C_WHITE);
    t.drawFastVLine(cx - r / 3, dy - r / 2, r / 2, C_WHITE); t.fillRect(cx - r / 3 + 1, dy - r / 2, r / 4, r / 7, rgb(232, 28, 40));
    if ((now / 400) & 1) t.fillCircle(cx + r / 5, dy - r / 3, 2, rgb(232, 28, 40));
    label(t, cx, by - 2, w0, face, 2 * r, h / 7, C_WHITE, C_BLACK);
}
void pLadder(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 44 / 100, lean = h / 6, rail = h / 11 > 3 ? h / 11 : 3, x0 = cx - w / 2 - lean / 2;
    coverText(x0 - rail, by - h, w + lean + 2 * rail, h + 2);
    // Rungs first, behind the rails.
    for (int k = 1; k < 7; k++) {
        const int y = by - h * k / 7, sh = lean * k / 7;
        t.fillRect(x0 + sh, y, w, rail, c); t.drawFastHLine(x0 + sh, y, w, tone(c, 0.45f)); t.drawFastHLine(x0 + sh, y + rail - 1, w, tone(c, -0.5f));
        t.fillRect(x0 + sh, y + rail, w, 2, tone(c, -0.75f));   // the rung's shadow on the wall
    }
    for (int s = 0; s < 2; s++) {
        const int bx = x0 + s * w;
        for (int i = 0; i < rail; i++) t.drawLine(bx + i, by, bx + lean + i, by - h, tone(c, i == 0 ? 0.45f : i == rail - 1 ? -0.5f : (i == rail / 2 ? -0.18f : (s ? -0.08f : 0.08f))));
    }
    // The rubber feet, the safety sticker, ignored.
    t.fillRect(x0 - 1, by - 3, rail + 2, 3, rgb(30, 30, 30)); t.fillRect(x0 + w - 1, by - 3, rail + 2, 3, rgb(30, 30, 30));
    const int sy = by - h * 45 / 100, sx = x0 + lean * 45 / 100 + w / 2;
    t.fillRect(sx - w * 4 / 10, sy - h / 14, w * 8 / 10, h / 7, a); t.drawRect(sx - w * 4 / 10, sy - h / 14, w * 8 / 10, h / 7, C_BLACK);
    label(t, sx, sy, "!", F_BLOCK, w / 2, h / 10, C_BLACK, a);
    label(t, cx, by + 1 - h / 16, w0, face, w * 2, h / 9, C_WHITE, C_BLACK);
    (void)now;
}
void pJar(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 64 / 100, x0 = cx - w / 2, lid = h / 6, top = by - h + lid;
    coverText(x0 - 2, by - h, w + 4, h + 2);
    // The glass: dark inside, its edges catching the light.
    t.fillRect(x0, top, w, by - top, rgb(30, 14, 40));
    for (int i = 0; i < 3; i++) { t.drawFastVLine(x0 + i, top, by - top, tone(c, 0.5f - i * 0.2f)); t.drawFastVLine(x0 + w - 1 - i, top, by - top, tone(c, -0.1f - i * 0.15f)); }
    t.drawFastVLine(x0 + w / 5, top + 4, by - top - 8, tone(c, 0.75f));
    // The glitter, settled at the bottom and still falling.
    static const uint16_t G[5] = { rgb(255, 120, 206), rgb(255, 230, 90), rgb(120, 230, 255), rgb(190, 120, 255), rgb(255, 255, 255) };
    for (int i = 0; i < 70; i++) {
        const uint32_t hs = hash32(i * 13 + 7); const int gx = x0 + 3 + (int)(hs % (uint32_t)(w - 6));
        const int gy = i < 45 ? by - 4 - (int)((hs >> 8) % (uint32_t)((by - top) / 2)) : top + (int)(((hs >> 8) + now / 30) % (uint32_t)(by - top - 4));
        const bool tw = ((now / 120 + i) % 7) == 0;
        t.drawPixel(gx, gy, tw ? C_WHITE : G[i % 5]); if (tw) glint(t, gx, gy, 1);
    }
    // The label, the lid.
    const int l0 = top + (by - top) * 30 / 100, l1 = top + (by - top) * 62 / 100;
    cylSide(t, x0 + 3, w - 6, l0, l1, rgb(255, 246, 250), 0.25f);
    label(t, cx, (l0 + l1) / 2, w0, face, w - 10, (l1 - l0) * 6 / 10, c, C_WHITE);
    cylSide(t, x0 - 2, w + 4, by - h, top, a);
    for (int x = x0; x < x0 + w; x += 3) t.drawFastVLine(x, by - h + 1, lid - 2, tone(a, -0.35f));
}
void pVhs(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 62 / 100, d = h / 9, x = cx - w / 2 - d / 2, y = by - h + d, hh = by - y;
    coverText(x, by - h, w + d, h + 2);
    box3d(t, x, y, w, hh, d, rgb(20, 20, 26));
    // The cover art: a night sky, a full moon, a wolf on a rock.
    for (int j = 0; j < hh - 6; j++) t.drawFastHLine(x + 3, y + 3 + j, w - 6, mix565(rgb(10, 8, 30), c, (float)j / hh));
    ball(t, x + w / 2, y + hh * 42 / 100, w / 4, a, false);
    const int rx = x + w / 2, ry = y + hh * 82 / 100;
    t.fillTriangle(x + 3, y + hh - 3, rx + w / 3, y + hh - 3, rx - w / 8, ry - hh / 12, C_BLACK);
    t.fillTriangle(rx - w / 6, ry - hh / 12, rx - w / 20, ry - hh / 4, rx + w / 14, ry - hh / 12, C_BLACK);
    t.fillTriangle(rx - w / 20, ry - hh / 4, rx + w / 20, ry - hh * 31 / 100, rx + w / 40, ry - hh / 5, C_BLACK);
    // The howl, coming off him.
    for (int k = 0; k < 3; k++) { const int rr = 4 + k * 4 + (int)((now / 120) % 4); t.drawCircle(rx + w / 20, ry - hh * 31 / 100, rr, k == 0 ? C_WHITE : tone(a, -0.3f)); }
    t.fillRect(x + 3, y + 3, w - 6, hh / 5, C_BLACK);
    label(t, x + w / 2, y + 3 + hh / 10, w0, face, w - 10, hh / 7, a, rgb(60, 0, 0));
    // The rental sticker.
    t.fillRect(x + w - w / 4, y + hh - hh / 7, w / 4 - 3, hh / 8, rgb(255, 210, 63));
}
void pLamp(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 44 / 100, x0 = cx - w / 2, roof = h / 5, base = h / 10, g0 = by - h + roof, g1 = by - base;
    coverText(x0 - w, by - h - 4, 3 * w, h + 6);
    // The glow, in rings, then the glass, hot in the middle.
    const float p = 0.5f + 0.5f * sinf(now / 260.0f);
    for (int k = 3; k >= 1; k--) { const int rr = w / 2 + k * w / 4 + (int)(p * 2); for (int ang = 0; ang < 360; ang += 6 - k) { const float rd = ang * 0.01745f; t.drawPixel(cx + (int)(cosf(rd) * rr), (g0 + g1) / 2 + (int)(sinf(rd) * rr), tone(a, -0.2f * k)); } }
    cylSide(t, x0 + 2, w - 4, g0, g1, a, 0.9f);
    t.fillRect(cx - w / 8, g0 + (g1 - g0) / 4, w / 4, (g1 - g0) / 2, C_WHITE);
    for (int k = 0; k < 3; k++) t.drawFastVLine(x0 + 2 + (w - 4) * (k + 1) / 4, g0, g1 - g0, tone(c, -0.3f));
    // The roof, the ring, the base: brass.
    t.fillTriangle(x0 - 3, g0, x0 + w + 3, g0, cx, by - h, tone(c, 0.1f)); t.fillTriangle(cx, by - h, x0 + w + 3, g0, cx + w / 4, g0, tone(c, -0.35f));
    t.drawCircle(cx, by - h - 3, 3, tone(c, 0.3f));
    cylSide(t, x0 - 2, w + 4, g1, by, c);
    // The moths, coming.
    for (int i = 0; i < 3; i++) {
        const float an = now / (380.0f + i * 90) + i * 2.1f; const int mx = cx + (int)(cosf(an) * (w + i * 4)), my = (g0 + g1) / 2 + (int)(sinf(an * 1.3f) * (h / 3));
        const int fl = ((now / 70 + i) & 1) ? 3 : 1;
        t.drawLine(mx - 3, my - fl, mx, my, rgb(210, 200, 180)); t.drawLine(mx + 3, my - fl, mx, my, rgb(210, 200, 180)); t.drawPixel(mx, my + 1, rgb(120, 100, 80));
    }
    label(t, cx, by + 1 - base / 2, w0, face, w * 2, h / 10, C_WHITE, C_BLACK);
}
// ---- the local lot ----
void pShield(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 74 / 100, x0 = cx - w / 2, y0 = by - h, mid = y0 + h * 55 / 100;
    coverText(x0 - 2, y0 - 2, w + 4, h + 4);
    t.fillRect(x0 - 2, y0 - 2, w + 4, mid - y0 + 2, a); t.fillTriangle(x0 - 2, mid, x0 + w + 2, mid, cx, by + 2, a);
    t.fillRect(x0 + 2, y0 + 2, w / 2 - 2, mid - y0 - 2, tone(c, 0.2f)); t.fillRect(cx, y0 + 2, w / 2 - 2, mid - y0 - 2, tone(c, -0.15f));
    t.fillTriangle(x0 + 2, mid, cx, mid, cx, by - 3, tone(c, 0.2f)); t.fillTriangle(cx, mid, x0 + w - 2, mid, cx, by - 3, tone(c, -0.15f));
    // The fin, cutting through the waves.
    const int fx = cx + (int)(sinf(now / 500.0f) * w / 8), wy = y0 + h * 52 / 100;
    t.fillTriangle(fx - w / 6, wy, fx + w / 8, wy, fx + w / 14, wy - h / 4, rgb(150, 160, 175)); t.drawLine(fx + w / 14, wy - h / 4, fx + w / 8, wy, rgb(80, 90, 110));
    for (int x = x0 + 4; x < x0 + w - 4; x += 2) t.drawPixel(x, wy + (int)(sinf(x * 0.5f + now / 150.0f) * 1.5f), C_WHITE);
    t.drawFastHLine(x0 + 4, y0 + 4, w / 3, tone(c, 0.7f));
    label(t, cx, y0 + h * 72 / 100, w0, face, w * 2 / 3, h / 9, C_WHITE, tone(c, -0.6f));
}
void pPipe(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 56 / 100, lip = h / 4, x0 = cx - w / 2;
    const int up = (int)(fmaxf(0, sinf(now / 700.0f)) * lip);
    coverText(x0 - w / 8, by - h - lip, w + w / 4, h + lip + 2);
    // Something coming up out of it.
    if (up > 2) { t.fillRect(cx - w / 5, by - h - up, w * 2 / 5, up, rgb(232, 28, 40)); t.fillRect(cx - w / 5 + 2, by - h - up + 2, 3, 3, C_WHITE); }
    cylSide(t, x0, w, by - h + lip, by, c);
    cylSide(t, x0 - w / 8, w + w / 4, by - h, by - h + lip, c);
    t.drawFastHLine(x0 - w / 8, by - h + lip, w + w / 4, tone(c, -0.6f));
    t.fillEllipse(cx, by - h + 1, w / 2 + w / 8 - 2, lip / 4 > 2 ? lip / 4 : 2, C_BLACK);
    label(t, cx, by - h / 3, w0, face, w - 4, h / 9, a, tone(c, -0.6f));
}
void pRing(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int r = h * 40 / 100, cy = by - h / 2, rin = r * 52 / 100;
    coverText(cx - r - 6, by - h, 2 * r + 12, h + 2);
    // The plank it hangs on.
    t.fillRect(cx - r - 6, cy - r - 4, 2 * r + 12, 2 * r + 8, rgb(130, 84, 44));
    for (int k = 1; k < 4; k++) t.drawFastHLine(cx - r - 6, cy - r - 4 + k * (2 * r + 8) / 4, 2 * r + 12, rgb(96, 60, 30));
    // The ring: red and white, lit at the outer top left, the rope round it.
    for (int q = 0; q < 8; q++) {
        const float a0 = q * 0.7854f, a1 = a0 + 0.7854f; const uint16_t col = (q & 1) ? a : c;
        for (float s = a0; s < a1; s += 0.05f) {
            const float lit = -cosf(s + 0.785f) * 0.3f;
            t.drawLine(cx + (int)(cosf(s) * rin), cy + (int)(sinf(s) * rin), cx + (int)(cosf(s) * r), cy + (int)(sinf(s) * r), tone(col, lit));
        }
    }
    t.drawCircle(cx, cy, r, tone(c, -0.5f)); t.drawCircle(cx, cy, rin, tone(c, -0.5f));
    for (int q = 0; q < 4; q++) { const float s = q * 1.5708f + 0.39f; t.fillCircle(cx + (int)(cosf(s) * (r + rin) / 2), cy + (int)(sinf(s) * (r + rin) / 2), 2, rgb(220, 200, 150)); }
    label(t, cx, cy, w0, face, rin * 2 - 4, h / 9, rgb(255, 230, 160), rgb(60, 30, 10));
    (void)now;
}
void pParcel(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 80 / 100, d = h / 5, hh = h - d, x = cx - w / 2 - d / 2, y = by - hh;
    coverText(x, by - h, w + d, h + 2);
    box3d(t, x, y, w, hh, d, c);
    // The tape over the top and down the front.
    const int tx = x + w / 2 - w / 10, tw = w / 5;
    t.fillTriangle(tx, y, tx + d, y - d, tx + tw + d, y - d, tone(c, 0.5f));
    t.fillTriangle(tx, y, tx + tw + d, y - d, tx + tw, y, tone(c, 0.5f));
    t.fillRect(tx, y, tw, hh / 3, tone(c, 0.38f));
    // The leaf sticker.
    const int lx = x + w / 4, ly = y + hh * 62 / 100; t.fillEllipse(lx, ly, w / 8, w / 14, a); t.drawLine(lx - w / 8, ly, lx + w / 8, ly, tone(a, -0.5f));
    label(t, x + w * 62 / 100, y + hh * 62 / 100, w0, face, w / 2, h / 10, rgb(200, 30, 30), tone(c, 0.4f));
    (void)now;
}
void pParka(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h * 70 / 100, x0 = cx - w / 2, y0 = by - h + h / 5;
    coverText(x0 - w / 4, by - h, w * 3 / 2, h + 2);
    // Sleeves, then the puffs, each a lit roll.
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 4; k++) t.fillRoundRect(cx + s * (w / 2 + w / 8) - w / 8, y0 + 4 + k * h / 7, w / 4, h / 7 + 2, h / 14, tone(c, -0.1f - k * 0.05f));
    for (int k = 0; k < 5; k++) {
        const int py = y0 + k * (by - y0) / 5, ph = (by - y0) / 5 + 2;
        t.fillRoundRect(x0, py, w, ph, ph / 2, c);
        t.drawFastHLine(x0 + 4, py + 2, w - 8, tone(c, 0.45f)); t.drawFastHLine(x0 + 4, py + ph - 2, w - 8, tone(c, -0.5f));
    }
    t.drawFastVLine(cx, y0, by - y0, tone(c, -0.6f));
    // The hood, its fur.
    t.fillCircle(cx, y0 - h / 14, w * 36 / 100, tone(c, -0.2f)); t.fillCircle(cx, y0 - h / 14 + 2, w * 24 / 100, rgb(40, 30, 30));
    for (int i = 0; i < 40; i++) { const float an = i * 0.157f; const int rr = w * 30 / 100 + (int)(hash32(i) % 3); t.drawPixel(cx + (int)(cosf(an) * rr), y0 - h / 14 + 2 + (int)(sinf(an) * rr), a); }
    // The tag, swinging.
    const int sw = (int)(sinf(now / 300.0f) * 4), tx = x0 + w + w / 8 + sw, ty = y0 + h / 6;
    t.drawLine(x0 + w - 4, y0 + 4, tx, ty, C_WHITE);
    t.fillRect(tx - w / 4, ty, w / 2, h / 7, rgb(255, 210, 63));
    label(t, tx, ty + h / 14, w0, face, w / 2 - 4, h / 12, C_BLACK, rgb(255, 210, 63));
}
void pBadge(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int r = h * 46 / 100, cy = by - h / 2;
    coverText(cx - r - 2, by - h, 2 * r + 4, h + 2);
    // A six-point star, each point split light and dark down its middle.
    for (int k = 0; k < 6; k++) {
        const float an = -1.5708f + k * 1.0472f; const int tx = cx + (int)(cosf(an) * r), ty = cy + (int)(sinf(an) * r);
        const int lx = cx + (int)(cosf(an - 0.52f) * r * 0.5f), ly = cy + (int)(sinf(an - 0.52f) * r * 0.5f), rx = cx + (int)(cosf(an + 0.52f) * r * 0.5f), ry = cy + (int)(sinf(an + 0.52f) * r * 0.5f);
        const float lit = -cosf(an + 0.785f) * 0.35f;
        t.fillTriangle(cx, cy, lx, ly, tx, ty, tone(c, lit + 0.15f)); t.fillTriangle(cx, cy, tx, ty, rx, ry, tone(c, lit - 0.2f));
        t.fillCircle(tx, ty, r / 10 > 1 ? r / 10 : 1, tone(c, 0.3f));
    }
    t.fillCircle(cx, cy, r / 2, a); t.drawCircle(cx, cy, r / 2, tone(c, 0.5f));
    label(t, cx, cy, w0, face, r - 2, r / 4, C_WHITE, tone(a, -0.6f));
    const float g = (now % 1800) / 1800.0f; if (g < 0.3f) glint(t, cx - r / 2, cy - r / 2, (int)(g * 15));
}
void pCamera(TFT_eSPI& t, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now) {
    const int w = h, hh = h * 30 / 100, x0 = cx - w / 2, y0 = by - h + h / 6;
    coverText(x0 - 4, by - h, w + 8, h + 2);
    // The mount, the housing, the lens, the light.
    t.fillRect(x0 + w - w / 6, y0 - h / 6, w / 10, h / 6 + hh / 2, tone(c, -0.3f));
    cylLying(t, x0 + w / 6, y0, w * 2 / 3, hh, c);
    t.fillRect(x0, y0 - 2, w / 5, hh + 4, tone(c, -0.15f));
    ball(t, x0 + w / 10, y0 + hh / 2, hh / 3, rgb(30, 40, 110));
    if ((now / 500) & 1) t.fillCircle(x0 + w * 3 / 4, y0 + hh / 4, 2, rgb(232, 28, 40));
    // The tentacle that came with it, up from below and round the housing.
    for (int i = 1; i <= 16; i++) {
        const float k = i / 16.0f; const int nx = x0 + w / 3 + (int)(sinf(k * 7 + now / 400.0f) * w / 6), ny = by - (int)(k * (by - y0 - hh / 2));
        const int th = (int)((1 - k) * h / 12) + 2;
        t.fillCircle(nx, ny, th, a); if ((i & 3) == 0) t.fillCircle(nx - th / 2, ny, th / 3 > 0 ? th / 3 : 1, tone(a, 0.5f));
    }
    label(t, cx + w / 8, y0 + hh / 2, w0, face, w / 2, hh / 3, tone(c, -0.6f), c);
}

// Any prop, by its id.
inline uint8_t adPropId(uint8_t ad) { return ad == 12 ? (uint8_t)PR_BUCKET : AD_STYLE[ad].prop; }
const char* adWord(uint8_t ad);
bool propNew(TFT_eSPI& t, uint8_t id, int cx, int by, int h, uint16_t c, uint16_t a, const char* w0, uint8_t face, uint32_t now);
void prop(TFT_eSPI& t, uint8_t id, int cx, int by, int h, uint16_t c, uint16_t a, const char* word, uint8_t face, uint32_t now) {
    if (propNew(t, id, cx, by, h, c, a, word, face, now)) return;
    switch (id) {
        case PR_HAT: pHat(t, cx, by, h, c, a, word, face, now); break;
        case PR_BOOK: pBook(t, cx, by, h, c, a, word, face, now); break;
        case PR_FLOSS: pFloss(t, cx, by, h, c, a, word, face, now); break;
        case PR_MOON: pMoon(t, cx, by, h, c, a, word, face, now); break;
        case PR_LADDER: pLadder(t, cx, by, h, c, a, word, face, now); break;
        case PR_JAR: pJar(t, cx, by, h, c, a, word, face, now); break;
        case PR_VHS: pVhs(t, cx, by, h, c, a, word, face, now); break;
        case PR_LAMP: pLamp(t, cx, by, h, c, a, word, face, now); break;
        case PR_CAN: pCan(t, cx, by, h, c, a, word, face, now); break;
        case PR_PERFUME: pPerfume(t, cx, by, h, c, a, word, face, now); break;
        case PR_SHADES: pShades(t, cx, by, h, c, a, word, face, now); break;
        case PR_PILLS: pPills(t, cx, by, h, c, a, word, face, now); break;
        case PR_HELMET: pHelmet(t, cx, by, h, c, a, word, face, now); break;
        case PR_SCOUTER: pScouter(t, cx, by, h, c, a, word, face, now); break;
        case PR_SHIELD: pShield(t, cx, by, h, c, a, word, face, now); break;
        case PR_PIPE: pPipe(t, cx, by, h, c, a, word, face, now); break;
        case PR_RING: pRing(t, cx, by, h, c, a, word, face, now); break;
        case PR_PARCEL: pParcel(t, cx, by, h, c, a, word, face, now); break;
        case PR_PARKA: pParka(t, cx, by, h, c, a, word, face, now); break;
        case PR_BADGE: pBadge(t, cx, by, h, c, a, word, face, now); break;
        case PR_DIAMOND: pDiamond(t, cx, by, h, c, a, word, face, now); break;
        default: pCamera(t, cx, by, h, c, a, word, face, now); break;
    }
}
// How wide a prop stands, for laying out a row of them.
int propW(uint8_t id, int h) {
    switch (id) {
        case PR_SHADES: case PR_SCOUTER: case PR_CAMERA: return h * 115 / 100;
        case PR_RING: return h * 92 / 100;
        case PR_BUCKET: return h;
        case PR_PARCEL: case PR_HAT: case PR_MOON: case PR_BADGE: case PR_PARKA: case PR_DIAMOND: return h * 90 / 100;
        case PR_PILLS: case PR_LAMP: return h * 80 / 100;
        default: return h * 70 / 100;
    }
}
// A commercial's own prop, with its own word, on its own shadow.
void adProp(TFT_eSPI& t, uint8_t ad, int cx, int by, int h, uint32_t now, const char* word = nullptr, uint16_t body = 0, uint16_t acc = 0) {
    const AdStyle& s = AD_STYLE[ad];
    floorShadow(t, cx, by, propW(adPropId(ad), h) * 6 / 10);
    prop(t, adPropId(ad), cx, by, h, body ? body : s.body, acc ? acc : s.accent, word ? word : adWord(ad) ? adWord(ad) : (s.label ? s.label : ADS[ad].word), s.face, now);
}
// A commercial's name in its own brand face, as big as fits, loud.
void brandTitle(TFT_eSPI& t, uint8_t ad, int cx, int y, int maxW, int capPx, uint16_t c, uint16_t o, uint16_t drop, int maxH = 0) {
    const char* s = ADS[ad].name; const uint8_t face = AD_STYLE[ad].face;
    uint8_t code = sf(face, (int)(capPx / K));
    while (((code - 16) & 7) > 0 && sfW(s, code) > maxW) code--;
    if (sfW(s, code) <= maxW) { ftLoud(t, cx - sfW(s, code) / 2, y, s, c, o, drop, code, 2); return; }
    // Two lines, split at the middle space.
    char b[48]; snprintf(b, sizeof b, "%s", s); const int n = (int)strlen(b); int cut = -1;
    for (int i = 0; i < n; i++) if (b[i] == ' ' && (cut < 0 || abs(i - n / 2) < abs(cut - n / 2))) cut = i;
    if (cut < 0) { ftLoud(t, cx - sfW(s, code) / 2, y, s, c, o, drop, code, 2); return; }
    b[cut] = 0; const char* l2 = b + cut + 1;
    code = sf(face, (int)(capPx * 7 / 10 / K));
    while (((code - 16) & 7) > 0 && (sfW(b, code) > maxW || sfW(l2, code) > maxW)) code--;
    if (maxH) {   // the smallest screens: two lines have to end above what is under them
        while (((code - 16) & 7) > 0 && sfLine(code) + sfCap(code) + 2 > maxH) code--;
        if (sfLine(code) + sfCap(code) + 2 > maxH) { code = sfFit(F_NEWS, s, maxW, maxH - 2); ftLoud(t, cx - sfW(s, code) / 2, y + (maxH - sfCap(code)) / 2, s, c, o, drop, code, 2); return; }
    }
    ftLoud(t, cx - sfW(b, code) / 2, y, b, c, o, drop, code, 2);
    ftLoud(t, cx - sfW(l2, code) / 2, y + sfLine(code), l2, c, o, drop, code, 2);
}
