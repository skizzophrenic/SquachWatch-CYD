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

void curtainSides(TFT_eSPI& t, uint32_t now) {
    const int fw = scrX(), sway = (int)(sinf(now / 1800.0f) * 2);
    for (int i = 0; i < fw; i += 4) {
        const float k = (sinf((i + sway) / 3.2f) + 1) / 2;
        const uint16_t c = rgb((uint8_t)(90 + k * 70), (uint8_t)(8 + k * 10), (uint8_t)(20 + k * 14));
        t.fillRect(i, 0, 4, riffFloor(), c); t.fillRect(W - i - 4, 0, 4, riffFloor(), c);
    }
}
void curtains(TFT_eSPI& t, uint32_t now) {
    t.fillRect(0, 0, W, riffFloor(), rgb(7, 4, 10));
    curtainSides(t, now);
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
enum Feat : uint8_t { FT_WIFI, FT_TRACKER, FT_DRONE, FT_CAMERA, FT_N };
constexpr uint8_t TITLE_N = 6;
const char* const TITLES[FT_N][TITLE_N] = {
    { "ATTACK OF THE|50-FOOT %N",   "%N|MUST DIE",               "THE NETWORK|THAT ATE CH %C",  "IT CAME FROM|CHANNEL %C",       "INVASION OF THE|SIGNAL SNATCHERS", "NIGHT OF THE|LIVING HOTSPOT" },
    { "IT FOLLOWED|ME HOME",        "I KNOW WHAT|YOU TAGGED",    "THE TAG|RETURNS",             "DON'T LOOK IN|YOUR BACKPACK",   "THE THING|IN MY POCKET",           "28 BLOCKS|LATER" },
    { "NIGHT OF THE|LIVING DRONES", "THE HUM",                   "BEWARE THE|BLINKING SKY",     "THEY CAME FROM|THE CUL-DE-SAC", "CLOSE ENCOUNTERS|OF THE FAA KIND", "PROPELLER|HEADS" },
    { "THE WATCHER|ON THE POLE",    "THEY READ|YOUR PLATES",     "POLE POSITION",               "REAR WINDOW,|FRONT BUMPER",     "THE EYE THAT|NEVER BLINKS",       "DIAL M FOR|METADATA" },
};
const char* const NOGUEST_WIFI = "THE NETWORK|THAT ATE CH %C";

// ---- the movies (each in the screen, its ground running on down behind the row) ----------------
// Each may hand back a label for the screen: its spot and words.
struct MovieLabel { const char* s; int x, y; };

#include "ui_signal_movies.h"   // the rest of the features, their scripts and gags

// ---- tonight's feature ---------------------------------------------------------------------------
// From tonight's guests: each kind of catch has its movie. A quiet room gets
// the night nothing happened, a crowded one the blob. The same movie twice
// running is a sequel: PART II, PART III (IN SPACE), THE REBOOT, THE MUSICAL.
struct Feature { uint8_t movie; int8_t guest; uint8_t part; uint8_t base; };
uint8_t movieFor(const Guest& g) {
    const DetectionType ty = g.type;
    if (ty == DetectionType::META) return MV_GLASSES;
    if (ty == DetectionType::LISTENER) return MV_MISSION;
    if (ty == DetectionType::RING) return MV_DOORBELL;
    if (ty == DetectionType::LORAWAN) return MV_HAIL;
    if (strstr(g.title, "WARDRIV") || strstr(g.title, "PIGLET")) return MV_BOONIES;
    if (ty == DetectionType::CAMERA && (strstr(g.title, "HIDDEN") || strstr(g.title, "SPY") || strstr(g.title, "NANNY"))) return MV_SMOKE;
    const bool other = hash32(s_loop * 19u + 3) % 5 < 3;   // two pictures each, for the common ones
    if (isTracker(ty)) return other ? MV_TAGHOME : MV_TAG;
    if (isCamera(ty)) return other ? MV_JURASSIC : MV_POLE;
    if (ty == DetectionType::DRONE) return MV_DRONES;
    if (isHacker(ty)) return MV_HACKERS;
    return MV_ROUTER;
}
uint8_t s_lastMovie = 0xFF, s_part = 1; uint32_t s_featLoop = 0xFFFFFFFFu; Feature s_feat = { MV_ROUTER, -1, 1, MV_ROUTER };
Feature riffFeature() {
    if (s_featLoop == s_loop) return s_feat;
    Feature f = { MV_ROUTER, -1, 1, MV_ROUTER };
    if (s_forceMovie >= 0 && s_forceMovie < MV_N) f.movie = (uint8_t)s_forceMovie;
    else if (s_guestN) { const uint8_t g = (uint8_t)(s_loop % s_guestN); f.guest = (int8_t)g; f.movie = movieFor(s_guest[g]); }
    else if (s_facts.inRange < 3) f.movie = MV_QUIET;
    // every other movie night, whatever is about: a parody, or the campfire story
    static const uint8_t ANY[6] = { MV_PULP, MV_ARRESTED, MV_MACTRIX, MV_SILICON, MV_FACTORY, MV_FLASH99 };
    const uint32_t night = s_loop / 3;
    if (s_forceMovie < 0 && !(night & 1)) { f.movie = ANY[(night / 2) % 6]; f.guest = -1; }
    else if (s_forceMovie < 0 && f.movie != MV_QUIET && s_facts.k >= 25 && (night & 3) == 1) { f.movie = MV_BLOB; f.guest = -1; }
    if (f.movie >= MV_CREATURE0) f.movie = MV_ROUTER;   // those are the double feature's
    f.base = f.movie;
    s_part = (f.movie == s_lastMovie && f.movie != MV_QUIET) ? (s_part >= 5 ? 2 : s_part + 1) : 1;
    if (s_forcePart) s_part = s_forcePart;
    f.part = s_part;
    if (f.part == 3) f.movie = MV_SPACE;
    s_lastMovie = f.base; s_featLoop = s_loop; s_feat = f; tellNext(f.movie);
    return f;
}
// The title, slots filled; a sequel's number on its second line.
void featureTitle(const Feature& f, const Guest* g, char* out, size_t cap) {
    char base[56];
    const char* src;
    if (f.base < MV_GLASSES) src = (g || f.base != MV_ROUTER) ? TITLES[f.base][(s_loop / 3) % TITLE_N] : NOGUEST_WIFI;
    else { const char* const* tl = MV_TITLES[f.base]; const uint8_t n = tl[2] ? 3 : tl[1] ? 2 : 1; src = tl[(s_loop / 3) % n]; }
    fillLine(src, g, base, sizeof base);
    if (f.part <= 1) { put(out, cap, base); return; }
    for (char* p = base; *p; p++) if (*p == '|') *p = ' ';
    static const char* const PART[6] = { "", "", "PART II", "PART III: IN SPACE", "THE REBOOT", "PART V: THE MUSICAL" };
    snprintf(out, cap, "%s|%s", base, PART[f.part > 5 ? 5 : f.part]);
}

// ---- the row ------------------------------------------------------------------------------------
void riffRelease(bool keepReel = false) { if (!keepReel) Theater::close(); }
struct RowHead { int x, top; bool ok; };
int     s_rowSink = 0;      // the whole row sunk this far behind the seats (words on the screen to read)
uint8_t s_rowSkip = 0;   // seats left empty, by Who (the [sw] loop seats Squachy at the desk)
#include "ui_signal_row.h"

// The line in a bubble beside the speaker, sat on the seat backs: it covers
// the row's shadows, never the movie's faces or the narrator.
int s_bubbleTopY = -1;   // >= 0: the remote's PLACE has the bubbles up here, over the film, not on the seats
void riffSay(TFT_eSPI& t, const char* line, const RowHead& h, const Guest* g, bool big) {
    char filled[96]; fillLine(line, g, filled, sizeof filled);
    if (s_swOn) {   // [sw]'s late movie: the same lines, flat, lowercase, white on black
        for (char* p = filled; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
        const int zz = TS; int per = (W * 46 / 100) / (6 * zz); const int most = (W - SX(16)) / (6 * zz) < 39 ? (W - SX(16)) / (6 * zz) : 39;
        char ln[3][40]; int n = 0; const char* p = filled;
        for (; per < most; per++) {   // wide enough that three lines hold it all
            const char* q = filled; int m = 0;
            while (*q && m < 3) { while (*q == ' ') q++; int cut = (int)strlen(q); if (cut > per) { cut = per; while (cut > 0 && q[cut] != ' ') cut--; if (!cut) cut = per; } q += cut; m++; }
            if (!*q) break;
        }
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
    char b2[96]; put(b2, filled);
    // The remote's TEXT page sets its size; small by default (the 3.5in's
    // small round face was liked for the banter, 2026-12-19).
    // The StickS3's and the Cardputer's 135 rows: the narrow face, two lines, so there's a movie left to see.
    const bool low = H < 180; const uint8_t face = low ? F_NEWS : F_ROUND; const int rows = low ? 2 : 3;
    uint8_t code = sfPx(face, low ? 10 : bnPx());
    // Narrow first, then wider, then a size down, until the lines hold it all.
    static const uint8_t WIDE[] = { 44, 62, 78, 92 };
    const int L = (int)strlen(b2); const char* ln[3]; int n = 0; bool all = false;
    while (true) {
        for (uint8_t wi = 0; wi < sizeof WIDE && !all; wi++) {
            put(filled, b2); n = wrapPx(filled, code, W * WIDE[wi] / 100, ln, rows);
            all = n > 0 && (int)(ln[n - 1] - filled) + (int)strlen(ln[n - 1]) >= L;
        }
        if (all || !((code - 16) & 7)) break;
        code--;
    }
    int bw = 0; for (int i = 0; i < n; i++) { const int w = sfW(ln[i], code); if (w > bw) bw = w; }
    bw += SX(14); const int LH = low ? sfCap(code) + 3 : sfLine(code), bh = n * LH + (low ? 6 : SY(9));
    const bool right = h.x <= W / 2;
    const int off = big ? SX(28) : SX(18);
    int x = right ? h.x + off : h.x - off - bw;
    if (x < 2) x = 2; if (x + bw > W - 2) x = W - 2 - bw;
    const int y = s_bubbleTopY >= 0 ? s_bubbleTopY : riffFloor() - SY(5) - bh;
    // the tail, out of the box's near side toward the speaker's face
    const int tx = right ? x : x + bw - 1, ty = y + bh / 2, fx = h.x + (right ? off / 3 : -off / 3), fy = std::max(h.top + SY(12), y - SY(13));   // a short one: it points, it does not cross his face
    if (h.x > x + SX(8) && h.x < x + bw - SX(8)) { if (fy < y) fillTri(t, h.x - SX(5), y + 2, h.x + SX(5), y + 2, h.x, fy, C_WHITE); }   // a wide one, over its own speaker
    else fillTri(t, tx, ty - SY(5), tx, ty + SY(5), fx, fy, C_WHITE);
    t.fillRoundRect(x, y, bw, bh, SY(5), C_WHITE); t.drawRoundRect(x, y, bw, bh, SY(5), C_INK);
    coverText(x, y, bw, bh);
    for (int i = 0; i < n; i++) ftC(t, x + bw / 2, y + (low ? 4 : SY(5)) + i * LH, ln[i], C_INK, code);
}
// Popcorn, thrown at the end of the picture.
void popcorn(TFT_eSPI& t, uint32_t tt, uint32_t b) {
    const float p = prog(tt, b, b + 900);
    if (p <= 0 || p >= 1) return;
    for (int i = 0; i < 8; i++) { const int x = W / 2 + (int)((unit(i * 7) - 0.5f) * SX(120) * p), y = riffFloor() - SY(20) - (int)(p * SY(140)) + (int)(p * p * SY(60)) + (int)(unit(i * 9) * SY(10)); box4(t, x, y, at4(0, 0, 3, 3), rgb(255, 242, 176)); }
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
    char ttl[64]; put(ttl, title); char* l2 = strchr(ttl, '|'); if (l2) *l2++ = 0;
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
                put(s_gFound, sp.name);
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
    if (g->mash) snprintf(ask, sizeof ask, "%s %u/%u", g->ask[0] ? g->ask : SHOW_K_TAP " FAST!", s_gMash, g->mash);
    else put(ask, g->ask[0] ? g->ask : "WHAT NOW?");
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
        gameLabel(t, bx, by, bw, bh, on ? (s_gDown ? "HOLD... DON'T MOVE" : SHOW_K_HOLD "!") : (s_gDown ? "KEEP HOLDING" : SHOW_K_HOLD " TO HIDE"), on ? C_WHITE : C_YEL);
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
    if (L <= per) put(l1, c);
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
            s_filmMs = FilmSound::sync(s_filmMs + dt);   // the soundtrack leads, if it has one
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
        s_filmMs = FilmSound::sync(s_filmMs + dt);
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
            if (cl) vpEnd(t);
            if (work) {   // the curtains' foot back over what the decoder left there; the strip covers the rest
                const bool c2 = clipOn(t, 0, sb, W, riffFloor() - sb);
                filmCurtains(t, now, sx0, sx1);
                if (c2) vpEnd(t);
            }
        } else if (cl) vpEnd(t);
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
        char ttl[64]; put(ttl, Theater::title());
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
    // The segment's clock waits at HOLD while a film runs. The row's goes on,
    // or whoever was on his way for popcorn stands in the aisle all night.
    static uint32_t rowT = 0, rowAt = 0;
    const uint32_t rowDt = now - rowAt; rowAt = now;
    if (segT < HOLD) rowT = segT; else if (rowDt < 400) rowT += rowDt;
    castRow(t, now, rl.who, rl.react, rowT, heads);
    s_rowSink = 0;
    char crawl[112]; snprintf(crawl, sizeof crawl, isGame ? "# SQUACHWATCH THEATER  # %s  # YOU PICK WHAT HAPPENS  # " SHOW_K_BAR " FOR THE REMOTE  " : "# SQUACHWATCH THEATER  # %s  # " SHOW_K_REMOTE " FOR THE REMOTE  ", Theater::title());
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
    constexpr uint32_t T0 = 3200, END = BACKROW_MS - 4000;
    // Now and then the film snaps. What it misses, it misses: it comes back for the ending.
    const bool snap = s_forceMovie >= 0 ? s_forceSnap : hash32(s_loop * 41u + 7) % 4 == 0 && f.base < MV_FLASH99;   // the rest, their endings are the joke
    constexpr uint32_t SNAP_A = 18000, BURN = 1200, WHITE = 2600, LEAD = 3000, SNAP_B = SNAP_A + BURN + WHITE + LEAD;
    const bool titleOn = segT < T0, endOn = segT >= END, inSnap = snap && segT >= SNAP_A && segT < SNAP_B;
    const uint32_t tt = titleOn ? 0 : inSnap ? SNAP_A - T0 : segT - T0;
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
        if (cl) vpEnd(t); else curtainSides(t, now);
    }
    if (titleOn) {
        char ttl[64]; featureTitle(f, g, ttl, sizeof ttl);
        titleCardFor(t, segT, f.part > 1 ? "TONIGHT: A SEQUEL NOBODY ASKED FOR" : "TONIGHT ON THE BACK ROW", ttl, C_PINK, rgb(90, 0, 60), f.base == MV_BLOB ? "BASED ON THIS VERY ROOM" : f.base == MV_QUIET ? "NOTHING WAS DETECTED. WE MADE A MOVIE ANYWAY." : nullptr);
    }
    if (endOn) {
        char nx[72]; put(nx, MV_NEXT[f.movie]); char* l2 = strchr(nx, '|'); if (l2) *l2++ = 0;
        bigC(t, F_SHOUT, W / 2, scrY() + SY(22), "NEXT TIME", scrW() - SX(16), 24, C_YEL, C_INK, rgb(90, 60, 0), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(60), nx, scrW() - SX(12), 14, C_WHITE);
        if (l2) plainC(t, F_NEWS, W / 2, scrY() + SY(80), l2, scrW() - SX(12), 14, C_WHITE);
    }
    // the row's line: the snap's own, the movie's script, or the old features' mix
    RowLine rl = { -1, nullptr, 0 };
    const Beat *sn = SNAP_SAY[hash32(s_loop * 7u + 3) % 4], *b1 = nullptr;
    if (inSnap && segT >= SNAP_A + BURN) b1 = segT < SNAP_A + BURN + WHITE ? &sn[0] : &sn[1];
    else if (snap && segT >= SNAP_B + 300 && segT < SNAP_B + 3000) b1 = &sn[2];
    else if (titleOn && segT >= 1100) b1 = &TITLE_SAY[f.base == f.movie ? f.movie : MV_SPACE];   // the early ones, over the rest climbing past
    else if (endOn && segT >= END + 1500 && segT < END + 3700) b1 = &OUT_SAY[(s_loop / 3) % 6];  // and the one who never leaves
    if (b1) rl = { b1->who & WHO_BITS, b1->s, (b1->who & HA) && titleOn && segT > T0 - 500 ? segT + 500 : 0 };
    else if (!titleOn && !endOn && !inSnap) {
        const Beat* sc = scriptFor(f.movie);
        const uint32_t until = (snap ? SNAP_A : END - 200) - T0;
        if (tt < until) { const Beat* b = scriptAt(sc, tt, until); if (b) rl = { b->who & WHO_BITS, b->s, 0 }; }
        rl.react = scriptReact(sc, tt, until) ? segT + 500 : 0;
    }
    RowHead heads[5] = {};
    s_rowShow = END; castRow(t, now, rl.who, rl.react, segT, heads); s_rowShow = 0;
    if (f.movie == MV_BRIDE && !titleOn && !endOn && !inSnap) brideLabel(t, tt);
    if (lab.s && !titleOn && !endOn && !inSnap && tt >= 1500) movieSays(t, lab);
    popcorn(t, segT, END - 300);
    char crawl[112]; snprintf(crawl, sizeof crawl, "# MOVIE NIGHT ON THE BACK ROW  # %s  # " SHOW_K_REMOTE " FOR THE REMOTE  ", MV_CRAWL[f.movie]);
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
    fillTri(t, scrX() + scrW() - SX(90), gy, scrX() + scrW() - SX(80), gy - SY(52), scrX() + scrW() - SX(64), gy, rgb(70, 40, 24));   // the coffin, on end
    for (int i = 0; i < 6; i++) { const int x = scrX() + (int)(fmodf(now / 40.0f + i * 61, (float)scrW())), y = gy - SY(4) + (int)(sinf(now / 500.0f + i) * 2); oval4(t, x, y, at4(0, 0, 22, 4), rgb(110, 90, 130)); }   // fog
    const int hx = scrX() + scrW() * 22 / 100;
    squachy(t, CAST_HOST_GHOUL, hx, gy + SY(6), now, 1.35f, true, lt > 2500 ? VP::POINT : VP::NONE, lt < 1800);
    if (line) bubble(t, line, Spk{ hx, gy + SY(6), 1.35f }, -1);
}
const char* const HOST_IN[3]  = { "GOOD EVENING.|TWO FEATURES.|CHECK YOUR POCKETS.", "WELCOME BACK,|CREEPS. THE DEAD|ARE BEEPING.", "TONIGHT'S FILMS|WERE FOUND IN|A BACKPACK." };
const char* const HOST_OUT[3] = { "SLEEP WELL.|CHECK UNDER THE|BED FOR BLUETOOTH.", "SAME CRYPT.|SAME TIME. BRING|A FARADAY BAG.", "GOOD NIGHT.|THE TAG IS STILL|IN YOUR POCKET." };
} // namespace

