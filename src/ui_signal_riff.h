// ---- MOVIE NIGHT: THE BACK ROW ---------------------------------------------------------------
// Included by ui_signal.cpp, after ui_signal_extras.h.
//
// A little cinema: red curtains, a screen, and the front row in silhouette --
// C1iPPY, T0@$TY, Squachy dead centre, M3@TY and the Alley Cat -- heckling a
// movie made of tonight's catches. A tracker gets a man followed home by a
// tag, a camera a watcher on a pole, a drone a farmhouse under blinking
// lights, a hacker's gadget a dolphin with an attitude, and anything else
// the 50-foot network. Before some features, a public service short in
// black and white, with a pop quiz.
//
// Pets not yet earned still take their seat: everyone is a shadow here.

namespace {
// ---- the room ----------------------------------------------------------------------------------
int riffFloor()  { return H - STRIP_H; }                          // the row sits on the strip
int scrX()       { return SX(22); }
int scrW()       { return W - 2 * SX(22); }
int scrY()       { return SY(10); }
int scrB()       { return riffFloor() - SY(4); }                  // the screen runs on down behind the heads
int stageB()     { return riffFloor() - SY(72); }                 // where a movie's ground starts, above the heads
constexpr uint8_t SEAT_N = 5;
enum Who : uint8_t { WH_SQUACHY, WH_CLIPPY, WH_TOASTER, WH_MEATY, WH_ALLEY };
const uint8_t SEAT_WHO[SEAT_N] = { WH_CLIPPY, WH_TOASTER, WH_SQUACHY, WH_MEATY, WH_ALLEY };
const uint16_t SEAT_X[SEAT_N]  = { 62, 110, 160, 212, 262 };      // in 320ths
const uint8_t WHO_PET[5]       = { 0, (uint8_t)Squachy::PetId::CLIPPY, (uint8_t)Squachy::PetId::TOASTER, (uint8_t)Squachy::PetId::MEATY, (uint8_t)Squachy::PetId::ALLEY_CAT };


void curtains(TFT_eSPI& t, uint32_t now) {
    t.fillRect(0, 0, W, riffFloor(), rgb(7, 4, 10));
    const int fw = scrX(), sway = (int)(sinf(now / 1800.0f) * 2);
    for (int i = 0; i < fw; i += 4) {
        const float k = (sinf((i + sway) / 3.2f) + 1) / 2;
        const uint16_t c = rgb((uint8_t)(90 + k * 70), (uint8_t)(8 + k * 10), (uint8_t)(20 + k * 14));
        t.fillRect(i, 0, 4, riffFloor(), c); t.fillRect(W - i - 4, 0, 4, riffFloor(), c);
    }
    // the valance, and its tassels
    for (int i = 0; i < W; i += 4) { const float k = (sinf(i / 3.2f) + 1) / 2; t.fillRect(i, 0, 4, SY(9), rgb((uint8_t)(110 + k * 60), (uint8_t)(10 + k * 10), (uint8_t)(24 + k * 10))); }
    for (int i = 0; i < W; i += SX(16)) t.fillCircle(i + SX(8), SY(9), SY(3) + 1, rgb(122, 10, 28));
    t.drawRect(scrX() - 2, scrY() - 1, scrW() + 4, scrB() - scrY() + 2, rgb(27, 20, 32));
}
// The film itself: dust, a scratch now and then.
void filmDust(TFT_eSPI& t, uint32_t now) {
    const uint32_t f = now / 90;
    for (int i = 0; i < 4; i++) if (unit(f * 7 + i) > 0.55f) t.drawPixel(scrX() + (int)(unit(f * 13 + i) * scrW()), scrY() + (int)(unit(f * 17 + i) * (scrB() - scrY())), rgb(220, 220, 210));
    if (unit(f / 3) > 0.8f) t.drawFastVLine(scrX() + (int)(unit(f / 3 + 99) * scrW()), scrY(), scrB() - scrY(), rgb(150, 146, 140));
}
void skyBand(TFT_eSPI& t, int y0, int y1, uint16_t top, uint16_t bot) {
    for (int y = y0; y < y1; y++) t.drawFastHLine(scrX(), y, scrW(), mix565(top, bot, (float)(y - y0) / (float)(y1 - y0)));
}
void starsIn(TFT_eSPI& t, int n, uint32_t now) {
    for (int i = 0; i < n; i++) {
        const int x = scrX() + (int)(unit(i * 21 + 5) * scrW()), y = scrY() + (int)(unit(i * 53 + 9) * (stageB() - scrY()) * 0.6f);
        t.drawPixel(x, y, unit(i + now / 400) > 0.15f ? C_WHITE : rgb(80, 80, 100));
    }
}
void skyline(TFT_eSPI& t, int base, uint16_t c, bool lit, uint32_t now) {
    for (int i = 0; i < 12; i++) {
        const int bw = SX(14) + (int)(unit(i * 3 + 1) * SX(14)), bh = SY(14) + (int)(unit(i * 5 + 2) * SY(34));
        const int x = scrX() + i * scrW() / 12;
        t.fillRect(x, base - bh, bw, bh, c);
        if (lit) for (int w = 0; w < 3; w++) if (unit(i * 11 + w + now / 3000) > 0.5f) t.fillRect(x + SX(3) + w * SX(4), base - bh + SY(4) + (w & 1) * SY(6), 2, 2, C_YEL);
    }
}
// An arc of dots: the radio's rings, a camera's cone edge.
void dotArc(TFT_eSPI& t, int cx, int cy, int r, float a0, float a1, uint16_t c) {
    for (float a = a0; a <= a1; a += 0.09f) t.drawPixel(cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), c);
}

