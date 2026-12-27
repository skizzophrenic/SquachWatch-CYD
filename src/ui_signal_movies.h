// ---- MOVIE NIGHT: the rest of the features ------------------------------------------------------
// Included by ui_signal_riff.h, inside its namespace, after the first five
// pictures. A movie for each kind of catch, two made from the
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
// What a movie says on its screen: kept inside it, whatever it hangs over.
void movieSays(TFT_eSPI& t, const MovieLabel& l) {
    if (!l.s) return;
    const uint8_t k = lblCode(l.s, SX(150), W < H ? 9 : 12); const int hw = sfW(l.s, k) / 2 + SX(4), lo = scrX() + hw, hi = scrX() + scrW() - hw, top = scrY() + SY(10);
    lblC(t, l.x < lo ? lo : l.x > hi ? hi : l.x, l.y < top ? top : l.y, l.s, C_WHITE, SX(150), W < H ? 9 : 12);
}
// The left-aligned small type the movies use for their own signs and counters.
inline uint8_t smallCode(int px) { const float w = W / 320.0f; return sfPx(F_NEWS, (int)(px * (w < K ? w : K) + 0.5f)); }
inline void small(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int px = 10) { ft(t, x, y, s, c, smallCode(px)); }
inline int smallW(const char* s, int px = 10) { return sfW(s, smallCode(px)); }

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
    const int w = SX(100) > 100 ? SX(100) : 100, r1 = SY(12) + (H < 180 ? 3 : SY(4)), r2 = r1 + (SY(16) > 14 ? SY(16) : 14), h = SY(56) > r2 + 14 ? SY(56) : r2 + 14, x = W / 2 - w / 2, y = scrY() + SY(34) - (tt > 1150 ? (int)((tt - 1150) * SY(80) / 350) : 0);
    const bool shut = tt >= 800;
    t.fillRect(x, y + SY(12), w, h - SY(12), rgb(22, 22, 26)); t.drawRect(x, y + SY(12), w, h - SY(12), rgb(230, 230, 230));
    t.drawFastHLine(x + 2, y + r2 - 2, w - 4, rgb(120, 120, 120)); t.drawFastVLine(x + w / 2, y + r2 - 2, h - r2 + 2, rgb(120, 120, 120));
    const int sy = shut ? y + SY(4) : y - SY(4);
    for (int i = 0; i < 8; i++) {
        const int sx = x + i * w / 8; const uint16_t c = (i & 1) ? rgb(22, 22, 26) : rgb(236, 236, 236);
        const int lift = shut ? 0 : (8 - i) * SY(2);
        t.fillRect(sx, sy - lift, w / 8 + 1, SY(8), c);
    }
    t.fillRect(x, y + SY(4), w, SY(8), rgb(236, 236, 236));
    for (int i = 0; i < 8; i += 2) t.fillRect(x + i * w / 8 + SX(3), y + SY(4), w / 8, SY(8), rgb(22, 22, 26));
    char tk[16]; snprintf(tk, sizeof tk, "TAKE %lu", (unsigned long)take);
    small(t, x + SX(5), y + r1, "SQUACHWATCH", rgb(236, 236, 236), 10);
    small(t, x + SX(5), y + r2, "SCENE 1", rgb(236, 236, 236), 10);
    small(t, x + w / 2 + SX(5), y + r2, tk, rgb(236, 236, 236), 10);
    if (tt >= 800 && tt < 900) t.drawRect(x - 2, y - 2, w + 4, h + 4, C_WHITE);
}

// A caption across the top of the picture: a narrator, a sign, a readout.
void band(TFT_eSPI& t, const char* s, uint16_t c = C_WHITE) {
    t.fillRect(scrX(), scrY(), scrW(), SY(18), C_BLACK);
    plainC(t, F_NEWS, W / 2, scrY() + SY(4), s, scrW() - SX(12), 11, c);
}
// The cow: walking left, or right; `k` of her usual size; her helmet, for space.
void cowAt(TFT_eSPI& t, int x, int by, bool st, bool right = false, float k = 1, bool helmet = false) {
    auto part = [&](int dx, int up, int w, int h, uint16_t c) { const int ww = (int)(SX(w) * k + 0.5f), d = (int)(SX(dx) * k); t.fillRect(right ? x - d - ww : x + d, by - (int)(SY(up) * k), ww < 2 ? 2 : ww, (int)(SY(h) * k + 0.5f), c); };
    for (int l = 0; l < 4; l++) part(2 + l * 10, 9, 4, 9 - ((l + st) & 1) * 2, C_WHITE);
    part(0, 26, 36, 17, C_WHITE); part(8, 24, 10, 8, C_INK); part(24, 17, 9, 7, C_INK);
    part(-10, 32, 13, 12, C_WHITE); part(-12, 25, 8, 6, rgb(255, 176, 190)); part(-6, 30, 2, 2, C_BLACK);
    if (helmet) for (int i = 0; i < 2; i++) t.drawCircle(x + (int)((right ? 4 : -4) * SX(1) * k), by - (int)(SY(27) * k), (int)(SY(12) * k) + i, rgb(200, 230, 255));
}
// A car seen from the side, nose to the left.
void carAt(TFT_eSPI& t, int x, int base, uint16_t body) {
    t.fillRect(x, base - SY(14), SX(48), SY(11), body); t.fillRect(x + SX(9), base - SY(23), SX(26), SY(10), body);
    t.fillRect(x + SX(12), base - SY(21), SX(9), SY(7), rgb(170, 210, 230)); t.fillRect(x + SX(24), base - SY(21), SX(9), SY(7), rgb(170, 210, 230));
    for (int i = 0; i < 2; i++) { t.fillCircle(x + SX(11) + i * SX(26), base - SY(3), SY(5), C_BLACK); t.fillCircle(x + SX(11) + i * SX(26), base - SY(3), SY(2), rgb(150, 150, 150)); }
}
// A parcel, its corner of tape.
void parcelAt(TFT_eSPI& t, int x, int base, int s) {
    t.fillRect(x - s, base - s * 3 / 2, 2 * s, s * 3 / 2, rgb(190, 150, 100)); t.fillRect(x - s / 5, base - s * 3 / 2, s * 2 / 5, s * 3 / 2, rgb(236, 226, 200)); t.drawRect(x - s, base - s * 3 / 2, 2 * s, s * 3 / 2, rgb(110, 80, 50));
}
// A dolphin mid-leap. dir: 1 nose right, -1 nose left.
void dolphinAt(TFT_eSPI& t, int x, int y, int dir, int tilt) {
    const uint16_t c = rgb(255, 138, 42);
    t.fillEllipse(x, y, SX(18), SY(8), c);
    t.fillTriangle(x - dir * SX(14), y, x - dir * SX(26), y - SY(8) + tilt, x - dir * SX(24), y + SY(8) + tilt, c);
    t.fillTriangle(x - dir * SX(2), y - SY(7), x - dir * SX(6), y - SY(15), x + dir * SX(6), y - SY(6), c);
    t.fillRect(x + (dir > 0 ? -SX(4) : -SX(8)), y - 1, SX(12), SY(5), rgb(246, 246, 246)); t.fillRect(x + dir * SX(10), y - SY(3), 2, 2, C_BLACK);
}

// ---- the movies -----------------------------------------------------------------------------------
// tt is the movie's own time. Each hands back a label for the screen, or none.

// ATTACK OF THE 50-FOOT ROUTER (WiFi): it stomps in, somebody finds the cord,
// and pulls it. The city goes dark. Ten seconds later everyone has made up
// their minds: it is plugged back in, and elected.
MovieLabel mRouter(TFT_eSPI& t, uint32_t tt, const char* name) {
    const int gy = mGy(); const bool off = tt >= 10500 && tt < 15000, mayor = tt >= 20500;
    skyBand(t, scrY(), gy, off ? rgb(6, 4, 16) : rgb(26, 15, 58), off ? rgb(20, 12, 34) : rgb(90, 42, 106)); starsIn(t, off ? 60 : 24, tt);
    t.fillCircle(scrX() + SX(40), scrY() + SY(22), SY(9), rgb(246, 233, 184));
    skyline(t, gy, rgb(22, 13, 34), !off, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, off ? rgb(40, 32, 50) : rgb(106, 84, 120));
    const bool walk = tt < 6000; const float in = prog(tt, 400, 6000);
    const int hop = walk ? (int)(fabsf(sinf(tt / 420.0f)) * SY(8)) : 0;
    const int cx = scrX() + scrW() * 70 / 100 + (int)((1 - in) * SX(150)), by = gy + SY(4) - hop;
    const int ox = scrX() + SX(20);   // the outlet, on its post, and the cord all the way to it
    t.fillRect(ox - SX(2), gy - SY(10), SX(4), SY(12), rgb(60, 50, 70)); t.fillRect(ox - SX(8), gy - SY(28), SX(16), SY(20), rgb(230, 226, 214));
    for (int i = 0; i < 2; i++) { t.fillRect(ox - SX(4), gy - SY(24) + i * SY(9), 2, SY(5), C_INK); t.fillRect(ox + SX(3), gy - SY(24) + i * SY(9), 2, SY(5), C_INK); }
    const int hx = scrX() + SX(56);   // his spot
    const int ex = off ? hx + SX(16) : ox + SX(5), ey = off ? gy - SY(20) : gy - SY(13);
    for (int d = 0; d < 2; d++) { t.drawLine(ex, ey + d, ex + SX(18), gy + SY(6) + d, C_BLACK); t.drawLine(ex + SX(18), gy + SY(6) + d, cx - SX(46), by - SY(8) + d, C_BLACK); }
    t.fillRect(ex - SX(3), ey - SY(3), SX(7), SY(7), rgb(40, 40, 44));
    for (int i = -1; i <= 1; i++) {   // three antennas; they droop without power
        const int ax = cx + i * SX(30), tx = off ? ax + (i ? i : 1) * SX(20) : ax + i * SX(8), ty = off ? by - SY(40) : by - SY(70);
        for (int d = -1; d <= 1; d++) t.drawLine(ax + d, by - SY(32), tx + d, ty, rgb(43, 43, 52));
        t.fillCircle(tx, ty, SY(3), rgb(43, 43, 52));
    }
    t.fillRect(cx - SX(48), by - SY(36), SX(96), SY(32), rgb(59, 59, 72)); t.fillRect(cx - SX(48), by - SY(36), SX(96), SY(4), rgb(90, 90, 108));
    t.fillRect(cx - SX(44), by - SY(4), SX(10), SY(5), C_BLACK); t.fillRect(cx + SX(34), by - SY(4), SX(10), SY(5), C_BLACK);
    for (int s = -1; s <= 1; s += 2) {   // two big lights for eyes
        if (off) t.fillRect(cx + s * SX(18) - SX(6), by - SY(22), SX(12), 2, C_BLACK);
        else { t.fillCircle(cx + s * SX(18), by - SY(22), SY(6), tt < 15000 || mayor ? C_GRN : rgb(255, 176, 40)); t.fillCircle(cx + s * SX(18) - SX(2), by - SY(22), SY(2), C_INK); }
    }
    for (int i = 0; i < 6 && !off; i++) t.fillRect(cx - SX(38) + i * SX(13), by - SY(11), SX(5), SY(3), ((tt / 160) + i) % 3 ? C_GRN : rgb(26, 74, 36));
    if (!off && !mayor) for (int i = 0; i < 3; i++) { const int rr = (int)((tt / 25 + i * 18) % 40) + 8; dotArc(t, cx, by - SY(70), rr * H / 240, 3.6f, 5.8f, rgb(120, 220, 255)); }
    if (mayor) {   // the hat, the sash, the confetti
        t.fillRect(cx - SX(20), by - SY(42), SX(40), SY(5), C_INK); t.fillRect(cx - SX(13), by - SY(62), SX(26), SY(21), C_INK); t.fillRect(cx - SX(13), by - SY(47), SX(26), SY(4), C_RED);
        t.fillRect(cx - SX(40), by - SY(14), SX(80), SY(11), rgb(200, 30, 60)); lblC(t, cx, by - SY(9), "MAYOR", C_WHITE, SX(70), 9);
        static const uint16_t CF[4] = { C_YEL, C_CYAN, C_PINK, C_GRN };
        for (int i = 0; i < 26; i++) t.fillRect(scrX() + (int)(unit(i * 7) * scrW()), scrY() + (int)((tt / 14 + (uint32_t)(unit(i * 13) * 400)) % (uint32_t)(gy - scrY())), SX(3), SY(2), CF[i & 3]);
    }
    if (tt > 6500) {   // the one person who looked for the plug
        const float w = prog(tt, 6500, 9600);
        squachy(t, wear(O_CAPTAIN), scrX() - SX(20) + (int)(w * (hx - scrX() + SX(20))), gy + SY(4), tt, 0.62f, false, mayor ? VP::CHEER : tt > 9600 && tt < 10500 ? VP::POINT : tt >= 15000 && tt < 16500 ? VP::STARTLED : VP::NONE);
    }
    if (tt < 6500) return { name, cx, by - SY(82) };
    if (off) { static char n[8]; const int k = (int)((tt - 10500) / 430) + 1; snprintf(n, sizeof n, "%d...", k > 10 ? 10 : k); return { n, scrX() + scrW() / 2 - SX(10), scrY() + SY(40) }; }
    if (tt >= 15400 && tt < 18000) return { "HELLO AGAIN.", cx - SX(6), scrY() + SY(16) };
    if (tt >= 18000 && !mayor) return { "UPDATE 1 OF 47", cx - SX(6), scrY() + SY(16) };
    return { nullptr, 0, 0 };
}

// IT FOLLOWED ME HOME (trackers): it hides behind a lamppost, badly. He gets
// home and locks the door. It is in the good chair, with his keys. And then
// something else beeps.
MovieLabel mTag(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    if (tt < 9000) {   // the street
        skyBand(t, scrY(), gy, rgb(255, 154, 90), rgb(58, 26, 74)); skyline(t, gy, rgb(42, 20, 48), true, tt);
        t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(122, 100, 112)); t.fillRect(scrX(), gy, scrW(), 2, rgb(154, 132, 146));
        const bool look = tt >= 4000 && tt < 6000, run = tt >= 6000;
        const int post = scrX() + SX(98);
        const int wx = tt < 4000 ? scrX() + SX(40) + (int)(prog(tt, 0, 4000) * SX(110)) : look ? scrX() + SX(150) : scrX() + SX(150) + (int)(prog(tt, 6000, 8200) * SX(170));
        const int tx = look ? post + 1 : wx - SX(46), ty = look ? gy - SY(14) : gy - SY(12) - (int)(fabsf(sinf(tt / (run ? 90.0f : 230.0f))) * SY(9));
        tagAt(t, tx, ty, SY(10));
        for (int i = 0; i < 4; i++) { const int lx = scrX() + SX(28) + i * SX(70); t.fillRect(lx, gy - SY(52), SX(4), SY(52), rgb(26, 16, 24)); t.fillCircle(lx + 1, gy - SY(53), SY(4), rgb(255, 232, 160)); }
        squachy(t, wear(O_PARKA), wx, gy + SY(4), run ? tt * 2 : tt, 0.95f, false, look ? VP::LOOK_AROUND : run ? VP::STARTLED : VP::NONE);
        if (look && tt > 4500) return { "?", wx, gy - SY(70) };
        return { nullptr, 0, 0 };
    }
    // home
    const bool lamp = tt >= 12800;
    skyBand(t, scrY(), gy, lamp ? rgb(150, 112, 74) : rgb(40, 34, 52), lamp ? rgb(120, 84, 56) : rgb(30, 26, 42));
    for (int i = 0; i < scrW(); i += SX(18)) t.drawFastVLine(scrX() + i, scrY(), gy - scrY(), lamp ? rgb(134, 98, 64) : rgb(36, 30, 48));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, lamp ? rgb(92, 58, 40) : rgb(28, 20, 28));
    const int dx = scrX() + SX(24);   // the door, and three locks going on
    t.fillRect(dx, gy - SY(70), SX(38), SY(70), lamp ? rgb(110, 62, 40) : rgb(56, 34, 36)); t.fillCircle(dx + SX(31), gy - SY(34), SY(2), C_YEL);
    for (int i = 0; i < 3; i++) if (tt >= 10200 + i * 500u) t.fillRect(dx + SX(26), gy - SY(60) + i * SY(7), SX(14), SY(4), rgb(200, 200, 210));
    const int ch = scrX() + scrW() - SX(66);   // the good chair
    t.fillRect(ch - SX(26), gy - SY(50), SX(52), SY(48), lamp ? rgb(150, 44, 58) : rgb(46, 22, 34)); t.fillRect(ch - SX(32), gy - SY(26), SX(12), SY(26), lamp ? rgb(172, 58, 72) : rgb(56, 26, 40)); t.fillRect(ch + SX(20), gy - SY(26), SX(12), SY(26), lamp ? rgb(172, 58, 72) : rgb(56, 26, 40));
    const int lx = scrX() + scrW() - SX(20);   // the lamp
    t.fillRect(lx - 1, gy - SY(66), 3, SY(66), rgb(60, 50, 50)); t.fillTriangle(lx - SX(13), gy - SY(62), lx, gy - SY(86), lx + SX(13), gy - SY(62), lamp ? rgb(255, 232, 160) : rgb(70, 62, 66));
    const float give = out3(prog(tt, 15800, 17600));
    const int hx = scrX() + SX(94), kx = ch - (int)(give * SX(62)), ky = gy - SY(34) - (int)(sinf(give * 3.14159f) * SY(16)) + (int)(give * SY(16));
    if (lamp) {
        tagAt(t, kx, ky, SY(12));
        t.fillRect(kx - SX(5), ky - SY(3), SX(3), SY(3), C_INK); t.fillRect(kx + SX(3), ky - SY(3), SX(3), SY(3), C_INK);
        if (tt >= 15800) { t.drawCircle(kx - SX(15), ky + SY(4), SY(4), C_YEL); for (int i = 0; i < 2; i++) { t.fillRect(kx - SX(18) + i * SX(5), ky + SY(8), SX(2), SY(9), i ? rgb(210, 210, 220) : C_YEL); t.fillRect(kx - SX(16) + i * SX(5), ky + SY(14), SX(2), SY(2), i ? rgb(210, 210, 220) : C_YEL); } }   // his keys
    }
    const bool other = tt >= 20200;
    squachy(t, wear(O_PARKA), hx, gy + SY(4), tt, 0.95f, false, other ? VP::LOOK_AROUND : tt >= 17600 ? VP::CHEER : lamp && tt < 15800 ? VP::STARTLED : VP::NONE);
    if (other) {   // on the back of his hood: not his
        const int bx = hx - SX(20), by = gy - SY(48); tagAt(t, bx, by, SY(6)); const bool on = (tt / 350) & 1;
        t.fillCircle(bx, by, SY(2), on ? C_RED : rgb(90, 0, 0)); if (on) dotArc(t, bx, by, SY(11), 0, 6.28f, C_RED);
        if (tt >= 22600) return { "...WHO'S THAT?", ch - SX(44), gy - SY(86) };
        return { on ? "BEEP" : nullptr, bx - SX(4), gy - SY(80) };
    }
    if (tt >= 9400 && tt < 12400) return { "PHEW.", hx + SX(4), gy - SY(74) };
    if (tt >= 13300 && tt < 15800) return { "YOU'RE LATE.", ch - SX(14), gy - SY(60) };
    if (tt >= 17000 && tt < 20000) return { "YOU DROPPED THESE.", ch - SX(44), gy - SY(86) };
    return { nullptr, 0, 0 };
}

