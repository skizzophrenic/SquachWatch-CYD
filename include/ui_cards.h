// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// Settings as pages of buttons (ui_settings_grid.inc), on every board with a
// touch panel. The boards that only have keys keep the list: SQW_GRID says
// which this is. The pages behind Settings draw their rows with these too.
#pragma once
#include <TFT_eSPI.h>
#include "detection.h"

struct UiCard { const char* label; const char* value; char buf[24]; bool dim, step; };
typedef void (*UiCardGet)(uint8_t i, UiCard& c);
static const int UI_CARDS_BACK = -2;
// A page of `n` cards under a title strip (its picture a Theme::BI_...); `at`
// is the page of them it is on. `wall`: they are switches with short names, so
// they go up as squares, two or three times as many at once.
void uiCardsPage(TFT_eSPI& t, uint32_t now, const char* title, const char* sub, uint8_t pic, uint16_t col,
                 uint8_t n, UiCardGet get, int& at, bool wall = false);
// About the page last drawn:
int  uiCardsHit(int x, int y);       // the card there, UI_CARDS_BACK, or -1
bool uiCardsTurn(int x, int y);      // on MORE or the page before: turned to
int  uiCardsSide(int x);             // which half of its card: -1 or 1
// True once a press has ended, with where it was. `landed`: the finger came down this frame.
bool uiCardsPress(bool valid, bool landed, int x, int y, uint32_t now, int& ax, int& ay);
