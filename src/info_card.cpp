// DSQWatch — the MORE INFO card. See include/info_card.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "info_card.h"
#include "theme.h"
#include "alert_skin.h"
#include "settings.h"
#include "serious.h"
#include <Arduino.h>
#include <string.h>

namespace InfoCard {

static Card     s_card;
static uint32_t s_fedAt = 0;
static uint8_t  s_page = 0, s_pages = 1;
static const char* s_lastName = nullptr;

// Where the last draw put the buttons, for the tap.
struct Rect { int16_t x, y, w, h; bool in(int px, int py) const { return w > 0 && px >= x && px < x + w && py >= y && py < y + h; } };
static Rect s_back, s_more, s_got;

void feed(const Card& c, uint32_t now) {
    // A different card, or one opened again after a pause: page one.
    if (c.name != s_lastName || now - s_fedAt > 500) s_page = 0;
    s_lastName = c.name;
    s_card = c;
    s_fedAt = now ? now : 1;
}
bool fresh(uint32_t now) { return s_fedAt && now - s_fedAt < 500; }

void draw(TFT_eSPI& t, int w, int h, uint32_t now) {
    Serious::Box b[3] = {}; s_pages = Serious::info(t, s_card, s_page, b);
    Rect* const r[3] = { &s_back, &s_more, &s_got };
    for (int i = 0; i < 3; i++) *r[i] = { (int16_t)b[i].x, (int16_t)b[i].y, (int16_t)b[i].w, (int16_t)b[i].h };
}


bool tapCloses(int x, int y, int w, int h) {
    (void)w; (void)h;
    static uint32_t last = 0;
    const uint32_t now = millis();
    if (now - last < 250) return false;     // one press, one page
    if (s_more.in(x, y)) { last = now; s_page = (uint8_t)((s_page + 1) % (s_pages ? s_pages : 1)); return false; }
    if (s_back.in(x, y) || s_got.in(x, y)) { last = now; s_page = 0; return true; }
    return false;
}

}  // namespace InfoCard
