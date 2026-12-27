// SquachWatch-CYD: THE MORE YOU KNOW. Part of ui_signal.cpp (included from ui_signal_extras.h).
//
// A public-service spot between the news and the commercials. Somebody turns a
// chair round and is sincere at you, you guess what the thing is (it's B),
// three plain facts off its alert card, a moral, and a sign-off that has never
// once gone the way it was rehearsed.
uint8_t s_knowWho = 0, s_knowEnd = 0, s_knowChair = 0, s_knowMix = 0;
int8_t  s_knowGuest = -1;

// The show runs at half speed as it comes: 1000 here is two seconds in the room.
KnowT knowT() {
    static const uint16_t OFF[5] = { 5000, 5000, 6200, 6000, 5800 };   // each ending's own length
    KnowT k;
    k.quiz  = 2600;
    k.facts = (uint16_t)(k.quiz + 3900);
    k.moral = (uint16_t)(k.facts + 7200);
    k.bump  = (uint16_t)(k.moral + 2900);
    k.end   = (uint16_t)(k.bump + OFF[s_knowEnd]);
    return k;
}
struct KnowSay { const char* open; const char* moral; };
const KnowSay KNOW_SAY[ST_N] = {
    { "OH. HEY.|I WAS JUST|REWINDING.",                        "ASK A GROWN-UP.|THAT'S YOU NOW.|I'M SORRY." },
    { "THEY'RE ON THE|CALLER ID. I'VE|SAID TOO MUCH.",         "I TAPED THIS OVER|A WEDDING.|THEY'LL KNOW WHY." },
    { "IN MY DAY WE HAD|ONE PHONE. IT LIVED|ON THE WALL.",     "WRITE IT DOWN.|ON PAPER.|THEN HIDE THE PAPER." },
    { "HI. I'M DALE.|I'M ON AFTER|THE TEST PATTERN.",          "WHAT WERE WE|TALKING ABOUT?|NO, REALLY." },
    { "A SIGNAL IS LIKE|THE SEA. YOU NEED|RABBIT EARS.",       "THAT'S THE LESSON.|IT CAME WITH|THE CEREAL." },
    { "GOOD NEWS!|SOMETHING IS|WATCHING YOU!",                 "AND THAT'S OKAY!|IT'S NOT OKAY!|BYE!" },
    { "BRING IT IN, TEAM.|TODAY WE WATCH|A FILMSTRIP.",        "GOOD HUSTLE.|ORANGE SLICES|IN THE VAN." },
    { "I CAN SEE YOUR|HOUSE. YOUR VCR|SAYS TWELVE.",           "FROM UP HERE IT|ALL LOOKS SMALL.|EXCEPT THAT." },
    { "I GOT ONE CALL.|I WAS CALLER TEN.|NO TICKETS.",         "THAT'S FOUR HOURS|OF SERVICE.|SIGN HERE." },
    { "THESE GLASSES|CAME FREE WITH|A TANK OF GAS.",           "STAY IN|THE SHADE.|I MEAN IT." },
    { "HI! I MADE THIS|IN SHOP CLASS!|IT'S NOT DONE!",         "THE CARD SAYS|'TURN CARD OVER.'|OKAY!" },
};
const char* const KNOW_WRONG[] = { "A PAGER", "MY NEPHEW", "SOUP", "THE GOOD SCISSORS", "A FAX", "A LAMP", "TWO RACCOONS", "A MIX TAPE" };

void pickKnow() {
    s_knowDev = -1; s_knowTonight = false; s_knowGuest = -1;
    if (!DeviceInfo::kDeviceCount) return;
    // One of tonight's own catches, by its own page: SEEN TONIGHT only when it was.
    for (uint8_t k = 0; k < s_guestN && s_knowDev < 0; k++) {
        const uint8_t g = (uint8_t)((k + s_loop) % s_guestN);
        const DeviceInfo::Device* d = deviceFor(s_guest[g]);
        if (d) { s_knowDev = (int16_t)(d - DeviceInfo::kDevices); s_knowTonight = true; s_knowGuest = (int8_t)g; }
    }
    if (s_knowDev < 0) s_knowDev = (int16_t)(hash32(s_loop * 31u + 3) % DeviceInfo::kDeviceCount);
    const uint32_t n = s_loop / 2;                    // it runs every other loop
    s_knowWho   = (uint8_t)(n % ST_N);
    s_knowEnd   = (uint8_t)(n % 5);
    s_knowChair = (uint8_t)(n % 5);
    s_knowMix   = (uint8_t)n;
}

