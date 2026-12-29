// SquachWatch-CYD — the SquachMesh message screen. See include/ui_meshcompose.h.
#include "ui_meshcompose.h"
#include "mesh_ui.h"

#if SQUACH_MESH
#include "theme.h"
#include "meshtalk.h"
#include "meshmsg.h"
#include "meshtutor.h"
#include "settings.h"
#include "detection.h"
#include "ui_clear.h"
#include "emote_script.h"
#include "squachy.h"
#include "squachmesh.h"
#include <Arduino.h>
#include <esp_system.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {

using MeshUi::Rect;
inline bool inRect(const Rect& r, int x, int y) { return r.has(x, y); }

// Which line tab is showing. The emote half has s_tab; this is its twin, kept
// separate so switching to emotes and back does not lose your place.
uint8_t     s_lineTab = 0;
Rect        s_lineTabRect[MeshMsg::CANNED_TABS];
Rect        s_lineRect[12];
uint8_t     s_lineIdx[12];
uint8_t     s_lineN = 0;
Rect        s_back = { 0, 0, 0, 0 };
Rect        s_send = { 0, 0, 0, 0 };
Rect        s_help = { 0, 0, 0, 0 };
Rect        s_type = { 0, 0, 0, 0 };
const char* s_status = nullptr;
uint16_t    s_statusCol = 0;
// The line waiting to be confirmed, or -1. A tap on a line only chooses it;
// SEND sends it. One wrong tap on a list of two dozen small targets should
// cost a second tap, not a message you did not mean.
int8_t      s_sel = -1;
char        s_confirm[40];
// A typed message back from the keyboard, waiting to be sent -- the same
// confirmation as a line, with the whole text shown large instead of quoted
// on the status row, which is too narrow for forty-eight characters.
char        s_typed[MeshMsg::TEXT_MAX + 1] = "";
bool        s_typedOn = false;
bool        s_fresh = false;      // the last one had not been read when this opened
// Emotes: the EMOTE button at the top swaps the lines for things to DO -- thirty-five
// of them, six tabs of up to six. One tap sends one -- no confirmation, unlike a
// message: it is over in a few seconds and a wrong one costs a laugh, not
// something said that was not meant. RANDOM picks for you.
bool        s_emoteOn  = false;
Rect        s_emoteBtn = { 0, 0, 0, 0 };
Rect        s_emoteRect[EmoteScript::PER_TAB];
Rect        s_tabRect[EmoteScript::TABS];
Rect        s_random = { 0, 0, 0, 0 };
// FILL: the eight canned lines swap for eight openings that end in a blank,
// and picking one opens the keyboard with it typed. "MEET AT " and the rest
// of the message is the part worth typing.
Rect        s_fill = { 0, 0, 0, 0 };
bool        s_fillOn = false;
const char* const FILL_LINES[8] = {
    "MEET AT ", "I'M AT ", "BACK IN ", "CALL ME AT ",
    "HEADING TO ", "LOOK FOR THE ", "BRING THE ", "SAW A ",
};
// Kept across visits to this screen, not across a reboot: whoever sends a lot
// of pranks should find the pranks where they left them.
uint8_t     s_tab = 0;

// Where the list stops: over the buttons, and on 135 rows over a status line too.
#if defined(SQW_SMALL)
static inline int LBof(TFT_eSPI& t) { return MeshUi::bar(t, 0, 1).y - 10; }
#else
static inline int LBof(TFT_eSPI& t) { return MeshUi::bar(t, 0, 1).y - 5; }
#endif
// Held to 36 characters. Portrait is 240 wide and these start 8 in, so 38 is
// the most that fits; the first versions ran to 41 and lost their last words
// off the edge -- "you can read, not repl" -- which the emulator caught.
const char* const NEED_PHRASE  = "Set a phrase: SQUACHMESH > PHRASE.";
const char* const TRANSMIT_OFF = "TRANSMIT off: can read, not reply.";
const char* const SENDING      = "Sending, for thirty seconds.";
const char* const SEND_FAILED  = "Could not send. Try again.";
const char* const NOBODY_HERE  = "Emotes need a visitor on screen.";
const char* const STILL_ON_AIR = "Your message is still sending.";
#if defined(SQW_SMALL)
const char* const EMOTE_HINT   = "Pick one: you both act it out.";
#else
const char* const EMOTE_HINT   = "Tap one: you both act it out.";
#endif

// The reasons a message could not go out, given BEFORE anything is chosen or
// typed rather than after the person has confirmed it. Null when it can.
const char* cannotSend() {
    if (!MeshTalk::ready())             return NEED_PHRASE;
    if (!Settings::meshTransmit())      return TRANSMIT_OFF;
    return nullptr;
}

// The tutorial's rules for this screen: only the step's target does anything,
// and nothing is ever sent. SEND moves the lesson on and goes back to the main
// screen for the pretend reply; MeshTalk is never called.
ComposeHit tutorTouch(int x, int y) {
    if (MeshTutor::cardTap(x, y) == MeshTutor::Tap::SKIP) {
        MeshTutor::stop();
        s_sel = -1;
        return ComposeHit::NONE;       // the screen is theirs again, as it is
    }
    const MeshTutor::Step st = MeshTutor::step();
    if (st == MeshTutor::Step::PRESS_SEND) {
        if (inRect(s_send, x, y)) { s_sel = -1; MeshTutor::next(); return ComposeHit::SENT; }
        if (inRect(s_back, x, y)) {    // CANCEL: back a step, as it would be
            s_sel = -1;
            MeshTutor::setStep(MeshTutor::Step::PICK_LINE);
            return ComposeHit::NONE;
        }
    }
    if (st == MeshTutor::Step::PICK_LINE || st == MeshTutor::Step::PRESS_SEND) {
        for (uint8_t i = 0; i < s_lineN; i++) {
            if (!inRect(s_lineRect[i], x, y)) continue;
            s_sel = (int8_t)s_lineIdx[i];
            if (st == MeshTutor::Step::PICK_LINE) MeshTutor::next();
            return ComposeHit::NONE;
        }
    }
    return ComposeHit::NONE;
}