// NIGHT OF THE LIVING DRONES: lights over a farmhouse. They form up. They
// have a message. It is not a big message.
struct Forma { uint8_t w; uint32_t r[5]; };   // a shape, five rows of dots, the top bit on the left
MovieLabel mDrones(TFT_eSPI& t, uint32_t tt) {
    static const Forma HI = { 7, { 0b1010111, 0b1010010, 0b1110010, 0b1010010, 0b1010111 } };
    static const Forma ASK = { 21, { 0b100010111011101110110, 0b100010010010000100001, 0b101010010011000100010, 0b101010010010000100000, 0b010100111010001110010 } };
    static const Forma BAT = { 13, { 0b1111111111110, 0b1110000000010, 0b1110000000011, 0b1110000000010, 0b1111111111110 } };
    constexpr int N = 44;
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(5, 8, 24), rgb(26, 42, 74)); starsIn(t, 36, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 90, 52));
    const int fx = scrX() + SX(20);
    t.fillRect(fx, gy - SY(24), SX(40), SY(24), rgb(18, 12, 8)); t.fillTriangle(fx - SX(4), gy - SY(24), fx + SX(44), gy - SY(24), fx + SX(20), gy - SY(40), rgb(18, 12, 8));
    t.fillRect(fx + SX(8), gy - SY(17), SX(9), SY(8), C_YEL); t.fillRect(fx + SX(24), gy - SY(17), SX(9), SY(17), tt > 5600 ? rgb(255, 216, 138) : rgb(40, 26, 18));
    // where drone i belongs, in shape k
    const int cx = scrX() + scrW() * 56 / 100, cy = scrY() + SY(36);
    auto spot = [&](int k, int i, int& x, int& y) {
        if (k == 0) { const float a = i * 6.283f / N + tt / 2200.0f; x = cx + (int)(cosf(a) * SX(80)); y = cy + (int)(sinf(a) * SY(15)) + (i % 5 == 0 ? -SY(14) : 0); return; }
        const Forma& f = k == 1 ? HI : k == 2 ? ASK : BAT;
        int n = 0; for (int r = 0; r < 5; r++) n += __builtin_popcount(f.r[r]);
        int want = i % n; const int px = k == 1 ? SX(13) : k == 2 ? SX(9) : SX(10), py = SY(11);
        for (int r = 0; r < 5; r++) for (int c = 0; c < f.w; c++) if (f.r[r] >> (f.w - 1 - c) & 1) { if (!want--) { x = cx + (2 * c - f.w + 1) * px / 2; y = cy + (r - 2) * py; return; } }
        x = cx; y = cy;
    };
    static const uint16_t AT[4] = { 0, 4200, 9000, 14200 };
    int k = 3; while (k > 0 && tt < AT[k]) k--;
    const float m = k ? prog(tt, AT[k], AT[k] + 1100) : 1.0f, e = m * m * (3 - 2 * m);
    for (int i = 0; i < N; i++) {
        int x, y; spot(k, i, x, y);
        if (e < 1) { int a, b; spot(k - 1, i, a, b); x = a + (int)((x - a) * e); y = b + (int)((y - b) * e); }
        const bool last = i == 0; uint16_t c = k == 3 ? ((tt / 400) & 1 ? C_RED : rgb(110, 0, 10)) : k == 2 ? C_CYAN : k == 1 ? C_YEL : ((tt / 200 + i) & 1) ? C_RED : C_GRN;
        const uint32_t drop = 17600 + (uint32_t)(unit(i * 17) * 2600);
        if (!last && tt >= drop) { const float q = (tt - drop) / 700.0f; const int gx = x + (int)((unit(i * 5) - 0.5f) * SX(60)), gyy = gy + SY(2) + (int)(unit(i * 3) * SY(7)); x = q >= 1 ? gx : x + (int)((gx - x) * q); y = q >= 1 ? gyy : y + (int)((gyy - y) * q * q); c = rgb(90, 90, 100); }
        if (last && tt >= 20600) { x = cx + (int)(sinf(tt / 900.0f) * SX(8)); y = cy + (int)(sinf(tt / 500.0f) * SY(3)); c = (tt / 500) & 1 ? C_YEL : rgb(120, 100, 0); }
        t.drawFastHLine(x - SX(4), y - SY(2), SX(9), rgb(130, 130, 144)); t.fillRect(x - SX(2), y - SY(1), SX(5), SY(4), c);
    }
    if (tt > 5600) squachy(t, wear(O_PLAIN), fx + SX(28) + (int)(prog(tt, 5600, 7600) * SX(34)), gy + SY(6), tt, 0.62f, false, tt >= 17800 && tt < 20600 ? VP::STARTLED : tt >= 11600 && tt < 14200 ? VP::NONE : VP::NONE, tt > 7600 && tt < 9200);
    if (tt >= 11800 && tt < 14200) return { "NO.", fx + SX(62), gy - SY(46) };
    if (tt >= 18000 && tt < 20600) return { ((tt / 420) & 1) ? "PLOP" : "PLOP PLOP", scrX() + scrW() * 72 / 100, gy - SY(14) };
    if (tt >= 22200) return { "...HI.", cx, cy + SY(20) };
    return { nullptr, 0, 0 };
}

// THE WATCHER ON THE POLE (plate readers): it reads everything that goes by.
// Everything. Then the city puts up a second one, and they see each other.
void poleAt(TFT_eSPI& t, int x, int top, int gy, int dir, uint32_t tt, bool on) {
    t.fillRect(x - SX(2), top, SX(4), gy - top, rgb(42, 42, 48)); t.fillRect(x - SX(9), top - SY(2), SX(18), SY(4), rgb(42, 42, 48));
    t.fillRect(x + (dir > 0 ? 0 : -SX(20)), top + SY(3), SX(20), SY(11), rgb(70, 70, 84)); t.fillRect(x + (dir > 0 ? SX(18) : -SX(22)), top + SY(5), SX(4), SY(7), rgb(24, 24, 30));
    if (on) t.fillRect(x + dir * SX(8), top + SY(6), SX(3), SY(3), (tt / 500) & 1 ? C_RED : rgb(96, 0, 0));
}
MovieLabel mPole(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(10, 10, 30), rgb(32, 32, 64)); starsIn(t, 20, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(74, 74, 90));
    for (int i = 0; i < scrW(); i += SX(30)) t.fillRect(scrX() + i, gy + SY(12), SX(14), 2, rgb(216, 192, 96));
    static const char* const LOG[5] = { "4-TACOS", "COW", "CLOUD", "SHARK (?)", "POLE" };
    const bool love = tt >= 17000; const int px = scrX() + SX(34), top = scrY() + SY(26);
    const int idx = tt < 1000 ? -1 : (int)((tt - 1000) / 3000); const uint32_t it = tt < 1000 ? 0 : (tt - 1000) % 3000;
    if (!love) {   // the cone it looks through
        const bool two = tt >= 13400;
        if (!two) t.fillTriangle(px + SX(22), top + SY(8), px + SX(66), gy, px + SX(130), gy, rgb(70, 24, 34));
    }
    if (idx >= 0 && idx < 4) {   // what goes by
        const int x = scrX() + scrW() + SX(10) - (int)(it * (uint32_t)(scrW() + SX(70)) / 3000);
        if (idx == 0) carAt(t, x, gy + SY(6), rgb(90, 106, 190));
        else if (idx == 1) {
            cowAt(t, x, gy + SY(4), (it / 200) & 1);
        } else if (idx == 2) { t.fillEllipse(x + SX(20), gy - SY(30), SX(24), SY(9), rgb(210, 214, 230)); t.fillCircle(x + SX(12), gy - SY(37), SY(9), rgb(210, 214, 230)); t.fillCircle(x + SX(28), gy - SY(39), SY(11), rgb(210, 214, 230)); }
        else squachy(t, wear(O_SHARK), x + SX(20), gy + SY(6), tt, 0.85f, false, VP::NONE);
    }
    poleAt(t, px, top, gy, 1, tt, true);
    const int qx = scrX() + scrW() - SX(34); const float up = out3(prog(tt, 13400, 15800));
    if (up > 0) { const bool cl = clipOn(t, scrX(), scrY(), scrW(), gy - scrY()); poleAt(t, qx, gy - (int)(up * (gy - top)), gy, -1, tt, true); if (cl) t.resetViewport(); clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY()); }
    // the log
    const int lw = SX(136), lx = scrX() + (scrW() - lw) / 2, ly = scrY() + SY(4), LH = SY(11) > 12 ? SY(11) : 12, rows = H < 180 ? 3 : 5;
    int n = 0; for (int i = 0; i < 4; i++) if (tt >= 1000 + i * 3000u + 1650) n = i + 1;
    if (tt >= 16200) n = 5;
    t.fillRect(lx, ly, lw, 4 + rows * LH, rgb(4, 16, 8)); t.drawRect(lx, ly, lw, 4 + rows * LH, rgb(40, 110, 60));
    for (int i = n > rows ? n - rows : 0, r = 0; i < n; i++, r++) { const char* s = love && i == 4 ? "POLE" : LOG[i]; small(t, lx + SX(5), ly + 3 + r * LH, s, C_GRN, 9); small(t, lx + lw - SX(5) - smallW("SAVED", 9), ly + 3 + r * LH, "SAVED", rgb(90, 200, 120), 9); }
    if (idx >= 0 && idx < 4 && it >= 1650 && it < 1760) t.fillRect(scrX(), gy - SY(40), scrW(), SY(40), rgb(200, 200, 210));
    if (love) for (int i = 0; i < 4; i++) {   // hearts, both ways
        const uint32_t h = (tt + i * 650) % 2600; const float q = h / 2600.0f; const bool r = i & 1;
        const int x = r ? px + SX(24) + (int)(q * (qx - px - SX(48))) : qx - SX(24) - (int)(q * (qx - px - SX(48))), y = gy - SY(16) - (int)(sinf(q * 3.14159f) * SY(14)), s = SY(4);
        t.fillCircle(x - s / 2 - 1, y, s / 2 + 1, C_PINK); t.fillCircle(x + s / 2 + 1, y, s / 2 + 1, C_PINK); t.fillTriangle(x - s - 1, y + 1, x + s + 1, y + 1, x, y + s + 3, C_PINK);
    }
    if (tt >= 19000) return { "THEY SAVED EACH OTHER.", scrX() + scrW() / 2, H < 180 ? ly + 4 + rows * LH + 8 : gy - SY(42) };
    return { nullptr, 0, 0 };
}

