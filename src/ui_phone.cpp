// The payphone -- where you type your Squachy's name, and a message.
//
// Twelve keys rather than a keyboard's twenty-nine, which is not only the
// better look. On a 320px screen twenty-nine keys means ten columns of about
// 30px; twelve means targets of 48x30. Fewer, larger targets on a resistive
// panel is the difference between typing and fighting, so the payphone is
// the more robust option as well as the more fun one.
//
// Multi-tap the way everyone over thirty already knows: 2 once is A, twice
// is B, three times is C. Uppercase only, which is free here -- every
// built-in nickname is caps and the display face is uppercase-only, so there
// is no shift key and no case handling anywhere in this file.
//
// A message gets what a phone gave a text: the digit after the letters on
// every key, punctuation on 1, and 0 after the space. A name keeps letters
// only -- it rides in the advert, and letters are what every decoder accepts.
//
// And for anybody who hates multi-tap regardless, a QWERTY board: one button
// away, and remembered once chosen. It is drawn by this same screen rather
// than a screen of its own because the text being typed lives here, and
// switching layouts mid-word keeps what you have typed -- which is the entire
// point of a bailout. Its geometry, hit test and touch filter are pure
// arithmetic in qwerty.cpp, host-tested against every pixel of both
// rotations and both boards.
#include "ui_phone.h"
#include "mesh_ui.h"

#if SQUACH_MESH

#include "theme.h"
#include "settings.h"
#include "squachy.h"
#include "qwerty.h"
#include "meshmsg.h"
#include <Arduino.h>   // millis(), for the PIN pad's wrong-guess shake
#include <stdio.h>
#include <string.h>

