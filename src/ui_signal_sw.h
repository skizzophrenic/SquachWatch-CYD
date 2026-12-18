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
const char* const SW_CALL[]  = { "SQUACHY: CALLER, YOU'RE ON THE AIR.", "CALLER: 1", "GUEST: 3", "SQUACHY: GREAT QUESTION. NEXT CALLER.", "KITTENS: IT'S 3 AM. WHY ARE YOU STILL UP?" };
// the last caller is Kittens, on the monitor, annoyed you're still up (one of these a night)
const char* const SW_KIT[]   = { "IT'S 3 AM. WHY ARE YOU STILL UP?", "GO TO BED. THE DEVICES WILL STILL BE THERE.", "YOU'RE WATCHING THIS? AT THIS HOUR? WOW." };
const char* const SW_TWO[]   = { "NOW YOU CAN WATCH HIM", "WATCH THEM.", "ORDER TWO, GET A THIRD", "TO WATCH THE OTHER TWO.", "SUPPLIES ARE ENDLESS." };
const char* const SW_COOK[]  = { "SQUACHY: TODAY, A CLASSIC.", "M3@TY: WHAT IS THE CLASSIC.", "SQUACHY: ...", "M3@TY: I AM LEAVING.", "SQUACHY: VEGETARIAN OPTION IT IS." };
const char* const SW_LOOPL[] = { "GOOD EVENING. NOTHING IS WRONG.", "DOMEBOT: DID HE JUST", "GOOD EVENING. NOTHING IS WRONG.",
                                 "KITTENS: YEAH. THIRD TIME.", "KITTENS: SOMEONE GET HIM A SNACK." };
// it plays itself again, and gets cut off the second time round
const char* const SW_AGAIN[] = { "LIKE THIS COMMERCIAL?", "OWN IT.", "ORDER NOW AND GET", "THIS COMMERCIAL", "AGAIN.", "LIKE THIS COMMERCIAL?", "OWN IT." };
struct SwBit { const char* const* L; uint8_t n; };
const SwBit SW_BITS[SW_BITS_N] = { { SW_CALL, 5 }, { SW_TWO, 5 }, { SW_COOK, 5 }, { SW_LOOPL, 5 }, { SW_AGAIN, 7 } };
uint16_t swBitMs(uint8_t b) {
    b %= SW_BITS_N;
    if (b == 4) return SW_LEAD + 5 * SW_LINE + 1500;   // ...and cut, halfway into saying it all again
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
    if (segT > 320 && segT < SW_BUMP_MS - 380) swWords(t, SW_COUNT[arg % 5], (H - STRIP_H) / 2, C_WHITE, TS + 1);
    txtR(t, W - SX(8), H - STRIP_H - 8 * TS - SY(8), "[sw]", rgb(110, 110, 110), TS);
    swStrip(t, eng, now, "");
}

