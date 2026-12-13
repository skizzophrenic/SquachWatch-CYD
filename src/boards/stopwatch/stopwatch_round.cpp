#if defined(M5_STOPWATCH)
#include "boards/stopwatch/stopwatch_round.h"
#include "theme.h"
namespace StopWatchRound {
void battery(TFT_eSPI& t,int x,int y,bool valid,uint8_t pct,bool charging) {
    const uint16_t color=valid && pct<=15 ? Theme::AMBER : Theme::CYAN;
    t.fillRoundRect(x,y,92,30,10,Theme::BLACK);
    t.drawRoundRect(x+8,y+8,22,14,3,color);
    t.fillRect(x+30,y+12,3,6,color);
    if(valid && pct) t.fillRect(x+11,y+11,(16*pct+99)/100,8,color);
    if(charging) { // White plus marks charging, including at full charge.
        t.drawFastHLine(x+14,y+14,9,Theme::WHITE);
        t.drawFastVLine(x+18,y+10,9,Theme::WHITE);
    }
    char label[8];
    if(valid) snprintf(label,sizeof label,"%u%%",(unsigned)pct);
    else snprintf(label,sizeof label,"--%%");
    t.setTextFont(1);t.setTextSize(2);t.setTextColor(Theme::WHITE,Theme::BLACK);
    t.setCursor(x+39,y+7);t.print(label);t.setTextSize(1);
}

void background(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng,
                bool advance, int floor, int textTop) {
    Theme::setBackgroundFloor(floor, textTop);
    Theme::drawActiveBackground(t, now, 0, t.height(), eng, advance);
}
void overlay(TFT_eSPI& t, uint32_t now) { Theme::drawBackgroundOverlay(t, now); }
const uint8_t* backdrop() { return nullptr; }
bool backgroundTap(int x, int y, uint32_t now) { return Theme::backgroundTap(x, y, now); }
}
#endif