namespace {

const uint16_t STEEL_LT = Theme::W95_LIGHT;

// The handset, as last drawn: 164 x 224 on a 2.8" on its side, where it was
// measured by hand, and the same shape as big as it will go everywhere else.
// The tap handlers are given a point and no display, so they read these too;
// a screen is always drawn before it can be touched.
const int UY = 8;
int s_panelW = 320, s_panelH = 240;
int UW = 164, UH = 224, KW = 48, KH = 30, KGAP = 3, KY = UY + 60, s_caseX = 78;
bool upright() { return s_panelH > s_panelW; }
// BACK and its neighbour. On the QWERTY board of a 240-row panel they keep to
// the 26 rows the keyboard leaves them; anywhere else there is room for a thumb.
int btnH();
int btnW();
void fitCase(int w, int h) {
    s_panelW = w; s_panelH = h;
    if (h < 200) return;
    // Upright it stands over the buttons; on its side they sit to its left.
    const int hh = h - 16 - (upright() ? btnH() + 8 : 0), ww = w - (upright() ? 12 : w < 320 ? 76 : 156);   // a square watch keeps one strip, not two
    UH = hh < ww * 224 / 164 ? hh : ww * 224 / 164;
    UW = UH * 164 / 224;
    KW = UW * 48 / 164; KH = UH * 30 / 224; KGAP = UW * 3 / 164; KY = UY + UH * 60 / 224;
    s_caseX = w < 320 && !upright() ? 74 : (w - UW) / 2;
}
static inline int caseX() { return s_caseX; }
static inline int keysX() { return caseX() + (UW - (KW * 3 + KGAP * 2)) / 2; }

const char* const KEY_D[12] = { "1","2","3","4","5","6","7","8","9","*","0","#" };
// ITU E.161, not the original Bell layout. Authentic Bell keypads had no Q
// and no Z -- 7 was PRS and 9 was WXY -- and copying that faithfully would
// make QUINN and ZEKE literally untypeable. The chrome carries the period
// feel instead.
const char* const KEY_L[12] = { "SHUFFLE", "ABC","DEF","GHI","JKL","MNO",
                                "PQRS","TUV","WXYZ","DEL","SPACE","OK" };
// What each key cycles through when typing a message. Every character here
// must be in MeshMsg::TEXT_CHARSET -- the keyboards are the only way text gets
// into a message, so they are what keeps an untypeable one from existing.
const char* const KEY_M[12] = { ".,?!'-1", "ABC2","DEF3","GHI4","JKL5","MNO6",
                                "PQRS7","TUV8","WXYZ9", "", " 0", "" };

enum class Mode : uint8_t { NAME, MESSAGE, PIN };
Mode     s_mode   = Mode::NAME;
// PIN mode: how many digits make a full PIN, whether BACK exists, the line
// above the dots, and whether a full PIN is sitting ready to be read.
uint8_t     s_pinLen     = 4;
bool        s_pinBack    = false;
const char* s_pinPrompt  = "";
bool        s_pinReady    = false;
const char* s_pinWaitMsg = nullptr;   // lockout banner, shown instead of dots
uint32_t    s_pinShakeAt = 0;          // a wrong-PIN shake
bool        s_pinForgot   = false;     // FORGOT offered (the lock screen)
uint8_t     s_forgotTaps  = 0;
uint32_t    s_forgotAt    = 0;
bool        s_pinForgotHit = false;
const uint32_t FORGOT_ARM_MS = 5000;
uint8_t  s_max    = Squachy::CUSTOM_NAME_MAX;
bool     s_msgOk  = false;      // a message ended on OK, not BACK

char     s_buf[MeshMsg::TEXT_MAX + 1];
// Filled by the draw, read by the hit test, so the two cannot disagree about
// where the button is -- the same reason every other row list here computes
// its geometry once.
int      s_backY   = 0;
uint8_t  s_len     = 0;
int8_t   s_liveKey = -1;      // key whose letter is still being cycled
uint8_t  s_tapIx   = 0;       // which letter of that key
uint32_t s_tapAt   = 0;
bool     s_done    = false;

// QWERTY. The keys are laid out by the draw and read by the hit test, for the
// same reason as s_backY below: one computation, so the two cannot disagree
// about where anything is.
Qwerty::Key* const  s_keys    = Qwerty::keyStore();   // shared with the WiFi password keyboard
uint8_t             s_keyN    = 0;
int8_t              s_armed   = -1;     // the key a release would type
bool                s_sliding = false;  // a press that started on a key
Qwerty::TouchFilter s_filter;

// The one real tuning parameter. Too short and you cannot type a letter
// twice in a row; too long and typing feels stuck. 800ms is the traditional
// value, and it is traditional because it works.
const uint32_t MULTITAP_MS = 800;

// A resistive panel sometimes loses contact for a single frame in the middle
// of a press, and that arrives here as a release and a fresh press on the
// same spot. Measured typing on the QWERTY board: 35 ms apart, the exact same
// pixel, and a doubled letter. Nobody taps the same key twice that fast -- a
// real double letter is a tenth of a second or more -- so a press on the key
// just released, inside this window, is the same touch and is absorbed. On
// the keypad it matters more: there the second press would not double the
// letter, it would cycle it, A to B.
const uint32_t BOUNCE_MS = 60;
uint32_t s_lastUpAt   = 0;
int8_t   s_lastQwKey  = -1;     // what the last QWERTY release typed
int8_t   s_lastPadKey = -1;     // the last keypad key pressed

inline bool msg() { return s_mode == Mode::MESSAGE; }
inline bool pin() { return s_mode == Mode::PIN; }

void commitPending() { s_liveKey = -1; s_tapIx = 0; }

// OK, from either layout. One copy of the part with consequences, so the two
// boards cannot drift apart on it.
void saveAndClose() {
    commitPending();
    if (msg()) {
        // Trailing spaces are nothing anybody meant to send.
        while (s_len && s_buf[s_len - 1] == ' ') s_buf[--s_len] = '\0';
        s_msgOk = s_len > 0;
    } else {
        Squachy::setCustomName(s_len ? s_buf : nullptr);
    }
    s_done = true;
}
void deleteLast() { commitPending(); if (s_len) s_buf[--s_len] = '\0'; Squachy::noteBackspace(); }
// The name board's SHUFFLE: whatever was typed goes, and the curated name
// steps to the next one. OK from here keeps it -- an empty board means
// "the curated one", which is what the readout shows.
void shuffleName() { commitPending(); s_len = 0; s_buf[0] = '\0'; Squachy::cycleNickname(); }
void appendChar(char c) {
    Squachy::noteTyped();
    commitPending();
    if (s_len < s_max) { s_buf[s_len++] = c; s_buf[s_len] = '\0'; }
}

// Both of these moved into Theme so the WiFi password board can have the
// same chassis -- it could not before, because they lived in here and this
// file only exists on mesh builds. The local names stay: they are used two
// dozen times below and the payphone reads better for the short ones.
// The handset: the see-through phone everybody wanted in 1993, its works
// showing through the purple.
uint16_t shell(uint8_t much) { return Theme::blend(Theme::BG, Theme::VAPOR_PURPLE, much); }
void clearPhone(TFT_eSPI& t) {
    const int x = s_caseX, y = UY, w = UW, h = UH;
    const int gy = KY - 9, by = y + h - 13;            // the gap over the keys, and the foot
    t.fillRoundRect(x, y, w, h, 14, shell(170));
    t.fillRoundRect(x + 4, y + 4, w - 8, h - 8, 11, shell(95));
    for (int i = 0; i < 3; i++) t.drawFastHLine(x + 10, gy - i * 3, w - 20, i == 1 ? Theme::VAPOR_YELLOW : Theme::GREEN);
    for (int i = 0; i < 2; i++) t.drawFastVLine(x + 10 + i * (w - 21), gy, by - gy, i ? Theme::CYAN : Theme::VAPOR_PINK);
    t.fillRect(x + w / 2 - 14, gy - 9, 28, 11, Theme::BLACK);            // a chip on its traces
    for (int i = 0; i < 5; i++) t.drawFastVLine(x + w / 2 - 11 + i * 5, gy - 11, 15, Theme::W95_LIGHT);
    t.fillRect(x + w / 2 - 14, gy - 8, 28, 9, Theme::BLACK);
    t.fillCircle(x + 17, by, 6, Theme::VAPOR_PINK);                      // and the bells
    t.fillCircle(x + 17, by, 2, Theme::BLACK);
    t.fillCircle(x + w - 18, by, 6, Theme::CYAN);
    t.fillCircle(x + w - 18, by, 2, Theme::BLACK);
    t.setTextSize(1);
    t.setTextColor(shell(230));
    t.setCursor(x + (w - t.textWidth("CYBERDELIA")) / 2, y + h - 17);
    t.print("CYBERDELIA");
}
void readout(TFT_eSPI& t, int x, int y, int w, int h) {
    t.fillRoundRect(x - 2, y - 2, w + 4, h + 4, 7, Theme::CYAN);
    t.fillRoundRect(x, y, w, h, 5, Theme::BLACK);
}

// TH3 0N3: in the coat, the payphone rings as it opens and the readout says
// who is on the line. 0 = not rung yet this opening.
static uint32_t s_ringFrom = 0;

void start(const char* text) {
    s_ringFrom = 0;
    s_len = 0;
    s_buf[0] = '\0';
    if (text) {
        while (s_len < s_max && text[s_len]) { s_buf[s_len] = text[s_len]; s_len++; }
        s_buf[s_len] = '\0';
    }
    commitPending();
    s_done    = false;
    s_msgOk   = false;
    s_armed   = -1;
    s_sliding = false;
}

} // namespace

