// THE WIRE: tonight's anchor reads one real headline (news_feed.h) off the
// teletype, then says what they think -- about the KIND of news, never the
// story itself, so a joke can never land on somebody's bad day. The site
// already drops anything violent, tragic or political (tools/news-feed).
// Included by ui_signal.cpp after the staff segments it borrows from.
#pragma once

uint8_t s_wireI = 0;   // which headline, taking turns loop to loop

const char* const WIRE_INTRO[] = {
    "THIS JUST IN. FROM THE REAL INTERNET.",
    "OFF THE WIRE. NOT MADE UP. FOR ONCE.",
    "A REAL HEADLINE. I CHECKED. MOSTLY.",
    "THE TELETYPE WOKE UP. HERE'S WHAT IT SAID.",
};
// What the anchor makes of it, by kind.
const char* const WIRE_SEC[] = {
    "PATCH YOUR STUFF. I'LL WAIT.",
    "IF IT HAS A WEB PAGE, IT HAS A PATCH.",
    "UPDATE TONIGHT. NOT 'LATER'. TONIGHT.",
    "THE INTERNET IS HELD TOGETHER WITH TAPE.",
};
const char* const WIRE_PRIV[] = {
    "SEE? THIS IS WHY I CARRY ME.",
    "SOMEBODY'S COUNTING. NOW YOU ARE TOO.",
    "READ THE FINE PRINT. THEN READ IT AGAIN.",
    "GOOD NEWS FOR PEOPLE WHO LIKE CURTAINS.",
};
const char* const WIRE_TECH[] = {
    "THE NERDS ARE AT IT AGAIN.",
    "I READ THE COMMENTS. DON'T READ THE COMMENTS.",
    "SOMEWHERE, A SIDE PROJECT JUST GOT WORSE.",
    "IT'S ON THE FRONT PAGE. SO IT'S ALREADY OLD.",
};
const char* const WIRE_TOOL[] = {
    "NEW VERSION! READ THE CHANGELOG. YOU WON'T.",
    "FRESH RELEASE. MIND THE BREAKING CHANGES.",
    "UPDATE IT BEFORE IT UPDATES YOU.",
    "THE VERSION NUMBER WENT UP. THAT'S PROGRESS.",
};
const char* const WIRE_AFTER[] = {
    "BACK TO THE MADE-UP NEWS. IT'S SAFER.",
    "THAT'S THE REAL WORLD. WE DON'T GO THERE OFTEN.",
    "FULL STORY AT THE SOURCE. WE JUST READ CAPS.",
};

constexpr uint16_t WIRE_MS = 14000;

// The headline in lines laid out as textBlock would for the whole of it, so
// the letters typing in never re-wrap. Draws the first `shown` letters, or
// only measures when `t` is null. Returns the height.
int wireText(TFT_eSPI* t, int cx, int y, const char* s, int maxW, int px, uint16_t c, int maxN, size_t shown) {
    const uint8_t code = sf(F_NEWS, px);
    char b[96]; const char* ln[4];
    snprintf(b, sizeof b, "%s", s);
    int n = wrapPx(b, code, maxW, ln, maxN), best = maxW;
    if (n > 1) for (int w = maxW - 6; w >= maxW * 55 / 100; w -= 6) {
        char p2[96]; snprintf(p2, sizeof p2, "%s", s); const char* q[5];
        if (wrapPx(p2, code, w, q, maxN + 1) != n) break;   // see textBlock
        best = w;
    }
    snprintf(b, sizeof b, "%s", s);
    n = wrapPx(b, code, best, ln, maxN);
    const int lh = sfLine(code);
    if (t) {
        size_t left = shown;
        for (int i = 0; i < n && left; i++) {
            const size_t L = strlen(ln[i]), k = left < L ? left : L;
            char part[96]; memcpy(part, ln[i], k); part[k] = 0;
            ft(*t, cx - sfW(ln[i], code) / 2, y + i * lh, part, c, code);   // centred on the whole line
            left = left > L ? left - L - 1 : 0;
        }
    }
    return n * lh;
}

