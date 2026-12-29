// DSQWatch — the keyboard. See include/ui_keyboard.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_keyboard.h"
#include "theme.h"
#include "page_ui.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {

// Keys that are not characters.
const char K_NONE  = 0;
const char K_SHIFT = 1;
const char K_SYM   = 2;
const char K_DEL   = '\b';
const char K_OK    = '\n';

const uint8_t KEY_CAP = 48;
struct Key { int16_t x, y, w, h; char ch; };
Key     s_keys[KEY_CAP];
uint8_t s_keyN = 0;

char     s_subject[33] = "";
constexpr uint8_t TEXT_MAX = 63;
char     s_buf[TEXT_MAX + 1] = "";
uint8_t  s_len     = 0;
bool     s_shift   = false;
bool     s_sym     = false;
KeyResult s_result = KeyResult::NONE;
// What the header asks for and the rules for OK.
const char* s_prompt     = "";
uint8_t     s_max        = TEXT_MAX;
bool        s_allowEmpty = false;

int8_t   s_armed    = -1;
int8_t   s_lastKey  = -1;
uint32_t s_lastUpAt = 0;
const uint32_t BOUNCE_MS = 60;        // the panel dropping out for a frame

// A jump filter: a single sample far from the last
// is contact loss, a run of agreeing ones is the finger really moving.
struct Filter {
    int16_t x = 0, y = 0, cx = 0, cy = 0;
    uint8_t cn = 0;
    void down(int px, int py) { x = px; y = py; cn = 0; }
    void move(int px, int py) {
        if (abs(px - x) + abs(py - y) <= 40) { x = px; y = py; cn = 0; return; }
        if (cn && abs(px - cx) + abs(py - cy) <= 8) {
            if (++cn >= 3) { x = px; y = py; cn = 0; }
        } else {
            cx = px; cy = py; cn = 1;
        }
    }
} s_filter;

const int TOP_H   = 52;               // header and field above the keys
const int MARGIN  = 4, GAP = 2, ROW_GAP = 4;
const int BACK_X  = 4, BACK_Y = 3, BACK_W = 52, BACK_H = 18;
const int FIELD_Y = 28, FIELD_H = 20;

// Letters page and symbols page, row by row. A zero is a blank key.
const char* const PAGE_ABC[4] = { "1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm" };
const char* const PAGE_SYM[4] = { "!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/", "?`~\0\0\0\0" };

char charFor(uint8_t row, uint8_t col) {
    char c = s_sym ? PAGE_SYM[row][col] : PAGE_ABC[row][col];
    if (!s_sym && s_shift && c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    return c;
}

void put(int x, int y, int w, int h, char ch) {
    if (s_keyN >= KEY_CAP) return;
    s_keys[s_keyN++] = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, ch };
}

void layout(int w, int h) {
    s_keyN = 0;
    const int avail = w - 2 * MARGIN;
    const int bandTop = TOP_H + 4, bandBottom = h - 4;
    int rh = (bandBottom - bandTop - 4 * ROW_GAP) / 5;
    if (rh > 40) rh = 40;
    if (rh < 22) rh = 22;
    int y = bandBottom - (5 * rh + 4 * ROW_GAP);

    // Rows 0-1: ten across.
    const int w1 = (avail - 9 * GAP) / 10;
    const int x1 = MARGIN + (avail - (10 * w1 + 9 * GAP)) / 2;
    for (uint8_t r = 0; r < 2; r++) {
        for (uint8_t i = 0; i < 10; i++) put(x1 + i * (w1 + GAP), y, w1, rh, charFor(r, i));
        y += rh + ROW_GAP;
    }
    // Row 2: nine, centred on the same unit.
    const int x2 = MARGIN + (avail - (9 * w1 + 8 * GAP)) / 2;
    for (uint8_t i = 0; i < 9; i++) put(x2 + i * (w1 + GAP), y, w1, rh, charFor(2, i));
    y += rh + ROW_GAP;
    // Row 3: SHIFT, seven, DEL -- the two wide keys take what the seven leave.
    const int wide3 = (avail - 7 * w1 - 8 * GAP) / 2;
    int x = MARGIN;
    put(x, y, wide3, rh, s_sym ? K_NONE : K_SHIFT); x += wide3 + GAP;
    for (uint8_t i = 0; i < 7; i++) { put(x, y, w1, rh, charFor(3, i)); x += w1 + GAP; }
    put(x, y, MARGIN + avail - x, rh, K_DEL);
    y += rh + ROW_GAP;
    // Row 4: page switch, space, OK.
    const int side = w1 * 2 + GAP;
    put(MARGIN, y, side, rh, K_SYM);
    put(MARGIN + side + GAP, y, avail - 2 * side - 2 * GAP, rh, ' ');
    put(MARGIN + avail - side, y, side, rh, K_OK);
}