void heart(TFT_eSPI& t, int cx, int cy, int r, uint16_t c) {
    t.fillCircle(cx - r / 2, cy - 1, r / 2 + 1, c);
    t.fillCircle(cx + r / 2, cy - 1, r / 2 + 1, c);
    t.fillTriangle(cx - r - 1, cy, cx + r + 1, cy, cx, cy + r + 2, c);
}

// Each emote's picture, about sixteen pixels square, centred on (cx, cy). Only
// rectangles, circles and pixels: this draws into the frame sprite.
void drawEmoteIcon(TFT_eSPI& t, uint8_t e, int cx, int cy) {
    const uint16_t Y = Theme::VAPOR_YELLOW, W = Theme::WHITE, K = Theme::BG, P = Theme::VAPOR_PINK;
    switch ((MeshMsg::Emote)e) {
    case MeshMsg::Emote::WAVE:                          // an open hand, and the motion
        t.fillRoundRect(cx - 5, cy - 1, 10, 8, 2, Y);
        t.fillRect(cx - 5, cy - 5, 2, 5, Y);
        t.fillRect(cx - 2, cy - 7, 2, 7, Y);
        t.fillRect(cx + 1, cy - 7, 2, 7, Y);
        t.fillRect(cx + 4, cy - 5, 2, 5, Y);
        t.fillRect(cx - 8, cy + 1, 3, 2, Y);
        t.drawFastVLine(cx + 8, cy - 6, 3, W);
        t.drawFastVLine(cx + 10, cy - 3, 3, W);
        break;
    case MeshMsg::Emote::HIGH_FIVE:                     // two hands meeting, and the spark
        t.fillRoundRect(cx - 10, cy - 1, 7, 7, 2, Y);
        t.fillRect(cx - 10, cy - 5, 7, 4, Y);
        t.fillRoundRect(cx + 3, cy - 1, 7, 7, 2, Y);
        t.fillRect(cx + 3, cy - 5, 7, 4, Y);
        t.drawFastVLine(cx, cy - 9, 5, W);
        t.drawFastHLine(cx - 2, cy - 7, 5, W);
        break;
    case MeshMsg::Emote::DANCE:                         // a note
        t.fillCircle(cx - 3, cy + 4, 3, P);
        t.fillRect(cx - 1, cy - 7, 2, 11, P);
        t.fillRect(cx + 1, cy - 7, 4, 2, P);
        t.fillRect(cx + 3, cy - 5, 2, 3, P);
        break;
    case MeshMsg::Emote::RPS:                           // one of each
        t.fillCircle(cx - 7, cy + 2, 3, Theme::W95_LIGHT);
        t.fillRect(cx - 2, cy - 4, 5, 8, W);
        for (int i = 0; i < 5; i++) {
            t.drawPixel(cx + 5 + i, cy - 4 + i, W);
            t.drawPixel(cx + 9 - i, cy - 4 + i, W);
        }
        t.fillRect(cx + 4, cy + 1, 2, 2, P);
        t.fillRect(cx + 9, cy + 1, 2, 2, P);
        break;
    case MeshMsg::Emote::SNOWBALL:
        t.fillCircle(cx, cy, 6, Theme::W95_SHADOW);
        t.fillCircle(cx - 1, cy - 1, 5, W);
        break;
    case MeshMsg::Emote::BOO:                           // a ghost
        t.fillCircle(cx, cy - 2, 6, W);
        t.fillRect(cx - 6, cy - 2, 13, 8, W);
        for (int i = 0; i < 3; i++) t.fillRect(cx - 4 + i * 4, cy + 5, 2, 1, K);
        t.fillRect(cx - 3, cy - 4, 2, 3, K);
        t.fillRect(cx + 2, cy - 4, 2, 3, K);
        t.fillRect(cx - 1, cy + 1, 3, 2, K);
        break;
    case MeshMsg::Emote::FIST_BUMP:                     // two fists, meeting
        t.fillRoundRect(cx - 11, cy - 3, 8, 7, 2, Y);
        t.fillRoundRect(cx + 3, cy - 3, 8, 7, 2, Y);
        t.drawFastVLine(cx, cy - 8, 4, W);
        t.drawLine(cx - 4, cy - 7, cx - 2, cy - 5, W);
        t.drawLine(cx + 4, cy - 7, cx + 2, cy - 5, W);
        break;
    case MeshMsg::Emote::HANDSHAKE:                     // hands clasped, two cuffs
        t.fillRoundRect(cx - 8, cy - 3, 16, 7, 3, Y);
        t.drawFastVLine(cx - 1, cy - 3, 7, K);
        t.fillRect(cx - 12, cy - 4, 4, 9, Theme::CYAN);
        t.fillRect(cx + 8, cy - 4, 4, 9, P);
        break;
    case MeshMsg::Emote::SALUTE:                        // two chevrons
        for (int i = 0; i < 2; i++) {
            t.drawWideLine(cx - 7, cy - 5 + i * 5, cx, cy + i * 5, 2, Y);
            t.drawWideLine(cx, cy + i * 5, cx + 7, cy - 5 + i * 5, 2, Y);
        }
        break;
    case MeshMsg::Emote::BOW:                           // a top hat, doffed
        t.fillRect(cx - 7, cy + 3, 14, 2, P);
        t.fillRect(cx - 4, cy - 6, 8, 9, P);
        t.fillRect(cx - 4, cy, 8, 2, Y);
        break;
    case MeshMsg::Emote::HUG:                           // arms round a heart
        heart(t, cx, cy, 3, P);
        t.drawWideLine(cx - 9, cy - 4, cx - 5, cy + 6, 2, Y);
        t.drawWideLine(cx + 9, cy - 4, cx + 5, cy + 6, 2, Y);
        break;
    case MeshMsg::Emote::COIN:
        t.fillCircle(cx, cy, 7, Y);
        t.drawCircle(cx, cy, 7, Theme::AMBER);
        t.drawCircle(cx, cy, 4, Theme::AMBER);
        break;
    case MeshMsg::Emote::DICE:
        t.fillRoundRect(cx - 7, cy - 7, 14, 14, 2, W);
        t.fillCircle(cx - 4, cy - 4, 1, Theme::BLACK);
        t.fillCircle(cx, cy, 1, Theme::BLACK);
        t.fillCircle(cx + 4, cy + 4, 1, Theme::BLACK);
        break;
    case MeshMsg::Emote::ARM_WRESTLE:                   // a flexed arm
        t.fillRect(cx - 9, cy + 1, 12, 5, Y);
        t.fillCircle(cx + 3, cy - 2, 5, Y);
        t.fillCircle(cx + 4, cy - 7, 3, Y);
        break;
    case MeshMsg::Emote::TUG:                           // a rope and its flag
        t.drawWideLine(cx - 10, cy - 2, cx + 10, cy - 2, 2, Theme::AMBER);
        t.fillTriangle(cx - 3, cy - 1, cx + 3, cy - 1, cx, cy + 6, Theme::RED);
        break;
    case MeshMsg::Emote::LEAPFROG: {                    // a frog
        const uint16_t G = Theme::GREEN;
        t.fillEllipse(cx, cy + 2, 8, 5, G);
        t.fillCircle(cx - 4, cy - 3, 3, G);
        t.fillCircle(cx + 4, cy - 3, 3, G);
        t.fillRect(cx - 5, cy - 4, 2, 2, K);
        t.fillRect(cx + 3, cy - 4, 2, 2, K);
        break;
    }
    case MeshMsg::Emote::PIE:
        t.fillEllipse(cx, cy + 3, 9, 4, Theme::W95_SHADOW);
        t.fillEllipse(cx, cy, 8, 4, W);
        t.fillCircle(cx, cy - 3, 2, Theme::RED);
        break;
    case MeshMsg::Emote::BALLOON:
        t.fillCircle(cx, cy - 2, 6, Theme::VAPOR_BLUE);
        t.fillCircle(cx - 2, cy - 4, 1, W);
        t.drawLine(cx, cy + 4, cx + 2, cy + 8, W);
        break;
    case MeshMsg::Emote::PLANE:
        t.fillTriangle(cx + 9, cy - 4, cx - 8, cy - 1, cx - 3, cy + 5, W);
        t.drawLine(cx + 9, cy - 4, cx - 3, cy + 1, Theme::W95_SHADOW);
        break;
    case MeshMsg::Emote::PILLOW:
        t.fillRoundRect(cx - 9, cy - 5, 18, 11, 4, W);
        t.drawRoundRect(cx - 9, cy - 5, 18, 11, 4, Theme::W95_SHADOW);
        break;
    case MeshMsg::Emote::GIFT:
        t.fillRect(cx - 7, cy - 5, 14, 12, P);
        t.fillRect(cx - 1, cy - 5, 2, 12, Y);
        t.fillRect(cx - 7, cy, 14, 2, Y);
        t.fillCircle(cx - 3, cy - 7, 2, Y);
        t.fillCircle(cx + 3, cy - 7, 2, Y);
        break;
    case MeshMsg::Emote::SNACK:                         // a slice
        t.fillTriangle(cx - 7, cy - 6, cx + 7, cy - 6, cx, cy + 8, Y);
        t.fillRect(cx - 7, cy - 8, 14, 3, Theme::AMBER);
        t.fillCircle(cx - 2, cy - 2, 1, Theme::RED);
        t.fillCircle(cx + 2, cy + 1, 1, Theme::RED);
        break;
    case MeshMsg::Emote::CHEERS:                        // two mugs
        for (int i = 0; i < 2; i++) {
            const int x = cx - 9 + i * 11;
            t.fillRect(x, cy - 3, 7, 9, Theme::AMBER);
            t.fillRect(x, cy - 5, 7, 3, W);
        }
        t.drawFastVLine(cx, cy - 9, 3, W);
        break;
    case MeshMsg::Emote::CONFETTI: {
        const uint16_t c[4] = { P, Theme::CYAN, Y, Theme::GREEN };
        static const int8_t px[8] = { -8, -3, 3, 8, -6, 0, 6, -1 }, py[8] = { -6, -8, -5, -7, 1, -1, 2, 6 };
        for (int i = 0; i < 8; i++) t.fillRect(cx + px[i], cy + py[i], 3, 2, c[i % 4]);
        break;
    }
    case MeshMsg::Emote::FIREWORKS:
        for (int i = 0; i < 8; i++) {
            const float a = (float)i * 0.785398f;
            t.drawLine(cx + (int)(cosf(a) * 3), cy + (int)(sinf(a) * 3),
                       cx + (int)(cosf(a) * 8), cy + (int)(sinf(a) * 8), (i & 1) ? P : Y);
        }
        break;
    case MeshMsg::Emote::HEART:
        heart(t, cx, cy, 6, Theme::RED);
        break;
    case MeshMsg::Emote::LAUGH:
        t.fillCircle(cx, cy, 7, Y);
        t.drawLine(cx - 4, cy - 2, cx - 2, cy - 4, K);
        t.drawLine(cx + 4, cy - 2, cx + 2, cy - 4, K);
        t.fillEllipse(cx, cy + 3, 4, 2, K);
        break;
    case MeshMsg::Emote::SAD:
        t.fillCircle(cx, cy, 7, Y);
        t.fillRect(cx - 3, cy - 3, 2, 2, K);
        t.fillRect(cx + 2, cy - 3, 2, 2, K);
        t.drawLine(cx - 3, cy + 4, cx, cy + 2, K);
        t.drawLine(cx, cy + 2, cx + 3, cy + 4, K);
        t.fillCircle(cx - 3, cy + 1, 1, Theme::CYAN);
        break;
    case MeshMsg::Emote::GRR:
        t.fillCircle(cx, cy, 7, Theme::RED);
        t.drawWideLine(cx - 5, cy - 4, cx - 1, cy - 2, 2, K);
        t.drawWideLine(cx + 5, cy - 4, cx + 1, cy - 2, 2, K);
        t.fillRect(cx - 3, cy + 2, 7, 2, W);
        break;
    case MeshMsg::Emote::SLEEPY:                        // Zz
        t.drawLine(cx - 7, cy - 5, cx + 1, cy - 5, Theme::CYAN);
        t.drawLine(cx + 1, cy - 5, cx - 7, cy + 3, Theme::CYAN);
        t.drawLine(cx - 7, cy + 3, cx + 1, cy + 3, Theme::CYAN);
        t.drawLine(cx + 3, cy, cx + 8, cy, Theme::CYAN);
        t.drawLine(cx + 8, cy, cx + 3, cy + 5, Theme::CYAN);
        t.drawLine(cx + 3, cy + 5, cx + 8, cy + 5, Theme::CYAN);
        break;
    case MeshMsg::Emote::TINFOIL:
        t.fillTriangle(cx - 8, cy + 6, cx + 8, cy + 6, cx + 2, cy - 8, Theme::W95_LIGHT);
        t.drawLine(cx - 3, cy + 3, cx + 1, cy - 4, W);
        t.drawLine(cx + 4, cy + 4, cx + 2, cy - 1, Theme::W95_SHADOW);
        break;
    case MeshMsg::Emote::CAMERA:
        t.fillRoundRect(cx - 8, cy - 5, 16, 11, 2, Theme::W95_LIGHT);
        t.fillCircle(cx, cy, 3, K);
        t.fillCircle(cx + 5, cy - 3, 1, Theme::RED);
        break;
    case MeshMsg::Emote::SPOTTED:                       // wide eyes, and a "!"
        t.fillEllipse(cx - 5, cy, 3, 4, W);
        t.fillEllipse(cx + 3, cy, 3, 4, W);
        t.fillRect(cx - 5, cy, 2, 2, K);
        t.fillRect(cx + 3, cy, 2, 2, K);
        t.fillRect(cx + 9, cy - 5, 2, 6, Y);
        t.fillRect(cx + 9, cy + 3, 2, 2, Y);
        break;
    case MeshMsg::Emote::HOWL:                          // a crescent moon
        t.fillCircle(cx, cy, 7, Y);
        t.fillCircle(cx + 4, cy - 2, 6, K);
        break;
    case MeshMsg::Emote::SELFIE:                        // a phone
        t.fillRoundRect(cx - 5, cy - 8, 11, 17, 2, Theme::W95_LIGHT);
        t.fillRect(cx - 3, cy - 6, 7, 11, Theme::CYAN);
        t.fillCircle(cx, cy + 7, 1, K);
        break;
    default: break;
    }
}

