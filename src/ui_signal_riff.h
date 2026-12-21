// ---- MOVIE NIGHT: THE BACK ROW ---------------------------------------------------------------
// Included by ui_signal.cpp, after ui_signal_extras.h.
//
// A little cinema: red curtains, a screen, and the front row in silhouette --
// a fishbowl robot, Squachy in the void, Squachy dead centre, M3@TY and Kittens -- heckling a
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
// WH_ROBOT: the fishbowl robot, earnest and counting. WH_VOID: Squachy in the
// void hood, flat and cosmic. Both only exist in the back row.
enum Who : uint8_t { WH_SQUACHY, WH_ROBOT, WH_VOID, WH_MEATY, WH_KITTENS };
const uint8_t SEAT_WHO[SEAT_N] = { WH_ROBOT, WH_VOID, WH_SQUACHY, WH_MEATY, WH_KITTENS };
const uint16_t SEAT_X[SEAT_N]  = { 52, 98, 160, 212, 262 };      // in 320ths
const uint8_t WHO_PET[5]       = { 0, 0, 0, (uint8_t)Squachy::PetId::MEATY, (uint8_t)Squachy::PetId::ALLEY_CAT };   // the robot and the void are art only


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
// A real film (SQUACHWATCH THEATER) gets no stage dressing: the screen is
// the film's own size, centred, and the curtains only fill what is left at
// the sides, so they keep its shape and never cover any of it. A film as
// wide as the panel has none.
void filmCurtains(TFT_eSPI& t, uint32_t now, int x0, int x1) {
    t.fillRect(x0, 0, x1 - x0, riffFloor(), 0);
    const int sway = (int)(sinf(now / 1800.0f) * 2);
    for (int i = 0; i < x0; i += 4) {
        const float k = (sinf((i + sway) / 3.2f) + 1) / 2;
        const uint16_t c = rgb((uint8_t)(90 + k * 70), (uint8_t)(8 + k * 10), (uint8_t)(20 + k * 14));
        const int w = i + 4 <= x0 ? 4 : x0 - i;
        t.fillRect(i, 0, w, riffFloor(), c); t.fillRect(W - i - w, 0, w, riffFloor(), c);
    }
    if (x0 >= 2) { t.drawFastVLine(x0 - 1, 0, riffFloor(), rgb(40, 4, 12)); t.drawFastVLine(x1, 0, riffFloor(), rgb(40, 4, 12)); }
}
// The film itself: dust, a scratch now and then. In the drawn features'
// screen, or in the box given.
void filmDust(TFT_eSPI& t, uint32_t now, int x = -1, int y = 0, int w = 0, int h = 0) {
    if (x < 0) { x = scrX(); y = scrY(); w = scrW(); h = scrB() - scrY(); }
    const uint32_t f = now / 90;
    for (int i = 0; i < 4; i++) if (unit(f * 7 + i) > 0.55f) t.drawPixel(x + (int)(unit(f * 13 + i) * w), y + (int)(unit(f * 17 + i) * h), rgb(220, 220, 210));
    if (unit(f / 3) > 0.8f) t.drawFastVLine(x + (int)(unit(f / 3 + 99) * w), y, h, rgb(150, 146, 140));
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

#include "ui_signal_movies.h"   // the rest of the features, their scripts and gags

// ---- tonight's feature ---------------------------------------------------------------------------
// From tonight's guests: each kind of catch has its movie. A quiet room gets
// the night nothing happened, a crowded one the blob. The same movie twice
// running is a sequel: PART II, PART III (IN SPACE), THE REBOOT, THE MUSICAL.
struct Feature { uint8_t movie; int8_t guest; uint8_t part; uint8_t base; };
uint8_t movieFor(const Guest& g) {
    const DetectionType ty = g.type;
    if (ty == DetectionType::META) return MV_GLASSES;
    if (ty == DetectionType::LISTENER) return MV_EAR;
    if (ty == DetectionType::RING) return MV_DOORBELL;
    if (ty == DetectionType::LORAWAN) return MV_LORA;
    if (strstr(g.title, "WARDRIV") || strstr(g.title, "PIGLET")) return MV_WARDRIVE;
    if (ty == DetectionType::CAMERA && (strstr(g.title, "HIDDEN") || strstr(g.title, "SPY") || strstr(g.title, "NANNY"))) return MV_SMOKE;
    if (isTracker(ty)) return MV_TAG;
    if (isCamera(ty)) return MV_POLE;
    if (ty == DetectionType::DRONE) return MV_DRONES;
    if (isHacker(ty)) return MV_DOLPHIN;
    return MV_ROUTER;
}
uint8_t s_lastMovie = 0xFF, s_part = 1; uint32_t s_featLoop = 0xFFFFFFFFu; Feature s_feat = { MV_ROUTER, -1, 1, MV_ROUTER };
Feature riffFeature() {
    if (s_featLoop == s_loop) return s_feat;
    Feature f = { MV_ROUTER, -1, 1, MV_ROUTER };
    if (s_forceMovie >= 0 && s_forceMovie < MV_N) f.movie = (uint8_t)s_forceMovie;
    else if (s_guestN) { const uint8_t g = (uint8_t)(s_loop % s_guestN); f.guest = (int8_t)g; f.movie = movieFor(s_guest[g]); }
    else if (s_facts.inRange < 3) f.movie = MV_QUIET;
    // one movie night in three, one of the builder's own stories instead
    if (s_forceMovie < 0 && f.movie != MV_QUIET && (s_loop / 3) % 3 == 1) { f.movie = ((s_loop / 9) & 1) ? MV_CABLE : MV_FLASH99; f.guest = -1; }
    if (s_forceMovie < 0 && f.movie != MV_QUIET && s_facts.k >= 25 && ((s_loop / 3) & 1)) { f.movie = MV_BLOB; f.guest = -1; }
    if (f.movie >= MV_CREATURE0) f.movie = MV_ROUTER;   // those are the double feature's
    f.base = f.movie;
    s_part = (f.movie == s_lastMovie && f.movie != MV_QUIET) ? (s_part >= 5 ? 2 : s_part + 1) : 1;
    if (s_forcePart) s_part = s_forcePart;
    f.part = s_part;
    if (f.part == 3) f.movie = MV_SPACE;
    s_lastMovie = f.base; s_featLoop = s_loop; s_feat = f;
    return f;
}
// The title, slots filled; a sequel's number on its second line.
void featureTitle(const Feature& f, const Guest* g, char* out, size_t cap) {
    char base[56];
    const char* src;
    if (f.base < MV_GLASSES) src = (g || f.base != MV_ROUTER) ? TITLES[f.base][(s_loop / 3) % TITLE_N] : NOGUEST_WIFI;
    else { const char* const* tl = MV_TITLES[f.base]; const uint8_t n = tl[2] ? 3 : tl[1] ? 2 : 1; src = tl[(s_loop / 3) % n]; }
    fillLine(src, g, base, sizeof base);
    if (f.part <= 1) { snprintf(out, cap, "%s", base); return; }
    for (char* p = base; *p; p++) if (*p == '|') *p = ' ';
    static const char* const PART[6] = { "", "", "PART II", "PART III: IN SPACE", "THE REBOOT", "PART V: THE MUSICAL" };
    snprintf(out, cap, "%s|%s", base, PART[f.part > 5 ? 5 : f.part]);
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
void riffRelease(bool keepReel = false) { free(s_silOut); s_silOut = nullptr; s_silW = s_silH = 0; if (!keepReel) Theater::close(); }

// How the back row looks against the screen: 0 black shapes, 1 indigo,
// 2 their own colours turned down, 3 dark and rim-lit, 4 turned down and rim-lit,
// 5 turned down and seen from behind: the backs of their heads, no faces.
uint8_t s_rowLook = 5;   // 5: dimmed colour, from behind (picked 2026-12-16)
inline uint16_t dimTo(uint16_t p, uint16_t f) {
    const uint16_t r = (uint16_t)((((p >> 11) & 31) * f) >> 8), g = (uint16_t)((((p >> 5) & 63) * f) >> 8), b = (uint16_t)(((p & 31) * f) >> 8);
    return (uint16_t)((r << 11) | (g << 5) | b);
}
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
    const bool faint = s_rowLook == 2 || s_rowLook == 4 || s_rowLook == 5, rimmed = s_rowLook == 4, back = s_rowLook == 5;
    const uint16_t fill = s_rowLook == 1 ? (uint16_t)0x4A4A : s_rowLook == 3 ? (uint16_t)0x1084 : (uint16_t)C_BLACK;
    if (faint) squachy(t, castHost(), cx, baseY, now, sc, false, VP::NONE);   // in colour, then turned down inside his shape
    // From behind: the colour most of him is (his fur, or the hood he has on)
    // takes over his face; what is close to it (its shading) stays.
    uint16_t body = 0;
    if (back) {
        uint16_t cols[12], cnt[12]; int n = 0;
        for (int y = 0; y < h; y += 2) { const int sy = y0 + y; if (sy < 0 || sy >= H || sy >= floorY) continue;
            for (int x = 0; x < w; x += 2) { const int sx = x0 + x; if (sx < 0 || sx >= W || mbit(out, x, y)) continue;
                const uint16_t p = t.readPixel(sx, sy); int i = 0; while (i < n && cols[i] != p) i++;
                if (i == n) { if (n == 12) continue; cols[n] = p; cnt[n] = 0; n++; } cnt[i]++; } }
        int b = 0; for (int i = 1; i < n; i++) if (cnt[i] > cnt[b]) b = i; body = n ? cols[b] : 0;
    }
    auto far = [](uint16_t a, uint16_t b) { return abs((int)((a >> 11) & 31) - (int)((b >> 11) & 31)) * 8 + abs((int)((a >> 5) & 63) - (int)((b >> 5) & 63)) * 4 + abs((int)(a & 31) - (int)(b & 31)) * 8; };
    for (int y = 0; y < h; y++) {
        const int sy = y0 + y; if (sy < 0 || sy >= H || sy >= floorY) continue;
        int run = -1;   // runs of black go down as one line, not pixel by pixel
        for (int x = 0; x <= w; x++) {
            const int sx = x0 + x;
            const bool in = x < w && sx >= 0 && sx < W && !mbit(out, x, y);
            const bool edge = in && ((x > 0 && mbit(out, x - 1, y)) || (x + 1 < w && mbit(out, x + 1, y)) || (y > 0 && mbit(out, x, y - 1)) || (y + 1 < h && mbit(out, x, y + 1)));
            const bool rimHere = edge && y < h * 7 / 10;
            if (faint) {
                if (in && !(rimHere && rimmed)) { uint16_t p = t.readPixel(sx, sy); if (back && far(p, body) >= 120) p = body; t.drawPixel(sx, sy, dimTo(p, back ? 128 : 92)); }
                else if (rimHere && rimmed) t.drawPixel(sx, sy, rim);
                continue;
            }
            if (in && !rimHere) { if (run < 0) run = sx; continue; }
            if (run >= 0) { t.drawFastHLine(run, sy, sx - run, fill); run = -1; }
            if (rimHere) t.drawPixel(sx, sy, rim);
        }
    }
    (void)talking;
}
// Kittens when her art is not on the board: a cat's shadow, sat up.
int catShadow(TFT_eSPI& t, int cx, int by, int k) {
    const uint16_t ink = s_rowLook == 1 ? (uint16_t)0x4A4A : s_rowLook >= 2 ? (uint16_t)0x212A : C_BLACK;
    const int bw = 12 * k, bh = 16 * k, hr = 7 * k, hy = by - bh - hr + 2 * k;
    t.fillEllipse(cx, by - bh / 2, bw / 2 + k, bh / 2, ink);
    t.fillCircle(cx, hy, hr, ink);
    t.fillTriangle(cx - hr, hy - hr / 3, cx - hr / 2, hy - hr - 3 * k, cx - 1, hy - hr + k, ink);
    t.fillTriangle(cx + hr, hy - hr / 3, cx + hr / 2, hy - hr - 3 * k, cx + 1, hy - hr + k, ink);
    for (int d = 0; d < k + 1; d++) t.drawLine(cx + bw / 2, by - 2 * k + d, cx + bw / 2 + 6 * k, by - 10 * k + d, ink);
    return hy - hr - 3 * k;
}
// Kittens from behind (kittens_back.h), turned down like the rest. Her top.
// Her colours turned down by hand, in steps the 8-bit screen has: worked out
// from the arithmetic, her pink went purple.
const uint16_t KITTENS_DIM[12] = { 0x0000, 0xB12A, 0x680A, 0xDA55, 0x2375, 0x212A, 0x9495, 0x212A, 0x4A4A, 0x012A, 0x05B5, 0x0375 };
int kittensBack(TFT_eSPI& t, int cx, int by, int k) {
    const int x0 = cx - KITTENS_BACK_W * k / 2, y0 = by - KITTENS_BACK_H * k, floorY = riffFloor();
    for (int y = 0; y < KITTENS_BACK_H; y++) {
        if (y0 + y * k >= floorY) break;
        for (int x = 0; x < KITTENS_BACK_W; x++) {
            const uint8_t b = KITTENS_BACK[(y * KITTENS_BACK_W + x) >> 1], i = (x & 1) ? (uint8_t)(b >> 4) : (uint8_t)(b & 15);
            if (i) t.fillRect(x0 + x * k, y0 + y * k, k, k, KITTENS_DIM[i]);
        }
    }
    return y0;
}
// The others from behind, as drawn in the Back Row Editor (backrow_art.h).
// sc is the size of one of their pixels: at 320 wide 2 for the pet-sized, 1 for the Squachy-sized.
int drawBack(TFT_eSPI& t, const BackArt& a, int cx, int y0, float sc, bool dim) {
    const int x0 = cx - (int)(a.w * sc / 2), floorY = riffFloor();
    const uint16_t* pal = dim ? a.dim : a.pal;
    for (int y = 0; y < a.h; y++) {
        const int sy = y0 + (int)(y * sc), sh = y0 + (int)((y + 1) * sc) - sy;
        if (sy >= floorY) break;
        for (int x = 0; x < a.w; x++) {
            const uint8_t b = a.px[(y * a.w + x) >> 1], i = (x & 1) ? (uint8_t)(b >> 4) : (uint8_t)(b & 15);
            if (!i) continue;
            const int sx = x0 + (int)(x * sc);
            t.fillRect(sx, sy, x0 + (int)((x + 1) * sc) - sx, sh, pal[i]);
        }
    }
    return y0;
}
// The Void Squachy's sky, running the warp his outfit runs (void_eye.h):
// stars rush out from the middle of his void. Turned down for the dark.
void voidStars(TFT_eSPI& t, int cx, int cy, int er, uint32_t now, float sc) {
    const int floorY = riffFloor();
    const uint8_t phase = (uint8_t)((now / 44) & 63u);
    for (uint8_t i = 0; i < VOID_STAR_N; i++) {
        const uint8_t sk = (uint8_t)((phase + VOID_STAR_PH[i]) & 63u);
        const int rad = VOID_RSTEP[sk];
        const int sx = cx + (VOID_STAR_DX[i] * rad * er) / 4096, sy = cy + (VOID_STAR_DY[i] * rad * er) / 4096;
        if (sy >= floorY) continue;
        int b = 90 + sk * 2; if (b > 255) b = 255;
        const int d = sk > 52 ? (int)(2 * sc + 0.5f) : (int)(sc + 0.5f);
        t.fillRect(sx, sy, d < 1 ? 1 : d, d < 1 ? 1 : d, t.color565(b * 3 / 5, b * 3 / 5, 200));
    }
}
// The robot's dome is a plasma ball: tendrils from the electrode to the
// glass, wandering slowly and crackling, pink at the core to cyan at the tip.
// Each finds the glass itself by walking out over the art (glass is colours
// 2 to 5 of BK_ROBOT), so a redrawn dome still works.
inline uint8_t backIdx(const BackArt& a, int x, int y) {
    if (x < 0 || y < 0 || x >= a.w || y >= a.h) return 0;
    const uint8_t b = a.px[(y * a.w + x) >> 1]; return (x & 1) ? (uint8_t)(b >> 4) : (uint8_t)(b & 15);
}
void plasma(TFT_eSPI& t, const BackArt& a, int x0, int y0, float sc, uint32_t now) {
    const float ex = 15.5f, ey = 10.5f + a.lift;   // the electrode, in the art's own pixels (under his fez)
    const int floorY = riffFloor();
    const uint16_t COL[4] = { rgb(255, 146, 255), rgb(219, 109, 255), rgb(146, 146, 255), rgb(109, 219, 255) };
    for (uint8_t i = 0; i < 6; i++) {
        if (hash32(i * 7919u + now / 90u) % 7u == 0) continue;   // a flicker
        const float ang = i * 1.0472f + 0.6f * sinf(now * 0.0011f * (1.0f + 0.13f * i) + i * 1.7f);
        const float dx = cosf(ang), dy = sinf(ang);
        float r = 1.0f;
        while (r < 12.0f) { const uint8_t c = backIdx(a, (int)(ex + dx * r), (int)(ey + dy * r)); if (c < 2 || c > 5) break; r += 0.5f; }
        r -= 0.5f;
        int px = x0 + (int)(ex * sc), py = y0 + (int)(ey * sc);
        for (uint8_t k = 1; k <= 4; k++) {
            float j = 0.0f;
            if (k < 4) j = ((int)(hash32(i * 977u + k * 131u + now / 70u) % 5u) - 2) * 0.45f;   // the crackle
            const float rr = r * k / 4.0f;
            const int qx = x0 + (int)((ex + dx * rr - dy * j) * sc), qy = y0 + (int)((ey + dy * rr + dx * j) * sc);
            if (qy < floorY && py < floorY) t.drawLine(px, py, qx, qy, COL[k - 1]);
            px = qx; py = qy;
        }
        if (py < floorY) t.fillRect(px - 1, py - 1, 2, 2, rgb(219, 255, 255));   // where it touches the glass
    }
}
// His fez's tassel, hanging off its cord: still most of the time, and every
// seven seconds or so it swings, a couple of pixels, dying away.
void tassel(TFT_eSPI& t, int x0, int y0, float sc, uint32_t now, uint8_t seat) {
    const uint32_t P = 7000, SW = 1700, ph = (now + seat * 2300u) % P;
    float dx = 0;
    if (ph < SW) { const float f = ph / (float)SW; dx = 1.8f * (1.0f - f) * sinf(f * 6.2832f * 2.5f); }
    const int d = (int)(sc + 0.99f);
    auto dot = [&](float ax, int ay, uint16_t c) { t.fillRect(x0 + (int)(ax * sc), y0 + (int)(ay * sc), d, d, c); };
    const int C = BK_ROBOT_TASSEL_CORD;
    for (int i = 0; i < C; i++) dot(BK_ROBOT_TASSEL_X + dx * i / (float)C, BK_ROBOT_TASSEL_Y + i, rgb(146, 109, 0));   // the cord
    for (int i = C; i < C + 3; i++) { dot(BK_ROBOT_TASSEL_X + dx, BK_ROBOT_TASSEL_Y + i, rgb(182, 146, 0)); dot(BK_ROBOT_TASSEL_X + 1 + dx, BK_ROBOT_TASSEL_Y + i, rgb(146, 109, 0)); }
}
struct RowHead { int x, top; bool ok; };
bool s_alleyOk = true;   // she always has a seat: her art, or a cat's shadow
// The row, heads up against the screen. speaker leans in; react shakes.
int     s_rowSink = 0;      // the whole row sunk this far behind the seats (words on the screen to read)
uint8_t s_rowSkip = 0;   // seats left empty, by Who (the [sw] loop seats Squachy at the desk)
void castRow(TFT_eSPI& t, uint32_t now, int speaker, uint32_t reactUntil, uint32_t tt, RowHead* heads) {
    const int fy = riffFloor();
#if defined(SQW_AD_LAB)
    { static int lk = -1; if (lk < 0) { const char* e = getenv("SQUACHSIM_ROWLOOK"); lk = e ? atoi(e) : 5; } s_rowLook = (uint8_t)lk; }
#endif
    const uint16_t rim = s_rowLook >= 3 ? rgb(190, 180, 255) : s_rowLook == 1 ? rgb(150, 144, 220) : rgb(120, 116, 170);
    Pet::setShadowLook(s_rowLook, rim);
#if defined(SQW_AD_LAB)
    // SQUACHSIM_ROWCAP=1: the row in full colour, front on, on magenta and
    // with no seats, for the Back Row Editor to lift each one's pixels from.
    { static int cap = -1; if (cap < 0) { const char* e = getenv("SQUACHSIM_ROWCAP"); cap = e ? atoi(e) : 0; }   // 1-5: one seat alone, centred
      if (cap) {
        t.fillRect(0, fy - SY(120), W, SY(120), 0xF81F);
        if (cap >= 100) {   // a would-be viewer, for the Viewer Picker
            const int x = W / 2, k = (int)(2 * K + 0.5f);
            static const Costume MIX[] = { { O_WOLF, O_VOID }, { O_SHAMBLER, O_YZZERD }, { O_UNICORN, O_CHROME }, { O_ONE, O_9000 },
                                           { O_SHARK, O_CAPTAIN }, { O_PARKA, O_CAPTAIN }, { O_CAPTAIN, O_ONE }, { O_PLAIN, O_9000 } };
            if (cap < 200) Pet::drawCameo(t, (uint8_t)(cap - 100), x, fy, k, now, false, false);
            else if (cap < 300) squachy(t, wear((int8_t)(cap - 200)), x, fy, now, 1.3f, false, VP::NONE);
            else if (cap - 300 < (int)(sizeof(MIX) / sizeof(MIX[0]))) squachy(t, MIX[cap - 300], x, fy, now, 1.3f, false, VP::NONE);
            return;
        }
        for (uint8_t s2 = 0; s2 < SEAT_N; s2++) {
            if (s2 + 1 != cap) continue;
            const uint8_t who = SEAT_WHO[s2]; const int x = W / 2, k = (int)(2 * K + 0.5f);
            if (who == WH_SQUACHY) { squachy(t, wear(O_PLAIN), x, fy, now, 1.6f, false, VP::NONE); continue; }
            if (who == WH_KITTENS) {
                const int x0 = x - KITTENS_BACK_W * k / 2, y0 = fy - KITTENS_BACK_H * k;
                for (int y = 0; y < KITTENS_BACK_H; y++) for (int xx = 0; xx < KITTENS_BACK_W; xx++) {
                    const uint8_t b = KITTENS_BACK[(y * KITTENS_BACK_W + xx) >> 1], i = (xx & 1) ? (uint8_t)(b >> 4) : (uint8_t)(b & 15);
                    if (i) t.fillRect(x0 + xx * k, y0 + y * k, k, k, KITTENS_BACK_PAL[i]);
                }
                continue;
            }
            Pet::drawCameo(t, WHO_PET[who], x, fy, k, now, false, false);
        }
        return;
      } }
#endif
    for (uint8_t s = 0; s < SEAT_N; s++) {
        const uint8_t who = SEAT_WHO[s]; const int x0 = W * SEAT_X[s] / 320;
        if ((s_rowSkip >> who) & 1) continue;
        // Laughing, everyone bobs, each to a beat of their own so they never
        // move together: their own speed, height and head start.
        static const uint16_t BOB_MS[SEAT_N] = { 210, 170, 250, 190, 230 }, BOB_LAG[SEAT_N] = { 0, 90, 40, 130, 60 };
        static const uint8_t BOB_PX[SEAT_N] = { 2, 3, 2, 3, 2 };
        int bob = 0, hop = 0;   // hop: his fez, a beat behind him and a bit higher
        if (tt < reactUntil && (int)who != speaker) {
            const float ph = (float)((tt + BOB_LAG[s]) % BOB_MS[s]) / BOB_MS[s];
            bob = -(int)(BOB_PX[s] * K * sinf(ph * 3.14159f) + 0.5f);
            const float ph2 = (float)((tt + BOB_LAG[s] + BOB_MS[s] - 70) % BOB_MS[s]) / BOB_MS[s];
            hop = -(int)(BOB_PX[s] * 1.5f * K * sinf(ph2 * 3.14159f) + 0.5f) - bob;
        }
        // Talking: a small nod in time with the line. Now and then, each on a
        // clock of their own (never two at once): a shift in the seat, a
        // glance aside, a slump and back up. A pixel or two: a live room, not
        // a bouncing one.
        int nod = 0, dx = 0;
        if ((int)who == speaker) nod = -(int)(1.4f * K * fabsf(sinf((tt + BOB_LAG[s]) * 0.0095f)) + 0.5f);
        else if (tt >= reactUntil) {
            static const uint16_t FID_MS[SEAT_N] = { 9100, 12300, 7300, 14100, 10700 }, FID_AT[SEAT_N] = { 1800, 6100, 3900, 9800, 300 };
            const uint32_t ft = (tt + FID_AT[s]) % FID_MS[s], n = (tt + FID_AT[s]) / FID_MS[s];
            if (ft < 900) {
                const float e = sinf(ft / 900.0f * 3.14159f);
                switch ((n + s) % 3) {
                    case 0:  dx = (int)((((n >> 1) & 1) ? 1 : -1) * 1.5f * K * e + ((n >> 1) & 1 ? 0.5f : -0.5f)); break;   // a shift in the seat
                    case 1:  dx = (int)((((n >> 2) & 1) ? 2 : -2) * K * (ft < 700 ? 1.0f : e)); break;                       // a glance aside
                    default: nod = (int)(2 * K * e + 0.5f); break;                                                           // a slump, and back up
                }
            }
        }
        const int lean = ((int)who == speaker ? -2 : 0) + bob + nod + s_rowSink;
        const int x = x0 + dx;
        if (who == WH_SQUACHY) {
            // about the same of everyone shows over the seat backs: head and shoulders
            const float sc = 1.6f; const int by = fy - SY(19) + (int)(58 * sc * K) - SY(50) + lean;
            if (s_rowLook == 5) {   // from behind: his drawn back sits where he would
                const int top = drawBack(t, BK_SQUACHY, x, by - (int)(104 * K), K, true);
                heads[who] = { x0, top, true };
                continue;
            }
            squachyShadow(t, x, by, now, sc, (int)who == speaker, rim);
            heads[who] = { x0, by - (int)(58 * sc * K), true };
            continue;
        }
        static int petH[5] = { 0, 0, 0, 0, 0 };   // each pet's height, learned from the last frame
        const int k = (int)(2 * K + 0.5f);
        if (!petH[who]) petH[who] = 46 * k;
        const int by = fy - SY(19) + petH[who] - SY(42) + lean;
        int top = by - 46 * k;
        bool ok;
        static const BackArt* const BACKS[5] = { nullptr, &BK_ROBOT, &BK_VOID, &BK_MEATY, nullptr };   // by Who
        if (who == WH_KITTENS && s_rowLook >= 2) { top = kittensBack(t, x, by, k); ok = true; }
        else if (s_rowLook == 5 && BACKS[who]) {
            const BackArt& a = *BACKS[who]; const float sc = a.k == 2 ? (float)k : K;   // pet-sized art, or Squachy-sized
            // their top stands where every pet's does; a hat (lift) stands above it
            top = drawBack(t, a, x, fy - SY(19) - SY(42) + lean - (int)(a.lift * sc), sc, true); ok = true;
            // his void, 20 of his pixels across, centred at (29.5, 21) in his art
            if (who == WH_ROBOT) {   // the plasma inside his dome, then his fez on top of it
                plasma(t, a, x - (int)(a.w * sc / 2), top, sc, now);
                // His fez has a mind of its own: every so often it hops up off
                // the dome, or slides a little round it and back.
                int fx = 0, fy2 = 0;
                {
                    const uint32_t ft = (tt + 4700) % 11300, n = (tt + 4700) / 11300;
                    if (ft < 1000 && tt >= reactUntil) {
                        const float e = sinf(ft / 1000.0f * 3.14159f);
                        if (n & 1) fy2 = -(int)(4 * sc * fabsf(sinf(ft / 1000.0f * 6.28318f)) * (ft < 500 ? 1.0f : 0.4f) + 0.5f);   // a hop, and a little one
                        else       fx = (int)(((n >> 1) & 1 ? 2 : -2) * sc * e + ((n >> 1) & 1 ? 0.5f : -0.5f));                    // a slide, and back
                    }
                }
                drawBack(t, BK_FEZ, x + fx, top + hop + fy2, sc, true);
                tassel(t, x + fx - (int)(a.w * sc / 2), top + hop + fy2, sc, now, s);
            }
            if (who == WH_VOID) voidStars(t, x - (int)(a.w * sc / 2) + (int)(29.5f * sc), top + (int)(21 * sc), (int)(19 * sc), now, sc);
        }
        else ok = Pet::drawCameo(t, WHO_PET[who], x, by, k, now, (int)who == speaker && s_rowLook != 5, true, &top);
        if (!ok && who == WH_KITTENS) { top = catShadow(t, x, by, k); ok = true; }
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
constexpr uint8_t RK_ANY = 0xFF, RK_SHORT_TAG = 60, RK_SHORT_CAM = 61;
const Riff RIFFS[] = {
    { WH_SQUACHY, RK_ANY, "THE BUDGET RAN OUT RIGHT ABOUT... NOW." },
    { WH_KITTENS,   RK_ANY, "I'VE SEEN BETTER ACTING ON A FENCE AT 3 AM." },
    { WH_ROBOT,  RK_ANY, "RUNNING TIME: TOO LONG. CALCULATING HOW LONG." },
    { WH_VOID, RK_ANY, "I GIVE IT ZERO STARS. I ATE THEM." },
    { WH_MEATY,   RK_ANY, "I CAN BE AN IGLOO IF THIS GETS SCARY." },
    { WH_SQUACHY, RK_ANY, "BOOM MIC. UPPER LEFT. WAVE, LITTLE GUY." },
    { WH_KITTENS,   RK_ANY, "NINE LIVES AND I SPENT ONE ON THIS." },
    { WH_VOID, RK_ANY, "MORE HOLES THAN ME. AND I AM ONE." },
    { WH_SQUACHY, RK_ANY, "SOMEBODY POKE IT WITH A STICK. FOR SCIENCE." },
    { WH_ROBOT,  RK_ANY, "I CAN MAKE THIS INTO A PIE CHART." },
    { WH_MEATY,   RK_ANY, "IS THE MONSTER GONNA BE OK?" },
    { WH_SQUACHY, RK_ANY, "WHAT'S IN THE BRIEFCASE? A ROUTER. IT'S ALWAYS A ROUTER." },
    { WH_VOID, RK_ANY, "THE TENSION. I FEEL IT. I FEEL NOTHING ELSE." },
    { WH_SQUACHY, RK_ANY, "THIS CALLS FOR A BOOT. TO THE DOOR. ON A MOTORCYCLE." },
    { WH_ROBOT,  RK_ANY, "THE SEQUEL IS JUST THIS, BUT LOUDER." },
    { WH_KITTENS,   RK_ANY, "KNOCK IT OFF THE TABLE. THE WHOLE MOVIE." },
    { WH_SQUACHY, FT_WIFI,    "CHANNEL %C IS A MOSH PIT TONIGHT." },
    { WH_VOID, FT_WIFI,    "THREE ANTENNAS AND IT STILL CAN'T FIND THE PLOT." },
    { WH_MEATY,   FT_WIFI,    "IS THAT THE ONE MY MOM USES?" },
    { WH_KITTENS,   FT_WIFI,    "THE PASSWORD IS ON A STICKER. IT ALWAYS IS." },
    { WH_KITTENS,   FT_WIFI,    "WHO LEAVES WPS ON? WICKED LAZY, THAT'S WHO." },
    { WH_ROBOT,  FT_WIFI,    "HAVE YOU TRIED TURNING THE CITY OFF AND ON?" },
    { WH_SQUACHY, FT_TRACKER, "THAT TAG HAS BEEN BEHIND HIM FOR THREE BLOCKS. RUDE." },
    { WH_KITTENS,   FT_TRACKER, "I FOLLOW PEOPLE HOME TOO. BUT I GET FED." },
    { WH_KITTENS,   FT_TRACKER, "NEW ADDRESS, SAME PAYLOAD. CUTE." },
    { WH_MEATY,   FT_TRACKER, "MAYBE IT JUST WANTS A FRIEND." },
    { WH_ROBOT,  FT_TRACKER, "CHECK YOUR BAG. CHECK YOUR COAT. CHECK YOUR HAT." },
    { WH_SQUACHY, FT_DRONE,   "SIX DRONES. ONE FARMHOUSE. NO PERMITS." },
    { WH_KITTENS,   FT_DRONE,   "LITTLE BLINKING BIRDS. I WOULD." },
    { WH_MEATY,   FT_DRONE,   "ARE THEY STARS? THEY ARE NOT STARS." },
    { WH_VOID, FT_DRONE,   "HOVERING LIKE MY UNCLE AT A BUFFET." },
    { WH_SQUACHY, FT_CAMERA,  "THAT POLE HAS SEEN MORE CARS THAN A CAR WASH." },
    { WH_ROBOT,  FT_CAMERA,  "IT READ YOUR PLATE. I READ IT BACK. WE'RE FRIENDS." },
    { WH_KITTENS,   FT_CAMERA,  "IT NEVER BLINKS. RESPECT." },
    { WH_MEATY,   FT_CAMERA,  "SMILE. NO WAIT, DON'T." },
    { WH_SQUACHY, FT_HACKER,  "A DOLPHIN WITH A BADGE AND AN ATTITUDE. CON SEASON." },
    { WH_KITTENS,   FT_HACKER,  "IT OPENS GARAGE DOORS. I OPEN CUPBOARDS. SAME ENERGY." },
    { WH_KITTENS,   FT_HACKER,  "FIXED-CODE REMOTE. IN THIS DECADE. HUH." },
    { WH_VOID, FT_HACKER,  "HACK THE PLANET. OR AT LEAST THIS BEACH." },
    { WH_ROBOT,  FT_HACKER,  "SOMEBODY'S GOING ON THE WALL OF SHEEP." },
    { WH_SQUACHY, RK_SHORT_TAG, "HE'S NARRATING MY LIFE. I DIDN'T SIGN A RELEASE." },
    { WH_KITTENS,   RK_SHORT_TAG, "THE TAG IS SMILING. NEVER TRUST A SMILING TAG." },
    { WH_ROBOT,  RK_SHORT_TAG, "SAME TAG. THREE STOPS. I DID THE MATH. RUN." },
    { WH_MEATY,   RK_SHORT_TAG, "I LIKE MR. TAG. CAN WE KEEP HIM?" },
    { WH_VOID, RK_SHORT_TAG, "GOLLY. GEE. TECHNICOLOR. NO WAIT, IT'S GREY." },
    { WH_SQUACHY, RK_SHORT_CAM, "OFFICER POLE HAS ONE EYE AND A HARD DRIVE." },
    { WH_KITTENS,   RK_SHORT_CAM, "I SIT ON THOSE POLES. THEY'RE WARM. NOW I KNOW WHY." },
    { WH_MEATY,   RK_SHORT_CAM, "IS HE ON MY SIDE?" },
    { WH_ROBOT,  RK_SHORT_CAM, "PLATE LOGGED. THE DATABASE GROWS. I FEEL ILL." },
    { WH_VOID, RK_SHORT_CAM, "THIS FILM IS SPONSORED BY GREY." },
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
        if (RIFFS[i].who == WH_KITTENS && !s_alleyOk) continue;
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
int s_bubbleTopY = -1;   // >= 0: the remote's PLACE has the bubbles up here, over the film, not on the seats
void riffSay(TFT_eSPI& t, const char* line, const RowHead& h, const Guest* g, bool big) {
    char filled[96]; fillLine(line, g, filled, sizeof filled);
    if (s_swOn) {   // [sw]'s late movie: the same lines, flat, lowercase, white on black
        for (char* p = filled; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
        const int zz = TS, per = (W * 46 / 100) / (6 * zz);
        char ln[3][40]; int n = 0; const char* p = filled;
        while (*p && n < 3) {
            while (*p == ' ') p++;
            int len = (int)strlen(p), cut = len;
            if (len > per) { cut = per; while (cut > 0 && p[cut] != ' ') cut--; if (cut == 0) cut = per; }
            snprintf(ln[n++], sizeof ln[0], "%.*s", cut, p); p += cut;
        }
        int bw = 0; for (int i = 0; i < n; i++) { const int w = tw(t, ln[i], zz); if (w > bw) bw = w; }
        bw += SX(12); const int LH = 10 * zz, bh = n * LH + SY(8);
        const bool right = h.x <= W / 2; const int off = big ? SX(28) : SX(18);
        int x = right ? h.x + off : h.x - off - bw;
        if (x < 2) x = 2; if (x + bw > W - 2) x = W - 2 - bw;
        const int y = s_bubbleTopY >= 0 ? s_bubbleTopY : riffFloor() - SY(5) - bh;
        t.fillRect(x, y, bw, bh, 0);
        coverText(x, y, bw, bh);
        for (int i = 0; i < n; i++) txtC(t, x + bw / 2, y + SY(4) + i * LH, ln[i], C_WHITE, zz);
        return;
    }
    char b2[96]; snprintf(b2, sizeof b2, "%s", filled);
    // The remote's TEXT page sets its size; small by default (the 3.5in's
    // small round face was liked for the banter, 2026-12-19).
    const uint8_t code = sfPx(F_ROUND, bnPx());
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
    const int y = s_bubbleTopY >= 0 ? s_bubbleTopY : riffFloor() - SY(5) - bh;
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
namespace {
// The film breaking: a hole burns through, the lamp shows white, the leader
// counts it back in.
void burnHole(TFT_eSPI& t, float k) {
    const int cx = scrX() + scrW() * 58 / 100, cy = scrY() + SY(62), r = (int)(k * SY(120));
    t.fillCircle(cx, cy, r + SY(6), rgb(58, 26, 8)); t.fillCircle(cx, cy, r + SY(3), rgb(255, 138, 42)); if (r > 2) t.fillCircle(cx, cy, r, rgb(255, 246, 224));
}
void whiteLamp(TFT_eSPI& t, uint32_t segT) {
    const uint8_t fl = (uint8_t)(220 + unit(segT / 80) * 32); t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(fl, fl, (uint8_t)(fl - 10)));
    if ((segT / 120) & 1) t.drawFastVLine(scrX() + SX(40) + (int)(unit(segT / 120 + 5) * (scrW() - SX(80))), scrY(), scrB() - scrY(), rgb(120, 120, 116));
}
void leader(TFT_eSPI& t, uint32_t lt) {
    const int n = 3 - (int)(lt / 1000); const float a = (lt % 1000) / 1000.0f * 6.283f;
    const int cx = W / 2, cy = scrY() + SY(62), r = SY(58);
    t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(138, 132, 120));
    for (float q = 0; q < a; q += 0.05f) t.drawLine(cx, cy, cx + (int)(sinf(q) * r), cy - (int)(cosf(q) * r), rgb(90, 84, 72));
    t.drawCircle(cx, cy, SY(40), rgb(26, 26, 26)); t.drawCircle(cx, cy, SY(46), rgb(26, 26, 26));
    t.drawFastVLine(cx, scrY(), scrB() - scrY(), rgb(26, 26, 26)); t.drawFastHLine(scrX(), cy, scrW(), rgb(26, 26, 26));
    char d[4]; snprintf(d, sizeof d, "%d", n < 1 ? 1 : n);
    bigC(t, F_SHOUT, cx, cy - SY(16), d, SX(60), 36, rgb(17, 17, 17), rgb(230, 226, 214), rgb(90, 84, 72), 1);
}
void titleCardFor(TFT_eSPI& t, uint32_t segT, const char* kicker, const char* title, uint16_t col, uint16_t drop, const char* sub) {
    char ttl[64]; snprintf(ttl, sizeof ttl, "%s", title); char* l2 = strchr(ttl, '|'); if (l2) *l2++ = 0;
    plainC(t, F_NEWS, W / 2, scrY() + SY(10), kicker, scrW() - SX(10), 14, C_YEL);
    const int cap = (int)(30 * (0.6f + 0.4f * out3(prog(segT, 0, 400))));
    const int c1 = bigC(t, F_SHOUT, W / 2, scrY() + SY(34), ttl, scrW() - SX(16), cap, col, C_INK, drop, 2);
    if (l2) bigC(t, F_SHOUT, W / 2, scrY() + SY(34) + c1 + SY(8), l2, scrW() - SX(16), cap, col, C_INK, drop, 2);
    if (sub) plainC(t, F_NEWS, W / 2, stageB() - SY(14), sub, scrW() - SX(12), 11, rgb(154, 163, 199));
}
// The row says a line: a scripted beat, or the scheduler's cue.
struct RowLine { int who; const char* s; uint32_t react; };
} // namespace

// ---- SQUACHWATCH THEATER: a real film off the SD card (include/theater.h) ---------------------
// When the card has a reel, movie night is that film: a title card, the film
// on the screen (in the show's own clock, real time, whatever SPEED says),
// the riff file's lines from the back row, THE END. The segment's own clock
// is held at the start while the film runs, since a film is longer than any
// segment can be; a BREAKING that cuts in comes back to the film where it was.
namespace {
uint32_t s_filmRdSum = 0, s_filmMs = 0, s_filmLast = 0, s_filmTry = 0, s_filmLog = 0, s_filmDecSum = 0, s_filmEndAt = 0;
uint16_t s_filmDecN = 0;
uint8_t  s_filmFail = 0;
bool s_filmEnd = false;
// A game reel: playing a clip, stopped on its choices, or at an ending.
enum : uint8_t { G_PLAY, G_CHOOSE };
uint8_t  s_gState = G_PLAY;
uint32_t s_gChoiceAt = 0;
int16_t  s_gBtn[6][4];   // the choices' boxes on screen (x, y, w, h), for a tap; [4]: PLAY AGAIN, [5]: REWIND
uint8_t  s_gBtnN = 0;
bool     s_gAgain = false, s_gRew = false;
uint32_t s_gTapAt = 0;
uint8_t  s_gMash = 0;    // taps so far on a mashing choice
bool     s_gDown = false;   // a finger on the screen right now (uiSignalTouch), for hold to hide
int16_t  s_gFilm[4] = { 0, 0, 0, 0 };   // where the film is on screen (x, y, w, h), for its hidden spots
uint32_t s_gFxAt = 0;       // a search tap: the flashlight's circle, or a find
int16_t  s_gFxX = 0, s_gFxY = 0;
bool     s_gFxHit = false;
char     s_gFound[24] = "";
// A hold to hide is coming up or on: the tap that starts it isn't the remote's,
// and the 1.5 s hold that leaves the show doesn't count.
bool gameHoldNear() {
    const Theater::GameNode* g = Theater::game() ? Theater::gameNode() : nullptr;
    if (!g || g->holdFail < 0 || s_gState != G_PLAY || s_filmEnd) return false;
    const uint32_t ms = s_filmMs > g->start ? s_filmMs - g->start : 0;
    return ms + 3000 >= g->hold0 && ms < g->hold1 + 500;
}
// The choice clock, by the TEXT page's TIMERS: normal, hard (every choice
// timed, quicker), off (only a mashing one keeps its clock).
uint8_t gameTimer(const Theater::GameNode* g) {
    const uint8_t m = ShowMem::gameTimers();
    if (m == 3) return g->mash ? g->timer : 0;
    if (m == 2 && !g->mash) return g->timer ? (g->timer > 5 ? g->timer - 2 : 3) : 8;
    return g->timer;
}
void gameArrived(bool ok) {
    if (!ok) { s_filmEnd = true; s_filmEndAt = s_showClock; return; }
    const Theater::GameNode* g = Theater::gameNode();
    s_filmMs = g->start; s_gState = G_PLAY; s_gBtnN = 0; s_gAgain = false; s_gRew = false; s_gMash = 0; s_gFxAt = 0;
    if (g->endIdx >= 0) ShowMem::addGameEnd(Theater::title(), g->endIdx);
    Serial.printf("[theater] game: clip %d at %lu.%lu s, heat %d%s%s\n", Theater::gameAt(), (unsigned long)(s_filmMs / 1000), (unsigned long)(s_filmMs / 100 % 10),
                  Theater::gameHeat(), g->ending[0] ? ", ending " : "", g->ending);
}
void gameJump(int to) {
    if (to == 0) Theater::gameSeen(ShowMem::gameEnds(Theater::title()));   // a new run remembers the endings found
    gameArrived(Theater::gameGo(to));
}
void gameTake(int i) { gameArrived(Theater::gamePick(i)); }
uint32_t s_gBusyUntil = 0;   // a choice just taken, a mash, a hold just let go, a spot just tapped: taps stay the game's a moment
// A moment of tapping or holding: choices up, a hold coming or on, a hidden
// spot's window, or just after one. Taps then never open the remote (a
// missed button, a mash off the key, a finger lifted from a hold).
bool gameBusy(uint32_t now) {
    const Theater::GameNode* g = Theater::game() ? Theater::gameNode() : nullptr;
    if (!g || s_filmEnd) return false;
    if (s_gState == G_CHOOSE || s_gDown || gameHoldNear() || (int32_t)(s_gBusyUntil - now) > 0) return true;
    const uint32_t ms = s_filmMs > g->start ? s_filmMs - g->start : 0;
    for (int i = 0; i < g->spots; i++) if (ms + 1000 >= g->spot[i].t0 && ms < g->spot[i].t1 + 1000) return true;
    return false;
}
bool inBtn(int k, int x, int y) { return x >= s_gBtn[k][0] && x < s_gBtn[k][0] + s_gBtn[k][2] && y >= s_gBtn[k][1] && y < s_gBtn[k][1] + s_gBtn[k][3]; }
// A tap on a choice (or PLAY AGAIN / REWIND): true when it took one.
bool gameTap(int x, int y, uint32_t now) {
    if (!Theater::game() || !s_runN || s_run[s_idx].kind != Seg::BACKROW) return false;
    const Theater::GameNode* g = Theater::gameNode();
    const bool mash = g && s_gState == G_CHOOSE && g->mash && !s_filmEnd;
    if (now - s_gTapAt < (mash ? 90u : 300u)) return true;   // a bounce
    const bool busy = gameBusy(now);
    if (busy && (mash || s_gDown || gameHoldNear())) s_gBusyUntil = now + 1500;
    if (s_gRew && inBtn(5, x, y)) {
        s_gTapAt = now;
        if (Theater::gameRewind()) {
            const bool end = s_filmEnd;
            s_filmEnd = false; s_filmEndAt = 0; gameArrived(true);
            g = Theater::gameNode();
            s_filmMs = g->end > 80 ? g->end - 80 : g->end;   // straight back to the question
            s_gState = G_CHOOSE; s_gChoiceAt = now;
            Serial.printf("[theater] game: rewind to clip %d%s\n", Theater::gameAt(), end ? " from the end" : "");
        }
        return true;
    }
    if (s_gAgain && inBtn(4, x, y)) { s_gTapAt = now; s_filmEnd = false; s_filmEndAt = 0; gameJump(0); return true; }
    if (g && s_gState == G_PLAY && !s_filmEnd) {
        if (gameHoldNear()) return true;   // the finger going down for the hold
        // A tap on the film's top part (above the heads) searches it: a
        // flashlight circle, or a hidden spot found. Only in a game that has them.
        if (Theater::gameHasSpots() && s_gFilm[2] > 0 && x >= s_gFilm[0] && x < s_gFilm[0] + s_gFilm[2]
            && y >= s_gFilm[1] && y < s_gFilm[1] + s_gFilm[3] * 62 / 100) {
            s_gTapAt = now;
            const uint32_t ms = s_filmMs > g->start ? s_filmMs - g->start : 0;
            const int px = (x - s_gFilm[0]) * 280 / s_gFilm[2], py = (y - s_gFilm[1]) * 210 / s_gFilm[3];   // spots are in 280x210
            s_gFxAt = now ? now : 1; s_gFxX = (int16_t)x; s_gFxY = (int16_t)y; s_gFxHit = false;
            for (int i = 0; i < g->spots; i++) {
                const Theater::GameNode::Spot& sp = g->spot[i];
                if (ms + 150 < sp.t0 || ms > sp.t1 + 300) continue;   // a little give: small screen, fingers
                if (px < sp.x - 8 || px >= sp.x + sp.w + 8 || py < sp.y - 8 || py >= sp.y + sp.h + 8) continue;
                const bool fresh = Theater::gameGive(sp.flag);
                const int to = sp.to;
                snprintf(s_gFound, sizeof s_gFound, "%s", sp.name);
                Serial.printf("[theater] game: found %s (flag %u)%s\n", sp.name[0] ? sp.name : "a spot", (unsigned)sp.flag, fresh ? "" : ", had it");
                if (to >= 0) gameJump(to);
                s_gFxAt = now ? now : 1; s_gFxHit = true;
                break;
            }
            s_gBusyUntil = now + 1500;
            return true;
        }
    }
    // the bottom bar still opens the remote, except mid-mash or mid-hold
    const bool bar = y >= H - STRIP_H - SY(2) && !mash && !s_gDown && !gameHoldNear();
    if (!g || s_gState != G_CHOOSE) return busy && !bar;
    for (int i = 0; i < s_gBtnN && i < g->picks; i++)
        if (inBtn(i, x, y)) {
            s_gTapAt = now; s_gBusyUntil = now + 1500;
            if (mash) { if (++s_gMash < g->mash) return true; }
            gameTake(i); return true;
        }
    return !bar;   // a miss while choosing stays the game's
}
// The words in a box: as big as they fit, the board's letters, centred.
void gameLabel(TFT_eSPI& t, int x, int y, int w, int h, const char* s, uint16_t c) {
    const int L = (int)strlen(s);
    int z = 3; while (z > 1 && (L * 6 * z > w - 8 || 8 * z > h - 4)) z--;
    t.setTextFont(1); t.setTextSize(z); t.setTextColor(c);
    int n = L; while (n > 0 && n * 6 * z > w - 4) n--;
    t.setCursor(x + (w - n * 6 * z) / 2, y + (h - 8 * z) / 2 + 1);
    char buf[64]; snprintf(buf, sizeof buf, "%.*s", n, s); t.print(buf);
    t.setTextSize(1);
}
// The question and its choices over the film's lower half, with the clock
// running down under the question when it's timed.
void gameRewindKey(TFT_eSPI& t, int x, int y) {
    s_gRew = false;
    if (!Theater::gameCanRewind()) return;
    const int bw = SX(64), bh = SY(18);
    t.fillRoundRect(x, y, bw, bh, SY(4), C_INK);
    t.drawRoundRect(x, y, bw, bh, SY(4), C_CYAN);
    gameLabel(t, x, y, bw, bh, "REWIND", C_CYAN);
    s_gBtn[5][0] = (int16_t)x; s_gBtn[5][1] = (int16_t)y; s_gBtn[5][2] = (int16_t)bw; s_gBtn[5][3] = (int16_t)bh;
    s_gRew = true;
}
void gameChoices(TFT_eSPI& t, uint32_t now, int fx, int fy, int fw, int fh) {
    const Theater::GameNode* g = Theater::gameNode();
    if (!g) return;
    const int n = g->picks, pad = SX(6);
    const uint8_t secs = gameTimer(g);
    const int bh = (fh * 2 / 3 - SY(4)) / (n > 0 ? n : 1) - SY(4) < SY(34) ? (fh * 2 / 3 - SY(4)) / (n > 0 ? n : 1) - SY(4) : SY(34);
    int y = fy + fh - SY(4) - n * (bh + SY(4));
    // the question, on a dark bar over the buttons
    const int qh = SY(18);
    t.fillRect(fx, y - qh - SY(4), fw, qh, C_INK);
    char ask[64];
    if (g->mash) snprintf(ask, sizeof ask, "%s %u/%u", g->ask[0] ? g->ask : "TAP FAST!", s_gMash, g->mash);
    else snprintf(ask, sizeof ask, "%s", g->ask[0] ? g->ask : "WHAT NOW?");
    gameLabel(t, fx, y - qh - SY(4), fw, qh, ask, C_YEL);
    if (secs) {
        const uint32_t ms = (uint32_t)secs * 1000u, e = now - s_gChoiceAt;
        const int left = e >= ms ? 0 : (int)((uint64_t)(ms - e) * (fw - 4) / ms);
        t.fillRect(fx + 2, y - SY(4) - SY(3), fw - 4, SY(3), rgb(60, 10, 10));
        t.fillRect(fx + 2, y - SY(4) - SY(3), left, SY(3), C_RED);
    }
    s_gBtnN = 0;
    for (int i = 0; i < n; i++, y += bh + SY(4)) {
        const int bx = fx + pad, bw = fw - 2 * pad;
        const bool blink = secs && ((now / 250) & 1);
        const uint16_t fill = g->mash ? mix565(rgb(42, 36, 104), C_PINK, (float)s_gMash / (g->mash ? g->mash : 1)) : rgb(42, 36, 104);
        t.fillRoundRect(bx, y, bw, bh, SY(5), fill);
        t.drawRoundRect(bx, y, bw, bh, SY(5), blink ? C_RED : g->give[i] ? C_CYAN : C_PINK);
        gameLabel(t, bx, y, bw, bh, g->pick[i], C_WHITE);
        s_gBtn[i][0] = (int16_t)bx; s_gBtn[i][1] = (int16_t)y; s_gBtn[i][2] = (int16_t)bw; s_gBtn[i][3] = (int16_t)bh;
        s_gBtnN++;
    }
    // the heat, top left; REWIND, top right
    const int h = Theater::gameHeat();
    if (h > 0) {
        const int px = fx + SX(4), py = fy + SY(4), sq = SY(7);
        t.fillRect(px - 2, py - 2, SX(30) + 3 * (sq + 2) + 4, sq + 4, C_INK);
        t.setTextFont(1); t.setTextSize(1); t.setTextColor(C_RED); t.setCursor(px, py); t.print("HEAT");
        for (int k = 0; k < 3; k++) { const int x = px + SX(30) + k * (sq + 2); if (k < h) t.fillRect(x, py, sq, sq, C_RED); else t.drawRect(x, py, sq, sq, C_RED); }
    }
    gameRewindKey(t, fx + fw - SX(68), fy + SY(4));
}
// Over a game's film: the HOLD bar (before and during a hold to hide), the
// flashlight circle of a search tap, and the FOUND card of a hidden spot.
void gameFx(TFT_eSPI& t, uint32_t now, int fx, int fy, int fw, int fh) {
    const Theater::GameNode* g = Theater::gameNode();
    if (!g || s_gState != G_PLAY) return;
    const uint32_t ms = s_filmMs > g->start ? s_filmMs - g->start : 0;
    if (g->holdFail >= 0 && ms + 2500 >= g->hold0 && ms < g->hold1) {
        const int bh = SY(20), by = fy + SY(4), bx = fx + SX(8), bw = fw - SX(16);
        const bool on = ms >= g->hold0;
        t.fillRoundRect(bx, by, bw, bh, SY(4), C_INK);
        if (on) {
            const int k = (int)((uint64_t)(ms - g->hold0) * (bw - 4) / (g->hold1 - g->hold0));
            t.fillRoundRect(bx + 2, by + 2, k, bh - 4, SY(3), rgb(0, 70, 80));
        }
        const bool blink = !s_gDown && ((now / 200) & 1);
        t.drawRoundRect(bx, by, bw, bh, SY(4), blink ? C_RED : C_CYAN);
        gameLabel(t, bx, by, bw, bh, on ? (s_gDown ? "HOLD... DON'T MOVE" : "HOLD THE SCREEN!") : (s_gDown ? "KEEP HOLDING" : "HOLD THE SCREEN TO HIDE"), on ? C_WHITE : C_YEL);
    }
    if (!s_gFxAt) return;
    const uint32_t e = now - s_gFxAt;
    if (!s_gFxHit) {   // the flashlight: a ring that opens and fades
        if (e > 450) { s_gFxAt = 0; return; }
        const int r = SY(8) + (int)(e * SY(14) / 450);
        const uint16_t c = mix565(C_YEL, rgb(40, 30, 10), e / 450.0f);
        t.drawCircle(s_gFxX, s_gFxY, r, c); t.drawCircle(s_gFxX, s_gFxY, r - 1, c);
        return;
    }
    if (e > 1800) { s_gFxAt = 0; return; }
    // a find: a burst where the finger was, and its name on a card
    for (int k = 0; k < 8; k++) {
        static const int8_t dx[8] = { 10, 7, 0, -7, -10, -7, 0, 7 }, dy[8] = { 0, 7, 10, 7, 0, -7, -10, -7 };
        const int a = SY(4) + (int)(e < 400 ? e : 400) * SY(10) / 400, b = a + SY(5);
        t.drawLine(s_gFxX + dx[k] * a / 10, s_gFxY + dy[k] * a / 10, s_gFxX + dx[k] * b / 10, s_gFxY + dy[k] * b / 10, (k & 1) ? C_YEL : C_CYAN);
    }
    const int ch = SY(20), cy = fy + fh * 62 / 100 - ch - SY(4), cw = fw * 3 / 4, cx = fx + (fw - cw) / 2;
    t.fillRoundRect(cx, cy, cw, ch, SY(4), C_INK);
    t.drawRoundRect(cx, cy, cw, ch, SY(4), C_YEL);
    char s[40]; snprintf(s, sizeof s, "FOUND: %s", s_gFound[0] ? s_gFound : "SOMETHING");
    gameLabel(t, cx, cy, cw, ch, s, C_YEL);
}
inline uint16_t film565(uint8_t c) {
    const int r = c >> 5, g = (c >> 2) & 7, b = c & 3;
    return (uint16_t)(((r << 2 | r >> 1) << 11) | ((g << 3 | g) << 5) | (b << 3 | b << 1 | b >> 1));
}
struct FilmDst { TFT_eSPI* t; int x0, y0, cx0, cy0, cx1, cy1; int sw, sh, dw, dh; };   // sw > 0: blown up from sw x sh to dw x dh
// A film smaller than the screen is blown up to fill it (keeping its shape):
// each source row gets its share of rows, nearest pixel across. The first
// row of a share is drawn, the rest copied from it.
void filmSinkScaled(const FilmDst* d, int x, int y, int w, int h, const uint8_t* px) {
    const uint32_t step = ((uint32_t)d->sw << 16) / (uint32_t)d->dw;
    for (int r = 0; r < h; r++) {
        const int sy = y + r;
        const int Ya = d->y0 + sy * d->dh / d->sh, Yb = d->y0 + (sy + 1) * d->dh / d->sh;
        const uint8_t* row = px + r * w;
        int a = d->x0 + x * d->dw / d->sw, b = d->x0 + (x + w) * d->dw / d->sw;
        if (a < d->cx0) a = d->cx0;
        if (b > d->cx1) b = d->cx1;
        if (b <= a) continue;
        for (int Y = Ya; Y < Yb; Y++) {
            if (Y < d->cy0 || Y >= d->cy1) continue;
            const bool fb = s_fb && !s_pull && Y < s_fbH && b <= s_fbW;
            if (fb && Y > Ya && Ya >= d->cy0) { memcpy(s_fb + (size_t)Y * s_fbW + a, s_fb + (size_t)Ya * s_fbW + a, b - a); continue; }
            uint32_t acc = (uint32_t)(a - d->x0) * step;
            uint8_t* o = fb ? s_fb + (size_t)Y * s_fbW : nullptr;
            for (int X = a; X < b; X++, acc += step) {
                int k = (int)(acc >> 16) - x;
                if (k < 0) k = 0; else if (k >= w) k = w - 1;
                if (o) o[X] = row[k]; else d->t->drawPixel(X, Y, film565(row[k]));
            }
        }
    }
}
void filmSink(void* c, int x, int y, int w, int h, const uint8_t* px) {
    const FilmDst* d = (const FilmDst*)c;
    if (d->sw > 0 && d->dw > d->sw) { filmSinkScaled(d, x, y, w, h, px); return; }
    for (int r = 0; r < h; r++) {
        const int Y = d->y0 + y + r;
        if (Y < d->cy0 || Y >= d->cy1) continue;
        const uint8_t* row = px + r * w;
        int X0 = d->x0 + x, k0 = 0, k1 = w;
        if (X0 < d->cx0) k0 = d->cx0 - X0;
        if (X0 + k1 > d->cx1) k1 = d->cx1 - X0;
        if (k1 <= k0) continue;
        if (s_fb && !s_pull && Y < s_fbH && X0 + k1 <= s_fbW) memcpy(s_fb + Y * s_fbW + X0 + k0, row + k0, k1 - k0);   // the board: straight into its 8-bit frame
        else for (int k = k0; k < k1; k++) d->t->drawPixel(X0 + k, Y, film565(row[k]));
    }
}
// true when the theater has the segment; false for the drawn features.
// The film's own words across its top: white on a darkened bar, in the
// board's 6x8 letters, one line (two when it runs long). Picked in the
// Atom Dialogue Lab, 2026-12-19.
bool s_film16On = false;   // this frame's film goes to the panel in full colour: no darkening the frame under it
// fy is the bar's top; with a negative fy the bar sits with its bottom at -fy
// (the remote's PLACE, captions down over the heads).
void filmCaption(TFT_eSPI& t, int fx, int fy, int fw) {
    const char* c = Theater::captionAt(s_filmMs);
    if (!c) return;
    // The remote's CC key picks the size; the big panels start at twice.
    const int z = ccZ();
    if (z <= 0) return;   // the remote's TEXT page has them off
    int per = (fw - 8) / (6 * z); if (per > 63) per = 63;
    char l1[64] = "", l2[64] = "";
    const int L = (int)strlen(c);
    if (L <= per) snprintf(l1, sizeof l1, "%s", c);
    else {   // break at the last space that fits, the rest on a second line
        int cut = per; while (cut > 0 && c[cut] != ' ') cut--;
        if (cut <= 0) cut = per;
        snprintf(l1, sizeof l1, "%.*s", cut, c);
        const char* r = c + cut; while (*r == ' ') r++;
        snprintf(l2, sizeof l2, "%.*s", per, r);
    }
    const int lines = l2[0] ? 2 : 1, bh = lines * 10 * z + 6;
    if (fy < 0) fy = -fy - bh;
    if (s_fb && !s_pull && !s_film16On && fy + bh <= s_fbH) {   // a quarter as bright: the film still shows through
        for (int y = fy; y < fy + bh; y++) {
            uint8_t* p = s_fb + (size_t)y * s_fbW + fx;
            for (int x = 0; x < fw; x++) { const uint8_t v = p[x]; p[x] = (uint8_t)(((v >> 7) << 5) | (((v >> 4) & 1) << 2) | ((v >> 1) & 1)); }
        }
    } else t.fillRect(fx, fy, fw, bh, C_INK);
    t.setTextFont(1); t.setTextSize(z); t.setTextColor(C_WHITE);
    t.setCursor(fx + fw / 2 - (int)strlen(l1) * 3 * z, fy + 4); t.print(l1);
    if (l2[0]) { t.setCursor(fx + fw / 2 - (int)strlen(l2) * 3 * z, fy + 4 + 10 * z); t.print(l2); }
    t.setTextSize(1);
}

// The decoder's work area, lent from the frame's own rows under the screen
// (the curtains' foot and the strip, both painted again after), so a plain
// CYD needs no heap for it.
void filmWork(uint8_t*& work, size_t& workLen) {
    work = nullptr; workLen = 0;
    if (s_fb && !s_pull && s_fbH > scrB()) {
        uintptr_t p0 = (uintptr_t)(s_fb + (size_t)scrB() * s_fbW);
        const uintptr_t p1 = (uintptr_t)(s_fb + (size_t)s_fbH * s_fbW);
        p0 = (p0 + 3) & ~(uintptr_t)3;
        if (p1 > p0 && p1 - p0 >= 4096) { work = (uint8_t*)p0; workLen = p1 - p0; }   // all of it: work area + read buffer
    }
}
// Full colour (SQW_FILM16): the film's place filled with the key, and the
// picture handed to the push, which puts it wherever the key still is once
// everything else has drawn over it.
void film16(const FilmDst& d, int sx0, int sx1, int sb, int fw, int fh) {
#if SQW_FILM16
    if (const uint16_t* p16 = Theater::picture16()) {
        if (s_fb && !s_pull) {
            const int dw = d.dw, dh = d.dh;
            const int xa = d.x0 > sx0 ? d.x0 : sx0, xb = d.x0 + dw < sx1 ? d.x0 + dw : sx1;
            const int ya = d.y0 > 0 ? d.y0 : 0, yb = d.y0 + dh < sb ? d.y0 + dh : sb;
            if (xb > xa && xb <= s_fbW)
                for (int y = ya; y < yb && y < s_fbH; y++) memset(s_fb + (size_t)y * s_fbW + xa, FramePush::FILM_KEY, (size_t)(xb - xa));
            s_filmZ[0] = (int16_t)xa; s_filmZ[1] = (int16_t)ya; s_filmZ[2] = (int16_t)xb; s_filmZ[3] = (int16_t)yb; s_filmZOn = true;   // off the tape, or the key turns
            FramePush::setFilm({ p16, (int16_t)d.x0, (int16_t)d.y0, (int16_t)dw, (int16_t)dh, (int16_t)fw, (int16_t)fh });   // (the Tab5: tab5_blit.cpp)
            s_film16On = true;
        }
    }
#else
    (void)d; (void)sx0; (void)sx1; (void)sb; (void)fw; (void)fh;
#endif
}

bool theaterSeg(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    constexpr uint32_t T0 = 3200, HOLD = T0 + 2000, END_MS = 3600;
    if (s_swOn) return false;
    // Only a film or game picked on NOW SHOWING: otherwise the back row is the show's own.
    if (!s_filmWant) { if (Theater::ready()) Theater::close(); return false; }
    if (!Theater::ready()) {
        if (segT > 1500 || (s_filmTry && now - s_filmTry < 20000)) return false;   // looked at the card lately
        s_filmTry = now ? now : 1;
        if (!Theater::open()) return false;
    }
    const bool isGame = Theater::game();
    if (segT < T0) { s_filmMs = 0; s_filmEnd = false; s_filmEndAt = 0; s_filmLast = now; if (isGame) { s_gState = G_PLAY; s_gBtnN = 0; s_gAgain = false; s_gRew = false; Theater::gameSeen(ShowMem::gameEnds(Theater::title())); Theater::gameGo(0); s_filmMs = Theater::gameNode() ? Theater::gameNode()->start : 0; } }
    else if (!s_filmEnd && isGame) {
        // A game: each clip plays to its end, then runs on, stops on its
        // choices (the clock down if they're timed) or ends.
        const Theater::GameNode* g = Theater::gameNode();
        uint32_t dt = now - s_filmLast; if (dt > 400) dt = 0;
        if (!g) gameJump(0);
        else if (s_gState == G_PLAY) {
            s_filmMs += dt;
            const uint32_t cms = s_filmMs > g->start ? s_filmMs - g->start : 0;
            if (g->holdFail >= 0 && cms >= g->hold0 + 700 && cms < g->hold1 && !s_gDown) {   // let go: it heard you
                Serial.printf("[theater] game: let go at %lu.%lu s of the hold\n", (unsigned long)((cms - g->hold0) / 1000), (unsigned long)((cms - g->hold0) / 100 % 10));
                gameJump(g->holdFail);
            }
            else if (s_filmMs + 40 >= g->end) {
                s_filmMs = g->end > 80 ? g->end - 80 : g->end;   // its last frame stays up
                if (g->next >= 0) gameJump(g->next);
                else if (g->picks) { s_gState = G_CHOOSE; s_gChoiceAt = now; Serial.printf("[theater] game: clip %d asks %s (%u choices%s)\n", Theater::gameAt(), g->ask, g->picks, g->timer ? ", timed" : ""); }
                else { s_filmEnd = true; s_filmEndAt = s_showClock; }
            }
        } else if (gameTimer(g) && now - s_gChoiceAt >= (uint32_t)gameTimer(g) * 1000u) {
            if (g->late >= 0) gameJump(g->late); else gameTake(0);   // too slow: where it says, or the first choice
        }
        if (segT > HOLD) s_segStart = s_showClock - HOLD;   // the segment waits for the player
    }
    else if (!s_filmEnd) {
        uint32_t dt = now - s_filmLast; if (dt > 400) dt = 0;   // a stall, or the news cut in: the film waits
        s_filmMs += dt;
        if (s_filmMs >= Theater::lengthMs()) { s_filmEnd = true; s_filmEndAt = s_showClock; }
        else if (segT > HOLD) s_segStart = s_showClock - HOLD;   // hold the segment's clock while it runs
    }
    s_filmLast = now;
    // its length: held open while the film runs, then the end card's time
    const uint32_t endMs = isGame ? 15000u : END_MS;   // a game's ending waits for PLAY AGAIN
    if (!s_filmEnd) s_run[s_idx].ms = (uint16_t)(HOLD + endMs + 2000);
    else {
        const uint32_t e = s_showClock - s_filmEndAt; s_run[s_idx].ms = (uint16_t)(segT + (e >= endMs ? 0 : endMs - e));
        if (e >= endMs) s_filmWant = false;   // done: the show's own movie night goes on (the reel is let go next time round)
    }
    // The screen: the film's own width, centred, top to the heads' floor.
    // On the S3 boards a film smaller than that is blown up to fill it,
    // keeping its shape, so the curtains only take what its shape leaves
    // (a 320-wide film on the 3.5in's 480). The CYD shows it pixel for pixel.
    const int fw = Theater::width(), fh = Theater::height(), sb = scrB();
    int dw = fw, dh = fh;
    int capX = 0, capW = 0, capTop = 0;   // where the film is, for its captions and the PLACE key's bubbles
#if defined(SQW_S3) || defined(TAB5)
    if (fw > 0 && fh > 0) {
        if ((long)fw * sb <= (long)fh * W) { dh = sb; dw = fw * sb / fh; } else { dw = W; dh = fh * W / fw; }
        if (dw <= fw) { dw = fw; dh = fh; }
    }
#endif
    const int sx0 = dw < W ? (W - dw) / 2 : 0, sx1 = dw < W ? sx0 + dw : W;
    filmCurtains(t, now, sx0, sx1);
    const bool titleOn = segT < T0;
    {   const bool cl = clipOn(t, sx0, 0, sx1 - sx0, sb);
        t.fillRect(sx0, 0, sx1 - sx0, sb, titleOn || s_filmEnd ? rgb(22, 10, 34) : 0);
        if (!titleOn && !s_filmEnd) {
            FilmDst d = { &t, sx0 + (sx1 - sx0 - dw) / 2, (sb - dh) / 2, sx0, 0, sx1, sb, dw > fw ? fw : 0, fh, dw, dh };
            // The decoder's 4 KB work area, lent from the frame's own rows
            // under the screen: the curtains' foot and the strip, both
            // painted again below, so a plain CYD needs no heap for it.
            uint8_t* work = nullptr; size_t workLen = 0;
            filmWork(work, workLen);
            // A frame that won't read (the card busy, a slot taken) is skipped;
            // a dozen in a row and the reel is let go, to be looked for again.
            if (Theater::frame(s_filmMs, filmSink, &d, work, workLen)) s_filmFail = 0;
            else if (++s_filmFail >= 12) { s_filmFail = 0; Theater::close(); s_filmTry = now ? now : 1; }
            s_film16On = false;
#if SQW_FILM16
            // Full colour: the film's place filled with the key, and the
            // picture handed to the push, which puts it wherever the key
            // still is once everything else has drawn over it.
            film16(d, sx0, sx1, sb, fw, fh);
#endif
            s_filmDecSum += Theater::lastDecodeUs() / 100; s_filmRdSum += Theater::lastReadUs() / 100; s_filmDecN++;
            filmDust(t, now, d.x0, d.y0, dw, dh);
            s_gFilm[0] = (int16_t)d.x0; s_gFilm[1] = (int16_t)d.y0; s_gFilm[2] = (int16_t)dw; s_gFilm[3] = (int16_t)dh;
            if (isGame) gameFx(t, now, d.x0, d.y0, dw, dh);
            capX = d.x0 > sx0 ? d.x0 : sx0; capW = (d.x0 + dw < sx1 ? d.x0 + dw : sx1) - capX; capTop = d.y0 > 0 ? d.y0 : 0;
            if (textPlace() != 1) filmCaption(t, d.x0, capTop, dw);
            if (cl) t.resetViewport();
            if (work) {   // the curtains' foot back over what the decoder left there; the strip covers the rest
                const bool c2 = clipOn(t, 0, sb, W, riffFloor() - sb);
                filmCurtains(t, now, sx0, sx1);
                if (c2) t.resetViewport();
            }
        } else if (cl) t.resetViewport();
    }
    if (now - s_filmLog >= 5000 && s_filmDecN) {
        s_filmLog = now;
        Serial.printf("[theater] %lu.%lus: frame %lu.%lu ms avg (card %lu.%lu) over %u frames, heap %u free, %u largest\n",
                      (unsigned long)(s_filmMs / 1000), (unsigned long)(s_filmMs / 100 % 10),
                      (unsigned long)(s_filmDecSum / s_filmDecN / 10), (unsigned long)(s_filmDecSum / s_filmDecN % 10),
                      (unsigned long)(s_filmRdSum / s_filmDecN / 10), (unsigned long)(s_filmRdSum / s_filmDecN % 10), s_filmDecN,
                      (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        s_filmDecSum = 0; s_filmRdSum = 0; s_filmDecN = 0;
    }
    if (titleOn) {
        char ttl[64]; snprintf(ttl, sizeof ttl, "%s", Theater::title());
        // a long title breaks at its middle space
        const int L = (int)strlen(ttl);
        if (L > 12) { int best = -1; for (int i = 0; i < L; i++) if (ttl[i] == ' ' && (best < 0 || abs(i - L / 2) < abs(best - L / 2))) best = i; if (best > 0) ttl[best] = '|'; }
        // A film from before 1970 is "A REAL OLD ONE"; a newer one (Tears of Steel) is a free one.
        const int yr = atoi(Theater::year());
        char sub[40]; snprintf(sub, sizeof sub, "%s%sA REAL FILM. A %s ONE.", Theater::year(), Theater::year()[0] ? ". " : "", yr >= 1970 ? "FREE" : "REAL OLD");
        titleCardFor(t, segT, "SQUACHWATCH THEATER PRESENTS", ttl, C_PINK, rgb(90, 0, 60), sub);
    }
    s_gAgain = false;
    if (s_filmEnd && isGame && Theater::gameNode()) {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(26), "THE END", scrW() - SX(16), 26, C_YEL, C_INK, rgb(90, 60, 0), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(62), Theater::gameNode()->ending[0] ? Theater::gameNode()->ending : "YOU MADE IT", scrW() - SX(12), 14, C_PINK);
        const int bw = SX(150), bh = SY(30), bx = W / 2 - bw / 2, by = scrY() + SY(90);
        t.fillRoundRect(bx, by, bw, bh, SY(5), rgb(42, 36, 104));
        t.drawRoundRect(bx, by, bw, bh, SY(5), C_CYAN);
        gameLabel(t, bx, by, bw, bh, "PLAY AGAIN", C_WHITE);
        s_gBtn[4][0] = (int16_t)bx; s_gBtn[4][1] = (int16_t)by; s_gBtn[4][2] = (int16_t)bw; s_gBtn[4][3] = (int16_t)bh;
        s_gAgain = true;
        // the endings found so far, and one REWIND a run
        const uint32_t got = ShowMem::gameEnds(Theater::title()); int nGot = 0; for (int k = 0; k < Theater::gameEndings(); k++) nGot += got >> k & 1;
        char ef[32]; snprintf(ef, sizeof ef, "ENDINGS FOUND %d OF %d", nGot, Theater::gameEndings());
        plainC(t, F_NEWS, W / 2, by + bh + SY(10), ef, scrW() - SX(12), 10, C_CYAN);
        gameRewindKey(t, W / 2 - SX(32), by + bh + SY(28));
    } else if (s_filmEnd) {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(36), "THE END", scrW() - SX(16), 26, C_YEL, C_INK, rgb(90, 60, 0), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(76), Theater::endLine(), scrW() - SX(12), 12, rgb(154, 163, 199));
    }
    RowLine rl = { -1, nullptr, 0 };
    int who = -1;
    const bool choosing = isGame && s_gState == G_CHOOSE && !s_filmEnd && !titleOn && capW > 0;
    if (!titleOn && !s_filmEnd && !choosing) { const char* s = Theater::riffAt(s_filmMs, &who); if (s && who >= 0) rl = { who, s, 0 }; }   // choosing: the gang keeps quiet
    else if (s_filmEnd) rl = { WH_SQUACHY, "BEST MOVIE WE'VE SEEN ALL CENTURY.", 0 };
    RowHead heads[5] = {};
    {   // Words on the screen (a title card, a filmed scene, THE END): the row
        // sinks behind the seat backs so they can be read, and comes back up.
        static float duck = 0; static uint32_t dl = 0;
        const bool want = titleOn || s_filmEnd || Theater::clearAt(s_filmMs);
        const float st = dl && now - dl < 200 ? (now - dl) / 280.0f : 1.0f; dl = now;
        duck = want ? (duck + st > 1 ? 1 : duck + st) : (duck - st < 0 ? 0 : duck - st);
        s_rowSink = (int)(duck * duck * (3 - 2 * duck) * SY(40) + 0.5f);
    }
    castRow(t, now, rl.who, rl.react, segT, heads);
    s_rowSink = 0;
    popcorn(t, segT);
    char crawl[112]; snprintf(crawl, sizeof crawl, isGame ? "# SQUACHWATCH THEATER  # %s  # YOU PICK WHAT HAPPENS  # TAP THIS BAR FOR THE REMOTE  " : "# SQUACHWATCH THEATER  # %s  # TAP ANYWHERE FOR THE REMOTE  ", Theater::title());
    strip(t, eng, now, "THEATER", crawl, C_YEL);
    // The remote's PLACE: 1 has the captions just over the tallest head and
    // the bubbles up top; 2 has the bubbles up top under the captions' room.
    const int place = textPlace();
    if (place == 1 && capW > 0 && !titleOn && !s_filmEnd) {
        int top = riffFloor(); for (const RowHead& hd : heads) if (hd.ok && hd.top < top) top = hd.top;
        filmCaption(t, capX, -(top - SY(2)), capW);
    }
    if (place != 0 && capW > 0) s_bubbleTopY = capTop + (place == 2 ? 2 * 10 * ccZ() + 6 : 0) + SY(4);
    if (rl.s && rl.who >= 0 && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], nullptr, rl.who == WH_SQUACHY);
    s_bubbleTopY = -1;
    if (choosing) {   // the choices end just over the tallest head, so nothing sits on them
        int bot = sb; for (const RowHead& hd : heads) if (hd.ok && hd.top - SY(3) < bot) bot = hd.top - SY(3);
        if (bot - capTop < (sb - capTop) * 3 / 4) bot = capTop + (sb - capTop) * 3 / 4;   // never squeezed under three quarters of the film
        gameChoices(t, now, capX, capTop, capW, bot - capTop);
    }
    else s_gBtnN = 0;
    return true;
}
} // namespace

void segBackRow(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    if (theaterSeg(t, eng, now, segT)) return;
    const Feature f = riffFeature(); const Guest* g = f.guest >= 0 ? &s_guest[f.guest] : nullptr;
    curtains(t, now);
    constexpr uint32_t T0 = 3200, END = BACKROW_MS - 2600;
    // Now and then the film snaps: the movie's own clock stops while it's out.
    const bool snap = s_forceMovie >= 0 ? s_forceSnap : hash32(s_loop * 41u + 7) % 4 == 0 && f.base != MV_FLASH99 && f.base != MV_CABLE;   // their endings are the joke
    constexpr uint32_t SNAP_A = 18000, BURN = 1200, WHITE = 2600, LEAD = 3000, SNAP_B = SNAP_A + BURN + WHITE + LEAD;
    const bool titleOn = segT < T0, endOn = segT >= END, inSnap = snap && segT >= SNAP_A && segT < SNAP_B;
    const uint32_t tt = titleOn ? 0 : (snap && segT >= SNAP_B) ? segT - T0 - (SNAP_B - SNAP_A) : (snap && segT >= SNAP_A) ? SNAP_A - T0 : segT - T0;
    MovieLabel lab = { nullptr, 0, 0 };
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        if (titleOn || endOn) t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(22, 10, 34));
        else if (inSnap && segT >= SNAP_A + BURN + WHITE) leader(t, segT - SNAP_A - BURN - WHITE);
        else if (inSnap && segT >= SNAP_A + BURN) whiteLamp(t, segT);
        else {
            lab = playMovie(t, f.movie, tt, g, f.base);
            if (MV_BOOM[f.movie] && !inSnap) boomMic(t, tt, MV_BOOM[f.movie], scrX() + scrW() * (int)(28 + (s_loop % 3) * 22) / 100);
            if (inSnap) burnHole(t, prog(segT, SNAP_A, SNAP_A + BURN));
            clapper(t, tt, 47 + s_loop % 50);
        }
        if (!titleOn && !endOn) filmDust(t, now);
        if (cl) t.resetViewport();
    }
    if (titleOn) {
        char ttl[64]; featureTitle(f, g, ttl, sizeof ttl);
        titleCardFor(t, segT, f.part > 1 ? "TONIGHT: A SEQUEL NOBODY ASKED FOR" : "TONIGHT ON THE BACK ROW", ttl, C_PINK, rgb(90, 0, 60), f.base == MV_BLOB ? "BASED ON THIS VERY ROOM" : f.base == MV_QUIET ? "NOTHING WAS DETECTED. WE MADE A MOVIE ANYWAY." : nullptr);
    }
    if (endOn) {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(36), "WE'LL BE RIGHT BACK", scrW() - SX(16), 26, C_YEL, C_INK, rgb(90, 60, 0), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(76), "DON'T TOUCH THAT DIAL. OR DO. IT'S YOUR BOARD.", scrW() - SX(12), 12, rgb(154, 163, 199));
    }
    // the row's line: the snap's own, the movie's script, or the old features' mix
    RowLine rl = { -1, nullptr, 0 };
    if (inSnap && segT >= SNAP_A + BURN) rl = segT < SNAP_A + BURN + WHITE ? RowLine{ WH_VOID, "WHO'S ON PROJECTOR?!", 0 } : RowLine{ WH_MEATY, "I WAS NEAR IT. NOT INVOLVED.", 0 };
    else if (snap && segT >= SNAP_B + 300 && segT < SNAP_B + 3300) rl = { WH_SQUACHY, "WE'RE BACK. NOBODY SAW ANYTHING.", 0 };
    else if (!titleOn && !endOn && !inSnap) {
        const Script* sc = f.movie >= MV_GLASSES ? scriptFor(f.movie) : nullptr;
        const uint32_t until = (snap ? SNAP_A : END - 200) - T0;
        if (sc) {
            if (tt < until) { const Beat* b = scriptAt(sc, tt, until); if (b) rl = { b->who, b->s, 0 }; }
            rl.react = scriptReact(sc, tt, until) ? segT + 500 : 0;
        } else {
            const uint32_t key = 0xB0000000u ^ (s_loop * 97u + f.movie * 7u + (uint32_t)(f.guest + 1));
            schedule(key, f.movie, true, 5, 3800, 900, snap ? SNAP_A - 200 : BACKROW_MS - 2800);
            const Cue* cur = cueAt(segT); if (cur) rl = { RIFFS[cur->riff].who, RIFFS[cur->riff].s, 0 };
            rl.react = reactAt(segT);
        }
    }
    RowHead heads[5] = {};
    castRow(t, now, rl.who, rl.react, segT, heads);
    if (f.movie == MV_BRIDE && !titleOn && !endOn && !inSnap) brideLabel(t, tt);
    if (lab.s && !titleOn && !endOn && !inSnap && tt >= 1500) lblC(t, lab.x, lab.y < scrY() + SY(10) ? scrY() + SY(10) : lab.y, lab.s, C_WHITE, SX(140));
    popcorn(t, segT);
    char crawl[112]; snprintf(crawl, sizeof crawl, "# MOVIE NIGHT ON THE BACK ROW  # %s  # TAP ANYWHERE FOR THE REMOTE  ", MV_CRAWL[f.movie]);
    if (s_swOn) { s_swDress = true; strip(t, eng, now, "[sw]", "the late movie. nobody here picked it.", C_WHITE); s_swDress = false; }
    else strip(t, eng, now, "MOVIE", crawl, C_YEL);
    if (rl.s && rl.who >= 0 && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], g, rl.who == WH_SQUACHY);
}