// REVENGE OF THE DOLPHIN (pocket radios): one button, opens everything. The
// garage, a sunroof, the shark tank. The shark was taking notes.
MovieLabel mDolphin(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy(), sea = gy - SY(6), bx = scrX() + SX(96);   // the beach, then the sea
    skyBand(t, scrY(), sea, rgb(94, 200, 255), rgb(200, 240, 255)); t.fillCircle(scrX() + scrW() - SX(90), scrY() + SY(18), SY(11), rgb(255, 242, 160));
    t.fillRect(bx, sea, scrX() + scrW() - bx, scrB() - sea, rgb(26, 106, 176)); t.fillRect(scrX(), gy, bx - scrX(), scrB() - gy, rgb(232, 210, 138)); t.fillTriangle(bx, gy, bx, scrB(), bx + SX(16), scrB(), rgb(232, 210, 138));
    for (int i = 0; i < scrX() + scrW() - bx - SX(6); i += SX(12)) t.fillRect(bx + i + (int)((tt / 40) % SX(6)), sea + SY(5) + ((i / SX(12)) & 1) * SY(7), SX(6), 2, rgb(138, 208, 255));
    const bool shut = tt >= 19000 && tt < 22600;
    const float door = tt < 19000 ? prog(tt, 2200, 3000) : shut ? 1 - prog(tt, 19000, 19700) : prog(tt, 22600, 23400);   // the garage
    const int hx = scrX() + SX(8), hw = SX(78), dx = hx + SX(14), dw = SX(50), dh = SY(34);
    t.fillRect(hx, gy - SY(50), hw, SY(50), rgb(236, 224, 200)); t.fillTriangle(hx - SX(5), gy - SY(50), hx + hw + SX(5), gy - SY(50), hx + hw / 2, gy - SY(74), rgb(180, 70, 60));
    t.fillRect(dx, gy - dh, dw, dh, rgb(40, 34, 40));
    const bool roof = tt >= 5700;
    if (tt < 19000) { t.fillRect(dx + SX(3), gy - SY(13), dw - SX(6), SY(9), rgb(200, 58, 58)); t.fillRect(dx + SX(12), gy - SY(21), SX(26), SY(9), rgb(200, 58, 58)); t.fillRect(dx + SX(14), gy - SY(19), SX(22), SY(5), rgb(170, 210, 230)); if (roof) t.fillRect(dx + SX(30), gy - SY(28), SX(3), SY(8), rgb(200, 58, 58)); for (int i = 0; i < 2; i++) t.fillCircle(dx + SX(12) + i * SX(26), gy - SY(3), SY(4), C_BLACK); }
    else { t.fillEllipse(dx + SX(24), gy - SY(10), SX(18), SY(8), rgb(255, 138, 42)); t.fillRect(dx + SX(12), gy - SY(13), 2, 2, C_BLACK); if (!shut) t.fillEllipse(dx + SX(8), gy - SY(8), SX(3), SY(2), rgb(200, 90, 20)); }   // him, hiding
    const int cover = (int)((1 - door) * dh); t.fillRect(dx, gy - dh, dw, cover, rgb(206, 200, 190)); for (int y = 0; y < cover; y += SY(7)) t.drawFastHLine(dx, gy - dh + y, dw, rgb(170, 164, 154));
    // the tank
    const int tx = scrX() + scrW() - SX(66), tw = SX(56), th = SY(36); const bool open = tt >= 9300; const bool out = tt >= 11200;
    t.fillRect(tx, sea - th, tw, th, rgb(70, 160, 210)); t.drawRect(tx, sea - th, tw, th, rgb(230, 240, 250));
    if (!out) { const int sx = tx + tw / 2 + (int)(sinf(tt / 500.0f) * SX(14)); t.fillTriangle(sx - SX(8), sea - SY(8), sx, sea - SY(24), sx + SX(8), sea - SY(8), rgb(90, 100, 120)); }
    if (open) t.fillRect(tx - SX(3), sea - th - SY(18), SX(4), SY(18), rgb(230, 240, 250)); else t.fillRect(tx - SX(2), sea - th, SX(5), th, rgb(230, 240, 250));
    t.fillRect(tx + SX(10), sea - th - SY(14), SX(36), SY(12), rgb(250, 230, 90)); lblC(t, tx + SX(28), sea - th - SY(8), "SHARK", C_INK, SX(34), 9);
    // three leaps, three presses
    const uint32_t leap = tt < 600 ? 9 : (tt - 600) / 3500; const float ph = tt < 600 ? 0 : ((tt - 600) % 3500) / 2900.0f;
    if (leap < 3 && ph < 1) {
        const bool r = leap == 2; const int x = r ? bx + SX(20) + (int)(ph * SX(70)) : scrX() + scrW() - SX(90) - (int)(ph * SX(60)), y = sea - (int)(sinf(ph * 3.14159f) * SY(56));
        dolphinAt(t, x, y, r ? 1 : -1, ph < 0.5f ? SY(4) : -SY(4));
        if (ph > 0.4f && ph < 0.75f) ringsAt(t, x + (r ? SX(20) : -SX(20)), y, tt, C_YEL, 2, 26, 0, 6.28f);
        if (ph > 0.4f) return { "BEEP", x, y - SY(20) };
        return { nullptr, 0, 0 };
    }
    if (tt >= 11600 && tt < 19000) {   // out it comes: there and back, fin close behind
        const float q = prog(tt, 11600, 18800); const float z = q < 0.5f ? q * 2 : (1 - q) * 2; const int dir = q < 0.5f ? 1 : -1;
        const int x = bx + SX(10) + (int)(z * SX(110)), y = sea - (int)(fabsf(sinf(tt / 260.0f)) * SY(22)), fx = x - dir * SX(44);
        dolphinAt(t, x, y, dir, 0);
        if (fx > bx) { t.fillTriangle(fx - SX(9), sea + SY(2), fx + dir * SX(3) - SX(2), sea - SY(16), fx + SX(9), sea + SY(2), rgb(90, 100, 120)); t.drawFastHLine(fx - SX(14), sea + SY(3), SX(28), C_WHITE); }
        return { nullptr, 0, 0 };
    }
    if (tt >= 19400) {   // on foot now
        const int sx = scrX() + SX(106) + (int)((1 - prog(tt, 19400, 20600)) * SX(66));
        squachy(t, wear(O_SHARK), sx, gy + SY(5), tt, 0.95f, false, tt >= 22200 ? VP::POINT : VP::NONE);
        if (tt >= 22200) ringsAt(t, sx - SX(26), gy - SY(30), tt, C_YEL, 2, 22, 0, 6.28f);
        if (tt >= 20800 && tt < 22200) return { "KNOCK KNOCK", sx + SX(40), gy - SY(74) };
        if (tt >= 22200) return { tt < 23800 ? "BEEP" : "SAME BUTTON.", sx + SX(40), gy - SY(74) };
    }
    if (open && tt < 11600) return { "UH OH", tx + tw / 2 - SX(8), sea - th - SY(26) };
    return { nullptr, 0, 0 };
}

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
    char cnt[24]; snprintf(cnt, sizeof cnt, "%lu WATCHING", (unsigned long)(ended ? (tt >= 21600 ? 1 : 0) : tt < 12000 ? 1200 + tt / 23 : 1721 - (unsigned)(prog(tt, 12000, 15600) * 1019)));
    const int pw = SX(92) > 92 ? SX(92) : 92, px = scrX() + scrW() - pw - SX(4), py = scrY() + SY(18), ph = SY(70);
    small(t, px + pw - smallW(cnt), scrY() + SY(4), cnt, C_WHITE);
    t.fillRect(px, py, pw, ph, rgb(10, 6, 20)); t.drawRect(px, py, pw, ph, rgb(90, 60, 120));
    if (tt >= 22200) { small(t, px + SX(4), py + SY(12), "MOM: HI HONEY", C_PINK, 10); if (tt >= 23600) small(t, px + SX(4), py + SY(12) + (SY(16) > 13 ? SY(16) : 13), "MOM: WEAR A HAT", C_PINK, 10); }
    else if (ended) { lblC(t, px + pw / 2, py + ph / 2 - SY(8), "CHAT IS", C_MUTE, pw - 4); lblC(t, px + pw / 2, py + ph / 2 - SY(8) + (SY(14) > 13 ? SY(14) : 13), "OFFLINE", C_MUTE, pw - 4); }
    static const char* const CHAT[] = { "FIRST", "W", "IS THAT MY HOUSE", "SAY HI TO MOM", "HE'S SO TALL", "LIKE + SUB", "BATTERY 3%", "DANCE DANCE", "OMG HE DID IT", "W W W", "IS THIS AN AD", "SKIP", "SKIP SKIP", "GOTTA GO", "BATTERY 1%", "RIP" };
    const int step = (int)(tt / 1100), LH = SY(13) > 12 ? SY(13) : 12;
    for (int i = 0; i < 5 && !ended; i++) {
        const int k = step - i; if (k < 0) break;
        const int y = py + ph - LH - i * LH; if (y < py + 2) break;
        small(t, px + SX(4), y, CHAT[(k > 15 ? 15 : k)], (k & 1) ? rgb(120, 220, 255) : rgb(255, 200, 120), 9);
    }
    if (tt >= 12000 && tt < 16000) {   // he has a sponsor
        const float in = out3(prog(tt, 12000, 12700)) - prog(tt, 15600, 16000); const int bh = SY(17) > 13 ? SY(17) : 13, by = gy - bh - SY(4), bx = scrX() + SX(6) - (int)((1 - in) * scrW());
        bar(t, bx, by, scrW() - SX(12), bh, C_YEL); lblC(t, bx + scrW() / 2 - SX(6), by + bh / 2, scrW() < 260 ? "SANDWICH INSURANCE" : "#AD  SANDWICH INSURANCE. CODE: GARY", C_INK, scrW() - SX(20), 11);
    }
    if (ended) { const int bx = scrX() + SX(8), bw = px - bx - SX(8);
                 t.fillRect(bx, scrY() + SY(20), bw, SY(34), rgb(20, 0, 10)); t.drawRect(bx, scrY() + SY(20), bw, SY(34), C_RED);
                 lblC(t, bx + bw / 2, scrY() + SY(30), "STREAM ENDED", C_RED, bw - 6); if (H >= 180) lblC(t, bx + bw / 2, scrY() + SY(44), "LOW BATTERY", C_WHITE, bw - 6); }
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
    if (tt >= 13000) {   // the other one. It walked
        const float q = prog(tt, 13000, 17600); const bool go = q < 1; const int hop = go ? (int)(fabsf(sinf(tt / 150.0f)) * SY(4)) : sneeze ? (int)(fabsf(sinf(tt / 110.0f)) * SY(7)) : 0;
        const int wx = scrX() + scrW() + SX(14) - (int)(q * (scrX() + scrW() + SX(14) - px - SX(54))), wy = gy - SY(19) - hop;
        for (int l = -1; l <= 1; l += 2) { const int lift = go && (((tt / 150) & 1) == (l < 0)) ? SY(3) : 0; t.fillRect(wx + l * SX(4) - 1, wy + SY(10), 3, SY(12) + hop - lift, rgb(216, 138, 104)); t.fillRect(wx + l * SX(4) - SX(4), wy + SY(21) + hop - lift, SX(6), SY(2) + 1, rgb(216, 138, 104)); }
        t.fillEllipse(wx, wy, SX(10), SY(15), rgb(240, 176, 144)); t.fillEllipse(wx - SX(1), wy, SX(6), SY(10), rgb(216, 138, 104)); t.fillEllipse(wx - SX(2), wy + SY(1), SX(3), SY(6), rgb(184, 106, 80)); t.fillCircle(wx + 1, wy + SY(10), SY(5), rgb(240, 176, 144));
    }
    if (sneeze) {
        lblC(t, ex, ey + ry + SY(14), "ACHOO!", C_YEL, SX(80));
        const float p = prog(tt, 19500, 21500);
        for (int i = 0; i < 3; i++) { const int x = ex + rx + SX(50) + (int)(i * SX(40) * p), y = scrY() + SY(14) + i * (SY(16) > 13 ? SY(16) : 13) + (int)(sinf(p * 3.14159f) * SY(4)); lblC(t, x, y, EAR_BITS[i], rgb(255, 240, 200), SX(120)); }
        return { nullptr, 0, 0 };
    }
    if (tt >= 21500) {   // the transcript, out of the ear, to the ground
        const int ph = (int)(prog(tt, 21500, 23200) * (gy - ey - SY(6))), qx = ex + rx / 2;
        t.fillRect(qx, ey, SX(30), ph, rgb(246, 242, 226));
        for (int y = SY(5); y < ph - 2; y += SY(6)) t.fillRect(qx + SX(3), ey + y, SX(12) + (int)(unit(y) * SX(12)), 2, (y / SY(6)) % 4 == 2 ? C_RED : rgb(120, 116, 110));
        return { tt >= 22000 ? "TRANSCRIPT: IT WAS GARY." : nullptr, scrX() + scrW() * 60 / 100, scrY() + SY(18) };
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
    {   // this movie, an hour's drive smaller: the car, and its own drive-in
        const int ix = dx + SX(14), iw = dw - SX(28), ih = dh - SY(10), iy = dy + SY(4), rx = ix + iw - SX(34), base = iy + ih * 70 / 100;
        t.fillRect(ix, iy, iw, ih, rgb(20, 26, 56)); t.fillRect(ix, base, iw, iy + ih - base, rgb(42, 42, 48)); t.fillRect(rx, iy + SY(4), SX(30), SY(17), rgb(216, 212, 200)); t.fillRect(rx + SX(3), iy + SY(6), SX(24), SY(12), rgb(20, 26, 56));
        t.fillRect(rx + SX(17), iy + SY(7), SX(8), SY(5), rgb(216, 212, 200)); t.fillRect(rx + SX(5) + (int)(prog(tt, 0, 17000) * SX(9)), iy + SY(14), SX(4), SY(2), rgb(200, 58, 58));
        const int mx = ix + SX(4) + (int)(prog(tt, 0, 17000) * (iw - SX(24))); t.fillRect(mx, base - SY(2), SX(15), SY(5), rgb(200, 58, 58)); t.fillRect(mx + SX(3), base - SY(6), SX(8), SY(4), rgb(168, 42, 42)); t.fillRect(mx + SX(6), base - SY(16), 1, SY(10), rgb(216, 216, 224)); t.fillRect(mx + SX(2), base + SY(2), SX(3), SY(3), C_BLACK); t.fillRect(mx + SX(10), base + SY(2), SX(3), SY(3), C_BLACK);
    }
    for (int i = 0; i < 3; i++) { const int hx = scrX() + SX(8) + i * SX(48); houseAt(t, hx, gy, SX(32), SY(22), rgb(58, 48, 72), rgb(36, 28, 48), (i + tt / 2000) & 1); ringsAt(t, hx + SX(16), gy - SY(40), tt + i * 300, rgb(120, 220, 255), 2, 16, 3.7f, 5.7f); }
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 42, 48));
    for (int i = 0; i < scrW(); i += SX(26)) t.fillRect(scrX() + i, gy + SY(10), SX(12), 2, rgb(200, 176, 80));
    const bool dry = tt >= 17000;
    const float run = (dry ? 17000.0f + (tt - 17000) * 0.0f : (float)tt) / 17000.0f;
    const int cx = scrX() + SX(40) + (int)(run * (scrW() - SX(110))), cy = gy + SY(6);
    const int Q = SX(1) * 3 / 2 > 1 ? SX(1) * 3 / 2 : 1;   // the car's own pixel
    if (tt >= 8600 && tt < 14400) cowAt(t, scrX() - SX(10) + (int)(prog(tt, 8600, 14400) * (scrW() + SX(60))), gy + SY(3), (tt / 130) & 1, true);   // overtaken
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
    if (tt >= 19400) {   // the tow truck; it has WiFi
        const int wx = cx - 58 * Q - (int)((1 - out3(prog(tt, 19400, 21600))) * SX(150)), wy = cy;
        t.fillRect(wx - 26 * Q, wy - 13 * Q, 50 * Q, 11 * Q, C_YEL); t.fillRect(wx + 6 * Q, wy - 24 * Q, 16 * Q, 12 * Q, C_YEL); t.fillRect(wx + 10 * Q, wy - 22 * Q, 9 * Q, 7 * Q, rgb(60, 80, 100));
        t.fillRect(wx + 8 * Q, wy - 27 * Q, 8 * Q, 3 * Q, (tt / 250) & 1 ? C_RED : rgb(255, 140, 40)); t.drawLine(wx - 20 * Q, wy - 12 * Q, wx - 6 * Q, wy - 28 * Q, rgb(150, 150, 150));
        for (int i = 0; i < 2; i++) t.fillCircle(wx - 14 * Q + i * 28 * Q, wy - 2 * Q, 6 * Q, C_BLACK);
        if (tt >= 21600) ringsAt(t, wx + 12 * Q, wy - 30 * Q, tt, C_CYAN, 2, 18, 0, 6.28f);
    }
    char cnt[32]; const uint32_t n = tt >= 21800 ? 10000 : dry ? 9999 : 3 + (uint32_t)((float)tt / 17000 * ((float)tt / 17000) * 9990); snprintf(cnt, sizeof cnt, dry ? "NETWORKS: %lu  FUEL: 0" : "NETWORKS: %04lu", (unsigned long)n);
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
    static const char* const SAW[4] = { "PERSON DETECTED", "PERSON. AGAIN.", "SAME PERSON.", "OH, IT'S HIM." };
    int lit = -1, who = 0;
    for (int i = 0; i < 4; i++) {
        const int hx = scrX() + SX(12) + i * SX(68); houseAt(t, hx, gy, SX(52), SY(44), WALL[i], rgb(34, 26, 42), false);
        const int bx = hx + SX(30), by = gy - SY(18);
        if (!rise) {
            const bool on = abs(wx - bx) < SX(26);
            t.fillRect(bx - SX(3), by - SY(5), SX(6), SY(10), rgb(34, 34, 34)); t.fillCircle(bx, by - 1, SY(2), on ? C_CYAN : rgb(26, 58, 72));
            if (on) { dotArc(t, bx, by - 1, SY(5) + (int)((tt / 60) % 6), 0, 6.28f, C_CYAN); lit = bx; who = i; }
        } else t.fillRect(bx - SX(3), by - SY(5), SX(6), SY(10), rgb(20, 14, 20));   // an empty mount
    }
    squachy(t, wear(O_PARKA), rise ? scrX() + SX(182) - (int)(prog(tt, 10500, 13000) * SX(46)) : wx, gy + SY(4), tt, 1.0f, false, tt >= 22400 ? VP::CHEER : rise && tt > 11200 ? VP::STARTLED : VP::NONE);
    if (rise) {   // the bells, on little legs, coming after him
        for (int i = 0; i < 4; i++) {
            const int start = scrX() + SX(42) + i * SX(68); const float q = prog(tt, 10500 + i * 400, 16500 + i * 300);
            const int bx = start + (int)(q * (scrX() + SX(136) + (i < 2 ? -SX(80) + i * SX(36) : SX(44) + (i - 2) * SX(36)) - start)), hop = q < 1 ? (int)(fabsf(sinf((tt + i * 200) / 180.0f)) * SY(4)) : 0, by = gy - SY(10) - hop;
            t.fillRoundRect(bx - SX(6), by - SY(16), SX(12), SY(18), SY(3), rgb(34, 34, 40)); t.drawRoundRect(bx - SX(6), by - SY(16), SX(12), SY(18), SY(3), rgb(90, 90, 110));
            t.fillCircle(bx, by - SY(9), SY(3), C_CYAN); t.fillCircle(bx, by - SY(9), SY(1), C_WHITE);
            for (int l = -1; l <= 1; l += 2) { t.fillRect(bx + l * SX(3) - 1, by + SY(2), 3, SY(8) + (l < 0 ? hop : 0), rgb(34, 34, 40)); t.fillRect(bx + l * SX(3) - 2, by + SY(9) + (l < 0 ? hop : 0), SX(5), 2, rgb(34, 34, 40)); }
        }
        if (tt >= 18000) parcelAt(t, scrX() + SX(184) - (int)(out3(prog(tt, 20400, 21600)) * SX(22)), gy - SY(26), SY(9));
        if (tt >= 14600 && tt < 17600) return { "DING DONG", scrX() + SX(136), scrY() + SY(20) };
        if (tt >= 18000 && tt < 20800) return { "WE MISSED YOU TUESDAY.", scrX() + SX(136), scrY() + SY(20) };
        if (tt >= 20800) return { "SIGN HERE.", scrX() + SX(136), scrY() + SY(20) };
    }
    return { lit >= 0 ? SAW[who] : nullptr, lit, gy - SY(78) };   // over the walker's head, not on his face
}

// THE SMOKE DETECTOR STARES BACK (hidden cameras): its lens follows him round
// the room. The tinfoil hat works. The toast does not.
MovieLabel mSmoke(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    const bool night = tt >= 20800;
    skyBand(t, scrY(), gy, night ? rgb(34, 34, 60) : rgb(200, 184, 144), night ? rgb(22, 22, 44) : rgb(138, 122, 90)); t.fillRect(scrX(), scrY(), scrW(), SY(16), night ? rgb(46, 46, 74) : rgb(232, 224, 200)); t.fillRect(scrX(), scrY() + SY(16), scrW(), 2, rgb(168, 152, 112));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(106, 74, 48)); for (int i = 0; i < scrW(); i += SX(30)) t.drawFastVLine(scrX() + i, gy, scrB() - gy, rgb(90, 58, 32));
    t.fillRect(scrX() + SX(22), gy - SY(58), SX(36), SY(46), rgb(58, 90, 106)); t.fillRect(scrX() + SX(26), gy - SY(54), SX(28), SY(18), night ? rgb(10, 12, 30) : rgb(154, 208, 224)); if (night) t.fillCircle(scrX() + SX(44), gy - SY(46), SY(4), rgb(246, 238, 200));   // a window
    const int cx = scrX() + SX(150);
    t.fillRect(cx - SX(48), gy - SY(26), SX(96), SY(22), rgb(122, 42, 58)); t.fillRect(cx - SX(52), gy - SY(40), SX(104), SY(16), rgb(138, 58, 74));   // the couch
    const int tx = scrX() + scrW() - SX(36);
    t.fillRect(tx - SX(18), gy - SY(22), SX(36), SY(22), rgb(80, 54, 36));
    pet(t, Squachy::PetId::TOASTER, tx, gy - SY(22), tt);
    const bool foil = tt >= 7500 && tt < 14000, toast = tt >= 15500, alarm = tt >= 16000 && tt < 20500;
    const int sx = cx + (int)(sinf(tt / 2600.0f) * SX(26));
    const Costume c = foil ? Costume{ -1, O_TINFOIL } : CAST_HOST;
    squachy(t, c, sx, gy + SY(4), tt, 1.15f, false, alarm ? VP::STARTLED : night ? VP::SAD : foil ? VP::CHEER : VP::NONE);
    if (toast) { const float q = prog(tt, 15500, 16400); const int ty = gy - SY(26) - (int)(sinf(q * 3.14159f) * SY(30)); t.fillRect(tx - SX(6), ty - SY(8), SX(12), SY(10), rgb(214, 160, 90)); t.drawRect(tx - SX(6), ty - SY(8), SX(12), SY(10), rgb(120, 70, 30)); }
    // the detector, and its eye
    const int dx = scrX() + scrW() / 2, dy = scrY() + SY(18);
    t.fillEllipse(dx, dy + 2, SX(28), SY(9), rgb(246, 242, 234)); t.fillEllipse(dx, dy + SY(6), SX(20), SY(5), rgb(220, 214, 200));
    for (int i = -2; i <= 2; i++) t.drawFastVLine(dx + i * SX(5), dy - SY(2), SY(4), rgb(200, 196, 186));
    const float at = (float)(sx - dx) / (scrW() / 2), sneak = tt < 12000 ? prog(tt, 10300, 11300) : 0; const float look = foil ? -1.0f + (at + 1.0f) * sneak : at;   // it sulks. It peeks. It was never peeking
    const int lx = dx + (int)(look * SX(12)), ly = dy + SY(7);
    t.fillCircle(lx, ly, SY(5), C_WHITE); t.fillCircle(lx + (int)(look * SY(2)), ly + 1, SY(3), C_BLACK); t.drawPixel(lx - 1, ly - 1, C_WHITE);
    if (alarm ? (tt / 200) & 1 : (tt / 900) & 1) t.fillRect(dx + SX(13), dy + SY(3), 2, 2, C_RED);
    if (night) return { tt < 22600 ? "3:00 AM" : (tt % 1500) < 700 ? "chirp." : nullptr, dx, dy + SY(24) };
    if (alarm) return { "BEEP BEEP BEEP", dx, dy + SY(24) };
    if (foil && tt > 9000) return { tt < 10400 ? "*looks away, sulking*" : tt < 12000 ? "*peeks*" : "*was not peeking*", dx + SX(40), dy + SY(22) };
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
    if (tt >= 4800 && tt < 9800) {   // the regular mail, passing it
        const float q = prog(tt, 4800, 9800); const int x = scrX() - SX(16) + (int)(q * (scrW() + SX(32))), y = scrY() + SY(34) + (int)(sinf(tt / 300.0f) * SY(3)), up = (tt / 110) & 1 ? -SY(11) : SY(6); const uint16_t g = rgb(206, 208, 224), d = rgb(150, 154, 180);
        t.fillRect(x - SX(5), y + SY(5), SX(13), SY(9), C_WHITE); t.drawRect(x - SX(5), y + SY(5), SX(13), SY(9), rgb(120, 110, 130)); t.drawLine(x - SX(5), y + SY(5), x + SX(1), y + SY(10), rgb(120, 110, 130)); t.drawLine(x + SX(7), y + SY(5), x + SX(1), y + SY(10), rgb(120, 110, 130));
        t.fillTriangle(x - SX(8), y, x - SX(18), y - SY(4), x - SX(17), y + SY(4), d); t.fillEllipse(x, y, SX(11), SY(6), g); t.fillCircle(x + SX(10), y - SY(5), SY(4), g); t.fillTriangle(x + SX(13), y - SY(6), x + SX(18), y - SY(4), x + SX(13), y - SY(3), rgb(255, 170, 60)); t.fillRect(x + SX(10), y - SY(6), 2, 2, C_BLACK);
        t.fillTriangle(x - SX(6), y - 1, x + SX(4), y - 1, x - SX(3), y + up, d);
    }
    if (tt < 12000) {
        const int leg = (int)(tt / 4000); const float q = (tt % 4000) / 4000.0f;
        const int x0 = TX[leg], y0 = TY[leg] - SY(8), x1 = leg < 2 ? TX[leg + 1] : rx, y1 = leg < 2 ? TY[leg + 1] - SY(8) : gy - SY(40);
        bottle(x0 + (int)((x1 - x0) * q), y0 + (int)((y1 - y0) * q) - (int)(sinf(q * 3.14159f) * SY(28)), q * 6.28f);
        small(t, scrX() + SX(6), scrY() + SY(4), "915 MHZ  -  HOP 1 OF 3", C_WHITE);
        if (leg >= 1) { char h[24]; snprintf(h, sizeof h, "915 MHZ  -  HOP %d OF 3", leg + 1); t.fillRect(scrX() + SX(6), scrY() + SY(4), smallW(h) + 2, SY(11), mix565(rgb(255, 138, 90), rgb(90, 42, 106), 0.05f)); small(t, scrX() + SX(6), scrY() + SY(4), h, C_WHITE); }
        return { nullptr, 0, 0 };
    }
    if (tt < 15500) return { "IT SAYS... \"HI\"", rx - SX(20), gy - SY(68) };
    if (tt < 19000) return { "WHO IS THIS", rx - SX(20), gy - SY(68) };
    const float q = prog(tt, 19000, 23500);   // the reply, going back
    bottle(rx + (int)((TX[2] - rx) * q), gy - SY(40) - (int)(sinf(q * 3.14159f) * SY(26)), -q * 6.28f);
    return { q < 1 ? "REPLY: \"K\"" : "DELIVERED: TUESDAY", scrX() + scrW() / 2, scrY() + SY(14) };
}