// Sends one, and has our own pair act it out. Shared by the tiles and RANDOM.
ComposeHit sendEmoteNow(MeshMsg::Emote e, uint32_t now, bool (*sent)(MeshTalk::Send)) {
    // Rolled HERE, once, and sent: both boards act out the same result.
    const uint8_t setup = EmoteScript::roll(e, esp_random(), (uint8_t)Squachy::lastCaught());
    if (!sent(MeshTalk::sendEmote((uint8_t)e, setup, now))) return ComposeHit::NONE;
    uiClearEmote((uint8_t)e, setup, false);
    s_emoteOn = false;
    return ComposeHit::SENT;
}

} // namespace

void uiMeshComposeInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    s_lineTab = 0;
    s_status  = nullptr;
    s_sel     = -1;
    s_typedOn = false;
    s_fillOn  = false;
    s_typed[0] = '\0';
    s_emoteOn = false;
    s_fresh = MeshTalk::inbox().have && MeshTalk::inbox().unread;
    // Opening this screen is reading the message, so the bubble on the main
    // screen stops calling for attention.
    MeshTalk::markRead();
    // Opened again in the middle of the lesson: nothing is picked yet.
    if (MeshTutor::step() == MeshTutor::Step::PRESS_SEND) MeshTutor::setStep(MeshTutor::Step::PICK_LINE);
}

