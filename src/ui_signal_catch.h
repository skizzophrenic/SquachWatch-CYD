// SIGNAL MODE: how a catch looks on the news (the Detection Desk Lab's
// picks, pass 5 of each). Included inside ui_signal.cpp's namespace, after
// the helpers it uses.
//
//   catchMonitor  the picture over the anchor's shoulder: a framed monitor
//                 that pushes in, a radar behind the device, the
//                 name burned in, and a pill that says TAP FOR MORE INFO.
//   caseFile      the full-screen card: the device on a lit podium, a case
//                 number, a stamp, the facts in rows, what it is.
//   catchStrap    the name strap: a kind block with the icon, the name, what
//                 it is, a live signal meter, wiping on and off.
//   segCatchNum   BY THE NUMBERS for one catch: its signal over the last half
//                 hour, how close, how long, how many places.

// ---- each guest's signal, once a minute, for the numbers -------------------------
struct SigHist { uint8_t mac[6]; int8_t v[30]; uint8_t n; uint32_t at; };
SigHist s_hist[GUEST_CAP];
SigHist* histOf(const uint8_t* mac) {
    for (auto& h : s_hist) if (h.n && !memcmp(h.mac, mac, 6)) return &h;
    return nullptr;
}
void sampleHist(const DetectionEngine& eng, uint32_t now) {
    static uint32_t last = 0;
    if (last && now - last < 60000u) return;
    last = now ? now : 1;
    for (uint8_t g = 0; g < s_guestN; g++) {
        SigHist* h = histOf(s_guest[g].mac);
        if (!h) { h = &s_hist[0]; for (auto& c : s_hist) if (!c.n || c.at < h->at) h = &c; memcpy(h->mac, s_guest[g].mac, 6); h->n = 0; }
        int8_t v = -100;   // not heard this minute
        for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && !memcmp(d->mac, s_guest[g].mac, 6)) { if (now - d->lastSeen < 90000u) v = d->rssi; break; } }
        if (h->n == 30) { memmove(h->v, h->v + 1, 29); h->n = 29; }
        h->v[h->n++] = v; h->at = now;
    }
}
// A rough distance from the signal: a hint, never a tape measure.
void distOf(int8_t rssi, char* b, size_t n) {
    const float m = powf(10.0f, (-59.0f - rssi) / 22.0f);
    if (m < 1) snprintf(b, n, "<1 M"); else if (m > 99) snprintf(b, n, "99+ M"); else snprintf(b, n, "~%d M", (int)(m + 0.5f));
}
// The INFO page for exactly this catch, matched by its name -- never just
// another gadget of the same kind (a Flipper is not a Pwnagotchi).
const DeviceInfo::Device* deviceFor(const Guest& g) {
    for (uint8_t i = 0; i < DeviceInfo::kDeviceCount; i++) {
        const DeviceInfo::Device& d = DeviceInfo::kDevices[i];
        if (d.type == g.type && !strncmp(d.title, g.title, strlen(g.title))) return &d;   // both are capitals; the title may be cut to 15
    }
    return nullptr;
}
// What it is, in one plain sentence: its own INFO page, or its kind's.
void whatItIs(const Guest& g, char* b, size_t n) {
    const DeviceInfo::Device* dv = deviceFor(g);
    const char* s = dv ? dv->text : DetectionInfo::explain(g.type);
    if (!s) s = Plain::shortName(g.type);
    size_t k = 0; for (; s[k] && k + 1 < n; k++) { b[k] = s[k] == '\n' ? ' ' : (s[k] >= 'a' && s[k] <= 'z' ? (char)(s[k] - 32) : s[k]); if (s[k] == '.' && k > 12) { k++; break; } }
    b[k < n ? k : n - 1] = 0;
    // "A PWNAGOTCHI: A TINY COMPUTER..." -- the header already says its name
    const char* c = strchr(b, ':');
    if (c && c - b < 28 && c[1] == ' ') memmove(b, c + 2, strlen(c + 2) + 1);
}

