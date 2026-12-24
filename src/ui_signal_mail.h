// SquachWatch-CYD -- NEWSROOM: SQUAD MAIL, the card over the show.
//
// Included by ui_signal.cpp, after the remote (its keys are the remote's). The
// bookkeeping (what is new, what has been read out, what has been opened) sits
// above strip() there, because the news bar is where a message first shows.
//
// The card is a page of the remote, so it closes, times out and steps with
// keys the way every other page does. It opens from the bar, from the letter
// in VIEWER MAIL, or from the remote's MAIL key; opening it is what sends the
// read receipt, not Squachy reading the message out on the air.
#if SQUACH_MESH
constexpr int MC_BACK = 0, MC_NEWER = 1, MC_OLDER = 2, MC_R0 = 3, MC_TYPE = 6, MC_N = 7;

// Three ready answers that fit what was said. Indexes into MeshMsg::CANNED,
// which is only ever added to at the end.
void mailReplies(const MeshTalk::Message* m, uint8_t* out) {
    static const uint8_t PLAIN[3] = { 40, 0, 20 };   // Got it. / On my way. / Thanks.
    static const uint8_t WHERE[3] = { 9, 14, 16 };   // Meet at the car. / Come to me. / Five minutes.
    static const uint8_t YESNO[3] = { 6, 7, 8 };     // Yes. / No. / Maybe.
    static const uint8_t WORRY[3] = { 0, 33, 40 };   // On my way. / You okay? / Got it.
    static const uint8_t FIRST[3] = { 2, 1, 33 };    // nobody wrote: All clear here. / Where are you? / You okay?
    const uint8_t* p = PLAIN;
    if (!m) p = FIRST;
    else if (!m->text && !m->unknownLine) {
        const uint8_t c = m->canned;
        if (c == 1 || c == 36) p = WHERE;
        else if (c == 3 || c == 11 || c == 12 || (c >= 24 && c <= 27) || (c >= 30 && c <= 32)) p = WORRY;
        else { const char* s = MeshTalk::lineText(*m); const size_t n = s ? strlen(s) : 0; if (n && s[n - 1] == '?') p = YESNO; }
    } else {
        const size_t n = strlen(m->body);
        if (m->text && n && m->body[n - 1] == '?') p = YESNO;
        if (m->text && !strncmp(m->body, "WHERE", 5)) p = WHERE;
    }
    memcpy(out, p, 3);
}

