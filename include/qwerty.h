// SquachWatch-CYD — what the on-screen keyboard knows: where its keys are,
// which one a finger meant, and what word is on its way. Pure arithmetic: no
// display, no touch driver, which is the whole reason it is a file of its own
// -- test/qwerty_test.cpp runs it on a desktop against every pixel of every
// size of screen. ui_keys.cpp draws it.
//
// A key on a 2.8" board is 30 pixels wide. Measured on one, a finger lands 9
// pixels off to the side as often as not, 7 up or down, and always leans the
// same way. No layout fixes that, so three things a phone does are here:
//
//   Aim      learns which way this finger leans, and takes it off
//   Words    how unlikely each letter is next, so a press between two keys
//            goes to the one that makes a word
//   Words    three guesses at the whole word, slips and all
//
// A password gets none but the first: nothing about it is likely.
#pragma once
#include <stdint.h>

namespace Qwerty {

// Control keys, as characters that can never be typed. Everything else on the
// board is itself.
constexpr char NONE  = 0;      // a hole in the symbols page
constexpr char SHIFT = 1;
constexpr char SYM   = 2;
constexpr char BKSP  = '\b';
constexpr char SHUF  = 0x19;   // name board only: clear, and pick the next curated name
constexpr char OK    = '\n';

struct Key { int16_t x, y, w, h; char ch; };
constexpr uint8_t KEY_N = 48;  // the biggest board has 45

// NAME: capitals and a space. MESSAGE: those, digits and marks, on one board.
// TEXT: both cases and every mark there is, over two pages.
enum class Kind : uint8_t { NAME, MESSAGE, TEXT };

// Fills `out` with every key, edge to edge across a screen `w` wide and from
// row `top` to just short of `bottom`. Returns how many.
//
// The rows are not staggered: QWERTY's offset is a typewriter linkage
// artefact, and squaring it up is where the middle row gets its extra width.
// Every row is placed key after key from where the last one ended, so there is
// no width at which two can meet.
uint8_t layout(Kind kind, int w, int top, int bottom, Key out[KEY_N], bool shift = false, bool sym = false);

// The one set of key rectangles on the board: one keyboard is ever on screen,
// and it lays out again when it draws.
Key* keyStore();

// The key nearest (x, y), measured to its RECTANGLE rather than its centre.
// Inside a key the distance is zero, so a pixel you can see is inside M is M.
// Between keys it splits the gutter. -1 if every key is further than `reach`.
int keyAt(const Key* keys, uint8_t n, int x, int y, int reach);

// How this finger leans, in 128ths of a pixel.
struct Aim {
    int16_t dx = 0, dy = 0;
    uint8_t n = 0;
    void learn(const Key& k, int x, int y);            // it typed k by landing on x,y
    void fix(int& x, int& y) const { x -= (dx + 64) >> 7; y -= (dy + 64) >> 7; }
};

// The word being typed: where each of its letters landed, what may come next,
// and the guesses.
struct Words {
    static constexpr uint8_t LEN = 12, GUESSES = 3;
    int16_t at[LEN][2];                 // the touches, one a letter
    uint8_t len = 0;
    uint8_t unlikely[27];               // A..Z and the space, sixteenths of a nat
    char    guess[GUESSES][LEN + 2];    // capitals, apostrophe and all
    uint8_t guesses = 0;
    // One walk through the list. `typed` is the word so far, in capitals and
    // letters only, `len` of them.
    void think(const Key* keys, uint8_t n, const char* typed);
};

// The key a press at (x, y) meant. The middle of a key is always that key.
// Off to its side, the letter that is likelier next may win.
int meant(const Key* keys, uint8_t n, int x, int y, int reach, const Words& words);

// Resistive touch is honest while the finger is pressed and a liar on the way
// up: as pressure drops, the last sample or two can land anywhere on the
// panel. So the keyboard commits the last GOOD position, never the last one,
// and this is what decides which is which.
//
// A single sample that jumps further than a finger moves in one frame is
// ignored. A run of samples that agree with each other is accepted even
// though it jumped -- otherwise one bad sample on the press itself would lock
// the anchor somewhere the finger never was.
struct TouchFilter {
    static constexpr int     JUMP_PX  = 40;  // beyond this in one frame is not a hand
    static constexpr int     AGREE_PX = 8;   // how close consecutive jumped samples stay
    static constexpr uint8_t AGREE_N  = 3;   // how many of them it takes

    int16_t x = 0, y = 0;     // the last good position
    int16_t cx = 0, cy = 0;   // the latest sample that jumped
    uint8_t cn = 0;           // how many jumped samples in a row agree

    void down(int px, int py);
    void move(int px, int py);
};

} // namespace Qwerty