// BACK bottom-left, because that is where every other screen puts it, and the
// layout switch where the hand already is to leave: at the far end of the same
// row, or above BACK in the free strip beside the handset. It names the OTHER
// layout: the button says where it takes you, not where you are.
const int BX = 4;
static bool typing() { return !pin() && Settings::phoneQwerty(); }
namespace {
int btnH() { return s_panelH < 200 || (typing() && s_panelH < 300) ? 26 : Theme::large() ? 44 : 34; }
int btnW() {
    if (s_panelH < 200) return 68;
    const int half = (s_panelW - 14) / 2;
    if (typing() || upright()) return half < 150 ? half : 150;
    return s_caseX - 10 < 132 ? s_caseX - 10 : 132;
}
}
static int backY(int screenH) { return screenH - btnH() - 6; }
// What the keyboard leaves under it: that row, and a margin either side.
static int bandInset() { return btnH() + 12; }
static_assert(26 + 12 == Qwerty::BAND_BOTTOM_INSET, "qwerty.h's tests lay the board out over a 26-row BACK");

static int s_toggleX = 0, s_toggleY = 0;
static void toggleRect(int w, int h) {
    const bool row = typing() || upright();
    s_toggleX = row ? w - BX - btnW() : BX;
    s_toggleY = backY(h) - (row ? 0 : btnH() + 6);
}

// How far outside the board a press can land and still count: the gutters
// and a hair past the outer keys, so a press on the readout or the chrome is
// never mistaken for a letter.
static const int PRESS_REACH = 6;
// How far a slide can drift off the whole board before the preview clears.
// Releasing out there types nothing -- a way to change your mind that costs
// nothing to learn.
static const int SLIDE_REACH = 12;

// What a key says. Letters are themselves; the controls borrow the keypad's
// own words, DEL rather than an arrow the 5x7 font does not have.
static const char* keyLabel(char c) {
    static char one[2];
    switch (c) {
        case Qwerty::BKSP: return "DEL";
        case Qwerty::CLR:  return "CLR";
        case Qwerty::SHUF: return "SHUFFLE";
        case Qwerty::OK:   return "OK";
        case ' ':          return "SPACE";
        default: one[0] = c; one[1] = '\0'; return one;
    }
}

// The small print under a keypad digit.
static const char* padLabel(int i) {
    if (msg() && i == 0) return ".,?!'-";
    return KEY_L[i];
}

// QWERTY_TRACE: every press, every slide sample (raw, filtered, the filter's
// agreement count, the key under it) and every release, over serial -- the
// data the touch filter's three constants are tuned against. Off in every
// shipping build; switched on for a bench session with
//   PLATFORMIO_BUILD_FLAGS=-DQWERTY_TRACE pio run -e cyd-fast -t upload ...
#ifdef QWERTY_TRACE
#include <Arduino.h>
static const char* traceKey(int k) { return k >= 0 ? keyLabel(s_keys[k].ch) : "-"; }
#define QW_TRACE(...) Serial.printf(__VA_ARGS__)
#else
#define QW_TRACE(...) do {} while (0)
#endif

static void qwertyPress(int x, int y, uint32_t now) {
    s_filter.down(x, y);
    s_armed   = (int8_t)Qwerty::keyAt(s_keys, s_keyN, x, y, PRESS_REACH);
    s_sliding = (s_armed >= 0);
    // The panel dropping out for a frame -- see BOUNCE_MS. Armed to
    // nothing, so this press's own release types nothing.
    if (s_armed >= 0 && s_armed == s_lastQwKey && now - s_lastUpAt < BOUNCE_MS) {
        QW_TRACE("[qw] bounce absorbed on %s\n", traceKey(s_armed));
        s_armed   = -1;
        s_sliding = false;
        return;
    }
    QW_TRACE("[qw] D %d,%d %lu key=%s\n", x, y, (unsigned long)millis(), traceKey(s_armed));
}

static void qwertyFollow(int x, int y) {
    s_filter.move(x, y);
    s_armed = (int8_t)Qwerty::keyAt(s_keys, s_keyN, s_filter.x, s_filter.y, SLIDE_REACH);
    QW_TRACE("[qw] M %d,%d f=%d,%d cn=%u key=%s\n", x, y, s_filter.x, s_filter.y,
             (unsigned)s_filter.cn, traceKey(s_armed));
}

