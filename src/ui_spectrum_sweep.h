// BUG SWEEP: one signal at a time, as an instrument. How strong it is, which
// way that is going as you walk, what is on the air that was not here before,
// and where it was strongest. No mascot and no jokes in here on purpose. Part
// of ui_spectrum.cpp.
constexpr uint16_t Z_BG = rgb(9, 12, 15), Z_S1 = rgb(19, 25, 30), Z_S2 = rgb(35, 44, 52), Z_LN = rgb(60, 72, 82), Z_MU = rgb(146, 160, 172), Z_TX = rgb(234, 242, 247),
                   Z_LO = rgb(74, 170, 226), Z_MD = rgb(255, 178, 48), Z_HI = rgb(255, 76, 62), Z_OK = rgb(92, 214, 136), Z_WAS = rgb(84, 98, 110);
constexpr int DB2 = 120;                       // the meter's full scale, half dB
static uint16_t lvl(int v) {                   // v: half dB
    const int f = v * 100 / DB2;
    return f < 45 ? mixc(Z_LO, Z_MD, clampv((f - 20) * 32 / 25, 0, 32)) : mixc(Z_MD, Z_HI, clampv((f - 50) * 32 / 25, 0, 32));
}
static const char* const PLACE[] = { "DOOR", "WINDOW", "BED", "DESK", "CLOCK", "VENT", "TV", "OTHER" };
struct Box { int16_t x, y, w, h; bool has(int X, int Y) const { return w > 0 && X >= x && X < x + w && Y >= y && Y < y + h; } };
struct SweepState {
    // kept
    uint16_t aim, trk;             // the one picked; the one the history below is of (or the marker)
    uint8_t  past[120]; int pastN; uint32_t pastAt;      // its strength, a quarter second apart, the newest first
    uint8_t  pt[8]; uint16_t ptOf; // PLACES: how strong it was in each, 0 for none; and which signal
    int      tab; float slide; uint32_t opened;
    // this frame
    bool live, mk, wait; int n, news, order[Sig::MAX], db, delta, peak, peakAt, logv; Sig::Sig s;
    float mhz; uint16_t key; char what[20], why[28];
    Box tabs[3], rows[8], sheet[8], learn, clear, chart, meter; uint16_t rowKey[8]; int nrows;
};
static SweepState* W3 = nullptr;

// ---- the place it was taught ----
constexpr uint8_t PLACE_MAGIC = 0xB5;
static bool taught() { return K->place.magic == PLACE_MAGIC; }
SMALL static void placeLoad() {
    Preferences p; memset(&K->place, 0, sizeof K->place);
    if (p.begin(NVS_NS, true)) { if (p.getBytesLength("place") == sizeof K->place) p.getBytes("place", &K->place, sizeof K->place); p.end(); }
    if (K->place.n > Sig::MAX * 2) K->place.magic = 0;
}
SMALL static void placeLearn() {
    if (taught()) K->place.magic = 0;
    else {
        K->place.magic = PLACE_MAGIC; K->place.n = 0;
        for (int i = 0; i < Sig::count(); i++) K->place.key[K->place.n++] = Sig::key(Sig::at(i));
        memcpy(K->place.base, ridgeRow(0), RC);
    }
    Preferences p; if (p.begin(NVS_NS, false)) { if (taught()) p.putBytes("place", &K->place, sizeof K->place); else p.remove("place"); p.end(); }
    W3->aim = 0;
}
// New since it was taught; or, untaught, not something every house has.
static bool isNew(const Sig::Sig& s) {
    if (!taught()) return Sig::odd(s);
    const uint16_t k = Sig::key(s);
    for (int i = 0; i < K->place.n; i++) if (Sig::same(K->place.key[i], k)) return false;
    return true;
}
static int bandAt(float mhz) {                  // half dB, the strongest within a megahertz
    const int m = (int)((mhz - 2402) * 6.4f); int v = 0;
    for (int b = m - 6; b <= m + 6; b++) if (b >= 0 && b < BINS && K->sm[b] >> 8 > v) v = K->sm[b] >> 8;
    return v > DB2 ? DB2 : v;
}
// Who is on the meter: the marker, the one picked, or the first that is new.
static void sweepAim() {
    W3->n = Sig::count(); W3->news = 0; W3->mk = V.mark >= 0; W3->live = W3->mk; W3->mhz = V.mark; int k = 0;
    for (int i = 0; i < W3->n; i++) if (isNew(Sig::at(i))) { W3->order[k++] = i; W3->news++; }
    for (int i = 0; i < W3->n; i++) if (!isNew(Sig::at(i))) W3->order[k++] = i;
    W3->key = (uint16_t)(0x8000 | (int)(V.mark * 4));
    if (W3->mk) return;
    int at = W3->aim ? Sig::find(W3->aim) : -1;
    for (int i = 0; i < W3->news && at < 0; i++) if (Sig::at(W3->order[i]).half) at = W3->order[i];
    if (at < 0) { W3->key = 0; return; }
    W3->live = true; W3->s = Sig::at(at); W3->mhz = W3->s.mhz; W3->key = Sig::key(W3->s);
}
static void sweepRow(uint32_t now) {            // every sweep, whatever is on the glass
    sweepAim();
    if (W3->key != W3->trk) { W3->trk = W3->key; W3->pastN = 0; }
    if (!W3->live || now - W3->pastAt < 250) return;
    W3->pastAt = now; memmove(W3->past + 1, W3->past, sizeof W3->past - 1);
    W3->past[0] = (uint8_t)bandAt(W3->mhz); if (W3->pastN < 120) W3->pastN++;
}