// ---- THE CREATURE DOUBLE FEATURE: two creature features, a host, an intermission ----------------
namespace {
uint8_t s_creatureN = 0; uint32_t s_creatureLoop = 0xFFFFFFFFu;
// The host's set: a crypt in purple, candles, a coffin, the host in the middle.
void hostSet(TFT_eSPI& t, uint32_t now, uint32_t lt, const char* line) {
    const int gy = mGy();
    skyBand(t, scrY(), gy, rgb(30, 10, 46), rgb(70, 24, 80));
    for (int y = scrY(); y < gy; y += SY(12)) for (int x = scrX() + ((y / SY(12)) & 1) * SX(12); x < scrX() + scrW(); x += SX(24)) t.drawRect(x, y, SX(23), SY(11), rgb(50, 20, 66));
    t.fillRect(scrX(), gy, scrW(), scrB() - gy, rgb(20, 8, 26));
    for (int i = 0; i < 2; i++) {   // the candelabras
        const int cx = i ? scrX() + scrW() - SX(34) : scrX() + SX(34);
        t.fillRect(cx - 1, gy - SY(40), 3, SY(40), rgb(160, 130, 60)); t.fillRect(cx - SX(12), gy - SY(40), SX(25), 2, rgb(160, 130, 60));
        for (int k = -1; k <= 1; k++) { const int x = cx + k * SX(12); t.fillRect(x - 1, gy - SY(50), 3, SY(10), rgb(240, 236, 220)); t.fillCircle(x, gy - SY(52) + (int)(sinf(now / 90.0f + k) * 1), SY(2), rgb(255, 200, 80)); }
    }
    t.fillTriangle(scrX() + scrW() - SX(90), gy, scrX() + scrW() - SX(80), gy - SY(52), scrX() + scrW() - SX(64), gy, rgb(70, 40, 24));   // the coffin, on end
    for (int i = 0; i < 6; i++) { const int x = scrX() + (int)(fmodf(now / 40.0f + i * 61, (float)scrW())), y = gy - SY(4) + (int)(sinf(now / 500.0f + i) * 2); t.fillEllipse(x, y, SX(22), SY(4), rgb(110, 90, 130)); }   // fog
    const int hx = scrX() + scrW() * 22 / 100;
    squachy(t, CAST_HOST_GHOUL, hx, gy + SY(6), now, 1.35f, true, lt > 2500 ? VP::POINT : VP::NONE, lt < 1800);
    if (line) bubble(t, line, Spk{ hx, gy + SY(6), 1.35f }, -1);
}
const char* const HOST_IN[3]  = { "GOOD EVENING.|TWO FEATURES.|CHECK YOUR POCKETS.", "WELCOME BACK,|CREEPS. THE DEAD|ARE BEEPING.", "TONIGHT'S FILMS|WERE FOUND IN|A BACKPACK." };
const char* const HOST_OUT[3] = { "SLEEP WELL.|CHECK UNDER THE|BED FOR BLUETOOTH.", "SAME CRYPT.|SAME TIME. BRING|A FARADAY BAG.", "GOOD NIGHT.|THE TAG IS STILL|IN YOUR POCKET." };
} // namespace

