// ---- MOVIE NIGHT: the rest of the features ------------------------------------------------------
// Included by ui_signal_riff.h, inside its namespace, after the first five
// movies. A movie for each kind of catch that had none, two made from the
// room itself, six for the CREATURE DOUBLE FEATURE, and the gags any movie
// can catch: a clapperboard, a boom mic dipping into the shot, the film
// snapping, a sequel nobody asked for.
//
// The cast is ours: Squachy in the outfits and in mixes of them (a second
// outfit's top worn over the first), and the pets in colour on the screen
// while their shadows sit in the row.
//
// Each new movie has a script: lines the row says, in order, each no
// earlier than its beat, so the jokes land on the gags.

enum Movie : uint8_t { MV_ROUTER = 0, MV_TAG, MV_DRONES, MV_POLE, MV_DOLPHIN,
                       MV_GLASSES, MV_EAR, MV_WARDRIVE, MV_DOORBELL, MV_SMOKE, MV_LORA, MV_BLOB, MV_QUIET, MV_SPACE,
                       MV_FLASH99, MV_CABLE,   // the builder's stories: a campfire tale, a narrated family disaster
                       MV_BRIDE, MV_MUMMY, MV_PASSWORD, MV_GUESTNET, MV_WOLF, MV_MOTH, MV_N };
constexpr uint8_t MV_CREATURE0 = MV_BRIDE, CREATURE_N = MV_N - MV_BRIDE;

// The mixes: new characters made of two outfits.
constexpr Costume CAST_INFLUENCER = { O_ONE, O_9000 };       // the glasses, the hair
constexpr Costume CAST_WARDRIVER  = { O_CAPTAIN, O_ONE };    // the cap, the shades
constexpr Costume CAST_CAPTJAWS   = { O_SHARK, O_CAPTAIN };  // a shark in a captain's hat
constexpr Costume CAST_MADSCI     = { O_PLAIN, O_9000 };     // the hair, standing up
constexpr Costume CAST_BRIDE      = { O_UNICORN, O_CHROME }; // a mane and chrome wings
constexpr Costume CAST_EXPLORER   = { O_PARKA, O_CAPTAIN };
constexpr Costume CAST_VOIDWOLF   = { O_WOLF, O_VOID };      // the pelt, and the eye
constexpr Costume CAST_HOST_GHOUL = { O_SHAMBLER, O_YZZERD };// the creature feature's host

inline int petK() { const int k = (int)(2 * K + 0.5f); return k < 2 ? 2 : k; }
// The movies' ground: high enough that the row's heads never hide the action.
inline int mGy() { return stageB() - SY(14); }
// faceLeft: the pet is walking right to left (the art faces right). Never let one walk backwards.
inline void pet(TFT_eSPI& t, Squachy::PetId p, int cx, int by, uint32_t now, bool talking = false, int k = 0, bool faceLeft = false) {
    Pet::drawCameo(t, (uint8_t)p, cx, by, k ? k : petK(), now, talking, false, nullptr, faceLeft);
}

// ---- small pieces ---------------------------------------------------------------------------------
void houseAt(TFT_eSPI& t, int x, int base, int w, int h, uint16_t wall, uint16_t roof, bool lit) {
    t.fillRect(x, base - h, w, h, wall);
    t.fillTriangle(x - SX(4), base - h, x + w / 2, base - h - w * 45 / 100, x + w + SX(4), base - h, roof);
    t.fillRect(x + w * 62 / 100, base - h * 55 / 100, w * 22 / 100, h * 55 / 100, rgb(42, 26, 18));
    t.fillRect(x + w * 14 / 100, base - h * 75 / 100, w * 30 / 100, h * 30 / 100, lit ? rgb(255, 216, 138) : rgb(51, 48, 74));
}
void ringsAt(TFT_eSPI& t, int cx, int cy, uint32_t tt, uint16_t c, int n, int maxR, float a0, float a1) {
    for (int i = 0; i < n; i++) { const int rr = (int)((tt / 25 + i * (maxR / n)) % maxR) + 4; dotArc(t, cx, cy, rr * H / 240, a0, a1, c); }
}
void tagAt(TFT_eSPI& t, int x, int y, int r) { t.fillCircle(x, y, r, rgb(244, 244, 246)); t.fillCircle(x, y, r * 4 / 10, rgb(200, 200, 208)); t.drawCircle(x, y, r, rgb(150, 150, 160)); }
void moonAt(TFT_eSPI& t, int x, int y, int r, uint16_t sky) { t.fillCircle(x, y, r, rgb(246, 238, 200)); t.fillCircle(x + r / 3, y - r / 4, r / 5, rgb(220, 212, 176)); t.fillCircle(x - r / 3, y + r / 3, r / 6, rgb(220, 212, 176)); (void)sky; }
void tree(TFT_eSPI& t, int x, int base, int h, uint16_t c) {
    t.fillRect(x - SX(2), base - h / 3, SX(4), h / 3, c);
    for (int i = 0; i < 3; i++) { const int w = SX(12) - i * SX(3); t.fillTriangle(x - w, base - h / 3 - i * h / 5, x + w, base - h / 3 - i * h / 5, x, base - h + i * h / 8, c); }
}
// The left-aligned small type the movies use for their own signs and counters.
inline void small(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int px = 10) { ft(t, x, y, s, c, sf(F_NEWS, px)); }
inline int smallW(const char* s, int px = 10) { return sfW(s, sf(F_NEWS, px)); }

// The crew's boom mic dips into the top of the shot, and back out.
void boomMic(TFT_eSPI& t, uint32_t tt, uint32_t at, int x) {
    const float p = prog(tt, at, at + 2200); if (p <= 0 || p >= 1) return;
    const int d = (int)(sinf(p * 3.14159f) * SY(26));
    t.fillRect(x - 1, scrY(), 3, d, rgb(70, 70, 76));
    t.fillRoundRect(x - SX(8), scrY() + d - 2, SX(16), SY(10), SY(4), rgb(120, 120, 128));
    for (int i = 0; i < 3; i++) t.drawFastHLine(x - SX(6), scrY() + d + i * 3, SX(12), rgb(84, 84, 92));
}
// The clapperboard, at the top of every feature: open, then shut.
void clapper(TFT_eSPI& t, uint32_t tt, uint32_t take) {
    if (tt >= 1500) return;
    const int w = SX(100), h = SY(56), x = W / 2 - w / 2, y = scrY() + SY(34) - (tt > 1150 ? (int)((tt - 1150) * SY(80) / 350) : 0);
    const bool shut = tt >= 800;
    t.fillRect(x, y + SY(12), w, h - SY(12), rgb(22, 22, 26)); t.drawRect(x, y + SY(12), w, h - SY(12), rgb(230, 230, 230));
    t.drawFastHLine(x + 2, y + SY(28), w - 4, rgb(120, 120, 120)); t.drawFastVLine(x + w / 2, y + SY(28), h - SY(28), rgb(120, 120, 120));
    const int sy = shut ? y + SY(4) : y - SY(4);
    for (int i = 0; i < 8; i++) {
        const int sx = x + i * w / 8; const uint16_t c = (i & 1) ? rgb(22, 22, 26) : rgb(236, 236, 236);
        const int lift = shut ? 0 : (8 - i) * SY(2);
        t.fillRect(sx, sy - lift, w / 8 + 1, SY(8), c);
    }
    t.fillRect(x, y + SY(4), w, SY(8), rgb(236, 236, 236));
    for (int i = 0; i < 8; i += 2) t.fillRect(x + i * w / 8 + SX(3), y + SY(4), w / 8, SY(8), rgb(22, 22, 26));
    char tk[16]; snprintf(tk, sizeof tk, "TAKE %lu", (unsigned long)take);
    small(t, x + SX(5), y + SY(16), "SQUACHWATCH", rgb(236, 236, 236), 10);
    small(t, x + SX(5), y + SY(32), "SCENE 1", rgb(236, 236, 236), 10);
    small(t, x + w / 2 + SX(5), y + SY(32), tk, rgb(236, 236, 236), 10);
    if (tt >= 800 && tt < 900) t.drawRect(x - 2, y - 2, w + 4, h + 4, C_WHITE);
}

// ---- the movies -----------------------------------------------------------------------------------
// tt is the movie's own time. Each hands back a label for the screen, or none.

// I WAS A TEENAGE LIVESTREAM (smart glasses): a 50-foot influencer rises over
// the city, phone up; the chat scrolls; the battery dies.
MovieLabel mGlasses(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(18, 10, 46), rgb(74, 30, 90)); starsIn(t, 40, tt);
    const bool ended = tt >= 17500;
    const float rise = ended ? 1.0f - out3(prog(tt, 17500, 20500)) : out3(prog(tt, 1200, 6000));
    const float sc = 2.3f; const int full = (int)(62 * sc * K);
    const int cx = scrX() + scrW() * 32 / 100, feet = gy + full - (int)(rise * (gy - scrY() - SY(10)));   // his head stops just under the top of the screen
    squachy(t, CAST_INFLUENCER, cx, feet, tt, sc, (tt / 700) & 1, ended ? VP::SAD : (tt > 9000 && tt < 11500) ? VP::DANCE : VP::SELFIE);
    skyline(t, gy, rgb(14, 8, 24), true, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(58, 42, 72));
    // REC, the count, the chat
    if (!ended && (tt / 600) % 2 == 0) t.fillCircle(scrX() + SX(9), scrY() + SY(9), SY(3), C_RED);
    if (!ended) small(t, scrX() + SX(16), scrY() + SY(4), "REC", C_RED);
    char cnt[24]; snprintf(cnt, sizeof cnt, "%lu WATCHING", (unsigned long)(ended ? 0 : 1200 + tt / 23));
    const int pw = SX(92), px = scrX() + scrW() - pw - SX(4), py = scrY() + SY(18), ph = SY(70);
    small(t, px + pw - smallW(cnt), scrY() + SY(4), cnt, C_WHITE);
    t.fillRect(px, py, pw, ph, rgb(10, 6, 20)); t.drawRect(px, py, pw, ph, rgb(90, 60, 120));
    if (ended) { lblC(t, px + pw / 2, py + ph / 2 - SY(8), "CHAT IS", C_MUTE, pw - 4); lblC(t, px + pw / 2, py + ph / 2 + SY(6), "OFFLINE", C_MUTE, pw - 4); }
    static const char* const CHAT[] = { "FIRST", "W", "IS THAT MY HOUSE", "SAY HI TO MOM", "HE'S SO TALL", "DANCE DANCE", "LIKE + SUB", "BATTERY 3%", "W W W", "RIP" };
    const int step = (int)(tt / 1100), LH = SY(13);
    for (int i = 0; i < 5 && !ended; i++) {
        const int k = step - i; if (k < 0) break;
        const int y = py + ph - SY(13) - i * LH; if (y < py + 2) break;
        small(t, px + SX(4), y, CHAT[(k > 9 ? 9 : k)], (k & 1) ? rgb(120, 220, 255) : rgb(255, 200, 120), 9);
    }
    if (ended) { const int bx = scrX() + SX(8), bw = px - bx - SX(8);
                 t.fillRect(bx, scrY() + SY(20), bw, SY(34), rgb(20, 0, 10)); t.drawRect(bx, scrY() + SY(20), bw, SY(34), C_RED);
                 lblC(t, bx + bw / 2, scrY() + SY(30), "STREAM ENDED", C_RED, bw - 6); lblC(t, bx + bw / 2, scrY() + SY(44), "LOW BATTERY", C_WHITE, bw - 6); }
    return { nullptr, 0, 0 };
}

