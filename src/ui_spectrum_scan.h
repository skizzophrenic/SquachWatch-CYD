// SCANNER: who each signal is, how sure that is, and a name of your own for
// it. Part of ui_spectrum.cpp.
struct ScanState {
    int  n, at;                     // signals; which one is up, -1 for none
    Sig::Sig s; uint16_t key;
    float mid, half, fromMid, fromHalf, e, e2;     // the lit stretch, and the glide to it
    int16_t gy, gh, gb, cy0;        // the graph and what is under it
    struct { int16_t x, y, w, h; } tabs[3], rows[8], sheet[6];
    int nrows, row0;
    float slide;
    char nm[20];
};
static ScanState* N = nullptr;
static bool scanHas() { return N->at >= 0; }
static uint16_t kc(const Sig::Sig& s) { return KC[(int)s.kind]; }
static uint16_t glow(int v) {       // softer than heat(): the close-up's own
    static const uint16_t st[] = { rgb(18, 16, 36), rgb(74, 26, 120), rgb(214, 44, 124), rgb(255, 168, 72), rgb(255, 246, 222) };
    return ramp(st, 5, v / 78.f);
}
SMALL static int chip(const char* s, int x, int y, int z, uint16_t c, bool solid = false) {
    const int w = Strip::tw(s, z) + 7 * z;
    S.rr(x, y, w, 11 * z, 11 * z / 2, solid ? c : mixc(U_BG, c, 8)); S.t(s, x + 4 * z, y + 2 * z, z, solid ? U_BG : c);
    return w;
}
static void chipR(const char* s, int x, int y, int z, uint16_t c) { chip(s, x - Strip::tw(s, z) - 7 * z, y, z, c); }

