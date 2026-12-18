// SquachWatch-CYD -- SIGNAL MODE, the parts that make each night different:
// PREVIOUSLY ON HTP and the score, the day's schedule, the regulars' cast
// card, the squad on air, the Sunday recap, the rare events, the commercial
// collection and the secret one, the call-in line, off the air, New Year's
// and the birthday, and the remote. Included inside ui_signal.cpp's
// namespace, after the segments it builds on.
#pragma once

// ---- small pieces ----------------------------------------------------------------
void confetti(TFT_eSPI& t, uint32_t now, int n, int y1) {
    static const uint16_t CC[4] = { C_PINK, C_CYAN, C_YEL, C_GRN };
    for (int i = 0; i < n; i++) {
        const int x = (int)(unit(i * 7u + 1) * W) + (int)(sinf(now / 200.0f + i) * 6);
        const int y = (int)((now / 8 + (uint32_t)(unit(i * 13u + 5) * y1 * 2)) % (uint32_t)(y1 + 20)) - 10;
        bar(t, x, y, 2 + TS, 3 + TS * 2, CC[i & 3]);
    }
}
void phoneIcon(TFT_eSPI& t, int x, int y, int s, bool ring, uint32_t now) {
    const int j = ring ? (int)(sinf(now / 30.0f) * 2) : 0;
    t.fillRect(x + j, y + 3 * s, 17 * s, 9 * s, rgb(225, 29, 72));
    t.fillRect(x + 2 * s + j, y, 13 * s, 4 * s, rgb(190, 18, 60));
    t.fillRect(x + 5 * s + j, y + 5 * s, 7 * s, 5 * s, rgb(254, 205, 211));
}
// One cell of a table: a box with a coloured edge.
void cell(TFT_eSPI& t, int x, int y, int w, int h, uint16_t edge, bool lit) {
    bar(t, x, y, w, h, lit ? edge : rgb(24, 22, 56)); bar(t, x, y, 4, h, edge);
}

// ---- PREVIOUSLY ON HTP ------------------------------------------------------------
void segPrev(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    uint8_t c[3]; uint8_t ty; const char* title; ShowMem::previous(c, ty, title);
    drawBg(t, Settings::Background::STARFIELD, eng, now, 0, H);
    const int cx = W / 2, cy = H / 2 - SY(6), r = SY(40);
    waves(t, cx, cy, now, C_WHITE, r, r + SY(40));
    t.fillCircle(cx, cy, r, rgb(20, 20, 20)); iconIn(t, (DetectionType)ty, cx, cy, r - 4);
    s_greyX0 = 0; s_greyX1 = W;            // the clip is in black and white
    const int hh = 8 * (TS + 1) + 8;
    bar(t, 0, 0, W, hh, C_INK);
    txt(t, 8, 4, "PREVIOUSLY ON HTP", C_YEL, TS + 1);
    char ep[16]; snprintf(ep, sizeof ep, "EP %lu", (unsigned long)(ShowMem::episode() - 1));
    txtR(t, W - 8, 4 + 4 * TS, ep, C_MUTE, TS);
    char line[64]; snprintf(line, sizeof line, segT < 2200 ? "LAST TIME: %s." : "AND IT WAS NOT THE LAST TIME.", title && title[0] ? title : "A QUIET NIGHT");
    captionWide(t, "SQUACHY (LAST TIME)", C_PINK, line);
}
// The score: last episode against tonight, in the story box.
void scorePanel(TFT_eSPI& t, uint32_t now, uint32_t e, int x, int y, int w, int h, int lean) {
    shearPanel(t, x, y, w, h, lean, PAL_DARK, C_CYAN, now);
    const int hh = 8 * TS + 8;
    shearBand(t, x, y, w, h, lean, 2, hh, C_CYAN);
    txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "THE SCORE", C_INK, TS);
    uint8_t p[3]; uint8_t ty; const char* tl; ShowMem::previous(p, ty, tl);
    const int c1 = x + lean / 2 + SX(44), c2 = x + lean / 2 + SX(96);
    txtC(t, c1, y + hh + 4, "LAST", C_MUTE, TS); txtC(t, c2, y + hh + 4, "NOW", C_YEL, TS);
    static const DetectionType TY[3] = { DetectionType::DRONE, DetectionType::AIRTAG, DetectionType::CAMERA };
    const int rh = (h - hh - 8 * TS - 12) / 3;
    for (int i = 0; i < 3; i++) {
        const int ry = y + hh + 8 * TS + 10 + i * rh;
        iconIn(t, TY[i], x + lean / 3 + SX(18), ry + rh / 2, rh / 2 - 2);
        char a[6], b[6]; snprintf(a, sizeof a, "%d", p[i]); snprintf(b, sizeof b, "%d", e > 300u + i * 350u ? s_tonight[i] : 0);
        txtC(t, c1, ry + rh / 2 - 4 * (TS + 1), a, C_MUTE, TS + 1);
        txtC(t, c2, ry + rh / 2 - 4 * (TS + 1), b, s_tonight[i] > p[i] ? C_GRN : C_PINK, TS + 1);
    }
}

// ---- the day's schedule ---------------------------------------------------------------
void segGuide(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_PURP, now);
    bngC(t, W / 2, SY(4), "TODAY ON 1337", C_YEL, TS > 1 ? BS::LG : BS::MD);
    static const char* const ROWS[5][2] = { { "6 AM", "GOOD MORNING HTP" }, { "10 AM", "HTP NEWS" }, { "7 PM", "FRIDAY NIGHT SPECIAL" }, { "11 PM", "HTP AFTER DARK" }, { "3 AM", "[sw] SQUACHWATCH" } };
    static const uint8_t SL[5] = { SL_MORNING, SL_NEWS, SL_FRIDAY, SL_LATE, SL_OFFAIR };
    const int top = SY(4) + bnH(TS > 1 ? BS::LG : BS::MD) + SY(8), rh = (H - top - SY(8)) / 5;
    for (int i = 0; i < 5; i++) {
        const float k = out3(prog(segT, 150 + i * 150, 450 + i * 150)); if (k <= 0) continue;
        const bool on = SL[i] == s_slot, fri = SL[i] == SL_FRIDAY;
        const int y = top + i * rh, x = -W + (int)(W * k);
        cell(t, x + SX(12), y, W - SX(24), rh - 4, on ? C_PINK : C_CYAN, on);
        txt(t, x + SX(22), y + (rh - 4 - 8 * (TS + 1)) / 2, ROWS[i][0], on ? C_INK : C_CYAN, TS + 1);
        // the name takes the row, less only the tag this row has
        const int my = y + (rh - 4) / 2;
        const char* tag = on ? "ON NOW" : fri ? "FRI" : nullptr;
        const int tagW = tag ? sfW(tag, lblCode(tag, SX(60))) + SX(10) : 0;
        const int tx = x + SX(22) + tw(t, "10 AM", TS + 1) + SX(10);
        lbl(t, tx, my, ROWS[i][1], on ? C_INK : C_WHITE, x + W - SX(18) - tagW - tx, 14);
        if (tag && (!on || ((now / 500) & 1))) lblR(t, x + W - SX(18), my, tag, on ? C_INK : C_MUTE, SX(60));
    }
}