// ---- tonight's features ------------------------------------------------------------------------
enum Feat : uint8_t { FT_WIFI, FT_TRACKER, FT_DRONE, FT_CAMERA, FT_HACKER, FT_N };
struct Feature { uint8_t kind; int8_t guest; };
Feature riffFeature() {
    if (s_guestN) {
        const uint8_t g = (uint8_t)(s_loop % s_guestN); const DetectionType ty = s_guest[g].type;
        const uint8_t k = isTracker(ty) ? FT_TRACKER : isCamera(ty) ? FT_CAMERA : ty == DetectionType::DRONE ? FT_DRONE : isHacker(ty) ? FT_HACKER : FT_WIFI;
        return { k, (int8_t)g };
    }
    return { FT_WIFI, -1 };
}
constexpr uint8_t TITLE_N = 6;
const char* const TITLES[FT_N][TITLE_N] = {
    { "ATTACK OF THE|50-FOOT %N",   "%N|MUST DIE",               "THE NETWORK|THAT ATE CH %C",  "IT CAME FROM|CHANNEL %C",       "INVASION OF THE|SIGNAL SNATCHERS", "NIGHT OF THE|LIVING HOTSPOT" },
    { "IT FOLLOWED|ME HOME",        "I KNOW WHAT|YOU TAGGED",    "THE TAG|RETURNS",             "DON'T LOOK IN|YOUR BACKPACK",   "THE THING|IN MY POCKET",           "28 BLOCKS|LATER" },
    { "NIGHT OF THE|LIVING DRONES", "THE HUM",                   "BEWARE THE|BLINKING SKY",     "THEY CAME FROM|THE CUL-DE-SAC", "CLOSE ENCOUNTERS|OF THE FAA KIND", "PROPELLER|HEADS" },
    { "THE WATCHER|ON THE POLE",    "THEY READ|YOUR PLATES",     "POLE POSITION",               "REAR WINDOW,|FRONT BUMPER",     "THE EYE THAT|NEVER BLINKS",       "DIAL M FOR|METADATA" },
    { "REVENGE OF|THE DOLPHIN",     "THE CREATURE|FROM PORT 23", "SEVEN SAMURAI,|ONE FLIPPER",  "ATTACK OF THE|KILLER DEAUTHS",  "20,000 PACKETS|UNDER THE SEA",    "THE BADGE|FROM BEYOND" },
};
const char* const NOGUEST_WIFI = "THE NETWORK|THAT ATE CH %C";