static int lit(int x);
static void scanPrep() {
    N->n = Sig::count(); N->at = -1;
    if (V.mark >= 0) for (int i = 0; i < N->n; i++) { const auto& q = Sig::at(i); if (q.half && fabsf(V.mark - q.mhz) <= q.half + 1) { N->at = i; break; } }
    if (N->at < 0 && V.pick) N->at = Sig::find(V.pick);
    // Left alone it goes round them, seven seconds each.
    if (N->at < 0 && N->n) { static uint16_t cur; static uint32_t since; int i = Sig::find(cur); if (i < 0) { i = 0; since = s_now; } if (!V.hold && s_now - since > 7000) { i = (i + 1) % N->n; since = s_now; } cur = Sig::key(Sig::at(i)); N->at = i; }
    const uint16_t old = N->key;
    if (N->at >= 0) {
        N->s = Sig::at(N->at); N->key = Sig::key(N->s); Sig::name(N->s, N->nm, sizeof N->nm);
        if (N->key != old) { N->fromMid = N->mid; N->fromHalf = N->half; V.pickAt = s_now; }
        N->mid = N->s.half ? N->s.mhz : 2442; N->half = N->s.half ? fmaxf(N->s.half + 1, V.span / 50) : 40;
        if (!old) { N->fromMid = N->mid; N->fromHalf = N->half; }
    } else { N->key = 0; V.sheet = false; }
    auto ease = [](float t) { t = 1 - clampv(t, 0.f, 1.f); return 1 - t * t * t; };
    const float age = (s_now - V.pickAt) / 1000.f; N->e = ease(age / .55f); N->e2 = ease((age - .15f) / .9f);
    s_acc = N->at >= 0 ? kc(N->s) : U_OK;
    N->slide += (V.tab - N->slide) * .35f; if (fabsf(V.tab - N->slide) < .02f) N->slide = V.tab;
    const int W = S.W, H = S.H, z = zOf(W); const bool tall = H > W, wd = z == 2 && !tall;
    N->gy = (int16_t)((wd ? 13 : 17) * z + (wd ? z : 3 * z)); N->gh = (int16_t)((tall ? H >= 400 ? 96 : 62 : wd ? 28 : H < 240 ? 36 : 50) * z); N->gb = N->gy + N->gh; N->cy0 = N->gb + (wd ? 12 : 15) * z;
    const int R = W / 160 < 1 ? 1 : W / 160;
    columns(K->smv, BINS, K->a, W); soften(K->a, K->c, W, R); soften(K->a, K->c, W, R);
    columns(peak(), BINS, K->b, W); soften(K->b, K->c, W, R); soften(K->b, K->c, W, R);
    for (int x = 0; x < W; x++) K->c[x] = (uint8_t)lit(x);
    for (int x = 0; x < W; x++) { K->y[x] = (int16_t)((N->gb << 4) - K->a[x] * N->gh * 16 / 105); K->y2[x] = (int16_t)((N->gb << 4) - (K->b[x] > 100 ? 100 : K->b[x]) * N->gh * 16 / 105); }
}
// A soft line through y[] (sixteenths of a row), th sixteenths thick.
static void curve(const int16_t* y, int w, int th, int bottom, uint16_t (*col)(int), int k) {
    for (int x = S.x0; x < S.x1 && x < w; x++) {
        const int a = y[x], l = (a + (x ? y[x - 1] : a)) / 2, r = (a + (x + 1 < w ? y[x + 1] : a)) / 2;
        int t = a < l ? a : l; if (r < t) t = r;
        int e = a > l ? a : l; if (r > e) e = r;
        t -= th / 2; e += th / 2; if (e > bottom << 4) e = bottom << 4;
        if (S.off(t >> 4, (e >> 4) - (t >> 4) + 1)) continue;
        const uint16_t c = col(x);
        for (int j = t >> 4; j << 4 < e; j++) { const int q = ((j + 1) << 4 < e ? (j + 1) << 4 : e) - (j << 4 > t ? j << 4 : t); S.dot(x, j, c, q * k / 16); }
    }
}
static int lit(int x) {             // 0..32: is this column the chosen signal's? Once a picture, into K->c
    if (N->at < 0) return 0;
    const float mid = N->fromMid + (N->mid - N->fromMid) * N->e, half = N->fromHalf + (N->half - N->fromHalf) * N->e;
    const float d = fabsf(V.lo + (float)x / S.W * V.span - mid) - half;
    return (int)(clampv(.5f - d / (V.span * .012f), 0.f, 1.f) * (N->s.half ? 32 : 19));
}
static void icon(const Sig::Sig& s, int x, int y, int z, uint16_t c) { S.bits(ICON[(int)s.kind], 9, 12, x, y, z, c); }
static void pct(char* b, int n, int v) { snprintf(b, n, "%d%%", v); }