// ---- the cast: the regulars, by name ---------------------------------------------------
void segCast(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_PURP, now);
    bngC(t, W / 2, SY(4), "THE CAST OF HTP", C_YEL, TS > 1 ? BS::LG : BS::MD);
    const int top = SY(4) + bnH(TS > 1 ? BS::LG : BS::MD) + SY(8);
    const int cw = (W - SX(30)) / 2, ch = (H - top - SY(10)) / 2;
    for (uint8_t i = 0; i < 4; i++) {
        const char* nm; uint8_t days; DetectionType ty;
        if (!Regulars::at(i, nm, days, ty)) break;
        const float k = out3(prog(segT, 200 + i * 300, 600 + i * 300)); if (k <= 0) continue;
        const Kind kd = kindOf(ty);
        const int x = SX(10) + (i & 1) * (cw + SX(10)), y = top + (i >> 1) * (ch + SY(6)) + (int)((1 - k) * SY(30));
        bar(t, x, y, cw, ch, C_PANEL); bar(t, x, y, cw, 2, kd.c);
        // The icon gets a fifth of the card, so the name and the day fit beside it.
        const int r = std::min(ch / 2 - SY(10), cw / 5);
        clipOn(t, x, y, cw, ch);
        waves(t, x + SX(6) + r, y + ch / 2, now + i * 300, kd.c, r - 2, r + SY(6));
        iconIn(t, ty, x + SX(6) + r, y + ch / 2, r - 2);
        clipOff(t);
        char up[20]; snprintf(up, sizeof up, "%s", nm); for (char* p = up; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
        const int tx = x + SX(12) + 2 * r, room = x + cw - 4 - tx;
        const uint8_t nc = sfFit(F_BLOCK, up, room, 14);
        ft(t, tx, y + SY(10), up, C_WHITE, nc);
        char d[12]; snprintf(d, sizeof d, "DAY %d", days);
        const uint8_t dc = sfFit(F_SHOUT, d, room, 24);
        ft(t, tx, y + SY(14) + sfCap(nc), d, kd.c, dc);
        lbl(t, tx, y + ch - SY(14), "REGULAR", C_MUTE, room);
    }
}

// ---- your squad, on the air -------------------------------------------------------------
void segSquad(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
#if SQUACH_MESH
    SquadGuest sq[3]; const uint8_t n = squadNearby(now, sq, 3);
    if (!n) { segDesk(t, eng, now, segT); return; }
    if (n >= 2) {
        // Squad night: everyone dances, the host in the middle.
        drawBg(t, Settings::Background::SYNTHWAVE, eng, now, 0, H - STRIP_H);
        const int cnt = n + 1, feet = H - STRIP_H - SY(4);
        for (int i = 0; i < cnt; i++) {
            const int cx = W * (2 * i + 1) / (2 * cnt);
            squachy(t, i == cnt / 2 ? castHost() : wear(sq[i < cnt / 2 ? i : i - 1].outfit), cx, feet, now + i * 250, 1.1f, true, VP::DANCE);
        }
        bar(t, 0, SY(10), W, bnH(BS::LG) + SY(10), C_PINK);
        bngC(t, W / 2, SY(15), "SQUAD NIGHT!", C_WHITE, BS::LG);
        confetti(t, now, 24, H - STRIP_H);
        char cl[48]; snprintf(cl, sizeof cl, "# SQUAD ON AIR * %d NEARBY  # %s  # %s  ", n, sq[0].name, sq[1].name);
        strip(t, eng, now, "SQUAD", cl, C_PINK);
        return;
    }
    const SquadGuest& g = sq[0];
    if (segT < 5200) {
        // On the couch, beside the desk.
        ribs(t, 0, H - STRIP_H, deskPal(), now);
        const int cx = SX(70), feet = H - LOW_Y - SY(8);
        t.fillRect(cx - SX(56), feet - SY(30), SX(112), SY(32), rgb(122, 42, 92)); t.fillRect(cx - SX(56), feet - SY(40), SX(112), SY(10), rgb(154, 58, 116));
        squachy(t, wear(g.outfit), cx, feet - SY(6), now, 1.3f, segT > 2000, VP::HIGH_FIVE);
        host(t, now, segT, 15, segT < 2000, VP::NONE);
        char nm[28]; snprintf(nm, sizeof nm, "%s * SQUAD", g.name);
        const int nw = tw(t, nm, TS) + 12; bar(t, cx - nw / 2, feet + 2, nw, 8 * TS + 6, C_INK); txtC(t, cx, feet + 5, nm, C_CYAN, TS);
        char b[64]; snprintf(b, sizeof b, segT < 2000 ? "OUR GUEST:|%s,|FROM THE SQUAD." : "HI MOM.", g.name);
        bubble(t, b, segT < 2000 ? Spk{ rightC(), (int)(30 * K) + (int)(72 * 2.0f * K), 2.0f } : Spk{ cx, feet - SY(6), 1.3f }, 0);
        bug(t, now); live(t, now, "LIVE", C_RED);
    } else {
        // Live via the squad link: a double box.
        ribs(t, 0, H - STRIP_H, deskPal(), now);
        const int capH = captionWideH(), by = SY(30), bh = H - STRIP_H - 4 - capH - 6 - by, bw = (W - SX(24)) / 2, lx = SX(8), rx = lx + bw + SX(8);
        if (clipOn(t, lx, by, bw, bh)) { ribsIn(t, lx, lx + bw, by, by + bh, deskPal(), now); squachy(t, castHost(), lx + bw / 2, by + bh + (int)(8 * K), now, 1.6f, segT < 7600, VP::NONE); clipOff(t); }
        if (clipOn(t, rx, by, bw, bh)) { drawBg(t, Settings::Background::SYNTHWAVE, eng, now, by, by + bh); squachy(t, wear(g.outfit), rx + bw / 2, by + bh + (int)(8 * K), now, 1.6f, segT >= 7600, VP::NONE); clipOff(t); }
        coverText(lx, by, W - 2 * lx, bh);
        for (int i = 0; i < 2; i++) { t.drawRect(lx - i, by - i, bw + 2 * i, bh + 2 * i, C_PINK); t.drawRect(rx - i, by - i, bw + 2 * i, bh + 2 * i, C_CYAN); }
        bar(t, 0, 4, W, 8 * TS + 8, C_INK); txt(t, 8, 8, "LIVE VIA SQUADLINK", C_CYAN, TS);
        for (int i = 0; i < 4; i++) bar(t, W - SX(34) + i * SX(7), 12 + 8 * TS - i * 3 - 4, SX(5), 4 + i * 3, i < 3 ? C_GRN : C_LINE);
        txt(t, lx + 4, by + bh - 8 * TS - 4, anchorName(), C_WHITE, TS); txt(t, rx + 4, by + bh - 8 * TS - 4, g.name, C_WHITE, TS);
        char line[80];
        const MeshTalk::Message* mail = nullptr;
        for (uint8_t i = 0; i < MeshTalk::inboxCount(); i++) { const MeshTalk::Message& m = MeshTalk::inboxAt(i); if (!strncasecmp(m.from, g.name, strlen(g.name))) { mail = &m; break; } }
        if (segT < 7600) snprintf(line, sizeof line, "%s, I CAN SEE YOUR DESK FROM HERE.", anchorName());
        else if (mail) snprintf(line, sizeof line, "\"%.60s\"", mail->text ? mail->body : (mail->canned < MeshMsg::CANNED_N ? MeshMsg::CANNED[mail->canned] : "..."));
        else snprintf(line, sizeof line, "ALSO %d DEVICES OUT HERE. WAVE.", s_facts.k);
        captionWide(t, segT < 7600 ? g.name : g.name, C_CYAN, line);
    }
    char cl[40]; snprintf(cl, sizeof cl, "# SQUAD ON AIR * %s IN STUDIO  ", g.name);
    strip(t, eng, now, "SQUAD", cl, C_PINK);
#else
    segDesk(t, eng, now, segT);
#endif
}

