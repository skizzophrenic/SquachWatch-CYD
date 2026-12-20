// SquachWatch-CYD - NEWSROOM: the Max Headroom interruption.
//
// The boot intro's signal hack, drawn with the show's own characters: static,
// the WE INTERRUPT card, then one of them up close on spinning wireframe,
// stuttering, a punch-in, and static back to the show. arg picks who.
#pragma once
// Kittens up close: kittensFront() is in ui_signal_kittens.h

// HEADROOM_MS lives in ui_signal.cpp, by the [sw] lengths

struct HeadroomCast { const char* name; uint16_t c; const char* line; };
const HeadroomCast HEADROOM[] = {
    { "VOID",    C_PURPLE, "I s-s-see the void. It s-s-sees your Wi-Fi." },
    { "M3@TY",   C_PINK,   "Th-th-this channel is m-m-meatball now." },
    { "T0@$TY",  C_YEL,    "B-b-breaking bread. B-b-breaking news." },
    { "KITTENS", C_CYAN,   "Passwords in a file called PASSWORDS? Kid. C'mon. C-c-c'MON." },
};
constexpr uint8_t HEADROOM_N = sizeof HEADROOM / sizeof HEADROOM[0];

// The wireframe behind him: a spinning fan of lines and a box rushing outward.
void headroomGrid(TFT_eSPI& t, uint32_t now) {
    t.fillRect(0, 0, W, H, rgb(6, 4, 18));
    const int cx = W / 2, cy = H * 2 / 5;
    const uint16_t C[3] = { rgb(0, 200, 220), rgb(230, 40, 160), rgb(230, 200, 0) };
    const float a0 = now * 0.0007f;
    for (int i = 0; i < 12; i++) {
        const float a = a0 + i * 0.5236f;
        t.drawLine(cx, cy, cx + (int)(cosf(a) * W), cy + (int)(sinf(a) * W), C[i % 3]);
    }
    for (int r = 0; r < 4; r++) {   // boxes, growing out of the middle
        const float f = fmodf(now * 0.0006f + r * 0.25f, 1.0f), s = f * f;
        const int hw = (int)(s * W * 0.7f), hh = (int)(s * H * 0.7f);
        if (hw > 2) t.drawRect(cx - hw, cy - hh, 2 * hw, 2 * hh, C[r % 3]);
    }
}

void segHeadroom(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t arg) {
    static_assert(HEADROOM_N == HR_PAINTED, "the painted Squachy comes after the drawn cast");
    if (arg >= HEADROOM_N) { snow(t); return; }   // the painted Squachy: main.cpp has the screen (this only shows if he could not start)
    const HeadroomCast& hc = HEADROOM[arg % HEADROOM_N];
    if (segT < 350 || segT >= 3450) { snow(t); return; }
    if (segT < 950) {   // the card that cuts in
        t.fillRect(0, 0, W, H, C_INK);
        const int by = H / 2 - SY(36), bh = SY(72);
        bar(t, 0, by, W, bh, C_RED);
        bar(t, 0, by + 3, W, 2, rgb(255, 140, 140)); bar(t, 0, by + bh - 5, W, 2, rgb(120, 0, 0));
        const int c1 = bigC(t, F_SHOUT, W / 2, by + SY(10), "WE INTERRUPT", W - 16, 30, C_WHITE, C_INK, rgb(110, 0, 0), 2);
        bigC(t, F_NEWS, W / 2, by + SY(10) + c1 + SY(6), "THIS PROGRAM", W - 24, 20, C_YEL, C_INK, rgb(110, 0, 0), 1);
        if ((segT / 90) % 3 == 0) tear(t);
        return;
    }
    // Up close. The stutter: every so often the picture sticks for a beat and jumps.
    const uint32_t e = segT - 950;
    const bool stuck = (e % 470) < 130;
    const uint32_t tt = stuck ? now - (e % 470) : now;
    const int jx = stuck ? (int)(((hash32(e / 470) % 3) - 1) * SX(8)) : 0;
    headroomGrid(t, tt);
    const float punch = e < 1450 ? 0.0f : e < 1600 ? (e - 1450) / 150.0f : 1.0f;   // the punch-in
    const int cx = W / 2 + jx;
    const bool talking = !stuck && (e / 160) % 2;
    if (arg % HEADROOM_N == 0) {
        const float sc = 2.6f + punch * 0.9f;
        squachy(t, wear(O_VOID), cx, H + SY(30) + (int)(punch * SY(60)), tt, sc, talking, VP::NONE);
    } else if (arg % HEADROOM_N == 3) {
        // yelling at you, her mouth on the words as they type out (32 ms a letter); a stuck frame holds it
        const int32_t ms = (int32_t)(stuck ? e - (e % 470) : e) - 250;
        kittensTalking(t, cx, H + SY(4) + (int)(punch * SY(12)), (2.0f + punch * 0.5f) * K, hc.line, ms, 32, now);
    } else {
        const int k = (int)((5 + punch * 2) * K + 0.5f);
        pet(t, arg % HEADROOM_N == 1 ? Squachy::PetId::MEATY : Squachy::PetId::TOASTER, cx, H - SY(62) + (int)(punch * SY(30)), tt, talking, k);
    }
    // scanlines, the odd tear, and the line, typed out a little at a time
    for (int y = 0; y < H; y += 3) t.drawFastHLine(0, y, W, rgb(0, 0, 0));
    if (stuck) tear(t);
    // typed out in step with the talking: a beat a letter, a breath at punctuation
    char b[80]; const size_t n = strlen(hc.line), shown = kitShown(hc.line, (int32_t)e - 250, 32);
    snprintf(b, sizeof b, "%.*s", (int)(shown < n ? shown : n), hc.line);
    // VOID's eye and Kittens' mouth and hand sit low: their lines go up top
    const uint8_t who = arg % HEADROOM_N;
    if (b[0]) captionWide(t, hc.name, hc.c, b, (who == 0 || who == 3) ? SY(24) : H - SY(54));
}
