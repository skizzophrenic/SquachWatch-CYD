#pragma once
#include <TFT_eSPI.h>
#include "theme.h"
// Optional board presentation hooks. False leaves the shared renderer in charge.
// Hardware-independent screens use the same draw and hit-test geometry.
#if defined(M5_STOPWATCH)
#include "boards/stopwatch/ui_hooks.h"
#else
namespace BoardUI {
inline void panel(TFT_eSPI& t, int x, int y, int w, int h, int radius, uint16_t fill, uint16_t edge) {
    t.fillRect(x,y,w,h,fill);
    t.drawRect(x,y,w,h,edge);
}
inline void rowMetrics(TFT_eSPI&) {}

constexpr bool roundCards = false;
inline void alertButton(int, int&, int&, int&, int&) {}
inline void alertChip(int, int&, int&, int&, int&) {}
inline void alertQueue(int&, int&, int&, int&) {}

inline bool titleBar(TFT_eSPI& t) { return false; }
inline bool pinnedBack(TFT_eSPI& t, const char* label) { return false; }
inline bool buttonBar(int screenW, int screenH, Theme::ButtonBarGeom& g) { return false; }
inline bool scrollbar(TFT_eSPI& t, int totalItems, int visibleItems, int scrollOffset) { return false; }
inline void control(TFT_eSPI&,int,int,int,int) {}
inline void modal() {}
inline bool button(TFT_eSPI&, int, int, int, int, const char*, bool) { return false; }
}
#endif
