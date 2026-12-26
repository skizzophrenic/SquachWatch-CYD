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
    char ep[16]; snprintf(ep, sizeof ep, "EP %lu", (unsigned long)(ShowMem::episode() - 1));
    // the title keeps its size where it and the EP tag both fit; else it steps down, and the tag goes if it still has no room
    uint8_t psz = TS + 1; const int epw = tw(t, ep, TS) + 16;
    if (tw(t, "PREVIOUSLY ON HTP", psz) + epw > W) psz = TS;
    const bool showEp = tw(t, "PREVIOUSLY ON HTP", psz) + epw <= W;
    txt(t, 8, 4 + (psz < TS + 1 ? 4 : 0), "PREVIOUSLY ON HTP", C_YEL, psz);
    if (showEp) txtR(t, W - 8, 4 + 4 * TS, ep, C_MUTE, TS);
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
    // one size for every time on the page: down a notch when any name would not fit beside its time at the big one
    uint8_t tsz = TS + 1;
    for (int i = 0; i < 5; i++) {
        const char* tg = SL[i] == s_slot ? "ON NOW" : SL[i] == SL_FRIDAY ? "FRI" : nullptr;
        const int tgW = tg ? sfW(tg, lblCode(tg, SX(60))) + SX(10) : 0, tx0 = SX(12) + SX(22) + tw(t, "10 AM", TS + 1) + SX(10);
        const int rm = W - SX(12) - SX(18) - tgW - tx0;
        if (sfW(ROWS[i][1], lblCode(ROWS[i][1], rm, 14)) > rm) { tsz = TS; break; }
    }
    for (int i = 0; i < 5; i++) {
        const float k = out3(prog(segT, 150 + i * 150, 450 + i * 150)); if (k <= 0) continue;
        const bool on = SL[i] == s_slot, fri = SL[i] == SL_FRIDAY;
        const int y = top + i * rh, x = -W + (int)(W * k);
        cell(t, x + SX(12), y, W - SX(24), rh - 4, on ? C_PINK : C_CYAN, on);
        // the name takes the row, less only the tag this row has
        const int my = y + (rh - 4) / 2;
        const char* tag = on ? "ON NOW" : fri ? "FRI" : nullptr;
        int tagW = tag ? sfW(tag, lblCode(tag, SX(60))) + SX(10) : 0;
        const int tx = x + SX(22) + tw(t, "10 AM", tsz) + (tsz == TS + 1 ? SX(10) : SX(8));
        // the tag goes when the name still would not fit beside it
        if (sfW(ROWS[i][1], lblCode(ROWS[i][1], x + W - SX(18) - tagW - tx, 14)) > x + W - SX(18) - tagW - tx) { tag = nullptr; tagW = 0; }
        txt(t, x + SX(22), y + (rh - 4 - 8 * tsz) / 2, ROWS[i][0], on ? C_INK : C_CYAN, tsz);
        lblCut(t, tx, my, ROWS[i][1], on ? C_INK : C_WHITE, x + W - SX(18) - tagW - tx, 14);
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
        squachy(t, castHost(), W - SX(66), H - STRIP_H - 2, now, H > W ? 1.65f : 1.9f, true, VP::CHEER);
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
    squachy(t, castHost(), W - SX(58), H - STRIP_H - 2, now, H > W ? 1.65f : 2.0f, true, VP::HANDS_UP);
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
    if (segT + 2200 >= ms && ad < ShowMem::ADS_N) {
        char s[24]; snprintf(s, sizeof s, "%sAD %d OF %d", s_adNew ? "NEW! " : "", ShowMem::adsSeen(), ShowMem::ADS_N);
        const float k = out3(prog(segT + 2200 - ms, 0, 300));
        const int w = tw(t, s, TS) + 14, x = W - (int)(w * k);
        const int y = H - std::max((int)SY(17), 13) - 8 * TS - 10 - (ADS[ad].fmt == F_INFO ? SY(16) : 0);
        coverText(x, y, w, 8 * TS + 8); bar(t, x, y, w, 8 * TS + 8, C_INK); bar(t, x, y, 3, 8 * TS + 8, C_YEL); txt(t, x + 8, y + 4, s, C_YEL, TS);
    }
}
void segCollect(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_PURP, now);
    const bool all = ShowMem::secretUnlocked();
    bngC(t, W / 2, SY(4), all ? "ALL 23!" : "COMMERCIALS SEEN", C_YEL, TS > 1 ? BS::LG : BS::MD);
    const int top = SY(4) + bnH(TS > 1 ? BS::LG : BS::MD) + SY(6);
    const int cw = (W - SX(16)) / 8, chh = (H - top - 8 * TS - SY(16)) / 3;
    // Four at a time take the floor, a second each: all twenty-three at once
    // is nine frames a second on a CYD. The rest are ticked off.
    const int on = (int)(segT / 1000) % 6;
    for (int i = 0; i < ShowMem::ADS_N + 1; i++) {
        const int x = SX(8) + (i % 8) * cw, y = top + (i / 8) * chh;
        const bool secret = i == ShowMem::ADS_N, seen = secret ? all : ShowMem::adSeen((uint8_t)i);
        const bool lit = i / 4 == on;
        bar(t, x + 1, y + 1, cw - 2, chh - 2, secret && seen ? C_PINK : seen ? (lit ? rgb(80, 60, 160) : rgb(42, 38, 88)) : C_PANEL);
        if (seen && !secret && !lit) {
            const int q = cw / 13, mx = x + cw / 2 - q, my = y + chh / 2 + 2 * q;
            for (int k = 0; k <= q; k++) { t.drawLine(mx - 2 * q, my - 2 * q + k, mx, my + k, C_GRN); t.drawLine(mx, my + k, mx + 4 * q, my - 4 * q + k, C_GRN); }
        }
        else if (seen && !secret) squachy(t, wear(ADS[i].outfit), x + cw / 2, y + chh - 3, now, slim() ? 0.36f : 0.55f, false, VP::NONE);
        else txtC(t, x + cw / 2, y + chh / 2 - 4 * (TS + 1), secret && seen ? "*" : "?", secret && seen ? C_INK : C_LINE, TS + 1);
    }
    char s[40]; snprintf(s, sizeof s, all ? "A SECRET AD WILL NOW AIR." : "%d OF %d. KEEP WATCHING.", ShowMem::adsSeen(), ShowMem::ADS_N);
    bar(t, 0, H - SY(22), W, SY(22), C_INK); lblC(t, W / 2, H - SY(11), s, all ? C_PINK : C_MUTE, W - 16, 14);
    if (all) confetti(t, now, 30, H);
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
                    char up[18]; snprintf(up, sizeof up, "%s", tl && tl[0] ? tl : Plain::shortName(*near)); for (char* p = up; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
                    snprintf(line, sizeof line, "CLOSEST THING TO YOU? %s, AT %d dBm.", up, near->rssi); }
        else snprintf(line, sizeof line, "NOTHING NEAR YOU. JUST ME. YOU'RE WELCOME.");
    }
    else snprintf(line, sizeof line, "CHANNEL %d'S THE BUSIEST. STAY OFF IT. OKAY, BYE.", s_facts.c);
    // He hears it ring; Kittens picks up.
    if (segT < 1500) host(t, now, segT, 19, false, VP::LOOK_AROUND);
    else {   // on the right, clear of the board, standing on her caption
        const float sc = 1.15f * K;
        kittensTalking(t, W - (int)(KITTENS_FRONT_W * sc / 2) - SX(4), H - STRIP_H - SY(50), sc, line, (int32_t)((segT - 1500) % 2600), kitPer(line, 2300), now);
    }
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    if (segT < 1500) {
        phoneIcon(t, x + SX(30), y + SY(20), 2 * TS, true, now);
        if ((now / 300) & 1) { bar(t, x, y + SY(64), w, SY(22), C_RED); lbl(t, x + 6, y + SY(75), "CALLER ON LINE 1", C_WHITE, w - 12, 14); }
    } else {
        shearPanel(t, x, y, w, h, lean, PAL_DARK, C_CYAN, now);
        const int hh = 8 * TS + 8; shearBand(t, x, y, w, h, lean, 2, hh, C_CYAN);
        // on a narrow panel the board is narrower than its words: they drop a size, the layout stays
        const uint8_t cts = (narrowPanel() && tw(t, "YOU'RE ON THE AIR", TS) > w - lean - 14) ? 1 : TS;
        txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "YOU'RE ON THE AIR", C_INK, cts);
        txt(t, x + lean / 2 + 6, y + hh + 6, "CALLER: YOU", C_YEL, cts);
        const int wy = y + hh + 8 * TS + SY(22);
        for (int i = 0; i < (w - 16) / (4 + TS); i++) { const int a = 2 + (int)(fabsf(sinf(now / 90.0f + i * 0.7f)) * SY(12)); bar(t, x + lean / 3 + 8 + i * (4 + TS), wy - a / 2, 2 + TS, a, C_CYAN); }
        // The board: four lines, a hold light, the delay button.
        static const char* const LN[4] = { "LINE 1 * YOU", "LINE 2 * HOLD", "LINE 3 * HOLD", "LINE 4 * HOLD" };
        for (int i = 0; i < 4; i++) {
            const int ly = wy + SY(16) + i * (8 * TS + 3);
            if (ly + 8 * TS > y + h - 4) break;
            bar(t, x + lean / 4 + 8, ly + 2, 4 + TS, 4 + TS, i == 0 ? C_GRN : ((now / 400 + i) & 1) ? C_RED : rgb(58, 13, 20));
            txt(t, x + lean / 4 + 16 + TS * 2, ly, LN[i], C_TEXT, cts);
        }
    }
    if (segT < 1500) captionWide(t, anchorName(), C_PINK, line);
    else captionWide(t, "KITTENS", C_CYAN, line);
    if (segT > 1500) {
        const int dw = tw(t, "DUMP", TS) + 14; bar(t, W - dw - 6, 4, dw, 8 * TS + 8, C_RED); txt(t, W - dw + 1, 8, "DUMP", C_WHITE, TS);
        if (x + w + lean + 8 < W - tw(t, "7-SEC DELAY", 1) - 6) txtR(t, W - 6, 8 * TS + 16, "7-SEC DELAY", C_MUTE, 1);   // only where it is clear of the board
    }
    live(t, now, "LIVE", C_RED);
    strip(t, eng, now, "CALL-IN", "# LINES ARE OPEN  # " SHOW_K_CALLIN "  ", C_YEL);
}