// ---- Sunday: this week on HTP --------------------------------------------------------------
void segWeek(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const BS big = TS > 1 ? BS::LG : BS::MD;
    if (segT < 1800) {
        ribs(t, 0, H, PAL_PURP, now);
        bngC(t, W / 2, H / 2 - bnH(BS::LG) - SY(6), "THIS WEEK", C_YEL, BS::LG);
        bngC(t, W / 2, H / 2, "ON HTP", C_PINK, BS::LG);
        return;
    }
    if (segT < 7000) {
        ribs(t, 0, H, PAL_PURP, now);
        bngC(t, W / 2, SY(4), "TOP 5 OF THE WEEK", C_YEL, big);
        const int top = SY(4) + bnH(big) + SY(6), rh = (H - top - SY(6)) / 5, n = ShowMem::topCount();
        if (!n) { lblC(t, W / 2, H / 2, "A QUIET WEEK. A GOOD WEEK.", C_WHITE, W - 20, 17); return; }
        // From five up to one, a row every 900 ms.
        for (int k = 0; k < n; k++) {
            const int i = n - 1 - k;                 // rank i+1, drawn bottom to top in time
            const float in = out3(prog(segT, 2000 + k * 900, 2350 + k * 900)); if (in <= 0) continue;
            const ShowMem::Top& tp = ShowMem::topAt(i);
            const int y = top + i * rh, x = -W + (int)(W * in);
            cell(t, x + SX(12), y, W - SX(24), rh - 4, i == 0 ? C_PINK : C_CYAN, i == 0);
            char r[4]; snprintf(r, sizeof r, "%d", i + 1);
            txt(t, x + SX(22), y + (rh - 4 - 8 * (TS + 1)) / 2, r, i == 0 ? C_INK : C_YEL, TS + 1);
            iconIn(t, (DetectionType)tp.type, x + SX(52), y + (rh - 4) / 2, (rh - 4) / 2 - 2);
            lbl(t, x + SX(72), y + (rh - 4) / 2, tp.title, i == 0 ? C_INK : C_WHITE, W - SX(72) - SX(20), 14);
        }
        return;
    }
    if (segT < 9500 && ShowMem::topCount()) {
        // The catch of the week, on a trophy.
        ribs(t, 0, H - STRIP_H, PAL_GOLD, now);
        const ShowMem::Top& tp = ShowMem::topAt(0);
        const int cx = SX(96);
        t.fillRect(cx - SX(40), SY(150), SX(80), SY(14), rgb(161, 98, 7)); t.fillRect(cx - SX(26), SY(134), SX(52), SY(18), rgb(202, 138, 4)); t.fillRect(cx - SX(10), SY(118), SX(20), SY(18), rgb(234, 179, 8));
        t.fillTriangle(cx - SX(44), SY(46), cx + SX(44), SY(46), cx, SY(118), C_YEL); t.fillRect(cx - SX(44), SY(46), SX(88), SY(30), C_YEL);
        iconIn(t, (DetectionType)tp.type, cx, SY(66), SY(18));
        bngC(t, W / 2, SY(4), "CATCH OF THE WEEK", C_YEL, big);
        squachy(t, castHost(), W - SX(66), H - STRIP_H - 2, now, 1.65f, true, VP::CHEER);
        bar(t, SX(10), SY(176), SX(180), 8 * (TS + 1) + 8, C_INK); txt(t, SX(16), SY(176) + 4, tp.title, C_PINK, TS + 1);
        strip(t, eng, now);
        return;
    }
    // This week against last week.
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    host(t, now, segT, 17, true, VP::POINT);
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    shearPanel(t, x, y, w, h, lean, PAL_DARK, C_CYAN, now);
    const int hh = 8 * TS + 8; shearBand(t, x, y, w, h, lean, 2, hh, C_CYAN);
    txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "WEEK VS WEEK", C_INK, TS);
    uint16_t a[3], b[3]; ShowMem::weekCounts(a, b);
    static const DetectionType TY[3] = { DetectionType::DRONE, DetectionType::AIRTAG, DetectionType::CAMERA };
    const int rh = (h - hh - 8) / 3;
    for (int i = 0; i < 3; i++) {
        const int ry = y + hh + 6 + i * rh;
        iconIn(t, TY[i], x + lean / 3 + SX(18), ry + rh / 2, rh / 2 - 2);
        char s1[8], s2[8]; snprintf(s1, sizeof s1, "%u", b[i]); snprintf(s2, sizeof s2, "%u", a[i]);
        txt(t, x + lean / 3 + SX(40), ry + rh / 2 - 4 * (TS + 1), s1, C_MUTE, TS + 1);
        const bool up = a[i] > b[i]; txt(t, x + lean / 3 + SX(72), ry + rh / 2 - 4 * (TS + 1), up ? "+" : a[i] < b[i] ? "-" : "=", up ? C_RED : C_GRN, TS + 1);
        txt(t, x + lean / 3 + SX(92), ry + rh / 2 - 4 * (TS + 1), s2, C_WHITE, TS + 1);
    }
    const int more = (a[2] > b[2]) - (a[2] < b[2]), tags = (a[1] > b[1]) - (a[1] < b[1]);
    captionWide(t, anchorName(), C_PINK, more > 0 && tags < 0 ? "FEWER TAGS. MORE CAMERAS. CALL IT A DRAW." : more > 0 ? "MORE CAMERAS THAN LAST WEEK. NOBODY ASKED ME." : tags > 0 ? "MORE TAGS THIS WEEK. CHECK YOUR BAGS." : "A QUIETER WEEK. I'LL TAKE IT.");
    strip(t, eng, now);
}

