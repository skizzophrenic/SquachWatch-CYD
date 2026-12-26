// SquachWatch-CYD -- the DIGITAL RAIN background: a piece of theme.cpp, included once, inside namespace Theme.
//
// A column remembers where its head is and what sort it is. The letters are not
// kept anywhere: which one stands in a place is worked out from the column, the
// row and the time, so it stays as the head falls past, and now and then turns
// into another by itself.
namespace bgst_rain {
static const uint8_t NPOP = 5, NSPLASH = 6;
struct Col { int16_t y; uint8_t depth, bits; };                 // bits: how long (3), beats since it stepped (3), a surge
struct State {
    Col      col[MAX_COLS] = {};
    int16_t  popY[NPOP] = {};
    uint8_t  popCol[NPOP] = {}, popAge[NPOP] = {};              // a letter that comes off and drifts up
    uint8_t  splCol[NSPLASH] = {}, splAge[NSPLASH] = {};        // where a head has just gone out at the bottom
    int16_t  cols = -1, redCol = -1;
    uint32_t boltAt = 0, boltNext = 0, sweepAt = 0, tearAt = 0, tearNext = 0, redFrom = 0, redNext = 0;
};
}  // namespace bgst_rain

// Red glyph: main.cpp says each frame whether the unlock may still be offered,
// and it lapses by itself when nothing has said so for half a second.
static bool     s_redGlyphOn = false;
static uint32_t s_redGlyphSaid = 0;
static int      s_redX = 0, s_redY = 0;
static uint32_t s_redAt = 0;                                    // when it was last drawn: the tap needs a fresh one
static bool     s_redPending = false;
void setRedGlyph(bool on) { s_redGlyphOn = on; s_redGlyphSaid = millis(); }

static const char RAIN_GLYPHS[] = "01" "ABCDEFGHIJKLMNOPQRSTUVWXYZ" "!@#$%^&*<>{}[]/\\|+=~" "SASQUACH";
static const int  RAIN_STEP = 5, RAIN_SHORT = 17;               // pixels a column, and its shortest trail
// The letter in row `at` of a column. Each changes on its own beat of 16.
static char rainLetter(uint32_t at, uint32_t beat) {
    uint32_t h = at * 2654435761u;
    h ^= h >> 15;
    h = (h + ((beat + (h & 15)) >> 4)) * 2246822519u;
    return RAIN_GLYPHS[(h >> 16) * (sizeof RAIN_GLYPHS - 1) >> 16];
}
static inline uint32_t rainRow(int i, int y) { return (uint32_t)i * 40503u + (uint32_t)((y + 2048) >> 3); }

static void rainDrop(bgst_rain::Col& c, int y) {
    const bool surge = random(0, 14) == 0;
    c.depth = surge ? 255 : (uint8_t)random(0, 256);
    c.bits  = (uint8_t)(surge ? 64 | (MAXTRAIL - RAIN_SHORT) : random(0, MAXTRAIL - RAIN_SHORT + 1));
    c.y     = (int16_t)y;
}