static void scanPaint() {
    const int W = S.W, H = S.H, z = zOf(W), m = 6 * z, y1 = H - barH();
    const bool tall = H > W, wd = z == 2 && !tall, low = H < 240;
    const int hd = (wd ? 13 : 17) * z, g = wd ? 6 : 5 * z;
    const uint16_t c = s_acc; char b[32];
    S.r(0, S.y0, W, S.y1 - S.y0, U_BG);
    if (N->at >= 0 && N->s.kind == SK::JAMMER) for (int y = 0; y < hd + 20 * z; y++) S.a(0, y, W, 1, KC[0], 10 - y * 10 / (hd + 20 * z));
    S.t("SCANNER", m, (hd - 8 * z) / 2 + z, z, U_TX);
    chipR(V.hold ? "HOLDING" : "DETECTION OFF", W - 4 * z, (hd - 11 * z) / 2 + z, z, U_NO);
    if (V.span < 80) { snprintf(b, sizeof b, "%d-%d", (int)V.lo, (int)(V.lo + V.span)); S.tc(b, W * 42 / 100, (hd - 8 * z) / 2 + z, z, U_MU); }
    // the graph
    const int gy = N->gy, gh = N->gh, gb = N->gb;
    if (!S.off(gy - 2, gh + 4)) {
        for (int i = 1; i < 4; i++) S.a(0, gy + gh * i / 4, W, 1, U_LN, 14);
        for (int x = S.x0; x < S.x1; x++) {
            const int k = K->c[x], top = K->y[x] >> 4, h = gb - top; const uint16_t col = mixc(U_ID, c, k);
            if (k && N->s.half) S.a(x, gy, 1, gh, c, k * 4 / 32);
            int y = top > S.y0 ? top : S.y0; const int e = gb < S.y1 ? gb : S.y1; if (y >= e) continue;
            // The haze under the line, thicker the higher: 5 + sixteenths of the way up, stepped and not divided.
            int up = (gb - y) * 16, m = up / h; up -= m * h; const int st = 16 / h, sr = 16 % h;
            for (uint16_t* q = S.p + (y - S.y0) * S.step + x; y < e; y++, q += S.step) { *q = wireOrder(mixc(wireOrder(*q), col, 5 + m)); m -= st; up -= sr; if (up < 0) { up += h; m--; } }
        }
        curve(K->y2, W, 16 * z, gb, [](int x) { return mixc(U_ID, s_acc, K->c[x]); }, 11);
        curve(K->y, W, 27 * z, gb, [](int x) { const int k = K->c[x]; return mixc(mixc(U_ID, U_TX, 8), mixc(s_acc, U_TX, 11), k); }, 32);
        if (N->at >= 0 && N->s.kind == SK::BLUETOOTH) for (int i = 0; i < Sig::bursts(); i++) if (seen(Sig::burstMhz(i))) S.rr((int)bx(Sig::burstMhz(i), W) - 2 * z, gb - Sig::burstLevel(i) * gh / 110 - 2 * z, 5 * z, 5 * z, 5 * z / 2, U_TX);
    }
    S.r(0, gb, W, z, U_LN);
    if (V.span <= 20) axis(gb + 3 * z, z);
    else for (int q = 1; q <= 13; q++) if (seen(2407 + 5 * q)) {
        const int x = (int)bx(2407 + 5 * q, W); const bool M = q % 5 == 1 && q < 12;
        if (M || W * 5 / V.span >= 18 * z) { snprintf(b, sizeof b, "%d", q); S.tc(b, x, gb + 3 * z, z, M ? U_TX : U_MU); } else S.rr(x - z, gb + 6 * z, 2 * z, 2 * z, z, U_LN);
    }
    if (V.mark >= 0 && seen(V.mark)) {
        const int x = (int)bx(V.mark, W); S.r(x, gy, z, gh, U_TX);
        if (V.span < 40) snprintf(b, sizeof b, "%.1f", V.mark); else snprintf(b, sizeof b, "%d", (int)(V.mark + .5f));
        const int w = Strip::tw(b, z) + 7 * z; chip(b, clampv(x - w / 2, 2 * z, W - w - 2 * z), gy, z, U_TX, true);
    }
    if (N->at < 0) {                 // nobody
        const int cy = (N->cy0 + y1) / 2, r0 = wd ? 26 : 42;
        for (int i = 0; i < 3; i++) { float q = s_t * .35f + i / 3.f; q -= (int)q; const int r = (int)((10 + q * r0) * z); S.ring(W / 2, cy - (wd ? 8 : 12) * z, r - 3 * z / 2, r, 1, mixc(U_OK, U_BG, (int)(q * 32)), U_BG); }
        S.rr(W / 2 - 3 * z, cy - (wd ? 11 : 15) * z, 6 * z, 6 * z, 3 * z, U_OK);
        const bool wait = verdict().kind == Kind::LISTENING;
        S.tc(wait ? "LISTENING" : "NOBODY HERE", W / 2, cy + (wd ? 10 : 18) * z, z == 2 ? 3 : 2, U_TX);
        S.tc(wait ? "Give it a few seconds." : "Still listening. Nothing to name yet.", W / 2, cy + (wd ? 25 : 38) * z, z, U_MU);
        return;
    }
    const Sig::Sig& s = N->s;
    const char* vd = s.sure >= 90 ? "SURE" : s.sure >= 60 ? "PROBABLY" : "MAYBE"; const uint16_t vc = s.sure >= 90 ? U_OK : s.sure >= 60 ? U_NO : U_MU;
    // the headline
    int y = N->cy0; const int dx = (int)((1 - N->e) * 14 * z), lw = tall ? W - 2 * m : (wd ? 64 : 92) * z, ytop = y, hx = wd ? m + lw + g : m;
    const int i0 = s.half ? mhzBin(s.mhz) : mhzBin(Sig::bursts() ? Sig::burstMhz(0) : 2442);
    auto spark = [&](int x0, int w, int h, int yb) {
        if (S.off(yb - h, h + 1) || S.miss(x0, w)) return;
        constexpr int P = 24; uint8_t A[P], q[P]; const int st = s_histN / P;
        for (int j = 0; j < P; j++) { A[j] = 0; for (int r = 0; r < st; r++) { const int ago = (P - 1 - j) * st + r; if (ago >= s_histHave) continue; const uint8_t* o = histRow(ago); for (int i = i0 / 2 - 4; i <= i0 / 2 + 4; i++) if (i >= 0 && i < HC && cell(o, i) * 7 > A[j]) A[j] = (uint8_t)(cell(o, i) * 7); } }
        soften(A, q, P, 1);
        for (int i = 0; i < w; i++) { const float f = (float)i / w * (P - 1); const int k = (int)f, v = (int)((A[k] + (A[k + 1 < P ? k + 1 : k] - A[k]) * (f - k)) * h / 105); for (int j = 0; j < v; j++) S.dot(x0 + i, yb - 1 - j, c, j > v - 3 * z / 2 ? 30 : 9); }
    };
    {
        const bool one = !wd && !tall; const int hh = wd ? 44 : 26 * z, bw = wd ? 44 : 32 * z, x = hx + bw + (wd ? 8 : 6 * z) + dx, cwid = Strip::tw(vd, z) + 7 * z;
        S.rr(hx, y, bw, hh, (bw < hh ? bw : hh) * 28 / 100, mixc(U_S1, c, 10)); { const int q = wd ? 3 : 2 * z; icon(s, hx + (bw - 12 * q) / 2, y + (hh - 9 * q) / 2, q, c); }
        const int nz = Strip::fits(N->nm, W - x - m - (one ? 62 * z : 0), wd ? 3 : 2 * z, z); S.t(N->nm, x, y + (nz > z ? 0 : 3 * z), nz, U_TX);
        const int t2 = y + hh - (wd ? 17 : 9 * z);
        if (s.half) snprintf(b, sizeof b, "%u MHz", s.mhz); else snprintf(b, sizeof b, "HOPS AROUND");
        S.t(b, x, t2, z, c); const int x2 = x + Strip::tw(b, z) + 4 * z;
        if (one) {
            S.rr(x2, t2 + 3 * z, 2 * z, 2 * z, z, U_MU);
            if (s.half > 30) snprintf(b, sizeof b, "WHOLE BAND"); else if (s.half) snprintf(b, sizeof b, "%u MHz WIDE", s.half * 2); else snprintf(b, sizeof b, "1 MHz WIDE");
            S.t(b, x2 + 6 * z, t2, z, U_MU); chipR(vd, W - m, y, z, vc); spark(W - m - 54 * z, 54 * z, 12 * z, y + hh);
        } else { chipR(vd, W - m, t2 - (wd ? 3 : 2 * z), z, vc); const int w = W - m - cwid - 6 * z - x2; if (w > 16 * z) spark(x2, w, wd ? 14 : 9 * z, t2 + 8 * z); }
        y += hh + g;
    }
    // the close-up
    const int yL = wd ? ytop : y, lh = tall ? (H >= 400 ? 84 : 50) * z : y1 - g - yL, x0 = m, cx = tall ? m : m + lw + g, cw = W - m - cx, cy = tall ? y + lh + g : y, ch = y1 - g - cy;
    if (!S.off(yL, lh) && !S.miss(x0, lw)) {
        const float sp = s.half ? fminf(80, s.half * 2 + 9) : 80, lo = clampv((s.half ? s.mhz : 2442) - sp / 2, 2402.f, 2482 - sp); const int ih = lh - 12 * z;
        S.rr(x0, yL, lw, lh, 5 * z, U_S1);
        const int32_t p0 = (int32_t)((lo - 2402) * HC / 80 * 65536), dp = (int32_t)(sp / lw * HC / 80 * 65536);
        uint16_t base[16]; for (int q = 0; q < 16; q++) base[q] = glow(q * 7);
        const int ia = S.x0 > x0 ? S.x0 - x0 : 0, ie = S.x1 < x0 + lw ? S.x1 - x0 : lw;      // of it, what is in hand
        const int n0 = (p0 + dp * ia) >> 16, n9 = clampv((int)((p0 + dp * (ie - 1)) >> 16) + 1, n0, n0 + HC); int32_t mix[HC + 2];      // the cells in view, between two rows
        for (int j = S.y0 > yL ? S.y0 - yL : 0; j < ih && yL + j < S.y1; j++) {
            const int f16 = j * 32 / (3 * z), k = f16 >> 4, fr = f16 & 15; if (k + 1 >= s_histHave) break;
            const uint8_t* A = histRow(k); const uint8_t* D = histRow(k + 1); const int a = (int)ceilf(Strip::inset(j, lh, 5 * z)), fade = clampv((j * 100 / ih - 55) * 29 / 45, 0, 29);
            uint16_t pal[17]; for (int q = 0; q < 16; q++) pal[q] = mixc(base[q], U_S1, fade); pal[16] = pal[15];
            for (int n = n0; n <= n9; n++) { const int m = n < HC ? n : HC - 1; mix[n - n0] = (cell(A, m) * (16 - fr) + cell(D, m) * fr) << 4; }
            const int i0 = a > ia ? a : ia, i9 = lw - a < ie ? lw - a : ie; int32_t p = p0 + dp * i0; uint16_t* o = S.p + (yL + j - S.y0) * S.step + x0 + i0;
            for (int i = i0; i < i9; i++, p += dp) {
                const int32_t* c = mix + (p >> 16) - n0; const int v = c[0] + ((c[1] - c[0]) * (int)(p >> 8 & 255) >> 8);
                *o++ = wireOrder(mixc(pal[v >> 8], pal[(v >> 8) + 1], v >> 3 & 31));
            }
        }
        const int ty = yL + lh - 10 * z, w4 = 24 * z;
        for (int i = 0; i < 3; i++) if (i == 1 || lw >= 86 * z) { snprintf(b, sizeof b, "%d", (int)(lo + sp * i / 2 + .5f)); S.t(b, i == 0 ? x0 + 4 * z : i == 1 ? x0 + (lw - w4) / 2 : x0 + lw - w4 - 3 * z, ty, z, i == 1 ? U_TX : U_MU); }
        if (s.half && s.half < 30) { const int w = (int)(s.half * 2 / sp * lw); S.rr(x0 + (int)((s.mhz - lo) / sp * lw) - w / 2, ty - 4 * z, w, 2 * z, z, c); }
    }
    // the card with three pages
    static const char* const TABS[] = { "MATCH", "TIMELINE", "NAMES" };
    S.rr(cx, cy, cw, ch, 5 * z, U_S1);
    const int w3 = (cw - 6 * z) / 3, th = (wd ? 12 : 13) * z;
    S.rr(cx + 3 * z, cy + 3 * z, cw - 6 * z, th, 4 * z, U_BG); S.rr(cx + 3 * z + (int)(N->slide * w3), cy + 3 * z, w3, th, 4 * z, mixc(U_S2, c, 8));
    for (int i = 0; i < 3; i++) { S.tc(TABS[i], cx + 3 * z + w3 * i + w3 / 2, cy + 3 * z + (th - 8 * z) / 2 + z / 2, z, i == V.tab ? U_TX : U_MU); N->tabs[i] = { (int16_t)(cx + 3 * z + w3 * i), (int16_t)cy, (int16_t)w3, (int16_t)(th + 5 * z) }; }
    const int ty = cy + th + (wd ? 6 : 7) * z, ih = cy + ch - 3 * z - ty, ix = cx + 5 * z, iw = cw - 10 * z; N->nrows = 0;
    if (V.tab == 0) {
        int r = ih / 2 - z; const int most = (tall ? W >= 300 ? 42 : 31 : 27) * z; if (r > most) r = most;
        const int X = ix + r, Y = ty + ih / 2 - z, q = wd ? 3 : 2 * z; const float nn = s.sure / 100.f * N->e2; const bool roomy = r > 22 * z;
        S.ring(X, Y, r - (wd ? 4 : 5) * z, r, nn, c, U_S2);
        snprintf(b, sizeof b, roomy ? "%d%%" : "%d", (int)(nn * 100 + .5f)); S.t(b, X - Strip::tw(b, q) / 2 + q / 2, Y - 4 * q - (roomy ? 3 * z : 0), q, U_TX); if (roomy) S.tc("SURE", X, Y + 8 * z, z, U_MU);
        const int rx = X + r + 8 * z, rw = ix + iw - rx; const bool hdg = ih >= 52 * z; const int hh = hdg ? 16 * z : 0;
        int st = (ih - hh) / 2; if (st > 32 * z) st = 32 * z;
        const int top = ty + hh + (ih - hh - 2 * st) / 2; if (hdg) S.t("OR MAYBE", rx, top - 13 * z, z, U_MU);
        for (int i = 0; i < 2; i++) {
            if (!s.altPct[i]) continue;
            const int yy = top + i * st + (st - 17 * z) / 2, bw = rw - 26 * z; char nm[24]; snprintf(nm, sizeof nm, "%.*s", clampv(rw / (6 * z), 0, 23), Sig::matchName(s.alt[i]));
            S.t(nm, rx, yy, z, mixc(U_S1, U_TX, (int)(N->e2 * 32))); S.rr(rx, yy + 11 * z, bw, 4 * z, 2 * z, U_S2);
            const int fw = (int)(bw * s.altPct[i] / 100 * N->e2); S.rr(rx, yy + 11 * z, fw < 4 * z ? 4 * z : fw, 4 * z, 2 * z, U_ID); pct(b, sizeof b, (int)(s.altPct[i] * N->e2)); S.tr(b, rx + rw, yy + 9 * z, z, U_MU);
        }
    } else {
        const bool nm = V.tab == 2; const int axh = nm ? 0 : (wd ? 9 : 11) * z, rh = wd ? 11 * z : 21 * z / 2;
        const int vis = clampv((ih - axh) / rh, 1, N->n < 8 ? N->n : 8), h = clampv((ih - axh) / vis, 1, (nm ? 16 : 14) * z), i1 = clampv(N->at - (vis >> 1), 0, N->n - vis), w = iw - (vis < N->n ? 6 * z : 0);
        if (vis < N->n) { const int T = ih - axh; S.rr(ix + iw - 2 * z, ty, 3 * z, T, 3 * z / 2, U_S2); S.rr(ix + iw - 2 * z, ty + T * i1 / N->n, 3 * z, T * vis / N->n, 3 * z / 2, U_MU); }
        N->row0 = i1; if (nm) N->nrows = vis;
        for (int i = 0; i < vis; i++) {
            const Sig::Sig& q = Sig::at(i1 + i); const bool sel = i1 + i == N->at; const uint16_t qc = kc(q);
            const int yy = ty + i * h, bh = h - z < 13 * z ? h - z : 13 * z, my = yy + (bh - 8 * z) / 2;
            N->rows[i] = { (int16_t)ix, (int16_t)yy, (int16_t)w, (int16_t)h };
            if (S.off(yy - z, h + 2 * z)) continue;
            if (sel) S.rr(ix - 2 * z, yy, w + 3 * z, bh, 3 * z, mixc(U_S1, qc, 8));
            icon(q, ix + z, my, z, qc);
            if (nm) {
                const int l = nameOf(Sig::key(q)); char own[20]; Sig::name(q, own, sizeof own);
                const char* st = l == 3 ? "WATCH" : l == 1 ? "KNOWN" : l < 0 || l == 5 ? "NEW" : "YOURS"; const uint16_t sc = *st == 'Y' ? U_OK : *st == 'K' ? U_MU : U_NO; const int sw = Strip::tw(st, z);
                snprintf(b, sizeof b, "%.*s", clampv((w - 18 * z - sw - 10 * z) / (6 * z), 0, 20), l < 0 ? own : NAMES[l]);
                S.t(b, ix + 17 * z, my, z, sel ? U_TX : mixc(U_MU, U_TX, 14)); S.rr(ix + w - sw - 6 * z, my - z, sw + 6 * z, 10 * z, 5 * z, mixc(U_S1, sc, 7)); S.tr(st, ix + w - 2 * z, my, z, sc);
            } else {
                const int gx = ix + 17 * z, gw = w - 17 * z, B = bh - 4 * z < 7 * z ? bh - 4 * z : 7 * z, by = yy + (bh - B) / 2; S.r(gx, by + B / 2 - z / 2, gw, z, U_S2);
                for (int j = 0, a = -1; j <= 60; j++) { const bool on = j < 60 && (q.cells >> (59 - j) & 1); if (on && a < 0) a = j; if (!on && a >= 0) { const int bw = (j - a) * gw / 60 - 1; S.rr(gx + a * gw / 60, by, bw < 2 * z ? 2 * z : bw, B, 2 * z, sel ? qc : mixc(U_S1, qc, 18)); a = -1; } }
            }
        }
        if (axh) { const int gx = ix + 17 * z, yy = ty + ih - 8 * z; S.t("30s AGO", gx, yy, z, U_MU); S.tr("NOW", ix + w, yy, z, U_TX); if (w > 130 * z) S.tc("15s", gx + (w - 17 * z) / 2, yy, z, U_MU); }
    }
    if (V.sheet) {                  // NAME
        S.a(0, 0, W, y1, U_BG, 23);
        const int w = W - 2 * m < (tall ? 210 : wd ? 220 : 260) * z ? W - 2 * m : (tall ? 210 : wd ? 220 : 260) * z, h = (wd ? 92 : low ? 100 : 120) * z, x = (W - w) / 2, Y = (y1 - h) / 2, cw2 = (w - 20 * z) / 2, rh = (h - 32 * z) / 3, cur = nameOf(N->key);
        S.rr(x, Y, w, h, 7 * z, U_S2); S.t("WHAT IS THIS ONE?", x + 8 * z, Y + 7 * z, z, U_TX); S.t(N->nm, x + 8 * z, Y + 17 * z, z, c);
        for (int i = 0; i < 6; i++) {
            const int X = x + 8 * z + (i % 2) * (cw2 + 4 * z), yy = Y + 29 * z + (i / 2) * rh; N->sheet[i] = { (int16_t)X, (int16_t)yy, (int16_t)cw2, (int16_t)(rh - 4 * z) };
            S.rr(X, yy, cw2, rh - 4 * z, 5 * z, cur == i ? c : U_BG); S.tc(NAMES[i], X + cw2 / 2, yy + (rh - 12 * z) / 2, z, cur == i ? U_BG : i == 3 ? U_NO : U_TX);
        }
    }
}
SMALL static void scanTap(int x, int y) {
    auto in = [x, y](decltype(N->tabs[0])& q) { return x >= q.x && x < q.x + q.w && y >= q.y && y < q.y + q.h; };
    if (V.sheet) { for (int i = 0; i < 6; i++) if (in(N->sheet[i])) { nameIt(N->key, i); V.tab = 2; } V.sheet = false; return; }
    if (N->at >= 0) {
        for (int i = 0; i < 3; i++) if (in(N->tabs[i])) { V.tab = (uint8_t)i; return; }
        for (int i = 0; i < N->nrows; i++) if (in(N->rows[i]) && N->row0 + i < Sig::count()) { V.mark = -1; V.pick = Sig::key(Sig::at(N->row0 + i)); return; }
    }
    if (y < N->cy0) { V.pick = 0; markAt(x); }
}