static void qwertyRelease() {
    // Nothing is read from the touch here, deliberately. The finger has gone,
    // and the samples just before it went are the ones the filter exists to
    // throw away. Whatever was armed is what gets typed.
    s_sliding = false;
    const int k = s_armed;
    s_armed = -1;
    QW_TRACE("[qw] U %lu typed=%s\n", (unsigned long)millis(), traceKey(k));
    s_lastQwKey = (int8_t)k;
    if (k < 0) return;
    const char c = s_keys[k].ch;
    if      (c == Qwerty::BKSP) deleteLast();
    else if (c == Qwerty::CLR)  { commitPending(); s_len = 0; s_buf[0] = '\0'; }
    else if (c == Qwerty::SHUF) shuffleName();
    else if (c == Qwerty::OK)   saveAndClose();
    else                        appendChar(c);
}

void uiPhoneInit(TFT_eSPI& t) {
    (void)t;
    s_mode = Mode::NAME;
    s_max  = Squachy::CUSTOM_NAME_MAX;
    start(Squachy::customName());
}

void uiPhoneInitMessage(TFT_eSPI& t, const char* text) {
    (void)t;
    s_mode = Mode::MESSAGE;
    s_max  = MeshMsg::TEXT_MAX;
    start(text);
}

bool        uiPhoneDone()        { return s_done; }
bool        uiPhoneMessageMode() { return msg(); }
const char* uiPhoneMessage()      { return (msg() && s_msgOk) ? s_buf : nullptr; }

void uiPhoneInitPin(TFT_eSPI& t, uint8_t len, const char* prompt, bool allowBack) {
    (void)t;
    s_mode      = Mode::PIN;
    s_max       = len;
    s_pinLen    = len;
    s_pinBack   = allowBack;
    s_pinPrompt = prompt ? prompt : "";
    s_pinReady  = false;
    s_pinWaitMsg = nullptr;
    s_pinShakeAt = 0;
    s_pinForgot  = false;
    s_forgotTaps = 0;
    s_pinForgotHit = false;
    start(nullptr);
}
bool        uiPhonePinReady()  { return s_pinReady; }
const char* uiPhonePinDigits() { return s_buf; }
void        uiPhonePinReject() { s_len = 0; s_buf[0] = '\0'; s_pinReady = false; s_done = false; s_pinShakeAt = millis(); }
void        uiPhonePinPrompt(const char* p) { s_pinPrompt = p ? p : ""; }
void        uiPhonePinAllowForgot(bool a) { s_pinForgot = a; s_forgotTaps = 0; s_pinForgotHit = false; }
bool        uiPhonePinForgot() { return s_pinForgotHit; }
static bool forgotArmed(uint32_t now) { return s_pinForgot && s_forgotTaps == 1 && now - s_forgotAt < FORGOT_ARM_MS; }
void        uiPhonePinWait(const char* m) { s_pinWaitMsg = m; if (m) { s_len = 0; s_buf[0] = '\0'; } }

// A tap on the PIN pad: digits fill the dots, DEL rubs one out, and the PIN
// submits itself the instant the last dot lands -- no OK to hunt for. During a
// lockout wait nothing is accepted.
static void pinTouch(int x, int y, uint32_t now) {
    // FORGOT works during a lockout wait too: that is exactly when somebody
    // who has forgotten the PIN is standing there.
    if (s_pinForgot && x >= BX && x <= BX + btnW() && y >= s_backY && y <= s_backY + btnH()) {
        if (forgotArmed(now)) { s_pinForgotHit = true; s_pinReady = false; s_done = true; }
        else                  { s_forgotTaps = 1; s_forgotAt = now; }
        return;
    }
    if (s_pinWaitMsg) return;
    if (s_pinBack && x >= BX && x <= BX + btnW() && y >= s_backY && y <= s_backY + btnH()) {
        s_pinReady = false;
        s_done = true;
        return;
    }
    for (int i = 0; i < 12; i++) {
        const int kx = keysX() + (i % 3) * (KW + KGAP);
        const int ky = KY + (i / 3) * (KH + KGAP);
        if (x < kx || x > kx + KW || y < ky || y > ky + KH) continue;
        if (i == 9) { if (s_len) s_buf[--s_len] = '\0'; return; }   // DEL
        char d = 0;
        if (i <= 8)       d = (char)('1' + i);      // 1..9
        else if (i == 10) d = '0';                  // 0
        else return;                                // * / # unused
        if (s_len < s_pinLen) { s_buf[s_len++] = d; s_buf[s_len] = '\0'; }
        if (s_len == s_pinLen) { s_pinReady = true; s_done = true; }
        return;
    }
}

// A key: the big character, and under it what else it types.
static void phoneKey(TFT_eSPI& t, int x, int y, const char* big, const char* small, bool lit) {
    const uint16_t fill = lit ? Theme::CYAN : Theme::BLACK;
    t.fillRoundRect(x, y, KW, KH, 7, fill);
    uint8_t ts = KH >= 40 ? 3 : 2;
    do t.setTextSize(ts); while (t.textWidth(big) > KW - 6 && --ts);
    int sh = 0;
    const int gap = KH > 34 ? KH / 10 : 2;
    if (small[0]) { Theme::bodyFontOn(t); sh = t.fontHeight() + gap; Theme::bodyFontOff(t); t.setTextSize(ts); }
    const int ty = y + (KH - 7 * ts - sh) / 2;
    t.setTextColor(lit ? Theme::BLACK : Theme::WHITE);
    t.setCursor(x + (KW - t.textWidth(big)) / 2, ty);
    t.print(big);
    if (!small[0]) return;
    Theme::bodyFontOn(t);
    t.setTextColor(lit ? Theme::BLACK : Theme::CYAN);
    t.setCursor(x + (KW - t.textWidth(small)) / 2, ty + 7 * ts + gap);
    t.print(small);
    Theme::bodyFontOff(t);
}

