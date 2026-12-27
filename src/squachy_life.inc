#pragma once
// What Squachy does with himself over a long watch. Included by squachy.cpp
// after the gags, and it uses their machinery: a "bit" is a list of steps (how
// he stands, for how long, what he holds, what he says) played through
// Gag::s_rig, so whatever stops a gag stops a bit: a catch, a finger, a visitor.
// Everything drawn is worked out from the clock, so a banded board that draws
// him twice a frame draws the same thing twice.
//
// Four things: a mood that lasts a quarter of an hour, something he is building
// off to one side (kept across restarts), stories that pay off half an hour
// later, and what you only see if you leave him on for hours.
static void drawBody(TFT_eSPI& t, int cx, int hy, int headTopY, uint32_t now, Mood m, float scale, bool forceTalking, bool ownsBubble);

namespace Life {

// ---- cutouts -----------------------------------------------------------------
// A prop is a few flat shapes in half body units, with his own dark edge round
// the lot. The kinds from FL up are details inside it, and have no edge.
struct Sh { uint8_t kc; int8_t x, y, w, h; };
enum : uint8_t { RC = 0, RR = 32, CI = 64, LN = 96, FL = 128, FC = 160, TH = 192 };
enum : uint8_t { K, W, GY, DK, CR, PK, CY, YE, OR, BN, RD, BL, LG, TN, NV, PU, MG, CT };
static const uint16_t PAL[] = { 0x0000, 0xFFFF, 0x8C71, 0x4208, 0xFF36, 0xFB99, 0x07FF, 0xFEC0, 0xFC80, 0x9262, 0xD945, 0x24DF, 0xBDF7, 0xDDAD, 0x000A, 0x780F, 0xC018, 0x3006 };
// What is being drawn on, how big a body unit is (in 256ths), his edge, and
// which way round: set once a frame, so the places below stay small.
static TFT_eSPI* s_t = nullptr;
static int       s_q = 256, s_kb = 1;
static uint16_t  s_key = 0;
static bool      s_mir = false;
#define LIFE_FN static __attribute__((noinline))
LIFE_FN int  U(int v) { return v * s_q / 256; }
LIFE_FN void box(int x, int y, int w, int h, uint8_t c) { s_t->fillRect(x, y, w < 1 ? 1 : w, h < 1 ? 1 : h, PAL[c]); }
LIFE_FN void dot(int x, int y, int r, uint8_t c) { s_t->fillCircle(x, y, r, PAL[c]); }
LIFE_FN void rod(int x0, int y0, int x1, int y1, int w, uint8_t c, uint8_t how = 3) {      // how: 1 its edge, 2 itself
    if (w < 1) w = 1;
    if (how & 1) wideLine(*s_t, x0, y0, x1, y1, w + 2 * s_kb, s_key);
    if (how & 2) wideLine(*s_t, x0, y0, x1, y1, w, PAL[c]);
}
LIFE_FN void cut(const Sh* s, uint8_t n, int x, int y) {
    const int q = s_q; s_q /= 2;
    for (uint8_t p = 0; p < 2; p++) for (uint8_t i = 0; i < n; i++) {
        const uint8_t k = s[i].kc & 0xE0; if (!p && k >= FL) continue;
        const uint16_t c = p ? PAL[s[i].kc & 31] : s_key; const int g = p ? 0 : s_kb, w = U(s[i].w), h = U(s[i].h), b = y + U(s[i].y);
        const int a = x + U(s_mir ? -s[i].x : s[i].x);
        if (k == CI || k == FC) s_t->fillCircle(a, b, w + g, c);
        else if (k == LN || k == TH) rod(a, b, s_mir ? x - w : x + w, y + h, k == LN ? U(3) + 1 : 1, s[i].kc & 31, p ? 2 : 1);
        else s_t->fillRoundRect((s_mir ? a - w : a) - g, b - g, (w < 1 ? 1 : w) + 2 * g, (h < 1 ? 1 : h) + 2 * g, k == RR ? U(4) + g : 0, c);
    }
    s_q = q;
}
#define PUT(a, x, y) cut(a, sizeof(a) / sizeof(a[0]), x, y)
static void pen(TFT_eSPI& t, float sc, uint16_t key, int kb, bool mir) { s_t = &t; s_q = (int)(sc * 256.0f); s_key = key; s_kb = kb; s_mir = mir; }
enum Prop : uint8_t { P0, HAMMER, PIZZA, PIZZA2, BOOK, DRIVER, XRAY, SIGN, STORY, STORY2, CREDITS };
static const Sh S_HAMMER[] = { {LN|TN,0,4,0,-13}, {RC|GY,-7,-19,14,7} };
// Three projects, eight parts each, in the order he adds them: two shapes a part.
static const Sh S_PROJ[3][16] = {
    { {LN|GY,-2,-22,-14,0}, {LN|GY,2,-22,14,0},   {RC|DK,-3,-34,6,16}, {FC|LG,0,-28,1,0},   {CI|LG,0,-46,17,0}, {FC|GY,0,-46,13,0},   {LN|YE,0,-46,17,-62}, {FC|W,0,-46,2,0},
      {CI|LG,18,-63,4,0}, {FC|W,17,-64,1,0},      {RR|TN,-30,-13,16,13}, {FC|RD,-22,-7,3,0}, {TH|CY,-14,-5,-2,-20}, {TH|CY,-14,-3,0,-20}, {LN|RD,-16,-52,-16,-66}, {FL|PK,-15,-68,10,6} },
    { {RC|BN,-28,-30,4,30}, {RC|BN,-28,-14,14,4},  {RC|BN,24,-30,4,30}, {RC|BN,14,-14,14,4},  {RC|PK,-30,-36,60,9}, {FL|W,-30,-32,60,2},   {RC|PK,-30,-30,14,30}, {FL|W,-24,-28,2,28},
      {RC|PK,16,-30,14,30}, {FL|W,22,-28,2,28},   {RC|CR,-9,-50,18,12}, {FL|RD,-5,-46,10,3},  {RR|CY,-13,-7,26,7}, {FL|W,-13,-4,26,1},   {FL|YE,-12,-22,24,15}, {FL|OR,-12,-9,24,2} },
    { {RC|LG,-12,-6,8,6}, {RC|LG,4,-6,8,6},        {RC|TN,-15,-34,30,28}, {FL|BN,-1,-34,2,28},  {RC|TN,-11,-54,22,18}, {FL|BN,-11,-46,22,1}, {FC|W,-5,-48,3,0}, {FC|W,5,-48,3,0},
      {FC|K,-5,-48,1,0}, {FC|K,5,-48,1,0},        {LN|TN,-15,-30,-24,-16}, {LN|TN,15,-30,24,-16}, {LN|GY,0,-54,0,-64}, {CI|RD,0,-66,3,0},   {FL|DK,-10,-28,20,8}, {FC|PK,6,-14,3,0} },
};
static const Sh S_PIZZA[] = { {RC|CR,-24,-9,48,9}, {FL|RD,-24,-6,48,3} };
static const Sh S_PIZZA2[] = { {RC|CR,-24,-36,48,27}, {RC|CR,-24,-9,48,9}, {FL|RD,-24,-6,48,3}, {FC|OR,0,-20,11,0}, {FC|YE,0,-20,9,0}, {FC|RD,-4,-23,2,0}, {FC|RD,4,-21,2,0}, {FC|RD,-1,-15,2,0} };
static const Sh S_BOOK[] = { {RC|BL,-15,-11,30,22}, {FL|CR,-15,7,30,3}, {FL|YE,-9,-6,18,3}, {FL|W,-9,-1,12,2} };
static const Sh S_DRIVER[] = { {LN|LG,0,0,0,-16}, {RR|RD,-5,-34,10,19}, {FL|W,-1,-31,2,14} };
static const Sh S_XRAY[] = { {CI|W,-11,0,10,0}, {CI|W,11,0,10,0}, {LN|W,-3,-2,3,-2}, {FC|RD,-11,0,7,0}, {FC|RD,11,0,7,0}, {FL|W,-15,-1,8,1}, {FL|W,7,-1,8,1} };
static const Sh S_SIGN[] = { {LN|BN,0,-20,0,0}, {RC|CR,-34,-46,68,27} };

// ---- how he stands -----------------------------------------------------------
// Hands in body units from his middle and the top of his head; the rest in
// tenths: head, headX, face, dip, brows up, brows tilt, eyelids; and his mouth.
struct Pos { int8_t v[11]; int8_t mouth; };
enum : uint8_t { REST, HOLD, PROUD, OHNO, SHIFTY, LOOK, SIT, FLAT, SMUG, HAM, STARE };
static const Pos POS[] = {
    { { -14, 44, 14, 44,   0,   0,   0,   0,   0,   0,  0 }, -1 },
    { {  -7, 38,  8, 36,  14,   0,   0,   5,   0,   3,  2 }, Look::M_FLAT },
    { {  -9, 32,  9, 32, -10,   0,   0,   0, -12,   0,  0 }, Look::M_GRIN },
    { { -12, 38, 12, 38,  20,   0,   0,  10, -25,   0,  0 }, Look::M_OH },
    { { -14, 44, 14, 44,   4,   0,   0,   0,  -8,   0,  0 }, Look::M_FLAT },
    { { -14, 44, 14, 44,  -4,  12,  22,   0,  -6,   0,  0 }, -1 },
    { { -10, 47, 10, 47,   4,   0,   6,  90,   0,   0,  2 }, -1 },
    { { -14, 44, 14, 44,   8,   0,   0,   0,   0,   6,  3 }, Look::M_FLAT },
    { { -14, 44, 14, 44, -12,   0,   0,   0,  -4,   0,  4 }, Look::M_SMIRK },
    { { -14, 44, 25, 27,  10,  14,  20,  20,   0,   4,  0 }, Look::M_FLAT },
    { { -14, 44, 14, 44,   0,   0,   0,   0, -20,   0,  0 }, Look::M_FLAT },
};
// What moves while he stands like that.
enum : uint8_t { M0, TAP, GLANCE, FRONT = 32, OPEN = 64 };     // FRONT: his arms go over his front. OPEN: no blinking
struct Step { uint8_t pos, ds; int8_t to; uint8_t how, a, b, word; const char* line; };  // ds: tenths of a second; to: where he walks, body units; a stands on the floor, b is in his hands

static const Step B_BUILD[] = {
    { LOOK, 30, 4, 0, 0, HAMMER, 1, 0 },
    { HAM, 70, 18, TAP, 0, HAMMER, 0, 0 },
    { LOOK, 25, 14, GLANCE, 0, HAMMER, 0, 0 },
    { HAM, 60, 18, TAP, 0, HAMMER, 0, 0 },
    { SMUG, 52, 4, 0, 0, 0, 2, 0 }, { LOOK, 45, 4, 0, 0, 0, 3, 0 } };
static const Step B_SETUP[] = { { SHIFTY, 50, 0, 0, 0, 0, 1, 0 } };
static const Step B_MIDDLE[] = { { FLAT, 15, 0, GLANCE, 0, 0, 0, 0 }, { FLAT, 50, 0, 0, 0, 0, 1, 0 } };
static const Step B_PAYOFF[] = {
    { OHNO, 20, 0, OPEN, STORY, 0, 0, 0 }, { PROUD, 40, 0, FRONT, 0, STORY, 1, 0 }, { HOLD, 45, 0, FRONT, 0, STORY2, 2, 0 }, { HOLD, 50, 0, FRONT, 0, STORY2, 3, 0 } };
struct Tale { uint8_t prop, prop2; const char* say[5]; };
static const Tale TALES[] = {
    { PIZZA, PIZZA2, { "I ordered a pizza. Thirty-five minutes, the guy said.", "The pizza guy called. He's at the wrong screen.", "It's here!", "It's cold.", "It's perfect." } },
    { BOOK, BOOK, { "The library called. They want their book back.", "The library called again. They know about the gum.", "Okay. I finished it.", "The last page is missing.", "I needed a bookmark." } },
    { DRIVER, DRIVER, { "I lent somebody my good screwdriver.", "Nobody's said anything about the screwdriver. I'm fine.", "It's back!", "There's paint on it.", "It's not my screwdriver." } },
    { XRAY, XRAY, { "I sent away for something from the back of a comic.", "Six to eight weeks, they said. I've been very good about it.", "It came!", "They're X-ray glasses.", "I'm already wearing glasses." } } };
enum : uint8_t { TALES_N = sizeof(TALES) / sizeof(TALES[0]) };
static const Step B_OTHER[] = { { REST, 60, 0, 0, 0, 0, 0, 0 }, { STARE, 25, 0, OPEN, 0, 0, 0, 0 }, { SHIFTY, 25, 0, GLANCE | OPEN, 0, 0, 0, 0 }, { FLAT, 45, 0, 0, 0, 0, 0, "...No." } };
static const Step B_CREDITS[] = { { SHIFTY, 40, 0, 0, 0, CREDITS, 0, "Is that... my name?" }, { LOOK, 90, 0, OPEN, 0, CREDITS, 0, 0 }, { SMUG, 60, 0, 0, 0, CREDITS, 0, 0 }, { FLAT, 45, 0, 0, 0, CREDITS, 0, "They spelled it right. I checked." } };
static const Step B_BREAK[] = {
    { LOOK, 30, 0, 0, SIGN, 0, 0, "I'm taking my break." }, { LOOK, 45, 120, 0, SIGN, 0, 0, 0 }, { REST, 220, 120, 0, SIGN, 0, 0, 0 }, { REST, 45, 0, 0, SIGN, 0, 0, 0 },
    { SHIFTY, 40, 0, GLANCE, 0, 0, 0, "Did anything happen?" } };
static const Step B_DAWN[] = {
    { SIT, 80, 0, 0, 0, 0, 0, 0 }, { SIT, 70, 0, 0, 0, 0, 0, "We made it." }, { SIT, 60, 0, 0, 0, 0, 0, "You didn't have to stay." }, { SIT, 90, 0, 0, 0, 0, 0, "I'm glad somebody was up." } };

struct Bit { const Step* s; uint8_t n; };
#define BIT(a) { a, (uint8_t)(sizeof(a) / sizeof(a[0])) }
enum Id : uint8_t { BUILD, SETUP, MIDDLE, PAYOFF, OTHER, ROLL, BREAK, DAWN, BITS_N };
static const Bit BITS[] = { BIT(B_BUILD), BIT(B_SETUP), BIT(B_MIDDLE), BIT(B_PAYOFF), BIT(B_OTHER), BIT(B_CREDITS), BIT(B_BREAK), BIT(B_DAWN) };
#undef BIT

// ---- what is on just now -------------------------------------------------------
static uint8_t  s_bit = BITS_N, s_step = 255;      // the bit, and the last step whose line he has said
static bool     s_flip = false;                     // the same thing the other way round
static uint32_t s_len = 0, s_dueAt = 0;            // how long it is; the soonest the next may come
static const char* const* s_words = nullptr;        // lines filled in when it starts
static uint8_t  s_tale = 0;                         // which story the props belong to
static bool on() { return Gag::s_gag == Gag::LIFE && s_bit < BITS_N; }

static bool start(uint8_t b, uint32_t now, bool flip = false, const char* const* words = nullptr) {
    if (!canGag()) return false;
    s_bit = b; s_step = 255; s_flip = flip; s_words = words; s_len = 0;
    for (uint8_t i = 0; i < BITS[b].n; i++) s_len += BITS[b].s[i].ds * 100u;
    Gag::s_gag = Gag::LIFE; Gag::s_from = now; Gag::s_last = 0; Gag::s_now = now;
    mood = Mood::IDLE;
    nextIdleAt = now + s_len + tempo(7000) + random(0, 9000);
    return true;
}
// Which step, and when it began.
static uint8_t stepAt(uint32_t e, uint32_t& from) {
    const Bit& b = BITS[s_bit]; uint8_t i = 0; from = 0;
    while (i + 1 < b.n && e >= from + b.s[i].ds * 100u) { from += b.s[i].ds * 100u; i++; }
    return i;
}
static int s_adj = 0, s_adjL = 0, s_lim = 999, s_over = 0;   // tenths of a body unit: how far he moves over for a thing that would not fit, on his right or his left, and how far he may; s_over: that in pixels
static int spot(const Step& s) {
    int v = s.to * 10; if (s_bit != BUILD && s.b != CREDITS) return v;
    v += s_bit == BUILD ? s_adjL : s_adj; return v < -s_lim ? -s_lim : v > s_lim ? s_lim : v;
}
static int walkX(uint32_t e, uint8_t i, uint32_t from) {       // tenths of a body unit
    const Step* s = BITS[s_bit].s; const int was = i ? spot(s[i - 1]) : 0, to = spot(s[i]), d = to > was ? to - was : was - to;
    const uint32_t ms = d ? (uint32_t)(d * 12 < s[i].ds * 100 ? d * 12 : s[i].ds * 100) : 1, in = e - from;
    return in >= ms ? to : was + (to - was) * (int)in / (int)ms;
}
static void pose(uint32_t e, Gag::Rig& r) {
    memset(&r, 0, sizeof r); r.size = 1.0f; r.mouth = -1;
    uint32_t from; const uint8_t i = stepAt(e, from);
    const Step& s = BITS[s_bit].s[i]; const Pos& p = POS[s.pos]; const Pos& q = POS[i ? BITS[s_bit].s[i - 1].pos : (uint8_t)REST];
    const uint32_t in = e - from; const int k = in >= 280 ? 256 : (int)(in * 256 / 280), kk = k * k / 256 * (768 - 2 * k) / 256;
    int v[11]; for (uint8_t j = 0; j < 11; j++) v[j] = q.v[j] * 10 + (p.v[j] - q.v[j]) * 10 * kk / 256;
    // Going home at the end, so nothing snaps back.
    if (i + 1 == BITS[s_bit].n && s_len - e < 260) { const int o = (int)(s_len - e); for (uint8_t j = 0; j < 11; j++) v[j] = POS[0].v[j] * 10 + (v[j] - POS[0].v[j] * 10) * o / 260; }
    switch (s.how & 15) {
        case TAP: { const int c = (int)(in % 520u), up = c < 330 ? c / 3 : 0; v[3] -= up; v[2] -= up / 4; if (c > 330 && c < 420) { v[4] += 90; v[7] += 90; } break; }
        case GLANCE: { const uint32_t h = s.ds * 50u; const int f = in < 250 ? 0 : in < h ? -210 : in < h + 200 ? 0 : 210; v[6] += f; v[5] += f / 2; break; }
        default: break;
    }
    const bool aL = v[0] != -140 || v[1] != 440, aR = v[2] != 140 || v[3] != 440; const int m = s_flip ? -1 : 1;
    if (s_flip) { int k = v[0]; v[0] = -v[2]; v[2] = -k; k = v[1]; v[1] = v[3]; v[3] = k; v[5] = -v[5]; v[6] = -v[6]; }
    r.armL = s_flip ? aR : aL; r.armR = s_flip ? aL : aR; r.front = (s.how & FRONT) != 0;
    float* const to[11] = { &r.lx, &r.ly, &r.rx, &r.ry, &r.head, &r.headX, &r.face, &r.dip, &r.up, &r.tilt, &r.lid };
    for (uint8_t j = 0; j < 11; j++) *to[j] = v[j] * (j < 4 ? 0.1f : 0.01f);
    r.mouth = p.mouth;
    if (s.how & OPEN) r.shut = 4;
    const int x = walkX(e, i, from), x2 = walkX(e + 40, i, from);
    r.dx = x * 0.1f * m; if (x2 != x) r.walk = (int8_t)((x2 > x ? 1 : -1) * m);
}

// ---- the props -----------------------------------------------------------------
// Everything in front of him or in his hands. Called from Gag::front().
static void front(TFT_eSPI& t, int cx, int hy, uint16_t key, int kb, float sc) {
    if (!on()) return;
    pen(t, sc, key, kb, s_flip);
    const Gag::Rig& r = Gag::s_rig;
    uint32_t from; const uint32_t e = Gag::s_now - Gag::s_from; const uint8_t i = stepAt(e, from); const Step& s = BITS[s_bit].s[i]; const int in = (int)(e - from), W_ = t.width();
    const int floorY = hy - (int)(r.dip * sc) + U(55), home = cx - (int)(r.dx * sc);
    const int lx = cx + (int)(r.lx * sc), ly = hy + (int)(r.ly * sc), rx = cx + (int)(r.rx * sc), ry = hy + (int)(r.ry * sc), mx = (lx + rx) / 2, my = (ly + ry) / 2;
    const int hx = s_flip ? lx : rx, hyy = s_flip ? ly : ry;    // the hand that does things
    for (uint8_t j = 0; j < 2; j++) { const uint8_t w = j ? s.b : s.a; switch (w) {
        case HAMMER: PUT(S_HAMMER, hx, hyy); break;
        case STORY: case STORY2: {
            const Tale& ta = TALES[s_tale]; const uint8_t p = w == STORY ? ta.prop : ta.prop2;
            int x = mx, y = my;
            if (i == 0) { const int k = in < 420 ? 420 - in : 0; x = home + U(27); y = floorY - (floorY - hy + U(20)) * k / 420 * k / 420; if (p != DRIVER && p != PIZZA) y -= U(6); }
            else y += p == DRIVER ? U(9) : p == PIZZA || p == PIZZA2 ? U(3) : 0;
            const Sh* const a[] = { S_PIZZA, S_PIZZA2, S_BOOK, S_DRIVER, S_XRAY }; static const uint8_t n[] = { sizeof S_PIZZA / 5, sizeof S_PIZZA2 / 5, sizeof S_BOOK / 5, sizeof S_DRIVER / 5, sizeof S_XRAY / 5 };
            cut(a[p - PIZZA], n[p - PIZZA], x, y);
            break; }
        case SIGN: { if (s_q < 448) s_q = 448; PUT(S_SIGN, home, floorY); const int sz = U(34) / 54; Gag::letter(t, home - 27 * sz, floorY - U(16) - 4 * sz, sz, "BACK IN 5", PAL[K], PAL[CR]); break; }
        case CREDITS: {
            static const char* const C[] = { "STARRING", "SQUACHY", "", "WRITTEN BY", "SQUACHY", "", "STUNTS", "THE FLOOR", "", "THE VAN", "AS ITSELF", "", "CATERING", "GUM", "", "NO ROUTERS", "WERE HARMED", "", "THE END" };
            int l = home + U(28); if (s_over > 0) { l = home + U(24) - s_over; if (l < U(42)) l = U(42); }
            const int room = W_ - l, sz = U(10) >= 22 && room >= 132 ? 2 : 1, lh = 9 * sz + 3, x = l + room / 2, y0 = floorY - (int)(e / (sz == 2 ? 48u : 90u));
            for (uint8_t k = 0; k < sizeof C / sizeof C[0]; k++) { const int y = y0 + k * lh; if (y > hy + U(4) && y <= floorY - lh) Gag::letter(t, x - (int)strlen(C[k]) * 3 * sz, y, sz, C[k], PAL[k % 3 ? W : CY], PAL[K]); }
            break; }
        default: break;
    } }
}

// ---- moods -----------------------------------------------------------------------
enum Mo : uint8_t { FINE, GREAT, BORED, GRUMPY, JUMPY, COZY, MO_N };       // lifeFeel()'s numbers
static uint8_t  s_mo = FINE;
static uint32_t s_moAt = 0;
// Tenths: dip, head, headX, face, lids, tilt; his mouth; and his pace in percent.
struct Stand { int8_t dip, head, headX, face, lid, tilt, mouth; uint8_t pace; };
static const Stand STANDS[MO_N] = { { 0, 0, 0, 0, 0, 0, -1, 100 }, { -8, -26, 0, 0, 0, 0, Look::M_GRIN, 80 }, { 42, 44, -20, 10, 5, 0, Look::M_FLAT, 125 },
                                    { 14, 18, 14, 40, 3, 14, Look::M_FROWN, 115 }, { 12, 6, 0, 30, 0, -9, Look::M_WAVY, 65 }, { 60, 20, 8, 0, 6, 0, Look::M_SMIRK, 135 } };
static const char* const MOODS[MO_N - 1][5] = {
    { "Today I could lift a car. A small one. In a picture.", "I like everybody. Even the van.", "I'd whistle, but I'd have to have lips.", "I found a quarter in the couch. We don't have a couch.", "Good hair day. All of it." },
    { "I counted the pixels. I got a different number.", "I've read the back of everything in here.", "I'm bored in a way that takes up space.", "Is there a second page to this?", "I tried watching paint dry. It's a screen." },
    { "I'm fine. This is my fine face.", "Don't look at me. Look at the counters.", "Somebody moved my spot four pixels.", "I'm not mad. I'm writing it down.", "Everything's too loud, and nothing's on." },
    { "What was that? Was that you? It was you.", "I don't like how quiet that router is.", "If I stop looking, that's when it happens.", "I've had one soda. One. It was a large.", "Everybody act normal. MORE normal." },
    { "This is nice. Nobody ruin it.", "I could go for a blanket and a documentary.", "The good kind of quiet. Not the other kind.", "It's warm in here. That's the processor.", "Five more minutes. Then five more." } };
static void feel(uint8_t m, uint32_t now) { s_mo = m; s_moAt = now ? now : 1; }
static const Stand& stand() { return STANDS[s_mo]; }
static float pace() { return stand().pace * 0.01f; }
// The one thing a mood keeps doing: a bounce, or looking behind him.
static void fidget(uint32_t now, float& dip, float& face, float scale) {
    if (s_mo == GREAT) dip += sinf(now / 260.0f) * scale; else if (s_mo == JUMPY) { const uint8_t k = (now / 700u) % 7u; face *= k == 1 || k == 2 ? -1 : k == 4 ? 1 : 0; }
}

// ---- what he remembers of you and the evening ---------------------------------------
static uint8_t s_proj = 255;             // high half: which project; low half: how many parts of it are up (saved)
static uint32_t s_projAt = 0;
static void projLoad() { if (s_proj == 255) { s_proj = s_petPrefs.getUChar("proj", 0); if ((s_proj >> 4) > 2 || (s_proj & 15) > 8) s_proj = 0; } }
static const char* const PROJ_SAY[4][3] = { { "I'm building something. It's a surprise. For me.", "That's one more part.", nullptr }, { nullptr, "It's done. It gets one channel. It's a man describing a sandwich.", "Nobody touch the dish." },
    { nullptr, "It's done. It's bigger on the inside. It isn't.", "There's a password. It's 'password.'" }, { nullptr, "It's done. He's perfect. He can't do anything.", "He's got my eyes. They were in a drawer." } };
// He says something about it when he starts one, half way, and when it is done.
static const char* const* projSay() { static const char* const NONE[3] = { nullptr, nullptr, nullptr }; const uint8_t n = s_proj & 15; return n == 7 ? PROJ_SAY[(s_proj >> 4) + 1] : n == 0 || n == 4 ? PROJ_SAY[0] : NONE; }
static uint8_t  s_stage[TALES_N] = {};    // of each story: 0 not begun, 1 begun, 2 half way, 3 told
static uint32_t s_taleAt = 0;             // when the next part of any of them may come
static uint8_t s_rare = 0;                // how many of the long night's he has done
static uint32_t s_rareFrom = 0, s_dawnDay = 0;   // the hour he started counting from: he starts over at every sunrise

// ---- behind him -------------------------------------------------------------------
// One sunrise: five flat bands and a sun coming up behind the street, in place of the background.
static bool backdrop(TFT_eSPI& t, uint32_t now, int w, int h, int floorY) {
    if (!on() || s_bit != DAWN) return false;
    static const uint8_t SKY[] = { PU, MG, PK, OR, YE };
    s_t = &t; box(0, 0, w, h, NV);
    const int e = (int)(now - Gag::s_from), up = (e > 22000 ? 22000 : e) * floorY / 22000, bw = w / 9 + 1;
    for (int i = 0; i < 5; i++) { int y = floorY - up + i * (floorY / 7); if (y < 0) y = 0; if (y < floorY) box(0, y, w, floorY - y, SKY[i]); }
    dot(w * 3 / 4, floorY - up * 3 / 5 + h / 12, h / 9, W);
    for (int i = 0; i < 9; i++) { const int k = (i * 37 + 11) % 5, bh = h * (18 + k * 6) / 100; box(i * bw, floorY - bh, bw - (k & 1 ? 2 : 0), bh, CT); }
    box(0, floorY, w, h - floorY, CT);
    return true;
}
static void back(TFT_eSPI& t, int home, int floorY, float sc, uint32_t now, uint16_t key, int kb) {
    pen(t, sc, key, kb, false);
    const int w = t.width(), overL = U(62) - home; s_over = home + U(60) - w; s_lim = (int)((home < w - home ? home : w - home) * 10 / sc) - 200; if (s_lim < 0) s_lim = 0;
    s_adj = s_over > 0 ? -(int)(s_over * 10 / sc) : 0; s_adjL = overL > 0 ? -(int)(overL * 10 / sc) : 0;
    projLoad(); int px = home - U(46); if (px < U(16)) px = U(16);     // whatever he is building, over on the left
    cut(S_PROJ[s_proj >> 4], (uint8_t)((s_proj & 15) * 2), px, floorY);
    if (on() && s_bit == OTHER) {                                      // nobody. There is nobody back there
        const int e = (int)(now - Gag::s_from);
        if (e < 8500) { const float s = sc * 0.42f; const int8_t was = s_stepDir; const int y = floorY - U(9) - (int)(55 * s); s_stepDir = -1; drawBody(t, w + U(8) - e / 10 * (w + U(16)) / 850, y, y, now, Mood::WALK, s, false, false); s_stepDir = was; }
    }
}

// ---- who decides -------------------------------------------------------------------
// Late enough for a blanket. With no clock he goes by how long he has been up.
static bool lateNow(uint32_t now) { if (!Clock::trusted()) return now > 21600000u; const int h = Clock::hour(); return h < 5 || h >= 22; }
static bool deal(uint32_t now) {
    if (!s_moAt) feel(FINE, now);
    else if (now - s_moAt > 900000u + (now >> 5) % 600000u) {              // it wears off, into whatever fits the hour
        const bool alone = now - lastInteraction > 2400000u;
        feel(alone && s_mo != BORED ? BORED : s_mo != COZY && lateNow(now) ? COZY : s_mo == FINE ? (uint8_t)random(1, MO_N) : (uint8_t)FINE, now);
    }
    if (!canGag() || (s_dueAt && !due(now, s_dueAt)) || s_company) return false;
    const char* const* words = nullptr; uint8_t b = BITS_N;
    const uint32_t hrs = now / 3600000u; const bool clock = Clock::trusted(); const uint32_t day = clock ? (uint32_t)Clock::localDay() : 0;
    if (clock ? Clock::hour() == 6 && hrs >= 2 && s_dawnDay != day : hrs - s_rareFrom >= 7) { s_dawnDay = day; s_rareFrom = hrs; s_rare = 0; b = DAWN; }
    else if (s_rare < 3 && hrs - s_rareFrom > s_rare) { b = (uint8_t)(OTHER + s_rare++); if (b == BREAK && chained()) return false; }     // on a ball and chain he goes nowhere
    else if (now > 240000u && (!s_taleAt || due(now, s_taleAt))) {         // the next part of a story, never the same one twice running
        static uint8_t last = 255; uint8_t got = 255, n = 0;
        for (uint8_t i = 0; i < TALES_N; i++) if (s_stage[i] < 3 && i != last && random(0, ++n) == 0) got = i;
        if (got == 255) { memset(s_stage, 0, sizeof s_stage); last = 255; s_taleAt = now + 5400000u; return false; }
        last = s_tale = got; b = (uint8_t)(SETUP + s_stage[got]); words = TALES[got].say + s_stage[got]; s_stage[got]++; s_taleAt = now + 660000u + (uint32_t)random(0, 420000);
    } else if (now > 420000u && !chained() && (!s_projAt || now - s_projAt > 1500000u)) {
        projLoad(); s_projAt = now;
        if ((s_proj & 15) >= 8) s_proj = (uint8_t)((((s_proj >> 4) + 1) % 3) << 4);            // that one's done: the next
        b = BUILD; words = projSay();
    } else return false;
    if (!start(b, now, b == BUILD, words)) return false;
    s_dueAt = now + s_len + (uint32_t)((95000 + random(0, 60000)) * Settings::banterScale());
    return true;
}
static const char* moodLine() {
    return s_mo != FINE && random(0, 4) == 0 ? pick(MOODS[s_mo - 1]) : nullptr;
}

// Once a frame while one is on: the next step's line, and the odd thing that happens in one.
static void run(uint32_t now) {
    const uint32_t e = now - Gag::s_from; uint32_t from; const uint8_t i = stepAt(e, from);
    if (i != s_step) {
        s_step = i; const Step& s = BITS[s_bit].s[i];
        const char* l = s.word && s_words ? s_words[s.word - 1] : s.line;
        if (l && Settings::banter()) { s_gagLine = true; say(l, s.ds * 100u > 5200u ? 5000u : s.ds * 100u - 200u); s_gagLine = false; s_lineLow = false; }
        if (s_bit == BUILD && i == 4) { s_proj++; s_petPrefs.putUChar("proj", s_proj); }
    }
    pose(e, Gag::s_rig);
}
}   // namespace Life
static bool lifeOn() { return Life::on(); }
static void lifeFeel(uint8_t m, uint32_t now) {
    // A catch only gets to him now and then, or anywhere busy he would never be anything but jumpy.
    if (m == Life::JUMPY && (now - Life::s_moAt < 600000u || random(0, 3))) return;
    Life::feel(m, now);
}