void segCreature(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const bool fresh = s_creatureLoop != s_loop; if (fresh) { s_creatureLoop = s_loop; s_creatureN++; }
    uint8_t a = MV_CREATURE0 + (uint8_t)((s_creatureN * 2) % CREATURE_N), b = MV_CREATURE0 + (uint8_t)((s_creatureN * 2 + 1) % CREATURE_N);
    if (s_forceMovie >= MV_CREATURE0 && s_forceMovie < MV_N) { a = (uint8_t)s_forceMovie; b = MV_CREATURE0 + (uint8_t)((a - MV_CREATURE0 + 1) % CREATURE_N); }
    if (fresh) { tellNext(a); tellNext(b); }
    constexpr uint32_t HOST = 5000, FLEN = 21000, TL = 2200, INT = HOST + FLEN, INTLEN = 4000, FB = INT + INTLEN, OUT = FB + FLEN;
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
            for (int i = 0; i < scrW(); i += SX(20)) dot3(t, scrX() + i, scrY(), at4(10, 4, 3, 0), ((i / SX(20) + (now / 300)) & 1) ? C_YEL : rgb(120, 80, 20));
            const int tx = W / 2, ty = stageB() - SY(4);
            pet(t, Squachy::PetId::TOASTER, tx, ty, now, true, (int)(2 * K + 0.5f));
            const float q = (float)((segT - INT) % 1200) / 1200.0f; const int sy = ty - SY(46) - (int)(sinf(q * 3.14159f) * SY(30));
            box4(t, tx, sy, at4(-8, 0, 16, 14), rgb(214, 160, 90)); t.drawRect(tx - SX(8), sy, SX(16), SY(14), rgb(120, 70, 30));
        } else if (title) t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(10, 20, 10));
        else { lab = playMovie(t, m, tt, nullptr, m); if (MV_BOOM[m]) boomMic(t, tt, MV_BOOM[m], scrX() + scrW() * 40 / 100); clapper(t, tt, 13 + s_creatureN); }
        if (!host) filmDust(t, now);
        if (cl) vpEnd(t); else curtainSides(t, now);
    }
    if (title) titleCardFor(t, ft, segT < INT ? "CREATURE DOUBLE FEATURE: PART ONE" : "CREATURE DOUBLE FEATURE: PART TWO", MV_TITLES[m][0], rgb(154, 255, 106), rgb(20, 70, 10), nullptr);
    if (intermission) {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(16), "INTERMISSION", scrW() - SX(16), 26, C_YEL, C_INK, rgb(90, 60, 0), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(52), "TOAST IS NOW BEING SERVED IN THE LOBBY", scrW() - SX(12), 12, rgb(255, 220, 160));
    }
    // the row, and the host's words
    RowLine rl = { -1, nullptr, 0 };
    if (!host && !intermission && !title) {
        const Beat* sc = scriptFor(m); const uint32_t until = FLEN - TL - 50;
        const Beat* bt = scriptAt(sc, tt, until); if (bt) rl = { bt->who & WHO_BITS, bt->s, 0 };
        rl.react = scriptReact(sc, tt, until) ? segT + 500 : 0;
    } else if (title && ft >= 200 && ft < TL - 50) rl = { TITLE_SAY[m].who & WHO_BITS, TITLE_SAY[m].s, 0 };
    else if (intermission && segT >= INT + 600 && segT < INT + 3400) rl = { TOAST_SAY[s_creatureN & 3].who & WHO_BITS, TOAST_SAY[s_creatureN & 3].s, 0 };
    RowHead heads[5] = {};
    castRow(t, now, rl.who, rl.react, segT, heads);
    if (m == MV_BRIDE && !host && !intermission && !title) brideLabel(t, tt);
    if (lab.s && !host && !intermission && !title && tt >= 1500) movieSays(t, lab);
    if (host) {   // the host talks over the screen, a bubble kept off his face
        const uint32_t lt = segT < HOST ? segT : segT - OUT;
        const uint8_t k = (uint8_t)(s_creatureN % 3);
        if (lt > 400) { s_bubbleMaxR = 0; const int hx = scrX() + scrW() * 22 / 100; s_bubblePx = W < 300 ? 10 : W < H ? 12 : 0; bubble(t, segT < HOST ? HOST_IN[k] : HOST_OUT[k], Spk{ hx, mGy() + SY(6), 1.35f }, hx + SX(24)); s_bubblePx = 0; }
    }
    strip(t, eng, now, "CREATURE", "# THE CREATURE DOUBLE FEATURE  # TWO FEATURES, ONE CRYPT  # " SHOW_K_REMOTE " FOR THE REMOTE  ", rgb(154, 255, 106));
    if (rl.s && rl.who >= 0 && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], nullptr, rl.who == WH_SQUACHY);
}

