// SquachWatch-CYD — the SquachMesh message screen. See include/ui_meshcompose.h.
#include "ui_meshcompose.h"
#include "mesh_ui.h"

#if SQUACH_MESH
#include "theme.h"
#include "meshtalk.h"
#include "meshmsg.h"
#include "settings.h"
#include "detection.h"
#include "ui_clear.h"
#include "squachmesh.h"
#include <Arduino.h>
#include <esp_system.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {

using MeshUi::Rect;
inline bool inRect(const Rect& r, int x, int y) { return r.has(x, y); }

// Which line tab is showing.
uint8_t     s_lineTab = 0;
Rect        s_lineTabRect[MeshMsg::CANNED_TABS];
Rect        s_lineRect[12];
uint8_t     s_lineIdx[12];
uint8_t     s_lineN = 0;
Rect        s_back = { 0, 0, 0, 0 };
Rect        s_send = { 0, 0, 0, 0 };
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
// FILL: the eight canned lines swap for eight openings that end in a blank,
// and picking one opens the keyboard with it typed. "MEET AT " and the rest
// of the message is the part worth typing.
Rect        s_fill = { 0, 0, 0, 0 };
bool        s_fillOn = false;
const char* const FILL_LINES[8] = {
    "MEET AT ", "I'M AT ", "BACK IN ", "CALL ME AT ",
    "HEADING TO ", "LOOK FOR THE ", "BRING THE ", "SAW A ",
};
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
// The reasons a message could not go out, given BEFORE anything is chosen or
// typed rather than after the person has confirmed it. Null when it can.
const char* cannotSend() {
    if (!MeshTalk::ready())             return NEED_PHRASE;
    if (!Settings::meshTransmit())      return TRANSMIT_OFF;
    return nullptr;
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
    s_fresh = MeshTalk::inbox().have && MeshTalk::inbox().unread;
    // Opening this screen is reading the message, so the bubble on the main
    // screen stops calling for attention.
    MeshTalk::markRead();
}

void uiMeshComposeSetTyped(const char* text) {
    size_t n = 0;
    if (text) for (; n < MeshMsg::TEXT_MAX && text[n]; n++) s_typed[n] = text[n];
    while (n && s_typed[n - 1] == ' ') n--;
    s_typed[n] = '\0';
    s_typedOn = MeshMsg::textParts(s_typed) > 0;
    s_sel     = -1;
    s_status  = nullptr;
}

const char* uiMeshComposeTyped() { return s_typed; }

// What your side has to say: the line about to go, what went wrong, or the
// last thing you sent. Its colour says which.
static const char* mySide(uint32_t now, const char* no, uint16_t& col) {
    col = Theme::VAPOR_YELLOW;
    if (s_status)   { col = s_statusCol; return s_status; }
    if (s_typedOn)  return "Send it?";
    if (s_sel >= 0) { snprintf(s_confirm, sizeof s_confirm, "%s", MeshMsg::CANNED[s_sel]); return s_confirm; }
    if (no) { col = Theme::AMBER; return no; }
    if (s_fillOn)   return "Pick a start, type the rest.";
    if (MeshTalk::sending(now)) { col = Theme::GREEN; return SENDING; }
    col = Theme::blend(Theme::BG, Theme::CYAN, 120);
    return MeshTalk::sentCount() ? MeshTalk::lineText(MeshTalk::sentAt(0)) : nullptr;
}

void uiMeshComposeTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();
    const char* no = cannotSend();
    const MeshTalk::Message& m = MeshTalk::inbox();
    const int top = MeshUi::headH();
    // What your side says pops up when it changes.
    static const char* s_was = nullptr; static uint32_t s_saidAt = 0; static int8_t s_selWas = -1;
    uint16_t sc = 0;
    const char* st = mySide(now, no, sc);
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
    Theme::pageBackdrop(t);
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
    if (st && !(no && !s_status)) {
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
    MeshUi::header(t, "MESSAGE", named && m.have ? m.from : nullptr, named ? (uint8_t)Theme::BI_BUBBLE : (uint8_t)Theme::BI_NONE, w - 4);
    const int cw = (w - 8 - (cols - 1) * gap) / cols, ly0 = y0 + tabH + (tabH < 16 ? 2 : 4);

    // A row of tabs.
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
    if (s_typedOn || no) {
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
    s_send = s_type = s_fill = { 0, 0, 0, 0 };
    if (s_typedOn || s_sel >= 0) {
        MeshUi::button(t, s_back = MeshUi::bar(t, 0, 2), s_typedOn ? "[ EDIT ]" : "[ CANCEL ]");
        MeshUi::button(t, s_send = MeshUi::bar(t, 1, 2), "[ SEND ]", true);
    } else if (no) {
        MeshUi::button(t, s_back = MeshUi::bar(t, 0, 1), "[ BACK ]");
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
    }
}

ComposeHit uiMeshComposeTouch(int x, int y, uint32_t now) {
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
    for (uint8_t i = 0; i < MeshMsg::CANNED_TABS; i++) add(s_lineTabRect[i]);
    for (uint8_t i = 0; i < s_lineN && i < 12; i++)    add(s_lineRect[i]);
    add(s_type); add(s_fill);
    add(s_send); add(s_back);
    return n;
}

bool uiMeshComposeBackRect(int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    if (s_back.w <= 0) return false;
    x = s_back.x; y = s_back.y; w = s_back.w; h = s_back.h; return true;
}

#endif // SQUACH_MESH
