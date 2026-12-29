// DSQWatch — drawing a ListScroll: what LOG and SCAN share on screen.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include <stdio.h>
#include <string.h>
#include "list_scroll.h"
#include "theme.h"

// Nothing drawn while one of these is alive leaves the box, so a row can hang
// off either end of a list. setViewport() replaces, it does not nest, and the
// 3.5" CYD draws each screen in two halves through a shifted one (see
// Theme::drawClockBackdrop): so the shift is carried by hand. Add x and y to
// whatever is drawn inside.
struct ClipTo {
    TFT_eSPI& t; const int32_t x, y, w, h; const bool shifted;
    ClipTo(TFT_eSPI& tft, int cx, int cy, int cw, int ch)
        : t(tft), x(tft.getViewportX()), y(tft.getViewportY()), w(tft.getViewportWidth()), h(tft.getViewportHeight()), shifted(tft.getViewportDatum()) {
        t.setViewport(x + cx, y + cy, cw, ch, false);
    }
    ~ClipTo() { t.setViewport(x, y, w, h, shifted); }
    ClipTo(const ClipTo&) = delete;
};

// The scrollbar, when there is more than fits. Returns the middle of its
// handle, or -1 without one.
inline int listBar(TFT_eSPI& t, const ListScroll& l, int x, int y, int w, uint16_t groove, uint16_t handle) {
    const int32_t all = l.whole(), most = l.most();
    if (!most) return -1;
    int th = (int)(l.body * (int64_t)l.body / all);
    if (th < 18) th = 18;
    const int ty = y + (int)((int64_t)(l.body - th) * l.top / most);
    t.fillRect(x, y, w, l.body, groove);
    t.fillRect(x, ty, w, th, handle);
    return ty + th / 2;
}

// The page buttons of a bottom strip, added after the n already there: none
// when it all fits, "1/2 >" for two pages (round it goes), a "<" as well for
// more. `others` is how many the strip has besides. Boards without a touch
// screen have keys for this and get none.
inline uint8_t listPageButtons(ListScroll& l, int screenW, const char** label, uint8_t n, uint8_t others, char* text, size_t size, bool both = true) {
    int now, pages;
    l.pages(now, pages);
    if (pages < 2) return n;
    if (pages > 2 && both) { label[n++] = "<"; others++; }
    snprintf(text, size, "%d/%d >", now, pages);
    if ((int)strlen(text) * 6 > screenW / (others + 1) - 14) snprintf(text, size, "MORE >");
    label[n++] = text;
    return n;
}