// ---- 1. the monitor ---------------------------------------------------------------
void catchMonitor(TFT_eSPI& t, const Guest& g, uint32_t now, int x, int y, int w, int h, int lean, bool hot, float drift) {
    const Kind kd = kindOf(g.type);
    const uint16_t kc = hot && ((now / 500) & 1) ? C_RED : kd.c;
    const uint16_t bg = rgb(10, 8, 32);
    coverText(x - 5, y - 5, w + lean + 10, h + 10);
    // the glow it throws on the set, then the bezel
    for (int r = -5; r < h + 5; r++) { const int o = leanAt(lean, r < 0 ? 0 : r >= h ? h - 1 : r, h); t.drawFastHLine(x + o - 5, y + r, w + 10, mix565(kc, C_BLACK, 0.8f)); }
    for (int r = -3; r < h + 3; r++) { const int o = leanAt(lean, r < 0 ? 0 : r >= h ? h - 1 : r, h); t.drawFastHLine(x + o - 3, y + r, w + 6, rgb(5, 4, 12)); }
    // the screen: dark, warming toward the kind's colour, with slow stripes
    const int ph = (int)(now / 40) % 24, sw = (int)(10 * K);
    for (int r = 0; r < h; r++) {
        const int o = leanAt(lean, r, h); const uint16_t rc = mix565(bg, kc, 0.30f * r / h);
        t.drawFastHLine(x + o, y + r, w, rc);
        const uint16_t sc = mix565(rc, kc, 0.12f);
        for (int s = (r + ph) % 24; s < w; s += 24) t.drawFastHLine(x + o + s, y + r, s + sw > w ? w - s : sw, sc);
    }
    const int nb = 8 * TS + 10;                       // the burned-in name band
    const int cx = x + w / 2 + lean / 2, cy = y + (h - nb) / 2 + 2;
    // the radar: a turning sweep and rings that pulse at the signal's beat
    if (clipOn(t, x + lean, y, w - lean, h - nb)) {
        const float a = now / 700.0f; const int R = w;
        t.fillTriangle(cx, cy, cx + (int)(cosf(a) * R), cy + (int)(sinf(a) * R), cx + (int)(cosf(a + 0.6f) * R), cy + (int)(sinf(a + 0.6f) * R), mix565(bg, kc, 0.22f));
        for (int i = 0; i < 3; i++) { const int rr = (int)(14 * K) + (int)((now / 25 + i * 22 * K) ) % (int)(66 * K); t.drawCircle(cx, cy, rr, mix565(bg, kc, 0.55f * (1 - rr / (80.0f * K)))); }
        clipOff(t);
    }
    // the device, pushing in slowly over the story
    const int ir = (int)(((w < h - nb) ? w : h - nb) * 0.40f * (1 + 0.12f * drift));
    iconFor(t, g.type, g.title, cx, cy, ir);
    // the frame, in the kind's colour
    for (int r = 0; r < h; r++) { const int o = leanAt(lean, r, h); t.drawPixel(x + o, y + r, kc); t.drawPixel(x + o + w - 1, y + r, kc); }
    t.drawFastHLine(x + lean, y, w, kc); t.drawFastHLine(x, y + h - 1, w, kc);
    // the name burned in, with its kind
    shearBand(t, x, y, w, h, lean, h - nb, h - 1, rgb(7, 6, 15));
    shearBand(t, x, y, 4, h, lean, h - nb, h - 1, kc);
    const uint8_t kcode = sfPx(F_ROUND, TS > 1 ? 14 : 10);
    int kw = sfW(kd.word, kcode) + 8;
    if (sfW(g.title, sfFit(F_NEWS, g.title, w - kw - 18, TS > 1 ? 18 : 13)) > w - kw - 18) kw = 0;   // a long name takes the whole band
    const int kx = x + w - kw - 4, ky = y + h - nb + (nb - sfCap(kcode) - 6) / 2;
    if (kw) { bar(t, kx, ky, kw, sfCap(kcode) + 6, kc); ft(t, kx + 4, ky + 3, kd.word, C_INK, kcode); }
    const uint8_t ncode = sfFit(F_NEWS, g.title, kx - x - 14, TS > 1 ? 18 : 13);
    ft(t, x + 9, y + h - nb + (nb - sfCap(ncode)) / 2, g.title, C_WHITE, ncode);
    // LIVE, REC or FILE, and the signal, along the top
    const bool fresh = now - g.lastSeen < 120000u;
    const char* lw = isCamera(g.type) && ((now / 900) & 1) ? "REC" : fresh ? "LIVE" : "FILE";
    const int lx = x + lean + 5, ly = y + 5, lww = tw(t, lw, TS) + 8;
    bar(t, lx, ly, lww, 8 * TS + 4, fresh ? C_RED : C_PANEL); txt(t, lx + 4, ly + 2, lw, C_WHITE, TS);
    // the tap, said plainly: a pill on the top edge, right side, as small as reads
    uint8_t pcode = sfPx(F_ROUND, TS > 1 ? 14 : 10);
    const char* pl = SHOW_K_INFO " FOR MORE INFO";
    if (sfW(pl, pcode) + 22 > w - lww - 16) { pcode = sfPx(F_ROUND, TS > 1 ? 12 : 9); if (sfW(pl, pcode) + 22 > w - lww - 16) pl = SHOW_K_INFO " FOR INFO"; }
    const int phh = sfCap(pcode) + 8, pw = sfW(pl, pcode) + 14 + phh / 2, px = x + lean + w - pw - 4, py = y - phh / 2 - 1;
    const bool on = (now / 500) & 1;
    bar(t, px, py, pw, phh, on ? C_YEL : rgb(138, 122, 42)); t.drawRect(px - 1, py - 1, pw + 2, phh + 2, C_INK);
    t.fillTriangle(px + 5, py + 3, px + 5, py + phh - 4, px + 5 + phh / 2 - 1, py + phh / 2, C_INK);
    ft(t, px + 8 + phh / 2, py + 4, pl, C_INK, pcode);
    sigBars(t, x + lean + w - 18 * TS - 8, py + phh + 3, g.rssi, TS);
    tapArea(x - 4, py - 2, w + lean + 8, h + (y - py) + 6);
}

