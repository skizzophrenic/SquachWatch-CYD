// The counts on the home screen: each kind's own picture, a flip-clock number
// that can be read across a car, its name, and a bar for how close the nearest
// one is. Police first, with their lights on. Things you ignored last, quiet.
static uint16_t pmix(uint16_t c, uint16_t base, int pct) { return Theme::blend(c, base, (uint16_t)(256 - pct * 256 / 100)); }
static bool pillCop(DetectionType t) { return t == DetectionType::AXON || t == DetectionType::MINE; }
// TOP BOXES set to WORDS: no picture to say what it is, so the whole word where there is room.
static const char* pillWord(DetectionType t) {
    switch (t) {
        case DetectionType::META: return "GLASSES";    case DetectionType::SKIMMER: return "SKIMMER"; case DetectionType::RAVEN: return "RAVEN";
        case DetectionType::CAMERA: return "CAMERA";   case DetectionType::IBEACON: return "BEACON";  case DetectionType::HACKER: return "HACKER";
        case DetectionType::LORAWAN: return "LORAWAN"; default: return counterLabel(t);
    }
}
struct Pill { DetectionType ty; uint16_t n; bool lit, cop; int8_t near; int16_t w, name; bool bare; };
static int pillNum(TFT_eSPI& t, int x, int y, int k, bool tall, unsigned n, uint16_t c, bool draw) {
    char b[6]; snprintf(b, sizeof b, "%u", n); const int s = tall ? 2 * k : k, adv = 6 * s + (tall ? 0 : 1);
    if (draw) { t.setTextFont(1); t.setTextSize(s); t.setTextColor(c); for (int i = 0; b[i]; i++) for (int d = 0; d < 2; d++) { t.setCursor(x + i * adv + d, y); t.write(b[i]); } t.setTextSize(1); }
    return x + (int)strlen(b) * adv;
}
// One of them. Returns how wide it is; draws it unless told only to measure.
static int pillOne(TFT_eSPI& t, int x, int y, const Pill& p, int k, bool tall, bool mini, uint32_t age, uint32_t flip, uint32_t now, bool draw) {
    const int h = (tall ? 27 : 12) * k; const bool dim = !p.lit, plain = mini || p.bare, wd = Settings::pillWords();
    const uint16_t c = dim ? 0x6B6D : Theme::colorFor(p.ty); const char* nm = wd && !plain ? pillWord(p.ty) : wd || !(plain || dim) ? counterLabel(p.ty) : "";
    const int pic = wd ? (tall ? 2 : 3) * k : (tall ? 24 : 16) * k, x1 = x + pic + (tall ? 2 * k : 0), meter = dim ? 0 : 3 * k;
    const int nw = (int)strlen(nm) * 6 * k;
    int end;
    if (tall) end = x1 + std::max(nw, pillNum(t, 0, 0, k, true, p.n, 0, false));
    else end = pillNum(t, x1, 0, k, false, p.n, 0, false) + (nw ? 3 * k + nw : 0);
    const int w = end - x + 4 * k + meter;
    if (!draw) return w;
    // --- the ground
    const uint8_t look = Settings::buttonLook(); const bool looks = Theme::buttonLooksOn(), bright = looks && !dim && (look == Theme::LOOK_GLOSS || look == Theme::LOOK_KEYS);
    if (looks && !dim) Theme::drawLookButton(t, x, y, w, h, "", c, false, false);
    else { t.fillRoundRect(x, y, w, h, 3 * k, pmix(c, Theme::BG, dim ? 14 : 20)); t.drawRoundRect(x, y, w, h, 3 * k, pmix(c, Theme::BG, dim ? 45 : 85)); }
    const uint16_t ink = dim ? 0x9CD3 : Theme::WHITE, sub = dim ? 0x8410 : bright ? Theme::WHITE : pmix(Theme::WHITE, c, 35);
    if (p.cop && !dim) {                          // police: the lights are on, two swaps a second
        const bool s = (now / 500) & 1; const int lh = tall ? 3 * k : 2 * k;
        t.fillRect(x + 2 * k, y + 1, w / 2 - 2 * k, lh, s ? Theme::RED : pmix(Theme::RED, Theme::BG, 30)); t.fillRect(x + w / 2, y + 1, w - w / 2 - 2 * k, lh, s ? pmix(0x03BF, Theme::BG, 35) : 0x03BF);
        t.drawRoundRect(x, y, w, h, 3 * k, Theme::WHITE);
    }
    // --- the picture
    const int cy = y + h / 2 + (p.cop && !dim ? k : 0);
    if (!wd) { const int r = tall ? 10 * k : 5 * k; if (bright) t.fillRect(x + 2 * k, y + 2 * k, pic - k, h - (look == Theme::LOOK_KEYS ? 5 : 4) * k, pmix(c, Theme::BG, 15)); Theme::drawTypeIcon(t, p.ty, x + 1 + pic / 2, cy, r); }
    // --- the words
    auto word = [&](int wx, int wy) { t.setTextFont(1); t.setTextSize(k); if (bright) { t.setTextColor(Theme::BG); t.setCursor(wx + 1, wy + 1); t.print(nm); } t.setTextColor(sub); t.setCursor(wx, wy); t.print(nm); };
    const int ny = y + (h - 8 * k) / 2 + (k > 1 ? 1 : 0) + (p.cop && !dim ? k : 0);   // under the lights, like the picture
    if (tall) {
        const int dy = y + (nw ? 2 * k + (p.cop && !dim ? k : 0) : 13 * k / 2), ph = (nw ? 15 : 16) * k, dw = pillNum(t, 0, 0, k, true, p.n, 0, false) + k;
        const uint16_t plate = bright ? pmix(c, Theme::BG, 55) : Theme::BG;
        t.fillRect(x1 - k, dy - k, dw, ph, plate);          // with no name under it, the number takes the middle
        pillNum(t, x1, dy, k, true, flip < 110 ? p.n - 1 : p.n, ink, true);
        {                                                 // the clock radio: a leaf down the middle, and it flips over when it changes
            const int shut = flip < 220 ? (int)(flip < 110 ? flip : 220 - flip) * 7 * k / 110 : 0;
            if (shut) { t.fillRect(x1 - k, dy - k, dw, shut, plate); t.fillRect(x1 - k, dy + 14 * k - shut, dw, shut, plate); }
            t.drawFastHLine(x1 - k, dy + 7 * k - 1, dw, pmix(c, Theme::BG, 60));
        }
        word(x1, y + h - 8 * k - (look == Theme::LOOK_KEYS && bright ? 3 : 1) * k); }
    else { if (bright) pillNum(t, x1 + 1, ny + 1, k, false, p.n, Theme::BG, true); const int e = pillNum(t, x1, ny, k, false, p.n, ink, true); if (nw) word(e + 3 * k, ny); }
    t.setTextSize(1);
    // --- how close the nearest one is
    if (meter) { const int mh = h - 6 * k, f = p.near < -95 ? 1 : p.near > -45 ? mh : (p.near + 95) * mh / 50; t.fillRect(x + w - 4 * k, y + 3 * k, 2 * k, mh, bright ? pmix(c, Theme::BG, 40) : Theme::BG); t.fillRect(x + w - 4 * k, y + h - 3 * k - f, 2 * k, f, p.near > -60 ? (bright ? Theme::WHITE : Theme::VAPOR_YELLOW) : (bright ? Theme::BG : c)); }
    if (age < 900) t.drawRoundRect(x, y, w, h, 3 * k, (age / 150) & 1 ? c : Theme::WHITE);
    return w;
}
static void pillsDraw(TFT_eSPI& t, const DetectionEngine& eng, const DetectionType* types, uint8_t n, uint32_t litMask,
                      int w, int top, int lineH, uint8_t rowsMax, int k, bool mini, int margin, uint32_t now, bool talk, uint8_t& rowsLast) {
    Pill p[MAX_COUNTER_TYPES]; uint8_t N = 0;
    static uint32_t since[(uint8_t)DetectionType::COUNT] = {}, bump[(uint8_t)DetectionType::COUNT] = {}; static uint16_t was[(uint8_t)DetectionType::COUNT] = {};
    int8_t near[32]; memset(near, -127, sizeof near);      // the loudest of each type, in one walk down the log
    for (uint8_t j = 0; j < eng.logCount(); j++) { const Detection* d = eng.logAt(j); if (d && d->active && (uint8_t)d->type < 32 && d->rssi > near[(uint8_t)d->type]) near[(uint8_t)d->type] = d->rssi; }
    for (uint8_t i = 0; i < n; i++) {
        const DetectionType ty = types[i]; const uint8_t u = (uint8_t)ty; uint16_t c = counterCount(eng, ty);
        if (!c) { since[u] = 0; was[u] = 0; continue; }
        if (!since[u]) since[u] = now ? now : 1; else if (c > was[u]) bump[u] = now;
        was[u] = c;
        Pill q = { ty, c, false, pillCop(ty), -127, 0, 0, false };
        for (uint8_t d = 0; d < (uint8_t)DetectionType::COUNT && d < 32; d++) if (((litMask >> d) & 1 || near[d] > q.near) && uiClearColumnHolds(ty, (DetectionType)d)) { if ((litMask >> d) & 1) q.lit = true; if (near[d] > q.near) q.near = near[d]; }
        auto rank = [&](const Pill& a) { return a.cop && a.lit ? 0 : !a.lit ? 2 : 1; };   // police, then what is live, then your own ignored things
        uint8_t k = N++; while (k && rank(p[k - 1]) > rank(q)) { p[k] = p[k - 1]; k--; }
        p[k] = q;
    }
    s_tileN = 0; rowsLast = 0; if (!N) return;
    int gap = 4 * k; bool tall = false; uint8_t rows = 0;
    auto room = [&](int y) { return y < Theme::TITLE_ICON_BAND_H ? w - 2 * margin : w - 8; };
    // Each is measured once; after that it is only adding up.
    auto measure = [&](bool big) { for (uint8_t i = 0; i < N; i++) { Pill& q = p[i]; q.w = (int16_t)pillOne(t, 0, 0, q, k, big, mini, 0, 9999, now, false); const int l = (int)strlen(counterLabel(q.ty)); q.name = (int16_t)(big || mini ? 0 : Settings::pillWords() ? ((int)strlen(pillWord(q.ty)) - l) * 6 * k : q.lit ? l * 6 * k + 3 * k : 0); } };
    auto width = [&](uint8_t a, uint8_t m) -> int { int s = 0; for (uint8_t i = 0; i < m; i++) s += p[a + i].w + (i ? gap : 0); return s; };
    if (!mini && N < 6 && lineH * rowsMax >= 28 * k) { measure(true); if (width(0, N) <= room(top)) { tall = true; rows = 1; } }
    if (!tall) measure(false);
    auto fits = [&](uint8_t r) -> bool { uint8_t a = 0; for (uint8_t i = 0; i < r; i++) { const uint8_t m = N / r + (i < N % r); if (width(a, m) > room(top + i * lineH)) return false; a += m; } return true; };
    for (int bare = 0; bare <= N && !rows; bare++) {
        if (bare) { Pill& q = p[N - bare]; q.bare = true; q.w -= q.name; }
        for (int tight = 0; tight < 2 && !rows; tight++) { gap = (tight ? 2 : 4) * k; for (uint8_t r = 1; r <= rowsMax && !rows; r++) if (fits(r)) rows = r; }
    }
    uint8_t more = 0;                                      // no room at all: "+3" for the ones left out
    if (!rows) { rows = rowsMax; gap = 2 * k; while (N > 1 && !fits(rows)) { N--; more++; } while (N > 1 && more && width(0, N) + 14 * k > room(top) && rows == 1) { N--; more++; } }
    rowsLast = tall ? (uint8_t)((28 * k + lineH - 1) / lineH) : rows;
    int bX = 0, bY = 0, bW = 0, bH = 0; const bool bub = talk && Squachy::ownBubble(bX, bY, bW, bH);
    uint8_t a = 0; const int h = (tall ? 27 : 12) * k;
    for (uint8_t r = 0; r < rows; r++) {
        const uint8_t m = N / rows + (r < N % rows); const int y = top + r * lineH; int x = (w - width(a, m) - (more && r + 1 == rows ? 14 * k : 0)) / 2;
        for (uint8_t i = 0; i < m; i++, a++) {
            const Pill& q = p[a]; const uint8_t u = (uint8_t)q.ty; const uint32_t age = now - since[u], bg = now - bump[u];
            const int fall = age < 260 ? (int)((260 - age) * (h + y) / 260) : 0;
            const bool under = bub && x < bX + bW && x + q.w > bX && y < bY + bH && y + h > bY;
            if (!under) {
                pillOne(t, x, y - fall, q, k, tall, mini, age, bump[u] ? bg : 9999, now, true);
                if (!bub && bump[u] && bg < 900) {   // one more: it floats up into the pill
                    const int px = x + q.w / 2 - 11 * k, py = y + h + 20 * k - (int)(bg * 18 * k / 900);
                    t.setTextFont(1); t.setTextSize(2 * k);
                    for (int d = 2; d >= 0; d -= 2) { t.setTextColor(d ? Theme::BG : Theme::VAPOR_YELLOW); t.setCursor(px + d, py + d); t.print("+1"); }
                    t.setTextSize(1);
                }
            }
            if (s_tileN < TILE_MAX) s_tiles[s_tileN++] = { (int16_t)x, (int16_t)y, q.w, (int16_t)h, q.ty };
            x += q.w + gap;
        }
        if (more && r + 1 == rows) { t.setTextFont(1); t.setTextSize(k); t.setTextColor(Theme::WHITE, Theme::BG); t.setCursor(x, y + 2 * k); t.printf("+%u", more); t.setTextSize(1); }
    }
}