// Whoever has the chair, feet at (cx, base).
void knowWho(TFT_eSPI& t, int cx, int base, uint32_t now, float sc, bool talking, VP pose) {
    if (s_knowWho == ST_MEATY) { const int k = (int)(sc * K * 1.3f + 0.5f); Pet::drawCameo(t, 6, cx, base, k < 1 ? 1 : k, now, talking, false); castAdd(cx, base, sc * 0.6f); }
    else squachy(t, staffLook(s_knowWho), cx, base, now, sc, talking, pose);
}

// Words centred in a filled box: every label, tag and caption here.
void knowTag(TFT_eSPI& t, int cx, int y, int w, int h, const char* s, uint8_t face, uint16_t c, uint16_t bg) {
    bar(t, cx - w / 2, y, w, h, bg);
    const uint8_t code = sfFit(face, s, w - 6, h * 2 / 3 * 240 / H); ftC(t, cx, y + (h - sfCap(code)) / 2, s, c, code);
}

// ---- the sign-off --------------------------------------------------------------------------------
// The one everybody remembers: a line of chunky blue letters climbing toward
// a gold star, a rainbow burning along under them, straight into the star and
// out of the flash comes the mascot. Ours has never once gone to plan.
#include "know_letters.h"
// Laid out 320 x 214 and fitted to the panel. The camera is a zoom (256 = as
// laid out) about the star, and where on the panel the star is.
struct KnowCam { int z, sx, sy; };
constexpr int KN_X0 = 20, KN_Y0 = 150, KN_SX = 264, KN_SY = 113;
inline int knY(const KnowCam& c, int x, int y) { return c.sy + ((y - KN_SY) * 256 - (x - KN_X0) * 72) * c.z / 65536; }   // everything climbs 72 in 256

