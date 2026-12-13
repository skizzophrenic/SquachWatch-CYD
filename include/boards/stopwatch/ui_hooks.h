#pragma once
namespace BoardUI {
inline void panel(TFT_eSPI& t, int x, int y, int w, int h, int radius, uint16_t fill, uint16_t edge) {
    t.fillRoundRect(x,y,w,h,radius,fill);
    t.drawRoundRect(x,y,w,h,radius,edge);
}
inline void rowMetrics(TFT_eSPI& t) { t.setTextFont(1); }

inline void cardArea(int& w, int& h, int& x, int& y) {
    x = y = 0;
    if (w == 466 && h == 466) { w = h = 320; x = y = 73; }
}

bool titleBar(TFT_eSPI& t);
bool pinnedBack(TFT_eSPI& t, const char* label);
bool buttonBar(int screenW, int screenH, Theme::ButtonBarGeom& g);
bool scrollbar(TFT_eSPI& t, int totalItems, int visibleItems, int scrollOffset);
void control(TFT_eSPI& t,int x,int y,int w,int h);
void modal();
bool button(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool pressed);
}