// ---- rare: the telethon ----------------------------------------------------------------------
void segTelethon(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_PURP, now);
    squachy(t, castHost(), W - SX(58), H - STRIP_H - 2, now, 1.75f, true, VP::HANDS_UP);
    bar(t, 0, 4, W, SY(22), C_PINK); lbl(t, 8, 4 + SY(11), "THE HTP TELETHON", C_INK, W - 16, 14);
    const int bx = SX(10), by = SY(32), bw = SX(176), bh = SY(76);
    bar(t, bx, by, bw, bh, C_INK); bar(t, bx, by, bw, 3, C_YEL);
    lbl(t, bx + 8, by + SY(12), "RAISED SO FAR", C_MUTE, bw - 16);
    txtC(t, bx + bw / 2, by + 8 + 8 * TS + 6, "$0", C_YEL, TS * 3 + 1);
    lbl(t, bx + 8, by + bh - SY(11), "GOAL: $0", C_GRN, bw - 16);
    for (int i = 0; i < 6; i++) phoneIcon(t, bx + i * (bw / 6), by + bh + SY(10), TS, ((now / 400 + i) % 3) == 0, now);
    static const char* const L[3] = { "WE NEED NOTHING. PLEASE KEEP CALLING.", "LINES ARE OPEN. NOBODY KNOWS WHY.", "THANK YOU. YOUR $0 MEANS EVERYTHING." };
    captionWide(t, anchorName(), C_PINK, L[(segT / 3400) % 3]);
    strip(t, eng, now, "TELETHON", "# RAISED SO FAR $0  # GOAL $0  # ON TRACK  ", C_PINK);
}

// ---- the commercial collection, and the secret ad ---------------------------------------------
void adStamp(TFT_eSPI& t, uint32_t now, uint32_t segT, uint32_t ms, uint8_t ad) {
    if (s_adNew && segT < 2600) {
        starburst(t, W - SX(34), SY(34), SY(24), 12, C_YEL, (float)now / 900.0f);
        txtC(t, W - SX(34), SY(34) - 4 * TS, "NEW!", C_INK, TS);
    }
    if (segT + 2200 >= ms && ad < ShowMem::ADS_N) {
        char s[16]; snprintf(s, sizeof s, "AD %d OF %d", ShowMem::adsSeen(), ShowMem::ADS_N);
        const float k = out3(prog(segT + 2200 - ms, 0, 300));
        const int w = tw(t, s, TS) + 14, x = W - (int)(w * k);
        bar(t, x, 4, w, 8 * TS + 8, C_INK); bar(t, x, 4, 3, 8 * TS + 8, C_YEL); txt(t, x + 8, 8, s, C_YEL, TS);
    }
}
void segCollect(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_PURP, now);
    const bool all = ShowMem::secretUnlocked();
    bngC(t, W / 2, SY(4), all ? "ALL 23!" : "COMMERCIALS SEEN", C_YEL, TS > 1 ? BS::LG : BS::MD);
    const int top = SY(4) + bnH(TS > 1 ? BS::LG : BS::MD) + SY(6);
    const int cw = (W - SX(16)) / 8, chh = (H - top - 8 * TS - SY(16)) / 3;
    for (int i = 0; i < ShowMem::ADS_N + 1; i++) {
        const int x = SX(8) + (i % 8) * cw, y = top + (i / 8) * chh;
        const bool secret = i == ShowMem::ADS_N, seen = secret ? all : ShowMem::adSeen((uint8_t)i);
        bar(t, x + 1, y + 1, cw - 2, chh - 2, secret && seen ? C_PINK : seen ? rgb(42, 38, 88) : C_PANEL);
        if (seen && !secret) squachy(t, wear(ADS[i].outfit), x + cw / 2, y + chh - 3, now, 0.36f, false, VP::NONE);
        else txtC(t, x + cw / 2, y + chh / 2 - 4 * (TS + 1), secret && seen ? "*" : "?", secret && seen ? C_INK : C_LINE, TS + 1);
    }
    char s[40]; snprintf(s, sizeof s, all ? "A SECRET AD WILL NOW AIR." : "%d OF %d. KEEP WATCHING.", ShowMem::adsSeen(), ShowMem::ADS_N);
    bar(t, 0, H - SY(22), W, SY(22), C_INK); lblC(t, W / 2, H - SY(11), s, all ? C_PINK : C_MUTE, W - 16, 14);
    if (all) confetti(t, now, 30, H);
    (void)segT;
}
void adSecret(TFT_eSPI& t, uint32_t now, uint32_t e) {
    ribs(t, 0, H, { rgb(5, 6, 26), rgb(10, 12, 58) }, now);
    squachy(t, castHost(), SX(84), H - SY(14), now, 1.4f, true, VP::CHEER);
    // The board itself, on a pedestal, Squachy on its little screen.
    const int bx = SX(176), by = SY(66), bw = SX(110), bh = SY(84);
    t.fillRect(bx, by, bw, bh, rgb(34, 34, 34)); t.fillRect(bx + SX(6), by + SY(6), bw - SX(12), bh - SY(20), rgb(14, 26, 94));
    t.fillRect(bx + bw / 2 - SX(14), by + bh, SX(28), SY(8), rgb(68, 68, 68));
    squachy(t, castHost(), bx + bw / 2, by + bh - SY(18), now, 0.4f, false, VP::NONE);
    bngC(t, W / 2, SY(6), "SQUACHWATCH", C_PINK, BS::LG);
    txtC(t, bx + bw / 2, by + bh + SY(12), "THE DEVICE YOU'RE HOLDING.", C_CYAN, TS);
    if (e > 2600) { bar(t, SX(10), SY(192), W - SX(20), 8 * (TS + 1) + 10, C_YEL); txtC(t, W / 2, SY(192) + 5, "YOU ALREADY BOUGHT IT.", C_INK, TS + 1); }
    bar(t, 0, H - 12, W, 12, C_INK); txtC(t, W / 2, H - 10, "AD 24 OF 23. THAT'S NOT HOW NUMBERS WORK.", C_MUTE, 1);
}

