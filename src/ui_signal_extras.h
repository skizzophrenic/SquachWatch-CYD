// SIGNAL MODE: the extras. The blooper reel, the pet who wanders onto the
// desk, after hours, KNOW YOUR SIGNALS, and how to work the remote.
//
// Included from ui_signal.cpp, inside its anonymous namespace, after
// ui_signal_more.h (it uses the remote's drawing and the spokespets).
#pragma once
// device_info.h is included at the top of ui_signal.cpp, outside the namespace.

// ---- the pet who wanders onto the desk ---------------------------------------------------------
// Now and then the pet you picked (or one you've earned) walks on in front of
// the desk, says its piece in place of the second line, and walks off. It has
// the show to itself for that: a bubble over its head sat on the anchor's face
// on every screen (2026-12-22).
const char* const DESK_PET[8] = {
    nullptr,
    "AM I ON? HI MOM!",                       // shaggy
    "I'M NOT NEWS.|I'M A YETI.",              // yeti
    "LOOKS LIKE YOU'RE|READING THE NEWS.",    // clippy
    "BREAKING: TOAST.|MORE AT 11.",           // toaster
    "BOING.|THAT'S THE STORY.",               // ball
    "SAUCE REPORT:|SAUCY.",                   // meaty
    "LAMP IN THE|STUDIO. BRB.",               // mothman
};
uint8_t deskPetToday() {
    uint8_t p = (uint8_t)Squachy::petChoice();
    if (p >= 1 && p <= 7 && petEarned(p)) return p;
    for (uint8_t k = 0; k < 7; k++) { const uint8_t q = (uint8_t)(1 + (s_loop + k) % 7); if (petEarned(q)) return q; }
    return 0;
}
// Its turn: from the moment the first line is down to the third one's start.
constexpr uint32_t PET_IN = 200 + LINE_UP, PET_AT = PET_IN + 800, PET_OFF = 200 + LINE_MS + LINE_UP - 300, PET_OUT = 200 + 2 * LINE_MS;
uint8_t deskPet(uint32_t segT) {
    if (segT < PET_IN || segT >= PET_OUT || s_hijackDesk || s_rare != RA_NONE) return 0;
    if (!s_demo && hash32(s_loop * 41u + 7) % 3) return 0;
    const uint8_t p = deskPetToday();
    return s_anchor == ST_MEATY && p == CAM_MEATY ? 0 : p;   // he is already on
}
bool deskPetTalks(uint32_t segT) { return segT >= PET_AT - 200 && segT < PET_OFF + 300; }
const char* deskPetName(uint8_t p) {
    static const char* const N[8] = { "", "SHAGGY", "YETI", "C1IPPY", "T0@$TY", "BALL", "M3@TY", "MOTHMAN" };
    return N[p & 7];
}
const char* deskPetLine(uint8_t p) { return DESK_PET[p & 7]; }
// Its job title, a little better every time it wanders in.
const char* deskPetRole() {
    static const char* const R[] = { "NOT STAFF", "STILL NOT STAFF", "FOUND A LANYARD", "HAS A PARKING SPOT", "TECHNICALLY YOUR BOSS" };
    static uint32_t show = UINT32_MAX; static uint8_t n = 255;
    if (show != s_loop) { show = s_loop; n = n == 255 ? 0 : n < 4 ? n + 1 : 4; }
    return R[n];
}
// The tall upright screens have room to move the words up over its head.
int deskPetLift() { return W >= 240 && H * 10 > W * 12 ? SY(18) : 0; }
void drawDeskPet(TFT_eSPI& t, uint8_t p, uint32_t now, uint32_t segT) {
    const int stop = W * 80 / 100, off = W + SX(50);   // in front of the desk, clear of the talk spot
    const bool in = segT < PET_AT, out = segT >= PET_OFF;
    const int x = in ? off + (int)(prog(segT, PET_IN, PET_AT) * (stop - off)) : out ? stop + (int)(prog(segT, PET_OFF, PET_OUT) * (off - stop)) : stop;
    const bool tall = p == 1 || p == 2 || p == 7;   // shaggy, the yeti and the moth stand taller
    // Half its width and its height, in its own pixels: as big as fits under
    // the anchor's chin, or on the upright screens under the words.
    static const uint8_t HALF[8] = { 0, 8, 17, 14, 23, 11, 16, 16 }, HI[8] = { 0, 26, 52, 41, 25, 20, 31, 17 };
    int by = H - STRIP_H; const int room = slim() ? LOW_Y - STRIP_H + 2 + deskPetLift() : H * 45 / 100;
    int k = (int)((tall ? 2 : 3) * K + 0.5f);
    while (k > 1 && HI[p & 7] * k > room) k--;
    if (k < 1) k = 1;
    if (HI[p & 7] * k > room) by += HI[p & 7] * k - room;   // still too tall: its feet go behind the crawl, not its head behind the words
    int top = by;
    Pet::drawCameo(t, p, x, by, k, now, !in && !out, false, &top, in);   // in from the right, so facing left
    coverText(x - HALF[p & 7] * k, top, 2 * HALF[p & 7] * k, by - top);
}

