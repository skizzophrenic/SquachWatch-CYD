// SquachWatch-CYD — the ADD TO SQUAD screen. See ui_invite.h.
#if SQUACH_MESH
#include "ui_invite.h"
#include "mesh_ui.h"
#include "tube_digits.h"
#include "theme.h"
#include "settings.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {
using MeshTalk::InviteState;

bool        s_demo = false;
InviteState s_demoState = InviteState::IDLE;
uint16_t    s_demoCode = 0;
char        s_demoName[13] = "";
bool        s_demoInviter = false;
bool        s_showPhrase = false;

InviteState st()      { return s_demo ? s_demoState : MeshTalk::inviteState(); }
uint16_t    code()    { return s_demo ? s_demoCode : MeshTalk::inviteCode(); }
const char* peer()    { return s_demo ? s_demoName : MeshTalk::invitePeerName(); }
bool        inviter() { return s_demo ? s_demoInviter : MeshTalk::inviteIsInviter(); }

// Which buttons the current page has: two, one, or none, and their labels.
struct Page { const char* left; const char* right; const char* one; };

Page page() {
    const bool inv = inviter();
    switch (st()) {
        case InviteState::OFFERING: return { nullptr, nullptr, "CANCEL" };
        case InviteState::ASKED:    return { "ACCEPT", "DECLINE", nullptr };
        case InviteState::CODE:     return { "MATCHES", "NO", nullptr };
        case InviteState::SENDING:  return { nullptr, nullptr, "DONE" };
        case InviteState::WAITING:  return { nullptr, nullptr, "CANCEL" };
        case InviteState::JOINED:   return { nullptr, nullptr, "OK" };
        case InviteState::DONE:     return { nullptr, nullptr, "BACK" };
        case InviteState::FAILED:
            if (s_showPhrase)          return { nullptr, nullptr, "BACK" };
            return (inv && Settings::phraseShown()) ? Page{ "SHOW PHRASE", "BACK", nullptr } : Page{ nullptr, nullptr, "BACK" };
        default:                    return { nullptr, nullptr, "BACK" };
    }
}