void drawDigitalRain(TFT_eSPI& t, uint32_t now, int yStart, int yEnd, bool advance) {
    now = kitBeat(now);
    const int steps = kitSteps(now, 2);                          // all of it moves on every second beat, and in between nothing is sent
    if (!steps) advance = false;
    using namespace bgst_rain;
    State& S = bgState<State>(BGS_RAIN);
    KitPen pen(t);
    const int w = pen.w, cols = w / RAIN_STEP < MAX_COLS ? w / RAIN_STEP : MAX_COLS;
    const uint32_t beat = now / (2 * ANIM_REF_MS);
    // Near rain is bright and fast, far rain dim and slow, and a colour goes with each.
    const uint16_t HUES[4] = { VAPOR_PURPLE, CYAN, GREEN, VAPOR_PINK };
    const auto trail = [](const Col& c) { return RAIN_SHORT + (c.bits & 7); };
    const auto pace  = [](const Col& c) { return c.bits & 64 || c.depth >= 216 ? 1 : c.depth >= 70 ? 2 : 3; };
    if (S.cols != cols) {
        for (int i = 0; i < cols; i++) { rainDrop(S.col[i], (int)random(yStart, yEnd)); S.col[i].bits |= (uint8_t)(random(0, pace(S.col[i])) << 3); }
        if (S.cols < 0) S.boltNext = now + (uint32_t)random(14000, 32000);
        S.cols = (int16_t)cols;
    }
    if (advance) {
        if (now >= S.boltNext) { S.boltAt = now; S.boltNext = now + (uint32_t)random(14000, 32000); }
        if (now - S.sweepAt >= 10000u) S.sweepAt = now;
        if (now >= S.tearNext) { S.tearAt = now; S.tearNext = now + 5000u + (uint32_t)random(0, 9000); }
    }
    // Lightning: all of it lifts, once in a while. The sweep: a bright bar that
    // goes down the screen, and what it passes leans. The tear: the bottom two
    // rows jump sideways.
    const uint32_t boltAge = now - S.boltAt, sweepAge = now - S.sweepAt;
    const int  bolt   = S.boltAt && boltAge < 140 ? 160 - (int)(boltAge * 160 / 140) : 0;
    const int  rollAt = S.sweepAt && sweepAge < 1200 ? yStart - 40 + (int)((uint32_t)(yEnd - yStart + 80) * sweepAge / 1200) : -30000;
    const bool tearOn = S.tearAt && now - S.tearAt < 260u;
    const int  tearY  = yEnd - 14, tearDx = tearOn ? (int)((beat * 2654435761u) >> 28) - 7 : 0;
    int sqCx = 0, sqHalf = 0, sqTop = 0, sqBot = 0;
    const bool sqHere = Squachy::lastFootprint(sqCx, sqHalf, sqTop, sqBot);

    // ---- the red one: picked from the columns just come in at the top, clear of
    // Squachy, and ridden down.
    const bool redHere = s_redGlyphOn && s_redGlyphSaid && (uint32_t)(millis() - s_redGlyphSaid) < 500u;
    if (!redHere) S.redCol = -1;
    else if (advance) {
        if (S.redCol >= 0 && (S.redCol >= cols || S.col[S.redCol].y - 16 >= yEnd || now - S.redFrom > 12000u)) S.redCol = -1;
        if (S.redCol < 0) {
            if (!S.redNext) S.redNext = now + 20000u + (uint32_t)random(0, 20000);
            else if (now >= S.redNext) {
                int best = -1;
                for (int i = 0; i < cols; i++) {
                    if (S.col[i].y < yStart + 16 || S.col[i].y > yStart + 70) continue;
                    if (sqHere && abs(3 + i * RAIN_STEP - sqCx) < sqHalf + 18) continue;
                    if (best < 0 || pace(S.col[i]) > pace(S.col[best])) best = i;       // the slowest is the easiest to hit
                }
                if (best >= 0) { S.redCol = (int16_t)best; S.redFrom = now; S.redNext = now + 30000u + (uint32_t)random(0, 30000); }
            }
        }
    }

    // ---- fall
    if (advance) for (int i = 0; i < cols; i++) {
        Col& c = S.col[i];
        const int tick = (c.bits >> 3 & 7) + steps;
        if (tick < pace(c)) { c.bits = (uint8_t)((c.bits & ~56) | tick << 3); continue; }
        c.bits &= (uint8_t)~56;
        c.y = (int16_t)(c.y + 8);
        if (c.y >= yEnd - 8 && c.y < yEnd) {
            int slot = 0;
            for (int k = 1; k < NSPLASH; k++) if (S.splAge[slot] && (!S.splAge[k] || S.splAge[k] > S.splAge[slot])) slot = k;
            S.splCol[slot] = (uint8_t)i; S.splAge[slot] = 1;
        }
        if (random(0, 90) == 0 && c.y > yStart + 20 && c.y < yEnd - 20)
            for (int k = 0; k < NPOP; k++) if (!S.popAge[k]) { S.popCol[k] = (uint8_t)i; S.popY[k] = c.y; S.popAge[k] = 1; break; }
        if (c.y > yEnd + trail(c) * 8) rainDrop(c, yStart - (int)random(0, 48));
    }

    // ---- draw. Every shade a letter can have is worked out once, in 32 steps a
    // colour; the panel has fewer than that.
    t.fillRect(0, yStart, w, yEnd - yStart, BG);
    const uint8_t bg8 = c8of(BG);
    uint8_t tint[4][32], pale[32];
    for (int k = 0; k < 32; k++) {
        for (int c = 0; c < 4; c++) tint[c][k] = blend8(BG, HUES[c], k * 8 + (k >> 2));
        pale[k] = blend8(BG, WHITE, k * 8 + (k >> 2));
    }
    int redX = -1, redY = 0;
    for (int i = 0; i < cols; i++) {
        const Col& c = S.col[i];
        const uint8_t* const shade = tint[c.depth >> 6];
        const int  len = trail(c), xBase = 3 + i * RAIN_STEP;
        const bool surge = c.bits & 64;
        const uint32_t deep = 170u + c.depth * 85u / 255u, row = rainRow(i, c.y);
        // It parts round Squachy, and is dimmer behind him.
        int sqPush = 0, sqKeep = 256;
        if (sqHere) {
            const int d = xBase - sqCx, a = d < 0 ? -d : d;
            if (a < sqHalf + 10) {
                const int strength = ((sqHalf + 10) - a) * 255 / (sqHalf + 10);
                sqPush = ((d < 0 ? -1 : 1) * strength * 7) / 255;
                sqKeep = 256 - strength * 3 / 4;
            }
        }
        // The head is pale, the trail falls away as the square of what is left of it.
        const int hot = surge ? 3 : 1;
        const uint32_t fall = (((surge ? 245u : 225u) * deep / 255u) << 16) / (uint32_t)((len - hot) * (len - hot));
        for (int j = 0; j < len; j++) {
            const int ry = c.y - j * 8;
            if (ry < yStart || ry >= yEnd) continue;
            const int rd = ry - rollAt;
            int x = xBase + sqPush;
            if (rd >= 0 && rd < 4)     x += 5 - rd;
            if (tearOn && ry >= tearY) x += tearDx;
            uint32_t a = j < hot ? deep : fall * (uint32_t)((len - j) * (len - j)) >> 16;
            if (ry < yStart + 16) a = a * (uint32_t)(ry - yStart) >> 4;             // out of the dark at the top
            if (sqKeep < 256 && ry >= sqTop && ry <= sqBot) a = a * (uint32_t)sqKeep >> 8;
            uint8_t fg, bg;
            if (j < hot) {
                if (rd >= -5 && rd < 0) a /= 7u;
                fg = pale[a >> 3];
                bg = shade[(a >> 3) / (surge ? 3u : 4u)];
            } else {
                if (rd >= -5 && rd < 0) a = a * 22u >> 8;
                fg = shade[a >> 3];
                bg = j <= hot + 1 ? shade[a / 48u] : bg8;
                int lift = bolt;
                if (rd >= 0 && rd < 18) { const int rl = rd < 3 ? 225 : 150 - (rd - 3) * 10; if (rl > lift) lift = rl; }
                if (lift) fg = blend8(blend(BG, HUES[c.depth >> 6], (uint16_t)a), WHITE, lift);
                else if (fg == bg8 && bg == bg8 && i != S.redCol) continue;         // too dim to be there at all
            }
            pen.letter(x, ry, rainLetter(row - (uint32_t)j, beat), fg, bg);
            if (i == S.redCol && j == 2) { redX = x; redY = ry; }
        }
    }
    // The red one, twice the size, over its own column.
    const auto big = [&](int size, int x, int y, char c, uint16_t fg, uint16_t bg) {
        const char s[2] = { c, 0 };
        t.setTextSize(size); if (fg == bg) t.setTextColor(fg); else t.setTextColor(fg, bg); t.setCursor(x, y); t.print(s); t.setTextSize(1);
    };
    if (redX >= 0) {
        big(2, redX - 3, redY - 4, rainLetter(rainRow(S.redCol, redY), 0), (uint16_t)0xF945, (uint16_t)0x5800);
        s_redX = redX + 3; s_redY = redY + 4; s_redAt = now ? now : 1;
    }
    for (int k = 0; k < NPOP; k++) {
        if (S.popAge[k] && advance && (S.popAge[k] = (uint8_t)(S.popAge[k] + 2)) > 15) S.popAge[k] = 0;
        const int age = S.popAge[k], sz = age < 5 ? 1 : age < 10 ? 2 : 3, i = S.popCol[k];
        if (!age) continue;
        const uint16_t c = blend(BG, HUES[S.col[i].depth >> 6], (uint16_t)(235 - age * 15));
        big(sz, 3 + i * RAIN_STEP - (sz - 1) * 3, S.popY[k] - age - (sz - 1) * 4, rainLetter(rainRow(i, S.popY[k]), 0), c, c);
    }
    for (int k = 0; k < NSPLASH; k++) {
        if (S.splAge[k] && advance && (S.splAge[k] = (uint8_t)(S.splAge[k] + 2)) > 8) S.splAge[k] = 0;
        const int age = S.splAge[k], x = 3 + S.splCol[k] * RAIN_STEP;
        if (!age) continue;
        const uint8_t c = blend8(BG, HUES[S.col[S.splCol[k]].depth >> 6], 200 - age * 24);
        pen.line(x - age * 2, yEnd - 2, age * 2, c); pen.line(x + 1, yEnd - 2, age * 2, c);
    }
}
