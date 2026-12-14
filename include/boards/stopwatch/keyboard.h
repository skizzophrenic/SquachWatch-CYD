#pragma once
namespace BoardKeyboard {
const int TOP_H = 138;
const int BACK_X = 162, BACK_Y = 28, BACK_W = 142, BACK_H = 40;
const int FIELD_Y = 96, FIELD_H = 28;

constexpr bool steelChassis=false, fullRedraw=true;
bool layout(int w,bool shift,int& keyTop,void (*put)(int,int,int,int,char));
const char* label(char ch);
bool type(char ch);
void reset();
bool drawKey(TFT_eSPI& t,int x,int y,int w,int h,char ch,const char* lab,bool lit);
bool title(TFT_eSPI& t,int w,const char* ssid);
}
