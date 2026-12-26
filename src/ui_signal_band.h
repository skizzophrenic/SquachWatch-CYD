// SquachWatch-CYD - NEWSROOM: THE BAND.
//
// Kilowatt, the musical guest, is one guy. He plays a guitar made from a CYD;
// the drummer is the WiFi router, which hits something every time the board
// hears a packet. Five shots: the introduction, the song with its words, the
// solo (one note), the band (him, four times), and how it goes wrong tonight.
//
// Everything on the stage is a short list of shapes, and one function draws
// them all, moving parts too: a drawing call costs 40 bytes of flash, a line in
// a list costs 7.
#pragma once
constexpr uint32_t BEAT = 300;                                  // show ms: 100 beats a minute on the wall
constexpr uint16_t B_SONG = 4000, B_SOLO = 10900, B_FOUR = 15100, B_END = 19100;   // when each shot starts (BAND_MS: the lot)

// The words, four bars to a song, in SONGS' order.
const char* const WORDS[] = {
    "THERE IS NO SPOON|THERE IS A FORK|IT'S ON GITHUB|IT'S 40 COMMITS BEHIND",
    "EVERYBODY MOVED|TO CHANNEL %C|I'M STILL HERE|ON CHANNEL 6",
    "I OPENED THE FILE|IT WAS GARBAGE|I SAVED IT|AS GARBAGE 2",
    "THIS IS THE NOTE|HERE COMES THE BRIDGE|THERE IS NO BRIDGE|THIS IS THE NOTE",
    "I'VE SEEN THAT %T|I'VE SEEN THAT %T|THAT'S NOT A SONG|THAT'S AN ALERT",
    "I ASKED FOR JUMPERS|HE BROUGHT A CAR|NOT THAT KIND|NOT THAT KIND",
    "MESS WITH THE BEST|HE WORKS WEEKENDS|HE HAS A BADGE|HE PRINTED THE BADGE",
    "I GOT THE ROOT|I GOT THE ACCESS|I GOT THE BLUES|I LOST THE PASSWORD",
    "YOU WENT TO 5|5 IS FASTER|5 CAN'T DO WALLS|I DO WALLS",
    "THERE'S A TAG|IN YOUR BAG|IT'S NOT YOUR TAG|IT'S NOT YOUR BAG",
    "I FILLED OUT A FORM|THE BOX SAID BAND|I CHECKED THE BOX|I'M IN THE BAND",
};
static_assert(sizeof WORDS / sizeof *WORDS == SONGS_N, "every song needs its words");
const char* const B_HOSTIN[] = { "OUR GUEST IS|ONE GUY.|HE'S A BAND.", "11 SONGS.|ONE NOTE.|GOOD NOTE.", "HE BROUGHT A|CABLE. CHECK|THE CABLE.", "THE AMPS ARE|3D-PRINTED.|HE ISN'T." };
#if defined(SQW_AD_LAB)
int bandLab(const char* k, int d) { const char* e = getenv(k); return e ? atoi(e) : d; }
#else
inline int bandLab(const char*, int d) { return d; }
#endif
inline uint8_t bandSong() { return (uint8_t)(bandLab("BANDSONG", (s_loop * 7 + 3) % SONGS_N)); }
inline float hop(uint32_t T) { const float b = (float)(T % BEAT) / BEAT; return 4 * b * (1 - b); }   // 0 on the beat, 1 between two