// THE BLOB THAT ATE %K DEVICES (a crowded room): pink, getting bigger, the
// count is the room's own. It burps a router.
MovieLabel mBlob(TFT_eSPI& t, uint32_t tt, int n) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(10, 6, 20), rgb(58, 26, 58)); starsIn(t, 20, tt); skyline(t, gy, rgb(20, 10, 28), true, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 32, 48));
    if (n < 5) n = 5;
    const int shown = (int)((float)n * (0.55f + 0.45f * prog(tt, 0, 12000)));
    const int r = SY(26) + (shown > 60 ? 60 : shown) * SY(1) * 4 / 10, cx = scrX() + scrW() / 2 + (tt >= 22000 ? ((tt / 40) & 1 ? SX(3) : -SX(3)) + (int)(prog(tt, 22600, 26400) * scrW() * 0.75f) : (int)(sinf(tt / 1700.0f) * SX(14))), cy = gy - r * 7 / 10;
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
    if (tt >= 22000) { band(t, "7:00 AM. EVERY ALARM IN THE ROOM.", C_YEL); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) dotArc(t, cx, cy, r * 14 / 10 + SY(6) + i * SY(6), s > 0 ? -0.5f : 2.64f, s > 0 ? 0.5f : 3.64f, C_WHITE); }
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
    return { tt >= 22000 && tt < 24600 ? "BZZZZZZZT" : nullptr, cx, cy - r - SY(8) };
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
    auto weed = [&](int x, int y, float a0, int s) { for (int i = 0; i < 9; i++) { const float a = a0 + i * 0.7f; t.drawEllipse(x, y, SX(s) - (i & 1) * 2, SY(s - 9) + i, rgb(200, 164, 106)); t.drawLine(x, y, x + (int)(cosf(a) * SX(s - 2)), y + (int)(sinf(a) * SY(s - 4)), rgb(160, 120, 70)); } };
    weed(x, y, stop ? 0 : tt / 200.0f, 14);
    if (tt >= 21400) for (int i = 0; i < 2; i++) weed(scrX() + scrW() + SX(20) + i * SX(36) - (int)(prog(tt, 21400, 26800) * SX(230)), gy - SY(12) - (int)(fabsf(sinf(tt / 260.0f + i * 0.9f)) * SY(10)), -(float)tt / 200.0f, 14 - i * 3);
    if (tt >= 16500 && tt < 17600) { const float q = prog(tt, 16500, 17600); t.drawLine(scrX() + scrW() - SX(40) - (int)(q * SX(120)), scrY() + SY(10) + (int)(q * SY(30)), scrX() + scrW() - SX(30) - (int)(q * SX(120)), scrY() + SY(6) + (int)(q * SY(30)), C_WHITE); }
    if (stop && tt > 9500) return { "...", x, y - SY(20) };
    if ((tt % 4000) > 3000) return { "chirp.", scrX() + scrW() - SX(30), gy - SY(60) };
    return { nullptr, 0, 0 };
}

// PART III: IN SPACE. Whatever it was, it followed us to space. The space is
// from the hardware store.
MovieLabel mSpace(TFT_eSPI& t, uint32_t tt, uint8_t base) {
    const int gy = mGy(); const bool lit = tt >= 20800;
    skyBand(t, scrY(), scrB(), lit ? rgb(150, 116, 76) : rgb(2, 2, 10), lit ? rgb(176, 140, 96) : rgb(10, 10, 36));
    if (lit) for (int i = 0; i < 6; i++) t.drawFastVLine(scrX() + i * scrW() / 6, scrY(), scrB() - scrY(), rgb(120, 90, 58));   // plywood
    else starsIn(t, 70, tt);
    const float fall = prog(tt, 15600, 16500);
    const int px = scrX() + scrW() * 74 / 100 + (tt > 11000 && fall <= 0 ? (int)(sinf(tt / 260.0f) * SX(4)) : 0), py = scrY() + SY(62) + (int)(fall * fall * SY(130));
    if (tt > 10000 && fall < 1) t.drawLine(scrX() + scrW() * 74 / 100, scrY(), px, py - SY(30), rgb(200, 200, 200));   // the string
    if (fall < 1) {
        t.fillCircle(px, py, SY(32), rgb(58, 90, 168)); t.fillCircle(px - SX(10), py - SY(10), SY(9), rgb(80, 120, 200));
        for (int a = 0; a < 2; a++) t.drawEllipse(px, py, SX(48), SY(7) + a, rgb(200, 180, 255));
    } else {   // what was behind it
        t.fillRect(scrX() + scrW() * 74 / 100 - SX(17), scrY() + SY(38), SX(34), SY(13), rgb(170, 0, 20)); lblC(t, scrX() + scrW() * 74 / 100, scrY() + SY(44), "EXIT", C_WHITE, SX(30), 10);
    }
    if (tt >= 5000 && tt < 9800) {   // she jumps it. Look, there's the string
        const float q = prog(tt, 5000, 9800), u = sinf(q * 3.14159f); const int kx = px + SX(74) - (int)(q * SX(170)), ky = py + SY(24) - (int)(u * SY(60));
        t.drawLine(kx + SX(12), scrY(), kx + SX(12), ky - SY(16), rgb(150, 150, 160)); cowAt(t, kx, ky, (tt / 160) & 1, false, 0.72f, true);
    }
    const int sx = scrX() + scrW() * 34 / 100 + (int)(sinf(tt / 2200.0f) * SX(16)), sy = gy - SY(2) + (lit ? SY(4) : (int)(sinf(tt / 1300.0f) * SY(6)));
    if (lit) for (int s = -1; s <= 1; s += 2) t.drawLine(sx + s * SX(6), scrY(), sx + s * SX(6), sy - SY(54), rgb(230, 230, 230));   // his wires
    squachy(t, wear(O_SPACE), sx, sy, tt, 0.9f, false, tt > 16200 && tt < 19000 ? VP::STARTLED : lit ? VP::SAD : VP::NONE);
    const float a = tt / 1800.0f; const int ix = sx + (int)(cosf(a) * SX(56)), iy = sy - SY(36) + (int)(sinf(a) * SY(20));
    if (base == MV_TAG) tagAt(t, ix, iy, SY(7));
    else if (base == MV_DRONES) { t.fillRect(ix - SX(8), iy, SX(16), SY(3), rgb(60, 60, 60)); t.fillRect(ix - SX(9), iy - 1, 2, 2, C_RED); t.fillRect(ix + SX(8), iy - 1, 2, 2, C_GRN); }
    else { t.fillRect(ix - SX(9), iy - SY(4), SX(18), SY(8), rgb(80, 80, 96)); t.fillRect(ix - SX(6), iy - SY(11), 2, SY(7), rgb(80, 80, 96)); t.fillRect(ix + SX(4), iy - SY(11), 2, SY(7), rgb(80, 80, 96)); }
    t.drawCircle(ix, iy, SY(13), rgb(200, 230, 255)); t.drawPixel(ix - SX(5), iy - SY(9), C_WHITE);   // its little helmet
    if (tt >= 9800 && tt < 15200) {   // the crew, walking through space with a ladder
        const int yx = scrX() + scrW() + SX(40) - (int)(prog(tt, 9800, 15200) * (scrW() + SX(90)));
        for (int r = 0; r < 2; r++) t.drawLine(yx - SX(34), gy - SY(22) + r * SY(7), yx + SX(34), gy - SY(26) + r * SY(7), rgb(220, 180, 90));
        for (int r = 0; r < 7; r++) t.drawFastVLine(yx - SX(30) + r * SX(10), gy - SY(23), SY(7), rgb(220, 180, 90));
        pet(t, Squachy::PetId::YETI, yx, gy + SY(6), tt, false, petK() - 1 > 1 ? petK() - 1 : 1, true);
        if (tt > 11200 && tt < 13600) return { "'SCUSE ME.", yx, gy - SY(48) };
    }
    if (tt >= 16500 && tt < 18600) return { "CRASH", px, gy - SY(8) };
    if (lit) return { "CUT!", scrX() + scrW() * 58 / 100, scrY() + SY(16) };
    if ((tt % 3000) < 600 && tt < 9000) return { "beep (in space)", ix, iy + SY(20) };
    return { nullptr, 0, 0 };
}

// ---- the creature features ------------------------------------------------------------------------
// BRIDE OF FIRMWARE: the mad scientist, the slab, the flash that sits at 99.
// She sits up. She says hello. There is an update.
MovieLabel mBride(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    t.fillRect(scrX(), scrY(), scrW(), gy - scrY(), rgb(26, 22, 34));
    for (int y = scrY(); y < gy; y += SY(10)) for (int x = scrX() + ((y / SY(10)) & 1) * SX(10); x < scrX() + scrW(); x += SX(20)) t.fillRect(x, y, SX(19), SY(9), rgb(36, 32, 44));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(20, 16, 24));
    const int c0 = scrX() + SX(20), c1 = scrX() + scrW() - SX(20);
    for (int c : { c0, c1 }) { t.fillTriangle(c - SX(10), gy, c, gy - SY(70), c + SX(10), gy, rgb(90, 74, 58)); for (int k = 0; k < 6; k++) t.fillRect(c - SX(8) + k, gy - SY(10) - k * SY(10), SX(16) - 2 * k, SY(3), rgb(184, 122, 58)); t.fillCircle(c, gy - SY(74), SY(6), rgb(160, 160, 176)); }
    const bool alive = tt >= 9200 && tt < 15600, again = tt >= 15600;
    const bool zap = (tt % 1800) < 260 && tt < 9200;
    if (zap) { int px = c0, py = gy - SY(74); for (int i = 1; i <= 10; i++) { const int nx = c0 + (c1 - c0) * i / 10, ny = gy - SY(80) + (int)((unit(i + tt / 90) - 0.5f) * SY(26)); t.drawLine(px, py, nx, ny, rgb(216, 244, 255)); t.drawLine(px, py + 1, nx, ny + 1, rgb(140, 200, 255)); px = nx; py = ny; } }
    const int sx = scrX() + scrW() / 2 + SX(24);   // the slab
    t.fillRect(sx - SX(44), gy - SY(24), SX(88), SY(8), rgb(74, 74, 84)); t.fillRect(sx - SX(40), gy - SY(16), SX(6), SY(18), rgb(58, 58, 68)); t.fillRect(sx + SX(34), gy - SY(16), SX(6), SY(18), rgb(58, 58, 68));
    squachy(t, CAST_MADSCI, scrX() + SX(70), gy + SY(4), tt, 1.1f, false, again ? VP::SAD : tt >= 13400 ? VP::STARTLED : alive ? VP::CHEER : (tt / 2600) & 1 ? VP::POINT : VP::LOOK_AROUND);
    if (!alive) {
        t.fillEllipse(sx, gy - SY(28), SX(40), SY(7), rgb(220, 220, 230)); t.fillCircle(sx - SX(34), gy - SY(31), SY(7), rgb(220, 220, 230));   // her, under a sheet
        for (int i = 0; i < 3; i++) t.drawFastHLine(sx - SX(30) + i * SX(20), gy - SY(25), SX(14), rgb(180, 180, 196));
        t.fillRect(sx - SX(22), gy - SY(48), SX(44), SY(9), rgb(30, 106, 58)); for (int i = 0; i < 4; i++) t.fillRect(sx - SX(18) + i * SX(10), gy - SY(46), SX(6), SY(5), C_BLACK);
        for (int d = 0; d < 2; d++) t.drawLine(sx - SX(10) + d * SX(20), gy - SY(39), sx - SX(20) + d * SX(40), gy - SY(28), C_GRN);   // its leads
        t.fillRect(sx + SX(14), gy - SY(46), SX(3), SY(3), (tt / 150) & 1 ? C_GRN : rgb(26, 74, 36));
        return { nullptr, 0, 0 };   // brideLabel() puts the percent over the slab
    }
    const float up = tt < 14600 ? out3(prog(tt, 9200, 10800)) : 1 - prog(tt, 14600, 15600);   // up out of the slab; and back down into it
    {   const bool cl2 = clipOn(t, scrX(), scrY(), scrW(), gy - SY(24) - scrY() + (int)(up * SY(8)));
        squachy(t, CAST_BRIDE, sx, gy - SY(16) + (int)((1 - up) * SY(56)), tt, 0.85f, tt > 11000 && tt < 13000, tt >= 14600 ? VP::SAD : tt > 11000 && tt < 13400 ? VP::CHEER : VP::NONE);
        if (cl2) t.resetViewport();
        clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY()); }
    if (tt < 11000) return { "IT'S ALIVE!", scrX() + SX(76), scrY() + SY(12) };
    if (tt < 13200) return { "HELLO, WORLD.", sx, scrY() + SY(12) };
    if (tt < 15600) return { "UPDATE AVAILABLE.", sx, scrY() + SY(12) };
    return { nullptr, 0, 0 };
}
// The flash's percent, for the label the slab carries: it races to 99, and sits there.
void brideLabel(TFT_eSPI& t, uint32_t tt) {
    if (tt < 1500 || (tt >= 9200 && tt < 15600)) return;   // not under the clapperboard, nor while she's up
    const int pct = tt >= 15600 ? 1 : tt < 6000 ? (int)(tt * 99 / 6000) : tt < 8900 ? 99 : 100; char s[24]; snprintf(s, sizeof s, tt >= 15600 ? "UPDATING... %d%%" : "FLASHING... %d%%", pct);
    lblC(t, scrX() + scrW() / 2 + SX(24), mGy() - SY(64), s, C_GRN, SX(120));
}

// THE MUMMY'S AIRTAG: it follows him from torch to torch. It is a lost item,
// is all. The owner has been notified. The owner is here.
MovieLabel mMummy(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    t.fillRect(scrX(), scrY(), scrW(), gy - scrY(), rgb(90, 64, 30));
    for (int y = scrY(); y < gy; y += SY(14)) for (int x = scrX() + ((y / SY(14)) & 1) * SX(14); x < scrX() + scrW(); x += SX(28)) t.fillRect(x, y, SX(27), SY(13), rgb(106, 76, 36));
    for (int i = 0; i < 9; i++) t.fillRect(scrX() + SX(110) + (i % 3) * SX(22), scrY() + SY(18) + (i / 3) * SY(14), SX(8) + (int)(unit(i) * SX(8)), SY(4), rgb(58, 38, 16));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 26, 10));
    {   const int x = scrX() + SX(26), fl = (int)(sinf(tt / 90.0f) * 2);
        t.fillRect(x - 2, scrY() + SY(48), SX(4), SY(16), rgb(42, 26, 10)); t.fillTriangle(x - SX(5), scrY() + SY(48), x + fl, scrY() + SY(32), x + SX(5), scrY() + SY(48), rgb(255, 138, 42)); t.fillTriangle(x - SX(2), scrY() + SY(48), x + fl / 2, scrY() + SY(38), x + SX(2), scrY() + SY(48), C_YEL); }
    // the sarcophagus, on end; its lid slides off
    const int qx = scrX() + scrW() - SX(36); const float lid = out3(prog(tt, 12600, 13900));
    t.fillRoundRect(qx - SX(22), gy - SY(84), SX(44), SY(86), SY(8), rgb(150, 110, 20)); t.fillRoundRect(qx - SX(18), gy - SY(80), SX(36), SY(82), SY(7), rgb(20, 12, 10));
    if (lid > 0) {   // the owner, in gold, with a phone
        squachy(t, wear(O_CHROME), qx, gy + SY(4), tt, 0.95f, false, VP::NONE);
        t.fillRect(qx - SX(20), gy - SY(32), SX(8), SY(13), rgb(20, 20, 24)); t.fillRect(qx - SX(19), gy - SY(30), SX(6), SY(9), (tt / 400) & 1 ? C_CYAN : rgb(20, 120, 140));
    }
    if (lid < 1) { const int lx = qx + (int)(lid * SX(60)); t.fillRoundRect(lx - SX(20), gy - SY(82), SX(40), SY(84), SY(8), rgb(222, 176, 40)); for (int i = 0; i < 4; i++) t.fillRect(lx - SX(18), gy - SY(46) + i * SY(10), SX(36), SY(4), rgb(40, 80, 170)); t.fillRect(lx - SX(9), gy - SY(68), SX(5), SY(3), C_INK); t.fillRect(lx + SX(5), gy - SY(68), SX(5), SY(3), C_INK); }
    const bool turn = tt >= 6300 && tt < 8300, met = tt >= 14000;
    const float p = tt < 6300 ? prog(tt, 400, 6300) * 0.6f : turn ? 0.6f : 0.6f + prog(tt, 8300, 11500) * 0.4f;
    const int ex = met ? scrX() + SX(150) - (int)(prog(tt, 14600, 18000) * SX(190)) : scrX() + SX(66) + (int)(p * SX(84));
    const int mx = met ? scrX() + SX(80) + (int)(prog(tt, 14600, 16200) * SX(98)) : scrX() + SX(66) + (int)(p * SX(84)) - SX(68) + (turn ? 0 : (int)(sinf(tt / 400.0f) * SX(2)));
    squachy(t, CAST_EXPLORER, ex, gy + SY(4), tt, 0.8f, false, turn ? VP::LOOK_AROUND : tt >= 12600 ? VP::STARTLED : VP::NONE);
    const bool walk = !turn && (tt < 11500 || (met && tt < 16200));
    const int bob = walk ? ((tt / 300) & 1) * SY(2) : 0, top = gy - SY(64) + bob;   // the mummy: wrapped, glowing eyes, arms out
    t.fillRect(mx - SX(11), top + SY(18), SX(22), SY(40), rgb(232, 224, 200)); t.fillRect(mx - SX(9), top + SY(58), SX(7), SY(6), rgb(232, 224, 200)); t.fillRect(mx + SX(2), top + SY(58), SX(7), SY(6), rgb(232, 224, 200));
    t.fillCircle(mx, top + SY(10), SY(10), rgb(232, 224, 200)); t.fillRect(mx - SX(6), top + SY(8), SX(12), SY(3), rgb(26, 16, 8));
    t.fillRect(mx - SX(4), top + SY(8), 2, 2, C_YEL); t.fillRect(mx + SX(2), top + SY(8), 2, 2, C_YEL);
    if (!turn) t.fillRect(mx + SX(8), top + SY(24), SX(20), SY(6), rgb(232, 224, 200));
    for (int y = top + 2; y < top + SY(62); y += SY(5)) t.drawFastHLine(mx - SX(11), y, SX(22), rgb(184, 174, 148));
    const bool beep = (tt % 2200) < 700 && !turn && !met;
    if (beep) for (int i = 0; i < 2; i++) dotArc(t, mx, top + SY(32), SY(10) + (int)((tt / 30 + i * 9) % 18), 0, 6.28f, C_WHITE);
    const int mid = scrX() + SX(120), hi = scrY() + SY(12);
    if (turn) return { "?!", ex, gy - SY(64) };
    if (tt >= 8800 && tt < 11200) return { "LOST FOR 4,000 YEARS", mid, hi };
    if (tt >= 11600 && tt < 13800) return { "OWNER NOTIFIED.", mid, hi };
    if (tt >= 14400 && tt < 17400) return { "GARY! THERE YOU ARE.", mid, hi };
    return { beep ? "BEEP" : nullptr, mx + SX(4), top - SY(12) };
}