void segCreature(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    if (s_creatureLoop != s_loop) { s_creatureLoop = s_loop; s_creatureN++; }
    uint8_t a = MV_CREATURE0 + (uint8_t)((s_creatureN * 2) % CREATURE_N), b = MV_CREATURE0 + (uint8_t)((s_creatureN * 2 + 1) % CREATURE_N);
    if (s_forceMovie >= MV_CREATURE0 && s_forceMovie < MV_N) { a = (uint8_t)s_forceMovie; b = MV_CREATURE0 + (uint8_t)((a - MV_CREATURE0 + 1) % CREATURE_N); }
    constexpr uint32_t HOST = 5000, FLEN = 17000, TL = 2200, INT = HOST + FLEN, INTLEN = 4000, FB = INT + INTLEN, OUT = FB + FLEN;
    curtains(t, now);
    const bool host = segT < HOST || segT >= OUT, intermission = segT >= INT && segT < FB;
    const uint8_t m = segT < INT ? a : b; const uint32_t fs = segT < INT ? HOST : FB, ft = segT - fs;
    const bool title = !host && !intermission && ft < TL;
    const uint32_t tt = title || host || intermission ? 0 : ft - TL;
    MovieLabel lab = { nullptr, 0, 0 };
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        if (host) hostSet(t, now, segT < HOST ? segT : segT - OUT, nullptr);
        else if (intermission) {
            t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(26, 12, 8));
            for (int i = 0; i < scrW(); i += SX(20)) t.fillCircle(scrX() + i + SX(10), scrY() + SY(4), SY(3), ((i / SX(20) + (now / 300)) & 1) ? C_YEL : rgb(120, 80, 20));
            const int tx = W / 2, ty = stageB() - SY(4);
            pet(t, Squachy::PetId::TOASTER, tx, ty, now, true, (int)(2 * K + 0.5f));
            const float q = (float)((segT - INT) % 1200) / 1200.0f; const int sy = ty - SY(46) - (int)(sinf(q * 3.14159f) * SY(30));
            t.fillRect(tx - SX(8), sy, SX(16), SY(14), rgb(214, 160, 90)); t.drawRect(tx - SX(8), sy, SX(16), SY(14), rgb(120, 70, 30));
        } else if (title) t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(10, 20, 10));
        else { lab = playMovie(t, m, tt, nullptr, m); if (MV_BOOM[m]) boomMic(t, tt, MV_BOOM[m], scrX() + scrW() * 40 / 100); clapper(t, tt, 13 + s_creatureN); }
        if (!host) filmDust(t, now);
        if (cl) t.resetViewport();
    }
    if (title) titleCardFor(t, ft, segT < INT ? "CREATURE DOUBLE FEATURE: PART ONE" : "CREATURE DOUBLE FEATURE: PART TWO", MV_TITLES[m][0], rgb(154, 255, 106), rgb(20, 70, 10), nullptr);
    if (intermission) {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(16), "INTERMISSION", scrW() - SX(16), 26, C_YEL, C_INK, rgb(90, 60, 0), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(52), "TOAST IS NOW BEING SERVED IN THE LOBBY", scrW() - SX(12), 12, rgb(255, 220, 160));
    }
    // the row, and the host's words
    RowLine rl = { -1, nullptr, 0 };
    if (!host && !intermission && !title) {
        const Script* sc = scriptFor(m); const uint32_t until = FLEN - TL - 300;
        const Beat* bt = scriptAt(sc, tt, until); if (bt) rl = { bt->who, bt->s, 0 };
        rl.react = scriptReact(sc, tt, until) ? segT + 500 : 0;
    } else if (intermission && segT >= INT + 600 && segT < INT + 3400) rl = { WH_VOID, "TOAST, FROM THE VOID. STILL WARM. SOMEHOW.", 0 };
    RowHead heads[5] = {};
    castRow(t, now, rl.who, rl.react, segT, heads);
    if (m == MV_BRIDE && !host && !intermission && !title) brideLabel(t, tt);
    if (lab.s && !host && !intermission && !title && tt >= 1500) lblC(t, lab.x, lab.y < scrY() + SY(10) ? scrY() + SY(10) : lab.y, lab.s, C_WHITE, SX(140));
    if (host) {   // the host talks over the screen, a bubble kept off his face
        const uint32_t lt = segT < HOST ? segT : segT - OUT;
        const uint8_t k = (uint8_t)(s_creatureN % 3);
        if (lt > 400) { s_bubbleMaxR = 0; const int hx = scrX() + scrW() * 22 / 100; bubble(t, segT < HOST ? HOST_IN[k] : HOST_OUT[k], Spk{ hx, mGy() + SY(6), 1.35f }, hx + SX(24)); }
    }
    strip(t, eng, now, "CREATURE", "# THE CREATURE DOUBLE FEATURE  # TWO FEATURES, ONE CRYPT  # TAP ANYWHERE FOR THE REMOTE  ", rgb(154, 255, 106));
    if (rl.s && rl.who >= 0 && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], nullptr, rl.who == WH_SQUACHY);
}

