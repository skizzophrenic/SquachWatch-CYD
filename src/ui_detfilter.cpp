// SquachWatch-CYD — per-type detection filter screen implementation
#include "plain_words.h"
#include "extra_backgrounds.h"   // WATERFALL, SERVER ROOM, ARCADE, PIPES
#include "ui_detfilter.h"
#include "ui_scroll.h"
#include "ui_ask.h"
#include "must_hear.h"
#include "theme.h"
#include "ui_cards.h"
#include "settings.h"
#include <Arduino.h>

static const int TOP_MARGIN = 16;
static int g_scroll = 0;
static DetectionType s_ask = DetectionType::COUNT;   // the kind being asked about, COUNT for none

// Real types only (1..COUNT-1) -- UNKNOWN is the "matched something but
// not a specific brand" fallback, not a type someone would toggle off.
// Plus one: voice recorders, a LISTENER with its own switch, sit right under
// LISTENER (DETFILTER_RECORDERS).
static uint8_t rowCount() { return CATALOGUE_N + 1; }   // MY ALERTS is switched by its own list
static DetectionType rowType(uint8_t i) {
    uint8_t k = 0;
    for (uint8_t j = 0; j < CATALOGUE_N; j++) {
        if (k++ == i) return catalogueAt(j);
        if (catalogueAt(j) == DetectionType::LISTENER && k++ == i) return DETFILTER_RECORDERS;
    }
    return DETFILTER_RECORDERS;   // LISTENER missing from the catalogue: last
}

#if !SQW_GRID
// Same fixed-height-at-size-2 approach Settings uses -- needs a live
// TFT_eSPI& since it depends on actual font metrics, shared by drawing
// and hit-testing so they can't drift apart.
static void computeGeom(TFT_eSPI& t, int screenH, int& top, int& bodyBottom, int& rowH) {
    top = TOP_MARGIN + Theme::listHeadingH();
    bodyBottom = screenH - Theme::pinnedBackH(t.width()) - 2;
    t.setTextSize(Theme::uiMenuTextSize(t));
    // Two pixels taller than the text strictly needs on each side: a 24 px
    // row was a near miss for a thumb, 26 is not, and seven of them still
    // fit above the BACK strip in landscape.
    rowH = t.fontHeight() + Theme::listRowPad();
    // Room for a picture of the thing. Not on the compact panels, which show
    // four rows as it is.
    if (!Theme::compact()) rowH += Theme::large() ? 6 : 5;
}
#endif