// ---- off the air ---------------------------------------------------------------------------------
void segOffAir(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    static const uint16_t BARS[7] = { rgb(192, 192, 192), rgb(192, 192, 0), rgb(0, 192, 192), rgb(0, 192, 0), rgb(192, 0, 192), rgb(192, 0, 0), rgb(0, 0, 192) };
    const int bh = H * 62 / 100;
    for (int i = 0; i < 7; i++) t.fillRect(i * W / 7, 0, W / 7 + 1, bh, BARS[i]);
    t.fillRect(0, bh, W, H - bh, rgb(16, 16, 24));
    squachy(t, castHost(), W / 2, H - 4, now, 1.0f, false, VP::SLEEPY);
    // the bar is as wide as the words need (never less than before), and the words step down a size if the panel is too narrow for them
    uint8_t osz = TS + 1; while (osz > 1 && tw(t, "WE'RE OFF THE AIR", osz) > W - SX(16)) osz--;
    int obw = std::max((int)SX(240), tw(t, "WE'RE OFF THE AIR", osz) + 2 * (int)SX(12)); if (obw > W) obw = W;
    bar(t, W / 2 - obw / 2, SY(40), obw, 8 * osz * 2 + 20, C_INK);
    txtC(t, W / 2, SY(46), "WE'RE OFF THE AIR", C_WHITE, osz);
    txtC(t, W / 2, SY(46) + 8 * osz + 6, "GO TO BED.", C_YEL, osz);
    txt(t, W / 2 + SX(30) + (int)(sinf(now / 300.0f) * 4), H - SY(40) - (int)((now / 40) % 30), "Z", C_WHITE, TS + 1);
    char tm[12] = "3:00"; if (Clock::trusted()) Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr);
    txtR(t, W - 6, H - 8 * TS - 6, tm, C_MUTE, TS);
    (void)segT;
}

// ---- New Year's Eve, New Year's Day, and the show's birthday ----------------------------------------
void segNye(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_DARK, now);
    squachy(t, castHost(), W - SX(66), H - STRIP_H - 2, now, H > W ? 1.75f : 2.15f, true, s_hol == HO_NEWYEAR ? VP::CHEER : VP::LOOK_AROUND);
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
// The remote: a home page of four big buttons (SWT3K, our own movie night;
// MOVIES and GAMES, the card's; SHOWS, the news's six toggles on a page of
// their own) over a row of SOUND, SLEEP, SPEED, TEXT and DONE, with NEXT up
// in the header's right end: NEWSROOM, the way back, over movie night, and
// BACK on the SHOWS page, and MENU (the main Settings menu, the home
// screen's three lines) at its left end. Every one is thumb-sized.
constexpr int REMOTE_NEXT = ShowMem::S_N + 6, REMOTE_MOVIE = ShowMem::S_N + 3, REMOTE_TEXT = ShowMem::S_N + 4, REMOTE_FILMS = ShowMem::S_N + 7,
              REMOTE_GAMES = ShowMem::S_N + 8, REMOTE_DONE = ShowMem::S_N + 5, REMOTE_SHOWS = ShowMem::S_N + 9,
              REMOTE_MENU = ShowMem::S_N + 10, REMOTE_MODE = ShowMem::S_N + 11, REMOTE_MAIL = ShowMem::S_N + 12, REMOTE_TAPE = ShowMem::S_N + 13;
