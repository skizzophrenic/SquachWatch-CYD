// DSQWatch — STATUS LIGHT screen implementation. Its rows are
// greyed while the master switch is off.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_light.h"
#include "ui_scroll.h"
#include "theme.h"
#include "ui_cards.h"
#include "settings.h"
#include "ui_settings.h"
#include "status_light.h"
#include <Arduino.h>

static int g_scroll = 0;

static uint8_t rowCount() { return (uint8_t)LightRow::COUNT; }
static LightRow rowAt(uint8_t i) { return (LightRow)i; }


void uiLightInit(TFT_eSPI& t) {
    g_scroll = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiLightScroll(int delta) {
    g_scroll += delta;
    if (g_scroll < 0) g_scroll = 0;
}

static void rowContent(LightRow r, char* valBuf, size_t valBufN,
                       const char*& label, const char*& value, bool& dimmed) {
    // Everything under the master switch greys out while it is off, and stays
    // tappable: setting the light up before turning it on is a perfectly
    // reasonable order to work in.
    dimmed = !Settings::lightOn();
    value = nullptr;
    switch (r) {
        case LightRow::ENABLED:
            label = "LIGHT"; value = Settings::lightOn() ? "ON" : "OFF";
            dimmed = false;
            break;
        case LightRow::ALERTS:
            label = "ALERTS"; value = Settings::lightAlerts() ? "ON" : "OFF";
            break;
        case LightRow::BRIGHTNESS:
            label = "BRIGHTNESS";
            snprintf(valBuf, valBufN, "%u/7", (unsigned)Settings::lightBrightness());
            value = valBuf;
            break;
        case LightRow::TEST:
            label = "TEST"; value = "PLAY";
            break;
        default:
            label = "?";
            break;
    }
}

static void cardGet(uint8_t i, UiCard& c) {
    rowContent(rowAt(i), c.buf, sizeof c.buf, c.label, c.value, c.dim);
}

void uiLightTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    (void)eng;
    uiCardsPage(t, now, "STATUS LIGHT", StatusLight::available() ? nullptr : "NONE FOUND HERE", Theme::BI_BULB, Theme::CYAN, rowCount(), cardGet, g_scroll);
}

LightRow uiLightHitTest(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    (void)t; (void)screenW; (void)screenH;
    const int i = uiCardsHit(x, y);
    return i < 0 ? LightRow::NONE : rowAt((uint8_t)i);
}