// THE EAR THAT NEVER SLEPT (recorders): an ear on a lamppost, T0@$TY and
// M3@TY gossiping under it, the moth listening in, and a sneeze.
static const char* const EAR_BITS[] = { "...MY PIN IS...", "...THE SANDWICH...", "...ABOUT GARY...", "...SHH...", "...DON'T TELL..." };
MovieLabel mEar(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(14, 58, 74), rgb(106, 168, 160)); skyline(t, gy, rgb(10, 40, 48), false, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(74, 90, 94)); t.fillRect(scrX(), gy, scrW(), 2, rgb(106, 122, 126));
    const int px = scrX() + SX(70);
    t.fillRect(px - 2, scrY() + SY(46), SX(5), gy - scrY() - SY(46), rgb(30, 36, 40)); t.fillRect(px - SX(8), gy - SY(4), SX(17), SY(4), rgb(30, 36, 40));
    t.fillRect(px - SX(34), scrY() + SY(96), SX(34), SY(3), rgb(30, 36, 40));   // an arm for the moth
    const int heard = (int)(tt / 3600); const float big = 1.0f + 0.07f * (heard > 5 ? 5 : heard);
    const bool sneeze = tt >= 19500 && tt < 21500;
    const int ex = px + 2 + (sneeze ? (int)(sinf(tt / 30.0f) * 2) : 0), ey = scrY() + SY(28);
    const int rx = (int)(SX(15) * big), ry = (int)(SY(22) * big);
    t.fillEllipse(ex, ey, rx, ry, rgb(240, 176, 144)); t.fillEllipse(ex + SX(2), ey, rx * 6 / 10, ry * 7 / 10, rgb(216, 138, 104));
    t.fillEllipse(ex + SX(4), ey + SY(2), rx * 3 / 10, ry * 4 / 10, rgb(184, 106, 80)); t.fillCircle(ex - 1, ey + ry * 7 / 10, rx * 45 / 100, rgb(240, 176, 144));
    if (!sneeze) ringsAt(t, ex + rx, ey, tt, rgb(255, 240, 200), 3, 26, -0.7f, 0.7f);
    pet(t, Squachy::PetId::MOTHMAN, px - SX(20), scrY() + SY(96), tt);
    // the gossip, under the ear
    const int ax = scrX() + scrW() * 56 / 100, bx = scrX() + scrW() * 82 / 100, talkA = (tt / 1800) & 1;
    pet(t, Squachy::PetId::TOASTER, ax, gy + SY(2), tt, talkA);
    pet(t, Squachy::PetId::MEATY, bx, gy + SY(2), tt, !talkA);
    if (sneeze) {
        lblC(t, ex, ey + ry + SY(14), "ACHOO!", C_YEL, SX(80));
        const float p = prog(tt, 19500, 21500);
        for (int i = 0; i < 3; i++) { const int x = ex + rx + SX(50) + (int)(i * SX(40) * p), y = scrY() + SY(14) + i * SY(16) + (int)(sinf(p * 3.14159f) * SY(4)); lblC(t, x, y, EAR_BITS[i], rgb(255, 240, 200), SX(120)); }
        return { nullptr, 0, 0 };
    }
    const int k = (int)(tt / 3600) % 5; const float p = (tt % 3600) / 3600.0f;
    const int wx = (talkA ? ax : bx) + (int)((ex + rx - (talkA ? ax : bx)) * p), wy = gy - SY(46) - (int)(sinf(p * 3.14159f) * SY(16));
    return { EAR_BITS[k], wx, wy };
}

// WARDRIVE-IN (wardrivers): a car with a giant antenna, counting, past a
// drive-in whose screen has a little back row on it.
MovieLabel mWardrive(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(6, 10, 30), rgb(34, 42, 74)); starsIn(t, 30, tt);
    const int dx = scrX() + scrW() - SX(126), dw = SX(112), dh = SY(60), dy = scrY() + SY(16);
    t.fillRect(dx, dy, dw, dh, rgb(216, 212, 200)); t.fillRect(dx + SX(8), dy + dh, SX(4), gy - dy - dh, rgb(34, 34, 34)); t.fillRect(dx + dw - SX(12), dy + dh, SX(4), gy - dy - dh, rgb(34, 34, 34));
    t.fillRect(dx + SX(4), dy + SY(4), SX(8), dh - SY(8), rgb(150, 20, 40)); t.fillRect(dx + dw - SX(12), dy + SY(4), SX(8), dh - SY(8), rgb(150, 20, 40));
    for (int i = 0; i < 5; i++) t.fillCircle(dx + SX(22) + i * SX(17), dy + dh - SY(4), SY(6), rgb(26, 20, 24));
    for (int i = 0; i < 3; i++) { const int hx = scrX() + SX(8) + i * SX(48); houseAt(t, hx, gy, SX(32), SY(22), rgb(58, 48, 72), rgb(36, 28, 48), (i + tt / 2000) & 1); ringsAt(t, hx + SX(16), gy - SY(40), tt + i * 300, rgb(120, 220, 255), 2, 16, 3.7f, 5.7f); }
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 42, 48));
    for (int i = 0; i < scrW(); i += SX(26)) t.fillRect(scrX() + i, gy + SY(10), SX(12), 2, rgb(200, 176, 80));
    const bool dry = tt >= 17000;
    const float run = (dry ? 17000.0f + (tt - 17000) * 0.0f : (float)tt) / 17000.0f;
    const int cx = scrX() + SX(40) + (int)(run * (scrW() - SX(110))), cy = gy + SY(6);
    const int Q = SX(1) * 3 / 2 > 1 ? SX(1) * 3 / 2 : 1;   // the car's own pixel
    // the driver, then the car over his middle: only his head and shades in the window
    squachy(t, CAST_WARDRIVER, cx - SX(4), cy + SY(10), tt, 0.62f, false, VP::NONE);
    t.fillRect(cx - 30 * Q, cy - 14 * Q, 60 * Q, 12 * Q, rgb(200, 58, 58));
    t.fillRect(cx + 10 * Q, cy - 26 * Q, 4 * Q, 12 * Q, rgb(168, 42, 42)); t.fillRect(cx - 20 * Q, cy - 26 * Q, 4 * Q, 12 * Q, rgb(168, 42, 42));
    t.fillRect(cx - 20 * Q, cy - 28 * Q, 34 * Q, 3 * Q, rgb(168, 42, 42));
    t.fillRect(cx - 30 * Q, cy - 9 * Q, 60 * Q, 2 * Q, rgb(240, 110, 100));
    t.fillCircle(cx - 18 * Q, cy - 2 * Q, 6 * Q, C_BLACK); t.fillCircle(cx + 18 * Q, cy - 2 * Q, 6 * Q, C_BLACK);
    const float wr = tt / 120.0f; for (int w = -1; w <= 1; w += 2) { t.fillCircle(cx + w * 18 * Q, cy - 2 * Q, 2 * Q, rgb(136, 136, 136)); if (!dry) t.drawLine(cx + w * 18 * Q, cy - 2 * Q, cx + w * 18 * Q + (int)(cosf(wr) * 5 * Q), cy - 2 * Q + (int)(sinf(wr) * 5 * Q), rgb(90, 90, 90)); }
    t.fillRect(cx + 28 * Q, cy - 12 * Q, 3 * Q, 3 * Q, rgb(255, 246, 176));
    if (!dry) t.fillTriangle(cx + 31 * Q, cy - 11 * Q, cx + 31 * Q + SX(40), cy - 18 * Q, cx + 31 * Q + SX(40), cy - 4 * Q, mix565(rgb(255, 246, 176), rgb(42, 42, 48), 0.75f));
    for (int d = -1; d <= 1; d++) t.drawLine(cx - 6 * Q + d, cy - 28 * Q, cx - 4 * Q + d, cy - 28 * Q - SY(46), rgb(216, 216, 224));
    const int ax = cx - 4 * Q, ay = cy - 28 * Q - SY(48);
    t.fillCircle(ax, ay, SY(3), C_PINK);
    if (!dry) ringsAt(t, ax, ay, tt, C_CYAN, 2, 20, 0, 6.28f);
    else for (int i = 0; i < 3; i++) { const int s = (int)(((tt - 17000) / 300 + i * 7) % 20); t.fillCircle(cx - 34 * Q - s, cy - 8 * Q - s, SY(3) + s / 4, rgb(120, 120, 130)); }
    char cnt[32]; const uint32_t n = dry ? 9999 : 3 + tt / 70; snprintf(cnt, sizeof cnt, dry ? "NETWORKS: 9999  FUEL: 0" : "NETWORKS: %04lu", (unsigned long)(n > 9999 ? 9999 : n));
    small(t, scrX() + SX(6), scrY() + SY(4), cnt, C_GRN);
    return { nullptr, 0, 0 };
}

// NIGHT OF THE LIVING DOORBELLS (doorbell cameras): every bell goes LIVE as
// he passes, then they climb off the doors and shamble after him.
MovieLabel mDoorbell(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(10, 8, 32), rgb(42, 32, 72)); starsIn(t, 30, tt);
    moonAt(t, scrX() + scrW() - SX(30), scrY() + SY(22), SY(9), 0);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(58, 52, 68)); t.fillRect(scrX(), gy - 2, scrW(), 2, rgb(90, 84, 100));
    const float p = prog(tt, 600, 15000); const int wx = scrX() + SX(10) + (int)(p * (scrW() - SX(20)));
    static const uint16_t WALL[4] = { rgb(74, 58, 90), rgb(58, 74, 90), rgb(90, 58, 68), rgb(58, 80, 72) };
    const bool rise = tt >= 10500;
    int lit = -1;
    for (int i = 0; i < 4; i++) {
        const int hx = scrX() + SX(12) + i * SX(68); houseAt(t, hx, gy, SX(52), SY(44), WALL[i], rgb(34, 26, 42), false);
        const int bx = hx + SX(30), by = gy - SY(18);
        if (!rise) {
            const bool on = abs(wx - bx) < SX(26);
            t.fillRect(bx - SX(3), by - SY(5), SX(6), SY(10), rgb(34, 34, 34)); t.fillCircle(bx, by - 1, SY(2), on ? C_CYAN : rgb(26, 58, 72));
            if (on) { dotArc(t, bx, by - 1, SY(5) + (int)((tt / 60) % 6), 0, 6.28f, C_CYAN); lit = bx; }
        } else t.fillRect(bx - SX(3), by - SY(5), SX(6), SY(10), rgb(20, 14, 20));   // an empty mount
    }
    squachy(t, wear(O_PARKA), rise ? scrX() + scrW() - SX(40) + (int)(prog(tt, 15000, 18000) * SX(70)) : wx, gy + SY(4), tt, 1.0f, false, rise && tt > 12500 ? VP::STARTLED : VP::NONE);
    if (rise) {   // the bells, on little legs, coming after him
        for (int i = 0; i < 4; i++) {
            const int start = scrX() + SX(42) + i * SX(68); const float q = prog(tt, 10500 + i * 400, 19000 + i * 400);
            const int bx = start + (int)(q * SX(90)), hop = (int)(fabsf(sinf((tt + i * 200) / 180.0f)) * SY(4)), by = gy - SY(10) - hop;
            t.fillRoundRect(bx - SX(6), by - SY(16), SX(12), SY(18), SY(3), rgb(34, 34, 40)); t.drawRoundRect(bx - SX(6), by - SY(16), SX(12), SY(18), SY(3), rgb(90, 90, 110));
            t.fillCircle(bx, by - SY(9), SY(3), C_CYAN); t.fillCircle(bx, by - SY(9), SY(1), C_WHITE);
            for (int l = -1; l <= 1; l += 2) { t.fillRect(bx + l * SX(3) - 1, by + SY(2), 3, SY(8) + (l < 0 ? hop : 0), rgb(34, 34, 40)); t.fillRect(bx + l * SX(3) - 2, by + SY(9) + (l < 0 ? hop : 0), SX(5), 2, rgb(34, 34, 40)); }
        }
        if (tt > 20500) return { "DING DONG", scrX() + scrW() / 2, scrY() + SY(30) };
    }
    return { lit >= 0 ? "LIVE" : nullptr, lit, gy - SY(78) };   // over the walker's head, not on his face
}

