#if defined(M5_STOPWATCH)
#include "ui_board.h"
#include "boards/stopwatch/stopwatch_ui.h"
#include "round_layout.h"
#include "security.h"
namespace BoardUI {
using namespace Theme;
bool titleBar(TFT_eSPI& t) {
    StopWatchUI::menu(t);
    if (Security::enabled()) {
        t.fillCircle(340, 66, 19, BG);
        t.drawCircle(340, 66, 19, PURPLE);
        t.drawRoundRect(335, 57, 10, 11, 4, AMBER);
        t.fillRoundRect(332, 64, 16, 12, 3, AMBER);
        t.drawFastVLine(340, 68, 4, BG);
    }
    return true;
}
bool pinnedBack(TFT_eSPI& t, const char* label) {
    t.fillRect(0, t.height() - RoundLayout::FOOTER, t.width(), RoundLayout::FOOTER, BG);
    drawButton(t, (t.width() - 184) / 2, t.height() - 68, 184, 38, label, false, 2);
    return true;
}
bool buttonBar(int screenW, int screenH, Theme::ButtonBarGeom& g) {
    g.y = screenH - 122; g.h = 76;
    const int left = RoundLayout::inset(g.y, g.h, screenW);
    const int bw = (screenW - 2 * left - 16) / 3;
    for (int i = 0; i < 3; ++i) { g.x[i] = left + i * (bw + 8); g.w[i] = bw; }
    return true;
}
bool scrollbar(TFT_eSPI& t, int totalItems, int visibleItems, int scrollOffset) {
    // Follow the right rim rather than clipping a vertical bar off the glass.
    const int roundTravel = totalItems - visibleItems;
    const int offset = scrollOffset < 0 ? 0 : scrollOffset > roundTravel ? roundTravel : scrollOffset;
    const int thumb = (90 * visibleItems / totalItems) < 6 ? 6 : 90 * visibleItems / totalItems;
    const int start = -45 + (90 - thumb) * offset / roundTravel;
    for (int a = -45; a <= 45; ++a) {
        const float rad = a * 0.0174532925f;
        const int px = t.width() / 2 + (int)(224 * cosf(rad));
        const int py = t.height() / 2 + (int)(224 * sinf(rad));
        t.fillCircle(px, py, 1, a >= start && a <= start + thumb ? CYAN : PURPLE);
    }
    return true;
}
void control(TFT_eSPI& t,int x,int y,int w,int h) {
    StopWatchUI::button(x+(t.getViewportDatum()?t.getViewportX():0),y+(t.getViewportDatum()?t.getViewportY():0),w,h,"",false,false);
}
void modal() { StopWatchUI::modal(); }
bool button(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool pressed) {
    return StopWatchUI::button(x + (t.getViewportDatum() ? t.getViewportX() : 0),
                              y + (t.getViewportDatum() ? t.getViewportY() : 0), w, h, label, pressed);
}
}
#endif
