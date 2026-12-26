// SquachWatch-CYD -- NEWSROOM's point-and-click games (DO NOT DISTURB). Included by ui_signal.cpp.
//
// The story runs in adventure_core.h; this draws it and hands it the taps. The
// room is a JPEG on the card, drawn once into the frame and left there. When
// something moves, only the 16-pixel squares it touched are decoded again, so a
// still room costs a plain CYD nothing and its rows aren't sent again either.
// Everything is laid out for 320x184 of picture over a bar, and fitted to the
// panel: across, or upright with the bar underneath.
#pragma once
#include "adventure_core.h"

constexpr int AV_W = 320, AV_H = 184;
enum AdvMode : uint8_t { AM_TITLE, AM_PLAY, AM_END };
struct AdvUi {
    Adv::Core c;
    Adv::Save old; bool hasOld, hasBack;
    AdvMode  mode;
    char     base[40], title[36];
    uint8_t* mem; uint8_t* work; size_t workLen;
    uint32_t clk, last, seen, endAt, revealTo;
    bool     note, bootDown; uint32_t bootAt;
    // the picture's place, and the bar's
    int16_t  dx, dy, dw, dh, by, bh, w, h; bool tall; float u;
    // what is on the frame now
    bool     all, was; uint8_t scr; const uint8_t* fb;
    uint32_t cell[12], mask, bar; uint16_t pic, gen; uint8_t phase; int16_t sx, sk; bool list, outl; uint8_t fade;
    int8_t   stop;    // a pointer that steps: the spot it is on
    uint32_t logAt, us, usMax; uint16_t paints;
};
AdvUi* s_ad = nullptr;
char     s_advBack[40] = ""; uint32_t s_advBackAt = 0;   // the show was left with a game on: it is back on return
inline bool advOn() { return s_ad != nullptr; }

constexpr uint16_t AC_INK = rgb(18, 6, 30), AC_HOT = rgb(255, 45, 122), AC_YEL = rgb(255, 210, 90), AC_CY = rgb(90, 240, 255), AC_DIM = rgb(200, 214, 232), AC_SLOT = rgb(36, 16, 56), AC_EDGE = rgb(122, 58, 154);