// THE SMOKE DETECTOR STARES BACK (hidden cameras): its lens follows him round
// the room. The tinfoil hat works. The toast does not.
MovieLabel mSmoke(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(200, 184, 144), rgb(138, 122, 90)); t.fillRect(scrX(), scrY(), scrW(), SY(16), rgb(232, 224, 200)); t.fillRect(scrX(), scrY() + SY(16), scrW(), 2, rgb(168, 152, 112));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(106, 74, 48)); for (int i = 0; i < scrW(); i += SX(30)) t.drawFastVLine(scrX() + i, gy, scrB() - gy, rgb(90, 58, 32));
    t.fillRect(scrX() + SX(22), gy - SY(58), SX(36), SY(46), rgb(58, 90, 106)); t.fillRect(scrX() + SX(26), gy - SY(54), SX(28), SY(18), rgb(154, 208, 224));   // a window
    const int cx = scrX() + SX(150);
    t.fillRect(cx - SX(48), gy - SY(26), SX(96), SY(22), rgb(122, 42, 58)); t.fillRect(cx - SX(52), gy - SY(40), SX(104), SY(16), rgb(138, 58, 74));   // the couch
    const int tx = scrX() + scrW() - SX(36);
    t.fillRect(tx - SX(18), gy - SY(22), SX(36), SY(22), rgb(80, 54, 36));
    pet(t, Squachy::PetId::TOASTER, tx, gy - SY(22), tt);
    const bool foil = tt >= 7500 && tt < 14000, toast = tt >= 15500, alarm = tt >= 16000 && tt < 20500;
    const int sx = cx + (int)(sinf(tt / 2600.0f) * SX(26));
    const Costume c = foil ? Costume{ -1, O_TINFOIL } : CAST_HOST;
    squachy(t, c, sx, gy + SY(4), tt, 1.15f, false, alarm ? VP::STARTLED : foil ? VP::CHEER : VP::NONE);
    if (toast) { const float q = prog(tt, 15500, 16400); const int ty = gy - SY(26) - (int)(sinf(q * 3.14159f) * SY(30)); t.fillRect(tx - SX(6), ty - SY(8), SX(12), SY(10), rgb(214, 160, 90)); t.drawRect(tx - SX(6), ty - SY(8), SX(12), SY(10), rgb(120, 70, 30)); }
    // the detector, and its eye
    const int dx = scrX() + scrW() / 2, dy = scrY() + SY(18);
    t.fillEllipse(dx, dy + 2, SX(28), SY(9), rgb(246, 242, 234)); t.fillEllipse(dx, dy + SY(6), SX(20), SY(5), rgb(220, 214, 200));
    for (int i = -2; i <= 2; i++) t.drawFastVLine(dx + i * SX(5), dy - SY(2), SY(4), rgb(200, 196, 186));
    const float look = foil ? -1.0f : (float)(sx - dx) / (scrW() / 2);
    const int lx = dx + (int)(look * SX(12)), ly = dy + SY(7);
    t.fillCircle(lx, ly, SY(5), C_WHITE); t.fillCircle(lx + (int)(look * SY(2)), ly + 1, SY(3), C_BLACK); t.drawPixel(lx - 1, ly - 1, C_WHITE);
    if (alarm ? (tt / 200) & 1 : (tt / 900) & 1) t.fillRect(dx + SX(13), dy + SY(3), 2, 2, C_RED);
    if (alarm) return { "BEEP BEEP BEEP", dx, dy + SY(24) };
    if (foil && tt > 9000) return { "*looks away, sulking*", dx + SX(40), dy + SY(22) };
    return { nullptr, 0, 0 };
}

// FROM 915 MEGAHERTZ (LoRa and the mesh): a message in a bottle, hilltop to
// hilltop, to a shark in a captain's hat. He answers.
MovieLabel mLora(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy(), seaX = scrX() + scrW() * 70 / 100;
    skyBand(t, scrY(), gy, rgb(255, 138, 90), rgb(90, 42, 106)); t.fillCircle(scrX() + scrW() * 78 / 100, gy - SY(30), SY(16), rgb(255, 216, 138));
    t.fillRect(seaX, gy - SY(18), scrX() + scrW() - seaX, scrB() - gy + SY(18), rgb(40, 70, 140));
    for (int i = 0; i < 4; i++) t.drawFastHLine(seaX + SX(6) + (int)((tt / 60 + i * 23) % 40), gy - SY(12) + i * SY(6), SX(14), rgb(140, 180, 255));
    for (int x = scrX(); x < seaX; x += 2) {   // the hills
        const int h1 = (int)((sinf(x / 23.0f) * 0.5f + 0.5f) * SY(20)) + SY(24), h2 = (int)((sinf(x / 13.0f + 2) * 0.5f + 0.5f) * SY(14)) + SY(8);
        t.drawFastVLine(x, gy - h1, h1 - h2, rgb(122, 58, 106)); t.drawFastVLine(x, gy - h2, scrB() - gy + h2, rgb(66, 32, 80)); t.drawFastVLine(x + 1, gy - h1, h1 - h2, rgb(122, 58, 106)); t.drawFastVLine(x + 1, gy - h2, scrB() - gy + h2, rgb(66, 32, 80));
    }
    const int TX[3] = { scrX() + SX(26), scrX() + SX(92), scrX() + SX(160) }, TY[3] = { gy - SY(52), gy - SY(60), gy - SY(46) };
    for (int i = 0; i < 3; i++) { t.fillTriangle(TX[i] - SX(6), TY[i] + SY(30), TX[i], TY[i], TX[i] + SX(6), TY[i] + SY(30), rgb(26, 14, 32)); if (((tt / 500) + i) & 1) t.fillCircle(TX[i], TY[i] - SY(3), SY(2), C_PINK); }
    // the captain, on a raft
    const int rx = scrX() + scrW() - SX(40), bob = (int)(sinf(tt / 500.0f) * SY(2));
    squachy(t, CAST_CAPTJAWS, rx, gy - SY(10) + bob, tt, 0.7f, tt > 15500 && tt < 18500, tt > 12500 && tt < 15000 ? VP::LOOK_AROUND : VP::NONE);
    t.fillRect(rx - SX(26), gy - SY(10) + bob, SX(52), SY(6), rgb(140, 96, 52));
    // the bottle: three hops, then the sea
    auto bottle = [&](int x, int y, float ang) {
        const int dx = (int)(cosf(ang) * SX(12)), dy = (int)(sinf(ang) * SY(12));
        for (int d = -3; d <= 3; d++) t.drawLine(x - dx, y - dy + d, x + dx, y + dy + d, rgb(110, 210, 130));
        t.fillCircle(x + dx, y + dy, SY(2), rgb(168, 106, 58)); t.drawLine(x - dx / 2, y - dy / 2, x + dx / 2, y + dy / 2, C_WHITE);
    };
    if (tt < 12000) {
        const int leg = (int)(tt / 4000); const float q = (tt % 4000) / 4000.0f;
        const int x0 = TX[leg], y0 = TY[leg] - SY(8), x1 = leg < 2 ? TX[leg + 1] : rx, y1 = leg < 2 ? TY[leg + 1] - SY(8) : gy - SY(40);
        bottle(x0 + (int)((x1 - x0) * q), y0 + (int)((y1 - y0) * q) - (int)(sinf(q * 3.14159f) * SY(28)), q * 6.28f);
        small(t, scrX() + SX(6), scrY() + SY(4), "915 MHZ  -  HOP 1 OF 3", C_WHITE);
        if (leg >= 1) { char h[24]; snprintf(h, sizeof h, "915 MHZ  -  HOP %d OF 3", leg + 1); t.fillRect(scrX() + SX(6), scrY() + SY(4), smallW(h) + 2, SY(11), mix565(rgb(255, 138, 90), rgb(90, 42, 106), 0.05f)); small(t, scrX() + SX(6), scrY() + SY(4), h, C_WHITE); }
        return { nullptr, 0, 0 };
    }
    if (tt < 15500) return { "IT SAYS... \"HI\"", rx, gy - SY(62) };
    if (tt < 19000) return { "WHO IS THIS", rx, gy - SY(62) };
    const float q = prog(tt, 19000, 23500);   // the reply, going back
    bottle(rx + (int)((TX[2] - rx) * q), gy - SY(40) - (int)(sinf(q * 3.14159f) * SY(26)), -q * 6.28f);
    return { q < 0.95f ? "REPLY: \"K\"" : nullptr, scrX() + scrW() / 2, scrY() + SY(14) };
}

// THE BLOB THAT ATE %K DEVICES (a crowded room): pink, getting bigger, the
// count is the room's own. It burps a router.
MovieLabel mBlob(TFT_eSPI& t, uint32_t tt, int n) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(10, 6, 20), rgb(58, 26, 58)); starsIn(t, 20, tt); skyline(t, gy, rgb(20, 10, 28), true, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 32, 48));
    if (n < 5) n = 5;
    const int shown = (int)((float)n * (0.55f + 0.45f * prog(tt, 0, 12000)));
    const int r = SY(26) + (shown > 60 ? 60 : shown) * SY(1) * 4 / 10, cx = scrX() + scrW() / 2 + (int)(sinf(tt / 1700.0f) * SX(14)), cy = gy - r * 7 / 10;
    for (int y = -r; y <= r; y++) {   // a wobbly body, one line at a time
        const float a = (float)y / r; const int half = (int)(r * 1.3f * sqrtf(1 - a * a) * (1 + 0.06f * sinf(y * 0.4f + tt / 260.0f)));
        const int yy = cy + y; if (yy > gy) break;
        t.drawFastHLine(cx - half, yy, 2 * half, C_PINK);
    }
    t.fillEllipse(cx - r * 4 / 10, cy - r * 4 / 10, r * 3 / 10, r * 2 / 10, rgb(255, 170, 220));
    for (int s = -1; s <= 1; s += 2) { t.fillCircle(cx + s * SX(12), cy - r / 2, SY(6), C_WHITE); t.fillCircle(cx + s * SX(12) + (int)(sinf(tt / 700.0f) * 2), cy - r / 2, SY(3), C_BLACK); }
    for (int i = 0; i < 4; i++) {   // what it is eating
        const float q = fmodf(tt / 1600.0f + i / 4.0f, 1.0f); if (q > 0.9f) continue;
        const int side = (i & 1) ? 1 : -1, sx = cx + side * (scrW() / 2 + SX(10)), sy = scrY() + SY(18) + i * SY(12);
        const int x = sx + (int)((cx - sx) * q), y = sy + (int)((cy - sy) * q) - (int)(sinf(q * 3.14159f) * SY(24));
        if (i % 3 == 0) { t.fillRect(x - SX(4), y - SY(6), SX(8), SY(12), rgb(200, 204, 216)); t.fillRect(x - SX(3), y - SY(5), SX(6), SY(8), C_CYAN); }
        else if (i % 3 == 1) tagAt(t, x, y, SY(5));
        else { t.fillRect(x - SX(7), y - SY(3), SX(14), SY(7), rgb(184, 184, 200)); t.fillRect(x - SX(5), y - SY(10), 2, SY(7), rgb(184, 184, 200)); t.fillRect(x + SX(3), y - SY(10), 2, SY(7), rgb(184, 184, 200)); }
    }
    // somebody running for it, in a tanooki suit
    if (tt > 5000 && tt < 11000) squachy(t, wear(O_TANOOKI), scrX() + (int)(prog(tt, 5000, 11000) * (scrW() + SX(40))) - SX(20), gy + SY(4), tt, 0.55f, false, VP::STARTLED);
    char num[8]; snprintf(num, sizeof num, "%d", shown);
    bigC(t, F_SHOUT, cx, cy - SY(6), num, SX(80), 20, C_WHITE, C_INK, rgb(120, 0, 70), 1);
    if (tt >= 18500 && tt < 21500) {
        const float q = prog(tt, 18500, 21000);
        const int x = cx + (int)(q * SX(70)), y = cy - r - (int)(sinf(q * 3.14159f) * SY(30)) + (int)(q * SY(30));
        t.fillRect(x - SX(8), y - SY(3), SX(16), SY(7), rgb(184, 184, 200)); t.fillRect(x - SX(6), y - SY(10), 2, SY(7), rgb(184, 184, 200)); t.fillRect(x + SX(4), y - SY(10), 2, SY(7), rgb(184, 184, 200));
        return { "BURP", cx, cy - r - SY(10) };
    }
    return { nullptr, 0, 0 };
}