// ---- the blooper reel ---------------------------------------------------------------------------
// Three takes. Squachy flubs, the boom mic dips in, a cue card falls, and
// the band can't hold it together.
const char* const FLUBS[3][3] = {
    { "GOOD EVENING. I'M|SQUACH- SQUATCH-|SQUAWK. AGAIN.",   "IS THAT A MIC?|HI, MIC. YOU'RE|IN THE SHOT.",   "THE CARD SAYS|'SAY SOMETHING|SMART.' ...SMART." },
    { "TONIGHT: %K|CAMERAS. NO.|THAT'S TOO MANY.",           "WHO KEEPS|DIPPING THAT?|IT'S A MIC. YES.",       "THE CARD SAYS|'LOOK SERIOUS.'|I'M TRYING." },
    { "GOOD EVENING.|I FORGOT THE|REST. LINE?",              "THE MIC IS|LISTENING. I KNOW|THAT ONE. WE DO A BIT.", "THE CARD JUST|SAYS 'HACK THE|PLANET.' FAIR." },
};
const char* const CUE_CARD[3] = { "SAY SOMETHING SMART", "LOOK SERIOUS", "HACK THE PLANET" };
void clapper(TFT_eSPI& t, int x, int y, int w, int h, uint32_t tt, int take) {
    const int sh = h / 5, body = y + sh + 2;
    bar(t, x, body, w, h - sh - 2, rgb(20, 20, 24)); t.drawRect(x, body, w, h - sh - 2, C_WHITE);
    for (int r = 1; r < 3; r++) t.drawFastHLine(x + 4, body + r * (h - sh) / 3, w - 8, rgb(90, 90, 100));
    const int lift = tt < 300 ? (int)((1.0f - prog(tt, 0, 300)) * h / 3) : 0;   // open, then clapped shut
    const int sy = y - lift;
    for (int i = 0; i < 6; i++) {   // the stick: black and white slants
        const int a = x + i * w / 6, b = x + (i + 1) * w / 6;
        const uint16_t c = (i & 1) ? C_WHITE : C_BLACK;
        t.fillTriangle(a, sy + sh, b, sy + sh, b + sh / 2, sy, c); t.fillTriangle(a, sy + sh, a + sh / 2, sy, b + sh / 2, sy, c);
    }
    t.drawRect(x, sy, w + sh / 2, sh + 1, C_WHITE);
    plainC(t, F_NEWS, x + w / 2, body + SY(6), "HTP NEWS", w - 6, 12, C_WHITE);
    char tk[12]; snprintf(tk, sizeof tk, "TAKE %d", take);
    plainC(t, F_ARCADE, x + w / 2, body + SY(28), tk, w - 6, 16, C_YEL);
}
void segBlooper(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    const uint8_t set = (uint8_t)(s_loop % 3), take = (uint8_t)(segT / 4600 > 2 ? 2 : segT / 4600);
    const uint32_t tt = segT - take * 4600;
    const int hx = W * 64 / 100, base = H - STRIP_H + SY(14); const float sc = 2.1f;
    const int headTop = base - (int)(80 * sc * K);
    // The flub's props: take 2 the boom mic, take 3 the cue card.
    if (take == 1 && tt > 900) {
        const int my = -SY(40) + (int)(fminf(1.0f, prog(tt, 900, 1500)) * (headTop + SY(10)));
        t.fillRect(hx - SX(70), 0, SX(4), my, rgb(120, 120, 130));
        t.fillRoundRect(hx - SX(84), my, SX(32), SY(20), SY(8), rgb(70, 70, 80));
        for (int i = 0; i < 10; i++) t.drawPixel(hx - SX(80) + (int)(hash32(i) % (uint32_t)SX(24)), my + 2 + (int)(hash32(i * 3) % (uint32_t)SY(16)), rgb(110, 110, 120));
    }
    const bool laugh = tt >= 3600;
    const VP pose = laugh ? VP::LAUGH : take == 1 && tt > 1500 ? VP::STARTLED : VP::NONE;
    squachy(t, castHost(), hx, base, now, sc, tt >= 700 && tt < 3600, pose);
    desk(t, base - (int)(28 * sc * K));
    if (take == 2 && tt > 900) {
        const float f = fminf(1.0f, prog(tt, 900, 1400));
        const int cw = SX(124), chh = SY(58), cx = SX(10), cy = -chh + (int)(f * (SY(28) + chh));
        t.fillRect(cx + 3, cy + 3, cw, chh, rgb(10, 10, 20)); t.fillRect(cx, cy, cw, chh, rgb(250, 248, 235)); t.drawRect(cx, cy, cw, chh, C_INK);
        textBlock(t, F_BLOCK, cx + cw / 2, cy + SY(6), CUE_CARD[set], cw - SX(10), 12, C_INK, 3);
    }
    if (tt < 700) clapper(t, SX(16), SY(44), SX(140), SY(96), tt, take + 1);
    else if (!laugh) {
        char b[96]; fillLine(FLUBS[set][take], nullptr, b, sizeof b);
        bubble(t, b, { hx, base, sc }, 0);
    } else {
        squachy(t, CAST_BAND, SX(54), H - STRIP_H + SY(10), now, 1.5f, true, VP::LAUGH);
        bigC(t, F_SHOUT, W / 2 - SX(30), SY(64), (now / 300) & 1 ? "HAHAHA!" : "HA HA HA!", SX(170), 26, C_YEL, C_INK, rgb(120, 0, 60), 3);
        if (tt > 4000) bigC(t, F_BLOCK, W / 2 - SX(30), SY(110), "CUT!", SX(120), 30, C_RED, C_INK, C_BLACK, 3);
    }
    bar(t, 0, 0, SX(130), SY(24), C_RED);
    plainC(t, F_SHOUT, SX(65), SY(4), "BLOOPERS", SX(122), 16, C_WHITE);
    strip(t, eng, now, "BLOOPERS", "# WE DO IT LIVE  # BADLY  # TAKE THREE IS THE ONE  ", C_YEL);
}