// ---- COMING ATTRACTIONS: quick cuts from movies yet to air ----------------------------------------
void segTrailer(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    static const uint8_t POOL[] = { MV_MUMMY, MV_GLASSES, MV_BLOB, MV_PASSWORD, MV_WOLF, MV_DOORBELL, MV_BRIDE, MV_GUESTNET, MV_MOTH, MV_LORA };
    static const char* const TAG[4] = { "THIS WINTER...", "ONE BOARD...", "ONE ROOM...", "NO REFUNDS." };
    constexpr uint32_t CUT = 2200;
    curtains(t, now);
    const uint32_t i = segT / CUT;
    const uint8_t m = POOL[(s_loop / 3 * 3 + i) % sizeof POOL];
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        if (i < 4) { playMovie(t, m, 7000 + segT % CUT, nullptr, m); if (segT % CUT < 90) t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), C_BLACK); }
        else t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(22, 10, 34));
        filmDust(t, now);
        if (cl) t.resetViewport();
    }
    if (i < 4) {
        bar(t, scrX(), stageB() - SY(30), scrW(), SY(26), rgb(6, 4, 10));
        bigC(t, F_SHOUT, W / 2, stageB() - SY(26), TAG[i], scrW() - SX(16), 18, C_YEL, C_INK, rgb(90, 60, 0), 1);
    } else {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(24), "COMING SOON", scrW() - SX(16), 30, C_PINK, C_INK, rgb(90, 0, 60), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(70), "TO A THEATER NEAR YOUR POCKET", scrW() - SX(12), 13, rgb(200, 200, 224));
    }
    RowLine rl = { -1, nullptr, 0 };
    if (segT >= 2400 && segT < 5200) rl = { WH_MEATY, "I'D WATCH ALL OF THOSE. I HAVE NO CHOICE.", 0 };
    else if (segT >= 6400 && segT < 9000) rl = { WH_KITTENS, "I'LL BE BUSY THAT NIGHT.", 0 };
    RowHead heads[5] = {};
    castRow(t, now, rl.who, (segT % 4000) > 3700 ? segT + 300 : 0, segT, heads);
    strip(t, eng, now, "PREVIEWS", "# COMING ATTRACTIONS  # THE FEATURE IS NEXT  # PLEASE SILENCE YOUR PAGERS  ", C_YEL);
    if (rl.s && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], nullptr, rl.who == WH_SQUACHY);
}

