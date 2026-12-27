// VAPOR SHAGGY's visits. Included by pet.cpp, inside namespace Pet.
//
// A nod to a certain 1991 game about small people who keep walking until
// somebody gives them a job. He used to walk on, insult Squachy and walk off.
// Now he has jobs: dealt like cards, so none comes back until the rest have
// been, and a tap on him deals the next one there and then.
#include "pick_line.h"

static const float    G        = 0.0018f;       // pixels per ms squared: up and down are two halves of one jump
static const uint32_t PERCH_MS = 3200;          // long enough to read the line
static const int      SCALE    = 3;
static const int      SPR      = LILGUY_W * SCALE;
static const float    RUN_PXMS = 0.075f;        // 75 px a second, a trot
static const uint32_t STEP_MS  = 380, DIG_MS = 2600, TICK_MS = 650;
static const int      STAIR_W  = 9, STAIRS = 14, LINE_N = 6;

enum class Job : uint8_t { TALK, JUMP, FLOAT, BUILD, DIG, BLOCK, COUNT, PARADE, N };
enum class Phase : uint8_t { AWAY, RUN_IN, HECKLE, UP, PERCH, DOWN, FLOAT, BUILD, DIG, UNDER, BLOCK, COUNT, POP, PARADE, RUN_OUT };

static Phase     s_phase   = Phase::AWAY;
static Job       s_job     = Job::TALK;
static int8_t    s_jobAsk  = -1;                // the emulator's, for the next visit
static uint8_t   s_jobsDealt = 0;               // a bit each
static uint32_t  s_quipsDealt = 0;
static uint32_t  s_nextAt  = 0, s_at = 0;       // the next visit; when this phase began
static bool      s_fromLeft = true, s_popped = false;
static const char* s_line  = nullptr;
static float     s_x = -100.0f, s_y = 0.0f;
static float     s_fromX = 0, s_landX = 0, s_fromY = 0, s_toY = 0, s_tHalf = 1;
static int16_t   s_stairX = 0, s_stairY = 0, s_holeX = 0;       // the middle of the bottom step, and the floor
static uint8_t   s_stairN = 0, s_stairUp = 0, s_stairRise = 0;  // how many he means to lay, how many he has, how high each is
static uint32_t  s_stairGone = 0;               // when they started to go
static int       s_vX = -100, s_vY = 0;         // where he is, screen pixels, for a finger

static uint8_t vaporDeal(uint8_t allowed) {     // one of the jobs in `allowed` he has not done lately
    uint8_t left = allowed & (uint8_t)~s_jobsDealt;
    if (!left) { s_jobsDealt &= (uint8_t)~allowed; left = allowed; }
    uint8_t got = 0, n = 0;
    for (uint8_t j = 0; j < (uint8_t)Job::N; j++) if (((left >> j) & 1) && random(0, ++n) == 0) got = j;
    s_jobsDealt |= (uint8_t)(1u << got);
    return got;
}
static const char* vaporQuip() {
    const uint32_t all = (1ul << QUIPS_N) - 1;
    if (!(~s_quipsDealt & all)) s_quipsDealt = 0;
    uint8_t got = 0, n = 0;
    for (uint8_t q = 0; q < QUIPS_N; q++) if (!((s_quipsDealt >> q) & 1) && random(0, ++n) == 0) got = q;
    s_quipsDealt |= 1ul << got;
    return QUIPS[got];
}
static void vaporTo(Phase p, uint32_t now) { s_phase = p; s_at = now; }

