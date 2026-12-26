// SquachWatch-CYD -- the shelf: the show's faces, the boot intro's poses and
// Kittens, packed into one block (tools/gen_art_shelf.py).
//
// The classic 4 MB boards run out of room in SquachWatch's own slot long
// before the updater's is full. So there the updater carries the shelf, and
// SquachWatch reads it where it lies, in flash: about 133 KB back, no RAM.
// Every other board carries it itself. The two are read the same way.
#pragma once
#include <stdint.h>
#include "art_shelf_index.h"

namespace Shelf {
// The block, or null: not looked for yet, or not in this board's updater.
// Anything drawn from it copes with null (the show's words fall back to the
// plain face, the boot starts without its intro).
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
#define SHELF_CAN_MISS 1
extern const uint8_t* g_base;
#elif !defined(ARDUINO_ARCH_ESP32)
#define SHELF_CAN_MISS 1      // the emulator: SQUACHSIM_NOSHELF shows the show without it
extern const uint8_t* g_base;
#else
extern const uint8_t* const g_base;
#endif
// Finds the block and checks it, the first time; true when it can be used.
bool ready();
// Let go of it: writing, the updater is about to be rewritten (and nobody
// may look for the block until it is done); otherwise it just was.
void forget(bool writing = false);

#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
// A block in the updater's flash: `magic` (8 letters), the hash of all after
// the 16-byte header, and the size. Its place is kept under `key`, so the
// search is a one-off after each new updater. Mapped for good, or null.
const uint8_t* findInUpdater(const char* magic, uint32_t hash, uint32_t size, const char* key);
#endif
}  // namespace Shelf