// CURSE OF THE FORGOTTEN PASSWORD: the login, the ghost, the dog's name. He
// gets in. It has expired.
MovieLabel mPassword(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(10, 10, 18), rgb(26, 26, 42)); t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 30, 24));
    const int mx = scrX() + scrW() / 2 + SX(2), my = scrY() + SY(16), hw = SX(50) > 52 ? SX(50) : 52, tx = mx - hw + SX(6), LH = SY(17) > 13 ? SY(17) : 13, r0 = my + SY(6) + (H < 180 ? 2 : SY(4));
    t.fillRect(mx - hw - SX(8), my, 2 * hw + SX(16), SY(78), rgb(200, 188, 154)); t.fillRect(mx - SX(16), my + SY(78), SX(32), SY(6), rgb(168, 156, 122)); t.fillRect(mx - SX(30), my + SY(84), SX(60), SY(6), rgb(184, 172, 138));
    const uint8_t at = tt < 4700 ? 0 : tt < 9000 ? 1 : 2; const uint32_t a0 = at == 0 ? 500 : at == 1 ? 5600 : 9200;
    static const char* const TRY[3] = { "********", "SHAGGY", "PASSWORD123" };
    const int typed = (int)((tt - (tt > a0 ? a0 : tt)) / 240), len = (int)strlen(TRY[at]);
    const bool verdict = typed >= len + 2, ok = at == 2 && verdict, dead = tt >= 14600;
    t.fillRect(mx - hw, my + SY(6), 2 * hw, SY(62) > 3 * LH + 2 ? SY(62) : 3 * LH + 2, dead || (verdict && !ok) ? rgb(74, 10, 16) : ok ? rgb(10, 60, 24) : rgb(10, 42, 20));
    if (dead) {
        small(t, tx, r0, "PASSWORD EXPIRED.", C_YEL, 10);
        small(t, tx, r0 + 1 * LH, "PICK A NEW ONE.", C_WHITE, 11);
        if (tt >= 16400) small(t, tx, r0 + 2 * LH, "NOT THAT ONE.", C_RED, 11);
    } else {
        char shown[16]; snprintf(shown, sizeof shown, "%.*s", typed > len ? len : typed, TRY[at]);
        small(t, tx, r0, "LOGIN: SQUACHY", C_GRN, 10);
        char pw[24]; snprintf(pw, sizeof pw, "PASS: %s", shown); small(t, tx, r0 + 1 * LH, pw, C_GRN, 10);
        if (verdict) small(t, tx, r0 + 2 * LH, ok ? "WELCOME BACK." : "WRONG.", ok ? C_GRN : C_RED, 12);
        else if (at == 1 && tt < 6600) small(t, tx, r0 + 2 * LH, "HINT: YOUR DOG", C_YEL, 10);
    }
    squachy(t, wear(O_SHADOW), scrX() + SX(40), gy + SY(4), tt, 1.1f, false, dead ? VP::SAD : verdict && !ok ? VP::SAD : ok ? VP::CHEER : VP::NONE);
    if (tt > 4400 && tt < 8600) pet(t, Squachy::PetId::SHAGGY, scrX() + scrW() + SX(20) - (int)(prog(tt, 4400, 8600) * (scrW() + SX(40))), gy + SY(2), tt, false, 0, true);   // walking left, facing left
    if (!ok || dead) {   // the ghost, who knows
        const int gx = mx + hw + SX(42) + (int)(sinf(tt / 900.0f) * SX(7)), gyy = scrY() + SY(36) + (int)(sinf(tt / (dead ? 200.0f : 600.0f)) * SY(6));
        t.fillCircle(gx, gyy, SY(12), rgb(230, 240, 255)); t.fillRect(gx - SY(12), gyy, 2 * SY(12), SY(14), rgb(230, 240, 255));
        for (int i = 0; i < 4; i++) t.fillTriangle(gx - SY(12) + i * SY(6), gyy + SY(14), gx - SY(9) + i * SY(6), gyy + SY(18), gx - SY(6) + i * SY(6), gyy + SY(14), rgb(230, 240, 255));
        t.fillCircle(gx - SX(4), gyy - 1, SY(2), C_BLACK); t.fillCircle(gx + SX(4), gyy - 1, SY(2), C_BLACK);
        if (verdict || dead) return { "HEE HEE", gx, gyy - SY(22) };
    }
    return { nullptr, 0, 0 };
}

// THE THING FROM THE GUEST NETWORK: it comes out of the laptop. It wants the
// password. House rules: it has to buy something.
MovieLabel mGuestNet(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(90, 58, 36), rgb(58, 36, 20));
    t.fillRect(scrX() + SX(8), scrY() + SY(26), SX(64), SY(42), rgb(14, 26, 48)); t.fillRect(scrX() + SX(39), scrY() + SY(26), 3, SY(42), rgb(58, 36, 20));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 26, 16));
    const int nx = scrX() + scrW() - SX(56);
    t.fillRect(nx - SX(46), scrY() + SY(23), SX(92), SY(18), rgb(26, 10, 20));
    if ((tt / 700) % 5) lblC(t, nx, scrY() + SY(32), "FREE WIFI", C_PINK, SX(88));
    pet(t, Squachy::PetId::MEATY, nx, gy - SY(6), tt, tt >= 7200 && tt < 9400);
    t.fillRect(nx - SX(50), gy - SY(26), SX(100), SY(26), rgb(106, 74, 42)); t.fillRect(nx - SX(52), gy - SY(28), SX(104), SY(3), rgb(140, 100, 60));
    t.fillRect(nx + SX(20), gy - SY(40), SX(14), SY(12), rgb(220, 220, 228));   // the till
    const int lx = scrX() + SX(118);   // the table, the laptop, the thing
    t.fillRect(lx - SX(36), gy - SY(26), SX(72), SY(5), rgb(106, 74, 42)); t.fillRect(lx - SX(3), gy - SY(21), SX(6), SY(21), rgb(74, 48, 24));
    const float rise = out3(prog(tt, 1500, 4600)); const bool home = tt >= 12600;
    if (!home) { t.fillRect(lx - SX(20), gy - SY(29), SX(40), SY(3), rgb(154, 154, 168)); t.fillRect(lx - SX(18), gy - SY(50), SX(34), SY(21), rgb(154, 154, 168)); t.fillRect(lx - SX(16), gy - SY(48), SX(30), SY(17), rgb(30, 80, 40)); }
    const int bx = lx - SX(1), by = home ? gy - SY(58) : gy - SY(50) - (int)(rise * SY(34));
    if (rise > 0.02f) {
        const bool cl2 = clipOn(t, scrX(), scrY(), scrW(), gy - (home ? SY(26) : SY(48)) - scrY());
        t.fillEllipse(bx, by + SY(22), SX(17), SY(24), rgb(90, 223, 106)); t.fillEllipse(bx - SX(6), by + SY(8), SX(5), SY(4), rgb(200, 255, 200));
        for (int s = -1; s <= 1; s += 2) { const int ax = bx + s * SX(12) + (int)(sinf(tt / 400.0f + s) * SX(4)), ay = by - SY(16);
            for (int d = 0; d < 3; d++) t.drawLine(bx + s * SX(7) + d, by + SY(2), ax + d, ay, rgb(90, 223, 106)); t.fillCircle(ax, ay, SY(3), C_YEL); }
        t.fillCircle(bx - SX(6), by + SY(14), SY(4), C_WHITE); t.fillCircle(bx + SX(6), by + SY(14), SY(4), C_WHITE); t.fillCircle(bx - SX(5), by + SY(15), SY(2), C_BLACK); t.fillCircle(bx + SX(7), by + SY(15), SY(2), C_BLACK);
        if (home) { t.fillEllipse(bx + SX(3), by, SX(14), SY(5), rgb(150, 20, 40)); t.fillRect(bx + SX(2), by - SY(8), 2, SY(5), rgb(150, 20, 40)); }   // the beret
        if (cl2) t.resetViewport();
        clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
    }
    if (tt >= 9800) { const float q = prog(tt, 9800, 11600); const int sx = nx - SX(20) + (int)((lx + SX(26) - nx + SX(20)) * q), sy = gy - SY(34) - (int)(sinf(q * 3.14159f) * SY(26)); t.fillTriangle(sx - SX(8), sy + SY(6), sx, sy - SY(5), sx + SX(8), sy + SY(6), rgb(224, 170, 96)); }   // the scone
    if (home) {   // moved in: its own laptop, its back to us
        t.fillRect(lx - SX(18), gy - SY(46), SX(34), SY(20), rgb(190, 190, 204)); t.fillCircle(lx - SX(1), gy - SY(36), SY(3), rgb(90, 223, 106));
    }
    squachy(t, CAST_HOST, scrX() + SX(40), gy + SY(4), tt, 1.05f, false, tt > 4000 && tt < 7000 ? VP::STARTLED : VP::NONE);
    const int hi = scrY() + SY(12), tx = scrX() + SX(100);
    if (tt >= 4600 && tt < 7000) return { "PASSWORD?", tx, hi };
    if (tt >= 7200 && tt < 9600) return { "CUSTOMERS ONLY.", nx - SX(20), hi };
    if (tt >= 9800 && tt < 12200) return { "...ONE SCONE.", tx, hi };
    if (tt >= 13200 && tt < 15800) return { "I LIVE HERE NOW.", tx, hi };
    if (tt >= 16000) return { "IT'S A SCREENPLAY.", tx, hi };
    return { nullptr, 0, 0 };
}

// THE HOWLING HOTSPOT: full bars, full wolf. No bars, just some guy in the
// woods holding his phone up.
MovieLabel mWolf(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(6, 6, 24), rgb(36, 30, 70)); starsIn(t, 30, tt);
    moonAt(t, scrX() + scrW() / 2, scrY() + SY(22), SY(16), 0);
    for (int i = 0; i < 9; i++) tree(t, scrX() + SX(10) + i * scrW() / 9, gy, SY(40) + (int)(unit(i * 7) * SY(20)), rgb(24, 52, 50));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(30, 46, 40));
    const int tx = scrX() + scrW() - SX(46);   // the mast, and its bars
    t.fillTriangle(tx - SX(8), gy, tx, gy - SY(76), tx + SX(8), gy, rgb(60, 60, 70));
    const int bars = tt < 4000 ? (int)(tt / 1100) : tt < 7000 ? 4 : tt < 10400 ? 0 : tt < 12600 ? 4 : tt < 15000 ? 0 : 5;
    for (int b = 0; b < 5; b++) if (b < 4 || bars == 5) t.fillRect(tx + SX(11) + b * SX(6), gy - SY(60) - b * SY(4), SX(4), SY(4) + b * SY(4), b < bars ? (bars == 5 ? C_YEL : C_GRN) : rgb(40, 50, 40));
    const bool howl = bars >= 4, big = bars == 5; const int x = scrX() + SX(92);
    if ((tt >= 4000 && tt < 4160) || (tt >= 7000 && tt < 7160) || (tt >= 10400 && tt < 10560) || (tt >= 12600 && tt < 12760) || (tt >= 15000 && tt < 15240)) t.fillCircle(x, gy - SY(34), SY(40), rgb(210, 190, 255));   // the change
    else if (howl) squachy(t, CAST_VOIDWOLF, x, gy + SY(4), tt, big ? 1.65f : 1.2f, false, VP::HOWL);
    else {
        squachy(t, wear(O_PLAIN), x, gy + SY(4), tt, 1.0f, false, tt < 4000 ? VP::SELFIE : tt < 8600 ? VP::LOOK_AROUND : VP::SELFIE);
        if (tt >= 8800 && tt < 10400) return { "HELLO? HELLO?", scrX() + SX(150), scrY() + SY(56) };
        if (tt >= 13000) return { "IT DROPPED AGAIN.", scrX() + SX(156), scrY() + SY(56) };
        return { nullptr, 0, 0 };
    }
    return { big ? "AWOOOOOOOOOO" : "AWOOOO", scrX() + SX(big ? 190 : 166), scrY() + SY(big ? 88 : 56) };
}

// THE MOTHMAN AND THE PORCH LIGHT: a router's blue light, and he cannot help
// himself. Then somebody turns the porch light on. Then the sun comes up.
MovieLabel mMoth(TFT_eSPI& t, uint32_t tt) {
    const int gy = mGy(); const float day = prog(tt, 14200, 17200);
    skyBand(t, scrY(), gy, mix565(rgb(8, 8, 28), rgb(250, 150, 90), day), mix565(rgb(30, 28, 60), rgb(255, 220, 140), day)); if (day < 0.3f) starsIn(t, 20, tt);
    const int hx = scrX() + scrW() / 2 - SX(10), sunX = scrX() + SX(34), sunY = gy + SY(18) - (int)(out3(day) * SY(72));
    if (day > 0) { t.fillCircle(sunX, sunY, SY(24), rgb(255, 238, 130)); for (int i = 0; i < 3; i++) dotArc(t, sunX, sunY, SY(30) + i * SY(6) + (int)(sinf(tt / 200.0f) * 2), 0, 6.28f, C_WHITE); }
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, mix565(rgb(20, 26, 30), rgb(96, 120, 60), day));
    t.fillRect(hx, scrY() + SY(24), scrW() / 2 + SX(10), gy - scrY() - SY(24), rgb(70, 60, 86));   // the house front, the porch
    for (int y = scrY() + SY(28); y < gy; y += SY(6)) t.drawFastHLine(hx, y, scrW() / 2 + SX(10), rgb(60, 50, 76));
    t.fillRect(hx + SX(60), gy - SY(52), SX(26), SY(52), rgb(48, 30, 24)); t.fillCircle(hx + SX(80), gy - SY(26), 2, C_YEL);
    const int rx = hx + SX(24), ry = gy - SY(36);   // the router, on a little shelf
    t.fillRect(rx - SX(14), ry + SY(6), SX(28), SY(3), rgb(110, 80, 50)); t.fillRect(rx - SX(12), ry - SY(2), SX(24), SY(8), rgb(40, 40, 52));
    t.fillRect(rx - SX(8), ry - SY(10), 2, SY(8), rgb(40, 40, 52)); t.fillRect(rx + SX(6), ry - SY(10), 2, SY(8), rgb(40, 40, 52));
    const bool porch = tt >= 9800, sun = tt >= 15200; const int led = (tt / 500) & 1;
    t.fillCircle(rx, ry + SY(2), SY(2), led ? C_CYAN : rgb(20, 60, 80));
    if (led && !porch) dotArc(t, rx, ry + SY(2), SY(10), 0, 6.28f, rgb(60, 140, 200));
    const int bulbX = hx + SX(100), bulbY = scrY() + SY(40);
    t.fillCircle(bulbX, bulbY, SY(5), porch ? rgb(255, 240, 170) : rgb(90, 86, 70));
    if (porch && !sun) for (int i = 0; i < 3; i++) dotArc(t, bulbX, bulbY, SY(9) + i * SY(5), 0, 6.28f, rgb(255, 230, 150));
    const float a = tt / 700.0f, rr = (float)SX(60) * (1.0f - 0.6f * prog(tt, 0, 5000));   // he circles whatever's brightest
    const float g1 = out3(prog(tt, 9800, 11000)), g2 = out3(prog(tt, 15200, 16800));
    const int tx = rx + (int)((bulbX - rx) * g1) + (int)((sunX - bulbX) * g2), ty = ry + (int)((bulbY - ry) * g1) + (int)((sunY - bulbY) * g2);
    pet(t, Squachy::PetId::MOTHMAN, tx + (int)(cosf(a) * rr) - (porch ? 0 : SX(4)), ty + SY(20) + (int)(sinf(a * 1.3f) * rr * 0.4f), tt);
    if (tt > 4600) squachy(t, wear(O_MOTH), scrX() + SX(24) + (int)(prog(tt, 4600, 7600) * SX(62)), gy + SY(4), tt, 1.0f, false, sun ? VP::STARTLED : porch ? VP::CHEER : VP::NONE);
    if (sun) return { "OOOOOOOOOOOH", scrX() + scrW() / 2, scrY() + SY(12) };
    if (porch) return { "OOOH", bulbX - SX(16), scrY() + SY(12) };
    if (tt > 7400) return { "...SO BLUE...", rx, ry - SY(22) };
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
        const int ty = by - (SY(12) > 11 ? SY(12) : 11); if (smallW("WRITING", 9) + smallW(s, 9) + 4 < bw) small(t, bx, ty, "WRITING", rgb(60, 50, 40), 9);
        small(t, bx + bw - smallW(s, 9), ty, s, rgb(60, 50, 40), 9);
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
    if (charging) return { "CHARGING", bx + SX(17), by - SY(14) < scrY() + SY(24) + 7 ? scrY() + SY(24) + 7 : by - SY(14) };
    return { nullptr, 0, 0 };
}

