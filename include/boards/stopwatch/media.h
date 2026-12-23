#pragma once
#if defined(M5_STOPWATCH)
#include "boards/stopwatch/stopwatch_arc.h"
#include <stdint.h>

class TFT_eSPI;
class TFT_eSprite;
class DetectionEngine;

namespace WatchMedia {
// Cold Open has no footer. Lift the interactive picture above the same
// three control arcs used on Home, including their rounded outer caps.
constexpr int Width=360, IntroHeight=264, Height=240, X=(466-Width)/2, Y=97;
constexpr int SpectrumHeight=Height+30; // omit the original 30 px key strip
inline bool picture(int x,int y) { return x>=X && x<X+Width && y>=Y && y<Y+Height; }
inline StopWatchArc::Arc pad(int key) {
    // Order is left to right on both rims. Keys 0..2 are at the bottom.
    if(key<3) return StopWatchArc::footer(key,3);
    const float mid=180.f-(key-4)*27.f;
    return {194,mid-6,mid+6,24};
}
inline int keyAt(int x,int y,int count) {
    for(int i=0;i<count;++i) if(StopWatchArc::contains(pad(i),x,y)) return i;
    if(picture(x,y)) return -1;
    for(int i=0;i<count && i<3;i++)
        if(StopWatchArc::footerBand(pad(i),x,y,i==0,i==2)) return i;
    int hit=-1;
    for(int i=0;i<count;i++) {
        auto a=pad(i);
        a.half+=8;
        if(!StopWatchArc::contains(a,x,y)) continue;
        if(hit>=0) return -1;
        hit=i;
    }
    return hit;
}
void intro(TFT_eSPI& t,uint32_t elapsed,bool update,bool show=false);
void signalInit(TFT_eSPI& panel);
void signalDraw(TFT_eSprite& frame,uint32_t now,const DetectionEngine& engine);
void signalRelease();
enum class SignalAction { Ignore, Picture, Back, Menu, Remote, Mode };
SignalAction signalPoint(int& x,int& y,bool remote);
void spectrumStrip(TFT_eSprite& frame,int y,int w,int n,const uint16_t* px);
bool spectrumPress(int key);
void spectrumKeys(TFT_eSPI& frame,int focus,int pressed);
struct SpectrumInput {
    int key=-1, x=0, y=0;
    bool held=false,chart=false;
    bool sample(bool down,int px,int py,uint32_t now);
};
}
#endif