// ---- the movies (each in the screen, its ground running on down behind the row) ----------------
// Each may hand back a label for the screen: its spot and words.
struct MovieLabel { const char* s; int x, y; };
MovieLabel mRouter(TFT_eSPI& t, uint32_t tt, const char* name) {
    const int gy = stageB();
    skyBand(t, scrY(), gy, rgb(26, 15, 58), rgb(90, 42, 106)); starsIn(t, 30, tt);
    t.fillCircle(scrX() + SX(40), scrY() + SY(26), SY(10), rgb(246, 233, 184));
    skyline(t, gy, rgb(22, 13, 34), true, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(106, 84, 120));
    const uint32_t step = tt / 1300; const float ph = (tt % 1300) / 1300.0f;
    const int hop = (int)(sinf(ph * 3.14159f) * SY(10));
    const int cx = scrX() + scrW() * 62 / 100 - (int)(step < 8 ? step : 8) * SX(4), by = gy - SY(4) - hop;
    for (int i = -1; i <= 1; i++) {   // the three antennas
        const int ax = cx + i * SX(30), tx = ax + i * SX(8), ty = by - SY(74);
        for (int d = -1; d <= 1; d++) t.drawLine(ax + d, by - SY(34), tx + d, ty, rgb(43, 43, 52));
        t.fillCircle(tx, ty, SY(3), rgb(43, 43, 52));
    }
    t.fillRect(cx - SX(48), by - SY(36), SX(96), SY(30), rgb(59, 59, 72)); t.fillRect(cx - SX(48), by - SY(36), SX(96), SY(4), rgb(90, 90, 108));
    t.fillRect(cx - SX(44), by - SY(6), SX(10), SY(6), C_BLACK); t.fillRect(cx + SX(34), by - SY(6), SX(10), SY(6), C_BLACK);
    for (int i = 0; i < 6; i++) t.fillRect(cx - SX(38) + i * SX(12), by - SY(16), SX(5), SY(3), ((tt / 160) + i) % 3 ? C_GRN : rgb(26, 74, 36));
    for (int i = 0; i < 3; i++) { const int rr = (int)((tt / 25 + i * 18) % 54) + 8; dotArc(t, cx, by - SY(80), rr * H / 240, 3.6f, 5.8f, rgb(120, 220, 255)); }
    // a tiny helicopter, for scale
    const int hx = scrX() + (int)((tt / 18) % (scrW() + 40)) - 20, hy = scrY() + SY(30) + (int)(sinf(tt / 500.0f) * 4);
    t.fillRect(hx, hy, SX(12), SY(5), rgb(34, 34, 34)); t.fillRect(hx - SX(6), hy - 2, SX(24), 1, (tt / 60) & 1 ? rgb(153, 153, 153) : rgb(68, 68, 68));
    return { name, cx, by - SY(30) };
}
MovieLabel mTag(TFT_eSPI& t, uint32_t tt) {
    const int gy = stageB() + SY(2);
    skyBand(t, scrY(), gy, rgb(255, 154, 90), rgb(58, 26, 74)); skyline(t, gy, rgb(42, 20, 48), false, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(122, 100, 112)); t.fillRect(scrX(), gy, scrW(), 2, rgb(154, 132, 146));
    for (int i = 0; i < 4; i++) { const int lx = scrX() + SX(30) + i * SX(70); t.fillRect(lx, gy - SY(48), SX(3), SY(48), rgb(26, 16, 24)); t.fillCircle(lx + 1, gy - SY(49), SY(4), rgb(255, 232, 160)); }
    const float ph = (tt % 9000) / 9000.0f; const int wx = scrX() + SX(40) + (int)(ph * (scrW() - SX(60)));
    const bool look = ph > 0.55f && ph < 0.7f;
    squachy(t, wear(O_PARKA), wx, gy + SY(2), tt, 0.9f, false, look ? VP::LOOK_AROUND : VP::NONE);
    const int tx = wx - SX(44) + (int)(sinf(tt / 300.0f) * 2), ty = gy - SY(12) - (int)(fabsf(sinf(tt / 260.0f)) * SY(6));
    t.fillCircle(tx, ty, SY(9), rgb(244, 244, 246)); t.fillCircle(tx, ty, SY(4), rgb(200, 200, 208));
    return { look ? "?!" : nullptr, wx, gy - (int)(62 * 0.9f * K) };
}
MovieLabel mDrones(TFT_eSPI& t, uint32_t tt) {
    const int gy = stageB() + SY(4);
    skyBand(t, scrY(), gy, rgb(5, 8, 24), rgb(26, 42, 74)); starsIn(t, 50, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(42, 90, 52));
    const int fx = scrX() + SX(40);
    t.fillRect(fx, gy - SY(20), SX(36), SY(20), rgb(18, 12, 8)); t.fillTriangle(fx - 2, gy - SY(20), fx + SX(38), gy - SY(20), fx + SX(18), gy - SY(34), rgb(18, 12, 8));
    t.fillRect(fx + SX(12), gy - SY(14), SX(6), SY(6), (tt / 900) & 1 ? C_YEL : rgb(90, 74, 16));
    for (int i = 0; i < 6; i++) {
        const float a = tt / 2400.0f + i * 1.0472f;
        const int cx = scrX() + scrW() * 6 / 10 + (int)(cosf(a) * SX(60)), cy = scrY() + SY(44) + (int)(sinf(a * 2) * SY(14));
        t.fillRect(cx - SX(11), cy, SX(22), SY(3), rgb(150, 150, 162)); t.fillRect(cx - SX(3), cy - SY(3), SX(6), SY(7), rgb(120, 120, 132));
        t.drawFastHLine(cx - SX(15), cy - SY(2), SX(8), rgb(200, 200, 210)); t.drawFastHLine(cx + SX(7), cy - SY(2), SX(8), rgb(200, 200, 210));
        const bool on = ((tt / 200) + i) & 1;
        t.fillRect(cx - SX(12), cy - 1, SX(3), SY(3), on ? C_RED : rgb(64, 0, 0)); t.fillRect(cx + SX(10), cy - 1, SX(3), SY(3), on ? rgb(48, 0, 0) : C_GRN);
    }
    return { nullptr, 0, 0 };
}
MovieLabel mPole(TFT_eSPI& t, uint32_t tt) {
    const int gy = stageB() + SY(4);
    skyBand(t, scrY(), gy, rgb(10, 10, 30), rgb(32, 32, 64)); starsIn(t, 20, tt);
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(74, 74, 90));
    for (int i = -SX(30); i < scrW(); i += SX(30)) t.fillRect(scrX() + i + (int)((tt / 20) % SX(30)), gy + SY(14), SX(14), 2, rgb(216, 192, 96));
    const int px = scrX() + SX(70), top = scrY() + SY(30);
    t.fillRect(px, top, SX(4), gy - top, rgb(42, 42, 48)); t.fillRect(px - SX(10), top, SX(24), SY(4), rgb(42, 42, 48));
    // the head swings; its cone sweeps the road
    const float ang = sinf(tt / 1400.0f) * 0.5f + 0.45f, ca = cosf(ang), sa = sinf(ang);
    const int hx = px + SX(14), hy = top + SY(6), L = SX(150), wd = SY(26);
    const int ex = hx + (int)(ca * L), ey = hy + (int)(sa * L);
    t.fillTriangle(hx, hy, ex - (int)(sa * wd), ey + (int)(ca * wd), ex + (int)(sa * wd), ey - (int)(ca * wd), rgb(70, 24, 34));
    t.fillRect(hx - SX(6), hy - SY(5), SX(16), SY(10), rgb(58, 58, 68)); t.fillRect(hx + SX(8), hy - 2, SX(3), SY(4), (tt / 500) & 1 ? C_RED : rgb(96, 0, 0));
    const int cx = scrX() + scrW() - (int)((tt / 9) % (scrW() + SX(70)));
    t.fillRect(cx, gy - SY(2), SX(46), SY(12), rgb(90, 106, 168)); t.fillRect(cx + SX(8), gy - SY(10), SX(26), SY(9), rgb(74, 90, 152));
    t.fillCircle(cx + SX(10), gy + SY(10), SY(4), C_BLACK); t.fillCircle(cx + SX(36), gy + SY(10), SY(4), C_BLACK);
    const bool snap = (tt % 3000) < 160;
    if (snap) t.fillRect(scrX(), scrY(), scrW(), gy - scrY(), rgb(200, 200, 210));
    return { snap ? "CLICK" : nullptr, px + SX(20), top + SY(16) };
}
MovieLabel mDolphin(TFT_eSPI& t, uint32_t tt) {
    const int sea = stageB() - SY(4);
    skyBand(t, scrY(), sea, rgb(94, 200, 255), rgb(200, 240, 255)); t.fillCircle(scrX() + scrW() - SX(40), scrY() + SY(24), SY(12), rgb(255, 242, 160));
    t.fillRect(scrX(), sea, scrW(), scrB() - sea, rgb(26, 106, 176));
    for (int i = 0; i < scrW(); i += SX(12)) t.fillRect(scrX() + i + (int)((tt / 40) % SX(12)), sea + SY(6) + ((i / SX(12)) & 1) * SY(8), SX(6), 2, rgb(138, 208, 255));
    const float ph = (tt % 3200) / 3200.0f;
    if (ph < 0.95f) {
        const int jx = scrX() + SX(60) + (int)(ph * SX(160)), jy = sea - (int)(sinf(ph * 3.14159f) * SY(70));
        const int dir = ph < 0.5f ? -1 : 1;   // nose up, then down
        t.fillEllipse(jx, jy, SX(18), SY(8), rgb(255, 138, 42));
        t.fillTriangle(jx - SX(14), jy, jx - SX(26), jy - SY(8) - dir * SY(3), jx - SX(24), jy + SY(8) - dir * SY(3), rgb(255, 138, 42));
        t.fillTriangle(jx, jy - SY(7), jx + SX(6), jy - SY(15), jx + SX(8), jy - SY(6), rgb(255, 138, 42));
        t.fillRect(jx - SX(4), jy - 1, SX(12), SY(5), rgb(246, 246, 246)); t.fillRect(jx + SX(10), jy - SY(3), 2, 2, C_BLACK);
    }
    t.fillRect(scrX() + SX(20), sea - 2, SX(40), SY(4), rgb(232, 210, 138));
    t.fillTriangle(scrX() + SX(30), sea - SY(40), scrX() + SX(50), sea - SY(30), scrX() + SX(10), sea - SY(30), C_PINK);
    t.fillRect(scrX() + SX(29), sea - SY(30), 2, SY(28), rgb(238, 238, 238));
    return { nullptr, 0, 0 };
}

// ---- the row ------------------------------------------------------------------------------------
// Squachy as a shadow: drawn, then every pixel he changed goes black, with a
// thin rim where he meets the screen's light. Without the 8-bit frame (the
// 3.5in CYD's half buffer) he is drawn as himself.
// The outside of his shape, worked out a few times a second and kept while
// the row is on screen (about a kilobyte); riffRelease() lets it go.
static uint8_t* s_silOut = nullptr;
static int s_silW = 0, s_silH = 0, s_silDX = 0, s_silDY = 0;
static uint32_t s_silAt = 0;
void riffRelease() { free(s_silOut); s_silOut = nullptr; s_silW = s_silH = 0; }