// ---- COMING ATTRACTIONS: quick cuts from movies yet to air ----------------------------------------
void segTrailer(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    struct Shot { uint8_t movie; uint16_t at; const char* s; };
    static const Shot CUTS[5][4] = {
        { { MV_HAIL, 1600, "IN A WORLD WITH ONE BAR..." }, { MV_ROUTER, 2600, "ONE ROUTER..." }, { MV_ROUTER, 11400, "WILL BE TURNED OFF..." }, { MV_ROUTER, 20900, "...AND ON AGAIN." } },
        { { MV_DRONES, 10700, "THEY CAME FOR ONE THING." }, { MV_TEEN, 4000, "THE PASSWORD." }, { MV_PASSWORD, 6800, "IT WAS NOT THE DOG." }, { MV_MOTH, 15300, "BASED ON A TRUE LAMP." } },
        { { MV_MUMMY, 2000, "SOME THINGS FOLLOW YOU." }, { MV_TAG, 13300, "SOME GET THERE FIRST." }, { MV_BRIDE, 13200, "SOME NEED A RESTART." }, { MV_DOORBELL, 20600, "ALL NEED A SIGNATURE." } },
        { { MV_FACTORY, 16000, "THIS SUMMER..." }, { MV_JURASSIC, 12700, "SMILE." }, { MV_MISSION, 22000, "HE HAD ONE JOB." }, { MV_ARRESTED, 10800, "THERE WAS NO BACKUP." } },
        { { MV_TAGHOME, 11300, "ONE ONLY WANTED TO GO HOME." }, { MV_HAIL, 8400, "ONE ONLY SPOKE BEEP." }, { MV_MACTRIX, 13100, "ONE HAD TO CHOOSE." }, { MV_PULP, 9400, "AND ONE ORDERED TOAST." } },
    };
    constexpr uint32_t CUT = 2200;
    curtains(t, now);
    const uint32_t i = segT / CUT;
    const Shot& c = CUTS[(s_loop / 3) % 5][i < 4 ? i : 3];
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        if (i < 4) { s_mute = true; playMovie(t, c.movie, c.at + segT % CUT, nullptr, c.movie); s_mute = false; if (segT % CUT < 90) t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), C_BLACK); }
        else t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), rgb(22, 10, 34));
        filmDust(t, now);
        if (cl) vpEnd(t); else curtainSides(t, now);
    }
    if (i < 4) {
        bar(t, scrX(), stageB() - SY(30), scrW(), SY(26), rgb(6, 4, 10));
        bigC(t, F_SHOUT, W / 2, stageB() - SY(26), c.s, scrW() - SX(16), 18, C_YEL, C_INK, rgb(90, 60, 0), 1);
    } else {
        bigC(t, F_SHOUT, W / 2, scrY() + SY(24), "COMING SOON", scrW() - SX(16), 30, C_PINK, C_INK, rgb(90, 0, 60), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(70), "RATED B, FOR BLUETOOTH", scrW() - SX(12), 13, rgb(200, 200, 224));
    }
    RowLine rl = { -1, nullptr, 0 };
    static const Beat SAY[5][2] = {
        { { 0, WH_MEATY, "I'D WATCH ALL OF THOSE. I HAVE NO CHOICE." }, { 0, WH_ROBOT, "THAT WAS THE ENTIRE MOVIE. THEY SHOWED ALL OF IT." } },
        { { 0, WH_VOID, "I AM IN THE BACKGROUND OF EVERY ONE OF THESE." }, { 0, WH_KITTENS, "I'LL BE BUSY THAT NIGHT." } },
        { { 0, WH_SQUACHY, "WHO IS THAT VOICE GUY? HE'S SO SERIOUS ABOUT IT." }, { 0, WH_MEATY, "I'M SCARED OF THE SIGNATURE PART." } },
        { { 0, WH_ROBOT, "I COUNTED. HE HAD FOUR JOBS." }, { 0, WH_MEATY, "WE HAVE A BACKUP, RIGHT? GUYS? WHO HAS THE BACKUP?" } },
        { { 0, WH_VOID, "I WAS ALSO GIVEN A CHOICE. I TOOK THE THIRD ONE." }, { 0, WH_SQUACHY, "I CRIED AT ALL FOUR. MOSTLY THE TOAST." } },
    };
    const Beat* sy = SAY[(s_loop / 3) % 5];
    if (segT >= 2400 && segT < 5000) rl = { sy[0].who & WHO_BITS, sy[0].s, 0 };
    else if (segT >= 8900 && segT < 11600) rl = { sy[1].who & WHO_BITS, sy[1].s, 0 };
    RowHead heads[5] = {};
    castRow(t, now, rl.who, (segT % 4000) > 3700 ? segT + 300 : 0, segT, heads);
    strip(t, eng, now, "PREVIEWS", "# COMING ATTRACTIONS  # THE FEATURE IS NEXT  # PLEASE SILENCE YOUR PAGERS  ", C_YEL);
    if (rl.s && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], nullptr, rl.who == WH_SQUACHY);
}