// MAIL joins the bottom row on a board with MESSAGES switched on.
bool remoteMail() {
#if SQUACH_MESH
    return Settings::messagesOn();
#else
    return false;
#endif
}
// The home page's bottom row, left to right.
int remoteRow(int* out) {
    int n = 0;
    for (int k = 0; k <= 2; k++) out[n++] = ShowMem::S_N + k;
    out[n++] = REMOTE_TEXT;
    if (remoteMail()) out[n++] = REMOTE_MAIL;
    out[n++] = REMOTE_DONE;
    return n;
}
// Every key on the page that's up, NEXT (or BACK) first.
int remoteKeys(int* out) {
    int n = 0;
    out[n++] = REMOTE_NEXT;
    out[n++] = REMOTE_MENU;
    out[n++] = REMOTE_MODE;
    if (s_showsPage) { for (int i = 0; i < ShowMem::S_N; i++) out[n++] = i; out[n++] = REMOTE_TAPE; return n; }
    out[n++] = REMOTE_MOVIE; out[n++] = REMOTE_FILMS; out[n++] = REMOTE_GAMES; out[n++] = REMOTE_SHOWS;
    n += remoteRow(out + n);
#if SQUACH_MESH
    // Mail waiting: its key comes first, where a board that steps with keys lands.
    if (remoteMail() && mailUnopened()) for (int i = 0; i < n; i++) if (out[i] == REMOTE_MAIL) { for (; i > 0; i--) out[i] = out[i - 1]; out[0] = REMOTE_MAIL; break; }
#endif
    return n;
}
bool remoteShown(int i) {
    int k[ShowMem::S_N + 14]; const int n = remoteKeys(k);
    for (int j = 0; j < n; j++) if (k[j] == i) return true;
    return false;
}
// The movie's text, off the remote's TEXT page, or the board's own until it
// is first set. Captions: 6x8 letters times ccZ(), 0 when they are off.
// The banter: bnLevel() 1 to 3, bnPx() its round face's cap height. The
// 2.8in tops both out at 2, or a line would hold too few words.
int ccMax() { return W >= 400 ? 3 : 2; }
int ccZ() { const int z = ShowMem::ccSize(); return z == 4 ? 0 : z < 1 ? (W >= 400 ? 2 : 1) : z > ccMax() ? ccMax() : z; }
// Where they sit, 0 to 2 (see ShowMem::ccPlace): the big panels start
// with both up top, the 2.8in with the banter on the seats.
#if defined(TAB5)
// The Tab5's film fills the screen down to the heads, so bubbles "up top" sat far from the seat that spoke (2026-12-21): on the seats.
int textPlace() { const int p = ShowMem::ccPlace(); return p < 1 || p > 3 ? 0 : p - 1; }
#else
int textPlace() { const int p = ShowMem::ccPlace(); return p < 1 || p > 3 ? (W >= 400 ? 2 : 0) : p - 1; }
#endif
int bnLevel() { const int z = ShowMem::bnSize(); return z < 1 ? 1 : z > ccMax() ? ccMax() : z; }
int bnPx() { const int z = bnLevel(); return W >= 400 ? (z == 1 ? 10 : z == 2 ? 14 : 18) : (z == 1 ? 10 : 12); }
void remoteCell(int i, int& x, int& y, int& w, int& h) {
    if (i == REMOTE_NEXT) { w = s_remoteMovie && !s_showsPage ? SX(128) : SX(96); h = SY(28); x = W - SX(8) - w; y = SY(2); return; }
    if (i == REMOTE_MENU) { w = SX(36); h = SY(28); x = SX(6); y = SY(2); return; }
    if (i == REMOTE_MODE) { w = SX(46); h = SY(28); x = SX(6) + SX(36) + SX(4); y = SY(2); return; }   // beside MENU: the main screen's MODE step
    if (i < ShowMem::S_N || i == REMOTE_TAPE) {   // the SHOWS page: three rows of two, and VHS LOOK across the foot
        const int rh = SY(44), slot = i == REMOTE_TAPE ? 6 : i;
        w = i == REMOTE_TAPE ? W - SX(16) : (W - SX(24)) / 2; h = rh - SY(5); x = SX(8) + (slot & 1) * (w + SX(8)); y = SY(41) + (slot >> 1) * rh; return;
    }
    const int th = SY(56), tg = SY(6), top = SY(44);
    const int tile = i == REMOTE_MOVIE ? 0 : i == REMOTE_FILMS ? 1 : i == REMOTE_GAMES ? 2 : i == REMOTE_SHOWS ? 3 : -1;
    if (tile >= 0) { w = (W - SX(24)) / 2; h = th; x = SX(8) + (tile & 1) * (w + SX(8)); y = top + (tile >> 1) * (th + tg); return; }
    int row[8]; const int n = remoteRow(row);   // the bottom row
    int slot = n - 1;
    for (int j = 0; j < n; j++) if (row[j] == i) slot = j;
    w = (W - SX(16) - (n - 1) * SX(6)) / n; h = SY(44); x = SX(8) + slot * (w + SX(6)); y = top + 2 * (th + tg) + SY(2);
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
    } else if (k == 4) {   // a caption box: two lines of text
        t.drawRect(cx - s, cy - s * 2 / 3, 2 * s + 1, s * 4 / 3 + 1, c);
        t.fillRect(cx - s + 3, cy - s / 4 - 1, s * 2 - 5, 2, c);
        t.fillRect(cx - s + 3, cy + s / 4, s + 1, 2, c);
    } else if (k == 5) {   // a little screen: where the captions (a bar) and the bubbles (a blob) sit
        const int p = textPlace(), x0 = cx - s, y0 = cy - s * 2 / 3, bw = 2 * s + 1, bh = s * 4 / 3 + 1;
        t.drawRect(x0, y0, bw, bh, c);
        const int capY = p == 1 ? y0 + bh - 5 : y0 + 2, bubY = p == 0 ? y0 + bh - 6 : p == 1 ? y0 + 2 : y0 + 6;
        t.fillRect(x0 + 3, capY, bw - 6, 2, c);
        t.fillRoundRect(x0 + bw / 2 - 1, bubY, s - 1, 4, 1, C_YEL);
    } else if (k == 6) {   // a game pad: a cross and two buttons
        t.fillRoundRect(cx - s, cy - s / 2, 2 * s + 1, s + 1, s / 3, c);
        t.fillRect(cx - s * 2 / 3, cy - 1, s / 2, 3, bg); t.fillRect(cx - s * 2 / 3 + s / 4 - 1, cy - s / 4 - 1, 3, s / 2 + 2, bg);
        t.fillCircle(cx + s / 3, cy + 1, 1, bg); t.fillCircle(cx + s * 2 / 3, cy - 2, 1, bg);
    } else if (k == 7) {   // an SD card: the films on it
        const int x0 = cx - s * 2 / 3, y0 = cy - s, cw = s * 4 / 3 + 1, ch = 2 * s + 1, n = s / 2;
        t.fillRect(x0, y0 + n, cw, ch - n, c); t.fillRect(x0 + n, y0, cw - n, n + 1, c);
        t.fillTriangle(x0, y0 + n, x0 + n, y0, x0 + n, y0 + n, c);
        for (int i = 0; i < 3; i++) t.fillRect(x0 + n + 1 + i * (s / 3 + 1), y0 + 1, s / 4 > 1 ? s / 4 : 1, n, bg);
    } else if (k == 10) {  // a list: three rows, each with its light
        for (int r = -1; r <= 1; r++) { const int yy = cy + r * s * 2 / 3; t.fillCircle(cx - s + 2, yy, 2, r == 0 ? C_PINK : C_GRN); t.fillRect(cx - s + 7, yy - 1, 2 * s - 7, 3, c); }
    } else {               // a tick
        for (int d = -1; d <= 1; d++) { t.drawLine(cx - s, cy + d, cx - s / 3, cy + s * 2 / 3 + d, c); t.drawLine(cx - s / 3, cy + s * 2 / 3 + d, cx + s, cy - s * 2 / 3 + d, c); }
    }
}
// The bottom row's keys: SOUND (still BETA), SLEEP, SPEED, TEXT, DONE.
void remoteRowKey(TFT_eSPI& t, int i) {
    int x, y, w, h; remoteCell(i, x, y, w, h);
#if SQUACH_MESH
    if (i == REMOTE_MAIL) {   // an envelope, pink with its count while there is something unopened
        mailSync();
        const uint32_t un = mailUnopened(); const uint16_t body = un ? C_PINK : rgb(38, 34, 92), ic = C_WHITE;
        remoteKey(t, x, y, w, h, body, un != 0);
        const int fh = h - 3, cx = x + w / 2, cy = y + fh * 32 / 100, s = SY(8);
        t.drawRect(cx - s, cy - s * 2 / 3, 2 * s + 1, s * 4 / 3 + 1, ic);
        t.drawLine(cx - s, cy - s * 2 / 3, cx, cy + s / 5, ic); t.drawLine(cx + s, cy - s * 2 / 3, cx, cy + s / 5, ic);
        char v[12]; if (un) snprintf(v, sizeof v, "MAIL %u", (unsigned)(un > 9 ? 9 : un)); else snprintf(v, sizeof v, "MAIL");
        uint8_t sc = sfFit(F_NEWS, v, w - SX(4), 10);
        if (sfW(v, sc) > w - 2) { snprintf(v, sizeof v, un ? "%u" : "", (unsigned)(un > 9 ? 9 : un)); sc = sf(F_NEWS, 10); }   // too narrow for the word: the count
        sfNow(t, cx - sfW(v, sc) / 2, y + fh * 74 / 100 - sfCap(sc) / 2, v, ic, sc, 0, W);
        return;
    }
#endif
    const int k = i - ShowMem::S_N;
    const bool done = k == 5, cc = k == 4;
    const uint8_t q = ShowMem::speed(); const uint8_t m = ShowMem::sleepMin();
    const bool on = k == 0 ? ShowMem::sound() : k == 1 ? m != 0 : k == 2 ? q != 2 : true;
    const uint16_t body = done ? C_CYAN : rgb(38, 34, 92);
    remoteKey(t, x, y, w, h, body, done);
    const uint16_t ic = done ? C_INK : on && !cc ? C_YEL : C_WHITE;
    const int fh = h - 3, icy = y + fh * 32 / 100;
    remoteIcon(t, done ? 9 : k, x + w / 2, icy, SY(8), ic, body, on);
    if (done) { const uint8_t dc = w < 40 ? sfFit(F_NEWS, "DONE", w - 2, 10) : sfFit(F_SHOUT, "DONE", w - SX(4), 14); if (sfW("DONE", dc) <= w - 2) sfNow(t, x + w / 2 - sfW("DONE", dc) / 2, y + fh * 72 / 100 - sfCap(dc) / 2, "DONE", C_INK, dc, 0, W); return; }
    static const char* const NAME[5] = { "SOUND", "SLEEP", "SPEED", "", "TEXT" };
    char v[8] = "";
    if (k == 0) snprintf(v, sizeof v, "%s", on ? "ON" : "OFF");
    else if (k == 1) snprintf(v, sizeof v, m ? "%dM" : "OFF", m);
    else if (k == 2) snprintf(v, sizeof v, "%s", q == 1 ? "1/2X" : q == 3 ? "1.5X" : q == 4 ? "2X" : "1X");
    const uint8_t sc = sf(F_NEWS, 10);
    const int ly = y + fh * 74 / 100 - sfCap(sc) / 2;
    if (cc) { const uint8_t tc = sfFit(F_NEWS, NAME[k], w - SX(4), 10); if (sfW(NAME[k], tc) <= w - 2) sfNow(t, x + w / 2 - sfW(NAME[k], tc) / 2, ly, NAME[k], C_WHITE, tc, 0, W); }
    else if (sfW(NAME[k], sc) + sfW(" ", sc) + sfW(v, sc) <= w - SX(6)) { char line[16]; snprintf(line, sizeof line, "%s %s", NAME[k], v); sfNow(t, x + w / 2 - sfW(line, sc) / 2, ly, line, on ? C_YEL : C_WHITE, sc, 0, W); }
    else sfNow(t, x + w / 2 - sfW(v, sc) / 2, ly, v, on ? C_YEL : C_WHITE, sc, 0, W);
    if (k == 0) {   // the speaker's sounds are new: a little BETA tag in the key's corner
        const uint8_t bc = sf(F_ARCADE, 8); const int bw = sfW("BETA", bc) + SX(6), bh = sfCap(bc) + SY(4);
        int bx = x + w - bw + SX(3); const int by = y - bh / 2; if (bx < SX(2)) bx = SX(2);   // hung over the key's top corner, clear of the speaker
        t.fillRoundRect(bx, by, bw, bh, 2, C_PINK); t.drawRoundRect(bx, by, bw, bh, 2, C_INK);
        sfNow(t, bx + SX(3), by + SY(2), "BETA", C_INK, bc, 0, W);
    }
}
// A big button on the home page: its picture, its name, what it does.
void remoteTile(TFT_eSPI& t, int i) {
    int x, y, w, h; remoteCell(i, x, y, w, h);
    const bool films = i == REMOTE_FILMS, games = i == REMOTE_GAMES;
    const bool empty = (films && !s_remoteFilmN) || (games && !s_remoteGameN);
    const uint16_t body = empty ? rgb(30, 28, 56) : i == REMOTE_MOVIE ? rgb(150, 20, 40) : films ? rgb(150, 70, 0) : games ? rgb(20, 110, 70) : rgb(38, 34, 92);
    remoteKey(t, x, y, w, h, body, !empty && i != REMOTE_SHOWS);
    const int fh = h - 3, cy = y + fh / 2, s = SY(10), ix = x + SX(24);
    const uint16_t ic = empty ? rgb(90, 86, 130) : C_WHITE;
    remoteIcon(t, i == REMOTE_MOVIE ? 3 : films ? 7 : games ? 6 : 10, ix, cy, s, ic, body, true);
    const char* nm = i == REMOTE_MOVIE ? "SWT3K" : films ? "MOVIES" : games ? "GAMES" : "SHOWS";
    char sub[24];
    if (films) { if (s_remoteFilmN) snprintf(sub, sizeof sub, "%d ON THE CARD", s_remoteFilmN); else snprintf(sub, sizeof sub, "NONE ON THE CARD"); }
    else if (games) { if (s_remoteGameN) snprintf(sub, sizeof sub, "%d TO PLAY", s_remoteGameN); else snprintf(sub, sizeof sub, "NONE ON THE CARD"); }
    else snprintf(sub, sizeof sub, "%s", i == REMOTE_MOVIE ? "OUR MOVIE NIGHT" : "ON / FAV / OFF");
    const int tx = x + SX(44), tw = x + w - SX(4) - tx, gap = SY(4);
    const uint8_t nc = sfFit(F_SHOUT, nm, tw, 16);
    uint8_t sc = sfFit(F_NEWS, sub, tw, 9);
    if (sfW(sub, sc) > tw) {   // a narrow panel: the short wording
        if (films) { if (s_remoteFilmN) snprintf(sub, sizeof sub, "%d ON CARD", s_remoteFilmN); else snprintf(sub, sizeof sub, "NONE ON CARD"); }
        else if (games) { if (s_remoteGameN) snprintf(sub, sizeof sub, "%d TO PLAY", s_remoteGameN); else snprintf(sub, sizeof sub, "NONE ON CARD"); }
        else snprintf(sub, sizeof sub, "%s", i == REMOTE_MOVIE ? "MOVIE NIGHT" : "ON/FAV/OFF");
        sc = sfFit(F_NEWS, sub, tw, 9);
    }
    const int tot = sfCap(nc) + gap + sfCap(sc), ty = cy - tot / 2;
    sfNow(t, tx, ty, nm, empty ? rgb(110, 106, 150) : C_WHITE, nc, 0, tx + tw);
    sfNow(t, tx, ty + sfCap(nc) + gap, sub, empty ? rgb(90, 86, 130) : C_YEL, sc, 0, tx + tw);
}
void drawRemote(TFT_eSPI& t) {
    // The set behind it: deep blue, faint scan ribs, the channel's glow.
    for (int y = 0; y < H; y += 2) { const float k = (float)y / H; t.drawFastHLine(0, y, W, mix565(rgb(16, 12, 44), rgb(6, 4, 16), k)); t.drawFastHLine(0, y + 1, W, mix565(rgb(12, 10, 36), rgb(4, 3, 12), k)); }
    // The header: the show's name (or SHOWS), the channel in a little green LCD.
    const int hh = SY(34);
    t.fillRect(0, 0, W, hh, C_INK); t.fillRect(0, hh, W, 2, C_PINK); t.fillRect(0, hh + 2, W, 1, mix565(C_PINK, C_INK, 0.6f));
    // MENU at the left end: three lines, the home screen's way to Settings.
    int mx, my, mw, mh; remoteCell(REMOTE_MENU, mx, my, mw, mh);
    remoteKey(t, mx, my, mw, mh, rgb(38, 34, 92), false);
    {   const int fh = mh - 3, cx = mx + mw / 2, bw = SX(16), bh = SY(3) > 2 ? SY(3) : 2, gap = SY(5);
        for (int k = -1; k <= 1; k++) t.fillRect(cx - bw / 2, my + fh / 2 + k * gap - bh / 2, bw, bh, C_WHITE); }
    // MODE beside it: the step the bottom bar's MODE chip takes, from the remote.
    int ox, oy, ow, oh; remoteCell(REMOTE_MODE, ox, oy, ow, oh);
    remoteKey(t, ox, oy, ow, oh, rgb(38, 34, 92), false);
    {   const char* ml = "MODE"; const uint8_t mc = sfFit(F_SHOUT, ml, ow - SX(6), 14);
        sfNow(t, ox + (ow - sfW(ml, mc)) / 2, oy + (oh - 3 - sfCap(mc)) / 2, ml, C_WHITE, mc, 0, W); }
    const int tx = ox + ow + SX(8);
    // the name steps down to the room before NEXT, then drops HTP on a narrow panel
    int qx, qy, qw, qh; remoteCell(REMOTE_NEXT, qx, qy, qw, qh);
    const char* title = s_showsPage ? "SHOWS" : "HTP REMOTE";
    uint8_t tc = sfFit(F_SHOUT, title, qx - SX(6) - tx, 20);
    if (!s_showsPage && sfW(title, tc) > qx - SX(6) - tx) { title = "REMOTE"; tc = sfFit(F_SHOUT, title, qx - SX(6) - tx, 20); }
    sfNow(t, tx + 2, (hh - sfCap(tc)) / 2 + 2, title, rgb(120, 0, 70), tc, 0, W);
    sfNow(t, tx, (hh - sfCap(tc)) / 2, title, C_WHITE, tc, 0, W);
    // NEXT, at the header's right end: the channel button, the skip (NEWSROOM
    // over movie night, BACK on the SHOWS page).
    int nx, ny, nw, nh; remoteCell(REMOTE_NEXT, nx, ny, nw, nh);
    remoteKey(t, nx, ny, nw, nh, C_PINK, true);
    {   const int fh = nh - 3, cy = ny + fh / 2, s = SY(7), ix = nx + SX(14);
        const char* nl = s_showsPage ? "BACK" : s_remoteMovie ? "NEWSROOM" : "NEXT";
        if (s_showsPage) {   // a back arrow
            t.fillTriangle(ix - s, cy, ix, cy - s, ix, cy + s, C_WHITE); t.fillRect(ix, cy - s / 3, s, 2 * s / 3 + 1, C_WHITE);
        } else if (s_remoteMovie) {   // NEWSROOM: a little TV, its rabbit ears up
            t.drawRect(ix - s, cy - s / 2, 2 * s + 1, s * 3 / 2, C_WHITE); t.drawRect(ix - s + 1, cy - s / 2 + 1, 2 * s - 1, s * 3 / 2 - 2, C_WHITE);
            t.fillRect(ix - s + 4, cy - s / 2 + 4, 2 * s - 7, s * 3 / 2 - 8, C_CYAN);
            t.drawLine(ix, cy - s / 2, ix - s / 2, cy - s - 2, C_WHITE); t.drawLine(ix, cy - s / 2, ix + s / 2, cy - s - 2, C_WHITE);
        } else {
            t.fillTriangle(ix - s, cy - s, ix - s, cy + s, ix, cy, C_WHITE);
            t.fillTriangle(ix, cy - s, ix, cy + s, ix + s, cy, C_WHITE);
            t.fillRect(ix + s, cy - s, SX(3), 2 * s + 1, C_WHITE);
        }
        uint8_t xc = sf(F_SHOUT, 14);
        if (sfW(nl, xc) > nx + nw - (ix + s + SX(9)) - SX(6)) xc = sf(F_SHOUT, 11);
        sfNow(t, ix + s + SX(9), cy - sfCap(xc) / 2, nl, C_WHITE, xc, 0, W); }
    // The channel's little green LCD, between the name and NEXT, where it fits.
    const uint8_t lc = sf(F_ARCADE, 8); const int lw = sfW("CH 1337", lc) + SX(14), lh = sfCap(lc) + SY(10);
    const int lx = nx - SX(8) - lw, ly = (hh - lh) / 2;
    if (lx > tx + sfW(title, tc) + SX(8)) {
        t.fillRoundRect(lx, ly, lw, lh, 3, rgb(6, 30, 12)); t.drawRoundRect(lx, ly, lw, lh, 3, rgb(40, 120, 60));
        sfNow(t, lx + SX(7), ly + SY(5), "CH 1337", rgb(120, 255, 140), lc, 0, W);
    }
    const uint8_t fc = sf(F_NEWS, 9);
    if (s_showsPage) {   // the news's own bits, then the picture's
        const uint8_t nc = sf(F_ROUND, 12), pc = sf(F_ARCADE, 8);
        for (int i = 0; i < ShowMem::S_N; i++) {
            int x, y, w, h; remoteCell(i, x, y, w, h);
            const ShowMem::Pick p = ShowMem::pick((ShowMem::Seg)i);
            const uint16_t vc = p == ShowMem::P_FAV ? C_PINK : p == ShowMem::P_OFF ? rgb(90, 88, 120) : C_GRN;
            const char* val = p == ShowMem::P_FAV ? "FAV" : p == ShowMem::P_OFF ? "OFF" : "ON";
            remoteKey(t, x, y, w, h, p == ShowMem::P_OFF ? rgb(26, 24, 52) : rgb(38, 34, 92), p == ShowMem::P_FAV);
            const int fh = h - 3, cy = y + fh / 2;
            if (p != ShowMem::P_OFF) t.fillCircle(x + SX(12), cy, SY(6), mix565(vc, rgb(38, 34, 92), 0.6f));
            t.fillCircle(x + SX(12), cy, SY(3) + 1, vc); t.drawPixel(x + SX(12) - 1, cy - 1, C_WHITE);
            const int pw = sfW(val, pc) + SX(10), ph = sfCap(pc) + SY(8), px = x + w - SX(6) - pw;
            const int nroom = px - (x + SX(22)) - SX(4);
            const char* nm = sfW(REMOTE_SEG[i], nc) <= nroom ? REMOTE_SEG[i] : i == ShowMem::S_ADS ? "ADS" : REMOTE_SEG[i];
            // a narrow panel: the name steps down a size, and is cut with dots only if it still does not fit
            const uint8_t nk = sfFit(F_ROUND, nm, nroom, 12); char nb[24];
            sfNow(t, x + SX(22), cy - sfCap(nk) / 2, lblClip(nb, sizeof nb, nm, nk, nroom), p == ShowMem::P_OFF ? C_MUTE : C_WHITE, nk, 0, px - SX(3));
            t.fillRoundRect(px, cy - ph / 2, pw, ph, ph / 2, vc);
            sfNow(t, px + SX(5), cy - sfCap(pc) / 2, val, C_INK, pc, 0, W);
        }
        {   // VHS LOOK: the tape over the whole show, on or off
            int x, y, w, h; remoteCell(REMOTE_TAPE, x, y, w, h);
            const bool on = ShowMem::tape(); const char* val = on ? "ON" : "OFF";
            const uint16_t body = on ? rgb(24, 74, 92) : rgb(38, 34, 92), vc = on ? C_CYAN : rgb(90, 88, 120);
            remoteKey(t, x, y, w, h, body, false);
            const int fh = h - 3, cy = y + fh / 2, s = SY(8), ix = x + (SX(16) > s + 4 ? SX(16) : s + 4), tx0 = ix + s + SX(8);
            // a cassette: its label and its two reels
            t.fillRoundRect(ix - s, cy - s * 2 / 3, 2 * s + 1, s * 4 / 3 + 1, 2, on ? C_WHITE : C_MUTE);
            t.fillRect(ix - s + 2, cy - s / 3, 2 * s - 3, s * 2 / 3 + 1, body);
            for (int k = -1; k <= 1; k += 2) t.fillCircle(ix + k * s / 2, cy, s / 4, on ? C_WHITE : C_MUTE);
            const int pw = sfW(val, pc) + SX(10), ph = sfCap(pc) + SY(8), px = x + w - SX(6) - pw;
            const uint8_t vk = sfFit(F_ROUND, "VHS LOOK", px - SX(3) - tx0, 12);
            sfNow(t, tx0, cy - sfCap(vk) / 2, "VHS LOOK", on ? C_WHITE : C_MUTE, vk, 0, px - SX(3));
            const char* say = "LINES, WOBBLE, GLITCHES"; const uint8_t kc = sf(F_NEWS, 9); const int sx = tx0 + sfW("VHS LOOK", vk) + SX(10);
            if (sx + sfW(say, kc) <= px - SX(6)) sfNow(t, sx, cy - sfCap(kc) / 2, say, rgb(150, 160, 200), kc, 0, px);
            t.fillRoundRect(px, cy - ph / 2, pw, ph, ph / 2, vc);
            sfNow(t, px + SX(5), cy - sfCap(pc) / 2, val, C_INK, pc, 0, W);
        }
    } else {
        remoteTile(t, REMOTE_MOVIE); remoteTile(t, REMOTE_FILMS); remoteTile(t, REMOTE_GAMES); remoteTile(t, REMOTE_SHOWS);
        int row[8]; const int n = remoteRow(row);
        for (int j = 0; j < n; j++) remoteRowKey(t, row[j]);
    }
    const bool packHint = s_packHintAt && (uint32_t)(millis() - s_packHintAt) < 6000u;
    const char* foot = packHint ? "NO PACK ON THE CARD. GET IT AT SQUACHWATCH.COM" : s_showsPage ? SHOW_K_TAP ": ON > FAV > OFF.   FAV MEANS MORE OF IT." : "CLOSES BY ITSELF AFTER 15 SECONDS";
    {   // centred, but never over the hidden [sw] in the corner
        const int minX = SX(8) + sfW("[sw]", fc) + SX(6);
        uint8_t kc = fc; int fx = W / 2 - sfW(foot, kc) / 2;
        if (fx < minX) {
            kc = sfFit(F_NEWS, foot, W - minX - SX(4), 9);
            if (sfW(foot, kc) > W - minX - SX(4)) { foot = packHint ? "GET IT: SQUACHWATCH.COM" : s_showsPage ? SHOW_K_TAP ": ON > FAV > OFF" : "CLOSES IN 15 SECONDS"; kc = sfFit(F_NEWS, foot, W - minX - SX(4), 9); }
            fx = W / 2 - sfW(foot, kc) / 2; if (fx < minX) fx = minX;
        }
        sfNow(t, fx, H - sfCap(kc) - SY(4), foot, packHint ? C_YEL : rgb(110, 104, 160), kc, 0, W);
    }
    sfNow(t, SX(8), H - sfCap(fc) - SY(4), "[sw]", s_swOn ? rgb(150, 146, 190) : rgb(34, 30, 70), fc, 0, W);
}
// ---- NOW SHOWING: the films and games on the SD card, from the remote's FILMS ------------------------
// Two tabs (FILMS and GAMES) when the card has both; one key per film or
// game on the tab (its title and year), SURPRISE ME last (one of them at
// random), and BACK where NEXT is.
// More than fit: fixed-height rows a page at a time, with PREV / PAGE n OF m /
// MORE along the foot (the page resets on a new tab or a fresh open).
constexpr int PICK_BACK = -2, PICK_ANY = -3, PICK_TAB0 = -4, PICK_TAB1 = -5, PICK_PREV = -6, PICK_MORE = -7;
bool pickShown(int i) { return (s_pickList[i].game ? 1 : 0) == s_pickTab; }
bool pickTabs() { return s_remoteFilmN && s_remoteGameN; }   // the list holds one tab at a time: ask the card's counts
// rows on this tab (its films or games, then SURPRISE ME), how many a page holds, and how many pages
void pickPaging(int& rows, int& per, int& pages) {
    int shown = 0; for (int j = 0; j < s_pickN; j++) shown += pickShown(j);
    rows = shown + 1;
    const int top = pickTabs() ? SY(74) : SY(44);
    if ((H - top - SY(16)) / rows >= SY(32)) { per = rows; pages = 1; return; }   // they all fit at a tappable size
    per = (H - top - SY(40)) / SY(36); if (per < 1) per = 1;
    pages = (rows + per - 1) / per;
}
void pickerCell(int i, int& x, int& y, int& w, int& h) {
    if (i == PICK_BACK) { w = SX(96); h = SY(28); x = W - SX(8) - w; y = SY(2); return; }
    const bool tabs = pickTabs();
    if (i == PICK_TAB0 || i == PICK_TAB1) { w = (W - SX(24)) / 2; h = SY(26); x = SX(8) + (i == PICK_TAB1) * (w + SX(8)); y = SY(42); return; }
    int rows, per, pages; pickPaging(rows, per, pages);
    if (i == PICK_PREV || i == PICK_MORE) {   // the page keys, either end of the foot
        if (pages < 2) { x = y = w = h = 0; return; }
        w = SX(84); h = SY(28); y = H - h - SY(4); x = i == PICK_PREV ? SX(8) : W - SX(8) - w; return;
    }
    int shown = 0, k = 0;
    for (int j = 0; j < s_pickN; j++) if (pickShown(j)) { if (j == i) k = shown; shown++; }
    if (i == PICK_ANY) k = shown;
    const int top = tabs ? SY(74) : SY(44), gap = SY(5);
    int rh;
    if (pages < 2) { rh = (H - top - SY(16)) / rows; if (rh > SY(40)) rh = SY(40); }
    else {
        rh = SY(36);
        if (s_pickPage >= pages) s_pickPage = pages - 1;
        if (k / per != s_pickPage) { x = y = w = h = 0; return; }   // on another page
        k %= per;
    }
    w = W - SX(16); h = rh - gap; x = SX(8); y = top + k * rh;
}
void drawPicker(TFT_eSPI& t, uint32_t now) {
    for (int y = 0; y < H; y += 2) { const float k = (float)y / H; t.drawFastHLine(0, y, W, mix565(rgb(40, 6, 16), rgb(10, 2, 6), k)); t.drawFastHLine(0, y + 1, W, mix565(rgb(32, 4, 12), rgb(8, 2, 4), k)); }
    const int hh = SY(34);
    t.fillRect(0, 0, W, hh, C_INK); t.fillRect(0, hh, W, 2, C_YEL); t.fillRect(0, hh + 2, W, 1, mix565(C_YEL, C_INK, 0.6f));
    // the marquee's bulbs along the header's foot, chasing
    for (int x = SX(6), n = 0; x < W; x += SX(12), n++) t.fillCircle(x, hh + 1, 1, ((n + now / 250) % 3) ? rgb(120, 90, 20) : C_YEL);
    int bkx, bky, bkw, bkh; pickerCell(PICK_BACK, bkx, bky, bkw, bkh);
    const char* ttl = "NOW SHOWING";   // steps down to the room before BACK, then SHOWING alone
    uint8_t tc = sfFit(F_SHOUT, ttl, bkx - SX(6) - SX(12), 20);
    if (sfW(ttl, tc) > bkx - SX(6) - SX(12)) { ttl = "SHOWING"; tc = sfFit(F_SHOUT, ttl, bkx - SX(6) - SX(12), 20); }
    sfNow(t, SX(12) + 2, (hh - sfCap(tc)) / 2 + 2, ttl, rgb(110, 70, 0), tc, 0, W);
    sfNow(t, SX(12), (hh - sfCap(tc)) / 2, ttl, C_YEL, tc, 0, W);
    {   int x, y, w, h; pickerCell(PICK_BACK, x, y, w, h);
        remoteKey(t, x, y, w, h, C_PINK, true);
        const uint8_t xc = sf(F_SHOUT, 14); const int fh = h - 3;
        sfNow(t, x + w / 2 - sfW("BACK", xc) / 2, y + fh / 2 - sfCap(xc) / 2, "BACK", C_WHITE, xc, 0, W); }
    if (pickTabs()) for (int tb = 0; tb < 2; tb++) {   // FILMS | GAMES
        int x, y, w, h; pickerCell(tb ? PICK_TAB1 : PICK_TAB0, x, y, w, h);
        const bool on = s_pickTab == tb;
        remoteKey(t, x, y, w, h, on ? C_YEL : rgb(38, 34, 92), on);
        const uint8_t xc = sf(F_SHOUT, 14); const int fh = h - 3; const char* nm = tb ? "GAMES" : "MOVIES";
        sfNow(t, x + w / 2 - sfW(nm, xc) / 2, y + fh / 2 - sfCap(xc) / 2, nm, on ? C_INK : C_WHITE, xc, 0, W);
    }
    const uint8_t nc = sf(F_ROUND, 12), pc = sf(F_ARCADE, 8), sc = sf(F_NEWS, 9);
    for (int i = 0; i <= s_pickN; i++) {
        const bool any = i == s_pickN;
        if (!any && !pickShown(i)) continue;
        int x, y, w, h; pickerCell(any ? PICK_ANY : i, x, y, w, h);
        if (h <= 0) continue;                       // on another page
        const uint16_t body = any ? rgb(38, 34, 92) : rgb(150, 20, 40);
        remoteKey(t, x, y, w, h, body, false);
        const int fh = h - 3, cy = y + fh / 2, s = fh * 28 / 100 > SY(8) ? SY(8) : fh * 28 / 100;
        remoteIcon(t, any ? 2 : s_pickList[i].game ? 6 : 3, x + SX(18), cy, s, any ? C_CYAN : C_YEL, body, false);
        const char* nm = any ? "SURPRISE ME" : s_pickList[i].title;
        const char* yr = any ? "" : s_pickList[i].year;
        int right = x + w - SX(8);
        if (yr[0]) {   // the year in a little pill at the key's right end
            const int pw = sfW(yr, pc) + SX(10), ph = sfCap(pc) + SY(8), px = right - pw;
            t.fillRoundRect(px, cy - ph / 2, pw, ph, ph / 2, C_YEL);
            sfNow(t, px + SX(5), cy - sfCap(pc) / 2, yr, C_INK, pc, 0, W);
            right = px - SX(6);
        } else if (any) {
            const char* sub = s_pickTab ? "ANY GAME" : "ANY MOVIE";
            sfNow(t, right - sfW(sub, sc), cy - sfCap(sc) / 2, sub, rgb(150, 146, 190), sc, 0, W);
            right -= sfW(sub, sc) + SX(6);
        }
        const int nroom = right - (x + SX(34)); char nb[40];
        const uint8_t nk = sfFit(F_ROUND, nm, nroom, 12);   // a long title steps down, then is cut with dots
        sfNow(t, x + SX(34), cy - sfCap(nk) / 2, lblClip(nb, sizeof nb, nm, nk, nroom), C_WHITE, nk, 0, right);
    }
    const uint8_t fc = sf(F_NEWS, 9);
    int rows, per, pages; pickPaging(rows, per, pages);
    if (pages > 1) {   // PREV / PAGE n OF m / MORE
        for (int c : { PICK_PREV, PICK_MORE }) {
            int x, y, w, h; pickerCell(c, x, y, w, h);
            const bool live = c == PICK_PREV ? s_pickPage > 0 : s_pickPage < pages - 1;
            remoteKey(t, x, y, w, h, live ? rgb(38, 34, 92) : rgb(24, 20, 48), false);
            const uint8_t xc = sf(F_SHOUT, 14); const int fh = h - 3; const char* nm = c == PICK_PREV ? "PREV" : "MORE";
            sfNow(t, x + w / 2 - sfW(nm, xc) / 2, y + fh / 2 - sfCap(xc) / 2, nm, live ? C_WHITE : rgb(70, 66, 110), xc, 0, W);
        }
        char pg[24]; snprintf(pg, sizeof pg, "PAGE %d OF %d", s_pickPage + 1, pages);
        int x, y, w, h; pickerCell(PICK_PREV, x, y, w, h);
        sfNow(t, W / 2 - sfW(pg, fc) / 2, y + (h - 3) / 2 - sfCap(fc) / 2, pg, rgb(150, 146, 190), fc, 0, W);
        return;
    }
    const char* foot = s_pickTab ? "GAMES: YOU PICK WHAT HAPPENS" : "MOVIES FROM THE SD CARD'S THEATER FOLDER";
    sfNow(t, W / 2 - sfW(foot, fc) / 2, H - sfCap(fc) - SY(4), foot, rgb(150, 110, 120), fc, 0, W);
}
// A tap on NOW SHOWING: a film's number, PICK_ANY, PICK_BACK, or -1.
int pickerTap(int px, int py) {
    int x, y, w, h;
    pickerCell(PICK_BACK, x, y, w, h); if (px >= x && px < x + w && py >= y && py < y + h) return PICK_BACK;
    if (pickTabs()) for (int c : { PICK_TAB0, PICK_TAB1 }) { pickerCell(c, x, y, w, h); if (px >= x && px < x + w && py >= y && py < y + h) return c; }
    for (int c : { PICK_PREV, PICK_MORE }) { pickerCell(c, x, y, w, h); if (h > 0 && px >= x && px < x + w && py >= y - SY(2) && py < y + h + SY(2)) return c; }
    for (int i = 0; i <= s_pickN; i++) {
        const int c = i == s_pickN ? PICK_ANY : i;
        if (c >= 0 && !pickShown(c)) continue;
        pickerCell(c, x, y, w, h);
        if (h <= 0) continue;
        if (px >= x && px < x + w && py >= y - SY(2) && py < y + h + SY(2)) return c;
    }
    return -1;
}
// ---- MOVIE TEXT: the remote's TEXT key -------------------------------------------------------
// Three keys, each tap the next choice: the captions' size (or off), the
// banter bubbles' size, and where the two sit. BACK where NEXT is.
constexpr int TXT_BACK = -2, TXT_N = 4;
void textCell(int i, int& x, int& y, int& w, int& h) {
    if (i == TXT_BACK) { w = SX(96); h = SY(28); x = W - SX(8) - w; y = SY(2); return; }
    const int top = SY(46), rh = (H - top - SY(18)) / TXT_N;
    w = W - SX(16); h = rh - SY(6); x = SX(8); y = top + i * rh;
}
const char* textPlaceSay(int p) { return p == 1 ? "CAPTIONS LOW, BANTER UP TOP" : p == 2 ? "BOTH UP TOP" : "CAPTIONS UP TOP, BANTER ON THE SEATS"; }
void drawTextPage(TFT_eSPI& t) {
    for (int y = 0; y < H; y += 2) { const float k = (float)y / H; t.drawFastHLine(0, y, W, mix565(rgb(16, 12, 44), rgb(6, 4, 16), k)); t.drawFastHLine(0, y + 1, W, mix565(rgb(12, 10, 36), rgb(4, 3, 12), k)); }
    const int hh = SY(34);
    t.fillRect(0, 0, W, hh, C_INK); t.fillRect(0, hh, W, 2, C_CYAN); t.fillRect(0, hh + 2, W, 1, mix565(C_CYAN, C_INK, 0.6f));
    const uint8_t tc = sf(F_SHOUT, 20);
    sfNow(t, SX(12) + 2, (hh - sfCap(tc)) / 2 + 2, "MOVIE TEXT", rgb(0, 70, 90), tc, 0, W);
    sfNow(t, SX(12), (hh - sfCap(tc)) / 2, "MOVIE TEXT", C_WHITE, tc, 0, W);
    {   int x, y, w, h; textCell(TXT_BACK, x, y, w, h);
        remoteKey(t, x, y, w, h, C_PINK, true);
        const uint8_t xc = sf(F_SHOUT, 14); const int fh = h - 3;
        sfNow(t, x + w / 2 - sfW("BACK", xc) / 2, y + fh / 2 - sfCap(xc) / 2, "BACK", C_WHITE, xc, 0, W); }
    static const char* const NAME[TXT_N] = { "CAPTIONS", "BANTER", "PLACE", "GAME TIMERS" };
    const uint8_t nc = sf(F_ROUND, 12), pc = sf(F_ARCADE, 8), sc = sf(F_NEWS, 9);
    for (int i = 0; i < TXT_N; i++) {
        int x, y, w, h; textCell(i, x, y, w, h);
        const uint16_t body = rgb(38, 34, 92);
        remoteKey(t, x, y, w, h, body, false);
        const int fh = h - 3, cy = y + fh / 2, s = SY(8);
        remoteIcon(t, i == 2 ? 5 : 4, x + SX(18), cy, s, C_YEL, body, true);
        char v[8];
        if (i == 0) { const int z = ccZ(); snprintf(v, sizeof v, "%s", z == 0 ? "OFF" : z == 1 ? "SM" : z == 2 ? "MED" : "BIG"); }
        else if (i == 1) { const int z = bnLevel(); snprintf(v, sizeof v, "%s", z == 1 ? "SM" : z == 2 ? "MED" : "BIG"); }
        else if (i == 2) snprintf(v, sizeof v, "%d OF 3", textPlace() + 1);
        else { const int m = ShowMem::gameTimers(); snprintf(v, sizeof v, "%s", m == 2 ? "HARD" : m == 3 ? "OFF" : "NORMAL"); }
        const int pw = sfW(v, pc) + SX(12), ph = sfCap(pc) + SY(8), px = x + w - SX(8) - pw;
        t.fillRoundRect(px, cy - ph / 2, pw, ph, ph / 2, (i == 0 && ccZ() == 0) || (i == 3 && ShowMem::gameTimers() == 3) ? rgb(90, 88, 120) : C_CYAN);
        sfNow(t, px + SX(6), cy - sfCap(pc) / 2, v, C_INK, pc, 0, W);
        // the name, and under it what the choice is
        const char* say = i == 2 ? textPlaceSay(textPlace()) : i == 0 ? "WHAT THE FILM SAYS" : i == 1 ? "WHAT THE GANG SAYS" : "THE CLOCK ON A GAME'S CHOICES";
        const int ny = cy - (sfCap(nc) + SY(4) + sfCap(sc)) / 2;
        sfNow(t, x + SX(34), ny, NAME[i], C_WHITE, nc, 0, px - SX(4));
        sfNow(t, x + SX(34), ny + sfCap(nc) + SY(4), say, rgb(150, 146, 190), sc, 0, px - SX(4));
    }
    const uint8_t fc = sf(F_NEWS, 9);
    const char* foot = "TAP A KEY FOR THE NEXT CHOICE";
    sfNow(t, W / 2 - sfW(foot, fc) / 2, H - sfCap(fc) - SY(4), foot, rgb(110, 104, 160), fc, 0, W);
}
// A tap on MOVIE TEXT: the choice moves on. true for BACK.
bool textPageTap(int px, int py) {
    int x, y, w, h;
    textCell(TXT_BACK, x, y, w, h); if (px >= x && px < x + w && py >= y && py < y + h) return true;
    for (int i = 0; i < TXT_N; i++) {
        textCell(i, x, y, w, h);
        if (px < x || px >= x + w || py < y - SY(3) || py >= y + h + SY(3)) continue;
        if (i == 0) { const int z = ccZ(); ShowMem::setCcSize((uint8_t)(z == 0 ? 1 : z >= ccMax() ? 4 : z + 1)); }   // SM, MED(, BIG), OFF, round again
        else if (i == 1) { const int z = bnLevel(); ShowMem::setBnSize((uint8_t)(z >= ccMax() ? 1 : z + 1)); }
        else if (i == 2) ShowMem::setCcPlace((uint8_t)((textPlace() + 1) % 3 + 1));
        else { const int m = ShowMem::gameTimers(); ShowMem::setGameTimers((uint8_t)(m == 2 ? 3 : m == 3 ? 1 : 2)); }   // NORMAL, HARD, OFF
        return false;
    }
    return false;
}

