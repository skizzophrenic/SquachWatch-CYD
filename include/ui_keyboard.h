#pragma once
#include <TFT_eSPI.h>
// Optional compact keyboard, keeping the shared editor's buffer and input filter.
#if defined(M5_STOPWATCH)
#include "boards/stopwatch/keyboard.h"
#else
namespace BoardKeyboard {

const int TOP_H   = 52;               // header and field above the keys

const int BACK_X  = 4, BACK_Y = 3, BACK_W = 52, BACK_H = 18;
const int FIELD_Y = 28, FIELD_H = 20;

constexpr bool steelChassis=true, fullRedraw=false;
inline bool layout(int, bool, int&, void (*)(int,int,int,int,char)) { return false; }
inline const char* label(char) { return nullptr; }
inline bool type(char) { return false; }
inline void reset() {}
inline bool drawKey(TFT_eSPI&,int,int,int,int,char,const char*,bool) { return false; }
inline bool title(TFT_eSPI&,int,const char*) { return false; }
}
#endif
