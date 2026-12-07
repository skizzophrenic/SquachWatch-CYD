// SquachWatch-CYD — the LoRa chats, kept in flash across a restart (T-Deck).
//
// The message ring (lora_msgs.h) lives in PSRAM and a restart used to empty
// it: the names and the DM keys came back from NVS, the conversation did
// not. 256 messages are about 72 kB, four times what the whole NVS partition
// holds, so they go where the black box goes: flash that no partition claims.
// On the T-Deck's 16 MB chip the table ends at 0x840000 (partitions_twatch.csv)
// and everything after it is unused.
//
//   0x880000  4 slots x 80 kB = 320 kB, ending at 0x8D0000
//
// T-DECK ONLY at this address: the T-Watch S3 has the same table and puts
// its wardrive log in everything from 0x840000 to the end (wardrive.cpp).
//
// FOUR SLOTS, TAKEN IN TURN, so no one sector is erased every save. Each save
// goes to the slot after the last one, with a sequence number one higher;
// boot reads the highest-numbered slot whose checksum holds and falls back to
// the one before when it does not. The header is written LAST, so a save cut
// off by a power loss leaves a slot with no header, which boot skips.
//
// HOW OFTEN: lora_sniffer.cpp's chatSave() waits for 30 quiet seconds after
// the last change and leaves at least five minutes between saves. On a band
// that never goes quiet that is 288 saves a day over four slots, 72 erases a
// day for each sector, which a part rated for 100,000 takes for years. A
// normal day is a few saves.
//
// ONE SECTOR A STEP: an erase holds the flash cache off for ~45 ms, and the
// whole slot at once would freeze the screen for most of a second. step()
// erases and writes one 4 kB sector; the caller runs it once a loop pass.
//
// WIPED, NOT JUST FORGOTTEN: CLEAR CHATS, SAVE CHATS turned off and the PIN
// lock's wipe all erase every slot that holds anything. Who said what to
// whom is exactly what a duress wipe is for.
#pragma once
#include <stdint.h>
#include <stddef.h>

#if SQUACH_LORA && defined(TDECK_PLUS)
#define SQW_CHAT_SAVE 1
#else
#define SQW_CHAT_SAVE 0
#endif

#if SQW_CHAT_SAVE
namespace Lora {
namespace ChatStore {

// The region is ours: the chip is big enough and no partition overlaps it.
// Checked once; everything below is a no-op when it is not.
bool   available();
// The newest good copy, into `buf`. Returns its length, 0 for none.
size_t restore(uint8_t* buf, size_t cap);
// Starts a save of `len` bytes from `data`, which must stay put until
// busy() is false. False when one is already running or the region is off.
bool   begin(const uint8_t* data, size_t len);
bool   busy();
// One sector of the running save. Returns true on the step that finishes it
// (the header written), false otherwise. A flash error abandons the save.
bool   step();
// Drop a running save (its slot keeps no header, so boot skips it).
void   abort();
// Erase every slot holding anything. Blocks: up to ~1.5 s when all four do.
void   wipe();

}
}
#endif