void uiMeshComposeSetTyped(const char* text) {
    size_t n = 0;
    if (text) for (; n < MeshMsg::TEXT_MAX && text[n]; n++) s_typed[n] = text[n];
    while (n && s_typed[n - 1] == ' ') n--;
    s_typed[n] = '\0';
    s_typedOn = MeshMsg::textParts(s_typed) > 0;
    s_emoteOn = false;
    s_sel     = -1;
    s_status  = nullptr;
}

const char* uiMeshComposeTyped() { return s_typed; }

// What your side has to say: the line about to go, what went wrong, or the
// last thing you sent. Its colour says which.
static const char* mySide(uint32_t now, bool tut, const char* no, uint16_t& col) {
    col = Theme::VAPOR_YELLOW;
    if (s_status)   { col = s_statusCol; return s_status; }
    if (s_typedOn)  return "Send it?";
    if (s_sel >= 0) { snprintf(s_confirm, sizeof s_confirm, "%s", MeshMsg::CANNED[s_sel]); return s_confirm; }
    // Not during the tutorial, which runs before there is a phrase and would
    // otherwise open with a warning about not having one.
    if (no && !tut) { col = Theme::AMBER; return no; }
    if (s_emoteOn)  { if (uiClearGuest()) return EMOTE_HINT; col = Theme::AMBER; return NOBODY_HERE; }
    if (s_fillOn)   return "Pick a start, type the rest.";
    if (MeshTalk::sending(now)) { col = Theme::GREEN; return SENDING; }
    col = Theme::blend(Theme::BG, Theme::CYAN, 120);
    return MeshTalk::sentCount() ? MeshTalk::lineText(MeshTalk::sentAt(0)) : nullptr;
}

void uiMeshComposeTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();
    const bool tut = MeshTutor::active();
    const char* no = cannotSend();
    const MeshTalk::Message& m = MeshTalk::inbox();
    const int top = MeshUi::headH();
    // What your side says pops up when it changes.
    static const char* s_was = nullptr; static uint32_t s_saidAt = 0; static int8_t s_selWas = -1;
    uint16_t sc = 0;
    const char* st = mySide(now, tut, no, sc);
    if (st != s_was || s_sel != s_selWas) { s_was = st; s_selWas = s_sel; s_saidAt = now; }
    // Whose message it is goes in the strip at the top where there is room.
#if defined(SQW_SMALL)
    const bool named = false;
#else
    const bool named = w >= 300;
#endif
    char line[80] = "";
    if (m.have) snprintf(line, sizeof line, named ? "%.0s%s" : "%s: %s", m.from, MeshTalk::lineText(m));

#if defined(SQW_SMALL)
    // One line of theirs and one of yours: the four rows between need the room.
    t.fillRect(0, 0, w, h, Theme::BG);
    MeshUi::key(t, 4, top + 1, w - 8, 12, m.have ? line : "No messages yet.", s_fresh, s_fresh ? Theme::VAPOR_PINK : 0, 1);
    if (st) { t.setTextSize(1); t.setTextColor(sc); t.setCursor(8, LBof(t) + 1); t.print(st); }
    const int y0 = top + 15, tabH = 13, ch = 12, rgap = 1, cols = 2, gap = 2;
#else
    // The two of you, talking: they on the left with what they last said, you
    // on the right with what you are about to. The rest is a dark page.
    const int stage = h * (h > w ? 26 : 21) / 100, floor = top + stage;
    Theme::drawActiveBackground(t, now, 0, floor, eng, advance);
    MeshUi::page(t, now, floor);
    const float sz = stage / (h > w ? 96.0f : 82.0f);
    const int half = (int)(30 * sz) + 4, room = half * 2 + 6;
    const SquachMesh::Peer* who = m.have ? MeshUi::lookOf(m.mac) : Mesh::peer();
    if (who) MeshUi::stand(t, who, half, floor - 1, now, sz);
    MeshUi::stand(t, nullptr, w - half, floor - 1, now, sz);
    const int bx = who ? room : 8, bw = w - bx - 6;
    const char* them = m.have ? line : "No messages yet.";
    // The bigger letters if it goes on one line, or the panel stands up.
    MeshUi::textOn(t);
    if (stage < 80 && t.textWidth(them) > bw - 12) t.setTextFont(1);
    MeshUi::bubble(t, bx, -(top + 3), bw, them, false, s_fresh ? Theme::VAPOR_PINK : MeshUi::face(m.have ? 110 : 72), stage > 80 ? 3 : 2);
    if (st && !(no && !tut && !s_status)) {
        MeshUi::textOn(t);
        if (t.textWidth(st) > w - room - 18) t.setTextFont(1);
        const int rise = now - s_saidAt < 160u ? (int)(160u - (now - s_saidAt)) / 12 : 0;
        MeshUi::bubble(t, w - room, floor - 4 + rise, w - room - 6, st, true, sc, 2);
    }
    t.setTextFont(1);
    const int y0 = floor + 4, tabH = Theme::large() ? 30 : 21, rgap = 4, cols = 2, gap = 5;
    int ch = (LBof(t) - (s_fillOn ? y0 : y0 + tabH + 4) - 3 * rgap) / 4;
    if (ch > 88) ch = 88;
#endif
#if defined(SQW_SMALL)
    const int topH = 14, topW = 56;
#else
    const int topH = MeshUi::headH() - 6, topW = Theme::large() ? 128 : 88;