// ---- after hours ---------------------------------------------------------------------------------
// Late, after the sign-off: the test pattern, and Squachy asleep on the desk.
// Something new turns up and he wakes with a start.
uint8_t  s_ahK0 = 0;
uint32_t s_ahWake = 0;
void segAfterHours(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    if (segT < 120) { s_ahK0 = s_facts.k; s_ahWake = 0; }
    if (!s_ahWake && ((s_facts.k > s_ahK0) || (s_demo && segT > 6000 && segT < 15000))) s_ahWake = segT ? segT : 1;
    if (s_ahWake && segT >= s_ahWake + 9000) { s_ahWake = 0; s_ahK0 = s_facts.k; }   // ...and back to sleep, until the next one
    const bool awake = s_ahWake && segT >= s_ahWake;
    const uint32_t up = awake ? segT - s_ahWake : 0;
    static const uint16_t BARS[7] = { rgb(150, 150, 150), rgb(150, 150, 0), rgb(0, 150, 150), rgb(0, 150, 0), rgb(150, 0, 150), rgb(150, 0, 0), rgb(0, 0, 150) };
    const int bh = H * 55 / 100;
    for (int i = 0; i < 7; i++) t.fillRect(i * W / 7, 0, W / 7 + 1, bh, awake && up < 400 ? tone(BARS[i], 0.5f) : BARS[i]);
    t.fillRect(0, bh, W, H - bh, rgb(12, 12, 22));
    bar(t, W / 2 - SX(120), SY(30), SX(240), SY(52), C_INK); t.drawRect(W / 2 - SX(120), SY(30), SX(240), SY(52), C_WHITE);
    plainC(t, F_BLOCK, W / 2, SY(36), "PLEASE STAND BY", SX(228), 18, C_WHITE);
    plainC(t, F_NEWS, W / 2, SY(60), "THE HOST IS RESTING HIS EYES", SX(228), 14, C_WHITE);
    const int hx = W * 36 / 100, base = H - SY(2);   // room on the right for the Zs, and for waking up
    squachy(t, castHost(), hx, base, now, 2.1f, awake && up < 5000, !awake ? VP::SLEEPY : up < 1200 ? VP::STARTLED : VP::LOOK_AROUND);
    desk(t, base - (int)(28 * 2.1f * K));
    if (!awake) {
        for (int i = 0; i < 3; i++) {
            const uint32_t ph = (now / 50 + i * 20) % 60;
            plainC(t, F_ROUND, hx + SX(40) + (int)(sinf(now / 400.0f + i) * SX(6)) + i * SX(8), base - SY(90) - (int)ph * SY(1), "Z", SX(30), 10 + i * 3, C_WHITE);
        }
        if ((now / 3000) % 3 == 1) plainC(t, F_SHOUT, hx - SX(70), base - SY(96), "SNRRRK", SX(90), 13, C_YEL);
    } else if (up < 5000) {
        bubble(t, up < 2400 ? "I'M UP!|I'M UP!" : "...WHAT DID|I MISS? ANOTHER|CAMERA. FIGURES.", { hx, base, 2.1f }, 0);
    }
    char tm[12] = "3:00"; if (Clock::trusted()) Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr);
    plainC(t, F_ARCADE, W - SX(30), H - SY(14), tm, SX(56), 8, C_MUTE);
    (void)eng;
}

