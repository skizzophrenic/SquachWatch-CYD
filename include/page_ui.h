// DSQWatch -- the look the list pages share: a title strip, rounded
// keys, cards, and a row of buttons with pictures.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include "theme.h"
#include "detection.h"

namespace PageUi {
// A step off the page, toward the theme's purple: what a key is made of.
uint16_t face(uint8_t much = 72);
int  headH();
// The title strip, with a picture (Theme::BI_...) in front and a few small
// words after it if there is room short of `to` (0 is the whole width).
int  header(TFT_eSPI& t, const char* title, const char* sub = nullptr, uint8_t pic = Theme::BI_NONE, int to = 0);
// Everything from row y0 down, cleared.
void page(TFT_eSPI& t, int y0);

// Letters come in steps: 3 and 2 are the system font that big, 1 is the body
// text face, 0 the system font at its smallest.
void textOn(TFT_eSPI& t, int room = 99);
uint8_t fit(TFT_eSPI& t, const char* s, int w, int h, uint8_t size);
// A rounded key with its words in the middle, on two lines if one is too
// narrow. `col` 0 is an ordinary one; `size` is the biggest step it may use.
void key(TFT_eSPI& t, int x, int y, int w, int h, const char* s, bool lit = false,
         uint16_t col = 0, uint8_t size = 2, int inset = 0);
// A bubble standing on row yb (or hanging from -yb), at x, or ending there if
// it is yours. Returns its top row. In whatever font is on.
int  bubble(TFT_eSPI& t, int x, int yb, int maxW, const char* text, bool mine, uint16_t fill, uint8_t rows = 3);

// Button i of n along the bottom, and what draws it: the picture goes by the word.
struct Rect { int16_t x, y, w, h; bool has(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; } };
Rect bar(TFT_eSPI& t, uint8_t i, uint8_t n);
Rect bar(int w, int h, uint8_t i, uint8_t n);      // ...of a screen w by h
void button(TFT_eSPI& t, const Rect& r, const char* label, bool lit = false);

// A list of cards between the header and the buttons. `tall` ones carry a
// second line. `scroll` is the first row wanted; it is brought back in range.
struct List { int16_t top, rowH, gap, w; int n, fit, first; };
List list(TFT_eSPI& t, int n, int& scroll, bool tall);
Rect rowOf(const List& l, int i);
int  rowAt(const List& l, int x, int y);           // the row under a finger, or -1
void more(const List& l, int& scroll);             // the next page, and round to the first
void scrollbar(TFT_eSPI& t, const List& l);
// One card: a picture, a name and what there is to say about it. `keep` is
// how much of its right end belongs to something else (a tag, a button), and
// `lead` how much of its left (a device's own picture).
void card(TFT_eSPI& t, const Rect& r, const char* title, const char* sub, uint16_t subCol,
          uint8_t pic, uint16_t picCol, bool lit = false, int keep = 0, int lead = 0);
// A small filled label ending at `right`, middled on row cy. Returns its width.
int  tag(TFT_eSPI& t, int right, int cy, const char* s, uint16_t col);
// A value over what it is; `big` for a number.
void tile(TFT_eSPI& t, const Rect& r, const char* value, const char* label, uint16_t col, bool big = true);
// One kind of device on a square of its own: its short name, dim when it is
// not `on`.
void device(TFT_eSPI& t, const Rect& r, const char* name, uint16_t col, bool on, bool lit = false);
// A list with nothing in it: a bubble saying what would go there. `shorter` is
// for a screen with no room for the rest of it.
void empty(TFT_eSPI& t, const List& l, const char* says, const char* shorter);
}