#endif
    const Rect corner = { (int16_t)(w - 4 - topH - 8), 2, (int16_t)(topH + 8), (int16_t)topH };
    MeshUi::header(t, "MESSAGE", named && m.have ? m.from : nullptr, named ? (uint8_t)Theme::BI_BUBBLE : (uint8_t)Theme::BI_NONE, corner.x - topW - 6);
    const int cw = (w - 8 - (cols - 1) * gap) / cols, ly0 = y0 + tabH + (tabH < 16 ? 2 : 4);

    // A row of tabs, for the lines and for the emotes alike.
    auto tabs = [&](Rect* r, const char* const* name, uint8_t n, uint8_t on) {
        // Each as wide as its word and an even share of what is over.
        int sum = 0;
        MeshUi::textOn(t, tabH);
        for (uint8_t i = 0; i < n; i++) sum += t.textWidth(name[i]);
        const int over = w - 8 - (n - 1) * 3 - sum;
        int a = 4;
        for (uint8_t i = 0; i < n; i++) {
            MeshUi::textOn(t, tabH);
            const int tw = t.textWidth(name[i]) + over * (i + 1) / n - over * i / n;
            r[i] = { (int16_t)a, (int16_t)y0, (int16_t)tw, (int16_t)tabH };
            MeshUi::key(t, a, y0, tw, tabH, name[i], i == on, i == on ? Theme::VAPOR_PINK : 0, 1);
            a += tw + 3;
        }
    };

    s_lineN = 0;
    for (Rect& r : s_lineTabRect) r = { 0, 0, 0, 0 };
    if (s_typedOn || (no && !tut)) {
        // The whole message, large, read once more before it goes -- or, with
        // nothing able to go, why not.
        const int py = y0, ph = LBof(t) - y0;
        t.fillRoundRect(4, py, w - 8, ph, 8, MeshUi::face());
        t.setTextSize(h < 200 ? 1 : 2);
        char rows[5][48];
        const char* say = s_typedOn ? s_typed : MeshTalk::ready() ? "You can read messages. To answer, turn on TRANSMIT."
                                                                 : "Messages need a phrase your squad shares.";
        const uint8_t n = Theme::wrapText(t, say, w - 32, rows, 5);
        const int lh = t.fontHeight() + 3;
        t.setTextColor(Theme::WHITE);
        for (uint8_t i = 0; i < n; i++) {
            t.setCursor(16, py + (ph - n * lh) / 2 + i * lh);
            t.print(rows[i]);
        }
        t.setTextSize(1);
    } else if (s_emoteOn) {
        tabs(s_tabRect, EmoteScript::TAB_NAME, EmoteScript::TABS, s_tab);
        const uint8_t n = EmoteScript::PER_TAB;
        const int ecols = h > w ? 2 : 3, erows = (n + ecols - 1) / ecols;
        const int ew = (w - 8 - (ecols - 1) * gap) / ecols;
        int eh = (LBof(t) - ly0 - (erows - 1) * rgap) / erows;
        if (eh > (Theme::large() ? 96 : 54)) eh = Theme::large() ? 96 : 54;
        auto called = [&](char* nm, size_t cap, MeshMsg::Emote e) { snprintf(nm, cap, "%s%s%s", EmoteScript::name(e), EmoteScript::sub(e)[0] ? " " : "", EmoteScript::sub(e)); };
        const int inset = tabH < 16 ? 22 : 26;
        char nm[32];
        uint8_t size = 2;                             // one size for the page
        for (uint8_t i = 0; i < n; i++) {
            const MeshMsg::Emote e = EmoteScript::atTab(s_tab, i);
            if (e < MeshMsg::Emote::COUNT) { called(nm, sizeof nm, e); size = std::min(size, MeshUi::fit(t, nm, ew - inset, eh, size)); }
        }
        for (uint8_t i = 0; i < n; i++) {
            const MeshMsg::Emote e = EmoteScript::atTab(s_tab, i);
            // An empty tile: nothing drawn, and a zero rectangle so a tap
            // there lands on nothing rather than on whatever was there last.
            if (e >= MeshMsg::Emote::COUNT) { s_emoteRect[i] = { 0, 0, 0, 0 }; continue; }
            const int x = 4 + (i % ecols) * (ew + gap), y = ly0 + (i / ecols) * (eh + rgap);
            s_emoteRect[i] = { (int16_t)x, (int16_t)y, (int16_t)ew, (int16_t)eh };
            called(nm, sizeof nm, e);
            MeshUi::key(t, x, y, ew, eh, nm, false, 0, size, inset);
            drawEmoteIcon(t, (uint8_t)e, x + (tabH < 16 ? 12 : 13), y + eh / 2);
        }
    } else {
        // Eight to a page: two columns of four, whichever way up.
        if (!s_fillOn) tabs(s_lineTabRect, MeshMsg::CANNED_TAB_NAME, MeshMsg::CANNED_TABS, s_lineTab);
        const int fy = s_fillOn ? y0 : ly0;
        // One size for the page: the longest line on it decides.
        char fill[24];
        auto says = [&](uint8_t idx) { if (!s_fillOn) return MeshMsg::CANNED[idx]; snprintf(fill, sizeof fill, "%s___", FILL_LINES[idx]); return (const char*)fill; };
        uint8_t size = ch < 26 ? 1 : 2;
        for (uint8_t i = 0; i < MeshMsg::CANNED_PER_TAB; i++) {
            const uint8_t idx = s_fillOn ? i : MeshMsg::cannedAtTab(s_lineTab, i);
            if (idx != 0xFF) size = std::min(size, MeshUi::fit(t, says(idx), cw, ch, size));
        }
        for (int i = 0; i < MeshMsg::CANNED_PER_TAB; i++) {
            const uint8_t idx = s_fillOn ? (uint8_t)i : MeshMsg::cannedAtTab(s_lineTab, (uint8_t)i);
            if (idx == 0xFF) continue;
            const int x = 4 + (i % cols) * (cw + gap), y = fy + (i / cols) * (ch + rgap);
            s_lineRect[s_lineN]  = { (int16_t)x, (int16_t)y, (int16_t)cw, (int16_t)ch };
            s_lineIdx[s_lineN++] = idx;
            MeshUi::key(t, x, y, cw, ch, says(idx), !s_fillOn && idx == s_sel, 0, size);
        }
    }

    // ---- chrome -------------------------------------------------------------
    // While something waits for confirmation the row is only the way back and
    // SEND, and a typed message's way back is EDIT: to the keyboard, text kept.
    s_send = s_help = s_type = s_emoteBtn = s_random = s_fill = { 0, 0, 0, 0 };
    auto small = [&](const Rect& r, const char* label, bool lit) {
        const bool pic = r.w > 70;                    // EMOTE, with a face on it
        MeshUi::key(t, r.x, r.y, r.w, r.h, label, lit, Theme::VAPOR_YELLOW, pic ? 1 : 2, pic ? 20 : 0);
        if (pic) Theme::picture(t, Theme::BI_SMILE, r.x + 8, r.y + (r.h - 14) / 2, 1, lit ? Theme::BG : Theme::VAPOR_YELLOW);
    };
    if (s_typedOn || s_sel >= 0) {
        MeshUi::button(t, s_back = MeshUi::bar(t, 0, 2), s_typedOn ? "[ EDIT ]" : "[ CANCEL ]");
        MeshUi::button(t, s_send = MeshUi::bar(t, 1, 2), "[ SEND ]", true);
    } else if (s_emoteOn) {
        // Back to the lines, not off the screen; the EMOTE button, still lit,
        // does the same.
        MeshUi::button(t, s_back = MeshUi::bar(t, 0, 2), "[ LINES ]");
        MeshUi::button(t, s_random = MeshUi::bar(t, 1, 2), "[ RANDOM ]");
        s_emoteBtn = { (int16_t)(w - 4 - topW), 2, (int16_t)topW, (int16_t)topH };
        small(s_emoteBtn, "EMOTE", true);
    } else if (no && !tut) {
        MeshUi::button(t, s_back = MeshUi::bar(t, 0, 1), "[ BACK ]");
        small(s_help = corner, "?", false);
    } else {
        // BACK, then the two ways to the keyboard: a clean one, and FILL's
        // openings that end in a blank. Neither suits two keys alone.
#if defined(STICKS3)
        MeshUi::button(t, s_back = MeshUi::bar(t, 0, 2), "[ BACK ]");
#else
        MeshUi::button(t, s_back = MeshUi::bar(t, 0, 3), "[ BACK ]");
        MeshUi::button(t, s_type = MeshUi::bar(t, 1, 3), "[ TYPE ]");
        MeshUi::button(t, s_fill = MeshUi::bar(t, 2, 3), s_fillOn ? "[ LINES ]" : "[ FILL ]", s_fillOn);
#endif
        // "?" replays the tutorial. Top right, level with the title, where
        // nothing else on this screen can be reached for by mistake. EMOTE
        // beside it, filled: the one thing here most people came for.
        if (!tut) {
            small(s_help = corner, "?", false);
            s_emoteBtn = { (int16_t)(corner.x - 6 - topW), 2, (int16_t)topW, (int16_t)topH };
            small(s_emoteBtn, "EMOTE", false);
        }
    }

    // ---- the tutorial, over everything ------------------------------------
    if (tut) {
        const MeshTutor::Step ts = MeshTutor::step();
        if (ts == MeshTutor::Step::PICK_LINE && s_lineN) {
            // The first line, with the arrow inside its own box so it lands
            // on nothing else in either rotation.
            const Rect& r = s_lineRect[0];
            MeshTutor::drawFrame(t, now, r.x, r.y, r.w, r.h);
            MeshTutor::drawArrow(t, now, r.x + r.w - 28, r.y + r.h / 2, MeshTutor::Dir::LEFT);
        } else if (ts == MeshTutor::Step::PRESS_SEND && s_sel >= 0) {
            MeshTutor::drawFrame(t, now, s_send.x, s_send.y, s_send.w, s_send.h);
            MeshTutor::drawArrow(t, now, s_send.x - 4, s_send.y + s_send.h / 2, MeshTutor::Dir::RIGHT);
        }
        MeshTutor::drawCard(t, true);
    }
}

