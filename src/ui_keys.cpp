// SquachWatch-CYD — the on-screen keyboard. See include/ui_keys.h.
#include "ui_keys.h"

#include "theme.h"
#include "mesh_ui.h"
#include "privacy.h"
#include "settings.h"
#include "squachy.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

using namespace Qwerty;

namespace {

KeysJob     s_job;
Key* const  s_keys = keyStore();
uint8_t     s_keyN = 0, s_len = 0;
Aim         s_aim;
Words       s_words;
bool        s_sym = false, s_show = false, s_lead = false;   // lead: that space came with a guess
uint8_t     s_shift = 0;                                     // 1 for one letter, 2 until it is tapped off
uint32_t    s_shiftAt = 0, s_typedAt = 0, s_upAt = 0, s_downAt = 0, s_openAt = 0;
TouchFilter s_filter;
int16_t     s_x0 = 0, s_y0 = 0, s_x1 = 0, s_y1 = 0;          // where the press began, and where it was last looked at
int16_t     s_w = 0, s_h = 0, s_aimW = 0;                    // the screen it is laid out for, and leans for
int8_t      s_armed = -1, s_last = -1, s_pill = -1;
bool        s_live = false, s_slid = false;                  // a press that began on a key; one that has moved on from it
uint8_t     s_repeat = 0;

const uint32_t BOUNCE_MS = 60;        // a resistive panel dropping out for a frame
const uint32_t HOLD_MS = 420, AGAIN_MS = 75;
const int      PRESS_REACH = 10, SLIDE_REACH = 20, SLID_PX = 11;

// KEYS_TRACE_ON: where each press landed and what it typed, over serial, for
// a bench session measuring a real finger. Never in a build anyone else runs.
#ifdef KEYS_TRACE_ON
#define KEYS_TRACE(...) Serial.printf(__VA_ARGS__)
#else
#define KEYS_TRACE(...) do {} while (0)
#endif

// What is on the glass, so a tick draws only what differs.
bool     s_full = true, s_drawnSym = false, s_drawnShow = false, s_drawnCaret = false, s_drawnReveal = false;
int8_t   s_drawnLit = -1, s_drawnPill = -1, s_drawnGlow = -1;
uint8_t  s_drawnShift = 0, s_drawnHeat = 0;
uint32_t s_drawnText = 0;
const char* s_drawnSay = nullptr;
struct Rect { int16_t x, y, w, h; };
Rect     s_bubble = { 0, 0, 0, 0 }, s_caret = { 0, 0, 0, 0 };

Rect rect(int x, int y, int w, int h) { return { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h }; }
bool in(const Rect& r, int x, int y, int slop) { return x >= r.x - slop && x < r.x + r.w + slop && y >= r.y - slop && y < r.y + r.h + slop; }
bool meet(const Rect& a, int x, int y, int w, int h) { return a.w && a.x < x + w && x < a.x + a.w && a.y < y + h && y < a.y + a.h; }

struct Geom { Rect back, side, field, strip; int keys, bottom; };
Geom geom(int w, int h) {
    Geom g;
    const bool big = Theme::large(), up = h > w * 5 / 4;
    const int rh = big ? std::max(36, std::min(w, h) / 9) : 28, m = 3, bw = big ? rh * 2 : 46;
    const bool side = s_job.pad || s_job.secret, strip = s_job.words || s_job.kind == Kind::TEXT;
    const int sw = side ? (big ? rh * 8 / 5 : 42) : 0, sh = strip ? (big ? rh * 5 / 6 : 22) : 0;
    g.back = rect(m, m, bw, rh);
    g.side = rect(w - m - sw, m, sw, rh);
    g.bottom = h - 3;
    // The keys: as tall as they are allowed to be, standing on the bottom edge.
    const int rows = s_job.kind == Kind::NAME ? 4 : 5, wide = (w - 22) / 10;
    const int above = m + rh + (up ? 5 + rh + 4 : 0) + 5 + (strip ? sh + 4 : 0);
    int kh = (g.bottom - above - (rows - 1) * 4) / rows;
    const int most = std::max(44, up ? wide * 8 / 5 : wide * 9 / 8);
    if (kh > most) kh = most;
    g.keys = g.bottom - (rows * kh + (rows - 1) * 4);
    g.strip = rect(m, g.keys - 4 - sh, w - 2 * m, sh);
    // Upright the text has a row of its own; on its side it goes between the buttons.
    const int foot = (strip ? g.strip.y : g.keys) - 5;
    if (up) g.field = rect(m, m + rh + 5, w - 2 * m, foot - (m + rh + 5));
    else {
        g.field = rect(m + bw + 4, m, w - 2 * m - bw - 4 - (sw ? sw + 4 : 0), foot - m);
        g.back.h = g.side.h = g.field.h;
    }
    return g;
}

uint16_t deck()  { return Theme::blend(Theme::BG, Theme::VAPOR_PURPLE, 26); }
// The letters' caps go from sunset at the top row to dusk at the bottom one,
// and the rest are the chat's. SERIOUS MODE has two greys.
uint16_t side() { return Settings::serious() ? Theme::blend(Theme::BG, Theme::WHITE, 38) : MeshUi::face(); }
uint16_t cap(int y) {
    if (Settings::serious()) return Theme::blend(Theme::BG, Theme::WHITE, 80);
    const int top = s_keys[0].y, all = s_keys[s_keyN - 1].y - top;
    return Theme::blend(Theme::BG, Theme::blend(Theme::VAPOR_PINK, Theme::PURPLE, all ? (y - top) * 255 / all : 0), 116);
}
bool     isLetter(char c) { c &= ~0x20; return c >= 'A' && c <= 'Z'; }
char     upper(char c)    { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
bool     isMark(char c)   { return c == ',' || c == '.' || c == '?' || c == '!'; }

// The word on the end of the text: its letters, in capitals. Returns how many
// characters of the text it is, apostrophe and all.
uint8_t tail(char out[Words::LEN + 1], uint8_t& letters) {
    uint8_t from = s_len;
    while (from && (isLetter(s_job.buf[from - 1]) || s_job.buf[from - 1] == '\'')) from--;
    letters = 0;
    for (uint8_t i = from; i < s_len; i++)
        if (isLetter(s_job.buf[i]) && letters < Words::LEN) out[letters++] = upper(s_job.buf[i]);
    out[letters] = 0;
    return (uint8_t)(s_len - from);
}

void place(uint8_t i, int x, int y) { s_words.at[i][0] = (int16_t)x; s_words.at[i][1] = (int16_t)y; }

// After any change to the text. (x, y) is where the letter just added landed.
void think(bool added = false, int x = 0, int y = 0) {
    char w[Words::LEN + 1];
    uint8_t n;
    s_len = (uint8_t)strlen(s_job.buf);
    tail(w, n);
    // Letters nobody saw land -- typed on the keypad, or taken back to -- are
    // taken to have been hit square.
    for (uint8_t i = s_words.len < n ? s_words.len : n; i < n; i++)
        for (uint8_t k = 0; k < s_keyN; k++)
            if (upper(s_keys[k].ch) == w[i]) { place(i, s_keys[k].x + s_keys[k].w / 2, s_keys[k].y + s_keys[k].h / 2); break; }
    if (added && n && n <= Words::LEN) place((uint8_t)(n - 1), x, y);
    s_words.len = n;
    if (s_job.words) s_words.think(s_keys, s_keyN, w);
    // A capital starts a line, and what comes after a full stop.
    if (s_job.words && s_job.kind == Kind::TEXT && s_shift != 2) {
        uint8_t e = s_len;
        while (e && s_job.buf[e - 1] == ' ') e--;
        const char c = e ? s_job.buf[e - 1] : '.';
        s_shift = (e < s_len || !s_len) && (c == '.' || c == '?' || c == '!');
    }
}

void relay(int w, int h) {
    const Geom g = geom(w, h);
#if defined(CARDPUTER_ADV)
    s_keyN = 0;                // it types on its own keyboard, and has no room for another
    (void)g;
#else
    s_keyN = layout(s_job.kind, w, g.keys, g.bottom, s_keys, s_shift != 0, s_sym);
#endif
}

// A guess in the case it was started in.
void guessText(uint8_t i, char out[Words::LEN + 2]) {
    static const char* const START[] = { "HEY", "WHERE", "I'M" };
    static const char* const NEXT[]  = { "THE", "YOU", "TO" };
    char w[Words::LEN + 1];
    uint8_t n;
    const uint8_t size = tail(w, n);
    snprintf(out, Words::LEN + 2, "%s", n ? s_words.guess[i] : s_len ? NEXT[i] : START[i]);
    if (s_job.kind != Kind::TEXT) return;
    const char* t = s_job.buf + s_len - size;
    const bool first = n ? t[0] < 'a' : s_shift != 0, all = n > 1 ? t[0] < 'a' && t[1] < 'a' : s_shift == 2;
    if (all || (out[0] == 'I' && (!out[1] || out[1] == '\''))) { if (!all) for (char* c = out + 1; *c; c++) if (*c >= 'A') *c |= 0x20; return; }
    for (char* c = out + (first ? 1 : 0); *c; c++) if (*c >= 'A') *c |= 0x20;
}
uint8_t guessCount() {
    if (!s_job.words) return 0;
    char w[Words::LEN + 1];
    uint8_t n;
    tail(w, n);
    if (!n) return s_len ? (s_job.buf[s_len - 1] == ' ' ? 3 : 0) : s_job.kind == Kind::MESSAGE ? 3 : 0;
    return s_words.guesses;
}
Rect pill(const Rect& s, uint8_t i) { const int w = (s.w - 8) / 3; return rect(s.x + i * (w + 4), s.y, w, s.h); }

void put(char c, uint32_t now) {
    if (s_len >= s_job.max) return;
    s_job.buf[s_len++] = c;
    s_job.buf[s_len] = 0;
    s_typedAt = now;
}
void take(uint8_t n) { s_len = n > s_len ? 0 : (uint8_t)(s_len - n); s_job.buf[s_len] = 0; }

void accept(uint8_t i, uint32_t now) {
    char g[Words::LEN + 2], w[Words::LEN + 1];
    uint8_t n;
    guessText(i, g);
    const uint8_t size = tail(w, n);
    if (s_len - size + strlen(g) > s_job.max) return;
    take(size);
    for (const char* c = g; *c; c++) put(*c, now);
    s_lead = s_len < s_job.max;
    if (s_lead) put(' ', now);
    if (s_shift == 1) s_shift = 0;
    s_words.len = 0;
    Squachy::noteTyped();
    think();
}

KeysHit type(char c, uint32_t now, int x = 0, int y = 0) {
    switch (c) {
        case NONE:  return KeysHit::NONE;
        case SHIFT:
            // Once is one letter; twice, quickly, is until it is tapped off.
            s_shift = s_shift == 2 ? 0 : s_shift == 1 && now - s_shiftAt < 450 ? 2 : s_shift ? 0 : 1;
            s_shiftAt = now;
            return KeysHit::NONE;
        case SYM:   s_sym = !s_sym; return KeysHit::NONE;
        case SHUF:  return KeysHit::SHUFFLE;
        case Qwerty::OK:    return s_len || s_job.empty ? KeysHit::OK : KeysHit::NONE;
        case BKSP:
            take(1);
            s_lead = false;
            if (s_job.kind != Kind::TEXT) Squachy::noteBackspace();
            think();
            return KeysHit::NONE;
        default: break;
    }
    if (s_lead && isMark(c)) take(1);          // the space a guess brought, before a full stop
    s_lead = false;
    put(c, now);
    Squachy::noteTyped();
    if (s_shift == 1 && isLetter(c)) s_shift = 0;
    think(isLetter(c), x, y);
    return KeysHit::NONE;
}

// ---- drawing -------------------------------------------------------------------------

const char* label(char ch, char* one) {
    switch (ch) {
        case SYM:   return s_sym ? "ABC" : "#+=";
        case Qwerty::OK:    return "OK";
        case SHUF:  return "SHUFFLE";
        default:    one[0] = ch; one[1] = 0; return one;
    }
}

// Backspace and SHIFT are pictures: they are the two nobody reads.
void arrow(TFT_eSPI& t, const Key& k, int y, uint16_t c, uint16_t on) {
    const int cx = k.x + k.w / 2, cy = y + (k.h - 3) / 2, u = std::max(5, std::min((int)k.w, (int)k.h) / 5);
    if (k.ch == BKSP) {
        t.fillTriangle(cx - u * 2, cy, cx - u, cy - u, cx - u, cy + u, c);
        t.fillRect(cx - u, cy - u, u * 5 / 2, u * 2 + 1, c);
        for (int i = 0; i < 2; i++) {
            t.drawLine(cx - u / 2 + i, cy - u / 2, cx + u / 2 + i, cy + u / 2, on);
            t.drawLine(cx + u / 2 + i, cy - u / 2, cx - u / 2 + i, cy + u / 2, on);
        }
    } else {
        t.fillTriangle(cx, cy - u - 1, cx - u - 1, cy, cx + u + 1, cy, c);
        t.fillRect(cx - u / 2, cy, u / 2 * 2 + 1, u, c);
        if (s_shift == 2) t.fillRect(cx - u, cy + u + 2, u * 2 + 1, 2, c);
    }
}

// One key: a cap standing on its own shadow. Pressed, it goes down and lights;
// the last one typed cools off over the next few frames.
void drawKey(TFT_eSPI& t, uint8_t i) {
    const Key& k = s_keys[i];
    if (k.ch == NONE) return;
    const bool lit = s_armed == (int8_t)i, on = k.ch == SHIFT && s_shift, go = k.ch == Qwerty::OK;
    const bool ctl = k.ch <= SYM || k.ch == BKSP || k.ch == SHUF, mark = !ctl && !go && !isLetter(k.ch) && k.ch != ' ';
    uint16_t face = lit ? Theme::VAPOR_PINK : on ? Theme::CYAN : go ? Theme::GREEN : ctl || mark ? side() : cap(k.y);
    if (!lit && s_last == (int8_t)i && s_drawnHeat) face = Theme::blend(face, Theme::VAPOR_PINK, s_drawnHeat * 60);
    const int r = k.h > 40 ? 7 : 5, y = k.y + (lit ? 2 : 0), h = k.h - 3;
    t.fillRect(k.x, k.y, k.w, k.h, deck());
    if (!lit) t.fillRoundRect(k.x, k.y + 3, k.w, k.h - 3, r, Theme::blend(Theme::BLACK, face, 150));
    t.fillRoundRect(k.x, y, k.w, h, r, face);
    t.drawFastHLine(k.x + r, y, k.w - 2 * r, Theme::blend(face, Theme::WHITE, 90));
    const uint16_t ink = lit || on || go ? Theme::labelOn(face) : k.ch == BKSP ? Theme::VAPOR_PINK : ctl ? Theme::CYAN : mark ? Theme::CYAN : Theme::WHITE;
    if (k.ch == BKSP || k.ch == SHIFT) { arrow(t, k, y, ink, face); return; }
    if (k.ch == ' ') {                  // the bar: a stripe of sunset, and no word
        const int w = k.w * 3 / 5, x = k.x + (k.w - w) / 2;
        for (int s = 0; s < 8; s++) t.fillRect(x + s * w / 8, y + h * 3 / 5, w / 8 + 1, 3, lit ? ink : Theme::blend(Theme::VAPOR_PINK, Theme::CYAN, s * 36));
        return;
    }
    char one[2];
    const char* s = label(k.ch, one);
    uint8_t size = k.h > 40 && k.w > 40 ? (uint8_t)std::max(3, std::min((int)k.h, (int)k.w) / 14) : 2;
    for (t.setTextFont(1), t.setTextSize(size); size > 1 && t.textWidth(s) > k.w - 4; ) t.setTextSize(--size);
    t.setTextColor(ink);
    t.setCursor(k.x + (k.w - t.textWidth(s) + size) / 2, y + (h - 7 * size) / 2);
    t.print(s);
    if (go) t.setTextSize(1);
}

// What a release would type, over the finger that is hiding it.
void drawBubble(TFT_eSPI& t) {
    const Key& k = s_keys[s_armed];
    if (k.ch <= ' ' || k.ch == SHUF) return;
    const bool big = Theme::large();
    const int h = big ? std::max(58, (int)k.h * 9 / 8) : 40, w = std::max(k.w + 10, h - 2);
    int x = k.x + (k.w - w) / 2, y = k.y - h - 3;
    if (x < 1) x = 1;
    if (x + w > s_w - 1) x = s_w - 1 - w;
    if (y < 1) y = 1;
    s_bubble = rect(x, y, w, std::max(h, k.y - y + 1));
    t.fillRoundRect(x, y, w, h, 8, Theme::VAPOR_PINK);
    const int cx = k.x + k.w / 2;
    if (y + h < k.y) t.fillTriangle(cx - 8, y + h - 1, cx + 8, y + h - 1, cx, k.y, Theme::VAPOR_PINK);
    t.fillRoundRect(x + 2, y + 2, w - 4, h - 4, 6, Theme::BLACK);
    const char one[2] = { k.ch, 0 };
    const int size = h / 11 + (big ? 0 : 1);
    t.setTextFont(1);
    t.setTextSize(size);
    t.setTextColor(Theme::WHITE);
    t.setCursor(x + (w - 5 * size) / 2, y + (h - 7 * size) / 2);
    t.print(one);
    t.setTextSize(1);
}

// By itself when it only blinks, so the text beside it holds still.
void drawCaret(TFT_eSPI& t, bool on) {
    if (s_caret.w) t.fillRect(s_caret.x, s_caret.y, s_caret.w, s_caret.h, on ? Theme::VAPOR_PINK : Theme::BLACK);
    s_drawnCaret = on;
}

void drawField(TFT_eSPI& t, const Geom& g, uint32_t now, const char* ghost, const char* say) {
    const Rect& f = g.field;
    const bool reveal = s_len && now - s_typedAt < 900, caret = (now / 450) % 2 == 0;
    t.fillRoundRect(f.x, f.y, f.w, f.h, 6, Theme::CYAN);
    t.fillRoundRect(f.x + 1, f.y + 1, f.w - 2, f.h - 2, 5, Theme::BLACK);
    // How much more there is room for, once it is worth knowing.
    const int left = s_job.max - s_len, cw = !s_job.secret && !say && (left <= 12 || s_job.kind == Kind::MESSAGE) ? 18 : 0;
    const char* s = say ? say : s_len ? s_job.buf : ghost ? ghost : "";
    const int n = (int)strlen(s), iw = f.w - 12;
    // The biggest letters it all fits in; past that, the end of it.
    int size = std::min(Theme::large() ? std::max(4, s_w / 120) : 3, (f.h - 4) / 8), cols = 1, lines = 1;
    for (;; size--) {
        cols  = (iw - (f.h < 40 ? cw : 0)) / (6 * size);
        lines = std::max(1, (f.h - 8 + size) / (9 * size));
        if (size <= 2 || n < cols * lines) break;
    }
    const int room = cols * lines - 1, from = n > room ? n - room : 0, used = (n - from) / cols + 1;
    const bool pad = f.h >= 64;                    // tall enough to be a page of a notepad
    const int x0 = f.x + 7, y0 = pad ? f.y + 7 : f.y + (f.h - (std::min(used, lines) * 9 - 2) * size) / 2;
    if (pad) for (int y = y0 + 8 * size; y < f.y + f.h - 4; y += 9 * size) t.drawFastHLine(f.x + 2, y, f.w - 4, Theme::blend(Theme::BLACK, Theme::VAPOR_PURPLE, 90));
    t.setTextFont(1);
    t.setTextSize(size);
    t.setTextWrap(false);
    t.setTextColor(say || s_len ? Theme::GREEN : Theme::blend(Theme::BLACK, Theme::WHITE, 120));
    int x = x0, y = y0;
    for (int i = from; i < n; i++) {
        const bool star = s_job.secret && !s_show && !(reveal && i + 1 == n);
        const char one[2] = { star ? '*' : s[i], 0 };
        t.setCursor(x, y);
        t.print(one);
        if ((i - from + 1) % cols == 0) { x = x0; y += 9 * size; } else x += 6 * size;
    }
    if (!s_len) { x = x0 - 3; y = y0; }
    s_caret = say ? rect(0, 0, 0, 0) : rect(x, y - 1, 2, 7 * size + 1);
    drawCaret(t, caret);
    if (cw) {
        char c[4];
        snprintf(c, sizeof c, "%d", left);
        t.setTextSize(1);
        t.setTextColor(left < 6 ? Theme::AMBER : Theme::blend(Theme::BLACK, Theme::CYAN, 170));
        t.setCursor(f.x + f.w - 5 - t.textWidth(c), f.y + f.h - 11);
        t.print(c);
    }
    t.setTextSize(1);
    s_drawnReveal = reveal; s_drawnSay = say;
}

void drawStrip(TFT_eSPI& t, const Geom& g) {
    const Rect& s = g.strip;
    s_drawnPill = s_pill;
    if (!s.h) return;
    t.fillRect(0, s.y, s_w, s.h, deck());
    const uint8_t n = guessCount();
    if (!n && !(s_job.words && s_len)) {                       // what is being asked for
        MeshUi::textOn(t, s.h);
        const int y = s.y + (s.h - t.fontHeight()) / 2;
        t.setTextColor(Theme::WHITE);
        t.setCursor(s.x + 5, y);
        char pv[40], out[40];
        int x = s.x + 5;
        if (g.field.y < g.back.y + g.back.h) { t.print(s_job.ask); x += t.textWidth(s_job.ask) + 6; }
        snprintf(out, sizeof out, "%s", Privacy::name(s_job.sub, pv, sizeof pv));
        for (size_t l = strlen(out); l && x + t.textWidth(out) > s.x + s.w; ) out[--l] = 0;
        t.setTextColor(Theme::CYAN);
        t.setCursor(x, y);
        t.print(out);
        t.setTextFont(1);
        return;
    }
    for (uint8_t i = 0; i < Words::GUESSES; i++) {             // one with nothing to say is blank
        const Rect p = pill(s, i);
        char w[Words::LEN + 2] = "";
        if (i < n) guessText(i, w);
        const bool lit = s_pill == (int8_t)i;
        MeshUi::key(t, p.x, p.y, p.w, p.h, w, lit, lit ? Theme::VAPOR_PINK : i ? 0 : Theme::CYAN, s.h > 60 ? 3 : s.h > 26 ? 2 : 1);
    }
}

void drawTop(TFT_eSPI& t, const Geom& g) {
    t.fillRect(0, 0, s_w, g.keys - 2, deck());
    MeshUi::button(t, { g.back.x, g.back.y, g.back.w, g.back.h }, "BACK");
    if (g.field.y > g.back.y) {         // upright there is room to say what this is
        char s[40];
        const int x = g.back.x + g.back.w + 8, to = g.side.w ? g.side.x - 4 : s_w - 4;
        snprintf(s, sizeof s, "%s", s_job.ask);
        MeshUi::textOn(t);
        for (size_t l = strlen(s); l && t.textWidth(s) > to - x; ) s[--l] = 0;
        t.setTextColor(Theme::WHITE);
        t.setCursor(x, g.back.y + (g.back.h - t.fontHeight()) / 2);
        t.print(s);
        t.setTextFont(1);
    }
}
void drawSide(TFT_eSPI& t, const Geom& g) {
    if (!g.side.w) return;
    if (s_job.secret) MeshUi::key(t, g.side.x, g.side.y, g.side.w, g.side.h, s_show ? "HIDE" : "SHOW", s_show, Theme::CYAN, 1);
    else {                              // twelve keys, for the ones who miss them
        t.fillRoundRect(g.side.x, g.side.y, g.side.w, g.side.h, 6, MeshUi::face());
        const int d = g.side.h / 7, px = d * 2 + 2, x = g.side.x + (g.side.w - 2 * px - d - 2) / 2, y = g.side.y + (g.side.h - 4 * d - 6) / 2;
        for (int i = 0; i < 12; i++) t.fillRect(x + i % 3 * px, y + i / 3 * (d + 2), d + 2, d, Theme::VAPOR_YELLOW);
    }
    s_drawnShow = s_show;
}

void drawKeys(TFT_eSPI& t) {
    for (uint8_t i = 0; i < s_keyN; i++) drawKey(t, i);
    s_drawnShift = s_shift; s_drawnSym = s_sym;
}

// Fades from 3 to nothing over a fifth of a second after a letter.
uint8_t heat(uint32_t now) { const uint32_t a = now - s_upAt; return s_last < 0 || a > 210 ? 0 : (uint8_t)(3 - a / 70); }

uint32_t textId(const char* ghost) { uint32_t h = s_len; for (const char* c = s_len || !ghost ? s_job.buf : ghost; *c; c++) h = h * 31 + (uint8_t)*c; return h; }

}  // namespace

static void size(int w, int h) {
    if (s_aimW != w) s_aim = Aim();                // another way up leans another way
    s_w = s_aimW = (int16_t)w;
    s_h = (int16_t)h;
    relay(w, h);
}

void uiKeysOpen(const KeysJob& job, int w, int h) {
    s_job = job;
    s_len = (uint8_t)strlen(job.buf);
    s_sym = s_show = s_lead = s_live = s_slid = false;
    s_shift = 0;
    s_armed = s_last = s_pill = -1;
    s_words = Words();
    s_openAt = millis();
    s_bubble = rect(0, 0, 0, 0);
    s_full = true;
    size(w, h);
    think();
}

void uiKeysRedraw() { s_full = true; }

void uiKeysTick(TFT_eSPI& t, uint32_t now, const char* ghost, const char* say) {
    const int w = t.width(), h = t.height();
    const bool fresh = s_w != w;
    size(w, h);
    if (fresh || strlen(s_job.buf) != s_len) { s_words.len = 0; think(); s_full = true; }
    // Backspace held down keeps going.
    if (s_armed >= 0 && s_keys[s_armed].ch == BKSP && now - s_downAt >= HOLD_MS + s_repeat * AGAIN_MS) {
        take(s_repeat > 12 ? 2 : 1);
        if (s_repeat < 250) s_repeat++; else s_downAt += AGAIN_MS;
        s_lead = false;
        think();
    }
    const Geom g = geom(w, h);
    const uint32_t id = textId(ghost);
    const uint8_t ht = heat(now);
    const bool caret = (now / 450) % 2 == 0, reveal = s_job.secret && s_len && now - s_typedAt < 900;

    if (s_full || now - s_openAt < 400) {          // the way in slides over the first frames
        t.fillRect(0, g.keys - 2, w, h - g.keys + 2, deck());
        drawTop(t, g);
        drawSide(t, g);
        drawField(t, g, now, ghost, say);
        drawStrip(t, g);
        s_drawnHeat = ht; s_drawnGlow = ht ? s_last : -1;
        drawKeys(t);
        s_bubble = rect(0, 0, 0, 0);
        if (s_armed >= 0) drawBubble(t);
        s_drawnLit = s_armed;
        s_drawnText = id;
        s_full = false;
#if defined(CARDPUTER_ADV)
        static const char* const HINT[] = { "Type it on the keyboard.", "ENTER is OK.  TAB shows it.", "ESC goes back." };
        t.setTextColor(Theme::CYAN);
        for (int i = 0; i < 3; i++) { t.setCursor((w - t.textWidth(HINT[i])) / 2, 74 + i * 14); t.print(HINT[i]); }
#endif
        return;
    }
    const bool moved = s_drawnLit != s_armed;
    bool field = s_drawnText != id || s_drawnReveal != reveal || s_drawnSay != say || s_drawnShow != s_show;
    bool strip = s_job.words && (s_drawnText != id || s_drawnPill != s_pill || s_drawnShift != s_shift);
    const Rect was = s_bubble;
    if (moved && was.w) {                          // what the bubble was standing on
        t.fillRect(was.x, was.y, was.w, was.h, deck());
        if (meet(was, g.back.x, g.back.y, g.back.w, g.back.h) || meet(was, g.side.x, g.side.y, g.side.w, g.side.h) || g.field.y > g.back.y + g.back.h) {
            if (was.y < g.field.y || was.y < g.back.y + g.back.h) { drawTop(t, g); drawSide(t, g); field = strip = true; }
        }
        field = field || meet(was, g.field.x, g.field.y, g.field.w, g.field.h);
        strip = strip || meet(was, 0, g.strip.y, w, g.strip.h);
        s_bubble = rect(0, 0, 0, 0);
    }
    if (s_drawnShow != s_show) drawSide(t, g);
    if (field) drawField(t, g, now, ghost, say);
    else if (s_drawnCaret != caret) { drawCaret(t, caret); field = meet(s_bubble, s_caret.x, s_caret.y, s_caret.w, s_caret.h); }
    if (strip) drawStrip(t, g);
    if (s_drawnShift != s_shift || s_drawnSym != s_sym) {
        s_drawnHeat = ht;
        t.fillRect(0, g.keys - 2, w, h - g.keys + 2, deck());
        drawKeys(t);
    } else {
        const bool cool = s_drawnHeat != ht || (ht && s_drawnGlow != s_last);
        const int8_t old = s_drawnGlow;
        s_drawnHeat = ht;
        for (uint8_t i = 0; i < s_keyN; i++) {
            const Key& k = s_keys[i];
            if ((moved && (i == (uint8_t)s_drawnLit || i == (uint8_t)s_armed || meet(was, k.x, k.y, k.w, k.h))) ||
                (cool && (i == (uint8_t)old || i == (uint8_t)s_last))) drawKey(t, i);
        }
    }
    s_drawnGlow = ht ? s_last : -1;
    if (s_armed >= 0 && (moved || field || strip)) drawBubble(t);
    s_drawnLit = s_armed;
    s_drawnText = id;
}

// The key under a finger at (x, y): until it slides, the one it most likely
// meant; after that, the one it is on.
static int8_t find(int x, int y, int reach) {
    s_aim.fix(x, y);
    if (s_job.words && !s_slid) return (int8_t)meant(s_keys, s_keyN, x, y, reach, s_words);
    return (int8_t)keyAt(s_keys, s_keyN, x, y, reach);
}

KeysHit uiKeysTouch(int x, int y, uint32_t now, KeysTouch phase) {
    if (!s_w) return KeysHit::NONE;                // nothing drawn yet to touch
    if (phase == KeysTouch::DOWN) {
        const Geom g = geom(s_w, s_h);
        s_armed = s_pill = -1;
        s_live = s_slid = false;
        s_repeat = 0;
        s_downAt = now;
        // The panel dropping out for a frame: the same press, not another one.
        const bool again = now - s_upAt < BOUNCE_MS && abs(x - s_filter.x) + abs(y - s_filter.y) < 14;
        s_filter.down(x, y);
        if (again) return KeysHit::NONE;
        if (in(g.back, x, y, 4)) return KeysHit::BACK;
        if (g.side.w && in(g.side, x, y, 4)) {
            if (!s_job.secret) return KeysHit::PAD;
            s_show = !s_show;
            return KeysHit::NONE;
        }
        for (uint8_t i = guessCount(); i--; ) if (in(pill(g.strip, i), x, y, 2)) { s_pill = (int8_t)i; return KeysHit::NONE; }
        s_x0 = s_x1 = (int16_t)x; s_y0 = s_y1 = (int16_t)y;
        s_armed = find(x, y, PRESS_REACH);
        s_live = s_armed >= 0;
        KEYS_TRACE("[keys] D %d,%d\n", x, y);
        return KeysHit::NONE;
    }
    if (phase == KeysTouch::MOVE) {
        if (s_pill >= 0) { if (!in(pill(geom(s_w, s_h).strip, (uint8_t)s_pill), x, y, 14)) s_pill = -1; return KeysHit::NONE; }
        if (!s_live) return KeysHit::NONE;
        s_filter.move(x, y);
        const int fx = s_filter.x, fy = s_filter.y;
        if (abs(fx - s_x0) + abs(fy - s_y0) > SLID_PX) s_slid = true;
        if (abs(fx - s_x1) + abs(fy - s_y1) < 3) return KeysHit::NONE;    // a finger is never quite still
        s_x1 = (int16_t)fx; s_y1 = (int16_t)fy;
        s_armed = find(fx, fy, SLIDE_REACH);
        return KeysHit::NONE;
    }
    // Nothing is read from the lift itself: the finger has gone, and the
    // samples just before it went are the ones the filter exists to refuse.
    const int8_t k = s_armed, p = s_pill;
    const bool live = s_live;
    s_live = false;
    s_armed = s_pill = -1;
    s_last = k;
    s_upAt = now;
    if (p >= 0) accept((uint8_t)p, now);
    if (!live) return KeysHit::NONE;
    if (k < 0) return KeysHit::NONE;
    const Key key = s_keys[k];
    KEYS_TRACE("[keys] U %d,%d %c slid=%d\n", s_filter.x, s_filter.y, key.ch > ' ' ? key.ch : '_', s_slid);
    if (key.ch == BKSP && s_repeat) return KeysHit::NONE;      // held, it has been at it already
    int fx = s_filter.x, fy = s_filter.y;
    s_aim.fix(fx, fy);
    if (isLetter(key.ch) && !s_slid) s_aim.learn(key, s_filter.x, s_filter.y);
    return type(key.ch, now, fx, fy);
}

KeysHit uiKeysKey(char c, uint32_t now) {
    if (c == '\r') c = Qwerty::OK;
    if (c == '\t') { s_show = !s_show; return KeysHit::NONE; }
    s_len = (uint8_t)strlen(s_job.buf);
    return c == BKSP || c == Qwerty::OK || (c >= ' ' && c < 0x7F) ? type(c, now) : KeysHit::NONE;
}

bool uiKeysBack(int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    if (!s_w) return false;
    const Rect b = geom(s_w, s_h).back;
    x = b.x; y = b.y; w = b.w; h = b.h;
    return true;
}