// The PIN pad. Its own compact layout -- dots where the readout is, a keypad
// of bare digits, no letters, no QWERTY toggle, no message counter.
static void drawPinPad(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();
    Theme::drawActiveBackground(t, now, 0, h, eng, advance);
    s_backY = backY(h);

    const int ux = caseX(), uy = UY;
    clearPhone(t);

    // Prompt -- or, with FORGOT armed, what a second tap will do.
    const bool armed = forgotArmed(now);
    const char* pr = armed ? "TAP AGAIN: WIPE + UNLOCK" : s_pinPrompt;
    Theme::bodyFontOn(t);
    if (t.textWidth(pr) > UW - 8) Theme::bodyFontOff(t);
    t.setTextColor(armed ? Theme::RED : Theme::WHITE);
    t.setCursor(ux + (UW - t.textWidth(pr)) / 2, uy + 6);
    t.print(pr);
    Theme::bodyFontOff(t);

    // The dots, or the wait banner in their place. A shake nudges them for a
    // moment after a wrong PIN.
    const int dY = uy + UH * 22 / 224 + (Theme::large() ? 3 : 0), dH = UH * 26 / 224;
    readout(t, ux + 12, dY, UW - 24, dH);
    if (s_pinWaitMsg) {
        t.setTextColor(Theme::RED);
        t.setTextSize(1);
        t.setCursor(ux + (UW - t.textWidth(s_pinWaitMsg)) / 2, dY + (dH - 8) / 2);
        t.print(s_pinWaitMsg);
    } else {
        int shake = 0;
        if (s_pinShakeAt && now - s_pinShakeAt < 300) shake = ((now / 40) % 2) ? 3 : -3;
        const int gap = UW * 18 / 164, tot = (s_pinLen - 1) * gap, dot = 4 * UH / 224;
        int cx = ux + UW / 2 - tot / 2 + shake, cy = dY + dH / 2;
        for (uint8_t i = 0; i < s_pinLen; i++) {
            const bool filled = i < s_len;
            if (filled) t.fillCircle(cx + i * gap, cy, dot, Theme::GREEN);
            else        t.drawCircle(cx + i * gap, cy, dot, STEEL_LT);
        }
    }

    // Digits, reusing the payphone keypad geometry.
    for (int i = 0; i < 12; i++) {
        const int kx = keysX() + (i % 3) * (KW + KGAP);
        const int ky = KY + (i / 3) * (KH + KGAP);
        const char* lab = (i == 9) ? "DEL" : (i <= 8) ? KEY_D[i] : (i == 10) ? "0" : "";
        if (!lab[0]) continue;                       // * and # left blank
        phoneKey(t, kx, ky, lab, "", false);
    }

    if (s_pinBack)
        Theme::drawButton(t, BX, s_backY, btnW(), btnH(), "[ BACK ]", false);
    else if (s_pinForgot)
        Theme::drawButton(t, BX, s_backY, btnW(), btnH(), armed ? "[ WIPE? ]" : "[ FORGOT ]", armed);
}

// A key from a real keyboard (the T-Deck's), on whichever board is up: the
// same dispatch as a QWERTY release. The boards are upper-case, so letters
// go up; the name board takes letters and space only, the PIN pad digits
// only, and the message board whatever it draws.
void uiPhoneKey(char c) {
#if defined(CORES3)
    if (pin()) {
        if (s_pinWaitMsg || s_done) return;
        if (c == '\b' && s_len) s_buf[--s_len] = 0;
        if (c >= '0' && c <= '9' && s_len < s_pinLen) {
            s_buf[s_len++] = c;
            s_buf[s_len] = 0;
            if (s_len == s_pinLen) { s_pinReady = true; s_done = true; }
        }
        return;
    }
#endif
    if (c == '\r') c = Qwerty::OK;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if      (c == Qwerty::BKSP) deleteLast();
    else if (c == Qwerty::OK)   saveAndClose();
    else if (pin())             { if (c >= '0' && c <= '9') appendChar(c); }
    else if (msg())             { if (c >= ' ' && c < 0x7F) appendChar(c); }
    else                        { if ((c >= 'A' && c <= 'Z') || c == ' ') appendChar(c); }
}

