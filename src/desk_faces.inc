// The clocks that come with a case of their own: FLIP and TUBES.
// ui_desk.cpp works out where one goes and how big; what is in here draws it.
// Everything is laid out at MEDIUM on a 320x240 screen and scaled by k.
constexpr uint16_t C3(uint16_t r, uint16_t g, uint16_t b) {          // a color the 8-bit frame holds exactly
    return (uint16_t)((((r * 255 / 7) & 0xF8) << 8) | (((g * 255 / 7) & 0xFC) << 3) | ((b * 255 / 3) >> 3));
}
enum : uint8_t { FACE_FLIP = 2, FACE_TUBES = 3 };    // Settings::clockFont()

// ---- numerals as pen strokes, on a grid ten wide and sixteen tall ----------
void penLine(TFT_eSPI& t, float ax, float ay, float bx, float by, float w, uint16_t c) {
    const float dx = bx - ax, dy = by - ay, L = sqrtf(dx * dx + dy * dy);
    if (w < 1.6f || L < 0.01f) { t.drawLine((int)lroundf(ax), (int)lroundf(ay), (int)lroundf(bx), (int)lroundf(by), c); return; }
    // Row by row, from the outline of the stroke itself: triangles with a disc
    // on each joint left pimples along every curve.
    const float q = w / 2, nx = -dy / L * q, ny = dx / L * q;
    const int y0 = (int)ceilf((ay < by ? ay : by) - q), y1 = (int)floorf((ay > by ? ay : by) + q);
    for (int y = y0; y <= y1; y++) {
        float lo = 1e6f, hi = -1e6f;
        auto at = [&](float x) { if (x < lo) lo = x; if (x > hi) hi = x; };
        const float ea = y - ay, eb = y - by;
        if (fabsf(ea) <= q) { const float s = sqrtf(q * q - ea * ea); at(ax - s); at(ax + s); }
        if (fabsf(eb) <= q) { const float s = sqrtf(q * q - eb * eb); at(bx - s); at(bx + s); }
        if (fabsf(dy) > 0.01f) for (int s = -1; s <= 1; s += 2) { const float u = (y - (ay + ny * s)) / dy; if (u >= 0 && u <= 1) at(ax + nx * s + dx * u); }
        const int x0 = (int)lroundf(lo), x1 = (int)lroundf(hi);
        if (hi >= lo && x1 > x0) t.drawFastHLine(x0, y, x1 - x0, c);
    }
}
// Points of a digit, two bytes each in quarters of a grid square; 255 lifts the pen.
const uint8_t PEN[] = {
    20,4, 28,6, 33,13, 36,24, 36,40, 33,51, 28,58, 20,60, 12,58, 7,51, 4,40, 4,24, 7,13, 12,6, 20,4, 255,255,                     // 0
    10,14, 23,4, 23,60, 255,255,                                                                                                  // 1
    5,19, 7,11, 13,5, 20,4, 28,5, 34,11, 35,19, 33,27, 5,60, 36,60, 255,255,                                                      // 2
    6,11, 13,5, 20,4, 28,6, 33,12, 33,20, 28,28, 19,31, 28,33, 34,39, 35,47, 32,55, 26,59, 18,60, 10,58, 5,52, 255,255,           // 3
    28,60, 28,4, 4,44, 38,44, 255,255,                                                                                            // 4
    33,4, 9,4, 6,30, 13,25, 21,24, 29,27, 35,34, 36,43, 33,53, 26,59, 18,60, 10,58, 4,52, 255,255,                                // 5
    29,4, 14,20, 7,31, 4,42, 7,52, 13,58, 20,60, 28,58, 34,52, 36,43, 34,33, 28,27, 20,25, 12,27, 6,34, 255,255,                  // 6
    4,4, 36,4, 16,60, 255,255,                                                                                                    // 7
    20,4, 28,6, 33,12, 33,20, 28,27, 20,30, 12,27, 7,20, 7,12, 12,6, 20,4, 255,254, 20,31, 29,34, 35,40, 36,47, 33,54, 28,58, 20,60, 12,58, 7,54, 4,47, 5,40, 11,34, 20,31, 255,255,   // 8
    34,30, 28,37, 20,39, 12,37, 6,31, 4,22, 6,12, 12,6, 20,4, 27,6, 33,12, 36,22, 33,33, 26,44, 11,60, 255,255 };                 // 9