// The trail: rows of streaks running back from the star, on fire where they leave it.
void knowTrail(TFT_eSPI& t, const KnowCam& c, uint32_t now) {
    static const uint16_t ROW[15] = { rgb(255, 109, 0), rgb(255, 73, 0), rgb(255, 36, 0), rgb(219, 36, 0), rgb(182, 36, 0), rgb(146, 36, 85), rgb(109, 36, 170), rgb(73, 36, 255),
        rgb(0, 73, 255), rgb(0, 109, 255), rgb(0, 146, 255), rgb(0, 146, 170), rgb(0, 146, 85), rgb(0, 146, 0), rgb(0, 73, 0) };
    static const uint16_t HOT[3] = { rgb(255, 255, 170), rgb(255, 219, 85), rgb(255, 182, 0) };
    const int cell = 4 * c.z / 256 + 1, hgt = 3 * c.z / 256 + 1;
    for (int d = 0; d < KN_SX; d += 4) {
        const int px = c.sx - (d + 4) * c.z / 256; if (px + cell <= 0) break;
        for (int j = 0; j < 15; j++) {
            const int py = knY(c, KN_SX - d, KN_Y0 + 3 + j * 3); if (py >= H - STRIP_H) break;
            const uint32_t h = hash32((uint32_t)((d - (int)(now / 11) + j * 37) >> 4) * 131u + j);
            int k = j + (int)(h % 3) - 1; if (k < 0) k = 0; if (k > 14) k = 14;
            t.fillRect(px, py, cell, hgt, (int)((h >> 8) % 100) < 132 - d - abs(j - 7) * 2 ? HOT[(h >> 16) % 3] : ROW[k]);
        }
    }
}
// The letters, a column of ink at a time, so they lean, climb and grow as one
// solid thing: their sides first, going back to the right, then the faces.
// fall lifts the two that are still landing.
void knowLetters(TFT_eSPI& t, const KnowCam& c, int fall, bool lit) {
    static const uint8_t SEQ[17] = { 0, 1, 2, 99, 3, 4, 5, 2, 99, 6, 4, 7, 99, 8, 9, 4, 10 };
    const uint16_t side = lit ? rgb(73, 0, 85) : rgb(36, 0, 0), top = lit ? rgb(182, 146, 255) : rgb(36, 36, 85), face = lit ? rgb(36, 109, 255) : rgb(36, 36, 85), lip = lit ? rgb(182, 255, 255) : rgb(73, 73, 85);
    for (int pass = 0; pass < 2; pass++) {
        int32_t x = KN_X0 << 16, k = 41200;                          // k: how wide this column is; its height goes with it
        for (int i = 0; i < 17; i++) {
            const int w = SEQ[i] == 99 ? 0 : KNOW_WD[SEQ[i]]; const uint8_t* q = w ? KNOW_COLS + KNOW_AT[SEQ[i]] : nullptr;
            const int up = i == 13 || i == 16 ? fall * c.z / 256 : 0;
            for (int n = w + (w ? 3 : 9); n; n--, x += k, k += k / 522) {
                if (!w || n <= 3) continue;
                const int v = (int)(((k >> 8) * 448 >> 8) * c.z >> 8);          // v: one letter-pixel's height, in 256ths
                const int px = c.sx + (int)(((x >> 8) - KN_SX * 256) * c.z / 65536), pw = (int)((k >> 8) * c.z / 65536) + 1;
                const int base = c.sy + (int)(((KN_Y0 - KN_SY) * 256 - ((x >> 8) - KN_X0 * 256) * 72 / 256) * c.z / 65536) - up, mid = base - v * 14 / 256;
                for (int r = *q++; r; r--, q += 2) {
                    const int y0 = base + (q[0] - KNOW_CAP) * v / 256, y1 = y0 + q[1] * v / 256;
                    if (px >= W || px + pw + v / 32 < 0 || y1 < 0) continue;
                    if (!pass) { for (int e = 2; e; e--) t.fillRect(px + e * v / 100, y0 - e * v / 180, pw + v / 100, y1 - y0, side); continue; }
                    t.fillRect(px, y0, pw, y1 - y0, face);
                    if (y0 < mid) t.fillRect(px, y0, pw, std::min(y1, mid) - y0, top);
                    t.fillRect(px, y1 - v / 280 - 1, pw, v / 280 + 1, lip);
                }
            }
        }
    }
}
void knowStar(TFT_eSPI& t, const KnowCam& c, uint32_t now, bool lit) {
    const int r = 36 * c.z / 256;
    if (lit) for (int i = 0; i < 24; i++) { const float a = i * 0.2618f + now * 0.0002f, L = r * (i & 1 ? 1.15f : 1.45f); t.drawLine(c.sx, c.sy, c.sx + (int)(cosf(a) * L), c.sy + (int)(sinf(a) * L), rgb(182, 109, 0)); }
    for (int e = 3; e; e--) star5(t, c.sx + e * r / 18, c.sy + e * r / 26, r, lit ? rgb(182, 146, 0) : rgb(73, 73, 0));
    star5(t, c.sx, c.sy, r, lit ? rgb(255, 219, 85) : rgb(109, 109, 85));
    if (lit) { star5(t, c.sx, c.sy, r * 3 / 4, rgb(255, 255, 170)); t.fillCircle(c.sx, c.sy, r * 3 / 10, C_WHITE); }
}
void knowSignOff(TFT_eSPI& t, uint32_t now, uint32_t e) {
    //  0 as rehearsed   1 can't stop   2 somebody picks up the phone   3 still loading   4 he misses his cue
    static const uint16_t HOLD[5] = { 1600, 1600, 2700, 2700, 1600 };       // until the push
    static const char* const SAY[5] = { "HOPE YOU|TAPED THAT.", "DON'T SIT|SO CLOSE|TO THE TV.", "TELL MOM|TO HANG UP.", "ONLY TOOK|TWO HOURS.", "SORRY. I WAS|PRINTING|DIRECTIONS." };
    const int BH = H - STRIP_H, cx = W / 2, cy = BH / 2; const uint8_t end = s_knowEnd;
    const uint32_t hold = HOLD[end], bang = hold + 600;
    if (e < bang) {
        const int fz = std::min(W * 256 / 320, BH * 256 / 214), p = e < hold ? 0 : (int)(e - hold) * 256 / 600, q = p * p / 256;
        const int hx = cx + (KN_SX - 160) * fz / 256, hy = cy + (KN_SY - 107) * fz / 256;
        KnowCam c = { fz + (int)(e / 160) + 7 * fz * (q * p / 256) / 256, hx + (cx - hx) * p / 256, hy + (cy - hy) * p / 256 };
        const bool dead = end == 2 && e > 800 && e < 2100;                   // the line drops, and everything with it
        const int fall = end != 3 || e > 2100 ? 0 : e < 1900 ? 400 : (2100 - (int)e);
        t.fillRect(0, 0, W, BH, C_BLACK);
        for (int i = 0; i < 40; i++) { const uint32_t h = hash32(i * 7919u + 3); if ((now / 350 + i) % 7) t.fillRect(h % W, (h >> 12) % BH, 1 + i % 8 / 7, 1, i % 3 ? rgb(146, 146, 170) : C_WHITE); }
        if (!dead) knowTrail(t, c, now);
        knowLetters(t, c, fall, !dead); knowStar(t, c, now, !dead);
        if (dead || (fall && e > 900)) { const int x = dead ? W - SX(50) : SX(44); knowWho(t, x, BH - SY(2), now, 0.95f, true, VP::NONE); const int was = s_bubbleTop; s_bubbleTop = BH / 2; bubble(t, dead ? "WHO PICKED UP|THE PHONE?" : "IT'S STILL|LOADING.", { x, BH - SY(2), 0.95f }, 0); s_bubbleTop = was; }
        return;
    }
    const uint32_t f = e - bang; Spk w = { cx, BH - SY(16), tiny() ? 1.5f : 1.75f };
    if (end == 1) {                                 // through the star and into the back of your screen
        t.fillRect(0, 0, W, BH, rgb(0, 0, 85));
        for (uint32_t i = 0; i < 9; i++) { int x = cx, y = cy; for (uint32_t k = 0; k < 4; k++) { const uint32_t h = hash32(i * 31u + k), g = hash32(i); const int nx = x + ((i & 1 ? 1 : -1) * (int)(6 + g % 40) + (int)(h % 24) - 12) * W / 320, ny = y + ((i & 2 ? 1 : -1) * (int)(g / 40 % 34) + (int)(h / 24 % 24) - 12) * H / 240; t.drawLine(x, y, nx, ny, C_WHITE); t.drawLine(x + 1, y, nx + 1, ny, rgb(146, 182, 255)); x = nx; y = ny; } }
        w.cx = W * 7 / 10; w.baseY = BH + SY(8) + (int)((1 - out3(prog(f, 500, 750))) * SY(100));
    } else {
        rays(t, cx, cy, rgb(36, 0, 85), rgb(109, 0, 170), now * 0.00012f);
        if (end == 4) w.cx = -SX(40) + (int)((cx + SX(40)) * prog(f, 900, 1500));
    }
    knowWho(t, w.cx, w.baseY, now, w.sc, f > 800, end == 0 && f > 1200 ? VP::CHEER : VP::NONE);
    if (end != 1) bigC(t, F_SHOUT, cx, BH - SY(30), "SQUACHWATCH", W - SX(40), SY(24), C_WHITE, C_INK, rgb(109, 0, 170), 2);
    if (f > (end == 4 ? 1500u : 800u)) bubble(t, SAY[end], w, 0);
    if (f < 160) t.fillRect(0, 0, W, BH, C_WHITE);                           // the flash
}