void uiPhoneTouch(int x, int y, uint32_t now, PhoneTouch phase) {
    if (pin()) { if (phase == PhoneTouch::DOWN) pinTouch(x, y, now); return; }
    // Only a QWERTY press that landed on a key has any use for the rest of a
    // gesture. The keypad never sets s_sliding, so for it these are the no-ops
    // they have always been, and a gesture that starts on chrome never turns
    // into a letter however it moves afterwards.
    if (phase == PhoneTouch::MOVE) { if (s_sliding) qwertyFollow(x, y); return; }
    if (phase == PhoneTouch::UP) {
        s_lastUpAt = now;
        if (s_sliding) qwertyRelease();
        return;
    }

    // BACK leaves WITHOUT saving, which is the whole reason it exists: OK was
    // the only way out, so backing away from a half-typed name meant
    // committing it. Checked before the keypad, since it is outside the pad
    // and cannot collide.
    if (x >= BX && x <= BX + btnW() && y >= s_backY && y <= s_backY + btnH()) {
        commitPending();
        s_msgOk = false;
        s_done = true;
        return;
    }
    // The layout switch. Pending multi-tap letters are committed first, so
    // switching mid-letter keeps the letter rather than half of a cycle.
    if (x >= s_toggleX && x <= s_toggleX + btnW() && y >= s_toggleY && y <= s_toggleY + btnH()) {
        commitPending();
        s_sliding = false;
        s_armed = -1;
        Settings::togglePhoneQwerty();
        return;
    }

    if (Settings::phoneQwerty()) { qwertyPress(x, y, now); return; }

    for (int i = 0; i < 12; i++) {
        const int kx = keysX() + (i % 3) * (KW + KGAP);
        const int ky = KY + (i / 3) * (KH + KGAP);
        if (x < kx || x > kx + KW || y < ky || y > ky + KH) continue;
        // The panel dropping out for a frame -- see BOUNCE_MS.
        if (i == s_lastPadKey && now - s_lastUpAt < BOUNCE_MS) return;
        s_lastPadKey = (int8_t)i;

        if (i == 9) {                                   // DEL
            commitPending();
            if (s_len) s_buf[--s_len] = '\0';
            Squachy::noteBackspace();
            return;
        }
        if (i == 11) {                                  // OK
            // An empty name is not a custom name: it clears back to the
            // curated one rather than storing nothing. That is also what
            // keeps a zero-length value away from NVS, which returns early
            // on one without writing -- the bug that made a deleted ignore
            // entry come back on the next reboot.
            saveAndClose();
            return;
        }
        if (i == 10 && !msg()) {                        // SPACE, for a name
            commitPending();
            if (s_len < s_max) { s_buf[s_len++] = ' '; s_buf[s_len] = '\0'; }
            return;
        }
        if (!msg() && i == 0) { shuffleName(); return; }   // 1 is SHUFFLE, for a name
        const char* letters = msg() ? KEY_M[i] : KEY_L[i];
        if (!letters[0]) return;

        if (s_liveKey == i && (now - s_tapAt) < MULTITAP_MS && s_len) {
            // Same key inside the window: cycle in place rather than append.
            s_tapIx = (uint8_t)((s_tapIx + 1) % strlen(letters));
            s_buf[s_len - 1] = letters[s_tapIx];
        } else {
            // A different key commits whatever was pending immediately. That
            // is what lets you type two letters off one key by waiting, and
            // two off different keys without waiting at all.
            if (s_len >= s_max) return;
            Squachy::noteTyped();
            s_tapIx = 0;
            s_buf[s_len++] = letters[0];
            s_buf[s_len] = '\0';
            s_liveKey = (int8_t)i;
        }
        s_tapAt = now;
        return;
    }
}

#if SQW_LETTER_WHEEL
// Two buttons and no keyboard: one letter at a time, under the caret. DONE is
// one step back from A, where the wheel returns after every letter.
static const char* const WHEEL = "ABCDEFGHIJKLMNOPQRSTUVWXYZ _<*";   // _ space, < delete, * done
static const uint8_t WHEEL_N = 30;
static uint8_t s_wheel = 0;
void uiPhoneWheel(int d) {
    s_wheel = (uint8_t)((s_wheel + WHEEL_N + d) % WHEEL_N);
    if (WHEEL[s_wheel] == ' ') s_wheel = (uint8_t)((s_wheel + WHEEL_N + d) % WHEEL_N);
}
void uiPhoneWheelTake() {
    const char c = WHEEL[s_wheel];
    if      (c == '*') { saveAndClose(); s_wheel = 0; }
    else if (c == '<') deleteLast();
    else {
        appendChar(c == '_' ? ' ' : c);
        s_wheel = s_len >= s_max ? WHEEL_N - 1 : 0;   // full: straight to DONE
    }
}
static const char* wheelWord(uint8_t i) {
    static char one[2] = { 0, 0 };
    const char c = WHEEL[i];
    if (c == '*') return "DONE";
    if (c == '<') return "DELETE";
    if (c == '_') return "SPACE";
    one[0] = c;
    return one;
}
#endif