// ---- THE SERIAL: THE TAG STRIKES BACK, a chapter a movie night, in black and white --------------
namespace {
struct Chapter { const char* name; const char* cliff; };
const Chapter CHAPTERS[6] = {
    { "THE TAG ARRIVES",       "IT WAS IN HIS POCKET|ALL ALONG." },
    { "THE BUS STOP",          "THE BUS NEVER CAME.|THE TAG DID." },
    { "THE LAUNDROMAT",        "IT SURVIVED|THE SPIN CYCLE." },
    { "THE STAKEOUT",          "HE HID IN A BOX.|THE BOX BEEPED." },
    { "THE LAST BEEP",         "HE PULLED THE BATTERY.|...OR DID HE?" },
    { "THE TAG RETURNS AGAIN", "IT FOLLOWED HIM|BACK TO CHAPTER ONE." },
};
uint8_t s_chapter = 0; uint32_t s_chapterLoop = 0xFFFFFFFFu;
} // namespace

void segSerial(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    if (s_chapterLoop != s_loop) { s_chapterLoop = s_loop; s_chapter = (uint8_t)((s_chapter + 1) % 6); }
    const uint8_t ch = s_chapter, prev = (uint8_t)((ch + 5) % 6);
    constexpr uint32_t RECAP = 3200, CARD = 5800, CLIFF = 19400;
    curtains(t, now);
    s_greyX0 = scrX(); s_greyX1 = scrX() + scrW(); s_greyY0 = scrY(); s_greyY1 = scrB();
    const bool movie = segT >= CARD && segT < CLIFF;
    const uint32_t tt = movie ? segT - CARD : 0;
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        if (movie) {
            mTag(t, tt + ch * 1500);
            const int gy = stageB() + SY(2);
            if (ch == 1) { t.fillRect(scrX() + SX(200), gy - SY(50), SX(3), SY(50), rgb(40, 40, 40)); t.fillRect(scrX() + SX(192), gy - SY(60), SX(20), SY(12), rgb(200, 200, 200)); }   // the bus stop
            if (ch == 2) for (int i = 0; i < 3; i++) { const int x = scrX() + SX(60) + i * SX(70); t.fillRect(x, gy - SY(40), SX(34), SY(40), rgb(210, 210, 210)); t.fillCircle(x + SX(17), gy - SY(22), SY(10), rgb(60, 60, 70)); }   // washers
            if (ch == 3) { const int bx = scrX() + scrW() - SX(70); t.fillRect(bx, gy - SY(36), SX(44), SY(36), rgb(150, 120, 80)); if ((tt % 2000) < 400) lblC(t, bx + SX(22), gy - SY(46), "BEEP", C_WHITE, SX(60)); }
            clapper(t, tt, ch + 1);
        } else t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), segT < RECAP ? rgb(30, 28, 24) : rgb(17, 17, 17));
        filmDust(t, now);
        if (cl) t.resetViewport();
    }
    if (segT < RECAP) {
        plainC(t, F_NEWS, W / 2, scrY() + SY(12), "PREVIOUSLY, ON THE TAG STRIKES BACK...", scrW() - SX(12), 12, rgb(232, 216, 176));
        char c[48]; snprintf(c, sizeof c, "%s", CHAPTERS[prev].cliff); char* l2 = strchr(c, '|'); if (l2) *l2++ = 0;
        const int c1 = plainC(t, F_BLOCK, W / 2, scrY() + SY(40), c, scrW() - SX(16), 18, rgb(232, 216, 176));
        if (l2) plainC(t, F_BLOCK, W / 2, scrY() + SY(40) + c1 + SY(6), l2, scrW() - SX(16), 18, rgb(232, 216, 176));
    } else if (segT < CARD) {
        plainC(t, F_NEWS, W / 2, scrY() + SY(12), "THE BACK ROW SERIAL", scrW() - SX(12), 12, rgb(232, 216, 176));
        bigC(t, F_BLOCK, W / 2, scrY() + SY(32), "THE TAG STRIKES BACK", scrW() - SX(16), 24, rgb(236, 236, 236), C_INK, rgb(60, 60, 60), 1);
        char c[40]; snprintf(c, sizeof c, "CHAPTER %d: %s", ch + 1, CHAPTERS[ch].name);
        plainC(t, F_NEWS, W / 2, scrY() + SY(78), c, scrW() - SX(12), 13, rgb(232, 216, 176));
    } else if (!movie) {
        char c[48]; snprintf(c, sizeof c, "%s", CHAPTERS[ch].cliff); char* l2 = strchr(c, '|'); if (l2) *l2++ = 0;
        const int c1 = plainC(t, F_BLOCK, W / 2, scrY() + SY(14), c, scrW() - SX(16), 18, rgb(232, 216, 176));
        if (l2) plainC(t, F_BLOCK, W / 2, scrY() + SY(14) + c1 + SY(6), l2, scrW() - SX(16), 18, rgb(232, 216, 176));
        const int ty = scrY() + SY(14) + 2 * c1 + SY(18);
        const int c2 = bigC(t, F_SHOUT, W / 2, ty, "TO BE CONTINUED...", scrW() - SX(16), 22, C_YEL, C_INK, rgb(90, 60, 0), 1);
        char n[40]; snprintf(n, sizeof n, "NEXT TIME: %s", CHAPTERS[(ch + 1) % 6].name);
        plainC(t, F_NEWS, W / 2, ty + c2 + SY(10), n, scrW() - SX(12), 11, rgb(190, 190, 200));
    }
    RowLine rl = { -1, nullptr, 0 };
    if (movie && tt >= 1800 && tt < 4800) rl = { WH_MEATY, "WILL HE MAKE IT? HE WILL NOT.", 0 };
    else if (movie && tt >= 6200 && tt < 9000) rl = { WH_KITTENS, "TUNE IN NEXT TIME FOR MORE WALKING.", 0 };
    else if (movie && tt >= 10200 && tt < 13000) rl = { WH_ROBOT, "CLIFF: TALL. HANGING: YES. SCIENCE: NO.", 0 };
    else if (segT >= CLIFF + 600 && segT < CLIFF + 3600) rl = { WH_SQUACHY, "I HAVE TO KNOW WHAT HAPPENS.", 0 };
    RowHead heads[5] = {};
    castRow(t, now, rl.who, 0, segT, heads);
    strip(t, eng, now, "SERIAL", "# THE TAG STRIKES BACK  # A NEW CHAPTER EVERY MOVIE NIGHT  # THE FEATURE IS NEXT  ", C_YEL);
    if (rl.s && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], nullptr, rl.who == WH_SQUACHY);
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
    if (cur && heads[RIFFS[cur->riff].who].ok) riffSay(t, RIFFS[cur->riff].s, heads[RIFFS[cur->riff].who], nullptr, RIFFS[cur->riff].who == WH_SQUACHY);
}

