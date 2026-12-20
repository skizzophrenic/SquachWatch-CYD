// ---- [sw] squachwatch: the 3 AM block -------------------------------------------------------------
// Included by ui_signal.cpp, after ui_signal_riff.h.
//
// What used to be OFF THE AIR. From 3 to 6 AM (and now and then, for a few
// minutes, at any hour: see swDue()) the channel turns into something else:
// white words on black between the bits, a plain black strip, and five bits
// the user picked from the [sw] lab on 2026-12-18:
//   0 THE GUEST WHO WON'T TALK, the call-in hour
//   1 INFOMERCIAL FOR NOTHING, a second Squachy
//   2 SQUACHY'S 4 AM COOKING HOUR, guest chef M3@TY
//   3 THE LOOP, the back row notices
//   4 INFOMERCIAL FOR NOTHING, an ad for this ad
// The bumps between them count down to nothing, one card at a time.
// Everything here is the show's own art: Squachy, the pets, the back row.

constexpr uint16_t SW_LINE = 2600, SW_LEAD = 300;
// which line of n a bit is on, and how far into it
int swLine(uint32_t segT, int n) { if (segT < SW_LEAD) return 0; const int j = (int)((segT - SW_LEAD) / SW_LINE); return j >= n ? n - 1 : j; }
uint32_t swInto(uint32_t segT) { return segT < SW_LEAD ? 0 : (segT - SW_LEAD) % SW_LINE; }

const char* const SW_COUNT[] = { "in 3 minutes something will happen.", "2 minutes.", "1 minute. it is too late to leave.",
                                 "it was a settings save.", "we are sorry. we got excited." };
// either side of the late movie (SW_BUMP args 10 and 11)
const char* const SW_MOV[]   = { "[sw] presents the late movie. we did not pick this.", "that happened." };
const char* const SW_CALL[]  = { "SQUACHY: CALLER, YOU'RE ON THE AIR.", "CALLER: 1", "GUEST: 3", "SQUACHY: GREAT QUESTION. NEXT CALLER.", "KITTENS: IT'S 3 AM. WHY ARE YOU STILL UP?" };
// the last caller is Kittens, on the monitor, annoyed you're still up (one of these a night)
const char* const SW_KIT[]   = { "IT'S 3 AM. WHY ARE YOU STILL UP?", "GO TO BED. THE DEVICES WILL STILL BE THERE.", "YOU'RE WATCHING THIS? AT THIS HOUR? WOW." };
const char* const SW_TWO[]   = { "NOW YOU CAN WATCH HIM", "WATCH THEM.", "ORDER TWO, GET A THIRD", "TO WATCH THE OTHER TWO.", "SUPPLIES ARE ENDLESS." };
const char* const SW_COOK[]  = { "SQUACHY: TODAY, A CLASSIC.", "M3@TY: WHAT IS THE CLASSIC.", "SQUACHY: ...", "M3@TY: I AM LEAVING.", "SQUACHY: VEGETARIAN OPTION IT IS.",
                                  "T0@$TY: SQUACHY.", "SQUACHY: THIS IS FINE.", "T0@$TY: I AM ON FIRE.", "SQUACHY: THIS IS FINE.", "SQUACHY: ALMOST READY." };
constexpr int SW_COOK_N = 10;
constexpr uint16_t SW_TECH_MS = 4200;   // how long the bars hold at the end
const char* const SW_LOOPL[] = { "GOOD EVENING. NOTHING IS WRONG.", "DOMEBOT: DID HE JUST", "GOOD EVENING. NOTHING IS WRONG.",
                                 "KITTENS: YEAH. THIRD TIME.", "KITTENS: SOMEONE GET HIM A SNACK." };
// it plays itself again, and gets cut off the second time round
const char* const SW_AGAIN[] = { "LIKE THIS COMMERCIAL?", "OWN IT.", "ORDER NOW AND GET", "THIS COMMERCIAL", "AGAIN.", "LIKE THIS COMMERCIAL?", "OWN IT." };
struct SwBit { const char* const* L; uint8_t n; };
const SwBit SW_BITS[SW_BITS_N] = { { SW_CALL, 5 }, { SW_TWO, 5 }, { SW_COOK, SW_COOK_N }, { SW_LOOPL, 5 }, { SW_AGAIN, 7 } };
uint16_t swBitMs(uint8_t b) {
    b %= SW_BITS_N;
    if (b == 4) return SW_LEAD + 5 * SW_LINE + 1500;   // ...and cut, halfway into saying it all again
    if (b == 2) return SW_LEAD + SW_COOK_N * SW_LINE + SW_TECH_MS;   // the kitchen, then the bars
    return SW_LEAD + SW_BITS[b].n * SW_LINE + 700;
}

// "WHO: words": who into `who`, the words back. No name: who is "".
const char* swSplit(const char* l, char* who, size_t n) {
    const char* c = strstr(l, ": ");
    if (!c || c - l > 12) { who[0] = 0; return l; }
    snprintf(who, n, "%.*s", (int)(c - l), l);
    return c + 2;
}

// The plain black strip: [sw] where the section chip goes, a grey crawl.
void swStrip(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, const char* tick) {
    s_swDress = true; strip(t, eng, now, "[sw]", tick, C_WHITE); s_swDress = false;
}

// White words in the terminal's own letters, wrapped and centred on cy.
void swWords(TFT_eSPI& t, const char* s, int cy, uint16_t c, uint8_t sz) {
    const int per = (W - SX(36)) / (6 * sz);
    char ln[4][48]; int n = 0;
    const char* p = s;
    while (*p && n < 4) {
        while (*p == ' ') p++;
        int len = (int)strlen(p), cut = len;
        if (len > per) { cut = per; while (cut > 0 && p[cut] != ' ') cut--; if (cut == 0) cut = per; }
        snprintf(ln[n++], sizeof ln[0], "%.*s", cut, p);
        p += cut;
    }
    const int lh = 10 * sz, y0 = cy - n * lh / 2;
    for (int i = 0; i < n; i++) txtC(t, W / 2, y0 + i * lh, ln[i], c, sz);
}

