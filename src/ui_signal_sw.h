// ---- [sw] squachwatch: the 3 AM block -------------------------------------------------------------
// Included by ui_signal.cpp, after ui_signal_riff.h.
//
// What used to be OFF THE AIR. From 3 to 6 AM (and now and then, for a few
// minutes, at any hour: see swDue()) the channel turns into something else:
// white words on black between the bits, a plain black strip, and five bits.
// Each one goes wrong a step at a time, and somebody pays for it:
//   0 THE CALL-IN HOUR: the guest is a router, and his family calls
//   1 INFOMERCIAL FOR NOTHING: a second Squachy, then far too many
//   2 [sw] KITCHEN: spaghetti and what? guest chef M3@TY
//   3 THE LOOP: the back row notices, and it takes them a seat at a time
//   4 INFOMERCIAL FOR NOTHING: an ad for this ad
// The bumps between them are stories told one card at a time: a countdown to
// nothing, then the kitchen's insurance.
// Everything here is the show's own art: Squachy, the pets, the back row.

constexpr uint16_t SW_LINE = 2600, SW_LEAD = 300;
// which line of n a bit is on, and how far into it
int swLine(uint32_t segT, int n) { if (segT < SW_LEAD) return 0; const int j = (int)((segT - SW_LEAD) / SW_LINE); return j >= n ? n - 1 : j; }
uint32_t swInto(uint32_t segT) { return segT < SW_LEAD ? 0 : (segT - SW_LEAD) % SW_LINE; }

const char* const SW_COUNT[] = { "in 3 minutes something will happen.", "2 minutes.", "1 minute. it is too late to leave.",
                                 "it was a settings save.", "we are sorry. we got excited.",
                                 // and the kitchen, a card at a time
                                 "the kitchen was insured.", "by the toaster.", "the toaster has a lawyer.",
                                 "the lawyer is also a toaster.", "we settled. he got the kitchen." };
static_assert(sizeof SW_COUNT / sizeof SW_COUNT[0] == SW_COUNT_N, "SW_COUNT_N is in ui_signal.cpp");
// either side of the late movie: SW_BUMP args SW_BUMP_MOV and the one after
const char* const SW_MOV[]   = { "[sw] presents the late movie. we did not pick this.", "that happened." };
const char* const SW_CALL[]  = { "SQUACHY: TONIGHT'S GUEST IS A ROUTER. WELCOME.", "ROUTER: (THREE BARS.)", "SQUACHY: WOW. THANK YOU FOR SHARING THAT.",
                                 "CALLER: HI. IS THAT MY ROUTER?", "ROUTER: (ONE BAR.)", "SQUACHY: HE'S HERE ON BUSINESS.",
                                 "CALLER: THE KIDS HAVEN'T STREAMED IN TWO DAYS.", "ROUTER: (NO BARS.)", "SQUACHY: HE WENT BEHIND THE COUCH. HE DOES THIS.",
                                 "KITTENS: IT'S 3 AM. WHY ARE YOU STILL UP?" };
constexpr int SW_CALL_N = 10;
const uint8_t SW_CALL_BARS[SW_CALL_N] = { 4, 3, 3, 3, 1, 1, 1, 0, 0, 0 };   // how he is holding up, line by line
// the last caller is Kittens, on the monitor, annoyed you're still up (one of these a night)
const char* const SW_KIT[]   = { "IT'S 3 AM. WHY ARE YOU STILL UP?", "GO TO BED. THE DEVICES WILL STILL BE THERE.", "YOU'RE WATCHING THIS? AT THIS HOUR? WOW." };
const char* const SW_TWO[]   = { "TIRED OF WATCHING ALONE?", "GET A SECOND SQUACHY. HE WATCHES THE FIRST.", "WHO WATCHES HIM? A THIRD.",
                                 "WE SEE THE PROBLEM NOW. WE MADE 400.", "THEY STARTED A GROUP CHAT.", "YOU ARE NOT IN IT.", "THEY ARE IN YOUR GARAGE." };
constexpr int SW_TWO_N = 7;
const char* const SW_COOK[]  = { "SQUACHY: TONIGHT, SPAGHETTI.", "M3@TY: NICE. SPAGHETTI AND WHAT?", "SQUACHY: ...", "M3@TY: I HAVE A FAMILY.", "SQUACHY: VEGETARIAN IT IS.",
                                 "T0@$TY: SQUACHY. I AM ON FIRE.", "SQUACHY: YOU'RE A TOASTER. THAT'S CALLED WORKING.", "T0@$TY: THE CEILING IS NOT A TOASTER.",
                                 "SQUACHY: THIS IS FINE.", "T0@$TY: YOUR HAT IS ON FIRE.", "SQUACHY: THIS IS FINE.", "SQUACHY: AND HERE'S ONE I BURNED EARLIER." };
constexpr int SW_COOK_N = 12;
constexpr uint16_t SW_TECH_MS = 4600;   // how long the bars hold after it...
constexpr uint16_t SW_TAG_MS = 3400;    // ...and the look back in at what is left
const char* const SW_LOOPL[] = { "SQUACHY: GOOD EVENING. NOTHING IS WRONG.", "SQUACHY: GOOD EVENING. NOTHING IS WRONG.", "DOMEBOT: DID HE JUST", "KITTENS: HE DID.",
                                 "SQUACHY: GOOD EVENING. ONE THING IS.", "M3@TY: IS IT ME?", "SQUACHY: GOOD EVENING. IT IS THE MEATBALL.",
                                 "M3@TY: GOOD EVENING. I LIVE HERE NOW.", "VOID: IT TOOK THE MEATBALL.", "VOID: GOOD EVENING. THE CHAIR IS NICE.", "KITTENS: NOPE.",
                                 "EVERYONE: GOOD EVENING. NOTHING IS WRONG.", "SQUACHY: DID THEY JUST" };