// THE NIGHT NOTHING HAPPENED (a quiet night): one tumbleweed, one cricket,
// and the Yeti watching the moon.
MovieLabel mQuiet(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(5, 8, 24), rgb(42, 42, 90)); starsIn(t, 30, tt);
    moonAt(t, scrX() + scrW() * 58 / 100, scrY() + SY(24), SY(14), 0);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(138, 106, 74));
    for (int x = scrX(); x < scrX() + scrW(); x += 2) { const int h = (int)((sinf(x / 31.0f) * 0.5f + 0.5f) * SY(8)); t.fillRect(x, gy - h, 2, h, rgb(106, 74, 58)); }
    const int cx = scrX() + scrW() - SX(58);   // a cactus
    t.fillRect(cx - SX(4), gy - SY(44), SX(9), SY(46), rgb(30, 58, 36)); t.fillRect(cx - SX(16), gy - SY(30), SX(6), SY(14), rgb(30, 58, 36)); t.fillRect(cx - SX(16), gy - SY(18), SX(14), SY(5), rgb(30, 58, 36));
    t.fillRect(cx + SX(10), gy - SY(36), SX(6), SY(16), rgb(30, 58, 36)); t.fillRect(cx + SX(4), gy - SY(24), SX(12), SY(5), rgb(30, 58, 36));
    t.fillEllipse(scrX() + SX(40), gy - SY(2), SX(26), SY(8), rgb(100, 88, 80));   // the Yeti's rock
    pet(t, Squachy::PetId::YETI, scrX() + SX(40), gy - SY(6), tt, false, petK() - 1 > 1 ? petK() - 1 : 1);
    // the tumbleweed: rolls, stops in the middle, looks around, rolls on
    const bool stop = tt >= 8500 && tt < 13000;
    const float p = tt < 8500 ? prog(tt, 0, 8500) * 0.5f : stop ? 0.5f : 0.5f + prog(tt, 13000, 21000) * 0.5f;
    const int x = scrX() - SX(20) + (int)(p * (scrW() + SX(40))), bounce = stop ? 0 : (int)(fabsf(sinf(tt / 260.0f)) * SY(12)), y = gy - SY(12) - bounce;
    for (int i = 0; i < 9; i++) { const float a = (stop ? 0 : tt / 200.0f) + i * 0.7f; t.drawEllipse(x, y, SX(14) - (i & 1) * 2, SY(5) + i, rgb(200, 164, 106)); t.drawLine(x, y, x + (int)(cosf(a) * SX(12)), y + (int)(sinf(a) * SY(10)), rgb(160, 120, 70)); }
    if (tt >= 16500 && tt < 17600) { const float q = prog(tt, 16500, 17600); t.drawLine(scrX() + scrW() - SX(40) - (int)(q * SX(120)), scrY() + SY(10) + (int)(q * SY(30)), scrX() + scrW() - SX(30) - (int)(q * SX(120)), scrY() + SY(6) + (int)(q * SY(30)), C_WHITE); }
    if (stop && tt > 9500) return { "...", x, y - SY(20) };
    if ((tt % 4000) > 3000) return { "chirp.", scrX() + scrW() - SX(30), gy - SY(60) };
    return { nullptr, 0, 0 };
}

// PART III: IN SPACE: whatever it was, it followed us to space.
MovieLabel mSpace(TFT_eSPI& t, uint32_t tt, uint8_t base) {
    const int gy = mGy();
    skyBand(t, scrY(), scrB(), rgb(2, 2, 10), rgb(10, 10, 36)); starsIn(t, 70, tt);
    const int px = scrX() + scrW() * 74 / 100, py = scrY() + SY(70);
    t.fillCircle(px, py, SY(34), rgb(58, 90, 168)); t.fillCircle(px - SX(10), py - SY(10), SY(10), rgb(80, 120, 200));
    for (int a = 0; a < 2; a++) t.drawEllipse(px, py, SX(50), SY(7) + a, rgb(200, 180, 255));
    const int sx = scrX() + scrW() * 36 / 100 + (int)(sinf(tt / 2200.0f) * SX(16)), sy = gy - SY(4) + (int)(sinf(tt / 1300.0f) * SY(6));
    squachy(t, wear(O_SPACE), sx, sy, tt, 0.9f, false, tt > 12000 && tt < 15000 ? VP::STARTLED : VP::NONE);
    const float a = tt / 1800.0f; const int ix = sx + (int)(cosf(a) * SX(60)), iy = sy - SY(40) + (int)(sinf(a) * SY(22));
    if (base == MV_TAG) tagAt(t, ix, iy, SY(7));
    else if (base == MV_DRONES) { t.fillRect(ix - SX(8), iy, SX(16), SY(3), rgb(60, 60, 60)); t.fillRect(ix - SX(9), iy - 1, 2, 2, C_RED); t.fillRect(ix + SX(8), iy - 1, 2, 2, C_GRN); }
    else { t.fillRect(ix - SX(9), iy - SY(4), SX(18), SY(8), rgb(80, 80, 96)); t.fillRect(ix - SX(6), iy - SY(11), 2, SY(7), rgb(80, 80, 96)); t.fillRect(ix + SX(4), iy - SY(11), 2, SY(7), rgb(80, 80, 96)); }
    t.drawCircle(ix, iy, SY(13), rgb(200, 230, 255)); t.drawPixel(ix - SX(5), iy - SY(9), C_WHITE);   // its little helmet
    if ((tt % 3000) < 600) return { "beep (in space)", ix, iy + SY(20) };
    return { nullptr, 0, 0 };
}

// ---- the creature features ------------------------------------------------------------------------
// BRIDE OF FIRMWARE: the mad scientist, the slab, the lightning, the flash to
// 100%, and up she sits.
MovieLabel mBride(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    t.fillRect(scrX(), scrY(), scrW(), gy - scrY(), rgb(26, 22, 34));
    for (int y = scrY(); y < gy; y += SY(10)) for (int x = scrX() + ((y / SY(10)) & 1) * SX(10); x < scrX() + scrW(); x += SX(20)) t.fillRect(x, y, SX(19), SY(9), rgb(36, 32, 44));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(20, 16, 24));
    const int c0 = scrX() + SX(20), c1 = scrX() + scrW() - SX(20);
    for (int c : { c0, c1 }) { t.fillTriangle(c - SX(10), gy, c, gy - SY(70), c + SX(10), gy, rgb(90, 74, 58)); for (int k = 0; k < 6; k++) t.fillRect(c - SX(8) + k, gy - SY(10) - k * SY(10), SX(16) - 2 * k, SY(3), rgb(184, 122, 58)); t.fillCircle(c, gy - SY(74), SY(7), rgb(138, 138, 154)); }
    const bool zap = (tt % 1800) < 260 && tt < 13000;
    if (zap) { int px = c0, py = gy - SY(74); for (int i = 1; i <= 10; i++) { const int nx = c0 + (c1 - c0) * i / 10, ny = gy - SY(80) + (int)((unit(i + tt / 90) - 0.5f) * SY(26)); t.drawLine(px, py, nx, ny, rgb(216, 244, 255)); t.drawLine(px, py + 1, nx, ny + 1, rgb(120, 180, 255)); px = nx; py = ny; } }
    const int sx = scrX() + scrW() / 2 + SX(24);   // the slab
    t.fillRect(sx - SX(44), gy - SY(24), SX(88), SY(8), rgb(74, 74, 84)); t.fillRect(sx - SX(40), gy - SY(16), SX(6), SY(18), rgb(58, 58, 68)); t.fillRect(sx + SX(34), gy - SY(16), SX(6), SY(18), rgb(58, 58, 68));
    const bool alive = tt >= 13500;
    squachy(t, CAST_MADSCI, scrX() + SX(70), gy + SY(4), tt, 1.1f, false, alive ? VP::CHEER : (tt / 2600) & 1 ? VP::POINT : VP::LOOK_AROUND);
    if (!alive) {
        t.fillEllipse(sx, gy - SY(28), SX(40), SY(7), rgb(220, 220, 230)); t.fillCircle(sx - SX(34), gy - SY(31), SY(7), rgb(220, 220, 230));   // her, under a sheet
        for (int i = 0; i < 3; i++) t.drawFastHLine(sx - SX(30) + i * SX(20), gy - SY(25), SX(14), rgb(180, 180, 196));
        if ((tt / 600) % 4 == 3) t.fillRect(sx + SX(32), gy - SY(36), SX(6), SY(6), rgb(220, 220, 230));   // a twitch
        t.fillRect(sx - SX(22), gy - SY(48), SX(44), SY(9), rgb(30, 106, 58)); for (int i = 0; i < 4; i++) t.fillRect(sx - SX(18) + i * SX(10), gy - SY(46), SX(6), SY(5), C_BLACK);
        for (int d = 0; d < 2; d++) t.drawLine(sx - SX(10) + d * SX(20), gy - SY(39), sx - SX(20) + d * SX(40), gy - SY(28), C_GRN);   // its leads
        t.fillRect(sx + SX(14), gy - SY(46), SX(3), SY(3), (tt / 150) & 1 ? C_GRN : rgb(26, 74, 36));
        return { nullptr, 0, 0 };   // brideLabel() puts the percent over the slab
    }
    // she sits up out of the slab, then stands
    const float up = out3(prog(tt, 13500, 15500));
    {   const bool cl2 = clipOn(t, scrX(), scrY(), scrW(), gy - SY(24) - scrY() + (int)(up * SY(40)));
        squachy(t, CAST_BRIDE, sx, gy - SY(24) + (int)((1 - up) * SY(56)), tt, 0.85f, tt > 17000, tt > 19000 ? VP::DANCE : VP::NONE);
        if (cl2) t.resetViewport();
        clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY()); }
    return { tt < 17000 ? "IT'S ALIVE. IT'S ON 1.54." : nullptr, scrX() + scrW() / 2, scrY() + SY(14) };
}
// The flash's percent, for the label the slab carries until she sits up.
void brideLabel(TFT_eSPI& t, uint32_t tt) {
    if (tt >= 13500 || tt < 1500) return;   // not under the clapperboard
    const int pct = (int)(tt * 100 / 13000); char s[24]; snprintf(s, sizeof s, "FLASHING... %d%%", pct > 100 ? 100 : pct);
    lblC(t, scrX() + scrW() / 2 + SX(24), mGy() - SY(64), s, C_GRN, SX(120));
}