// A caller's name off the log: the newest thing heard, then the one before.
void swCaller(const DetectionEngine& eng, uint8_t i, char* out, size_t n) {
    static const char* const FALLBACK[2] = { "RING DOORBELL", "UNKNOWN BLE" };
    snprintf(out, n, "%s", FALLBACK[i & 1]);
    const Detection* d = eng.logAt(i);
    if (!d) return;
    char nm[22]; const char* pn = Privacy::name(d->name, nm, sizeof nm);
    const char* tl = DetectionInfo::titleFor(d->type, d->vendor, pn);
    snprintf(out, n, "%.18s", tl && tl[0] ? tl : detectionTypeName(d->type));
    for (char* q = out; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
}

// Signal bars, n of 4 lit, the bottom-left corner at (x, by).
void swBars(TFT_eSPI& t, int x, int by, int n, float s) {
    for (int i = 0; i < 4; i++) {
        const int h = (int)((8 + i * 6) * s * K), w = (int)(7 * s * K);
        t.fillRect(x + (int)(i * 9 * s * K), by - h, w, h, i < n ? rgb(124, 252, 154) : rgb(29, 58, 43));
    }
}

// ---- the card, and the bumps ---------------------------------------------------------------------
void segSwCard(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    t.fillRect(0, 0, W, H, 0);
    const float in = out3(prog(segT, 0, 450));
    const int sb = H - STRIP_H, bw = (int)(SX(150) * in), bh = SY(62), by = sb * 36 / 100 - bh / 2;
    if (bw > 4) bar(t, W / 2 - bw / 2, by, bw, bh, C_WHITE);
    if (in > 0.95f) txtC(t, W / 2, by + bh / 2 - 4 * (TS + 3), "[sw]", 0, TS + 3);
    if (segT > 700) txtC(t, W / 2, by + bh + SY(16), "squachwatch", C_WHITE, TS + 1);
    if (segT > 1500) {
        char tm[12] = "", line[40];
        if (Clock::trusted() && slotNow() == SL_OFFAIR) { Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr); for (char* q = tm; *q; q++) if (*q >= 'A' && *q <= 'Z') *q += 32; snprintf(line, sizeof line, "it is %s.", tm); }
        else snprintf(line, sizeof line, "it is 3 am somewhere.");
        txtC(t, W / 2, by + bh + SY(16) + 10 * (TS + 1) + SY(6), line, rgb(150, 150, 150), TS);
    }
    swStrip(t, eng, now, "squachwatch. it is late.");
}
void segSwBump(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t arg) {
    t.fillRect(0, 0, W, H, 0);
    if (segT > 320 && segT < SW_BUMP_MS - 380) swWords(t, arg >= 10 ? SW_MOV[(arg - 10) % 2] : SW_COUNT[arg % 5], (H - STRIP_H) / 2, C_WHITE, TS + 1);
    txtR(t, W - SX(8), H - STRIP_H - 8 * TS - SY(8), "[sw]", rgb(110, 110, 110), TS);
    swStrip(t, eng, now, "");
}