// ---- THE SERIAL: THE TAG STRIKES BACK, a chapter a movie night, in black and white --------------
namespace {
struct Chapter { const char* name; const char* cliff; };
const Chapter CHAPTERS[6] = {
    { "THE TAG ARRIVES",  "NOBODY SENT IT.|IT SENT ITSELF." },
    { "THE BUS STOP",     "THE BUS CAME.|THE TAG WAS DRIVING." },
    { "THE LAUNDROMAT",   "IT SURVIVED.|IT SMELLS AMAZING." },
    { "THE STAKEOUT",     "HE HID IN A BOX.|SO DID THE TAG." },
    { "THE LAST BEEP",    "SIX FEET UNDER.|RANGE: THIRTY FEET." },
    { "RETURN TO SENDER", "HE MAILED IT AWAY.|IT KNOWS THE ADDRESS." },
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
    MovieLabel lab = { nullptr, 0, 0 };
    {   const bool cl = clipOn(t, scrX(), scrY(), scrW(), scrB() - scrY());
        if (movie) {
            lab = mSerial(t, tt, ch);
            clapper(t, tt, ch + 1);
        } else t.fillRect(scrX(), scrY(), scrW(), scrB() - scrY(), segT < RECAP ? rgb(30, 28, 24) : rgb(17, 17, 17));
        filmDust(t, now);
        if (cl) vpEnd(t); else curtainSides(t, now);
    }
    if (segT < RECAP) {
        plainC(t, F_NEWS, W / 2, scrY() + SY(12), "PREVIOUSLY, ON THE TAG STRIKES BACK...", scrW() - SX(12), 12, rgb(232, 216, 176));
        char c[48]; put(c, CHAPTERS[prev].cliff); char* l2 = strchr(c, '|'); if (l2) *l2++ = 0;
        const int c1 = plainC(t, F_BLOCK, W / 2, scrY() + SY(40), c, scrW() - SX(16), 18, rgb(232, 216, 176));
        if (l2) plainC(t, F_BLOCK, W / 2, scrY() + SY(40) + c1 + SY(6), l2, scrW() - SX(16), 18, rgb(232, 216, 176));
    } else if (segT < CARD) {
        plainC(t, F_NEWS, W / 2, scrY() + SY(12), "THE BACK ROW SERIAL", scrW() - SX(12), 12, rgb(232, 216, 176));
        bigC(t, F_BLOCK, W / 2, scrY() + SY(32), "THE TAG STRIKES BACK", scrW() - SX(16), 24, rgb(236, 236, 236), C_INK, rgb(60, 60, 60), 1);
        char c[40]; snprintf(c, sizeof c, "CHAPTER %d: %s", ch + 1, CHAPTERS[ch].name);
        plainC(t, F_NEWS, W / 2, scrY() + SY(78), c, scrW() - SX(12), 13, rgb(232, 216, 176));
    } else if (!movie) {
        char c[48]; put(c, CHAPTERS[ch].cliff); char* l2 = strchr(c, '|'); if (l2) *l2++ = 0;
        const int c1 = plainC(t, F_BLOCK, W / 2, scrY() + SY(14), c, scrW() - SX(16), 18, rgb(232, 216, 176));
        if (l2) plainC(t, F_BLOCK, W / 2, scrY() + SY(14) + c1 + SY(6), l2, scrW() - SX(16), 18, rgb(232, 216, 176));
        const int ty = scrY() + SY(14) + 2 * c1 + SY(18);
        const int c2 = bigC(t, F_SHOUT, W / 2, ty, "TO BE CONTINUED...", scrW() - SX(16), 22, C_YEL, C_INK, rgb(90, 60, 0), 1);
        char n[40]; snprintf(n, sizeof n, "NEXT TIME: %s", CHAPTERS[(ch + 1) % 6].name);
        plainC(t, F_NEWS, W / 2, ty + c2 + SY(10), n, scrW() - SX(12), 11, rgb(190, 190, 200));
    }
    RowLine rl = { -1, nullptr, 0 };
    if (movie) { const Beat* b = scriptAt(scriptFor(MV_SERIAL0 + ch), tt, CLIFF - CARD); if (b) rl = { b->who & WHO_BITS, b->s, 0 }; }
    else if (segT >= CLIFF + 600 && segT < CLIFF + 3600) rl = { CLIFF_SAY[ch].who & WHO_BITS, CLIFF_SAY[ch].s, 0 };
    RowHead heads[5] = {};
    castRow(t, now, rl.who, movie && scriptReact(scriptFor(MV_SERIAL0 + ch), tt, CLIFF - CARD) ? segT + 500 : 0, segT, heads);
    if (lab.s && tt >= 1500) movieSays(t, lab);
    strip(t, eng, now, "SERIAL", "# THE TAG STRIKES BACK  # A NEW CHAPTER EVERY MOVIE NIGHT  # THE FEATURE IS NEXT  ", C_YEL);
    if (rl.s && heads[rl.who].ok) riffSay(t, rl.s, heads[rl.who], nullptr, rl.who == WH_SQUACHY);
}

// ---- THE SAFETY SHORT: before some features, in black and white ------------------------------
struct Lesson { const char* title; const char* lines[4]; const char* quiz; const char* pick; };
const Lesson LESSONS[2] = {
    { "YOU AND YOUR|LITTLE TAG", { "MEET SQUACHY. SQUACHY HAS KEYS. SQUACHY LOSES HIS KEYS.", "A TAG IS A TINY BEACON. IT SAYS 'HERE I AM.' THIS IS A GOOD TAG.",
                                   "THIS TAG IS NOT SQUACHY'S. IT IS IN HIS HAT. THIS IS A BAD TAG.", "OPEN ITS CARD. MAKE IT BEEP. FIND IT. TAKE OFF THE HAT." },
      "A TAG HAS BEEN WITH YOU ALL DAY. DO YOU:", "A) IGNORE IT   B) OPEN ITS CARD   C) NAME IT" },
    { "THE CAMERA|ON THE CORNER", { "MEET SQUACHY. SQUACHY IS DRIVING TO THE STORE.", "THIS CAMERA READS HIS PLATE. IT READS EVERY PLATE THAT PASSES.",
                                    "IT KEEPS THEM. THE DAY, THE TIME, THE TRIP TO THE STORE.", "SQUACHWATCH KNOWS ITS RADIO, AND TELLS YOU WHEN ONE IS NEAR." },
      "A POLE HAS A LITTLE BOX ON TOP. DO YOU:", "A) WAVE   B) OPEN ITS CARD   C) BUY IT DINNER" },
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
            shortScene(t, cam, sc < 4 ? sc : 3, segT - tTitle);
        }
        filmDust(t, now);
        if ((segT % 7000) < 120) dot3(t, scrX() + scrW(), scrY(), at4(-16, 12, 6, 0), C_WHITE);   // the reel-change cue
        if (cl) vpEnd(t); else curtainSides(t, now);
    }
    if (segT < tTitle) {
        char ttl[40]; put(ttl, L.title); char* l2 = strchr(ttl, '|'); if (l2) *l2++ = 0;
        plainC(t, F_NEWS, W / 2, scrY() + SY(10), "A SQUACHWATCH PUBLIC SERVICE SHORT", scrW() - SX(12), 12, rgb(34, 34, 34));
        const int c1 = plainC(t, F_BLOCK, W / 2, scrY() + SY(36), ttl, scrW() - SX(16), 22, rgb(17, 17, 17));
        if (l2) plainC(t, F_BLOCK, W / 2, scrY() + SY(36) + c1 + SY(6), l2, scrW() - SX(16), 22, rgb(17, 17, 17));
        plainC(t, F_NEWS, W / 2, scrY() + SY(110), "1956  -  RESTORED BY A BOARD", scrW() - SX(12), 11, rgb(51, 51, 51));
    } else if (quiz) {
        plainC(t, F_BLOCK, W / 2, scrY() + SY(12), "POP QUIZ!", scrW() - SX(16), 24, rgb(17, 17, 17));
        const int cap = W < 300 || W < H ? 8 : 12, qh = textBlock(t, F_NEWS, W / 2, scrY() + SY(46), L.quiz, scrW() - SX(12), cap, rgb(34, 34, 34), 2);
        plainC(t, F_NEWS, W / 2, scrY() + SY(46) + (qh > SY(24) ? qh : SY(24)), L.pick, scrW() - SX(12), cap, rgb(34, 34, 34));
        if (segT >= 26800) plainC(t, F_BLOCK, W / 2, scrY() + SY(98), "B. ALWAYS B.", scrW() - SX(16), 16, rgb(160, 16, 16));
    } else if (end) {
        uint8_t c = sf(F_BLOCK, 30); while (((c - 16) & 7) && sfW("THE END?", c) > scrW() - SX(16)) c--; const int ew = sfW("THE END", c), qw = sfW("?", c);
        ft(t, W / 2 - (ew + qw) / 2, scrY() + SY(36), "THE END", rgb(238, 238, 238), c);
        ft(t, W / 2 - (ew + qw) / 2 + ew + 2, scrY() + SY(36), "?", C_RED, c);   // words skip the grey: the one thing in colour
    } else if (sc < 4) {
        // the narrator, in a band across the top; the row's bubbles stay under it
        char b[96]; put(b, L.lines[sc < 4 ? sc : 3]);
        const uint8_t c = sf(F_NEWS, W < H ? 8 : 12); const char* ln[3]; const int n = wrapPx(b, c, scrW() - SX(20), ln, 3), LH = H < 180 ? sfCap(c) + 3 : sfLine(c);
        bar(t, scrX() + SX(6), scrY() + SY(4), scrW() - SX(12), n * LH + SY(8), rgb(20, 20, 20));
        bandB = scrY() + SY(4) + n * LH + SY(8) + 4;
        for (int i = 0; i < n; i++) ftC(t, W / 2, scrY() + SY(8) + i * LH, ln[i], rgb(244, 240, 224), c);
    }
    const Beat* cur = segT >= tTitle ? scriptAt(scriptFor(MV_SHORT0 + (cam ? 1 : 0)), segT - tTitle, 26300) : nullptr;
    RowHead heads[5] = {};
    const int cw = cur ? cur->who & WHO_BITS : -1;
    castRow(t, now, cw, segT >= tTitle && scriptReact(scriptFor(MV_SHORT0 + (cam ? 1 : 0)), segT - tTitle, 26300) ? segT + 500 : 0, segT, heads);
    strip(t, eng, now, "SHORT", "# A PUBLIC SERVICE SHORT  # THE FEATURE IS NEXT  # PLEASE SILENCE YOUR PAGERS  ", C_YEL);
    (void)bandB;
    if (cur && heads[cw].ok) riffSay(t, cur->s, heads[cw], nullptr, cw == WH_SQUACHY);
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
    // Its soundtrack leads, if it has one: the segment's clock keeps to it.
    const uint32_t at = FilmSound::sync(segT - CARDBUMP_IN, false);
    s_segStart += segT - CARDBUMP_IN - at;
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
        if (Theater::frame(at, filmSink, &d, work, workLen)) film16(d, 0, W, sb, fw, fh);
        if (cl) vpEnd(t); else curtainSides(t, now);
        // its words, when it has a .cap, low over the picture (the remote's TEXT sets the size)
        s_filmMs = at;
        const int cw = dw < W ? dw : W, cx = (W - cw) / 2, cb = (sb + dh) / 2 < sb ? (sb + dh) / 2 : sb;
        filmCaption(t, cx, -(cb - SY(4)), cw);
    }
    t.fillRect(0, sb, W, H - STRIP_H - sb, 0);   // under the clip, where the decoder worked
    strip(t, eng, now, "TALKING SASQUACH", "SQUACHWATCH  *  " SHOW_K_SKIP "  *  ", C_PINK);
}