constexpr int SW_LOOP_N = 13;
// it plays itself again, and gets cut off the second time round
const char* const SW_AGAIN[] = { "LIKE THIS COMMERCIAL?", "OWN IT.", "COMES WITH THIS GUY.", "AND A SMALLER COMMERCIAL.", "THAT ONE IS SOLD SEPARATELY.", "FOR A REFUND, WATCH THE REFUND COMMERCIAL.",
                                 "LIKE THIS COMMERCIAL?", "OWN IT." };
constexpr int SW_AGAIN_N = 8;
// ...and what the smaller copies of it say, in there
const char* const SW_AGAIN_IN[SW_AGAIN_N] = { "LIKE THIS COMMERCIAL?", "OWN IT.", "THIS GUY.", "SMALLER.", "SMALLER THAN THAT.", "NO REFUNDS.", "LIKE THIS COMMERCIAL?", "OWN IT." };
// the phone line under each ad, line by line
const char* const SW_TWO_P[SW_TWO_N] = { "CALL 1-800-NOT-REAL. OPERATORS ARE ASLEEP.", "CALL 1-800-NOT-REAL. OPERATORS ARE ASLEEP.", "CALL 1-800-NOT-REAL. ONE OPERATOR IS UP.",
                                         "CALL 1-800-NOT-REAL. PLEASE.", "CALL 1-800-NOT-REAL. ASK FOR ANYONE.", "DO NOT CALL 1-800-NOT-REAL.", "1-800-NOT-REAL IS CALLING YOU." };
const char* const SW_AGAIN_P[SW_AGAIN_N] = { "CALL 1-800-NOT-REAL. OPERATORS ARE ASLEEP.", "CALL 1-800-NOT-REAL. OPERATORS ARE ASLEEP.", "HE COMES WITH NO WARRANTY.", "SOME ASSEMBLY REQUIRED.",
                                             "SO IS THE NEXT ONE.", "THE REFUND COMMERCIAL IS $40.", "CALL 1-800-NOT-REAL. THEY'RE UP NOW.", "THEY ARE NOT HAPPY." };