// ---- 0: the call-in hour ----------------------------------------------------------------------------
// The late-night set: a city at night through the window, the guest on a
// screen built into the set wall, a curved backlit desk, a shine on the floor.
void swPhone(TFT_eSPI& t, int x, int y, uint16_t body, bool ring, uint32_t now) {   // a desk phone, its line buttons lit
    t.fillRoundRect(x - SX(14), y - SY(8), SX(28), SY(10), SY(3), body);
    t.fillRoundRect(x - SX(16), y - SY(14) + (ring && ((now / 60) & 1) ? -SY(2) : 0), SX(32), SY(6), SY(3), tone(body, -0.25f));
    for (int i = 0; i < 3; i++) t.fillRect(x - SX(10) + i * SX(8), y - SY(5), SX(5), SY(3), ring && i == 0 && ((now / 150) & 1) ? rgb(255, 80, 60) : rgb(70, 70, 70));
}
void swMic(TFT_eSPI& t, int baseX, int baseY, int mx, int my, uint16_t c) {   // a mic on an arm, from the desk
    const int kx = baseX + (mx - baseX) / 2, ky = my - SY(10);
    t.drawLine(baseX, baseY, kx, ky, c); t.drawLine(baseX + 1, baseY, kx + 1, ky, c);
    t.drawLine(kx, ky, mx, my, c); t.drawLine(kx, ky + 1, mx, my + 1, c);
    t.fillRoundRect(mx - SX(5), my - SY(8), SX(10), SY(16), SY(4), rgb(40, 40, 46)); t.drawRoundRect(mx - SX(5), my - SY(8), SX(10), SY(16), SY(4), rgb(150, 150, 160));
    for (int i = 1; i < 4; i++) t.drawFastHLine(mx - SX(4), my - SY(8) + i * SY(4), SX(8), rgb(90, 90, 100));
}
// The city: buildings with lit windows; the far layer is darker and smaller.
// A few windows go on and off every few seconds.
void swCity(TFT_eSPI& t, int x0, int x1, int baseY, int maxH, uint16_t body, uint16_t lit, uint16_t lit2, uint32_t now, uint32_t seed, bool far) {
    for (int i = 0, bx = x0 - SX(6); bx < x1; i++) {
        const int bw = SX(far ? 14 : 20) + (int)(unit(seed + i * 7) * SX(far ? 10 : 16));
        const int bh = maxH / 3 + (int)(unit(seed + i * 13 + 5) * maxH * 2 / 3);
        t.fillRect(bx, baseY - bh, bw, bh, body);
        if (!far && unit(seed + i * 3) > 0.7f) t.drawFastVLine(bx + bw / 2, baseY - bh - SY(6), SY(6), body);   // an aerial
        for (int y = baseY - bh + SY(4); y < baseY - SY(3); y += SY(far ? 5 : 7)) for (int x = bx + SX(3); x < bx + bw - SX(3); x += SX(far ? 4 : 5)) {
            const float u = unit(x * 3 + y * 7 + seed + (unit(x + y) > 0.92f ? now / 2600 : 0));
            if (u > (far ? 0.6f : 0.55f)) t.fillRect(x, y, SX(far ? 1 : 2), SY(far ? 2 : 3), u > 0.85f ? lit2 : lit);
        }
        bx += bw + SX(far ? 1 : 3);
    }
}
struct SwMon { int x, y, w, h; };
constexpr SwMon SW_MON_320 = { 170, 12, 144, 100 };   // the guest's screen, clear of the caller ID and the caption
void swCallSet(TFT_eSPI& t, uint32_t now, int sb, const SwMon& m) {
    const int wy = SY(8), wb = SY(132);   // the window: top and the sill
    for (int r = 0; r < wb - wy; r += 2)   // night at the top, a purple glow at the horizon
        t.fillRect(0, wy + r, W, 2, mix565(rgb(10, 12, 40), rgb(96, 40, 110), (r / (float)(wb - wy)) * (r / (float)(wb - wy))));
    t.fillCircle(SX(118), SY(30), SY(9), rgb(240, 236, 210)); t.fillCircle(SX(122), SY(27), SY(8), rgb(14, 14, 44));   // a moon
    for (int i = 0; i < 24; i++) t.drawPixel(SX((i * 53 + 11) % 320), wy + SY((i * 29 + 3) % 40), rgb(200, 200, 230));
    swCity(t, 0, W, wb, SY(70), rgb(34, 24, 64), rgb(120, 90, 140), rgb(170, 130, 180), now, 91, true);
    swCity(t, 0, W, wb, SY(90), rgb(8, 8, 22), rgb(230, 190, 90), rgb(255, 232, 160), now, 17, false);
    for (int x = SX(78); x < W; x += SX(80)) t.fillRect(x, wy, SX(3), wb - wy, rgb(36, 38, 60));   // the window frame
    t.fillRect(0, 0, W, wy, rgb(24, 26, 46)); t.drawFastHLine(0, wy, W, rgb(44, 46, 76));
    t.fillRect(0, wb, W, sb - wb, rgb(20, 22, 44)); t.drawFastHLine(0, wb, W, rgb(60, 64, 100));
    // the guest's screen, built into the wall: a dark surround, a lit edge
    t.fillRect(m.x - SX(6), m.y - SY(6), m.w + SX(12), m.h + SY(12), rgb(14, 14, 24));
    t.drawRect(m.x - SX(3), m.y - SY(3), m.w + SX(6), m.h + SY(6), rgb(80, 150, 255));
    t.drawRect(m.x - SX(4), m.y - SY(4), m.w + SX(8), m.h + SY(8), rgb(40, 80, 170));
    t.fillRect(m.x, m.y, m.w, m.h, rgb(10, 26, 20));
}
void swCallDesk(TFT_eSPI& t, uint32_t now, int sb, bool ring, bool talking) {
    const int dy = SY(138), dl = SX(6), dr = SX(214);
    const int micY = SY(114) + (talking ? (int)(fabsf(sinf(now / 200.0f)) * SY(2)) : 0);
    t.fillRect(0, dy + SY(12), W, sb - dy - SY(12), rgb(18, 18, 36));   // a shine on the stage floor
    for (int i = 0; i < 6; i++) t.drawFastHLine(SX(20 + i * 6), dy + SY(16) + i * SY(5), SX(160) - i * SX(12), rgb(30, 34, 70));
    t.fillRoundRect(dl, dy, dr - dl, sb - dy + SY(20), SY(14), rgb(36, 40, 92));   // the desk: curved, backlit
    t.fillRoundRect(dl, dy, dr - dl, SY(8), SY(4), rgb(210, 214, 236));
    t.drawFastHLine(dl + SX(10), dy + SY(12), dr - dl - SX(20), rgb(255, 170, 80)); t.drawFastHLine(dl + SX(10), dy + SY(13), dr - dl - SX(20), rgb(255, 120, 60));
    plainC(t, F_BLOCK, (dl + dr) / 2, dy + SY(16), "[sw] LIVE", SX(120), 12, rgb(255, 220, 120));
    t.fillRoundRect(SX(34), dy - SY(13), SX(12), SY(13), SY(2), rgb(230, 230, 236)); t.drawRoundRect(SX(45), dy - SY(10), SX(5), SY(7), SY(2), rgb(230, 230, 236));   // the mug
    swPhone(t, SX(176), dy + SY(1), rgb(220, 30, 40), ring, now);
    swMic(t, SX(146), dy, SX(126), micY, rgb(190, 190, 200));
}
void segSwGuest(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H;
    const int j = swLine(segT, 5); const char* l = SW_CALL[j];
    char who[16]; const char* words = swSplit(l, who, sizeof who);
    const SwMon m = { SX(SW_MON_320.x), SY(SW_MON_320.y), SX(SW_MON_320.w), SY(SW_MON_320.h) };
    const bool kit = !strcmp(who, "KITTENS"), talking = !strcmp(who, "SQUACHY") && swInto(segT) < 1800;
    const bool ring = (!strcmp(who, "CALLER") || kit) && swInto(segT) < 700;
    swCallSet(t, now, sb, m);
    if (kit) {   // she called in on video, filling the screen
        words = SW_KIT[s_loop % 3];
        const float sc = (m.h - SY(4)) / (float)KITTENS_FRONT_H;
        kittensTalking(t, m.x + m.w / 2, m.y + m.h - SY(2), sc, words, (int32_t)swInto(segT), kitPer(words, 1800), now);
    } else {   // tonight's guest answers in bars and nothing else
        int n = 2; if (!strcmp(who, "GUEST")) n = atoi(words);
        const float bs = m.h / (float)SY(70);
        swBars(t, m.x + m.w / 2 - (int)(SX(17) * bs), m.y + m.h - SY(8), n, bs);
    }
    squachy(t, wear(O_PLAIN), SX(98), SY(164), now, 1.3f, talking, VP::NONE);
    swCallDesk(t, now, sb, ring, talking);
    // the lines are open: whoever called last, by caller ID, off the log
    if (j >= 1) {
        char nm[22]; swCaller(eng, j >= 4 ? 1 : 0, nm, sizeof nm);
        if (j >= 4) snprintf(nm, sizeof nm, "KITTENS");
        char cid[32]; snprintf(cid, sizeof cid, "LINE %d  %s", j >= 4 ? 2 : 1, nm);
        const bool fl = ring && ((segT / 120) & 1);
        const int cy = m.y + m.h + SY(8);
        bar(t, m.x, cy, m.w, SY(18), fl ? C_WHITE : rgb(255, 208, 0));
        lbl(t, m.x + SX(5), cy + SY(9), cid, 0, m.w - SX(10), (int)(10 * K));
    }
    if (!strcmp(who, "SQUACHY")) captionWide(t, who, C_CYAN, words);
    else if (kit) captionWide(t, who, C_PINK, words);
    swStrip(t, eng, now, "tonight's guest: the quietest thing in the room.");
}