// ---- the chair -----------------------------------------------------------------------------------
// The wall, a pool of light, and somebody on a chair turned round. The chair has its own season.
//  0 fine   1 creaking   2 goes, in the middle of the moral   3 there is no chair   4 it's back, with tape
void knowPlank(TFT_eSPI& t, int x, int y, int w, int h) { bar(t, x - 1, y - 1, w + 2, h + 2, rgb(109, 73, 0)); bar(t, x, y, w, h, rgb(219, 146, 73)); }
void knowChair(TFT_eSPI& t, int cx, int BH, int u, uint32_t e, bool gone) {   // u: a sixteenth of how far across it is
    const int hw = 8 * u, top = BH - 11 * u;
    if (s_knowChair == 3) { knowPlank(t, cx - 9 * u, top, 18 * u, 11 * u); knowTag(t, cx, top + 3 * u, 13 * u, 5 * u, "CHAIR", F_SHOUT, C_INK, C_WHITE); return; }
    if (gone) {                                     // the pieces, on their way
        const int a = (int)(e / 4);
        for (int i = 0; i < 5; i++) knowPlank(t, cx + (i - 2) * (5 * u + a * u / 16), top + ((i & 1) ? -1 : -2) * a * u / 26 + a * a * u / 1100, (i & 1) ? 2 * u : 4 * u, (i & 1) ? 6 * u : 2 * u);
        return;
    }
    const int lean = s_knowChair == 1 && ((e / 260) & 1) ? u / 2 : 0;
    knowPlank(t, cx - hw, top, 2 * u, 11 * u); knowPlank(t, cx + hw - 2 * u, top + lean, 2 * u, 11 * u);
    for (int i = 0; i < 3; i++) {
        const int y = top + u + i * 7 * u / 2 + (i == 1 ? lean : 0); knowPlank(t, cx - hw, y, 2 * hw, 2 * u);
        if (s_knowChair == 4) bar(t, cx - hw + (2 + i * 4) * u, y - 2, 2 * u, 2 * u + 4, rgb(182, 182, 170));
    }
}
void knowSit(TFT_eSPI& t, uint32_t now, uint32_t e, bool moral) {
    const int BH = H - STRIP_H, cx = W * (H > W ? 50 : 38) / 100, r = BH * 46 / 100;
    t.fillRect(0, 0, W, BH, rgb(36, 0, 85)); t.fillCircle(cx, BH - r * 3 / 5, r, rgb(109, 0, 170)); t.fillRect(0, BH - SY(12), W, SY(12), rgb(0, 0, 85));
    const float sc = tiny() ? 1.7f : 2.0f; const int u = tiny() ? 2 : 4 * H / 240;
    const bool drop = moral && s_knowChair == 2 && e > 1100, ball = s_knowWho == ST_MEATY;   // a meatball does not sit behind a chair back: he goes on top
    const int base = (ball ? BH - 11 * u : BH + SY(24)) + (drop ? (int)(prog(e, 1100, 1300) * SY(52)) : 0);
    knowWho(t, cx, base, now, sc, true, drop ? VP::STRAIN : VP::NONE);
    knowChair(t, cx, BH, u, drop ? e - 1100 : e, drop);
    if (!moral && !tiny() && H <= W) knowTag(t, W - SX(56), BH - SY(40), SX(100), SY(22), STAFF[s_knowWho].name, F_SHOUT, C_INK, STAFF[s_knowWho].c);
    if (e > 150) bubble(t, drop ? "I'M FINE.|THAT WAS|A PROP." : moral ? KNOW_SAY[s_knowWho].moral : KNOW_SAY[s_knowWho].open, { cx, base, ball ? 1.1f : sc }, 0);
}