// ---- 2. the file ------------------------------------------------------------------
// e: how long it has been on screen, for the landing, the stamp and the rows.
void caseFile(TFT_eSPI& t, const Guest& g, uint32_t now, bool hot, int x, int y, int w, int h, uint32_t e) {
    const Kind kd = kindOf(g.type);
    const uint16_t kc = hot ? C_RED : kd.c, bg = rgb(11, 9, 32);
    coverText(x, y, w, h);
    for (int r = 0; r < h; r++) t.drawFastHLine(x, y + r, w, (r & 3) == 0 ? mix565(bg, kc, 0.08f) : bg);
    // the podium, a light from above, and the device dropping onto it
    const int pcx = x + w * 24 / 100, pcy = y + h * 64 / 100, pr = w * 17 / 100, pry = pr * 28 / 100;
    const int a = (int)(sinf(now / 900.0f) * 18 * K), top = y + 8 * TS + 12;
    t.fillTriangle(pcx + a - (int)(8 * K), top, pcx + a + (int)(8 * K), top, pcx + pr, pcy, mix565(bg, C_WHITE, 0.10f));
    t.fillTriangle(pcx + a - (int)(8 * K), top, pcx - pr, pcy, pcx + pr, pcy, mix565(bg, C_WHITE, 0.10f));
    t.fillEllipse(pcx, pcy + (int)(6 * K), pr, pry, rgb(27, 23, 69));
    t.fillEllipse(pcx, pcy, pr, pry, rgb(44, 38, 112));
    t.drawEllipse(pcx, pcy, pr, pry, kc);
    int dy = (int)(sinf(now / 500.0f) * 3 * K);
    if (e < 500) dy = -(int)((1 - out3(e / 500.0f)) * (pcy + pr));
    else if (e < 700) dy = -(int)(sinf((e - 500) / 200.0f * 3.14159f) * 6 * K);
    const int ir = pr * 86 / 100;
    iconFor(t, g.type, g.title, pcx, pcy - ir + dy, ir);
    // the header: the case number
    const int hh = 8 * TS + 10;
    bar(t, x, y, w, hh, C_INK); bar(t, x, y + hh - 1, w, 1, kc);
    char cn[24]; snprintf(cn, sizeof cn, "CASE NO. %02X-%02X", g.mac[4], g.mac[5]);
    const uint8_t hc = sfPx(F_NEWS, hh - 7);
    ft(t, x + 6, y + (hh - sfCap(hc)) / 2, cn, kc, hc);
    const bool fresh = now - g.lastSeen < 120000u;
    const char* rt = hot ? "BREAKING" : fresh ? "HTP NEWS FILE * LIVE" : "HTP NEWS FILE";
    if (sfW(cn, hc) + sfW(rt, hc) + 20 > w) rt = hot ? "" : "HTP";
    ft(t, x + w - 6 - sfW(rt, hc), y + (hh - sfCap(hc)) / 2, rt, hot ? C_RED : C_MUTE, hc);
    // the name, its kind and signal
    const int rx = x + w * 46 / 100, rw = x + w - 8 - rx;
    int ry = y + hh + (int)(6 * K);
    const BS z = bnFit(g.title, rw, TS > 1 ? BS::LG : BS::MD);
    char tl[22]; snprintf(tl, sizeof tl, "%s", g.title);
    if (bnW(tl, z) <= rw) bng(t, rx, ry, tl, C_WHITE, z); else txt(t, rx, ry + 2, tl, C_WHITE, TS);
    ry += bnH(z) + (int)(4 * K);
    const uint8_t kcode = sfPx(F_ROUND, TS > 1 ? 14 : 10);
    const int kw = sfW(kd.word, kcode) + 10, kh = sfCap(kcode) + 6;
    bar(t, rx, ry, kw, kh, kc); ft(t, rx + 5, ry + 3, kd.word, C_INK, kcode);
    sigBars(t, rx + kw + 6, ry + kh - 9 * TS, g.rssi, TS);
    char db[12]; snprintf(db, sizeof db, "%d dBm", g.rssi); const int dx = rx + kw + 12 + 18 * TS;
    if (dx + tw(t, db, TS) > x + w - 4) snprintf(db, sizeof db, "%d", g.rssi);
    if (dx + tw(t, db, TS) <= x + w - 4) txt(t, dx, ry + (kh - 8 * TS) / 2, db, C_MUTE, TS);
    ry += kh + (int)(6 * K);
    // the facts, in rows, typed in
    char v[4][16]; const uint32_t ago = (now - g.firstSeen) / 60000u, with = (g.lastSeen - g.firstSeen) / 60000u;
    snprintf(v[0], 16, "%lu MIN AGO", (unsigned long)ago); snprintf(v[1], 16, "%lu MIN", (unsigned long)(with ? with : 1));
    snprintf(v[2], 16, "%d", g.stops ? g.stops : 1); distOf(g.rssi, v[3], 16);
    // a narrow file: shorter words in the narrow face, so a row stays a row
    const bool tight = tw(t, "FIRST SEEN", TS) + tw(t, v[0], TS) + 10 > x + w - 8 - rx; const uint8_t rcode = sfPx(F_NEWS, TS > 1 ? 14 : 10);
    const char* const LB[4] = { tight ? "SEEN" : "FIRST SEEN", "IN RANGE", "PLACES", "HOW FAR" };
    const int LH = 8 * TS + 6;
    for (int i = 0; i < 4; i++) {
        const uint32_t t0 = 900 + i * 220; if (e < t0) break;
        const int yy = ry + i * LH;
        if (tight) { ft(t, rx, yy, LB[i], C_MUTE, rcode); ftR(t, x + w - 8, yy, v[i], C_WHITE, rcode); continue; }
        txt(t, rx, yy, LB[i], C_MUTE, TS);
        const int vw = tw(t, v[i], TS), lx0 = rx + tw(t, LB[i], TS) + 4, lx1 = x + w - 8 - vw - 4;
        for (int q = lx0; q < lx1; q += 4) t.drawPixel(q, yy + 8 * TS - 2, C_LINE);
        char sh[16]; snprintf(sh, sizeof sh, "%.*s", (int)((e - t0) / 40), v[i]);
        txt(t, x + w - 8 - vw, yy, sh, C_WHITE, TS);
    }
    // what it is, at the bottom
    char wi[200]; whatItIs(g, wi, sizeof wi);
    const uint8_t wc = sfPx(F_ROUND, TS > 1 ? 14 : 10);
    const char* ln[4]; int n = wrapPx(wi, wc, w - 34, ln, 4); const int WL = sfCap(wc) + 4;
    static char l3[64];
    if (n > 3) {   // more than three lines: end the third on a whole word and "..."
        snprintf(l3, sizeof l3, "%s", ln[2]);
        for (;;) { char* sp = strrchr(l3, ' '); const int lw = (int)strlen(l3);
                   if (sfW(l3, wc) + sfW("...", wc) <= w - 34 || !sp) { if (lw < (int)sizeof l3 - 4) strcat(l3, "..."); break; }
                   *sp = 0; }
        ln[2] = l3; n = 3;
    }
    const uint8_t lc = sfPx(F_NEWS, TS > 1 ? 12 : 9);
    const int bh = n * WL + sfCap(lc) + 12, by = y + h - bh - 4;
    bar(t, x + 8, by, w - 16, bh, C_INK); bar(t, x + 8, by, 3, bh, kc);
    ft(t, x + 16, by + 3, "WHAT IT IS", kc, lc);
    for (int i = 0; i < n; i++) ft(t, x + 16, by + sfCap(lc) + 8 + i * WL, ln[i], C_WHITE, wc);
    // the stamp thumps down between the facts and the box
    if (e > 500 && !tiny()) {
        const char* word = g.stops >= 2 ? "FOLLOWING" : fresh ? "IN THE ROOM" : "ON FILE";
        const float k = out3(prog(e, 500, 760));
        uint8_t sc = sfPx(F_BLOCK, (int)((TS > 1 ? 18 : 13) * (2.0f - k)));
        while (((sc - 16) & 7) > 0 && sfW(word, sc) + 50 + sfW("WHAT IT IS", lc) > w) sc--;   // beside the box's title, never on it
        const int sw = sfW(word, sc) + 14, shh = sfCap(sc) + 10;
        const int shake = e > 760 && e < 900 ? (int)((hash32(e) % 5) - 2) : 0;
        const int sx = x + w - 10 - sw + shake;
        int sy = by - shh - (int)(6 * K);
        if (sy <= ry + 4 * LH - 4) { sy = by - shh / 2; t.fillRect(sx, sy, sw, shh, C_INK); }   // no gap: stamp it on the box's edge
        {
            t.drawRect(sx, sy, sw, shh, C_RED); t.drawRect(sx + 1, sy + 1, sw - 2, shh - 2, C_RED); t.drawRect(sx + 3, sy + 3, sw - 6, shh - 6, C_RED);
            ft(t, sx + 7, sy + 5, word, C_RED, sc);
        }
    }
    t.drawRect(x, y, w, h, kc);
    tapArea(x, y, w, h);
}