// The button boards: no pad to draw, since nothing on the glass types.
static void drawSmall(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height();
    Theme::pageBackdrop(t, now);
    Theme::titleStrip(t, msg() ? "YOUR MESSAGE" : "NAME YOUR SQUACHY");
    t.setTextFont(1);
    t.setTextWrap(false);
    s_backY = h + 40;   // off the glass, so nothing lights it; ESC finds it all the same
    if (msg()) {
        Theme::textPanel(t, 20, 74);
        t.setTextSize(2);
        char rows[4][48];
        const uint8_t n = Theme::wrapText(t, s_buf, w - 28, rows, 4);
        t.setTextColor(Theme::WHITE, Theme::BG);
        int y = 24, x = 8;
        for (uint8_t i = 0; i < n; i++, y += 17) { t.setCursor(8, y); t.print(rows[i]); x = 8 + t.textWidth(rows[i]); }
        if (((now / 400) % 2) == 0) t.fillRect(x + 1, (n ? y - 17 : y) + 14, 10, 2, Theme::GREEN);
    } else {
        Theme::textPanel(t, 30, 52);
        const bool empty = s_len == 0;
        const char* shown = s_buf;
#if SQW_LETTER_WHEEL
        const int cell = 17;
        const int n = s_len + (s_len < s_max ? 1 : 0);
        int x = (w - n * cell) / 2;
        t.setTextSize(2);
        for (uint8_t i = 0; i < s_len; i++) {
            const char one[2] = { shown[i], 0 };
            t.setTextColor(Theme::CYAN, Theme::BG);
            t.setCursor(x + 3, 48); t.print(one); x += cell;
        }
        const char* word = wheelWord(s_wheel);
        const bool letter = word[1] == 0;
        if (s_len < s_max && letter) {
            t.fillRect(x, 33, cell, 46, Theme::PURPLE);
            t.setTextColor(Theme::WHITE, Theme::PURPLE);
            t.setCursor(x + 3, 48); t.print(word);
            t.setTextSize(1);
            t.setTextColor(Theme::blend(Theme::PURPLE, Theme::WHITE, 150), Theme::PURPLE);
            const char* a = wheelWord((uint8_t)((s_wheel + WHEEL_N - 1) % WHEEL_N));
            if (!a[1]) { t.setCursor(x + 6, 36); t.print(a); }
            const char* b = wheelWord((uint8_t)((s_wheel + 1) % WHEEL_N));
            if (!b[1]) { t.setCursor(x + 6, 68); t.print(b); }
        } else {
            const int bw = t.textWidth(word) + 12, bx = (w - bw) / 2;
            t.fillRect(bx, 86, bw, 20, Theme::PURPLE);
            t.setTextColor(Theme::WHITE, Theme::PURPLE);
            t.setCursor(bx + 6, 88); t.print(word);
        }
        if (empty && !letter) {
            t.setTextSize(1); t.setTextColor(STEEL_LT, Theme::BG);
            t.setCursor((w - t.textWidth(Squachy::nickname())) / 2, 52); t.print(Squachy::nickname());
        }
#else
        if (empty) shown = Squachy::nickname();   // what an empty board keeps
        t.setTextSize(3);
        t.setTextColor(empty ? STEEL_LT : Theme::CYAN, Theme::BG);
        const int x = (w - t.textWidth(shown)) / 2;
        t.setCursor(x, 44); t.print(shown);
        if (((now / 400) % 2) == 0) t.fillRect(empty ? x : x + t.textWidth(shown), 70, 14, 3, Theme::GREEN);
#endif
    }
#if SQW_LETTER_WHEEL
    const char* one = "FRONT: next letter   SIDE: back";
    const char* two = "Hold FRONT to use it";
#else
    const char* one = "Type it on the keyboard.";
    const char* two = "ENTER keeps it.  ESC goes back.";
#endif
    t.setTextSize(1);
    t.fillRect(0, h - 25, w, 25, Theme::BG);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor((w - t.textWidth(one)) / 2, h - 22); t.print(one);
    t.setCursor((w - t.textWidth(two)) / 2, h - 11); t.print(two);
}

void uiPhoneTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    fitCase(t.width(), t.height());
    (void)eng;
    if (pin()) { drawPinPad(t, now, eng, advance); return; }
    if (Theme::compact()) { drawSmall(t, now); return; }
    const int w = t.width(), h = t.height();

    // The window closing is what commits a letter, so it is checked every
    // frame rather than only on the next tap -- otherwise the caret keeps
    // claiming the last letter is editable long after it stopped being.
    if (s_liveKey >= 0 && (now - s_tapAt) >= MULTITAP_MS) commitPending();

    // The QWERTY board has the whole page; the keypad is on the handset, which
    // stands in front of the scenery.
    const bool qw = Settings::phoneQwerty();
    const int ux = qw ? 2 : caseX(), uy = qw ? 4 : UY, uw = qw ? w - 4 : UW;
    if (qw) MeshUi::page(t, now, 0);
    else  { Theme::drawActiveBackground(t, now, 0, h, eng, advance); clearPhone(t); }

    // ---- readout ----------------------------------------------------
    // On QWERTY the readout spans the width, less the preview box to its
    // right. Everything below -- the right-alignment and the caret -- is the
    // same code for both boards.
    const int dX = qw ? 10 : caseX() + 12, dY = qw ? 10 : UY + 10;
    const int dW = qw ? w - 66 : UW - 24, dH = qw ? 26 : UH * 26 / 224;
    readout(t, dX, dY, dW, dH);
    t.setTextSize(2);
    t.setTextWrap(false);
    t.setTextColor(Theme::GREEN);
    if (!s_ringFrom) s_ringFrom = now ? now : 1;
    const uint32_t ring = now - s_ringFrom;
    if (Squachy::th3Wearing() && ring < 2800u) {
        // RING RING, then OPERATOR. -- the case's bells shaking while it
        // rings. Then the board is yours as usual; a tap meanwhile still
        // types, it just is not shown until the call is over.
        const bool on = ring < 1800u && ((ring / 300u) % 2u) == 0;
        const char* say = ring < 1800u ? (on ? "RING RING" : "") : "OPERATOR.";
        t.setCursor(dX + (dW - t.textWidth(say)) / 2, dY + (dH - 14) / 2);
        t.print(say);
        if (on) {
            for (int k = 0; k < 2; k++) {
                t.drawCircle(ux + 8, uy + 8, 6 + k * 4, Theme::VAPOR_YELLOW);
                t.drawCircle(ux + uw - 9, uy + 8, 6 + k * 4, Theme::VAPOR_YELLOW);
            }
        }
    } else {
    // Right-aligned once it outgrows the window, so the END of the text --
    // the part being typed -- is always the part you can see.
    // An empty name board shows the curated name he has now, dimmed: that
    // is what OK keeps, and what SHUFFLE changes.
    const bool curated = !msg() && s_len == 0;
    const char* shown = curated ? Squachy::nickname() : s_buf;
    const int tw = t.textWidth(shown);
    int tx = dX + 7;
    if (tw > dW - 20) tx = dX + dW - 13 - tw;
    t.setCursor(tx, dY + (dH - 14) / 2);
    if (curated) t.setTextColor(STEEL_LT);
    t.print(shown);
    t.setTextColor(Theme::GREEN);
    // A caret that stops blinking while a letter is still editable is one
    // glyph doing two jobs: it also says "this one can still change".
    if (s_liveKey >= 0 || ((now / 400) % 2) == 0) {
        t.setTextColor(s_liveKey >= 0 ? Theme::VAPOR_YELLOW : Theme::GREEN);
        t.print("_");
    }
    }   // end of the readout (TH3 0N3's call takes it first)
    // A message has a limit worth seeing coming; a name's twelve is its own
    // readout.
    char rem[8];
    snprintf(rem, sizeof rem, "%u LEFT", (unsigned)(s_max - s_len));

    s_backY = backY(h);

    if (qw) {
        // ---- preview ------------------------------------------------------
        // What a release would type, in a fixed box beside the readout rather
        // than a bubble floating over the key. Phones float it because your
        // eye is somewhere else; this screen is 42mm tall and the whole board
        // is inside one glance. A fixed box also never runs off the top on
        // row one, which a floating one does on every press there. Idle, it
        // says how much of a message is left.
        const int pw = 34, px = w - 10 - pw;
        t.fillRoundRect(px, dY - 2, pw + 4, dH + 4, 6, s_armed >= 0 ? Theme::VAPOR_PINK : MeshUi::face());
        if (s_armed >= 0) {
            const char* lab = keyLabel(s_keys[s_armed].ch);
            t.setTextSize(2);
            if (t.textWidth(lab) > pw - 4) t.setTextSize(1);
            t.setTextColor(Theme::labelOn(Theme::VAPOR_PINK));
            t.setCursor(px + 2 + (pw - t.textWidth(lab)) / 2, dY + (dH - t.fontHeight()) / 2);
            t.print(lab);
        } else {
            char n[4];
            snprintf(n, sizeof n, "%u", (unsigned)(s_max - s_len));
            MeshUi::textOn(t);
            t.setTextColor(s_len + 5 >= s_max ? Theme::AMBER : Theme::W95_LIGHT);
            t.setCursor(px + 2 + (pw - t.textWidth(n)) / 2, dY + (dH - t.fontHeight()) / 2);
            t.print(n);
            t.setTextFont(1);
        }

        // ---- keys ---------------------------------------------------------
        // Laid out here, every frame, and read by the hit test -- see s_keys.
        s_keyN = Qwerty::layout(w, Qwerty::BAND_TOP, h - bandInset(), s_keys, msg());
        for (uint8_t i = 0; i < s_keyN; i++) {
            const Qwerty::Key& k = s_keys[i];
            const bool lit = (s_armed == (int8_t)i);
            const bool go = k.ch == Qwerty::OK, del = k.ch == Qwerty::BKSP;
            MeshUi::key(t, k.x, k.y, k.w, k.h, keyLabel(k.ch), lit || go, go && !lit ? Theme::GREEN : lit ? Theme::VAPOR_PINK : del ? Theme::VAPOR_PINK : 0);
        }
    } else {
        if (msg()) {
            Theme::bodyFontOn(t);
            t.setTextColor(Theme::WHITE);
            t.setCursor(caseX() + UW - 12 - t.textWidth(rem), (dY + dH + KY + 4 - t.fontHeight()) / 2);
            t.print(rem);
            Theme::bodyFontOff(t);
        }
        // ---- keypad -------------------------------------------------------
        for (int i = 0; i < 12; i++) {
            const int kx = keysX() + (i % 3) * (KW + KGAP);
            const int ky = KY + (i / 3) * (KH + KGAP);
            phoneKey(t, kx, ky, KEY_D[i], padLabel(i), s_liveKey == i);
        }
    }

    // ---- back -------------------------------------------------------------
    Theme::drawButton(t, BX, s_backY, btnW(), btnH(), "[ BACK ]", false);

    // ---- layout switch ----------------------------------------------------
    toggleRect(w, h);
    Theme::drawPicButton(t, s_toggleX, s_toggleY, btnW(), btnH(), qw ? "[ KEYPAD ]" : "[ QWERTY ]", false, qw ? Theme::BI_MODE : Theme::BI_TYPE, Theme::VAPOR_YELLOW);

}

#endif // SQUACH_MESH

// BACK's rectangle, when the screen shows BACK. Never the lock screen's
// FORGOT / WIPE? in the same place: false there, so ESC never wipes.
bool uiPhoneBackRect(int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    if (pin() && !s_pinBack) return false;
    x = BX; y = (int16_t)s_backY; w = (int16_t)btnW(); h = btnH();
    return s_backY > 0;
}