// ---- the call-in line ---------------------------------------------------------------------------
int16_t s_callX = 0, s_callY = 0, s_callW = 0, s_callH = 0;
void callButton(TFT_eSPI& t, uint32_t now) {
    const int w = tw(t, "CALL", TS) + 14 + 17 * TS, h = 8 * TS + 10;
    const int x = 8 + tw(t, "LIVE", TS) + 28, y = 4;
    bar(t, x, y, w, h, C_YEL);
    phoneIcon(t, x + 4, y + (h - 12 * TS) / 2, TS, (now / 1500) % 4 == 0, now);
    txt(t, x + 8 + 17 * TS, y + 5, "CALL", C_INK, TS);
    s_callX = (int16_t)(x - 6); s_callY = 0; s_callW = (int16_t)(w + 12); s_callH = (int16_t)(h + 10);
}
void segCall(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    // He hears it ring; Kittens picks up.
    if (segT < 1500) host(t, now, segT, 19, false, VP::LOOK_AROUND);
    else {   // on the right, clear of the board, standing on her caption
        const float sc = 1.15f * K;
        kittensFront(t, W - (int)(KITTENS_FRONT_W * sc / 2) - SX(4), H - STRIP_H - SY(50), sc, ((segT - 1500) % 2600 < 1900 && (now / 150) & 1) ? -1 : 0);
    }
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    if (segT < 1500) {
        phoneIcon(t, x + SX(30), y + SY(20), 2 * TS, true, now);
        if ((now / 300) & 1) { bar(t, x, y + SY(64), w, SY(22), C_RED); lbl(t, x + 6, y + SY(75), "CALLER ON LINE 1", C_WHITE, w - 12, 14); }
    } else {
        shearPanel(t, x, y, w, h, lean, PAL_DARK, C_CYAN, now);
        const int hh = 8 * TS + 8; shearBand(t, x, y, w, h, lean, 2, hh, C_CYAN);
        txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "YOU'RE ON THE AIR", C_INK, TS);
        txt(t, x + lean / 2 + 6, y + hh + 6, "CALLER: YOU", C_YEL, TS);
        const int wy = y + hh + 8 * TS + SY(22);
        for (int i = 0; i < (w - 16) / (4 + TS); i++) { const int a = 2 + (int)(fabsf(sinf(now / 90.0f + i * 0.7f)) * SY(12)); bar(t, x + lean / 3 + 8 + i * (4 + TS), wy - a / 2, 2 + TS, a, C_CYAN); }
        // The board: four lines, a hold light, the delay button.
        static const char* const LN[4] = { "LINE 1 * YOU", "LINE 2 * HOLD", "LINE 3 * HOLD", "LINE 4 * HOLD" };
        for (int i = 0; i < 4; i++) {
            const int ly = wy + SY(16) + i * (8 * TS + 3);
            if (ly + 8 * TS > y + h - 4) break;
            bar(t, x + lean / 4 + 8, ly + 2, 4 + TS, 4 + TS, i == 0 ? C_GRN : ((now / 400 + i) & 1) ? C_RED : rgb(58, 13, 20));
            txt(t, x + lean / 4 + 16 + TS * 2, ly, LN[i], C_TEXT, TS);
        }
    }
    // What he tells the caller: true things about where they are right now.
    uint8_t cams = 0; const Detection* near = nullptr;
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i); if (!d || now - d->lastSeen > 120000u) continue;
        if (isCamera(d->type)) cams++;
        if (!near || d->rssi > near->rssi) near = d;
    }
    char line[96]; line[0] = 0;
    const uint32_t k = segT < 1500 ? 9 : (segT - 1500) / 2600;
    if (segT < 1500) snprintf(line, sizeof line, "OH! A CALLER.");
    else if (k == 0) { if (cams) snprintf(line, sizeof line, "YEAH, HI. YOU'RE NEAR %d CAMERA%s. WAVE, I GUESS.", cams, cams == 1 ? "" : "S"); else snprintf(line, sizeof line, "YEAH, HI. NO CAMERAS NEAR YOU. ENJOY IT."); }
    else if (k == 1) {
        if (near) { char nm[22]; const char* pn = Privacy::name(near->name, nm, sizeof nm); const char* tl = DetectionInfo::titleFor(near->type, near->vendor, pn);
                    char up[18]; snprintf(up, sizeof up, "%s", tl && tl[0] ? tl : detectionTypeName(near->type)); for (char* p = up; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
                    snprintf(line, sizeof line, "CLOSEST THING TO YOU? %s, AT %d dBm.", up, near->rssi); }
        else snprintf(line, sizeof line, "NOTHING NEAR YOU. JUST ME. YOU'RE WELCOME.");
    }
    else snprintf(line, sizeof line, "CHANNEL %d'S THE BUSIEST. STAY OFF IT. OKAY, BYE.", s_facts.c);
    if (segT < 1500) captionWide(t, anchorName(), C_PINK, line);
    else captionWide(t, "KITTENS", C_CYAN, line);
    if (segT > 1500) { const int dw = tw(t, "DUMP", TS) + 14; bar(t, W - dw - 6, 4, dw, 8 * TS + 8, C_RED); txt(t, W - dw + 1, 8, "DUMP", C_WHITE, TS); txtR(t, W - 6, 8 * TS + 16, "7-SEC DELAY", C_MUTE, 1); }
    live(t, now, "LIVE", C_RED);
    strip(t, eng, now, "CALL-IN", "# LINES ARE OPEN  # TAP CALL ON THE DESK  ", C_YEL);
}