// ---- 1 and 4: paid programming ---------------------------------------------------------------------
void swRays(TFT_eSPI& t, uint32_t now, int sb) {
    const int cx = W / 2, cy = SY(110), R = W;
    const float rot = (now % 75398u) / 2400.0f;   // a slow turn
    for (int i = 0; i < 12; i++) {
        const float a0 = i * 0.5236f + rot, a1 = a0 + 0.5236f;
        t.fillTriangle(cx, cy, cx + (int)(R * cosf(a0)), cy + (int)(R * sinf(a0)), cx + (int)(R * cosf(a1)), cy + (int)(R * sinf(a1)),
                       i & 1 ? rgb(120, 19, 110) : rgb(120, 104, 14));
    }
    (void)sb;
}
// ---- 4: the ad for this ad --------------------------------------------------------------------------
// The ad sits in a frame inside the ad, inside the ad. The camera holds two
// seconds, then punches into the frame, which lands exactly where the screen
// was, so it repeats with no seam.
void swRaysIn(TFT_eSPI& t, int x, int y, int w, int h, uint32_t now) {
    const int sb = H - STRIP_H;
    const int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > W ? W : x + w, y1 = y + h > sb ? sb : y + h;
    if (x1 - x0 < 2 || y1 - y0 < 2) return;
    vpSet(t, x0, y0, x1 - x0, y1 - y0);
    const int cx = x + w / 2, cy = y + h / 2, R = w + h;
    const float rot = (now % 75398u) / 2400.0f;
    for (int i = 0; i < 12; i++) {
        const float a0 = i * 0.5236f + rot, a1 = a0 + 0.5236f;
        t.fillTriangle(cx, cy, cx + (int)(R * cosf(a0)), cy + (int)(R * sinf(a0)), cx + (int)(R * cosf(a1)), cy + (int)(R * sinf(a1)),
                       i & 1 ? rgb(120, 19, 110) : rgb(120, 104, 14));
    }
    t.resetViewport();
}
void swAdAgain(TFT_eSPI& t, uint32_t now, uint32_t segT, int j) {
    constexpr float FX = 0.37f, FY = 0.24f, FW = 0.56f, FH = 0.53f;   // the frame's place in its picture
    constexpr uint32_t HOLD = 2000, GO = 450;
    const char* title = SW_AGAIN[j];
    const uint32_t tt = segT % (HOLD + GO);
    float e = 0;
    if (tt >= HOLD) { const float u = (tt - HOLD) / (float)GO; e = u * u * (3 - 2 * u); }
    // the camera: a zoom about the point that stays put
    const float sb = (float)(H - STRIP_H);
    const float qx = FX / (1 - FW), qy = FY / (1 - FH), zx = powf(1 / FW, e), zy = powf(1 / FH, e);
    float rx = qx * W * (1 - zx), ry = qy * sb * (1 - zy), rw = W * zx, rh = sb * zy;
    for (int k = 0; k < 7; k++) {
        const int x = (int)rx, y = (int)ry, w = (int)rw, h = (int)rh;
        if (w < SX(6)) break;
        swRaysIn(t, x, y, w, h, now);
        const float s = 1.25f * h / sb;   // this copy's Squachy
        if (s >= 0.16f && s <= 3.2f) squachy(t, wear(O_PLAIN), x + (int)(w * 0.16f), y + (int)(h * 0.8f), now + k * 300, s, false, VP::NONE);
        const int bh = h / 8 > 1 ? h / 8 : 1;   // the copy's own shouting and phone number
        t.fillRect(x, y, w, bh, 0); t.fillRect(x, y + h - bh, w, bh, 0);
        if (h >= SY(64)) lblC(t, x + w / 2, y + bh / 2, title, C_WHITE, w - SX(4), (int)(h * 0.07f) > 6 ? (int)(h * 0.07f) : 6);
        t.drawRect(x, y, w, h, C_WHITE); if (w > SX(40)) t.drawRect(x - 1, y - 1, w + 2, h + 2, rgb(200, 200, 200));
        rx += rw * FX; ry += rh * FY; rw *= FW; rh *= FH;
    }
}

void segSwInfo(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t b) {
    const int sb = H - STRIP_H;
    swRays(t, now, sb);
    const SwBit& B = SW_BITS[b];
    const int j = swLine(segT, B.n);
    if (b == 1) {   // more of him every line, all watching each other
        const int n = 1 + j * 2 < 7 ? 1 + j * 2 : 7;
        for (int q = n - 1; q >= 0; q--) squachy(t, wear(O_PLAIN), SX(34 + q * 42), SY(170 + (q & 1) * 12), now + q * 250, q ? 0.9f : 1.25f, false, VP::NONE);
    } else swAdAgain(t, now, segT, j);
    // the pitch, shouted, on a black bar across the top
    const uint8_t code = sfPx(F_SHOUT, (int)(17 * K));
    char buf[48]; snprintf(buf, sizeof buf, "%s", B.L[j]);
    const char* ln[3]; const int n = wrapPx(buf, code, W - SX(24), ln, 3);
    const int LH = sfLine(code);
    bar(t, 0, 0, W, SY(12) + n * LH, 0);
    for (int i = 0; i < n; i++) ftC(t, W / 2, SY(7) + i * LH, ln[i], C_WHITE, code);
    bar(t, 0, sb - SY(18), W, SY(18), 0);
    lblC(t, W / 2, sb - SY(9), "CALL 1-800-NOT-REAL. OPERATORS ARE ASLEEP.", C_WHITE, W - SX(12), (int)(10 * K));
    swStrip(t, eng, now, "paid programming. nothing here is for sale.");
}

