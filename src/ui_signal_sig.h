// SIGNAL MODE: every commercial's own scene.
//
// The ads share three formats, and the formats share their scenes, so each
// ad gets one scene nobody else has: the infomercials' THEIRS / OURS, the
// spots' slow motion and the local ads' price board are replaced by it.
// Two lines of dialogue each, the first half and the second.
//
// Included from ui_signal.cpp, inside its anonymous namespace, after the
// commercials' furniture (props, pedestal, beam, spokespets).
#pragma once

// A line for the speaker, the first half of the scene or the second.
void sigSay(TFT_eSPI& t, uint8_t ai, const char* s, const Spk& k, int avoid);
inline const char* half(float k, const char* a, const char* b) { return k < 0.5f ? a : b; }
// The scene's caption strip along the bottom.
inline void sigFoot(TFT_eSPI& t, const char* s, uint16_t c = C_YEL) {
    bar(t, 0, H - SY(20), W, SY(20), C_INK); bar(t, 0, H - SY(20), W, 1, c);
    plainC(t, F_NEWS, W / 2, H - SY(16), s, W - 12, 12, c);
}
// A stamp across the middle, slapped on late in the scene.
inline void sigStamp(TFT_eSPI& t, const char* s, uint16_t c, float k, float at) {
    if (k < at) return;
    const float p = prog((uint32_t)(k * 1000), (uint32_t)(at * 1000), (uint32_t)(at * 1000) + 80);
    const int cap = 30 + (int)((1.0f - p) * 16);
    bigC(t, F_BLOCK, W / 2, SY(150), s, W - 20, cap, c, C_INK, C_BLACK, 3);   // low, under the speech
}
// Wi-Fi bars over a head: n of 4 lit.
inline void sigBars(TFT_eSPI& t, int cx, int by, int n, uint16_t c) {
    for (int i = 0; i < 4; i++) { const int h = SY(6) + i * SY(6), x = cx - SX(20) + i * SX(11);
        bar(t, x, by - h, SX(8), h, i < n ? c : rgb(50, 50, 70)); }
}

