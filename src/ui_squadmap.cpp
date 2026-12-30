// SquachWatch-CYD -- SQUAD MAP. See include/ui_squadmap.h.
#include "ui_squadmap.h"
#include "squad_share.h"
#include "theme.h"
#include <Arduino.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#if defined(CYD_GPS)
#include "gnss.h"
#endif

// ---- shared bits ----------------------------------------------------------------
static void page(TFT_eSPI& t, const char* title, const char* strip) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    Theme::drawTitleBar(t, title);
    Theme::titleStrip(t, strip);
    t.setTextWrap(false);
}
// The bottom bar: one or two buttons, left to right.
static void bar(TFT_eSPI& t, const char* a, const char* b = nullptr) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(t.width(), t.height());
    const char* L[2] = { a, b };
    for (int k = 0; k < 2; k++) if (L[k]) Theme::drawButton(t, g.x[k], g.y, g.w[k], g.h, L[k], false);
}
static int barHit(TFT_eSPI& t, int x, int y) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(t.width(), t.height());
    if (y < g.y) return -1;
    for (int k = 0; k < 3; k++) if (x >= g.x[k] && x < g.x[k] + g.w[k]) return k;
    return -1;
}
static int barTop(TFT_eSPI& t) { return Theme::computeButtonBar(t.width(), t.height()).y; }

// ---- SQUAD MAP ---------------------------------------------------------------------------
void uiSquadMapInit(TFT_eSPI& t) { t.fillRect(0, 0, t.width(), t.height(), Theme::BG); }
void uiSquadMapTick(TFT_eSPI& t, uint32_t now) {
    page(t, ">> SQUAD MAP <<", "SQUAD MAP");
    const int w = t.width(), top = 26, bottom = barTop(t) - 4;
    const int cx = w / 2, cy = (top + bottom) / 2, rad = (bottom - top) / 2 - 4;
    uint8_t pn = 0;
    const SquadShare::Pin* pins = SquadShare::pins(pn);
    bool haveMe = false; int32_t la0 = 0, lo0 = 0;
#if defined(CYD_GPS)
    if (Gnss::fix().valid) { haveMe = true; la0 = Gnss::fix().lat7; lo0 = Gnss::fix().lon7; }
#endif
    uint8_t used = 0;
    for (uint8_t i = 0; i < pn; i++) if (pins[i].used) {
        if (!haveMe && !used) { la0 = pins[i].lat7; lo0 = pins[i].lon7; }
        used++;
    }
    // Metres from the centre, and the farthest, for the scale.
    const double kLat = 0.0111132, kLon = kLat * cos((double)la0 / 1e7 * M_PI / 180.0);   // m per 1e-7 degree
    double far = 50;
    for (uint8_t i = 0; i < pn; i++) if (pins[i].used) {
        const double dx = (pins[i].lon7 - lo0) * kLon, dy = (pins[i].lat7 - la0) * kLat;
        const double d = sqrt(dx * dx + dy * dy);
        if (d > far) far = d;
    }
    const double scale = rad / (far * 1.1);
    for (int r = 1; r <= 3; r++) t.drawCircle(cx, cy, rad * r / 3, Theme::PURPLE);
    char sc[24]; const double ringM = far * 1.1 / 3;
    if (ringM >= 1000) snprintf(sc, sizeof sc, "RING %.1f KM", ringM / 1000); else snprintf(sc, sizeof sc, "RING %d M", (int)ringM);
    t.setTextSize(1); t.setTextColor(Theme::VAPOR_PURPLE, Theme::BG);
    t.setCursor(6, top + 2); t.print(sc);
    if (haveMe) { t.fillCircle(cx, cy, 4, Theme::GREEN); t.setTextColor(Theme::GREEN, Theme::BG); t.setCursor(cx + 6, cy - 3); t.print("YOU"); }
    if (!used) {
        t.setTextColor(Theme::WHITE, Theme::BG);
        const char* a = "No pins yet.";
        const char* b = "SHARE SPOT sends yours; squad SEEN reports add theirs.";
        t.setCursor((w - t.textWidth(a)) / 2, bottom - 30); t.print(a);
        t.setCursor((w - t.textWidth(b)) / 2, bottom - 18); t.print(b);
    }
    for (uint8_t i = 0; i < pn; i++) if (pins[i].used) {
        const int px = cx + (int)((pins[i].lon7 - lo0) * kLon * scale);
        const int py = cy - (int)((pins[i].lat7 - la0) * kLat * scale);
        const uint16_t c = pins[i].mine ? Theme::RED : !strcmp(pins[i].what, "HERE") ? Theme::CYAN : Theme::AMBER;
        t.fillCircle(px, py, 3, c);
        char lab[40]; const uint32_t ago = (now - pins[i].at) / 60000;
        snprintf(lab, sizeof lab, "%s %s %lum", pins[i].who, strcmp(pins[i].what, "HERE") ? pins[i].what : "", (unsigned long)ago);
        t.setTextColor(c, Theme::BG);
        int lx = px + 5; if (lx + t.textWidth(lab) > w - 2) lx = px - 5 - t.textWidth(lab);
        t.setCursor(lx, py - 3); t.print(lab);
    }
#if defined(CYD_GPS)
    bar(t, "BACK", "SHARE SPOT");
#else
    bar(t, "BACK");
#endif
}
MapHit uiSquadMapHit(TFT_eSPI& t, int x, int y) {
    const int b = barHit(t, x, y);
    if (b == 0) return MapHit::BACK;
#if defined(CYD_GPS)
    if (b == 1) return MapHit::SHARE;
#endif
    return MapHit::NONE;
}