static void sweepPrep() {
    sweepAim();
    if (!W3->opened) W3->opened = s_now | 1;
    W3->wait = verdict().kind == Kind::LISTENING || s_now < 15000;      // a thing that never stops takes ten seconds to be sure of
    W3->db = W3->live ? bandAt(W3->mhz) : 0; s_acc = W3->live ? lvl(W3->db) : Z_OK;
    W3->peak = W3->db; W3->peakAt = 0;
    for (int i = 0; i < W3->pastN; i++) if (W3->past[i] > W3->peak) { W3->peak = W3->past[i]; W3->peakAt = i; }
    auto avg = [](int a) { int q = 0; for (int i = a; i < a + 5; i++) q += W3->past[i]; return q; };
    W3->delta = W3->pastN > 16 ? (avg(0) - avg(11)) / 5 : 0;             // half dB, over three seconds
    const Sig::Sig& s = W3->s;
    if (W3->mk) { snprintf(W3->what, sizeof W3->what, V.span < 40 ? "%.1f MHz" : "%.0f MHz", V.mark); snprintf(W3->why, sizeof W3->why, "MARKER, CH %d", clampv(((int)V.mark - 2407 + 2) / 5, 1, 13)); }
    else if (W3->live) {
        if (s.kind == SK::JAMMER) { strcpy(W3->what, "THE WHOLE BAND"); strcpy(W3->why, "EVERY CHANNEL, NON-STOP"); }
        else { snprintf(W3->what, sizeof W3->what, "%u MHz", s.mhz); if (s.kind == SK::MICROWAVE) strcpy(W3->why, "PULSES AND DRIFTS"); else snprintf(W3->why, sizeof W3->why, s.kind == SK::CAMERA ? "NON-STOP, %u MHz WIDE" : "%u MHz WIDE", s.half * 2); }
    }
    const int tab = W3->tab < 0 ? (W3->live ? 0 : 1) : W3->tab;
    W3->slide += (tab - W3->slide) * .35f; if (fabsf(tab - W3->slide) < .02f) W3->slide = tab;
    // The two traces of SIGNALS: before, and now.
    const int W = S.W, z = zOf(W); const bool wd = z == 2 && W > S.H; const int w0 = (wd ? W - 12 * z - 96 * z - 5 * z : W - 12 * z) - 12 * z;
    columns(K->smv, BINS, K->a, w0); soften(K->a, K->c, w0, z); soften(K->a, K->c, w0, z);
    columns(taught() ? K->place.base : K->usual, RC, K->b, w0); soften(K->b, K->c, w0, z);
}

