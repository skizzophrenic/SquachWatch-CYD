// DSQWatch — boot splash implementation
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_boot.h"
#include "serious.h"
#include "theme.h"

static uint32_t s_bootAt = 0;   // when this splash was first drawn

void uiBootInit(TFT_eSPI& t) {
    // fillScreen() relies on TFT_eSPI's base-class width/height, which
    // TFT_eSprite::createSprite() never updates — it leaves stale
    // remnants when t is a sprite. fillRect() with the (virtual,
    // correctly-overridden) width()/height() clears the whole thing.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    s_bootAt = 0;
}

void uiBootTick(TFT_eSPI& t, uint32_t now) {
    if (!s_bootAt) s_bootAt = now | 1;
    Serious::boot(t, now, s_bootAt);
}

bool uiBootDone(uint32_t startMs, uint32_t holdMs) {
    return (millis() - startMs) >= holdMs;
}