void pickKnow();
void star5(TFT_eSPI& t, int cx, int cy, int r, uint16_t c) {
    int px[10], py[10];
    for (int i = 0; i < 10; i++) { const float a = -1.5708f + i * 0.6283f, rr = (i & 1) ? r * 0.42f : r; px[i] = cx + (int)(cosf(a) * rr); py[i] = cy + (int)(sinf(a) * rr); }
    for (int i = 0; i < 10; i++) t.fillTriangle(cx, cy, px[i], py[i], px[(i + 1) % 10], py[(i + 1) % 10], c);
}
#include "ui_signal_know.h"

// ---- how to work the remote ----------------------------------------------------------------------
// The first few episodes, and now and then after: Squachy holds out the
// remote (tap anywhere and it's yours), it opens and he walks through it,
// then the CALL button.
void ring(TFT_eSPI& t, int x, int y, int w, int h, uint32_t now) {
    const int g = (int)((now / 90) % 4);
    for (int i = 0; i < 2; i++) t.drawRoundRect(x - 3 - g - i, y - 3 - g - i, w + 6 + 2 * (g + i), h + 6 + 2 * (g + i), SY(6), (now / 250) & 1 ? C_YEL : C_PINK);
}
// A TV remote, held out to the viewer: it slides out from beside him and
// grows, then bobs, its little red light blinking at you.
void handRemote(TFT_eSPI& t, int cx, int cy, float sc, uint32_t now) {
    const int w = (int)(SX(24) * sc), h = (int)(SY(58) * sc), x = cx - w / 2, y = cy - h / 2, r = w / 4;
    t.fillRoundRect(x + 2, y + 3, w, h, r, rgb(4, 4, 10));                       // its shadow
    t.fillRoundRect(x, y, w, h, r, rgb(46, 46, 58));
    t.drawRoundRect(x, y, w, h, r, rgb(110, 110, 132));
    t.drawFastVLine(x + 2, y + r, h - 2 * r, rgb(84, 84, 104));                   // a lit edge
    const bool blink = (now / 300) & 1;
    t.fillCircle(cx, y + h / 12 + 1, (w + 9) / 10, blink ? C_RED : rgb(110, 20, 20)); // the IR light
    if (blink) for (int a = 1; a <= 2; a++) t.drawCircle(cx, y + h / 12 + 1, (w + 9) / 10 + a * w / 5, mix565(C_RED, C_INK, 0.45f));
    const int kw = w / 4, kg = w / 8, kx = x + (w - 2 * kw - kg) / 2;
    const uint16_t keys[4] = { C_GRN, C_YEL, C_CYAN, C_WHITE };
    for (int i = 0; i < 4; i++) t.fillRoundRect(kx + (i & 1) * (kw + kg), y + h * 30 / 100 + (i >> 1) * (kw + kg), kw, kw, 1, keys[i]);
    t.fillRoundRect(x + w / 6, y + h * 66 / 100, w - w / 3, h / 7, 2, C_PINK);    // NEXT
    t.fillTriangle(cx - w / 8, y + h * 66 / 100 + 2, cx - w / 8, y + h * 66 / 100 + h / 7 - 2, cx + w / 8, y + h * 66 / 100 + h / 14, C_WHITE);
}
void segRemoteHow(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    if (segT >= 4500 && segT < 14500) return;        // the remote itself goes on over the tape, below
    const int hx = SX(100), base = H - STRIP_H + SY(12);
    const int titleB = SY(6) + 4 + bigC(t, F_SHOUT, W / 2, SY(6), "HOW TO WORK YOUR REMOTE", W - SX(16), 20, C_YEL, C_INK, rgb(90, 0, 60), 2);
    if (segT < 4500) {
        const int rx = W * 64 / 100;
        squachy(t, castHost(), rx, base, now, 2.0f, true, VP::POINT);
        // The remote, held out: out from beside him over the first second.
        const float k = segT < 900 ? segT / 900.0f : 1.0f, ease = 1.0f - (1.0f - k) * (1.0f - k);
        const int bob = segT < 900 ? 0 : (int)(sinf(now * 0.006f) * SY(2));
        handRemote(t, rx + SX(30) + (int)(SX(36) * ease), base - SY(74) + bob, 0.7f + 0.6f * ease, now);
        s_bubbleTop = titleB + SY(4) > 22 ? titleB + SY(4) : 22;   // under the title, never over it
        bubble(t, segT < 2300 ? SHOW_K_REMOTE ".|I'LL HAND YOU|THE REMOTE." : "IT LIVES IN|THE COUCH. LIKE|MY KEYS.", { rx, base, 2.0f }, 0);
        s_bubbleTop = 22;
        strip(t, eng, now);
        return;
    }
    squachy(t, castHost(), hx, base, now, 2.0f, true, VP::POINT);
    callButton(t, now);
    ring(t, s_callX + 6, 4, s_callW - 12, 8 * TS + 10, now);
    bubble(t, segT < 16300 ? SHOW_K_CALL : "PROBABLY.|I'M VERY BUSY.|I'M A SHOW.", { hx, base, 2.0f }, 0);
    strip(t, eng, now);
}
// Over the tape: the real remote, one key at a time lit up and explained.
void remoteHowOverlay(TFT_eSPI& t, uint32_t now, uint32_t e) {
    drawRemote(t);
    // Five keys, two seconds each: MOVIES, SWT3K, NEXT, SHOWS, SLEEP.
    const int key = e < 2000 ? REMOTE_FILMS : e < 4000 ? REMOTE_MOVIE : e < 6000 ? REMOTE_NEXT : e < 8000 ? REMOTE_SHOWS : ShowMem::S_N + 1;
    int x, y, w, h; remoteCell(key, x, y, w, h); ring(t, x, y, w, h, now);
    const char* say = e < 2000 ? "MOVIES AND GAMES: PICK ONE OFF THE SD CARD."
                    : e < 4000 ? "SWT3K: STRAIGHT TO MOVIE NIGHT. NEWSROOM BRINGS YOU BACK."
                    : e < 6000 ? "NEXT: ON TO THE NEXT BIT. LIKE FLIPPING CHANNELS."
                    : e < 8000 ? "SHOWS: TURN THE NEWS BITS ON, FAV OR OFF."
                               : "SLEEP: THE SHOW GOES OFF. YOU GO TO BED.";
    char b[64]; snprintf(b, sizeof b, "%s", say);
    const uint8_t c = sf(F_ROUND, 11); const char* ln[4]; const int n = wrapPx(b, c, W - SX(16), ln, 4), LH = sfLine(c), ch = n * LH + SY(10);
    const int hh = SY(36) > ch ? SY(36) : ch;
    // Over the remote's header, clear of its keys; for NEXT, which lives in
    // the header, across the middle instead.
    const int by = key == REMOTE_NEXT ? (H - hh) / 2 : 0;
    t.fillRect(0, by, W, hh, C_INK); t.fillRect(0, by + hh, W, 2, C_YEL); if (by) t.fillRect(0, by - 2, W, 2, C_YEL);
    for (int i = 0; i < n; i++) sfNow(t, W / 2 - sfW(ln[i], c) / 2, by + (hh - n * LH) / 2 + i * LH, ln[i], C_YEL, c, 0, W);
}
