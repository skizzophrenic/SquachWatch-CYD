// SquachWatch-CYD - MOVIE NIGHT's parodies: twelve pictures you have seen
// before, nearly. Included by ui_signal_movies.h, inside its namespace.
//
// Each is drawn on a stage 276 wide and 140 high laid over the screen, whatever
// the panel, with its captions in a black band along the top. The captions and
// the row's lines are in tools/shelf_src/movie_lines.inc; said() is who has a caption up and is
// still saying it, so a mouth moves with its own words.
//
// The still parts of a set are lists of shapes, six bytes each, drawn by art():
// a quarter of what a call for each comes to.

#define PAINT __attribute__((noinline))   // called from everywhere: one copy each
inline int DX(int x) { return scrX() + SX(x); }
inline int DY(int y) { return scrY() + SY(y); }
// Upright, a round thing and a character sized by the height would crowd a
// narrow stage: fit() brings them most of the way down to the width's scale.
inline float fit() { const float r = 0.75f * W / H; return r < 0.88f ? r + 0.12f : 1.0f; }
inline int DR(int r) { return (int)(r * K * fit()); }
PAINT void bx(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c) { const int a = DX(x), b = DY(y); t.fillRect(a, b, std::max(1, DX(x + w) - a), std::max(1, DY(y + h) - b), c); }
PAINT void ci(TFT_eSPI& t, int x, int y, int r, uint16_t c) { t.fillCircle(DX(x), DY(y), DR(r), c); }
PAINT void tr3(TFT_eSPI& t, int a, int b, int c, int d, int e, int f, uint16_t k) { fillTri(t, DX(a), DY(b), DX(c), DY(d), DX(e), DY(f), k); }
PAINT void ln(TFT_eSPI& t, int a, int b, int c, int d, uint16_t k, int wide = 1) {
    const bool flat = abs(c - a) > abs(d - b);
    for (int i = 0; i < wide; i++) t.drawLine(DX(a) + (flat ? 0 : i), DY(b) + (flat ? i : 0), DX(c) + (flat ? 0 : i), DY(d) + (flat ? i : 0), k);
}
PAINT void cast4(TFT_eSPI& t, Costume c, int x, int y, uint32_t tt, float s, VP p = VP::NONE, bool talk = false) { squachy(t, c, DX(x), DY(y), tt, s * fit(), talk, p); }
PAINT void extra(TFT_eSPI& t, Squachy::PetId p, int x, int y, uint32_t tt, bool talk = false) { const int k = (int)(std::min(W / 320.0f, K) + 0.5f); pet(t, p, DX(x), DY(y), tt, talk, k < 1 ? 1 : k); }
PAINT void news(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int w, int cap = 12) { plainC(t, F_NEWS, DX(x), DY(y), s, SX(w), cap, c); }
PAINT void words(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int w, int cap = 9) {   // about y; in the show's narrow face where the square one won't go
    if (sfW(s, lblCode(s, SX(w), cap)) > SX(w)) news(t, x, y - (cap + 3) / 2, s, c, w, cap + 3); else lblC(t, DX(x), DY(y), s, c, SX(w), cap);
}
inline void sky(TFT_eSPI& t, int y0, int y1, uint16_t a, uint16_t b) { skyBand(t, DY(y0), DY(y1), a, b); }
inline void dark(TFT_eSPI& t, uint16_t c = C_BLACK) { t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), c); }

// ---- a set, as a list ---------------------------------------------------------------------------
struct Sh { uint8_t f, x, y, w, h, c; };      // kind and high bits; the corner (64 less); size; colour, in 332
enum : uint8_t { SK_BOX, SK_DOT, SK_OVAL, SK_SOFT, SK_RING, SK_ROOF, SK_LINE };
constexpr Sh sk(int k, int x, int y, int w, int h, uint16_t c) {
    return Sh{ (uint8_t)(k | (x + 64 > 255 ? 16 : 0) | (w > 255 ? 32 : 0)), (uint8_t)(x + 64), (uint8_t)(y + 64), (uint8_t)w, (uint8_t)h,
               (uint8_t)((c >> 8 & 0xE0) | (c >> 6 & 0x1C) | (c >> 3 & 3)) };
}
constexpr Sh Bx(int x, int y, int w, int h, uint16_t c) { return sk(SK_BOX, x, y, w, h, c); }
constexpr Sh Ci(int x, int y, int r, uint16_t c) { return sk(SK_DOT, x, y, r, 0, c); }
constexpr Sh Ov(int x, int y, int a, int b, uint16_t c) { return sk(SK_OVAL, x, y, a, b, c); }
constexpr Sh Sf(int x, int y, int w, int h, uint16_t c) { return sk(SK_SOFT, x, y, w, h, c); }
constexpr Sh Rg(int x, int y, int r, uint16_t c) { return sk(SK_RING, x, y, r, 0, c); }
constexpr Sh Up(int x, int y, int w, int h, uint16_t c) { return sk(SK_ROOF, x, y, w, h, c); }                        // its base along y, its point h above
constexpr Sh Ln(int a, int b, int c, int d, uint16_t k) { return sk(SK_LINE, a, b, c - a + 128, d - b + 128, k); }   // two wide
PAINT void art(TFT_eSPI& t, const Sh* s, int n, int dx, int dy) {
    for (; n--; s++) {
        const int x = s->x + ((s->f & 16) << 4) - 64 + dx, y = s->y - 64 + dy, w = s->w + ((s->f & 32) << 3), h = s->h;
        const uint8_t r = s->c >> 5, g = s->c >> 2 & 7, b = s->c & 3;
        const uint16_t c = (uint16_t)((r << 2 | r >> 1) << 11 | (g << 3 | g) << 5 | (b << 3 | b << 1 | b >> 1));
        switch (s->f & 15) {
            case SK_BOX:  bx(t, x, y, w, h, c); break;
            case SK_DOT:  ci(t, x, y, w, c); break;
            case SK_OVAL: t.fillEllipse(DX(x), DY(y), SX(w), SY(h), c); break;
            case SK_SOFT: t.fillRoundRect(DX(x), DY(y), SX(w), SY(h), SY(5), c); break;
            case SK_RING: t.drawCircle(DX(x), DY(y), DR(w), c); break;
            case SK_ROOF: tr3(t, x, y, x + w, y, x + w / 2, y - h, c); break;
            default:      ln(t, x, y, x + w - 128, y + h - 128, c, 2); break;
        }
    }
}
template <int N> inline void art(TFT_eSPI& t, const Sh (&s)[N], int dx = 0, int dy = 0) { art(t, s, N, dx, dy); }
#define SET_(...)          do { static const Sh A_[] = { __VA_ARGS__ }; art(t, A_); } while (0)
#define SET_AT(dx, dy, ...) do { static const Sh A_[] = { __VA_ARGS__ }; art(t, A_, dx, dy); } while (0)

// ---- the captions ---------------------------------------------------------------------------------
const Beat* s_cue = nullptr; uint8_t s_saying = 0; bool s_mute = false;   // mute: a trailer has its own words
void cue(uint8_t m, uint32_t tt) {
    const Lines& l = linesOf(m);
    s_cue = nullptr;
    for (const Beat& b : l.sub) if (b.s && tt >= b.at) s_cue = &b;
    s_saying = s_cue && tt < s_cue->at + lineMs(s_cue->s) ? s_cue->who : 0;
}
inline bool said(uint8_t who) { return s_saying == who; }
void caption(TFT_eSPI& t) {
    if (!s_cue || !s_cue->s[0]) return;
    static const uint16_t INK[6] = { C_YEL, C_PINK, C_WHITE, C_GRN, C_CYAN, C_RED };
    t.fillRect(scrX(), scrY(), scrW(), SY(20), C_BLACK);
    plainC(t, F_NEWS, W / 2, scrY() + SY(4), s_cue->s, scrW() - SX(8), 14, INK[s_cue->who - 1]);
}

// ---- small pieces ---------------------------------------------------------------------------------
void flames(TFT_eSPI& t, int x, int y, int w, int h, uint32_t tt) {
    for (int i = 0; i < w / 7; i++) {
        const int k = (int)(h * (0.55f + 0.45f * sinf(tt / 90.0f + i * 1.9f))), fx = x + i * 7;
        tr3(t, fx - 4, y, fx + 8, y, fx + 2, y - k, rgb(255, 109, 0)); tr3(t, fx - 1, y, fx + 5, y, fx + 2, y - k * 6 / 10, rgb(255, 219, 85));
    }
}
// Typed out a letter at a time, with a block for a cursor.
void typed(TFT_eSPI& t, int x, int y, const char* s, uint32_t ms, uint16_t c, int px = 14) {
    char b[40]; size_t n = ms / 70; const size_t len = strlen(s); if (n > len) n = len;
    memcpy(b, s, n); b[n] = 0; small(t, DX(x), DY(y), b, c, px);
    if (ms / 260 & 1) t.fillRect(DX(x) + smallW(b, px) + 2, DY(y), SX(px / 2), SY(px * 8 / 10), c);
}
void barsAt(TFT_eSPI& t, int x, int y, int n, uint16_t c) { for (int i = 0; i < 4; i++) bx(t, x + i * 8, y - 5 - i * 5, 6, 5 + i * 5, i < n ? c : rgb(36, 36, 85)); }
void downpour(TFT_eSPI& t, uint32_t tt) { for (int i = 0; i < 36; i++) { const int k = (int)((tt / 5 + i * 37) % 130), x = (i * 29) % 276; ln(t, x, k, x - 2, k + 7, rgb(73, 109, 170)); } }
void battery(TFT_eSPI& t, int x, int y, int pct) {
    SET_AT(x, y, Bx(-19, -9, 36, 18, C_WHITE), Bx(17, -4, 3, 8, C_WHITE), Bx(-17, -7, 32, 14, C_BLACK));
    bx(t, x - 16, y - 6, std::max(2, pct * 30 / 100), 12, pct < 20 ? C_RED : C_GRN);
}

