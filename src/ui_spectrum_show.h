// SIGNAL CITY and SURF REPORT: the band to look at rather than to read,
// though every light and every wave is a real one. Part of ui_spectrum.cpp.
constexpr uint16_t HOT = rgb(255, 24, 110);          // a jammed band, in the city
static const uint16_t ACC3[] = { CY, PK, VY };       // round channels 1, 6 and 11
static int near3(float mhz) { return mhz < 2424.5f ? 0 : mhz < 2449.5f ? 1 : 2; }
SMALL static void sayIt() {
    headline(K->say.a, sizeof K->say.a, K->say.b, sizeof K->say.b);
    const Kind k = verdict().kind; K->say.c = k == Kind::FLOODED ? RD : k == Kind::STEADY ? AM : GR;
}

// ===== SIGNAL CITY =====
struct CityState {
    int z, st, all, ft, top, maxh, n;   // the shore, the footer, the headroom, how many buildings
    bool red, tall, wd; int back;
    int16_t h[40], sb[40]; uint8_t busy[40], col[40]; bool hot[40];      // sb: how much of the top is set back
    int sqx, sqy; float sqs;
    int blx, bly, blw; char led[96];
    int16_t ovx, ovy;                    // the oven's billboard; ovx -1 for no oven
    uint16_t sky[64];
    int newMhz; uint32_t newAge; bool visitor; bool all4;
    struct RiverCol { uint16_t mir, water; uint8_t cell, zone, late, phase; int8_t mist; };
    RiverCol* col1;                      // one per column across; in s_page
    uint8_t glow[HC], drop[4][HC]; int glowAge, dropAge[4], c0, c1, cx;    // for the cells c0 to c1, of the strip that starts at cx
    int16_t rainX[46], rainY[46];
};
static CityState* T = nullptr;
static bool cityScrub(int y) { return y >= T->st + 11 * T->z && y < S.H - barH(); }
SMALL static void cityScrubTo(int x) {
    const int x0 = 6 * T->z, w = S.W - 52 * T->z, most = s_histHave - 12;
    V.back = clampv((int)((1 - (float)(x - x0) / w) * (s_histN - 12)), 0, most > 0 ? most : 0); if (V.back < 3) V.back = 0;
}
static bool riverPrep();
static void cityPrep() {
    const int W = S.W, H = S.H, z = T->z = zOf(W), y0 = headH(), y1 = H - barH(); T->tall = H > W; T->wd = z == 2 && !T->tall;
    sayIt(); s_acc = PK; V.back = clampv(V.back, 0, s_histHave > 12 ? s_histHave - 12 : 0);
    T->ft = 24 * z; T->all = y1 - T->ft - y0; T->st = y0 + T->all * 56 / 100; T->top = (T->wd ? 28 : 30) * z; T->maxh = T->st - y0 - T->top;
    const Verdict& v = verdict(); T->red = v.kind == Kind::FLOODED; T->back = V.back;
    if (T->back) { memset(K->b, 0, HC); for (int r = 0; r < 9; r++) { const uint8_t* o = histRow(T->back + r); for (int i = 0; i < HC; i++) { const int q = cell(o, i) * 7; if (q > K->b[i]) K->b[i] = (uint8_t)q; } } columns(K->b, HC, K->a, W); }
    else columns(K->smv, BINS, K->a, W);
    // Visitors: anything heard since WATCH began that was not here at its start.
    T->visitor = false; T->newMhz = 0; T->all4 = false;
    const Sig::Sig* nw = nullptr;
    if (V.watch && s_now - s_watchAt > 15000) for (int i = 0; i < Sig::count(); i++) { const auto& q = Sig::at(i); if (!known(Sig::key(q)) && (!nw || Sig::odd(q))) { nw = &q; if (Sig::odd(q)) break; } }
    if (nw) { T->visitor = true; T->newMhz = nw->half ? nw->mhz : 0; T->all4 = nw->kind == SK::JAMMER; T->newAge = (s_now - nw->since) / 1000; }
    int n = W / (13 * z); T->n = n > 40 ? 40 : n;
    for (int i = 0; i < T->n; i++) {
        int m = 0, bu = 0; for (int x = i * W / T->n; x < (i + 1) * W / T->n; x++) if (K->a[x] > m) m = K->a[x];
        const float lo = V.lo + i * V.span / T->n; for (int b = mhzBin((int)lo); b <= mhzBin((int)(lo + V.span / T->n)); b++) if (busyPct(b) > bu) bu = busyPct(b);
        T->h[i] = (int16_t)clampv((int)((m + 10) / 105.f * T->maxh * (.8f + .2f * hashf(i, 11))), 6 * z, T->maxh);
        T->sb[i] = T->h[i] > 34 * z && hashf(i, 31) > .45f ? T->h[i] * 26 / 100 : 0;
        const float mm = lo + V.span / T->n / 2; T->busy[i] = (uint8_t)bu; T->col[i] = (uint8_t)near3(mm); T->hot[i] = nw && nw->half && !T->all4 && fabsf(mm - nw->mhz) < 4;
    }
    static const uint16_t NIGHT[] = { rgb(3, 2, 26), rgb(44, 8, 84), rgb(190, 36, 130) }, LOUD[] = { rgb(14, 0, 24), rgb(80, 0, 62), rgb(220, 10, 104) };      // never fire over a town: see oven()
    const bool bolt = T->red && hashf(s_n >> 2, 5) > .88f;
    for (int i = 0; i < 64; i++) T->sky[i] = bolt ? rgb(235, 215, 255) : ramp(T->red ? LOUD : NIGHT, 3, i / 63.f);
    // Squachy climbs whatever is busiest.
    T->sqs = T->wd ? .95f : W >= 480 ? 1.7f : T->tall ? .95f : .9f;
    const int sw = (int)(46 * T->sqs), sh = (int)(77 * T->sqs), mx = (int)bx(T->red ? 2470 : 2407 + 5 * v.busyCh, W);
    T->sqx = clampv(mx, sw / 2 + 2, W - sw / 2 - 2); const int hb = T->h[clampv(T->sqx * T->n / W, 0, T->n - 1)];
    T->sqy = T->st - hb + sh * 48 / 100; if (T->sqy - sh < y0 + z) T->sqy = y0 + z + sh;
    // The oven's billboard: as near its channel as it can hang without covering
    // him or a channel's sign, on the tallest roof under it.
    T->ovx = -1;
    for (int i = 0; i < Sig::count() && T->ovx < 0; i++) if (Sig::at(i).kind == SK::MICROWAVE && seen(Sig::at(i).mhz)) {
        const int at = (int)bx(Sig::at(i).mhz, W), sign = (T->wd || W < 300 ? 29 : 41) * z;
        for (int d = 0; d < 2 * W && T->ovx < 0; d++) {
            const int x = at + (d & 1 ? -(d + 1) / 2 : d / 2); if (x < 20 * z || x > W - 20 * z || abs(x - T->sqx) < 43 * z) continue;
            bool free = true; for (int k = 0; k < 3; k++) if (seen(2412 + 25 * k) && abs(x - (int)bx(2412 + 25 * k, W)) < sign) free = false;
            if (free) T->ovx = (int16_t)x;
        }
        if (T->ovx < 0) break;
        int top = 0; for (int k = clampv((T->ovx - 19 * z) * T->n / W, 0, T->n - 1); k <= clampv((T->ovx + 19 * z) * T->n / W, 0, T->n - 1); k++) if (T->h[k] > top) top = T->h[k];
        T->ovy = (int16_t)clampv(T->st - top - 17 * z, y0 + T->top, T->st - 20 * z);
    }
    // The blimp reads the headline, or the spot under the marker.
    T->blw = T->wd ? 96 * z : 118 * z < W / 2 ? 118 * z : W / 2;
    const float at = V.mark >= 0 ? bx(V.mark, W) : (v.kind == Kind::STEADY ? bx(v.mhz, W) : T->sqx) < W / 2 ? W * .78f : W * .24f;
    T->blx = clampv((int)at, T->blw / 2 + 2, W - T->blw / 2 - 2); T->bly = y0 + (T->wd ? 12 : 13) * z;
    if (V.mark >= 0) snprintf(T->led, sizeof T->led, "%d MHz IS %d%% BUSY   ", (int)(V.mark + .5f), busyAt(V.mark, 2));
    else { snprintf(T->led, sizeof T->led, "%s   %s   ", K->say.a, K->say.b); for (char* q = T->led; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32; }
    for (int i = 0; i < 46; i++) { const float fy = fmodf(hashf(i, 51) + s_t * (1 + hashf(i, 52) * .5f), 1) * (T->st - y0); T->rainX[i] = (int16_t)fmodf(hashf(i, 53) * W * 1.2f - fy * .18f + W, W); T->rainY[i] = (int16_t)(y0 + (int)fy); }
    riverPrep();
}
// ---- the river ----
// The past, twice over: near the shore it is still water with the town upside
// down in it and every signal glowing under its own neighborhood, and then it
// goes over an edge. In the falls each signal is a bright drop with a neon
// tail above it, so how long it lasted and when still read.
static const uint8_t* pastRow(int age) { return age >= 0 && age + T->back < s_histHave ? histRow(age + T->back) : nullptr; }
static uint16_t neonOn(uint16_t under, uint16_t c, int s) {      // s: 0..120
    if (s < 8) return under;
    const int k = s * 3 / 5; c = mixc(under, c, k > 32 ? 32 : k);
    return s > 62 ? mixc(c, WH, (s - 62) * 3 / 4 > 26 ? 26 : (s - 62) * 3 / 4) : c;
}
static bool riverPrep() {
    const int W = S.W, z = T->z; const bool red = T->red;
    T->cx = -1;
    if (!T->col1) return false;
    const int e1 = (int)bx(2424.5f, W), e2 = (int)bx(2449.5f, W); const uint16_t deep = red ? rgb(30, 4, 32) : rgb(6, 6, 38), lit = red ? rgb(84, 14, 66) : rgb(26, 44, 118);
    Spin ph(s_t, .06f / z), ms(s_t * 2, .11f / z);
    int at = (int)lroundf((V.lo - 2402) * HC / 80 * Q20) + HAIR; const int per = (int)lroundf(V.span / W * HC / 80 * Q20);
    for (int x = 0; x < W; x++, at += per, ph.on(), ms.on()) {
        auto& c = T->col1[x];
        c.cell = (uint8_t)clampv(at >> 20, 0, HC - 1); c.zone = x < e1 ? 0 : x < e2 ? 1 : 2;
        c.late = (uint8_t)hashn(3, x / (2 * z), 5); c.water = mixc(deep, lit, 5 + hashn(11, x / z, 7));
        c.phase = (uint8_t)ph.of(20, 20); c.mist = (int8_t)ms.of(8, 0);
    }
    return true;
}
// How the water glows this long ago: every signal fades as it runs on.
static const uint8_t* glowRow(int age) {
    if (T->glowAge < 0 || age < T->glowAge) { memset(T->glow, 0, HC); T->glowAge = age > 15 ? age - 15 : -1; }
    while (T->glowAge < age) { const uint8_t* o = pastRow(++T->glowAge); for (int c = T->c0; c <= T->c1; c++) { const int v = o ? cell(o, c) * 8 : 0, w = T->glow[c] - 8; T->glow[c] = (uint8_t)(v > w ? v : w > 0 ? w : 0); } }
    return T->glow;
}
static const uint8_t* dropRow(int age) {         // a drop, and the tail above it
    uint8_t* d = T->drop[age & 3]; if (T->dropAge[age & 3] == age) return d;
    T->dropAge[age & 3] = age; memset(d, 0, HC);
    for (int k = 0; k < 5; k++) { const uint8_t* o = pastRow(age + k); if (!o) break; for (int c = T->c0; c <= T->c1; c++) { const int v = cell(o, c) * 8 - k * 18; if (v > d[c]) d[c] = (uint8_t)v; } }
    return d;
}
// Is the light on in that window? In more of them the busier it is, and a few flicker.
static uint32_t lamps(int busy) { return (uint32_t)((busy * 115 + 300) * 4194304ull / 100); }      // busy% of 1.15, and .03: in 25ths, 24 places after the point
static bool lamp(int i, int r, int q, uint32_t most) {
    const uint32_t a = (hashi(i, r, q) >> 8) * 25;
    return a < most && a + (hashi(i * 7 + r, q, s_n >> 4) >> 8) * 3 < most;
}
// One line of the town upside down: my rows out from the shore, slid by sh.
static void mirrorRow(int my, int sh) {
    const int W = S.W, z = T->z, N = T->n; const bool red = T->red; auto* o = T->col1;
    for (int x = S.x0; x < S.x1; x++) o[x].mir = 0;
    for (int i = 0; i < N; i++) {
        const int h = T->h[i]; if (my >= h) continue;
        const int up = h - 1 - my, sb = T->sb[i]; const bool top = sb && up < sb, roof = up < z || (sb && up == sb);
        const int x = i * W / N + sh, w = (i + 1) * W / N - i * W / N - z; if (S.miss(x, w)) continue;
        const uint16_t ac = red ? HOT : ACC3[T->col[i]], c = red ? rgb(40, 4, 36) : rgb(20, 12, 48);
        const int a = x + (top ? 2 * z : 0), b = x + w - (top ? 2 * z : 0);
        for (int p = a < S.x0 ? S.x0 : a; p < b && p < S.x1; p++) o[p].mir = roof ? ac : p == a ? mixc(c, ac, 18) : c;
        if (roof || up < 4 * z || (up - 4 * z) % (4 * z) >= 2 * z || my < 2 * z) continue;
        const int r = (up - 4 * z) / (4 * z), cols = (w - 3 * z) / (3 * z) > 1 ? (w - 3 * z) / (3 * z) : 1, off = (w - cols * 3 * z + z) / 2, in = top ? 1 : 0; const uint32_t most = lamps(T->busy[i]);
        for (int q = in; q < cols - in; q++) {
            if (S.miss(x + off + q * 3 * z, 2 * z)) continue;
            if (!lamp(i, r, q, most)) continue;
            const uint16_t l = T->busy[i] > 90 ? WH : mixc(ac, WH, hashn(19, r, q, i));
            for (int p = x + off + q * 3 * z, e = p + 2 * z; p < e; p++) if (p >= S.x0 && p < S.x1) o[p].mir = l;
        }
    }
}
static void riverPaint(int ry, int rh) {
    const int W = S.W, z = T->z, lip = rh * 40 / 100, fh = rh - lip; const bool red = T->red; const auto* C = T->col1;
    const uint16_t deep = red ? rgb(30, 4, 32) : rgb(6, 6, 38), fog = red ? rgb(255, 180, 230) : rgb(190, 200, 255);
    uint16_t acc[3], edge[3], haze[3], hot[3][16];
    for (int c = 0; c < 3; c++) {
        acc[c] = red ? HOT : ACC3[c]; edge[c] = mixc(acc[c], WH, 22); haze[c] = mixc(fog, acc[c], 12);
        for (int v = 0; v < 16; v++) hot[c][v] = mixc(acc[c], WH, red ? (8 + v) / 2 : 8 + v);
    }
    const float mx = W - fmodf(s_t * 3, W * .8f) - 20 * z;             // the moon, on the water
    // On a panel where everything is drawn twice the size, so is the water: one
    // dot worked out for every four on the glass.
    const int two = z > 1 && !(W & 1) ? 2 : 1, xa = S.x0, xe = S.x1;
    if (T->cx != xa) {                                                 // another column: other cells
        T->cx = xa; T->glowAge = -1; for (int i = 0; i < 4; i++) T->dropAge[i] = -1;
        T->c0 = C[xa > 8 * z ? xa - 8 * z : 0].cell; T->c1 = C[xe + 8 * z < W ? xe + 8 * z : W - 1].cell;
    }
    auto put = [&](uint16_t* w, int x, uint16_t c) { w[x] = c; if (two > 1) w[x + 1] = c; };
    for (int y = S.y0 > ry ? S.y0 : ry; y < ry + rh && y < S.y1; y++) {
        const int q = (y - ry) / two * two; const float u = q / (float)rh; uint16_t* w = S.p + (y - S.y0) * S.step;
        if (q < y - ry && y > S.y0) { memcpy(w + xa, w + xa - S.step, (size_t)(xe - xa) * 2); continue; }
        if (q < lip) {
            const float pu = q / (float)lip, wave = q * 1.1f / z - s_t * 4; const int sway = (int)lroundf(sinf(q * .3f / z + s_t * 1.8f) * (.4f + pu * 1.6f) * z);
            const uint8_t* g = glowRow(q / 2); const int k = (int)((.5f + .4f * pu) * 256), m = 24 - (int)(8 * pu);
            uint8_t br[41]; { Spin b(wave - 2, .1f); for (int i = 0; i <= 40; i++, b.on()) br[i] = (uint8_t)b.of(50, 205); }
            mirrorRow(q * 5 / 3, sway);
            for (int x = xa; x < xe; x += two) {
                const int a = clampv(x + sway, 0, W - 1), b = clampv(a + 2 * z, 0, W - 1), s = ((g[C[a].cell] + g[C[b].cell]) / 2 * k >> 8) * br[C[x].phase] >> 8;
                const uint16_t c = neonOn(deep, acc[C[x].zone], s); put(w, x, wireOrder(C[x].mir ? mixc(c, C[x].mir, m) : c));
            }
        } else {
            // Falling: the further down, the faster the past goes by.
            const int fq = q - lip, age = lip / 2 + (int)(34 * sqrtf(fq / (float)fh)), upTo = lip / 2 + (int)(34 * sqrtf((fq + 1) / (float)fh)) + 1;
            const uint8_t* d[3] = { dropRow(age), dropRow(age + 1), dropRow(age + 2) };
            int fogs[17]; { const int mist = (int)((fq / (float)fh - .78f) * 84); for (int i = -8; i <= 8; i++) fogs[i + 8] = mist + i * fq / fh; }
            const int foam = (int)floorf(fq * .16f / z - s_n * .8f);
            const uint8_t* rw[3][12]; int rn[3];
            for (int l = 0; l < 3; l++) { rn[l] = 0; for (int a = age; a < upTo && rn[l] < 12; a++) { const uint8_t* r = pastRow(a + l); if (!r) break; rw[l][rn[l]++] = r; } }
            int xz = xa / z, sub = xa % z, comb = xa % (7 * z);          // x / z, x % z and x % 7z, without dividing
            for (int x = xa; x < xe; x += two, (sub += two) >= z ? (void)(sub = 0, xz++) : (void)0, (comb += two) >= 7 * z ? (void)(comb = 0) : (void)0) {
                const auto& o = C[x]; int v = 0;
                for (int a = 0; a < rn[o.late]; a++) { const int t = cell(rw[o.late][a], o.cell); if (t > v) v = t; }
                uint16_t c = neonOn(o.water, acc[o.zone], d[o.late][o.cell] / 2);
                if (v >= 3) c = mixc(hot[o.zone][v], c, 5);
                if (hashi(xz, foam) >> 24 > 225) c = mixc(c, WH, 7);
                if (!comb) c = mixc(c, deep, two > 1 ? 6 : 9);
                if (fq < 2 * z) c = mixc(c, edge[o.zone], 24 - fq * 6 / z);
                const int f = fogs[o.mist + 8]; if (f > 0) c = mixc(c, haze[o.zone], f > 20 ? 20 : f);
                put(w, x, wireOrder(c));
            }
        }
        const float g = sinf(q * 1.9f / z + s_t * 5) * .5f + .5f; const int half = (int)((2 + u * 9) * z * (.35f + .65f * g)), k = (int)(11 * g * (1 - u * .5f));
        for (int x = (int)mx - half < xa ? xa : (int)mx - half, e = (int)ceilf(mx + half); x < e && x < xe; x++) w[x] = wireOrder(mixc(wireOrder(w[x]), VY, k));
        if (q < z) for (int x = xa; x < xe; x++) w[x] = wireOrder(mixc(wireOrder(w[x]), WH, 6));
    }
}

static void saucer(int x, int y, int z) {
    S.disc(x, y - 3 * z, 6 * z, rgb(120, 230, 255));
    for (int j = -3; j <= 3; j++) { const int q = (17 - j * j) * z; S.r(x - q, y + j * z, q * 2, z, j < 0 ? rgb(170, 170, 200) : rgb(96, 90, 130)); }
    for (int i = -2; i <= 2; i++) S.r(x + i * 6 * z - z, y, 2 * z, 2 * z, (i + 3 + (s_n >> 3)) % 3 ? VY : RD);
}
static void neon(const char* s, int x, int y, int z, uint16_t c) {
    if (S.off(y - 1, 8 * z + 2)) return;
    const uint16_t g = mixc(BLK, c, 13); S.t(s, x - 1, y, z, g); S.t(s, x + 1, y, z, g); S.t(s, x, y - 1, z, g); S.t(s, x, y + 1, z, g); S.t(s, x, y, z, mixc(c, WH, 10));
}
// Somebody's lunch: a microwave on a billboard, over the channel it is heard on.
// The burrito goes round, and nobody ever set the clock. (This was flames and
// smoke on that building's roof. A tower on fire is no joke, least of all the
// one with 11 on it: no fire, no smoke and nothing falling, on any of them.)
static void oven(int x, int y, int z) {
    if (S.off(y, 18 * z) || S.miss(x - 19 * z, 38 * z)) return;
    static const uint32_t CLOCK[5] = { 0x09C77, 0x18555, 0x09C55, 0x09155, 0x1DC77 };       // 12:00, 17 by 5
    const int w = 38 * z, l = x - w / 2;
    S.r(l + 5 * z, y + 13 * z, z, 5 * z, SH); S.r(l + w - 6 * z, y + 13 * z, z, 5 * z, SH);
    S.r(l, y, w, 13 * z, rgb(150, 150, 165)); S.r(l + z, y + z, w - 2 * z, 11 * z, rgb(58, 56, 72));
    S.r(l + 2 * z, y + 2 * z, 14 * z, 9 * z, mixc(rgb(190, 176, 90), VY, (int)(16 + 12 * sinf(s_t * 3))));
    S.r(l + 4 * z, y + 9 * z, 10 * z, z, rgb(110, 110, 125)); S.r(l + 6 * z + (int)lroundf(sinf(s_t * 1.6f) * 2.4f) * z, y + 6 * z, 6 * z, 3 * z, rgb(140, 92, 48));
    S.r(l + 17 * z, y + 2 * z, z, 9 * z, rgb(200, 200, 210));
    if (fmodf(s_t, 1) < .6f) for (int r = 0; r < 5; r++) for (int q = 0; q < 17; q++) if (CLOCK[r] >> (16 - q) & 1) S.r(l + (19 + q) * z, y + (2 + r) * z, z, z, GR);
    for (int i = 0; i < 4; i++) S.r(l + (20 + i * 4) * z, y + 9 * z, 2 * z, z, SH);
}
static void cityPaint() {
    const int W = S.W, z = T->z, y0 = headH(), y1 = S.H - barH(), st = T->st, N = T->n; const bool red = T->red; char b[40];
    const Verdict& v = verdict(); const bool steady = v.kind == Kind::STEADY && seen(v.mhz, 1);
    // sky, stars, moon, the far side of town
    if (S.y0 < st) {
        for (int y = S.y0 > y0 ? S.y0 : y0; y < st && y < S.y1; y++) {
            // Between two shades every other dot takes the next one: no bands.
            const int f = (y - y0) * 63 * 2 / (st - y0); const uint32_t a = wireOrder(T->sky[f >> 1]), e = wireOrder(T->sky[(f >> 1) + (f & 1)]), two = y & 1 ? e << 16 | a : a << 16 | e;
            Px2* q = (Px2*)(S.p + (y - S.y0) * S.step + S.x0); for (int x = (S.x1 - S.x0) / 2; x > 0; x--) *q++ = two;
        }
        if (S.y0 < y0 + (st - y0) / 2) for (int i = 0; i < 34; i++) S.r(hashn(W, i, 1), y0 + hashn((st - y0) * 45, i, 2) / 100, z, z, mixc(VY, WH, hashn(32, i, s_n >> 4)));
        const int mx = W - (int)fmodf(s_t * 3, W * .8f) - 20 * z; S.disc(mx, y0 + 16 * z, 10 * z, VY); S.disc(mx - 4 * z, y0 + 13 * z, 9 * z, T->sky[8]);
        for (int i = 0; i < W / (9 * z) + 1; i++) {
            if (S.miss(i * 9 * z, 8 * z)) continue;
            const int h = (int)((.16f + .3f * hashf(i, 21)) * (st - y0)); if (st - h >= S.y1) continue;
            S.r(i * 9 * z, st - h, 8 * z, h, red ? rgb(56, 4, 48) : rgb(44, 14, 78));
            for (int j = 0; j < 4; j++) if (hashn(1000, i, j, 8) >= 600) S.r(i * 9 * z + (1 + j % 2 * 3) * z, st - h + (3 + j * 4) * z, z, z, rgb(150, 90, 150));
        }
        squach(T->sqx, T->sqy, T->sqs, red || steady ? Squachy::VisitPose::POINT : Squachy::VisitPose::HOWL);
    }
    // the buildings: taller is stronger, more windows lit is busier
    if (S.y0 < st) for (int i = 0; i < N; i++) {
        const int h = T->h[i]; if (st - h - 8 * z >= S.y1) continue;
        const int x = i * W / N, w = (i + 1) * W / N - x - z; if (S.miss(x, w)) continue;
        const int sb = T->sb[i]; const uint16_t ac = red ? HOT : ACC3[T->col[i]], c = red ? rgb(40, 4, 36) : rgb(20, 12, 48);
        S.r(x, st - h + sb, w, h - sb, c); if (sb) S.r(x + 2 * z, st - h, w - 4 * z, sb, c);
        S.r(x + (sb ? 2 * z : 0), st - h, w - (sb ? 4 * z : 0), z, ac); if (sb) S.r(x, st - h + sb, w, 1, mixc(c, ac, 19)); S.r(x, st - h + sb, 1, h - sb, mixc(c, ac, 18));
        if (hashf(i, 41) > .6f) { S.r(x + w / 2, st - h - 7 * z, z, 7 * z, mixc(c, ac, 16)); if ((s_n + i * 5) & 16) S.r(x + w / 2, st - h - 8 * z, z, z, RD); }
        const int cols = (w - 3 * z) / (3 * z) > 1 ? (w - 3 * z) / (3 * z) : 1, off = (w - cols * 3 * z + z) / 2; const uint16_t dim = mixc(c, ac, 3); const uint32_t most = lamps(T->busy[i]);
        int r0 = (S.y0 - (st - h + 4 * z) - 2 * z) / (4 * z); if (r0 < 0) r0 = 0;
        for (int r = r0; r * 4 * z + 4 * z < h - 3 * z && st - h + (4 + r * 4) * z < S.y1; r++) { const int in = sb && r * 4 * z < sb ? 1 : 0; for (int q = in; q < cols - in; q++) { if (S.miss(x + off + q * 3 * z, 2 * z)) continue; const bool on = lamp(i, r, q, most); S.r(x + off + q * 3 * z, st - h + (4 + r * 4) * z, 2 * z, 2 * z, on ? (T->busy[i] > 90 ? WH : mixc(ac, WH, hashn(19, r, q, i))) : dim); } }
        if (T->hot[i]) S.a(x, st - h, w, h, s_n & 8 ? PK : CY, 10);
    }
    if (S.y0 < st + 2 * z) for (int i = 0; i < 3; i++) {   // the three signs
        const int ch = 1 + 5 * i; if (!seen(2407 + 5 * ch)) continue;
        if (T->wd || W < 300) snprintf(b, sizeof b, "%d", ch); else snprintf(b, sizeof b, "%d %d%%", ch, channelPct(ch));
        const int w = Strip::tw(b, z) + 6 * z, x = clampv((int)bx(2407 + 5 * ch, W) - w / 2, 1, W - w - 1);
        int y = clampv(st - T->h[clampv((x + w / 2) * N / W, 0, N - 1)] - 14 * z, y0 + T->top - 3 * z, st - 24 * z); if (abs(x + w / 2 - T->sqx) < 36 * z) y = st - 14 * z;
        S.r(x + 4 * z, y + 11 * z, z, 5 * z, SH); S.r(x + w - 5 * z, y + 11 * z, z, 5 * z, SH); S.r(x, y, w, 12 * z, BLK); S.o(x, y, w, 12 * z, ACC3[i]); neon(b, x + 7 * z / 2, y + 5 * z / 2, z, ACC3[i]);
    }
    if (!T->back) for (int i = 0; i < Sig::bursts(); i++) if (seen(Sig::burstMhz(i))) { const int x = (int)bx(Sig::burstMhz(i), W), y = st - (Sig::burstLevel(i) + 14) * T->maxh / 105; S.r(x, y, 2 * z, 2 * z, WH); S.a(x - 2 * z, y - 2 * z, 6 * z, 6 * z, VB, 13); }
    // they came for the camera
    if (steady || red) for (int i = 0; i < (red ? 5 : 1); i++) {
        static const float AT[] = { .12f, .32f, .52f, .72f, .9f };
        const float f = red ? AT[i] : (v.mhz - V.lo) / V.span; const int x = (int)(f * W + sinf(s_t + i) * (red ? 6 * z : 0)), y = y0 + (int)(T->top * (red ? .55f : .62f) + (red ? hashf(i, 3) * 22 * z : 0));
        if (S.miss(x - 24 * z, 48 * z)) continue;
        for (int yy = S.y0 > y + 3 * z ? S.y0 : y + 3 * z; yy < st && yy < S.y1; yy++) { const int w = 3 * z + (yy - y) * 16 / 100; S.a(x - w, yy, w * 2, 1, rgb(130, 255, 190), 11); }
        for (int q = 0; q < 3; q++) { const float a = fmodf(s_t * .4f + q / 3.f, 1); S.r(x - 2 * z + (int)(sinf(a * 9) * 4 * z), st - (int)((st - y) * a), 3 * z, 3 * z, VY); }
        saucer(x, y, z);
    }
    if (T->ovx >= 0) oven(T->ovx, T->ovy, z);
    for (int i = 0; i < 46; i++) S.a(T->rainX[i], T->rainY[i], 1, 6 * z, rgb(180, 200, 255), 12);
    // the shore road
    S.r(0, st, W, 11 * z, rgb(16, 10, 30));
    for (int i = 0; i < 7; i++) { const bool d = i & 1; float x = fmodf(hashf(i, 61) + s_t * (d ? .09f : -.07f), 1); if (x < 0) x += 1; S.r((int)(x * W), st + (d ? 0 : 10) * z, 5 * z, z, d ? WH : RD); }
    axis(st + 2 * z, z); markLine(y0, st - y0);
    // the river: the last few seconds, out over the falls
    const int ry = st + 11 * z, rh = y1 - T->ft - ry;
    if (!S.off(ry, rh)) { if (T->col1) riverPaint(ry, rh); else S.r(0, ry, W, rh, red ? rgb(30, 4, 32) : rgb(6, 6, 38)); }
    // the blimp
    {
        const int x = T->blx, y = T->bly, rx = T->blw / 2, ry2 = (T->wd ? 10 : 11) * z;
        if (!S.off(y - ry2, 2 * ry2 + 4 * z) && !S.miss(x - rx - 4 * z, 2 * rx + 5 * z)) {
            for (int j = -ry2; j <= ry2; j++) { const int q = (int)(rx * sqrtf(1 - (float)(j * j) / (ry2 * ry2))); S.r(x - q, y + j, q * 2, 1, mixc(rgb(190, 170, 230), rgb(50, 34, 90), (j + ry2) * 16 / ry2)); }
            S.tri(x - rx - 4 * z, y - 8 * z, x - rx + 10 * z, y, x - rx - 4 * z, y + 8 * z, rgb(110, 90, 170)); S.r(x - 8 * z, y + ry2, 16 * z, 3 * z, rgb(60, 44, 100));
            const int lw = T->blw - 26 * z, lx = x - lw / 2, n = (int)strlen(T->led) * 6 * z, sh = (int)(s_t * 34 * z) % n; S.r(lx, y - 5 * z, lw, 11 * z, BLK);
            const int ly = y - 7 * z / 2;
            for (int i = S.x0 > lx + z ? S.x0 - lx - z : 0; i < lw - 2 * z && lx + z + i < S.x1; i++) { const int q = (i + sh) % n, k = q / (6 * z), col = (q - k * 6 * z) / z; if (col > 4) continue; const unsigned g = (uint8_t)T->led[k] - 32u; if (g > 95) continue; const int f = S.font[g][col]; for (int j = 0; j < 8; j++) if (f >> j & 1) S.r(lx + z + i, ly + j * z, 1, z, AM); }
        }
    }
    // the lookout's log, and the way back
    const int fy = y1 - T->ft; if (S.off(fy, T->ft)) { head(T->back ? "REWIND" : "SIGNAL CITY"); return; }
    S.r(0, fy, W, T->ft, BLK);
    {
        const int y = y1 - 22 * z; const bool set = s_now - s_watchAt > 15000;
        if (V.watch && s_n & 8) S.disc(9 * z, y + 4 * z, 3 * z, RD);
        S.t(!V.watch ? "NOT WATCHING" : set ? "WATCHING" : "LEARNING WHO'S HERE", 16 * z, y + z, z, V.watch ? WH : SH);
        if (V.watch && set) {
            if (!T->visitor) snprintf(b, sizeof b, "NO VISITORS"); else if (T->newMhz && !T->all4) snprintf(b, sizeof b, "NEW: %d MHz, %lus AGO", T->newMhz, (unsigned long)T->newAge); else snprintf(b, sizeof b, "NEW: %s, %lus AGO", T->all4 ? "EVERYTHING" : "BLUETOOTH", (unsigned long)T->newAge);
            if (Strip::tw(b, z) > W - 72 * z) if (char* q = strrchr(b, ',')) *q = 0;
            S.tr(b, W - 5 * z, y + z, z, T->visitor ? AM : GR);
        }
        const int sy = y1 - 11 * z, x0 = 6 * z, w = W - 52 * z, kx = x0 + (int)(w * (1 - (float)T->back / (s_histN - 12)));
        S.r(x0, sy + 4 * z, w, 2 * z, DK); S.r(x0, sy + 4 * z, kx - x0, 2 * z, PU); for (int i = 0; i <= 10; i++) S.r(x0 + i * w / 10, sy + 2 * z, 1, 6 * z, SH); S.disc(kx, sy + 5 * z, 4 * z, VY);
        if (T->back) { snprintf(b, sizeof b, "-%.1fs", T->back * .08f); S.tr(b, W - 5 * z, sy + z, z, AM); } else S.tr("NOW", W - 5 * z, sy + z, z, GR);
    }
    head(T->back ? "REWIND" : "SIGNAL CITY");
}

// ===== SURF REPORT =====
// The sea comes in. Every wave is a moment of the band, busiest highest: it
// rises at the horizon and rolls to the front, where the buoys and Squachy are.
struct WaveState {
    int z, yb, yt, amp, ft, sl, n, ago; uint32_t ride, say; float yaw, fr, at, sun, bob[3], tilt, lean; bool tall, wd, red, left;
    float x0[27], hw[27]; int16_t by[27]; int front[COLS / 2 + 1]; uint8_t live[RC];
    // The sea, a column in two: what shows of each wave, the nearest first.
    struct Bit { uint16_t y : 10, row : 5, dry : 1; uint16_t c; }* sea;
    uint8_t shine[27]; int16_t ga[27], gb[27];  // how lit a crest is, and where the sun lies on it
    // Him: turned how far and how wide, how deep in the water, and his board when it is not under him.
    Squachy::VisitPose pose; bool flip, gone, loose; int face, floor, brdX, brdY; float sc, ang, cw, sink, bang, bcw, tube;
    static const int TUBE = 96; uint8_t tubeW[TUBE][6], tubeRow; int16_t tubeUp;       // the barrel: half of how wide each band is, by the row
    struct Dot { int16_t x, y; uint8_t s; uint16_t c; } dot[56]; int dots;      // spray, foam and splashes
    struct Coin { int16_t x, y; uint8_t r, turn; } coin[COINS]; int coins;
    uint16_t sky[160]; struct { int16_t x, y; } star[26]; int skyFor;      // worked out once: rows of dusk, and what is in it
    int cutMhz, cutX, cutY, gx, gy, buoy[3];    // where the reading is, he is, and the buoys are
    char a[40], b[48]; uint16_t c;              // the report
    void add(int x, int y, int s, uint16_t c) { if (dots < 56) dot[dots++] = { (int16_t)x, (int16_t)y, (uint8_t)s, c }; }
};
static WaveState* O = nullptr;
static float seaY(float u) { return O->yb - (O->yb - O->yt) * (1 - powf(1 - u, 1.8f)); }
static float waveX(float mhz) { return (mhz - V.lo) / V.span * S.W; }       // at the front
static int frontY(int x) { return O->front[clampv(x, 0, S.W - 1) / 2]; }
static float waveU(int i) { return i ? (i - O->fr) / seaDeep() : 0; }       // 0 at the front, 1 at the horizon
static const uint8_t* waveRow(int i) { return i ? seaRow(O->ago + seaDeep() - i) : O->live; }
static int waveAt(uint32_t id) { return O->ago + seaDeep() - (int)(s_n / SET - id); }      // where the wave of that number is now
static float waveAmp(float u) { const float up = (1 - u) * seaDeep() / 2.5f; return O->amp * (1 - .62f * u) * (up < 1 ? up : 1); }      // it rises out of the horizon
static float part(float v) { return v - floorf(v); }
static uint16_t duskAt(int y) {
    static const uint16_t SKY[] = { rgb(8, 2, 40), rgb(80, 10, 110), rgb(255, 80, 120), rgb(255, 180, 90) }, FIRE[] = { rgb(20, 0, 0), rgb(120, 10, 10), rgb(255, 110, 30) };
    const float f = (float)(y - headH()) / (O->yt - headH()); return O->red ? ramp(FIRE, 3, f) : ramp(SKY, 4, f);
}
// What he is up to, from when he began it: a few numbers a frame.
static void tubePrep();
SMALL static void surferPrep(float dt) {
    const auto& u = K->surf; const int z = O->z; const float sc = O->sc = O->wd ? .95f : z > 1 ? 1.7f : O->tall ? .95f : .9f, lag = s_behind * s_rowMs / 1000, PI2 = 6.2832f;
    auto soft = [](float p) { p = clampv(p, 0.f, 1.f); return p * p * (3 - 2 * p); };
    const float q = s_t - u.upAt - lag, p = clampv(q / (u.len * .72f + .01f), 0.f, 1.f), e = soft(p); float ang = 0, drop = 0;
    if (u.trick == Trick::NONE || q < .08f) O->face = O->left ? -1 : 1;
    const int f = O->face; typedef Squachy::VisitPose Pose;
    O->pose = u.air > 3 ? Pose::CHEER : Pose::CROUCH; O->cw = O->bcw = 1; O->sink = O->tube = 0; O->gone = O->loose = false; O->floor = 32767; bool turn = false;
    switch (u.trick) {
        case Trick::UP:    ang = -f * PI2 * e; turn = true; O->pose = Pose::CROUCH; break;
        case Trick::DOWN:  ang = f * PI2 * e; turn = true; O->pose = Pose::CROUCH; break;
        case Trick::TWICE: ang = (u.flip2 ? f : -f) * 2 * PI2 * e; turn = true; O->pose = Pose::CROUCH; break;
        case Trick::RING:  O->cw = O->bcw = cosf(e * 2 * PI2); turn = true; break;
        case Trick::SWAP:  O->bcw = cosf(e * 2 * PI2); drop = sinf(p * 3.1416f) * 13 * z; O->loose = true; break;
        case Trick::GRAB:  ang = -f * .55f * sinf(p * 3.1416f); turn = true; O->pose = Pose::SELFIE; break;
        case Trick::HAND:  ang = f * PI2 / 2 * soft(q * 2.5f) * soft((u.len - q) * 2.5f); turn = true; O->pose = Pose::HANDS_UP; O->floor = O->gy + 2 * z; break;
        case Trick::TUBE:  O->tube = soft(q * 1.6f) * soft((u.len - q) * 1.6f); O->pose = Pose::CROUCH; break;
        default: break;
    }
    // In the water: down he goes, his board without him, and up again.
    const float t = u.fellAt > 0 ? s_t - u.fellAt - lag : -1; const bool wet = t >= 0 && t < WET_S - .1f;
    if (wet) {
        O->pose = Pose::HANDS_UP; O->floor = O->gy + 2 * z;
        if (t < .7f) { O->ang += dt * 9 * f; O->sink = t * t * 180 * sc; turn = true; }
        else if (t < 1.5f) { O->gone = true; O->ang = 0; }
        else { O->ang = 0; O->sink = (1 - soft((t - 1.5f) / .7f)) * 84 * sc; }
        const float up = clampv(t / 1.1f, 0.f, 1.f), home = soft((t - 1.3f) / .6f);
        O->loose = t < 1.9f; O->bang = up < 1 ? t * 11.4f * f : 0; O->brdX = O->gx - (int)(f * 34 * z * up * (1 - home)); O->brdY = O->gy - (int)(sinf(up * 3.1416f) * 46 * z);
        for (int i = 0; i < 9; i++) if (t > .45f && t < 1.9f) { const float b = part(s_t * 1.3f + i * .29f); O->add(O->gx + (int)((hashf(i, 21) - .5f) * 40 * z), O->gy - (int)(b * 9 * z), (b < .5f ? 2 : 1) * z, i % 3 ? WH : CY); }
    } else {
        if (u.trick == Trick::NONE) O->ang -= PI2 * lroundf(O->ang / PI2);
        O->ang += (ang - O->ang) * fminf(dt * 16, 1);
    }
    O->flip = turn || fabsf(O->ang) > .04f; s_turning = O->flip;
    if (!wet && (O->flip || O->loose) && u.trick != Trick::HAND) {        // the board goes where his feet go
        const float mid = 40 * sc; O->loose = true; O->bang = O->ang;
        O->brdX = O->gx - (int)(sinf(O->ang) * mid); O->brdY = O->gy - (int)(mid - cosf(O->ang) * mid) + (int)drop; if (O->brdY > O->yb) O->brdY = O->yb;
    }
    tubePrep();
    if (O->tube > .6f) for (int i = 0; i < 8; i++) { const float b = part(s_t * 1.7f + i * .37f); O->add(O->gx + f * (int)((25 + 6 * hashf(i, 31)) * z + 20 * sc), O->gy - (int)((58 - 58 * b * b) * sc), z * (1 + (i & 1)), i & 1 ? WH : CY); }
}
// The barrel: the wave rears up behind him, goes over his head and comes down
// in front. Five bands from the outside in; what is inside is left as it was.
// How wide each band is, row by row, is worked out once a picture (tubePrep()):
// done again for every strip it took 5 ms, and the picture was cut in two.
static float tubeIn(int j) { return (j < 2 ? j * .09f : .09f + (j - 1) * .2275f) * O->z * O->tube; }
SMALL static void tubePrep() {
    const int z = O->z; const float ry = 52 * O->sc * O->tube, rx = (30 * z + 26 * O->sc) * (.5f + .5f * O->tube); O->tubeUp = 0; if (ry < 8 * z) return;
    O->tubeUp = (int16_t)(ry * 1.92f); O->tubeRow = (uint8_t)z; while (O->tubeUp > O->tubeRow * WaveState::TUBE) O->tubeRow++;
    for (int j = 0; j < 6; j++) {
        const float in = tubeIn(j), h = ry - 17 * in, w = rx - 15 * in;
        for (int i = 0; i < WaveState::TUBE; i++) { const float d = ((i + .5f) * O->tubeRow - ry - 7 * in) / h, v = 1 - (d > 0 ? d * d * .3f : d * d); O->tubeW[i][j] = h > 0 && v > 0 ? (uint8_t)(w * sqrtf(v) / (z > 2 ? 2 : 1)) : 0; }
    }
}
static void tubePaint(int gx, int gy) {
    const int z = O->z, f = O->face, base = gy + 3 * z, top = base - O->tubeUp, st = O->tubeRow, wide = 42 * z + (int)(26 * O->sc);
    if (!O->tubeUp || S.off(top, O->tubeUp) || S.miss(gx - wide, 2 * wide)) return;
    static const uint16_t BAND[] = { rgb(120, 236, 240), rgb(0, 168, 200), rgb(0, 112, 160), rgb(0, 142, 182), rgb(0, 84, 134), rgb(0, 118, 164) };
    const int flow = (int)(s_t * 5), lip = (int)(O->tubeUp * .4583f), un = z > 2 ? 2 : 1; int at[6]; for (int j = 0; j < 6; j++) at[j] = (int)(10 * tubeIn(j));
    for (int i = S.y0 > top ? (S.y0 - top) / st : 0; i * st < O->tubeUp; i++) {
        const int y = top + i * st, hi = y + st > base ? base - y : st; if (y >= S.y1) break;
        const uint8_t* const w = O->tubeW[i]; if (!w[0]) continue;
        auto span = [&](int a, int b, uint16_t q) { if (b > a) S.r(f > 0 ? gx + a : gx - b, y, b - a, hi, q); };
        const int over = lip - i * st;                                    // the lip hangs down to here
        int j = 0;
        for (; j < 5; j++) {
            const uint16_t q = j ? BAND[1 + (j + flow) % 5] : BAND[0]; const int l = at[j] - w[j] * un, e = at[j] + w[j] * un;
            if (!w[j + 1]) { span(l, e, q); break; }                       // the roof
            span(l, at[j + 1] - w[j + 1] * un, q); if (over > 0) span(at[j + 1] + w[j + 1] * un, e, over < 3 * z ? WH : q);
        }
        if (j == 5) { const int l = at[5] - w[5] * un, e = at[5] + w[5] * un; S.a(f > 0 ? gx + l : gx - e, y, e - l, hi, rgb(0, 24, 70), 13); }
    }
}
static void wavePrep() {
    const int W = S.W, H = S.H, z = O->z = zOf(W), y0 = headH(), y1 = H - barH(), D = seaDeep(); O->tall = H > W; O->wd = z == 2 && !O->tall; sayIt(); s_acc = rgb(255, 150, 90);
    O->red = verdict().kind == Kind::FLOODED; O->ft = (O->wd ? 26 : 33) * z; O->yb = y1 - O->ft - 3 * z; O->yt = y0 + (O->yb - y0) * 2 / 5; O->amp = (O->yb - y0) * 42 / 100;
    if (V.swing) V.yaw = .5f * sinf(s_t * .25f);
    int all = 0; for (int c = 1; c <= 13; c++) all += channelPct(c);
    float at = (float)(s_n % SET) - s_behind; O->ago = at < 0; if (O->ago) at += SET; O->yaw = V.yaw; O->fr = clampv(at / SET, 0.f, .999f);
    const int n = O->n = D + 1;
    { const Curve sea(O->ago + D, O->fr); for (int k = 0; k < RC; k++) O->live[k] = (uint8_t)((sea.at(k) + 128) >> 8); }
    // The one that is read out is followed all the way in, and then the next.
    O->sl = waveAt(O->ride); if (O->sl < 1 || O->sl > D) { O->ride = s_n / SET - O->ago; O->sl = D; } if (s_ridgeHave < 4) O->sl = -1;
    for (int i = 0; i < n; i++) { const float u = waveU(i); O->by[i] = (int16_t)lroundf(seaY(u)); O->hw[i] = W * (1 - .5f * u); O->x0[i] = (W - O->hw[i]) / 2 + O->yaw * u * W * .34f; }
    const float at0 = (V.lo - 2402) * (RC / 80.f), per = V.span * (RC / 80.f);
    const int lo = (int)lroundf(at0 * Q20), hi = lo + (int)lroundf(per * Q20);
    { const int dp = (int)lroundf(per * 2 / W * Q20); int p = lo; for (int x = 0; x < W / 2; x++, p += dp) { const int k = clampv(p >> 20, 0, RC - 1), k1 = k + 1 < RC ? k + 1 : k; O->front[x] = O->yb - ((O->live[k] * 1024 + (O->live[k1] - O->live[k]) * ((p >> 10) & 1023)) * O->amp + 51200) / 102400; } }
    // Heavy things take their time: the buoys, his board, and the sun, which swells as the band fills up.
    const float dt = s_t - O->at, ease = dt < 0 || dt > .5f ? 1 : dt; O->at = s_t; O->sun += ((17 + all * 30 / 1300) - O->sun) * fminf(ease * 1.5f, 1);
    for (int i = 0; i < 3; i++) { const int x = (int)waveX(2412 + 25 * i); O->bob[i] += ((frontY(x - 6 * z) + frontY(x) + frontY(x + 6 * z)) / 3.f - O->bob[i]) * fminf(ease * 4, 1); }
    { const auto& u = K->surf; const int x = (int)waveX(2402 + u.x * 80); const float t = u.air > 2 ? u.vx * -9 : (frontY(x + 24 * z) - frontY(x - 24 * z)) / (48.f * z); O->tilt += (clampv(t, -.24f, .24f) - O->tilt) * fminf(ease * 6, 1); O->lean += (u.vx * 80 - O->lean) * fminf(ease * 4, 1); if (O->lean > .12f) O->left = true; else if (O->lean < -.12f) O->left = false; }
    if (O->sl >= 0) { const uint8_t* q = waveRow(O->sl); int g = 0; for (int i = 1; i < RC; i++) if (q[i] > q[g]) g = i; O->cutMhz = 2402 + (g * 80 + 40) / RC; O->cutX = (int)(O->x0[O->sl] + (O->cutMhz - V.lo) / V.span * O->hw[O->sl]); O->cutY = O->by[O->sl] - (int)(q[g] * waveAmp(waveU(O->sl)) / 100); }
    columns(K->top, BINS, K->a, W);
    static const uint16_t SEA[] = { rgb(4, 10, 62), rgb(0, 86, 160), rgb(0, 220, 220), rgb(255, 70, 170), rgb(255, 214, 80), rgb(255, 255, 255) };
    const uint16_t fc = O->red ? rgb(255, 110, 30) : rgb(255, 130, 110);
    uint16_t calm[59], hot[71];                 // by level, and by how much of it is new
    for (int v = 0; v < 59; v++) calm[v] = ramp(SEA, 6, fminf(.3f, v / 220.f + .04f));
    for (int v = 0; v < 71; v++) hot[v] = ramp(SEA, 6, .5f + v / 140.f);
    // The nearest first: what is behind a nearer one is never kept.
    int16_t *top = K->y, *la = K->y2, *lb = K->y2 + W / 2; uint8_t* cnt = K->b; for (int x = 0; x < W / 2; x++) { top[x] = (int16_t)(O->yb + 1); la[x] = lb[x] = 0; } memset(cnt, 0, W / 2);
    for (int i = 0; i < n; i++) {
        const float u = waveU(i); const int dp = (int)lroundf(per * 2 / O->hw[i] * Q20); int p = lo - (int)lroundf(per * O->x0[i] / O->hw[i] * Q20); const int a = (int)(waveAmp(u) * 65536 / 100), fog = (int)(u * u * 26), by = O->by[i];
        const uint16_t dry = mixc(ramp(SEA, 6, .05f), fc, fog); const uint8_t* q = waveRow(i); int last = -1;
        O->shine[i] = i ? (uint8_t)(12 * (1 - u)) : 18; { const int sx = (int)((W / 2 - O->yaw * W * .22f * (.4f + .6f * u)) / 2), hw = (int)(O->sun * z * (.34f + .3f * u)); O->ga[i] = (int16_t)(sx - hw / 2); O->gb[i] = (int16_t)(sx + hw / 2); }
        for (int x = 0; x < W / 2; x++, p += dp) {
            WaveState::Bit& t = O->sea[x * n + cnt[x]];
            if (p < lo || p >= hi) { last = -1; if (by < top[x]) { t.y = (uint16_t)by; t.row = (uint16_t)i; t.dry = 1; t.c = dry; cnt[x]++; top[x] = (int16_t)by; } continue; }
            const int b = p >> 20 < RC ? p >> 20 : RC - 1, b1 = b + 1 < RC ? b + 1 : b, k = (p >> 12) & 255;
            const int v = q[b] * 256 + (q[b1] - q[b]) * k, y = by - (int)(((int64_t)v * a) >> 24);
            if (y >= top[x]) { last = -1; continue; }
            if (i == O->sl) { const int o = last < 0 ? y : last, e = (o < y ? y : o) + z; la[x] = (int16_t)((o < y ? o : y) - z); lb[x] = (int16_t)(e < top[x] ? e : top[x]); last = y; }      // the one that is read out, in white
            const int av = clampv((v - (K->usual[b] * 256 + (K->usual[b1] - K->usual[b]) * k) * 115 / 100) >> 8, 0, 70);      // only what is new burns bright
            top[x] = (int16_t)y; t.y = (uint16_t)y; t.row = (uint16_t)i; t.dry = 0; t.c = mixc(av > 12 ? hot[av] : calm[(v >> 8) < 58 ? v >> 8 : 58], fc, fog); cnt[x]++;
        }
    }
    const int skyFor = W << 16 | S.H << 1 | (O->red ? 1 : 0);
    if (skyFor != O->skyFor) {
        O->skyFor = skyFor; const int y0 = headH(), yt = O->yt;
        for (int y = 0; y < 160; y++) O->sky[y] = duskAt(y + y0);
        for (int i = 0; i < 26; i++) { O->star[i].x = (int16_t)(hashf(i, 5) * W); O->star[i].y = (int16_t)(y0 + (int)(hashf(i, 6) * (yt - y0) * .5f)); }
    }
    // Everything small that moves, worked out once rather than once a strip.
    const auto& u = K->surf; O->dots = O->coins = 0;
    for (int i = 0; i < 14; i++) { const int x = (int)(hashf(i, 71) * W), y = frontY(x); const float p = part(s_t * .8f + i * .37f); if (O->yb - y > 14 * z) O->add(x + (int)(p * 7 * z), y - (int)(sinf(p * 3.14f) * 9 * z), z, WH); }
    for (const auto& c : u.coin) if (c.id && seen(2402 + c.mhz)) {
        const int i = waveAt(c.id); if (i < 1 || i > D) continue;
        const float d = waveU(i), sc = 1 - .6f * d; WaveState::Coin& t = O->coin[O->coins++];
        t.x = (int16_t)(O->x0[i] + (2402 + c.mhz - V.lo) / V.span * O->hw[i]); t.y = (int16_t)(O->by[i] - (int)(waveRow(i)[clampv(c.mhz * RC / 80, 0, RC - 1)] * waveAmp(d) / 100) - (int)((9 + 1.5f * sinf(s_t * 3 + c.id)) * sc * z));
        t.r = (uint8_t)(5 * sc * z + .5f); t.turn = (uint8_t)(255 * fabsf(cosf(s_t * 2.6f + c.id * 1.3f)));
    }
    for (int i = 0; i < 3; i++) O->buoy[i] = (int)lroundf(O->bob[i] + sinf(s_t * 1.7f + i * 2) * 1.5f * z);
    // Squachy, as smoothly as all the rest: between one row and the next.
    const int bk = clampv((int)s_behind, 0, 2); const float bf = s_behind - bk; auto was = [&](const float* q) { const float a = q[(s_n - bk) & 3]; return a + (q[(s_n - bk - 1) & 3] - a) * bf; };
    const int gx = O->gx = clampv((int)lroundf(waveX(2402 + was(u.hx) * 80)), 32 * z, W - 32 * z), gy = O->gy = O->yb - (int)lroundf(was(u.hy) * O->amp / 100);
    // what he leaves behind him, and what he comes down in
    const int back = O->left ? -1 : 1; const float go = clampv(fabsf(O->lean) * 1.6f, .25f, 1.f);
    surferPrep(dt < 0 || dt > .5f ? 0 : dt);
    if (u.air < 3 && !O->gone && O->sink < 1) for (int i = 0; i < 14; i++) { const float p = part(s_t * 1.4f + i * .43f); O->add(gx + back * (int)((30 + p * 30 * go) * z), gy + (int)(back * 30 * z * O->tilt) - (int)(sinf(p * 3.14f) * hashf(i, 3) * 20 * go * z), 2 * z, i & 1 ? WH : CY); }
    const float down = (s_t - u.landAt) / .55f; if (u.landAt > 0 && down >= 0 && down < 1) for (int i = 0; i < 16; i++) { const float o = (i - 7.5f) / 7.5f; O->add(gx + (int)(o * (26 + 26 * down) * z), gy - (int)(sinf(down * 3.14f) * (8 + 18 * hashf(i, 8)) * z), 2 * z, i & 1 ? WH : CY); }
    if (V.peak) for (int x = 0; x < W; x += 3) K->a[x] = (uint8_t)(K->a[x] * O->amp / 100);
    { Spin a(s_t * 2.4f, 44.f / W), b(-s_t * 3, 102.f / W); for (int x = 0; x < W / 2; x++, a.on(), b.on()) K->c[x] = (uint8_t)((int)((((int64_t)22 << 30) + (int64_t)15 * a.s + (int64_t)8 * b.s) >> 20) * z / 10240); }      // the water along the keys
    // the report
    const Verdict& v = verdict(); snprintf(O->a, sizeof O->a, "%s", K->say.a); O->c = K->say.c;
    switch (v.kind) {
        case Kind::STEADY:  snprintf(O->b, sizeof O->b, "A shark. It never sleeps. It films."); break;
        case Kind::FLOODED: snprintf(O->b, sizeof O->b, "Everyone out of the water."); break;
        case Kind::QUIET:   snprintf(O->b, sizeof O->b, "Flat. Glass. Tap him, he's bored."); break;
        case Kind::BUSY:    snprintf(O->b, sizeof O->b, "Clean sets on %u. Locals unfriendly.", v.busyCh); break;
        default:            snprintf(O->b, sizeof O->b, "%s", K->say.b); break;
    }
    if (V.mark >= 0) { snprintf(O->a, sizeof O->a, "%d MHz  CH %d", (int)(V.mark + .5f), clampv(((int)V.mark - 2407 + 2) / 5, 1, 13)); snprintf(O->b, sizeof O->b, "In use %d%% of the time", busyAt(V.mark, 2)); O->c = WH; }
    uint32_t h = 2166136261u ^ O->c; for (const char* q = O->a; *q; q++) h = (h ^ (uint8_t)*q) * 16777619u; for (const char* q = O->b; *q; q++) h = (h ^ (uint8_t)*q) * 16777619u; O->say = h;
}
// The sea, a strip at a time. From the top each column picks up where it
// stopped; a strip that does not follow the last one starts it over.
static inline uint16_t dark(uint16_t c)  { return (uint16_t)((c >> 1 & 0x7BEF) + (c >> 2 & 0x39E7)); }      // three quarters
static inline uint16_t dusky(uint16_t c) { return (uint16_t)((c >> 2 & 0x39E7) + (c >> 3 & 0x18E3)); }      // three eighths
static void seaPaint() {
    const int w2 = S.W / 2, z = O->z, yb = O->yb, cr = z > 1 ? 3 : 2, n = O->n, s0 = S.y0, s1 = S.y1;
    if (s0 > yb) return;
    static int s_end; const bool on = s0 == s_end && s0 > headH(); s_end = s1;
    const uint16_t sun = rgb(255, 190, 120);
    for (int k = S.x0 / 2; k < S.x1 / 2; k++) {
        const WaveState::Bit* const sea = O->sea + k * n; int i = (int)K->b[on ? w2 + k : k] - 1;
        while (i >= 0) {
            const WaveState::Bit t = sea[i]; const int y = t.y; if (y >= s1) break;
            const int cover = i ? sea[i - 1].y : yb + 1;            // the next one in front begins here
            if (cover > s0) {
                const int x = k * 2;
                if (t.dry) S.col2(x, y, cover, t.c);
                else {
                    const int e = (t.row ? O->by[t.row - 1] : yb) + 1, m = y + ((e - y) * 29 >> 6), f = y + cr, f1 = f < cover ? f : cover, m1 = m < f1 ? f1 : m < cover ? m : cover;
                    if (f1 > s0) { uint16_t c = mixc(t.c, WH, O->shine[t.row]); if (k >= O->ga[t.row] && k < O->gb[t.row]) c = mixc(c, sun, 14); S.col2(x, y, f1, c); }
                    if (m1 > f1) S.col2(x, f1, m1, dark(t.c));
                    if (cover > m1) S.col2(x, m1, cover, dusky(t.c));
                }
            }
            if (cover > s1) break;
            i--;
        }
        K->b[w2 + k] = (uint8_t)(i + 1);
    }
    if (O->sl > 0) { const int16_t *la = K->y2, *lb = K->y2 + w2; for (int k = S.x0 / 2; k < S.x1 / 2; k++) if (lb[k] > s0 && la[k] < s1) S.col2(k * 2, la[k], lb[k], WH); }
}
SMALL static void surfSay() {
    const int W = S.W, z = O->z, y0 = headH(); const auto& u = K->surf; char b[12];
    // How that went, always in the same place, and what the three buoys make of
    // it. The one on 6 has never liked anything.
    const float ago = s_t - u.showAt; const bool shown = u.show != Trick::NONE && ago >= 0 && ago < 2.2f;
    if (shown && !S.off(y0 + 12 * z, 30 * z)) {
        static const char* const NAME[] = { "", "PAGE UP", "PAGE DOWN", "DOUBLE CLICK", "TOKEN RING", "HOT SWAP", "SCREEN GRAB", "JUMPED THE SHARK", "UPSIDE DOWNLOAD", "SERIES OF TUBES", "DROPPED PACKET" };
        const char* const n = NAME[(int)u.show]; const int q = Strip::fits(n, W - 112 * z, z + 1, z), y = y0 + 13 * z; if (u.pts) snprintf(b, sizeof b, "+%u", u.pts); else snprintf(b, sizeof b, "SPLASH");
        for (int s = 1; s >= 0; s--) { S.tr(n, W - 4 * z + s * z, y + s * z, q, s ? BLK : u.pts ? VY : WH); S.tr(b, W - 4 * z + s * z, y + 9 * q + s * z, q, s ? BLK : CY); }
    }
    if (shown) for (int i = 0; i < 3; i++) {
        const int ch = 1 + 5 * i, x = (int)waveX(2407 + 5 * ch); const float t = ago - .3f - i * .14f; if (t <= 0 || t > 1.5f || !seen(2407 + 5 * ch) || S.miss(x - 9 * z, 18 * z)) continue;
        const float up = fminf(fminf(t * 7, 1), (1.5f - t) * 7); const int y = O->buoy[i] - 13 * z - (int)(up * 15 * z); if (S.off(y, 32 * z)) continue;
        const int n = u.show == Trick::WET ? (i == 0 ? 1 : i == 1 ? 0 : 10) : i == 1 ? 2 + (int)(hashf(u.turn, 41) * 2.9f) : 7 + (int)(hashf(u.turn, 40 + i) * 3.9f);
        S.r(x - z / 2, y + 12 * z, z, O->buoy[i] - y - 12 * z, WH); S.r(x - 8 * z, y, 16 * z, 12 * z, WH); S.o(x - 8 * z, y, 16 * z, 12 * z, BLK); snprintf(b, sizeof b, "%d", n); S.tc(b, x, y + 2 * z, z, BLK);
    }
}
SMALL static void surfScore(int x, int y) {
    const int W = S.W, z = O->z, y0 = headH(); const auto& u = K->surf; char b[24];
    const float got = (s_t - u.gotAt) / .9f; if (u.got && got >= 0 && got < 1) { snprintf(b, sizeof b, "+%u", u.got); const int gyy = y - (int)((40 + 22 * got) * z), least = y0 + 33 * z; S.tc(b, x + (x > W / 2 ? -34 : 34) * z, gyy < least ? least : gyy, 2 * z, u.got > 10 ? CY : VY); }
    if (!S.off(y0 + 3 * z, 8 * z)) { snprintf(b, sizeof b, "SCORE %lu", (unsigned long)u.score); S.t(b, 4 * z, y0 + 3 * z, z, VY); snprintf(b, sizeof b, "BIGGEST AIR %d FT", (int)(u.best * .6f + .5f)); S.tr(b, W - 4 * z, y0 + 3 * z, z, CY); }
}
static void wavePaint() {
    const int W = S.W, z = O->z, y0 = headH(), y1 = S.H - barH(), yb = O->yb, yt = O->yt; char b[40];
    // dusk, as far down as the sea leaves it
    for (int y = S.y0 > y0 ? S.y0 : y0; y <= O->by[O->n - 1] && y < S.y1; y++) S.r(0, y, W, 1, y - y0 < 160 ? O->sky[y - y0] : duskAt(y));
    if (S.y0 < (y0 + yt) / 2 + z) for (const auto& t : O->star) S.r(t.x, t.y, z, z, WH);
    const int sr = (int)(O->sun * z), sx = W / 2 - (int)(O->yaw * W * .22f);
    if (!S.miss(sx - sr, 2 * sr)) for (int j = -sr; j <= sr * 3 / 10; j++) { const int y = yt - 2 * z + j; if (y <= y0 || (j > -sr * 2 / 5 && ((j + sr) / (3 * z)) % 2) || y < S.y0 || y >= S.y1) continue; const int q = (int)sqrtf((float)(sr * sr - j * j)); S.r(sx - q, y, q * 2, 1, mixc(VY, VP, (j + sr) * 32 * 10 / (13 * sr))); }
    seaPaint();
    S.r(0, yb + 1, W, y1 - yb - 1, BLK); markLine(yt, yb - yt);
    // how high each spot has been, and the spray off the front
    const auto& u = K->surf; const bool wet = S.y0 <= yb + 6 * z;
    if (V.peak && S.y1 > yb - 100 * O->amp / 100 - z && S.y0 <= yb + z) for (int x = S.x0 > 2 ? S.x0 - S.x0 % 3 : 0; x < S.x1; x += 3) S.r(x, yb - K->a[x], 2, z, WH);
    if (O->sl >= 0 && seen(O->cutMhz)) S.disc(O->cutX, O->cutY, 3 * z, VY);
    // the coins on their way in
    for (int i = 0; i < O->coins; i++) {
        const auto& c = O->coin[i]; const int r = c.r; if (S.off(c.y - r, 2 * r + 1) || S.miss(c.x - r, 2 * r + 1)) continue;
        for (int j = -r; j <= r; j++) { if (c.y + j < S.y0 || c.y + j >= S.y1) continue; const float e = sqrtf((float)(r * r - j * j)) * c.turn / 255; const int w = (int)(e + .5f), in = (int)(e * .55f); S.r(c.x - w, c.y + j, 2 * w + 1, 1, AM); if (abs(j) < r - z && in > 0) S.r(c.x - in, c.y + j, 2 * in + 1, 1, VY); }
    }
    // the wave that is being read out
    if (O->sl >= 0 && !S.off(y0 + 13 * z, 20 * z) && !S.miss(0, 3 * z + 6 * z + 16 * 6 * z)) {
        char c[24]; const int half = (int)((seaDeep() - O->sl + O->fr) * SET * s_rowMs * .002f); if (half) snprintf(b, sizeof b, "%d.%ds AGO", half / 2, half % 2 * 5); else snprintf(b, sizeof b, "JUST NOW");
        snprintf(c, sizeof c, "LOUDEST %d MHz", O->cutMhz); const int w = Strip::tw(c, z) + 6 * z, y = y0 + 13 * z;
        const int x = 3 * z;                          // always here: only a jump takes him up this far, and he goes in front
        S.a(x, y, w, 20 * z, BLK, 22); S.o(x, y, w, 20 * z, WH); S.t(b, x + 3 * z, y + 2 * z, z, VY); S.t(c, x + 3 * z, y + 11 * z, z, WH);
    }
    surfSay();
    // a buoy on each channel, sharks round the camera
    for (int i = 0; i < 3; i++) { const int ch = 1 + 5 * i, y = O->buoy[i]; if (S.off(y - 15 * z, 19 * z) || !seen(2407 + 5 * ch)) continue; const int x = (int)waveX(2407 + 5 * ch); if (S.miss(x - 8 * z, 16 * z)) continue; snprintf(b, sizeof b, "%d", ch); const int w = Strip::tw(b, z); S.tri(x - 6 * z, y, x + 6 * z, y, x, y - 15 * z, ACC3[i]); S.r(x - 7 * z, y, 14 * z, 3 * z, WH); S.r(x - w / 2 - z, y - 10 * z, w + z, 9 * z, BLK); S.tc(b, x, y - 9 * z, z, WH); }
    if (wet && verdict().kind == Kind::STEADY && seen(verdict().mhz)) for (int i = 0; i < 3; i++) { const float o = i * 2.1f + s_t * 1.1f; const int x = (int)(waveX(verdict().mhz) + sinf(o) * 20 * z), y = frontY(x) + 2 * z, d = cosf(o) > 0 ? z : -z; S.tri(x - 6 * d, y, x + 5 * d, y, x + 3 * d, y - 11 * z, rgb(90, 100, 130)); S.r(x - 9 * z, y, 18 * z, z, WH); }
    // Squachy on his board, and what flies off it
    const float sc = O->sc; const int x = O->gx; int y = O->gy; if (y < y0 + (int)(77 * sc) - 4 * z) y = y0 + (int)(77 * sc) - 4 * z;
    if (O->tube > 0) tubePaint(x, y);
    s_floor = O->floor;
    if (!O->gone && !(O->flip && squachTurned(x, y - 40 * sc + O->sink, 40 * sc, sc, O->ang, O->cw, O->pose))) { if (O->sink < 1) s_floor = 32767; squach(x, y + (int)O->sink, sc, O->pose); }
    s_floor = 32767;
    if (O->loose) turned(O->brdX, O->brdY + y - O->gy, O->bang, O->bcw, -30 * z, 30 * z, -2.5f * z, 2.5f * z, 31 * z, [z](uint16_t& o, int u, int v) { const int j = abs(v / z - 2); if (u >= j * 5 * z && u < (60 - j * 5) * z) o = wireOrder(j ? VP : VY); });
    else if (!S.off(y - 11 * z, 23 * z) && !S.miss(x - 30 * z, 60 * z)) for (int d = -30; d < 30; d += 3) { int h = (int)lroundf((d + 1.5f) * z * O->tilt); if (h > yb + 2 * z - y) h = yb + 2 * z - y; for (int j = -2; j <= 2; j++) if (d >= -30 + abs(j) * 5 && d + 3 <= 30 - abs(j) * 5) S.r(x + d * z, y + h + j * z, 3 * z, z, j == 0 ? VY : VP); }
    for (int i = 0; i < O->dots; i++) { const auto& d = O->dot[i]; if (d.y < S.y1 && d.y + d.s > S.y0 && d.x < S.x1 && d.x + d.s > S.x0) S.r(d.x, d.y, d.s, d.s, d.c); }
    surfScore(x, y);
    head("SURF REPORT");
    // the report
    if (S.off(y1 - O->ft, O->ft)) return;
    const int q = Strip::fits(O->a, W - 6, O->wd ? 3 : 2 * z, z); S.tc(O->a, W / 2, y1 - (O->wd ? 46 : 29 * z), q, O->c); S.tc(O->b, W / 2, y1 - 11 * z, Strip::fits(O->b, W - 6, z, 1), VB);
}
SMALL static void waveTap(int x, int y) {
    if (abs(x - O->gx) < 36 * O->sc && y > O->gy - 90 * O->sc && y < O->gy + 6 * O->z) { K->surf.poke = true; return; }      // him: jump
    if (y < O->yt) { V.swing = true; return; }                     // the sky puts it all back
    if (y >= O->yb) { V.mark = -1; return; }
    const float u = 1 - powf(1 - clampv((float)(O->yb - y) / (O->yb - O->yt), 0.f, 1.f), 1 / 1.8f);
    const int i = clampv((int)(u * seaDeep() + O->fr + .5f), 1, seaDeep());
    O->ride = s_n / SET - (uint32_t)(O->ago + seaDeep() - i);      // follow this one instead
    (void)x;
}