void squachyShadow(TFT_eSPI& t, int cx, int baseY, uint32_t now, float sc, bool talking, uint16_t rim) {
    // He is drawn into a 1-bit sprite (the CYD has no room for a colour copy
    // of the box), the outside is found by flooding in from the edges through
    // what he didn't touch, and everything else -- his black lines and eyes
    // too -- goes black on the frame, rimmed in light.
    const int hw = (int)(30 * sc * K), ht = (int)(62 * sc * K);
    const int w = 2 * hw, h = ht + 4;
    auto mbit = [&](const uint8_t* b, int x, int y) { const size_t k = (size_t)y * w + x; return (b[k >> 3] >> (k & 7)) & 1; };
    auto mset = [&](uint8_t* b, int x, int y) { const size_t k = (size_t)y * w + x; b[k >> 3] |= (uint8_t)(1 << (k & 7)); };
    const size_t nb = ((size_t)w * h + 7) / 8;
    if (!s_silOut || s_silW != w || s_silH != h || now - s_silAt > 400) {
        if (!s_silOut || s_silW != w || s_silH != h) { free(s_silOut); s_silOut = (uint8_t*)malloc(nb); s_silW = w; s_silH = h; }
        uint8_t* me = (uint8_t*)calloc(nb, 1);
        TFT_eSprite m(&t); m.setColorDepth(1);
        if (!s_silOut || !me || !m.createSprite(w, h)) {
            free(me); riffRelease(); squachy(t, castHost(), cx, baseY, now, sc, talking, VP::NONE); return;
        }
        memset(s_silOut, 0, nb);
        m.fillRect(0, 0, w, h, 0);
        s_silDX = hw; s_silDY = ht;
        squachy(m, castHost(), s_silDX, s_silDY, now, sc, false, VP::NONE);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (m.readPixel(x, y)) mset(me, x, y);
        m.deleteSprite();
        uint8_t* out = s_silOut;
        for (int x = 0; x < w; x++) { if (!mbit(me, x, 0)) mset(out, x, 0); if (!mbit(me, x, h - 1)) mset(out, x, h - 1); }
        for (int y = 0; y < h; y++) { if (!mbit(me, 0, y)) mset(out, 0, y); if (!mbit(me, w - 1, y)) mset(out, w - 1, y); }
        for (int pass = 0; pass < 16; pass++) {
            bool grew = false;
            for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++)
                if (!mbit(out, x, y) && !mbit(me, x, y) && (mbit(out, x - 1, y) || mbit(out, x, y - 1))) { mset(out, x, y); grew = true; }
            for (int y = h - 2; y >= 1; y--) for (int x = w - 2; x >= 1; x--)
                if (!mbit(out, x, y) && !mbit(me, x, y) && (mbit(out, x + 1, y) || mbit(out, x, y + 1))) { mset(out, x, y); grew = true; }
            if (!grew) break;
        }
        free(me); s_silAt = now;
    }
    const int x0 = cx - s_silDX, y0 = baseY - s_silDY, floorY = riffFloor();
    const uint8_t* out = s_silOut;
    for (int y = 0; y < h; y++) {
        const int sy = y0 + y; if (sy < 0 || sy >= H || sy >= floorY) continue;
        int run = -1;   // runs of black go down as one line, not pixel by pixel
        for (int x = 0; x <= w; x++) {
            const int sx = x0 + x;
            const bool in = x < w && sx >= 0 && sx < W && !mbit(out, x, y);
            const bool edge = in && ((x > 0 && mbit(out, x - 1, y)) || (x + 1 < w && mbit(out, x + 1, y)) || (y > 0 && mbit(out, x, y - 1)) || (y + 1 < h && mbit(out, x, y + 1)));
            const bool rimHere = edge && y < h * 7 / 10;
            if (in && !rimHere) { if (run < 0) run = sx; continue; }
            if (run >= 0) { t.drawFastHLine(run, sy, sx - run, C_BLACK); run = -1; }
            if (rimHere) t.drawPixel(sx, sy, rim);
        }
    }
    (void)talking;
}
// The Alley Cat when her art is not on the board: a cat's shadow, sat up.
int catShadow(TFT_eSPI& t, int cx, int by, int k) {
    const int bw = 12 * k, bh = 16 * k, hr = 7 * k, hy = by - bh - hr + 2 * k;
    t.fillEllipse(cx, by - bh / 2, bw / 2 + k, bh / 2, C_BLACK);
    t.fillCircle(cx, hy, hr, C_BLACK);
    t.fillTriangle(cx - hr, hy - hr / 3, cx - hr / 2, hy - hr - 3 * k, cx - 1, hy - hr + k, C_BLACK);
    t.fillTriangle(cx + hr, hy - hr / 3, cx + hr / 2, hy - hr - 3 * k, cx + 1, hy - hr + k, C_BLACK);
    for (int d = 0; d < k + 1; d++) t.drawLine(cx + bw / 2, by - 2 * k + d, cx + bw / 2 + 6 * k, by - 10 * k + d, C_BLACK);
    return hy - hr - 3 * k;
}
struct RowHead { int x, top; bool ok; };
bool s_alleyOk = true;   // she always has a seat: her art, or a cat's shadow
// The row, heads up against the screen. speaker leans in; react shakes.
void castRow(TFT_eSPI& t, uint32_t now, int speaker, uint32_t reactUntil, uint32_t tt, RowHead* heads) {
    const int fy = riffFloor();
    const uint16_t rim = rgb(120, 116, 170);
    for (uint8_t s = 0; s < SEAT_N; s++) {
        const uint8_t who = SEAT_WHO[s]; const int x0 = W * SEAT_X[s] / 320;
        const int shake = (tt < reactUntil && (int)who != speaker) ? (((tt / 60) & 1) ? 1 : -1) : 0, lean = (int)who == speaker ? -2 : 0;
        const int x = x0 + shake;
        if (who == WH_SQUACHY) {
            // about the same of everyone shows over the seat backs: head and shoulders
            const float sc = 1.6f; const int by = fy - SY(19) + (int)(58 * sc * K) - SY(50) + lean;
            squachyShadow(t, x, by, now, sc, (int)who == speaker, rim);
            heads[who] = { x0, by - (int)(58 * sc * K), true };
            continue;
        }
        static int petH[5] = { 0, 0, 0, 0, 0 };   // each pet's height, learned from the last frame
        const int k = (int)(2 * K + 0.5f);
        if (!petH[who]) petH[who] = 46 * k;
        const int by = fy - SY(19) + petH[who] - SY(42) + lean;
        int top = by - 46 * k;
        bool ok = Pet::drawCameo(t, WHO_PET[who], x, by, k, now, (int)who == speaker, true, &top);
        if (!ok && who == WH_ALLEY) { top = catShadow(t, x, by, k); ok = true; }
        if (ok && by - top > 4) petH[who] = by - top;
        heads[who] = { x0, top, ok };
    }
    // the seat backs, over everyone's middle
    for (int i = 0; i < 7; i++) {
        const int x = -SX(10) + i * SX(50);
        t.fillRect(x + SX(2), fy - SY(16), SX(44), SY(16), rgb(20, 10, 16)); t.fillRect(x + SX(6), fy - SY(19), SX(36), SY(4), rgb(29, 14, 22));
        t.drawFastHLine(x + SX(6), fy - SY(19), SX(36), rgb(58, 42, 64));
    }
}