// The two of you on the grid with something between: the code in glow tubes, a
// letter crossing over, or a word. `y` is the first row under the text.
void scene(TFT_eSPI& t, uint32_t now, int y) {
    const InviteState s = st();
    const int w = t.width(), floor = MeshUi::bar(t, 0, 1).y - 5, room = floor - y;
    const bool code4 = s == InviteState::CODE;
    // Upright, the tubes go over their heads; otherwise between them.
    const bool over = code4 && w < 300;
    float k = std::min(room / (over ? 130.0f : 74.0f), w / 260.0f);
    if (k > 2.6f) k = 2.6f;
    const int side = (int)(30 * k) + 4, x0 = side * 2 + 4, x1 = w - x0, cx = w / 2;
    MeshUi::stand(t, s_demo ? nullptr : MeshUi::lookOf(MeshTalk::invitePeerMac()), side, floor, now, k);
    MeshUi::stand(t, nullptr, w - side, floor, now + 700, k);
    const int air = floor - (int)(46 * k);             // about where they are looking
    switch (s) {
        case InviteState::CODE: {
            char d[5];
            snprintf(d, sizeof d, "%04u", (unsigned)code() % 10000u);
            const float z = over ? std::min((w - 12) / 152.0f, room * 0.42f / 53) : std::min((x1 - x0) / 152.0f, room / 55.0f);
            tubeDigits(t, cx, over ? y + 4 : floor - (int)(53 * z) + (int)(room - 53 * z > 24 ? -8 : 0), z, d, now);
            break;
        }
        case InviteState::SENDING: case InviteState::WAITING: case InviteState::OFFERING: {
            // From whoever has it to whoever wants it.
            const bool left = s != InviteState::WAITING;
            const int span = x1 - x0 - 20, n = 6, at = (int)(now / 9 % (uint32_t)(span + 30)) - 10;
            for (int i = 0; i < n; i++) t.fillCircle(x0 + 10 + i * span / (n - 1), air, 2, MeshUi::face(150));
            const int px = left ? x1 - 14 - at : x0 + 4 + at, py = air - 12;
            if (at < 0 || at > span + 8) break;
            if (s == InviteState::OFFERING) { Theme::picture(t, Theme::BI_HOME, px - 3, py - 3, 2, Theme::VAPOR_YELLOW); break; }
            t.fillRoundRect(px, py, 30, 21, 2, Theme::VAPOR_YELLOW);             // the phrase, in an envelope
            for (int q = 0; q < 2; q++) { t.drawLine(px, py + 1 + q, px + 15, py + 12 + q, Theme::BG); t.drawLine(px + 15, py + 12 + q, px + 29, py + 1 + q, Theme::BG); }
            break;
        }
        case InviteState::JOINED: case InviteState::DONE: {
            const bool yes = s == InviteState::JOINED || MeshTalk::inviteConfirmed() || s_demo;
            if (!yes) break;
            const uint16_t ink[4] = { Theme::VAPOR_PINK, Theme::CYAN, Theme::VAPOR_YELLOW, Theme::GREEN };
            for (uint32_t i = 0; i < 34; i++) {                                  // confetti
                const int px = (int)(i * 97u % (uint32_t)w) + (int)((now / 90 + i) & 3), py = y + (int)((now / (14 + i % 7) + i * 53u) % (uint32_t)room);
                t.fillRect(px, py, 3, i & 1 ? 2 : 4, ink[i & 3]);
            }
            const char* big = s == InviteState::JOINED ? "YOU'RE IN" : "ADDED";
            const int bh = room > 60 ? 38 : 20;
            MeshUi::key(t, x0, air - bh / 2, x1 - x0, bh, big, true, Theme::GREEN, 3);
            break;
        }
        case InviteState::ASKED: case InviteState::FAILED:
            MeshUi::textOn(t);
            MeshUi::bubble(t, side * 2 - 2, air + 6, x1 - x0 + 4, s == InviteState::ASKED ? "JOIN MY SQUAD?" : "HELLO? ...HELLO?", false, Theme::VAPOR_PINK, 2);
            t.setTextFont(1);
            break;
        default: break;
    }
}
} // namespace

void uiInviteDemo(InviteState s, uint16_t c, const char* name, bool inv) {
    s_demo = true; s_demoState = s; s_demoCode = c; s_demoInviter = inv;
    snprintf(s_demoName, sizeof s_demoName, "%s", name ? name : "");
}

