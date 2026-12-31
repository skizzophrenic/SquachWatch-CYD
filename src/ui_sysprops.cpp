// SquachWatch-CYD — the setup window. See include/ui_sysprops.h.
#include "ui_sysprops.h"
#include "theme.h"
#include "settings.h"
#include "ota_core.h"
#include "squachy.h"
#include "box_clip.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

namespace {

// The two colours an old Windows desktop needs that the board's palette has no
// name for: the title bar's navy and the teal behind everything. Fixed like the
// silver in theme.h, and for the same reason -- the point of a system window is
// that it was borrowed from somewhere else.
const uint16_t NAVY = 0x0010, DESK = 0x0410;

struct Box {
    int16_t x, y, w, h;
    // A fingertip is wider than a close box.
    bool has(int px, int py, int slop = 0) const {
        return px >= x - slop && px < x + w + slop && py >= y - slop && py < y + h + slop;
    }
};
Box box(int x, int y, int w, int h) { return { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h }; }

// Where everything goes. Worked out from the screen's size alone, so drawing
// and touch cannot disagree about where a button is.
struct Geom {
    Box  win, close, pic, later, now, text;     // pic is empty with the jokes switched off
    int  bar;                                   // the title bar's height
    bool wide, tight;                           // tight: no room to spare for the aside
};

Geom geom(TFT_eSPI& t) {
    Geom g;
    const int sw = t.width(), sh = t.height(), edge = Theme::compact() ? 2 : 4;
    const int w = std::min(sw - 2 * edge, 400), h = std::min(sh - 2 * edge, sw > sh ? 280 : 400);
    const int x = (sw - w) / 2, y = (sh - h) / 2;
    const int bh = Theme::compact() ? 20 : 36, gap = Theme::compact() ? 4 : 7;
    g.win = box(x, y, w, h);
    g.bar = Theme::compact() ? 16 : 18;
    g.close = box(x + w - 21, y + 4, 17, g.bar - 2);
    g.wide = w > h;
    g.tight = Theme::compact() || (!g.wide && h < 260);      // a watch is square, and short with it
    const int by = y + h - bh - gap, lw = std::max(64, w * 30 / 100);
    g.later = box(x + 8, by, lw, bh);
    g.now   = box(x + 16 + lw, by, w - lw - 24, bh);
    const int top = y + g.bar + 4, foot = by - gap - 1;
    g.pic = Settings::serious() ? box(x, top, 0, 0)
          : g.wide              ? box(x + 4, top, w * 32 / 100, foot - top - 2)
                                : box(x + 4, top, w - 8, h * (g.tight ? 34 : 38) / 100);
    const int tx = g.wide && g.pic.w ? g.pic.x + g.pic.w + 9 : x + 10;
    const int ty = (g.wide ? top : g.pic.y + g.pic.h) + (Theme::compact() ? 1 : 5);
    g.text = box(tx, ty, x + w - 8 - tx, foot - ty);
    return g;
}

// A raised Win95 surface.
void raised(TFT_eSPI& t, const Box& b) {
    t.fillRect(b.x + 2, b.y + 2, b.w - 4, b.h - 4, Theme::W95_FACE);
    t.drawFastHLine(b.x, b.y, b.w, Theme::W95_HILITE);
    t.drawFastVLine(b.x, b.y, b.h, Theme::W95_HILITE);
    t.drawFastHLine(b.x, b.y + b.h - 1, b.w, Theme::W95_DKSHADOW);
    t.drawFastVLine(b.x + b.w - 1, b.y, b.h, Theme::W95_DKSHADOW);
    t.drawFastHLine(b.x + 1, b.y + 1, b.w - 2, Theme::W95_LIGHT);
    t.drawFastVLine(b.x + 1, b.y + 1, b.h - 2, Theme::W95_LIGHT);
    t.drawFastHLine(b.x + 1, b.y + b.h - 2, b.w - 2, Theme::W95_SHADOW);
    t.drawFastVLine(b.x + b.w - 2, b.y + 1, b.h - 2, Theme::W95_SHADOW);
}

void text(TFT_eSPI& t, int x, int y, const char* s, uint16_t c = Theme::W95_DKSHADOW) {
    t.setTextColor(c);
    t.setCursor(x, y);
    t.print(s);
}

// The bubble face has no bold cut, so bold is the word drawn twice a pixel apart.
void bold(TFT_eSPI& t, int x, int y, const char* s, uint16_t c = Theme::W95_DKSHADOW) {
    text(t, x, y, s, c);
    text(t, x + 1, y, s, c);
}

void button(TFT_eSPI& t, const Box& b, const char* label) {
    Theme::drawWin95Button(t, b.x, b.y, b.w, b.h, "", false);
    bold(t, b.x + (b.w - (int)t.textWidth(label) - 1) / 2, b.y + (b.h - t.fontHeight()) / 2, label);
}

// 2.0.0 is called v2.0, by everybody.
const char* shortVersion(char* out, size_t n, const char* v) {
    snprintf(out, n, "v%s", *v == 'v' ? v + 1 : v);
    const size_t l = strlen(out);
    if (l > 5 && !strcmp(out + l - 2, ".0")) out[l - 2] = 0;
    return out;
}

// The picture every setup program had down its left side: a night sky with the
// name of the thing across the top, and him in front of it, dressed for the job.
void picture(TFT_eSPI& t, const Geom& g, uint32_t now) {
    const Box& p = g.pic;
    static const uint16_t SKY[6] = { 0x0008, 0x000B, 0x080F, 0x1012, 0x2816, 0x481A };
    for (int i = 0; i < 6; i++) t.fillRect(p.x, p.y + i * p.h / 6, p.w, (i + 1) * p.h / 6 - i * p.h / 6, SKY[i]);
    for (uint32_t i = 0; i < 16; i++) {
        const uint32_t k = i * 7919u + 13u;
        if (((now >> 8) + i * 5) % 11) t.drawPixel(p.x + k % p.w, p.y + (k / 7) % (p.h * 2 / 3), Theme::WHITE);
    }
    Theme::bubbleFontOff(t);
    t.setTextSize(1);
    if (OtaCore::releaseName()[0] && !Theme::compact()) {
        char r[2][48];
        const uint8_t n = Theme::wrapText(t, OtaCore::releaseName(), std::min(p.w - 8, 90), r, 2);
        for (uint8_t i = 0; i < n; i++)
            text(t, g.wide ? p.x + (p.w - (int)t.textWidth(r[i])) / 2 : p.x + 6, p.y + 6 + i * 10, r[i], Theme::WHITE);
    }
    const BoxClip::Keep whole = BoxClip::in(t, p.x, p.y, p.w, p.h);
    Squachy::setOutfitPreview((int8_t)Squachy::wizardOutfit());
    // His staff is out to the left, so he stands a little right of the middle.
    const float sc = std::min(p.w / 71.0f, p.h / 91.0f);
    Squachy::drawWaving(t, p.x + p.w / 2 + (int)(3 * sc), p.y + p.h - 4, now, sc);
    Squachy::setOutfitPreview(-1);
    BoxClip::out(t, whole);
    Theme::bubbleFontOn(t);
}

// Wrapped to the text column from row y. Nothing at all if it does not all
// fit: half a sentence is worse than none. Returns the row under it.
int para(TFT_eSPI& t, const Box& c, int y, const char* s, int indent = 0) {
    char r[4][48];
    const int lh = t.fontHeight() + 1;
    const uint8_t n = Theme::wrapText(t, s, c.w - indent, r, 4);
    if (y + n * lh > c.y + c.h + 1) return y;
    if (indent) t.fillRect(c.x + 1, y + 6, 4, 4, NAVY);
    for (uint8_t i = 0; i < n; i++, y += lh) text(t, c.x + indent, y, r[i]);
    return y;
}

}  // namespace

void uiSysPropsInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), DESK);
}

void uiSysPropsTick(TFT_eSPI& t, uint32_t now) {
    const Geom g = geom(t);
    const bool jokes = !Settings::serious();
    char v[16], s[72];

    t.fillRect(0, 0, t.width(), t.height(), DESK);
    raised(t, g.win);
    t.fillRect(g.win.x + 3, g.win.y + 3, g.win.w - 6, g.bar, NAVY);
    Theme::bubbleFontOff(t);                        // the box holds no word
    Theme::drawWin95Button(t, g.close.x, g.close.y, g.close.w, g.close.h, "", false);
    for (int i = 0; i < 2; i++) {
        t.drawLine(g.close.x + 5 + i, g.close.y + 4, g.close.x + 10 + i, g.close.y + 9, Theme::W95_DKSHADOW);
        t.drawLine(g.close.x + 10 + i, g.close.y + 4, g.close.x + 5 + i, g.close.y + 9, Theme::W95_DKSHADOW);
    }
    if (g.pic.w) picture(t, g, now);

    Theme::bubbleFontOn(t);
    t.setTextSize(1);
    t.setTextWrap(false);
    const int lh = t.fontHeight() + 1;
    bold(t, g.win.x + 8, g.win.y + 3 + (g.bar - t.fontHeight()) / 2, "SquachWatch Setup", Theme::WHITE);

    int y = g.text.y;
    shortVersion(v, sizeof v, OtaCore::availableVersion());
    if (!jokes) {
        snprintf(s, sizeof s, "%s is ready to install", v);
        bold(t, g.text.x, y, s, NAVY);
        y += lh + 4;
    } else if (g.wide && !g.tight) {
        snprintf(s, sizeof s, "Welcome to the %s", v);
        bold(t, g.text.x, y, s, NAVY);
        bold(t, g.text.x, y + lh, "Setup Wizard", NAVY);
        y = para(t, g.text, y + 2 * lh + 4, "(An actual wizard.)") + 5;
    } else {
        snprintf(s, sizeof s, g.wide ? "%s Setup Wizard" : "The %s Setup Wizard", v);
        bold(t, g.text.x, y, s, NAVY);
        y += lh + 2;
        if (!g.tight) y = para(t, g.text, y, "(An actual wizard.)") + 5;
    }

    // What is new, a line to a dot. A squad member's hello carries a number and
    // no notes, and so does a release from before the site sent them.
    const uint8_t n = OtaCore::newsCount();
    for (uint8_t i = 0; i < n; i++) y = para(t, g.text, y, OtaCore::newsAt(i), 11);
    if (!n) {
        if (OtaCore::availableFrom()[0]) {
            snprintf(s, sizeof s, "%s's board already has it.", OtaCore::availableFrom());
            y = para(t, g.text, y, s) + 3;
        }
        y = para(t, g.text, y, "What's new is on squachwatch.com.");
    }
    snprintf(s, sizeof s, "You have %s.", shortVersion(v, sizeof v, OtaCore::runningVersion()));
    para(t, g.text, y + 5, s);

    // The etched line over the buttons.
    const int ly = g.later.y - (Theme::compact() ? 3 : 5);
    t.drawFastHLine(g.win.x + 5, ly, g.win.w - 10, Theme::W95_SHADOW);
    t.drawFastHLine(g.win.x + 5, ly + 1, g.win.w - 10, Theme::W95_HILITE);
    button(t, g.later, "Later");
    t.drawRect(g.now.x - 1, g.now.y - 1, g.now.w + 2, g.now.h + 2, Theme::W95_DKSHADOW);   // the default button
    button(t, g.now, "Update now >");
    // Every other screen assumes the small face.
    Theme::bubbleFontOff(t);
}

uint8_t uiSysPropsStops(TFT_eSPI& t, int16_t* xs, int16_t* ys, uint8_t cap) {
    if (cap < 2) return 0;
    const Geom g = geom(t);
    xs[0] = g.now.x + g.now.w / 2;     ys[0] = g.now.y + g.now.h / 2;
    xs[1] = g.later.x + g.later.w / 2; ys[1] = g.later.y + g.later.h / 2;
    return 2;
}

SysPropsHit uiSysPropsTouch(TFT_eSPI& t, int x, int y) {
    const Geom g = geom(t);
    if (g.now.has(x, y, 3))   return SysPropsHit::UPDATE_NOW;
    if (g.later.has(x, y, 3)) return SysPropsHit::CLOSE;
    // Outside the window: the same as LATER. A window you cannot walk away
    // from traps a board whose touch is badly calibrated.
    return g.close.has(x, y, 8) || !g.win.has(x, y) ? SysPropsHit::CLOSE : SysPropsHit::NONE;
}
