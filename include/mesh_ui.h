// SquachWatch-CYD -- the look the SquachMesh screens share: a title strip over
// a dark page with a grid floor, rounded keys, chat bubbles, and a row of
// buttons with pictures. Drawn in ui_squad.cpp.
#pragma once
#include <TFT_eSPI.h>
#include "theme.h"
#include "squachmesh.h"

namespace MeshUi {
// A step off the page, toward the theme's purple: what a key is made of.
uint16_t face(uint8_t much = 72);
int  headH();
// The title strip, with a picture (Theme::BI_...) in front and a few small
// words after it if there is room short of `to` (0 is the whole width).
int  header(TFT_eSPI& t, const char* title, const char* sub = nullptr, uint8_t pic = Theme::BI_NONE, int to = 0);
// Everything from row y0 down: dark, with a grid running to the horizon.
void page(TFT_eSPI& t, uint32_t now, int y0);

// Letters come in steps: 3 and 2 are the system font that big, 1 is the face
// the LORA CHATS are written in, 0 the system font at its smallest.
void textOn(TFT_eSPI& t, int room = 99);
uint8_t fit(TFT_eSPI& t, const char* s, int w, int h, uint8_t size);
// A rounded key with its words in the middle, on two lines if one is too
// narrow. `col` 0 is an ordinary one; `size` is the biggest step it may use.
void key(TFT_eSPI& t, int x, int y, int w, int h, const char* s, bool lit = false,
         uint16_t col = 0, uint8_t size = 2, int inset = 0);
// A bubble standing on row yb (or hanging from -yb), at x, or ending there if
// it is yours. Returns its top row. In whatever font is on.
int  bubble(TFT_eSPI& t, int x, int yb, int maxW, const char* text, bool mine, uint16_t fill, uint8_t rows = 3);
// Text wrapped to w and middled on cx. Returns the row under it.
int  words(TFT_eSPI& t, int cx, int y, int w, const char* s, uint16_t col, uint8_t rows = 5);

// Button i of n along the bottom, and what draws it: the picture goes by the word.
struct Rect { int16_t x, y, w, h; bool has(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; } };
Rect bar(TFT_eSPI& t, uint8_t i, uint8_t n);
void button(TFT_eSPI& t, const Rect& r, const char* label, bool lit = false);

// Somebody else's Squachy, as they dress him; nullptr is ours.
const SquachMesh::Peer* lookOf(const uint8_t* mac);
void stand(TFT_eSPI& t, const SquachMesh::Peer* who, int cx, int baseY, uint32_t now, float scale);
}