// ---- PULP FIRMWARE: the opening. A booth, two coffees, an idea ------------------------------------
void dinerTable(TFT_eSPI& t, uint32_t tt, bool up) {
    SET_(Bx(52, 96, 172, 6, rgb(255, 255, 255)), Bx(52, 102, 172, 4, rgb(182, 182, 170)), Bx(60, 106, 156, 40, rgb(73, 0, 0)));
    for (int i = 0; i < 6; i++) bx(t, 66 + i * 26, 110, 18, 30, rgb(73, 0, 0));
    for (int i = 0; i < 2; i++) {
        const int x = 88 + i * 98;
        SET_AT(x, 0, Bx(-6, 87, 12, 9, C_WHITE), Bx(6, 89, 3, 5, C_WHITE), Bx(-5, 88, 10, 2, rgb(73, 36, 0)));
        if (!up) for (int k = 0; k < 6; k++) bx(t, x - 1 + (int)(sinf(tt / 260.0f + k) * 2), 84 - k * 3, 1, 2, C_WHITE);
    }
    SET_(Bx(128, 76, 7, 20, rgb(182, 0, 0)), Bx(130, 70, 3, 6, C_WHITE), Bx(126, 84, 11, 6, C_WHITE),   // ketchup
         Bx(142, 80, 12, 16, rgb(182, 182, 170)), Bx(144, 83, 8, 9, C_WHITE), Ov(108, 95, 14, 3, C_WHITE)); // napkins, and the plate
    tr3(t, 97, 93, 118, 93, 100, 82, rgb(219, 146, 85)); bx(t, 98, 90, 18, 3, rgb(182, 73, 85));            // the pie
}
void mPulp(TFT_eSPI& t, uint32_t tt) {
    if (tt < 4800) {
        dark(t); if (tt < 1500) return;
        const int x = DX(22);
        small(t, x, DY(24), "FIRM-WARE", C_WHITE, 15); small(t, x + smallW("FIRM-WARE", 15) + SX(8), DY(27), "(FURM-WAIR) N.", rgb(182, 182, 170), 11);
        small(t, x, DY(52), "1. SOFTWARE THAT IS HARD TO CHANGE.", C_WHITE, 12);
        if (tt > 2700) small(t, x, DY(74), "2. MOSTLY DUCT TAPE.", C_WHITE, 12);
        return;
    }
    if (tt >= 22300) {                                                              // and up comes the title
        dark(t);
        const int y = 150 - (int)(out3(prog(tt, 22300, 24400)) * 138);
        const int h = bigC(t, F_BLOCK, W / 2, DY(y), "PULP", SX(250), 46, rgb(255, 219, 0), rgb(182, 0, 0), rgb(146, 0, 0), 3);
        bigC(t, F_BLOCK, W / 2, DY(y) + h + SY(8), "FIRMWARE", SX(256), 46, rgb(255, 219, 0), rgb(182, 0, 0), rgb(146, 0, 0), 3);
        if (tt > 24500) plainC(t, F_NEWS, W / 2, DY(112), "THE SCENES ARE IN THE WRONG ORDER ON PURPOSE", SX(250), 11, rgb(255, 219, 0));
        return;
    }
    const bool froze = tt >= 21200, up = tt >= 17000; const uint32_t f = froze ? 21000 : tt;
    sky(t, 20, 80, rgb(219, 182, 85), rgb(255, 219, 170));                         // the street, early
    for (int i = 0; i < 7; i++) bx(t, 8 + i * 42, 52 - (i * 17) % 13, 34, 30, rgb(255, 219, 170));
    for (int i = 0; i < 3; i++) SET_AT(i * 78, 0, Bx(74, 30, 3, 50, rgb(146, 109, 85)), Ln(75, 30, 67, 24, rgb(109, 146, 85)), Ln(67, 24, 61, 30, rgb(109, 146, 85)), Ln(75, 30, 66, 32, rgb(109, 146, 85)),
        Ln(76, 30, 84, 24, rgb(109, 146, 85)), Ln(84, 24, 90, 30, rgb(109, 146, 85)), Ln(76, 30, 85, 33, rgb(109, 146, 85)));
    if (!up) carAt(t, DX(300 - (int)((tt / 14) % 420)), DY(80), rgb(146, 0, 0));
    SET_(Bx(-2, 20, 5, 62, rgb(73, 73, 85)), Bx(89, 20, 5, 62, rgb(73, 73, 85)), Bx(180, 20, 5, 62, rgb(73, 73, 85)), Bx(271, 20, 5, 62, rgb(73, 73, 85)),
         Bx(0, 76, 276, 5, rgb(73, 73, 85)), Bx(0, 81, 276, 119, rgb(182, 109, 85)), Bx(0, 84, 276, 2, rgb(219, 146, 85)));
    words(t, 46, 29, "RENID", rgb(146, 0, 0), 60, 11);                             // the sign on the glass, from the inside
    if (!up && tt > 9000 && tt < 14500) pet(t, Squachy::PetId::TOASTER, DX((int)((tt - 9000) / 16) - 30), DY(99), tt);   // she brings the toast. she is the toast
    auto seat = [&](int x) { SET_AT(x, 0, Sf(14, 48, 50, 92, rgb(146, 0, 0)), Bx(26, 56, 2, 80, rgb(109, 0, 0)), Bx(38, 56, 2, 80, rgb(109, 0, 0)), Bx(50, 56, 2, 80, rgb(109, 0, 0)), Bx(16, 48, 46, 4, rgb(219, 219, 255))); };
    seat(0); if (up) seat(198);
    if (!up) {
        cast4(t, wear(O_PLAIN), fit() < 1 ? 86 : 80, 97 + (int)(29 * fit()), f, 1.2f, tt >= 11300 && tt < 13200 ? VP::LOOK_AROUND : VP::NONE, said(SB_Y));
        kittensFront(t, DX(210), DY(100), 0.74f * K * (1 + fit()) / 2, said(SB_P) ? (int)(f / 110) % 4 : 3);
        seat(208);                                                                  // and its near side, over her hand, for now
        dinerTable(t, f, false);
        return;
    }
    if (tt < 17600) for (int i = 0; i < 14; i++) { const float a = i * 0.449f; ln(t, 138, 70, 138 + (int)(cosf(a) * 170), 70 + (int)(sinf(a) * 120), C_YEL, 3); }
    kittensFront(t, DX(214), DY(112 + (int)((1 - out3(prog(tt, 17000, 17350))) * 40)), 0.92f * K * (1 + fit()) / 2, said(SB_P) ? (int)(f / 100) % 3 : 0);
    dinerTable(t, f, true);
    cast4(t, wear(O_PLAIN), 84, 97, f, 0.8f, VP::CHEER, said(SB_Y));
    SET_(Bx(67, 22, 34, 23, rgb(0, 0, 0)), Bx(69, 24, 30, 19, rgb(36, 146, 170)));    // the watch, held up, counting
    { char b[8]; snprintf(b, sizeof b, "%d", std::min(41, (int)((f - 17000) / 70))); plainC(t, F_BLOCK, DX(84), DY(28), b, SX(28), 10, C_WHITE); }
    static const struct { uint8_t x, y; char s[4]; } F[3] = { { 108, 80, "TAG" }, { 148, 72, "CAM" }, { 131, 62, "MIC" } };
    for (int i = 0; i < 3; i++) if (tt > 17900 + i * 450u) { const int w = smallW(F[i].s, 9) + 6; t.fillRect(DX(F[i].x) - w / 2, DY(F[i].y) - 2, w, SY(13), C_RED); small(t, DX(F[i].x) - w / 2 + 3, DY(F[i].y), F[i].s, C_WHITE, 9); }
    if (froze) { if (tt < 21320) dark(t, C_WHITE); else for (int i = 0; i < 4; i++) t.drawRect(scrX() + i, scrY() + i, scrW() - 2 * i, DY(132) - scrY(), C_WHITE); }
}

// ---- THE MACTRIX: two cables, a hundred deauths, and a baud rate ----------------------------------
void rain(TFT_eSPI& t, uint32_t tt, bool dim) {
    dark(t, rgb(0, 0, 0));
    const int cw = SX(9), ch = SY(10), rows = (DY(136) - scrY()) / ch + 1; t.setTextSize(1); t.setTextFont(1);
    for (int c = 0; c * cw < scrW(); c++) {
        const uint32_t hc = hash32(c * 7); const int len = 6 + hc % 8, head = (int)((tt / (50 + hc / 8 % 70) + hc / 1000) % (rows + len));
        for (int k = 0; k < len; k++) {
            const int r = head - k; if (r < 0 || r >= rows) continue;
            char g[2] = { "0123456789ABCDEF:"[hash32(c * 31 + r * 17 + (k < 2 ? tt / 700 : 0)) % 17], 0 };
            t.setTextColor(!k && !dim ? rgb(182, 219, 170) : rgb(0, (uint8_t)((dim ? 110 : 220) * (len - k) / len + 20), 0));
            t.setCursor(scrX() + 2 + c * cw, scrY() + 2 + r * ch); t.print(g);
        }
    }
}
void plug(TFT_eSPI& t, int x, uint16_t c, uint32_t tt) {   // a USB plug, held out, its cord hanging
    const int y = 80 + (int)(sinf(tt / 700.0f + x) * 2);
    for (int i = 0; i < 13; i++) ci(t, x + (int)(sinf(i / 2.0f + x) * 6), y + 15 + i * 4, 3, c);
    bx(t, x - 9, y - 2, 18, 16, c); SET_AT(x, y, Bx(-6, -14, 12, 12, rgb(219, 219, 255)), Bx(-4, -11, 3, 3, C_INK), Bx(2, -11, 3, 3, C_INK));
}
void mMactrix(TFT_eSPI& t, uint32_t tt) {
    if (tt < 5700) {
        dark(t, rgb(0, 0, 0));
        if (tt > 1500) typed(t, 20, 32, "HELLO, SQUACHY.", tt - 1500, C_GRN); if (tt > 3000) typed(t, 20, 52, "FOLLOW THE WHITE TAG.", tt - 3000, C_GRN);
        bx(t, 0, 116, 276, 2, rgb(0, 73, 0));
        if (tt > 3300) { const int x = 30 + (int)(tt - 3300) / 10; const float a = tt / 120.0f; tagAt(t, DX(x), DY(106), DR(10)); ln(t, x, 106, x + (int)(cosf(a) * 8), 106 + (int)(sinf(a) * 8), rgb(109, 109, 170)); if (x > 60) cast4(t, wear(O_PLAIN), x - 62, 118, tt * 2, 0.8f, VP::LOOK_AROUND); }
        return;
    }
    if (tt < 15600) {
        const bool lit = tt >= 13000;
        if (lit) {                                                                      // somebody finds the switch
            SET_(Bx(0, 20, 276, 94, rgb(255, 219, 170)), Bx(0, 114, 276, 86, rgb(146, 109, 85)), Bx(0, 111, 276, 4, C_WHITE), Bx(14, 30, 34, 26, C_WHITE), Bx(17, 33, 28, 20, rgb(146, 219, 255)),
                 Bx(262, 40, 8, 12, C_WHITE), Bx(265, 44, 2, 4, C_INK), Bx(100, 52, 4, 74, rgb(182, 182, 170)), Bx(174, 52, 4, 74, rgb(182, 182, 170)), Bx(104, 52, 70, 50, rgb(109, 182, 85)));
            for (int i = 0; i < 4; i++) { bx(t, 104, 56 + i * 12, 70, 3, C_WHITE); bx(t, 110 + i * 17, 52, 4, 50, C_WHITE); }   // his chair is a lawn chair
        } else {
            rain(t, tt, true);
            SET_(Sf(84, 44, 108, 100, rgb(73, 0, 0)), Sf(70, 92, 26, 56, rgb(109, 0, 0)), Sf(180, 92, 26, 56, rgb(109, 0, 0)), Ci(98, 56, 2, C_BLACK), Ci(118, 56, 2, C_BLACK), Ci(158, 56, 2, C_BLACK), Ci(178, 56, 2, C_BLACK));
        }
        cast4(t, { O_VOID, O_ONE }, 138, 128, tt, 1.3f, tt >= 13200 && tt < 14600 ? VP::LOOK_AROUND : VP::NONE, said(SB_G));
        const uint16_t gray = rgb(109, 109, 85); plug(t, 40, lit ? gray : rgb(73, 109, 255), tt); plug(t, 236, lit ? gray : C_RED, tt);
        if (!lit) { words(t, 40, 54, "CHARGES", rgb(146, 182, 255), 74, 11); if (tt > 8500) words(t, 236, 54, "DATA", rgb(219, 109, 85), 74, 11); }
        return;
    }
    if (tt < 20800) {                                                                   // the hallway
        dark(t, rgb(0, 0, 0));
        SET_(Bx(88, 40, 100, 62, rgb(0, 36, 0)), Bx(118, 58, 40, 44, rgb(0, 73, 0)), Ln(0, 20, 88, 40, C_GRN), Ln(276, 20, 188, 40, C_GRN), Ln(0, 140, 88, 102, C_GRN), Ln(276, 140, 188, 102, C_GRN));
        const uint32_t stop = 17800; const int run = (int)(std::min(tt, stop) - 15600) / 6, fall = tt > 19500 ? (int)((tt - 19500) * (tt - 19500) / 5000) : 0;
        cast4(t, wear(O_ONE), 60, 130, tt / 4, 1.4f, tt > 17500 ? VP::POINT : tt > 15900 ? VP::STARTLED : VP::NONE, said(SB_G));
        for (int i = 0; i < 11; i++) {                                                  // each one says goodbye for you
            const int far = 300 + (i * 67) % 230, px = std::max(far - run, 112 + (i * 47) % 140), py = std::min(34 + (i * 31) % 80 + fall, 124); if (px > 270) continue;
            if (tt < stop) bx(t, px + 10, py - 1, 22, 1, rgb(182, 73, 85)); else if (!fall) t.drawCircle(DX(px), DY(py), DR(8 + (tt / 90 + i) % 5), rgb(36, 146, 85));
            SET_AT(px, py, Bx(-8, -4, 17, 8, C_RED), Bx(-11, -2, 3, 4, C_WHITE), Bx(-5, -2, 11, 1, C_WHITE), Bx(-5, 1, 7, 1, C_WHITE));
        }
        return;
    }
    const bool ok = tt >= 23300;
    rain(t, tt, true); bx(t, 30, 36, 216, 72, C_BLACK); t.drawRect(DX(30), DY(36), SX(216), SY(72), C_GRN);
    small(t, DX(38), DY(45), "MONITOR SPEED", rgb(73, 182, 85), 10); small(t, DX(166), DY(45), ok ? "2000000" : "115200", ok ? C_WHITE : C_RED, 10); bx(t, 38, 59, 200, 1, rgb(0, 73, 0));
    if (ok) typed(t, 48, 76, "HELLO, SQUACHY.", tt - 23300, C_WHITE, 16);
    else { char b[13]; for (int i = 0; i < 12; i++) b[i] = "@#%&!:*?$+=<"[hash32(i * 7 + tt / 180) % 12]; b[12] = 0; plainC(t, F_BLOCK, W / 2, DY(74), b, SX(190), 18, rgb(73, 182, 85)); }
}

