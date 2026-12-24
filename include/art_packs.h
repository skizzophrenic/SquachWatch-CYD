#pragma once
// Art packs on the SD card (packs/<name>/<NAME>.PAK, built by
// tools/make_pack.py): putting them there without a card reader.
//
// The flasher page's ADD ART PACKS button (and tools/put_pack.py) talk to
// the board over the USB cable:
//
//   PACK LS                       -> "[pack] has NAME.PAK <size> <crc hex>" per
//                                    pack, then "[pack] ls end"
//   PACK PUT <NAME> <size> <crc>  -> "[pack] put ready", then the file in
//                                    256-byte blocks, each answered "[pk]";
//                                    "[pack] put done" or "[pack] put failed: why"
//
// NAME is the file's name without .PAK: 1-8 of A-Z 0-9 _, so a command can
// only ever write a pack into /packs/, nothing else on the card. <crc> is
// the CRC-32 of the whole file, in hex. The file lands as NAME.NEW and only
// replaces NAME.PAK once it all arrived and matched, so a cable pulled
// half-way leaves the old pack as it was.
//
// On the boards with flash to spare (SQW_PACK_SHELF, include/pack_shelf.h)
// the same commands write the board's own flash instead of the card, and a
// card is not needed; NAME.NEW and the swap become the shelf's free slot and
// its label.
//
// Only on the boards that read packs (SQW_ART_PACK, include/alley_bg.h);
// the others answer that they have none. A locked board takes no console
// commands at all (clock.cpp).
#include <stdint.h>

//
// OVER WIFI. The WiFi update (UPDATE FIRMWARE > WIFI, ota_wifi.cpp) also
// reads packs/packs.json from the site after its firmware check and fetches
// any pack the card lacks or has an older copy of, with the calls below. It
// writes NAME.NEW from its own task; the swap into NAME.PAK happens in the
// main loop (tick()), where the packs reading the card can let go of it first.
#include <stddef.h>

namespace ArtPacks {
    void list();
    bool put(const char* name, uint32_t size, uint32_t crc);
    // SQUACHWATCH THEATER's films and riff files, the same way, into
    // /theater/ on the card (include/theater.h; tools/theater/put_reel.py):
    //   THEATER PUT <name> <size> <crc>  -> "[theater] put ready", 256-byte
    //                                       blocks answered "[pk]", then
    //                                       "[theater] put done" or "... failed: why"
    //   THEATER LS                       -> "[theater] has <name> <size>" each, "[theater] ls end"
    // <name> is 1-40 of a-z 0-9 _ - and ends .sqr or .txt: nothing but
    // /theater/ can be written. Lands as <name>.new, renamed once it matched.
    //   THEATER PUT <name> <size> <crc> FAST: the same, with a big receive buffer
    //   for the copy; "put ready <n>" says how many blocks the PC may send ahead.
    bool putTheater(const char* name, uint32_t size, uint32_t crc, bool fast = false);
    void listTheater();
    // A film off the card ("bumpers/NAME" for a bumper): THEATER RM.
    bool rmTheater(const char* name);
    // THEATER END, after the last file: "[theater] end", and a restart if a
    // FAST copy's lent frame memory could not come back.
    void endTheater();

    // ---- the WiFi update's side, from its own task ----
    // A card is in and mounted.
    bool cardIn();
    // The CRC in NAME.PAK's header (what packs.json calls body_crc), 0 when
    // the card has no such pack.
    uint32_t onCard(const char* name);
    // NAME.NEW open for writing: a file descriptor, or -1.
    int  newFile(const char* name);
    bool write(int fd, const uint8_t* p, size_t n);
    // Closes the file. ok: hands NAME.NEW to the main loop to put in place of
    // NAME.PAK and waits for it (true once it is there). Not ok: deletes it.
    bool finish(int fd, const char* name, bool ok);
    // The main loop, every pass: does a swap finish() is waiting on.
    void tick();
}
