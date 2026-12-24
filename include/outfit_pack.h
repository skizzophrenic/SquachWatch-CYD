#pragma once
// His outfits in 3D: the art pack OUTFITS.PAK (packs/outfits, made by
// tools/make_outfits.py). The plain 3D Squachy is in the firmware
// (src/squachy_star.h); dressed, he is 32 KB of squeezed pictures an outfit,
// 670 KB for all 21, which lives where the other packs do: in the board's own
// spare flash (include/pack_shelf.h), or on the card, or, on the Tab5, in the
// firmware. The outfit he is wearing is unpacked into PSRAM. Without the
// pack, or before an outfit is in, he is drawn as he always was.
#include <stddef.h>
#include <stdint.h>
#include "alley_bg.h"    // SQW_ART_PACK
#include "settings.h"    // SQW_STAR

#if SQW_STAR && SQW_ART_PACK
#define SQW_WEAR 1
#else
#define SQW_WEAR 0
#endif

#if SQW_WEAR
namespace Wear {
    constexpr uint8_t FRAMES = 13;
    struct Suit {
        uint8_t  id;
        uint16_t w, h;
        uint8_t  pal[32];         // RGB332: 0 clear, 1 his shades' glass, 2 its shine
        uint8_t  top[FRAMES];     // the row his hat's tip is on
        uint8_t  foot[FRAMES];    // how far his soles are above the last row
        const uint8_t* pix;       // FRAMES pictures of w x h, a color number each
    };
    void look();                  // the packs may have changed: find this one again
    void cardGone();
    bool ready();                 // the pack is here
    const Suit* get(uint8_t id);  // nullptr until it is unpacked; asks for it
    void tick();                  // the main loop: unpacks the one asked for
    bool loadFromMemory(const uint8_t* data, size_t len);   // tests and the emulator
}
#else
namespace Wear { inline void look() {} inline void cardGone() {} inline bool ready() { return false; } inline void tick() {} }
#endif