// ---- HACKERS IN THE BREAK ROOM: a city of files, a firewall, a toaster ----------------------------
void mHackers(TFT_eSPI& t, uint32_t tt) {
    const int sway = (int)(sinf(tt / 900.0f) * 14), bob = (int)(sinf(tt / 500.0f) * 3);
    auto skater = [&](int x, int y, float s, VP p) {
        cast4(t, CAST_BAND, x + sway, y, tt * 2, s, p, said(SB_G));
        for (int i = 0; i < 4; i++) ci(t, x - 12 + sway + i * 8, y + 3, 3, i & 1 ? C_CYAN : C_PINK);
    };
    if (tt < 4700) {                                                                    // the firewall is a wall. it is on fire
        dark(t, rgb(0, 0, 0));
        const int r = tt < 1900 ? 0 : (int)(out3(prog(tt, 1900, 3400)) * 92);
        for (int j = 0; j < 8; j++) for (int i = 0; i < 9; i++) {
            const int x = i * 34 - (j & 1) * 17, y = 21 + j * 14, a = x + 16 - 138, b = (y - 74) * 2; if (r && a * a + b * b < r * r) continue;
            bx(t, x, y, 32, 12, (i * 5 + j * 3) % 4 ? rgb(146, 36, 0) : rgb(182, 73, 0));
        }
        flames(t, 0, 136, 276, 34, tt); if (r > 30) skater(138, 118, 0.6f + r / 200.0f, VP::STRETCH);
        return;
    }
    if (tt < 12900) {
        dark(t, rgb(0, 0, 0)); const int vx = 138, vy = 58; const bool frame = tt >= 8200;
        for (int i = -7; i <= 7; i++) ln(t, vx + i * 3, vy + 6, vx + i * 44, 150, rgb(36, 0, 85));
        for (int i = 0; i < 7; i++) { const float z = fmodf(i / 7.0f + tt / 4200.0f, 1.0f); bx(t, 0, vy + 6 + (int)(z * z * 92), 276, 1, rgb(73, 36, 170)); }
        if (!frame) for (int k = 0; k < 5; k++) {                                       // the towers, far to near
            static const char* const F[6] = { "TAXES", "MEMES", "BILLS", "CATS", "OLD", "TRASH" };
            const float z0 = k / 5.0f + fmodf(tt / 9000.0f, 0.2f), z = z0 * z0;
            const int in = 14 + (int)(z * 150), w = 8 + (int)(z * 74), top = vy - 12 - (int)(z * 120), bot = vy + 6 + (int)(z * 92), st = 4 + (int)(z * 12);
            for (int s = -1; s <= 1; s += 2) {
                const int a = s < 0 ? vx - in - w : vx + in; const uint16_t edge = s < 0 ? C_CYAN : C_PINK; if (a > 276 || a + w < 0) continue;
                bx(t, a, top, w, bot - top, edge); bx(t, a + 1, top + 1, w - 2, bot - top - 2, rgb(36, 36, 85));
                for (int y = std::max(20, top + st), r = 0; y < bot - 2; y += st, r++) bx(t, a + 2, y, std::max(1, (int)(w * (0.3f + 0.6f * unit(r * 7 + k * 31 + tt / 700))) - 3), std::max(1, st / 4), mix565(rgb(36, 36, 85), edge, 0.55f + 0.4f * z));
                const char* nm = F[((5 - k + (int)(tt / 1800)) * 2 + (s > 0)) % 6];
                if (a > 3 && a + w < 273 && w > 26) { const int ly = std::max(30, top + 10); bx(t, a + 1, ly - 6, w - 2, 12, edge); words(t, a + w / 2, ly, nm, C_INK, w - 4, 8); }
            }
        }
        else {                                                                          // the biggest one, and its enormous knob
            const int g = (int)(out3(prog(tt, 8200, 9600)) * 20) - 20;
            SET_AT(0, -g, Bx(82, 22, 112, 104, C_CYAN), Bx(85, 25, 106, 101, rgb(36, 36, 85)), Bx(94, 28, 88, 14, C_CYAN), Ci(138, 74, 23, C_PINK), Ci(138, 74, 19, rgb(36, 0, 85)),
                Bx(92, 52, 14, 3, C_GRN), Bx(92, 60, 10, 3, C_GRN), Bx(92, 68, 14, 3, C_YEL), Bx(172, 52, 12, 3, C_RED), Bx(172, 60, 12, 3, C_GRN), Bx(172, 68, 8, 3, C_GRN));
            words(t, 138, 35 - g, "MAINFRAME", C_INK, 84, 9);
            const float a = tt > 11000 ? tt / 160.0f : 0; ln(t, 138, 74 - g, 138 + (int)(cosf(a) * 17), 74 - g + (int)(sinf(a) * 17), C_WHITE, 3);
        }
        dolphinAt(t, DX(frame ? 228 : 206), DY(84 + bob * 2), 1, bob);
        skater(frame ? 50 : 138, frame ? 124 : 116, 1.0f, tt >= 11000 ? VP::STRAIN : VP::STRETCH);
        return;
    }
    const bool golf = tt >= 21500, won = tt >= 18500 && !golf;
    SET_(Bx(0, 20, 276, 94, rgb(182, 182, 170)), Bx(0, 112, 276, 88, rgb(109, 109, 170)), Bx(150, 78, 126, 36, rgb(146, 109, 85)), Bx(146, 74, 130, 5, rgb(219, 219, 255)),   // the counter
         Bx(150, 22, 74, 48, rgb(0, 0, 0)), Bx(6, 26, 62, 36, C_WHITE), Bx(238, 28, 34, 50, C_WHITE), Bx(238, 46, 34, 1, rgb(146, 146, 170)), Bx(242, 34, 2, 9, rgb(109, 109, 170)));   // the TV, the sign, the fridge
    news(t, 37, 28, "HACK-FREE", C_INK, 58, 13); news(t, 37, 43, "0 DAYS", C_RED, 58, 16);
    if ((tt / 600) & 1) bx(t, 266, 31, 3, 3, C_CYAN);                                   // it has WiFi. nobody knows why
    if (golf) {
        const int r = (int)(out3(prog(tt, 23200, 26400)) * 26);                          // so close
        SET_(Bx(153, 25, 68, 42, rgb(146, 219, 255)), Bx(153, 44, 68, 23, rgb(73, 182, 85)), Bx(206, 34, 1, 22, C_WHITE), Bx(207, 34, 7, 5, C_RED), Ov(206, 56, 4, 2, C_BLACK)); ci(t, 172 + r, 57, 2, C_WHITE);
    } else { static const uint16_t B[7] = { C_WHITE, C_YEL, C_CYAN, C_GRN, C_PINK, C_RED, rgb(0, 36, 170) }; for (int i = 0; i < 7; i++) bx(t, 153 + i * 68 / 7, 25, 10, 42, B[i]); }
    extra(t, Squachy::PetId::TOASTER, 176, 75, tt, said(SB_W));
    SET_(Bx(212, 70, 7, 4, C_INK), Bx(214, 70, 2, 2, C_RED)); if (tt >= 21500 && tt < 24000) { const int b = (int)(tt / 250 % 2) * 3; tr3(t, 209, 54 + b, 222, 54 + b, 215, 65 + b, C_YEL); }   // the remote
    cast4(t, CAST_BAND, 100, 128, tt, 1.15f, won ? VP::CHEER : golf ? VP::LOOK_AROUND : tt < 15900 ? VP::POINT : VP::STARTLED, said(SB_G)); dolphinAt(t, DX(won ? 40 : 44), DY(92 + bob), 1, bob);
}