// ---- the riffs: original lines; %N the catch, %C the busy channel ----------------------------
struct Riff { uint8_t who, kind; const char* s; };
constexpr uint8_t RK_ANY = 0xFF, RK_SHORT_TAG = 10, RK_SHORT_CAM = 11;
const Riff RIFFS[] = {
    { WH_SQUACHY, RK_ANY, "THE BUDGET RAN OUT RIGHT ABOUT... NOW." },
    { WH_ALLEY,   RK_ANY, "I'VE SEEN BETTER ACTING ON A FENCE AT 3 AM." },
    { WH_CLIPPY,  RK_ANY, "IT LOOKS LIKE YOU'RE WATCHING A MOVIE. WANT A WIZARD?" },
    { WH_TOASTER, RK_ANY, "I GIVE IT TWO SLICES DOWN." },
    { WH_MEATY,   RK_ANY, "I CAN BE AN IGLOO IF THIS GETS SCARY." },
    { WH_SQUACHY, RK_ANY, "BOOM MIC. UPPER LEFT. WAVE, LITTLE GUY." },
    { WH_ALLEY,   RK_ANY, "NINE LIVES AND I SPENT ONE ON THIS." },
    { WH_TOASTER, RK_ANY, "MORE PLOT HOLES THAN AN ENGLISH MUFFIN." },
    { WH_SQUACHY, RK_ANY, "SOMEBODY POKE IT WITH A STICK. FOR SCIENCE." },
    { WH_CLIPPY,  RK_ANY, "I CAN MAKE THIS INTO A PIE CHART." },
    { WH_MEATY,   RK_ANY, "IS THE MONSTER GONNA BE OK?" },
    { WH_SQUACHY, RK_ANY, "WHAT'S IN THE BRIEFCASE? A ROUTER. IT'S ALWAYS A ROUTER." },
    { WH_TOASTER, RK_ANY, "THE TENSION. LIKE A BAGEL IN A SLOT." },
    { WH_SQUACHY, RK_ANY, "THIS CALLS FOR A BOOT. TO THE DOOR. ON A MOTORCYCLE." },
    { WH_CLIPPY,  RK_ANY, "THE SEQUEL IS JUST THIS, BUT LOUDER." },
    { WH_ALLEY,   RK_ANY, "KNOCK IT OFF THE TABLE. THE WHOLE MOVIE." },
    { WH_SQUACHY, FT_WIFI,    "CHANNEL %C IS A MOSH PIT TONIGHT." },
    { WH_TOASTER, FT_WIFI,    "THREE ANTENNAS AND IT STILL CAN'T FIND THE PLOT." },
    { WH_MEATY,   FT_WIFI,    "IS THAT THE ONE MY MOM USES?" },
    { WH_ALLEY,   FT_WIFI,    "THE PASSWORD IS ON A STICKER. IT ALWAYS IS." },
    { WH_CLIPPY,  FT_WIFI,    "HAVE YOU TRIED TURNING THE CITY OFF AND ON?" },
    { WH_SQUACHY, FT_TRACKER, "THAT TAG HAS BEEN BEHIND HIM FOR THREE BLOCKS. RUDE." },
    { WH_ALLEY,   FT_TRACKER, "I FOLLOW PEOPLE HOME TOO. BUT I GET FED." },
    { WH_MEATY,   FT_TRACKER, "MAYBE IT JUST WANTS A FRIEND." },
    { WH_CLIPPY,  FT_TRACKER, "CHECK YOUR BAG. CHECK YOUR COAT. CHECK YOUR HAT." },
    { WH_SQUACHY, FT_DRONE,   "SIX DRONES. ONE FARMHOUSE. NO PERMITS." },
    { WH_ALLEY,   FT_DRONE,   "LITTLE BLINKING BIRDS. I WOULD." },
    { WH_MEATY,   FT_DRONE,   "ARE THEY STARS? THEY ARE NOT STARS." },
    { WH_TOASTER, FT_DRONE,   "HOVERING LIKE MY UNCLE AT A BUFFET." },
    { WH_SQUACHY, FT_CAMERA,  "THAT POLE HAS SEEN MORE CARS THAN A CAR WASH." },
    { WH_CLIPPY,  FT_CAMERA,  "IT LOOKS LIKE YOU'RE DRIVING. I SAVED THAT." },
    { WH_ALLEY,   FT_CAMERA,  "IT NEVER BLINKS. RESPECT." },
    { WH_MEATY,   FT_CAMERA,  "SMILE. NO WAIT, DON'T." },
    { WH_SQUACHY, FT_HACKER,  "A DOLPHIN WITH A BADGE AND AN ATTITUDE. CON SEASON." },
    { WH_ALLEY,   FT_HACKER,  "IT OPENS GARAGE DOORS. I OPEN CUPBOARDS. SAME ENERGY." },
    { WH_TOASTER, FT_HACKER,  "HACK THE PLANET. OR AT LEAST THIS BEACH." },
    { WH_CLIPPY,  FT_HACKER,  "SOMEBODY'S GOING ON THE WALL OF SHEEP." },
    { WH_SQUACHY, RK_SHORT_TAG, "HE'S NARRATING MY LIFE. I DIDN'T SIGN A RELEASE." },
    { WH_ALLEY,   RK_SHORT_TAG, "THE TAG IS SMILING. NEVER TRUST A SMILING TAG." },
    { WH_CLIPPY,  RK_SHORT_TAG, "IT LOOKS LIKE YOU'RE BEING FOLLOWED. CHECKLIST?" },
    { WH_MEATY,   RK_SHORT_TAG, "I LIKE MR. TAG. CAN WE KEEP HIM?" },
    { WH_TOASTER, RK_SHORT_TAG, "GOLLY. GEE. TECHNICOLOR. NO WAIT, IT'S GREY." },
    { WH_SQUACHY, RK_SHORT_CAM, "OFFICER POLE HAS ONE EYE AND A HARD DRIVE." },
    { WH_ALLEY,   RK_SHORT_CAM, "I SIT ON THOSE POLES. THEY'RE WARM. NOW I KNOW WHY." },
    { WH_MEATY,   RK_SHORT_CAM, "IS HE ON MY SIDE?" },
    { WH_CLIPPY,  RK_SHORT_CAM, "YOUR PLATE WAS SAVED. SAVE IT AGAIN?" },
    { WH_TOASTER, RK_SHORT_CAM, "THIS FILM IS SPONSORED BY GREY." },
};
constexpr uint8_t RIFF_N = sizeof RIFFS / sizeof RIFFS[0];
// The night's riffs on a timeline: each up long enough to read (2.4 s at
// least), never the same speaker twice running, the feature's own lines
// mixed in with the rest, shuffled by the loop.
struct Cue { uint8_t riff; uint32_t a, b; };
struct Sched { uint32_t key; uint8_t n; Cue c[6]; } s_sched = { 0xFFFFFFFFu, 0, {} };
void schedule(uint32_t key, uint8_t kind, bool anyToo, uint8_t n, uint32_t t0, uint32_t gap, uint32_t until) {
    if (s_sched.key == key) return;
    s_sched.key = key; s_sched.n = 0;
    uint8_t feat[16], rest[24]; uint8_t nf = 0, nr = 0;
    for (uint8_t i = 0; i < RIFF_N; i++) {
        if (RIFFS[i].who == WH_ALLEY && !s_alleyOk) continue;
        if (RIFFS[i].kind == kind && nf < sizeof feat) feat[nf++] = i;
        else if (anyToo && RIFFS[i].kind == RK_ANY && nr < sizeof rest) rest[nr++] = i;
    }
    auto shuffle = [&](uint8_t* a, uint8_t m) { for (int i = m - 1; i > 0; i--) { const int j = (int)(hash32(key * 31u + i) % (uint32_t)(i + 1)); const uint8_t x = a[i]; a[i] = a[j]; a[j] = x; } };
    shuffle(feat, nf); shuffle(rest, nr);
    uint8_t fi = 0, ri = 0, last = 0xFF; uint32_t tt = t0;
    for (int guard = 0; guard < 40 && s_sched.n < n && s_sched.n < 6 && (fi < nf || ri < nr); guard++) {
        const bool takeF = fi < nf && (ri >= nr || (s_sched.n & 1) == 0);
        uint8_t& idx = takeF ? fi : ri; const uint8_t* arr = takeF ? feat : rest; const uint8_t m = takeF ? nf : nr;
        uint8_t pick = 0xFF;
        for (uint8_t j = idx; j < m; j++) if (RIFFS[arr[j]].who != last) { pick = arr[j]; uint8_t tmp = ((uint8_t*)arr)[idx]; ((uint8_t*)arr)[idx] = arr[j]; ((uint8_t*)arr)[j] = tmp; break; }
        if (pick == 0xFF) { idx = m; continue; }
        idx++;
        const uint32_t len = (uint32_t)strlen(RIFFS[pick].s), dur = len * 45 + 1800 < 2400 ? 2400 : len * 45 + 1800 > 4600 ? 4600 : len * 45 + 1800;
        if (tt + dur > until) break;
        s_sched.c[s_sched.n++] = { pick, tt, tt + dur };
        tt += dur + gap; last = RIFFS[pick].who;
    }
}
const Cue* cueAt(uint32_t tt) { for (uint8_t i = 0; i < s_sched.n; i++) if (tt >= s_sched.c[i].a && tt < s_sched.c[i].b) return &s_sched.c[i]; return nullptr; }
uint32_t reactAt(uint32_t tt) { for (uint8_t i = 0; i < s_sched.n; i++) if (tt + 300 >= s_sched.c[i].b && tt < s_sched.c[i].b + 500) return s_sched.c[i].b + 500; return 0; }
// The line in a bubble beside the speaker, sat on the seat backs: it covers
// the row's shadows, never the movie's faces or the narrator.
void riffSay(TFT_eSPI& t, const Cue& c, const RowHead& h, const Guest* g, bool big) {
    char filled[96]; fillLine(RIFFS[c.riff].s, g, filled, sizeof filled);
    char b2[96]; snprintf(b2, sizeof b2, "%s", filled);
    const uint8_t code = sfPx(F_ROUND, TS > 1 ? 14 : 12);
    // Narrow first; wider when three lines don't hold it all.
    const int L = (int)strlen(b2);
    auto fits = [&](const char* const* l, int m) { return m > 0 && (int)(l[m - 1] - filled) + (int)strlen(l[m - 1]) >= L; };
    const char* ln[3]; int n = wrapPx(filled, code, W * 44 / 100, ln, 3);
    if (!fits(ln, n)) { snprintf(filled, sizeof filled, "%s", b2); n = wrapPx(filled, code, W * 62 / 100, ln, 3); }
    int bw = 0; for (int i = 0; i < n; i++) { const int w = sfW(ln[i], code); if (w > bw) bw = w; }
    bw += SX(14); const int LH = sfLine(code), bh = n * LH + SY(9);
    const bool right = h.x <= W / 2;
    const int off = big ? SX(28) : SX(18);
    int x = right ? h.x + off : h.x - off - bw;
    if (x < 2) x = 2; if (x + bw > W - 2) x = W - 2 - bw;
    const int y = riffFloor() - SY(5) - bh;
    // the tail, out of the box's near side toward the speaker's face
    const int tx = right ? x : x + bw - 1, ty = y + bh / 2, fx = h.x + (right ? off / 3 : -off / 3), fy = h.top + SY(12);
    t.fillTriangle(tx, ty - SY(5), tx, ty + SY(5), fx, fy, C_WHITE);
    t.fillRoundRect(x, y, bw, bh, SY(5), C_WHITE); t.drawRoundRect(x, y, bw, bh, SY(5), C_INK);
    coverText(x, y, bw, bh);
    for (int i = 0; i < n; i++) ftC(t, x + bw / 2, y + SY(5) + i * LH, ln[i], C_INK, code);
}
void popcorn(TFT_eSPI& t, uint32_t tt) {
    if (!s_sched.n) return;
    const uint32_t b = s_sched.c[s_sched.n - 1].b; const float p = prog(tt, b, b + 900);
    if (p <= 0 || p >= 1) return;
    for (int i = 0; i < 8; i++) { const int x = W / 2 + (int)((unit(i * 7) - 0.5f) * SX(120) * p), y = riffFloor() - SY(20) - (int)(p * SY(140)) + (int)(p * p * SY(60)) + (int)(unit(i * 9) * SY(10)); t.fillRect(x, y, SX(3), SY(3), rgb(255, 242, 176)); }
}
} // namespace


