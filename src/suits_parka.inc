// UNICORN's horn and the SNOW PARKA, drawn with the same light everything else
// he wears has. No state: where things hang comes off the clock.

struct Cloth { uint16_t hi, mid, lo; };
// A hood, one row at a time from its outside edge in to an oval window: lit
// down the left, shaded down the right, one number per row for every edge.
template <typename H, typename C> static void clothHood(TFT_eSPI& t, int cx, int y0, int y1, int wy, float rx, float ry, int k, float s, H half, C cloth) {
    for (int y = y0 - k; y <= y1 + k; y++) {
        const int yy = y < y0 ? y0 : y > y1 ? y1 : y, xo = half(yy) - (y == yy ? 0 : k);
        const float d = (float)(y - wy);
        const int xi = fabsf(d) < ry ? (int)(rx * sqrtf(1.0f - d * d / (ry * ry))) : 0;
        const int xk = fabsf(d) < ry - k ? (int)((rx - k) * sqrtf(1.0f - d * d / ((ry - k) * (ry - k)))) : 0;
        const int e = xo + k;
        t.drawFastHLine(cx - e, y, e - xk + 1, Look::KEY); t.drawFastHLine(cx + xk, y, e - xk + 1, Look::KEY);
        if (y != yy || xo <= xi) continue;
        const Cloth c = cloth(yy); const int w = xo - xi;
        t.drawFastHLine(cx - xo, y, w + 1, c.mid); t.drawFastHLine(cx + xi, y, w + 1, c.mid);
        const int hi = (int)(2.2f * s), lo = (int)(4.2f * s);
        if (hi && w > hi) t.drawFastHLine(cx - xo + 1, y, hi, c.hi);
        t.drawFastHLine(cx + xo - (w < lo ? w : lo) + 1, y, w < lo ? w : lo, c.lo);
    }
}
// ---- UNICORN --------------------------------------------------------------
static const uint16_t UNI_BAND[5] = { Look::c332(7, 3, 2), Look::c332(7, 6, 1), Look::c332(3, 7, 2), Look::c332(2, 5, 3), Look::c332(5, 3, 3) };
static void uniHorn(TFT_eSPI& t, int cx, int by, uint32_t now, float s) {
    const int H = (int)(25 * s), k = s >= 2.4f ? 2 : 1; const float W = 4.7f * s;
    const uint32_t g = now % 4600;                                      // a light runs up it now and then
    const float shine = g < 700 ? g / 700.0f : -1;
    for (int y = -k; y <= H + k; y++) {
        const float v = (float)y / H; const int w = (int)(W * (1 - v)), e = (y < 0 ? (int)W : w > 0 ? w : 0) + k;
        t.drawFastHLine(cx - e, by - y, 2 * e + 1, Look::KEY);
        if (y < 0 || y > H) continue;
        for (int x = -w; x <= w; ) {                                    // the twist: a band is a slope across the cone
            const float q = v * 6.0f + 0.42f * (w ? (float)x / W : 0.0f) + 0.4f; const int band = (int)q; const bool color = q - band < 0.46f;
            int n = 1;
            while (x + n <= w) { const float r = v * 6.0f + 0.42f * ((float)(x + n) / W) + 0.4f; if ((int)r != band || (r - (int)r < 0.46f) != color) break; n++; }
            uint16_t c = color ? UNI_BAND[band % 5] : Look::c332(7, 7, 3);
            if (shine >= 0 && fabsf(v - shine) < 0.07f) c = Theme::WHITE;
            t.drawFastHLine(cx + x, by - y, n, c);
            if (!color && x + n > w && w > 2) t.drawFastHLine(cx + w - w / 3, by - y, w / 3 + 1, Look::c332(5, 5, 3));
            x += n;
        }
    }
}

