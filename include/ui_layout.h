#pragma once
// Screen geometry shared by drawing and hit-testing.
#if defined(M5_STOPWATCH)
#include "boards/stopwatch/layout.h"
#else
namespace UiLayout {
constexpr bool useButtonFont=false, edgeBorder=true;
inline int textSize(int base, int width, bool large) { return base==1 && (width>=400 || large) ? 2 : base; }
inline int menuSize(int width) { return width>=400 ? 3 : 2; }
inline int menuRangeBase(int width) { return menuSize(width); }
constexpr int listStart = 36;
inline int listBottom(int, int top) { return top; }
template<class Buttons> inline void listActions(Buttons&, int, int, int, int, int) {}
struct Update {
    static constexpr int top=22, backGap=6;
    static int firstRow(bool large) { return large ? 44 : 36; }
    static int switchY(int, int y) { return y; }
    static int listEnd(int, int y) { return y; }
    static const char* bluetooth() { return "UPDATE OVER BLUETOOTH (BETA)"; }
    template<class Row> static void footer(Row&, int, int, int, int, int) {}
};
struct Squad {
    static constexpr int titleX=8, titleY=6, countX=80, baseY=146, nameY=84;
    static constexpr int avatarY=60, avatarMargin=95, bottomGap=6;
    static int countY(bool large) { return large ? 6 : 12; }
    static bool stacked(int w, int h) { return h>w; }
};
inline int phraseTitleY() { return 6; }
inline int warningBottom(bool large) { return large ? 18 : 10; }
inline int headingX(int width, int textWidth) { return 8; }
inline int warningTitleY() { return 6; }
inline int warningIntroX() { return 8; }
inline int warningIntroY() { return 26; }
inline int warningBodyTop() { return 40; }
inline int warningBodyX(int width, int textWidth) { return 8; }
inline int meshQuestionY(int buttonY) { return buttonY-14; }
inline int noticeTop() { return 8; }
inline int phoneTop() { return 8; }
inline int phoneBackX() { return 4; }
inline int phoneBackW(int width) { return width>=400 ? 132 : 68; }
inline int phoneBottomGap() { return 6; }
inline int phoneQwertyX() { return 10; }
inline int phoneQwertyY() { return 10; }
inline int phoneKeyTop() { return 66; }
inline int composeTop(int width) { return width>=400 ? 112 : 56; }
inline int composeFieldH(int width) { return width>=400 ? 128 : 68; }
inline int composeBottomGap() { return 6; }
inline int composeMargin() { return 4; }
inline int composeHeaderY() { return 2; }
inline int composeFooterMargin(int y, int h, int w) { return 4; }
inline int composeTitleX() { return 8; }
inline int composeTitleY() { return 6; }
inline int composeFieldY() { return 26; }
inline int composeTextSize(bool portrait) { return portrait ? 2 : 3; }
inline int phraseTextX(bool window, int windowMargin) { return window ? windowMargin+12 : 8; }
inline int phraseTop() { return 30; }
inline int phraseMargin() { return 4; }
inline int phraseGridTop() { return 42; }
inline int phraseGridBottom(int h, int buttonHeight) { return h-buttonHeight-12; }
}
#endif