// Everything he holds or leaves behind is drawn in his own fat pixels, with his
// own dark line round it. (gx, gy) is counted from his top left corner.
static void cells(TFT_eSPI& t, int x, int y, bool flip, int gx, int gy, int gw, int gh, uint16_t c) {
    if (flip) gx = LILGUY_W - gx - gw;
    t.fillRect(x + gx * SCALE - 1, y + gy * SCALE - 1, gw * SCALE + 2, gh * SCALE + 2, 0x0800);
    t.fillRect(x + gx * SCALE, y + gy * SCALE, gw * SCALE, gh * SCALE, c);
}
static void brolly(TFT_eSPI& t, int x, int y, bool flip) {
    cells(t, x, y, flip, 6, -3, 1, 7, 0xC618);                       // the stick
    // Three outlined rows, then the panels over the lines between them.
    static const int8_t ROW[3][2] = { { 0, 13 }, { 1, 11 }, { 3, 7 } };
    for (int k = 0; k < 3; k++) cells(t, x, y, flip, ROW[k][0], -5 - k, ROW[k][1], 1, Theme::VAPOR_PINK);
    const int l = x + (flip ? LILGUY_W - 13 : 0) * SCALE;
    for (int k = 0; k < 3; k++) {
        const int a = k * 5, w = 3;                                  // pink, white, pink, white, pink
        t.fillRect(l + a * SCALE, y - 5 * SCALE, w * SCALE, SCALE, Theme::VAPOR_PINK);
        t.fillRect(l + (a ? a : 1) * SCALE, y - 6 * SCALE, (a && a < 10 ? w : w - 1) * SCALE, SCALE + 1, Theme::VAPOR_PINK);
        if (k < 2) t.fillRect(l + (a + 3) * SCALE, y - 6 * SCALE, 2 * SCALE, 2 * SCALE, Theme::WHITE);
    }
    t.fillRect(l + 5 * SCALE, y - 7 * SCALE, 3 * SCALE, SCALE + 1, Theme::VAPOR_PINK);
}
static void vaporStairs(TFT_eSPI& t, uint32_t now) {
    if (!s_stairUp) return;
    const int gone = s_stairGone ? (int)((now - s_stairGone) / 70) : 0;    // from the bottom, one at a time
    if (gone >= s_stairUp) { s_stairUp = 0; s_stairGone = 0; return; }
    const int d = s_fromLeft ? 1 : -1;
    for (int k = gone; k < s_stairUp; k++) {
        const int x = s_stairX + d * k * STAIR_W - STAIR_W / 2 - 1, y = s_stairY - (k + 1) * s_stairRise;
        t.fillRect(x - 1, y - 1, STAIR_W + 4, 6, 0x0800);
        t.fillRect(x, y, STAIR_W + 2, 4, k & 1 ? Theme::VAPOR_PINK : Theme::CYAN);
    }
}
static void vaporHole(TFT_eSPI& t, int cx, int floor) {
    t.fillRect(cx - 14, floor - 3, 28, 4, 0x52AA);
    t.fillRect(cx - 12, floor - 2, 24, 3, 0x0000);
}
static void vaporSay(TFT_eSPI& t, int x, int y, int screenW, const char* s, bool level) {
    // Level with him up on the head, where over it is behind the buttons; over
    // him on the floor, where level with him is the NEARBY headline.
    t.setTextSize(1);
    const int bw = t.textWidth(s) + 8;
    const int bx = !level ? x + (SPR - bw) / 2 : x + SPR + 4 + bw <= screenW - 2 ? x + SPR + 4 : x - bw - 4;
    int by = level ? y + 6 : y - 18;
    if (by < 22) by = 22;
    bubble(t, bx, by, screenW, s);
}
// On the ground, walking or talking: he can be given something to do.
bool vaporTap(int x, int y, uint32_t now) {
    now = pnow(now);
    if (Squachy::petChoice() != Squachy::PetId::SHAGGY || !(s_phase == Phase::RUN_IN || s_phase == Phase::HECKLE || s_phase == Phase::RUN_OUT)) return false;
    x /= s_k; y /= s_k;
    if (x < s_vX - 8 || x > s_vX + SPR + 8 || y < s_vY - 10 || y > s_vY + SPR + 8) return false;
    s_job = (Job)vaporDeal(1u << (int)Job::BUILD | 1u << (int)Job::DIG | 1u << (int)Job::BLOCK | 1u << (int)Job::COUNT);
    s_line = nullptr;
    s_stairUp = 0;
    vaporTo(s_job == Job::BUILD ? Phase::BUILD : s_job == Job::DIG ? Phase::DIG : s_job == Job::BLOCK ? Phase::BLOCK : Phase::COUNT, now);
    s_stairN = 0;                               // worked out where he stands
    Sound::play(Sound::Id::WD_FIX);
    return true;
}
void vaporJob(int8_t j) { s_jobAsk = j; s_nextAt = 1; }