// ---- a bumper: one of the card's bumpers/ reels, full screen over the strip ------------------
// A quick static in and out, the clip as big as the screen above the strip
// allows (keeping its shape), and the ticker going on underneath. A tap
// skips it. NEWSROOM drops one in between segments now and then.
constexpr uint32_t CARDBUMP_IN = 240, CARDBUMP_OUT = 200;
void segCardBump(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const uint32_t len = Theater::ready() ? Theater::lengthMs() : 0;
    if (len) { const uint32_t ms = CARDBUMP_IN + len + CARDBUMP_OUT; s_run[s_idx].ms = (uint16_t)(ms > 60000 ? 60000 : ms); }
    else if (segT > CARDBUMP_IN) s_run[s_idx].ms = (uint16_t)segT;   // the card let go of it: on with the show
    if (!len || segT < CARDBUMP_IN || segT >= CARDBUMP_IN + len) { snow(t); return; }
    const int fw = Theater::width(), fh = Theater::height(), sb = scrB();
    int dw = fw, dh = fh;
    if (fw > 0 && fh > 0) {   // as big as fits, its shape kept (only ever blown up)
        if ((long)fw * sb <= (long)fh * W) { dh = sb; dw = fw * sb / fh; } else { dw = W; dh = fh * W / fw; }
        if (dw <= fw) { dw = fw; dh = fh; }
    }
    t.fillRect(0, 0, W, H - STRIP_H, 0);
    {   const bool cl = clipOn(t, 0, 0, W, sb);
        FilmDst d = { &t, (W - dw) / 2, (sb - dh) / 2, 0, 0, W, sb, dw > fw ? fw : 0, fh, dw, dh };
        uint8_t* work = nullptr; size_t workLen = 0;
        filmWork(work, workLen);
        s_film16On = false;
        if (Theater::frame(segT - CARDBUMP_IN, filmSink, &d, work, workLen)) film16(d, 0, W, sb, fw, fh);
        if (cl) t.resetViewport();
        // its words, when it has a .cap, low over the picture (the remote's TEXT sets the size)
        s_filmMs = segT - CARDBUMP_IN;
        const int cw = dw < W ? dw : W, cx = (W - cw) / 2, cb = (sb + dh) / 2 < sb ? (sb + dh) / 2 : sb;
        filmCaption(t, cx, -(cb - SY(4)), cw);
    }
    t.fillRect(0, sb, W, H - STRIP_H - sb, 0);   // under the clip, where the decoder worked
    strip(t, eng, now, "TALKING SASQUACH", "SQUACHWATCH  *  TAP TO SKIP  *  ", C_PINK);
}