// ---- the serial's own pictures: a chapter each, and the last one is the first ------------------
// THE TAG STRIKES BACK. It comes in the mail; it will not be waited out,
// washed, hidden from or buried; so he mails it to somebody else.
MovieLabel mSerial(TFT_eSPI& t, uint32_t tt, uint8_t ch) {
    const int gy = mGy(), x0 = scrX(), w = scrW(); const bool blip = (tt / 400) & 1;
    const Costume him = wear(O_PARKA);
    if (ch == 2) {   // the laundromat
        t.fillRect(x0, scrY(), w, gy - scrY(), rgb(176, 176, 176)); t.fillRect(x0, gy, w, scrB() - gy, rgb(120, 120, 120));
        for (int i = 0; i < w; i += SX(16)) for (int j = 0; j < 2; j++) if (((i / SX(16)) + j) & 1) t.fillRect(x0 + i, gy + j * SY(8), SX(16), SY(8), rgb(90, 90, 90));
        const bool done = tt >= 7600; const float a = tt / 180.0f;
        for (int i = 0; i < 3; i++) {
            const int x = x0 + SX(96) + i * SX(58), cx = x + SX(24), cy = gy - SY(28);
            t.fillRect(x, gy - SY(58), SX(48), SY(58), rgb(236, 236, 236)); t.fillRect(x + SX(4), gy - SY(55), SX(40), SY(6), rgb(150, 150, 150));
            const bool dr = i == 1; t.fillCircle(cx, cy, SY(18), rgb(110, 110, 120)); t.fillCircle(cx, cy, SY(15), dr && done ? rgb(20, 20, 20) : rgb(60, 70, 90));
            if (dr && !done) { t.fillRect(cx + (int)(cosf(a + 2) * SY(8)) - SX(4), cy + (int)(sinf(a + 2) * SY(8)) - SY(3), SX(8), SY(6), rgb(200, 200, 200)); tagAt(t, cx + (int)(cosf(a) * SY(8)), cy + (int)(sinf(a) * SY(8)), SY(5)); }
        }
        const float out = out3(prog(tt, 7600, 9000)); const int cx = x0 + SX(96) + SX(82);
        if (done) { const int r = SY(6) + (int)(out * SY(13)), y = gy - SY(28) + (int)(out * SY(14)), x = cx - (int)(out * SX(44)); for (int i = 0; i < 14; i++) { const float q = i * 0.449f; t.fillCircle(x + (int)(cosf(q) * r), y + (int)(sinf(q) * r), SY(5), C_WHITE); } t.fillCircle(x, y, r, C_WHITE); t.fillCircle(x, y, r * 4 / 10, rgb(190, 190, 190)); }   // it comes out fluffy
        squachy(t, him, x0 + SX(50), gy + SY(4), tt, 1.0f, false, done ? VP::STARTLED : tt > 4000 ? VP::CHEER : VP::NONE);
        if (tt >= 9400) return { "POOF.", cx - SX(46), gy - SY(74) };
        if (tt >= 4000 && !done) return { "SO LONG.", x0 + SX(52), gy - SY(74) };
        return { nullptr, 0, 0 };
    }
    if (ch == 0 || ch == 5) {   // his front door; the post office
        t.fillRect(x0, scrY(), w, gy - scrY(), rgb(150, 150, 150)); t.fillRect(x0, gy, w, scrB() - gy, rgb(96, 96, 96));
        if (ch == 0) {   // the bell, the parcel, the tag
            const int dx = x0 + w - SX(80); t.fillRect(dx, gy - SY(78), SX(48), SY(78), rgb(70, 70, 70)); t.fillCircle(dx + SX(8), gy - SY(38), SY(2), C_WHITE); t.fillRect(x0 + SX(20), scrY() + SY(20), SX(46), SY(34), rgb(210, 210, 210)); t.drawRect(x0 + SX(20), scrY() + SY(20), SX(46), SY(34), rgb(60, 60, 60));
            const float slide = out3(prog(tt, 2600, 4000)); const int px = dx + SX(24) - (int)(slide * SX(66)); const bool open = tt >= 7000;
            if (tt >= 2600) { if (open) { const float up = out3(prog(tt, 7000, 8200)); tagAt(t, px, gy - SY(12) - (int)(up * SY(34)), SY(10)); if (blip) dotArc(t, px, gy - SY(12) - (int)(up * SY(34)), SY(16), 0, 6.28f, C_WHITE); } parcelAt(t, px, gy + SY(4), SY(15)); }
            squachy(t, him, x0 + SX(84), gy + SY(4), tt, 1.0f, false, open ? VP::STARTLED : tt > 4400 ? VP::CHEER : VP::NONE);
            if (tt >= 1600 && tt < 3400) return { "DING DONG", dx + SX(20), gy - SY(88) };
            if (tt >= 4400 && tt < 7000) return { "A PRESENT!", x0 + SX(92), gy - SY(74) };
            if (tt >= 8400) return { "BEEP", px, gy - SY(74) };
        } else {   // the slot, the sender's sigh, and a familiar bell
            const int bx = x0 + w - SX(74); t.fillRect(bx, gy - SY(62), SX(52), SY(62), rgb(60, 60, 60)); t.fillRoundRect(bx, gy - SY(72), SX(52), SY(20), SY(8), rgb(60, 60, 60)); t.fillRect(bx + SX(8), gy - SY(50), SX(36), SY(5), C_BLACK); lblC(t, bx + SX(26), gy - SY(32), "MAIL", C_WHITE, SX(40));
            const float q = prog(tt, 3600, 5000); if (q < 1) parcelAt(t, x0 + SX(112) + (int)(q * SX(110)), gy - SY(10) - (int)(sinf(q * 3.14159f) * SY(44)) - (int)(q * SY(28)), SY(14) - (int)(q * SY(6)));
            squachy(t, him, x0 + SX(84), gy + SY(4), tt, 1.0f, false, tt >= 9800 ? VP::STARTLED : tt > 5200 ? VP::DANCE : VP::NONE);
            if (tt >= 1600 && tt < 3600) return { "TO: ANYBODY ELSE", x0 + SX(110), gy - SY(76) };
            if (tt >= 5400 && tt < 8400) return { "FREE!", x0 + SX(86), gy - SY(76) };
            if (tt >= 9400) return { "RETURN TO SENDER.", x0 + SX(120), scrY() + SY(12) };
        }
        return { nullptr, 0, 0 };
    }
    // the street, by night: the bus stop, the stakeout, the burial
    skyBand(t, scrY(), gy, rgb(40, 40, 40), rgb(120, 120, 120)); moonAt(t, x0 + SX(40), scrY() + SY(22), SY(10), 0); if (ch != 4) skyline(t, gy, rgb(24, 24, 24), true, tt);
    t.fillRect(x0, gy, w, scrB() - gy, rgb(90, 90, 90));
    if (ch == 1) {   // the bus comes. Look who's driving.
        const int sx = x0 + SX(150); t.fillRect(sx, gy - SY(62), SX(3), SY(62), rgb(30, 30, 30)); t.fillRect(sx - SX(12), gy - SY(74), SX(27), SY(14), C_WHITE); if (H >= 180) lblC(t, sx + 1, gy - SY(67), "BUS", C_INK, SX(24), 9);
        squachy(t, him, x0 + SX(112), gy + SY(4), tt, 0.95f, false, tt >= 7400 ? VP::STARTLED : tt >= 5600 ? VP::POINT : VP::NONE);
        const float in = out3(prog(tt, 4800, 7600)); const int bx = x0 + w + SX(10) - (int)(in * SX(150));
        if (in > 0) {
            t.fillRect(bx, gy - SY(54), SX(170), SY(52), rgb(214, 214, 214)); t.fillRect(bx, gy - SY(20), SX(170), SY(4), rgb(80, 80, 80));
            t.fillRect(bx + SX(4), gy - SY(48), SX(30), SY(24), rgb(40, 50, 60)); for (int i = 0; i < 4; i++) t.fillRect(bx + SX(42) + i * SX(28), gy - SY(48), SX(22), SY(18), rgb(40, 50, 60));
            tagAt(t, bx + SX(19), gy - SY(36), SY(9)); t.fillRect(bx + SX(10), gy - SY(50), SX(18), SY(5), C_INK);   // the driver, in the hat
            for (int i = 0; i < 2; i++) { t.fillCircle(bx + SX(24) + i * SX(90), gy, SY(8), C_BLACK); t.fillCircle(bx + SX(24) + i * SX(90), gy, SY(3), rgb(170, 170, 170)); }
        }
        if (tt >= 8400) return { "EXACT CHANGE ONLY.", x0 + SX(110), scrY() + SY(14) };
        if (tt >= 5000 && tt < 7000) return { "FINALLY.", x0 + SX(slim() ? 80 : 104), gy - SY(72) };
    } else if (ch == 3) {   // a box. It beeps. So does the other one.
        const int ax = x0 + SX(92), bx = x0 + SX(196) - (int)(prog(tt, 7200, 9600) * SX(52)); const bool two = tt >= 5200;
        const int peek = tt > 2000 && tt < 5200 ? SY(4) : 0, hop = two && tt < 9600 && tt >= 7200 && (tt / 200) & 1 ? SY(3) : 0;
        if (peek) { t.fillRect(ax - SX(10), gy - SY(46), SX(5), SY(5), C_WHITE); t.fillRect(ax + SX(5), gy - SY(46), SX(5), SY(5), C_WHITE); }
        for (int k = 0; k < 2; k++) { if (k && !two) continue; const int x = k ? bx : ax, y = gy + SY(4) - (k ? hop : 0); t.fillRect(x - SX(24), y - SY(42), SX(48), SY(42), rgb(180, 180, 180)); t.drawRect(x - SX(24), y - SY(42), SX(48), SY(42), rgb(70, 70, 70)); t.drawFastHLine(x - SX(24), y - SY(34), SX(48), rgb(120, 120, 120)); if (H < 180) lblC(t, x, y - SY(16), "BOX", C_INK, SX(44), 9); else { lblC(t, x, y - SY(23), k ? "ALSO" : "JUST", C_INK, SX(44), 9); lblC(t, x, y - SY(12), "A BOX", C_INK, SX(44), 9); } }
        if (!two) return { tt > 2400 ? "THE PERFECT CRIME." : nullptr, ax + SX(24), gy - SY(62) };
        if (tt < 7200) return { blip ? "BEEP" : nullptr, bx, gy - SY(54) };
        if (tt >= 9800) return { "...GOT ROOM?", bx + SX(8), gy - SY(58) };
    } else {   // buried, with a few words
        t.fillTriangle(x0 + SX(150), gy + SY(2), x0 + SX(178), gy - SY(14), x0 + SX(206), gy + SY(2), rgb(60, 60, 60));
        t.fillRoundRect(x0 + SX(164), gy - SY(50), SX(30), SY(40), SY(10), rgb(190, 190, 190)); lblC(t, x0 + SX(179), gy - SY(36), "TAG", C_INK, SX(26), 9); if (H >= 180) lblC(t, x0 + SX(179), gy - SY(24), "2021-", C_INK, SX(26), 8);
        tree(t, x0 + SX(250), gy, SY(64), rgb(20, 20, 20));
        const bool up = tt >= 7600; const float q = out3(prog(tt, 7600, 9000));
        if (up) { const int x = x0 + SX(178), y = gy - (int)(q * SY(16)); tagAt(t, x + SX(30), y, SY(9)); if (blip) dotArc(t, x + SX(30), y, SY(15), 0, 6.28f, C_WHITE); }
        squachy(t, him, x0 + SX(94), gy + SY(4), tt, 1.0f, false, up ? VP::STARTLED : tt < 6000 ? VP::SAD : VP::CHEER);
        if (tt >= 2000 && tt < 5800) return { "HE LOVED BEEPING.", x0 + SX(120), gy - SY(76) };
        if (up && blip) return { "BEEP", x0 + SX(212), gy - SY(38) };
    }
    return { nullptr, 0, 0 };
}

// ---- the safety shorts' pictures ------------------------------------------------------------------
// YOU AND YOUR LITTLE TAG: a good tag, and a bad one, in his hat. THE CAMERA
// ON THE CORNER: a drive to the store, past the one that writes it down.
void shortScene(TFT_eSPI& t, bool cam, int sc, uint32_t now) {
    const int gy = mGy(), x0 = scrX(), w = scrW(); const bool blip = (now / 400) & 1;
    if (!cam) {
        t.fillRect(x0, gy, w, scrB() - gy, rgb(106, 106, 96)); for (int i = 0; i < w; i += SX(16)) t.drawFastVLine(x0 + i, gy, scrB() - gy, rgb(90, 90, 80));
        t.fillRect(x0 + w - SX(70), gy - SY(26), SX(56), SY(28), rgb(74, 74, 68)); t.fillRect(x0 + w - SX(68), gy - SY(40), SX(52), SY(16), rgb(90, 90, 84));   // the couch
        const int hx = x0 + SX(84), fx = x0 + SX(168), fy = gy - SY(26) + (int)(sinf(now / 400.0f) * 2);
        squachy(t, wear(O_CAPTAIN), hx, gy + SY(4), now, 1.0f, false, sc == 1 ? VP::CHEER : sc == 2 ? VP::LOOK_AROUND : sc == 3 ? VP::STARTLED : VP::NONE, sc == 0);
        if (sc <= 1) {   // his keys; and the good tag, that found them
            t.drawCircle(fx, fy, SY(6), C_INK); t.drawCircle(fx, fy, SY(5), C_INK); for (int i = 0; i < 2; i++) { t.fillRect(fx - SX(5) + i * SX(8), fy + SY(6), SX(3), SY(14), C_INK); t.fillRect(fx - SX(2) + i * SX(8), fy + SY(15), SX(3), SY(3), C_INK); }
            if (sc == 1) { tagAt(t, fx + SX(20), fy + SY(4), SY(13)); t.fillRect(fx + SX(14), fy - 1, SX(3), SY(4), C_BLACK); t.fillRect(fx + SX(23), fy - 1, SX(3), SY(4), C_BLACK); t.fillRect(fx + SX(15), fy + SY(9), SX(11), 2, C_BLACK); castAdd(fx + SX(20), gy, 0.5f); }
        } else {   // the other one
            const int bx = sc == 2 ? hx + SX(16) : fx, by = sc == 2 ? gy - SY(64) : fy;
            tagAt(t, bx, by, SY(sc == 2 ? 7 : 13)); if (blip) dotArc(t, bx, by, SY(sc == 2 ? 12 : 20), 0, 6.28f, C_BLACK);
            if (sc == 3) { t.fillRect(bx - SX(6), by - SY(4), SX(3), SY(4), C_BLACK); t.fillRect(bx + SX(3), by - SY(4), SX(3), SY(4), C_BLACK); t.drawLine(bx - SX(8), by - SY(8), bx - SX(3), by - SY(5), C_BLACK); t.drawLine(bx + SX(8), by - SY(8), bx + SX(3), by - SY(5), C_BLACK); t.fillRect(bx - SX(5), by + SY(6), SX(10), 2, C_BLACK); }   // caught, and cross
        }
        return;
    }
    t.fillRect(x0, gy, w, scrB() - gy, rgb(96, 96, 92)); for (int i = 0; i < w; i += SX(30)) t.fillRect(x0 + i, gy + SY(12), SX(14), 2, rgb(200, 200, 190));
    for (int i = 0; i < 3; i++) houseAt(t, x0 + SX(20) + i * SX(90), gy, SX(48), SY(30), rgb(200, 200, 192), rgb(110, 110, 104), false);
    const int px = x0 + SX(64), top = scrY() + SY(58);
    if (sc >= 1) poleAt(t, px, top, gy, 1, now, true);
    if (sc == 3) {   // his board, the size of a sofa
        const int bx = x0 + SX(150), by = gy - SY(56); t.fillRect(bx, by, SX(84), SY(52), C_INK); t.fillRect(bx + SX(5), by + SY(5), SX(74), SY(42), rgb(226, 226, 220)); lblC(t, bx + SX(42), by + SY(18), "CAMERA", C_INK, SX(68)); if (H >= 180) lblC(t, bx + SX(42), by + SY(34), "NEARBY", C_INK, SX(68));
        squachy(t, wear(O_ONE), x0 + SX(118), gy + SY(4), now, 1.0f, false, VP::POINT); return;
    }
    const int cx = x0 + SX(sc == 0 ? 150 : 128) + (int)(sinf(now / 700.0f) * SX(sc == 0 ? 12 : 3));
    squachy(t, wear(O_ONE), cx + SX(20), gy + SY(2), now, 0.6f, false, VP::NONE);
    t.fillRect(cx - SX(8), gy - SY(14), SX(62), SY(14), rgb(60, 60, 60)); t.fillRect(cx - SX(8), gy - SY(14), SX(62), SY(3), rgb(130, 130, 130)); for (int i = 0; i < 2; i++) { t.fillCircle(cx + SX(5) + i * SX(36), gy + SY(1), SY(7), C_BLACK); t.fillCircle(cx + SX(5) + i * SX(36), gy + SY(1), SY(3), rgb(200, 200, 200)); }
    if (sc >= 1 && (now % 1700) < 130) t.fillRect(px + SX(20), top, SX(60), gy - top, C_WHITE);
    if (sc == 2) for (int i = 0; i < 5; i++) { const int y = top + SY(16) + i * SY(7); t.fillRect(px + SX(6), y, SX(34), SY(5), C_WHITE); t.fillRect(px + SX(9), y + SY(2), SX(18), 1, C_BLACK); }   // it keeps them
}