// ---- guess first ---------------------------------------------------------------------------------
void knowIcon(TFT_eSPI& t, const DeviceInfo::Device& d, int cx, int cy, int r) {   // a gadget is drawn wider than its radius says
    iconFor(t, d.type, d.title, cx, cy, d.type != DetectionType::HACKER ? r : Theme::gadgetOf(d.title) == 1 ? r * 3 / 4 : r * 9 / 10);
}
void knowQuiz(TFT_eSPI& t, uint32_t e, const DeviceInfo::Device& d) {
    const int BH = H - STRIP_H, hh = SY(40); const bool tall = H > W, told = e > 2300;
    t.fillRect(0, 0, W, BH, rgb(73, 0, 85)); t.fillRect(0, 0, W, hh, C_PINK);
    bigC(t, F_SHOUT, W / 2, SY(8), "WHAT IS THIS?", W - SX(30), SY(24), C_WHITE, C_INK, rgb(109, 0, 85), 2);
    if (!told) t.fillRect(0, hh, W - (int)(W * e / 2300), SY(5), C_YEL);
    const int ir = tall ? SY(26) : std::min(SX(56), (BH - hh) * 2 / 5), ix = tall ? W / 2 : W * 24 / 100, iy = tall ? hh + SY(40) : hh + (BH - hh) / 2;
    t.fillCircle(ix, iy, ir * 5 / 4, rgb(36, 0, 85)); knowIcon(t, d, ix, iy, ir);
    const int x = tall ? SX(12) : W * 48 / 100, w = W - x - SX(10), y0 = tall ? iy + ir + SY(12) : hh + SY(14), rh = (BH - y0 - SY(30)) / 3, bh = rh - SY(6);
    for (int i = 0; i < 3; i++) {
        const bool right = i == 1; const int y = y0 + i * rh; if (e < 150u + i * 120u) break;
        bar(t, x, y, w, bh, !told ? rgb(36, 0, 85) : right ? rgb(0, 182, 85) : rgb(36, 0, 0));
        const char L[2] = { (char)('A' + i), 0 }; knowTag(t, x + bh / 2, y, bh, bh, L, F_SHOUT, C_INK, !told ? C_CYAN : right ? C_YEL : rgb(73, 36, 85));
        fitWords(t, F_NEWS, SY(20), right ? d.title : KNOW_WRONG[(s_knowMix * 3 + i / 2) % 8], x + bh + SX(6), y + 1, w - bh - SX(10), bh - 2, told && !right ? rgb(146, 109, 170) : C_WHITE);
    }
    if (told) knowTag(t, tall ? W / 2 : x + w / 2, BH - SY(28), w, SY(26), "IT'S B. IT'S ALWAYS B.", F_NEWS, C_YEL, rgb(73, 0, 85));
}

