// THE FIELD GUIDE's reader: see guide.h.
//
// The file (everything little-endian):
//   0    "SQGUIDE" 2, width, height, the file's own size, then where the spelling
//        words, the list of screens and the list of pictures start, and how many
//   40   the screens the board goes to by number, and the size of the biggest
//   54   each menu's color; 63: each bag's first thing and how many; 82: each menu's icon
// A screen is its buttons (where, what they do, which drawing steps are the
// button's own) and then its drawing steps, one after another: a title, words,
// boxes, buttons, pictures by number. A picture is skips, runs and spelled-out
// dots from the top left; a moving one is a whole frame, then what changes.
// Nothing is kept but the screen that is up, so a board needs about 2 KB.
#include "guide.h"
#if SQW_GUIDE
#include <Arduino.h>
#include <Preferences.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <new>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "clock.h"
#include "gnss.h"
#include "gps_find.h"
#include "settings.h"
#include "theme.h"
#if defined(ESP_PLATFORM)
#include "frame_push.h"
#include "sd_log.h"
namespace Theater { bool reelPark() __attribute__((weak)); void reelUnpark() __attribute__((weak)); }
#endif

namespace Guide {
namespace {
enum Op  : uint8_t { END, HEAD, T1, T2, RECT, BOX, PIC, PICFUN, FACE, WORD, DOTS, MASK, CROP, ANIM, SQ, NUM, CHECK, PROG, NATIVE, ZOOM };
enum Act : uint8_t { A_NONE, GO, REP, JUMP, HOME, BACK, EXIT, FUN, SAY, SKY, TICK, UNPACK, KEY, A_NUM, FLASH, BOOM, QUIET, A_ZOOM };
enum Cond: uint8_t { C_NONE, FUNOFF, BAG, TYPED, NOFIX, NOGPS };
enum Pics: uint16_t { P_SQUACHY, P_STORM, P_STORM_LIT, P_CLOUD, P_CLOUD_LIT };
const uint32_t HITS = 14;                        // where a screen's buttons start
const uint8_t  HIT = 13, DEEP = 24;
const char* const NAME = "field_guide.sqb";
const float    BIG[] = { 1, 1.5f, 2, 2.5f, 3, 4, 5 };     // a drawing's zooms: 1 is all of it
const uint8_t  BIGS = sizeof BIG / sizeof BIG[0];

#if defined(ESP_PLATFORM)
// The card's one file slot may be a film's, and its wires the panel's.
struct Card {
    bool parked;
    Card() : parked(Theater::reelPark ? Theater::reelPark() : false) { FramePush::busWant(); FramePush::busLock(); }
    ~Card() { FramePush::busUnlock(); if (parked && Theater::reelUnpark) Theater::reelUnpark(); }
};
#else
struct Card { Card() {} ~Card() {} };
#endif

uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }
uint32_t rd32(const uint8_t* p) { return rd16(p) | (uint32_t)rd16(p + 2) << 16; }

char     s_path[48] = "";
bool     s_here = false;
struct Head { uint32_t words, pages, pics, nPages, nPics; uint16_t home, about, spell, where, tag, most; uint8_t menu[9]; uint16_t icon[9]; } s_h;

// Everything held while the guide is open.
struct State {
    uint8_t  buf[512];
    int      fd = -1, n = 0, i = 0;
    uint32_t left = 0, at = 0;                   // of the run being read, and where in the file the buffer ends
    bool     bad = false;
    uint16_t stack[DEEP]; uint8_t menu[DEEP]; uint8_t deep = 0;
    uint16_t page = 0xFFFF;                      // what is in `p`: the stack's top, or its stand-in
    bool     dirty = true, fun = true;
    uint32_t sayUntil = 0, drawn = 0, tickAt = 0;
    uint16_t anim = 0xFFFF; int16_t ax = 0, ay = 0, aw = 0; uint32_t aFirst = 0, aPos = 0, aNext = 0; uint8_t aN = 0, aI = 0;
    uint8_t  native = 0;
    bool     upright = false;                    // held the tall way: only a note about it
    int8_t   lit = -1, shown = -1;               // the button under the finger, and the one drawn that way
    bool     finger = false; int16_t fx[3], fy[3]; uint8_t fn = 0; uint32_t fAt = 0, fSeen = 0;
    char     word[41] = "", num[11] = "5";
    uint64_t ticks = 0;
    uint32_t flashAt = 0, heard = 0; float mi = -1, was = -1; bool far = false;      // the storm counter
    uint16_t zoom = 0xFFFF; uint8_t zl = 2; bool onZoom = false, zmove = false, drag = false; uint8_t zHeld = 0, miss = 0; int16_t dx = 0, dy = 0;      // the drawing being looked at up close
    float    zx = .5f, zy = .5f, zX = 0, zY = 0, zw = 1, zh = 1, dX = 0, dY = 0;     // its spot in the middle; its corner and size on the screen; the corner when the finger landed
    uint8_t* p = nullptr;
} *s = nullptr;

// ---- reading ----------------------------------------------------------------
void seek(uint32_t at, uint32_t len) {
    if (at >= s->at - (uint32_t)s->n && at < s->at && s->n) s->i = (int)(at - (s->at - (uint32_t)s->n));      // it is in the buffer already
    else { s->n = s->i = 0; s->at = at; if (::lseek(s->fd, (off_t)at, SEEK_SET) < 0) s->bad = true; }
    s->left = len;
}
int get() {
    if (!s->left) return 0;
    if (s->i >= s->n) {
        const int k = s->bad ? -1 : (int)::read(s->fd, s->buf, sizeof s->buf);
        if (k <= 0) { s->bad = true; s->left = 0; return 0; }
        s->n = k; s->i = 0; s->at += (uint32_t)k;
    }
    s->left--;
    return s->buf[s->i++];
}
void get(uint8_t* to, uint32_t n) { while (n--) *to++ = (uint8_t)get(); }
bool readHead(int fd) {
    uint8_t b[100];
    if (::read(fd, b, sizeof b) != (int)sizeof b || memcmp(b, "SQGUIDE\x02", 8) || rd16(b + 8) != 320 || rd16(b + 10) != 240) return false;
    const off_t size = ::lseek(fd, 0, SEEK_END);
    if (size < 128 || (uint32_t)size != rd32(b + 12)) return false;          // half a copy is no copy
    s_h.words = rd32(b + 16); s_h.pages = rd32(b + 20); s_h.pics = rd32(b + 24); s_h.nPages = rd32(b + 28); s_h.nPics = rd32(b + 32);
    s_h.home = rd16(b + 40); s_h.about = rd16(b + 42); s_h.spell = rd16(b + 44); s_h.where = rd16(b + 46); s_h.tag = rd16(b + 48); s_h.most = rd16(b + 50);
    memcpy(s_h.menu, b + 54, 9);
    for (uint8_t i = 0; i < 9; i++) s_h.icon[i] = rd16(b + 82 + 2 * i);
    return s_h.nPages && s_h.most >= HITS && s_h.most < 8192;
}

// ---- colors -----------------------------------------------------------------
// Under 256 a dot as the frame keeps it; from 256 one of the theme's.
uint16_t of332(uint8_t c) { const uint16_t r = c >> 5, g = (c >> 2) & 7, b = c & 3; return (uint16_t)((r << 2 | r >> 1) << 11 | (g << 3 | g) << 5 | (b << 3 | b << 1 | b >> 1)); }
uint16_t menuColor();
uint16_t color(uint16_t c) {
    if (c < 256) return of332((uint8_t)c);
    switch (c - 256) {
        case 0: return Theme::BG;         case 1: return Theme::TASKBAR;      case 2: return Theme::PURPLE; case 3: return Theme::CYAN;
        case 4: return Theme::VAPOR_PINK; case 5: return Theme::VAPOR_YELLOW; case 6: return Theme::GREEN;  case 7: return Theme::RED;
        case 9: return Theme::AMBER;      case 10: return 0x4C9F;             case 11: return 0xB6C0;       case 12: return menuColor();
        default: return Theme::WHITE;
    }
}
uint16_t menuColor() { const uint8_t m = s->deep ? s->menu[s->deep - 1] : 255; return color((uint16_t)(256 + (m < 9 ? s_h.menu[m] : 2))); }
uint16_t mix(uint16_t c, uint16_t base, int pct) { return Theme::blend(c, base, (uint16_t)(256 - pct * 256 / 100)); }

// ---- pictures ---------------------------------------------------------------
struct Pic { uint32_t at; uint16_t w, h; uint8_t n, kind; };
Pic picAt(uint16_t i) {
    uint8_t b[12]; seek(s_h.pics + 12u * i, 12); get(b, 12);
    return { rd32(b), rd16(b + 4), rd16(b + 6), b[8], b[9] };
}
// `len` bytes of dots, from dot (0, row0) of a picture w wide, shown at x, y:
// of it only cw by ch from (sx, row0). `ink`: how much of that color, 0 to 3.
void dots(TFT_eSPI& t, uint32_t len, int w, int x, int y, int sx, int cw, int ch, int32_t ink) {
    s->left = len;
    int cx = 0, cy = 0;
    while (s->left && cy < ch) {
        const int b = get(); int n, c = -1; bool spell = false;
        if (b >= 128) { n = b - 127; spell = true; }
        else if (b >= 64) { n = b - 63; c = get(); }
        else if (b == 63) { n = get(); n |= get() << 8; }
        else n = b + 1;
        if (spell && ink < 0) {
            while (n--) {
                const uint16_t v = of332((uint8_t)get());
                if (cx >= sx && cx < sx + cw && cy < ch) t.drawPixel(x + cx - sx, y + cy, v);
                if (++cx == w) { cx = 0; cy++; }
            }
            continue;
        }
        while (n > 0 && cy < ch) {
            int k = w - cx; if (k > n) k = n;
            if (spell) { k = 1; c = get(); }
            if (c >= 0) {
                int a = cx < sx ? sx : cx, e = cx + k > sx + cw ? sx + cw : cx + k;
                if (ink < 0) { if (e > a) t.drawFastHLine(x + a - sx, y + cy, e - a, of332((uint8_t)c)); }
                else for (; a < e; a++) t.drawPixel(x + a - sx, y + cy, c == 3 ? (uint16_t)ink : Theme::blend(t.readPixel(x + a - sx, y + cy), (uint16_t)ink, (uint16_t)(c * 85)));
            }
            n -= k; cx += k; if (cx >= w) { cx = 0; cy++; }
        }
    }
    s->left = 0;
}
void picture(TFT_eSPI& t, uint16_t i, int x, int y, int32_t ink = -1) {
    const Pic p = picAt(i); uint8_t b[6];
    seek(p.at, 6); get(b, 6);
    dots(t, rd32(b + 2), p.w, x, y, 0, p.w, p.h, ink);
}
void crop(TFT_eSPI& t, const uint8_t* o) {
    const Pic p = picAt(rd16(o)); const int sx = rd16(o + 2), sy = rd16(o + 4), cw = rd16(o + 9), ch = o[11]; uint8_t b[4];
    seek(p.at + 4u * sy, 4); get(b, 4);
    seek(p.at + 4u * (p.h + 1u) + rd32(b), 0x7FFFFFFF);
    dots(t, 0x7FFFFFFF, p.w, (int16_t)rd16(o + 6), o[8], sx, cw, ch, -1);
}
// A drawing at the zoom picked, over the whole screen but the bottom row. Each
// row of it on the screen is an even mix of the rows and dots it covers, so
// neither the small nor the big ones turn to steps.
void zoomed(TFT_eSPI& t) {
    const int VW = 320, VH = 198;
    const Pic p = picAt(s->zoom);
    const float fit = (float)VW / p.w < (float)VH / p.h ? (float)VW / p.w : (float)VH / p.h, k = fit * BIG[s->zl], w = p.w * k, h = p.h * k;
    auto corner = [](float& c, float n, float v) { if (n <= v) return (v - n) / 2; float a = v / 2 - c * n; if (a > 0) a = 0; if (a < v - n) a = v - n; c = (v / 2 - a) / n; return a; };
    const float X = corner(s->zx, w, VW), Y = corner(s->zy, h, VH);
    s->zX = X; s->zY = Y; s->zw = w; s->zh = h; s->zmove = false;
    t.fillRect(0, 0, VW, VH, TFT_WHITE);
    const int x0 = X > 0 ? (int)X : 0, x1 = X > 0 ? (int)(X + w) : VW, y0 = Y > 0 ? (int)Y : 0, y1 = Y > 0 ? (int)(Y + h) : VH, n = x1 - x0;
    // 16.16 for where a dot of the screen falls in a row; sizes here are small enough
    const int32_t step = (int32_t)(65536 / k), from = (int32_t)((x0 + .5f - X) / k * 65536);
    uint8_t* m = (uint8_t*)malloc((size_t)p.w + 1 + (size_t)n * 4);
    if (!m) return;
    uint16_t* sum = (uint16_t*)m; uint8_t *lo = m + n * 2, *hi = lo + n, *row = hi + n;      // the mix so far, the last two rows at this width, and a row as it is
    int have = -1, before = -1;                                              // the rows in `hi` and `lo`
    const uint32_t body = p.at + 4u * (p.h + 1u);
    auto next = [&](int r) {                                                 // row r into `hi`, what was there into `lo`
        if (r > p.h - 1) r = p.h - 1;
        if (r < 0) r = 0;
        before = have;
        if (r == have) { memcpy(lo, hi, n); return; }
        if (r != have + 1 || have < 0) { uint8_t b[4]; seek(p.at + 4u * r, 4); get(b, 4); seek(body + rd32(b), 0x7FFFFFFF); }
        uint8_t* q = lo; lo = hi; hi = q; have = r;
        static const uint8_t GRAY[8] = { 0, 38, 76, 113, 150, 180, 218, 255 };
        for (int c = 0; c < p.w && !s->bad; ) {
            const int b = get();
            if (b >= 128) { for (int i = b - 127; i-- && c < p.w; ) row[c++] = GRAY[get() >> 5]; }
            else { int i = b - 63; const uint8_t v = b >= 64 ? GRAY[get() >> 5] : 255; if (b < 63) i = b + 1; else if (b == 63) { i = get(); i |= get() << 8; } while (i-- && c < p.w) row[c++] = v; }
        }
        int32_t at = from;
        if (step <= 65536) {                                                 // bigger than it is: between two dots
            at -= 32768;
            for (int i = 0; i < n; i++, at += step) {
                int a = at >> 16; const int f = (at >> 8) & 255; int e = a + 1;
                if (a < 0) a = 0;
                if (e > p.w - 1) e = p.w - 1;
                if (a > e) a = e;
                hi[i] = (uint8_t)((row[a] * (256 - f) + row[e] * f) >> 8);
            }
        } else for (int i = 0; i < n; i++, at += step) {                     // smaller: all the dots it covers
            int a = (at - step / 2) >> 16, e = (at + step / 2) >> 16; uint32_t v = 0;
            if (a < 0) a = 0;
            if (e > p.w - 1) e = p.w - 1;
            if (a > e) a = e;
            for (int j = a; j <= e; j++) v += row[j];
            hi[i] = (uint8_t)(v / (uint32_t)(e - a + 1));
        }
    };
    auto dot = [&](int y, int a, int e, uint8_t v) { if (v < 218) t.drawFastHLine(x0 + a, y, e - a, of332(v < 38 ? 0 : v < 113 ? 0x49 : v < 165 ? 0x92 : 0xB6)); };
    auto kind = [](uint8_t v) { return v < 38 ? 0 : v < 113 ? 1 : v < 165 ? 2 : v < 218 ? 3 : 4; };
    for (int y = y0; y < y1 && !s->bad; y++) {
        const float at = (y + .5f - Y) / k;
        int f = 0, rows = 1;
        if (k >= 1) {
            const float a = at - .5f; const int r = a < 0 ? 0 : (int)a; f = a < 0 ? 0 : (int)((a - r) * 256);
            if (before != r || have != (r + 1 < p.h ? r + 1 : p.h - 1)) { if (have != r) next(r); next(r + 1); }
        } else {
            int a = (int)(at - .5f / k), e = (int)(at + .5f / k);
            if (e > p.h - 1) e = p.h - 1;
            if (a > e) a = e;
            memset(sum, 0, (size_t)n * 2); rows = e - a + 1;
            for (int r = a; r <= e; r++) { if (r != have) next(r); for (int i = 0; i < n; i++) sum[i] += hi[i]; }
        }
        auto val = [&](int i) { if (k >= 1) return (uint8_t)((lo[i] * (256 - f) + hi[i] * f) >> 8); const int d = (255 - sum[i] / rows) * 3 / 2; return (uint8_t)(d > 255 ? 0 : 255 - d); };      // a thin line shrunk is a faint one: half as dark again
        int a = 0; uint8_t v = val(0);
        for (int i = 1; i < n; i++) { const uint8_t u = val(i); if (kind(u) != kind(v)) { dot(y, a, i, v); a = i; v = u; } }
        dot(y, a, n, v);
    }
    free(m); s->left = 0;
    if (!s->zl) return;                                                      // all of it is up: no need to say which part
    const float q = 34.0f / (p.w > p.h ? p.w : p.h); const int a = (int)(p.w * q), b = (int)(p.h * q), x = 316 - a;
    auto part = [](float c, float n, float v, int m, int& at, int& len) { at = n <= v ? 0 : (int)(-c / n * m); len = n <= v ? m : (int)(v / n * m); if (len < 3) len = 3; if (at + len > m) at = m - len; };
    int px, pw, py, ph; part(X, w, VW, a, px, pw); part(Y, h, VH, b, py, ph);
    t.fillRect(x - 1, 3, a + 2, b + 2, TFT_BLACK); t.fillRect(x, 4, a, b, of332(0xB7)); t.fillRect(x + px, 4 + py, pw, ph, of332(0xE5));
}
// The next frame of the one that moves: how long it stays up goes in aNext.
void frame(TFT_eSPI& t, uint32_t now) {
    uint8_t b[6]; seek(s->aPos, 6); get(b, 6);
    const uint32_t len = rd32(b + 2);
    dots(t, len, s->aw, s->ax, s->ay, 0, s->aw, 240, -1);
    s->aPos += 6 + len;
    if (!s->aFirst) s->aFirst = s->aPos;                                     // after the whole one come the changes, and the last of those is back to the start
    else if (++s->aI >= s->aN) { s->aI = 0; s->aPos = s->aFirst; }
    s->aNext = now + rd16(b);
}

// ---- a button's face --------------------------------------------------------
// The box in the style picked in SETTINGS, and what to write on it with.
struct Ink { uint16_t pic, word; int32_t shade; int8_t dx, dy; uint8_t look; } s_ink;
void face(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c, bool on, bool down) {
    const uint8_t look = Theme::buttonLooksOn() ? Settings::buttonLook() : (uint8_t)Theme::LOOK_CLASSIC; const bool lit = on || down;
    int dy = 0, H = h;
    s_ink = { Theme::BG, Theme::BG, -1, 0, 0, look };
    if (look == Theme::LOOK_CLASSIC) {
        t.fillRect(x, y, w, h, lit ? Theme::PURPLE : Theme::BG); t.drawRect(x, y, w, h, Theme::PURPLE);
        s_ink.pic = s_ink.word = lit ? Theme::labelOn(Theme::PURPLE) : Theme::CYAN;
        return;
    }
    Theme::drawLookButton(t, x, y, w, h, "", c, on, down, look);
    switch (look) {
        case Theme::LOOK_GLOSS: break;
        case Theme::LOOK_DOCK:  s_ink.pic = lit ? Theme::WHITE : c; s_ink.word = Theme::WHITE; s_ink.shade = Theme::BG; H--; break;
        case Theme::LOOK_KEYS:  { const int lip = h > 32 ? 6 : h > 20 ? 4 : 2; dy = down ? lip - 1 : 0; H = h - lip; break; }
        case Theme::LOOK_NEON:  s_ink.pic = s_ink.word = mix(Theme::WHITE, c, 55); s_ink.shade = mix(c, Theme::BG, 48); break;
        default:                s_ink.pic = lit ? Theme::WHITE : mix(Theme::WHITE, c, 45); s_ink.word = Theme::WHITE; s_ink.shade = Theme::BG; break;
    }
    s_ink.dy = (int8_t)(dy + (H - h) / 2);
}
void text(TFT_eSPI& t, const char* q, int x, int y, uint8_t z, uint16_t c) {       // z 0: the 16-row font
    t.setTextFont(z ? 1 : 2); t.setTextSize(z ? z : 1); t.setTextWrap(false); t.setTextColor(c); t.setCursor(x, y); t.print(q);
}
int wide(TFT_eSPI& t, const char* q) { t.setTextFont(2); t.setTextSize(1); return t.textWidth(q); }
void word(TFT_eSPI& t, const char* q, int x, int y, uint8_t z, bool thin) {
    const uint16_t c = thin && s_ink.shade >= 0 ? s_ink.pic : s_ink.word;
    y += s_ink.dy; x += s_ink.dx;
    const uint8_t f = z > 1 ? z : 0;
    if (s_ink.shade >= 0) text(t, q, x + 2, y + 1, f, (uint16_t)s_ink.shade);
    text(t, q, x, y, f, c);
    if (s_ink.look != Theme::LOOK_CLASSIC) text(t, q, x + 1, y, f, c);
}
void bits(TFT_eSPI& t, const uint8_t* r, int x, int y, int k, uint16_t c) {
    for (int j = 0; j < 14; j++) {
        uint16_t v = rd16(r + 2 * j);
        for (int i = 0; v; i++, v <<= 1) if (v & 0x8000) {
            int n = 1; while ((uint16_t)(v << n) & 0x8000) n++;
            t.fillRect(x + i * k, y + j * k, n * k, k, c); i += n - 1; v <<= n - 1;
        }
    }
}
void box(TFT_eSPI& t, int x, int y, int w, int h, uint16_t f, int32_t edge) {
    t.fillRect(x + 2, y, w - 4, h, f); t.fillRect(x, y + 2, w, h - 4, f); t.fillRect(x + 1, y + 1, w - 2, h - 2, f);
    if (edge < 0) return;
    const uint16_t c = (uint16_t)edge;
    t.drawFastHLine(x + 3, y, w - 6, c); t.drawFastHLine(x + 3, y + h - 1, w - 6, c); t.drawFastVLine(x, y + 3, h - 6, c); t.drawFastVLine(x + w - 1, y + 3, h - 6, c);
    for (int i = 0; i < 3; i++) {
        const int a = i == 1 ? 2 : 1, b = i == 2 ? 2 : 1;
        t.drawPixel(x + a, y + b, c); t.drawPixel(x + w - 1 - a, y + b, c); t.drawPixel(x + a, y + h - 1 - b, c); t.drawPixel(x + w - 1 - a, y + h - 1 - b, c);
    }
}

// ---- the parts that are never the same twice ---------------------------------
double rdD(const uint8_t* p) { double d; memcpy(&d, p, 8); return d; }
double typed() {
    double v = 0, k = 1; bool neg = false, dot = false;
    for (const char* q = s->num; *q; q++) { if (*q == '-') neg = true; else if (*q == '.') dot = true; else { v = v * 10 + (*q - '0'); if (dot) k *= 10; } }
    return (neg ? -v : v) / k;
}
void number(char* out, size_t n, double v) {                // four figures, and a comma every three
    const double a = fabs(v); char b[32];
    if (!isfinite(v)) { snprintf(out, n, "---"); return; }
    if (a != 0 && (a >= 1e9 || a < .001)) {
        int e = (int)floor(log10(a)); double m = v / pow(10, e);
        if (fabs(m) >= 9.995) { m /= 10; e++; }
        snprintf(out, n, "%.2fe%d", m, e); return;
    }
    if (a >= 1000) snprintf(b, sizeof b, "%ld", (long)floor(v + .5)); else snprintf(b, sizeof b, "%.4g", v);
    size_t w = 0; const char* dot = strchr(b, '.'); const int whole = (int)(dot ? dot - b : (long)strlen(b));
    for (int i = 0; b[i] && w + 2 < n; i++) { out[w++] = b[i]; const int l = whole - 1 - i; if (i < whole && l > 0 && l % 3 == 0 && b[i] != '-') out[w++] = ','; }
    out[w] = 0;
}
void num(TFT_eSPI& t, const uint8_t* o) {
    const uint8_t how = o[0]; int x = rd16(o + 1); const int y = o[3]; char b[24];
    if (how == 1 || how == 2) {
        const double v = typed(), k = o[20] ? pow(10, v / 10) : (v + rdD(o + 12)) * rdD(o + 4);
        number(b, sizeof b, o[37] ? (k > 0 ? 10 * log10(k) : NAN) : k / rdD(o + 21) - rdD(o + 29));
    } else snprintf(b, sizeof b, "%s", s->num[0] || how == 0 ? s->num : "0");
    const int L = (int)strlen(b), z = how == 2 || L * 18 > 140 ? 2 : 3;
    if (how == 2)      word(t, b, x - L * 12, y, 2, false);
    else if (how == 3) text(t, b, x - L * 18, y, 3, Theme::WHITE);
    else               text(t, b, x - L * 3 * z, y, (uint8_t)z, Theme::WHITE);
}
void spellOut(TFT_eSPI& t) {
    uint8_t* w = (uint8_t*)malloc(36 * 24);
    if (!w) return;
    seek(s_h.words, 36 * 24); get(w, 36 * 24);
    const int L = (int)strlen(s->word); int x[41], row = 0; const char* say = ""; const uint8_t* e[41]; int8_t r[41];
    for (int i = 0, at = 0; i < L; i++) {
        e[i] = w; for (int k = 0; k < 36; k++) if (w[k * 24] == (uint8_t)s->word[i]) e[i] = w + k * 24;
        const int q = (int)strnlen((const char*)e[i] + 2, 10) * 12 + 12;
        if (at + q - 12 > 304) { row++; at = 0; }
        x[i] = at; r[i] = (int8_t)row; at += q;
        say = (const char*)e[i] + 12;
    }
    char b[16];
    for (int i = 0; i < L; i++) if (r[i] > row - 2) {
        snprintf(b, sizeof b, "%.10s", (const char*)e[i] + 2);
        text(t, b, 8 + x[i], 33 + (r[i] - (row > 0 ? row - 1 : 0)) * 19, 2, i == L - 1 ? Theme::VAPOR_YELLOW : Theme::WHITE);
    }
    snprintf(b, sizeof b, "%.12s", say); text(t, "Say ", 8, 70, 0, Theme::CYAN); text(t, b, 8 + wide(t, "Say "), 70, 0, Theme::CYAN);
    free(w);
    char c[48]; snprintf(c, sizeof c, "%s%s", L > 14 ? ".." : "", s->word + (L > 14 ? L - 14 : 0));
    text(t, c, 312 - (int)strlen(c) * 6, 74, 1, of332(0xB7));
}
void counter(TFT_eSPI& t, uint32_t now) {                   // see it, tap. hear it, tap. Sound covers a mile about every five seconds
    const float sec = s->flashAt ? (now - s->flashAt) / 1000.0f : 0;
    if (sec > 75) { s->flashAt = 0; s->far = true; s->dirty = true; return; }
    const uint16_t dim = of332(0x6E), pale = of332(0xB7), YE = Theme::VAPOR_YELLOW, CY = Theme::CYAN; const float m = s->flashAt ? sec / 5 : s->mi;
    const bool z = s->flashAt && (sec < .12f || (sec > .2f && sec < .32f));
    auto X = [](float v) { return 284 - (int)((v > 6.2f ? 6.2f : v) * 41); };
    char b[56];
    picture(t, z ? P_STORM_LIT : P_STORM, 0, 28);
    t.fillRect(0, 88, 320, 12, TFT_BLACK);
    for (int i = 0; i < 7; i++) {
        const bool on = m >= 0 && m < 6.5f && i == (int)(m + .5f);
        t.fillRect(X(i), 88, 1, 4, on ? YE : dim);
        if (i) { snprintf(b, sizeof b, "%d", i); text(t, b, X(i) - 2, 92, 1, on ? YE : pale); }
    }
    text(t, "MI", 8, 92, 1, pale); text(t, "YOU", 275, 92, 1, YE);
    if (!s->flashAt && s->was >= 0 && fabsf(s->was - s->mi) > 1) {
        int x = X(s->was); x = x < 30 ? 30 : x > 270 ? 270 : x;
        for (int i = 0; i < 24; i += 4) t.fillRect(x + (x < X(s->mi) ? i : -i), 84, 2, 1, of332(0x93));
        text(t, "LAST", x - 12, 76, 1, pale);
    }
    if (m >= 0) {
        int x = X(m); x = x < 38 ? 38 : x > 262 ? 262 : x;
        picture(t, z ? P_CLOUD_LIT : P_CLOUD, x - 40, 28);
        if (!z) for (int i = 0; i < 14; i++) { float k = sec * 2.2f + (s->flashAt ? 0 : (now % 90000) / 900.0f) + i * .37f; k -= (int)k; t.fillRect(x - 28 + (int)(i * 4.3f - k * 3), 56 + (int)(k * 26), 1, 4, of332(0x77)); }
        if (s->flashAt) for (int i = 0; i < 3; i++) { const int q = (int)(sec * 30 + i * 16) % 48 + 10; for (int a = -24; a <= 24; a += 6) t.fillRect(x + 30 + (int)(cosf(a / 57.3f) * q), 64 + (int)(sinf(a / 57.3f) * q), 2, 2, CY); }
    }
    t.fillRect(0, 100, 320, 50, TFT_BLACK);
    const float left = s->heard ? 1800 - (now - s->heard) / 1000.0f : 0;
    if (s->flashAt) { snprintf(b, sizeof b, "%.1f", sec); text(t, b, 10, 104, 3, YE); text(t, "seconds. Hear it? Tap THUNDER.", 14 + (int)strlen(b) * 18, 110, 0, Theme::WHITE); }
    else if (s->mi >= 0 && left > 0) {
        if (s->mi < .1f) snprintf(b, sizeof b, "RIGHT HERE"); else if (s->mi < 9.95f) snprintf(b, sizeof b, "%.1f MILES", s->mi); else snprintf(b, sizeof b, "%d MILES", (int)(s->mi + .5f));
        text(t, b, 10, 104, 3, s->mi < 2 ? Theme::PINK : YE);
        const char* d = s->was < 0 ? "" : s->mi < s->was - .2f ? "CLOSER" : s->mi > s->was + .2f ? "MOVING OFF" : "ABOUT THE SAME";
        if (*d) text(t, d, 312 - wide(t, d), 109, 0, *d == 'C' ? Theme::PINK : Theme::GREEN);
    } else if (s->heard && left <= 0) text(t, "QUIET FOR 30 MINUTES", 10, 107, 2, Theme::GREEN);
    else text(t, s->heard ? "YOU HEARD THUNDER" : s->far ? "TOO FAR TO HEAR" : "TAP THE FLASH FIRST", 10, 107, 2, Theme::WHITE);
    if (s->heard && left > 0) snprintf(b, sizeof b, "Stay in %d:%02d more. New thunder starts it over.", (int)left / 60, (int)left % 60);
    else snprintf(b, sizeof b, "%s", s->heard ? "You can go back out. Keep an ear open." : "Stay inside. If you hear it, it can hit you.");
    text(t, b, 10, 131, 0, s->heard ? (left > 0 ? YE : Theme::GREEN) : CY);
}
void spot(TFT_eSPI& t, bool minutes, uint32_t now) {        // this board's own numbers, big enough to read into a phone
    static const char* const W[] = { "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine" };
    const Gnss::Fix& f = Gnss::fix(); char b[24], q[96];
    for (int i = 0; i < 2; i++) {
        const int32_t v7 = i ? f.lon7 : f.lat7; const uint32_t a = (uint32_t)labs((long)v7); const int y = 33 + i * 60; const uint16_t c = i ? Theme::CYAN : Theme::VAPOR_YELLOW;
        const char* d = i ? (v7 < 0 ? "WEST" : "EAST") : (v7 < 0 ? "SOUTH" : "NORTH");
        if (minutes) { const uint32_t m = (uint32_t)((uint64_t)(a % 10000000u) * 60 / 10000); snprintf(b, sizeof b, "%u %02u.%03u", (unsigned)(a / 10000000u), (unsigned)(m / 1000), (unsigned)(m % 1000)); }
        else { const uint32_t r = (a + 500) / 1000; snprintf(b, sizeof b, "%u.%04u", (unsigned)(r / 10000), (unsigned)(r % 10000)); }
        const int L = (int)strlen(b), z = L * 24 > 220 ? 3 : 4;
        snprintf(q, sizeof q, "%s%s", i ? "LONGITUDE" : "LATITUDE", minutes ? ", DEGREES AND MINUTES" : "");
        auto sh = [&](const char* k, int x, int yy, uint8_t zz, uint16_t cc) { text(t, k, x + 2, yy + (zz > 2 ? 2 : 1), zz, TFT_BLACK); text(t, k, x, yy, zz, cc); };
        sh(q, 12, y, 1, Theme::WHITE); sh(b, 12, y + 10 + (z < 4 ? 4 : 0), (uint8_t)z, Theme::WHITE); sh(d, 18 + L * 6 * z, y + 22, 2, c);
        size_t n = 0; q[0] = 0;
        for (const char* k = b; *k && n + 8 < sizeof q; k++) { const char* s1 = *k == '.' ? "point" : *k == ' ' ? "," : W[*k - '0']; if (*k == ' ' && n) n--; n += (size_t)snprintf(q + n, sizeof q - n, "%s ", s1); }
        for (const char* k = d; *k && n + 1 < sizeof q; k++) q[n++] = (char)(*k | 32);
        q[n] = 0;
        box(t, 8, y + 41, wide(t, q) + 10, 17, TFT_BLACK, -1); text(t, q, 12, y + 41, 0, c);
    }
    t.fillRect(0, 154, 320, 42, TFT_BLACK); t.fillRect(0, 154, 320, 1, of332(0x15));
    t.fillCircle(15, 164, 4, now % 1000 < 500 ? Theme::GREEN : of332(0x0C));
    snprintf(q, sizeof q, "Good to about %d feet. Checked %u sec ago.", ((int)f.accM * 33 + 5) / 10, (unsigned)((now - f.atMs) / 1000 + 1));
    text(t, q, 26, 157, 0, Theme::GREEN);
    text(t, minutes ? "Rescue crews often want it this way." : "Have them read it back to you.", 26, 175, 0, Theme::WHITE);
}
void native(TFT_eSPI& t, uint32_t now) {
    if (s->native == 2) counter(t, now);
    else if (s->native >= 3) spot(t, s->native == 4, now);
}

// ---- drawing a screen's steps -----------------------------------------------
bool ticked(uint8_t bit) { return s->ticks >> bit & 1; }
void run(TFT_eSPI& t, const uint8_t* o, const uint8_t* end, bool down, uint32_t now) {
    const uint8_t* shift = nullptr;              // CLASSIC has no pictures on its buttons: the word moves over
    s_ink = { Theme::WHITE, Theme::WHITE, -1, 0, 0, 0 };
    while (o < end && *o != END && !s->bad) {
        const uint8_t k = *o++; const int x = (int16_t)rd16(o), y = o[2];
        auto str = [&](const char* q) { return q + strlen(q) + 1; };
        switch (k) {
            case HEAD: {
                const uint16_t c = color(rd16(o + 2)); const char *a = (const char*)o + 8, *b = str(a);
                t.fillRect(0, 0, 320, 240, TFT_BLACK); t.fillRect(0, 0, 320, 27, mix(c, Theme::BG, 30)); t.fillRect(0, 26, 320, 2, c);
                uint16_t i = rd16(o);
                if (i == 0xFFFE) { const uint8_t m = s->menu[s->deep - 1]; i = m < 9 ? s_h.icon[m] : 0xFFFF; }      // the menu's own
                if (i != 0xFFFF) picture(t, i, 3, 3);
                text(t, a, rd16(o + 4), 6, 2, Theme::WHITE);
                if (rd16(o + 6) && *b) text(t, b, rd16(o + 6), 6, 0, mix(Theme::WHITE, c, 45));
                o = (const uint8_t*)str(b); break;
            }
            case T1:   text(t, (const char*)o + 6, x, y, o[3], color(rd16(o + 4))); o = (const uint8_t*)str((const char*)o + 6); break;
            case T2:   text(t, (const char*)o + 5, x, y, 0, color(rd16(o + 3))); o = (const uint8_t*)str((const char*)o + 5); break;
            case RECT: t.fillRect(x, y, rd16(o + 3), o[5], color(rd16(o + 6))); o += 8; break;
            case BOX:  box(t, x, y, rd16(o + 3), o[5], color(rd16(o + 6)), rd16(o + 8) == 0xFFFF ? -1 : (int32_t)color(rd16(o + 8))); o += 10; break;
            case PIC: case PICFUN: if (k == PIC || s->fun) picture(t, rd16(o), (int16_t)rd16(o + 2), o[4] + s_ink.dy); o += 5; break;
            case FACE: {
                const int w = rd16(o + 3), h = o[5]; uint16_t c = color(rd16(o + 6)); bool on = o[8];
                if (o[9] == 1 && ticked(o[10])) c = Theme::GREEN;
                if (o[9] == 2 && s->word[0] && s->word[strlen(s->word) - 1] == (char)o[10]) c = Theme::VAPOR_YELLOW;
                if (o[9] == 3) on = s->flashAt != 0;
                if (o[9] == 4 && s->zl == (o[10] ? BIGS - 1 : 0)) c = of332(0x6E);      // as far as it goes
                if (down) t.fillRect(x, y, w, h, Theme::BG);
                face(t, x, y, w, h, c, on, down); shift = nullptr; o += 11; break;
            }
            case WORD:
                if (shift) { s_ink.dx = (int8_t)(-(x - (int16_t)rd16(shift)) / 2); shift = nullptr; }
                word(t, (const char*)o + 4, x, y, o[3] & 15, o[3] >> 4); s_ink.dx = 0; o = (const uint8_t*)str((const char*)o + 4); break;
            case DOTS: {
                const bool ink = rd16(o + 4) == 256 + 13;
                if (ink && s_ink.look == Theme::LOOK_CLASSIC) shift = o;
                else {
                    if (ink && s_ink.shade >= 0) bits(t, o + 6, x + 1, y + 1 + s_ink.dy, o[3], (uint16_t)s_ink.shade);
                    bits(t, o + 6, x, y + (ink ? s_ink.dy : 0), o[3], ink ? s_ink.pic : color(rd16(o + 4)));
                }
                o += 34; break;
            }
            case MASK: { const uint16_t c = rd16(o + 5); picture(t, rd16(o), (int16_t)rd16(o + 2), o[4] + (c == 256 + 14 ? s_ink.dy : 0), c == 256 + 14 ? s_ink.word : color(c)); o += 7; break; }
            case CROP: crop(t, o); o += 12; break;
            case ZOOM: {
                if (s->zoom != rd16(o)) { s->zoom = rd16(o); s->zl = 2; s->zx = s->zy = .5f; }
                s->onZoom = true; zoomed(t); t.fillRect(0, 198, 320, 42, TFT_BLACK);
                char b[12]; const int z = (int)(BIG[s->zl] * 10); if (z % 10) snprintf(b, sizeof b, "%d.%dx", z / 10, z % 10); else snprintf(b, sizeof b, "%dx", z / 10);
                text(t, b, 196 - (int)strlen(b) * 6, 209, 2, Theme::WHITE); o += 2; break;
            }
            case ANIM: {
                const uint16_t i = rd16(o + (s->fun ? 0 : 2)); const Pic p = picAt(i);
                s->anim = i; s->ax = (int16_t)rd16(o + 4); s->ay = o[6]; s->aw = (int16_t)p.w; s->aN = p.n; s->aI = 0; s->aPos = p.at; s->aFirst = 0;
                frame(t, now); o += 7; break;
            }
            case SQ: {
                const char* q = (const char*)o + 1; const int D = o[0];
                if (s->fun) {
                    picture(t, P_SQUACHY, 278, 32 + D);
                    if (s->sayUntil) { const int w = wide(t, q) + 10; const uint16_t c = of332(0xEF); box(t, 274 - w, 72 + D, w, 17, c, -1); t.fillRect(273, 76 + D, 4, 2, c); t.fillRect(274, 78 + D, 2, 1, c); text(t, q, 279 - w, 72 + D, 0, TFT_BLACK); }
                    else { box(t, 254, 34 + D, 22, 11, of332(0xEF), -1); for (int i = 0; i < 3; i++) t.fillRect(259 + i * 5, 39 + D, 2, 2, TFT_BLACK); }
                }
                o = (const uint8_t*)str(q); break;
            }
            case NUM:  num(t, o); o += 38; break;
            case CHECK: {
                const int cx = rd16(o), cy = o[2] + s_ink.dy; const bool on = ticked(o[3]);
                box(t, cx, cy, 15, 15, on ? Theme::GREEN : TFT_BLACK, s_ink.word); if (on) bits(t, o + 4, cx, cy, 1, Theme::BG);
                o += 32; break;
            }
            case PROG: {
                const int px = rd16(o), py = o[2], w = rd16(o + 3), h = o[5], n = o[7]; int got = 0; for (int i = 0; i < n; i++) got += ticked((uint8_t)(o[6] + i));
                char b[32]; const char* q = (const char*)o + 8; if (got < n) { snprintf(b, sizeof b, "%d of %d packed", got, n); q = b; }
                t.fillRect(px, py, w, h, of332(0x25)); t.fillRect(px, py, w * got / n, h, got == n ? Theme::GREEN : of332(0x2C));
                text(t, q, 160 - wide(t, q) / 2, py + 1, 0, got == n ? TFT_BLACK : Theme::WHITE);
                o = (const uint8_t*)str((const char*)o + 8); break;
            }
            case NATIVE: s->native = o[0]; if (o[0] == 1) spellOut(t); else native(t, now); o++; break;
            default: s->bad = true; break;
        }
    }
}
const uint8_t* hitAt(int i) { return s->p + HITS + i * HIT; }
// A button's own steps, pressed or not; one with none of its own gets an outline.
void paint(TFT_eSPI& t, int i, bool down, uint32_t now) {
    const uint8_t* h = hitAt(i); const uint16_t a = rd16(h + 9), e = rd16(h + 11); const uint8_t* ops = s->p + rd16(s->p + 12);
    if (a != 0xFFFF) { if (!down) t.fillRect(rd16(ops + a + 1), ops[a + 3], rd16(ops + a + 4), ops[a + 6], Theme::BG); run(t, ops + a, ops + e, down, now); return; }
    if (h[6] == SAY) return;
    if (down) t.drawRect(rd16(h), h[2], rd16(h + 3), h[5], Theme::WHITE); else s->dirty = true;
}

// ---- which screen ------------------------------------------------------------
bool typedAny() { return s->word[0] != 0; }
bool stands(uint8_t c, uint16_t arg, uint32_t now) {
    switch (c) {
        case FUNOFF: return !s->fun;
        case BAG:    return s->ticks >> (arg & 255) & ((1ULL << (arg >> 8)) - 1);
        case TYPED:  return typedAny();
        case NOFIX:  return !Gnss::fresh(now);
        case NOGPS:  return !gpsHere();
        default:     return false;
    }
}
// The stack's top into memory, or the screen that stands in for it just now.
void load(uint32_t now) {
    uint16_t id = s->stack[s->deep - 1];
    for (int hop = 0; hop < 4; hop++) {
        uint8_t b[4];
        if (id >= s_h.nPages) { s->bad = true; return; }
        seek(s_h.pages + 4u * id, 4); get(b, 4); const uint32_t at = rd32(b);
        seek(at, 2); get(s->p, 2); const uint16_t n = rd16(s->p);
        if (n < HITS || n > s_h.most) { s->bad = true; return; }
        seek(at + 2, n - 2u); get(s->p + 2, n - 2u);
        if (s->bad || !stands(s->p[6], rd16(s->p + 10), now)) break;
        id = rd16(s->p + 8);
    }
    s->page = id;
    const uint8_t m = s->p[3]; uint8_t& mine = s->menu[s->deep - 1];
    if (m == 255) mine = 255;
    else if (m & 128 && m != 254) mine = m & 15;
    else { mine = s->deep > 1 ? s->menu[s->deep - 2] : 255; if (mine > 8) mine = m == 254 ? 7 : m; }
}
void show(uint32_t now) { s->page = 0xFFFF; s->dirty = true; s->lit = s->shown = -1; s->sayUntil = now + 5000; }
void push(uint16_t id) {
    if (s->deep == DEEP) { memmove(s->stack + 1, s->stack + 2, (DEEP - 2) * sizeof s->stack[0]); memmove(s->menu + 1, s->menu + 2, DEEP - 2); s->deep--; }
    s->stack[s->deep] = id; s->menu[s->deep] = 255; s->deep++;
}
void keep() {
    Preferences p;
    if (p.begin("guide", false)) { p.putBytes("ticks", &s->ticks, sizeof s->ticks); p.putBool("plain", !s->fun); p.end(); }
}
// True: out of the guide.
bool act(const uint8_t* h, uint32_t now) {
    const uint16_t n = rd16(h + 7);
    if (s->stack[s->deep - 1] == s_h.about) { Preferences p; if (p.begin("guide", false)) { p.putBool("read", true); p.end(); } }
    switch (h[6]) {
        case GO:     push(n); break;
        case REP:    s->stack[s->deep - 1] = n; break;
        case JUMP:   s->deep = 0; push(s_h.home); push(n); break;
        case HOME:   s->deep = 0; push(s_h.home); break;
        case BACK:   if (s->deep > 1) s->deep--; else return true; break;
        case EXIT:   return true;
        case FUN:    s->fun = !s->fun; keep(); break;
        case SAY:    break;                                                  // show() puts the bubble back up
        case SKY: {  // the sky as it is this month, if the clock knows
            int m = 0;
            if (Clock::isSet()) { const time_t e = (time_t)Clock::nowEpoch(); struct tm d; localtime_r(&e, &d); m = d.tm_mon; }
            push((uint16_t)(n + m)); break;
        }
        case TICK:   s->ticks ^= 1ULL << (n & 63); keep(); break;
        case UNPACK: s->ticks &= ~(((1ULL << (n >> 8)) - 1) << (n & 255)); keep(); break;
        case KEY: {
            size_t L = strlen(s->word);
            if (!n) L = 0; else if (n == 8) { if (L) L--; }
            else { if (L == 40) { memmove(s->word, s->word + 1, 39); L--; } s->word[L++] = (char)n; }
            s->word[L] = 0; break;
        }
        case A_NUM: {
            size_t L = strlen(s->num);
            if (!n) L = 0; else if (n == 8) { if (L) L--; }
            else if (n == '-') { if (s->num[0] == '-') { memmove(s->num, s->num + 1, L); L--; } else if (L < 9) { memmove(s->num + 1, s->num, L); s->num[0] = '-'; L++; } }
            else if (L < 9 && (n != '.' || !strchr(s->num, '.'))) { if (!strcmp(s->num, "0") && n != '.') L = 0; s->num[L++] = (char)n; }
            s->num[L] = 0; break;
        }
        case FLASH:  s->flashAt = now ? now : 1; s->far = false; break;
        case BOOM:   if (s->flashAt) { s->was = s->mi; s->mi = (now - s->flashAt) / 5000.0f; s->flashAt = 0; } s->heard = now ? now : 1; s->far = false; break;
        case A_ZOOM: if (n ? s->zl < BIGS - 1 : s->zl > 0) s->zl += n ? 1 : -1; break;
        case QUIET:  s->flashAt = s->heard = 0; s->mi = s->was = -1; s->far = false; break;
        default:     return false;
    }
    show(now);
    return false;
}
int under(int x, int y) {
    for (int i = 0; i < s->p[2]; i++) { const uint8_t* h = hitAt(i); const int a = rd16(h), b = h[2]; if (x >= a && x < a + rd16(h + 3) && y >= b && y < b + h[5]) return i; }
    return -1;
}
// The file is open only while it is being read: the LOG and a film want the card too.
struct File {
    Card c;
    File()  { s->fd = ::open(s_path, O_RDONLY); s->n = s->i = 0; s->at = 0; s->left = 0; if (s->fd < 0) s->bad = true; }
    ~File() { if (s->fd >= 0) ::close(s->fd); s->fd = -1; s->n = s->i = 0; }
};
}  // namespace

