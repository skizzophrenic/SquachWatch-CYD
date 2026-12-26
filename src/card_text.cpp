// SquachWatch-CYD -- the alert cards' lettering (see card_text.h).
#include "card_text.h"
#include "theme.h"
#include <string.h>
#include <stdio.h>

namespace CardText {
int smallW(const char* s, int z) { return (int)strlen(s) * 6 * z - z; }
int small(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int z, int maxW) {
    char b[64]; int n = (maxW + z) / (6 * z); if (n < 1) return x; if (n > 63) n = 63;
    if ((int)strlen(s) > n) {   // too long: up to a comma if there is one, else whole words
        int i = n; while (i > n / 3 && s[i] != ',') i--;
        if (i > n / 3) n = i; else for (i = n; i > n / 2; i--) if (s[i] == ' ') { n = i; break; }
    }
    snprintf(b, (size_t)n + 1, "%s", s);
    t.setTextFont(1); t.setTextSize(z); t.setTextWrap(false); t.setTextColor(c); t.setCursor(x, y); t.print(b);
    return x + (int)strlen(b) * 6 * z;
}

// How much to scale the large face by, and the box its capitals fill.
static float fit(const char* s, int cap, int maxW, int& y0, int& y1) {
    int x0, x1; Theme::bangersInkBox("H", Theme::BangersSize::LG, x0, y0, x1, y1);
    const int full = Theme::bangersTextWidth(s, Theme::BangersSize::LG);
    const float k = (float)cap / (y1 - y0); return full * k > maxW ? (float)maxW / full : k;
}
// Under twelve rows the face breaks up. The 5x7 font, drawn twice for weight, then,
// where it fits.
static bool tiny(const char* s, float k, int y0, int y1, int maxW) { return (y1 - y0) * k < 12 && smallW(s, 1) < maxW; }
int bigW(const char* s, int cap, int maxW) { int y0, y1; const float k = fit(s, cap, maxW, y0, y1); return tiny(s, k, y0, y1, maxW) ? smallW(s, 1) + 1 : (int)(Theme::bangersTextWidth(s, Theme::BangersSize::LG) * k); }
int bigH(const char* s, int cap, int maxW) { int y0, y1; const float k = fit(s, cap, maxW, y0, y1); return (int)((y1 - y0) * k); }
int big(TFT_eSPI& t, int x, int y, const char* s, int cap, int maxW, uint16_t c, int at, int outline, uint16_t oc) {
    int y0, y1; const float k = fit(s, cap, maxW, y0, y1); const int rows = (int)((y1 - y0) * k + 0.5f);
    if (tiny(s, k, y0, y1, maxW)) {
        const int w = smallW(s, 1) + 1, sx = at == 1 ? x - w / 2 : at == 2 ? x - w : x, sy = y + (rows - 7) / 2;
        small(t, sx, sy, s, c, 1); small(t, sx + 1, sy, s, c, 1); return rows;
    }
    const float full = Theme::bangersTextWidth(s, Theme::BangersSize::LG) * k;
    float px = at == 1 ? x - full / 2 : at == 2 ? x - full : (float)x;
    for (const char* p = s; *p; p++) { Theme::drawBangersGlyphScaled(t, (int)(px + 0.5f), y - (int)(y0 * k), *p, c, k, outline, oc); px += Theme::bangersGlyphAdvance(*p) * k; }
    return rows;
}
}  // namespace CardText