void penDigit(TFT_eSPI& t, float x, float y, float w, float h, int d, float pen, uint16_t c) {
    const uint8_t* p = PEN;
    for (int skip = d; skip > 0; p += 2) if (p[0] == 255 && p[1] == 255) skip--;
    float ax = 0, ay = 0; bool down = false;
    for (;; p += 2) {
        if (p[0] == 255) { if (p[1] == 255) return; down = false; continue; }
        const float bx = x + p[0] * w / 40, by = y + p[1] * h / 64;
        if (down) penLine(t, ax, ay, bx, by, pen, c);
        ax = bx; ay = by; down = true;
    }
}

// What the four places read, what they read a minute ago, and how long since.
struct FaceTime { char d[4], was[4]; uint32_t at; bool any; };
FaceTime s_ft = { {' ', ' ', ' ', ' '}, {' ', ' ', ' ', ' '}, 0, false };
float faceTurn(const char* tm, uint32_t now) {       // "5:48" in, seconds since the last change out
    char d[4] = {' ', ' ', ' ', ' '}; int n = 0;
    for (const char* p = tm; *p; p++) if (*p != ':') n++;
    int i = 4 - n; for (const char* p = tm; *p && i < 4; p++) if (*p != ':') { if (i >= 0) d[i] = *p; i++; }
    if (memcmp(d, s_ft.d, 4)) {
        memcpy(s_ft.was, s_ft.any ? s_ft.d : d, 4); memcpy(s_ft.d, d, 4); s_ft.at = s_ft.any ? now : now - 60000u; s_ft.any = true;
    }
    return (float)(now - s_ft.at) / 1000.0f;
}
int faceDigit(char c) { return c >= '0' && c <= '9' ? c - '0' : -1; }

struct Face { int x, y, w, h, z; float k; };         // z is the size of the date's letters
Face faceFit(uint8_t face, float k) {
    static const uint8_t W[2] = { 188, 178 }, H[2] = { 57, 55 };
    Face f; f.k = k; f.x = f.y = 0; f.w = (int)(W[face - FACE_FLIP] * k + 0.5f);
    f.z = k < 1.4f ? 2 : k < 2.2f ? 3 : 4;
    while (f.z > 1 && f.z * 61 + 14 > f.w) f.z--;
    f.h = (int)(H[face - FACE_FLIP] * k + 0.5f) + 7 * f.z + 5;
    return f;
}

