#pragma once
#include "round_layout.h"
namespace UiLayout {
constexpr bool useButtonFont=true, edgeBorder=false;
inline int textSize(int base, int, bool) { return base; }
inline int menuSize(int) { return 3; }
inline int menuRangeBase(int) { return 2; }
// Lists with a variable number of footer actions (WiFi and My Alerts).
constexpr int listStart = 94;
inline int listBottom(int height, int top) {
    const int limit = height - RoundLayout::FOOTER;
    return top < limit ? top : limit;
}
template<class Buttons>
inline void listActions(Buttons& b, int w, int h, int buttonH, int n, int gap) {
    const int y = h - 78;
    b.rows = 1;
    b.w = (w - 2 * RoundLayout::inset(y, buttonH, w) - (n - 1) * gap) / n;
    const int left = (w - (n * b.w + (n - 1) * gap)) / 2;
    for (int i=0; i<n; ++i) { b.x[i] = left + i * (b.w + gap); b.y[i] = y; }
}
struct Update {
    static constexpr int top=72, backGap=36;
    static int firstRow(bool) { return top+20; }
    static int switchY(int h, int) { return h-148; }
    static int listEnd(int h, int) { return h-RoundLayout::FOOTER-6; }
    static const char* bluetooth() { return "BLUETOOTH (BETA)"; }
    template<class Row>
    static void footer(Row& r, int w, int h, int buttonH, int n, int gap) {
        r.y = h - 78;
        const int left = RoundLayout::inset(r.y,buttonH,w);
        r.w = (w - 2*left - (n-1)*gap)/n;
        for (int i=0; i<n; ++i) r.x[i] = left+i*(r.w+gap);
    }
};
struct Squad {
    static constexpr int titleX=146, titleY=54, countX=146, baseY=190, nameY=136;
    static constexpr int avatarY=110, avatarMargin=145, bottomGap=48;
    static int countY(bool) { return 78; }
    static bool stacked(int, int) { return true; }
};
inline int phraseTitleY() { return 48; }
inline int warningBottom(bool large) { return 48; }
inline int headingX(int width, int textWidth) { return (width-textWidth)/2; }
inline int warningTitleY() { return 54; }
inline int warningIntroX() { return 92; }
inline int warningIntroY() { return 84; }
inline int warningBodyTop() { return 108; }
inline int warningBodyX(int width, int textWidth) { return (width-textWidth)/2; }
inline int meshQuestionY(int buttonY) { return 322; }
inline int noticeTop() { return 48; }
inline int phoneTop() { return 88; }
inline int phoneBackX() { return 132; }
inline int phoneBackW(int width) { return 96; }
inline int phoneBottomGap() { return 30; }
inline int phoneQwertyX() { return 76; }
inline int phoneQwertyY() { return 88; }
inline int phoneKeyTop() { return 196; }
inline int composeTop(int width) { return 56; }
inline int composeFieldH(int width) { return 68; }
inline int composeBottomGap() { return 50; }
inline int composeMargin() { return 64; }
inline int composeHeaderY() { return 48; }
inline int composeFooterMargin(int y, int h, int w) { return RoundLayout::inset(y,h,w); }
inline int composeTitleX() { return 134; }
inline int composeTitleY() { return 54; }
inline int composeFieldY() { return 94; }
inline int composeTextSize(bool portrait) { return 2; }
inline int phraseTextX(bool window, int windowMargin) { return 92; }
inline int phraseTop() { return 92; }
inline int phraseMargin() { return 76; }
inline int phraseGridTop() { return 102; }
inline int phraseGridBottom(int h, int buttonHeight) { return h-92; }
}