// ---- 2: the cooking hour -----------------------------------------------------------------------------
void swHat(TFT_eSPI& t, int cx, int top, float u) {
    const auto U = [&](int v) { return (int)(v * u + 0.5f); };
    // twice: a grey edge a pixel out, so it reads on the cream tiles; then the white
    for (int pass = 0; pass < 2; pass++) {
        const int e = pass ? 0 : 1; const uint16_t c = pass ? C_WHITE : rgb(120, 112, 104);
        t.fillRoundRect(cx - U(14) - e, top - U(15) - e, U(11) + 2 * e, U(9) + 2 * e, U(4), c);
        t.fillRoundRect(cx - U(6) - e, top - U(19) - e, U(12) + 2 * e, U(11) + 2 * e, U(5), c);
        t.fillRoundRect(cx + U(3) - e, top - U(15) - e, U(11) + 2 * e, U(9) + 2 * e, U(4), c);
        t.fillRect(cx - U(11) - e, top - U(9), U(22) + 2 * e, U(8) + e, c);
    }
    t.fillRect(cx - U(11), top - U(2), U(22), U(3), rgb(214, 214, 222));
}
// The kitchen's fires: the FIRE background's own recipe (a heat grid fed from
// a row of flickering sources, each cell rising with a little sideways drift
// and cooling as it goes, painted through the same black-red-orange-white
// ramp), in boxes. Cold cells are not painted, so the kitchen shows through.
// Seven boxes of 32 x 16 cells (3.5 KB), borrowed from the heap while the
// cooking hour runs and given back when the segment changes (swFireFree).
namespace {
constexpr int SWF_C = 32, SWF_R = 16, SWF_HMAX = 48, SWF_N = 7;
uint8_t* s_swfHeat = nullptr;
uint32_t s_swfRng = 0x9E3779B9u, s_swfAt[SWF_N] = {};
inline int swfRand(int lo, int hi) { uint32_t x = s_swfRng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s_swfRng = x; return lo + (int)(((uint64_t)x * (uint32_t)(hi - lo)) >> 32); }
uint16_t swfColour(int v) {   // the background's ramp, from dark red up
    if (v < 22) return rgb((uint8_t)(60 + (v - 9) * 15), 0, 0);
    if (v < 36) return rgb(255, (uint8_t)((v - 22) * 18), 0);
    return rgb(255, (uint8_t)(200 + (v - 36) * 4), (uint8_t)((v - 36) * 18));
}
} // namespace
void swFireFree() { if (s_swfHeat) { free(s_swfHeat); s_swfHeat = nullptr; } }
// One fire in box `slot`: w wide, its base at by, its flames reaching about h.
// down = true hangs it from by instead: a ceiling alight, rolling downward.
void swFire(TFT_eSPI& t, uint8_t slot, int x, int by, int w, int h, uint32_t now, int cell = 0, bool down = false) {
    if (slot >= SWF_N || h <= 0) return;
    if (!s_swfHeat && !(s_swfHeat = (uint8_t*)calloc(SWF_N, SWF_R * SWF_C))) return;   // no room: no fire
    uint8_t (*heat)[SWF_C] = (uint8_t (*)[SWF_C])(s_swfHeat + slot * SWF_R * SWF_C);
    if (!cell) cell = SX(4) > 3 ? SX(4) : 3;
    int cols = w / cell, reach = h / cell + 1, rows = reach + 4;   // headroom, so the tips are never cut flat
    if (cols > SWF_C) cols = SWF_C; if (rows > SWF_R) rows = SWF_R; if (cols < 2 || rows < 2) return;
    uint32_t& at = s_swfAt[slot];
    if (now - at > 500) memset(heat, 0, SWF_R * SWF_C);   // a fresh fire each time it lights
    if (now - at >= 33) {   // one step a frame, at about 30 a second
        at = now;
        const int last = rows - 1, decay = 80 / reach > 2 ? 80 / reach : 2;
        for (int c = 0; c < cols; c++) {   // the fuel row: four sources, each flickering on its own beat
            float f = 0;
            for (int i = 0; i < 4; i++) {
                const float sx = (i + 0.5f) * cols / 4.0f + sinf(now / 900.0f + i * 2.3f + slot) * 1.2f, g = 1.0f - fabsf(c - sx) / (cols / 6.0f);
                if (g > 0) f += g * (0.55f + 0.45f * sinf(now / (170.0f + i * 47) + i + slot * 1.7f));
            }
            if (f > 1) f = 1;
            heat[last][c] = swfRand(0, 6) == 0 ? 0 : (uint8_t)(SWF_HMAX * (0.55f + 0.45f * f));
        }
        for (int r = 0; r < last; r++) for (int c = 0; c < cols; c++) {   // rise, drift, cool
            int nx = c + swfRand(-1, 2); if (nx < 0) nx = 0; if (nx >= cols) nx = cols - 1;
            const int v = (int)heat[r + 1][nx] - swfRand(0, decay);
            heat[r][c] = (uint8_t)(v < 0 ? 0 : v);
        }
    }
    const int x0 = x + (w - cols * cell) / 2, y0 = down ? by : by - rows * cell;
    for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) {
        const int v = heat[r][c]; if (v < 9) continue;
        t.fillRect(x0 + c * cell, down ? y0 + (rows - 1 - r) * cell : y0 + r * cell, cell, cell, swfColour(v));
    }
}
// The kitchen: a TV studio set. A lighting rig across the top, a tiled set
// wall with a shelf of copper pans, the [sw] KITCHEN sign in bulbs, a
// stainless range under a hood, all on a black island with a neon edge.
// Text centred on its middle row, whatever size the face lands on.
void swTextMid(TFT_eSPI& t, uint8_t face, int cx, int cy, const char* s, int maxW, int capPx, uint16_t c) {
    uint8_t code = sf(face, capPx);
    while (((code - 16) & 7) > 0 && sfW(s, code) > maxW) code--;
    ftC(t, cx, cy - sfCap(code) / 2, s, c, code);
}
void swWall(TFT_eSPI& t, int top, int shake, uint32_t now, int j) {
    const int tileY = SY(80);
    t.fillRect(0, 0, W, tileY, rgb(22, 20, 44));   // the studio, dark, behind the set
    for (int x = 0; x < W; x += SX(24)) t.drawFastVLine(x + shake, SY(8), tileY - SY(8), rgb(32, 30, 62));
    // the set wall: white subway tile
    t.fillRect(0, tileY, W, top - tileY, rgb(168, 184, 192));
    for (int r = 0, y = tileY; y < top; r++, y += SY(7)) for (int x = (r & 1) ? -SX(7) : 0; x < W; x += SX(14))
        t.fillRect(x + shake + 1, y + 1, SX(14) - 1, SY(7) - 1, rgb(226, 234, 238));
    // the rig: a truss, three cans, their light falling on the set
    t.fillRect(0, 0, W, SY(6), rgb(14, 14, 18));
    for (int x = 0; x < W; x += SX(10)) t.drawLine(x, 0, x + SX(10), SY(6), rgb(44, 44, 52));
    for (int i = 0; i < 3; i++) {
        const int lx = SX(40 + i * 120) + shake;
        t.fillTriangle(lx - SX(4), SY(14), lx + SX(4), SY(14), lx - SX(34), tileY, rgb(28, 26, 56));
        t.fillTriangle(lx + SX(4), SY(14), lx - SX(34), tileY, lx + SX(34), tileY, rgb(28, 26, 56));
        t.fillRect(lx - SX(5), SY(5), SX(10), SY(10), rgb(52, 52, 60)); t.fillRect(lx - SX(4), SY(13), SX(8), SY(2), rgb(255, 236, 170));
    }
    // the shelf, with the good pans on it
    const int shX = SX(8) + shake, shY = tileY - SY(2);
    static const uint8_t POT[5][2] = { { 18, 12 }, { 14, 16 }, { 22, 10 }, { 12, 14 }, { 16, 12 } };
    for (int i = 0, x = shX + SX(4); i < 5; i++) {
        const int w = SX(POT[i][0]), h = SY(POT[i][1]);
        t.fillRoundRect(x, shY - h, w, h, SY(3), i & 1 ? rgb(184, 98, 52) : rgb(212, 126, 70));
        t.drawFastHLine(x + SX(2), shY - h + SY(3), w - SX(4), rgb(240, 170, 110));
        t.fillRect(x + w / 2 - SX(1), shY - h - SY(3), SX(2), SY(3), rgb(90, 50, 30));
        x += w + SX(6);
    }
    t.fillRect(shX, shY, SX(150), SY(4), rgb(110, 72, 44)); t.drawFastHLine(shX, shY, SX(150), rgb(150, 104, 66));
    // the hood over the range: stainless, a light strip under its lip
    const int hl = SX(186) + shake, hr = SX(286) + shake, hTop = SY(46), hBot = SY(94);
    t.fillRect(SX(224) + shake, SY(6), SX(24), hTop - SY(6), rgb(120, 126, 134)); t.drawFastVLine(SX(230) + shake, SY(6), hTop - SY(6), rgb(170, 176, 184));
    t.fillTriangle(SX(212) + shake, hTop, SX(260) + shake, hTop, hl, hBot, rgb(150, 156, 164));
    t.fillTriangle(SX(260) + shake, hTop, hl, hBot, hr, hBot, rgb(150, 156, 164));
    t.drawLine(SX(214) + shake, hTop + 1, hl + SX(2), hBot - 1, rgb(206, 212, 220));
    t.fillRect(hl, hBot - SY(5), hr - hl, SY(5), rgb(96, 100, 108));
    t.fillRect(hl + SX(8), hBot, hr - hl - SX(16), SY(2), j < 9 ? rgb(255, 244, 200) : rgb(90, 80, 60));
    // the sign, in bulbs, over the shelf
    const int sx = SX(96) + shake, sy = SY(32), sw = SX(136), sh = SY(30);
    t.fillRoundRect(sx - sw / 2, sy - sh / 2, sw, sh, SY(5), rgb(60, 20, 80)); t.drawRoundRect(sx - sw / 2, sy - sh / 2, sw, sh, SY(5), rgb(130, 70, 160));
    for (int i = 0; i < 15; i++) {
        const bool lit = j < 6 || ((now / 160 + i) % 3) != 0;
        const int bx = sx - sw / 2 + SX(6) + i * (sw - SX(12)) / 14;
        t.fillCircle(bx, sy - sh / 2 + SY(4), SY(2), lit ? rgb(255, 230, 140) : rgb(80, 60, 40));
        t.fillCircle(bx, sy + sh / 2 - SY(5), SY(2), lit ? rgb(255, 230, 140) : rgb(80, 60, 40));
    }
    swTextMid(t, F_BLOCK, sx, sy, "[sw] KITCHEN", sw - SX(16), 14, C_WHITE);
}
void swCounter(TFT_eSPI& t, int top, int sb, int shake) {   // a black island top, a neon edge, walnut below
    t.fillRect(0, top, W, sb - top, rgb(90, 56, 38));
    for (int x = 0; x < W; x += SX(10)) t.fillRect(x, top + SY(10), SX(5), sb - top - SY(10), rgb(104, 66, 44));
    t.fillRect(0, top, W, SY(8), rgb(26, 26, 32)); t.drawFastHLine(0, top + SY(1), W, rgb(120, 120, 136));
    t.fillRect(0, top + SY(8), W, SY(2), rgb(70, 230, 255));
}
// The range: a dark glass cooktop with three rings (they glow once he lights
// it), stainless below, black knobs and an oven window. A pot steams until it
// all goes wrong.
void swRange(TFT_eSPI& t, int shake, uint32_t now, int j) {
    const int l = SX(176) + shake, w = SX(120), ct = SY(120), top = SY(150);
    t.fillRect(l, ct + SY(6), w, top - ct - SY(6), rgb(176, 180, 188)); t.drawFastHLine(l, ct + SY(6), w, rgb(214, 218, 224));
    t.fillRect(l - SX(2), ct, w + SX(4), SY(6), rgb(20, 20, 24));
    for (int i = 0; i < 3; i++) {
        const int bx = l + SX(22) + i * SX(38);
        t.drawFastHLine(bx - SX(10), ct + SY(2), SX(20), j >= 2 ? rgb(255, 70, 30) : rgb(70, 70, 78));
        t.drawFastHLine(bx - SX(7), ct + SY(4), SX(14), j >= 2 ? rgb(200, 40, 20) : rgb(56, 56, 62));
    }
    t.fillRect(l + SX(10), ct + SY(14), w - SX(20), SY(12), rgb(30, 30, 36)); t.drawFastHLine(l + SX(10), ct + SY(11), w - SX(20), rgb(90, 94, 102));
    for (int i = 0; i < 4; i++) t.fillCircle(l + SX(18) + i * SX(28), ct + SY(9), SY(2), rgb(24, 24, 28));
    if (j < 3) {   // the pot, and the steam off it
        const int px = l + SX(22);
        t.fillRect(px - SX(11), ct - SY(14), SX(22), SY(14), rgb(150, 154, 162)); t.fillRect(px - SX(13), ct - SY(15), SX(26), SY(3), rgb(110, 114, 122));
        for (int i = 0; i < 3; i++) { const float ph = fmodf(now / 900.0f + i * 0.33f, 1.0f); t.fillRect(px - SX(6) + i * SX(6) + (int)(sinf(now / 200.0f + i) * SX(2)), ct - SY(18) - (int)(ph * SY(20)), SX(2), SY(4), rgb(200, 204, 214)); }
    }
}
// The end of the cooking hour: a hit of static, then the bars.
void swDifficulties(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t d) {
    const int sb = H - STRIP_H;
    if (d < 220) { snow(t); swStrip(t, eng, now, ""); return; }
    static const uint16_t TOP[7] = { rgb(192, 192, 192), rgb(192, 192, 0), rgb(0, 192, 192), rgb(0, 192, 0), rgb(192, 0, 192), rgb(192, 0, 0), rgb(0, 0, 192) };
    static const uint16_t MID[7] = { rgb(0, 0, 192), rgb(19, 19, 19), rgb(192, 0, 192), rgb(19, 19, 19), rgb(0, 192, 192), rgb(19, 19, 19), rgb(192, 192, 192) };
    const int roll = d < 520 ? (int)((520 - d) * sb / 300) % sb : 0;   // it rolls once, then settles
    const int h1 = sb * 64 / 100, h2 = sb * 9 / 100;
    for (int i = 0; i < 7; i++) {
        const int x = i * W / 7, w = (i + 1) * W / 7 - x;
        t.fillRect(x, 0, w, h1, TOP[i]); t.fillRect(x, h1, w, h2, MID[i]);
    }
    const int y3 = h1 + h2, q = W / 6;
    t.fillRect(0, y3, q, sb - y3, rgb(0, 33, 76)); t.fillRect(q, y3, q, sb - y3, C_WHITE); t.fillRect(2 * q, y3, q, sb - y3, rgb(50, 0, 106));
    t.fillRect(3 * q, y3, W - 3 * q, sb - y3, rgb(19, 19, 19));
    if (roll) { t.fillRect(0, roll, W, SY(6), 0); }
    const int bw = SX(250), bx = W / 2 - bw / 2, by = SY(34), bh = SY(64);
    bar(t, bx, by, bw, bh, C_INK); t.drawRect(bx, by, bw, bh, C_WHITE);
    plainC(t, F_BLOCK, W / 2, by + SY(8), "TECHNICAL DIFFICULTIES", bw - SX(14), 18, C_WHITE);
    plainC(t, F_NEWS, W / 2, by + SY(40), "PLEASE STAND BY", bw - SX(14), 14, C_YEL);
    swStrip(t, eng, now, "[sw] will return. the kitchen will not.");
}
void segSwCook(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H, top = SY(150);   // the counter, low: the room is the show
    const auto at = [&](int line) { return (uint32_t)(SW_LEAD + line * SW_LINE); };
    if (segT >= at(SW_COOK_N)) { swDifficulties(t, eng, now, segT - at(SW_COOK_N)); return; }
    const int j = swLine(segT, SW_COOK_N);
    const auto grow = [&](int a, int b) { return prog(segT, at(a), at(b)); };   // 0..1 from line a to line b
    // the kitchen, shaking a little once the place is properly going
    const int shake = j >= 8 ? (int)(sinf(now / 37.0f) * SX(1) * (j - 7)) : 0;
    swWall(t, top, shake, now, j);
    // smoke rolls down off the ceiling from line 5, a ragged dark band
    const float sm = grow(5, 10);
    if (sm > 0) for (int x = 0; x < W; x += SX(4)) {
        const int d = (int)(sm * SY(80)) + (int)(sinf(x * 0.07f + now / 400.0f) * SY(6) * sm);
        if (d > 0) t.fillRect(x, 0, SX(4), d, rgb(64, 58, 58));
        if (d > SY(10)) t.fillRect(x, 0, SX(4), d - SY(10), rgb(44, 40, 40));
    }
    char who[16]; const char* words = swSplit(SW_COOK[j], who, sizeof who);
    // the chef, behind the counter, in the hat. He does not react. At all.
    const float sc = 1.25f; const int hx = SX(104) + shake, hb = SY(182);
    const uint8_t xf = December::force(); December::setForce(2);   // the chef's hat, not December's
    squachy(t, wear(O_PLAIN), hx, hb, now, sc, !strcmp(who, "SQUACHY") && swInto(segT) < 1800, VP::NONE);
    December::setForce(xf);
    const int hatTop = hb - (int)(60 * sc * K);
    swHat(t, hx, hatTop, sc * K);   // he stands about 62 of his pixels tall
    if (j >= 8) swFire(t, 5, hx - (int)(13 * sc * K), hatTop - (int)(17 * sc * K), (int)(26 * sc * K), SY(10) + (int)(grow(8, 9) * SY(12)), now, SX(3) > 2 ? SX(3) : 2);   // his hat
    swCounter(t, top, sb, shake);
    swRange(t, shake, now, j);
    // the stove goes up when M3@TY goes, and keeps going
    if (j >= 3) swFire(t, 0, SX(178) + shake, SY(121), SX(116), SY(20) + (int)(grow(3, 5) * SY(26)) + (int)(grow(7, 10) * SY(16)), now);
    // then along the counter toward him
    if (j >= 5) { const int cw = (int)(grow(5, 7) * SX(52)); if (cw > SX(10)) swFire(t, 1, SX(176) - cw + shake, top, cw, SY(14) + (int)(grow(6, 9) * SY(14)), now); }
    // then up the far wall, behind the stove
    if (j >= 6) swFire(t, 2, SX(296), top, W - SX(296), SY(30) + (int)(grow(6, 9) * SY(70)), now);
    // the ceiling: two boxes across the top, hanging down
    if (j >= 7) {
        const int hw = W / 2, ch = SY(8) + (int)(grow(7, 9) * SY(26)), cellC = (hw / SWF_C) + 1;
        swFire(t, 3, hw, 0, hw, ch, now, cellC, true);
        if (j >= 8) swFire(t, 4, 0, 0, hw, (int)(grow(8, 10) * ch), now, cellC, true);
    }
    const int pk = K >= 1.3f ? 2 : 1;   // the pets at about his size
    pet(t, Squachy::PetId::TOASTER, SX(48) + shake, top + 1, now, !strcmp(who, "T0@$TY") && swInto(segT) < 1800, pk);
    // T0@$TY catches, from line 6; he mentions it
    if (j >= 6) {
        const int tt = top - (pk == 2 ? SY(33) : SY(23));
        swFire(t, 6, SX(30) + shake, tt + SY(2), SX(34), SY(10) + (int)(grow(6, 8) * SY(10)), now, SX(3) > 2 ? SX(3) : 2);
    }
    // M3@TY, the guest chef, works out what kind of show this is, and goes
    int mx = SX(150);
    if (j >= 3) mx += (int)((segT - at(3)) * SX(80) / 1000);
    if (mx < W + SX(40)) pet(t, Squachy::PetId::MEATY, mx, top + 1, now, !strcmp(who, "M3@TY") && swInto(segT) < 1800, pk);
    // embers, once it's everywhere
    if (j >= 7) for (int i = 0; i < 10; i++) {
        const float p = fmodf(now / 1400.0f + unit(i * 13), 1.0f);
        t.fillRect((int)(unit(i * 7) * W) + (int)(sinf(now / 300.0f + i) * SX(6)), top - (int)(p * (top - SY(10))), SX(2), SY(2), p < 0.5f ? rgb(255, 200, 60) : rgb(255, 110, 20));
    }
    captionWide(t, who[0] ? who : nullptr, who[0] == 'M' ? C_PINK : who[0] == 'T' ? C_YEL : C_CYAN, words);
    swStrip(t, eng, now, j >= 6 ? "squachy's 4 am cooking hour. everything is fine. do not call anyone." : "squachy's 4 am cooking hour. do not try this at home.");
}