// ---- SNOW PARKA -------------------------------------------------------------
static const Cloth PK = { Look::c332(7, 5, 1), Look::c332(7, 4, 0), Look::c332(6, 2, 0) };
static const uint16_t PK_FUR = Look::c332(7, 6, 2), PK_FUR2 = Look::c332(5, 4, 1), PK_KNIT = Look::c332(3, 1, 0);
static void parkaCoat(TFT_eSPI& t, int cx, int hy, float s, int half) {
    auto S = [s](float v) { return (int)lroundf(v * s); };
    const int k = S(1) > 1 ? S(1) : 1, x0 = cx - S(half + 1), w = 2 * S(half + 1), y0 = hy + S(21), h = S(25);
    t.fillRoundRect(x0 - k, y0 - k, w + 2 * k, h + 2 * k, S(6), Look::KEY);
    t.fillRoundRect(x0, y0, w, h, S(5), PK.mid);
    t.fillRect(x0 + w - S(4), y0 + S(4), S(4), h - S(8), PK.lo);
    for (int i = 0; i < 2; i++) { const int y = hy + S(29.5f + i * 5.5f); t.drawFastHLine(x0, y, w, PK.lo); t.drawFastHLine(x0 + S(1), y + 1, w - S(5), PK.hi); }   // quilted
    for (int sg = -1; sg <= 1; sg += 2) {                                 // pockets, with their flaps
        const int px = cx + sg * S(6.2f) - S(3);
        t.fillRect(px, hy + S(36), S(6), S(6), PK.lo); t.fillRect(px + 1, hy + S(37), S(6) - 2, S(5) - 1, PK.mid);
        t.fillRect(px - 1, hy + S(35.4f), S(6) + 2, S(2), Look::KEY); t.fillRect(px, hy + S(35.4f), S(6), S(2) - 1, PK.hi);
    }
    t.fillRect(cx - S(1.4f), y0, S(2.8f), h, PK.lo); t.fillRect(cx - S(0.5f), y0, S(1) > 0 ? S(1) : 1, h, Look::c332(7, 7, 2));   // the zip
    for (int y = y0 + 1; y < y0 + h; y += 2 * k) t.drawFastHLine(cx - S(0.5f), y, S(1) > 0 ? S(1) : 1, PK_KNIT);
    for (int i = -4; i <= 4; i++) { const int r = S(2.1f + (i & 1) * 0.4f); t.fillCircle(cx + S(i * (half + 0.4f) / 4.2f), hy + S(45), r + k, Look::KEY); }
    for (int i = -4; i <= 4; i++) t.fillCircle(cx + S(i * (half + 0.4f) / 4.2f), hy + S(45), S(2.1f + (i & 1) * 0.4f), i & 1 ? PK_FUR2 : PK_FUR);
}
static void parkaBoots(TFT_eSPI& t, float s) {
    auto S = [s](float v) { return (int)lroundf(v * s); }; const int k = S(1) > 1 ? S(1) : 1;
    for (int i = 0; i < 2; i++) {
        const int x = i ? s_footRx : s_footLx, y = i ? s_footRy : s_footLy, w = S(12), h = S(6);
        t.fillRoundRect(x - k, y - S(3) - k, w + 2 * k, h + S(3) + 2 * k, S(2.4f), Look::KEY);
        t.fillRoundRect(x, y - S(1), w, h, S(2.2f), Look::c332(3, 1, 0)); t.fillRect(x + S(1.4f), y, S(4), S(1), Look::c332(5, 3, 1));
        t.fillRect(x, y + h - S(1.6f), w, S(1.6f), Look::c332(6, 6, 2));                                // the sole
    }
}
static void parkaHood(TFT_eSPI& t, int cx, int oy, uint32_t now, float s) {
    auto S = [s](float v) { return (int)lroundf(v * s); };
    const int R = S(23), k = s >= 2.4f ? 2 : 1, wy = oy - S(3.6f); const float rx = 17.2f * s, ry = 12.4f * s;
    clothHood(t, cx, oy - R, oy + R, wy, rx, ry, k, s, [&](int y) { const int d = y - oy, q = R * R - d * d; return q > 0 ? (int)sqrtf((float)q) : 0; }, [&](int y) {
        return y < oy - R + S(3) ? Cloth{ PK.hi, PK.hi, PK.mid } : y > oy + R - S(5) ? Cloth{ PK.mid, PK.lo, PK.lo } : PK; });
    // The seam over the top, and the light on the shoulder of the hood.
    for (int y = oy - (int)(R * 0.80f); y < oy - (int)(R * 0.50f); y++) { const int d = oy - y, q = (R - S(2.8f)) * (R - S(2.8f)) - d * d; if (q > 0) t.drawFastHLine(cx - (int)sqrtf((float)q), y, S(1.8f) > 1 ? S(1.8f) : 2, Look::c332(7, 7, 2)); }
    // Fur all the way round the window, in tufts, stirring.
    // Worked out twice, once for the ink: a table of them would sit on the stack every time he is drawn.
    const int n = 34; const uint32_t stir = now % 2600 * 65536 / 2600;       // turns of 65536, as isin256 wants them
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {
        const uint32_t q = (uint32_t)(i * 2654435761u) >> 24; const uint16_t ph = (uint16_t)(i * 65536 / n);
        const float c = Theme::isin256((uint16_t)(ph + 16384)) / 256.0f, sn = Theme::isin256(ph) / 256.0f, l = 0.05f / 256 * Theme::isin256((uint16_t)(stir + i * 9387)) + 0.06f, m = l - 0.08f, ink = pass ? 0 : k * 1.7f;
        const float out = (1.8f + (q & 7) * 0.14f) * s + ink, in = (0.8f + (q >> 3 & 7) * 0.07f) * s + ink; const int e = pass ? 0 : k;
        auto X = [&](float u, float d) { return cx + (int)lroundf(u * (rx + d)); }; auto Y = [&](float u, float d) { return wy + (int)lroundf(u * (ry + d)); };
        const int x1 = X(c + 0.13f * sn, 0), y1 = Y(sn - 0.13f * c, 0), x2 = X(c - 0.13f * sn, 0), y2 = Y(sn + 0.13f * c, 0), x3 = X(c - l * sn, out), y3 = Y(sn + l * c, out), bx = X(c, 0.4f * s), by = Y(sn, 0.4f * s);
        const uint16_t col = !pass ? Look::KEY : i % 3 == 1 ? PK_FUR2 : PK_FUR;
        fillTri(t, x1, y1, x2, y2, x3, y3, col); fillTri(t, x1, y1, x2, y2, X(c - m * sn, -in), Y(sn + m * c, -in), col);
        t.fillCircle(bx, by, S(1.7f) + e, col);
        if (pass && i % 3 == 0) t.drawLine(bx, by, (bx + x3) / 2, (by + y3) / 2, Look::c332(7, 7, 3));
    }
}
static void parkaMitt(TFT_eSPI& t, int x, int y, int sg, float ux, float uy, float s) {
    auto S = [s](float v) { return (int)lroundf(v * s); }; const int k = S(1) > 1 ? S(1) : 1; const uint16_t c = Look::c332(4, 2, 0), hi = Look::c332(6, 4, 1);
    const int bx = x - (int)(ux * 4.6f * s), by = y - (int)(uy * 4.6f * s); const float w = 4.6f * s;    // the knit cuff
    wideLine(t, bx - uy * w, by + ux * w, bx + uy * w, by - ux * w, S(3) + 2 * k, Look::KEY); wideLine(t, bx - uy * w, by + ux * w, bx + uy * w, by - ux * w, S(3), PK_FUR);
    const int tx = x - sg * S(4), ty = y - S(1);
    t.fillCircle(tx, ty, S(2.4f) + k, Look::KEY); t.fillCircle(x, y, S(5) + k, Look::KEY);
    t.fillCircle(x, y, S(5), c); t.fillCircle(tx, ty, S(2.4f), c); t.fillCircle(x - S(1.6f), y - S(1.6f), S(1.5f), hi);
}
static void parkaSleeve(TFT_eSPI& t, int x0, int y0, int x1, int y1, float s) {      // an arm that goes up past the hood
    const int k = s >= 2.4f ? 2 : 1;
    wideLine(t, x0, y0, x1, y1, (int)(7.4f * s) + 2 * k, Look::KEY); wideLine(t, x0, y0, x1, y1, (int)(7.4f * s), PK.mid);
}
static void parkaCords(TFT_eSPI& t, int cx, int oy, uint32_t now, float s) {
    auto S = [s](float v) { return (int)lroundf(v * s); }; const int y = oy + S(11);
    for (int sg = -1; sg <= 1; sg += 2) {
        const int d = (int)(sinf(suitTurn(now, 2800) + sg * 0.5f) * 1.3f * s), x = cx + sg * S(4);
        wideLine(t, x, y, x + sg * S(1) + d, y + S(9), S(1.4f) > 1 ? S(1.4f) : 2, Look::c332(7, 7, 2));
        t.fillRoundRect(x + sg * S(1) + d - S(1.6f) - 1, y + S(8) - 1, S(3.2f) + 2, S(4) + 2, S(1), Look::KEY); t.fillRoundRect(x + sg * S(1) + d - S(1.6f), y + S(8), S(3.2f), S(4), S(1), PK_KNIT);
    }
}