int keyAt(int x, int y, int reach) {
    int best = -1;
    long bestD = (long)reach * reach + 1;
    for (uint8_t i = 0; i < s_keyN; i++) {
        const Key& k = s_keys[i];
        if (k.ch == K_NONE) continue;
        const int r = k.x + k.w - 1, b = k.y + k.h - 1;
        const int dx = (x < k.x) ? (k.x - x) : (x > r ? x - r : 0);
        const int dy = (y < k.y) ? (k.y - y) : (y > b ? y - b : 0);
        const long d = (long)dx * dx + (long)dy * dy;
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

const char* label(char ch, char* one) {
    switch (ch) {
        case K_SHIFT: return "SHIFT";
        case K_SYM:   return s_sym ? "abc" : "#+=";
        case K_DEL:   return "DEL";
        case K_OK:    return "OK";
        case ' ':     return "SPACE";
        default:      one[0] = ch; one[1] = '\0'; return one;
    }
}

bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx - 4 && x <= rx + rw + 4 && y >= ry - 4 && y <= ry + rh + 4;
}


void press(int x, int y, uint32_t now) {
    s_filter.down(x, y);
    s_armed = (int8_t)keyAt(x, y, 10);
    if (s_armed >= 0 && s_armed == s_lastKey && now - s_lastUpAt < BOUNCE_MS) s_armed = -1;
}

void type(char ch) {
    switch (ch) {
        case K_SHIFT: s_shift = !s_shift; break;
        case K_SYM:   s_sym = !s_sym; s_shift = false; break;
        case K_DEL:   if (s_len) s_buf[--s_len] = '\0'; break;
        case K_OK:    if (s_len || s_allowEmpty) s_result = KeyResult::OK; break;
        case K_NONE:  break;
        default:
            if (s_len < s_max) { s_buf[s_len++] = ch; s_buf[s_len] = '\0'; }
            break;
    }
}


// What the glass shows now, so a tick redraws only what changed: clearing and
// redrawing the whole screen on every key is a flash on every key when there
// is no frame buffer. A key is redrawn when the finger lands on or leaves it,
// the field when a character lands, the cursor when it blinks, and every key
// when the page or SHIFT changes.
bool     s_full   = true;
int8_t   s_drawnLit   = -1;
bool     s_drawnShift = false, s_drawnSym = false;
uint8_t  s_drawnLen   = 0;
bool     s_drawnCursor = false;
int      s_cursorX = 0;

int fieldW(int w) { return w - 2 * MARGIN; }

void drawKey(TFT_eSPI& t, uint8_t i) {
    const Key& k = s_keys[i];
    if (k.ch == K_NONE) { t.fillRect(k.x, k.y, k.w, k.h, Theme::BG); return; }   // a blank on the symbols page
    const bool lit = (s_armed == (int8_t)i) || (k.ch == K_SHIFT && s_shift);
    const uint16_t col = k.ch == K_OK ? Theme::GREEN : k.ch == K_DEL ? Theme::VAPOR_PINK : k.ch == K_SHIFT || k.ch == K_SYM ? Theme::CYAN : 0;
    char one[2];
    PageUi::key(t, k.x, k.y, k.w, k.h, label(k.ch, one), lit, col, 2);
}

// The field: the text, and the cursor.
void drawField(TFT_eSPI& t, int w, uint32_t now) {
    const int fw = fieldW(w);
    t.fillRect(MARGIN + 2, FIELD_Y, fw - 4, FIELD_H, Theme::BLACK);
    t.drawRoundRect(MARGIN, FIELD_Y - 1, fw, FIELD_H + 2, 5, Theme::CYAN);
    t.setTextSize(2);
    const int cw = t.textWidth("M");
    const int fits = (fw - 14) / cw;
    const char* tail = s_len > fits ? s_buf + (s_len - fits) : s_buf;
    t.setTextColor(Theme::GREEN, Theme::BLACK);
    t.setCursor(MARGIN + 7, FIELD_Y + (FIELD_H - t.fontHeight()) / 2);
    t.print(tail);
    s_cursorX = MARGIN + 7 + t.textWidth(tail) + 1;
    const bool cursor = (now / 500) % 2;
    t.fillRect(s_cursorX, FIELD_Y + 3, 2, FIELD_H - 6, cursor ? Theme::GREEN : Theme::BLACK);
    t.setTextSize(1);
    s_drawnLen = s_len; s_drawnCursor = cursor;
}


void drawKeys(TFT_eSPI& t) {
    for (uint8_t i = 0; i < s_keyN; i++) drawKey(t, i);
    s_drawnLit = s_armed; s_drawnShift = s_shift; s_drawnSym = s_sym;
}

void drawAll(TFT_eSPI& t, uint32_t now) {
    const int w = t.width();
    // The new pages' header, but shorter: the field and five rows of keys
    // have to go under it. Then their floor, holding still.
    PageUi::page(t, 26);
    t.fillRect(0, 0, w, 24, PageUi::face(100));
    for (int i = 0; i < 8; i++) t.fillRect(i * w / 8, 24, w / 8 + 1, 2, Theme::blend(Theme::VAPOR_PINK, Theme::CYAN, i * 36));
    t.setTextWrap(false);
    PageUi::button(t, { (int16_t)BACK_X, (int16_t)BACK_Y, (int16_t)BACK_W, (int16_t)BACK_H }, "BACK");
    // On the large panels the two lines become one, in the body font: the
    // 16-row face has no room to stack in the 25 rows above the field.
    const bool big = Theme::large();
    Theme::bodyFontOn(t);
    t.setTextColor(Theme::WHITE);
    t.setCursor(BACK_X + BACK_W + 8, BACK_Y + 1);
    t.print(s_prompt);
    if (big) t.print(" ");
    t.setTextColor(Theme::CYAN);
    const int sx = BACK_X + BACK_W + 8 + (big ? t.textWidth(s_prompt) + t.textWidth(" ") : 0);
    t.setCursor(sx, big ? BACK_Y + 1 : BACK_Y + 11);
    const int maxChars = (w - sx - MARGIN) / t.textWidth("M");
    char sub[40];
    snprintf(sub, sizeof sub, "%.*s", maxChars > 32 ? 32 : maxChars, s_subject);
    t.print(sub);
    Theme::bodyFontOff(t);
    drawField(t, w, now);
    drawKeys(t);
    s_full = false;
}

}  // namespace