// ---- 3: the loop ---------------------------------------------------------------------------------------
void segSwLoop(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H;
    t.fillRect(0, 0, W, sb, rgb(22, 34, 74));
    for (int x = -sb; x < W; x += SX(18)) {   // the desk's stripes
        const int w = SX(9);
        t.fillTriangle(x, 0, x + w, 0, x + w + sb, sb, rgb(28, 43, 92));
        t.fillTriangle(x, 0, x + sb, sb, x + w + sb, sb, rgb(28, 43, 92));
    }
    const int j = swLine(segT, 5);
    char who[16]; const char* words = swSplit(SW_LOOPL[j], who, sizeof who);
    const bool his = !who[0];
    squachy(t, wear(O_PLAIN), W / 2, SY(150), now, 1.25f, his && swInto(segT) < 1800, VP::NONE);
    bar(t, SX(40), SY(130), SX(240), SY(40), rgb(43, 63, 138)); bar(t, SX(40), SY(130), SX(240), SY(4), rgb(79, 111, 214));
    txtC(t, W / 2, SY(146), "[sw]", C_WHITE, TS + 1);
    bar(t, W - SX(62), SY(6), SX(56), SY(20), 0);
    txtC(t, W - SX(34), SY(9), "7:00", rgb(124, 252, 154), TS + 1);
    static const uint8_t LOOPN[5] = { 1, 2, 3, 3, 3 };
    char lp[12]; snprintf(lp, sizeof lp, "LOOP %u", (unsigned)LOOPN[j]);
    txt(t, SX(8), SY(10), lp, rgb(153, 170, 187), TS);
    // every time it goes round: a snatch of tape, then the same thing again
    if ((j == 1 || j == 2) && swInto(segT) < 260)
        for (int i = 0; i < 9; i++) t.fillRect((int)(hash32(segT / 40 + i) % (uint32_t)W) - SX(30), SY(14) + (int)(hash32(i * 7 + 1) % (uint32_t)(sb - SY(30))), SX(70), 2, rgb(200, 200, 210));
    if (his) captionWide(t, "SQUACHY", C_CYAN, words, SY(40));
    // the back row, in front of the desk, seeing it too
    RowHead heads[5] = {};
    const int sp = !strcmp(who, "DOMEBOT") ? (int)WH_ROBOT : !strcmp(who, "KITTENS") ? (int)WH_KITTENS : -1;
    s_rowSkip = 1u << WH_SQUACHY;
    castRow(t, now, sp, 0, segT, heads);
    s_rowSkip = 0;
    if (sp >= 0 && heads[sp].ok) riffSay(t, words, heads[sp], nullptr, false);
    swStrip(t, eng, now, "all quiet. all quiet. all quiet.");
}

void segSwBit(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t arg) {
    switch (arg % SW_BITS_N) {
        case 0: segSwGuest(t, eng, now, segT); break;
        case 1: segSwInfo(t, eng, now, segT, 1); break;
        case 2: segSwCook(t, eng, now, segT); break;
        case 3: segSwLoop(t, eng, now, segT); break;
        default: segSwInfo(t, eng, now, segT, 4); break;
    }
}
