// SquachWatch-CYD — SQUACHWATCH THEATER: a real film from the SD card
//
// MOVIE NIGHT's back row riffs on a real (public domain) film instead of one
// of the drawn features, when the card has a reel on it:
//
//   /theater/<name>.sqr   the film: tools/theater/make_reel.py makes it
//   /theater/<name>.txt   the riffs, one per line: "6:03 KITTENS RIGHT IN THE EYE."
//
// A reel (version 3) is a 32-byte header, then each frame as its size and
// its bytes: 4-bit pictures (16 shades), every pixel predicted from the ones
// left of and above it and the difference Huffman-coded, half the size of
// plain 4-bit with nothing lost. A colour reel adds two 4-bit colour planes at
// half width and height. Decoding is a few table steps a pixel: the plain
// CYD draws a 260x200 frame in about 20 ms (2026-12-19).
//
// Memory is the point on a plain CYD with its card in (about 10 KB free, in
// pieces): open() keeps only each riff's time and where its words are (8
// bytes a riff), and the words are read off the card one riff at a time.
// The reel stays open while it plays (one of the card's two file slots);
// frame() works in rows the caller lends (the show lends the rows of its
// frame below the screen), or takes about 2 KB from the heap.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace Theater {

// RGB332 pixels, dithered, row by row (w * h bytes), for the film's (x, y)..(x+w, y+h).
typedef void (*Sink)(void* ctx, int x, int y, int w, int h, const uint8_t* px332);

// A point-and-click game's file: <name>.sqa in the theater folder (DO NOT DISTURB),
// read by ui_signal_adv.h. advPicture() decodes one of its JPEGs, dithered to
// RGB332: `mem` is the whole file where a board has the memory for it (else null,
// and it reads the card), `want` says which blocks to bother with, and nothing
// from row stopY down is looked at. `work` is advWork() bytes or more, aligned.
bool advOpen(const char* base);
void advClose();
uint32_t advSize();
bool advRead(uint32_t off, void* buf, uint32_t n);
size_t advWork();
bool advPicture(const uint8_t* mem, uint32_t off, uint32_t len, int w, int h, Sink sink, void* ctx, uint8_t* work, size_t workLen,
                bool (*want)(void* ctx, int x, int y, int w, int h) = nullptr, int stopY = 32767);