// ---- shapes ----
enum : uint8_t { BOX = 0, DISC = 1, WORD = 2, INKED = 4, PULSE = 8, MOVE = 16, LEFT = 32 };
// BOX: a line, and how thick. DISC: where, and how big. WORD: where, the room it has, and which one. c: RGB332.
// INKED: an outline. PULSE: grows with the move. MOVE: the far end goes down with it (LEFT: when it is below nothing).
struct Shp { uint8_t op, c; int8_t x0, y0, x1, y1, w; };
void stick(TFT_eSPI& t, float x0, float y0, float x1, float y1, float w, uint16_t c, float o) {   // w thick, let out by o all round
    float ux = x1 - x0, uy = y1 - y0; const float q = 1 / (sqrtf(ux * ux + uy * uy) + 0.01f); ux *= q; uy *= q;
    x0 -= ux * o; y0 -= uy * o; x1 += ux * o; y1 += uy * o; w = w / 2 + o;
    if (w < 1) { t.drawLine(x0, y0, x1, y1, c); return; }
    ux *= w; uy *= w;
    t.fillTriangle(x0 - uy, y0 + ux, x1 - uy, y1 + ux, x1 + uy, y1 - ux, c); t.fillTriangle(x0 - uy, y0 + ux, x1 + uy, y1 - ux, x0 + uy, y0 - ux, c);
}
void shapes(TFT_eSPI& t, const Shp* d, int n, float x, float y, float k, float mv = 0, float s = 0) {   // s: how far it leans
    const float c = (s > 0 ? 0.957f : 1) * k; s *= k;
    for (; n > 0; n--, d++) {
        const uint8_t op = d->op; const float m = op & MOVE ? fmaxf(0, op & LEFT ? -mv : mv) : 0, a = d->y0 + (op & DISC ? m : 0), b = d->y1 + m;
        const float x0 = x + d->x0 * c + a * s, y0 = y + a * c - d->x0 * s; uint16_t col = t.color8to16(d->c);
        if (op & WORD) {
            static const char* const W3[] = { "KW", "KILOWATT", "GREATEST HIT" }; const char* const q = W3[d->w];
            const uint8_t f = sfFit(d->w ? F_NEWS : F_ROUND, q, d->x1 * k, d->y1 * k); if (sfW(q, f) <= d->x1 * k) sfNow(t, x0 - sfW(q, f) / 2, y0 - sfCap(f) / 2, q, col, f, -30000, 30000); continue;
        }
        for (int o = op & INKED ? TS : 0; o >= 0; o -= TS) {
            const uint16_t cc = o ? C_INK : col; const float g = o + (op & PULSE ? fabsf(mv) * k / 12 : 0);
            if (op & DISC) t.fillEllipse(x0, y0, d->x1 * k + g, d->y1 * k + g, cc); else stick(t, x0, y0, x + d->x1 * c + b * s, y + b * c - d->x1 * s, d->w * k, cc, o);
        }
    }
}
#define SHP(a) a, (int)(sizeof a / sizeof *a)

const Shp STACK[] = {                                            // two amps, and a head with one knob. It goes up to 13
    { INKED, 0x49, 0, -17, 42, -17, 33 }, { BOX, 0x24, 3, -17, 39, -17, 28 }, { DISC, 0, 21, -17, 13, 13, 0 }, { DISC | PULSE, 0x6D, 21, -17, 7, 7, 0 }, { DISC, 0, 21, -17, 3, 3, 0 },
    { INKED, 0x49, 0, -51, 42, -51, 33 }, { BOX, 0x24, 3, -51, 39, -51, 28 }, { DISC, 0, 21, -51, 13, 13, 0 }, { DISC | PULSE, 0x6D, 21, -51, 7, 7, 0 }, { DISC, 0, 21, -51, 3, 3, 0 },
    { INKED, 0xD5, 0, -75, 42, -75, 12 }, { DISC, 0, 34, -75, 4, 4, 0 }, { BOX, 0xFF, 34, -75, 37, -72, 1 }, { WORD, 0, 15, -75, 24, 11, 0 } };
const Shp AXE[] = {                                              // a CYD with a neck bolted on, and the arms that play it; in thirds of a Squachy unit
    { BOX, 0, -36, 9, -122, 18, 3 }, { BOX, 0x60, -7, -18, 55, -30, 7 }, { INKED, 0x88, 24, 0, 99, 0, 10 }, { INKED, 0x49, 98, 0, 120, 0, 17 },   // cable, strap, neck, head
    { BOX, 0xFA, 36, -5, 36, 5, 1 }, { BOX, 0xFA, 50, -5, 50, 5, 1 }, { BOX, 0xFA, 64, -5, 64, 5, 1 }, { BOX, 0xFA, 78, -5, 78, 5, 1 }, { BOX, 0xFA, 92, -5, 92, 5, 1 },
    { BOX, 0, 108, -9, 126, -21, 2 }, { BOX, 0, 108, 9, 126, 21, 2 },                                                       // it's a radio: two aerials
    { INKED, 0xF8, -36, 0, 27, 0, 45 }, { BOX, 0xB0, -36, 20, 27, 20, 4 },                                                  // the board, its screws, its screen
    { BOX, 0, -33, -18, -30, -18, 3 }, { BOX, 0, 21, -18, 24, -18, 3 }, { BOX, 0, -33, 15, -30, 15, 3 }, { BOX, 0, 21, 15, 24, 15, 3 }, { BOX, 0, -27, -1, 17, -1, 29 },
    { BOX | MOVE, 0x1C, -23, 10, -23, -4, 3 }, { BOX | MOVE, 0x1C, 1, 10, 1, -10, 3 }, { BOX | MOVE, 0x1C, 7, 10, 7, -6, 3 }, { BOX | MOVE, 0x1C, 13, 10, 13, -9, 3 },   // what he plays
    { BOX, 0xDB, -24, -3, 99, -3, 0 }, { BOX, 0xDB, -24, 0, 99, 0, 0 }, { BOX, 0xDB, -24, 3, 99, 3, 0 },
    { INKED | MOVE | LEFT, 0x22, 61, -16, 75, -1, 20 }, { DISC | INKED | MOVE | LEFT, 0x88, 75, -1, 11, 11, 0 },            // this hand has never moved
    { INKED | MOVE, 0x22, -8, -37, -7, -15, 20 }, { DISC | INKED | MOVE, 0x88, -7, -15, 11, 11, 0 } };                      // this one hits the strings