ComposeHit uiMeshComposeTouch(int x, int y, uint32_t now) {
    if (MeshTutor::active()) return tutorTouch(x, y);

    auto sent = [](MeshTalk::Send r) {
        switch (r) {
            case MeshTalk::Send::OK:           return true;
            case MeshTalk::Send::NOT_READY:    s_status = NEED_PHRASE;  s_statusCol = Theme::AMBER; break;
            case MeshTalk::Send::TRANSMIT_OFF: s_status = TRANSMIT_OFF; s_statusCol = Theme::AMBER; break;
            default:                           s_status = SEND_FAILED;  s_statusCol = Theme::RED;   break;
        }
        return false;
    };

    if (s_typedOn) {
        if (inRect(s_back, x, y)) return ComposeHit::TYPE;          // EDIT
        if (inRect(s_send, x, y)) {
            if (!sent(MeshTalk::sendText(s_typed, now))) return ComposeHit::NONE;
            s_typedOn = false;
            s_typed[0] = '\0';
            return ComposeHit::SENT;
        }
        return ComposeHit::NONE;
    }
    if (s_sel >= 0) {
        if (inRect(s_back, x, y)) { s_sel = -1; return ComposeHit::NONE; }
        if (inRect(s_send, x, y)) {
            const uint8_t line = (uint8_t)s_sel;
            s_sel = -1;
            return sent(MeshTalk::send(line, now)) ? ComposeHit::SENT : ComposeHit::NONE;
        }
        // Anything else falls through: another line changes the choice.
    } else {
        if (inRect(s_emoteBtn, x, y)) {
            s_emoteOn = !s_emoteOn;
            s_status  = nullptr;
            return ComposeHit::NONE;
        }
        if (s_emoteOn) {
            if (inRect(s_back, x, y)) { s_emoteOn = false; s_status = nullptr; return ComposeHit::NONE; }
            for (uint8_t i = 0; i < EmoteScript::TABS; i++)
                if (inRect(s_tabRect[i], x, y)) { s_tab = i; s_status = nullptr; return ComposeHit::NONE; }
            int pick = -1;
            if (inRect(s_random, x, y)) pick = (int)(esp_random() % (uint32_t)MeshMsg::Emote::COUNT);
            for (uint8_t i = 0; i < EmoteScript::PER_TAB && pick < 0; i++)
                if (inRect(s_emoteRect[i], x, y)) pick = (int)EmoteScript::atTab(s_tab, i);
            if (pick < 0) return ComposeHit::NONE;
            if (const char* why = cannotSend()) { s_status = why; s_statusCol = Theme::AMBER; return ComposeHit::NONE; }
            if (!uiClearGuest())            { s_status = NOBODY_HERE;  s_statusCol = Theme::AMBER; return ComposeHit::NONE; }
            // An emote would take over the scan response and cut the
            // message short -- the one thing that should not happen.
            if (MeshTalk::sendingMessage(now)) { s_status = STILL_ON_AIR; s_statusCol = Theme::AMBER; return ComposeHit::NONE; }
            return sendEmoteNow((MeshMsg::Emote)pick, now, sent);
        }
        if (inRect(s_help, x, y)) return ComposeHit::HELP;
        if (inRect(s_back, x, y)) return ComposeHit::BACK;
        if (inRect(s_type, x, y)) {
            if (const char* why = cannotSend()) { s_status = why; s_statusCol = Theme::AMBER; return ComposeHit::NONE; }
            s_typed[0] = '\0';
            return ComposeHit::TYPE;
        }
        // A tab switches which eight are showing. It never changes what is
        // selected: picking a line then browsing another tab should not quietly
        // drop the thing you were about to send.
        for (uint8_t i = 0; i < MeshMsg::CANNED_TABS; i++) {
            if (!inRect(s_lineTabRect[i], x, y)) continue;
            s_lineTab = i;
            s_status  = nullptr;
            return ComposeHit::NONE;
        }
    }
    if (s_fill.w && inRect(s_fill, x, y)) { s_fillOn = !s_fillOn; s_sel = -1; s_status = nullptr; return ComposeHit::NONE; }
    for (uint8_t i = 0; i < s_lineN; i++) {
        if (!inRect(s_lineRect[i], x, y)) continue;
        if (s_fillOn) {
            // An opening: to the keyboard with it typed, blank at the end.
            if (const char* why = cannotSend()) { s_status = why; s_statusCol = Theme::AMBER; return ComposeHit::NONE; }
            // Straight into the buffer, not through uiMeshComposeSetTyped():
            // that trims trailing spaces, and the space after "MEET AT" is
            // the whole point of an opening.
            snprintf(s_typed, sizeof s_typed, "%s", FILL_LINES[s_lineIdx[i]]);
            s_typedOn = false;
            s_fillOn  = false;
            return ComposeHit::TYPE;
        }
        if (const char* why = cannotSend()) { s_sel = -1; s_status = why; s_statusCol = Theme::AMBER; }
        else                                { s_sel = (int8_t)s_lineIdx[i]; s_status = nullptr; }
        return ComposeHit::NONE;
    }
    return ComposeHit::NONE;
}