// THE MUMMY'S AIRTAG: a tomb, an explorer, and a mummy that beeps, following
// him from torch to torch.
MovieLabel mMummy(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    t.fillRect(scrX(), scrY(), scrW(), gy - scrY(), rgb(90, 64, 30));
    for (int y = scrY(); y < gy; y += SY(14)) for (int x = scrX() + ((y / SY(14)) & 1) * SX(14); x < scrX() + scrW(); x += SX(28)) t.fillRect(x, y, SX(27), SY(13), rgb(106, 76, 36));
    for (int i = 0; i < 9; i++) t.fillRect(scrX() + SX(120) + (i % 3) * SX(22), scrY() + SY(18) + (i / 3) * SY(14), SX(8) + (int)(unit(i) * SX(8)), SY(4), rgb(58, 38, 16));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 26, 10));
    for (int i = 0; i < 2; i++) { const int x = i ? scrX() + scrW() - SX(26) : scrX() + SX(26), fl = (int)(sinf(tt / 90.0f + i * 2) * 2);
        t.fillRect(x - 2, scrY() + SY(48), SX(4), SY(16), rgb(42, 26, 10)); t.fillTriangle(x - SX(5), scrY() + SY(48), x + fl, scrY() + SY(32), x + SX(5), scrY() + SY(48), rgb(255, 138, 42)); t.fillTriangle(x - SX(2), scrY() + SY(48), x + fl / 2, scrY() + SY(38), x + SX(2), scrY() + SY(48), rgb(255, 224, 122)); }
    const float p = prog(tt, 600, 20000); const bool turn = tt >= 11000 && tt < 13500;
    const int ex = scrX() + SX(70) + (int)(p * SX(170)), mx = ex - SX(70) + (turn ? 0 : (int)(sinf(tt / 400.0f) * SX(2)));
    squachy(t, CAST_EXPLORER, ex, gy + SY(4), tt, 0.8f, false, turn ? VP::LOOK_AROUND : VP::NONE);
    // the mummy (drawn: wrapped, glowing eyes, arms out)
    const int bob = turn ? 0 : ((tt / 400) & 1) * SY(2), top = gy - SY(64) + bob;
    t.fillRect(mx - SX(11), top + SY(18), SX(22), SY(40), rgb(232, 224, 200)); t.fillRect(mx - SX(9), top + SY(58), SX(7), SY(6), rgb(232, 224, 200)); t.fillRect(mx + SX(2), top + SY(58), SX(7), SY(6), rgb(232, 224, 200));
    t.fillCircle(mx, top + SY(10), SY(10), rgb(232, 224, 200)); t.fillRect(mx - SX(6), top + SY(8), SX(12), SY(3), rgb(26, 16, 8));
    t.fillRect(mx - SX(4), top + SY(8), 2, 2, C_YEL); t.fillRect(mx + SX(2), top + SY(8), 2, 2, C_YEL);
    if (!turn) t.fillRect(mx + SX(8), top + SY(24), SX(22), SY(6), rgb(232, 224, 200));
    for (int y = top + 2; y < top + SY(62); y += SY(5)) t.drawFastHLine(mx - SX(11), y, SX(22), rgb(184, 174, 148));
    const bool beep = (tt % 2500) < 700 && !turn;
    if (beep) for (int i = 0; i < 2; i++) dotArc(t, mx, top + SY(32), SY(10) + (int)((tt / 30 + i * 9) % 18), 0, 6.28f, C_WHITE);
    if (turn) return { "?!", ex, gy - SY(64) };
    if (tt > 14000 && tt < 17000) return { "FOUND NEARBY", ex, gy - SY(66) };
    return { beep ? "BEEP" : nullptr, mx, top - SY(12) };
}

// CURSE OF THE FORGOTTEN PASSWORD: the login, the ghost, the dog's name.
MovieLabel mPassword(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(10, 10, 18), rgb(26, 26, 42)); t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 30, 24));
    const int mx = scrX() + scrW() / 2 + SX(10), my = scrY() + SY(22);
    t.fillRect(mx - SX(54), my, SX(108), SY(76), rgb(200, 188, 154)); t.fillRect(mx - SX(16), my + SY(76), SX(32), SY(6), rgb(168, 156, 122)); t.fillRect(mx - SX(30), my + SY(82), SX(60), SY(6), rgb(184, 172, 138));
    // the attempts: stars, the dog, the classic
    const uint8_t at = tt < 7000 ? 0 : tt < 15000 ? 1 : 2; const uint32_t a0 = at == 0 ? 600 : at == 1 ? 9500 : 15500;
    static const char* const TRY[3] = { "********", "SHAGGY", "PASSWORD123" };
    const int typed = (int)((tt - (tt > a0 ? a0 : tt)) / 320); const int len = (int)strlen(TRY[at]);
    const bool verdict = typed >= len + 2, ok = at == 2 && verdict;
    t.fillRect(mx - SX(46), my + SY(6), SX(92), SY(58), verdict ? (ok ? rgb(10, 60, 24) : rgb(74, 10, 16)) : rgb(10, 42, 20));
    char shown[16]; snprintf(shown, sizeof shown, "%.*s", typed > len ? len : typed, TRY[at]);
    small(t, mx - SX(42), my + SY(10), "LOGIN: SQUACHY", C_GRN, 10);
    char pw[24]; snprintf(pw, sizeof pw, "PASS: %s", shown); small(t, mx - SX(42), my + SY(26), pw, C_GRN, 10);
    if (verdict) small(t, mx - SX(42), my + SY(44), ok ? "WELCOME BACK." : "WRONG.", ok ? C_GRN : C_RED, 12);
    else if (at == 1 && tt < 12000) small(t, mx - SX(42), my + SY(44), "HINT: YOUR DOG", C_YEL, 10);
    squachy(t, wear(O_SHADOW), scrX() + SX(44), gy + SY(4), tt, 1.1f, false, verdict && !ok ? VP::SAD : ok ? VP::CHEER : VP::NONE);
    if (tt > 7500 && tt < 12500) pet(t, Squachy::PetId::SHAGGY, scrX() + scrW() + SX(20) - (int)(prog(tt, 7500, 12500) * (scrW() + SX(40))), gy + SY(2), tt, false, 0, true);   // walking left, facing left
    // the ghost, who knows
    if (!ok) {
        const int gx = mx + SX(78) + (int)(sinf(tt / 900.0f) * SX(10)), gyy = scrY() + SY(36) + (int)(sinf(tt / 600.0f) * SY(6));
        t.fillCircle(gx, gyy, SY(12), rgb(230, 240, 255)); t.fillRect(gx - SY(12), gyy, 2 * SY(12), SY(14), rgb(230, 240, 255));
        for (int i = 0; i < 4; i++) t.fillTriangle(gx - SY(12) + i * SY(6), gyy + SY(14), gx - SY(9) + i * SY(6), gyy + SY(18), gx - SY(6) + i * SY(6), gyy + SY(14), rgb(230, 240, 255));
        t.fillCircle(gx - SX(4), gyy - 1, SY(2), C_BLACK); t.fillCircle(gx + SX(4), gyy - 1, SY(2), C_BLACK);
        if (verdict) return { "HEE HEE", gx, gyy - SY(22) };
    }
    return { nullptr, 0, 0 };
}

// THE THING FROM THE GUEST NETWORK: a cafe, a laptop, FREE WIFI in neon, and
// something green that wants the password.
MovieLabel mGuestNet(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(90, 58, 36), rgb(58, 36, 20));
    t.fillRect(scrX() + SX(12), scrY() + SY(12), SX(80), SY(54), rgb(14, 26, 48)); t.fillRect(scrX() + SX(50), scrY() + SY(12), 3, SY(54), rgb(58, 36, 20)); t.fillRect(scrX() + SX(12), scrY() + SY(38), SX(80), 3, rgb(58, 36, 20));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 26, 16));
    const int nx = scrX() + scrW() - SX(60);
    t.fillRect(nx - SX(46), scrY() + SY(14), SX(92), SY(20), rgb(26, 10, 20));
    if ((tt / 700) % 5) lblC(t, nx, scrY() + SY(24), "FREE WIFI", C_PINK, SX(88));
    // the counter, M3@TY at it
    pet(t, Squachy::PetId::MEATY, nx, gy - SY(6), tt, (tt / 2000) % 3 == 0);
    t.fillRect(nx - SX(50), gy - SY(26), SX(100), SY(26), rgb(106, 74, 42)); t.fillRect(nx - SX(52), gy - SY(28), SX(104), SY(3), rgb(140, 100, 60));
    t.fillRect(nx + SX(20), gy - SY(40), SX(14), SY(12), rgb(220, 220, 228)); t.fillRect(nx + SX(23), gy - SY(46), SX(8), SY(6), rgb(160, 110, 60));   // the till, a cup
    // the table, the laptop, the thing
    const int lx = scrX() + SX(122);
    t.fillRect(lx - SX(40), gy - SY(30), SX(80), SY(5), rgb(106, 74, 42)); t.fillRect(lx - SX(3), gy - SY(25), SX(6), SY(25), rgb(74, 48, 24));
    t.fillRect(lx - SX(20), gy - SY(33), SX(40), SY(3), rgb(154, 154, 168)); t.fillRect(lx - SX(18), gy - SY(58), SX(34), SY(25), rgb(154, 154, 168)); t.fillRect(lx - SX(16), gy - SY(56), SX(30), SY(21), rgb(30, 80, 40));
    const float rise = out3(prog(tt, 1500, 6500)); const int bx = lx - SX(1), by = gy - SY(58) - (int)(rise * SY(40));
    if (rise > 0.02f) {
        const bool cl2 = clipOn(t, scrX(), scrY(), scrW(), gy - SY(56) - scrY());
        t.fillEllipse(bx, by + SY(22), SX(18), SY(24), rgb(90, 223, 106)); t.fillEllipse(bx - SX(6), by + SY(10), SX(5), SY(4), rgb(200, 255, 200));
        for (int s = -1; s <= 1; s += 2) { const int ax = bx + s * SX(12) + (int)(sinf(tt / 400.0f + s) * SX(4)), ay = by - SY(20);
            for (int d = 0; d < 3; d++) t.drawLine(bx + s * SX(7) + d, by, ax + d, ay, rgb(90, 223, 106)); t.fillCircle(ax, ay, SY(3), C_YEL); }
        t.fillCircle(bx - SX(6), by + SY(14), SY(4), C_WHITE); t.fillCircle(bx + SX(6), by + SY(14), SY(4), C_WHITE); t.fillCircle(bx - SX(5), by + SY(15), SY(2), C_BLACK); t.fillCircle(bx + SX(7), by + SY(15), SY(2), C_BLACK);
        if (cl2) t.resetViewport();
        clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
    }
    squachy(t, CAST_HOST, scrX() + SX(46), gy + SY(4), tt, 1.05f, false, tt > 6500 && tt < 9000 ? VP::STARTLED : VP::NONE);
    // its words beside it, under the sign
    if (tt > 8000 && tt < 12500) return { "PASSWORD?", scrX() + SX(52), scrY() + SY(10) };
    if (tt > 15000 && tt < 20000) return { "I LIVE HERE NOW.", scrX() + SX(52), scrY() + SY(10) };
    return { nullptr, 0, 0 };
}

// THE HOWLING HOTSPOT: a forest, a full moon, a phone mast, and the Void
// Wolf, who howls whenever the bars come up full.
MovieLabel mWolf(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(6, 6, 24), rgb(36, 30, 70)); starsIn(t, 30, tt);
    const int my = scrY() + SY(36) - (int)(out3(prog(tt, 0, 4000)) * SY(14));
    moonAt(t, scrX() + scrW() / 2, my, SY(18), 0);
    for (int i = 0; i < 9; i++) tree(t, scrX() + SX(10) + i * scrW() / 9, gy, SY(40) + (int)(unit(i * 7) * SY(20)), rgb(24, 52, 50));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(30, 46, 40));
    const int tx = scrX() + scrW() - SX(36);   // the mast, and its bars
    t.fillTriangle(tx - SX(8), gy, tx, gy - SY(76), tx + SX(8), gy, rgb(60, 60, 70));
    const uint32_t cyc = tt % 6000; const int bars = cyc < 4500 ? (int)(cyc / 1100) : 4;
    for (int b = 0; b < 4; b++) t.fillRect(tx + SX(12) + b * SX(5), gy - SY(60) - b * SY(4), SX(3), SY(4) + b * SY(4), b < bars ? C_GRN : rgb(40, 50, 40));
    const bool howl = bars == 4;
    squachy(t, CAST_VOIDWOLF, scrX() + SX(96), gy + SY(4), tt, 1.2f, false, howl ? VP::HOWL : VP::NONE);
    if (howl) return { "AWOOOO", scrX() + SX(170), scrY() + SY(70) };
    return { nullptr, 0, 0 };
}