// One flap: the top half of `d` or the bottom, squashed towards the hinge.
void flipHalf(TFT_eSPI& t, int x, int y, int w, int h, int d, bool top, float squash, uint16_t ink) {
    const int mid = y + h / 2, hh = (int)(h / 2 * squash); if (hh < 1) return;
    // setViewport() replaces the one the 3.5" draws its two bands through: see
    // drawClockBackdrop(), which this follows.
    const int32_t vx = t.getViewportX(), vy = t.getViewportY(), vw = t.getViewportWidth(), vh = t.getViewportHeight(); const bool vd = t.getViewportDatum();
    const int X = x + vx, M = mid + vy, r = h / 11;
    t.setViewport(X, top ? M - hh : M, w, hh, false);
    if (top) { t.fillRoundRect(X, M - hh, w, hh + r, r, C3(2, 2, 1)); t.fillRect(X + r, M - hh, w - 2 * r, 1, C3(4, 4, 2)); }
    else     { t.fillRoundRect(X, M - r, w, hh + r, r, C3(1, 1, 1)); }
    if (d >= 0) penDigit(t, X + w * 0.2f, M - h * 0.36f * squash, w * 0.6f, h * 0.72f * squash, d, w * 0.165f, ink);
    t.setViewport(vx, vy, vw, vh, vd);
}
void leaf(TFT_eSPI& t, int x, int y, int w, int h, const char* s, int z, uint16_t ink) {     // a small printed card
    t.fillRoundRect(x, y, w, h, 2, Theme::BLACK); t.fillRect(x + 2, y, w - 4, 1, C3(2, 2, 1));
    t.setTextSize((uint8_t)z); t.setTextColor(ink); t.setCursor(x + (w - t.textWidth(s) + z) / 2, y + (h - 7 * z + 1) / 2); t.print(s); t.setTextSize(1);
}
void faceFlip(TFT_eSPI& t, const Face& f, float turned, const char* const part[3], const char* half, int sec, bool set) {
    auto S = [&](float v) { return (int)(v * f.k + 0.5f); };
    const uint16_t ink = set ? C3(7, 7, 3) : C3(4, 4, 2);
    t.fillRoundRect(f.x, f.y, f.w, f.h, S(9), Theme::BLACK);
    t.fillRoundRect(f.x + 1, f.y + 1, f.w - 2, f.h - 2, S(8), C3(4, 1, 0));
    t.fillRoundRect(f.x + 1, f.y + 1, f.w - 2, f.h - 2 - S(3), S(8), C3(7, 3, 0));
    t.fillRect(f.x + S(9), f.y + 2, f.w - S(18), S(1.6f), C3(7, 6, 1));
    t.fillRoundRect(f.x + S(5), f.y + S(6), f.w - 2 * S(5), S(47), S(4), Theme::BLACK);
    const int cw = S(35), ch = S(42), cy = f.y + S(8.5f);
    for (int i = 0; i < 4; i++) {
        const int x = f.x + S(8) + i * (cw + S(2)) + (i > 1 ? S(6) : 0), d = faceDigit(s_ft.d[i]), o = faceDigit(s_ft.was[i]);
        float p = 1; if (d != o) { p = turned / 0.42f - (3 - i) * 0.22f; p = p < 0 ? 0 : p > 1 ? 1 : p; }
        flipHalf(t, x, cy, cw, ch, p > 0 ? d : o, true, 1, ink); flipHalf(t, x, cy, cw, ch, p < 1 ? o : d, false, 1, ink);
        if (p > 0 && p < 0.5f) flipHalf(t, x, cy, cw, ch, o, true, 1 - p * 2, ink); else if (p >= 0.5f && p < 1) flipHalf(t, x, cy, cw, ch, d, false, p * 2 - 1, ink);
        const int my = cy + ch / 2, pin = S(2.4f) < 2 ? 2 : S(2.4f);
        t.fillRect(x, my - 1, cw, f.k >= 1.6f ? 2 : 1, Theme::BLACK);
        t.fillRect(x, my - S(4), pin, S(8), C3(5, 5, 2)); t.fillRect(x + cw - pin, my - S(4), pin, S(8), C3(5, 5, 2));
    }
    // The seconds on a drum that rolls, and AM or PM on a leaf under it.
    const int sx = f.x + f.w - S(5) - S(22), sw = S(19), z = f.k >= 1.7f ? 2 : 1; char b[4];
    const int sh = 8 * z + S(6), sy = half ? f.y + S(12) : f.y + S(6) + (S(47) - sh) / 2;
    snprintf(b, sizeof b, "%02d", sec); t.fillRoundRect(sx, sy, sw, sh, 2, set ? C3(7, 6, 2) : C3(4, 4, 2)); t.fillRect(sx, sy, sw, S(2), C3(4, 3, 1)); t.fillRect(sx, sy + sh - S(2), sw, S(2), C3(4, 3, 1));
    t.setTextSize((uint8_t)z); t.setTextColor(Theme::BLACK); t.setCursor(sx + (sw - 11 * z) / 2, sy + (sh - 7 * z) / 2 + 1); t.print(set ? b : "--"); t.setTextSize(1);
    if (half) leaf(t, sx, f.y + S(47) - 8 * z - S(1), sw, 8 * z + S(5), half, z, C3(7, 5, 0));
    // The date, a leaf a word.
    int n = 0, wd[3] = {0, 0, 0}, all = 0; t.setTextSize((uint8_t)f.z);
    for (; n < 3 && part[n][0]; n++) { wd[n] = t.textWidth(part[n]) - f.z + 8; all += wd[n] + (n ? 4 : 0); }
    t.setTextSize(1);
    const int lh = 7 * f.z + 4, ly = f.y + f.h - lh - S(3) - 2; int lx = f.x + (f.w - all) / 2;
    for (int i = 0; i < n; i++) { leaf(t, lx, ly, wd[i], lh, part[i], f.z, i ? C3(7, 7, 3) : C3(7, 5, 0)); lx += wd[i] + 4; }
}