// ---- THE BACK ROW ------------------------------------------------------------------------------
void segBackRow(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const Feature f = riffFeature(); const Guest* g = f.guest >= 0 ? &s_guest[f.guest] : nullptr;
    curtains(t, now);
    const bool titleOn = segT < 3200, endOn = segT >= BACKROW_MS - 2600;
    MovieLabel lab = { nullptr, 0, 0 };
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        if (titleOn || endOn) t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(22, 10, 34));
        else switch (f.kind) {
            case FT_TRACKER: lab = mTag(t, segT); break;
            case FT_DRONE:   lab = mDrones(t, segT); break;
            case FT_CAMERA:  lab = mPole(t, segT); break;
            case FT_HACKER:  lab = mDolphin(t, segT); break;
            default:         lab = mRouter(t, segT, g ? g->title : nullptr); break;
        }
        if (!titleOn && !endOn) filmDust(t, now);
        if (cl) t.resetViewport();
    }
    if (titleOn) {
        char ttl[64]; fillLine(g || f.kind != FT_WIFI ? TITLES[f.kind][(s_loop / 3) % TITLE_N] : NOGUEST_WIFI, g, ttl, sizeof ttl);
        char* l2 = strchr(ttl, '|'); if (l2) *l2++ = 0;
        plainC(t, F_NEWS, W / 2, scrY() + SY(10), "TONIGHT ON THE BACK ROW", scrW() - SX(10), 14, C_YEL);
        const int cap = (int)(30 * (0.6f + 0.4f * out3(prog(segT, 0, 400))));
        const int c1 = bigC(t, F_SHOUT, W / 2, scrY() + SY(34), ttl, scrW() - SX(16), cap, C_PINK, C_INK, rgb(90, 0, 60), 2);
        if (l2) bigC(t, F_SHOUT, W / 2, scrY() + SY(34) + c1 + SY(8), l2, scrW() - SX(16), cap, C_PINK, C_INK, rgb(90, 0, 60), 2);
    }
    if (endOn) {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(36), "WE'LL BE RIGHT BACK", scrW() - SX(16), 26, C_YEL, C_INK, rgb(90, 60, 0), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(76), "DON'T TOUCH THAT DIAL. OR DO. IT'S YOUR BOARD.", scrW() - SX(12), 12, rgb(154, 163, 199));
    }
    const uint32_t key = 0xB0000000u ^ (s_loop * 97u + f.kind * 7u + (uint32_t)(f.guest + 1));
    const Cue* cur = cueAt(segT);
    RowHead heads[5] = {};
    castRow(t, now, cur ? RIFFS[cur->riff].who : -1, reactAt(segT), segT, heads);
    schedule(key, f.kind, true, 5, 3800, 900, BACKROW_MS - 2800);
    if (lab.s && !titleOn && !endOn) lblC(t, lab.x, lab.y, lab.s, C_WHITE, SX(120));
    popcorn(t, segT);
    char crawl[96]; snprintf(crawl, sizeof crawl, "# MOVIE NIGHT ON THE BACK ROW  # %s  # TAP ANYWHERE FOR THE REMOTE  ", f.kind == FT_TRACKER ? "BASED ON A TRUE TAG" : f.kind == FT_CAMERA ? "FILMED BY A POLE" : f.kind == FT_DRONE ? "NO PERMITS WERE HARMED" : f.kind == FT_HACKER ? "A DOLPHIN PRODUCTION" : "STARRING THE BUSIEST CHANNEL");
    strip(t, eng, now, "MOVIE", crawl, C_YEL);
    if (cur && heads[RIFFS[cur->riff].who].ok) riffSay(t, *cur, heads[RIFFS[cur->riff].who], g, RIFFS[cur->riff].who == WH_SQUACHY);
}