uint8_t uiMeshComposeStopRects(int16_t* rx, int16_t* ry, int16_t* rw, int16_t* rh, uint8_t cap) {
    uint8_t n = 0;
    auto add = [&](const Rect& r) { if (r.w > 0 && r.h > 0 && n < cap) { rx[n] = r.x; ry[n] = r.y; rw[n] = r.w; rh[n] = r.h; n++; } };
    if (s_emoteOn) {
        for (uint8_t i = 0; i < EmoteScript::TABS; i++)    add(s_tabRect[i]);
        for (uint8_t i = 0; i < EmoteScript::PER_TAB; i++) add(s_emoteRect[i]);
        add(s_random); add(s_emoteBtn);
    } else {
        for (uint8_t i = 0; i < MeshMsg::CANNED_TABS; i++) add(s_lineTabRect[i]);
        for (uint8_t i = 0; i < s_lineN && i < 12; i++)    add(s_lineRect[i]);
        add(s_type); add(s_fill); add(s_emoteBtn); add(s_help);
    }
    add(s_send); add(s_back);
    return n;
}

bool uiMeshComposeBackRect(int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    if (s_back.w <= 0) return false;
    x = s_back.x; y = s_back.y; w = s_back.w; h = s_back.h; return true;
}

#endif // SQUACH_MESH