// ---- off the air ---------------------------------------------------------------------------------
void segOffAir(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    static const uint16_t BARS[7] = { rgb(192, 192, 192), rgb(192, 192, 0), rgb(0, 192, 192), rgb(0, 192, 0), rgb(192, 0, 192), rgb(192, 0, 0), rgb(0, 0, 192) };
    const int bh = H * 62 / 100;
    for (int i = 0; i < 7; i++) t.fillRect(i * W / 7, 0, W / 7 + 1, bh, BARS[i]);
    t.fillRect(0, bh, W, H - bh, rgb(16, 16, 24));
    squachy(t, castHost(), W / 2, H - 4, now, 1.0f, false, VP::SLEEPY);
    bar(t, W / 2 - SX(120), SY(40), SX(240), 8 * (TS + 1) * 2 + 20, C_INK);
    txtC(t, W / 2, SY(46), "WE'RE OFF THE AIR", C_WHITE, TS + 1);
    txtC(t, W / 2, SY(46) + 8 * (TS + 1) + 6, "GO TO BED.", C_YEL, TS + 1);
    txt(t, W / 2 + SX(30) + (int)(sinf(now / 300.0f) * 4), H - SY(40) - (int)((now / 40) % 30), "Z", C_WHITE, TS + 1);
    char tm[12] = "3:00"; if (Clock::trusted()) Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr);
    txtR(t, W - 6, H - 8 * TS - 6, tm, C_MUTE, TS);
    (void)segT;
}

// ---- New Year's Eve, New Year's Day, and the show's birthday ----------------------------------------
void segNye(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_DARK, now);
    squachy(t, castHost(), W - SX(66), H - STRIP_H - 2, now, 1.75f, true, s_hol == HO_NEWYEAR ? VP::CHEER : VP::LOOK_AROUND);
    if (s_hol == HO_NEWYEAR) {
        bngC(t, W / 2, SY(60), "HAPPY NEW YEAR!", C_PINK, BS::LG);
        confetti(t, now, 50, H - STRIP_H);
    } else {
        const uint32_t secs = (uint32_t)(23 - Clock::hour()) * 3600u + (59u - Clock::minute()) * 60u + (59u - (Clock::nowEpoch() % 60));
        const float drop = 1.0f - (secs > 3600 ? 1.0f : secs / 3600.0f);
        const int bx = SX(90), byy = SY(16) + (int)(drop * SY(90));
        t.drawFastVLine(bx, 0, byy, C_MUTE); t.fillCircle(bx, byy, SY(14), rgb(255, 233, 168));
        char cd[24];
        if (secs <= 10) snprintf(cd, sizeof cd, "%lu", (unsigned long)secs);
        else snprintf(cd, sizeof cd, "%02lu:%02lu:%02lu", (unsigned long)(secs / 3600), (unsigned long)(secs / 60 % 60), (unsigned long)(secs % 60));
        if (secs > 10) plainC(t, F_NEWS, bx, SY(124), "NEW YEAR IN", SX(160), 20, C_WHITE);
        bigC(t, F_ARCADE, bx, SY(148), cd, SX(170), secs <= 10 ? 24 : 16, C_YEL, C_INK, rgb(120, 60, 0), 2);
    }
    bug(t, now); live(t, now, "LIVE", C_RED);
    strip(t, eng, now, "DEC 31", "# LIVE FROM YOUR POCKET  # COUNTDOWN  ", C_YEL);
    (void)segT;
}
void segBirthday(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_PURP, now);
    host(t, now, segT, 21, true, VP::CHEER);
    int y, m, d; civil(Clock::localDay(), y, m, d);
    const int years = y - 2026 > 0 ? y - 2026 : 1;
    const int cx = SX(70), cy = SY(120);
    t.fillRect(cx - SX(50), cy, SX(100), SY(44), rgb(249, 168, 212)); t.fillRect(cx - SX(50), cy - SY(8), SX(100), SY(10), C_WHITE);
    for (int i = 0; i < years && i < 6; i++) { const int x = cx - SX(40) + i * SX(16); t.fillRect(x, cy - SY(26), SX(4), SY(18), C_CYAN); if (((now / 150) + i) & 1) t.fillRect(x, cy - SY(32), SX(4), SY(6), C_YEL); }
    bar(t, 0, 4, W, bnH(BS::MD) + 8, C_INK); bngC(t, W / 2, 8, "HAPPY BIRTHDAY, HTP!", C_YEL, BS::MD);
    // Cards from the regulars.
    for (uint8_t i = 0; i < 3; i++) {
        const char* nm; uint8_t days; DetectionType ty; if (!Regulars::at(i, nm, days, ty)) break;
        if (segT < 1200u + i * 900u) continue;
        char c[28]; snprintf(c, sizeof c, "FROM %s", nm); for (char* p = c; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
        const int cw = (W - SX(16)) / 3; bar(t, SX(4) + i * (cw + SX(4)), H - LOW_Y - SY(28), cw, SY(24), C_WHITE); lblC(t, SX(4) + i * (cw + SX(4)) + cw / 2, H - LOW_Y - SY(16), c, C_INK, cw - 6);
    }
    confetti(t, now, 20, H - STRIP_H);
    lowerThird(t, segT, 300, anchorName(), "HTP TURNS ONE MORE", "CAKE: YES", C_PINK);
    strip(t, eng, now);
}