struct SwBit { const char* const* L; uint8_t n; };
const SwBit SW_BITS[SW_BITS_N] = { { SW_CALL, SW_CALL_N }, { SW_TWO, SW_TWO_N }, { SW_COOK, SW_COOK_N }, { SW_LOOPL, SW_LOOP_N }, { SW_AGAIN, SW_AGAIN_N } };
uint16_t swBitMs(uint8_t b) {
    b %= SW_BITS_N;
    if (b == 4) return SW_LEAD + (SW_AGAIN_N - 1) * SW_LINE + 1500;   // ...and cut, halfway into saying it all again
    if (b == 2) return SW_LEAD + SW_COOK_N * SW_LINE + SW_TECH_MS + SW_TAG_MS;   // the kitchen, the bars, then what is left of it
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
    snprintf(out, n, "%.18s", tl && tl[0] ? tl : Plain::shortName(*d));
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
        txtC(t, W / 2, by + bh + SY(16) + 10 * (TS + 1) + SY(6), line, rgb(150, 150, 150), tw(t, line, TS) > W - 8 ? 1 : TS);
    }
    swStrip(t, eng, now, "squachwatch. it is late.");
}
void segSwBump(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t arg) {
    t.fillRect(0, 0, W, H, 0);
    if (segT > 320 && segT < SW_BUMP_MS - 380) swWords(t, arg >= SW_BUMP_MOV ? SW_MOV[(arg - SW_BUMP_MOV) % 2] : SW_COUNT[arg % SW_COUNT_N], (H - STRIP_H) / 2, C_WHITE, TS + 1);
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
// Tonight's guest: a home router, in close-up. His lights are his eyes and
// his antennas are his mood: up at four bars, on the floor at none.
void swRouter(TFT_eSPI& t, int cx, int by, float u, int bars, bool answering, uint32_t now) {
    const auto U = [&](float v) { return (int)(v * u + 0.5f); };
    const int w = U(64), h = U(20), top = by - h;
    const float up = bars / 4.0f;   // 1: straight up, 0: hanging off the sides
    for (int s = -1; s <= 1; s += 2) {
        const int x0 = cx + s * U(24);
        const float a = (1.0f - up) * 2.0f + (bars == 0 ? 0 : 0.05f * sinf(now / 260.0f + s));
        const int x1 = x0 + s * (int)(sinf(a) * U(26)), y1 = top - (int)(cosf(a) * U(26));
        for (int k = -U(1); k <= U(1); k++) t.drawLine(x0 + k, top, x1 + k, y1, rgb(196, 200, 214));
        t.fillCircle(x1, y1, U(2) + 1, rgb(230, 232, 240));
    }
    t.fillRoundRect(cx - w / 2, top, w, h, U(5), rgb(224, 228, 238));
    t.fillRoundRect(cx - w / 2, top + h * 6 / 10, w, h - h * 6 / 10, U(4), rgb(172, 178, 196));
    const bool blink = (now % 3100) < 130;
    const uint16_t eye = bars == 0 ? rgb(255, 70, 60) : bars == 1 ? rgb(255, 190, 60) : rgb(60, 220, 120);
    for (int s = -1; s <= 1; s += 2) t.fillRect(cx + s * U(11) - U(3), top + U(5) + (blink ? U(2) : 0), U(6), blink ? U(1) + 1 : U(5), eye);
    if (bars <= 1) for (int s = -1; s <= 1; s += 2)   // his brow: worried
        t.drawLine(cx + s * U(7), top + U(1), cx + s * U(15), top + U(4), rgb(90, 96, 116));
    if (answering && ((now / 110) & 1)) for (int i = 0; i < 4; i++) t.fillRect(cx - U(9) + i * U(5), top + U(14), U(3), U(2) + 1, rgb(60, 220, 120));
}
void segSwGuest(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H;
    const int j = swLine(segT, SW_CALL_N); const char* l = SW_CALL[j]; const uint32_t in = swInto(segT);
    char who[16]; const char* words = swSplit(l, who, sizeof who);
    const SwMon m = { SX(SW_MON_320.x), SY(SW_MON_320.y), SX(SW_MON_320.w), SY(SW_MON_320.h) };
    const bool kit = !strcmp(who, "KITTENS"), caller = !strcmp(who, "CALLER"), guest = !strcmp(who, "ROUTER"), talking = !strcmp(who, "SQUACHY") && in < 1800;
    const bool ring = (j == 3 || kit) && in < 700;
    swCallSet(t, now, sb, m);
    if (kit) {   // she called in on video, filling the screen
        words = SW_KIT[s_loop % 3];
        const float sc = (m.h - SY(4)) / (float)KITTENS_FRONT_H;
        kittensTalking(t, m.x + m.w / 2, m.y + m.h - SY(2), sc, words, (int32_t)in, kitPer(words, 1800), now);
    } else {
        // the green room: a couch, and not much else (clipped: he goes down behind it, not through it)
        vpSet(t, m.x, m.y, m.w, m.h);
        t.fillRect(m.x, m.y, m.w, m.h, rgb(46, 34, 62));
        t.fillRect(m.x, m.y + m.h * 74 / 100, m.w, m.h - m.h * 74 / 100, rgb(30, 22, 40));
        const int cx = m.x + m.w / 2 + SX(6), cb = m.y + m.h * 88 / 100;
        // gone behind the couch: he sinks out of sight on the line that says so
        const float gone = j < 7 ? 0.0f : j == 7 ? prog(in, 1100, 2300) : 1.0f;
        const float us = m.w / 144.0f * 1.1f;
        const int seat = cb - SY(18), drop = (int)(gone * SY(54));
        // behind him first, so he can go down behind it
        if (gone > 0) swRouter(t, cx + (int)(sinf(now / 60.0f) * (j == 7 ? 1 : 0)), seat + drop, us, 0, false, now);
        if (gone > 0) t.fillRect(m.x, cb - SY(8), m.w, m.y + m.h - cb + SY(8), rgb(30, 22, 40));   // the floor in front, so he is behind it and not under it
        t.fillRoundRect(cx - SX(52), cb - SY(34), SX(104), SY(28), SY(6), rgb(150, 52, 70));
        t.fillRoundRect(cx - SX(48), cb - SY(20), SX(96), SY(16), SY(4), rgb(182, 70, 88));
        t.drawFastVLine(cx, cb - SY(19), SY(14), rgb(120, 40, 56));
        for (int s = -1; s <= 1; s += 2) t.fillRoundRect(cx + s * SX(55) - SX(7), cb - SY(26), SX(14), SY(24), SY(5), rgb(134, 44, 62));
        if (gone <= 0) swRouter(t, cx, seat, us, SW_CALL_BARS[j], guest && in < 1500, now);
        else if (j >= 8) { const int ax = cx + SX(30), ay = cb - SY(34); for (int k = -1; k <= 1; k++) t.drawLine(ax + k, ay, ax + SX(4) + k, ay - SY(11), rgb(196, 200, 214)); t.fillCircle(ax + SX(4), ay - SY(11), SY(2) + 1, rgb(230, 232, 240)); }   // one antenna, still showing
        t.resetViewport();
        swBars(t, m.x + SX(6), m.y + SY(25), SW_CALL_BARS[j], 0.75f);
        if (SW_CALL_BARS[j] == 0 && ((now / 500) & 1)) lbl(t, m.x + SX(42), m.y + SY(16), "NO SIGNAL", rgb(255, 90, 80), SX(90), (int)(10 * K));
    }
    squachy(t, wear(O_PLAIN), SX(98), SY(164), now, 1.3f, talking, j == 7 || j == 8 ? VP::SAD : VP::NONE);
    swCallDesk(t, now, sb, ring, talking);
    // the lines are open: whoever called last, by caller ID, off the log
    if (j >= 3) {
        char nm[22]; swCaller(eng, 0, nm, sizeof nm);
        if (kit) snprintf(nm, sizeof nm, "KITTENS");
        char cid[32]; snprintf(cid, sizeof cid, "LINE %d  %s", kit ? 2 : 1, nm);
        const bool fl = ring && ((segT / 120) & 1);
        const int cy = m.y + m.h + SY(8);
        bar(t, m.x, cy, m.w, SY(18), fl ? C_WHITE : rgb(255, 208, 0));
        lbl(t, m.x + SX(5), cy + SY(9), cid, 0, m.w - SX(10), (int)(10 * K));
    }
    captionWide(t, who, kit ? C_PINK : caller ? C_YEL : guest ? C_GRN : C_CYAN, words);
    swStrip(t, eng, now, j >= 7 ? "if you are a router, call home." : "tonight's guest: the quietest thing in the room.");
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
    const char* title = SW_AGAIN_IN[j];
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

// The other 390 or so: Squachys as cheap shapes, row behind row, filling in
// from the front. staring: they stop, and look at you.
void swMany(TFT_eSPI& t, int sb, float fill, bool staring, uint32_t now) {
    const int rows = 6;
    for (int r = rows - 1; r >= 0; r--) {   // the far rows first
        const float in = fill * (rows + 1) - r; if (in <= 0) continue;
        const float s = 1.0f - r * 0.11f;
        const int w = (int)(SX(17) * s), h = (int)(SY(30) * s), step = (int)(SX(21) * s), base = SY(158) - r * SY(14);
        const uint16_t fur = rgb((uint8_t)(150 - r * 16), (uint8_t)(88 - r * 9), (uint8_t)(40 - r * 4));
        for (int i = 0, x = -((r & 1) ? step / 2 : 0); x < W + step; i++, x += step) {
            const int up = in < 1 ? (int)((1 - in) * SY(30)) : 0;
            const int bob = staring ? 0 : (int)(sinf(now / 170.0f + i * 1.7f + r) * SY(2));
            const int y = base - h + up + bob;
            t.fillRoundRect(x - w / 2 - 1, y - 1, w + 2, h + 2, w / 3, rgb(24, 14, 6)); t.fillRoundRect(x - w / 2, y, w, h, w / 3, fur);
            const int look = staring ? 0 : (int)(sinf(now / 900.0f + i * 2.1f + r) * 2);
            t.fillRect(x - w * 4 / 10 + look, y + h * 22 / 100, w * 8 / 10, h * 13 / 100 + 1, 0);
            t.fillRect(x - w * 3 / 10 + look, y + h * 24 / 100, w / 5 + 1, 1, rgb(90, 230, 255));
            t.fillRect(x + w / 12 + look, y + h * 24 / 100, w / 5 + 1, 1, rgb(90, 230, 255));
        }
    }
    (void)sb;
}
// The price, in a burst that jumps when it changes. It is not going well.
void swPrice(TFT_eSPI& t, int cx, int cy, const char* s, uint32_t since) {
    const float k = since < 260 ? 1.35f - 0.35f * since / 260.0f : 1.0f;
    const int R = (int)(SY(27) * k), r = R * 78 / 100;
    cx = std::min(cx, W - (int)(SY(27) * 1.25f) - 2);   // all of it, on a tall panel
    for (int i = 0; i < 12; i++) {
        const float a = i * 0.5236f, b = a + 0.2618f, c = a - 0.2618f;
        t.fillTriangle(cx + (int)(sinf(a) * R * 1.25f), cy - (int)(cosf(a) * R), cx + (int)(sinf(b) * r * 1.25f), cy - (int)(cosf(b) * r), cx + (int)(sinf(c) * r * 1.25f), cy - (int)(cosf(c) * r), C_RED);
    }
    t.fillEllipse(cx, cy, r * 125 / 100, r, C_RED);
    lblC(t, cx, cy, s, C_WHITE, r * 23 / 10, (int)(13 * K));
}
// THEY ARE IN YOUR GARAGE: the lights off. Only the glasses show, and there
// are more of them every time you look.
void swGarage(TFT_eSPI& t, int sb, uint32_t in) {
    t.fillRect(0, 0, W, sb, rgb(5, 5, 9));
    const int gx = SX(64), gy = SY(48), gw = SX(192);   // the door behind them, a line of light under it
    for (int i = 0; i < 5; i++) t.drawFastHLine(gx, gy + i * SY(19), gw, rgb(20, 20, 30));
    t.fillRect(gx, gy + SY(98), gw, 2, rgb(60, 58, 50));
    const int n = 3 + (int)(in / 90);
    for (int i = 0; i < n && i < 26; i++) {
        const int x = SX(18) + (int)(unit(i * 37 + 5) * (W - SX(50))), y = SY(50) + (int)(unit(i * 53 + 11) * SY(98));
        const float s = 0.7f + (y - SY(50)) / (float)SY(98) * 0.8f;
        if (((in + i * 370) % 2300) < 110) continue;   // a blink, each on its own
        const int g = (int)(SX(8) * s), hh = (int)(SY(4) * s);
        t.fillRect(x, y, g, hh, rgb(40, 170, 200)); t.fillRect(x + g + SX(3), y, g, hh, rgb(40, 170, 200));
        t.drawFastHLine(x, y, g, rgb(170, 246, 255)); t.drawFastHLine(x + g + SX(3), y, g, rgb(170, 246, 255));
    }
}
void segSwInfo(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t b) {
    const int sb = H - STRIP_H;
    const SwBit& B = SW_BITS[b];
    const int j = swLine(segT, B.n); const uint32_t in = swInto(segT);
    if (b == 1 && j == 6) swGarage(t, sb, in);
    else if (b == 1) {
        swRays(t, j == 5 ? 0 : now, sb);   // even the background stops
        const bool stare = j == 5, worry = j == 3 || j == 4;
        if (j >= 3) swMany(t, sb, j == 3 ? prog(in, 200, 1700) : 1.0f, stare, now);
        // the three you can tell apart, down the front
        const uint32_t still = stare ? 1000 : now;
        if (j >= 2) squachy(t, wear(O_PLAIN), SX(238), SY(184), still + 500, 1.1f, false, worry ? VP::LOOK_AROUND : VP::NONE);
        if (j >= 1) squachy(t, wear(O_PLAIN), SX(160), SY(184), still + 250, 1.1f, false, worry ? VP::LOOK_AROUND : VP::NONE);
        squachy(t, wear(O_PLAIN), SX(j >= 1 ? 82 : 160), SY(184), still, j ? 1.1f : 1.4f, false, worry ? VP::LOOK_AROUND : j == 0 ? VP::SAD : VP::NONE);
        static const char* const PRICE[6] = { nullptr, "$19.99", "$9.99", "FREE", "-$19.99", nullptr };
        if (PRICE[j]) swPrice(t, SX(280), SY(88), PRICE[j], in);
    } else { swRays(t, now, sb); swAdAgain(t, now, segT, j); }
    // the pitch, shouted, on a black bar across the top
    const uint8_t code = sfPx(F_SHOUT, (int)(17 * K));
    char buf[64]; snprintf(buf, sizeof buf, "%s", B.L[j]);
    const char* ln[3]; const int n = wrapPx(buf, code, W - SX(24), ln, 3);
    const int LH = sfLine(code);
    bar(t, 0, 0, W, SY(12) + n * LH, 0);
    for (int i = 0; i < n; i++) ftC(t, W / 2, SY(7) + i * LH, ln[i], C_WHITE, code);
    bar(t, 0, sb - SY(18), W, SY(18), 0);
    const char* ph = b == 1 ? SW_TWO_P[j] : SW_AGAIN_P[j]; const char* dot = strstr(ph, "REAL. ");
    char pb[24]; const int pw = W - SX(12);
    if (dot && sfW(ph, lblCode(ph, pw, (int)(10 * K))) > pw) {   // too long for a narrow panel: the number, then the rest
        if ((now / 1300) & 1) ph = dot + 6; else { snprintf(pb, sizeof pb, "%.*s", (int)(dot + 5 - ph), ph); ph = pb; }
    }
    lblC(t, W / 2, sb - SY(9), ph, C_WHITE, pw, (int)(10 * K));
    swStrip(t, eng, now, b == 1 && j >= 5 ? "paid programming. we have stopped being paid." : "paid programming. nothing here is for sale.");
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
    swTextMid(t, F_BLOCK, sx, sy, j < 6 ? "[sw] KITCHEN" : "[sw] KIT HEN", sw - SX(16), 14, C_WHITE);   // the C goes first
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
    // somebody in the control room thinks better of it
    plainC(t, F_NEWS, W / 2, by + SY(40), d < 2500 ? "PLEASE STAND BY" : "PLEASE STAND BACK", bw - SX(14), 14, C_YEL);
    swStrip(t, eng, now, "[sw] will return. the kitchen will not.");
}
// One he burned earlier: a plate, and what is on it, still smoking.
void swBurnt(TFT_eSPI& t, int cx, int by, uint32_t now) {
    for (int i = 0; i < 4; i++) { const float ph = fmodf(now / 1100.0f + i * 0.25f, 1.0f); t.fillCircle(cx - SX(7) + i * SX(5) + (int)(sinf(now / 240.0f + i) * SX(3)), by - SY(16) - (int)(ph * SY(34)), SX(1) + (int)(ph * SX(4)), rgb((uint8_t)(120 - ph * 50), (uint8_t)(116 - ph * 50), (uint8_t)(116 - ph * 50))); }
    t.fillEllipse(cx, by - SY(3), SX(24), SY(5), rgb(214, 218, 226)); t.fillEllipse(cx, by - SY(4), SX(18), SY(3), rgb(168, 174, 186));
    t.fillRoundRect(cx - SX(13), by - SY(16), SX(26), SY(12), SY(5), rgb(24, 20, 20));
    t.fillCircle(cx - SX(5), by - SY(16), SY(5), rgb(24, 20, 20)); t.fillCircle(cx + SX(6), by - SY(15), SY(4), rgb(24, 20, 20));
    for (int i = 0; i < 5; i++) if (((now / 260 + i * 3) % 5) < 2) t.fillRect(cx - SX(10) + i * SX(5), by - SY(9) - (i & 1) * SY(4), SX(2), SY(1) + 1, rgb(255, 110, 30));   // still lit, in places
}
// After the bars, for a moment, the kitchen again: what is left of it. The
// fire is out. So is everything else.
void swAfter(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t d) {
    const int sb = H - STRIP_H, top = SY(150);
    if (d < 180) { snow(t); swStrip(t, eng, now, ""); return; }
    t.fillRect(0, 0, W, sb, rgb(20, 18, 20));
    // a few tiles made it; the night shows through where the wall did not
    for (int r = 0, y = SY(80); y < top; r++, y += SY(7)) for (int x = (r & 1) ? -SX(7) : 0; x < W; x += SX(14)) {
        const float u = unit(x * 5 + r * 31);
        if (u > 0.35f) t.fillRect(x + 1, y + 1, SX(14) - 1, SY(7) - 1, u > 0.9f ? rgb(96, 98, 100) : rgb(40, 36, 36));
    }
    const int hx = SX(238), hy = SY(74);
    t.fillCircle(hx, hy, SY(36), rgb(12, 14, 40)); t.fillCircle(hx - SX(26), hy + SY(12), SY(20), rgb(12, 14, 40)); t.fillCircle(hx + SX(24), hy - SY(12), SY(18), rgb(12, 14, 40));
    for (int i = 0; i < 9; i++) t.fillRect(hx - SX(30) + (int)(unit(i * 17) * SX(60)), hy - SY(24) + (int)(unit(i * 29) * SY(46)), 2, 2, rgb(210, 214, 240));
    // the sign, hanging by one end, two bulbs still trying
    for (int i = 0; i < SX(110); i += 2) { const int y = SY(20) + i * 34 / 100; t.fillRect(SX(24) + i, y, 2, SY(22), rgb(40, 18, 52)); }
    for (int i = 0; i < 12; i++) { const int x = SX(30) + i * SX(9), y = SY(24) + i * SX(9) * 34 / 100; t.fillCircle(x, y, SY(2), (i == 3 || i == 8) && ((now / 90 + i) % 7) > 2 ? rgb(255, 230, 140) : rgb(56, 46, 40)); }
    t.drawLine(SX(26), 0, SX(26), SY(20), rgb(70, 70, 78));
    const float sc = 1.25f; const int cx = SX(104), hb = SY(182);
    const uint8_t xf = December::force(); December::setForce(2);
    squachy(t, wear(O_PLAIN), cx, hb, now, sc, d > 700 && d < 2200, VP::NONE);
    December::setForce(xf);
    // the hat: the band made it
    { const int ht = hb - (int)(60 * sc * K); const float u = sc * K; const auto U = [&](int v) { return (int)(v * u + 0.5f); };
      t.fillRect(cx - U(11), ht - U(4), U(22), U(5), rgb(60, 54, 52)); for (int i = 0; i < 5; i++) t.fillTriangle(cx - U(11) + i * U(4), ht - U(4), cx - U(6) + i * U(4), ht - U(4), cx - U(9) + i * U(4), ht - U(6 + (i * 3) % 5), rgb(60, 54, 52));
      for (int i = 0; i < 3; i++) { const float ph = fmodf(now / 1300.0f + i * 0.33f, 1.0f); t.fillCircle(cx + (int)(sinf(now / 300.0f + i) * SX(4)), ht - U(8) - (int)(ph * SY(24)), SX(1) + (int)(ph * SX(3)), rgb(70, 66, 66)); } }
    t.fillRect(0, top, W, sb - top, rgb(32, 24, 22)); t.fillRect(0, top, W, SY(8), rgb(16, 15, 17));
    for (int x = 0; x < W; x += SX(10)) if (unit(x * 3) > 0.3f) t.drawFastVLine(x, top + SY(10), sb - top - SY(10), rgb(18, 14, 13));
    pet(t, Squachy::PetId::TOASTER, SX(48), top + 1, now, false, K >= 1.3f ? 2 : 1);
    swBurnt(t, SX(196), top + SY(1), now);
    if (d > 700) captionWide(t, "SQUACHY", C_CYAN, "SERVES FOUR.");
    swStrip(t, eng, now, "[sw] kitchen. we are looking for a new kitchen.");
}
void segSwCook(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H, top = SY(150);   // the counter, low: the room is the show
    const auto at = [&](int line) { return (uint32_t)(SW_LEAD + line * SW_LINE); };
    if (segT >= at(SW_COOK_N) + SW_TECH_MS) { swAfter(t, eng, now, segT - at(SW_COOK_N) - SW_TECH_MS); return; }
    if (segT >= at(SW_COOK_N)) { swDifficulties(t, eng, now, segT - at(SW_COOK_N)); return; }
    const int j = swLine(segT, SW_COOK_N);
    const auto grow = [&](int a, int b) { return prog(segT, at(a), at(b)); };   // 0..1 from line a to line b
    // the kitchen, shaking a little once the place is properly going
    const int shake = j >= 8 ? (int)(sinf(now / 37.0f) * SX(1) * (j < 11 ? j - 7 : 3)) : 0;
    swWall(t, top, shake, now, j);
    // smoke rolls down off the ceiling from line 5, a ragged dark band
    const float sm = grow(5, 10);
    if (sm > 0) for (int x = 0; x < W; x += SX(4)) {
        const int d = (int)(sm * SY(80)) + (int)(sinf(x * 0.07f + now / 400.0f) * SY(6) * sm);
        if (d > 0) t.fillRect(x, 0, SX(4), d, rgb(64, 58, 58));
        if (d > SY(10)) t.fillRect(x, 0, SX(4), d - SY(10), rgb(44, 40, 40));
    }
    if (sm * SY(80) > SY(46)) coverText(SX(24), SY(14), SX(144), SY(36));   // the sign, once the smoke is down past it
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
    // T0@$TY catches first; he mentions it
    if (j >= 5) {
        const int tt = top - (pk == 2 ? SY(33) : SY(23));
        swFire(t, 6, SX(30) + shake, tt + SY(2), SX(34), SY(8) + (int)(grow(5, 8) * SY(14)), now, SX(3) > 2 ? SX(3) : 2);
    }
    // M3@TY, the guest chef, works out what kind of show this is, and goes
    int mx = SX(150);
    if (j >= 3) mx += (int)((segT - at(3)) * SX(80) / 1000);
    if (mx < W + SX(40)) pet(t, Squachy::PetId::MEATY, mx, top + 1, now, !strcmp(who, "M3@TY") && swInto(segT) < 1800, pk);
    // the last line: he brings it up from under the counter, proudly
    if (j == 11) { const float u = out3(prog(swInto(segT), 500, 1000)); if (u > 0) swBurnt(t, SX(150) + shake, top + SY(1) + (int)((1 - u) * SY(8)), now); }
    // embers, once it's everywhere
    if (j >= 7) for (int i = 0; i < 10; i++) {
        const float p = fmodf(now / 1400.0f + unit(i * 13), 1.0f);
        t.fillRect((int)(unit(i * 7) * W) + (int)(sinf(now / 300.0f + i) * SX(6)), top - (int)(p * (top - SY(10))), SX(2), SY(2), p < 0.5f ? rgb(255, 200, 60) : rgb(255, 110, 20));
    }
    captionWide(t, who[0] ? who : nullptr, who[0] == 'M' ? C_PINK : who[0] == 'T' ? C_YEL : C_CYAN, words);
    swStrip(t, eng, now, j >= 6 ? "squachy's 4 am cooking hour. everything is fine. do not call anyone." : "squachy's 4 am cooking hour. do not try this at home.");
}

// ---- 3: the loop ---------------------------------------------------------------------------------------
// The late news, and the tape keeps rewinding. Every time round the desk is
// wrong in a new way, and then it starts taking the back row, a seat at a
// time, until Squachy is the one in the seats.
enum : uint8_t { LD_SQ = 1, LD_M3 = 2, LD_VOID = 4, LD_BOT = 8 };   // who is at the desk
struct SwLoopBeat { uint8_t loop, desk, gone; bool rew, said; };    // gone: empty seats, a bit each by Who; rew: it starts with a rewind; said: the desk's line, not the row's
constexpr uint8_t SW_SQ = 1u << WH_SQUACHY, SW_M3 = 1u << WH_MEATY, SW_VD = 1u << WH_VOID, SW_BT = 1u << WH_ROBOT, SW_KT = 1u << WH_KITTENS;
const SwLoopBeat SW_LOOPB[SW_LOOP_N] = {
    { 1, LD_SQ, SW_SQ, false, true }, { 2, LD_SQ, SW_SQ, true, true }, { 2, LD_SQ, SW_SQ, false, false }, { 2, LD_SQ, SW_SQ, false, false },
    { 3, LD_SQ, SW_SQ, true, true }, { 3, LD_SQ, SW_SQ, false, false }, { 4, LD_SQ, SW_SQ, true, true },
    { 5, LD_M3 | LD_SQ, SW_SQ | SW_M3, true, true }, { 5, LD_M3 | LD_SQ, SW_SQ | SW_M3, false, false },
    { 6, LD_M3 | LD_VOID, SW_M3 | SW_VD, true, true }, { 6, LD_M3 | LD_VOID, SW_M3 | SW_VD, false, false },
    { 7, LD_M3 | LD_VOID | LD_BOT, SW_M3 | SW_VD | SW_BT | SW_KT, true, true }, { 7, LD_M3 | LD_VOID | LD_BOT, SW_M3 | SW_VD | SW_BT | SW_KT, false, false } };
constexpr uint16_t SW_REW_MS = 700;
void swLoopSet(TFT_eSPI& t, int sb, uint8_t loop, uint32_t now, bool rew) {
    for (int r = 0; r < sb; r += 4) t.fillRect(0, r, W, 4, mix565(rgb(26, 40, 96), rgb(38, 62, 136), r / (float)sb));
    for (int i = 0; i < 9; i++) {   // panels of light behind the set
        const int x = SX(10) + i * SX(36);
        t.fillRect(x, SY(46), SX(3), SY(90), rgb(48, 80, 170)); t.fillRect(x + SX(3), SY(46), SX(1), SY(90), rgb(90, 130, 220));
    }
    // the globe, turning; from the third time round, the other way
    const int gx = W / 2, gy = SY(94), R = SY(46);
    t.fillCircle(gx, gy, R, rgb(16, 30, 84)); t.drawCircle(gx, gy, R, rgb(110, 150, 240)); t.drawCircle(gx, gy, R - 1, rgb(70, 104, 196));
    const float spin = (rew ? -9.0f : loop >= 3 ? -1.0f : 1.0f) * (now % 62832u) / 2000.0f;
    for (int i = 0; i < 4; i++) { const int rx = (int)(fabsf(cosf(spin + i * 0.7854f)) * R); if (rx > 1) t.drawEllipse(gx, gy, rx, R, rgb(70, 104, 196)); }
    for (int k = -1; k <= 1; k++) { const int y = gy + k * R / 2, hw = k ? R * 86 / 100 : R; t.drawFastHLine(gx - hw, y, 2 * hw, rgb(70, 104, 196)); }
    // the story over his shoulder
    static const char* const STORY[7] = { "NOTHING", "NOTHING", "1 THING", "HIM", "NEW HOST", "SIT DOWN", "NOTHING" };
    const int x = SX(12), y = SY(66), w = SX(84), h = SY(48);
    t.fillRect(x - 2, y - 2, w + 4, h + 4, rgb(190, 204, 240)); t.fillRect(x, y, w, h, loop == 1 || loop == 2 || loop == 7 ? rgb(20, 70, 60) : loop == 3 ? rgb(120, 86, 10) : rgb(130, 20, 36));
    if (loop == 4) pet(t, Squachy::PetId::MEATY, x + w / 2, y + h - SY(14), now, false, K >= 1.3f ? 2 : 1);
    t.fillRect(x, y + h - SY(14), w, SY(14), rgb(8, 10, 20));
    lblC(t, x + w / 2, y + h - SY(7), STORY[(loop - 1) % 7], C_WHITE, w - SX(6), (int)(9 * K));
    if (loop != 4) for (int i = 0; i < 3; i++) t.fillRect(x + w / 2 - SX(22), y + SY(9) + i * SY(7), SX(44) - i * SX(8), SY(2) + 1, loop == 3 && i == 1 ? rgb(255, 90, 70) : rgb(200, 220, 216));
}
void swLoopDesk(TFT_eSPI& t, uint8_t mask, uint8_t loop, uint32_t now, bool talking) {
    const int by = SY(150), top = SY(130), pk = K >= 1.3f ? 2 : 1;
    if (mask == LD_SQ) squachy(t, wear(O_PLAIN), W / 2, by, now, 1.25f, talking, loop == 4 ? VP::LOOK_AROUND : VP::NONE);
    else if (mask & LD_SQ) squachy(t, wear(O_PLAIN), SX(226), by + SY(4), now, 1.05f, false, VP::SAD);   // shoved along
    if (mask & LD_VOID) squachy(t, wear(O_VOID), mask & LD_BOT ? SX(172) : SX(206), by, now, 1.25f, talking && !(mask & LD_BOT), VP::NONE);
    if (mask & LD_BOT) {   // he took his place. He is facing the wrong way
        const float sc = 1.05f * K; const int x = SX(240), hy = top - (int)(58 * sc);
        const uint16_t rim[3] = { rgb(73, 73, 85), rgb(146, 146, 170), rgb(219, 219, 255) };
        rowArt(t, RA_ROBOT0, RA_ROBOT_PAL, rim, { x, hy, sc, false, 0, 0, Sway::NONE, 0, 0, 0 }, top + 2);
        domePlasma(t, x, hy + (int)(24 * sc), 21 * sc, now, talking, top);
        rowArt(t, RA_FEZ0, RA_FEZ_PAL, rim, { x + (int)(6 * sc), hy - (int)(15 * sc), sc, false, 0, 0, Sway::NONE, 0, 0, 0 }, hy + (int)(9 * sc));
    }
    t.fillRect(SX(30), top, SX(260), SY(44), rgb(43, 63, 138)); coverText(SX(30), top, SX(260), SY(44));
    t.fillRect(SX(30), top, SX(260), SY(5), rgb(130, 164, 255)); t.fillRect(SX(30), top + SY(5), SX(260), SY(2), rgb(20, 30, 80));
    if (mask & LD_M3) pet(t, Squachy::PetId::MEATY, mask & LD_BOT ? SX(114) : SX(122), top + 1, now, talking, pk);   // he does not reach it. He sits on it
    // the desk, which is wrong in a new way every time round
    static const char* const DESK[7] = { "[sw]", "[ws]", "[wait]", "[m3@t]", "[mine]", "[sit]", "[sw]" };
    txtC(t, loop >= 6 ? SX(100) : W / 2, top + SY(14), DESK[(loop - 1) % 7], C_WHITE, TS + 1);
}
// The line before, backwards, while the tape runs back over it.
void swBackwards(const char* s, char* out, size_t n) {
    size_t L = strlen(s); if (L > n - 1) L = n - 1;
    for (size_t i = 0; i < L; i++) out[i] = s[L - 1 - i];
    out[L] = 0;
}
void segSwLoop(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int sb = H - STRIP_H, j = swLine(segT, SW_LOOP_N);
    const uint32_t in = swInto(segT);
    const SwLoopBeat& B = SW_LOOPB[j];
    const bool rew = B.rew && in < SW_REW_MS;
    const SwLoopBeat& S = rew && in < SW_REW_MS / 2 ? SW_LOOPB[j - 1] : B;   // it goes back as one thing and comes up as another
    char who[16]; const char* words = swSplit(SW_LOOPL[j], who, sizeof who);
    swLoopSet(t, sb, S.loop, now, rew);
    swLoopDesk(t, S.desk, S.loop, now, rew ? ((now / 60) & 1) : B.said && in < 2000);
    // the clock, which never gets past seven
    const int cy = SY(52);
    bar(t, W - SX(66), cy, SX(56), SY(20), 0);
    char clk[8]; snprintf(clk, sizeof clk, rew ? "7:%02u" : "7:00", (unsigned)((SW_REW_MS - (in < SW_REW_MS ? in : SW_REW_MS)) * 59 / SW_REW_MS));
    txtC(t, W - SX(38), cy + SY(3), clk, rew ? rgb(255, 190, 90) : rgb(124, 252, 154), tw(t, clk, TS + 1) > SX(56) ? TS : TS + 1);
    char lp[16]; snprintf(lp, sizeof lp, rew ? "<< REW" : "PLAY %u", (unsigned)S.loop);
    txt(t, SX(12), cy, lp, rew ? C_WHITE : rgb(153, 170, 187), TS);
    if (rew) {   // the tape, running back
        for (int i = 0; i < 5; i++) {
            const int y = SY(20) + (int)((unit(i * 19 + j) * sb + (SW_REW_MS - in) * 0.9f * (1 + i % 2)) ) % (sb - SY(24));
            t.fillRect(0, y, W, 2 + i % 3, rgb(210, 214, 226)); t.fillRect((int)(unit(in / 40 + i) * W), y + 4, SX(60), 2, rgb(120, 130, 160));
        }
        int k = j - 1; while (k > 0 && !SW_LOOPB[k].said) k--;
        char pw[16], bw[16], rv[64]; const char* pl = swSplit(SW_LOOPL[k], pw, sizeof pw);
        swBackwards(pw, bw, sizeof bw); swBackwards(pl, rv, sizeof rv);
        captionWide(t, bw, C_CYAN, rv, SY(22));
    } else if (B.said) captionWide(t, who, !strcmp(who, "M3@TY") ? C_PINK : !strcmp(who, "VOID") ? C_PURPLE : !strcmp(who, "SQUACHY") ? C_CYAN : C_YEL, words, SY(22));
    // the back row, in front of the desk, seeing it too. Fewer of them each time
    RowHead heads[5] = {};
    const int sp = B.said || rew ? -1 : !strcmp(who, "DOMEBOT") ? (int)WH_ROBOT : !strcmp(who, "KITTENS") ? (int)WH_KITTENS : !strcmp(who, "M3@TY") ? (int)WH_MEATY : !strcmp(who, "VOID") ? (int)WH_VOID : (int)WH_SQUACHY;
    s_rowSkip = S.gone;
    castRow(t, now, sp, 0, segT, heads);
    s_rowSkip = 0;
    if (sp >= 0 && heads[sp].ok) riffSay(t, words, heads[sp], nullptr, false);
    swStrip(t, eng, now, B.loop >= 7 ? "good evening. good evening. good evening." : B.loop >= 5 ? "all quiet. please take a seat." : "all quiet. all quiet. all quiet.");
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