const Shp KIT[] = {                                              // a WiFi router, on drums; its aerials are the sticks
    { BOX, 0x20, -44, 0, 44, 0, 8 }, { BOX, 0xD0, -44, -3, 44, -3, 2 }, { BOX, 0x92, -36, -48, -36, -4, 2 }, { BOX, 0x92, 36, -48, 36, -4, 2 },
    { DISC | INKED, 0xF9, -36, -49, 12, 2, 0 }, { DISC | INKED, 0xF9, 36, -49, 12, 2, 0 }, { INKED, 0x49, -24, -50, 24, -50, 15 }, { BOX, 0x0C, -18, -50, 18, -50, 3 },
    { DISC | PULSE, 0x1C, -16, -50, 1, 1, 0 }, { DISC | PULSE, 0x1C, 0, -50, 1, 1, 0 }, { DISC | PULSE, 0x1C, 16, -50, 1, 1, 0 },
    { INKED, 0xA0, -25, -32, -5, -32, 12 }, { INKED, 0xA0, 5, -32, 25, -32, 12 }, { DISC, 0xFF, -15, -38, 10, 3, 0 }, { DISC, 0xFF, 15, -38, 10, 3, 0 },
    { INKED | MOVE | LEFT, 0xB7, -22, -54, -28, -78, 3 }, { INKED | MOVE, 0xB7, 22, -54, 28, -78, 3 },
    { DISC | INKED | PULSE, 0xA0, 0, -20, 17, 17, 0 }, { DISC | PULSE, 0xFF, 0, -20, 14, 14, 0 }, { WORD, 0, 0, -20, 24, 11, 0 } };
const Shp SLEEVE[] = {                                           // the record, and its cover: one note
    { DISC, 0, 88, -50, 46, 46, 0 }, { DISC, 0x49, 88, -50, 34, 34, 0 }, { DISC, 0, 88, -50, 33, 33, 0 }, { INKED, 0x42, 0, -50, 100, -50, 100 },
    { DISC, 0xF0, 50, -48, 30, 30, 0 }, { DISC, 0, 43, -36, 11, 9, 0 }, { BOX, 0, 52, -66, 52, -36, 5 }, { BOX, 0, 52, -62, 66, -52, 9 }, { WORD, 0xFF, 50, -89, 94, 17, 1 }, { WORD, 0xFC, 50, -9, 94, 14, 2 } };
const Shp PLUG[] = { { BOX, 0, -90, -3, 0, -5, 2 }, { BOX, 0, 0, -5, 14, -5, 10 }, { BOX, 0xB6, 14, -5, 22, -5, 6 }, { BOX, 0, 16, -5, 18, -5, 2 } };
const Shp SPECS[] = { { DISC, 0x08, -8, 0, 5, 5, 0 }, { DISC, 0x08, 8, 0, 5, 5, 0 }, { BOX, 0x1C, -10, 2, -7, -3, 1 }, { BOX, 0x1C, 6, 2, 9, -3, 1 } };   // just his glasses, in the dark
const Shp TRI[] = { { BOX, 0xFF, 27, -47, 18, -30, 2 }, { BOX, 0xFF, 18, -30, 36, -30, 2 }, { BOX, 0xFF, 36, -30, 27, -47, 2 } };
const Shp PHONE[] = { { BOX, 0, 23, -40, 23, -25, 7 }, { BOX, 0x1F, 23, -37, 23, -32, 5 } };
const Shp LIGHTER[] = { { BOX, 0x25, 0, 0, 0, 18, 5 }, { DISC, 0xF0, 0, 0, 3, 3, 0 }, { BOX | MOVE, 0xFC, 0, -2, 0, -10, 2 } };

