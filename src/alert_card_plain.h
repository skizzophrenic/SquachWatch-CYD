// SquachWatch-CYD -- the alert card with no window round it, and Squachy's entrance.
//
// The TRAIL style, and every panel too small or too narrow for a window.
// Included by alert_skin.cpp after its buttons.
static const char* clockStr() { static char b[12]; Clock::formatTime(b, sizeof b, false); Clock::stampAsSet(b, sizeof b); return b; }
// Squachy brings it: up close for most of a second, the name over him; then a wipe in its color opens on the card.
// Drawn after the card and before the buttons, which are live the whole time.
static const uint32_t WIPE_MS = 130, LEAVE_MS = 240;
static uint32_t s_enterNow = 0;
static void entrance(SC& s, const Card& c, int H) {
    const uint32_t age = s_enterAge, now = s_enterNow; if (age >= ENTER_MS + LEAVE_MS) return;
    TFT_eSPI& t = s.t; const int w = t.width(), h = t.height(); K k = KD(); k.bg = P.night; const Q q = qOf(c, k);
    if (age >= ENTER_MS) { const float e = easeT(age - ENTER_MS, LEAVE_MS); t.fillRect(0, 0, w, (int)(H * (1 - e)), q.tone); return; }
    const bool tail = c.verdict == Verdict::FOLLOWING, gold = kindOf(c.type).tone == 1 && !tail;   // gold over deep blue goes green
    const uint16_t dk = gold ? P.night : P.deep, c0 = mix565(dk, q.tone, gold ? 0.11f : 0.16f), c1 = mix565(dk, q.tone, gold ? 0.40f : 0.34f); t.fillRect(0, 0, w, H, c0);
    const float cx = w / 2.0f, cy = H * 0.62f, R = w + H, a0 = age / 2600.0f;
    for (int i = 0; i < 9; i++) { const float a = a0 + i * 6.28318f / 9; t.fillTriangle((int)cx, (int)cy, (int)(cx + cosf(a) * R), (int)(cy + sinf(a) * R), (int)(cx + cosf(a + 0.35f) * R), (int)(cy + sinf(a + 0.35f) * R), c1); }
    const float in = easeT(age, 300), u = fminf(w / 240.0f, H / 200.0f), sc = (1.0f + 1.95f * in) * u; const int feet = H + (int)((6 + 64 * in) * u - 0.72f * (H - 200 * u) * in);   // a tall panel lifts him to fill it
    Squachy::setBobDamp(0.1f);
    Squachy::drawWaving(t, (int)cx, feet, now, sc, nullptr, false, 0, false, 34, false, false, false, age < 420 ? Squachy::VisitPose::STARTLED : tail || kindOf(c.type).tone >= 2 ? Squachy::VisitPose::HANDS_UP : Squachy::VisitPose::POINT);
    Squachy::setBobDamp(1.0f);
    const float sl = 1 + 0.9f * (1 - easeT(age, 170)); bigT(t, (int)cx, (int)(H * 0.045f), c.typeLabel, (int)(H * 0.17f * sl), w - 12, P.pale, 1, (int)fmaxf(2, 3 * u), P.deep);
    const float wp = age > ENTER_MS - WIPE_MS ? (float)(age - (ENTER_MS - WIPE_MS)) / WIPE_MS : 0;
    const int b0 = (int)(H * 0.15f), bh = b0 + (int)((H - b0) * wp * wp), by = H - bh; const uint16_t rk = luma(q.tone) > 110 ? P.night : P.pale;
    t.fillRect(0, H, w, h - H, P.night); t.fillRect(0, by, w, bh, q.tone); bigT(t, 10, H - b0 + b0 * 22 / 100, c.verdict == Verdict::FOLLOWING ? "FOLLOWING YOU" : c.verdictWord, b0 * 58 / 100, w * 56 / 100, rk); bigT(t, w - 10, H - b0 + b0 * 22 / 100, c.range, b0 * 58 / 100, w * 36 / 100, rk, 2);
}
static void plainBtn(SC& s, int i, int x, int y, int w, int h, const Card& c, const Q& q, bool main, int z) {
    const char* b = tw1(c.btn[i], z) > w - 2 && c.hot[i] ? c.hot[i] : c.btn[i];   // STOP WATCH is STOP where it will not fit
    TFT_eSPI& t = s.t; const bool sunk = c.sunk[i]; const uint16_t f = sunk ? q.text : main ? q.tone : q.slab, ink = sunk || main ? (luma(f) > 110 ? P.night : P.pale) : q.text;
    t.fillRect(x, y, w, h, f); t.drawRect(x, y, w, h, main ? q.text : mix565(q.slab, q.text, 0.45f));
    if (main || h >= 38) { const int cap = (int)fminf(h * 0.44f, 30); bigT(t, x + w / 2, y + (h - CardText::bigH(b, cap, w - 8)) / 2, b, cap, w - 8, ink, 1); }
    else tx1(t, x + (w - tw1(b, z)) / 2, y + h / 2 - 4 * z + 1, b, ink, z);
    s_btn[i].x = x; s_btn[i].y = y; s_btn[i].w = w; s_btn[i].h = h; s_btn[i].ok = true; Theme::hotButton(x, y, w, h, c.hot[i]);
}
static void plainCard(SC& s, const Card& c, const Clk& ck) {
    TFT_eSPI& t = s.t; const int w = t.width(), h = t.height(); const bool tall = h > w; K k = KD(); k.bg = P.night; const Q q = qOf(c, k);
    const float u = tall ? fminf(w / 240.0f, h / 320.0f) : fminf(w / 320.0f, h / 240.0f); const int z = u >= 1.8f ? 2 : 1;
    t.fillRect(0, 0, w, h, q.bg);
    const int hb = (int)fmaxf(16, (tall ? 30 : 27) * u), cap = hb * 62 / 100; t.fillRect(0, 0, w, hb, q.tone); t.fillRect(0, hb, w, (int)fmaxf(1, 2 * u), mix565(q.tone, P.night, 0.5f));
    const uint16_t ink = luma(q.tone) > 110 ? P.night : P.pale; const char* v = c.verdict == Verdict::FOLLOWING ? "FOLLOWING YOU" : !strcmp(c.verdictWord, "NEW") ? "NEW CATCH" : c.verdictWord;
    char more[16] = ""; if (c.queue) snprintf(more, sizeof more, "SKIP +%u", (unsigned)c.queue); int rx = w - 6 * z; const char* ck5 = clockStr();
    tx1(t, rx - tw1(ck5, z), hb / 2 - 4 * z + 1, ck5, ink, z); rx -= tw1(ck5, z) + 10 * z;
    if (more[0]) { const int cw = tw1(more, z) + 8 * z; t.fillRect(rx - cw, hb / 2 - 7 * z, cw, 14 * z, q.bg); tx1(t, rx - cw + 4 * z, hb / 2 - 4 * z + 1, more, q.text, z); s_queue.x = rx - cw - 4; s_queue.y = 0; s_queue.w = cw + 8; s_queue.h = hb; s_queue.ok = true; Theme::hotButton(s_queue.x, 0, s_queue.w, hb, "SKIP"); rx -= cw + 8 * z; }
    bigT(t, 7 * z, (hb - cap) / 2 + 1, v, cap, rx - 7 * z, ink);
    const int m = (int)(4 * u), gap = m;
    // Across, five in a row; upright, HUNT on a row of its own; on the sticks, two and then three.
    const bool slim = w < 200, two = slim || (tall && h >= 260);
    const int r2 = (int)fmaxf(20, 34 * u), r1 = (int)fmaxf(20, (two ? 38 : h < 200 ? 28 : 31) * u), by = h - m - r1 - (two ? r2 + gap : 0);
    if (!covered()) cardBody(s, c, 0, hb + (int)(2 * u), w, by - hb - (int)(2 * u), q, ck, true);
    entrance(s, c, by - 2);
    auto row = [&](int first, int n, int y, int bh, float wt) {   // wt: how much wider the first one is
        const float unit = (w - 2 * m - (n - 1) * gap) / (n - 1 + wt); float x = m;
        for (int i = 0; i < n; i++) { const float bw = i ? unit : unit * wt; plainBtn(s, first + i, (int)x, y, (int)(x + bw) - (int)x, bh, c, q, first + i == 0, z); x += bw + gap; }
    };
    if (!two) row(0, 5, by, r1, MAIN_W);
    else if (slim) { row(0, 2, by, r1, MAIN_W); row(2, 3, by + r1 + gap, r2, 1); }
    else { row(0, 1, by, r1, 1); row(1, 4, by + r1 + gap, r2, 1); }
    if (!c.picking) return;
    const int cols = slim ? 2 : 4, bh = (int)fmaxf(20, 36 * u), top = 16 * z, ph = top + (4 / cols) * (bh + gap), py = by - ph - 2, bw = (w - 2 * m - (cols - 1) * gap) / cols;
    t.fillRect(0, py, w, ph, q.bg); t.drawRect(0, py, w, ph, q.tone); tx1(t, m + 4, py + 5 * z, "QUIET THIS ONE FOR:", q.text, z);
    for (int i = 0; i < 4; i++) {
        const int x = m + (i % cols) * (bw + gap), y = py + top + (i / cols) * (bh + gap);
        t.fillRect(x, y, bw, bh, q.slab); t.drawRect(x, y, bw, bh, q.text); tx1(t, x + (bw - tw1(SNZ[i], z)) / 2, y + bh / 2 - 4 * z, SNZ[i], q.text, z);
        s_chip[i].x = x; s_chip[i].y = y; s_chip[i].w = bw; s_chip[i].h = bh; s_chip[i].ok = true;
    }
}