// One glow tube at (x, y), its digit d lit (-1 is out) and g the one showing while it rolls.
void tubeOne(TFT_eSPI& t, int x, int y, float k, int d, int g, bool dip, bool set) {
    auto S = [&](float v) { return (int)(v * k + 0.5f); };
    const int tw = S(34), th = S(53), by = y + S(52) - S(2); const bool lit = d >= 0;
    t.fillCircle(x + tw / 2, y, S(2.2f), C3(4, 4, 3));                                                                 // the nipple it was sealed at
    t.fillRoundRect(x - 1, y - 1, tw + 2, th, S(14), C3(3, 3, 2)); t.fillRoundRect(x, y, tw, th - 2, S(13), lit ? C3(2, 0, 0) : C3(1, 0, 0));
    if (lit) t.fillRoundRect(x + S(4), y + S(6), tw - 2 * S(4), S(38), S(10), C3(3, 1, 0));                           // the glow in the gas
    const int gap = S(4) < 3 ? 3 : S(4); for (int v = x + S(4); v < x + tw - S(3); v += gap) t.drawFastVLine(v, y + S(7), S(38), lit ? C3(2, 0, 0) : C3(2, 1, 0));   // the anode's mesh
    const float dx = x + S(8.5f), dy = y + S(9), dw = tw - 2 * S(8.5f), dh = S(33);
    penDigit(t, dx + 1, dy + 1, dw, dh, (d + 3) % 10, 1, lit ? C3(4, 1, 0) : C3(2, 1, 0));                              // the numerals behind it
    if (lit) {
        const float u = k;
        penDigit(t, dx, dy, dw, dh, g, 8.4f * u, C3(4, 0, 0));
        penDigit(t, dx, dy, dw, dh, g, 5.4f * u, dip || !set ? C3(5, 1, 0) : C3(7, 2, 0));
        if (!dip) penDigit(t, dx, dy, dw, dh, g, 2.6f * u, set ? C3(7, 5, 0) : C3(6, 2, 0));
        if (!dip && set) penDigit(t, dx, dy, dw, dh, g, 1, C3(7, 7, 2));
    }
    t.fillRect(x + S(3), y + S(12), S(1.5f) < 1 ? 1 : S(1.5f), S(24), C3(6, 6, 3)); t.fillRect(x + tw - S(4), y + S(16), 1, S(14), C3(4, 4, 3));   // light on the glass
    t.fillRect(x - S(1), by - S(5), tw + 2 * S(1), S(5), Theme::BLACK); t.fillRect(x, by - S(4), tw, S(4), C3(6, 5, 1)); t.fillRect(x, by - S(2), tw, S(2), C3(4, 3, 0));   // its socket
    if (lit) t.fillRect(x + S(3), by, tw - 2 * S(3), S(2), C3(7, 4, 1));                                                 // and its light on the wood
}
void faceTubes(TFT_eSPI& t, const Face& f, uint32_t now, float turned, const char* date, const char* half, bool set) {
    auto S = [&](float v) { return (int)(v * f.k + 0.5f); };
    const int tw = S(34), by = f.y + S(52), bh = f.y + f.h - by;
    // The wooden base.
    t.fillRoundRect(f.x, by - 1, f.w, bh + 1, S(4), Theme::BLACK); t.fillRoundRect(f.x + 1, by, f.w - 2, bh - 1, S(3.5f), C3(3, 1, 0));
    t.fillRect(f.x + 3, by, f.w - 6, S(3), C3(5, 3, 1));
    for (int i = 0; i < 5; i++) t.fillRect(f.x + 4 + (i * 37) % (f.w / 3), by + S(5) + i * bh / 7, f.w / 2 + (i * 23) % (f.w / 4), 1, i & 1 ? C3(4, 2, 0) : C3(2, 1, 0));
    for (int i = 0; i < 4; i++) {
        const int x = f.x + S(8) + i * (tw + S(4)) + (i > 1 ? S(14) : 0), y = f.y + S(2), d = faceDigit(s_ft.d[i]); const bool lit = d >= 0;
        const bool rolling = lit && turned < 0.5f && s_ft.d[i] != s_ft.was[i];
        const uint32_t q = ((now / 70) * 2654435761u + i * 40503u) >> 16; const bool dip = lit && q % 97 == 0;        // a tube flickers now and then
        tubeOne(t, x, y, f.k, d, rolling ? (int)((now / 50 + i * 3) % 10) : d, dip, set);
    }
    const int cx = f.x + S(8) + 2 * (tw + S(4)) + S(5);
    for (int q = 0; q < 2; q++) { const int yy = f.y + S(20 + q * 15); const bool on = set && (now / 500) % 2 == 0; t.fillCircle(cx, yy, S(4), on ? C3(4, 0, 0) : C3(1, 0, 0)); t.fillCircle(cx, yy, S(2.6f), on ? C3(7, 2, 0) : C3(2, 1, 0)); if (on) t.fillCircle(cx, yy, S(1.2f), C3(7, 7, 1)); }
    // The date on a brass plate, and a small neon either side for the half of the day.
    t.setTextSize((uint8_t)f.z); const int dw = t.textWidth(date) - f.z, ph = 7 * f.z + 4, py = by + S(3) + (bh - S(3) - ph) / 2, px = f.x + (f.w - dw) / 2;
    t.fillRoundRect(px - 5, py - 1, dw + 10, ph + 2, 2, Theme::BLACK); t.fillRect(px - 4, py, dw + 8, ph, C3(6, 4, 0)); t.fillRect(px - 4, py, dw + 8, 1, C3(7, 7, 1));
    t.setTextColor(Theme::BLACK); t.setCursor(px, py + 2); t.print(date); t.setTextSize(1);
    if (half && px - 5 - f.x < 14) {                      // no room beside the plate: under the colon
        t.setTextColor(C3(7, 6, 1)); t.setCursor(cx - 5, by - 9); t.print(half);
    } else if (half) { const int z = 1; for (int q = 0; q < 2; q++) { const bool on = (half[0] == 'P') == (q == 1); const int hx = q ? px + dw + 5 + (f.x + f.w - px - dw - 5 - 11 * z) / 2 : f.x + (px - 5 - f.x - 11 * z) / 2;
        t.setTextColor(on ? C3(7, 6, 1) : C3(1, 0, 0)); t.setCursor(hx, py + (ph - 7) / 2); t.print(q ? "PM" : "AM"); } }
}

// Both. `tm` is the time as it reads, `half` is "AM", "PM" or nullptr.
void drawFace(TFT_eSPI& t, uint32_t now, uint8_t face, const Face& f, const char* tm, int sec, const char* date, const char* half, bool set) {
    const float turned = faceTurn(tm, now);
    if (face == FACE_TUBES) { faceTubes(t, f, now, turned, date, half, set); return; }
    char b[20]; snprintf(b, sizeof b, "%s", date); const char* part[3] = { b, "", "" }; int n = 1;
    if (set) for (char* p = b; *p && n < 3; p++) if (*p == ' ') { *p = 0; part[n++] = p + 1; }
    faceFlip(t, f, turned, part, half, sec, set);
}