// ---- three facts ---------------------------------------------------------------------------------
// One at a time, as big as they go: the same three lines as its alert card.
void knowFact(TFT_eSPI& t, uint32_t now, uint32_t e, const DeviceInfo::Device& d) {
    static const char* const LBL[3] = { "WHAT IT IS", "HOW WE KNOW", "WHAT TO DO" };
    static const uint16_t BG[3] = { rgb(0, 73, 85), rgb(109, 0, 85), rgb(73, 0, 170) }, HI_C[3] = { C_CYAN, rgb(255, 146, 255), C_YEL };
    const int BH = H - STRIP_H, i = std::min((int)(e / 2400), 2), f = (int)e - i * 2400; const bool tall = H > W;
    const int in = f < 160 ? W * f / 160 : W; t.fillRect(0, 0, in, BH, BG[i]);   // each one wipes in over the last
    if (in < W) { t.fillRect(in, 0, W - in, BH, i ? BG[i - 1] : C_INK); return; }
    const auto cl = DetectionInfo::cardLines(d);
    char up[96]; snprintf(up, sizeof up, "%s", i == 0 ? cl.head : i == 1 ? cl.why : cl.tip); for (char* q = up; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
    const int pw = tall ? W : W * 34 / 100, ph = tall ? BH * 32 / 100 : BH, icx = pw / 2, icy = ph / 2, ir = std::min(pw, ph) * 36 / 100;
    if (i == 1) for (int r = (int)(now / 14 % 46); r < W; r += 46) for (int z = 0; z < 3; z++) t.drawCircle(icx, icy, ir + r + z, rgb(182, 0, 170));   // it talks, we listen
    if (i == 2) knowWho(t, icx, ph, now, tall ? 1.0f : 1.7f, false, VP::POINT);
    else { t.fillCircle(icx, icy, ir * 5 / 4, C_INK); knowIcon(t, d, icx, icy, ir); }
    const int x = tall ? SX(12) : pw + SX(4), y = tall ? ph + SY(10) : SY(14), w = W - x - SX(12), lh = SY(30), fy = BH - SY(38);
    knowTag(t, x + SX(70), y, SX(140), lh, LBL[i], F_SHOUT, C_INK, HI_C[i]);
    fitWords(t, F_NEWS, SY(34), up, x, y + lh + SY(6), w, fy - y - lh - SY(10), C_WHITE);
    char b[40] = "IT TALKS. WE LISTEN.";
    if (i == 0) {
        const unsigned n = s_knowGuest >= 0 && s_knowGuest < s_guestN ? s_guest[s_knowGuest].hits : 0;
        snprintf(b, sizeof b, n ? "SEEN TONIGHT: %u" : "NONE TONIGHT. SO FAR.", n);
    }
    if (i < 2) knowTag(t, x + w / 2, fy, w, SY(24), b, F_NEWS, HI_C[i], C_INK);
    t.fillRect(0, BH - SY(5), (int)(W * e / 7200), SY(5), HI_C[i]);
}

void segKnow(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const KnowT k = knowT();
    const DeviceInfo::Device* d = s_knowDev >= 0 ? &DeviceInfo::kDevices[s_knowDev] : nullptr;
    if (segT >= k.bump)                       knowSignOff(t, now, segT - k.bump);
    else if (segT < k.quiz || !d)             knowSit(t, now, segT, false);
    else if (segT < k.facts)                  knowQuiz(t, segT - k.quiz, *d);
    else if (segT < k.moral)                  knowFact(t, now, segT - k.facts, *d);
    else                                      knowSit(t, now, segT - k.moral, true);
    strip(t, eng, now, "LEARN", "# THE MORE YOU KNOW  # TAP INFO ON ANY ALERT FOR MORE  ", C_CYAN);
}
