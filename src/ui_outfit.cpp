// SquachWatch-CYD — OUTFITS: him in his own scenery on one side, the whole
// rack beside him, and a tap on one puts it on. See include/ui_outfit.h.
#include "ui_outfit.h"
#include "mesh_ui.h"
#include "theme.h"
#include "squachy.h"
#include "detection.h"
#include "list_ui.h"      // ClipTo
#include "draw_band.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>

static uint8_t  s_page = 0;
// The rack holds still, so where the frame keeps what was drawn into it only
// one costume is drawn again each time: twelve of them every frame
// was 22 frames a second on a CYD. All of them for a moment after anything
// changes, and always on the 3.5", whose two half frames keep nothing.
static uint32_t s_allFrom = 0;
static uint8_t  s_next = 0;
static bool     s_toast = false;
static void redrawAll() { s_allFrom = millis(); }

namespace {
using MeshUi::Rect;

// Where everything is. The rack takes the biggest tiles that still make a
// page worth having; on the large panels that is all of them at once.
struct Rack {
    Rect stage;
    int  x, y, cols, rows, tw, th, gap, n, pages;
    Rect tile(int k) const {
        return { (int16_t)(x + k % cols * (tw + gap)), (int16_t)(y + k / cols * (th + gap)), (int16_t)tw, (int16_t)th };
    }
};
Rack rack(TFT_eSPI& t) {
    const int w = t.width(), h = t.height();
    const bool tiny = Theme::compact(), port = h > w;
    const int top = MeshUi::headH(), foot = MeshUi::bar(t, 0, 1).y - (tiny ? 2 : 5);
    Rack r;
    r.gap = tiny ? 2 : 3;
    r.n = Squachy::outfitCount();
    if (port) r.stage = { 0, (int16_t)top, (int16_t)w, (int16_t)((foot - top) * 38 / 100) };
    else      r.stage = { 0, (int16_t)top, (int16_t)(w * 33 / 100), (int16_t)(foot - top) };
    r.x = port ? 4 : r.stage.w + 4;
    r.y = port ? top + r.stage.h + 4 : top + (tiny ? 2 : 4);
    const int gw = w - 4 - r.x + r.gap, gh = foot - r.y + r.gap;
#if defined(CYD35)
    const int leastW = 70, leastH = 70;       // twelve to a page: see redrawAll()
#else
    const int leastW = tiny ? 36 : 48, leastH = tiny ? 44 : 48;
#endif
    r.cols = std::max(1, gw / (leastW + r.gap));
    r.rows = std::max(1, gh / (leastH + r.gap));
    while (r.cols > 1 && (r.cols - 1) * r.rows >= r.n) r.cols--;          // more room than costumes
    while (r.rows > 1 && r.cols * (r.rows - 1) >= r.n) r.rows--;
    r.tw = gw / r.cols - r.gap;
    r.th = gh / r.rows - r.gap;
    r.pages = (r.n + r.cols * r.rows - 1) / (r.cols * r.rows);
    if (s_page >= r.pages) s_page = 0;
    return r;
}

// BACK, a lucky dip, and the next page when there is one.
int buttons(const Rack& r) { return r.pages > 1 ? 3 : 2; }

void padlock(TFT_eSPI& t, int cx, int y, uint16_t c) {
    t.drawRoundRect(cx - 4, y, 9, 9, 4, c);
    t.drawRoundRect(cx - 3, y + 1, 7, 7, 3, c);
    t.fillRoundRect(cx - 6, y + 6, 13, 9, 2, c);
}

void drawTile(TFT_eSPI& t, const Rect& r, uint8_t i, bool on) {
    const bool own = Squachy::outfitOwned(i);
    if (own) t.fillRoundRect(r.x, r.y, r.w, r.h, 6, MeshUi::face(on ? 150 : 80));
    else     t.drawRoundRect(r.x, r.y, r.w, r.h, 6, MeshUi::face(110));
    const int cx = r.x + r.w / 2;
    if (own) {
        // Holding still: a rack of them all breathing at once is a crowd.
        Squachy::setOutfitPreview((int8_t)i);
        Squachy::setAuraPreview(0);
        MeshUi::stand(t, nullptr, cx, r.y + r.h - 3, 0, std::min(r.h / 80.0f, r.w / 52.0f));
        Squachy::setAuraPreview(-1);
        Squachy::setOutfitPreview(-1);
    } else {
        const uint32_t needs = Squachy::outfitNeeds(i);
        const uint16_t c = Theme::W95_FACE;
        char b[8];
        if (needs) snprintf(b, sizeof b, "%lu", (unsigned long)needs); else snprintf(b, sizeof b, "?");
        padlock(t, cx, r.y + r.h / 2 - 17, c);
        t.setTextFont(1);
        t.setTextSize(2);
        t.setTextColor(c);
        t.setCursor(cx - t.textWidth(b) / 2 + 1, r.y + r.h / 2 + 3);
        t.print(b);
        t.setTextSize(1);
    }
    if (on) {
        t.drawRoundRect(r.x, r.y, r.w, r.h, 6, Theme::CYAN);
        t.drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 5, Theme::CYAN);
    }
}
}  // namespace

void uiOutfitInit(TFT_eSPI& t) {
    const Rack r = rack(t);
    s_page = (uint8_t)(Squachy::outfitWorn() / (r.cols * r.rows));        // open on the one he has on
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    redrawAll();
}

void uiOutfitTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const Rack r = rack(t);
    const int w = t.width(), h = t.height();
    const Rect& s = r.stage;
    const bool tiny = Theme::compact();
    const uint8_t worn = Squachy::outfitWorn();
    const int foot = s.y + s.h;

    const int plate = tiny ? 14 : Theme::large() ? 32 : 24, base = foot - plate - (tiny ? 2 : 6);
    {
        // He stands in his own scenery, and none of it leaves the stage.
#if !defined(CYD35)
        ClipTo only(t, 0, s.y, s.w, s.h);
#endif
        Theme::setBackgroundFloor(foot);
        Theme::drawActiveBackground(t, now, 0, foot, eng, advance);
        Theme::clearBackgroundFloor();
        MeshUi::stand(t, nullptr, s.x + s.w / 2, base, now, std::min((base - s.y) / 80.0f, s.w / 54.0f));
        MeshUi::key(t, s.x + 3, foot - plate - 1, s.w - 6, plate, Squachy::outfitNameAt(worn), false, Theme::VAPOR_YELLOW, 2);
    }

    // The rack, on a dark page beside it.
    const int per = r.cols * r.rows;
#if defined(CYD35)
    const bool all = true;
    if (s.w < w) t.fillRect(s.w, 0, w - s.w, h, Theme::BG); else t.fillRect(0, foot, w, h - foot, Theme::BG);
#else
    const bool up = Theme::toastUp(now);
    if (up != s_toast) { s_toast = up; if (!up) redrawAll(); }
    const bool all = millis() - s_allFrom < 400u;      // the page sliding in takes 220
    if (all) { if (s.w < w) t.fillRect(s.w, 0, w - s.w, h, Theme::BG); else t.fillRect(0, foot, w, h - foot, Theme::BG); }
#endif
    for (int j = 0; j < (all ? per : 1); j++) {
        const int k = all ? j : (s_next + j) % per, i = s_page * per + k;
        const Rect q = r.tile(k);
        if (i >= r.n || !DrawBand::has(q.y, q.y + q.h)) continue;
#if !defined(CYD35)
        ClipTo only(t, q.x, q.y, q.w, q.h);        // tall hair in a tile of its own cannot flicker in the one above
        if (!all) t.fillRect(q.x, q.y, q.w, q.h, Theme::BG);
#endif
        drawTile(t, q, (uint8_t)i, i == worn);
    }
    s_next = (uint8_t)((s_next + 1) % per);
    if (s.w < w) t.fillRect(0, foot, s.w, h - foot, Theme::BG);

    char sub[24];
    snprintf(sub, sizeof sub, "%u OF %u YOURS", (unsigned)Squachy::unlockedOutfitCount(), (unsigned)r.n);
    MeshUi::header(t, "OUTFITS", sub, Theme::BI_SMILE);
    const int nb = buttons(r);
    MeshUi::button(t, MeshUi::bar(t, 0, nb), "< BACK");
    MeshUi::button(t, MeshUi::bar(t, 1, nb), "RANDOM");
    if (nb > 2) {
        snprintf(sub, sizeof sub, "MORE %u/%u", (unsigned)s_page + 1, (unsigned)r.pages);
        MeshUi::button(t, MeshUi::bar(t, 2, nb), sub);
    }
    Theme::drawToast(t, now);
}

int uiOutfitHit(TFT_eSPI& t, int x, int y) {
    const Rack r = rack(t);
    for (int i = 0; i < buttons(r); i++) if (MeshUi::bar(t, i, buttons(r)).has(x, y)) return OUTFIT_BACK + i;
    const int per = r.cols * r.rows;
    for (int k = 0; k < per && s_page * per + k < r.n; k++) if (r.tile(k).has(x, y)) return s_page * per + k;
    return -1;
}

bool uiOutfitTap(TFT_eSPI& t, int x, int y) {
    const int hit = uiOutfitHit(t, x, y);
    if (hit < 0) return false;
    redrawAll();
    if (hit == OUTFIT_BACK) return true;
    if (hit == OUTFIT_MORE) { s_page++; return false; }                   // rack() wraps it
    if (Squachy::jailed()) { Theme::showToast("SERVING TIME", "Stripes until you're out", Theme::AMBER); return false; }
    if (hit == OUTFIT_RANDOM) {
        const uint8_t was = Squachy::outfitWorn(), n = Squachy::outfitCount();
        uint8_t i = (uint8_t)random(n);
        while (!Squachy::outfitOwned(i) || i == was) i = (uint8_t)((i + 1) % n);     // three are always ours
        Squachy::wearOutfit(i);
        const Rack r = rack(t);
        s_page = (uint8_t)(i / (r.cols * r.rows));
        return false;
    }
    if (Squachy::outfitOwned((uint8_t)hit)) { Squachy::wearOutfit((uint8_t)hit); return false; }
    char say[32];
    const uint32_t needs = Squachy::outfitNeeds((uint8_t)hit);
    if (needs) snprintf(say, sizeof say, "Catch %lu things first", (unsigned long)needs);
    Theme::showToast(needs ? "LOCKED" : "A SECRET", needs ? say : "Go tap something odd", Theme::VAPOR_YELLOW);
    return false;
}
