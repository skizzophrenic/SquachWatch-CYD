// DSQWatch — HUNT MODE screen implementation
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_hunt.h"
#include "ui_notice.h"
#include "plain_words.h"
#include "serious.h"
#include "theme.h"
#include "settings.h"
#include <Arduino.h>


static bool     s_caught = false;


// What the screen is showing, as last drawn: the buttons mean what they say.
enum class View : uint8_t { GAUGE, ASK };
static View     s_view = View::GAUGE;
static uint32_t s_viewAt = 0;
static bool      s_offer = false;                 // a serious catch waits for OPEN
static Detection s_offered{};
void uiHuntSetOffer(const Detection* d) { s_offer = d != nullptr; if (d) s_offered = *d; }
static void show(View v, uint32_t now) { if (v != s_view) { s_view = v; s_viewAt = now; } }


// The shared bar is 30 rows on every tall panel: a sliver on a 720-row one.
static bool huge(int w, int h) { return w >= 700 && h >= 700; }
static Theme::ButtonBarGeom huntBar(int w, int h) {
    Theme::ButtonBarGeom g = Theme::computeButtonBar(w, h);
    if (huge(w, h)) { g.h = 72; g.y = h - g.h - 16; }
    return g;
}
uint8_t uiHuntButtons(int w, int h, HuntBtn out[5]) {
    HuntAct a[4]; uint8_t n = 0;
    {
        const bool ask = s_view == View::ASK;
        a[n++] = ask ? HuntAct::NO : HuntAct::BACK;
        if (s_offer && !ask) a[n++] = HuntAct::OPEN;
        a[n++] = ask ? HuntAct::YES : HuntAct::STOP;
        const Theme::ButtonBarGeom g = huntBar(w, h);
        const int bw = (w - 4 * (n + 1)) / n;
        for (uint8_t i = 0; i < n; i++) out[i] = { a[i], (int16_t)(4 + i * (bw + 4)), (int16_t)g.y, (int16_t)bw, (int16_t)g.h };
        return n;
    }
}
HuntAct uiHuntHit(int x, int y, int w, int h) {
    if (s_view != View::GAUGE && millis() - s_viewAt < 400) return HuntAct::NONE;   // it came up under the finger
    HuntBtn b[5];
    const uint8_t n = uiHuntButtons(w, h, b);
    for (uint8_t i = 0; i < n; i++)
        if (x >= b[i].x && x <= b[i].x + b[i].w && y >= b[i].y && y <= b[i].y + b[i].h) return b[i].act;
    return HuntAct::NONE;
}

bool uiHuntCaught() { return s_caught; }



void uiHuntInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    s_caught  = false;
    s_view    = View::GAUGE;
}

// BODY CAMERA NEARBY, over the foot of the screen.
static void drawOffer(TFT_eSPI& t, int bottom) {
    if (!s_offer || s_view != View::GAUGE) return;
    char head[32];
    snprintf(head, sizeof head, t.width() < 200 ? "%s" : "%s NEARBY", Plain::shortName(s_offered));
    Notice::panel(t, bottom, s_offered.type, head,
                  Theme::compact() ? "Your hunt keeps going." : "Your hunt keeps going. The card waits until you open it.",
                  Theme::colorFor(s_offered.type), nullptr);
}

static void huntTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();
    const Theme::ButtonBarGeom bar = huntBar(w, h);
    const HuntMeter& m = eng.huntMeter();
    t.setTextWrap(false);

    // The numbers and the graph, and the buttons under them (uiHuntButtons).
    {
        s_caught  = m.caught();
        show(eng.huntSwapOffered() ? View::ASK : View::GAUGE, now);
        HuntBtn b[5]; const uint8_t n = uiHuntButtons(w, h, b);
        Serious::Hunt q{};
        q.label = eng.huntLabel(); q.swap = eng.huntSwapOffered(); q.swapRssi = eng.huntSwapRssi(); q.caught = s_caught;
        q.back = { b[0].x, b[0].y, b[0].w, b[0].h }; q.stop = { b[n - 1].x, b[n - 1].y, b[n - 1].w, b[n - 1].h };
        Serious::hunt(t, now, eng, q, 22, bar.y - 4);
        if (n == 3 && b[1].act == HuntAct::OPEN) Serious::button(t, b[1].x, b[1].y, b[1].w, b[1].h, w < 200 ? "OPEN" : "OPEN CARD", true);
        Theme::drawTitleBar(t, "");
    }
}

void uiHuntTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    huntTick(t, now, eng, advance);
    drawOffer(t, huntBar(t.width(), t.height()).y - 4);
}