// ---- THE BOONIES: a map, a cave, and the last open network on earth -------------------------------
void gang(TFT_eSPI& t, int x, int y, uint32_t tt, VP a, VP b) {
    extra(t, Squachy::PetId::MEATY, x - 32, y - 2, tt); cast4(t, CAST_EXPLORER, x, y, tt, 0.8f, a, said(SB_Y)); cast4(t, wear(O_TINFOIL), x + 34, y + 2, tt + 300, 0.68f, b, tt < 6000 && said(SB_W));
}
void mBoonies(TFT_eSPI& t, uint32_t tt) {
    if (tt < 6600) {                                                                    // the attic
        SET_(Bx(0, 20, 276, 100, rgb(73, 36, 0)), Bx(0, 118, 276, 82, rgb(36, 0, 0)), Ln(0, 60, 60, 20, rgb(36, 0, 0)), Ln(276, 60, 216, 20, rgb(36, 0, 0)), Bx(236, 88, 34, 30, rgb(182, 109, 0)), Bx(251, 88, 4, 30, rgb(255, 219, 170)),
             Ci(24, 50, 13, C_WHITE), Ci(24, 50, 11, rgb(73, 109, 170)), Bx(23, 38, 2, 24, C_WHITE), Bx(12, 49, 24, 2, C_WHITE),
             Bx(116, 30, 116, 72, rgb(255, 219, 170)), Bx(116, 30, 116, 3, rgb(182, 146, 85)), Bx(116, 99, 116, 3, rgb(182, 146, 85)), Bx(122, 48, 104, 1, rgb(73, 36, 0)));
        words(t, 174, 41, "#  LAT  LON  CH  AGE   X", rgb(73, 36, 0), 104, 8);
        for (int r = 0; r < 4; r++) for (int c = 0; c < 5; c++) bx(t, 124 + c * 18, 55 + r * 11, 6 + (r * 5 + c * 7) % 8, 3, rgb(146, 109, 85));
        for (int i = 0; i < 6; i++) bx(t, 128 + i * 13, 94 - i * 3 + (i & 1) * 4, 7, 2, C_RED);
        SET_(Ln(208, 68, 222, 82, C_RED), Ln(222, 68, 208, 82, C_RED));
        gang(t, 54, 126, tt, tt > 3900 ? VP::SCRATCH : VP::POINT, tt > 3900 ? VP::POINT : VP::NONE);
        return;
    }
    if (tt < 14600) {                                                                   // the door, and what answers it
        const int d = tt > 13400 ? (int)((tt - 13400) * (tt - 13400) / 9000) : 0; const bool song = tt >= 8900 && tt < 11200;
        SET_(Bx(0, 20, 276, 180, rgb(36, 36, 85)), Up(-20, 20, 60, -30, rgb(0, 0, 0)), Bx(158, 28, 96, 90, rgb(73, 73, 85)), Bx(162, 32, 88, 86, rgb(73, 73, 85)), Bx(205, 32, 2, 86, rgb(36, 36, 85)),
             Sf(176, 58, 62, 24, rgb(255, 219, 170)), Bx(180, 74, 54, 3, rgb(146, 109, 85)), Bx(176, 82, 62, 2, rgb(146, 109, 85)), Bx(0, 118, 276, 82, rgb(36, 36, 85)), Ov(207, 48, 15, 6, C_BLACK), Bx(198, 43, 18, 4, C_BLACK));
        for (int i = 0; i < 7; i++) bx(t, 182 + i * 7, 65, 4, 4, (song || tt > 11200) && hash32(tt / 110 + i * 3) & 1 ? C_RED : rgb(73, 0, 0));
        if (song) for (int i = 0; i < 44; i++) { const int h = 2 + hash32(i * 5 + tt / 70) % (10 + (tt / 400 + i / 8) % 3 * 9); bx(t, 8 + i * 6, 34 + (22 - h) / 2, 4, h, C_CYAN); }   // the old song
        if (d) SET_(Bx(0, 118, 130, 32, C_BLACK), Ln(130, 118, 138, 150, rgb(109, 109, 85)));   // she hung up
        if (d < 90) gang(t, 60, 126 + d, tt * (d ? 3 : 1), d ? VP::HANDS_UP : song ? VP::DANCE : tt > 11200 ? VP::STARTLED : VP::NONE, d ? VP::HANDS_UP : song ? VP::COVER : VP::NONE);
        return;
    }
    if (tt < 22700) {
        sky(t, 20, 90, rgb(0, 0, 85), rgb(0, 73, 85)); for (int i = 0; i < 12; i++) tr3(t, i * 25 - 8, 20, i * 25 + 16, 20, i * 25 + 4, 30 + (i * 37) % 22, rgb(0, 0, 0));
        bx(t, 0, 88, 276, 112, rgb(0, 73, 85)); for (int i = 0; i < 12; i++) bx(t, (i * 53 + tt / 60) % 276, 92 + (i * 7) % 26, 14, 1, rgb(36, 146, 170));
        const int b = (int)(sinf(tt / 900.0f) * 2); const uint16_t hull = rgb(73, 36, 0);   // the ship
        tr3(t, 112, 78 + b, 250, 78 + b, 226, 102 + b, hull); tr3(t, 112, 78 + b, 136, 102 + b, 226, 102 + b, hull);
        SET_AT(0, b, Bx(108, 72, 30, 8, rgb(146, 109, 85)), Bx(222, 66, 32, 14, rgb(146, 109, 85)), Bx(146, 86, 6, 5, C_BLACK), Bx(161, 86, 6, 5, C_BLACK), Bx(176, 86, 6, 5, C_BLACK), Bx(191, 86, 6, 5, C_BLACK),
            Bx(142, 34, 3, 46, rgb(73, 36, 0)), Bx(180, 40, 3, 40, rgb(73, 36, 0)), Bx(218, 34, 3, 46, rgb(73, 36, 0)), Bx(130, 38, 28, 16, rgb(219, 182, 170)), Bx(127, 57, 34, 16, rgb(219, 182, 170)), Bx(166, 57, 32, 16, rgb(219, 182, 170)), Bx(205, 38, 28, 16, rgb(219, 182, 170)), Bx(202, 57, 34, 10, rgb(219, 182, 170)),
            Bx(168, 30, 26, 12, C_BLACK), Bx(172, 21, 2, 9, C_BLACK), Bx(188, 21, 2, 9, C_BLACK), Ci(177, 36, 2, C_WHITE), Ci(185, 36, 2, C_WHITE));   // its flag has antennas
        SET_(Bx(0, 118, 112, 40, rgb(36, 36, 85)), Bx(0, 116, 112, 3, rgb(73, 73, 85)));
        if (tt >= 17000) barsAt(t, 238, 56 + b, std::min(4, (int)(tt - 17000) / 300), C_GRN);
        gang(t, 48, 122, tt, tt >= 20600 ? VP::SCRATCH : VP::CHEER, tt >= 20600 ? VP::STARTLED : VP::POINT);
        if (tt >= 20600) { SET_(Sf(14, 26, 104, 32, C_WHITE), Sf(16, 28, 100, 28, rgb(36, 36, 85))); words(t, 58, K < 0.7f ? 43 : 37, "NANAS_WIFI", C_WHITE, 70, 10); if (K >= 0.7f) words(t, 54, 49, "OPEN", C_GRN, 60, 8); barsAt(t, 94, 0 + 48, 3, C_GRN); }
        return;
    }
    // Forty feet, straight up: the hatch over the cave is her kitchen floor.
    dark(t, rgb(36, 36, 85)); tr3(t, 80, 74, 196, 74, 6, 200, rgb(146, 109, 85)); tr3(t, 196, 74, 6, 200, 270, 200, rgb(146, 109, 85));
    SET_(Bx(80, 20, 116, 54, rgb(255, 219, 170)), Bx(80, 20, 116, 6, rgb(219, 182, 85)), Bx(86, 28, 26, 20, C_WHITE), Bx(88, 30, 22, 16, rgb(146, 219, 255)), Bx(98, 30, 2, 16, C_WHITE), Bx(170, 34, 22, 40, C_WHITE), Bx(170, 50, 22, 1, rgb(146, 146, 170)), Bx(173, 38, 2, 8, rgb(146, 146, 170)));
    cast4(t, wear(O_PLAIN), 141, 95, tt, 0.95f, VP::NONE, said(SB_W)); SET_(Ci(141, 31, 7, rgb(219, 219, 255)), Bx(133, 35, 17, 3, rgb(255, 0, 170)));   // her bun
    SET_(Bx(0, 72, 80, 8, rgb(73, 36, 0)), Bx(196, 72, 80, 8, rgb(73, 36, 0)), Bx(76, 73, 124, 5, rgb(146, 73, 0)), Ov(141, 71, 30, 4, C_WHITE), Up(114, 70, 18, 11, rgb(219, 182, 85)), Up(132, 70, 18, 11, rgb(219, 182, 85)), Up(150, 70, 18, 11, rgb(219, 182, 85)));
    gang(t, 130, 134, tt, VP::CHEER, VP::CHEER);
}

// ---- PROJECT HAIL PACKET: the sun is at nine percent ----------------------------------------------
void rocky(TFT_eSPI& t, int x, int y, uint32_t tt, bool talk) {   // a router that walks on its antennas
    static const int8_t LX[5] = { -34, -20, 2, 22, 36 };
    for (int i = 0; i < 5; i++) {
        const int lift = (int)(std::max(0.0f, sinf(tt / 300.0f + i * 1.3f)) * 4), kx = x + LX[i] * 8 / 10, ky = y - 40 - (i == 2 ? 4 : 0);
        ln(t, x + LX[i] / 3, y - 26, kx, ky, rgb(146, 146, 170), 4); ln(t, kx, ky, x + LX[i], y - lift, rgb(219, 219, 255), 4); ci(t, kx, ky, 3, C_WHITE); ci(t, x + LX[i], y - lift, 3, C_WHITE);
    }
    SET_AT(x, y, Sf(-26, -36, 54, 18, rgb(73, 73, 170)), Bx(-24, -36, 50, 3, rgb(146, 146, 170)), Ci(-8, -31, 3, C_WHITE), Ci(10, -31, 3, C_WHITE), Ci(-8, -31, 1, C_INK), Ci(10, -31, 1, C_INK));
    for (int i = 0; i < 6; i++) bx(t, x - 20 + i * 8, y - 24, 4, 3, talk && hash32(tt / 120 + i) & 1 ? C_YEL : C_GRN);
}
void hisShip(TFT_eSPI& t, int x, int y) { SET_AT(x, y, Bx(-26, -5, 44, 11, C_WHITE), Ov(20, 0, 9, 5, C_WHITE), Bx(-30, -9, 7, 19, rgb(146, 146, 170)), Bx(-8, -18, 4, 37, rgb(146, 146, 170)), Bx(-13, -20, 14, 4, C_WHITE), Bx(-13, 17, 14, 4, C_WHITE), Ci(12, -1, 2, C_CYAN)); }
void herShip(TFT_eSPI& t, int x, int y) { SET_AT(x, y, Ov(0, 0, 27, 11, rgb(146, 73, 0)), Ov(-5, -4, 14, 4, rgb(182, 109, 0)), Bx(-34, -2, 9, 5, rgb(109, 36, 0)), Bx(-6, -19, 2, 11, rgb(182, 109, 0)), Bx(6, -19, 2, 11, rgb(182, 109, 0)), Ci(14, 0, 3, C_YEL)); }
void mHail(TFT_eSPI& t, uint32_t tt) {
    const bool space = tt < 4600 || (tt >= 17600 && tt < 22300);
    if (space) {
        dark(t, rgb(0, 0, 0)); starsIn(t, 40, tt);
        const bool part = tt >= 20000; const int pct = tt < 4600 ? 9 : std::min(100, 9 + (int)(tt - 17800) / 18), glow = pct / 6;
        if (!part) {
            const int x = tt < 4600 ? 206 : 138; ci(t, x, 72, 32 + glow / 2, pct > 40 ? rgb(219, 146, 0) : rgb(109, 36, 0)); ci(t, x, 72, 28, pct > 40 ? C_YEL : rgb(182, 73, 0));
            if (tt > 17600) { SET_(Bx(108, 66, 62, 11, rgb(182, 182, 170)), Bx(132, 42, 11, 60, rgb(182, 182, 170)), Bx(108, 71, 62, 1, rgb(109, 109, 170))); hisShip(t, 46, 60); herShip(t, 232, 88); }   // that ought to hold
            else hisShip(t, 60 + (int)(tt / 200), 78);
            battery(t, x, 120, pct);
        } else {                                                                        // and each of them went home
            const int k = (int)(tt - 20000) / 22; hisShip(t, 104 - k, 64); herShip(t, 172 + k, 82);
            for (int i = 0; i < k / 9; i++) { ci(t, 138 - i * 9, 72, 1, C_CYAN); ci(t, 138 + i * 9, 74, 1, C_CYAN); }
        }
        return;
    }
    if (tt < 13400) {                                                                   // a wall of glass between them
        const bool his = said(SB_C);
        SET_(Bx(0, 20, 146, 98, rgb(36, 36, 85)), Bx(0, 116, 276, 84, rgb(36, 36, 85)), Bx(36, 20, 1, 96, rgb(36, 36, 85)), Bx(106, 20, 1, 96, rgb(36, 36, 85)), Ci(46, 54, 25, rgb(109, 109, 170)), Ci(46, 54, 21, rgb(0, 0, 0)), Ci(54, 62, 7, rgb(219, 109, 0)), Bx(34, 46, 1, 1, C_WHITE), Bx(40, 66, 1, 1, C_WHITE), Bx(58, 44, 1, 1, C_WHITE),
             Bx(146, 20, 130, 98, rgb(146, 73, 0)));
        for (int i = 0; i < 8; i++) for (int j = 0; j < 3; j++) t.drawCircle(DX(156 + i * 17), DY(36 + j * 30 + (i & 1) * 15), DR(9), rgb(182, 109, 0));   // his side: hot, and brown
        rocky(t, 212, 116, tt, his); SET_(Bx(142, 20, 6, 98, rgb(182, 255, 255)), Bx(143, 20, 1, 98, C_WHITE), Bx(139, 30, 12, 5, rgb(146, 146, 170)), Bx(139, 100, 12, 5, rgb(146, 146, 170)));
        cast4(t, wear(O_SPACE), 98, 122, tt, 1.05f, his ? VP::NONE : tt < 7700 ? VP::STARTLED : VP::HIGH_FIVE);
        if (his) for (int i = 0; i < 4; i++) { const int k = (int)((tt / 24 + i * 14) % 56), nx = 176 + i * 20 + (int)(sinf(k / 9.0f) * 5), ny = 78 - k; if (ny > 30) SET_AT(nx, ny, Ci(0, 0, 3, C_CYAN), Bx(2, -11, 2, 11, C_CYAN), Bx(2, -11, 6, 2, C_CYAN)); }
        return;
    }
    if (tt < 17600) {                                                                   // one universe, eleven kinds of plug
        const int in = tt < 15500 ? (int)(fabsf(sinf(tt / 260.0f)) * 12) : 14;
        dark(t, rgb(36, 36, 85)); SET_AT(in, 0, Bx(-14, 66, 60, 16, C_WHITE), Sf(40, 54, 48, 40, rgb(255, 255, 255)), Sf(86, 63, 28, 22, rgb(182, 182, 170)), Sf(90, 70, 20, 8, C_INK));
        SET_AT(-in, 0, Bx(230, 68, 60, 14, rgb(73, 36, 0)), Sf(188, 50, 46, 48, rgb(146, 73, 0)), Bx(166, 60, 24, 22, rgb(219, 182, 85)), Bx(170, 64, 20, 8, C_INK)); tr3(t, 166 - in, 82, 190 - in, 82, 186 - in, 88, rgb(219, 182, 85));
        if (tt >= 15900) { const int w = (int)(out3(prog(tt, 15900, 16500)) * 128); bx(t, 74, 52, w, 34, rgb(182, 182, 170)); for (int i = 0; i * 6 < w; i++) bx(t, 74 + i * 6, 52, 1, 34, rgb(146, 146, 170)); }   // the oldest tool there is
        cast4(t, wear(O_SPACE), 34, 132, tt, 0.7f, tt < 15500 ? VP::SCRATCH : VP::PUMP, said(SB_Y)); return;
    }
    sky(t, 20, 118, rgb(0, 36, 85), rgb(36, 36, 85)); starsIn(t, 30, tt); const bool hi = tt >= 23900;   // the porch, nine months on
    SET_(Bx(0, 116, 276, 84, rgb(36, 73, 0)), Bx(186, 60, 90, 58, rgb(146, 109, 85)), Up(176, 60, 116, 30, rgb(73, 0, 0)), Bx(204, 80, 22, 18, C_YEL), Bx(240, 78, 18, 40, rgb(73, 36, 0)), Bx(98, 104, 50, 4, rgb(146, 109, 85)), Bx(102, 108, 3, 14, rgb(146, 109, 85)), Bx(141, 108, 3, 14, rgb(146, 109, 85)), Sf(106, 82, 34, 22, C_INK));
    bx(t, 109, 85, 28, 16, hi ? rgb(0, 146, 170) : rgb(0, 0, 0)); if (hi) { words(t, 123, 93, "HI", C_WHITE, 26, 11); ringsAt(t, DX(123), DY(82), tt, C_CYAN, 3, 40, 3.6f, 5.9f); }
    cast4(t, wear(O_PLAIN), 66, 124, tt, 1.0f, hi ? VP::CHEER : VP::SAD);
}