bool here() { return s_here; }
// 0: a guide there, and whole. Else why not (errno, or 1000: not one, or only part of one).
static int at(const char* path) {
    Card c;
    const int fd = ::open(path, O_RDONLY);
    if (fd < 0) return errno ? errno : 999;
    const bool ok = readHead(fd); ::close(fd);
    return ok ? 0 : 1000;
}
void look() {
    s_here = false;
#if defined(ESP_PLATFORM)
    static const char* const IN[] = { "/sd/", "/sd/theater/" };
    int why = 998;                                                            // no card
    // The card's one open file may be the LOG's for a moment: the bus is let go between tries.
    if (SdLog::card()) for (uint8_t i = 0; i < 6 && !s_here; i++) {
        snprintf(s_path, sizeof s_path, "%s%s", IN[i & 1], NAME);
        const int e = at(s_path);
        s_here = e == 0;
        if (e != ENOENT) why = e; else if (i && why == 998) { why = e; break; }   // in neither place: that is an answer
        if (i & 1 && !s_here) delay(15);
    }
    if (s_here) Serial.printf("[guide] %s\n", s_path); else Serial.printf("[guide] none on the card (%d)\n", why);
#else
    const char* q = getenv("SQUACHSIM_GUIDE");
    if (q && *q) { snprintf(s_path, sizeof s_path, "%.47s", q); s_here = at(s_path) == 0; }
#endif
}
bool open(uint32_t now) {
    if (!s) look();
    if (!s_here) return false;
    close();
    s = new (std::nothrow) State;
    if (!s) return false;
    s->p = (uint8_t*)malloc(s_h.most);
    if (!s->p) { close(); return false; }
    Preferences p; bool read = false;
    if (p.begin("guide", true)) { p.getBytes("ticks", &s->ticks, sizeof s->ticks); s->fun = !p.getBool("plain", false); read = p.getBool("read", false); p.end(); }
    if (Settings::serious()) s->fun = false;
    push(s_h.home);
    if (!read) push(s_h.about);                  // once: whose advice this is
    show(now);
    return true;
}
void close() { if (s) { free(s->p); delete s; s = nullptr; } }
void redraw() { if (s) s->dirty = true; }
#if !defined(ESP_PLATFORM)
int  pages() { return (int)s_h.nPages; }
bool jump(uint16_t page, uint8_t menu) { if (!s || s->bad) return false; s->deep = 0; push(s_h.home); push(page); s->menu[0] = menu; show(0); return true; }
#endif