// ---- 3. the strap -----------------------------------------------------------------
void catchStrap(TFT_eSPI& t, uint32_t segT, uint32_t tin, uint32_t tout, const Guest& g, uint8_t no, uint8_t of) {
    if (segT < tin) return;
    const Kind kd = kindOf(g.type);
    const int y = H - LOW_Y, th = NAME_H + ROLE_H, bw = th, w1 = W * 74 / 100;
    const float inK = out3(prog(segT, tin, tin + 350)), outK = out3(prog(segT, tout, tout + 300));
    const int x = (int)(-w1 * (1 - inK) - (w1 + SX(70)) * outK);
    if (x <= -w1 - SX(60)) return;
    // the kind block, with the icon
    bar(t, x, y, bw, th, kd.c); bar(t, x + 2, y + 2, bw - 4, th - 4, C_INK);
    iconFor(t, g.type, g.title, x + bw / 2, y + th / 2, bw / 2 - 3);
    // the top tier: the name, its kind, and which story of tonight's this is
    const float t1 = out3(prog(segT, tin + 150, tin + 500));
    const int tw1 = (int)((w1 - bw) * t1);
    bar(t, x + bw, y, tw1, NAME_H, C_INK); bar(t, x + bw, y, tw1, 1, C_LINE);
    const uint8_t kcode = sfPx(F_ROUND, TS > 1 ? 12 : 9);
    const int kw = sfW(kd.word, kcode) + 8, kx = x + w1 - kw - 5;
    if (t1 > 0.9f) {
        const uint8_t nc = sfFit(F_NEWS, g.title, kx - x - bw - 12, (int)((NAME_H - 6) / K));
        ft(t, x + bw + 7, y + (NAME_H - sfCap(nc)) / 2, g.title, C_WHITE, nc);
        bar(t, kx, y + (NAME_H - sfCap(kcode) - 6) / 2, kw, sfCap(kcode) + 6, kd.c); ft(t, kx + 4, y + (NAME_H - sfCap(kcode)) / 2, kd.word, C_INK, kcode);
    }
    // the bottom tier: what it is
    const float t2 = out3(prog(segT, tin + 350, tin + 700));
    const int w2 = w1 - bw - SX(4), rw = (int)(w2 * t2), ry = y + NAME_H;
    bar(t, x + bw, ry, rw, ROLE_H, kd.c);
    if (t2 > 0.9f) {
        char sb[24]; const char* line = subOf(g, sb, sizeof sb);
        if (!strcmp(line, kd.word) || !strncmp(line, kd.word, 5)) { if (g.ch >= 1 && g.ch <= 14) snprintf(sb, sizeof sb, "WIFI CH %d", g.ch); else snprintf(sb, sizeof sb, "BLUETOOTH"); line = sb; }   // the chip says the kind already
        const uint8_t rc = sfFit(F_ROUND, line, w2 - 14, (int)((ROLE_H - 5) / K));
        ft(t, x + bw + 7, ry + (ROLE_H - sfCap(rc)) / 2, line, C_INK, rc);
    }
    // a light streak across as it lands
    if (segT > tin + 350 && segT < tin + 800) { const int sx = x + bw + (int)((segT - tin - 350) * (w1 - bw) / 450); bar(t, sx, y, 3, th, C_WHITE); }
    // on the end: the live signal, and the story dots
    const int mx = x + w1 + 4, mw = 18 * TS + 8 + tw(t, "-00", TS) + 6;
    if (t2 > 0.9f && mx + mw < W) {
        bar(t, mx, y, mw, th, C_INK); bar(t, mx, y, mw, 1, C_LINE);
        sigBars(t, mx + 4, y + 4, g.rssi, TS);
        char db[8]; snprintf(db, sizeof db, "%d", g.rssi); txt(t, mx + 18 * TS + 8, y + 4 + 2 * TS, db, C_MUTE, TS);
        for (uint8_t i = 0; i < of && i < 5; i++) {
            const int dx = mx + 6 + i * (6 + 3 * TS), dy2 = y + th - 4 - TS * 2;
            if (i == no) t.fillCircle(dx, dy2, 1 + TS, kd.c); else t.drawCircle(dx, dy2, 1 + TS, C_MUTE);
        }
    }
}