// THE MOTHMAN AND THE PORCH LIGHT: a router's blue light on a porch, and he
// cannot help himself. Then neither can Squachy, in the moth hood.
MovieLabel mMoth(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(8, 8, 28), rgb(30, 28, 60)); starsIn(t, 20, tt);
    const int hx = scrX() + scrW() / 2 - SX(10);   // the house front, the porch
    t.fillRect(hx, scrY() + SY(24), scrW() / 2 + SX(10), gy - scrY() - SY(24), rgb(70, 60, 86));
    for (int y = scrY() + SY(28); y < gy; y += SY(6)) t.drawFastHLine(hx, y, scrW() / 2 + SX(10), rgb(60, 50, 76));
    t.fillRect(hx + SX(60), gy - SY(52), SX(26), SY(52), rgb(48, 30, 24)); t.fillCircle(hx + SX(80), gy - SY(26), 2, C_YEL);
    const int rx = hx + SX(24), ry = gy - SY(36);   // the router, on a little shelf
    t.fillRect(rx - SX(14), ry + SY(6), SX(28), SY(3), rgb(110, 80, 50)); t.fillRect(rx - SX(12), ry - SY(2), SX(24), SY(8), rgb(40, 40, 52));
    t.fillRect(rx - SX(8), ry - SY(10), 2, SY(8), rgb(40, 40, 52)); t.fillRect(rx + SX(6), ry - SY(10), 2, SY(8), rgb(40, 40, 52));
    const bool porch = tt >= 17000;
    const int led = (tt / 500) & 1;
    t.fillCircle(rx, ry + SY(2), SY(2), led ? C_CYAN : rgb(20, 60, 80));
    if (led && !porch) dotArc(t, rx, ry + SY(2), SY(10), 0, 6.28f, rgb(60, 140, 200));
    const int bulbX = hx + SX(100), bulbY = scrY() + SY(40);
    t.fillCircle(bulbX, bulbY, SY(5), porch ? rgb(255, 240, 170) : rgb(90, 86, 70));
    if (porch) for (int i = 0; i < 3; i++) dotArc(t, bulbX, bulbY, SY(9) + i * SY(5), 0, 6.28f, rgb(255, 230, 150));
    // the moth circles in
    const float a = tt / 700.0f, rr = (float)SX(60) * (1.0f - 0.6f * prog(tt, 0, 9000));
    const int tx = porch ? bulbX : rx, ty = porch ? bulbY : ry;
    const int mx = tx + (int)(cosf(a) * rr) - (porch ? 0 : SX(4)), my = ty + SY(10) + (int)(sinf(a * 1.3f) * rr * 0.4f);
    pet(t, Squachy::PetId::MOTHMAN, mx, my + SY(10), tt);
    if (tt > 9500) squachy(t, wear(O_MOTH), scrX() + SX(50) + (int)(prog(tt, 9500, 13500) * SX(40)), gy + SY(4), tt, 1.1f, false, porch ? VP::STARTLED : VP::NONE);
    if (porch) return { "OOOOH", bulbX, bulbY + SY(22) };
    if (tt > 13500) return { "...SO BLUE...", rx, ry - SY(22) };
    return { nullptr, 0, 0 };
}

// THE FLASH THAT STOPPED AT 99 (a campfire ghost story): round a fire in the
// woods, a storyteller in a hood throws a fistful of jumper wires on the fire
// and tells of a flash that stopped at 99%, and stayed there. Then she looks
// down at the board in her lap. The fire goes out.
MovieLabel mFlash99(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    if (tt >= 6500 && tt < 16500) {   // the story, in sepia: a dark bedroom, a laptop, a board on its cable
        t.fillRect(scrX(), scrY(), scrW(), gy - scrY(), rgb(58, 46, 34));
        t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(40, 30, 22));
        const int wx = scrX() + scrW() / 2 - SX(20), wy = scrY() + SY(12);   // the window, the moon
        t.fillRect(wx, wy, SX(40), SY(30), rgb(26, 20, 16)); t.drawRect(wx, wy, SX(40), SY(30), rgb(110, 90, 66));
        t.drawFastVLine(wx + SX(20), wy, SY(30), rgb(110, 90, 66)); t.fillCircle(wx + SX(29), wy + SY(9), SY(4), rgb(200, 184, 150));
        const int cx = scrX() + scrW() - SX(30), cy = scrY() + SY(26);   // the clock: the hours go by
        t.fillCircle(cx, cy, SY(11), rgb(200, 184, 150)); t.drawCircle(cx, cy, SY(11), rgb(90, 70, 50));
        const float a = (tt - 6500) / 160.0f;
        t.drawLine(cx, cy, cx + (int)(sinf(a) * SY(8)), cy - (int)(cosf(a) * SY(8)), rgb(60, 44, 30));
        t.drawLine(cx, cy, cx + (int)(sinf(a / 12) * SY(5)), cy - (int)(cosf(a / 12) * SY(5)), rgb(60, 44, 30));
        const int dx = scrX() + scrW() * 34 / 100, dw = scrW() * 58 / 100, dy = gy - SY(28);   // the desk
        t.fillRect(dx, dy, dw, SY(5), rgb(110, 82, 56));
        t.fillRect(dx + SX(5), dy + SY(5), SX(5), SY(23), rgb(90, 66, 44)); t.fillRect(dx + dw - SX(10), dy + SY(5), SX(5), SY(23), rgb(90, 66, 44));
        const int lx = dx + SX(8), lw = SX(74), lh = SY(40);   // the laptop
        t.fillRect(lx, dy - lh, lw, lh, rgb(30, 26, 22)); t.fillRect(lx + SX(3), dy - lh + SY(3), lw - SX(6), lh - SY(7), rgb(150, 136, 104));
        t.fillRect(lx - SX(5), dy - SY(3), lw + SX(10), SY(3), rgb(70, 60, 50));
        const float p = prog(tt, 7000, 10000); const int pct = p < 1 ? (int)(p * 99) : 99;   // races to 99, and stops
        const int bx = lx + SX(8), by = dy - SY(16), bw = lw - SX(16);
        t.drawRect(bx, by, bw, SY(6), rgb(60, 50, 40)); t.fillRect(bx + 1, by + 1, (bw - 2) * pct / 100, SY(6) - 2, rgb(80, 66, 48));
        char s[8]; snprintf(s, sizeof s, "%d%%", pct);
        small(t, bx, by - SY(12), "WRITING", rgb(60, 50, 40), 9); small(t, bx + bw - smallW(s, 9), by - SY(12), s, rgb(60, 50, 40), 9);
        const int ox = dx + dw - SX(34);   // the board, on its cable
        t.drawLine(lx + lw, dy - SY(3), ox, dy - SY(3), rgb(30, 26, 22));
        t.fillRect(ox, dy - SY(13), SX(22), SY(13), rgb(60, 50, 36)); t.fillRect(ox + SX(3), dy - SY(11), SX(16), SY(8), ((tt / 700) & 1) ? rgb(170, 156, 120) : rgb(140, 126, 96));
        for (int i = 0; i < 40; i++) t.fillRect(scrX() + (int)(unit(i * 7 + tt / 60) * scrW()), scrY() + (int)(unit(i * 11 + tt / 60) * (scrB() - scrY())), 1, 1, rgb(96, 80, 60));   // film grain
        squachy(t, wear(O_PLAIN), scrX() + SX(34), gy + SY(4), tt, 0.9f, false, tt > 12500 ? VP::SAD : VP::LOOK_AROUND);
        if (tt >= 12500) return { "STILL 99%", lx + lw / 2, dy - lh - SY(14) };
        return { nullptr, 0, 0 };
    }
    const int fx = scrX() + scrW() / 2, fy = gy - SY(4), sx = fx - SX(58);
    if (tt >= 24200) {   // the fire's out: only her board is lit
        t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(4, 4, 10));
        const int bx = sx + SX(4), by = gy - SY(26);
        for (int i = 0; i < 3; i++) dotArc(t, bx + SX(9), by + SY(6), SY(12) + i * SY(6), 0, 6.28f, rgb(20, 60, 80));
        t.fillRect(bx, by, SX(18), SY(12), rgb(30, 30, 36)); t.fillRect(bx + SX(2), by + SY(2), SX(14), SY(8), rgb(60, 200, 230));
        t.fillRect(bx + SX(3), by + SY(7), SX(12), SY(2), rgb(20, 80, 100));
        for (int i = 0; i < 3; i++) { const int y = fy - SY(6) - (int)(((tt - 24200) / 18 + i * 20) % 60) * SY(1); t.fillCircle(fx + (int)(sinf(y / 7.0f) * SX(4)), y, SY(2), rgb(40, 40, 48)); }   // smoke
        return { "99%", bx + SX(9), by - SY(16) };
    }
    skyBand(t, scrY(), gy, rgb(6, 8, 20), rgb(22, 28, 46)); starsIn(t, 26, tt);
    for (int i = 0; i < 7; i++) tree(t, scrX() + SX(12) + i * scrW() / 6, gy, SY(56) + (int)(unit(i * 5) * SY(26)), rgb(10, 20, 18));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(26, 22, 20));
    t.fillEllipse(fx, fy + SY(2), SX(46), SY(7), rgb(70, 38, 14));   // the glow on the ground
    // a fistful of jumper wires, thrown on: the fire whooshes, every colour at once
    if (tt >= 1000 && tt < 1600) { const float q = prog(tt, 1000, 1600); for (int i = 0; i < 4; i++) { static const uint16_t W4[4] = { rgb(255, 60, 60), rgb(60, 200, 255), rgb(255, 220, 60), rgb(80, 255, 120) };
        const int x = sx + SX(10) + (int)(q * (fx - sx - SX(10))) + i * SX(3), y = fy - SY(30) - (int)(sinf(q * 3.14159f) * SY(16)) + i * SY(2); t.drawLine(x, y, x + SX(6), y + SY(3), W4[i]); } }
    const bool whoosh = (tt >= 1500 && tt < 2700) || (tt >= 18600 && tt < 19700);
    const float big = whoosh ? 2.3f : 1.0f;
    t.fillRect(fx - SX(16), fy - SY(4), SX(32), SY(4), rgb(80, 50, 30)); t.drawLine(fx - SX(16), fy - SY(6), fx + SX(14), fy, rgb(96, 60, 36));   // the logs
    for (int i = 0; i < 5; i++) {
        static const uint16_t WH[3] = { rgb(80, 255, 150), rgb(255, 92, 220), rgb(90, 220, 255) };
        const int ox = (i - 2) * SX(5), h = (int)((SY(16) + unit(i * 13 + tt / 90) * SY(10)) * big);
        t.fillTriangle(fx + ox - SX(6), fy - SY(3), fx + ox + SX(6), fy - SY(3), fx + ox, fy - SY(3) - h, whoosh ? WH[i % 3] : rgb(255, 110, 20));
        t.fillTriangle(fx + ox - SX(3), fy - SY(3), fx + ox + SX(3), fy - SY(3), fx + ox, fy - SY(3) - h * 6 / 10, whoosh ? C_WHITE : rgb(255, 220, 80));
    }
    for (int i = 0; i < (whoosh ? 10 : 3); i++) { const int y = fy - SY(20) - (int)((tt / 9 + i * 37) % (whoosh ? 90 : 40)) * SY(1); t.fillRect(fx + (int)((unit(i * 3 + tt / 400) - 0.5f) * SX(30)), y, 2, 2, rgb(255, 200, 90)); }
    const bool twist = tt >= 21000;
    squachy(t, wear(O_PARKA), sx, gy + SY(4), tt, 0.95f, tt >= 2700 && tt < 21000, tt < 1500 ? VP::POINT : twist ? VP::STARTLED : VP::NONE);
    pet(t, Squachy::PetId::YETI, fx + SX(52), gy - SY(2), tt, false, petK() - 1 > 1 ? petK() - 1 : 1, true);
    pet(t, Squachy::PetId::MOTHMAN, fx + SX(96), gy - SY(4), tt, false, 0, true);
    if (twist) {   // the board in her lap
        const int bx = sx + SX(4), by = gy - SY(26);
        t.fillRect(bx, by, SX(18), SY(12), rgb(30, 30, 36)); t.fillRect(bx + SX(2), by + SY(2), SX(14), SY(8), rgb(60, 200, 230));
        t.fillRect(bx + SX(3), by + SY(7), SX(12), SY(2), rgb(20, 80, 100));
        return { "...99%", fx, scrY() + SY(16) };
    }
    if (whoosh) return { "WHOOSH", fx, fy - SY(70) };
    if (tt >= 16500 && tt < 21000) return { "...TO THIS VERY DAY.", fx, scrY() + SY(16) };
    return { nullptr, 0, 0 };
}