// ---- THE SAFETY SHORT: before some features, in black and white ------------------------------
struct Lesson { const char* title; const char* lines[4]; const char* quiz; };
const Lesson LESSONS[2] = {
    { "YOU AND YOUR|LITTLE TAG", { "MEET SQUACHY. SQUACHY HAS KEYS.", "A TAG IS A TINY BEACON. IT SAYS 'HERE I AM' TO EVERY PHONE NEARBY.",
                                   "A TAG THAT ISN'T YOURS, THAT KEEPS UP WITH YOU? THAT IS A PROBLEM.", "OPEN ITS CARD. MAKE IT BEEP. FIND IT." },
      "A TAG HAS BEEN WITH YOU ALL DAY." },
    { "THE CAMERA|ON THE CORNER", { "MEET SQUACHY. SQUACHY IS DRIVING TO THE STORE.", "SOME CAMERAS READ EVERY PLATE THAT PASSES, AND KEEP IT.",
                                    "SQUACHWATCH KNOWS THEIR RADIOS. IT TELLS YOU WHEN ONE IS NEAR.", "NOW YOU KNOW WHERE THE CORNERS ARE." },
      "A POLE HAS A LITTLE BOX ON TOP." },
};
void segShort(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const bool cam = (s_loop / 3) & 1; const Lesson& L = LESSONS[cam ? 1 : 0];
    int bandB = 0;
    curtains(t, now);
    // the screen, and only the screen, in black and white
    s_greyX0 = scrX(); s_greyX1 = scrX() + scrW(); s_greyY0 = scrY(); s_greyY1 = scrB();
    const uint32_t tTitle = 3500; const int sc = segT < tTitle ? -1 : (int)((segT - tTitle) / 5200);
    const bool quiz = segT >= 24500 && segT < 28500, end = segT >= 28500;
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), quiz ? rgb(216, 212, 196) : end ? rgb(17, 17, 17) : rgb(168, 168, 160));
        if (sc >= 0 && !quiz && !end) {
            // a 1950s living room
            const int gy = stageB() + SY(2);
            t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(106, 106, 96));
            for (int i = 0; i < scrW(); i += SX(16)) t.drawFastVLine(scrX() + i, gy, scrB() - gy, rgb(90, 90, 80));
            t.fillRect(scrX() + SX(20), scrY() + SY(40), SX(50), SY(40), rgb(138, 138, 128)); t.fillRect(scrX() + SX(24), scrY() + SY(44), SX(42), SY(32), rgb(200, 200, 192));
            t.fillRect(scrX() + scrW() - SX(80), gy - SY(30), SX(60), SY(30), rgb(74, 74, 68)); t.fillRect(scrX() + scrW() - SX(76), gy - SY(42), SX(52), SY(14), rgb(90, 90, 84));
            const VP pose = sc == 1 ? VP::POINT : sc == 2 ? VP::LOOK_AROUND : sc >= 3 ? VP::CHEER : VP::NONE;
            squachy(t, wear(O_ONE), scrX() + SX(70), gy + SY(4), now, 1.0f, false, pose, sc == 0);
            const int fx = scrX() + SX(196), fy = gy - SY(14) + (int)(sinf(now / 400.0f) * 2);
            castAdd(fx, fy, 0.75f);   // the friend has a face too: bubbles keep off it
            if (!cam) { t.fillCircle(fx, fy - SY(22), SY(18), rgb(240, 240, 234)); t.fillCircle(fx, fy - SY(22), SY(13), rgb(216, 216, 208));
                        t.fillRect(fx - SX(6), fy - SY(28), SX(3), SY(4), C_BLACK); t.fillRect(fx + SX(4), fy - SY(28), SX(3), SY(4), C_BLACK);
                        t.fillRect(fx - SX(6), fy - SY(16), SX(12), 2, C_BLACK); t.fillRect(fx - SX(7), fy - SY(18), 2, 2, C_BLACK); t.fillRect(fx + SX(6), fy - SY(18), 2, 2, C_BLACK); }
            else { t.fillRect(fx - 2, fy - SY(70), SX(4), SY(70), rgb(58, 58, 56)); t.fillRect(fx - SX(12), fy - SY(76), SX(22), SY(12), rgb(74, 74, 70)); t.fillRect(fx + SX(8), fy - SY(72), SX(4), SY(4), C_BLACK); }
        }
        filmDust(t, now);
        if ((segT % 7000) < 120) t.fillCircle(scrX() + scrW() - SX(16), scrY() + SY(12), SY(6), C_WHITE);   // the reel-change cue
        if (cl) t.resetViewport();
    }
    if (segT < tTitle) {
        char ttl[40]; snprintf(ttl, sizeof ttl, "%s", L.title); char* l2 = strchr(ttl, '|'); if (l2) *l2++ = 0;
        plainC(t, F_NEWS, W / 2, scrY() + SY(10), "A SQUACHWATCH PUBLIC SERVICE SHORT", scrW() - SX(12), 12, rgb(34, 34, 34));
        const int c1 = plainC(t, F_BLOCK, W / 2, scrY() + SY(36), ttl, scrW() - SX(16), 22, rgb(17, 17, 17));
        if (l2) plainC(t, F_BLOCK, W / 2, scrY() + SY(36) + c1 + SY(6), l2, scrW() - SX(16), 22, rgb(17, 17, 17));
        plainC(t, F_NEWS, W / 2, scrY() + SY(110), "1956  -  RESTORED BY A BOARD", scrW() - SX(12), 11, rgb(51, 51, 51));
    } else if (quiz) {
        plainC(t, F_BLOCK, W / 2, scrY() + SY(12), "POP QUIZ!", scrW() - SX(16), 24, rgb(17, 17, 17));
        plainC(t, F_NEWS, W / 2, scrY() + SY(50), L.quiz, scrW() - SX(12), 12, rgb(34, 34, 34));
        plainC(t, F_NEWS, W / 2, scrY() + SY(72), "A) IGNORE IT    B) OPEN ITS CARD", scrW() - SX(12), 12, rgb(34, 34, 34));
        if (segT >= 26800) plainC(t, F_BLOCK, W / 2, scrY() + SY(98), "B. ALWAYS B.", scrW() - SX(16), 16, rgb(160, 16, 16));
    } else if (end) {
        const uint8_t c = sf(F_BLOCK, 30); const int ew = sfW("THE END", c), qw = sfW("?", c);
        ft(t, W / 2 - (ew + qw) / 2, scrY() + SY(36), "THE END", rgb(238, 238, 238), c);
        ft(t, W / 2 - (ew + qw) / 2 + ew + 2, scrY() + SY(36), "?", C_RED, c);   // words skip the grey: the one thing in colour
    } else if (sc < 4) {
        // the narrator, in a band across the top; the row's bubbles stay under it
        char b[96]; snprintf(b, sizeof b, "%s", L.lines[sc < 4 ? sc : 3]);
        const uint8_t c = sf(F_NEWS, 12); const char* ln[2]; const int n = wrapPx(b, c, scrW() - SX(20), ln, 2), LH = sfLine(c);
        bar(t, scrX() + SX(6), scrY() + SY(4), scrW() - SX(12), n * LH + SY(8), rgb(20, 20, 20));
        bandB = scrY() + SY(4) + n * LH + SY(8) + 4;
        for (int i = 0; i < n; i++) ftC(t, W / 2, scrY() + SY(8) + i * LH, ln[i], rgb(244, 240, 224), c);
    }
    const uint32_t key = 0x5A000000u ^ (s_loop * 89u + (cam ? 1u : 0u));
    const Cue* cur = cueAt(segT);
    RowHead heads[5] = {};
    castRow(t, now, cur ? RIFFS[cur->riff].who : -1, reactAt(segT), segT, heads);
    schedule(key, cam ? RK_SHORT_CAM : RK_SHORT_TAG, false, 5, tTitle + 900, 1200, 24300);
    strip(t, eng, now, "SHORT", "# A PUBLIC SERVICE SHORT  # THE FEATURE IS NEXT  # PLEASE SILENCE YOUR PAGERS  ", C_YEL);
    (void)bandB;
    if (cur && heads[RIFFS[cur->riff].who].ok) riffSay(t, *cur, heads[RIFFS[cur->riff].who], nullptr, RIFFS[cur->riff].who == WH_SQUACHY);
}