// ---- the stage ----
// Kilowatt with his guitar, on the beat. Still: he has stopped, and his other hand has come off the neck.
void kilo(TFT_eSPI& t, int cx, int by, uint32_t now, float sc, uint32_t T, bool talking, bool still = false) {
    const float u = sc * K, h = still ? 0 : hop(T); by -= (int)(2 * h * u);
    squachy(t, CAST_BAND, cx, by, now, sc, talking, VP::STRUM);
    shapes(t, SHP(AXE), cx - 6 * u, by - 17 * u, u / 3, still ? -16 : 22 * h, 0.29f);
}
enum : uint8_t { DRUMS = 1, STILL = 2, DARK = 4, NEAR = 8, SING = 16, HE = 32 };
struct Shot { uint8_t fl, kx, hx, sc; const char* say; const char* role; };   // him at kx, the host at hx (320ths of the width, 0: not there), what is said (HE: he says it), the caption
enum : uint8_t { S_IN, S_REC, S_SONG, S_SING, S_BIG, S_DEAF, S_OH, S_NEW, S_AGAIN, S_DARK };
const Shot SHOT[] = {
    { STILL, 0, 80, 17, nullptr, "THE ENTIRE BAND" }, { STILL, 0, 80, 17, nullptr, "THE ENTIRE BAND" },
    { DRUMS | NEAR, 131, 0, 21, nullptr, nullptr }, { DRUMS | NEAR | SING, 131, 0, 21, nullptr, nullptr },
    { 0, 160, 0, 19, nullptr, "THE BIG FINISH" }, { STILL, 77, 253, 13, "CHARGE-ONLY|CABLE.", "UNPLUGGED" }, { STILL | HE, 77, 253, 13, "SO NOBODY|HEARD THAT.", "UNPLUGGED" },
    { DRUMS | NEAR | HE, 131, 0, 21, "HERE'S A|NEW ONE.", nullptr }, { DRUMS | NEAR, 131, 0, 21, nullptr, nullptr },
    { DARK | NEAR | HE, 86, 0, 16, "FOR COLONEL|PANIC.|LEGEND.", nullptr } };