// ---- SILICON HOLLOW: a garage, a pitch, and a man who wants a box ---------------------------------
void theBox(TFT_eSPI& t, int x, int y, uint32_t tt) { SET_AT(x, y, Sf(-32, -20, 64, 38, rgb(36, 36, 85)), Bx(-30, -20, 60, 3, rgb(109, 109, 85))); for (int i = 0; i < 4; i++) bx(t, x - 18 + i * 11, y - 9, 4, 4, (tt / 180 + i) & 1 ? C_GRN : rgb(0, 73, 0)); words(t, x, y + 8, "THE BOX", C_WHITE, 56, 8); }
void mSilicon(TFT_eSPI& t, uint32_t tt) {
    if (tt < 12400) {
        SET_(Bx(0, 20, 276, 92, rgb(146, 146, 170)), Bx(0, 42, 276, 1, rgb(109, 109, 85)), Bx(0, 66, 276, 1, rgb(109, 109, 85)), Bx(0, 90, 276, 1, rgb(109, 109, 85)), Bx(0, 112, 276, 88, rgb(73, 73, 85)), Bx(74, 26, 128, 72, rgb(182, 182, 170)), Bx(77, 29, 122, 66, C_WHITE));
        if (tt < 4300) {                                                                // the only slide they need
            const int s = (int)(out3(prog(tt, 1500, 2600)) * 44); SET_(Bx(94, 40, 34, 50, C_RED)); bx(t, 148, 34 + s, 34, 56 - s, C_GRN);
            words(t, 111, 64, "805", C_WHITE, 32, 12); words(t, 165, 34 + s, "194", C_INK, 32, 12);
        } else if (tt < 9500) {
            const int p = std::min(60, (int)(tt - 4300) / 14); SET_(Ln(104, 44, 104, 82, C_INK), Ln(104, 82, 170, 82, C_INK)); ln(t, 104, 44, 104 + p, 44, C_RED, 3); ln(t, 104 + p, 44, 104 + p, 82, C_RED, 3); words(t, 138, 64, "BOX?", C_RED, 50, 13);
        } else {
            SET_(Sf(86, 44, 34, 40, rgb(73, 109, 170)), Bx(86, 44, 34, 6, rgb(109, 109, 170)), Bx(98, 38, 10, 14, C_INK), Bx(100, 40, 6, 9, C_CYAN), Ln(126, 64, 138, 64, C_INK)); theBox(t, 168, 64, tt);
        }
        cast4(t, wear(O_PLAIN), 44, 126, tt, 1.05f, tt < 4300 || (tt > 7000 && tt < 9500) ? VP::POINT : VP::STARTLED, said(SB_Y)); cast4(t, wear(O_STRIPES), 232, 126, tt + 500, 1.05f, said(SB_W) ? VP::SELFIE : VP::NONE, said(SB_W));
        extra(t, Squachy::PetId::CLIPPY, 96, 128, tt); extra(t, Squachy::PetId::MEATY, 178, 130, tt); return;
    }
    if (tt < 15300) {                                                                   // the big stage. the turtleneck. the pause
        dark(t); const float z = 1.0f - 0.75f * prog(tt, 12400, 15000);
        tr3(t, 60, 20, 96, 130, 180, 130, rgb(36, 36, 85)); tr3(t, 216, 20, 96, 130, 180, 130, rgb(36, 36, 85)); SET_(Ov(138, 128, 54, 8, rgb(146, 146, 170)), Bx(26, 26, 224, 42, rgb(36, 36, 85)));
        plainC(t, F_BLOCK, W / 2, DY(47) - SY((int)(12 * z)), "SMALLER", SX(216), (int)(26 * z) + 4, C_WHITE); cast4(t, wear(O_PLAIN), 138, 130, tt, 0.95f, VP::CHEER, said(SB_Y));
        for (int i = 0; i < 9; i++) ci(t, 14 + i * 31, 138, 9, rgb(0, 0, 0)); return;
    }
    const bool fits = tt >= 22600; const int on = fits ? 2 : tt < 17900 ? -1 : tt < 18900 ? 0 : tt < 20200 ? 1 : 2;   // whose eight kilobytes
    SET_(Bx(0, 20, 276, 180, rgb(36, 36, 85)), Sf(58, 24, 160, 92, rgb(219, 219, 255)), Bx(62, 34, 152, 78, C_INK), Bx(62, 28, 152, 6, rgb(73, 73, 170)), Bx(70, 42, 124, 12, rgb(36, 36, 85)));
    bx(t, 70, 42, fits ? 122 : 124, 12, fits ? C_GRN : C_YEL); if (!fits && (tt / 300) & 1) bx(t, 194, 42, 14, 12, C_RED);
    static const char* const N[3] = { "CAT PICTURES", "MEATY", "THE BOX" };
    for (int i = 0; i < 3; i++) { const int y = K < 0.7f ? 61 + i * 20 : 64 + i * 17; if (i == on) bx(t, 66, y - 7, 144, 15, fits ? rgb(0, 36, 0) : rgb(109, 0, 0)); small(t, DX(72), DY(y - 4), N[i], i == on ? C_WHITE : C_TEXT, 10); small(t, DX(176), DY(y - 4), "8 KB", i == on ? C_WHITE : C_MUTE, 10); if (fits && i == 2) bx(t, 70, y, 134, 2, C_WHITE); }
    cast4(t, wear(O_PLAIN), 30, 130, tt, 0.95f, fits ? VP::CHEER : on < 0 ? VP::COVER : VP::SCRATCH, said(SB_Y)); extra(t, Squachy::PetId::MEATY, 84, 132, tt * (on == 1 ? 3 : 1), on == 1);
    cast4(t, wear(O_STRIPES), 246, 130, tt, 0.95f, fits ? VP::SAD : on == 2 ? VP::STARTLED : VP::NONE, said(SB_W));
}