void uiKeyboardInit(TFT_eSPI& t, const char* prompt, const char* subject, const char* initial,
                    uint8_t maxLen, bool allowEmpty) {
    snprintf(s_subject, sizeof s_subject, "%s", subject ? subject : "");
    uiKeyboardClear();
    s_shift = s_sym = false;
    s_prompt     = prompt ? prompt : "";
    s_max        = maxLen && maxLen < TEXT_MAX ? maxLen : TEXT_MAX;
    s_allowEmpty = allowEmpty;
    s_result = KeyResult::NONE;
    s_armed = s_lastKey = -1;
    if (initial) {
        snprintf(s_buf, (size_t)s_max + 1, "%s", initial);
        s_len = (uint8_t)strlen(s_buf);
    }
    layout(t.width(), t.height());
    s_full   = true;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiKeyboardTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height();
    layout(w, h);
    if (s_full) { drawAll(t, now); return; }
    // Every key when the page or SHIFT changes: the labels are different
    // and the SHIFT key lights while it is on.
    if (s_drawnShift != s_shift || s_drawnSym != s_sym) drawKeys(t);
    else if (s_drawnLit != s_armed) {
        const int8_t old = s_drawnLit;
        s_drawnLit = s_armed;
        if (old >= 0)     drawKey(t, (uint8_t)old);
        if (s_armed >= 0) drawKey(t, (uint8_t)s_armed);
    }
    const bool cursor = (now / 500) % 2;
    if (s_drawnLen != s_len) drawField(t, w, now);
    else if (s_drawnCursor != cursor) {
        // The cursor alone, painted over, so the blink never clears the field.
        t.fillRect(s_cursorX, FIELD_Y + 3, 2, FIELD_H - 6, cursor ? Theme::GREEN : Theme::BLACK);
        s_drawnCursor = cursor;
    }
}


void uiKeyboardTouch(int x, int y, uint32_t now, KeyTouch phase) {
    switch (phase) {
        case KeyTouch::DOWN:
            if (inRect(x, y, BACK_X, BACK_Y, BACK_W, BACK_H)) { s_result = KeyResult::BACK; return; }
            press(x, y, now);
            break;
        case KeyTouch::MOVE:
            if (s_armed < 0) return;
            s_filter.move(x, y);
            s_armed = (int8_t)keyAt(s_filter.x, s_filter.y, 20);
            break;
        case KeyTouch::UP: {
            // Nothing is read from the lift itself -- see the header.
            const int k = s_armed;
            s_armed    = -1;
            s_lastKey  = (int8_t)k;
            s_lastUpAt = now;
            if (k >= 0) type(s_keys[k].ch);
            break;
        }
    }
}

void uiKeyboardRedrawAll() { s_full = true; }

KeyResult uiKeyboardResult() { return s_result; }
const char*    uiKeyboardText()   { return s_buf; }

void uiKeyboardClear() {
    memset(s_buf, 0, sizeof s_buf);
    s_len = 0;
}