// ---- the remote -----------------------------------------------------------------------------------
static const char* const REMOTE_SEG[ShowMem::S_N] = { "THE OPEN", "STORIES", "ON SCENE", "NUMBERS", "COMMERCIALS", "THE BAND" };
// The cells, in screen space: six segments in two columns, then SOUND,
// SLEEP, SPEED, MOVIE and DONE across the bottom, and NEXT up in the header's
// right end. Every one is thumb-sized.
constexpr int REMOTE_NEXT = ShowMem::S_N + 5, REMOTE_MOVIE = ShowMem::S_N + 3;
void remoteCell(int i, int& x, int& y, int& w, int& h) {
    const int top = SY(52), rh = SY(37);
    if (i == REMOTE_NEXT) { w = SX(96); h = SY(28); x = W - SX(8) - w; y = SY(2); return; }
    if (i < ShowMem::S_N) { w = (W - SX(24)) / 2; h = rh - SY(5); x = SX(8) + (i & 1) * (w + SX(8)); y = top + (i >> 1) * rh; }
    else { w = (W - SX(16) - 4 * SX(6)) / 5; h = SY(48); x = SX(8) + (i - ShowMem::S_N) * (w + SX(6)); y = top + 3 * rh + SY(4); }
}
// The hidden one: a faint [sw] in the bottom-left corner, under the keys.
// Tapping it turns [sw] squachwatch on (or back off). Brighter while it is on.
void remoteSwCell(int& x, int& y, int& w, int& h) { w = SX(46); h = H - SY(216); x = 0; y = SY(216); }
// A raised plastic key: a lit top edge, a shadowed bottom, a soft drop.
void remoteKey(TFT_eSPI& t, int x, int y, int w, int h, uint16_t body, bool hot) {
    const int r = SY(6);
    t.fillRoundRect(x + 1, y + 3, w, h, r, rgb(2, 2, 8));                 // drop
    t.fillRoundRect(x, y, w, h, r, tone(body, -0.35f));                    // the key's side
    t.fillRoundRect(x, y, w, h - 3, r, body);                              // its face
    t.drawFastHLine(x + r, y + 1, w - 2 * r, tone(body, 0.35f));          // the lit edge
    if (hot) t.drawRoundRect(x - 1, y - 1, w + 2, h + 2, r + 1, tone(body, 0.55f));
}
// The bottom row's little pictures.
void remoteIcon(TFT_eSPI& t, int k, int cx, int cy, int s, uint16_t c, uint16_t bg, bool on) {
    if (k == 0) {          // a speaker, its waves when on
        t.fillRect(cx - s, cy - s / 3, s / 2, s * 2 / 3, c);
        t.fillTriangle(cx - s / 2, cy - s / 3, cx, cy - s, cx, cy + s, c);
        t.fillTriangle(cx - s / 2, cy + s / 3, cx - s / 2, cy - s / 3, cx, cy + s, c);
        if (on) for (int r : { s / 2 + 1, s }) for (int d = -50; d <= 50; d += 6) { const float a = d * 0.01745f; t.drawPixel(cx + 1 + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), c); }
        else { t.drawLine(cx + 3, cy - s / 2, cx + s, cy + s / 2, C_RED); t.drawLine(cx + 3, cy + s / 2, cx + s, cy - s / 2, C_RED); }
    } else if (k == 1) {   // a moon
        t.fillCircle(cx, cy, s * 3 / 4, c); t.fillCircle(cx + s / 2, cy - s / 3, s * 3 / 4, bg);
        if (on) { t.drawPixel(cx + s, cy + s / 2, c); t.drawPixel(cx + s / 2 + 2, cy + s, c); }
    } else if (k == 2) {   // fast-forward arrows
        t.fillTriangle(cx - s, cy - s * 2 / 3, cx - s, cy + s * 2 / 3, cx, cy, c);
        t.fillTriangle(cx, cy - s * 2 / 3, cx, cy + s * 2 / 3, cx + s, cy, c);
    } else if (k == 3) {   // a strip of film
        t.fillRect(cx - s, cy - s * 2 / 3, 2 * s + 1, s * 4 / 3 + 1, c);
        for (int i = -1; i <= 1; i++) { t.fillRect(cx + i * s * 2 / 3 - 1, cy - s * 2 / 3 + 1, 3, 2, bg); t.fillRect(cx + i * s * 2 / 3 - 1, cy + s * 2 / 3 - 2, 3, 2, bg); }
        t.fillTriangle(cx - s / 3, cy - s / 4, cx - s / 3, cy + s / 4, cx + s / 3, cy, bg);
    } else {               // a tick
        for (int d = -1; d <= 1; d++) { t.drawLine(cx - s, cy + d, cx - s / 3, cy + s * 2 / 3 + d, c); t.drawLine(cx - s / 3, cy + s * 2 / 3 + d, cx + s, cy - s * 2 / 3 + d, c); }
    }
}
void drawRemote(TFT_eSPI& t) {
    // The set behind it: deep blue, faint scan ribs, the channel's glow.
    for (int y = 0; y < H; y += 2) { const float k = (float)y / H; t.drawFastHLine(0, y, W, mix565(rgb(16, 12, 44), rgb(6, 4, 16), k)); t.drawFastHLine(0, y + 1, W, mix565(rgb(12, 10, 36), rgb(4, 3, 12), k)); }
    // The header: the show's name, the channel in a little green LCD.
    const int hh = SY(34);
    t.fillRect(0, 0, W, hh, C_INK); t.fillRect(0, hh, W, 2, C_PINK); t.fillRect(0, hh + 2, W, 1, mix565(C_PINK, C_INK, 0.6f));
    const uint8_t tc = sf(F_SHOUT, 20);
    sfNow(t, SX(12) + 2, (hh - sfCap(tc)) / 2 + 2, "HTP REMOTE", rgb(120, 0, 70), tc, 0, W);
    sfNow(t, SX(12), (hh - sfCap(tc)) / 2, "HTP REMOTE", C_WHITE, tc, 0, W);
    // NEXT, at the header's right end: the channel button, the skip.
    int nx, ny, nw, nh; remoteCell(REMOTE_NEXT, nx, ny, nw, nh);
    remoteKey(t, nx, ny, nw, nh, C_PINK, true);
    {   const int fh = nh - 3, cy = ny + fh / 2, s = SY(7), ix = nx + SX(14);
        t.fillTriangle(ix - s, cy - s, ix - s, cy + s, ix, cy, C_WHITE);
        t.fillTriangle(ix, cy - s, ix, cy + s, ix + s, cy, C_WHITE);
        t.fillRect(ix + s, cy - s, SX(3), 2 * s + 1, C_WHITE);
        const uint8_t xc = sf(F_SHOUT, 14);
        sfNow(t, ix + s + SX(9), cy - sfCap(xc) / 2, "NEXT", C_WHITE, xc, 0, W); }
    // The channel's little green LCD, between the name and NEXT, where it fits.
    const uint8_t lc = sf(F_ARCADE, 8); const int lw = sfW("CH 1337", lc) + SX(14), lh = sfCap(lc) + SY(10);
    const int lx = nx - SX(8) - lw, ly = (hh - lh) / 2;
    if (lx > SX(12) + sfW("HTP REMOTE", tc) + SX(8)) {
        t.fillRoundRect(lx, ly, lw, lh, 3, rgb(6, 30, 12)); t.drawRoundRect(lx, ly, lw, lh, 3, rgb(40, 120, 60));
        sfNow(t, lx + SX(7), ly + SY(5), "CH 1337", rgb(120, 255, 140), lc, 0, W);
    }
    // The segments, and what tapping does.
    const uint8_t hc = sf(F_NEWS, 11);
    sfNow(t, SX(10), SY(40), "SEGMENTS   TAP: ON > FAV > OFF", C_MUTE, hc, 0, W);
    const uint8_t nc = sf(F_ROUND, 12), pc = sf(F_ARCADE, 8);
    for (int i = 0; i < ShowMem::S_N + 5; i++) {
        int x, y, w, h; remoteCell(i, x, y, w, h);
        if (i < ShowMem::S_N) {
            const ShowMem::Pick p = ShowMem::pick((ShowMem::Seg)i);
            const uint16_t vc = p == ShowMem::P_FAV ? C_PINK : p == ShowMem::P_OFF ? rgb(90, 88, 120) : C_GRN;
            const char* val = p == ShowMem::P_FAV ? "FAV" : p == ShowMem::P_OFF ? "OFF" : "ON";
            remoteKey(t, x, y, w, h, p == ShowMem::P_OFF ? rgb(26, 24, 52) : rgb(38, 34, 92), p == ShowMem::P_FAV);
            const int fh = h - 3, cy = y + fh / 2;
            // its light
            if (p != ShowMem::P_OFF) t.fillCircle(x + SX(12), cy, SY(6), mix565(vc, rgb(38, 34, 92), 0.6f));
            t.fillCircle(x + SX(12), cy, SY(3) + 1, vc); t.drawPixel(x + SX(12) - 1, cy - 1, C_WHITE);
            const int pw = sfW(val, pc) + SX(10), ph = sfCap(pc) + SY(8), px = x + w - SX(6) - pw;
            const char* nm = sfW(REMOTE_SEG[i], nc) <= px - (x + SX(22)) - SX(4) ? REMOTE_SEG[i] : i == ShowMem::S_ADS ? "ADS" : REMOTE_SEG[i];
            sfNow(t, x + SX(22), cy - sfCap(nc) / 2, nm, p == ShowMem::P_OFF ? C_MUTE : C_WHITE, nc, 0, px - SX(3));
            t.fillRoundRect(px, cy - ph / 2, pw, ph, ph / 2, vc);
            sfNow(t, px + SX(5), cy - sfCap(pc) / 2, val, C_INK, pc, 0, W);
            continue;
        }
        const int k = i - ShowMem::S_N;
        const bool done = k == 4, movie = k == 3;
        const uint8_t q = ShowMem::speed(); const uint8_t m = ShowMem::sleepMin();
        const bool on = k == 0 ? ShowMem::sound() : k == 1 ? m != 0 : k == 2 ? q != 2 : !movie;
        const uint16_t body = done ? C_CYAN : movie ? rgb(150, 20, 40) : rgb(38, 34, 92);
        remoteKey(t, x, y, w, h, body, done);
        const uint16_t ic = done ? C_INK : on ? C_YEL : C_WHITE;
        const int fh = h - 3, icy = y + fh * 32 / 100;
        remoteIcon(t, k, x + w / 2, icy, SY(8), ic, body, on);
        static const char* NAME[5] = { "SOUND", "SLEEP", "SPEED", "MOVIE", "DONE" };
        char v[8] = "";
        if (k == 0) snprintf(v, sizeof v, "%s", on ? "ON" : "OFF");
        else if (k == 1) snprintf(v, sizeof v, m ? "%dM" : "OFF", m);
        else if (k == 2) snprintf(v, sizeof v, "%s", q == 1 ? "1/2X" : q == 3 ? "1.5X" : q == 4 ? "2X" : "1X");
        if (done) { const uint8_t dc = sf(F_SHOUT, 14); sfNow(t, x + w / 2 - sfW("DONE", dc) / 2, y + fh * 72 / 100 - sfCap(dc) / 2, "DONE", C_INK, dc, 0, W); continue; }
        const uint8_t sc = sf(F_NEWS, 10);
        if (movie) { sfNow(t, x + w / 2 - sfW("MOVIE", sc) / 2, y + fh * 74 / 100 - sfCap(sc) / 2, "MOVIE", C_WHITE, sc, 0, W); continue; }
        // the value under the name, where the key is too narrow for both on one line
        if (sfW(NAME[k], sc) + sfW(" ", sc) + sfW(v, sc) <= w - SX(6)) { char line[16]; snprintf(line, sizeof line, "%s %s", NAME[k], v); sfNow(t, x + w / 2 - sfW(line, sc) / 2, y + fh * 74 / 100 - sfCap(sc) / 2, line, on ? C_YEL : C_WHITE, sc, 0, W); }
        else sfNow(t, x + w / 2 - sfW(v, sc) / 2, y + fh * 74 / 100 - sfCap(sc) / 2, v, on ? C_YEL : C_WHITE, sc, 0, W);
    }
    const uint8_t fc = sf(F_NEWS, 9);
    const char* foot = "CLOSES BY ITSELF AFTER 15 SECONDS";
    sfNow(t, W / 2 - sfW(foot, fc) / 2, H - sfCap(fc) - SY(4), foot, rgb(110, 104, 160), fc, 0, W);
    sfNow(t, SX(8), H - sfCap(fc) - SY(4), "[sw]", s_swOn ? rgb(150, 146, 190) : rgb(34, 30, 70), fc, 0, W);
}
// A tap on the remote: cycle what was tapped. 1 when the remote closes,
// 2 for NEXT (close, and on to the next segment), 3 for MOVIE (close, and
// on to movie night), 4 for the hidden [sw], 0 otherwise.
int remoteTap(int px, int py, uint32_t now) {
    { int x, y, w, h; remoteSwCell(x, y, w, h); if (px >= x && px < x + w && py >= y && py < y + h) return 4; }   // the hidden [sw]
    for (int i = 0; i <= REMOTE_NEXT; i++) {
        int x, y, w, h; remoteCell(i, x, y, w, h);
        if (px < x || px >= x + w || py < y || py >= y + h) continue;
        if (i < ShowMem::S_N) { const ShowMem::Seg s = (ShowMem::Seg)i; ShowMem::setPick(s, (ShowMem::Pick)((ShowMem::pick(s) + 1) % 3)); }
        else if (i == ShowMem::S_N) ShowMem::setSound(!ShowMem::sound());
        else if (i == ShowMem::S_N + 1) {
            static const uint8_t M[4] = { 0, 30, 60, 90 }; uint8_t k = 0;
            for (uint8_t j = 0; j < 4; j++) if (M[j] == ShowMem::sleepMin()) k = j;
            const uint8_t m = M[(k + 1) % 4]; ShowMem::setSleepMin(m);
            s_sleepAt = m ? now + (uint32_t)m * 60000u : 0; s_sleepDue = false; s_sleepSignoff = false;
        }
        else if (i == ShowMem::S_N + 2) { const uint8_t q = ShowMem::speed(); ShowMem::setSpeed(q >= 4 ? 1 : q + 1); }
        else if (i == REMOTE_NEXT) return 2;
        else if (i == REMOTE_MOVIE) return 3;
        else return 1;
        return 0;
    }
    return 0;
}