void scene(TFT_eSPI& t, uint32_t now, uint32_t e, uint8_t i) {
    const Shot& s = SHOT[i]; const bool dark = s.fl & DARK, still = s.fl & STILL, up = W < H * 5 / 4; const float sc = s.sc * (up ? 0.07f : 0.1f);   // upright: smaller, so what he says fits over him
    const int B = H - STRIP_H, by = s.fl & NEAR ? B - SY(38) : H - ANCHOR_FEET, fy = by - SY(14), cw = SX(20), T = still ? 0 : e / BEAT;
    t.fillRect(0, 0, W, fy, dark ? rgb(0, 0, 36) : rgb(36, 0, 73));
    static const uint16_t LAMP[3] = { rgb(146, 36, 146), rgb(36, 73, 182), rgb(146, 73, 36) };
    for (int i = 0; i < 3; i++) { const int x = SX(i * 48 + 112); if (!dark || i == 1) t.fillTriangle(x, -SY(30), x - SX(40), fy, x + SX(40), fy, dark ? rgb(0, 36, 109) : i == T % 3 ? LAMP[T / 4 % 3] : rgb(73, 0, 109)); }
    t.fillRect(0, fy, W, B - fy, dark ? rgb(36, 36, 36) : rgb(109, 73, 36));                            // boards
    for (int i = -5; i <= 5; i++) t.drawLine(SX(160 + i * 36), fy, SX(160 + i * 53), B, C_INK);
    for (int i = 0; i < 2; i++) shapes(t, SHP(STACK), i ? W - cw - 42 * K : cw, fy, K, still ? 0 : 30 - 30 * hop(e));
    for (int i = 0; i < 8; i++) {                                 // the curtain
        const uint16_t c = i & 1 ? rgb(146, 0, 36) : rgb(219, 0, 36); const int f = SX(5) + 1;
        t.fillRect(i < 4 ? i * f : W - (i - 3) * f, 0, f, fy + SY(4), c); t.fillCircle(SX(i * 40 + 20), 0, SX(27), c);
    }
    if (s.fl & DRUMS) {                                           // it hits something whenever the board hears a packet
        packetTick(now); const float h = fmaxf(0, 38 - (now - s_pktAt) * 0.3f);
        shapes(t, SHP(KIT), SX(253), fy + SY(4), up ? K * 0.72f : K, !s_pkt[(s_pktI + PKT_N - 1) % PKT_N] ? 0 : s_pktI & 1 ? h : -h);
    }
    const bool he = s.fl & HE; const char* say = i ? s.say : B_HOSTIN[bandSong() % 4];
    if (s.kx) kilo(t, SX(s.kx), by, now, sc, dark ? e / 2 : e, he || s.fl & SING, still);
    if (s.hx) squachy(t, castHost(), SX(s.hx), by, now, sc, say && !he, VP::NONE);
    if (say) bubble(t, say, Spk{ SX(he ? s.kx : s.hx), by, sc }, 0);
    if (s.role) lowerThird(t, e, 200, "KILOWATT", s.role, nullptr, C_PINK);
}
// The credit in the corner, as music television did it.
void bandCredit(TFT_eSPI& t, const char* again) {
    char q[40]; snprintf(q, sizeof q, "\"%s\"%s", SONGS[bandSong()], again);
    const char* const L[] = { "SQUACHWARE RECORDS", "GREATEST HIT", q, "KILOWATT" }; int y = H - STRIP_H - SY(5);
    for (const char* s : L) { const uint8_t c = sfFit(F_NEWS, s, SX(240), 13); y -= sfLine(c); ftOutline(t, SX(26), y, s, C_WHITE, C_INK, c); }
}
// The words, one line a bar: they fill in as he sings them, and a ball keeps the beat.
void bandWords(TFT_eSPI& t, uint32_t e) {
    char a[48], b[48]; fillLine(piece(WORDS[bandSong()], e / (BEAT * 4), a, sizeof a), s_guestN ? &s_guest[0] : nullptr, b, sizeof b);
    const uint8_t c = sfFit(F_ROUND, b, W - SX(16), 19); const int h = sfCap(c) + SY(10), y = H - STRIP_H - h, w = sfW(b, c), x = (W - w) / 2, at = x + (int)(e % (BEAT * 4)) * w / (int)(BEAT * 4);
    bar(t, 0, y, W, h, C_INK); ft(t, x, y + SY(5), b, C_WHITE, c); ftClip(t, x, y + SY(5), b, C_YEL, c, 0, at);
    for (int o = 1; o >= 0; o--) t.fillCircle(at, y - SY(3) - (int)(hop(e) * SY(13)), SY(4) + o, o ? C_INK : C_PINK);
}
void bandSolo(TFT_eSPI& t, uint32_t now, uint32_t e) {
    constexpr int BAD = 15, HALF = BEAT / 2; const int B = H - STRIP_H, ty = B - SY(56), g = SY(9), px = SX(64), k = e / HALF; const bool oops = k >= BAD && k < BAD + 5;
    t.fillRect(0, 0, W, ty, oops ? rgb(73, 0, 0) : rgb(0, 0, 73)); if (!oops) speed(t, now, 14, 0, ty, rgb(0, 73, 182));
    kilo(t, SX(138), ty + SY(21), now, slim() ? 2.35f : 3.0f, e, !oops, oops);
    bar(t, 0, ty, W, B - ty, C_INK); for (int i = 1; i < 7; i++) t.drawFastHLine(0, ty + i * g - 3, W, rgb(109, 109, 146));      // the tab: six strings, and he uses one
    t.fillRect(px - 1, ty, 3, B - ty, C_PINK);
    const uint8_t nc = sf(F_ROUND, 13); const int cap = sfCap(nc), w = sfW("0", nc), step = std::max(SX(26), w + 9);
    for (int i = 0; i < 28; i++) {
        const bool bad = i == BAD; const int x = px + (i * HALF - (int)e) * step / HALF - w / 2, y = ty + (bad ? 2 : 5) * g - 3 - cap / 2;
        if ((i > BAD && i < BAD + 5) || x < -20 || x > W) continue;   // he needs a moment
        bar(t, x - 2, y, w + 4, cap, C_INK); ft(t, x, y, bad ? "1" : "0", bad ? C_RED : i <= k ? C_YEL : C_WHITE, nc);
    }
    char b[32]; snprintf(b, sizeof b, oops ? "THAT'S NOT IT" : "SAME NOTE x%d", k < BAD ? k + 1 : k - BAD - 4);
    const uint8_t c = sfFit(F_SHOUT, b, SX(192), 20); ftOutline(t, W - sfW(b, c) - 8, ty - sfCap(c) - 7, b, oops ? C_RED : C_YEL, C_INK, c, 2);
}
void bandFour(TFT_eSPI& t, uint32_t now, uint32_t e) {
    const int w = W / 2, h = (H - STRIP_H) / 2, lh = SY(8) + 8; static const uint8_t BG[] = { 0xA1, 0x0E, 0x0C, 0x88 }; static const char* const JOB[] = { "GUITAR", "BASS", "TRIANGLE", "MANAGER" };
    bar(t, 0, 0, W, H - STRIP_H, C_INK);
    for (int i = 0; i < 4 && e >= i * BEAT * 2; i++) {
        const int x = (i & 1) * w, y = i / 2 * h, cx = x + SX(70), by = y + h + 5; const float sc = std::min(1.25f, w / (62 * K));
        if (!clipOn(t, x, y, w - 2, h)) vpSet(t, x, y, w - 2, h);
        t.fillRect(x, y, w, h, t.color8to16(BG[i]));
        if (i < 2) kilo(t, cx, by, now, sc, e + i * BEAT / 2, false);
        else { squachy(t, CAST_BAND, cx, by, now, sc, i > 2, i > 2 ? VP::POINT : VP::PUMP); shapes(t, i > 2 ? PHONE : TRI, 5 - i, cx, by, sc * K); }
        clipOff(t);
        char b[28]; snprintf(b, sizeof b, i == 2 && e / BEAT % 4 == 3 ? "TING" : W < 300 ? "%s" : "%s: KILOWATT", JOB[i]);
        bar(t, x, y + h - lh, w - 2, lh, C_INK); lblC(t, x + w / 2, y + h - lh / 2, b, C_WHITE, w - 10);
    }
}
void bandOver(TFT_eSPI& t, uint32_t now, uint32_t e) {
    const int B = H - STRIP_H, how = bandLab("BANDEND", hash32(s_loop * 61u + 5) & 3);
    if (how == 0) {                                               // the amps ask for more than the cable has
        if (e < 1300) { scene(t, now, e, S_BIG); return; }
        t.fillRect(0, 0, W, B, C_INK); static const char* const LOG[] = { "Brownout detector", "was triggered", "rst:0xf", "band will restart" };
        for (int i = 0; i < 4; i++) if (e > 1500u + i * 250) txt(t, 8, SY(14) + 15 + i * 11 * TS, LOG[i], C_GRN, TS);
        if (e > 1500) shapes(t, SHP(SPECS), W / 2, SY(144), 1.9f * K);
        if (e > 2700) plainC(t, F_ROUND, W / 2, SY(168), "THAT'S HOW IT ENDS.", W - 16, 17, C_WHITE);
    } else if (how == 1) {                                        // the host finds out why it was so quiet
        scene(t, now, e, e > 2400 ? S_OH : S_DEAF); shapes(t, SHP(PLUG), SX(154), H - ANCHOR_FEET, 2 * K);
    } else if (how == 2) {                                        // the encore is the song
        scene(t, now, e, e < 2100 ? S_NEW : S_AGAIN); if (e >= 2100) bandCredit(t, " AGAIN");
    } else {                                                      // the quiet one, and it is meant: the room holds its lights up
        scene(t, now, e, S_DARK); for (int i = 0; i < 9; i++) shapes(t, SHP(LIGHTER), SX(i * 36 + 16) + sinf(now * 0.0022f + i) * 5, B - SY(15 + i * 5 % 9), K, (now / 90 + i) & 3);
    }
}
void segBand(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t e) {
    if (e < B_SONG) {
        scene(t, now, e, e > 1900 ? S_REC : S_IN);
        if (e > 1900) shapes(t, SHP(SLEEVE), SX(173), H - ANCHOR_FEET - 4 + (1 - out3(prog(e, 1900, 2300))) * SY(150), std::min(0.8f * K, W / 320.0f));
    } else if (e < B_SOLO) {
        e -= B_SONG; const bool sing = e >= 2100; scene(t, now, e, sing ? S_SING : S_SONG);
        if (sing) bandWords(t, e - 2100); else bandCredit(t, "");
    } else if (e < B_FOUR) bandSolo(t, now, e - B_SOLO);
    else if (e < B_END) bandFour(t, now, e - B_FOUR);
    else bandOver(t, now, e - B_END);
    bug(t, now); live(t, now, "LIVE", C_RED);
    strip(t, eng, now);
}
