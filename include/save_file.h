// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// The save on the SD card: what goes in it, and what the file looks like.
//
// Settings and unlocks live in the board's own settings store, and some
// people swap firmware often (Launcher), or erase the board: then all of it
// is gone. sd_save.cpp keeps a copy on the card; this is the part with no
// hardware in it, so the tests can run it.
//
// A LIST OF WHAT GOES IN, never of what stays out. The store is shared: the
// WiFi driver, Launcher and whatever other firmware ran here keep things in
// it too, and a new secret must not end up on a card because nobody thought
// to leave it out. Never in it: any key, PIN or WiFi password
// older firmware kept.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace SaveFile {

enum class Keep : uint8_t {
    NO,
    YES,
    SAME_BOARD,   // the touch setup and how the panel is wired: only ever back onto the board it came from
};
Keep rule(const char* ns, const char* key);

struct __attribute__((packed)) Head {
    char     magic[8];      // "SQWSAVE1"
    uint32_t board;         // a hash of the chip's own number
    char     env[24];       // which board's firmware wrote it
    char     version[16];
    char     day[8];        // "DEC 26", or empty when the clock was not to be trusted
    uint32_t epoch;         // 0: the same
    uint32_t boots;
    uint16_t outfits;
    uint16_t entries;
    uint32_t bytes;         // of entries, after this
    uint32_t mark;          // the same for the same contents in any order (mark())
    uint32_t crc;           // of the entries as written
    uint32_t headCrc;       // of everything above
};

struct Entry {
    uint8_t        type;    // nvs_type_t
    const char*    ns;
    const char*    key;
    const uint8_t* data;
    uint16_t       len;
};

static const uint16_t DATA_MAX  = 4000;             // the settings store's own limit for one value
static const uint8_t  NAME_MAX_ = 15;               // and for a name
static const uint8_t  LEAD      = 5;                // type, the two names' lengths, the value's length
static const uint16_t PRE_MAX   = LEAD + 2 * NAME_MAX_;

uint32_t crc32(uint32_t c, const void* p, size_t n);   // start with 0; feed the result back in

// One entry's part of the mark: add them all up.
uint32_t mark(const Entry& e);

// What goes before the value in the file. Returns its length, 0 for an entry
// that cannot be written.
uint16_t pack(const Entry& e, uint8_t out[PRE_MAX]);

// The other way round. lead(): the first LEAD bytes; false when they make no
// sense. names(): the bytes that follow them, into two strings.
struct Lead { uint8_t type, nsLen, keyLen; uint16_t len; };
bool lead(const uint8_t in[LEAD], Lead& l);
void names(const Lead& l, const uint8_t* in, char ns[NAME_MAX_ + 1], char key[NAME_MAX_ + 1]);

void seal(Head& h);          // magic and headCrc, last of all
bool good(const Head& h);

uint32_t hashChip(uint64_t mac);

}  // namespace SaveFile