// The card's layout: a letter up top, the answers under it. Two by two on a
// wide panel, one a row on an upright one.
void mailLay(int& px, int& py, int& pw, int& ph, int& ly, int& lh) {
    px = SX(8); py = SY(6); pw = W - 2 * px; ph = H - 2 * py;
    const bool up = H > W;
    const int rows = up ? 4 : 2, rh = up ? SY(30) : SY(40);
    const int foot = std::max(SY(14), sfCap(sf(F_NEWS, 9)) + SY(8));
    ly = py + SY(36); lh = py + ph - foot - rows * rh - ly - SY(4);
}
void mailCell(int i, int& x, int& y, int& w, int& h) {
    int px, py, pw, ph, ly, lh; mailLay(px, py, pw, ph, ly, lh);
    x = y = w = h = 0;
    if (i == MC_BACK) { w = SX(84); if (w < 40) w = 40; h = SY(28); x = px + pw - SX(5) - w; y = py + SY(3); return; }
    const bool up = H > W;
    if (i == MC_NEWER || i == MC_OLDER) {
        if (MeshTalk::inboxCount() < 2) return;
        w = SX(34); if (w < 20) w = 20; h = (lh - SY(4)) / 2; x = px + pw - SX(6) - w; y = ly + (i == MC_OLDER) * (h + SY(4)); return;
    }
    const int k = i - MC_R0;
    const int rh = up ? SY(30) : SY(40), top = ly + lh + SY(4);
    if (up) { w = pw - SX(12); x = px + SX(6); y = top + k * rh; h = rh - SY(5); }
    else { w = (pw - SX(18)) / 2; x = px + SX(6) + (k & 1) * (w + SX(6)); y = top + (k >> 1) * rh; h = rh - SY(6); }
}
void openMail(uint32_t now, bool direct, uint32_t seq = 0) {
    mailSync();
    s_mailPage = true; s_mailDirect = direct; s_mailSaidAt = 0;
    const uint32_t tot = MeshTalk::inboxTotal();
    s_mailAt = 0;
    if (seq && seq <= tot && tot - seq < MeshTalk::inboxCount()) s_mailAt = (uint8_t)(tot - seq);
    MeshTalk::markRead();   // opened: the sender gets the receipt
    mailSync();
}
void drawMailPage(TFT_eSPI& t, uint32_t now) {
    for (int y = 0; y < H; y += 2) t.drawFastHLine(0, y, W, C_BLACK);      // the show, turned down behind it
    int px, py, pw, ph, ly, lh; mailLay(px, py, pw, ph, ly, lh);
    const int r = SY(6), hh = SY(34);
    t.fillRoundRect(px, py, pw, ph, r, rgb(16, 12, 44)); t.drawRoundRect(px, py, pw, ph, r, C_PINK);
    t.fillRoundRect(px + 1, py + 1, pw - 2, hh, r, C_INK); t.fillRect(px + 1, py + hh, pw - 2, 2, C_PINK);
    int x, y, w, h; mailCell(MC_BACK, x, y, w, h);
    {   const char* ttl = "SQUAD MAIL"; const int room = x - SX(6) - (px + SX(10));
        uint8_t tc = sfFit(F_SHOUT, ttl, room, 18);
        if (sfW(ttl, tc) > room) { ttl = "MAIL"; tc = sfFit(F_SHOUT, ttl, room, 18); }
        sfNow(t, px + SX(10) + 1, py + (hh - sfCap(tc)) / 2 + 2, ttl, rgb(120, 0, 70), tc, 0, W);
        sfNow(t, px + SX(10), py + (hh - sfCap(tc)) / 2, ttl, C_WHITE, tc, 0, W);
        remoteKey(t, x, y, w, h, C_PINK, true);
        const uint8_t bc = sfFit(F_SHOUT, "BACK", w - SX(8), 14);
        sfNow(t, x + w / 2 - sfW("BACK", bc) / 2, y + (h - 3) / 2 - sfCap(bc) / 2, "BACK", C_WHITE, bc, 0, W); }
    // The letter.
    const uint8_t n = MeshTalk::inboxCount();
    if (s_mailAt >= n) s_mailAt = 0;
    const MeshTalk::Message* m = n ? &MeshTalk::inboxAt(s_mailAt) : nullptr;
    int nx, ny, nw, nh; mailCell(MC_NEWER, nx, ny, nw, nh);
    const int lx = px + SX(6), lw = (nw ? nx - SX(5) : px + pw - SX(6)) - lx;
    const uint16_t edge = rgb(170, 150, 110);
    t.fillRect(lx + 2, ly + 3, lw, lh, rgb(4, 8, 20)); t.fillRect(lx, ly, lw, lh, C_WHITE); t.drawRect(lx, ly, lw, lh, edge);
    const uint8_t fc = sf(F_NEWS, 11), ac = sf(F_NEWS, 9);
    const int top = ly + SY(5), body = top + sfCap(fc) + SY(6);
    t.drawFastHLine(lx + 4, body - SY(2), lw - 8, C_PINK);
    if (m) {
        char fb[24]; snprintf(fb, sizeof fb, "FROM %s", m->from); for (char* q = fb; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
        const uint32_t mins = (now - m->at) / 60000u;
        char ab[20]; if (!mins) snprintf(ab, sizeof ab, "JUST NOW"); else if (mins < 120) snprintf(ab, sizeof ab, "%lu MIN AGO", (unsigned long)mins); else snprintf(ab, sizeof ab, "%lu HR AGO", (unsigned long)(mins / 60));
        const int aw = sfW(ab, ac), room = lw - SX(12);
        const bool both = sfW(fb, fc) + SX(10) + aw <= room;
        char cl[28];
        sfNow(t, lx + SX(6), top, lblClip(cl, sizeof cl, fb, fc, room), C_PINK, fc, 0, W);
        if (both) sfNow(t, lx + lw - SX(6) - aw, top + sfCap(fc) - sfCap(ac), ab, rgb(120, 110, 130), ac, 0, W);
    } else sfNow(t, lx + SX(6), top, "TO THE SQUAD", C_PINK, fc, 0, W);
    {   // the words, as big as they fit, in the middle of what's left
        char bb[MeshMsg::TEXT_MAX + 16]; const char* ln[4];
        const char* src = m ? MeshTalk::lineText(*m) : "NO MAIL YET. SAY SOMETHING.";
        const int room = ly + lh - SY(3) - body, wmax = lw - SX(14);
        for (int cap : { 26, 20, 16, 13, 11, 9 }) {
            snprintf(bb, sizeof bb, "%s", src ? src : ""); for (char* q = bb; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
            const uint8_t c = sf(F_ROUND, cap); const int k = wrapPx(bb, c, wmax, ln, 4), lhh = sfLine(c);
            bool fits = k * lhh <= room; for (int i = 0; i < k; i++) if (sfW(ln[i], c) > wmax) fits = false;
            if (!fits && cap != 9) continue;
            int yy = body + (room - k * lhh) / 2; if (yy < body) yy = body;
            for (int i = 0; i < k; i++) sfNow(t, lx + lw / 2 - sfW(ln[i], c) / 2, yy + i * lhh, ln[i], C_INK, c, lx, lx + lw);
            break;
        }
    }
    if (nw) for (int i : { MC_NEWER, MC_OLDER }) {
        mailCell(i, x, y, w, h);
        const bool can = i == MC_NEWER ? s_mailAt > 0 : s_mailAt + 1 < n;
        remoteKey(t, x, y, w, h, can ? rgb(38, 34, 92) : rgb(26, 24, 52), false);
        const int cx = x + w / 2, cy = y + (h - 3) / 2, s = SY(6), d = i == MC_NEWER ? -1 : 1;
        t.fillTriangle(cx - s, cy - d * s / 2, cx + s, cy - d * s / 2, cx, cy + d * s / 2 + d, can ? C_YEL : rgb(80, 76, 120));
    }
    // What came of the last send, over the answers; then the card puts itself away.
    if (s_mailSaidAt) {
        int x2, y2, w2, h2; mailCell(MC_R0, x, y, w, h); mailCell(MC_TYPE, x2, y2, w2, h2);
        const int bw = pw - SX(12), bh = y2 + h2 - y, bx = px + SX(6);
        t.fillRoundRect(bx, y, bw, bh, r, s_mailSent ? rgb(20, 110, 70) : rgb(150, 20, 40));
        const char* a = s_mailSent ? "ON THE AIR" : "NOT SENT";
        const char* b = s_mailSent ? "GOING OUT TO THE WHOLE SQUAD" : s_mailSay;
        const uint8_t c1 = sfFit(F_SHOUT, a, bw - SX(16), 22);
        char bb[48]; snprintf(bb, sizeof bb, "%s", b); const char* ln[2]; const uint8_t c2 = sf(F_NEWS, 11);
        const int k = wrapPx(bb, c2, bw - SX(12), ln, 2), tot = sfCap(c1) + SY(8) + k * sfLine(c2);
        int yy = y + (bh - tot) / 2;
        sfNow(t, bx + bw / 2 - sfW(a, c1) / 2, yy, a, C_WHITE, c1, 0, W); yy += sfCap(c1) + SY(8);
        for (int i = 0; i < k; i++) sfNow(t, bx + bw / 2 - sfW(ln[i], c2) / 2, yy + i * sfLine(c2), ln[i], C_YEL, c2, 0, W);
    } else {
        uint8_t rep[3]; mailReplies(m, rep);
        for (int i = MC_R0; i <= MC_TYPE; i++) {
            mailCell(i, x, y, w, h);
            const bool type = i == MC_TYPE;
            char b[40]; snprintf(b, sizeof b, "%s", type ? "TYPE..." : MeshMsg::CANNED[rep[i - MC_R0]]);
            for (char* q = b; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
            remoteKey(t, x, y, w, h, type ? C_CYAN : rgb(38, 34, 92), type);
            const uint8_t c = sfFit(F_ROUND, b, w - SX(10), 14);
            sfNow(t, x + w / 2 - sfW(b, c) / 2, y + (h - 3 - sfCap(c)) / 2, b, type ? C_INK : C_WHITE, c, x + 2, x + w - 2);
        }
    }
    {   // Whether an answer can go out at all is said before one is picked.
        const bool ready = MeshTalk::ready(), can = ready && Settings::meshTransmit();
        const char* foot = can ? "ANSWERS GO TO THE WHOLE SQUAD" : ready ? "TRANSMIT IS OFF: READING ONLY" : "NO PHRASE SET: READING ONLY";
        uint8_t k = sfFit(F_NEWS, foot, pw - SX(12), 9);
        if (sfW(foot, k) > pw - SX(12)) { foot = can ? "GOES TO THE SQUAD" : "READING ONLY"; k = sfFit(F_NEWS, foot, pw - SX(12), 9); }
        sfNow(t, W / 2 - sfW(foot, k) / 2, py + ph - SY(4) - sfCap(k), foot, can ? rgb(150, 146, 190) : C_YEL, k, 0, W); }
}
// A tap on the card.
void mailTap(int px, int py, uint32_t now) {
    if (s_mailSaidAt) return;   // on its way: nothing to press
    for (int i = 0; i < MC_N; i++) {
        int x, y, w, h; mailCell(i, x, y, w, h);
        if (!w || px < x || px >= x + w || py < y || py >= y + h) continue;
        if (i == MC_BACK) { if (s_mailDirect) s_remote = false; s_mailPage = false; }
        else if (i == MC_NEWER) { if (s_mailAt) s_mailAt--; }
        else if (i == MC_OLDER) { if (s_mailAt + 1 < MeshTalk::inboxCount()) s_mailAt++; }
        else if (i == MC_TYPE) { s_typeWant = true; s_remote = false; s_mailPage = false; }
        else {
            const uint8_t n = MeshTalk::inboxCount();
            uint8_t rep[3]; mailReplies(n ? &MeshTalk::inboxAt(s_mailAt < n ? s_mailAt : 0) : nullptr, rep);
            const MeshTalk::Send r = MeshTalk::send(rep[i - MC_R0], now);
            s_mailSent = r == MeshTalk::Send::OK;
            s_mailSay = r == MeshTalk::Send::NOT_READY ? "SET A PHRASE: SQUACHMESH > PHRASE" : r == MeshTalk::Send::TRANSMIT_OFF ? "TRANSMIT IS OFF IN SQUACHMESH" : "TRY THAT AGAIN";
            s_mailSaidAt = now ? now : 1;
        }
        return;
    }
}
// Once a frame: the answer's note has had its moment.
void mailPageTick(uint32_t now) {
    if (!s_mailPage || !s_mailSaidAt) return;
    if (now - s_mailSaidAt < (s_mailSent ? 1800u : 3200u)) return;
    s_mailSaidAt = 0;
    if (s_mailSent) { s_mailPage = false; s_remote = false; }   // sent: back to the show
}
#endif