// ---- drawing ----
SMALL static int badge(const char* s, int x, int y, int z, uint16_t c, bool solid) {
    const int w = Strip::tw(s, z) + 7 * z; S.rr(x, y, w, 11 * z, 3 * z, solid ? c : mixc(Z_BG, c, 8)); S.t(s, x + 4 * z, y + 2 * z, z, solid ? Z_BG : c); return w;
}
// Seven bars with cut ends, sharp at any size. The unlit ones stay faintly there.
SMALL static void digit(int on, int x, int y, int w, int h, int t, uint16_t c, uint16_t gh) {
    if (S.off(y, h)) return;
    const int g = t > 4 ? 1 : 0, m = y + (h - t) / 2;
    auto H = [&](int Y, uint16_t q, char cut) { for (int j = 0; j < t; j++) { const int i = (cut == 'm' ? abs(2 * j + 1 - t) / 2 + 1 : cut == 't' ? j : t - 1 - j) + g; S.r(x + i, Y + j, w - 2 * i, 1, q); } };
    auto Vt = [&](int X, int Y, int E, uint16_t q, bool left, bool top) {
        for (int j = Y; j < E; j++) { const int i = top ? j - Y : E - 1 - j, e = top ? E - 1 - j : j - Y, n = i + 1 < t ? i + 1 : t, o = 2 * e + 2 < t ? 2 * e + 2 : t, l = n < o ? n : o; S.r(left ? X : X + t - l, j, l, 1, q); }
    };
    auto k = [&](int i) { return on >> i & 1 ? c : gh; };
    const int mid = m + t / 2, lo = mid + g + (t & 1);
    H(y, k(0), 't'); H(m, k(3), 'm'); H(y + h - t, k(6), 'b');
    Vt(x, y + g, mid - g + 1, k(1), true, true); Vt(x + w - t, y + g, mid - g + 1, k(2), false, true); Vt(x, lo, y + h - g, k(4), true, false); Vt(x + w - t, lo, y + h - g, k(5), false, false);
}
static int number(int n, int x, int y, int h, uint16_t c, uint16_t gh) {
    static const uint8_t SEG[] = { 119, 36, 93, 109, 46, 107, 123, 37, 127, 111 };
    const int w = h * 56 / 100, t = h * 13 / 100 < 2 ? 2 : (h * 13 + 50) / 100, gap = t * 9 / 10; n = clampv(n, 0, 99);
    digit(n > 9 ? SEG[n / 10] : 0, x, y, w, h, t, c, gh); digit(SEG[n % 10], x + w + gap, y, w, h, t, c, gh);
    return w * 2 + gap;
}
SMALL static void arrow(int x, int y, int z, int d, uint16_t c) {
    if (d > 3) S.tri(x, y + 6 * z, x + 7 * z, y + 6 * z, x + 7 * z / 2, y, c); else if (d < -3) S.tri(x, y + z, x + 7 * z, y + z, x + 7 * z / 2, y + 7 * z, c); else S.r(x, y + 3 * z, 7 * z, 2 * z, c);
}
// Words into a column `n` letters wide; how many lines, and drawn when y says where.
SMALL static int wrapped(const char* s, int n, int x, int y, int z, uint16_t c, int most = 9) {
    int lines = 0; char b[44]; if (n > 43) n = 43;
    while (*s && lines < most) {
        int k = (int)strlen(s); if (k > n) { k = n; while (k > 0 && s[k] != ' ') k--; if (!k) k = n; }
        memcpy(b, s, k); b[k] = 0; if (y >= 0) S.t(b, x, y + lines * 10 * z, z, c);
        lines++; s += k; while (*s == ' ') s++;
    }
    return lines;
}
SMALL static void sweepSheet(int z, int y1, int m, bool wd, bool tall) {
    if (!V.sheet) return;
    const int W = S.W, w0 = (tall ? 216 : wd ? 220 : 270) * z, w = w0 < W - 2 * m ? w0 : W - 2 * m, h = (wd ? 112 : 136) * z, x = (W - w) / 2, Y = (y1 - h) / 2, cw = (w - 20 * z) / 2, rh = (h - 22 * z) / 4; char b[16];
    S.a(0, 0, W, y1, Z_BG, 24); S.rr(x, Y, w, h, 5 * z, Z_S2); S.t("WHERE ARE YOU?", x + 8 * z, Y + 7 * z, z, Z_TX);
    if (W3->logv < 0) strcpy(b, "NO SIGNAL"); else snprintf(b, sizeof b, "%d dB", W3->logv / 2);
    S.tr(b, x + w - 8 * z, Y + 7 * z, z, W3->logv < 0 ? Z_MU : lvl(W3->logv));
    for (int i = 0; i < 8; i++) {
        const int X = x + 8 * z + (i % 2) * (cw + 4 * z), yy = Y + 20 * z + (i / 2) * rh; W3->sheet[i] = { (int16_t)X, (int16_t)yy, (int16_t)cw, (int16_t)(rh - 4 * z) };
        S.rr(X, yy, cw, rh - 4 * z, 3 * z, Z_BG); S.tc(PLACE[i], X + cw / 2, yy + (rh - 12 * z) / 2, z, Z_TX);
    }
}
static void sweepPaint() {
    const int W = S.W, H = S.H, z = zOf(W), m = 6 * z, g = 5 * z, y1 = H - barH(); const bool tall = H > W, wd = z == 2 && !tall, live = W3->live; const int hd = (wd ? 14 : 18) * z, db = W3->db, d = W3->delta; const uint16_t c = s_acc; char b[48];
    S.r(0, S.y0, W, S.y1 - S.y0, Z_BG);
    // the header
    if (!S.off(0, hd)) {
        const int cy = (hd - 11 * z) / 2 + z; S.t("BUG SWEEP", m, (hd - 8 * z) / 2 + z, z, Z_TX);
        if (W3->news) snprintf(b, sizeof b, taught() ? "%d NEW" : "%d ODD", W3->news); else strcpy(b, W3->wait ? "WAIT" : "CLEAR");
        const int w = badge(b, W - m - Strip::tw(b, z) - 7 * z, cy, z, W3->news ? Z_HI : W3->wait ? Z_MU : Z_OK, W3->news > 0); const char* q = V.hold ? "HOLDING" : "DETECTION OFF";
        badge(q, W - m - w - 4 * z - Strip::tw(q, z) - 7 * z, cy, z, Z_MD, false);
    }
    const char* tw = d > 3 ? "STRONGER" : d < -3 ? "WEAKER" : "STEADY"; const uint16_t tc = d > 3 ? Z_HI : d < -3 ? Z_LO : Z_MU; char dt[24]; snprintf(dt, sizeof dt, "%c%d dB IN 3s", d < -1 ? '-' : '+', abs(d) / 2);
    // the meter
    const int X = m, Y = hd + z, cw = wd ? 96 * z : W - 2 * m, ch = wd ? y1 - Y - g : (tall ? H >= 400 ? 128 : 88 : 72) * z; W3->meter = { (int16_t)X, (int16_t)Y, (int16_t)cw, (int16_t)ch };
    const int ix = X + 6 * z, iw = cw - 12 * z, mhh = (cw * 5 < ch * 12 ? 9 : 8) * z, my = Y + ch - 13 * z - mhh; const bool narrow = cw * 5 < ch * 12; const int ty = Y + (narrow ? 6 : 5) * z;
    if (!S.off(Y, ch) && !S.miss(X, cw)) {
        S.rr(X, Y, cw, ch, 4 * z, Z_S1);
        if (live && db * 100 > 72 * DB2) { const int k = (int)(16 + 16 * sinf(s_t * 7)); S.a(X, Y + 5 * z, 2 * z, ch - 10 * z, Z_HI, k); S.a(X + cw - 2 * z, Y + 5 * z, 2 * z, ch - 10 * z, Z_HI, k); }
        if (!live) {
            const char* A = W3->wait ? "Listening. Give it fifteen seconds." : taught() ? "All of it was here before." : "No jammer, no non-stop camera."; const char* B = wd ? "Won't spot WiFi or SD-card cameras." : "A WiFi camera looks like any WiFi. One that records to a card is silent.";
            const char* t1 = W3->wait ? "LISTENING" : "NOTHING"; const char* t2 = W3->wait ? "" : taught() ? "NEW" : "ODD"; const int n = iw / (6 * z); const bool two = *t2 && Strip::tw("NOTHING NEW", 2 * z) > iw; const int q = 2 * z <= iw / 54 || two ? 2 * z : Strip::fits("LISTENING", iw, 2 * z, z);
            const int la = wrapped(A, n, 0, -1, z, 0), lb = wrapped(B, n, 0, -1, z, 0), hh = (two ? 2 : 1) * 19 * z + (la + lb) * 10 * z + 8 * z; int yy = Y + (ch - hh) / 2; if (yy < Y + 4 * z) yy = Y + 4 * z;
            const uint16_t tcx = W3->wait ? Z_MU : Z_OK; S.t(t1, ix, yy, q, tcx); if (*t2) { if (two) { yy += 19 * z; S.t(t2, ix, yy, q, tcx); } else S.t(t2, ix + Strip::tw(t1, q) + 6 * q, yy, q, tcx); }
            yy += 8 * q + 6 * z; wrapped(A, n, ix, yy, z, Z_TX); yy += la * 10 * z + 3 * z; wrapped(B, n, ix, yy, z, Z_MU, (Y + ch - yy) / (10 * z));
        } else {
            const uint16_t gh = mixc(Z_S1, Z_S2, 13);
            if (narrow) {
                const int wz = Strip::fits(W3->what, iw, 2 * z, z); S.t(W3->what, ix, ty, wz, Z_TX); const int ln = wrapped(W3->why, iw / (6 * z), ix, ty + 8 * wz + 3 * z, z, Z_MU, wd ? 2 : 1); (void)ln;
                const int top = ty + 8 * wz + (wd ? 23 : 15) * z, room = my - 6 * z - top; const bool below = tall || !(iw > 180 * z || (iw > 130 * z && room < 70 * z)); int dh = below ? room - 15 * z : room; if (dh > iw * 62 / 100) dh = iw * 62 / 100;
                const int nw = number(db / 2, ix, top, dh, c, gh); S.t("dB", ix + nw + 4 * z, top + dh - 8 * z, z, Z_MU);
                const int tx = below ? ix : ix + nw + 22 * z, yy = below ? top + dh + 6 * z : top + dh / 2 - 8 * z, q = below ? z : Strip::fits(tw, ix + iw - tx - 12 * z, 2 * z, z);
                arrow(tx, yy, q, d, tc); S.t(tw, tx + 10 * q, yy, q, tc);
                if (!below) S.t(dt, tx, yy + 8 * q + 3 * z, z, Z_MU); else if (Strip::tw(tw, z) + Strip::tw(dt, z) + 16 * z <= iw) S.t(dt, tx + Strip::tw(tw, z) + 16 * z, yy, z, Z_MU);
            } else {
                const int dh = my - ty - 6 * z, nw = number(db / 2, ix, ty, dh, c, gh); S.t("dB", ix + nw + 4 * z, ty + dh - 8 * z, z, Z_MU);
                const int tx = ix + nw + 24 * z, rw = ix + iw - tx, q = Strip::fits(W3->what, rw, 2 * z, z), yy = ty + dh - 8 * z; S.t(W3->what, tx, ty, q, Z_TX); wrapped(W3->why, rw / (6 * z), tx, ty + 8 * q + 2 * z, z, Z_MU, 1);
                arrow(tx, yy, z, d, tc); S.t(tw, tx + 11 * z, yy, z, tc); const int qx = tx + Strip::tw(tw, z) + 17 * z; if (qx + Strip::tw(dt, z) <= ix + iw) S.t(dt, qx, yy, z, Z_MU);
            }
            // the level, and the most it has been
            const int n = iw / (z == 2 ? 14 : 7) > 16 ? iw / (z == 2 ? 14 : 7) : 16, pk = clampv(W3->peak * n / DB2, 0, n - 1);
            for (int i = 0; i < n; i++) { const int x = ix + i * iw / n, w = ix + (i + 1) * iw / n - x - z, v = (2 * i + 1) * DB2 / (2 * n); S.r(x, my, w, mhh, v <= db ? lvl(v) : Z_S2); if (i == pk) S.r(x, my - 2 * z, w, mhh + 4 * z, Z_TX); }
            for (int q = 0; q <= 6; q += iw < 120 * z ? 2 : 1) { snprintf(b, sizeof b, "%d", q * 10); const int w = Strip::tw(b, z); S.t(b, clampv(ix + q * iw / 6 - w / 2, ix, ix + iw - w + z), my + mhh + 4 * z, z, Z_MU); }
        }
    }
    // the panel beside it or under it
    const int px = wd ? X + cw + g : m, py = wd ? Y : Y + ch + g, pw = W - m - px, ph = y1 - g - py, th = 13 * z, tab = W3->tab < 0 ? (live ? 0 : 1) : W3->tab;
    static const char* const TB3[] = { "LEVEL", "SIGNALS", "PLACES" }; static const uint8_t TW[] = { 0, 8, 18, 27 };       // widths by word length
    S.rr(px, py, pw, ph, 4 * z, Z_S1); S.rr(px + 3 * z, py + 3 * z, pw - 6 * z, th, 3 * z, Z_BG);
    auto tx3 = [&](float f) { const int i = clampv((int)f, 0, 2); return px + 3 * z + (int)((TW[i] + (TW[i + 1] - TW[i]) * (f - i)) * (pw - 6 * z) / 27); };
    S.rr(tx3(W3->slide), py + 3 * z, tx3(W3->slide + 1) - tx3(W3->slide), th, 3 * z, Z_S2);
    for (int i = 0; i < 3; i++) { const int a = tx3(i), e = tx3(i + 1); S.tc(TB3[i], (a + e) / 2 + z / 2, py + 6 * z, z, i == tab ? Z_TX : Z_MU); W3->tabs[i] = { (int16_t)a, (int16_t)py, (int16_t)(e - a), (int16_t)(th + 5 * z) }; }
    const int cy0 = py + th + 7 * z, x0 = px + 6 * z, w0 = pw - 12 * z, h0 = py + ph - 4 * z - cy0; W3->nrows = 0; W3->learn.w = W3->clear.w = W3->chart.w = 0;
    if (tab == 0) {                             // thirty seconds of it
        const int cx = x0 + 14 * z, cwid = w0 - 14 * z, h = h0 - 10 * z, yb = cy0 + h; auto yo = [&](int v) { return yb - clampv(v, 0, DB2) * (h - z) / DB2; };
        for (int v = 0; v <= 60; v += 20) { S.r(cx, yo(v * 2), cwid, 1, v ? mixc(Z_S1, Z_LN, 22) : Z_LN); snprintf(b, sizeof b, "%d", v); S.t(b, x0, clampv(yo(v * 2) - 4 * z, cy0, yb - 8 * z), z, Z_MU); }
        S.t("30s AGO", cx, yb + 3 * z, z, Z_MU); S.tr("NOW", cx + cwid + z, yb + 3 * z, z, Z_TX);
        if (!live) S.tc("NO SIGNAL TO FOLLOW", cx + cwid / 2, cy0 + h / 2 - 4 * z, z, Z_MU);
        else if (!S.off(cy0, h + z)) {
            int prev = -1;
            for (int i = S.x0 > cx ? S.x0 - cx - 1 : 0; i < cwid && cx + i < S.x1; i++) {      // (from one before, to join on to)
                const int q = (cwid - 1 - i) * 119 * 16 / (cwid - 1), k = q >> 4, fr = q & 15; if (k >= W3->pastN) continue;
                const int u = W3->past[k], v2 = W3->past[k + 1 < W3->pastN ? k + 1 : k], t = yo(u + (v2 - u) * fr / 16), tall1 = yb - t > 1 ? yb - t : 1;
                for (int y = t > S.y0 ? t : S.y0; y < yb && y < S.y1; y++) S.dot(cx + i, y, lvl((yb - y) * DB2 / h), 4 + 13 * (yb - y) / tall1);
                const int a = prev < 0 ? t : prev < t ? prev : t, e = prev > t ? prev : t; S.r(cx + i, a - z / 2, 1, e - a + (z == 2 ? 3 : 2), lvl((yb - t) * DB2 / h)); prev = t;
            }
            if (W3->pastN > 2) {
                const int x = cx + (119 - W3->peakAt) * cwid / 119, y = yo(W3->peak), ago = (W3->peakAt + 2) / 4; for (int j = y; j < yb; j += 4 * z) S.r(x, j, 1, 2 * z, Z_TX); S.disc(x, y, 5 * z / 2, Z_TX);
                if (ago) snprintf(b, sizeof b, "PEAK %d dB, %ds AGO", W3->peak / 2, ago); else snprintf(b, sizeof b, "PEAK %d dB, NOW", W3->peak / 2);
                const int w = Strip::tw(b, z) + 7 * z; if (w < cwid) badge(b, clampv(x - w / 2, cx, cx + cwid - w), y - 15 * z < cy0 ? (y + 6 * z < yb - 12 * z ? y + 6 * z : yb - 12 * z) : y - 15 * z, z, Z_TX, false);
            }
        }
    } else if (tab == 1) {                      // before and now, and who that is
        const int kh = 14 * z, rh = 11 * z, want = clampv(W3->n, 1, tall ? 7 : 4), h = clampv(h0 - kh - 10 * z - want * rh - 5 * z, 18 * z, 90 * z), yb = cy0 + h; W3->chart = { (int16_t)x0, (int16_t)cy0, (int16_t)w0, (int16_t)(h + 9 * z) };
        if (!S.off(cy0, h + z)) for (int i = S.x0 > x0 ? S.x0 - x0 : 0; i < w0 && x0 + i < S.x1; i++) { const int o = K->b[i] * 112 / 100, a = (o > 100 ? 100 : o) * h / 100, v = K->a[i] * h / 100; const bool over = W3->news && K->a[i] - o > 13; S.r(x0 + i, yb - a, 1, a, Z_WAS); if (over) S.r(x0 + i, yb - v, 1, v - a, Z_HI); S.r(x0 + i, yb - v, 1, z, over ? Z_TX : Z_MU); }
        S.r(x0, yb, w0, 1, Z_LN);
        if (V.span < 30) for (int q = 0; q < 3; q++) { const int f = 12 + 38 * q; snprintf(b, sizeof b, "%d", (int)(V.lo + V.span * f / 100 + .5f)); S.tc(b, x0 + w0 * f / 100, yb + 2 * z, z, Z_MU); }
        else for (int q = 1; q <= 11; q += 5) if (seen(2407 + 5 * q)) { snprintf(b, sizeof b, "%d", q); S.tc(b, x0 + (int)bx(2407 + 5 * q, w0), yb + 2 * z, z, Z_MU); }
        if (W3->mk && seen(V.mark)) S.r(x0 + (int)bx(V.mark, w0), cy0, z, h, Z_TX);
        if (w0 > 150 * z) { S.r(x0, cy0 + z, 6 * z, 6 * z, Z_WAS); S.t(taught() ? "BEFORE" : "USUAL", x0 + 9 * z, cy0, z, Z_MU); }
        int y = yb + 12 * z; const int vis = clampv((cy0 + h0 - kh - y) / rh, 1, 8); if (!W3->n) S.t("Nothing on the air.", x0, y + 2 * z, z, Z_MU);
        for (int i = 0; i < vis && i < W3->n; i++, y += rh) {
            const Sig::Sig& q = Sig::at(W3->order[i]); const bool nw = i < W3->news, sel = live && !W3->mk && Sig::key(q) == W3->key, sm = w0 < 130 * z, one = w0 >= 186 * z; W3->rowKey[i] = q.half ? Sig::key(q) : 0; W3->rows[W3->nrows++] = { (int16_t)x0, (int16_t)(y - z), (int16_t)w0, (int16_t)rh };
            if (sel) S.rr(x0 - 3 * z, y - z, w0 + 6 * z, rh, 2 * z, Z_S2);
            S.r(x0, y + z, 3 * z, 6 * z, nw ? Z_HI : Z_WAS); S.tr(nw ? taught() ? "NEW" : "ODD" : sm ? "" : taught() ? "KNOWN" : "USUAL", x0 + w0 + z, y + z, z, nw ? Z_HI : Z_MU);
            if (one) { if (!q.half) strcpy(b, "HOPS"); else if (q.kind == SK::JAMMER) strcpy(b, "ALL"); else snprintf(b, sizeof b, "%u MHz", q.mhz); S.tr(b, x0 + w0 - 37 * z, y + z, z, nw ? Z_TX : Z_MU); }
            char nm[24]; Sig::name(q, nm, sizeof nm); snprintf(b, sizeof b, "%.*s", clampv((w0 - (one ? 94 : sm ? nw ? 27 : 8 : 44) * z) / (6 * z), 0, 23), nm); S.t(b, x0 + 7 * z, y + z, z, nw || sel ? Z_TX : Z_MU);
        }
        const int ky = py + ph - kh - 3 * z; S.rr(x0, ky, w0, kh, 3 * z, Z_S2); S.tc(taught() ? "FORGET THIS PLACE" : "LEARN THIS PLACE", x0 + w0 / 2, ky + 3 * z, z, Z_TX); W3->learn = { (int16_t)x0, (int16_t)(ky - 3 * z), (int16_t)w0, (int16_t)(kh + 6 * z) };
    } else {                                    // where it was strongest
        int o[8], n = 0; for (int i = 0; i < 8; i++) if (W3->pt[i]) { int k = n++; while (k && W3->pt[o[k - 1]] < W3->pt[i]) { o[k] = o[k - 1]; k--; } o[k] = i; }
        if (!n) { S.tc("NO PLACES YET", x0 + w0 / 2, cy0 + h0 / 2 - 12 * z, z, Z_TX); S.tc(w0 >= 150 * z ? "Stand somewhere, press LOG." : "Press LOG.", x0 + w0 / 2, cy0 + h0 / 2 + z, z, Z_MU); }
        else {
            snprintf(b, sizeof b, "STRONGEST: %s", PLACE[o[0]]); S.t(b, x0, cy0 + z, z, Z_TX); if (w0 > Strip::tw(b, z) + 40 * z) S.tr("CLEAR", x0 + w0 + z, cy0 + z, z, Z_MU); W3->clear = { (int16_t)(x0 + w0 - 44 * z), (int16_t)(cy0 - 5 * z), (int16_t)(50 * z), (int16_t)(20 * z) };
            const int hl = 13 * z, most = tall ? 8 : 5; int rh = (h0 - hl) / (n < most ? n : most); if (rh > (tall ? 20 : 16) * z) rh = (tall ? 20 : 16) * z; if (rh < 9 * z) rh = 9 * z;
            for (int i = 0; i < n && (i + 1) * rh <= h0 - hl + z; i++) {
                const int v = W3->pt[o[i]], y = cy0 + hl + i * rh, barX = x0 + 42 * z, bw = w0 - 76 * z, B = rh - 4 * z < 9 * z ? rh - 4 * z : 9 * z, mid = y + (rh - 8 * z) / 2, fw = bw * v / DB2;
                S.t(PLACE[o[i]], x0, mid, z, i ? Z_MU : Z_TX); S.r(barX, y + (rh - B) / 2, bw, B, Z_S2); S.r(barX, y + (rh - B) / 2, fw < 2 * z ? 2 * z : fw, B, i ? mixc(Z_S2, lvl(v), 18) : lvl(v)); snprintf(b, sizeof b, "%d dB", v / 2); S.tr(b, x0 + w0 + z, mid, z, i ? Z_MU : Z_TX);
            }
        }
    }
    sweepSheet(z, y1, m, wd, tall);
}
static void sweepLog() { V.sheet = !V.sheet; W3->logv = W3->live ? bandAt(W3->mhz) : -1; }
SMALL static void sweepTap(int x, int y) {
    if (V.sheet) {
        for (int i = 0; i < 8; i++) if (W3->sheet[i].has(x, y) && W3->logv >= 0) {
            if (W3->ptOf != W3->key) { memset(W3->pt, 0, sizeof W3->pt); W3->ptOf = W3->key; }        // another signal: another list
            W3->pt[i] = (uint8_t)(W3->logv ? W3->logv : 1); W3->tab = 2;
        }
        V.sheet = false; return;
    }
    for (int i = 0; i < 3; i++) if (W3->tabs[i].has(x, y)) { W3->tab = i; return; }
    if (W3->learn.has(x, y)) { placeLearn(); return; }
    if (W3->clear.has(x, y)) { memset(W3->pt, 0, sizeof W3->pt); return; }
    for (int i = 0; i < W3->nrows; i++) if (W3->rows[i].has(x, y)) { if (W3->rowKey[i]) { W3->aim = W3->rowKey[i]; V.mark = -1; } return; }
    if (W3->chart.has(x, y)) { const float q = V.lo + (float)(x - W3->chart.x) / W3->chart.w * V.span; V.mark = V.mark >= 0 && fabsf(q - V.mark) < V.span * .05f ? -1 : q; return; }
    if (W3->meter.has(x, y)) W3->pastN = 0;       // the peak and the graph start again
}