void uiDetFilterInit(TFT_eSPI& t, bool keepScroll) {
    if (!keepScroll) g_scroll = 0;
    s_ask = DetectionType::COUNT;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiDetFilterScroll(int delta) {
    g_scroll += delta;
    if (g_scroll < 0) g_scroll = 0;
}

#if SQW_GRID
static void cardGet(uint8_t i, UiCard& c) {
    const DetectionType y = rowType(i);
    const bool rec = y == DETFILTER_RECORDERS;
    c.label = rec ? "RECORDER" : Plain::shortName(y);
    c.value = (rec ? Settings::recordersEnabled() : Settings::typeEnabled(y)) ? "ON" : "OFF";
    c.pic = rec ? DetectionType::LISTENER : y;
}
#else
static void drawRow(TFT_eSPI& t, int w, int y, int hgt, DetectionType type) {
    const bool rec = (type == DETFILTER_RECORDERS);
    bool on = rec ? Settings::recordersEnabled() : Settings::typeEnabled(type);
    Theme::drawListRowPanel(t, w, y, hgt);
    // A picture, the name in full where it fits, and which way it is set. An
    // OFF row goes dim, so the list reads at a glance.
    const int s = Theme::compact() ? 6 : Theme::large() ? 12 : 9, ix = 8 + s * 3 / 2, cy = y + (hgt - 1) / 2;
    const DetectionType pic = rec ? DetectionType::LISTENER : type;
    Theme::drawTypeIcon(t, pic, ix, cy, s);
    const char* value = on ? "ON" : "OFF";
    const char* name = rec ? "VOICE RECORDER" : Plain::name(type);
    const int x = ix + s * 3 / 2 + 5;
    Theme::menuFontOn(t, false);   // FONTS > MENUS
    int room = w - 18 - t.textWidth("OFF") - 6 - x;
    if (t.textWidth(name) > room) name = rec ? "RECORDER" : Plain::shortName(type);
    while (t.textWidth(name) > (room = w - 18 - t.textWidth("OFF") - 6 - x) && Theme::menuFontSmaller(t)) {}
    t.setTextColor(on ? Theme::AMBER : Theme::blend(Theme::BG, Theme::AMBER, 130), Theme::BG);
    t.setCursor(x, y + (hgt - t.fontHeight()) / 2);
    t.print(name);
    t.setTextColor(on ? Theme::GREEN : Theme::RED, Theme::BG);
    t.setCursor(w - 18 - t.textWidth(value), y + (hgt - t.fontHeight()) / 2);
    t.print(value);
    t.setTextFont(1);
}
#endif

void uiDetFilterTap(DetectionType t) {
    if (t == DetectionType::COUNT) return;
    if (t == DETFILTER_RECORDERS) { Settings::toggleRecorders(); return; }
    if (Settings::typeEnabled(t) && MustHear::rank(t, Confidence::HIGH_CONF)) s_ask = t;
    else Settings::toggleType(t);
}
bool uiDetFilterAsking() { return s_ask != DetectionType::COUNT; }
void uiDetFilterAnswer(bool turnOff) {
    if (turnOff && uiDetFilterAsking() && Settings::typeEnabled(s_ask)) Settings::toggleType(s_ask);
    s_ask = DetectionType::COUNT;
}

void uiDetFilterTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
#if SQW_GRID
    (void)eng;
    uint8_t on = 0;
    for (uint8_t i = 0; i < rowCount(); i++) { UiCard c; cardGet(i, c); on += c.value[1] == 'N'; }
    char sub[16];
    snprintf(sub, sizeof sub, t.width() < 300 ? "%u/%u" : "%u OF %u ON", (unsigned)on, (unsigned)rowCount());
    uiCardsPage(t, now, "WHAT TO DETECT", sub, Theme::BI_SCAN, Theme::AMBER, rowCount(), cardGet, g_scroll, true);
#else
    int w = t.width(), h = t.height();

    int top, bodyBottom, rowH;
    computeGeom(t, h, top, bodyBottom, rowH);

    // Same dimmed-background-behind-the-list treatment Settings uses,
    // for the same reason: a plain fill would just be a flat rectangle,
    // this way the screen still feels alive underneath the rows. No
    // spectrum background here -- it wants a live DetectionEngine& this
    // screen doesn't have and isn't worth threading through just for a
    // toggle list's backdrop.
    Theme::Palette saved = Theme::dimPaletteForOverlay(179);
        // The background starts at the TOP OF THE SCREEN, not at the body's own
    // top. Those first sixteen rows used to be the title bar's; nothing owns
    // them now except the two corner buttons, which draw their own opaque
    // boxes over whatever is behind them. Leaving the animation to start
    // below them left a flat dead strip across the top of this screen --
    // the same relic CLEAR had, and the same fix.
    //
    // Only the BACKGROUND moves. Everything else on this screen still
    // begins where it did, so no content shifts.
    const int bgTop = 0;
if (!Theme::stillBackdrop(t)) switch (Settings::background()) {
        case Settings::Background::STARFIELD: Theme::drawStarfield(t, now, bgTop, bodyBottom); break;
        case Settings::Background::TOASTERS:   Theme::drawFlyingToasters(t, now, bgTop, bodyBottom); break;
        case Settings::Background::AQUARIUM:   Theme::drawAquarium(t, now, bgTop, bodyBottom); break;
        case Settings::Background::TERMINAL:   Theme::drawTerminalLog(t, now, bgTop, bodyBottom); break;
        case Settings::Background::FIREFLIES:  Theme::drawFireflies(t, now, bgTop, bodyBottom); break;
        case Settings::Background::FIRE:       Theme::drawFire(t, now, bgTop, bodyBottom); break;
        case Settings::Background::SNOWFALL:   Theme::drawSnowfall(t, now, bgTop, bodyBottom); break;
        case Settings::Background::SPECTRUM:   Theme::drawGibson(t, now, bgTop, bodyBottom, eng); break;
        case Settings::Background::SYNTHWAVE: Theme::drawSynthwave(t, now, bgTop, bodyBottom); break;
        case Settings::Background::ALLEY:     Theme::drawAlley(t, now, bgTop, bodyBottom); break;
        // Fills rather than skips -- see the note in drawActiveBackground.
        case Settings::Background::BLACK:      t.fillRect(0, bgTop, t.width(), bodyBottom - bgTop, Theme::BG); break;
        default:                               if (!Theme::drawExtraBackground(t, Settings::background(), now, bgTop, bodyBottom)) Theme::drawDigitalRain(t, now, bgTop, bodyBottom, true); break;
    }
    Theme::restorePalette(saved);

    Theme::drawTitleBar(t, ">> WHAT TO DETECT <<");
    Theme::titleStrip(t, "WHAT TO DETECT");
    if (w >= 300) {   // what OFF costs, where the page has room to say it
        const char* s = "OFF = NEVER SEEN OR SAVED";
        t.setTextFont(1); t.setTextSize(1);
        t.setTextColor(Theme::WHITE, Theme::BG);
        t.setCursor(w - 12 - t.textWidth(s), top - 9); t.print(s);
    }

    uint8_t n = rowCount();
    uiClampScroll(g_scroll, n, bodyBottom - top, rowH);
    int y = top;
    int idx = g_scroll;
    int visibleCount = 0;
    while (idx < n) {
        if (y + rowH > bodyBottom) break;
        drawRow(t, w, y, rowH, rowType((uint8_t)idx));
        y += rowH;
        idx++;
        visibleCount++;
    }

    Theme::drawScrollbar(t, w - 4, top, bodyBottom - top, n, visibleCount, g_scroll);
    Theme::drawPinnedBack(t);
#endif
    if (uiDetFilterAsking()) {
        char title[36];
        snprintf(title, sizeof title, "TURN OFF %s?", Plain::shortName(s_ask));
        Ask::draw(t, { title, "You will get no alert and no LOG entry for these, however close they come.", "TURN OFF", "KEEP IT ON", true });
    }
}

DetectionType uiDetFilterHitTest(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
#if SQW_GRID
    (void)t; (void)screenW; (void)screenH;
    const int i = uiCardsHit(x, y);
    return i < 0 ? DetectionType::COUNT : rowType((uint8_t)i);
#else
    (void)x;
    int top, bodyBottom, rowH;
    computeGeom(t, screenH, top, bodyBottom, rowH);
    (void)screenW;

    uint8_t n = rowCount();
    uiClampScroll(g_scroll, n, bodyBottom - top, rowH);
    int cy = top;
    int idx = g_scroll;
    while (idx < n) {
        if (cy + rowH > bodyBottom) break;
        if (y >= cy && y < cy + rowH) return rowType((uint8_t)idx);
        cy += rowH;
        idx++;
    }
    return DetectionType::COUNT;
#endif
}
