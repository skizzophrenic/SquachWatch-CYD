// SquachWatch-CYD — the bingo card screen. See ui_bingo.h.
#include "plain_words.h"
#include "ui_bingo.h"
#include "bingo.h"
#include "theme.h"
#include "detection_info.h"
#include "clock.h"
#include "mesh_ui.h"
#include "ui_ask.h"
#include <Arduino.h>
#include <string.h>

namespace {

using MeshUi::Rect;
bool    s_stats    = false;
bool    s_confirm  = false;   // the "throw this card away?" panel is up
int8_t  s_openCell = -1;      // the square whose paragraph is up, or -1

// Square i of `cols` by `rows` of them between the title and the buttons.
Rect cellAt(int w, int h, int i, int cols, int rows, int foot = 0) {
    const bool low = h < 200;
    const int gap = low ? 2 : 4, top = MeshUi::headH() + (low ? 2 : 5);
    const int cw = (w - 8 + gap) / cols, ch = (MeshUi::bar(w, h, 0, 1).y - (low ? 1 : 5) - foot - top + gap) / rows;
    return { (int16_t)((w - cols * cw + gap) / 2 + i % cols * cw), (int16_t)(top + i / cols * ch), (int16_t)(cw - gap), (int16_t)(ch - gap) };
}

// The counters' short names, not detectionTypeName()'s: "SAMSUNG_TAG" and
// "EVIL TWIN" do not fit a quarter of a 240px screen, and the squares are
// the same four-letter shorthand the main screen's counters use.
const char* shortName(DetectionType t) {
    switch (t) {
        case DetectionType::FLOCK:       return "FLOCK";
        case DetectionType::AXON:        return "AXON";
        case DetectionType::META:        return "GLASS";
        case DetectionType::SKIMMER:     return "SKIM";
        case DetectionType::RAVEN:       return "RAV";
        case DetectionType::AIRTAG:      return "TRACKER";
        case DetectionType::DRONE:       return "DRONE";
        case DetectionType::ALPR:        return "ALPR";
        case DetectionType::CAMERA:      return "CAM";
        case DetectionType::SAMSUNG_TAG: return "STAG";
        case DetectionType::GOOGLE_TAG:  return "GTAG";
        case DetectionType::TILE:        return "TILE";
        case DetectionType::RING:        return "RING";
        case DetectionType::DEAUTH:      return "DEAUTH";
        case DetectionType::EVILTWIN:    return "TWIN";
        case DetectionType::IBEACON:     return "BEACON";
        case DetectionType::HACKER:      return "HACK";
        case DetectionType::LORAWAN:     return "LWAN";
        case DetectionType::LISTENER:    return "MIC";
        default:                         return "?";
    }
}

const char* dayName(uint8_t d) {
    static const char* const NAMES[8] = { "", "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    return d < 8 ? NAMES[d] : "";
}

void drawCard(TFT_eSPI& t, int w, int h) {
    for (uint8_t i = 0; i < Bingo::CELLS; i++) {
        const Rect r = cellAt(w, h, i, 4, 4);
        // Not caught yet, it stands behind a blind rather than not at all: the
        // card is a list of things to go and find, and says what they look like.
        const bool got = Bingo::marked(i), line = got && Bingo::inCalledLine(i);
        MeshUi::device(t, r, Bingo::typeAt(i), r.w >= 72 ? Plain::shortName(Bingo::typeAt(i)) : shortName(Bingo::typeAt(i)), line ? Theme::AMBER : Theme::GREEN, got, line);
        if (!got || r.h < 30) continue;
        const char* d = dayName(Bingo::markDay(i));
        t.setTextColor(Theme::W95_LIGHT);
        t.setCursor(r.x + r.w - t.textWidth(d) - 4, r.y + 4);
        t.print(d);
    }
}

void drawStats(TFT_eSPI& t, int w, int h) {
    MeshUi::textOn(t);
    const bool slim = w < 200;
    const int fh = t.fontHeight(), cols = w > h ? 3 : 2, foot = h < 200 ? 12 : fh + 10;
    const struct { const char* k; const char* f; unsigned v; } R[6] = {
        { slim ? "FILLED" : "CARDS FILLED", "%u", (unsigned)Bingo::cardsFilled() }, { "BEST CARD", "%u/16", (unsigned)Bingo::bestFilled() },
        { "THIS CARD", "%u/16", (unsigned)Bingo::markedCount() }, { slim ? "LINES" : "LINES CALLED", "%u", (unsigned)Bingo::linesEver() },
        { "STREAK", "%u weeks", (unsigned)Bingo::streak() }, { slim ? "LONGEST" : "BEST STREAK", "%u weeks", (unsigned)Bingo::bestStreak() } };
    for (uint8_t i = 0; i < 6; i++) {
        char v[16];
        snprintf(v, sizeof v, R[i].f, R[i].v);
        if (R[i].v == 1 && !strcmp(v, "1 weeks")) v[6] = 0;
        MeshUi::tile(t, cellAt(w, h, i, cols, 6 / cols, foot), v, R[i].k, i & 1 ? Theme::CYAN : Theme::VAPOR_YELLOW);
    }
    MeshUi::textOn(t, h < 200 ? 9 : 99);
    MeshUi::words(t, w / 2, MeshUi::bar(t, 0, 1).y - foot + (h < 200 ? 1 : 2), w - 12,
                  Bingo::weekNumber() ? slim ? "New one weekly." : "A fresh card every week." : slim ? "No clock yet." : "No clock yet: this card stands.", Theme::W95_LIGHT, 1);
    t.setTextFont(1);
}

}  // namespace

void uiBingoInit(TFT_eSPI& t) {
    s_stats    = false;
    s_confirm  = false;
    s_openCell = -1;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiBingoTick(TFT_eSPI& t, uint32_t now, const DetectionEngine&, bool) {
    const int w = t.width(), h = t.height();
    char sub[24];
    const uint8_t lines = Bingo::linesCalled();
    snprintf(sub, sizeof sub, "%u OF 16, %u LINE%s", (unsigned)Bingo::markedCount(), (unsigned)lines, lines == 1 ? "" : "S");
    MeshUi::page(t, now, MeshUi::headH());
    MeshUi::header(t, "BINGO", s_stats ? "SO FAR" : sub, Theme::BI_STAR);
    if (s_stats) drawStats(t, w, h);
    else         drawCard(t, w, h);
    MeshUi::button(t, MeshUi::bar(t, 0, 3), "< BACK");
    MeshUi::button(t, MeshUi::bar(t, 1, 3), s_stats ? "CARD" : "STATS");
    MeshUi::button(t, MeshUi::bar(t, 2, 3), "NEW");

    // Over everything else, and last. A week's marks are the whole game and NEW
    // is easy to brush, so it asks first; anywhere but the red button keeps them.
    if (s_confirm) {
        char body[112];
        snprintf(body, sizeof body, "+Lose the %u marked on this card, and the streak.\n-Touch the lines you already called.", (unsigned)Bingo::markedCount());
        Ask::draw(t, { "DEAL A NEW CARD?", body, "NEW CARD", "KEEP IT", true });
    }
    else if (s_openCell >= 0) {
        const DetectionType type = Bingo::typeAt((uint8_t)s_openCell);
        Theme::drawInfoPanel(t, w, h, now, Plain::shortName(type), DetectionInfo::explain(type));
    }
}

BingoTap uiBingoHitTest(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    if (s_confirm) {
        const Ask::Tap a = Ask::hit(x, y);
        if (a == Ask::Tap::NONE) return BingoTap::NONE;
        s_confirm = false;
        if (a == Ask::Tap::YES) Bingo::newCard();
        return BingoTap::HANDLED;
    }
    if (s_openCell >= 0) {
        // Anywhere outside it closes it, the same as every other panel.
        s_openCell = -1;
        (void)Theme::infoPanelHitDismiss(x, y, screenW, screenH);
        return BingoTap::HANDLED;
    }

    if (MeshUi::bar(t, 0, 3).has(x, y)) return BingoTap::BACK;
    if (MeshUi::bar(t, 1, 3).has(x, y)) { s_stats = !s_stats; return BingoTap::HANDLED; }
    if (MeshUi::bar(t, 2, 3).has(x, y)) { s_confirm = true; return BingoTap::HANDLED; }
    for (uint8_t i = 0; i < Bingo::CELLS && !s_stats; i++)
        if (cellAt(screenW, screenH, i, 4, 4).has(x, y)) { s_openCell = (int8_t)i; return BingoTap::HANDLED; }
    return BingoTap::NONE;
}

uint8_t uiBingoStopRects(TFT_eSPI& t, int16_t* rx, int16_t* ry, int16_t* rw, int16_t* rh, uint8_t cap) {
    uint8_t n = 0;
    auto add = [&](const Rect& r) { if (n < cap) { rx[n] = r.x; ry[n] = r.y; rw[n] = r.w; rh[n] = r.h; n++; } };
    if (s_confirm) {
        for (int yes = 0; yes < 2; yes++) { Rect r; Ask::button(yes, r.x, r.y, r.w, r.h); add(r); }   // KEEP first: the safe one
        return n;
    }
    if (s_openCell >= 0) return 0;                               // a card: any press closes it
    for (uint8_t i = 0; i < Bingo::CELLS && !s_stats; i++) add(cellAt(t.width(), t.height(), i, 4, 4));
    for (uint8_t b = 0; b < 3; b++) add(MeshUi::bar(t, b, 3));
    return n;
}

// BACK's rectangle: its button, or KEEP on the new-card question, or the
// whole screen while a square's card is open (any press closes it).
bool uiBingoBackRect(TFT_eSPI& t, int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    if (s_confirm) { Ask::button(false, x, y, w, h); return true; }
    if (s_openCell >= 0) { x = 0; y = 0; w = t.width(); h = t.height(); return true; }
    const Rect r = MeshUi::bar(t, 0, 3);
    x = r.x; y = r.y; w = r.w; h = r.h; return true;
}
