// The counts on the home screen: each kind's own picture, a flip-clock number
// that can be read across a car, and a bar for how close the nearest one is
// (names were too wide beside it: they are what WORDS is for). Police first, with their lights on. Things you ignored last, quiet.
static int s_tilePx = 0;          // how far down they came, last picture
static uint16_t pmix(uint16_t c, uint16_t base, int pct) { return Theme::blend(c, base, (uint16_t)(256 - pct * 256 / 100)); }
static bool pillCop(DetectionType t) { return t == DetectionType::AXON; }
// TOP BOXES set to WORDS: no picture to say what it is, so the whole word where there is room.
static const char* pillWord(DetectionType t) {
    switch (t) {
        case DetectionType::META: return "GLASSES";    case DetectionType::SKIMMER: return "SKIMMER"; case DetectionType::RAVEN: return "RAVEN";
        case DetectionType::CAMERA: return "CAMERA";   case DetectionType::IBEACON: return "BEACON";  case DetectionType::HACKER: return "HACKER";
        case DetectionType::LORAWAN: return "LORAWAN"; default: return counterLabel(t);
    }
}
// `ty`: the column it counts. `pic`: whose picture and name it wears: the column's, or
// that of the one kind in it (a Ring doorbell on its own is a RING, not a CAM).
struct Pill { DetectionType ty, pic; uint16_t n; bool lit, cop; int8_t near; int16_t w, name; bool bare; };
// How far each kind's picture reaches from where it is put: left, right, up and down, for a size of 20.
static const uint8_t PIC_REACH[][4] = {
    { 20, 20, 20, 20 }, { 24, 22, 22, 21 }, { 14, 24, 25, 19 }, { 28, 31, 13, 13 }, { 20, 30, 25, 19 }, { 26, 25, 25, 24 }, { 19, 20, 33, 25 },
    { 34, 34, 12, 15 }, { 20, 20, 17, 20 }, { 26, 25, 16, 14 }, { 19, 18, 20, 19 }, { 14, 15, 26, 25 }, { 16, 17, 14, 27 }, { 12, 11, 23, 22 },
    { 26, 26, 23, 19 }, { 20, 24, 8, 19 }, { 22, 21, 24, 5 }, { 24, 24, 10, 11 }, { 20, 20, 30, 21 }, { 26, 27, 26, 20 }, { 15, 14, 14, 21 } };