// THE CABLE (a narrated family disaster): a kitchen drawer full of USB cables,
// one family. Only one ever carried data. A calm narrator says what nobody
// will. It ends on a "next time" that never comes.
MovieLabel mCable(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(214, 196, 150), rgb(182, 162, 116));
    for (int y = scrY() + SY(34); y < gy - SY(36); y += SY(12)) t.drawFastHLine(scrX(), y, scrW(), rgb(196, 178, 132));   // tiles
    const int ct = gy - SY(36);
    t.fillRect(scrX(), ct, scrW(), SY(6), rgb(120, 84, 52)); t.fillRect(scrX(), ct + SY(6), scrW(), gy - ct - SY(6), rgb(150, 108, 70));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(90, 64, 44));
    const int dx = scrX() + SX(14), dw = SX(124), dTop = ct + SY(10);   // the drawer, pulled out
    t.fillRect(dx + SX(4), dTop - SY(8), dw - SX(8), SY(9), rgb(66, 46, 30));
    t.fillRect(dx, dTop, dw, SY(18), rgb(176, 128, 82)); t.drawRect(dx, dTop, dw, SY(18), rgb(110, 76, 46));
    t.fillRect(dx + dw / 2 - SX(10), dTop + SY(7), SX(20), SY(3), rgb(110, 76, 46));
    static const uint16_t CAB[6] = { rgb(24, 24, 28), rgb(236, 236, 236), rgb(200, 40, 40), rgb(40, 90, 200), rgb(130, 130, 136), rgb(230, 190, 40) };
    // which cable is out (0-2), and how far: up, plugged in, back in the drawer
    int out = -1; float up = 0;
    if (tt >= 2500 && tt < 8500) { out = 0; up = tt < 3700 ? prog(tt, 2500, 3700) : tt < 7300 ? 1 : 1 - prog(tt, 7300, 8500); }
    else if (tt >= 8500 && tt < 14500) { out = 1; up = tt < 9700 ? prog(tt, 8500, 9700) : tt < 13300 ? 1 : 1 - prog(tt, 13300, 14500); }
    else if (tt >= 18500) { out = 2; up = tt < 19700 ? prog(tt, 18500, 19700) : 1; }
    for (int i = 0; i < 6; i++) {   // the family, lying in the drawer, fidgeting
        if (i == out) continue;
        const int y = dTop - SY(6) + (i % 3) * SY(2), x0 = dx + SX(8) + i * SX(18);
        for (int s = 0; s < 4; s++) { const int xa = x0 + s * SX(4), xb = xa + SX(4); const int ya = y + (int)(sinf(s + i + tt / 900.0f) * SY(2)), yb = y + (int)(sinf(s + 1 + i + tt / 900.0f) * SY(2)); t.drawLine(xa, ya, xb, yb, CAB[i]); t.drawLine(xa, ya + 1, xb, yb + 1, CAB[i]); }
        t.fillRect(x0 + SX(16), y - SY(2), SX(5), SY(4), rgb(150, 150, 156));
    }
    const int bx = scrX() + scrW() - SX(78), by = ct - SY(22);   // the board, on the counter
    t.fillRect(bx, by, SX(34), SY(22), rgb(30, 30, 36)); t.drawRect(bx, by, SX(34), SY(22), rgb(80, 80, 90));
    const bool plugged = out >= 0 && up >= 1;
    if (out >= 0) {   // the cable on its way: one end in the drawer, the plug arcing over to the board
        const int x0 = dx + SX(14) + out * SX(18), y0 = dTop - SY(4), x1 = bx - SX(2), y1 = by + SY(16);
        const int hx = x0 + (int)((x1 - x0) * up), hy = y0 + (int)((y1 - y0) * up) - (int)(sinf(up * 3.14159f) * SY(40));
        int px = x0, py = y0;
        for (int s = 1; s <= 8; s++) { const float f = s / 8.0f; const int qx = x0 + (int)((hx - x0) * f), qy = y0 + (int)((hy - y0) * f) + (int)(sinf(f * 3.14159f) * SY(10) * up);
            t.drawLine(px, py, qx, qy, CAB[out]); t.drawLine(px, py + 1, qx, qy + 1, CAB[out]); px = qx; py = qy; }
        t.fillRect(hx - SX(3), hy - SY(2), SX(6), SY(4), rgb(150, 150, 156));
    }
    // the board's screen: dark, charging, or connecting
    const bool charging = plugged && (out != 2 || tt >= 21500), connecting = plugged && out == 2 && tt < 21500;
    t.fillRect(bx + SX(3), by + SY(3), SX(28), SY(16), plugged ? rgb(20, 40, 60) : rgb(14, 14, 18));
    if (charging && ((tt / 400) & 1)) { const int cx = bx + SX(17), cy = by + SY(11); t.fillTriangle(cx + SX(2), cy - SY(6), cx - SX(4), cy + SY(1), cx, cy + SY(1), C_YEL); t.fillTriangle(cx, cy - SY(1), cx + SX(4), cy - SY(1), cx - SX(2), cy + SY(6), C_YEL); }
    if (connecting) small(t, bx + SX(4), by + SY(7), ((tt / 300) % 4) == 0 ? "." : ((tt / 300) % 4) == 1 ? ".." : "...", C_CYAN, 9);
    const bool look = tt >= 14500 && tt < 18500;
    squachy(t, wear(O_PLAIN), scrX() + scrW() * 60 / 100, gy + SY(4), tt, 1.0f, false, look ? VP::SAD : out >= 0 && !plugged ? VP::POINT : VP::NONE);
    // the narrator, in a black band along the top
    const char* say = tt < 2500 ? "THIS IS THE DRAWER." : tt < 5500 ? "ONLY ONE OF THEM WAS EVER ANY GOOD." : tt < 8500 ? "IT WAS NOT THIS ONE." :
                      tt < 14500 ? "OR THIS ONE." : tt < 18500 ? "HE HAD, IN FACT, TRIED THIS ONE ON TUESDAY." : tt < 21500 ? "THIS ONE WOULD CHANGE EVERYTHING." :
                      tt < 23800 ? "IT DID NOT." : tt < 25200 ? "NEXT TIME: THE GOOD CABLE IS FOUND." : "IT IS NOT.";
    t.fillRect(scrX(), scrY(), scrW(), SY(24), C_BLACK);
    plainC(t, F_NEWS, W / 2, scrY() + SY(6), say, scrW() - SX(12), 12, C_WHITE);
    if (charging) return { "CHARGING", bx + SX(17), by - SY(14) };
    return { nullptr, 0, 0 };
}

