#include "ui_boot.h"
#include "theme.h"
#if defined(M5_STOPWATCH)
void uiBootStatus(TFT_eSPI& t,const char* title,const char* line1,
                  const char* line2,uint16_t color) {
    t.fillRect(0,0,t.width(),t.height(),Theme::BLACK);
    t.setTextFont(1);t.setTextWrap(false);
    auto line=[&](const char* text,int y,int size) {
        t.setTextSize(size);t.setTextColor(color,Theme::BLACK);
        t.setCursor((t.width()-t.textWidth(text))/2,y);t.print(text);
    };
    line(title,180,3);
    line(line1,232,2);
    line(line2,258,2);
    t.setTextSize(1);
}
#endif