// ---- 4. the numbers ---------------------------------------------------------------
// The guest with the most to say about it: the most samples heard.
int8_t numbersGuest() {
    int8_t best = -1; int bn = 0;
    for (uint8_t g = 0; g < s_guestN; g++) { const SigHist* h = histOf(s_guest[g].mac); int c = 0; if (h) for (uint8_t i = 0; i < h->n; i++) if (h->v[i] > -100) c++; if (c > bn) { bn = c; best = (int8_t)g; } }
    return best;
}
void arcDots(TFT_eSPI& t, int cx, int cy, int r, float a0, float a1, int dot, uint16_t c) {
    const int steps = (int)((a1 - a0) * r / (dot > 1 ? dot : 1)) + 1;
    for (int i = 0; i <= steps; i++) { const float a = a0 + (a1 - a0) * i / (steps ? steps : 1); t.fillCircle(cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), dot, c); }
}
void segCatchNum(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const Guest& g = s_guest[s_run[s_idx].arg < s_guestN ? s_run[s_idx].arg : 0];
    const Kind kd = kindOf(g.type);
    ribs(t, 0, H - STRIP_H, PAL_DARK, now);
    dotGlobe(t, W * 84 / 100, SY(46), SY(28), now, mix565(C_BLACK, kd.c, 0.4f), mix565(C_BLACK, kd.c, 0.2f));
    // the header strap
    const int hh = SY(26);
    bar(t, 0, 0, W, hh, C_INK); bar(t, 0, hh - 1, W, 1, kd.c);
    iconFor(t, g.type, g.title, SX(14), hh / 2, hh / 2 - 3);
    char hd[40]; snprintf(hd, sizeof hd, "BY THE NUMBERS: %s", g.title);
    const uint8_t hc = sfFit(F_SHOUT, hd, W - SX(36), (int)((hh - 6) / K));
    ft(t, SX(28), (hh - sfCap(hc)) / 2, hd, C_WHITE, hc);
    // the signal over the last half hour, a sample a minute
    const SigHist* hs = histOf(g.mac);
    int8_t v[30]; int n = 0;
    if (hs) { n = hs->n; memcpy(v, hs->v, n); }
    if (s_demo || n < 2) { n = 30; for (int i = 0; i < 30; i++) { const float s = g.rssi - 10 + 14 * sinf(i * 0.5f + g.mac[5]) * cosf(i * 0.17f) + ((int)(hash32(i * 7u + g.mac[4]) % 7) - 3); v[i] = (int8_t)(s < -90 ? -90 : s > -40 ? -40 : s); } v[29] = g.rssi; }
    const int cx = SX(30), cy = hh + SY(10), cw = W * 52 / 100, ch = SY(76);
    bar(t, cx, cy, cw, ch, C_INK);
    static const char* const YL[3] = { "-40", "-65", "-90" };
    for (int k = 0; k <= 2; k++) { const int yy = cy + k * ch / 2; bar(t, cx, yy, cw, 1, C_LINE); txt(t, cx - 4 - tw(t, YL[k], 1), yy - 4, YL[k], C_MUTE, 1); }
    txt(t, cx, cy + ch + 3, "30M AGO", C_MUTE, 1); txt(t, cx + cw - tw(t, "NOW", 1), cy + ch + 3, "NOW", C_MUTE, 1);
    const float draw = prog(segT, 200, 1600);
    const int last = (int)((n - 1) * draw);
    int px = -1, py = 0;
    for (int i = 0; i <= last; i++) {
        if (v[i] <= -100) { px = -1; continue; }
        const int xx = cx + (30 - n + i) * cw / 29, yy = cy + (-40 - (v[i] < -90 ? -90 : v[i] > -40 ? -40 : v[i])) * ch / 50;
        if (px >= 0) { t.drawLine(px, py, xx, yy, kd.c); t.drawLine(px, py + 1, xx, yy + 1, kd.c); }
        px = xx; py = yy;
    }
    if (draw >= 1 && px >= 0) t.fillCircle(px, py, 2 + TS, C_WHITE);
    // how close: a gauge from FAR to NEAR
    const int gx = W * 80 / 100, gy = cy + SY(72), gr = SY(40);
    arcDots(t, gx, gy, gr, 3.14159f, 6.28318f, (int)(3 * K), C_LINE);
    const float nearK = (g.rssi + 90) / 45.0f < 0 ? 0 : (g.rssi + 90) / 45.0f > 1 ? 1 : (g.rssi + 90) / 45.0f;
    const float sw = out3(prog(segT, 400, 1300)), wob = sinf(now / 260.0f) * 0.03f;
    if (nearK * sw > 0.01f) arcDots(t, gx, gy, gr, 3.14159f, 3.14159f + 3.14159f * nearK * sw, (int)(3 * K), kd.c);
    const float na = 3.14159f * (1 + nearK * sw + wob);
    t.drawLine(gx, gy, gx + (int)(cosf(na) * (gr - 6)), gy + (int)(sinf(na) * (gr - 6)), C_WHITE); t.drawLine(gx + 1, gy, gx + 1 + (int)(cosf(na) * (gr - 6)), gy + (int)(sinf(na) * (gr - 6)), C_WHITE);
    t.fillCircle(gx, gy, 2 + TS, C_WHITE);
    txt(t, gx - gr - 6, gy + 5, "FAR", C_MUTE, 1); txt(t, std::min(gx + gr + 6, W - 2) - tw(t, "NEAR", 1), gy + 5, "NEAR", C_MUTE, 1);
    const uint8_t lc = sfPx(F_ROUND, TS > 1 ? 14 : 10);
    ftC(t, std::min(gx, W - 2 - sfW("HOW CLOSE", lc) / 2), cy - 2, "HOW CLOSE", kd.c, lc);
    char dist[12]; distOf(g.rssi, dist, sizeof dist);
    const uint8_t dc = sfPx(F_NEWS, TS > 1 ? 22 : 16);
    ftC(t, gx, gy + (int)(6 * K), dist, C_WHITE, dc);
    // how long: minutes in range out of the last hour, as a ring
    const uint32_t with = (g.lastSeen - g.firstSeen) / 60000u, mins = with > 60 ? 60 : with ? with : 1;
    const int rx = SX(62), ry = cy + ch + SY(48), rr = SY(25);
    const float fill = mins / 60.0f * out3(prog(segT, 700, 1800));
    arcDots(t, rx, ry, rr, -1.5708f, 4.7124f, (int)(3 * K), C_LINE);
    if (fill > 0.01f) arcDots(t, rx, ry, rr, -1.5708f, -1.5708f + 6.28318f * fill, (int)(3 * K), C_YEL);
    char mn[8]; snprintf(mn, sizeof mn, "%lu", (unsigned long)(mins * prog(segT, 700, 1800) + 0.5f));
    const uint8_t mc = sfPx(F_NEWS, TS > 1 ? 22 : 16);
    ftC(t, rx, ry - sfCap(mc) / 2 - SY(4), mn, C_WHITE, mc); txt(t, rx - tw(t, "MIN", 1) / 2, ry + SY(7), "MIN", C_MUTE, 1);
    const int plx = W * 62 / 100;
    uint8_t lcr = lc; while (((lcr - 16) & 7) > 0 && sfW("IN RANGE", lcr) > plx - SX(6) - (rx + rr + SX(10))) lcr--;   // a narrow panel: smaller, so PLACES keeps its own column
    ft(t, rx + rr + SX(10), ry - SY(20), "IN RANGE", C_YEL, lcr);
    txt(t, rx + rr + SX(10), ry - SY(2), "OUT OF THE", C_MUTE, 1); txt(t, rx + rr + SX(10), ry + SY(8), "LAST HOUR", C_MUTE, 1);
    // where: one dot a place
    ft(t, plx, ry - SY(20), "PLACES", C_PINK, lc);
    for (int i = 0; i < 4; i++) { const int dx = plx + SX(8) + i * SX(22); if (i < (g.stops ? g.stops : 1)) t.fillCircle(dx, ry + SY(4), SY(7), C_PINK); else t.drawCircle(dx, ry + SY(4), SY(7), C_LINE); }
    uint8_t fc = sfPx(F_ROUND, TS > 1 ? 12 : 9);
    while (((fc - 16) & 7) > 0 && sfW("SIGNAL IS A HINT, NOT A TAPE MEASURE.", fc) > W - 4) fc--;   // a narrow panel: smaller, not cut off
    ftC(t, W / 2, H - STRIP_H - sfCap(fc) - SY(5), "SIGNAL IS A HINT, NOT A TAPE MEASURE.", C_MUTE, fc);
    char cr[64]; snprintf(cr, sizeof cr, "# THE NUMBERS ON %s  # " SHOW_K_INFO " FOR MORE INFO  ", g.title);
    tapArea(0, hh, W, H - STRIP_H - hh);
    strip(t, eng, now, "DATA", cr, kd.c);
}