bool tick(TFT_eSPI& t, uint32_t now) {
    if (!s || s->bad) return false;
    if (t.width() < 320 || t.height() < 240) {
        // Every page is laid out for a screen on its side.
        static const char* const SAY[] = { "The pages are wide.", "On the home screen, tap the", "round arrow at the top to", "turn it, then come back.", "", "Tap anywhere to leave." };
        const int x = t.width() / 2 - 78; int y = t.height() / 2 - 70; s->upright = true;
        t.fillScreen(Theme::BG); text(t, "TURN ME", t.width() / 2 - 42, y, 2, Theme::CYAN); text(t, "SIDEWAYS", t.width() / 2 - 48, y + 20, 2, Theme::CYAN); y += 52;
        for (const char* q : SAY) { text(t, q, x, y, 1, Theme::WHITE); y += 14; }
        return true;
    }
    s->upright = false;
    if (s->sayUntil && (int32_t)(now - s->sayUntil) >= 0) { s->sayUntil = 0; if (s->anim != 0xFFFF) s->dirty = true; }
    const bool moves = s->anim != 0xFFFF && s->aN > 1;
    if (s->zmove && !s->dirty && s->page != 0xFFFF) { File f; zoomed(t); return true; }      // being dragged about
    if (s->page != 0xFFFF && !s->dirty && !(moves && (int32_t)(now - s->aNext) >= 0) && !(s->native > 1 && now - s->tickAt >= 120) && s->lit == s->shown && now - s->drawn < 20000) return false;
    File f;
    if (s->page == 0xFFFF) load(now);
    if (s->bad) return false;
    const uint8_t *ops = s->p + rd16(s->p + 12), *end = s->p + rd16(s->p);
    if (s->dirty || now - s->drawn >= 20000) {   // and once in a while for good measure: the frame is lent out now and then
        s->dirty = false; s->anim = 0xFFFF; s->native = 0; const uint16_t was = s->zoom; s->drawn = s->tickAt = now;
        s->onZoom = false; run(t, ops, end, false, now);
        if (!s->onZoom && was != 0xFFFF) s->zoom = 0xFFFF;                   // off it: the next look starts over
        if ((s->shown = s->lit) >= 0) paint(t, s->lit, true, now);
        return true;
    }
    if (s->lit != s->shown) {
        if (s->shown >= 0) paint(t, s->shown, false, now);
        if ((s->shown = s->lit) >= 0) paint(t, s->lit, true, now);
    }
    if (moves && (int32_t)(now - s->aNext) >= 0) {
        frame(t, now);
        const uint16_t over = rd16(s->p + 4);
        if (over != 0xFFFF) { run(t, ops + over, end, false, now); if (s->lit >= 0) paint(t, s->lit, true, now); }
    } else if (s->native > 1 && now - s->tickAt >= 120) { s->tickAt = now; native(t, now); }
    return true;
}