// ---- 0: the call-in hour ---------------------------------------------------------------------------
void segSwGuest(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H;
    t.fillRect(0, 0, W, sb, rgb(18, 13, 58));
    for (int i = 0; i < 50; i++) t.drawPixel(SX((i * 73 + 7) % 320), SY((i * 41 + 21) % 120), i % 5 ? rgb(150, 150, 170) : C_WHITE);
    t.fillRect(0, SY(150), W, sb - SY(150), rgb(42, 29, 92));
    for (int x = 0; x < W; x += SX(16)) t.fillRect(x, SY(150), SX(8), sb - SY(150), rgb(37, 25, 79));
    const int j = swLine(segT, 5); const char* l = SW_CALL[j];
    char who[16]; const char* words = swSplit(l, who, sizeof who);
    // the monitor: tonight's guest, who answers in bars and nothing else
    const int mx = SX(190), my = SY(36), mw = SX(104), mh = SY(70);
    t.fillRect(mx, my, mw, mh, rgb(43, 43, 51)); t.fillRect(mx + SX(4), my + SY(4), mw - SX(8), mh - SY(12), rgb(10, 26, 20));
    t.fillRect(mx + mw / 2 - SX(10), my + mh, SX(20), SY(10), rgb(43, 43, 51));
    const bool kit = !strcmp(who, "KITTENS");
    if (kit) {   // she called in on video
        words = SW_KIT[s_loop % 3];
        const float sc = (mh - SY(12)) / (float)KITTENS_FRONT_H;
        kittensFront(t, mx + mw / 2, my + mh - SY(8), sc, (swInto(segT) < 1800 && (now / 150) & 1) ? -1 : 0);
    } else {
        int n = 2; if (!strcmp(who, "GUEST")) n = atoi(words);
        swBars(t, mx + mw / 2 - SX(17), my + SY(56), n, 1.0f);
    }
    squachy(t, wear(O_PLAIN), SX(92), SY(162), now, 1.25f, !strcmp(who, "SQUACHY") && swInto(segT) < 1800, VP::NONE);
    bar(t, SX(20), SY(138), SX(150), SY(34), rgb(106, 75, 194)); bar(t, SX(20), SY(138), SX(150), SY(4), rgb(154, 124, 255));
    txtC(t, SX(95), SY(150), "[sw]", C_WHITE, TS + 1);
    // the lines are open: whoever called last, by caller ID, off the log
    if (j >= 1) {
        char nm[22]; swCaller(eng, j >= 4 ? 1 : 0, nm, sizeof nm);
        if (j >= 4) snprintf(nm, sizeof nm, "KITTENS");
        char cid[32]; snprintf(cid, sizeof cid, "LINE %d  %s", j >= 4 ? 2 : 1, nm);
        const bool ring = (!strcmp(who, "CALLER") || kit) && swInto(segT) < 700 && ((segT / 120) & 1);
        bar(t, SX(172), SY(116), SX(140), SY(18), ring ? C_WHITE : rgb(255, 208, 0));
        lbl(t, SX(177), SY(125), cid, 0, SX(130), (int)(10 * K));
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
void segSwInfo(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t b) {
    const int sb = H - STRIP_H;
    swRays(t, now, sb);
    const SwBit& B = SW_BITS[b];
    const int j = swLine(segT, B.n);
    if (b == 1) {   // more of him every line, all watching each other
        const int n = 1 + j * 2 < 7 ? 1 + j * 2 : 7;
        for (int q = n - 1; q >= 0; q--) squachy(t, wear(O_PLAIN), SX(34 + q * 42), SY(170 + (q & 1) * 12), now + q * 250, q ? 0.9f : 1.25f, false, VP::NONE);
    } else {        // the commercial, inside the commercial, inside the commercial
        const float ph = (segT % 1100u) / 1100.0f;
        for (int q = 0; q < 6; q++) {
            const float f = (q + ph) / 6.0f, s = 1.0f - f * 0.88f;
            const int w = (int)(SX(210) * s), h = (int)(SY(120) * s), x = W / 2 - w / 2, y = SY(112) - h / 2;
            const uint8_t v = (uint8_t)(255 - f * 170);
            t.drawRect(x, y, w, h, rgb(v, v, v)); t.drawRect(x + 1, y + 1, w - 2, h - 2, rgb(v, v, v));
        }
    }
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
void swFire(TFT_eSPI& t, int x, int by, int w, int h, uint32_t now) {
    for (int i = 0; i * SX(5) < w; i++) {
        const int fh = (int)(h * (0.5f + 0.5f * fabsf(sinf(i * 1.7f + now / 180.0f))));
        t.fillRect(x + i * SX(5), by - fh, SX(5), fh, i & 1 ? rgb(255, 106, 0) : rgb(255, 196, 0));
        t.fillRect(x + i * SX(5) + 1, by - fh * 55 / 100, SX(5) - 2, fh * 55 / 100, rgb(255, 242, 160));
    }
}
void segSwCook(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H, top = SY(120);
    for (int y = 0; y < top; y += SY(16)) for (int x = 0; x < W; x += SX(16))
        t.fillRect(x, y, SX(16), SY(16), ((x / SX(16) + y / SY(16)) & 1) ? rgb(226, 207, 163) : rgb(239, 225, 192));
    const int j = swLine(segT, 5);
    char who[16]; const char* words = swSplit(SW_COOK[j], who, sizeof who);
    // the chef, behind the counter, in the hat
    const float sc = 1.25f; const int hx = SX(104), hb = SY(152);
    const uint8_t xf = December::force(); December::setForce(2);   // the chef's hat, not December's
    squachy(t, wear(O_PLAIN), hx, hb, now, sc, !strcmp(who, "SQUACHY") && swInto(segT) < 1800, VP::NONE);
    December::setForce(xf);
    swHat(t, hx, hb - (int)(60 * sc * K), sc * K);   // he stands about 62 of his pixels tall
    t.fillRect(0, top, W, sb - top, rgb(138, 90, 58)); t.fillRect(0, top, W, SY(5), rgb(176, 122, 82));
    t.fillRect(SX(176), SY(96), SX(120), SY(26), rgb(85, 85, 85)); t.fillRect(SX(180), SY(92), SX(112), SY(6), rgb(119, 119, 119));
    for (int i = 0; i < 3; i++) t.fillRect(SX(196 + i * 38), SY(98), SX(14), SY(3), rgb(34, 34, 34));
    if (j >= 3) swFire(t, SX(178), SY(96), SX(116), SY(18) + (int)(prog(segT, SW_LEAD + 3 * SW_LINE, SW_LEAD + 5 * SW_LINE) * SY(26)), now);
    const int pk = K >= 1.3f ? 2 : 1;   // the pets at about his size
    pet(t, Squachy::PetId::TOASTER, SX(48), top + 1, now, false, pk);
    // M3@TY, the guest chef, works out what kind of show this is, and goes
    int mx = SX(150);
    if (j >= 3) mx += (int)((segT - (SW_LEAD + 3 * SW_LINE)) * SX(80) / 1000);
    if (mx < W + SX(40)) pet(t, Squachy::PetId::MEATY, mx, top + 1, now, !strcmp(who, "M3@TY") && swInto(segT) < 1800, pk);
    captionWide(t, who[0] ? who : nullptr, who[0] == 'M' ? C_PINK : C_CYAN, words);
    swStrip(t, eng, now, "squachy's 4 am cooking hour. do not try this at home.");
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
