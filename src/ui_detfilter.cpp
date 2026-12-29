// DSQWatch — per-type detection filter screen implementation
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "plain_words.h"
#include "ui_detfilter.h"
#include "ui_scroll.h"
#include "ui_ask.h"
#include "must_hear.h"
#include "theme.h"
#include "ui_cards.h"
#include "settings.h"
#include <Arduino.h>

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


void uiDetFilterInit(TFT_eSPI& t, bool keepScroll) {
    if (!keepScroll) g_scroll = 0;
    s_ask = DetectionType::COUNT;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiDetFilterScroll(int delta) {
    g_scroll += delta;
    if (g_scroll < 0) g_scroll = 0;
}

static void cardGet(uint8_t i, UiCard& c) {
    const DetectionType y = rowType(i);
    const bool rec = y == DETFILTER_RECORDERS;
    c.label = rec ? "RECORDER" : Plain::shortName(y);
    c.value = (rec ? Settings::recordersEnabled() : Settings::typeEnabled(y)) ? "ON" : "OFF";
}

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
    (void)eng;
    uint8_t on = 0;
    for (uint8_t i = 0; i < rowCount(); i++) { UiCard c; cardGet(i, c); on += c.value[1] == 'N'; }
    char sub[16];
    snprintf(sub, sizeof sub, t.width() < 300 ? "%u/%u" : "%u OF %u ON", (unsigned)on, (unsigned)rowCount());
    uiCardsPage(t, now, "WHAT TO DETECT", sub, Theme::BI_SCAN, Theme::AMBER, rowCount(), cardGet, g_scroll, true);
    if (uiDetFilterAsking()) {
        char title[36];
        snprintf(title, sizeof title, "TURN OFF %s?", Plain::shortName(s_ask));
        Ask::draw(t, { title, "You will get no alert and no LOG entry for these, however close they come.", "TURN OFF", "KEEP IT ON", true });
    }
}

DetectionType uiDetFilterHitTest(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    (void)t; (void)screenW; (void)screenH;
    const int i = uiCardsHit(x, y);
    return i < 0 ? DetectionType::COUNT : rowType((uint8_t)i);
}