// ---- the roundup: three or more at once ------------------------------------------
// A crowded room makes several BREAKINGs at once. Back to back they are a
// siren loop, so past two the show runs one calm card of them all instead:
// a tile each, dropping in, the lit one tappable for its file.
uint8_t hotGuests(uint8_t* out) {
    uint8_t n = 0;
#if defined(SQW_AD_LAB)
    if (getenv("SQUACHSIM_ALLHOT")) { for (uint8_t g = 0; g < s_guestN && g < atoi(getenv("SQUACHSIM_ALLHOT")); g++) out[n++] = g; return n; }
#endif
    for (uint8_t g = 0; g < s_guestN && n < GUEST_CAP; g++) if (s_guest[g].hot) out[n++] = g;
    if (!n) for (uint8_t g = 0; g < s_guestN && n < GUEST_CAP; g++) out[n++] = g;   // they cooled: show who was here
    return n;
}
void segRoundup(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    uint8_t ids[GUEST_CAP]; const uint8_t n = hotGuests(ids);
    t.fillRect(0, 0, W, H - STRIP_H, rgb(14, 6, 22));
    for (int y = 0; y < H - STRIP_H; y += 4) t.drawFastHLine(0, y, W, rgb(20, 10, 32));
    // the header slides in: BREAKING, and how many
    const int hh = bnH(BS::MD) + (int)(8 * K);
    const int hx = (int)(-(1 - out3(prog(segT, 0, 450))) * W);
    bar(t, hx, 0, W, hh, C_RED); bar(t, hx, hh, W, 2, C_WHITE);
    char head[32]; snprintf(head, sizeof head, "BREAKING * %u CATCH%s", (unsigned)n, n == 1 ? "" : "ES");
    const BS hz = bnFit(head, W - 20, BS::MD);
    bng(t, hx + 10, (hh - bnH(hz)) / 2 + 1, head, C_WHITE, hz);
    if ((now / 500) & 1) t.fillCircle(hx + W - 10 - 2 * TS, hh / 2, 2 + TS, C_WHITE);   // on air
    // the tiles: 3 across for three, 2 by 2 for four
    const int cols = n == 4 ? 2 : n, rows = (n + cols - 1) / cols;
    const int capH = 8 * TS + 10;                                    // his line along the bottom
    const int gx = (int)(8 * K), top = hh + (int)(8 * K), bot = H - STRIP_H - capH - (int)(6 * K);
    const int tw0 = (W - gx * (cols + 1)) / cols, th0 = (bot - top - gx * (rows - 1)) / rows;
    const uint32_t LIT0 = 2000, LIT = 2600;
    const int lit = segT >= LIT0 ? (int)(((segT - LIT0) / LIT) % n) : -1;
    for (uint8_t i = 0; i < n; i++) {
        const Guest& g = s_guest[ids[i]];
        const Kind kd = kindOf(g.type);
        const float d = out3(prog(segT, 500 + i * 300, 850 + i * 300));
        if (d <= 0) continue;
        const int c = i % cols, r = i / cols;
        const int x = gx + c * (tw0 + gx), y = top + r * (th0 + gx) - (int)((1 - d) * SY(20));
        const bool on = (int)i == lit;
        bar(t, x, y, tw0, th0, rgb(8, 4, 14));
        t.drawRect(x, y, tw0, th0, on ? C_YEL : kd.c); if (on) t.drawRect(x + 1, y + 1, tw0 - 2, th0 - 2, C_YEL);
        bar(t, x, y, 3, th0, kd.c);
        // the picture, then its name, kind and how close
        const bool tall = th0 > tw0 * 6 / 10;                        // narrow tiles stack, wide ones sit side by side
        const uint8_t nc0 = sfPx(F_BLOCK, TS > 1 ? 16 : 11), kc0 = sfPx(F_ROUND, TS > 1 ? 12 : 9), sc0 = sf(F_ROUND, 10);
        const int words = sfCap(nc0) + (int)(5 * K) + sfCap(kc0) + 6 + (int)(4 * K) + sfCap(sc0);   // name, chip, status
        int ir = tall ? tw0 * 30 / 100 : th0 * 32 / 100;
        if (tall && 2 * ir + 10 + words > th0 - 8) ir = (th0 - 18 - words) / 2;
        const int top0 = tall ? y + (th0 - (2 * ir + 10 + words)) / 2 : y;
        const int icx = tall ? x + tw0 / 2 : x + 8 + ir + 2, icy = tall ? top0 + ir + 2 : y + th0 / 2;
        t.fillCircle(icx, icy, ir + 2, rgb(20, 22, 40)); t.drawCircle(icx, icy, ir + 2, kd.c);
        iconFor(t, g.type, g.title, icx, icy, ir - 1);
        const int tx = tall ? x + 6 : icx + ir + 8, tr = x + tw0 - 6, twd = tr - tx;
        int ty = tall ? icy + ir + 8 : y + (th0 - words) / 2;
        uint8_t nc = sfFit(F_BLOCK, g.title, twd, 11);
        if (sfW(g.title, nc) > twd) nc = lblCode(g.title, twd, 11);   // the round face before it spills
        if (tall) ftC(t, x + tw0 / 2, ty, g.title, C_WHITE, nc); else ft(t, tx, ty, g.title, C_WHITE, nc);
        ty += sfCap(nc) + (int)(5 * K);
        const uint8_t kcode = sfPx(F_ROUND, TS > 1 ? 12 : 9);
        const int kw = sfW(kd.word, kcode) + 8, kh = sfCap(kcode) + 6;
        const int kx = tall ? x + (tw0 - kw - 22 * TS) / 2 : tx;
        bar(t, kx, ty, kw, kh, kd.c); ft(t, kx + 4, ty + 3, kd.word, C_INK, kcode);
        sigBars(t, kx + kw + 5, ty + kh - 9 * TS, g.rssi, TS);
        ty += kh + (int)(4 * K);
        const char* st = g.stops >= 2 ? "FOLLOWING" : "IN THE ROOM";
        const uint8_t scode = lblCode(st, tall ? tw0 - 8 : twd, 10);
        if (ty + sfCap(scode) < y + th0 - 4) { if (tall) ftC(t, x + tw0 / 2, ty, st, g.stops >= 2 ? C_RED : C_MUTE, scode); else ft(t, tx, ty, st, g.stops >= 2 ? C_RED : C_MUTE, scode); }
        if (on) {   // the lit one: tap it for its file
            const uint8_t pc = sfPx(F_ROUND, TS > 1 ? 11 : 8);
            const char* pl = SHOW_K_INFO;
            const int pw = sfW(pl, pc) + 10, ph = sfCap(pc) + 6;
            bar(t, x + tw0 - pw - 3, y + th0 - ph - 3, pw, ph, C_YEL); ft(t, x + tw0 - pw + 2, y + th0 - ph, pl, C_INK, pc);
            s_story = (int8_t)ids[i]; tapArea(x, y, tw0, th0);
        }
    }
    if (lit < 0) s_story = -1;
    // his line, plainly, along the bottom
    static const char* const LINE[] = {
        "BUSY ROOM. HERE'S THE LOT.",
        "ONE CARD. ALL OF THEM.",
        "TOO MANY FOR SIRENS.",
        "IT'S A CROWD IN HERE.",
    };
    if (segT > 900) {
        const int cy = H - STRIP_H - capH;
        bar(t, 0, cy, W, capH, C_INK); bar(t, 0, cy, 4, capH, C_PINK);
        const char* ln = LINE[s_loop % 4];
        char who[24]; snprintf(who, sizeof who, "%s: ", anchorName());
        const uint8_t lc = sfFit(F_ROUND, ln, W - 20 - sfW(who, sfPx(F_ROUND, TS > 1 ? 14 : 10)), TS > 1 ? 14 : 10);
        const int ly = cy + (capH - sfCap(lc)) / 2;
        if (10 + sfW(who, lc) + sfW(ln, lc) <= W - 8) { ft(t, 10, ly, who, anchorC(), lc); ft(t, 10 + sfW(who, lc), ly, ln, C_WHITE, lc); }
        else ft(t, 10, ly, ln, C_WHITE, lc);
    }
    char crawl[120]; int o = snprintf(crawl, sizeof crawl, "# ");
    for (uint8_t i = 0; i < n && o < (int)sizeof crawl - 24; i++) o += snprintf(crawl + o, sizeof crawl - o, "%s  # ", s_guest[ids[i]].title);
    if (o < (int)sizeof crawl - 24) snprintf(crawl + o, sizeof crawl - o, SHOW_K_LIT "  ");
    strip(t, eng, now, "ROUNDUP", crawl, C_RED);
}
