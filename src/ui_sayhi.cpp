// SquachWatch-CYD — the SAY HI page. See include/ui_sayhi.h.
#include "ui_sayhi.h"
#include "theme.h"
#include "mesh_ui.h"
#include "ui_ask.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {
bool     s_pick = true;          // choosing; otherwise sending, or what came of it
uint16_t s_face = 0;             // the face it is making, and when that last changed
uint32_t s_faceAt = 0;

struct Rect { int x, y, w, h; };
bool inside(const Rect& r, int x, int y, int m) { return x >= r.x - m && x < r.x + r.w + m && y >= r.y - m && y < r.y + r.h + m; }

// The lines two across, TYPE YOUR OWN under them the whole way; one across on
// a panel held upright. As tall as there is room for, which is what a poor
// touch panel wants.
int noteH(int h) { return h < 150 ? 3 : Theme::large() ? 26 : 18; }
Rect cell(int i, int w, int h) {
    const bool two = w > h || (w >= 230 && h <= 250);
    const int gap = h < 150 ? 3 : 5, rows = two ? SayHi::LINES / 2 + 1 : SayHi::LINES + 1;
    const int y0 = MeshUi::headH() + noteH(h), y1 = Theme::computeStrip(w, h, 1).y - gap;
    int ch = (y1 - y0 - (rows - 1) * gap) / rows;
    if (ch > 64) ch = 64;
    const int cw = two ? (w - 3 * gap) / 2 : w - 2 * gap;
    if (i >= SayHi::LINES) return { gap, y0 + (rows - 1) * (ch + gap), w - 2 * gap, ch };
    const int r = two ? i / 2 : i, c = two ? i % 2 : 0;
    return { gap + c * (cw + gap), y0 + r * (ch + gap), cw, ch };
}

// The biggest plain size that gets `s` into a box, broken at its spaces.
int fitSize(TFT_eSPI& t, const char* s, int w, int h, int most) {
    t.setTextFont(1);
    for (int k = most; k > 1; k--) {
        int longest = 0, run = 0;
        for (const char* p = s; ; p++) {
            if (*p && *p != ' ') { run++; continue; }
            if (run > longest) longest = run;
            run = 0;
            if (!*p) break;
        }
        t.setTextSize(k);
        if (longest * 6 * k <= w && Ask::words(t, s, 0, 0, w, 9 * k, 9, false) * 9 * k <= h) return k;
    }
    t.setTextSize(1);
    return 1;
}
void centred(TFT_eSPI& t, const Rect& r, int y, const char* s, uint16_t col) {
    t.setTextColor(col);
    t.setCursor(r.x + (r.w - t.textWidth(s)) / 2, y);
    t.print(s);
}
// A box with its name at the top and a line at the foot, both in the size the
// other pages use for words.
void frame(TFT_eSPI& t, const Rect& r, const char* head, uint16_t col, const char* foot, uint16_t footCol) {
    t.fillRoundRect(r.x, r.y, r.w, r.h, 6, MeshUi::face());
    t.drawRoundRect(r.x, r.y, r.w, r.h, 6, col);
    Theme::bodyFontOn(t);
    centred(t, r, r.y + 5, head, col);
    centred(t, r, r.y + r.h - t.fontHeight() - 4, foot, footCol);
    Theme::bodyFontOff(t);
}
}

void uiSayHiOpen() { s_pick = true; s_face = 0; s_faceAt = 0; }

void uiSayHiTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height();
    const bool on = SayHi::sending(now);
    if (on) s_pick = false;
    char b[48];
    MeshUi::page(t, now, MeshUi::headH());
    snprintf(b, sizeof b, "TO %s", SayHi::who());
    MeshUi::header(t, "SAY HI", b, Theme::BI_SMILE);
    t.setTextWrap(false);

    if (s_pick) {
        if (noteH(h) > 8) {
            Theme::bodyFontOn(t);
            const char* say = "It shows on its screen. Sends for a minute.";
            if (t.textWidth(say) > w - 8) say = "Shows on its screen for a while.";
            t.setTextColor(Theme::WHITE);
            t.setCursor((w - t.textWidth(say)) / 2, MeshUi::headH() + (noteH(h) - t.fontHeight()) / 2);
            t.print(say);
            Theme::bodyFontOff(t);
        }
        for (int i = 0; i <= SayHi::LINES; i++) {
            const Rect r = cell(i, w, h);
            // Padded to one length: a button takes the biggest lettering its
            // words fit, and side by side they came out three different sizes.
            const char* s = i < SayHi::LINES ? SayHi::line((uint8_t)i) : "TYPE YOUR OWN";
            const int pad = i < SayHi::LINES ? 18 - (int)strlen(s) : 0;   // a space is about half a letter wide
            snprintf(b, sizeof b, "%*s%s%*s", pad, "", s, pad, "");
            Theme::drawPageButton(t, r.x, r.y, r.w, r.h, b);
        }
        static const char* const L[1] = { "BACK" };
        Theme::drawStrip(t, L, 1);
        return;
    }

    const uint16_t f = SayHi::theirFace();
    if (f != s_face) { if (s_face) s_faceAt = now | 1u; s_face = f; }

    const bool side = w > h, small = h < 150;
    const int y0 = MeshUi::headH() + 4, y1 = Theme::computeStrip(w, h, 2).y - 4;
    const int bw = side ? (w - 12) / 2 : w - 8, bh = side ? y1 - y0 : (y1 - y0 - 4) / 2;
    const Rect a = { 4, y0, bw, bh }, c = { side ? w - 4 - bw : 4, side ? y0 : y1 - bh, bw, bh };
    Theme::bodyFontOn(t);
    const int fh = t.fontHeight(), head = fh + 8, foot = small ? fh + 5 : fh + 16;

    // what is being said, and how much longer
    {
        const int left = SayHi::secondsLeft(now);
        if (on) snprintf(b, sizeof b, "%d SECONDS LEFT", left);
        else    snprintf(b, sizeof b, "%s", SayHi::sentCount() ? "LOOK AT ITS SCREEN" : "NOTHING WENT OUT");
        frame(t, a, on ? "SENDING" : "SENT", on ? Theme::CYAN : Theme::GREEN, b, on ? Theme::WHITE : Theme::GREEN);
        const int room = a.h - head - foot, k = fitSize(t, SayHi::text(), a.w - 12, room, Theme::large() ? 6 : 4), lh = 9 * k;
        const int n = Ask::words(t, SayHi::text(), 0, 0, a.w - 12, lh, 9, false);
        t.setTextColor(Theme::WHITE);
        Ask::words(t, SayHi::text(), a.x + 7, a.y + head + (room - n * lh) / 2, a.w - 12, lh, 9, true);
        if (on && !small) {
            const int fy = a.y + a.h - foot;
            t.fillRect(a.x + 7, fy, a.w - 14, 5, Theme::blend(Theme::BG, Theme::WHITE, 40));
            t.fillRect(a.x + 7, fy, (int)((int32_t)(a.w - 14) * left * 1000 / (int32_t)SayHi::SEND_MS), 5, Theme::CYAN);
        }
    }
    // ...and the face it is making, from what it says about itself
    const uint32_t at = SayHi::heardAt(), ago = at ? (now - at) / 1000u : 0;
    const bool fresh = s_faceAt && now - s_faceAt < 4000;
    if (!at)            b[0] = '\0';
    else if (ago < 3)   snprintf(b, sizeof b, "HEARD JUST NOW");
    else if (ago < 100) snprintf(b, sizeof b, "HEARD %u s AGO", (unsigned)ago);
    else                snprintf(b, sizeof b, "HEARD A WHILE AGO");
    frame(t, c, fresh ? "NEW FACE" : "ITS FACE", fresh ? Theme::GREEN : Theme::VAPOR_PINK, b, Theme::blend(Theme::BG, Theme::WHITE, 170));
    const int room = c.h - head - foot;
    if (at && f) {
        const SayHi::Face F = SayHi::face(f);
        int k = (c.w - 10) / 36;
        if (k > 8) k = 8;
        while (k > 1 && 8 * k + 6 + fh > room) k--;
        const int fy = c.y + head + (room - 8 * k - 6 - fh) / 2;
        t.setTextFont(1); t.setTextSize(k);
        centred(t, c, fy, F.art, Theme::WHITE);
        Theme::bodyFontOn(t);
        centred(t, c, fy + 8 * k + 6, F.word, Theme::VAPOR_PINK);
    } else {
        const char* wait = "Waiting to hear it again";
        Theme::bodyFontOn(t);
        const int n = Ask::words(t, wait, 0, 0, c.w - 14, fh + 3, 4, false);
        t.setTextColor(Theme::WHITE);
        Ask::words(t, wait, c.x + 7, c.y + head + (room - n * (fh + 3)) / 2, c.w - 14, fh + 3, 4, true);
    }
    Theme::bodyFontOff(t);

    static const char* const GO[2] = { "BACK", "STOP" };
    static const char* const DONE[2] = { "BACK", "SAY MORE" };
    Theme::drawStrip(t, on ? GO : DONE, 2);
}

SayHiHit uiSayHiHit(int x, int y, int w, int h) {
    const int s = Theme::hitStrip(x, y, w, h, s_pick ? 1 : 2);
    if (s == 0) return SayHiHit::BACK;
    if (s == 1) return SayHi::sending(millis()) ? SayHiHit::STOP : SayHiHit::MORE;
    if (s_pick) for (int i = 0; i <= SayHi::LINES; i++)
        if (inside(cell(i, w, h), x, y, 1)) return i < SayHi::LINES ? (SayHiHit)((int)SayHiHit::LINE + i) : SayHiHit::TYPE;
    return SayHiHit::NONE;
}
void uiSayHiTook(SayHiHit hit) {
    if (hit == SayHiHit::STOP) SayHi::stop();
    if (hit == SayHiHit::MORE) s_pick = true;
}