// ---- ARRESTED DOWNLOAD: there is always a backup in the toast stand -------------------------------
void mArrested(TFT_eSPI& t, uint32_t tt) {
    sky(t, 20, 74, rgb(146, 219, 255), rgb(219, 255, 255)); bx(t, 0, 72, 276, 32, rgb(0, 109, 170)); for (int i = 0; i < 9; i++) bx(t, (i * 41 + tt / 70) % 276, 78 + (i * 5) % 20, 16, 1, rgb(146, 219, 255));
    SET_(Bx(0, 104, 276, 96, rgb(182, 146, 85)), Bx(0, 114, 276, 1, rgb(146, 109, 85)), Bx(0, 126, 276, 1, rgb(146, 109, 85)), Bx(0, 96, 276, 3, C_WHITE), Bx(0, 90, 4, 16, C_WHITE), Bx(44, 90, 4, 16, C_WHITE), Bx(220, 90, 4, 16, C_WHITE), Bx(264, 90, 4, 16, C_WHITE));
    const bool fire = tt >= 10900, ash = tt >= 17000;
    if (!ash) {
        const uint16_t wall = fire ? rgb(109, 73, 0) : rgb(255, 219, 0);
        bx(t, 96, 62, 90, 48, wall); bx(t, 104, 70, 74, 20, fire ? rgb(0, 0, 0) : rgb(73, 36, 0)); bx(t, 92, 89, 98, 5, C_WHITE); for (int i = 0; i < 9; i++) bx(t, 92 + i * 11, 58, 11, 8, i & 1 ? C_WHITE : rgb(182, 0, 0));
        words(t, 141, 101, "TOAST STAND", fire ? C_YEL : C_INK, 84, 10);
        SET_(Sf(118, 26, 46, 32, rgb(146, 73, 0)), Sf(121, 29, 40, 27, rgb(255, 182, 85)), Bx(132, 36, 3, 4, C_INK), Bx(146, 36, 3, 4, C_INK), Bx(135, 45, 11, 2, C_INK));
        if (!fire) { SET_(Sf(130, 74, 22, 14, rgb(73, 73, 85)), Bx(152, 78, 7, 6, C_WHITE), Bx(134, 78, 3, 3, C_GRN)); if (tt > 4300 && (tt / 260) & 1) t.drawCircle(DX(143), DY(81), DR(15), C_RED); }   // it has been right there
        else { flames(t, 98, 92, 88, 34, tt); flames(t, 116, 34, 50, 14, tt + 200); }
    } else SET_(Up(100, 112, 84, 14, rgb(36, 36, 85)), Up(116, 112, 40, 20, rgb(36, 36, 85)), Bx(122, 88, 3, 20, rgb(36, 36, 85)), Bx(160, 92, 3, 18, rgb(36, 36, 85)), Ln(118, 90, 168, 100, rgb(36, 0, 0)));
    if (fire) for (int i = 0; i < 6; i++) { const int k = (int)((tt / 26 + i * 17) % 100), y = (ash ? 92 : 34) - k / (ash ? 2 : 5); if (y > 14) ci(t, 141 + (int)(sinf(k / 14.0f + i) * 12), y, 3 + k / 16, rgb(73, 73, 85)); }
    // the wizard, on his scooter; and off the end of the pier
    const bool off = tt >= 22600; const float go = off ? prog(tt, 22600, 25200) : 0; const int sx = tt < 14000 ? 320 : off ? 236 + (int)(go * 90) : 320 - (int)(out3(prog(tt, 14000, 14900)) * 84), sy = 122 - (int)(sinf(go * 3.1f) * 26) + (int)(go * go * 40);
    if (sx < 300) {
        cast4(t, wear(O_YZZERD), sx, sy, tt, 0.86f, off ? VP::HANDS_UP : said(SB_P) ? VP::CHEER : tt > 17000 ? VP::SAD : VP::NONE, said(SB_P));
        SET_AT(sx, sy, Bx(-16, 0, 32, 3, rgb(36, 36, 85)), Bx(-18, -26, 2, 27, rgb(182, 182, 170)), Bx(-22, -27, 9, 2, rgb(182, 182, 170)), Ci(-11, 5, 4, C_BLACK), Ci(11, 5, 4, C_BLACK));
        if (tt > 21200) { SET_AT(sx, sy, Bx(4, -7, 12, 7, C_RED), Bx(16, -6, 4, 5, C_WHITE)); if ((tt / 200) & 1) t.drawCircle(DX(sx + 11), DY(sy - 4), DR(11), C_YEL); }   // the second copy
        if (tt > 14700 && tt < 16400) for (int i = 0; i < 9; i++) { const float a = i * 0.7f; const int r = (int)(tt - 14700) / 32; ci(t, sx + (int)(cosf(a) * r), sy - 40 + (int)(sinf(a) * r * 0.7f), 3, i & 1 ? C_PINK : C_YEL); }
    }
    if (tt > 25000) SET_(Up(248, 96, 10, 26, C_WHITE), Up(258, 96, 8, 36, C_WHITE), Up(266, 96, 10, 22, C_WHITE));   // the sea reads
    cast4(t, wear(O_CAPTAIN), 34, 126, tt, 0.98f, tt >= 9700 && tt < 12200 ? VP::CHEER : (fire && tt < 19200) || off ? VP::COVER : tt >= 21200 ? VP::PUMP : VP::NONE, said(SB_Y));
    extra(t, Squachy::PetId::MEATY, 76, 128, tt, said(SB_C));
}

// ---- HUNGRY TEEN ROUTER FORCE: two flat things from the moon want your WiFi. A creature feature ---
void bitmapAt(TFT_eSPI& t, int x, int y, const uint16_t* r, int n, uint16_t c) { for (int j = 0; j < n; j++) for (int i = 0, a = -1; i <= 12; i++) { const bool on = i < 12 && r[j] >> (11 - i) & 1; if (on && a < 0) a = i; if (!on && a >= 0) { bx(t, x + a * 3, y + j * 3, (i - a) * 3, 3, c); a = -1; } } }
void mTeen(TFT_eSPI& t, uint32_t tt) {
    sky(t, 20, 84, rgb(73, 36, 85), rgb(73, 36, 85)); starsIn(t, 24, tt); bx(t, 0, 84, 276, 116, rgb(36, 73, 0));
    houseAt(t, DX(-6), DY(100), SX(74), SY(42), rgb(219, 219, 170), rgb(146, 73, 85), true); houseAt(t, DX(206), DY(98), SX(62), SY(36), rgb(182, 182, 170), rgb(73, 73, 85), false);
    for (int i = 0; i < 14; i++) bx(t, 74 + i * 10, 80, 7, 18, rgb(146, 109, 85));
    SET_(Ci(240, 38, 13, rgb(219, 219, 170)), Ci(245, 34, 3, rgb(182, 182, 170)), Bx(74, 86, 134, 2, rgb(146, 109, 85)), Bx(108, 112, 85, 18, rgb(219, 219, 255)), Ov(150, 130, 42, 7, rgb(219, 219, 255)), Ov(150, 112, 42, 8, C_WHITE), Ov(150, 111, 38, 6, rgb(36, 182, 255)));
    extra(t, Squachy::PetId::YETI, 150, 113, tt, said(SB_W));
    static const uint16_t AR[13] = { 0x800, 0xC00, 0xE00, 0xF00, 0xF80, 0xFC0, 0xFE0, 0xFF0, 0xF80, 0xD80, 0x8C0, 0x0C0, 0x060 };   // a pointer
    static const uint16_t HG[12] = { 0xFFE, 0x404, 0x404, 0x2E8, 0x150, 0x0A0, 0x0A0, 0x110, 0x248, 0x4E4, 0x5F4, 0xFFE };          // and an hourglass
    const int lift = tt > 17600 ? (int)(tt - 17600) / 14 : 0, hv = (int)(sinf(tt / 600.0f) * 2);
    const int pj = said(SB_P) ? (int)(tt / 110 & 1) * 2 : 0, gj = said(SB_G) ? (int)(tt / 110 & 1) * 2 : 0;
    bitmapAt(t, 88, 30 + hv - pj - lift, AR, 13, C_PINK); SET_AT(0, hv - pj - lift, Bx(94, 42, 3, 3, C_BLACK), Bx(100, 48, 3, 3, C_BLACK)); bitmapAt(t, 186, 28 - hv - gj - lift, HG, 12, C_GRN); SET_AT(0, -hv - gj - lift, Bx(195, 34, 3, 3, C_WHITE), Bx(207, 34, 3, 3, C_WHITE));
    if (lift) { bx(t, 142, 40 - lift, 26, 18, C_WHITE); words(t, 155, 49 - lift, "WIFI", C_INK, 24, 8); }   // off the fridge
    if (tt >= 3900 && tt < 18000) {                                                     // it is on its way
        const int k = (int)(tt - 3900) / 170, bx0 = 86 - k * 56 / 80, by = 68 + k * 40 / 80; bx(t, bx0 - 5, by - 5, 10, 10, C_YEL); bx(t, bx0 - 2, by - 2, 4, 4, C_WHITE);
        if (tt >= 10700) for (int i = 0; i < 8; i++) { const float a = i * 0.785f; ci(t, bx0 + (int)(cosf(a) * 12), by + (int)(sinf(a) * 12), 1, (int)(tt / 120 % 8) == i ? C_WHITE : rgb(109, 109, 170)); }
    }
    extra(t, Squachy::PetId::TOASTER, 28, 130, tt); extra(t, Squachy::PetId::MEATY, 72, 132, tt);
    if (tt >= 18000) { ci(t, 29, 109, 9, C_YEL); words(t, 29, 109, "BOOP", C_INK, 26, 8); }   // and there it is
}

// ---- JURASSIC PARKING: it only reads things that move ---------------------------------------------
void camHead(TFT_eSPI& t, int x, int y, uint32_t tt) {
    SET_AT(x, y, Sf(-22, -12, 50, 26, rgb(146, 146, 170)), Bx(-20, 8, 46, 3, rgb(73, 73, 85)), Ci(-11, -1, 8, C_BLACK)); for (int i = 0; i < 5; i++) tr3(t, x - 20 + i * 8, y + 12, x - 14 + i * 8, y + 12, x - 17 + i * 8, y + 18, C_WHITE);
    ci(t, x - 11, y - 1, 4, (tt / 400) & 1 ? C_RED : rgb(146, 0, 0));
}
void mJurassic(TFT_eSPI& t, uint32_t tt) {
    if (tt < 8300) {                                                                    // the cup on the dash
        sky(t, 20, 80, rgb(0, 0, 0), rgb(36, 36, 85)); downpour(t, tt); SET_(Bx(0, 78, 276, 122, rgb(36, 36, 85)), Bx(0, 78, 276, 4, rgb(73, 73, 85)));
        tr3(t, 58, 40, 142, 40, 68, 124, rgb(255, 255, 255)); tr3(t, 142, 40, 68, 124, 132, 124, rgb(219, 219, 255)); SET_(Ov(100, 40, 43, 12, C_WHITE), Ov(100, 41, 38, 10, rgb(109, 146, 170)));
        const uint32_t beat = tt % 1700; if (beat < 1200) for (int k = 0; k < 3; k++) { const int r = (int)(beat / 32) - k * 8; if (r > 1 && r < 37) t.drawEllipse(DX(100), DY(41), SX(r), SY(r * 10 / 38), C_WHITE); }
        cast4(t, CAST_EXPLORER, 206, 132, tt, 1.2f, beat < 500 ? VP::STARTLED : VP::LOOK_AROUND, said(SB_Y)); if (tt >= 6200) SET_(Sf(232, 74, 14, 24, C_INK), Bx(234, 77, 10, 16, C_CYAN)); return;
    }
    if (tt < 15400) {
        sky(t, 20, 104, rgb(0, 0, 0), rgb(36, 36, 85)); for (int i = 0; i < 8; i++) tree(t, DX(i * 38 + 4), DY(106), SY(56 + (i * 23) % 24), rgb(0, 0, 0)); bx(t, 0, 104, 276, 96, rgb(36, 36, 85)); for (int i = 0; i < 6; i++) bx(t, i * 50, 124, 26, 2, rgb(219, 182, 85));
        const float in = out3(prog(tt, 8300, 10600)); const int hx = 252 - (int)(in * 96), hy = 34 + (int)(in * 12) + (int)(sinf(tt / 700.0f) * 2); const uint16_t neck = rgb(73, 73, 85);
        ln(t, 250, 120, 262, 60, neck, 9); ln(t, 262, 60, 226, 28, neck, 8); ln(t, 226, 28, hx + 18, hy - 2, neck, 7); SET_(Ci(264, 60, 7, rgb(109, 109, 85)), Ci(228, 30, 6, rgb(109, 109, 85)));
        tr3(t, hx - 6, hy + 14, hx - 118, 130, hx + 10, 130, tt >= 13400 && tt < 13700 ? C_WHITE : rgb(36, 0, 0)); camHead(t, hx, hy, tt);
        SET_(Bx(34, 92, 66, 16, rgb(146, 0, 0)), Bx(46, 74, 40, 18, rgb(109, 0, 0)), Bx(50, 77, 15, 13, rgb(109, 146, 170)), Bx(68, 77, 15, 13, rgb(109, 146, 170)), Bx(38, 92, 4, 16, C_YEL), Bx(54, 92, 4, 16, C_YEL), Bx(70, 92, 4, 16, C_YEL), Bx(86, 92, 4, 16, C_YEL), Ci(48, 110, 8, C_BLACK), Ci(88, 110, 8, C_BLACK), Ci(48, 110, 3, rgb(146, 146, 170)), Ci(88, 110, 3, rgb(146, 146, 170)), Bx(88, 97, 14, 7, C_WHITE));
        downpour(t, tt); cast4(t, CAST_EXPLORER, 20, 132, 900, 0.8f, VP::STARTLED, said(SB_Y));   // not one muscle
        if (tt >= 13400) { SET_(Sf(100, 78, 76, 30, C_WHITE), Sf(102, 80, 72, 26, rgb(36, 73, 170))); words(t, 138, 93, "5QU4TCH", C_WHITE, 66, 12); } return;
    }
    if (tt < 19200) {                                                                   // and in the mirror
        dark(t, rgb(36, 36, 85)); const float z = prog(tt, 15400, 18800); const int j = (int)(tt / 90 & 1);
        SET_(Bx(20, 36, 236, 84, rgb(73, 73, 85)), Bx(28, 42, 220, 72, rgb(36, 73, 85)), Bx(28, 88, 220, 26, rgb(36, 36, 85))); for (int i = 0; i < 6; i++) tree(t, DX(48 + (int)(i * 37 + tt / 14) % 190), DY(90), SY(28), rgb(0, 0, 0));
        const int x = 138 + (int)(sinf(tt / 240.0f) * 14), y = 92 - (int)(z * 24); ln(t, x + 8, 113, x + 4, y, rgb(73, 73, 85), 5 + (int)(z * 12)); camHead(t, x, y + j, tt); if (z > 0.55f) camHead(t, x - 1, y + j + 1, tt);
        bx(t, 28, 101, 220, 13, C_INK); news(t, 138, 102, "THINGS IN MIRROR ARE ALREADY ON FILE", C_WHITE, 212, 11); return;
    }
    // up close; and the hero of the picture
    sky(t, 20, 200, rgb(109, 146, 255), rgb(255, 219, 170)); const bool got = tt >= 21700; const int d = got ? std::min(34, (int)(tt - 21700) / 22) : 0;
    SET_(Sf(60, 58, 190, 70, rgb(73, 73, 85)), Bx(66, 60, 178, 3, rgb(109, 109, 170)), Bx(64, 118, 182, 8, C_INK), Ci(112, 92, 29, C_BLACK), Ci(112, 92, 23, rgb(36, 36, 85)));
    ci(t, 112, 92, 13, (tt / 400) & 1 && !got ? C_RED : rgb(109, 0, 0)); ci(t, 104, 84, 4, C_WHITE);
    if (got) { SET_(Ci(112, 78, 14, C_WHITE), Ci(102, 88, 10, C_WHITE), Ci(124, 90, 12, C_WHITE), Ci(112, 92, 8, rgb(109, 146, 85))); bx(t, 104, 84, 6, d, C_WHITE); bx(t, 121, 88, 5, d * 3 / 4, C_WHITE); }
    { const int n = (int)(tt / 420 & 1) * 2; SET_AT(0, 0, Ov(142, 46, 16, 9, rgb(146, 146, 170)), Up(116, 48, 18, 8, rgb(146, 146, 170)), Bx(140, 54, 2, 5, C_ORANGE), Bx(147, 54, 2, 5, C_ORANGE)); SET_AT(n, 0, Bx(152, 32, 7, 12, rgb(109, 182, 170)), Ci(156, 31, 6, rgb(146, 146, 170)), Bx(161, 31, 5, 2, C_ORANGE), Ci(157, 30, 1, C_WHITE)); }   // a pigeon
    if (got) cast4(t, CAST_EXPLORER, 28, 132, tt, 0.9f, VP::CHEER);
}

