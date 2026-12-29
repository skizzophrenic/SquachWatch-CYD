#pragma once
// The pack shelf: art packs kept in the board's own flash, so a board with
// room to spare needs no SD card for them.
//
// The bigger boards' partition tables leave flash that no partition uses:
// 16 MB S3 boards stop at 0x840000, the C5's 16 MB table at 0xC20000, and
// the 8 MB table has a gap between app1 and the coredump. The black box
// (blackbox.cpp) and the T-Deck's saved LoRa chats (lora_chat_store.cpp)
// already live there at fixed addresses; the shelf is the next fixed range
// along. Nothing here is in a partition table, so the WiFi update leaves it
// alone and no board needs a USB reinstall for it. A full erase from the
// flasher does wipe it (ADD ART PACKS puts it back).
//
//   16 MB S3 table (partitions_twatch.csv; the Freenove 2.8in and 3.5in,
//   the T-Deck, Wio and MeowKit): 0x900000-0xC00000, 3 x 1 MB
//   16 MB C5 table (partitions_ota_16mb.csv): 0xC40000-0xF40000, 3 x 1 MB
//   8 MB table, Marauder V8: 0x730000-0x7F0000, 1 x 768 KB
//
// Each slot is a 4 KB label (name, length, CRC, a sequence number) and then
// the .PAK file itself. A new copy goes into a free slot and only gets its
// label once every byte is in and reads back right; the old copy's label is
// wiped after that, so a cable pulled half-way leaves the old pack as it was.
// (With one slot, the Marauder writes over its only copy.)
//
// The classic CYDs have no flash to spare and keep their packs on the card.
#include <stddef.h>
#include <stdint.h>
#include "alley_bg.h"

#if SQW_ART_PACK && defined(ARDUINO_ARCH_ESP32) && \
    (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(NMTECH28) || defined(CORES3) || defined(WS_S3_AMOLED175) || defined(M5TOUGH) || defined(FREENOVE_S3) || \
     defined(FREENOVE_S3_35) || defined(NM_CYD_C5) || defined(MARAUDER_V8))
#define SQW_PACK_SHELF 1
#else
#define SQW_PACK_SHELF 0
#endif

#if SQW_PACK_SHELF
namespace PackShelf {
    // The range is really free on this board: the chip is big enough and no
    // partition reaches into it. Checked once.
    bool ok();
    // The biggest file one slot takes.
    uint32_t maxSize();
    // The newest copy of NAME (no .PAK): its length and slot, 0 if none.
    uint32_t find(const char* name, int& slot);
    bool read(int slot, uint32_t off, void* dst, size_t n);
    // "[pack] has NAME.PAK <size> <body crc>" per pack, as ArtPacks::list.
    void list();

    // ---- writing one pack (one at a time) ----
    // Picks a slot for NAME and clears its label.
    bool begin(const char* name);
    // The next bytes of the file. Sectors are erased as the file reaches them.
    bool write(const uint8_t* p, size_t n);
    // The CRC-32 of everything written so far.
    uint32_t crc();
    // Reads it all back, labels it, and drops any older copy.
    bool commit();
    void abort();
}
#endif