// A tap on the remote: what was tapped. 1 when the remote closes, 2 for
// NEXT (close, and on to the next segment; NEWSROOM over movie night), 3 for
// SWT3K (close, and on to the show's own movie night), 4 for the hidden
// [sw], 5 for TEXT (its page), 6 for MOVIES and 7 for GAMES (NOW SHOWING, on
// that tab), 8 for MENU (close, and the main Settings menu), 10 for MAIL, 0 otherwise (a
// toggle, or SHOWS and its BACK).
int remoteTap(int px, int py, uint32_t now) {
    { int x, y, w, h; remoteSwCell(x, y, w, h); if (px >= x && px < x + w && py >= y && py < y + h) return 4; }   // the hidden [sw]
    int keys[ShowMem::S_N + 14]; const int nk = remoteKeys(keys);
    for (int j = 0; j < nk; j++) {
        const int i = keys[j];
        int x, y, w, h; remoteCell(i, x, y, w, h);
        if (px < x || px >= x + w || py < y || py >= y + h) continue;
        if (i < ShowMem::S_N) { const ShowMem::Seg s = (ShowMem::Seg)i; ShowMem::setPick(s, (ShowMem::Pick)((ShowMem::pick(s) + 1) % 3)); }
        else if (i == REMOTE_TAPE) ShowMem::setTape(!ShowMem::tape());
        else if (i == REMOTE_NEXT && s_showsPage) s_showsPage = false;
        else if (i == REMOTE_NEXT) return 2;
        else if (i == REMOTE_SHOWS) s_showsPage = true;
        else if (i == REMOTE_MENU) return 8;
        else if (i == REMOTE_MODE) return 9;
        else if (i == ShowMem::S_N) ShowMem::setSound(!ShowMem::sound());
        else if (i == ShowMem::S_N + 1) {
            static const uint8_t M[4] = { 0, 30, 60, 90 }; uint8_t k = 0;
            for (uint8_t q = 0; q < 4; q++) if (M[q] == ShowMem::sleepMin()) k = q;
            const uint8_t m = M[(k + 1) % 4]; ShowMem::setSleepMin(m);
            s_sleepAt = m ? now + (uint32_t)m * 60000u : 0; s_sleepDue = false; s_sleepSignoff = false;
        }
        else if (i == ShowMem::S_N + 2) { const uint8_t q = ShowMem::speed(); ShowMem::setSpeed(q >= 4 ? 1 : q + 1); }
        else if (i == REMOTE_TEXT) return 5;
        else if (i == REMOTE_MAIL) return 10;
        else if (i == REMOTE_MOVIE) return 3;
        else if (i == REMOTE_FILMS) { if (s_remoteFilmN) return 6; s_packHintAt = now ? now : 1; }   // none on the card: say where to get the pack
        else if (i == REMOTE_GAMES) { if (s_remoteGameN) return 7; s_packHintAt = now ? now : 1; }
        else return 1;   // DONE
        return 0;
    }
    return 0;
}