// ---- T.A.G. PHONES HOME: every fifteen minutes ----------------------------------------------------
void mTagHome(TFT_eSPI& t, uint32_t tt) {
    if (tt < 10700) {                                                                   // the closet
        SET_(Bx(0, 20, 276, 180, rgb(36, 36, 85)), Bx(0, 118, 276, 82, rgb(146, 73, 0)), Bx(96, 34, 176, 4, rgb(182, 109, 0)), Bx(96, 118, 176, 4, rgb(182, 109, 0)), Bx(104, 38, 12, 40, rgb(73, 109, 170)), Bx(120, 38, 12, 34, rgb(182, 73, 85)), Bx(136, 38, 12, 44, rgb(73, 146, 85)),
             Ci(124, 104, 15, rgb(182, 109, 0)), Ci(112, 92, 6, rgb(182, 109, 0)), Ci(136, 92, 6, rgb(182, 109, 0)), Ci(120, 102, 2, C_INK), Ci(129, 102, 2, C_INK), Sf(228, 84, 30, 36, rgb(73, 73, 170)), Sf(232, 64, 22, 20, rgb(219, 219, 255)), Bx(236, 70, 5, 5, C_RED), Bx(245, 70, 5, 5, C_RED), Ci(196, 108, 12, C_RED), Bx(184, 107, 24, 3, C_WHITE));   // a bear, a robot, a ball
        const bool call = tt >= 4300 && (tt < 7700 || (tt / 700) & 1); tagAt(t, DX(166), DY(106), DR(14)); SET_(Ci(161, 102, 2, C_INK), Ci(171, 102, 2, C_INK));   // which of these is not a toy
        if (call) { ringsAt(t, DX(166), DY(100), tt, C_CYAN, 3, 52, 3.6f, 5.9f); ci(t, 166, 112, 4, C_CYAN); }
        SET_(Ci(196, 56, 15, C_WHITE), Ci(196, 56, 13, rgb(255, 255, 170))); const float a = tt < 7700 ? -1.57f : (tt - 7700) / 90.0f; ln(t, 196, 56, 196 + (int)(cosf(a) * 11), 56 + (int)(sinf(a) * 11), C_INK, 2); ln(t, 196, 56, 196 + (int)(cosf(a / 12) * 7), 56 + (int)(sinf(a / 12) * 7), C_INK, 2);
        cast4(t, wear(O_REDWINGS), 54, 126, tt, 1.0f, tt < 4300 ? VP::HUG : tt > 7700 ? VP::SCRATCH : VP::NONE, said(SB_Y)); return;
    }
    if (tt < 13900) {                                                                   // the moon, and who is in front of it
        sky(t, 20, 128, rgb(0, 0, 0), rgb(0, 36, 85)); starsIn(t, 40, tt); SET_(Ci(146, 76, 46, rgb(255, 255, 170)), Ci(128, 58, 8, rgb(219, 219, 170)), Ci(166, 92, 11, rgb(219, 219, 170)), Ci(158, 48, 5, rgb(219, 219, 170)));
        for (int i = 0; i < 13; i++) tree(t, DX(i * 23 - 4), DY(140), SY(30 + (i * 19) % 22), rgb(0, 0, 0));
        const int x = 84 + (int)(tt - 10700) / 28, y = 90 - (int)(sinf((x - 84) / 114.0f * 3.14f) * 18); const uint16_t k = rgb(0, 0, 0);
        SET_AT(x, y, Rg(-12, 0, 8, k), Rg(-12, 0, 7, k), Rg(14, 0, 8, k), Rg(14, 0, 7, k), Ln(-12, 0, 0, -13, k), Ln(0, -13, 10, -12, k), Ln(-2, 0, 10, -12, k), Ln(9, -18, 14, 0, k), Ln(-12, 0, -2, 0, k), Sf(-9, -34, 15, 22, k), Ci(-1, -36, 6, k), Ln(0, -26, 10, -19, k), Bx(9, -25, 14, 9, k));   // him, and the basket
        tagAt(t, DX(x + 16), DY(y - 28), DR(5)); if ((tt / 400) & 1) for (int i = 1; i < 4; i++) dotArc(t, DX(x + 16), DY(y - 28), DR(5 + i * 5), 3.6f, 5.9f, C_RED); return;
    }
    if (tt < 19000) {                                                                   // everywhere they went, on somebody's screen
        SET_(Bx(0, 20, 276, 180, rgb(219, 219, 170)), Bx(0, 48, 276, 7, C_WHITE), Bx(0, 92, 276, 9, C_WHITE), Bx(60, 20, 7, 130, C_WHITE), Bx(150, 20, 9, 130, C_WHITE), Bx(222, 20, 7, 130, C_WHITE), Bx(74, 60, 68, 26, rgb(182, 219, 170)), Bx(166, 106, 50, 40, rgb(182, 219, 255)));
        const int n = std::min(41, (int)(tt - 13900) / 55); int px = 20, py = 40;
        for (int i = 0; i < n; i++) { const int x = 14 + hash32(i * 5 + 1) % 250, y = 32 + hash32(i * 11 + 3) % 90; if (i > n - 9) ln(t, px, py, x, y, C_RED); if (i % 14 == 5) ci(t, x, y, 3, C_RED); else { SET_AT(x, y, Ci(0, 0, 6, C_YEL), Bx(-7, 1, 14, 6, rgb(219, 219, 170)), Bx(-4, -4, 3, 2, C_GRN), Bx(1, -3, 3, 2, C_RED)); } px = x; py = y; }   // tacos
        char b[16]; snprintf(b, sizeof b, "STOP %d", n); SET_(Sf(196, 26, 72, 20, C_INK)); words(t, 232, 36, b, C_WHITE, 66, 11); return;
    }
    const bool bye = tt >= 23500;                                                       // three men and a van, for a house key
    sky(t, 20, 116, rgb(0, 0, 0), rgb(36, 36, 85)); SET_(Bx(0, 114, 276, 86, rgb(36, 73, 0)), Bx(178, 66, 92, 40, C_WHITE), Bx(178, 66, 22, 18, rgb(73, 73, 85)), Ci(198, 108, 8, C_BLACK), Ci(252, 108, 8, C_BLACK), Bx(0, 26, 60, 90, rgb(146, 109, 85)), Bx(12, 48, 36, 68, bye ? C_YEL : rgb(73, 36, 0)));
    if (!bye) { tr3(t, 178, 84, 40, 60, 40, 124, rgb(109, 109, 85)); }
    news(t, 235, 87, "VERY NORMAL VAN", C_INK, 62);
    if (tt < 21300) { cast4(t, wear(O_ONE), 116, 126, tt, 1.0f, VP::POINT, said(SB_R)); cast4(t, wear(O_ONE), 162, 128, tt + 400, 1.0f, VP::NONE); }
    else { cast4(t, wear(O_PLUMBER), 146, 126, tt, 1.0f, bye ? VP::NONE : VP::HIGH_FIVE, said(SB_W)); const int kx = bye ? 122 : 30; tagAt(t, DX(kx), DY(bye ? 92 : 80), DR(7)); if (bye) { SET_(Rg(130, 84, 5, C_YEL), Bx(130, 88, 2, 13, C_YEL), Bx(132, 98, 4, 2, C_YEL)); ci(t, 122, 92, 4, (tt / 300) & 1 ? C_CYAN : rgb(0, 73, 85)); } }   // Gary
    if (bye) cast4(t, wear(O_REDWINGS), 44, 124, tt, 0.9f, VP::SAD);
}