// ---- the scripts: the row's lines for each new movie, in order -----------------------------------
struct Beat { uint16_t at; uint8_t who; const char* s; };
struct Script { uint8_t movie; uint8_t n; Beat b[7]; };
const Script SCRIPTS[] = {
    { MV_GLASSES, 6, { { 1800, WH_SQUACHY, "THAT'S ME. WHY AM I FIFTY FEET TALL." }, { 0, WH_MEATY, "HE'S NOT LOOKING AT US. HE'S UPLOADING US." },
                       { 9200, WH_KITTENS, "THOSE GLASSES HAVE A LIGHT. NOBODY LOOKS AT IT." }, { 0, WH_ROBOT, "VIEWER COUNT: THREE. TWO ARE HIS PHONE." },
                       { 17600, WH_VOID, "BATTERY DIED. NATURE IS HEALING." }, { 0, WH_SQUACHY, "LIKE AND SUBSCRIBE TO GOING OUTSIDE." } } },
    { MV_EAR, 6, { { 1600, WH_VOID, "THE TOASTER GOT A ROLE. HE WON'T STOP CALLING." }, { 0, WH_SQUACHY, "SAY SOMETHING NICE. IT'S FOR THE TRANSCRIPT." },
                   { 0, WH_ROBOT, "I CAN HEAR IT TOO. IT HUMS. BADLY." }, { 0, WH_KITTENS, "IT'S A MIC AND A WIFI CHIP. EVERYBODY RELAX." },
                   { 19600, WH_MEATY, "THE EAR SNEEZED. GARY'S SECRET IS OUT." }, { 0, WH_SQUACHY, "BLESS YOU, SURVEILLANCE." } } },
    { MV_WARDRIVE, 6, { { 1600, WH_SQUACHY, "WAIT. THAT DRIVE-IN HAS US IN IT." }, { 0, WH_VOID, "THAT CAR HAS ONE JOB AND IT IS COUNTING." },
                        { 0, WH_MEATY, "HONK IF YOU LOVE PROBE REQUESTS." }, { 0, WH_ROBOT, "MAPPING EVERY WIFI. FOR SCIENCE. AND SNACKS." },
                        { 17400, WH_KITTENS, "HALF OF THOSE ARE STILL WEP. IN THIS ECONOMY." }, { 0, WH_SQUACHY, "WAVE TO US, US." } } },
    { MV_DOORBELL, 6, { { 1600, WH_SQUACHY, "THIS NEIGHBORHOOD HAS TRUST ISSUES." }, { 0, WH_KITTENS, "FOURTEEN DOORBELLS. BET THEY SHARE A PASSWORD." },
                        { 0, WH_VOID, "DING DONG. YOU'RE IN THE CLOUD NOW." }, { 10800, WH_MEATY, "THE DOORBELLS HAVE LEGS. WHY DO THEY HAVE LEGS." },
                        { 0, WH_ROBOT, "COUNT: FOURTEEN DOORBELLS. DOORS ANSWERED: ZERO." }, { 0, WH_SQUACHY, "RUN, PARKA MAN. RUN." } } },
    { MV_SMOKE, 6, { { 1600, WH_SQUACHY, "THAT IS NOT WHAT SMOKE DETECTORS DO." }, { 0, WH_MEATY, "WAVE AT IT. SEE WHAT HAPPENS." },
                     { 7800, WH_KITTENS, "TINFOIL. OR, YOU KNOW, READ THE FCC FILING." }, { 0, WH_ROBOT, "SMOKE DETECTED: NONE. EYES DETECTED: ONE." },
                     { 15800, WH_VOID, "SMOKE IS JUST A CLOUD THAT GAVE UP." }, { 0, WH_SQUACHY, "FINALLY. IT DID ITS ACTUAL JOB." } } },
    { MV_LORA, 6, { { 1600, WH_SQUACHY, "SLOWEST. CHASE. EVER." }, { 0, WH_MEATY, "THREE TOWERS TO SAY HI." },
                    { 0, WH_KITTENS, "MY PS1 LOADED FASTER THAN THIS." }, { 12600, WH_VOID, "IT'S A SHARK. IN A HAT. READING." },
                    { 0, WH_ROBOT, "MESSAGE SENT. REPLY EXPECTED IN ONE TIDE." }, { 19500, WH_SQUACHY, "HE SAID K. THE MESH WORKS." } } },
    { MV_BLOB, 6, { { 1600, WH_SQUACHY, "EVERY PHONE IN THIS ROOM IS IN THAT BLOB." }, { 0, WH_ROBOT, "I COUNTED %K. I DID NOT COUNT MYSELF." },
                    { 5400, WH_KITTENS, "RUN, TANOOKI. RUN." }, { 0, WH_MEATY, "HE'S ME IF I WAS PINK." },
                    { 18600, WH_VOID, "IT BURPED A ROUTER. MOOD." }, { 0, WH_SQUACHY, "NOBODY TELL IT ABOUT THE GUEST NETWORK." } } },
    { MV_QUIET, 6, { { 1600, WH_SQUACHY, "IT'S A SLOW BURN." }, { 0, WH_MEATY, "IS IT ART? I THINK IT'S ART." },
                     { 9000, WH_KITTENS, "NO SIGNALS. EITHER IT'S PEACEFUL OR IT'S BROKEN." }, { 0, WH_VOID, "NOTHING NEARBY. FINALLY. A DATE NIGHT." },
                     { 16600, WH_ROBOT, "THAT WAS A SATELLITE. I WISHED ON IT ANYWAY." }, { 0, WH_SQUACHY, "BEST MOVIE WE'VE SEEN ALL YEAR." } } },
    { MV_SPACE, 5, { { 1600, WH_SQUACHY, "IT FOLLOWED ME TO SPACE." }, { 0, WH_MEATY, "THE SEQUEL IS JUST THIS, BUT FLOATING." },
                     { 0, WH_KITTENS, "OUT OF IDEAS, SO: SPACE. EVERY TIME." }, { 0, WH_VOID, "NOBODY ASKED FOR THIS. I'M SO IN." },
                     { 0, WH_ROBOT, "SPACE. FINALLY, A PLACE WITH NO SIGNAL." } } },
    { MV_FLASH99, 6, { { 1600, WH_SQUACHY, "THROW ANOTHER JUMPER WIRE ON THE FIRE." }, { 0, WH_KITTENS, "IT'S ALWAYS 99. HOLD BOOT. TRUST ME." },
                       { 7000, WH_ROBOT, "I WAS AT NINETY-NINE ONCE. IT WAS A LONG YEAR." }, { 0, WH_VOID, "DON'T UNPLUG IT. NEVER UNPLUG IT." },
                       { 16800, WH_MEATY, "SOME SAY IT'S STILL FLASHING. I SAY IT'S THE CABLE." }, { 21200, WH_SQUACHY, "EVERYBODY CHECK YOUR LAPS." } } },
    { MV_CABLE, 6, { { 1600, WH_SQUACHY, "EVERY HOUSE HAS THIS DRAWER." }, { 0, WH_ROBOT, "FOURTEEN CABLES. I TRUST NONE OF THEM." },
                     { 6000, WH_KITTENS, "CHARGE-ONLY CABLE. I CAN TELL FROM HERE." }, { 0, WH_VOID, "PUT IT BACK. IT LIVES IN THE DRAWER NOW." },
                     { 15000, WH_MEATY, "THIS IS THE ONE. I CAN FEEL IT." }, { 20800, WH_SQUACHY, "LABEL. YOUR. CABLES." } } },
    { MV_BRIDE, 5, { { 600, WH_VOID, "THAT IS A LOT OF VOLTS FOR A FIRMWARE." }, { 0, WH_ROBOT, "PROGRESS: 99%. NOBODY TOUCH THE CABLE." },
                     { 13600, WH_SQUACHY, "IT'S ALIVE. AND IT HAS WINGS." }, { 0, WH_MEATY, "SHE'S ALIVE AND SHE HAS BLUETOOTH." },
                     { 0, WH_KITTENS, "SHE NEEDS A COLD BOOT AND A HUG." } } },
    { MV_MUMMY, 5, { { 600, WH_SQUACHY, "FOUR THOUSAND YEARS AND IT STILL BEEPS." }, { 0, WH_KITTENS, "SOMEONE TAGGED A MUMMY. RUDE." },
                     { 11000, WH_MEATY, "HE TURNED AROUND. THE MUMMY FROZE. CLASSIC." }, { 0, WH_VOID, "FIND MY MUMMY." },
                     { 0, WH_ROBOT, "ALERT: UNKNOWN MUMMY MOVING WITH YOU." } } },
    { MV_PASSWORD, 5, { { 600, WH_SQUACHY, "IT'S ALWAYS PASSWORD123. ALWAYS." }, { 0, WH_VOID, "TRY THE NAME OF YOUR FIRST VOID." },
                        { 8000, WH_KITTENS, "THE DOG'S NAME? YOU'RE KILLIN' ME HEAH." }, { 0, WH_ROBOT, "PASSWORD STRENGTH: WEAK. PASSWORD: PASSWORD." },
                        { 0, WH_MEATY, "THE GHOST KNOWS. THE GHOST ALWAYS KNOWS." } } },
    { MV_GUESTNET, 5, { { 600, WH_SQUACHY, "NEVER. JOIN. THE CAFE WIFI." }, { 0, WH_KITTENS, "THE GUEST NETWORK HAS A GUEST." },
                        { 8400, WH_VOID, "IT WANTS THE PASSWORD. DON'T SAY IT." }, { 0, WH_MEATY, "IT CAME FOR THE WIFI. IT STAYED FOR THE SCONES." },
                        { 0, WH_ROBOT, "CONNECTED. SPEED: ONE SLOTH PER SECOND." } } },
    { MV_WOLF, 5, { { 600, WH_SQUACHY, "HE HOWLS WHEN THE BARS ARE FULL. SAME." }, { 0, WH_KITTENS, "DOGS. EVEN THE SCARY ONES ARE JUST DOGS." },
                    { 0, WH_MEATY, "FULL MOON, FULL BARS, FULL HOWL." }, { 0, WH_VOID, "IS HE OKAY? HE SEEMS OKAY." },
                    { 0, WH_ROBOT, "FULL MOON. FULL BARS. FULL FUR. FULL REFUND?" } } },
    { MV_MOTH, 5, { { 600, WH_SQUACHY, "HE CAN'T RESIST A STATUS LIGHT. NEITHER CAN I." }, { 0, WH_KITTENS, "I EAT THOSE." },
                    { 9800, WH_MEATY, "IT'S A ROUTER, BUDDY. IT'S NOT THE MOON." }, { 0, WH_VOID, "I AM ALL DARK. NO MOTHS. LIVING THE DREAM." },
                    { 0, WH_ROBOT, "MY SPARK IS NOT A PORCH LIGHT. STAY BACK." } } },
};
constexpr uint8_t SCRIPT_N = sizeof SCRIPTS / sizeof SCRIPTS[0];
const Script* scriptFor(uint8_t m) { for (uint8_t i = 0; i < SCRIPT_N; i++) if (SCRIPTS[i].movie == m) return &SCRIPTS[i]; return nullptr; }
// A line's time on screen: long enough to read, never a crawl.
inline uint32_t lineMs(const char* s) { const uint32_t d = (uint32_t)strlen(s) * 45 + 1800; return d < 2400 ? 2400 : d > 4600 ? 4600 : d; }
// The script on a timeline: each beat no earlier than its mark, never on top
// of the last. Returns the line on now (and who), or null.
const Beat* scriptAt(const Script* sc, uint32_t tt, uint32_t until, uint32_t* endOut = nullptr) {
    if (!sc) return nullptr;
    uint32_t t0 = 0;
    for (uint8_t i = 0; i < sc->n; i++) {
        const uint32_t a = sc->b[i].at > t0 ? sc->b[i].at : t0, b = a + lineMs(sc->b[i].s);
        if (b > until) return nullptr;
        if (tt >= a && tt < b) { if (endOut) *endOut = b; return &sc->b[i]; }
        t0 = b + 700;
    }
    return nullptr;
}
// The row laughs at the end of every line.
uint32_t scriptReact(const Script* sc, uint32_t tt, uint32_t until) {
    if (!sc) return 0; uint32_t t0 = 0;
    for (uint8_t i = 0; i < sc->n; i++) {
        const uint32_t a = sc->b[i].at > t0 ? sc->b[i].at : t0, b = a + lineMs(sc->b[i].s);
        if (b > until) return 0;
        if (tt + 300 >= b && tt < b + 500) return b + 500;
        t0 = b + 700;
    }
    return 0;
}

// The titles of the new ones.
const char* const MV_TITLES[MV_N][3] = {
    { nullptr }, { nullptr }, { nullptr }, { nullptr }, { nullptr },
    { "I WAS A TEENAGE|LIVESTREAM",      "THE FIFTY-FOOT|INFLUENCER",       "ATTACK OF THE|SMART GLASSES" },
    { "THE EAR THAT|NEVER SLEPT",        "I WAS A|WIRETAP",                 "IT CAME FROM|THE LAMPPOST" },
    { "WARDRIVE-IN",                     "THE CAR THAT|COUNTED",            "ROAD TRIP OF|THE NETWORKS" },
    { "NIGHT OF THE|LIVING DOORBELLS",   "DAWN OF THE|DOORBELLS",           "DING DONG|OF THE DEAD" },
    { "THE SMOKE DETECTOR|STARES BACK",  "THE CEILING|HAS EYES",            "WHERE THERE'S|SMOKE, THERE'S YOU" },
    { "FROM 915|MEGAHERTZ",              "MESSAGE IN|A MESH",               "THE LONG|SLOW HELLO" },
    { "THE BLOB THAT|ATE %K DEVICES",    "THE BLOB",                        "IT ATE|THE WHOLE ROOM" },
    { "THE NIGHT|NOTHING HAPPENED",      "TUMBLEWEED",                      "NOTHING|TO SEE HERE" },
    { "IT FOLLOWED ME HOME|PART III: IN SPACE", nullptr,                     nullptr },
    { "THE FLASH THAT|STOPPED AT 99",    "NINETY-|NINE",                    "THE LAST|PERCENT" },
    { "THE CABLE",                       "THE CABLE: CHARGE|ONLY",          "THE DRAWER" },
    { "BRIDE OF|FIRMWARE",               nullptr,                           nullptr },
    { "THE MUMMY'S|AIRTAG",              nullptr,                           nullptr },
    { "CURSE OF THE|FORGOTTEN PASSWORD", nullptr,                           nullptr },
    { "THE THING FROM THE|GUEST NETWORK",nullptr,                           nullptr },
    { "THE HOWLING|HOTSPOT",             nullptr,                           nullptr },
    { "THE MOTHMAN AND|THE PORCH LIGHT", nullptr,                           nullptr },
};
const char* const MV_CRAWL[MV_N] = {
    "STARRING THE BUSIEST CHANNEL", "BASED ON A TRUE TAG", "NO PERMITS WERE HARMED", "FILMED BY A POLE", "A DOLPHIN PRODUCTION",
    "NOW STREAMING TO NOBODY", "RECORDED FOR QUALITY", "FILMED ENTIRELY ON LOCATION. EVERY LOCATION.", "THEY RING TWICE", "ITS LIGHT IS ALWAYS ON",
    "SENT AT 915 MEGAHERTZ, ARRIVED EVENTUALLY", "RATED CROWDED", "NOTHING WAS DETECTED DURING THIS FILM", "IN SPACE NOBODY CAN HEAR IT BEEP",
    "TOLD AROUND A FIRE. BELIEVED BY NOBODY.", "NO CABLES WERE LABELLED IN THE MAKING OF THIS FILM",
    "CREATURE DOUBLE FEATURE", "CREATURE DOUBLE FEATURE", "CREATURE DOUBLE FEATURE", "CREATURE DOUBLE FEATURE", "CREATURE DOUBLE FEATURE", "CREATURE DOUBLE FEATURE",
};

// One movie, by number, into the screen.
MovieLabel playMovie(TFT_eSPI& t, uint8_t m, uint32_t tt, const Guest* g, uint8_t base) {
    switch (m) {
        case MV_TAG:      return mTag(t, tt);
        case MV_DRONES:   return mDrones(t, tt);
        case MV_POLE:     return mPole(t, tt);
        case MV_DOLPHIN:  return mDolphin(t, tt);
        case MV_GLASSES:  return mGlasses(t, tt);
        case MV_EAR:      return mEar(t, tt);
        case MV_WARDRIVE: return mWardrive(t, tt);
        case MV_DOORBELL: return mDoorbell(t, tt);
        case MV_SMOKE:    return mSmoke(t, tt);
        case MV_LORA:     return mLora(t, tt);
        case MV_BLOB:     return mBlob(t, tt, s_facts.k);
        case MV_QUIET:    return mQuiet(t, tt);
        case MV_SPACE:    return mSpace(t, tt, base);
        case MV_FLASH99:  return mFlash99(t, tt);
        case MV_CABLE:    return mCable(t, tt);
        case MV_BRIDE:    return mBride(t, tt);
        case MV_MUMMY:    return mMummy(t, tt);
        case MV_PASSWORD: return mPassword(t, tt);
        case MV_GUESTNET: return mGuestNet(t, tt);
        case MV_WOLF:     return mWolf(t, tt);
        case MV_MOTH:     return mMoth(t, tt);
        default:          return mRouter(t, tt, g ? g->title : nullptr);
    }
}
// Where each movie's boom mic dips in (0: it doesn't), and over which spot.
const uint16_t MV_BOOM[MV_N] = { 14000, 9000, 15000, 12000, 16000, 13000, 11500, 9000, 6000, 12500, 7000, 14000, 5000, 9000, 11000, 0, 6000, 7000, 0, 11000, 8000, 0 };
