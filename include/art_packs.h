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
// Only on the boards that read packs (SQW_ART_PACK, include/alley_bg.h);
// the others answer that they have none. A locked board takes no console
// commands at all (clock.cpp).
#include <stdint.h>

namespace ArtPacks {
    void list();
    bool put(const char* name, uint32_t size, uint32_t crc);
}