void uiInviteInit(TFT_eSPI& t) {
    s_demo = false;
    s_showPhrase = false;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

bool uiInviteShowingPhrase() { return s_showPhrase; }

void uiInviteTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    (void)eng;
    const int w = t.width(), top = MeshUi::headH(), cx = w / 2, tw = w - 16;
    const InviteState s = st();
    MeshUi::page(t, now, top);
    MeshUi::header(t, "ADD TO SQUAD", nullptr, Theme::BI_PLUS);
    char line[80] = "";
    const char* who = peer()[0] ? peer() : "SOMEONE";
    const char *a = line, *b = "";
    uint16_t ac = Theme::WHITE, bc = Theme::CYAN;
    const bool lost = s == InviteState::DONE && !MeshTalk::inviteConfirmed() && !s_demo;
    switch (s) {
        case InviteState::OFFERING:
            snprintf(line, sizeof line, "Asking %s's board.", who); b = "Keep the two close together."; break;
        case InviteState::ASKED:
            snprintf(line, sizeof line, "%s wants you in their squad.", who);
            b = "You'd get their phrase: messages, visits, updates. Only if you know who this is."; break;
        case InviteState::CODE:
            a = "Read these out. Do both boards match?"; b = Theme::compact() ? "If not, press NO." : "If not, press NO: somebody is in the middle."; bc = Theme::AMBER; break;
        case InviteState::SENDING:
            snprintf(line, sizeof line, "Sending the phrase to %s.", who); b = "Half a minute at most."; break;
        case InviteState::WAITING:
            snprintf(line, sizeof line, "%s's board is sending the phrase.", who); break;
        case InviteState::JOINED:
            snprintf(line, sizeof line, "You're in %s's squad.", who); b = "Messages and visits are on."; break;
        case InviteState::DONE:
            if (lost) { snprintf(line, sizeof line, "It went out to %s, but their board has not answered.", who); b = "Check their screen. If it did not take, read them the phrase."; }
            else      { snprintf(line, sizeof line, "%s is in your squad.", who); b = "Messages and visits are on."; }
            break;
        case InviteState::FAILED:
            if (s_showPhrase) { a = "Read this out. They type it under SQUACHMESH, PHRASE."; break; }
            a = "That didn't work."; ac = Theme::AMBER; b = MeshTalk::inviteWhy(); bc = Theme::WHITE; break;
        default: a = "Nothing going on."; break;
    }
    MeshUi::textOn(t);
    int y = MeshUi::words(t, cx, top + (Theme::compact() ? 3 : 7), tw, a, ac, 3);
    if (*b) y = MeshUi::words(t, cx, y + (Theme::compact() ? 0 : 2), tw, b, bc, 4);
    if (s == InviteState::FAILED && s_showPhrase) {
        // Five words, big enough to read across a table.
        char p[MeshMsg::PHRASE_TEXT_MAX];
        snprintf(p, sizeof p, "%s", MeshTalk::phrase());
        const int room = MeshUi::bar(t, 0, 1).y - 4 - y, h = std::min(room / 3 - 4, 44);
        int i = 0;
        for (char* q = strtok(p, " "); q && i < 5; q = strtok(nullptr, " "), i++) {
            const int kw = i == 4 ? w - 8 : (w - 12) / 2;
            MeshUi::key(t, i == 4 ? 4 : 4 + (i & 1) * (kw + 4), y + 6 + i / 2 * (h + 3), kw, h, q, false, Theme::VAPOR_YELLOW, 3);
        }
    } else if (s == InviteState::FAILED) {
        MeshUi::textOn(t);
        if (inviter()) y = MeshUi::words(t, cx, y + 2, tw, Settings::phraseShown() ? "The sure way: show them the phrase and let them type it."
                                                                                  : "Your phrase is hidden here. Move closer and try again.", Theme::CYAN, 3);
        scene(t, now, y + 4);
    } else scene(t, now, y + 4);
    t.setTextFont(1);

    const Page pg = page();
    if (pg.one)   MeshUi::button(t, MeshUi::bar(t, 0, 1), pg.one);
    if (pg.left)  MeshUi::button(t, MeshUi::bar(t, 0, 2), pg.left);
    if (pg.right) MeshUi::button(t, MeshUi::bar(t, 1, 2), pg.right);
}

InviteHit uiInviteHit(TFT_eSPI& t, int x, int y) {
    const Page pg = page();
    const bool one = pg.one && MeshUi::bar(t, 0, 1).has(x, y);
    const bool l   = pg.left && MeshUi::bar(t, 0, 2).has(x, y);
    const bool r   = pg.right && MeshUi::bar(t, 1, 2).has(x, y);
    switch (st()) {
        case InviteState::OFFERING: return one ? InviteHit::CANCEL : InviteHit::NONE;
        case InviteState::ASKED:    return l ? InviteHit::ACCEPT : (r ? InviteHit::DECLINE : InviteHit::NONE);
        case InviteState::CODE:     return l ? InviteHit::MATCH  : (r ? InviteHit::NOMATCH : InviteHit::NONE);
        case InviteState::SENDING:  return one ? InviteHit::BACK : InviteHit::NONE;
        case InviteState::WAITING:  return one ? InviteHit::CANCEL : InviteHit::NONE;
        case InviteState::JOINED:
        case InviteState::DONE:     return one ? InviteHit::BACK : InviteHit::NONE;
        case InviteState::FAILED:
            if (s_showPhrase || !inviter() || !Settings::phraseShown()) return one ? InviteHit::BACK : InviteHit::NONE;
            if (l) { s_showPhrase = true; return InviteHit::SHOW; }
            return r ? InviteHit::BACK : InviteHit::NONE;
        default:                    return one ? InviteHit::BACK : InviteHit::NONE;
    }
}
#endif // SQUACH_MESH