bool open();                 // the first reel on the card; false if none (or no card)
void close();
// The reel's file slot, lent out. A board without PSRAM mounts the card with ONE
// slot (sd_log.cpp, 2026-12-21: the second was 4.2 KB of the CYD's last 7 KB), so
// whoever needs the card while a film plays parks the reel, uses the slot, and
// unparks it: park says whether a reel was open (it is closed now), unpark opens
// it again where it was. Both do nothing on a board with two slots.
bool reelPark();
void reelUnpark();
bool ready();
// A bumper from the theater folder's bumpers/ folder, at random (seed): opened
// in place of any reel. sw: only the ones named sw_..., [sw]'s own (any, if
// there are none). False when there are none at all.
bool openBumper(uint32_t seed, bool sw = false);
bool openBumperAs(uint32_t seed, int kind);   // 0 everyday, 1 sw_ only, 2 [sw]'s mix
uint32_t lengthMs();
int width();
int height();
const char* title();         // the riff file's "# TITLE:" line, or the file name
const char* year();          // its "# YEAR:" line, or ""
const char* endLine();       // its "# END:" line, under THE END
bool frame(uint32_t ms, Sink sink, void* ctx, uint8_t* work = nullptr, size_t workLen = 0);
// After frame(): the film in full colour (RGB565, wire order, width() x height()),
// on the S3 boards that send it that way (SQW_FILM16); nullptr elsewhere.
const uint16_t* picture16();   // false when it would not decode
// The riff on screen at film time ms: who (the back row's seat order:
// 0 SQUACHY, 1 ROBOT, 2 VOID, 3 MEATY, 4 KITTENS) and its words, or nullptr.
const char* riffAt(uint32_t ms, int* who);
// The film's own words at film time ms, from <name>.cap beside the reel
// ("M:SS.s+D.d WORDS" a line), or nullptr. In capitals, up to 83 letters.
const char* captionAt(uint32_t ms);
// True while the film has words of its own on screen that the back row must
// not cover: the riff file's "# CLEAR: M:SS.s M:SS.s" lines (make_game.py
// writes them for title cards and filmed show scenes). The heads duck.
bool clearAt(uint32_t ms);
// The remote's NOW SHOWING: the reels on the card, in name order, with
// each one's title and year from its riff file. Returns how many (up to max).
struct Listing { char base[40]; char title[36]; char year[8]; bool game; bool adv; };   // game: a <name>.sqg beside it
// kind: -1 everything, 0 films only, 1 games only (a CYD has room for a few
// Listings at a time, so the remote lists one tab at a time).
int list(Listing* out, int max, int kind = -1);
// How many films and games the card has, without a Listing buffer (the remote
// asks this on a board with no big block of memory to spare).
void count(int* films, int* games);
// A kilobyte of scratch for whoever needs it briefly: the game's per-clip read here,
// and the remote's film list on a board without PSRAM (never live at once: the list
// goes when the remote closes, before any clip reads). n: its size, if asked.
char* scratch(size_t* n);
// Play this one (a Listing's base) at the next open(); closes any open reel.
void pick(const char* base);
// A game reel (a <name>.sqg beside it, from tools/theater/make_game.py):
// clips back to back, each stopping on a question with up to four choices,
// or running straight on, or ending. gameGo(0) starts it.
struct GameNode {
    uint32_t start, end;       // the clip, in film time
    char ask[48];              // the question it stops on ("" for none)
    uint8_t picks;             // how many choices (the flagged ones only once earned)
    int8_t to[4];              // the clip each choice goes to
    char pick[4][32];
    uint8_t timer;             // seconds to choose in; 0: no hurry
    int8_t late;               // where too slow goes
    int8_t next;               // no choices: straight on to this clip (-1: none)
    char ending[32];           // an ending: its name
    uint8_t give[4];           // the flag a choice gives (0: none)
    int8_t heat[4];            // what a choice does to the heat
    uint8_t mash;              // > 0: its one choice takes this many taps
    int8_t endIdx;             // an ending: which, 0 on (-1: not one)
    // Hidden tap spots: tap this box (film pixels) between t0 and t1 (ms
    // into the clip) and its flag is yours, maybe off to clip `to` too.
    struct Spot { uint32_t t0, t1; int16_t x, y, w, h; uint8_t flag; int8_t to; char name[24]; };
    Spot spot[3];
    uint8_t spots;
    // Hold to hide: a finger on the screen from hold0 to hold1 (ms into the
    // clip), or off to holdFail. holdFail < 0: no hold in this clip.
    uint32_t hold0, hold1;
    int8_t holdFail;
};
bool game();
int  gameAt();
const GameNode* gameNode();
bool gameGo(int clip, bool enter = true);
// Take choice i of the clip it stopped on (its flag, its heat), and on.
bool gamePick(int i);
// Back to the last choice, as it was: once a run. false when there's none.
bool gameRewind();
// The endings this board has found for this game (a mask, by ending): set
// before gameGo(0), so a run's start can open paths for a second visit.
void gameSeen(uint32_t mask);
// A hidden spot found: its flag, as if a choice gave it. false: already had it.
bool gameGive(int flag);
bool gameHasSpots();            // any clip with hidden spots (taps on the film search)
bool gameCanRewind();
int  gameHeat();
int  gameEndings();             // how many endings the game has
uint32_t lastDecodeUs();   // the last frame's time, for the log
uint32_t lastReadUs();     // of that, the card's share

}  // namespace Theater
