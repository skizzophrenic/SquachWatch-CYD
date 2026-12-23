#pragma once
#if defined(M5_STOPWATCH)
#include "boards/stopwatch/stopwatch_arc.h"
#include <stdint.h>

class TFT_eSPI;
class TFT_eSprite;
class DetectionEngine;

namespace WatchMedia {
// Keep the whole landscape picture, including the ticker and the four
// corners of the remote. At 360 x 264 the corners are 223 px from centre.
constexpr int Width=360, Height=264, X=(466-Width)/2, Y=(466-Height)/2;
constexpr int SpectrumHeight=Height+30; // omit the original 30 px key strip
inline bool picture(int x,int y) { return x>=X && x<X+Width && y>=Y && y<Y+Height; }
inline StopWatchArc::Arc pad(int key) {
    // Order is left to right on both rims. Keys 0..2 are at the bottom.
    const float mid=key<3 ? (key-1)*27.f : 180.f-(key-4)*27.f;
    return {194,mid-6,mid+6,24};
}
inline int keyAt(int x,int y,int count) {
    for(int i=0;i<count;++i) if(StopWatchArc::contains(pad(i),x,y)) return i;
    return -1;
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