bool adSignature(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint8_t ai, uint32_t now, uint32_t e, uint32_t s0, uint32_t s1) {
    const float k = prog(e, s0, s1);
    const int8_t owner = ad.outfit == O_CAPTAIN ? O_TALL : O_CAPTAIN;
    const float big = AD_SC * 0.8f;
    // A hard cut in: a beat of tape snow, so the new shot never reads as the
    // last one's Squachy jumping across the screen.
    if (e < s0 + 120) { snow(t); return true; }
    switch (ai) {
    case 0: {   // TINFOIL: the field test. Bars go, thoughts go.
        drawBg(t, Settings::Background::DIGITAL, eng, now, 0, H);
        const int cx = SX(100), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::HANDS_UP);
        sigBars(t, SX(250), SY(150), 4 - (int)(k * 4.99f), C_GRN);
        plainC(t, F_NEWS, SX(250), SY(156), "5G", SX(80), 12, C_GRN);
        if (k > 0.5f) { starburst(t, SX(250), SY(186), SY(18), 10, C_RED, (float)now / 600.0f); plainC(t, F_BLOCK, SX(250), SY(181), "BLOCKED", SX(60), 8, C_WHITE); }
        sigSay(t, ai, half(k, "CAN YOU READ|MY MIND NOW?", "HACK THE PLANET.|NOT MY HEAD."), { cx, feet, big }, 0);
        sigFoot(t, "FIELD TEST: 0 BARS. 0 THOUGHTS.");
        return true; }
    case 1: {   // YZZERD: the demonstration. Nothing happens.
        drawBg(t, Settings::Background::STARFIELD, eng, now, 0, H);
        const int cx = SX(80), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::HANDS_UP);
        if (k > 0.15f) bigC(t, F_SCRIPT, SX(230), SY(126), "Xyzzy!", SX(160), 30, C_PURPLE, C_INK, C_BLACK, 2);
        if (k > 0.35f) plainC(t, F_ARCADE, SX(230), SY(176), "NOTHING HAPPENS.", SX(170), 8, C_WHITE);
        if (k > 0.75f) glint(t, SX(300), SY(140), 3 + (int)((now / 90) % 3), C_YEL);
        sigSay(t, ai, half(k, "WATCH CLOSELY.", "THE ADVANCED|COURSE HAS A|HOLLOW VOICE."), { cx, feet, big }, 0);
        sigFoot(t, "RESULTS MAY TAKE 300 POINTS.", C_PURPLE);
        return true; }
    case 2: {   // SHAMBLER: the floss. Something comes loose.
        drawBg(t, Settings::Background::FIRE, eng, now, 0, H);
        const int tx = SX(210), ty = SY(40), tw = SX(110), th = SY(110);
        t.fillRect(tx - tw / 2 - SX(10), ty + th - SY(6), tw + SX(20), SY(22), rgb(230, 110, 140));   // the gum
        t.fillRoundRect(tx - tw / 2, ty, tw, th, SY(20), rgb(245, 245, 230));
        bar(t, tx - tw / 2 + SX(10), ty + SY(10), SX(8), SY(30), C_WHITE);   // the shine
        t.fillRoundRect(tx - tw / 2 + SX(6), ty + th - SY(20), tw / 2 - SX(10), SY(48), SY(10), rgb(245, 245, 230));
        t.fillRoundRect(tx + SX(4), ty + th - SY(20), tw / 2 - SX(10), SY(48), SY(10), rgb(245, 245, 230));
        t.drawRoundRect(tx - tw / 2, ty, tw, th, SY(20), C_INK);
        const int saw = (int)(sinf(now / 90.0f) * SX(16));
        t.drawLine(tx - tw / 2 - SX(20) + saw, ty + SY(20), tx + tw / 2 + SX(20) + saw, ty + SY(30), C_CYAN);
        t.drawLine(tx - tw / 2 - SX(20) + saw, ty + SY(21), tx + tw / 2 + SX(20) + saw, ty + SY(31), C_CYAN);
        if (k > 0.55f) { const float f = prog((uint32_t)(k * 1000), 550, 1000); t.fillCircle(tx + (int)(f * SX(120)), ty + SY(25) - (int)(sinf(f * 3.1f) * SY(50)), SY(9), rgb(255, 140, 170)); }
        const int cx = SX(60), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, AD_SC * 0.7f, true, VP::LOOK_AROUND);
        sigSay(t, ai, half(k, "SAY|BRAAAINS.", "NOW SAY AAAH.|GOOD."), { cx, feet, AD_SC * 0.7f }, 0);
        sigFoot(t, "4 OUT OF 5 SHAMBLERS AGREE.", C_GRN);
        return true; }
    case 3: {   // MOONBASE: the tour, floating.
        drawBg(t, Settings::Background::STARFIELD, eng, now, 0, H);
        t.fillCircle(SX(250), H + SY(60), SY(150), rgb(170, 170, 185));
        for (int i = 0; i < 5; i++) t.fillCircle(SX(180 + i * 30), H - SY(40) + (i & 1) * SY(14), SY(8 + (i % 3) * 3), rgb(130, 130, 150));
        const int cx = SX(110), feet = SY(170) - (int)(sinf(now / 700.0f) * SY(24)) - (int)(k * SY(20));
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::CHEER);
        plainC(t, F_ARCADE, SX(260), SY(30), "G: 0.16", SX(110), 8, C_CYAN);
        plainC(t, F_ARCADE, SX(260), SY(46), "AIR: TBD", SX(110), 8, C_RED);
        sigSay(t, ai, half(k, "THE VIEW?|INCREDIBLE.", "THE AIR? LET'S|CIRCLE BACK|ON THE AIR."), { cx, feet, big }, 0);
        sigFoot(t, "NO NETS. NO GRAVITY. NO REFUNDS.", C_CYAN);
        return true; }
    case 4: {   // TALL BRO: the ladder keeps going.
        drawBg(t, Settings::Background::SPECTRUM, eng, now, 0, H);
        const int lx = SX(220), top = (int)(SY(200) - k * SY(320));
        for (int s = 0; s < 2; s++) bar(t, lx - SX(26) + s * SX(46), top, SX(6), H - top, rgb(200, 150, 70));
        for (int y = H - SY(16); y > top; y -= SY(22)) bar(t, lx - SX(26), y, SX(52), SY(5), rgb(170, 120, 50));
        const int cy = SY(200) - (int)(k * SY(260));
        squachy(t, wear(ad.outfit), lx, cy, now, AD_SC * 0.6f, true, VP::HANDS_UP);
        const int hx = SX(70), feet = H - SY(24);
        squachy(t, wear(O_PLAIN), hx, feet, now, AD_SC * 0.7f, true, VP::POINT);
        sigSay(t, ai, half(k, "I'VE GOT|THE LADDER.", "HOW'S THE|WIFI UP THERE?"), { hx, feet, AD_SC * 0.7f }, 0);
        sigStamp(t, "NOT FINE.", C_RED, k, 0.8f);
        sigFoot(t, "THE TOP SHELF IS A LIFESTYLE.");
        return true; }
    case 5: {   // GLITTER: an intruder, sparkled.
        drawBg(t, Settings::Background::SYNTHWAVE, eng, now, 0, H);
        const int ix = SX(320) - (int)(prog((uint32_t)(k * 1000), 0, 500) * SX(90)), feet = H - SY(24);
        squachy(t, wear(O_SHADOW), ix, feet, now, AD_SC * 0.7f, false, VP::LOOK_AROUND);
        if (k > 0.5f) for (int i = 0; i < 90; i++) {
            const uint32_t h = hash32(i * 977 + now / 120);
            const int px = ix - SX(50) + (int)(h % (uint32_t)SX(100)), py = feet - SY(160) + (int)((h >> 8) % (uint32_t)SY(160));
            const uint16_t c = (h >> 20) % 4 == 0 ? C_PINK : (h >> 20) % 4 == 1 ? C_CYAN : (h >> 20) % 4 == 2 ? C_YEL : C_WHITE;
            t.fillRect(px, py, 2 + TS, 2 + TS, c);
        }
        const int cx = SX(70);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::CHEER);
        sigSay(t, ai, half(k, "FREEZE,|INTRUDER.", "YOU'LL BE SHINY|TIL DEFCON."), { cx, feet, big }, 0);
        sigFoot(t, "INTRUDER STATUS: SPARKLED.", C_PINK);
        return true; }
    case 6: {   // HOWLING: on key, eventually.
        drawBg(t, Settings::Background::FIREFLIES, eng, now, 0, H);
        t.fillCircle(SX(250), SY(64), SY(40), rgb(250, 245, 210));
        const int cx = SX(110), feet = H - SY(34);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::CHEER);
        for (int r = 0; r < 3; r++) { const int rr = SY(10) + (int)(((now / 20) + r * 30) % 90) * SY(1); t.drawCircle(cx + SX(40), feet - SY(130), rr, mix565(C_WHITE, C_INK, rr / (float)SY(100))); }
        const int mx = SX(200), my = H - SY(30), mw = SX(110);
        bar(t, mx, my, mw, SY(8), C_INK); bar(t, mx + mw / 2 - 1, my - SY(3), 2, SY(14), C_GRN);
        const int nx = mx + (int)((0.1f + k * 0.4f + sinf(now / 80.0f) * 0.04f) * mw);
        bar(t, nx - 2, my - SY(5), 4, SY(18), C_RED);
        plainC(t, F_NEWS, mx + mw / 2, my - SY(20), k < 0.8f ? "FLAT" : "ON KEY", mw, 10, k < 0.8f ? C_RED : C_GRN);
        sigSay(t, ai, half(k, "AWOO?", "AWOOOOO!|NAILED IT."), { cx, feet, big }, 0);
        return true; }
    case 7: {   // MOTH HOOD: leave the light on. He comes.
        drawBg(t, Settings::Background::FIREFLIES, eng, now, 0, H);
        const int lx = SX(220);
        bar(t, lx - SX(3), SY(90), SX(6), H - SY(90), rgb(60, 60, 70));
        adProp(t, ai, lx, SY(96), SY(56), now);
        for (int i = 0; i < 6; i++) { const float a = now / 300.0f + i; t.fillRect(lx + (int)(cosf(a) * SX(30 + i * 3)), SY(66) + (int)(sinf(a * 1.3f) * SY(20)), 3, 2, C_WHITE); }
        if (k > 0.45f) {
            const int my = SY(40) + (int)(fminf(1.0f, (k - 0.45f) * 4) * SY(60));
            Pet::drawCameo(t, (uint8_t)Squachy::PetId::MOTHMAN, SX(285), my + SY(50), (int)(2 * K + 0.5f), now, false, !petEarned((uint8_t)Squachy::PetId::MOTHMAN));
        }
        const int cx = SX(80), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::LOOK_AROUND);
        sigSay(t, ai, half(k, "LEAVE THE|LIGHT ON.", "HE ALWAYS|SHOWS UP."), { cx, feet, big }, 0);
        return true; }
    case 8: {   // BLUE BLUR: the radar gun.
        drawBg(t, Settings::Background::SYNTHWAVE, eng, now, 0, H);
        const uint32_t pass = (now / 700) % 2; const float f = (now % 700) / 700.0f;
        squachy(t, wear(ad.outfit), pass ? W + SX(60) - (int)(f * (W + SX(120))) : -SX(60) + (int)(f * (W + SX(120))), H - SY(26), now, AD_SC * 0.6f, false, VP::DANCE);
        speed(t, now, 12, SY(70), SY(200), C_CYAN);
        char mph[16]; snprintf(mph, sizeof mph, "%d MPH", (int)(k * 9999));
        bar(t, SX(60), SY(16), W - SX(120), SY(44), C_INK); t.drawRect(SX(60), SY(16), W - SX(120), SY(44), C_RED);
        plainC(t, F_ARCADE, W / 2, SY(28), mph, W - SX(140), 16, C_RED);
        sigFoot(t, half(k, "CLOSED COURSE.", "PROFESSIONAL BLUR. DO NOT ATTEMPT."), C_CYAN);
        return true; }
    case 9: {   // STRIPES: the spray. Bars fall across the room.
        drawBg(t, Settings::Background::TERMINAL, eng, now, 0, H);
        adProp(t, ai, SX(220), SY(170), SY(110), now);
        for (int i = 0; i < 26; i++) { const uint32_t h = hash32(i * 131 + now / 160); t.fillCircle(SX(190) - (int)(h % (uint32_t)SX(80)), SY(70) + (int)((h >> 9) % (uint32_t)SY(40)), 2 + (int)((h >> 17) % 3), rgb(200, 210, 230)); }
        const int cx = SX(80), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::SAD);
        if (k > 0.55f) { const int off = (int)(prog((uint32_t)(k * 1000), 550, 800) * SX(40)); for (int x = -SX(40) + off; x < W; x += SX(40)) for (int y = 0; y < H - SY(20); y += 2) t.drawFastHLine(x, y, SX(8), C_BLACK); }
        sigSay(t, ai, half(k, "NOTES OF|CONCRETE.", "SMELLS LIKE|LAUNDRY DAY."), { cx, feet, big }, 0);
        sigFoot(t, "WEAR IT ON PICTURE DAY.");
        return true; }
    case 10: {  // VOID: the blink.
        if (k > 0.55f && k < 0.75f) { t.fillRect(0, 0, W, H, C_BLACK); bigC(t, F_CREEP, W / 2, H / 2 - SY(20), "IT BLINKED BACK.", W - 20, 24, C_PURPLE, C_INK, C_BLACK, 2); return true; }
        drawBg(t, Settings::Background::STARFIELD, eng, now, 0, H);
        const int ex = SX(210), ey = SY(90), rx = SX(90), ry = SY(46);
        const float lid = k < 0.45f ? 0 : fminf(1.0f, (k - 0.45f) * 10);
        t.fillEllipse(ex, ey, rx, ry, rgb(235, 235, 245));
        t.fillCircle(ex + (int)(sinf(now / 900.0f) * SX(20)), ey, SY(30), rgb(110, 40, 200)); t.fillCircle(ex + (int)(sinf(now / 900.0f) * SX(20)), ey, SY(14), C_BLACK);
        if (lid > 0) t.fillRect(ex - rx, ey - ry, 2 * rx, (int)(2 * ry * lid), rgb(40, 20, 70));
        t.drawEllipse(ex, ey, rx, ry, C_INK);
        const int cx = SX(60), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, AD_SC * 0.7f, true, VP::NONE);
        sigSay(t, ai, half(k, "DON'T|BLINK.", "...I BLINKED."), { cx, feet, AD_SC * 0.7f }, 0);
        return true; }
    case 11: {  // NO SPOON: the choice.
        if (k > 0.5f) drawBg(t, Settings::Background::DIGITAL, eng, now, 0, H); else ribs(t, 0, H, PAL_RED, now);
        const int px = SX(220), py = SY(120);
        t.fillRoundRect(px - SX(70), py, SX(140), SY(16), 4, rgb(190, 190, 205));
        t.fillEllipse(px - SX(30), py - SY(8), SX(16), SY(9), C_RED); t.fillEllipse(px + SX(30), py - SY(8), SX(16), SY(9), rgb(40, 110, 255));
        if (k > 0.5f) { t.drawEllipse(px - SX(30), py - SY(8), SX(20), SY(13), C_YEL); }
        const int cx = SX(70), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::POINT);
        sigSay(t, ai, half(k, "RED OR BLUE?|NO PRESSURE.", "BOTH ARE GUMMY.|IT'S A SCAM.|A TASTY SCAM."), { cx, feet, big }, 0);
        sigFoot(t, "THE SPOON IS SOLD SEPARATELY.", C_GRN);
        return true; }
    case 12: {  // RED WINGS: the test flight. Three inches.
        drawBg(t, Settings::Background::FIRE, eng, now, 0, H);
        const float hop = k < 0.6f ? sinf(fminf(1.0f, k / 0.6f) * 3.14159f) : 0;
        const int by = SY(180) - (int)(hop * SY(14));
        adProp(t, ai, SX(220), by, SY(80), now);
        for (int s = -1; s <= 1; s += 2) t.fillTriangle(SX(220) + s * SX(22), by - SY(50), SX(220) + s * SX(46), by - SY(64) - (int)(sinf(now / 40.0f) * SY(6)), SX(220) + s * SX(30), by - SY(40), C_WHITE);
        if (k > 0.6f && k < 0.75f) { starburst(t, SX(220), SY(184), SY(24), 10, C_YEL, 0); plainC(t, F_BLOCK, SX(220), SY(178), "BONK", SX(50), 10, C_RED); }
        char alt[20]; snprintf(alt, sizeof alt, "ALT: %.1f IN", hop * 3.0f); plainC(t, F_ARCADE, SX(220), SY(24), alt, SX(160), 8, C_YEL);
        const int cx = SX(70), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::CHEER);
        sigSay(t, ai, half(k, "TEST FLIGHT|NUMBER ONE.", "WE CALL THAT|A SUCCESS."), { cx, feet, big }, 0);
        return true; }
    case 13: {  // CHROMEWING: the burnout. No brakes, on purpose.
        drawBg(t, Settings::Background::SYNTHWAVE, eng, now, 0, H);
        const int ry = SY(170);
        for (int i = 0; i < 40; i++) { const uint32_t h = hash32(i * 53 + now / 50); t.fillCircle(SX(30) + (int)(h % (uint32_t)SX(160)), ry - (int)((h >> 9) % (uint32_t)SY(30)), 2 + (int)((h >> 18) % 4), (h >> 22) & 1 ? C_ORANGE : C_YEL); }
        for (int d = 0; d < 3; d++) t.drawFastHLine(SX(10), ry + SY(10) + d * 3, SX(200), C_BLACK);
        const int cx = SX(240), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::CHEER);
        sigSay(t, ai, half(k, "THE ROAD|IS OPTIONAL.", "SO ARE THE|BRAKES."), { cx, feet, big }, 0);
        sigStamp(t, "NO BRAKES.", C_ORANGE, k, 0.75f);
        return true; }
    case 14: {  // SCOUTER: over nine thousand, and then some.
        drawBg(t, Settings::Background::TERMINAL, eng, now, 0, H);
        const int v = k < 0.7f ? (int)(powf(k / 0.7f, 3) * 9001) : 9001;
        char rd[16]; snprintf(rd, sizeof rd, "%d", v);
        bar(t, SX(150), SY(30), SX(160), SY(50), rgb(10, 40, 10)); t.drawRect(SX(150), SY(30), SX(160), SY(50), C_GRN);
        plainC(t, F_ARCADE, SX(230), SY(46), rd, SX(150), 16, C_GRN);
        if (k > 0.75f) { starburst(t, SX(230), SY(55), SY(60) + (int)(sinf(now / 60.0f) * SY(6)), 14, C_YEL, (float)now / 300.0f); bigC(t, F_SHOUT, SX(230), SY(42), "KA-BOOM", SX(120), 20, C_RED, C_INK, C_BLACK, 2); }
        const int cx = SX(80), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, k > 0.7f ? VP::GRR : VP::NONE);
        sigSay(t, ai, half(k, "READING|THE ROOM...", "IT'S OVER-"), { cx, feet, big }, 0);
        return true; }
    // ---- the local ads: the owner again, and the lot's own stunt ----
    case 15: {  // SHARK: the fin test.
        drawBg(t, Settings::Background::AQUARIUM, eng, now, 0, H);
        const int wy = SY(150);
        for (int x = 0; x < W; x += 4) t.drawFastVLine(x, wy + (int)(sinf(x * 0.05f + now / 200.0f) * 3), 2, C_WHITE);
        const int fx = W + SX(30) - (int)(k * (W + SX(80)));
        t.fillTriangle(fx, wy, fx + SX(30), wy, fx + SX(22), wy - SY(34), rgb(90, 100, 120));
        if (fabsf((float)(fx - SX(220))) < SX(50)) { starburst(t, SX(250), SY(70), SY(40), 10, C_GRN, 0); plainC(t, F_BLOCK, SX(250), SY(64), "COVERED", SX(52), 8, C_INK); }
        const int cx = SX(70), feet = H - SY(24);
        squachy(t, wear(owner), cx, feet, now, big, true, VP::POINT);
        sigSay(t, ai, half(k, "SEE THAT FIN?", "COVERED.|THE OTHER FIN?|ALSO COVERED."), { cx, feet, big }, 0);
        return true; }
    case 16: {  // BRO BROS: the leak, and what is in it.
        drawBg(t, Settings::Background::SPECTRUM, eng, now, 0, H);
        const int px = SX(250), py = SY(150);
        bar(t, px - SX(20), py, SX(40), H - py, rgb(30, 160, 60)); bar(t, px - SX(26), py, SX(52), SY(14), rgb(40, 190, 80));
        for (int i = 0; i < 16; i++) { const float a = (now / 15 + i * 37) % 100 / 100.0f; t.fillCircle(px - (int)(a * SX(90)), py - (int)(sinf(a * 3.1f) * SY(70)), 2 + TS, C_CYAN); }
        if (k > 0.5f) { const float f = prog((uint32_t)(k * 1000), 500, 900); const int sx = px - (int)(f * SX(160)); t.fillCircle(sx, py - SY(30), SY(12), rgb(30, 160, 60)); t.drawCircle(sx, py - SY(30), SY(12), C_WHITE); }
        const int cx = SX(70), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::POINT);
        sigSay(t, ai, half(k, "IT'S A LEAK.", "IT'S A|TURTLE LEAK.|WORST KIND."), { cx, feet, big }, 0);
        return true; }
    case 17: {  // CAPTAIN'S CRUISES: the clock on the tour.
        drawBg(t, Settings::Background::AQUARIUM, eng, now, 0, H);
        const int wy = SY(140), bx = SX(220), by = wy + (int)(sinf(now / 300.0f) * SY(5));
        t.fillRect(0, wy, W, H - wy, rgb(20, 60, 140));
        t.fillTriangle(bx - SX(40), by, bx + SX(40), by, bx + SX(30), by + SY(16), C_WHITE);
        t.fillRect(bx - 1, by - SY(40), 3, SY(40), rgb(120, 80, 40)); t.fillTriangle(bx + 2, by - SY(40), bx + 2, by - SY(6), bx + SX(30), by - SY(10), C_WHITE);
        t.fillEllipse(SX(230), SY(24), SX(60), SY(18), rgb(70, 70, 90));
        if ((now / 400) % 5 == 0) t.drawLine(SX(230), SY(40), SX(220), SY(80), C_YEL);
        const char* clk = k < 0.33f ? "HOUR 3" : k < 0.66f ? "DAY 300" : "YEAR 3";
        bar(t, SX(140), SY(52), SX(80), SY(22), C_INK); plainC(t, F_ARCADE, SX(180), SY(58), clk, SX(76), 8, C_RED);
        const int cx = SX(60), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, AD_SC * 0.7f, true, VP::POINT);
        sigSay(t, ai, half(k, "THREE HOURS.|TOPS.", "BRING A RADIO.|AND A LAWYER."), { cx, feet, AD_SC * 0.7f }, 0);
        return true; }
    case 18: {  // TANOOKI: the delivery, set in stone.
        drawBg(t, Settings::Background::SNOWFALL, eng, now, 0, H);
        const int px = SX(230), py = SY(190);
        bar(t, px - SX(50), py, SX(100), SY(8), rgb(120, 100, 80));
        adProp(t, ai, px, py, SY(70), now, nullptr, k > 0.5f ? rgb(130, 130, 135) : 0, k > 0.5f ? rgb(170, 170, 175) : 0);
        const int cx = SX(70), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, k > 0.5f ? VP::SAD : VP::CHEER);
        sigSay(t, ai, half(k, "IT'S HERE!", "IT'S...|GRANITE."), { cx, feet, big }, 0);
        sigFoot(t, "DELIVERED. (AS A STATUE.)");
        return true; }
    case 19: {  // PARKA: forty percent off the temperature.
        drawBg(t, Settings::Background::SNOWFALL, eng, now, 0, H);
        const int tx = SX(240), t0 = SY(30), t1 = SY(170);
        t.fillRoundRect(tx - SX(10), t0, SX(20), t1 - t0, SX(10), C_WHITE); t.fillCircle(tx, t1, SX(18), C_RED);
        const int lvl = t0 + SY(10) + (int)(k * (t1 - t0 - SY(20)));
        bar(t, tx - SX(5), lvl, SX(10), t1 - lvl, C_RED);
        char deg[12]; snprintf(deg, sizeof deg, "%d DEG", 40 - (int)(k * 80)); plainC(t, F_ARCADE, tx, SY(200), deg, SX(110), 8, C_CYAN);
        const int cx = SX(80), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::POINT);
        sigSay(t, ai, half(k, "40% OFF|THE PRICE.", "AND THE|TEMPERATURE."), { cx, feet, big }, 0);
        return true; }
    case 20: {  // FREELANCE POLICE: the evidence, eaten.
        drawBg(t, Settings::Background::SPECTRUM, eng, now, 0, H);
        const int bx = SX(240), by = SY(110), bw = SX(90), bh = SY(96);
        t.fillRect(bx - bw / 2, by, bw, bh, rgb(230, 230, 210)); t.drawRect(bx - bw / 2, by, bw, bh, C_INK);
        bar(t, bx - bw / 2, by, bw, SY(18), C_RED); plainC(t, F_NEWS, bx, by + SY(3), "EVIDENCE", bw - 4, 11, C_WHITE);
        const int bites = (int)(k * 6);
        for (int i = 0; i < bites; i++) t.fillCircle(bx + bw / 2 - SX(4), by + SY(30) + i * SY(12), SY(10), rgb(30, 30, 60));
        const int cx = SX(80), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, big, true, VP::LAUGH);
        sigSay(t, ai, half(k, "WHERE'S THE|EVIDENCE?", "WE ATE IT.|CASE CLOSED."), { cx, feet, big }, 0);
        return true; }
    case 21: {  // TENTACLE: the porch, then the world.
        drawBg(t, Settings::Background::AQUARIUM, eng, now, 0, H);
        bar(t, SX(140), SY(60), SX(50), SY(120), rgb(90, 60, 40)); t.fillCircle(SX(180), SY(124), SY(3), C_YEL);
        const int gx = SX(282), gy = SY(160);
        t.fillCircle(gx, gy, SY(26), rgb(40, 110, 220)); t.fillCircle(gx - SX(8), gy - SY(6), SY(10), rgb(60, 180, 80));
        const int n = 3 + (int)(k * 12);
        for (int i = 0; i < n; i++) { const float f = i / 15.0f; t.fillCircle(SX(165) + (int)(f * (gx - SX(165))), SY(196) - (int)(sinf(f * 3.1f) * SY(40)) + (int)(sinf(now / 200.0f + i) * 2), SY(8) - i / 3, rgb(150, 70, 200)); }
        const int cx = SX(60), feet = H - SY(24);
        squachy(t, wear(ad.outfit), cx, feet, now, AD_SC * 0.7f, true, VP::HANDS_UP);
        sigSay(t, ai, half(k, "PORCH:|SAFE.", "WORLD:|NOT SO MUCH."), { cx, feet, AD_SC * 0.7f }, 0);
        return true; }
    case 22: {  // ROCK BOTTOM DIAMONDS: pull back. It's on a TV, and someone at home is watching.
        // The room: pink wallpaper, a dresser, the TV on it.
        t.fillRect(0, 0, W, H, rgb(120, 24, 60));
        for (int y = 0; y < H; y += SY(30)) for (int x = (y / SY(30)) % 2 ? SX(15) : 0; x < W; x += SX(30)) {
            const int hx = x + SX(8), hy = y + SY(10), r = SX(4);
            t.fillCircle(hx - r, hy, r, rgb(150, 34, 78)); t.fillCircle(hx + r, hy, r, rgb(150, 34, 78));
            t.fillTriangle(hx - 2 * r, hy + 1, hx + 2 * r, hy + 1, hx, hy + 3 * r, rgb(150, 34, 78));
        }
        const int dx = SX(30), dw = SX(170), dy = SY(170);
        t.fillRect(dx, dy, dw, H - dy, rgb(110, 60, 30)); t.fillRect(dx - SX(4), dy, dw + SX(8), SY(6), rgb(150, 90, 45));
        for (int r = 0; r < 2; r++) { t.drawRect(dx + SX(10), dy + SY(14) + r * SY(26), dw - SX(20), SY(22), rgb(70, 36, 16)); t.fillCircle(dx + dw / 2, dy + SY(25) + r * SY(26), SY(2), C_GOLD); }
        // The set: a fat CRT, a dial and a knob.
        const int tx = SX(26), ty = SY(40), tw = SX(176), th = SY(132), sx = tx + SX(10), sy = ty + SY(10), sw = SX(128), sh = SY(112);
        t.fillRoundRect(tx, ty, tw, th, SY(10), rgb(40, 40, 46)); t.drawRoundRect(tx, ty, tw, th, SY(10), rgb(90, 90, 100));
        t.fillCircle(tx + tw - SX(18), ty + SY(40), SX(10), rgb(70, 70, 78)); t.drawLine(tx + tw - SX(18), ty + SY(40), tx + tw - SX(12), ty + SY(32), C_WHITE);
        t.fillCircle(tx + tw - SX(18), ty + SY(80), SX(7), rgb(70, 70, 78));
        // On the screen: the shopping channel. A split orange and black, a heart, him, a stone each side, the number.
        if (clipOn(t, sx, sy, sw, sh)) {
            t.fillRect(sx, sy, sw / 2, sh, rgb(240, 130, 30)); t.fillRect(sx + sw / 2, sy, sw - sw / 2, sh, rgb(16, 16, 20));
            const int hx = sx + sw / 2, hy = sy + SY(30), r = SX(18);
            t.fillCircle(hx - r * 7 / 10, hy, r, rgb(255, 90, 150)); t.fillCircle(hx + r * 7 / 10, hy, r, rgb(255, 90, 150));
            t.fillTriangle(hx - r * 17 / 10, hy + SY(4), hx + r * 17 / 10, hy + SY(4), hx, hy + r * 2, rgb(255, 90, 150));
            squachy(t, wear(ad.outfit), sx + sw / 2, sy + sh + SY(10), now, AD_SC * 0.55f, true, VP::POINT);
            adProp(t, ai, sx + SX(18), sy + SY(62), SY(30), now); adProp(t, ai, sx + sw - SX(18), sy + SY(62), SY(30), now + 333);
            bar(t, sx, sy + sh - SY(16), sw, SY(16), rgb(40, 80, 200)); bar(t, sx, sy + sh - SY(16), sw, 1, C_WHITE);
            plainC(t, F_ARCADE, sx + sw / 2, sy + sh - SY(12), ad.phone, sw - 6, 8, C_WHITE);
            for (int y = sy; y < sy + sh; y += 3) t.drawFastHLine(sx, y, sw, rgb(10, 10, 14));   // the CRT's lines
            clipOff(t);
        }
        // The price, from the set, and the viewer on the edge of the bed.
        // What the set says runs as a caption across the top of the room.
        bar(t, 0, 0, W, SY(38), C_BLACK);
        textBlock(t, F_ARCADE, W / 2, SY(5), half(k, "THIS GORGEOUS NINE-THOUSAND CARAT ROCK COULD BE YOURS TONIGHT...", "...AT A ROCK BOTTOM TWO MILLION DOLLARS. PLUS SHIPPING."), W - SX(12), TS > 1 ? 11 : 8, rgb(235, 220, 150), 3);
        t.fillRoundRect(SX(214), SY(190), SX(110), SY(60), SY(8), rgb(90, 140, 220)); t.fillRect(SX(214), SY(190), SX(110), SY(8), rgb(230, 230, 250));
        const int vx = SX(262), feet = H - SY(24);
        squachy(t, wear(O_PLAIN), vx, feet, now, AD_SC * 0.62f, true, k < 0.5f ? VP::LOOK_AROUND : VP::SAD);
        if (k > 0.25f) sigSay(t, ai, half(k, "I NEED|THAT.", "I HAVE|ELEVEN DOLLARS."), { vx, feet, AD_SC * 0.62f }, 0);
        return true; }
    default: return false;
    }
}
