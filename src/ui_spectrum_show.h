// SIGNAL CITY and SURF REPORT: the band to look at rather than to read,
// though every light and every wave is a real one. Part of ui_spectrum.cpp.
constexpr uint16_t HOT = rgb(255, 24, 110);          // a jammed band, in the city
static const uint16_t ACC3[] = { CY, PK, VY };       // round channels 1, 6 and 11
static int near3(float mhz) { return mhz < 2424.5f ? 0 : mhz < 2449.5f ? 1 : 2; }
static void sayIt() {
    headline(K->say.a, sizeof K->say.a, K->say.b, sizeof K->say.b);
    const Kind k = verdict().kind; K->say.c = k == Kind::FLOODED ? RD : k == Kind::STEADY ? AM : GR;
}

// ===== SIGNAL CITY =====
struct CityState {
    int z, st, all, ft, top, maxh, n;   // the shore, the footer, the headroom, how many buildings
    bool red, tall, wd; int back;
    int16_t h[40]; uint8_t busy[40], col[40]; bool hot[40];
    int sqx, sqy; float sqs;
    int blx, bly, blw; char led[96];
    int16_t ovx, ovy;                    // the oven's billboard; ovx -1 for no oven
    uint16_t sky[64];
    int newMhz; uint32_t newAge; bool visitor; bool all4;
    struct RiverCol { uint16_t mir, water; uint8_t cell, zone, late, phase; int8_t mist; };
    RiverCol* col1;                      // one per column across; in s_page
    uint8_t glow[HC], drop[4][HC]; int glowAge, dropAge[4];
    int16_t rainX[46], rainY[46];
};
static CityState* T = nullptr;
static bool cityScrub(int y) { return y >= T->st + 11 * T->z && y < S.H - barH(); }
static void cityScrubTo(int x) {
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
    T->glowAge = -1; for (int i = 0; i < 4; i++) T->dropAge[i] = -1;
    if (!T->col1) return false;
    const int e1 = (int)bx(2424.5f, W), e2 = (int)bx(2449.5f, W); const uint16_t deep = red ? rgb(30, 4, 32) : rgb(6, 6, 38), lit = red ? rgb(84, 14, 66) : rgb(26, 44, 118);
    for (int x = 0; x < W; x++) {
        auto& c = T->col1[x];
        c.cell = (uint8_t)clampv((int)((V.lo - 2402 + x * V.span / W) * HC / 80), 0, HC - 1); c.zone = x < e1 ? 0 : x < e2 ? 1 : 2;
        c.late = (uint8_t)(3 * hashf(x / (2 * z), 5)); c.water = mixc(deep, lit, (int)(5 + 11 * hashf(x / z, 7)));
        c.phase = (uint8_t)(int)((sinf(x * .06f / z + s_t) + 1) * 20); c.mist = (int8_t)(8 * sinf(x * .11f / z + s_t * 2));
    }
    return true;
}
// How the water glows this long ago: every signal fades as it runs on.
static const uint8_t* glowRow(int age) {
    if (T->glowAge < 0 || age < T->glowAge) { memset(T->glow, 0, HC); T->glowAge = age > 15 ? age - 15 : -1; }
    while (T->glowAge < age) { const uint8_t* o = pastRow(++T->glowAge); for (int c = 0; c < HC; c++) { const int v = o ? cell(o, c) * 8 : 0, w = T->glow[c] - 8; T->glow[c] = (uint8_t)(v > w ? v : w > 0 ? w : 0); } }
    return T->glow;
}
static const uint8_t* dropRow(int age) {         // a drop, and the tail above it
    uint8_t* d = T->drop[age & 3]; if (T->dropAge[age & 3] == age) return d;
    T->dropAge[age & 3] = age; memset(d, 0, HC);
    for (int k = 0; k < 5; k++) { const uint8_t* o = pastRow(age + k); if (!o) break; for (int c = 0; c < HC; c++) { const int v = cell(o, c) * 8 - k * 18; if (v > d[c]) d[c] = (uint8_t)v; } }
    return d;
}
// One line of the town upside down: my rows out from the shore, slid by sh.
static void mirrorRow(int my, int sh) {
    const int W = S.W, z = T->z, N = T->n; const bool red = T->red; auto* o = T->col1;
    for (int x = 0; x < W; x++) o[x].mir = 0;
    for (int i = 0; i < N; i++) {
        const int h = T->h[i]; if (my >= h) continue;
        const int up = h - 1 - my, sb = h > 34 * z && hashf(i, 31) > .45f ? h * 26 / 100 : 0; const bool top = sb && up < sb, roof = up < z || (sb && up == sb);
        const int x = i * W / N + sh, w = (i + 1) * W / N - i * W / N - z; const uint16_t ac = red ? HOT : ACC3[T->col[i]], c = red ? rgb(40, 4, 36) : rgb(20, 12, 48);
        const int a = x + (top ? 2 * z : 0), b = x + w - (top ? 2 * z : 0);
        for (int p = a < 0 ? 0 : a; p < b && p < W; p++) o[p].mir = roof ? ac : p == a ? mixc(c, ac, 18) : c;
        if (roof || up < 4 * z || (up - 4 * z) % (4 * z) >= 2 * z || my < 2 * z) continue;
        const int r = (up - 4 * z) / (4 * z), cols = (w - 3 * z) / (3 * z) > 1 ? (w - 3 * z) / (3 * z) : 1, off = (w - cols * 3 * z + z) / 2, in = top ? 1 : 0; const float f = T->busy[i] / 100.f;
        for (int q = in; q < cols - in; q++) {
            if (!(hashf(i, r, q) + .12f * hashf(i * 7 + r, q, s_n >> 4) < f * 1.15f + .03f)) continue;
            const uint16_t l = f > .9f ? WH : mixc(ac, WH, (int)(19 * hashf(r, q, i)));
            for (int p = x + off + q * 3 * z, e = p + 2 * z; p < e; p++) if (p >= 0 && p < W) o[p].mir = l;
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
    const int two = z > 1 && !(W & 1) ? 2 : 1;
    auto put = [&](uint16_t* w, int x, uint16_t c) { w[x] = c; if (two > 1) w[x + 1] = c; };
    for (int y = S.y0 > ry ? S.y0 : ry; y < ry + rh && y < S.y1; y++) {
        const int q = (y - ry) / two * two; const float u = q / (float)rh; uint16_t* w = S.p + (y - S.y0) * W;
        if (q < y - ry && y > S.y0) { memcpy(w, w - W, (size_t)W * 2); continue; }
        if (q < lip) {
            const float pu = q / (float)lip, wave = q * 1.1f / z - s_t * 4; const int sway = (int)lroundf(sinf(q * .3f / z + s_t * 1.8f) * (.4f + pu * 1.6f) * z);
            const uint8_t* g = glowRow(q / 2); const int k = (int)((.5f + .4f * pu) * 256), m = 24 - (int)(8 * pu);
            uint8_t br[41]; for (int i = 0; i <= 40; i++) br[i] = (uint8_t)(205 + 50 * sinf(wave + i * .1f - 2));
            mirrorRow(q * 5 / 3, sway);
            for (int x = 0; x < W; x += two) {
                const int a = clampv(x + sway, 0, W - 1), b = clampv(a + 2 * z, 0, W - 1), s = ((g[C[a].cell] + g[C[b].cell]) / 2 * k >> 8) * br[C[x].phase] >> 8;
                const uint16_t c = neonOn(deep, acc[C[x].zone], s); put(w, x, wireOrder(C[x].mir ? mixc(c, C[x].mir, m) : c));
            }
        } else {
            // Falling: the further down, the faster the past goes by.
            const int fq = q - lip, age = lip / 2 + (int)(34 * sqrtf(fq / (float)fh)), upTo = lip / 2 + (int)(34 * sqrtf((fq + 1) / (float)fh)) + 1;
            const uint8_t* d[3] = { dropRow(age), dropRow(age + 1), dropRow(age + 2) };
            const float g = fq / (float)fh; const int mist = (int)((g - .78f) * 84), foam = (int)floorf(fq * .16f / z - s_n * .8f);
            const uint8_t* rw[3][12]; int rn[3];
            for (int l = 0; l < 3; l++) { rn[l] = 0; for (int a = age; a < upTo && rn[l] < 12; a++) { const uint8_t* r = pastRow(a + l); if (!r) break; rw[l][rn[l]++] = r; } }
            int xz = 0, sub = 0, comb = 0;                              // x / z, x % z and x % 7z, without dividing
            for (int x = 0; x < W; x += two, (sub += two) >= z ? (void)(sub = 0, xz++) : (void)0, (comb += two) >= 7 * z ? (void)(comb = 0) : (void)0) {
                const auto& o = C[x]; int v = 0;
                for (int a = 0; a < rn[o.late]; a++) { const int t = cell(rw[o.late][a], o.cell); if (t > v) v = t; }
                uint16_t c = neonOn(o.water, acc[o.zone], d[o.late][o.cell] / 2);
                if (v >= 3) c = mixc(hot[o.zone][v], c, 5);
                if (hashi(xz, foam) >> 24 > 225) c = mixc(c, WH, 7);
                if (!comb) c = mixc(c, deep, two > 1 ? 6 : 9);
                if (fq < 2 * z) c = mixc(c, edge[o.zone], 24 - fq * 6 / z);
                const int f = mist + (int)(o.mist * g); if (f > 0) c = mixc(c, haze[o.zone], f > 20 ? 20 : f);
                put(w, x, wireOrder(c));
            }
        }
        const float g = sinf(q * 1.9f / z + s_t * 5) * .5f + .5f; const int half = (int)((2 + u * 9) * z * (.35f + .65f * g)), k = (int)(11 * g * (1 - u * .5f));
        for (int x = (int)mx - half < 0 ? 0 : (int)mx - half; x < mx + half && x < W; x++) w[x] = wireOrder(mixc(wireOrder(w[x]), VY, k));
        if (q < z) for (int x = 0; x < W; x++) w[x] = wireOrder(mixc(wireOrder(w[x]), WH, 6));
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
    if (S.off(y, 18 * z)) return;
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
            Px2* q = (Px2*)(S.p + (y - S.y0) * W); for (int x = W / 2; x > 0; x--) *q++ = two;
        }
        if (S.y0 < y0 + (st - y0) / 2) for (int i = 0; i < 34; i++) S.r((int)(hashf(i, 1) * W), y0 + (int)(hashf(i, 2) * (st - y0) * .45f), z, z, mixc(VY, WH, (int)(32 * hashf(i, s_n >> 4))));
        const int mx = W - (int)fmodf(s_t * 3, W * .8f) - 20 * z; S.disc(mx, y0 + 16 * z, 10 * z, VY); S.disc(mx - 4 * z, y0 + 13 * z, 9 * z, T->sky[8]);
        for (int i = 0; i < W / (9 * z) + 1; i++) {
            const int h = (int)((.16f + .3f * hashf(i, 21)) * (st - y0)); if (st - h >= S.y1) continue;
            S.r(i * 9 * z, st - h, 8 * z, h, red ? rgb(56, 4, 48) : rgb(44, 14, 78));
            for (int j = 0; j < 4; j++) if (hashf(i, j, 8) > .6f) S.r(i * 9 * z + (1 + j % 2 * 3) * z, st - h + (3 + j * 4) * z, z, z, rgb(150, 90, 150));
        }
        squach(T->sqx, T->sqy, T->sqs, red || steady ? Squachy::VisitPose::POINT : Squachy::VisitPose::HOWL);
    }
    // the buildings: taller is stronger, more windows lit is busier
    if (S.y0 < st) for (int i = 0; i < N; i++) {
        const int h = T->h[i]; if (st - h - 8 * z >= S.y1) continue;
        const int x = i * W / N, w = (i + 1) * W / N - x - z, sb = h > 34 * z && hashf(i, 31) > .45f ? h * 26 / 100 : 0; const uint16_t ac = red ? HOT : ACC3[T->col[i]], c = red ? rgb(40, 4, 36) : rgb(20, 12, 48);
        S.r(x, st - h + sb, w, h - sb, c); if (sb) S.r(x + 2 * z, st - h, w - 4 * z, sb, c);
        S.r(x + (sb ? 2 * z : 0), st - h, w - (sb ? 4 * z : 0), z, ac); if (sb) S.r(x, st - h + sb, w, 1, mixc(c, ac, 19)); S.r(x, st - h + sb, 1, h - sb, mixc(c, ac, 18));
        if (hashf(i, 41) > .6f) { S.r(x + w / 2, st - h - 7 * z, z, 7 * z, mixc(c, ac, 16)); if ((s_n + i * 5) & 16) S.r(x + w / 2, st - h - 8 * z, z, z, RD); }
        const int cols = (w - 3 * z) / (3 * z) > 1 ? (w - 3 * z) / (3 * z) : 1, off = (w - cols * 3 * z + z) / 2; const uint16_t dim = mixc(c, ac, 3); const float f = T->busy[i] / 100.f;
        int r0 = (S.y0 - (st - h + 4 * z) - 2 * z) / (4 * z); if (r0 < 0) r0 = 0;
        for (int r = r0; r * 4 * z + 4 * z < h - 3 * z && st - h + (4 + r * 4) * z < S.y1; r++) { const int in = sb && r * 4 * z < sb ? 1 : 0; for (int q = in; q < cols - in; q++) { const bool on = hashf(i, r, q) + .12f * hashf(i * 7 + r, q, s_n >> 4) < f * 1.15f + .03f; S.r(x + off + q * 3 * z, st - h + (4 + r * 4) * z, 2 * z, 2 * z, on ? (f > .9f ? WH : mixc(ac, WH, (int)(19 * hashf(r, q, i)))) : dim); } }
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
        if (!S.off(y - ry2, 2 * ry2 + 4 * z)) {
            for (int j = -ry2; j <= ry2; j++) { const int q = (int)(rx * sqrtf(1 - (float)(j * j) / (ry2 * ry2))); S.r(x - q, y + j, q * 2, 1, mixc(rgb(190, 170, 230), rgb(50, 34, 90), (j + ry2) * 16 / ry2)); }
            S.tri(x - rx - 4 * z, y - 8 * z, x - rx + 10 * z, y, x - rx - 4 * z, y + 8 * z, rgb(110, 90, 170)); S.r(x - 8 * z, y + ry2, 16 * z, 3 * z, rgb(60, 44, 100));
            const int lw = T->blw - 26 * z, lx = x - lw / 2, n = (int)strlen(T->led) * 6 * z, sh = (int)(s_t * 34 * z) % n; S.r(lx, y - 5 * z, lw, 11 * z, BLK);
            const int ly = y - 7 * z / 2;
            for (int i = 0; i < lw - 2 * z; i++) { const int q = (i + sh) % n, k = q / (6 * z), col = (q - k * 6 * z) / z; if (col > 4) continue; const unsigned g = (uint8_t)T->led[k] - 32u; if (g > 95) continue; const int f = S.font[g][col]; for (int j = 0; j < 8; j++) if (f >> j & 1) S.r(lx + z + i, ly + j * z, 1, z, AM); }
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
struct WaveState { int z, yb, yt, amp, ft, sl, all, n, ago, ride; float yaw, fr, at, sun, bob[3]; bool tall, wd, red; uint8_t live[RC]; float x0[27], hw[27]; int16_t by[27], hi[27]; int front[COLS / 2 + 1]; uint8_t* h; uint16_t* c; /* every wave's height and colour, a column in two */ int cutMhz, cutX, cutY; };
static WaveState* O = nullptr;
static float seaY(float u) { return O->yb - (O->yb - O->yt) * (1 - powf(1 - u, 1.8f)); }
static int waveV(const uint8_t* q, float f) { const float p = ((V.lo - 2402) + f * V.span) * RC / 80; const int i = clampv((int)p, 0, RC - 1), j = i + 1 < RC ? i + 1 : i; return (int)(q[i] + (q[j] - q[i]) * clampv(p - i, 0.f, 1.f)); }
static float waveX(float mhz) { return (mhz - V.lo) / V.span * S.W; }
// The front edge stays where it is, and is the wave coming in: on its way from
// the height of the last one to the newest. The last one leaves it at the height
// it has just then, so nothing starts over when the next is born. (It used to
// slide back a row and snap to the front again, four times a second, with the
// buoys and the surfer on it.)
static int   waveDeep() { return s_ridgeN - 2; }                                     // how many are on their way out
static float waveU(int i) { return i ? (i - 1 + O->fr) / waveDeep() : 0; }           // 0 at the front, 1 at the horizon
static const uint8_t* waveRow(int i) { return i ? ridgeRow(O->ago + i) : O->live; }
static float part(float v) { return v - floorf(v); }
static int frontY(int x) { return O->front[clampv(x, 0, S.W - 1) / 2]; }
static void wavePrep() {
    const int W = S.W, H = S.H, z = O->z = zOf(W), y0 = headH(), y1 = H - barH(); O->tall = H > W; O->wd = z == 2 && !O->tall; sayIt(); s_acc = rgb(255, 150, 90);
    O->red = verdict().kind == Kind::FLOODED; O->ft = (O->wd ? 26 : 33) * z; O->yb = y1 - O->ft - 3 * z; O->yt = y0 + (O->yb - y0) * 2 / 5; O->amp = (O->yb - y0) * 42 / 100;
    if (V.swing) V.yaw = .6f * sinf(s_t * .35f);
    O->all = 0; for (int c = 1; c <= 13; c++) O->all += channelPct(c);
    float at = (float)(s_n % 3) - s_behind; O->ago = at < 0; if (O->ago) at += 3; O->yaw = V.yaw; O->fr = clampv(at / 3, 0.f, .999f);
    int n = s_ridgeHave - O->ago; if (n > waveDeep() + 1) n = waveDeep() + 1; if (n < 2) n = 0; O->n = n;
    if (n) { const uint8_t *q0 = ridgeRow(O->ago), *q1 = ridgeRow(O->ago + 1); for (int k = 0; k < RC; k++) O->live[k] = (uint8_t)(q1[k] + ((int)q0[k] - q1[k]) * O->fr + .5f); }
    // The one that is read out is followed all the way to the horizon, and then the next.
    const int head = (int)(s_n / 3) - O->ago; O->sl = head - O->ride; if (O->sl < 1 || O->sl > n - 1) { O->ride = head - 1; O->sl = 1; } if (n < 4) O->sl = -1;
    for (int i = 0; i < n; i++) { const float u = waveU(i); O->by[i] = (int16_t)seaY(u); O->hw[i] = W * (1 - .5f * u); O->x0[i] = (W - O->hw[i]) / 2 + O->yaw * u * W * .34f; }
    for (int x = 0; x < W; x += 2) { O->front[x / 2] = n ? O->yb - waveV(O->live, (float)x / W) * O->amp / 100 : O->yb; }
    // Heavy things take their time: the buoys, and the sun, which swells as the band fills up.
    const float dt = s_t - O->at, ease = dt < 0 || dt > .5f ? 1 : dt; O->at = s_t; O->sun += ((17 + O->all * 30 / 1300) - O->sun) * fminf(ease * 1.5f, 1);
    for (int i = 0; i < 3; i++) { const int x = (int)waveX(2412 + 25 * i); O->bob[i] += ((frontY(x - 6 * z) + frontY(x) + frontY(x + 6 * z)) / 3.f - O->bob[i]) * fminf(ease * 2.5f, 1); }
    if (O->sl >= 0) { const uint8_t* q = waveRow(O->sl); int g = 0; for (int i = 1; i < RC; i++) if (q[i] > q[g]) g = i; O->cutMhz = 2402 + (g * 80 + 40) / RC; const float u = waveU(O->sl); O->cutX = (int)(O->x0[O->sl] + (O->cutMhz - V.lo) / V.span * O->hw[O->sl]); O->cutY = O->by[O->sl] - (int)(q[g] * O->amp * (1 - .62f * u) / 100); }
    columns(K->top, BINS, K->a, W);
    static const uint16_t SEA[] = { rgb(4, 10, 62), rgb(0, 86, 160), rgb(0, 220, 220), rgb(255, 70, 170), rgb(255, 214, 80), rgb(255, 255, 255) };
    const uint16_t fc = O->red ? rgb(255, 110, 30) : rgb(255, 130, 110);
    uint16_t calm[59], hot[71];                 // by level, and by how much of it is new
    for (int v = 0; v < 59; v++) calm[v] = ramp(SEA, 6, fminf(.3f, v / 220.f + .04f));
    for (int v = 0; v < 71; v++) hot[v] = ramp(SEA, 6, .5f + v / 140.f);
    const float at0 = (V.lo - 2402) * (RC / 80.f), per = V.span * (RC / 80.f);
    for (int i = 0; i < n; i++) {
        const float u = waveU(i), df = 2 / O->hw[i]; float f = -O->x0[i] / O->hw[i]; const int a = (int)(O->amp * (1 - .62f * u)), fog = (int)(u * u * 24);
        const uint16_t dry = mixc(ramp(SEA, 6, .05f), fc, fog); int most = 0;
        const uint8_t* q = waveRow(i); uint8_t* h = O->h + (size_t)i * (W / 2); uint16_t* c = O->c + (size_t)i * (W / 2);
        for (int x = 0; x < W / 2; x++, f += df) {
            if (f < 0 || f >= 1) { h[x] = 255; c[x] = dry; continue; }
            const float p = at0 + f * per; int b = (int)p; if (b > RC - 1) b = RC - 1; const int b1 = b + 1 < RC ? b + 1 : b; const float k = p - b;
            const int v = (int)(q[b] + (q[b1] - q[b]) * k), av = clampv(v - (int)(K->usual[b] + (K->usual[b1] - K->usual[b]) * k) * 115 / 100, 0, 70);     // only what is new burns bright
            const int y = v * a / 100; h[x] = (uint8_t)(y > 254 ? 254 : y); if (h[x] > most) most = h[x];
            c[x] = mixc(av > 12 ? hot[av] : calm[v < 58 ? v : 58], fc, fog);
        }
        O->hi[i] = (int16_t)(O->by[i] - most - z);
    }
}
static void wavePaint() {
    const int W = S.W, z = O->z, y0 = headH(), y1 = S.H - barH(), yb = O->yb, yt = O->yt, n = O->n; const bool red = O->red; char b[40];
    static const uint16_t SKY[] = { rgb(8, 2, 40), rgb(80, 10, 110), rgb(255, 80, 120), rgb(255, 180, 90) }, FIRE[] = { rgb(20, 0, 0), rgb(120, 10, 10), rgb(255, 110, 30) };
    // dusk
    for (int y = S.y0 > y0 ? S.y0 : y0; y < yb && y < S.y1; y++) S.r(0, y, W, 1, red ? ramp(FIRE, 3, (float)(y - y0) / (yt - y0)) : ramp(SKY, 4, (float)(y - y0) / (yt - y0)));
    if (S.y0 < (y0 + yt) / 2 + z) for (int i = 0; i < 26; i++) S.r((int)(hashf(i, 5) * W), y0 + (int)(hashf(i, 6) * (yt - y0) * .5f), z, z, WH);
    const int sr = (int)(O->sun * z), sx = W / 2 - (int)(O->yaw * W * .22f);
    for (int j = -sr; j <= sr * 3 / 10; j++) { const int y = yt - 2 * z + j; if (y <= y0 || (j > -sr * 2 / 5 && ((j + sr) / (3 * z)) % 2) || y < S.y0 || y >= S.y1) continue; const int q = (int)sqrtf((float)(sr * sr - j * j)); S.r(sx - q, y, q * 2, 1, mixc(VY, VP, (j + sr) * 32 * 10 / (13 * sr))); }
    // The waves, the nearest first, each drawn only where nothing nearer stands.
    int16_t* top = K->y; for (int x = 0; x < W / 2; x++) top[x] = 32767;
    const int cr = z > 1 ? 3 : 2;
    for (int i = 0; i < n && S.y0 <= yb; i++) {
        const float u = waveU(i); const int by = O->by[i], nx = i ? O->by[i - 1] : yb, shine = (int)(11 * (1 - u)); int last = -1;
        if (nx + 1 <= S.y0) break;                  // this one and all behind it are above the strip,
        if (O->hi[i] >= S.y1) continue;             // and this one is all below it
        const uint8_t* h = O->h + (size_t)i * (W / 2); const uint16_t* c = O->c + (size_t)i * (W / 2);
        for (int k = 0; k < W / 2; k++) {
            const int cover = top[k], x = k * 2; auto put = [&](int y, int e, uint16_t q) { if (e > cover) e = cover; S.col2(x, y, e, q); };
            if (h[k] == 255) { put(by, nx + 1, c[k]); if (by < cover) top[k] = (int16_t)by; last = -1; continue; }
            const int y = by - h[k], e = nx + 1 > y + 1 ? nx + 1 : y + 1; int l = y;
            if (i == O->sl) { const int o = last < 0 ? y : last, a = (o < y ? o : y) - z, d = (o < y ? y : o) + z; put(a, d, WH); last = y; if (a < l) l = a; }
            if (l < cover) top[k] = (int16_t)l;
            if (cover <= S.y0 || y >= S.y1 || e <= S.y0) continue;
            const int m = y + (e - y) * 45 / 100;
            if (i != O->sl) put(y, y + cr, mixc(c[k], WH, shine));
            const int f = i == O->sl ? y + z : y + cr;
            put(f, m, mixc(c[k], BLK, 8)); put(m > f ? m : f, e, mixc(c[k], BLK, 19));
        }
    }
    S.r(0, yb + 1, W, y1 - yb - 1, BLK); markLine(yt, yb - yt);
    // Where he is, as smoothly as all the rest.
    const auto& u = K->surf; const int bk = clampv((int)s_behind, 0, 2); const float bf = s_behind - bk; auto was = [&](const float* q) { const float a = q[(s_n - bk) & 3]; return a + (q[(s_n - bk - 1) & 3] - a) * bf; };
    const float rideX = waveX(2402 + was(u.hx) * 80);
    if (n) {
        for (int i = 0; i < 14; i++) { const int x = (int)(hashf(i, 71) * W), y = frontY(x); const float p = part(s_t * .8f + i * .37f); if (yb - y > 14 * z) S.r(x + (int)(p * 7 * z), y - (int)(sinf(p * 3.14f) * 9 * z), z, z, WH); }
        if (V.peak) for (int x = 0; x < W; x += 3) S.r(x, yb - K->a[x] * O->amp / 100, 2, z, WH);
        if (O->sl >= 0 && seen(O->cutMhz)) S.disc(O->cutX, O->cutY, 3 * z, VY);
        // the slice that is being read out
        if (O->sl >= 0 && !S.off(y0 + 13 * z, 20 * z)) {
            char c[24]; const int half = (int)((O->sl + O->fr) * s_rowMs * .006f); snprintf(b, sizeof b, "%d.%ds AGO", half / 2, half % 2 * 5); snprintf(c, sizeof c, "LOUDEST %d MHz", O->cutMhz); const int w = (Strip::tw(b, z) > Strip::tw(c, z) ? Strip::tw(b, z) : Strip::tw(c, z)) + 6 * z, y = y0 + 13 * z;
            const int x = 3 * z;                          // always here: only a jump takes him up this far, and he goes in front
            S.a(x, y, w, 20 * z, BLK, 22); S.o(x, y, w, 20 * z, WH); S.t(b, x + 3 * z, y + 2 * z, z, VY); S.t(c, x + 3 * z, y + 11 * z, z, WH);
        }
        // gulls for the hoppers, a buoy on each channel, sharks round the camera
        for (int i = 0; i < Sig::bursts(); i++) if (seen(Sig::burstMhz(i))) { const int x = (int)waveX(Sig::burstMhz(i)), y = frontY(x) - (int)((12 + hashf(Sig::burstMhz(i), 1) * 16) * z); S.disc(x, y, 3 * z, VY); S.r(x - z / 2, y - 2 * z, z, 4 * z, AM); }
        for (int i = 0; i < 3; i++) { const int ch = 1 + 5 * i; if (!seen(2407 + 5 * ch)) continue; const int x = (int)waveX(2407 + 5 * ch), y = (int)lroundf(O->bob[i] + sinf(s_t * 1.7f + i * 2) * 1.5f * z); if (S.off(y - 15 * z, 19 * z)) continue; snprintf(b, sizeof b, "%d", ch); const int w = Strip::tw(b, z); S.tri(x - 6 * z, y, x + 6 * z, y, x, y - 15 * z, ACC3[i]); S.r(x - 7 * z, y, 14 * z, 3 * z, WH); S.r(x - w / 2 - z, y - 10 * z, w + z, 9 * z, BLK); S.tc(b, x, y - 9 * z, z, WH); }
        if (verdict().kind == Kind::STEADY && seen(verdict().mhz)) for (int i = 0; i < 3; i++) { const float o = i * 2.1f + s_t * 1.4f; const int x = (int)(waveX(verdict().mhz) + sinf(o) * 20 * z), y = frontY(x) + 2 * z, d = cosf(o) > 0 ? z : -z; S.tri(x - 6 * d, y, x + 5 * d, y, x + 3 * d, y - 11 * z, rgb(90, 100, 130)); S.r(x - 9 * z, y, 18 * z, z, WH); }
        const float sc = O->wd ? .95f : z > 1 ? 1.7f : O->tall ? .95f : .9f; const int x = clampv((int)lroundf(rideX), 32 * z, W - 32 * z); int y = yb - (int)lroundf(was(u.hy) * O->amp / 100); if (y < y0 + (int)(77 * sc) - 4 * z) y = y0 + (int)(77 * sc) - 4 * z;
        squach(x, y, sc, u.air > 3 ? Squachy::VisitPose::CHEER : Squachy::VisitPose::CROUCH);
        for (int j = -2; j <= 2; j++) { const int q = (30 - abs(j) * 5) * z; S.r(x - q, y + j * z, q * 2, z, j == 0 ? VY : VP); }
        if (u.air < 3) for (int i = 0; i < 14; i++) { const float p = part(s_t * 1.4f + i * .43f); S.r(x - 32 * z - (int)(p * 28 * z), y - (int)(sinf(p * 3.14f) * hashf(i, 3) * 17 * z), 2 * z, 2 * z, i & 1 ? WH : CY); }
        if (!S.off(y0 + 3 * z, 8 * z)) { snprintf(b, sizeof b, "SCORE %lu", (unsigned long)u.score); S.t(b, 4 * z, y0 + 3 * z, z, VY); snprintf(b, sizeof b, "BIGGEST AIR %d FT", (int)(u.best * .6f + .5f)); S.tr(b, W - 4 * z, y0 + 3 * z, z, CY); }
    }
    head("SURF REPORT");
    // the report
    if (S.off(y1 - O->ft, O->ft)) return;
    const Verdict& v = verdict(); const char* a = K->say.a; char line[48]; uint16_t c = K->say.c;
    switch (v.kind) {
        case Kind::STEADY:  snprintf(line, sizeof line, "A shark. It never sleeps. It films."); break;
        case Kind::FLOODED: snprintf(line, sizeof line, "Everyone out of the water."); break;
        case Kind::QUIET:   snprintf(line, sizeof line, "Flat. Glass. Bring a book."); break;
        case Kind::BUSY:    snprintf(line, sizeof line, "Clean sets on %u. Locals unfriendly.", v.busyCh); break;
        default:            snprintf(line, sizeof line, "%s", K->say.b); break;
    }
    if (V.mark >= 0) { snprintf(b, sizeof b, "%d MHz  CH %d", (int)(V.mark + .5f), clampv(((int)V.mark - 2407 + 2) / 5, 1, 13)); a = b; snprintf(line, sizeof line, "In use %d%% of the time", busyAt(V.mark, 2)); c = WH; }
    const int q = Strip::fits(a, W - 6, O->wd ? 3 : 2 * z, z); S.tc(a, W / 2, y1 - (O->wd ? 46 : 29 * z), q, c); S.tc(line, W / 2, y1 - 11 * z, Strip::fits(line, W - 6, z, 1), VB);
}
static void waveTap(int x, int y) {
    if (y < O->yt) { V.swing = true; return; }                     // the sky puts it all back
    if (y >= O->yb) { V.mark = -1; return; }
    const float u = 1 - powf(1 - clampv((float)(O->yb - y) / (O->yb - O->yt), 0.f, 1.f), 1 / 1.8f); const int k = clampv((int)(u * waveDeep() + 1.5f - O->fr), 1, waveDeep());
    O->ride = (int)(s_n / 3) - O->ago - k;                         // follow this one instead
    (void)x;
}