static_assert(sizeof PIC_REACH / 4 == (size_t)DetectionType::COUNT, "one a kind");
static int pillTall(int k) { return k == 1 ? 19 : 15 * k; }
static int pillNum(TFT_eSPI& t, int x, int y, int k, bool tall, unsigned n, uint16_t c, bool draw) {
    char b[6]; snprintf(b, sizeof b, "%u", n); const int s = tall ? k + 1 : k, adv = 6 * s + (tall ? 0 : 1);
    if (draw) { t.setTextFont(1); t.setTextSize(s); t.setTextColor(c); for (int i = 0; b[i]; i++) for (int d = 0; d < 2; d++) { t.setCursor(x + i * adv + d, y); t.write(b[i]); } t.setTextSize(1); }
    return x + (int)strlen(b) * adv;
}
// One of them. Returns how wide it is; draws it unless told only to measure.
static int pillOne(TFT_eSPI& t, int x, int y, const Pill& p, int k, bool tall, bool mini, uint32_t age, uint32_t flip, uint32_t now, bool draw) {
    const int h = tall ? pillTall(k) : 12 * k; const bool dim = !p.lit, plain = mini || p.bare, wd = Settings::pillWords();
    const uint16_t c = dim ? 0x6B6D : Theme::colorFor(p.pic); const char* nm = !wd ? "" : plain ? counterLabel(p.pic) : pillWord(p.pic);
    // The picture: as large as fits, and on a big one no wider a place than it needs.
    const uint8_t* const R = PIC_REACH[(uint8_t)p.pic]; const int up = R[2] + R[3], across = R[0] + R[1];
    const int r = tall ? std::min((h - 4 * k) * 20 / up, 24 * k * 20 / across) : std::min(5 * k, std::min((h - k) * 20 / up, 14 * k * 20 / across)), wide = across * r / 20;
    const int pic = wd ? 3 * k : tall ? wide + 4 * k : 16 * k, x1 = x + pic + (tall && !wd ? 2 * k : 0), meter = dim && !tall ? 0 : 3 * k;
    const int nw = (int)strlen(nm) * 6 * k;
    int end;
    end = pillNum(t, x1, 0, k, tall, p.n, 0, false) + (nw ? 3 * k + nw : 0);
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
    if (!wd) { if (bright) t.fillRect(x + 2 * k, y + 2 * k, pic - k, h - (look == Theme::LOOK_KEYS ? 5 : 4) * k, pmix(c, Theme::BG, 15)); Theme::drawTypeIcon(t, p.pic, x + (tall ? 3 * k : (pic - wide) / 2 + 1) + R[0] * r / 20, cy + (R[2] - R[3]) * r / 40, r); }
    // --- the words
    // Not called word(): Arduino.h has a macro of that name, and on a board every call went to it and drew nothing.
    auto name = [&](int wx, int wy) { t.setTextFont(1); t.setTextSize(k); if (bright) { t.setTextColor(Theme::BG); t.setCursor(wx + 1, wy + 1); t.print(nm); } t.setTextColor(sub); t.setCursor(wx, wy); t.print(nm); };
    const int ny = y + (h - 8 * k) / 2 + (k > 1 ? 1 : 0) + (p.cop && !dim ? k : 0);   // under the lights, like the picture
    if (tall) {
        const int nh = 7 * (k + 1), dy = y + (h - nh) / 2 + (p.cop && !dim ? k : 0), dw = pillNum(t, 0, 0, k, true, p.n, 0, false) + k;
        const uint16_t plate = bright ? pmix(c, Theme::BG, 55) : Theme::BG;
        t.fillRect(x1 - k, dy - k, dw, nh + 2 * k, plate);
        pillNum(t, x1, dy, k, true, flip < 110 ? p.n - 1 : p.n, ink, true);
        {                                                 // the clock radio: a leaf down the middle, and it flips over when it changes
            const int shut = flip < 220 ? (int)(flip < 110 ? flip : 220 - flip) * nh / 220 : 0;
            if (shut) { t.drawFastHLine(x1 - k, dy + nh / 2, dw, pmix(c, Theme::BG, 60)); t.fillRect(x1 - k, dy - k, dw, shut, plate); t.fillRect(x1 - k, dy + nh + k - shut, dw, shut, plate); }
        }
        if (nw) name(x1 + dw + 2 * k, ny); }
    else { if (bright) pillNum(t, x1 + 1, ny + 1, k, false, p.n, Theme::BG, true); const int e = pillNum(t, x1, ny, k, false, p.n, ink, true); if (nw) name(e + 3 * k, ny); }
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
        Pill q = { ty, ty, c, false, pillCop(ty), -127, 0, 0, false };
        for (uint8_t d = 1; d < (uint8_t)DetectionType::COUNT; d++) if (uiClearColumnHolds(ty, (DetectionType)d) && eng.countByType((DetectionType)d) == c) q.pic = (DetectionType)d;
        for (uint8_t d = 0; d < (uint8_t)DetectionType::COUNT && d < 32; d++) if (((litMask >> d) & 1 || near[d] > q.near) && uiClearColumnHolds(ty, (DetectionType)d)) { if ((litMask >> d) & 1) q.lit = true; if (near[d] > q.near) q.near = near[d]; }
        auto rank = [&](const Pill& a) { return a.cop && a.lit ? 0 : !a.lit ? 2 : 1; };   // police, then what is live, then your own ignored things
        uint8_t k = N++; while (k && rank(p[k - 1]) > rank(q)) { p[k] = p[k - 1]; k--; }
        p[k] = q;
    }
    s_tileN = 0; rowsLast = 0; s_tilePx = 0; if (!N) return;
    int gap = 4 * k; bool tall = false; uint8_t rows = 0;
    auto room = [&](int y) { return y < Theme::TITLE_ICON_BAND_H ? w - 2 * margin : w - 8; };
    // Each is measured once; after that it is only adding up.
    auto measure = [&](bool big) { for (uint8_t i = 0; i < N; i++) { Pill& q = p[i]; q.w = (int16_t)pillOne(t, 0, 0, q, k, big, mini, 0, 9999, now, false); const int l = (int)strlen(counterLabel(q.pic)); q.name = (int16_t)(big || mini || !Settings::pillWords() ? 0 : ((int)strlen(pillWord(q.pic)) - l) * 6 * k); } };
    auto width = [&](uint8_t a, uint8_t m) -> int { int s = 0; for (uint8_t i = 0; i < m; i++) s += p[a + i].w + (i ? gap : 0); return s; };
    // The big ones, when one row holds them all.
    if (!mini && lineH * rowsMax > pillTall(k)) { measure(true); if (width(0, N) <= room(top)) { tall = true; rows = 1; } }
    if (!tall) measure(false);
    auto fits = [&](uint8_t r) -> bool { uint8_t a = 0; for (uint8_t i = 0; i < r; i++) { const uint8_t m = N / r + (i < N % r); if (width(a, m) > room(top + i * lineH)) return false; a += m; } return true; };
    for (int bare = 0; bare <= N && !rows; bare++) {
        if (bare) { Pill& q = p[N - bare]; q.bare = true; q.w -= q.name; }
        for (int tight = 0; tight < 2 && !rows; tight++) { gap = (tight ? 2 : 4) * k; for (uint8_t r = 1; r <= rowsMax && !rows; r++) if (fits(r)) rows = r; }
    }
    uint8_t more = 0;                                      // no room at all: "+3" for the ones left out
    if (!rows) { rows = rowsMax; gap = 2 * k; while (N > 1 && !fits(rows)) { N--; more++; } while (N > 1 && more && width(0, N) + 14 * k > room(top) && rows == 1) { N--; more++; } }
    rowsLast = tall ? (uint8_t)((pillTall(k) + lineH) / lineH) : rows; s_tilePx = tall ? pillTall(k) + 1 : rows * lineH;
    int bX = 0, bY = 0, bW = 0, bH = 0; const bool bub = talk && Squachy::ownBubble(bX, bY, bW, bH);
    uint8_t a = 0; const int h = tall ? pillTall(k) : 12 * k;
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