static void vaporTick(TFT_eSPI& t, uint32_t now, int screenW, int bandTop, int bandBottom, int cx, int halfW) {
    const int   bot = bandBottom;               // the pets' own floor, not Squachy's feet
    const float ground = (float)(bot - SPR), sq = (float)halfW / 24.0f;
    // Feet a little into the fur: the cowlick stands either side of him.
    const float headY = (float)zCrownY() + 3.0f * sq - (float)SPR;
    const float d = s_fromLeft ? 1.0f : -1.0f;
    const uint32_t e = now - s_at;
    // Picked up mid-visit: he leaves, he does not vanish. Off the head he drops;
    // off his stairs he comes down on the umbrella.
    if (Squachy::isHeld()) {
        if (s_phase == Phase::AWAY) return;
        if (s_phase == Phase::RUN_IN || s_phase == Phase::HECKLE || s_phase == Phase::BLOCK) vaporTo(Phase::RUN_OUT, now);
        else if (s_phase == Phase::BUILD) { s_fromX = s_x; s_fromY = s_y; s_line = nullptr; vaporTo(Phase::FLOAT, now); }
        else if (s_phase == Phase::UP || s_phase == Phase::PERCH) {
            s_fromX = s_landX = s_x; s_fromY = s_y; s_toY = ground;
            s_tHalf = ground - s_y > 1.0f ? sqrtf(2.0f * (ground - s_y) / G) : 1.0f;
            vaporTo(Phase::DOWN, now);
        }
    }
    bool walking = false, open = false, arms = false, level = false, hidden = false;
    int  clip = 32767, shake = 0;
    const char* say = nullptr;
    switch (s_phase) {
    case Phase::AWAY:
        if (!s_nextAt) s_nextAt = now + 8000u;      // first appearance, after a beat
        if (pending(now, s_nextAt)) return;
        s_fromLeft = random(0, 2) == 0;             // either side, so he is not a metronome
        s_job  = s_jobAsk >= 0 ? (Job)s_jobAsk : s_popped ? Job::TALK : (Job)vaporDeal(0xFF);
        s_jobAsk = -1;
        s_line = s_popped ? "i'm fine. don't ask." : vaporQuip();
        s_popped = false;
        s_stairN = s_stairUp = 0; s_stairGone = 0;
        s_x = s_fromLeft ? -(float)SPR : (float)screenW;
        s_y = ground;
        if (s_job == Job::FLOAT) {                  // down out of the sky, on the side with the room
            s_fromX = s_fromLeft ? (float)(cx - halfW - SPR) : (float)(cx + halfW);
            if (s_fromX < 4) s_fromX = 4;
            if (s_fromX > screenW - SPR - 4) s_fromX = (float)(screenW - SPR - 4);
            s_fromY = (float)(bandTop - SPR);
        }
        vaporTo(s_job == Job::FLOAT ? Phase::FLOAT : s_job == Job::PARADE ? Phase::PARADE : Phase::RUN_IN, now);
        return;
    case Phase::RUN_IN: {
        float target = s_fromLeft ? (float)(cx - halfW - SPR) : (float)(cx + halfW);
        if (s_job == Job::BUILD) {                  // room for the stairs
            target -= d * 60.0f;
            if (s_fromLeft && target < 6) target = 6;
            if (!s_fromLeft && target > screenW - SPR - 6) target = (float)(screenW - SPR - 6);
        }
        const float stride = RUN_PXMS * (float)e;
        s_x += d * stride; s_at = now; s_y = ground; walking = true;
        if (d * (s_x - target) >= 0) {
            // Onto the mark only if it is within this stride: if Squachy jumped
            // back past him he stops where he is rather than leaping to it.
            if (fabsf(s_x - target) <= stride + 1.0f) s_x = target;
            if (s_job == Job::JUMP) {
                s_fromX = s_x; s_landX = s_fromLeft ? (float)(cx + halfW) : (float)(cx - halfW - SPR);
                s_fromY = ground; s_toY = headY;
                s_tHalf = ground - headY > 1.0f ? sqrtf(2.0f * (ground - headY) / G) : 1.0f;
                vaporTo(Phase::UP, now);
            } else vaporTo(s_job == Job::BUILD ? Phase::BUILD : s_job == Job::DIG ? Phase::DIG : s_job == Job::BLOCK ? Phase::BLOCK
                         : s_job == Job::COUNT ? Phase::COUNT : Phase::HECKLE, now);
        }
        break; }
    case Phase::HECKLE:
        s_y = ground; say = s_line;
        if (e >= PERCH_MS || !s_line) vaporTo(Phase::RUN_OUT, now);
        break;
    case Phase::UP: {
        const float k = (float)e / s_tHalf;
        if (k >= 1.0f) { s_x = (s_fromX + s_landX) * 0.5f; s_y = s_toY; s_fromX = s_x; s_fromY = s_y; vaporTo(Phase::PERCH, now); break; }
        s_y = s_fromY - (G * s_tHalf * e - 0.5f * G * e * e);
        s_x = s_fromX + ((s_fromX + s_landX) * 0.5f - s_fromX) * k;
        break; }
    case Phase::PERCH: {
        // On the crown wherever it is now, bob and amble and all; the first
        // moment is the last step onto it.
        const float k = e < 300 ? e / 300.0f : 1.0f;
        s_x = s_fromX + ((float)(cx - SPR / 2) - s_fromX) * k;
        s_y = s_fromY + (headY - s_fromY) * k;
        say = s_line; level = true;
        if (e >= PERCH_MS) {
            s_fromX = s_x; s_fromY = s_y; s_toY = ground;
            s_landX = s_fromLeft ? (float)(cx + halfW) : (float)(cx - halfW - SPR);
            s_tHalf = ground - s_y > 1.0f ? sqrtf(2.0f * (ground - s_y) / G) : 1.0f;
            vaporTo(Phase::DOWN, now);
        }
        break; }
    case Phase::DOWN:
        if ((float)e >= s_tHalf) { s_y = s_toY; s_x = s_landX; vaporTo(Phase::RUN_OUT, now); break; }
        s_y = s_fromY + 0.5f * G * e * e;
        s_x = s_fromX + (s_landX - s_fromX) * ((float)e / s_tHalf);
        break;
    case Phase::FLOAT:
        s_y = s_fromY + 0.045f * e;
        s_x = s_fromX + 6.0f * sinf(e / 420.0f);
        open = true;
        if (s_y >= ground) { s_y = ground; vaporTo(Phase::HECKLE, now); }
        break;
    case Phase::BUILD: {
        if (!s_stairN) {
            // From his feet to the side of Squachy's head, if that is ahead of
            // him and far enough off; into thin air otherwise.
            const float mid = s_x + SPR / 2 + d * STAIR_W, edge = (float)cx - d * 14.0f * sq, run = d * (edge - mid);
            const int   up = bot - (int)(headY + SPR);
            int n = run > 3 * STAIR_W ? (int)(run / STAIR_W) + 1 : 9;
            if (n > STAIRS) n = STAIRS;
            s_stairN = (uint8_t)n; s_stairUp = 1;
            s_stairRise = (uint8_t)(run > 3 * STAIR_W && up > 12 ? up / n : 8);
            s_stairX = (int16_t)mid; s_stairY = (int16_t)bot; s_fromX = s_x;
        }
        const int k = (int)(e / STEP_MS);
        const float f = (float)(e % STEP_MS) / STEP_MS, go = f < 0.6f ? 0 : (f - 0.6f) / 0.4f;     // lays it, then takes it
        const float x0 = k ? s_stairX + d * (k - 1) * STAIR_W - SPR / 2 : s_fromX, x1 = s_stairX + d * k * STAIR_W - SPR / 2;
        s_x = x0 + (x1 - x0) * go;
        s_y = ground - s_stairRise * (k + go);
        walking = go > 0;
        arms = !walking;
        if (k + 1 > s_stairUp) s_stairUp = (uint8_t)(k + 1 > s_stairN ? s_stairN : k + 1);
        if (k >= s_stairN) {
            s_x = x0; s_y = ground - s_stairRise * s_stairN;
            s_fromX = s_x; s_fromY = s_y;
            const bool there = fabsf(s_x + SPR / 2 - cx) < 20.0f * sq && fabsf(s_y - headY) < 24.0f;
            s_line = there ? "up to code. mine." : "that's all the bricks";
            vaporTo(there ? Phase::PERCH : Phase::FLOAT, now);
        }
        break; }
    case Phase::DIG: {
        const float k = (float)e / DIG_MS;
        s_holeX = (int16_t)(s_x + SPR / 2);
        vaporHole(t, s_holeX, bot);
        s_y = ground + k * SPR; clip = bot - 1; walking = true;
        for (int i = 0; i < 7; i++) {           // what comes out of it
            const uint32_t m = (now + i * 97) % 520;
            const float a = (float)m, vx = (i - 3) * 0.045f;
            const int dy = (int)(0.17f * a - 0.00042f * a * a);
            if (dy > 0) t.fillRect(s_holeX + (int)(vx * a) - 1, bot - 3 - dy, 3, 3, i & 1 ? 0x8C51 : 0x52AA);
        }
        if (k >= 1.0f) { Squachy::tryCompanionLine("I just had that floor done.", now); vaporTo(Phase::UNDER, now); hidden = true; }
        break; }
    case Phase::UNDER:                          // under the floor is over the ceiling
        hidden = true;
        if (e < 900) vaporHole(t, s_holeX, bot);
        if (e >= 1500) { s_fromX = s_x; s_fromY = (float)(bandTop - SPR); s_line = "huh. it's round."; vaporTo(Phase::FLOAT, now); }
        break;
    case Phase::BLOCK: {
        // Nobody gets past. Somebody would like to.
        s_y = ground; arms = true;
        const float stop = s_x - d * (SPR + 3), out = s_fromLeft ? -(float)SPR : (float)screenW;
        const uint32_t walk = (uint32_t)(fabsf(stop - out) / RUN_PXMS), at = 700 + walk, turn = at + 4400;
        if (e > 700) {
            const bool back = e > turn, moving = e < at || back;
            const float x = e < at ? out + d * RUN_PXMS * (e - 700) : back ? stop - d * RUN_PXMS * (e - turn) : stop;
            Theme::drawLilGuy(t, (int)x, bot, moving ? now + 200 : 0, SCALE, back ? s_fromLeft : !s_fromLeft);
            if (e >= at && e < at + 1500)              vaporSay(t, (int)x, (int)ground, screenW, "excuse me", false);
            else if (e >= at + 2900 && e < turn + 700) vaporSay(t, (int)x, (int)ground, screenW, "fair", false);
        }
        if (e >= at + 1500 && e < at + 2900) say = "no";
        if (e > turn + walk) vaporTo(Phase::RUN_OUT, now);
        break; }
    case Phase::COUNT: {
        // A number over the head is never good news.
        s_y = ground;
        const int n = 5 - (int)(e / TICK_MS);
        if (n <= 0) { Squachy::tryCompanionLine("That's coming out of his deposit.", now); vaporTo(Phase::POP, now); hidden = true; break; }
        if (n <= 2) { shake = (now / 45) & 1 ? 1 : -1; arms = n == 1; }
        const char b[2] = { (char)('0' + n), 0 };
        const uint8_t was = t.textfont;
        t.setTextFont(1); t.setTextSize(2);
        const int tx = (int)s_x + SPR / 2 - 5, ty = (int)s_y - 20;
        t.fillRect(tx - 3, ty - 2, 16, 18, 0x0800);
        t.setTextColor(n <= 2 ? Theme::VAPOR_PINK : Theme::WHITE); t.setCursor(tx, ty); t.print(b);
        t.setTextSize(1); t.setTextFont(was);
        break; }
    case Phase::POP:                            // he is, after all, vapor
        hidden = true;
        for (int i = 0; i < 40; i++) {
            const uint32_t h = (uint32_t)i * 2654435761u;
            const float a = (float)e, vx = ((int)(h >> 24) - 128) * 0.0007f, vy = -0.03f - ((h >> 16) & 255) * 0.0006f;
            const int sz = e < 700 ? 4 : e < 950 ? 3 : 2;
            if (sz > 0) t.fillRect((int)(s_x + ((h >> 8) % SPR) + vx * a), (int)(s_y + ((h >> 3) % SPR) + vy * a + 0.00012f * a * a), sz, sz,
                                   i % 3 == 0 ? Theme::CYAN : i % 3 == 1 ? 0xFE9E : 0x9A1F);
        }
        if (e >= 1100) { s_popped = true; s_x = -100; s_phase = Phase::AWAY; s_nextAt = now + 25000u + (uint32_t)random(0, 20000); return; }
        break;
    case Phase::PARADE: {
        const float lead = (s_fromLeft ? -(float)SPR : (float)screenW) + d * RUN_PXMS * e;
        hidden = true;
        for (int i = LINE_N - 1; i >= 0; i--) {
            const int x = (int)(lead - d * i * 25);
            if (x < -SPR || x > screenW) continue;
            Theme::drawLilGuy(t, x, bot, now + i * 160, SCALE, !s_fromLeft);
        }
        const int third = (int)(lead - d * 50), last = (int)(lead - d * 25 * (LINE_N - 1));
        if (e > 2100 && e < 4100 && third > -SPR && third < screenW) vaporSay(t, third, (int)ground, screenW, "who's leading?", false);
        else if (e > 4500 && last > -SPR && last < screenW)          vaporSay(t, last, (int)ground, screenW, "not it", false);
        s_y = ground;
        if (d * (last - (s_fromLeft ? screenW : -SPR)) > 0) { s_x = -100; s_phase = Phase::AWAY; s_nextAt = now + 25000u + (uint32_t)random(0, 25000); return; }
        break; }
    case Phase::RUN_OUT:
        if (s_stairUp && !s_stairGone) s_stairGone = now;
        s_x += d * RUN_PXMS * (float)e; s_at = now; s_y = ground; walking = true;
        if (s_x > (float)screenW + 4.0f || s_x < -(float)SPR - 4.0f) {
            s_phase = Phase::AWAY; s_stairUp = 0;
            s_nextAt = now + 25000u + (uint32_t)random(0, 25000);
        }
        break;
    }
    if (s_phase == Phase::AWAY) return;
    vaporStairs(t, now);
    if (hidden) { s_vX = -100; return; }
    const int x = (int)s_x + shake, y = (int)s_y;
    s_vX = x; s_vY = y;
    if (open) brolly(t, x, y, !s_fromLeft);
    // He travels one way for the whole visit, so he faces the way he came in.
    // Standing, he shifts his weight now and then.
    Theme::drawLilGuy(t, x, y + SPR, walking ? now : (now / 900) & 1 ? 320 : 0, SCALE, !s_fromLeft, clip);
    if (arms) { cells(t, x, y, !s_fromLeft, -1, 4, 3, 1, 0xFE9E); cells(t, x, y, !s_fromLeft, 7, 4, 3, 1, 0xFE9E); }
    if (say) vaporSay(t, x, y, screenW, say, level);
}