// A press is settled when the finger has gone, by where it was just before: a
// resistive panel's first reading and its last can both be a row out.
bool touch(bool down, int x, int y, uint32_t now) {
    if (!s) return true;
    if (s->bad) { s_here = false; return true; }
    if (s->upright) { const bool went = s->finger && !down; s->finger = down; return went; }
    if (s->page == 0xFFFF) { s->fn = 0; s->finger = down; return false; }   // not up yet
    if (down) {
        if (!s->finger) { s->finger = true; s->fn = 0; }
        s->miss = 0;
        if (s->fn == 3) { s->fx[0] = s->fx[1]; s->fy[0] = s->fy[1]; s->fx[1] = s->fx[2]; s->fy[1] = s->fy[2]; s->fn = 2; }
        s->fx[s->fn] = (int16_t)x; s->fy[s->fn] = (int16_t)y; s->fn++; s->fSeen = now;
        const int i = s->fn > 1 ? under(s->fx[s->fn - 2], s->fy[s->fn - 2]) : -1;
        if (s->fn > 1) s->lit = (int8_t)i;
        if (s->onZoom && s->fn > 1) {                                        // the drawing goes where the finger does
            const int X = s->fx[s->fn - 2], Y = s->fy[s->fn - 2];
            if (!s->zHeld) { s->zHeld = Y < 198 ? 1 : 2; s->drag = false; s->dx = (int16_t)X; s->dy = (int16_t)Y; s->dX = s->zX; s->dY = s->zY; }
            else if (s->zHeld == 1) {
                const int a = X - s->dx, b = Y - s->dy;
                if (abs(a) + abs(b) > 9) s->drag = true;
                if (s->drag) { s->zx = (160 - s->dX - a) / s->zw; s->zy = (99 - s->dY - b) / s->zh; s->zmove = true; }
            }
            if (s->zHeld == 1) s->lit = -1;
        }
        return false;
    }
    if (!s->finger || ++s->miss < 3 || now - s->fSeen < 60) return false;     // a gap shorter than that is the panel losing the finger, and one look after a slow drawing is not enough to tell
    s->finger = false; const int at = s->fn > 1 ? s->fn - 2 : 0; const int i = s->fn ? under(s->fx[at], s->fy[at]) : -1; s->fn = 0;
    s->lit = -1;
    const uint8_t held = s->zHeld; s->zHeld = 0;
    if (s->onZoom && held == 1) {                                            // it stayed put: that spot to the middle
        if (!s->drag) { s->zx = (s->dx - s->zX) / s->zw; s->zy = (s->dy - s->zY) / s->zh; if (!s->zl) s->zl = 2; show(now); }
        return false;
    }
    return i >= 0 && act(hitAt(i), now);
}
}
#endif