void segWire(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const uint8_t n = newsN();
    if (!n) { ribs(t, 0, H - STRIP_H, deskPal(), now); strip(t, eng, now); return; }
    const NewsFeed::Item& it = *NewsFeed::at((uint8_t)(s_wireI % n));
    ribs(t, 0, H - STRIP_H, PAL_CAM, now);

    // The teletype's paper, left of the anchor's corner box: sprocket holes
    // down both edges, a header band, the headline typing itself out, and
    // who sent it.
    const float in = out3(prog(segT, 0, 600));
    const int x0 = SX(8), cw = boxL() - SX(6) - x0, cx = x0 + cw / 2;
    const int hh = SY(22) + 4 * TS, bodyPx = TS > 1 ? 16 : 14;
    const uint32_t typed = segT < 700 ? 0 : (segT - 700) / 28 + 1;   // about 35 letters a second
    const int bodyW = cw - SX(26), bodyH = wireText(nullptr, 0, 0, it.text, bodyW, bodyPx, C_INK, 4, 0);
    const int ch = hh + SY(8) + bodyH + SY(22), room = H - STRIP_H - capRoom() - SY(4);
    int cy0 = (room - ch) / 2; if (cy0 < SY(6)) cy0 = SY(6);
    const int cy = cy0 + (int)((1 - in) * SY(30));
    const uint16_t paper = rgb(232, 228, 206), holes = rgb(150, 146, 128);
    bar(t, x0 - 3, cy - 3, cw + 6, ch + 6, C_INK);
    bar(t, x0, cy, cw, ch, paper);
    for (int y = cy + hh + SY(6); y + 4 < cy + ch; y += SY(10)) {
        bar(t, x0 + SX(4), y, 3 + TS, 3 + TS, holes);
        bar(t, x0 + cw - SX(4) - 3 - TS, y, 3 + TS, 3 + TS, holes);
    }
    bar(t, x0, cy, cw, hh, rgb(150, 20, 28));
    // LIVE: a white chip, blinking, at the band's left; the name beside it
    const int lw = tw(t, "LIVE", TS) + 6 * TS, lh = 8 * TS + 4, ly = cy + (hh - lh) / 2;
    if ((now / 600) & 1) { bar(t, x0 + SX(5), ly, lw, lh, C_WHITE); txt(t, x0 + SX(5) + 3 * TS, ly + 2, "LIVE", rgb(150, 20, 28), TS); }
    const int capPx = TS > 1 ? 20 : 15, nameL = x0 + SX(5) + lw + SX(4);
    bigC(t, F_NEWS, nameL + (x0 + cw - SX(4) - nameL) / 2, cy + (hh - sfCap(sfPx(F_NEWS, capPx))) / 2, "OFF THE WIRE",
         x0 + cw - SX(4) - nameL, capPx, C_WHITE, C_INK, rgb(70, 0, 10), 1);
    wireText(&t, cx, cy + hh + SY(8), it.text, bodyW, bodyPx, C_INK, 4, typed);
    char via[40], when[12];
    Clock::formatEpochStamp(NewsFeed::builtAt(), when, sizeof when);
    if (NewsFeed::builtAt()) snprintf(via, sizeof via, "VIA %s  %s", NewsFeed::sourceLong(it), when);
    else                     snprintf(via, sizeof via, "VIA %s", NewsFeed::sourceLong(it));
    lblC(t, cx, cy + hh + SY(8) + bodyH + SY(9), via, rgb(90, 86, 70), bodyW, TS > 1 ? 13 : 11);

    // The anchor: the intro, the headline's moment to be read, the take, the toss.
    const int s = talkSlot(segT);
    char line[110] = "";
    const uint8_t a = s_anchor;
    if (s == 0) snprintf(line, sizeof line, "%s", WIRE_INTRO[deckPick(countOf(WIRE_INTRO, 4), 196, 0)]);
    else if (s == 1) {
        const char* const* bank = it.kind == NewsFeed::Kind::SEC ? WIRE_SEC : it.kind == NewsFeed::Kind::PRIV ? WIRE_PRIV
                                : it.kind == NewsFeed::Kind::TECH ? WIRE_TECH : WIRE_TOOL;
        snprintf(line, sizeof line, "%s", bank[deckPick(4, 197 + (uint8_t)it.kind, 1)]);
    } else if (s == 2) snprintf(line, sizeof line, "%s", WIRE_AFTER[deckPick(countOf(WIRE_AFTER, 3), 201, 2)]);
    else if (s == 3 && !tossLine(a, line, sizeof line)) line[0] = 0;
    staffBox(t, a, now, s >= 0 && ((segT / 170) & 1));
    if (line[0]) staffSay(t, a, line);
    strip(t, eng, now);
}