// ---- the scripts: the row's lines for each movie, in order ----------------------------------------
// Each no earlier than its mark, so it lands on its picture. The five movies
// a catch brings back most have two sets, taken in turn. They only laugh at
// the ones marked HA: a row that laughs at everything is laughing at nothing.
struct Beat { uint16_t at; uint8_t who; const char* s; };
constexpr uint8_t HA = 0x40, WHO_BITS = 0x0F, BEATS = 11;
struct Script { uint8_t movie; Beat b[BEATS]; };   // its lines end at the first empty one
const Script SCRIPTS[] = {
    { MV_ROUTER, { { 1500, WH_SQUACHY, "OH CRAP. IT'S GOT THE EXTRA ANTENNAS." }, { 0, WH_ROBOT | HA, "IT IS FORTY-NINE FEET TALL. MARKETING ROUNDED UP." },
        { 6600, WH_KITTENS, "HERE COMES TIER ONE SUPPORT." }, { 10700, WH_VOID | HA, "FINALLY. MY SCENE." },
        { 12900, WH_KITTENS, "SIXTY BUCKS AN HOUR, AND HE PULLED A PLUG." }, { 15700, WH_SQUACHY, "IT CAME BACK POLITE. I DON'T LIKE IT." },
        { 18200, WH_ROBOT | HA, "FORTY-SIX UPDATES REMAIN. THEY ARE ALL FONTS." }, { 20900, WH_SQUACHY, "I VOTED FOR IT." },
        { 0, WH_KITTENS | HA, "IT RAN UNOPPOSED. THE MODEM DROPPED OUT." } } },
    { MV_ROUTER, { { 1500, WH_KITTENS, "THAT THING'S GOT WPS ON. I CAN SMELL IT." }, { 0, WH_MEATY | HA, "MY MOM HAS THAT ONE. SHE CALLS IT KEVIN." },
        { 6700, WH_VOID | HA, "HE IS FOLLOWING THE CORD. NO ONE HAS EVER DONE THIS." }, { 10700, WH_SQUACHY, "OFF AND ON AGAIN. ...OF SCIENCE!" },
        { 12800, WH_VOID, "TEN SECONDS OF PEACE. I HAVE NEVER KNOWN SUCH JOY." }, { 15700, WH_MEATY, "KEVIN! IT'S ME!" },
        { 18200, WH_KITTENS, "FORTY-SEVEN UPDATES. IT WAS OFF FOR TEN SECONDS." }, { 20900, WH_MEATY | HA, "KEVIN DID IT. I'M CALLING MY MOM." },
        { 0, WH_ROBOT | HA, "HIS FIRST ACT WAS TO RAISE YOUR BILL." } } },
    { MV_TAG, { { 1500, WH_SQUACHY, "DON'T TURN AROUND. OKAY, TURN AROUND A LITTLE BIT." }, { 4300, WH_ROBOT | HA, "IT HID BEHIND A POLE. THE POLE IS THREE INCHES WIDE." },
        { 7200, WH_MEATY, "WHY'S HE RUNNING? IT WEIGHS LIKE A COOKIE." }, { 10300, WH_KITTENS | HA, "THREE LOCKS. THAT'S ADORABLE." },
        { 13300, WH_VOID, "IT IS IN THE GOOD CHAIR." }, { 15500, WH_ROBOT | HA, "IT TOOK THE BUS. IT HAD EXACT CHANGE." },
        { 17900, WH_MEATY, "HE JUST WANTED TO BRING HIM HIS KEYS!" }, { 20600, WH_KITTENS, "THAT'S A DIFFERENT BEEP." },
        { 23000, WH_VOID | HA, "NOW THE FIRST ONE IS JEALOUS." } } },
    { MV_TAG, { { 1500, WH_MEATY, "MAYBE IT'S LOST. MAYBE WE'RE ALL LOST." }, { 0, WH_KITTENS | HA, "I FOLLOW PEOPLE HOME TOO. BUT I GET FED." },
        { 6300, WH_SQUACHY, "RUN! IT'S TINY! RUN!" }, { 9700, WH_SQUACHY, "HE'S HOME. MOVIE'S OVER. GOODNIGHT, EVERYBODY." },
        { 0, WH_ROBOT | HA, "THE MOVIE WAS NOT OVER." }, { 15900, WH_KITTENS, "SO THE THREE LOCKS WERE FOR NOTHIN'." },
        { 18300, WH_VOID | HA, "IT BROUGHT HIS KEYS. THIS IS SOMEHOW WORSE." }, { 21000, WH_KITTENS, "ONE'S YOURS. ONE AIN'T. CHECK THE HOOD." },
        { 23700, WH_MEATY | HA, "MAYBE THAT ONE BROUGHT HIS WALLET!" } } },
    { MV_DRONES, { { 1500, WH_SQUACHY | HA, "THAT'S EITHER ALIENS OR SOMEBODY SELLING A HOUSE." }, { 4600, WH_MEATY, "THEY SAID HI! SOMEBODY SAY HI BACK!" },
        { 7000, WH_VOID, "WE HAVE BEEN CONTACTED. IT IS SMALL TALK." }, { 10200, WH_KITTENS, "THEY CROSSED THE WHOLE GALAXY FOR SOMEBODY'S WIFI." },
        { 0, WH_ROBOT | HA, "THEY CROSSED THE STREET." }, { 15000, WH_SQUACHY, "WHO FLIES AT TWO PERCENT? I FLY AT TWO PERCENT." },
        { 18700, WH_VOID | HA, "AND THEN THEY WERE LAWN." }, { 20900, WH_KITTENS, "SOMEBODY'S GOTTA MOW AROUND THOSE." },
        { 23400, WH_MEATY | HA, "THAT ONE STAYED. HE'S MINE." } } },
    { MV_DRONES, { { 1500, WH_ROBOT | HA, "FORTY-FOUR DRONES. ZERO PERMITS. ONE DREAM." }, { 4300, WH_KITTENS, "LITTLE BLINKIN' BIRDS. I WOULD." },
        { 6900, WH_SQUACHY, "HERE IT COMES. 'TAKE ME TO YOUR LEADER.'" }, { 10200, WH_VOID | HA, "CLOSE ENOUGH." },
        { 12000, WH_SQUACHY | HA, "DON'T TELL THEM. OKAY, THE GUEST NETWORK. NO! DON'T!" }, { 15000, WH_VOID, "TWO PERCENT. THAT IS HOW I WAKE UP." },
        { 18500, WH_MEATY, "IT'S RAINING TOYS!" }, { 20600, WH_KITTENS, "DIBS ON THE BATTERIES." },
        { 23200, WH_ROBOT | HA, "ONE DRONE REMAINS. THAT ONE IS PLUGGED IN." } } },
    { MV_POLE, { { 1500, WH_SQUACHY, "IT KNOWS WHERE YOU GET YOUR TACOS." }, { 4700, WH_KITTENS, "THAT'S A COW." },
        { 6300, WH_ROBOT | HA, "NO PLATE. IT WROTE DOWN 'COW.'" }, { 8700, WH_VOID | HA, "IT PHOTOGRAPHED A CLOUD. THE CLOUD HAS A FILE NOW." },
        { 11700, WH_KITTENS | HA, "'SHARK, QUESTION MARK.' THAT'S GOOD POLICE WORK." }, { 14300, WH_SQUACHY, "WHO ORDERED A SECOND POLE." },
        { 17100, WH_ROBOT, "NEITHER ONE HAS BLINKED IN NINE YEARS." }, { 19600, WH_MEATY | HA, "THEY SAVED EACH OTHER. I'M CRYING. IT'S GRAVY." },
        { 23000, WH_ROBOT | HA, "THEY ALSO SAVED YOU." } } },
    { MV_POLE, { { 1500, WH_KITTENS, "I SIT ON THOSE POLES. THEY'RE WARM." }, { 4700, WH_MEATY, "SMILE, COW!" },
        { 6500, WH_VOID | HA, "SHE HAS NOTHING TO HIDE. THEY ALL SAY THAT." }, { 10800, WH_SQUACHY | HA, "THE SHARK DOESN'T EVEN HAVE A CAR." },
        { 14300, WH_VOID, "NOW IT HAS SOMEONE TO TALK ABOUT YOU WITH." }, { 17300, WH_MEATY, "ARE THEY KISSING?" },
        { 19200, WH_KITTENS | HA, "TWO CAMERAS, NO CRIME. THAT'S A MARRIAGE." }, { 22000, WH_ROBOT | HA, "THEY HAVE A GIFT REGISTRY. IT IS ALL PLATES." },
        { 0, WH_SQUACHY, "OUR TAXES PAID FOR THIS." } } },
    { MV_DOLPHIN, { { 1500, WH_SQUACHY | HA, "ONE BUTTON AND NO PLAN. I RESPECT IT." }, { 0, WH_KITTENS, "THAT GARAGE HASN'T CHANGED ITS CODE SINCE I WAS BORN." },
        { 6900, WH_MEATY, "NOW THE SUNROOF! IT'S GONNA RAIN IN THERE!" }, { 9700, WH_ROBOT | HA, "THERE WAS A SIGN." },
        { 12000, WH_MEATY, "SWIM, BUDDY! THE OTHER WAY! NO, THE FIRST WAY!" }, { 15400, WH_VOID, "THE SHARK ONLY WANTS TO TALK ABOUT THE DOOR." },
        { 19400, WH_KITTENS | HA, "HE'S HIDIN' IN THE THING HE BROKE INTO." }, { 22200, WH_SQUACHY, "THE SHARK RECORDED IT." },
        { 0, WH_ROBOT | HA, "THIS IS A REPLAY ATTACK. MOSTLY ATTACK." } } },
    { MV_DOLPHIN, { { 1500, WH_VOID | HA, "HE OPENS THINGS. HE HAS NEVER CLOSED ONE." }, { 5900, WH_MEATY, "DO MINE NEXT!" },
        { 9500, WH_SQUACHY, "OH CRAP. HE OPENED THE SHARK." }, { 12200, WH_ROBOT | HA, "THE SHARK HAD BEEN THINKING ABOUT THIS." },
        { 15200, WH_KITTENS, "THAT'S WHAT YA GET FOR TOUCHIN' STUFF." }, { 19300, WH_ROBOT | HA, "HE IS HIDING IN THE ONE DOOR EVERYONE CAN OPEN." },
        { 22300, WH_MEATY | HA, "SMART SHARK." }, { 0, WH_VOID | HA, "HE KNOCKED FIRST. I RESPECT THAT IN A SHARK." } } },
    { MV_GLASSES, { { 1500, WH_SQUACHY, "THAT'S ME. WHY AM I FIFTY FEET TALL." }, { 0, WH_ROBOT | HA, "HE IS LIVE. HE HAS NOTHING TO SAY. HE IS SAYING IT." },
        { 6900, WH_KITTENS, "THEM GLASSES GOT A LIGHT ON 'EM. NOBODY EVER LOOKS." }, { 9600, WH_MEATY | HA, "SORRY. I TYPED 'DANCE.' I DIDN'T THINK HE'D DO IT." },
        { 12500, WH_SQUACHY, "OH NO. HE'S DOING THE SPONSOR." }, { 14600, WH_ROBOT | HA, "ONE THOUSAND PEOPLE JUST REMEMBERED THEY HAVE JOBS." },
        { 18500, WH_SQUACHY | HA, "OH NO. NOW HE HAS TO LIVE HIS LIFE." }, { 22600, WH_MEATY | HA, "HIS MOM CAME." },
        { 0, WH_KITTENS, "WEAR THE HAT, HONEY." } } },
    { MV_EAR, { { 1500, WH_VOID, "THE TOASTER GOT A PART. HE'S BEEN IMPOSSIBLE." }, { 4200, WH_MEATY | HA, "HEY, THAT'S ME! WHAT AM I SAYING? DON'T SAY THAT!" },
        { 7400, WH_SQUACHY, "SAY SOMETHING NICE. IT'S FOR THE TRANSCRIPT." }, { 10300, WH_KITTENS, "WHO HANGS AN EAR ON A POLE. WHERE'S THE OTHER ONE." },
        { 13900, WH_ROBOT | HA, "FOUND IT." }, { 16000, WH_SQUACHY | HA, "OKAY, THAT'S A PAIR. THAT'S SURROUND SOUND." },
        { 19600, WH_MEATY, "BLESS YOU!" }, { 21600, WH_ROBOT | HA, "THE MICROPHONES ARE REAL. THE EARS WERE A CHOICE." },
        { 0, WH_SQUACHY | HA, "GARY, MAN. IT WAS LABELED." } } },
    { MV_WARDRIVE, { { 1500, WH_SQUACHY, "HANG ON. THE DRIVE-IN IS SHOWING THIS MOVIE." }, { 0, WH_VOID | HA, "AND IN THAT ONE THERE IS ANOTHER. I LIVE AT THE BOTTOM." },
        { 6800, WH_MEATY, "HONK IF YOU LOVE PROBE REQUESTS." }, { 9300, WH_KITTENS, "HE'S GETTIN' PASSED BY A COW." },
        { 11600, WH_ROBOT | HA, "IT IS THE COW FROM THE POLE MOVIE. SHE HAS AN AGENT NOW." }, { 14500, WH_SQUACHY | HA, "FOUR THOUSAND OF THOSE ARE JUST NAMED 'LINKSYS.'" },
        { 17200, WH_ROBOT | HA, "9,999 NETWORKS. HE DID NOT FIND A GAS STATION." }, { 21700, WH_SQUACHY, "THE TOW TRUCK HAS WIFI! WORTH IT." },
        { 0, WH_KITTENS | HA, "IT'S CALLED 'GARY'S TRUCK.' 'COURSE IT IS." } } },
    { MV_DOORBELL, { { 1500, WH_SQUACHY, "THIS NEIGHBORHOOD HAS TRUST ISSUES." }, { 0, WH_KITTENS, "THEY ALL GOT THE SAME PASSWORD. BET ME." },
        { 7300, WH_VOID | HA, "HE WALKED FORTY FEET. THERE ARE FOUR MOVIES OF IT." }, { 10900, WH_MEATY, "THE DOORBELLS HAVE LEGS. WHY DO THEY HAVE LEGS." },
        { 0, WH_VOID | HA, "THEY GOT TIRED OF WAITING AT THE DOOR." }, { 16000, WH_KITTENS, "DON'T ANSWER IT. THAT'S HOW THEY GETCHA." },
        { 18500, WH_ROBOT | HA, "HE WAS HOME ON TUESDAY." }, { 22600, WH_SQUACHY | HA, "OH SICK, MY PARTS CAME." },
        { 0, WH_MEATY | HA, "CAN I HAVE THE BOX?" } } },
    { MV_SMOKE, { { 1500, WH_SQUACHY, "THAT IS NOT WHAT SMOKE DETECTORS DO." }, { 0, WH_MEATY | HA, "I WAVED. IT BLINKED. WE'RE DATING." },
        { 7700, WH_KITTENS | HA, "THE HAT WORKED. HE'S GONNA BE INSUFFERABLE." }, { 10800, WH_SQUACHY, "IT'S PEEKING. IT'S TOTALLY PEEKING." },
        { 12900, WH_VOID | HA, "IT IS NOT ANGRY. IT IS JUST DISAPPOINTED." }, { 16300, WH_ROBOT | HA, "SMOKE DETECTED. IT IS AS SURPRISED AS WE ARE." },
        { 18900, WH_KITTENS, "SO IT COULD DO ITS JOB. IT JUST DIDN'T WANNA." }, { 22550, WH_SQUACHY, "OH NO. THE BATTERY CHIRP." },
        { 0, WH_MEATY | HA, "MINE'S DONE THAT SINCE 1994." } } },
    { MV_LORA, { { 1500, WH_SQUACHY, "OKAY, IT'S SLOW. BUT IT GOES FOR FREAKING MILES." }, { 5600, WH_KITTENS | HA, "THAT'S A PIGEON. THE PIGEON'S WINNIN'." },
        { 8300, WH_MEATY, "THREE TOWERS AND A BOAT. IT BETTER BE IMPORTANT." }, { 12500, WH_ROBOT | HA, "ELEVEN MINUTES. TWO LETTERS." },
        { 15600, WH_VOID | HA, "HE DOESN'T KNOW WHO IT IS. SO BRAVE." }, { 18000, WH_SQUACHY, "IT WORKS! TELL EVERYBODY. SLOWLY." },
        { 21000, WH_KITTENS, "HE WAITED ALL DAY FOR A 'K.'" }, { 23700, WH_ROBOT | HA, "WRONG NUMBER." } } },
    { MV_BLOB, { { 1500, WH_SQUACHY, "EVERY PHONE IN THIS ROOM IS IN THAT BLOB." }, { 0, WH_MEATY, "HE'S ME IF I WAS PINK." },
        { 6500, WH_KITTENS, "RUN, KID. LEAVE THE PHONE." }, { 8600, WH_VOID | HA, "HE IS GOING BACK FOR THE CHARGER." },
        { 11800, WH_ROBOT | HA, "I COUNTED %K. I DID NOT COUNT MYSELF." }, { 14700, WH_SQUACHY | HA, "IT ATE A TAG. GREAT, NOW WE CAN TRACK IT." },
        { 18600, WH_VOID | HA, "IT BURPED UP A ROUTER. THE ROUTER IS FINE." }, { 22200, WH_SQUACHY, "EVERYBODY'S ALARM. AT ONCE. OH MY GOD." },
        { 24500, WH_MEATY | HA, "FIVE MORE MINUTES, BLOB." } } },
    { MV_QUIET, { { 1500, WH_SQUACHY, "I DON'T KNOW WHAT THIS IS, BUT IT EXISTS. COOL." }, { 5600, WH_ROBOT, "NOTHING HAS HAPPENED. I AM KEEPING TRACK." },
        { 9300, WH_KITTENS, "IT STOPPED. SOMEBODY SAY SOMETHIN'." }, { 11500, WH_VOID | HA, "NO. THIS IS THE GOOD PART." },
        { 14200, WH_MEATY | HA, "I CAN HEAR MYSELF CHEWING." }, { 17500, WH_ROBOT, "THAT WAS A SATELLITE. I WISHED ON IT ANYWAY." },
        { 22300, WH_MEATY | HA, "HE MET SOMEBODY!" }, { 0, WH_SQUACHY, "OKAY, I'M INVESTED NOW. WHAT ARE THEIR NAMES." } } },
    { MV_SPACE, { { 1500, WH_SQUACHY, "WE RAN OUT OF IDEAS. SO, SPACE." }, { 0, WH_VOID, "THAT IS NOT WHAT SPACE LOOKS LIKE. I WOULD KNOW." },
        { 6300, WH_KITTENS | HA, "THERE'S THE COW. SHE'S IN EVERYTHING." }, { 8500, WH_MEATY, "WHY DOES SHE HAVE A LITTLE HELMET?" },
        { 0, WH_ROBOT | HA, "SAFETY." }, { 12800, WH_VOID | HA, "THAT MAN IS THE DIRECTOR." },
        { 16500, WH_MEATY, "THE PLANET FELL OFF." }, { 18400, WH_ROBOT | HA, "IT COST FORTY DOLLARS. IT WAS THE WHOLE BUDGET." },
        { 21200, WH_SQUACHY, "I SEE DUCT TAPE. NOW I'D FLY IN IT." }, { 24000, WH_KITTENS | HA, "EXIT SIGN'S THE BEST ACTOR IN IT." } } },
    { MV_FLASH99, { { 1500, WH_SQUACHY | HA, "THROW ANOTHER JUMPER WIRE ON THE FIRE." }, { 6900, WH_KITTENS, "IT'S ALWAYS NINETY-NINE. HOLD BOOT. TRUST ME." },
        { 0, WH_ROBOT | HA, "I WAS AT NINETY-NINE ONCE. IT WAS A LONG YEAR." }, { 12700, WH_SQUACHY, "DON'T TOUCH THE CABLE. DON'T EVEN LOOK AT THE CABLE." },
        { 16600, WH_MEATY, "MY COUSIN UNPLUGGED ONE. WE DON'T SAY HIS NAME." }, { 19300, WH_KITTENS | HA, "IT WAS KEITH." },
        { 21300, WH_SQUACHY | HA, "EVERYBODY CHECK YOUR LAPS." }, { 24400, WH_VOID | HA, "ONE HUNDRED IS A MYTH." } } },
    { MV_CABLE, { { 1500, WH_SQUACHY | HA, "I HAVE THAT DRAWER. I HAVE THREE OF THAT DRAWER." }, { 5700, WH_KITTENS, "CHARGE-ONLY. I CAN TELL FROM HERE." },
        { 8700, WH_VOID, "HE PUT THE BAD ONE BACK. WE ALL DO." }, { 11200, WH_ROBOT | HA, "THERE ARE SIX CABLES. ONE IS A SHOELACE." },
        { 14900, WH_KITTENS, "WHAT IS IT WITH TUESDAY." }, { 18700, WH_MEATY, "THIS IS THE ONE. I CAN FEEL IT." },
        { 21700, WH_SQUACHY | HA, "IT'S THE ONE FROM THE TOOTHBRUSH." }, { 23900, WH_VOID | HA, "PUT IT BACK. IT LIVES IN THE DRAWER NOW." } } },
    { MV_BRIDE, { { 1300, WH_KITTENS, "THAT'S GOIN' ON SOMEBODY'S ELECTRIC BILL." }, { 3800, WH_MEATY, "SHE'S GOT NO CASE. SHE'S GONNA BE COLD." },
        { 6200, WH_ROBOT, "NINETY-NINE PERCENT. NOBODY BREATHE." }, { 9600, WH_SQUACHY | HA, "WE BROUGHT IT TO LIFE! WE MADE IT WORSE!" },
        { 12000, WH_VOID | HA, "HER FIRST WORDS. EVERYONE'S FIRST WORDS." }, { 14700, WH_MEATY | HA, "BUT SHE JUST GOT UP." },
        { 16600, WH_KITTENS | HA, "HIT 'REMIND ME LATER.' ALWAYS." } } },
    { MV_MUMMY, { { 1300, WH_KITTENS | HA, "FOUR THOUSAND YEARS AND THE BATTERY'S STILL GOOD." }, { 4000, WH_SQUACHY, "SO HE'S ALL TAPE. THAT'S HOW I SHIP THINGS." },
        { 6500, WH_MEATY | HA, "HE TURNED AROUND. THE MUMMY FROZE. CLASSIC." }, { 9100, WH_VOID, "I HAVE BEEN LOST LONGER. NO ONE PRESSED 'FIND.'" },
        { 11900, WH_ROBOT | HA, "THE OWNER HAS HIS NOTIFICATIONS ON." }, { 14500, WH_SQUACHY, "WAIT. GARY FROM THE SANDWICH?" },
        { 16600, WH_KITTENS | HA, "GARY GETS AROUND." } } },
    { MV_PASSWORD, { { 1300, WH_SQUACHY, "IT'S ALWAYS PASSWORD123. ALWAYS." }, { 3400, WH_VOID, "THE GHOST KNOWS IT. HE IS NOT ALLOWED TO SAY." },
        { 5900, WH_KITTENS | HA, "THE DOG'S NAME. YOU'RE KILLIN' ME HEAH." }, { 9600, WH_ROBOT | HA, "IT IS THE WORST PASSWORD ON EARTH. HE IS PROUD OF IT." },
        { 12600, WH_SQUACHY | HA, "CALLED IT." }, { 14700, WH_VOID | HA, "EXPIRED. LIKE THE MILK. LIKE US ALL." },
        { 16700, WH_MEATY | HA, "PUT A ONE ON IT!" } } },
    { MV_GUESTNET, { { 1300, WH_SQUACHY, "NEVER. JOIN. THE CAFE WIFI." }, { 3100, WH_VOID | HA, "I KNOW HIM. HE NEVER TIPS." },
        { 5100, WH_KITTENS, "HE'S THE MOST POLITE GUY ON THAT NETWORK." }, { 7900, WH_MEATY | HA, "THAT'S ME! I'M THE MANAGER!" },
        { 10100, WH_ROBOT | HA, "THE SCONE IS NINE DOLLARS. HE IS THE VICTIM NOW." }, { 13400, WH_SQUACHY, "ONE SCONE, FOUR HOURS. I'VE BEEN THAT GUY." },
        { 16100, WH_ROBOT | HA, "HE HAS BEEN ON PAGE ONE SINCE MARCH." } } },
    { MV_WOLF, { { 1300, WH_MEATY, "HE JUST WANTS TO SEND SOMEBODY THE MOON." }, { 4300, WH_SQUACHY | HA, "HE WAS ALREADY HAIRY. NOW HE'S JUST LOUD." },
        { 7300, WH_KITTENS | HA, "LOST THE SIGNAL, LOST THE PANTS." }, { 10500, WH_ROBOT | HA, "THIS IS A REAL CONDITION. IT IS CALLED ROAMING." },
        { 13100, WH_VOID, "IT IS A FAMILY PLAN. THEY ARE ALL WOLVES." }, { 15600, WH_SQUACHY | HA, "5G WOLF! SO COOL." } } },
    { MV_MOTH, { { 1300, WH_SQUACHY, "HE CAN'T RESIST A STATUS LIGHT. NEITHER CAN I." }, { 4100, WH_KITTENS | HA, "I EAT THOSE." },
        { 6000, WH_ROBOT | HA, "NOW THERE ARE TWO. THIS IS HOW CLUBS START." }, { 8300, WH_VOID, "DON'T LOOK AT IT. ...YOU LOOKED." },
        { 10400, WH_MEATY | HA, "BIGGER ONE!" }, { 12300, WH_KITTENS | HA, "PUT TAPE OVER IT LIKE A NORMAL PERSON." },
        { 15500, WH_ROBOT | HA, "THAT ONE IS THE SUN. IT DOES NOT HAVE WIFI." } } },
};
constexpr uint8_t SCRIPT_N = sizeof SCRIPTS / sizeof SCRIPTS[0];
// A movie's lines tonight: the next set, when it has more than one.
const Script* scriptFor(uint8_t m, uint32_t turn = 0) {
    uint8_t n = 0; for (uint8_t i = 0; i < SCRIPT_N; i++) if (SCRIPTS[i].movie == m) n++;
    if (!n) return nullptr; uint8_t k = (uint8_t)(turn % n);
    for (uint8_t i = 0; i < SCRIPT_N; i++) if (SCRIPTS[i].movie == m && !k--) return &SCRIPTS[i];
    return nullptr;
}
// The serial's, a chapter each, then one over its cliffhanger. And the safety shorts'.
const Script SERIAL_SAY[6] = {
    { 0, { { 1800, WH_MEATY, "OOH, A PACKAGE." }, { 4900, WH_ROBOT | HA, "HE DID NOT ORDER ANYTHING." },
        { 7200, WH_SQUACHY, "AW! WE'RE KEEPING IT." }, { 9200, WH_KITTENS, "NO RETURN ADDRESS. THAT'S HOW THEY GETCHA." },
        { 0, WH_VOID | HA, "IT CHOSE HIM." } } },
    { 0, { { 1500, WH_VOID, "THE BUS IS LATE. THE BUS IS ALWAYS LATE." }, { 0, WH_SQUACHY, "OKAY, HE LOST IT. WE'RE FINE. EVERYTHING'S FINE." },
        { 7500, WH_MEATY | HA, "HE GOT A JOB! GOOD FOR HIM." }, { 0, WH_KITTENS, "HE GOT THE HAT AND EVERYTHIN'." },
        { 0, WH_ROBOT | HA, "HE HAS A PENSION." } } },
    { 0, { { 1500, WH_SQUACHY, "GENTLE CYCLE. THAT OUGHTA DO IT." }, { 4200, WH_ROBOT | HA, "IT IS WATERPROOF. HE DID NOT READ THE BOX." },
        { 7000, WH_KITTENS | HA, "FOUR BUCKS IN QUARTERS. FOR REVENGE." }, { 9400, WH_MEATY | HA, "IT'S FLUFFY NOW. I WANT TWO." },
        { 0, WH_VOID, "WHERE'S THE OTHER SOCK." } } },
    { 0, { { 1500, WH_SQUACHY, "NOBODY EVER LOOKS INSIDE A BOX." }, { 5400, WH_ROBOT | HA, "SOMETHING LOOKED INSIDE A BOX." },
        { 7700, WH_KITTENS | HA, "FORGET THE TAG. I WANT THE BOX." }, { 9900, WH_VOID | HA, "TWO BOXES. NOW IT'S A NEIGHBORHOOD." } } },
    { 0, { { 1500, WH_VOID | HA, "WE ARE GATHERED HERE TO TURN IT OFF." }, { 3900, WH_MEATY | HA, "HE NEVER GOT TO SEE FIRMWARE TWO." },
        { 6500, WH_KITTENS, "HE TOOK THE BATTERY OUT, RIGHT? RIGHT?" }, { 9500, WH_MEATY | HA, "HE'S BACK! WHY IS NOBODY HAPPY?" } } },
    { 0, { { 1500, WH_KITTENS, "SEND IT TO SOMEBODY YA DON'T LIKE." }, { 5500, WH_SQUACHY, "PROBLEM SOLVED. ROLL CREDITS." },
        { 7600, WH_MEATY | HA, "I MISS HIM ALREADY." }, { 9700, WH_ROBOT | HA, "THE PROBLEM KNOWS WHERE HE LIVES." } } },
};
const Beat CLIFF_SAY[6] = {
    { 0, WH_SQUACHY, "WHAT DO YOU MEAN, CONTINUED? CONTINUE IT." },
    { 0, WH_KITTENS, "I'D GET ON THAT BUS." },
    { 0, WH_SQUACHY, "I HAVE TO KNOW WHAT HAPPENS." },
    { 0, WH_MEATY, "ARE THEY ROOMMATES NOW?" },
    { 0, WH_ROBOT, "THE MATH IS CORRECT." },
    { 0, WH_SQUACHY, "WAIT. THAT'S CHAPTER ONE." },
};
const Script SHORT_SAY[2] = {
    { 0, { { 1000, WH_KITTENS | HA, "I'M WORRIED ABOUT THIS GUY ALREADY." }, { 3300, WH_SQUACHY, "NO, THAT'S PRETTY MUCH HOW IT HAPPENS." },
        { 5900, WH_MEATY | HA, "HI, GOOD TAG!" }, { 8000, WH_VOID | HA, "I SAY 'HERE I AM' TOO. NOBODY EVER CALLS." },
        { 11300, WH_SQUACHY | HA, "IT'S IN THE HAT. IT'S ALWAYS IN THE HAT." }, { 14000, WH_KITTENS, "HE'S STILL WEARIN' THE HAT." },
        { 16400, WH_ROBOT | HA, "THIS IS THE ONLY MOVIE TONIGHT THAT IS TRUE." }, { 21200, WH_MEATY | HA, "C. HIS NAME IS DOUG." },
        { 23400, WH_ROBOT | HA, "DOUG HAS FOLLOWED YOU FOR SIX MILES." } } },
    { 0, { { 1000, WH_MEATY, "WHAT'S HE GETTING? IS IT SNACKS?" }, { 3300, WH_KITTENS | HA, "DON'T SAY IT OUT LOUD." },
        { 6100, WH_KITTENS | HA, "SMILE, PAL. YOU GOT A FILE." }, { 8600, WH_ROBOT | HA, "IT IS A BORING PLATE. IT KEPT IT ANYWAY." },
        { 11300, WH_VOID | HA, "IT KNOWS ABOUT THE SNACKS." }, { 16300, WH_SQUACHY, "HEY, THAT'S US! WE'RE THE THING!" },
        { 18500, WH_ROBOT | HA, "WE ARE A MOVIE INSIDE A FIFTEEN DOLLAR BOARD." }, { 21200, WH_KITTENS | HA, "DEPENDS. WHAT KINDA DINNER." },
        { 23200, WH_MEATY | HA, "TACOS. IT ALREADY KNOWS." } } },
};
// Said over the title, by whoever has found their seat. In the movies' own order.
const Beat TITLE_SAY[MV_N] = {
    { 0, WH_ROBOT | HA, "BASED ON A TRUE MONTHLY BILL." },
    { 0, WH_KITTENS | HA, "CHECK YOUR BAG. I'LL WAIT." },
    { 0, WH_KITTENS | HA, "FORTY-FOUR DRONES. ONE GUY'S WEEKEND." },
    { 0, WH_VOID | HA, "THIS ONE IS A DOCUMENTARY." },
    { 0, WH_KITTENS | HA, "FILMED IN SOMEBODY ELSE'S GARAGE." },
    { 0, WH_ROBOT | HA, "THIS MOVIE IS RECORDING YOU BACK." },
    { 0, WH_ROBOT | HA, "THIS TITLE HAS BEEN NOTED." },
    { 0, WH_VOID | HA, "I HAVE BEEN PARKED HERE SINCE 1962." },
    { 0, WH_ROBOT | HA, "SOMEONE IS AT THE DOOR. IT IS THE DOOR." },
    { 0, WH_VOID | HA, "I KNOW THAT LOOK. IT IS MY LOOK." },
    { 0, WH_KITTENS | HA, "HOPE YA BROUGHT A SANDWICH. THIS ONE'S SLOW." },
    { 0, WH_ROBOT | HA, "SILENCE YOUR PHONES. IT CAN HEAR THEM." },
    { 0, WH_VOID | HA, "FINALLY. ART." },
    { 0, WH_KITTENS | HA, "WHEN THEY GO TO SPACE, THE MONEY'S GONE." },
    { 0, WH_VOID | HA, "GATHER ROUND. IT IS ABOUT A PROGRESS BAR." },
    { 0, WH_ROBOT | HA, "A FAMILY DRAMA. THE FAMILY IS CABLES." },
    { 0, WH_VOID | HA, "I WAS INVITED. I DID NOT GO." },
    { 0, WH_MEATY | HA, "HE'S LIKE A BURRITO!" },
    { 0, WH_ROBOT | HA, "THE CURSE IS NINETY DAYS." },
    { 0, WH_KITTENS | HA, "DON'T CLICK 'ACCEPT.'" },
    { 0, WH_ROBOT | HA, "HOWLING COSTS EXTRA." },
    { 0, WH_SQUACHY, "OH, THIS GUY. I LOVE THIS GUY." },
};
// The film snaps: the dark, the bulb, and back. Then who's still here when the lights come up.
const Beat SNAP_SAY[4][3] = {
    { { 0, WH_VOID, "WHO'S ON PROJECTOR?!" },
      { 0, WH_MEATY, "I WAS NEAR IT. NOT INVOLVED." },
      { 0, WH_SQUACHY, "WE'RE BACK. DID WE MISS THE PLOT?" } },
    { { 0, WH_KITTENS, "THERE GOES THE BULB." },
      { 0, WH_SQUACHY, "HANG ON. I HAVE DUCT TAPE. I ALWAYS HAVE DUCT TAPE." },
      { 0, WH_ROBOT, "REPAIRED. WITH DUCT TAPE. OBVIOUSLY." } },
    { { 0, WH_MEATY, "I LIKE THIS ONE. IT'S BRIGHT." },
      { 0, WH_ROBOT, "THIS IS THE BEST PART SO FAR." },
      { 0, WH_VOID, "BRING BACK THE WHITE ONE." } },
    { { 0, WH_SQUACHY, "OH CRAP. I UNPLUGGED IT TO CHARGE MY PHONE." },
      { 0, WH_KITTENS, "HE'S AT NINE PERCENT, TOO." },
      { 0, WH_SQUACHY, "TEN PERCENT. WORTH IT." } },
};
const Beat OUT_SAY[6] = {
    { 0, WH_VOID, "SAME SEAT TOMORROW. I AM THE SEAT." },
    { 0, WH_VOID, "THEY LEFT. THE POPCORN DID NOT." },
    { 0, WH_VOID, "WORST ONE YET. I'LL BE BACK." },
    { 0, WH_VOID, "SOMEONE LEFT THEIR KEYS. THE KEYS ARE BEEPING." },
    { 0, WH_VOID, "THERE IS A SCENE AFTER THE CREDITS. IT IS ME." },
    { 0, WH_VOID, "FINALLY. I CAN SEE THE SCREEN." },
};
const Beat TOAST_SAY[4] = {
    { 0, WH_VOID, "TOAST, FROM THE VOID. STILL WARM. SOMEHOW." },
    { 0, WH_MEATY, "I ATE THE LOBBY." },
    { 0, WH_KITTENS, "TWELVE BUCKS. FOR TOAST." },
    { 0, WH_SQUACHY, "WHO BRINGS A TOASTER TO A MOVIE. GENIUS." },
};
// A line's time on screen: long enough to read and no longer. The show runs at
// half speed as it comes, so 2100 here is four seconds in the room.
inline uint32_t lineMs(const char* s) { const uint32_t d = (uint32_t)strlen(s) * 30 + 1050; return d < 1500 ? 1500 : d > 2800 ? 2800 : d; }
constexpr uint32_t LINE_GAP = 350;
// The script on a timeline: each beat no earlier than its mark, never on top
// of the last. Returns the line on now (and who), or null.
const Beat* scriptAt(const Script* sc, uint32_t tt, uint32_t until) {
    if (!sc) return nullptr;
    uint32_t t0 = 0;
    for (uint8_t i = 0; i < BEATS && sc->b[i].s; i++) {
        const uint32_t a = sc->b[i].at > t0 ? sc->b[i].at : t0, b = a + lineMs(sc->b[i].s);
        if (b > until) return nullptr;
        if (tt >= a && tt < b) return &sc->b[i];
        t0 = b + LINE_GAP;
    }
    return nullptr;
}
// The row laughs as a good one ends, and on into the gap after it.
uint32_t scriptReact(const Script* sc, uint32_t tt, uint32_t until) {
    if (!sc) return 0; uint32_t t0 = 0;
    for (uint8_t i = 0; i < BEATS && sc->b[i].s; i++) {
        const uint32_t a = sc->b[i].at > t0 ? sc->b[i].at : t0, b = a + lineMs(sc->b[i].s);
        if (b > until) return 0;
        if ((sc->b[i].who & HA) && tt + 500 >= b && tt < b + 500) return b + 500;
        t0 = b + LINE_GAP;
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

// What each promises for next time. None of it airs.
const char* const MV_NEXT[MV_N] = {
    "THE DEPUTY MAYOR IS A PRINTER.|IT IS OFFLINE.",
    "THE HOOD GETS ITS OWN MOVIE.",
    "THE LAWN FILES A COMPLAINT.",
    "THE POLES MEET EACH OTHER'S PARENTS.|THEY ARE ALSO POLES.",
    "THE SHARK OPENS HIS OWN GARAGE.|IT'S A SMALL BUSINESS.",
    "MOM GOES LIVE.|IT GOES GREAT.",
    "THE NOSE THAT KNEW TOO MUCH.",
    "HE GETS HOME.|HE FORGOT TO HIT SAVE.",
    "IT WAS THE WRONG PARTS.",
    "HE CHANGES THE BATTERY.|IT KEEPS CHIRPING.",
    "\"WHO IS THIS\"|\"NO, WHO IS THIS\"",
    "THE BLOB HITS SNOOZE.",
    "NOTHING HAPPENS AGAIN.|BUT AT NIGHT.",
    "THE PLANET'S LAWYER CALLS.",
    "IT REACHES 100.|IT VERIFIES. IT DOES NOT MATCH.",
    "HE BUYS A NEW CABLE.|IT GOES IN THE DRAWER.",
    "",
    "",
    "",
    "",
    "",
    "",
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
const uint16_t MV_BOOM[MV_N] = { 7600, 0, 0, 0, 14500, 13000, 11500, 9000, 6000, 12500, 7000, 14000, 5000, 6500, 11000, 0, 3500, 4200, 0, 0, 5600, 0 };