// ---- MISSION: IMPRACTICAL: the quietest room in the world, and the back row -----------------------
void speaker(TFT_eSPI& t, int x, int y, int k, uint16_t ring) {   // the smart kind
    const int w = 13 * k, h = 24 * k; t.fillRoundRect(DX(x - w), DY(y - h), SX(2 * w), SY(h), SY(4 * k), rgb(73, 73, 85)); t.fillEllipse(DX(x), DY(y - h + k), SX(w - k), SY(3 * k), ring);
    for (int i = 0; i < 4; i++) bx(t, x - w + 3 * k, y - h + (8 + i * 4) * k, 2 * w - 6 * k, 1, rgb(73, 73, 85));
}
void mMission(TFT_eSPI& t, uint32_t tt) {
    const uint16_t on = rgb(0, 146, 255), off = rgb(0, 36, 85);
    if (tt < 9000) {                                                                    // the briefing. it is the speaker's idea
        SET_(Bx(0, 20, 276, 84, rgb(73, 36, 0)), Bx(0, 100, 276, 100, rgb(146, 73, 0)), Bx(0, 100, 276, 3, rgb(182, 109, 0)), Bx(20, 26, 60, 46, rgb(0, 36, 85)), Bx(48, 26, 3, 46, rgb(146, 73, 0)), Sf(182, 70, 60, 44, rgb(255, 219, 170)), Bx(196, 84, 32, 12, C_RED));
        news(t, 212, 85, "TERMS", C_WHITE, 30, 11); speaker(t, 128, 116, 3, said(SB_C) && (tt / 130) & 1 ? on : off);
        if (tt > 7800) for (int i = 0; i < 5; i++) ci(t, 116 + i * 6 + (int)(sinf(tt / 200.0f + i) * 4), 40 - (int)((tt / 30 + i * 9) % 26), 4 + i % 3, rgb(146, 146, 170));
        return;
    }
    static const uint16_t ORD[4] = { 12500, 16000, 19300, 22900 }; int got = 0; while (got < 4 && tt >= ORD[got]) got++;
    const bool pulled = tt >= 22100 && tt < 22900, hot = tt >= 22900 || (got && tt < ORD[got - 1] + 1400u);
    SET_(Bx(0, 20, 276, 92, rgb(255, 255, 255)), Bx(20, 20, 1, 92, rgb(182, 182, 170)), Bx(60, 20, 1, 92, rgb(182, 182, 170)), Bx(100, 20, 1, 92, rgb(182, 182, 170)), Bx(176, 20, 1, 92, rgb(182, 182, 170)), Bx(216, 20, 1, 92, rgb(182, 182, 170)), Bx(256, 20, 1, 92, rgb(182, 182, 170)), Bx(0, 48, 276, 1, rgb(182, 182, 170)), Bx(0, 80, 276, 1, rgb(182, 182, 170)),
         Bx(0, 112, 276, 88, rgb(219, 219, 255)), Bx(118, 126, 40, 24, rgb(109, 109, 170)), Bx(114, 122, 48, 5, rgb(146, 146, 170)), Bx(122, 20, 32, 5, rgb(109, 109, 85)), Ln(152, 118, 196, 116, C_INK), Bx(192, 104, 12, 14, C_WHITE), Bx(196, 108, 2, 5, C_INK));
    for (int i = 0; i < 3; i++) { ln(t, 0, 98 + i * 9, 106, 106 + i * 3, C_RED); ln(t, 170, 106 + i * 3, 276, 98 + i * 9, C_RED); }
    static const char* const WHAT[4] = { "TOWELS", "MEAT", "KETCHUP", "BATTERIES" };   // it has all been delivered
    for (int i = 0; i < got; i++) { const int d = (int)std::min(tt - ORD[i], (uint32_t)700), y = 130 - i / 2 * 26 - (700 - d) / 7, x = i & 1 ? 74 : 30; parcelAt(t, DX(x), DY(y), SX(20)); news(t, x, y - 17, WHAT[i], C_INK, 37); }
    speaker(t, 138, 122, 1, pulled ? C_BLACK : hot ? ((tt / 120) & 1 ? on : C_CYAN) : off);
    const int y = 70 + (int)(prog(tt, 9000, 21000) * 24) - (hot ? 8 : 0) + (int)(sinf(tt / 1100.0f) * 2), x = 138 + (tt > 21000 ? (int)(out3(prog(tt, 21000, 22000)) * 44) : 0);
    ln(t, 138, 24, x, y - 40, rgb(36, 36, 85), 2); cast4(t, wear(O_SHADOW), x, y, tt, 0.72f, hot ? VP::STARTLED : tt > 21000 ? VP::PULL : VP::STRETCH);
    if (!hot && !pulled) for (int i = 0; i < 3; i++) { const int k = (int)((tt / 40 + i * 24) % 72); words(t, 160 + k / 3, 104 - k / 2, "Z", rgb(73, 109, 170), 14, 7 + k / 14); }
}

// ---- BACK TO THE FACTORY (RESET): the cable is six inches too short --------------------------------
void mFactory(TFT_eSPI& t, uint32_t tt) {
    if (tt >= 18400) {                                                                  // version one. it is very clean here
        const bool hi = tt >= 20900; dark(t, C_WHITE); SET_(Bx(0, 116, 276, 84, rgb(255, 255, 255)), Bx(76, 28, 124, 78, C_INK), Bx(128, 106, 20, 12, C_INK), Bx(108, 116, 60, 4, C_INK)); bx(t, 80, 32, 116, 70, hi ? rgb(0, 73, 170) : C_BLACK);
        if (hi && tt < 25200) plainC(t, F_BLOCK, W / 2, DY(54), "HI.", SX(100), 26, C_WHITE); if (tt >= 25200) { words(t, 138, 50, "MENU", C_YEL, 100, 14); words(t, 138, 68, "MENU", C_WHITE, 100, 11); words(t, 138, 84, "MORE MENU", C_WHITE, 100, 11); }   // well
        cast4(t, CAST_MADSCI, 38, 128, tt, 1.05f, tt >= 23400 ? VP::SCRATCH : VP::LOOK_AROUND, said(SB_W)); cast4(t, wear(O_REDWINGS), 238, 128, tt, 1.0f, hi ? VP::CHEER : VP::LOOK_AROUND, said(SB_Y)); return;
    }
    const bool zap = hash32(tt / 130) % 11 == 0; const uint16_t steel = rgb(182, 182, 170);
    auto car = [&](int x, int y, bool doors) {
        SET_AT(x, y, Bx(0, -14, 48, 11, rgb(182, 182, 170)), Bx(12, -23, 24, 10, rgb(146, 146, 170)), Bx(16, -21, 16, 7, rgb(36, 73, 85)), Bx(0, -19, 10, 5, rgb(109, 109, 85)), Bx(46, -11, 4, 3, C_YEL), Ci(11, -3, 5, C_BLACK), Ci(37, -3, 5, C_BLACK), Ci(11, -3, 2, steel), Ci(37, -3, 2, steel));
        if (doors) { tr3(t, x + 14, y - 23, x + 22, y - 23, x + 2, y - 42, steel); tr3(t, x + 26, y - 23, x + 34, y - 23, x + 46, y - 42, steel); }
    };
    if (tt < 10600) {                                                                   // a parking lot, 1:15 in the morning
        sky(t, 20, 104, rgb(0, 0, 85), rgb(73, 36, 170)); starsIn(t, 20, tt);
        SET_(Bx(0, 102, 276, 98, rgb(36, 36, 85)), Bx(20, 44, 3, 60, rgb(109, 109, 85)), Bx(20, 42, 22, 4, rgb(109, 109, 85)), Bx(34, 46, 10, 3, C_YEL), Bx(0, 128, 40, 2, C_WHITE), Bx(80, 128, 40, 2, C_WHITE), Bx(160, 128, 40, 2, C_WHITE), Bx(240, 128, 40, 2, C_WHITE), Bx(196, 66, 80, 38, rgb(73, 73, 85)), Bx(196, 60, 80, 8, rgb(182, 73, 85)));
        news(t, 247, 74, "RADIO HUT", C_YEL, 52, 15); car(116, 124, true); if (tt > 8200 && tt < 10300) for (int i = 0; i < 5; i++) { const int a = 120 + i * 9; ln(t, a, 100, a + (i & 1 ? 6 : -6), 80 - (int)(tt / 60 % 9), C_CYAN, 2); }
        cast4(t, CAST_MADSCI, 74, 130, tt, 1.1f, tt >= 8200 && tt < 10300 ? VP::COVER : tt >= 4000 ? VP::HANDS_UP : VP::STARTLED, said(SB_W)); cast4(t, wear(O_REDWINGS), 188, 130, tt, 0.95f, said(SB_Y) ? VP::SCRATCH : VP::NONE, said(SB_Y));
        SET_(Bx(36, 108, 20, 13, C_INK), Bx(38, 110, 16, 9, rgb(109, 0, 0))); for (int i = 0; i < 3; i++) ci(t, 46 + (int)(sinf(tt / 300.0f + i) * 3), 102 - (int)((tt / 40 + i * 8) % 24), 3, rgb(109, 109, 170)); return;   // the bricked one
    }
    const bool hit = tt >= 17400; sky(t, 20, 112, zap || hit ? rgb(109, 109, 170) : rgb(0, 0, 0), rgb(36, 36, 85)); bx(t, 0, 112, 276, 88, rgb(36, 36, 85));
    for (int i = 0; i < 7; i++) t.fillEllipse(DX((int)(i * 47 + tt / 200) % 300 - 10), DY(26 + (i * 7) % 12), SX(30), SY(7), rgb(73, 73, 85));
    SET_(Bx(98, 66, 104, 48, rgb(146, 146, 170)), Up(94, 66, 112, 16, rgb(182, 182, 170)), Bx(104, 78, 7, 36, rgb(182, 182, 170)), Bx(121, 78, 7, 36, rgb(182, 182, 170)), Bx(138, 78, 7, 36, rgb(182, 182, 170)), Bx(155, 78, 7, 36, rgb(182, 182, 170)), Bx(172, 78, 7, 36, rgb(182, 182, 170)), Bx(189, 78, 7, 36, rgb(182, 182, 170)),
         Bx(126, 32, 48, 34, rgb(146, 146, 170)), Up(122, 32, 56, 12, rgb(109, 109, 170)), Ci(150, 50, 15, C_WHITE), Ci(150, 50, 13, rgb(255, 255, 170)), Bx(262, 74, 3, 60, rgb(73, 73, 85)), Ci(263, 74, 4, C_YEL));
    plainC(t, F_BLOCK, DX(150), DY(45), hit ? "100%" : "99%", SX(24), 9, C_INK);
    if (zap || hit) SET_(Ln(182, 20, 168, 26, C_YEL), Ln(168, 26, 176, 31, C_YEL), Ln(176, 31, 160, 38, C_YEL));
    // on the ledge, an end in each hand, and the gap between them
    const int j = (int)(sinf(tt / 120.0f) * 1.4f), gap = tt >= 15500 ? std::max(0, 14 - (int)(tt - 15500) / 130) : 14;
    cast4(t, CAST_MADSCI, 196, 67, tt, 0.62f, hit ? VP::STARTLED : VP::STRAIN, said(SB_W)); ln(t, 166, 40, 200 - gap, 46 + j, C_ORANGE, 3); SET_AT(200 - gap, 43 + j, Bx(0, 0, 8, 6, C_WHITE)); SET_AT(210 + gap / 3, 46 - j, Bx(0, 0, 8, 6, C_WHITE)); ln(t, 218 + gap / 3, 49 - j, 262, 76, hit ? C_YEL : C_ORANGE, 3);
    const int cx = tt < 13000 ? -60 : (int)((tt - 13000) / 21) - 50; if (cx > -50) { flames(t, 0, 128, cx - 2, 8, tt); flames(t, 0, 135, cx - 2, 8, tt + 90); if (cx < 276) car(cx, 132, false); }   // here he comes, at 2.4 gigahertz
    if (tt >= 18150) dark(t, C_WHITE);
}

// ---- the bill -------------------------------------------------------------------------------------
void parody(TFT_eSPI& t, uint8_t m, uint32_t tt) {
    static void (*const F[])(TFT_eSPI&, uint32_t) = { mPulp, mMactrix, mHackers, mBoonies, mHail, mSilicon, mArrested, mJurassic, mTagHome, mMission, mFactory };
    cue(m, tt); if (s_mute) s_cue = nullptr;
    if (m == MV_TEEN) mTeen(t, tt); else F[m - MV_PULP](t, tt);
    caption(t);
}