void advKey(char pre, char* k) { uint32_t h = 2166136261u; for (const char* p = s_ad->base; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u; snprintf(k, 12, "%c%08lx", pre, (unsigned long)h); }
bool advLoad(char pre, Adv::Save& s) {
    char k[12]; advKey(pre, k); Preferences p; if (!p.begin("sqadv", true)) return false;
    const size_t n = p.getBytes(k, &s, sizeof s); p.end();
    return n == sizeof s && s.ver == Adv::Save::VER && s.room < s_ad->c.nRooms && s.invN <= Adv::INV;
}
void advStore(char pre, const Adv::Save& s) { char k[12]; advKey(pre, k); Preferences p; if (!p.begin("sqadv", false)) return; p.putBytes(k, &s, sizeof s); p.end(); }

void advClose(bool back = false) {
    if (!s_ad) return;
    if (back) { snprintf(s_advBack, sizeof s_advBack, "%s", s_ad->base); s_advBackAt = millis(); } else s_advBack[0] = 0;
    Theater::advClose();
    free(s_ad->mem); free(s_ad->work); delete s_ad; s_ad = nullptr;
    s_chUntil = 0; s_showLast = 0;
    Serial.printf("[game] closed, heap %u free\n", (unsigned)ESP.getFreeHeap());
}
bool advStart(const char* base) {
    char b[40]; snprintf(b, sizeof b, "%s", base ? base : "");   // it may be the picker's own, freed below
    advClose();
    if (!Theater::advOpen(b)) return false;
    const bool keepRemote = s_remote;
    uiSignalRelease();                       // the show's 9 KB: it is not on while a game is
    s_remote = keepRemote;
    if (!Theater::advSize()) { Theater::advClose(); return false; }
    s_ad = new (std::nothrow) AdvUi();
    if (!s_ad) { Theater::advClose(); Serial.printf("[game] no room: heap %u, largest %u\n", (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)); return false; }
    AdvUi& a = *s_ad;
    snprintf(a.base, sizeof a.base, "%s", b);
#if defined(BOARD_HAS_PSRAM)
    {   const uint32_t n = Theater::advSize();   // all of it in PSRAM: no card reads once it's on
        a.mem = n && n < 2u * 1024u * 1024u ? (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM) : nullptr;
        if (a.mem && !Theater::advRead(0, a.mem, n)) { free(a.mem); a.mem = nullptr; } }
#endif
    a.workLen = Theater::advWork() + (a.mem ? 0 : 512);
    a.work = (uint8_t*)malloc(a.workLen);
    if (!a.work) { a.workLen = Theater::advWork(); a.work = (uint8_t*)malloc(a.workLen); }
    if (!a.work || !a.c.open(Theater::advRead, a.mem)) {
        Serial.printf("[game] %s would not open (%s)\n", b, a.work ? "not a game this board plays" : "no memory");
        advClose(); return false;
    }
    a.c.str(a.c.title, a.title, sizeof a.title);
    a.hasOld = advLoad('s', a.old) && a.old.on; a.hasBack = advLoad('b', a.c.back);
    a.seen = ShowMem::gameEnds(a.title);
    a.mode = AM_TITLE; a.all = true; a.last = millis(); a.clk = 1000; a.stop = -1; a.sk = -1;
    Serial.printf("[game] %s: %u rooms, %u pictures, from %s, heap %u free, %u largest\n", a.title, a.c.nRooms, a.c.nImgs, a.mem ? "memory" : "the card",
                  (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return true;
}

// ---- where things go ------------------------------------------------------------------------
void advLayout() {
    AdvUi& a = *s_ad;
    if (a.w == W && a.h == H) return;
    a.w = (int16_t)W; a.h = (int16_t)H; a.all = true;
    a.tall = W < 300 || W < H;
    if (a.tall) { a.dw = (int16_t)W; a.dh = (int16_t)(W * AV_H / AV_W); a.u = W / 240.0f; }
    else {
        int bar = H * 56 / 240; if (H > 240) bar = H * 74 / 320;
        a.dh = (int16_t)(H - bar); a.dw = (int16_t)(a.dh * AV_W / AV_H); a.u = bar / 56.0f;
        if (a.dw > W) { a.dw = (int16_t)W; a.dh = (int16_t)(W * AV_H / AV_W); }
        if (316 * a.u > W) a.u = W / 316.0f;
    }
    a.dx = (int16_t)((W - a.dw) / 2); a.dy = 0; a.by = a.dh; a.bh = (int16_t)(H - a.dh);
}
struct ARect { int16_t x, y, w, h; };
inline bool inA(const ARect& r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
ARect avSlot(int i) {
    const AdvUi& a = *s_ad; const int s = (int)(37 * a.u), p = (int)(40 * a.u);
    if (a.tall) return { (int16_t)((W - 6 * p) / 2 + i * p + 1), (int16_t)(a.by + 20 * a.u), (int16_t)s, (int16_t)s };
    return { (int16_t)((W - 316 * a.u) / 2 + 40 * a.u + i * p), (int16_t)(a.by + 18 * a.u), (int16_t)s, (int16_t)s };
}
ARect avHint() {
    const AdvUi& a = *s_ad; const ARect f = avSlot(0);
    if (a.tall) { const int y = f.y + f.h + 5; return { 4, (int16_t)y, (int16_t)(W / 2 - 6), (int16_t)(H - y - 3 < 44 * a.u ? H - y - 3 : 44 * a.u) }; }
    return { (int16_t)(f.x - 40 * a.u), f.y, (int16_t)(37 * a.u), f.h };
}
ARect avWhat() {
    const AdvUi& a = *s_ad; const ARect f = avSlot(6), h = avHint();
    if (a.tall) return { (int16_t)(W / 2 + 2), h.y, h.w, h.h };
    return { (int16_t)(f.x + 2 * a.u), f.y, (int16_t)(34 * a.u), f.h };
}
int avChipY() { return PoliceCard::stripUp() ? (TS > 1 ? 40 : 22) : 0; }
ARect avChip() { const int w = 26 * TS, h = 15 * TS; return { (int16_t)(W - w), (int16_t)avChipY(), (int16_t)w, (int16_t)h }; }
ARect avPick(int i, int n) {
    const AdvUi& a = *s_ad;
    if (a.tall) { int p = (a.bh - 6) / n; const int lo = (int)(25 * a.u), hi = (int)(38 * a.u); p = p < lo ? lo : p > hi ? hi : p; return { 4, (int16_t)(H - 3 - (n - i) * p), (int16_t)(W - 8), (int16_t)(p - 3) }; }
    int p = (int)((n > 5 ? 27 : 30) * a.u); if (p * n > a.by - 8) p = (a.by - 8) / n;
    const int w = (int)(304 * a.u) < W - 8 ? (int)(304 * a.u) : W - 8;
    return { (int16_t)((W - w) / 2), (int16_t)(a.by - 5 - (n - i) * p), (int16_t)w, (int16_t)(p - 2) };
}
// The keys on the title and the endings: one, or two side by side.
int avKeys(const char** s) {
    const AdvUi& a = *s_ad;
    if (a.mode == AM_TITLE) { if (!a.hasOld) { s[0] = "CHECK IN"; return 1; } s[0] = "KEEP GOING"; s[1] = "START OVER"; return 2; }
    if (!a.hasBack) { s[0] = "START OVER"; return 1; }
    s[0] = a.c.back.resume ? "BACK TO THE TALK" : "KEEP LOOKING"; s[1] = "START OVER"; return 2;
}
ARect avKey(int i, int n) {
    const AdvUi& a = *s_ad; const int h = a.tall ? (int)(38 * a.u) : (int)(21 * a.u), y = H - h - (a.tall ? 6 : 1);
    if (n == 1) { const int w = W * 180 / 320; return { (int16_t)((W - w) / 2), (int16_t)y, (int16_t)w, (int16_t)h }; }
    const int w = W / 2 - 10; return { (int16_t)(i ? W / 2 + 4 : 6), (int16_t)y, (int16_t)w, (int16_t)h };
}

// ---- the picture ------------------------------------------------------------------------------
const uint8_t AV_BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
inline uint8_t av332(uint16_t c, int x, int y) {   // a 565 colour, dithered as the pictures are
    const uint32_t b = AV_BAYER[(y & 3) << 2 | (x & 3)];
    return (uint8_t)((((((uint32_t)(c >> 11) * 925u) >> 8) + b) >> 4) << 5 | (((((uint32_t)(c >> 5 & 63) * 455u) >> 8) + b) >> 4) << 2 | ((((uint32_t)(c & 31) * 396u) >> 8) + b) >> 4);
}
inline void avMark(int x, int y, int w, int h) {
    int x0 = x < 0 ? 0 : x, x1 = x + w > AV_W ? AV_W : x + w, y0 = y < 0 ? 0 : y, y1 = y + h > AV_H ? AV_H : y + h;
    if (x1 <= x0 || y1 <= y0) return;
    const int a = x0 >> 4, b = (x1 - 1) >> 4; const uint32_t m = ((2u << b) - 1) & ~((1u << a) - 1);
    for (int r = y0 >> 4; r <= (y1 - 1) >> 4; r++) s_ad->cell[r] |= m;
}
bool avHit(int x, int y, int w, int h) {
    int x0 = x < 0 ? 0 : x, x1 = x + w > AV_W ? AV_W : x + w, y0 = y < 0 ? 0 : y, y1 = y + h > AV_H ? AV_H : y + h;
    if (x1 <= x0 || y1 <= y0) return false;
    const uint32_t m = ((2u << ((x1 - 1) >> 4)) - 1) & ~((1u << (x0 >> 4)) - 1);
    for (int r = y0 >> 4; r <= (y1 - 1) >> 4; r++) if (s_ad->cell[r] & m) return true;
    return false;
}
// A run of pixels at the picture's own x, y (320x184), into the squares being drawn.
void avRow(TFT_eSPI& t, int x, int y, const uint8_t* p, int n) {
    const AdvUi& a = *s_ad;
    if (y < 0 || y >= AV_H) return;
    if (x < 0) { p -= x; n += x; x = 0; }
    if (x + n > AV_W) n = AV_W - x;
    const uint32_t cells = a.cell[y >> 4]; if (n <= 0 || !cells) return;
    const int Ya = a.dy + y * a.dh / AV_H, Yb = a.dy + (y + 1) * a.dh / AV_H;
    if (Yb <= Ya) return;
    while (n > 0) {
        int k = 16 - (x & 15); if (k > n) k = n;
        if (cells >> (x >> 4) & 1) {
            if (a.dw == AV_W && s_fb) memcpy(s_fb + (size_t)Ya * s_fbW + a.dx + x, p, k);
            else {
                const int X0 = a.dx + x * a.dw / AV_W, X1 = a.dx + (x + k) * a.dw / AV_W;
                for (int X = X0, i = 0; X < X1; X++) {
                    while (i < k - 1 && a.dx + (x + i + 1) * a.dw / AV_W <= X) i++;
                    if (s_fb) for (int Y = Ya; Y < Yb; Y++) s_fb[(size_t)Y * s_fbW + X] = p[i];
                    else for (int Y = Ya; Y < Yb; Y++) t.drawPixel(X, Y, film565(p[i]));
                }
            }
        }
        x += k; p += k; n -= k;
    }
}
struct AvDst { TFT_eSPI* t; int x, y; };
void avSink(void* c, int x, int y, int w, int h, const uint8_t* px) { const AvDst& d = *(const AvDst*)c; for (int r = 0; r < h; r++) avRow(*d.t, d.x + x, d.y + y + r, px + r * w, w); }
bool avWant(void* c, int x, int y, int w, int h) { const AvDst& d = *(const AvDst*)c; return avHit(d.x + x, d.y + y, w, h); }
bool avPicture(TFT_eSPI& t, int i, int x, int y) {
    AdvUi& a = *s_ad; const Adv::Core::Img m = a.c.img(i);
    if (!m.len || !avHit(x, y, m.w, m.h)) return true;
    int last = 0; for (int r = 0; r < 12; r++) if (a.cell[r]) last = r * 16 + 16;
    AvDst d = { &t, x, y };
    return Theater::advPicture(a.mem, m.off, m.len, m.w, m.h, avSink, &d, a.work, a.workLen, avWant, last - y);
}
// The people and the things: rows of skip, count and 565 pixels.
struct AvStream {
    uint32_t off; int pos, have;
    void at(uint32_t o) { off = o; pos = have = 0; }
    uint8_t next() {
        AdvUi& a = *s_ad;
        if (a.mem) return a.mem[off++];
        if (pos >= have) { const int k = 512 - (int)(off & 511); have = Theater::advRead(off, a.work, k) ? k : 0; pos = 0; off += k; if (!have) { have = k; memset(a.work, 0, k); } }
        return a.work[pos++];
    }
    uint16_t word() { const uint16_t v = next(); return (uint16_t)(v | next() << 8); }
};
uint32_t avFrame(AvStream& s, uint32_t set, int k, int& w, int& h) {
    s.at(set); const int n = s.word(); w = s.word(); h = s.word();
    if (k >= n) k = 0;
    s.at(set + 8 + 4u * k); uint32_t o = s.word(); o |= (uint32_t)s.word() << 16;
    return o;
}
void avSquachy(TFT_eSPI& t, int k, int cx, bool flip) {
    const uint8_t dark = 0;
    for (int dy = -4; dy <= 4; dy++) for (int dx = -19; dx <= 19; dx++) if (dx * dx * 16 + dy * dy * 361 < 5776 && ((dx + dy + cx) & 1)) avRow(t, cx + dx, 161 + dy, &dark, 1);
    AvStream s; int w, h; const uint32_t o = avFrame(s, s_ad->c.oSq, k, w, h); s.at(o);
    uint8_t run[128];
    for (int y = 0; y < h; y++) {
        int x = 0; const int Y = 170 - h + y;
        for (;;) {
            const int skip = s.next(), n = s.next(); if (!n) break;
            x += skip; int left = n;
            while (left > 0) {
                const int m = left > 128 ? 128 : left; const int px = cx - w / 2 + x;
                if (flip) { const int R = 2 * cx - px - 1; for (int i = 0; i < m; i++) run[m - 1 - i] = av332(s.word(), R - i, Y); avRow(t, R - m + 1, Y, run, m); }
                else { for (int i = 0; i < m; i++) run[i] = av332(s.word(), px + i, Y); avRow(t, px, Y, run, m); }
                x += m; left -= m;
            }
        }
    }
}
// A thing from the bag, `size` pixels square, straight onto the screen.
void avIcon(TFT_eSPI& t, int k, int x0, int y0, int size) {
    AvStream s; int w, h; const uint32_t o = avFrame(s, s_ad->c.oIt, k, w, h); if (!w || !h) return; s.at(o);
    for (int y = 0; y < h; y++) {
        const int Ya = y0 + y * size / h, Yb = y0 + (y + 1) * size / h;
        for (int x = 0;;) {
            const int skip = s.next(), n = s.next(); if (!n) break;
            x += skip;
            for (int i = 0; i < n; i++, x++) {
                const uint16_t c = s.word(); const int Xa = x0 + x * size / w, Xb = x0 + (x + 1) * size / w;
                for (int Y = Ya; Y < Yb; Y++) for (int X = Xa; X < Xb; X++) t.drawPixel(X, Y, film565(av332(c, X, Y)));
            }
        }
    }
}

// ---- words --------------------------------------------------------------------------------------
int avWide(const char* s, int n, uint8_t code) { int w = 0; for (int i = 0; i < n; i++) w += sfG(sfSz(code), sfCh(code, s, s + i)).adv; return w; }
void avText(TFT_eSPI& t, int cx, int y, const char* s, uint8_t face, int cap, uint16_t c, int maxW, int al = 1, int drop = -1) {
    uint8_t code = sfPx(face, cap); while (((code - 16) & 7) > 0 && sfW(s, code) > maxW) code--;
    if (sfW(s, code) > maxW) {   // still too wide: the plain 6x8 letters, cut to what fits
        char p[48]; int n = maxW / 6; if (n > 47) n = 47; snprintf(p, sizeof p, "%.*s", n, s); n = (int)strlen(p);
        txtNow(t, al == 1 ? cx - n * 3 : al == 2 ? cx - n * 6 : cx, y + 1, p, c, 1); return;
    }
    const int x = al == 1 ? cx - sfW(s, code) / 2 : al == 2 ? cx - sfW(s, code) : cx;
    if (drop >= 0) sfNow(t, x + 2, y + 2, s, (uint16_t)drop, code, -30000, 30000);
    sfNow(t, x, y, s, c, code, -30000, 30000);
}
struct AvWrap { uint8_t n, at[8], len[8]; };
void avWrap(const char* s, uint8_t code, int maxW, AvWrap& w) {
    w.n = 0; int i = 0; const int L = (int)strlen(s);
    while (i < L && w.n < 8) {
        int end = i, best = i;
        while (end < L) { int e = end; while (e < L && s[e] == ' ') e++; while (e < L && s[e] != ' ') e++; if (avWide(s + i, e - i, code) > maxW && best > i) break; end = best = e; }
        w.at[w.n] = (uint8_t)i; w.len[w.n++] = (uint8_t)(best - i); i = best; while (i < L && s[i] == ' ') i++;
    }
}
// Every line of the script has to fit its box: the biggest size that does.
uint8_t avFitLines(const char* s, int maxW, int maxH, int cap, AvWrap& w, int& step) {
    uint8_t code = sfPx(F_ROUND, cap);
    for (;; code--) { avWrap(s, code, maxW, w); const int c = sfCap(code); step = w.n > 2 ? c + 3 : c + 5; if (w.n * step - 3 <= maxH || !((code - 16) & 7)) return code; }
}

// ---- drawing -------------------------------------------------------------------------------------
void advChip(TFT_eSPI& t) {
    const ARect r = avChip(); t.fillRect(r.x, r.y, r.w, r.h, AC_INK); t.drawFastHLine(r.x, r.y + r.h - 1, r.w, AC_EDGE); t.drawFastVLine(r.x, r.y, r.h, AC_EDGE);
    txtNow(t, r.x + r.w / 2 - 6 * TS, r.y + 3 * TS, "TV", AC_CY, TS);
}
void advKeysDraw(TFT_eSPI& t) {
    const char* s[2]; const int n = avKeys(s);
    for (int i = 0; i < n; i++) { const ARect r = avKey(i, n); const bool cy = n == 2 && !i; t.fillRect(r.x, r.y, r.w, r.h, cy ? AC_CY : AC_HOT); avText(t, r.x + r.w / 2, r.y + (r.h - (int)(10 * s_ad->u)) / 2, s[i], F_ROUND, (int)(10 * s_ad->u), cy ? AC_INK : C_WHITE, r.w - 6); }
}
int advFound() { int n = 0; for (int i = 1; i <= s_ad->c.nEnds; i++) n += s_ad->seen >> i & 1; return n; }
void advPosed(TFT_eSPI& t, int img) {   // a whole picture, with the bar cleared under it
    AdvUi& a = *s_ad; memset(a.cell, 0, sizeof a.cell); avMark(0, 0, AV_W, AV_H);
    if (a.dx) { t.fillRect(0, 0, a.dx, a.by, C_BLACK); t.fillRect(a.dx + a.dw, 0, W - a.dx - a.dw, a.by, C_BLACK); }
    if (s_fb && s_pull) s_pull();
    avPicture(t, img, 0, 0);
    if (s_fb && s_pull) s_push();
    memset(a.cell, 0, sizeof a.cell);
    t.fillRect(0, a.by, W, H - a.by, AC_INK); t.fillRect(0, a.by, W, 2, AC_HOT);
}
void advTitle(TFT_eSPI& t) {
    AdvUi& a = *s_ad; char b[32]; advPosed(t, a.c.cover);
    const char* s[2]; const ARect k = avKey(0, avKeys(s)); const int room = k.y - a.by - 4;
    uint8_t code = sfPx(F_BLOCK, (int)(20 * a.u)); while (((code - 16) & 7) > 0 && (sfW(a.title, code) > W - 12 || sfCap(code) > room - 4)) code--;
    const int cap = sfCap(code); avText(t, W / 2, a.by + 3 + (room - cap) / 2, a.title, F_BLOCK, cap, AC_YEL, W - 10, 1, rgb(192, 20, 60));
    if (const int n = advFound()) { snprintf(b, sizeof b, "%d OF %u ENDINGS", n, a.c.nEnds); const int w = sfW(b, sfPx(F_ROUND, 9)) + 8; t.fillRect(0, 0, w, 15, AC_INK); avText(t, 4, 3, b, F_ROUND, 9, C_WHITE, W, 0); }
    advKeysDraw(t);
}
void advEnd(TFT_eSPI& t) {
    AdvUi& a = *s_ad; char b[128]; const uint32_t p = a.c.oE + 6u * (a.c.endN - 1);
    advPosed(t, a.c.u(p + 2));
    const char* s[2]; const ARect k = avKey(0, avKeys(s));
    a.c.str(a.c.u(p), b, sizeof b); avText(t, W / 2, a.by + 5, b, F_SHOUT, (int)(14 * a.u), AC_YEL, W - 8);
    a.c.str(a.c.u(p + 4), b, sizeof b); AvWrap w; int step; const int y = a.by + (int)(21 * a.u); const uint8_t code = avFitLines(b, W - 10, k.y - y - 1, (int)(10 * a.u), w, step);
    for (int i = 0; i < w.n; i++) { char l[96]; snprintf(l, sizeof l, "%.*s", w.len[i], b + w.at[i]); sfNow(t, W / 2 - sfW(l, code) / 2, y + i * step, l, C_WHITE, code, -30000, 30000); }
    snprintf(b, sizeof b, "ENDING %d OF %u", advFound(), a.c.nEnds); const int bw = sfW(b, sfPx(F_ROUND, 9)) + 8; t.fillRect(0, 0, bw, 15, AC_INK); avText(t, 4, 3, b, F_ROUND, 9, AC_CY, W, 0);
    advKeysDraw(t);
}
void advCard(TFT_eSPI& t) {
    AdvUi& a = *s_ad; char b[96]; t.fillRect(0, 0, W, H, AC_INK); t.fillRect(0, SY(84), W, 2, AC_HOT); t.fillRect(0, SY(152), W, 2, AC_HOT);
    const int k = (int)(24 * a.u);
    a.c.str(a.c.card[0], b, sizeof b); avText(t, W / 2, SY(62) - k / 2, b, F_BLOCK, k, AC_YEL, W - 16, 1, rgb(192, 20, 60));
    a.c.str(a.c.card[1], b, sizeof b); avText(t, W / 2, SY(98), b, F_SHOUT, (int)(17 * a.u), C_WHITE, W - 12);
    a.c.str(a.c.card[2], b, sizeof b); avText(t, W / 2, SY(130), b, F_ROUND, (int)(10 * a.u), AC_CY, W - 12);
    avText(t, W / 2, SY(200), SHOW_K_TAP " TO GO ON", F_ROUND, (int)(10 * a.u), AC_DIM, W - 12);
}
ARect avBoot() { return { (int16_t)SX(80), (int16_t)SY(164), (int16_t)SX(160), (int16_t)SY(66) }; }
void advBoot(TFT_eSPI& t, bool all) {
    AdvUi& a = *s_ad; const uint32_t ms = a.bootDown ? a.clk - a.bootAt : 0; const bool done = ms >= 2000;
    const uint32_t key = 7u | (uint32_t)a.bootDown << 4 | (uint32_t)done << 5;
    if (all || a.bar != key) {
        a.bar = key; const int s = SY(90); t.fillRect(0, 0, W, H, rgb(10, 2, 20));
        avIcon(t, done ? a.c.bootB : a.c.bootA, (W - s) / 2, SY(12), s);
        avText(t, W / 2, SY(112), "HOLD BOOT", F_BLOCK, (int)(20 * a.u), AC_YEL, W - 16, 1, rgb(192, 20, 60));
        const ARect r = avBoot(); t.fillRect(r.x, r.y, r.w, r.h, a.bootDown ? AC_HOT : rgb(200, 208, 220)); t.fillRect(r.x, r.y + r.h - SY(6), r.w, SY(6), rgb(106, 116, 132));
        avText(t, W / 2, r.y + (r.h - SY(6) - (int)(20 * a.u)) / 2, done ? "LET GO" : "BOOT", F_SHOUT, (int)(20 * a.u), a.bootDown ? C_WHITE : AC_INK, r.w - 8);
    }
    const int w = SX(280), v = done ? w : (int)((uint64_t)w * ms / 2000);
    t.fillRect(SX(20), SY(146), v, SY(12), done ? rgb(90, 255, 138) : AC_HOT); t.fillRect(SX(20) + v, SY(146), w - v, SY(12), rgb(42, 16, 64));
}
void advPins(TFT_eSPI& t, bool all) {
    AdvUi& a = *s_ad; Adv::Core& c = a.c; const uint32_t key = 9u | (uint32_t)c.gen << 8; const bool words = all || a.bar != key;
    if (all) {
        t.fillRect(0, 0, W, H, rgb(10, 2, 20)); avText(t, W / 2, SY(12), "FIVE PINS", F_BLOCK, (int)(20 * a.u), AC_YEL, W - 40, 1, rgb(192, 20, 60));
        t.fillRect(SX(40), SY(46), SX(240), SY(128), rgb(255, 46, 150)); t.fillRect(SX(48), SY(54), SX(224), SY(112), rgb(90, 14, 58));
        avText(t, W / 2, SY(214), SHOW_K_TAP " ANYWHERE", F_ROUND, (int)(10 * a.u), AC_DIM, W - 12);
    }
    a.bar = key;
    const int lo = c.pinLo(), hi = c.pinHi();
    for (int i = 0; i < 5; i++) {
        if (!words && i != c.pinI) continue;
        const int x = SX(60 + i * 42), w = SX(32); const bool set = i < c.pinI, now = i == c.pinI;
        t.fillRect(x, SY(60), w, SY(100), rgb(42, 6, 32));
        if (now) t.fillRect(x, SY(60 + lo), w, SY(hi - lo), rgb(30, 138, 74));
        const int v = set ? (lo + hi) / 2 : now ? c.pinAt(a.clk) : 88;
        t.fillRect(x + SX(13), SY(60 + v + 5), SX(6), SY(95 - v), set ? rgb(42, 154, 90) : rgb(200, 160, 90));
        t.fillRect(x + SX(4), SY(60 + v - 4), SX(24), SY(9), set ? rgb(90, 255, 138) : now ? C_WHITE : rgb(138, 90, 122));
    }
    if (words) { t.fillRect(0, SY(182), W, SY(24), rgb(10, 2, 20)); avText(t, W / 2, SY(187), c.pinMsg, F_ROUND, (int)(12 * a.u), c.pinBad ? rgb(255, 122, 170) : AC_CY, W - 8); }
}
void advBar(TFT_eSPI& t, bool all) {
    AdvUi& a = *s_ad; Adv::Core& c = a.c; const bool say = c.wait == Adv::SAY, ask = c.wait == Adv::PICK, look = a.clk < a.revealTo;
    int n = say ? (int)((a.clk - c.say0) / 16) : 0; if (n > c.lineLen) n = c.lineLen;
    uint32_t k = 2166136261u; auto mix = [&](uint32_t v) { k = (k ^ v) * 16777619u; };
    mix(say); mix(ask); if (say) { mix(c.lineGen); mix(n); mix(n == c.lineLen && (a.clk / 400 & 1)); }
    else { mix(c.sel + 1); mix(look); mix(a.note); mix(c.s.room); mix(a.stop + 1); mix(c.s.invN); for (int i = 0; i < c.s.invN; i++) mix(c.s.inv[i]); }
    if (!all && k == a.bar) return;
    a.bar = k;
    char b[128];
    t.fillRect(0, a.by, W, H - a.by, AC_INK); t.fillRect(0, a.by, W, 2, AC_HOT);
    if (say) {
        const uint16_t col = c.whoCol(c.who); c.str(c.whoName(c.who), b, sizeof b); const uint8_t nc = sfPx(F_ROUND, (int)(10 * a.u)); const int tabH = sfCap(nc) + 5;
        t.fillRect(0, a.by + 2, sfW(b, nc) + 10, tabH, col); sfNow(t, 5, a.by + 4, b, AC_INK, nc, -30000, 30000);
        AvWrap w; int step; const int y = a.by + tabH + 6; const uint8_t code = avFitLines(c.line, W - 14, H - y - 2, (int)((a.tall ? 14 : 12) * a.u), w, step);
        for (int i = 0; i < w.n; i++) { const int m = n - w.at[i] < w.len[i] ? n - w.at[i] : w.len[i]; if (m <= 0) break; snprintf(b, sizeof b, "%.*s", m, c.line + w.at[i]); sfNow(t, 8, y + i * step, b, C_WHITE, code, -30000, 30000); }
        if (n == c.lineLen && (a.clk / 400 & 1)) t.fillTriangle(W - 11, H - 7, W - 3, H - 7, W - 7, H - 3, col);
        return;
    }
    if (ask) { if (!a.tall) avText(t, W / 2, a.by + (a.bh - (int)(12 * a.u)) / 2, "PICK ONE", F_ROUND, (int)(12 * a.u), AC_YEL, W - 10); return; }
    char nm[64] = "";
    if (a.stop >= 0) c.str(c.spot(c.s.room, a.stop).name, nm, sizeof nm);
    if (c.sel >= 0) { char it[48]; c.str(c.itemName(c.sel), it, sizeof it); snprintf(b, sizeof b, "USE %s ON %s", it, nm[0] ? nm : "..."); }
    else if (nm[0]) snprintf(b, sizeof b, "%s", nm);
    else if (a.note) snprintf(b, sizeof b, "TAP THINGS. TAP AN ITEM, THEN A THING.");
    else c.str(c.room(c.s.room).name, b, sizeof b);
    avText(t, W / 2, a.by + 5, b, F_ROUND, (int)(10 * a.u), c.sel >= 0 ? AC_CY : AC_YEL, a.tall ? W - 8 : W - 2 * (avHint().x + avHint().w + 8));
    for (int i = 0; i < 6; i++) {
        const ARect r = avSlot(i); const bool h = i < c.s.invN, on = h && c.sel == c.s.inv[i];
        t.fillRect(r.x, r.y, r.w, r.h, on ? rgb(90, 28, 106) : AC_SLOT); t.drawRect(r.x, r.y, r.w, r.h, on ? AC_CY : h ? AC_EDGE : rgb(53, 26, 76));
        if (h) avIcon(t, c.itemIcon(c.s.inv[i]), r.x + 1, r.y + 1, r.w - 1);
    }
    const ARect h = avHint(), q = avWhat(); const int cap = (int)(9 * a.u);
    t.fillRect(q.x, q.y, q.w, q.h, look ? AC_YEL : AC_SLOT); t.drawRect(q.x, q.y, q.w, q.h, AC_EDGE);
    if (a.tall) {
        t.fillRect(h.x, h.y, h.w, h.h, AC_SLOT); t.drawRect(h.x, h.y, h.w, h.h, AC_EDGE); const int s = h.h - 4 < 36 * a.u ? h.h - 4 : (int)(36 * a.u);
        avIcon(t, 12, h.x + 4, h.y + (h.h - s) / 2, s); avText(t, h.x + 8 + s, h.y + (h.h - cap) / 2, "HINT", F_ROUND, cap + 3, AC_DIM, h.w - s - 10, 0);
        avText(t, q.x + q.w / 2, q.y + (q.h - cap) / 2, "WHAT HERE?", F_ROUND, cap + 3, look ? AC_INK : AC_YEL, q.w - 6);
    } else {
        avIcon(t, 12, h.x, h.y, h.w); avText(t, h.x + h.w / 2, a.by + 5, "HINT", F_ROUND, cap, AC_DIM, h.w);
        avText(t, q.x + q.w / 2, q.y + (int)(6 * a.u), "WHAT", F_ROUND, cap, look ? AC_INK : AC_YEL, q.w - 2); avText(t, q.x + q.w / 2, q.y + (int)(20 * a.u), "HERE?", F_ROUND, cap, look ? AC_INK : AC_YEL, q.w - 2);
    }
}
void avOutline(TFT_eSPI& t, const Adv::Core::Spot& s, uint16_t c) {
    const AdvUi& a = *s_ad; const int x0 = a.dx + s.x * a.dw / AV_W, y0 = a.dy + s.y * a.dh / AV_H, x1 = a.dx + (s.x + s.w) * a.dw / AV_W, y1 = a.dy + (s.y + s.h) * a.dh / AV_H;
    t.drawRect(x0, y0, x1 - x0, y1 - y0, c); t.drawRect(x0 + 1, y0 + 1, x1 - x0 - 2, y1 - y0 - 2, AC_INK);
}
void advRoom(TFT_eSPI& t, bool all) {
    AdvUi& a = *s_ad; Adv::Core& c = a.c;
    if (c.wait == Adv::FADE) {   // the old room goes out a dither at a time
        const int left = (int32_t)(c.until - a.clk), lv = left <= 0 ? 16 : 16 - left * 16 / 150;
        if (s_fb && lv > a.fade) {
            if (s_pull) s_pull();
            for (int y = 0; y < a.by && y < s_fbH; y++) { uint8_t* p = s_fb + (size_t)y * s_fbW; const uint8_t* b = AV_BAYER + ((y & 3) << 2); for (int x = 0; x < s_fbW; x++) if (b[x & 3] < lv) p[x] = 0; }
            if (s_pull) s_push();
            a.fade = (uint8_t)lv;
        }
        a.pic = 0xFFFF; advBar(t, all); advChip(t); return;
    }
    a.fade = 0;
    const uint32_t t0 = micros();
    const uint16_t pic = c.full ? (uint16_t)(0x8000 | c.full) : c.s.room;
    const bool say = c.wait == Adv::SAY, ask = c.wait == Adv::PICK, look = a.clk < a.revealTo && !say && !ask;
    if (pic != a.pic || (a.list && !ask) || (a.outl && !look)) all = true;
    // which of the room's extra pictures are up
    const bool talk = say && a.clk - c.say0 < c.lineLen * 60u && (a.clk / 140 & 1), wink = !say && !ask && !look && a.clk % 4200 < 130;
    const uint8_t phase = (uint8_t)(1 | talk << 1 | wink << 2 | say << 3);
    const Adv::Core::Room r = c.room(c.s.room);
    uint32_t mask = a.mask;
    if (all || a.gen != c.gen || a.phase != phase) {
        a.gen = c.gen; a.phase = phase; mask = 0; bool face = false;
        if (!c.full) for (int i = 0; i < r.nP && i < 32; i++) {
            const Adv::Core::Patch p = c.patch(r, i); bool on = false;
            switch (p.kind) { case 0: on = c.ok(p.cond); break; case 3: on = c.shown == p.arg; face |= on; break; case 1: on = talk && c.who == p.arg && !face; break; default: on = wink && !face; }
            if (!on && !(a.mask >> i & 1)) continue;
            if (on) mask |= 1u << i;
            if (on != ((a.mask >> i & 1) != 0) && !all) { const Adv::Core::Img m = c.img(p.img); avMark(p.x, p.y, m.w, m.h); }
        }
    }
    // Squachy
    int k = -1; const int sx = c.s.x;
    if (!c.full) {
        static const uint8_t MOUTH[6] = { 0, 2, 1, 3, 1, 2 };
        const bool mine = say && c.who == 0 && a.clk - c.say0 < c.lineLen * 48u;
        k = c.pose == Adv::WALKING ? 4 + ((c.steps >> 1) & 7) : c.pose == Adv::REACH ? 14 : c.pose == Adv::CHEER ? 13 : c.pose == Adv::SLEEP ? 15 : mine ? MOUTH[a.clk / 95 % 6] : 0;
        if (c.pose == Adv::WALKING && c.left) k |= 64;
    }
    if (k != a.sk || (k >= 0 && sx != a.sx)) { if (a.sk >= 0) avMark(a.sx - 46, 78, 92, 92); if (k >= 0) avMark(sx - 46, 78, 92, 92); }
    if (all) {
        avMark(0, 0, AV_W, AV_H);
        if (a.dx) { t.fillRect(0, 0, a.dx, a.by, C_BLACK); t.fillRect(a.dx + a.dw, 0, W - a.dx - a.dw, a.by, C_BLACK); }
    }
    a.pic = pic; a.mask = mask; a.sx = (int16_t)sx; a.sk = (int16_t)k;
    bool any = false; for (int i = 0; i < 12; i++) any |= a.cell[i] != 0;
    if (any) {
        if (s_fb && s_pull) s_pull();
        bool ok = avPicture(t, c.full ? c.full - 1 : r.img, 0, 0);
        for (int i = 0; ok && i < r.nP && i < 32; i++) if (mask >> i & 1) { const Adv::Core::Patch p = c.patch(r, i); ok = avPicture(t, p.img, p.x, p.y); }
        if (k >= 0 && avHit(sx - 46, 78, 92, 92)) avSquachy(t, k & 63, sx, (k & 64) != 0);
        if (s_fb && s_pull) s_push();
        memset(a.cell, 0, sizeof a.cell);
        if (!ok) a.pic = 0xFFFF;   // the card was busy: all of it again next time
        const uint32_t us = micros() - t0; a.us += us; a.paints++; if (us > a.usMax) a.usMax = us;
    }
    if (look && (any || !a.outl)) for (int i = 0; i < r.nS; i++) { const Adv::Core::Spot s = c.spot(c.s.room, i); if (c.ok(s.cond)) avOutline(t, s, AC_YEL); }
    else if (a.stop >= 0 && a.stop < r.nS && !c.busy()) avOutline(t, c.spot(c.s.room, a.stop), AC_CY);
    a.outl = look;
    advBar(t, all);
    if (ask && (any || !a.list || all)) for (int i = 0; i < c.pickN; i++) {
        const ARect q = avPick(i, c.pickN); char b[96]; c.str(c.pickStr[i], b, sizeof b); const int cap = (int)(12 * a.u);
        t.fillRect(q.x, q.y, q.w, q.h, AC_INK); t.drawRect(q.x, q.y, q.w, q.h, AC_CY); avText(t, q.x + q.w / 2, q.y + (q.h - cap) / 2, b, F_ROUND, cap, C_WHITE, q.w - 8);
    }
    a.list = ask;
    advChip(t);
}

// ---- each frame -----------------------------------------------------------------------------------
void advSpots(int x, int y, int& hit) {   // the nearest spot within seven pixels, then the smallest
    AdvUi& a = *s_ad; Adv::Core& c = a.c; hit = -1; int bd = 7, ba = 0; const Adv::Core::Room r = c.room(c.s.room);
    for (int i = 0; i < r.nS; i++) {
        const Adv::Core::Spot s = c.spot(c.s.room, i); if (!c.ok(s.cond)) continue;
        const int ddx = x < s.x ? s.x - x : x > s.x + s.w ? x - s.x - s.w : 0, ddy = y < s.y ? s.y - y : y > s.y + s.h ? y - s.y - s.h : 0, d = ddx + ddy, ar = s.w * s.h;
        if (d < bd || (d == bd && hit >= 0 && ar < ba)) { bd = d; ba = ar; hit = i; }
    }
}
void advSaves() {
    AdvUi& a = *s_ad; Adv::Core& c = a.c;
    if (c.backDue) { c.backDue = false; a.hasBack = true; advStore('b', c.back); }
    if (c.endDue) { c.endDue = false; a.mode = AM_END; a.endAt = a.clk; a.seen |= 1u << c.endN; ShowMem::addGameEnd(a.title, c.endN); Serial.printf("[game] ending %u, %d found\n", c.endN, advFound()); }
    if (c.saveDue) { c.saveDue = false; if (c.wait != Adv::OVER || !c.s.on) advStore('s', c.s); }
}
void advTick(TFT_eSPI& t, uint32_t now, bool advance) {
    AdvUi& a = *s_ad; Adv::Core& c = a.c;
    advLayout();
    if (advance) {
        const uint32_t dt = now - a.last; a.last = now;
        if (!s_remote) {   // the remote up, or a stall: the game waits
            a.clk += dt > 120 ? 120 : dt;
            if (a.mode == AM_PLAY) c.tick(a.clk);
            advSaves();
            if (c.bad) { Serial.println("[game] the card stopped answering: back to the title"); c.bad = false; const bool ok = c.open(Theater::advRead, a.mem); a.hasOld = ok && advLoad('s', a.old) && a.old.on; a.hasBack = ok && advLoad('b', c.back); a.mode = AM_TITLE; if (!ok) { advClose(); return; } }
        }
        if (now - a.logAt >= 5000) {
            a.logAt = now;
            if (a.paints) Serial.printf("[game] %u pictures drawn, %lu.%lu ms avg, %lu.%lu worst, heap %u free, %u largest\n", a.paints, (unsigned long)(a.us / a.paints / 1000), (unsigned long)(a.us / a.paints / 100 % 10),
                                        (unsigned long)(a.usMax / 1000), (unsigned long)(a.usMax / 100 % 10), (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
            a.us = a.usMax = 0; a.paints = 0;
        }
    }
    if (s_remote) { a.all = true; return; }
    // A frame that isn't kept, or one something else has drawn on: all of it.
    const bool over = Theme::toastUp(now) || Notice::up(now) != Notice::Kind::NONE, police = PoliceCard::stripUp();
    const uint8_t scr = a.mode == AM_TITLE ? 1 : a.mode == AM_END ? 2 : c.wait == Adv::CARD ? 3 : c.wait == Adv::BOOT ? 4 : c.wait == Adv::PINS ? 5 : 6;
    const bool all = a.all || !s_fb || s_fb != a.fb || scr != a.scr || over || a.was || (police && scr != 6);
    if (police && scr == 6) avMark(0, 0, AV_W, (TS > 1 ? 60 : 30));
    a.was = over || police; a.fb = s_fb; a.all = false; a.scr = scr;
    switch (scr) {
        case 1: if (all) advTitle(t); break;
        case 2: if (all) advEnd(t); break;
        case 3: if (all) advCard(t); break;
        case 4: advBoot(t, all); break;
        case 5: advPins(t, all); break;
        default: advRoom(t, all); return;
    }
    advChip(t);
}
bool advTap(int x, int y, uint32_t now) {
    AdvUi& a = *s_ad; Adv::Core& c = a.c;
    {   const ARect r = avChip(); if (x >= r.x - 8 * TS && y >= r.y && y < r.y + r.h + 6 * TS) { uiSignalOpenRemote(now); return true; } }
    a.stop = -1;
    if (a.mode != AM_PLAY) {
        if (a.mode == AM_END && a.clk - a.endAt < 900) return true;
        const char* s[2]; const int n = avKeys(s); int i = -1;
        for (int k = 0; k < n; k++) { ARect r = avKey(k, n); r.y -= 16; r.h += 24; if (inA(r, x, y)) i = k; }
        if (i < 0) return true;
        a.all = true;
        if (n == 1 || i == 1) {
            a.hasOld = false;
            if (a.mode == AM_END) { a.mode = AM_TITLE; return true; }
            a.mode = AM_PLAY; a.note = true; c.begin(a.clk);
        } else if (a.mode == AM_TITLE) { a.mode = AM_PLAY; a.note = false; c.resume(a.old, a.clk); }
        else { a.mode = AM_PLAY; a.note = false; c.resume(c.back, a.clk); }
        return true;
    }
    switch (c.wait) {
        case Adv::BOOT: if (y > SY(150) && !a.bootDown) { a.bootDown = true; a.bootAt = a.clk; } return true;
        case Adv::PINS: c.pinTap(a.clk); return true;
        case Adv::CARD: if (a.clk - c.say0 > 400) c.cardDone(); return true;
        case Adv::SAY: if ((a.clk - c.say0) / 16 < c.lineLen) c.say0 = a.clk - 100000; else c.lineDone(); return true;
        case Adv::PICK: for (int i = 0; i < c.pickN; i++) if (inA(avPick(i, c.pickN), x, y)) { c.choose(i); break; } return true;
        default: break;
    }
    if (c.busy()) return true;
    if (a.note) a.note = false;
    if (y >= a.by) {
        ARect h = avHint(), q = avWhat(); if (!a.tall) { h.y = q.y = a.by; h.h = q.h = a.bh; h.w += h.x; h.x = 0; q.w = (int16_t)(W - q.x); }
        if (inA(h, x, y)) { c.startHint(a.clk); return true; }
        if (inA(q, x, y)) { a.revealTo = a.clk + 3500; return true; }
        for (int i = 0; i < 6; i++) {
            ARect r = avSlot(i); r.w += 3; r.y -= 4; r.h += 8; if (!inA(r, x, y)) continue;
            if (i >= c.s.invN) { c.sel = -1; return true; }
            const int it = c.s.inv[i];
            if (c.sel == it) { c.sel = -1; c.startLook(it, a.clk); } else if (c.sel >= 0) c.startMix(c.sel, it, a.clk); else c.sel = (int8_t)it;
            return true;
        }
        return true;
    }
    const int px = (x - a.dx) * AV_W / a.dw, py = (y - a.dy) * AV_H / a.dh; int hit; advSpots(px, py, hit);
    if (hit >= 0) c.startAct(hit, c.sel, a.clk); else c.startWalk(px, a.clk);
    return true;
}
void advTouch(bool down) { AdvUi& a = *s_ad; if (a.bootDown && !down) { a.bootDown = false; a.c.bootDone(a.clk - a.bootAt, a.clk); } }
bool advWantsHold() { return s_ad && s_ad->mode == AM_PLAY && s_ad->c.wait == Adv::BOOT; }
// The places a stepping pointer stops (the T-Deck's ball).
template <class Add> void advStops(Add add) {
    AdvUi& a = *s_ad; Adv::Core& c = a.c; const ARect tv = avChip();
    if (a.mode != AM_PLAY) { const char* s[2]; const int n = avKeys(s); for (int i = 0; i < n; i++) { const ARect r = avKey(i, n); add(r.x, r.y, r.w, r.h); } }
    else if (c.wait == Adv::PICK) for (int i = 0; i < c.pickN; i++) { const ARect r = avPick(i, c.pickN); add(r.x, r.y, r.w, r.h); }
    else if (c.wait == Adv::BOOT) { const ARect r = avBoot(); add(r.x, r.y, r.w, r.h); }
    else if (c.wait != Adv::IDLE) add(0, a.by, W, H - a.by);
    else {
        const Adv::Core::Room r = c.room(c.s.room);
        for (int i = 0; i < r.nS; i++) { const Adv::Core::Spot s = c.spot(c.s.room, i); if (c.ok(s.cond)) add(a.dx + s.x * a.dw / AV_W, a.dy + s.y * a.dh / AV_H, s.w * a.dw / AV_W, s.h * a.dh / AV_H); }
        for (int i = 0; i < 6 && i < c.s.invN; i++) { const ARect q = avSlot(i); add(q.x, q.y, q.w, q.h); }
        const ARect h = avHint(), q = avWhat(); add(h.x, h.y, h.w, h.h); add(q.x, q.y, q.w, q.h);
    }
    add(tv.x, tv.y, tv.w, tv.h);
}
