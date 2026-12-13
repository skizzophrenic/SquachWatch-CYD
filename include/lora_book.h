// SquachWatch-CYD — the LoRa address book in flash (T-Deck, Wio Tracker).
//
// Three lists used to live in NVS beside every other setting: the Meshtastic
// names (48 x 40 B), the Meshtastic DM keys (48 x 36 B) and the MeshCore
// contacts (32 x 64 B). Full, they take about 180 of the 504 entries the
// 20 kB NVS partition has, on top of the ~325 a classic CYD already uses,
// and NVS writes a new copy of a blob before it drops the old one. On a busy
// mesh that runs NVS out of room, and a full NVS fails a save without a
// sound: names, keys and contacts stop surviving a restart, and so does any
// setting changed after that. So the three go to flash no partition claims,
// like the black box and the saved chats.
//
//   0x840000  16 slots x 8 kB = 128 kB, ending at 0x860000
//
// That is the gap between the coredump (ends 0x840000) and the T-Deck's
// saved chats (0x880000); the Wio does not use the chats' space at all. NOT
// the T-Watch S3: its wardrive log takes everything from 0x840000 to the
// end, so the watch keeps these in NVS as before.
//
// ONE RECORD, ALL THREE LISTS: [tag][len lo][len hi][bytes] for 'N' names,
// 'K' DM keys and 'C' contacts. A record without a tag means that list is
// empty. Once a record exists the NVS copies are not read again; the first
// good save deletes them.
//
// SIXTEEN SLOTS TAKEN IN TURN, the header written LAST, the highest good
// sequence number wins: the chats' scheme (lora_chat_store.h). A save is at
// most every five minutes (lora_sniffer.cpp), so a band that never goes
// quiet costs each sector 18 erases a day.
//
// A save erases two sectors in one go, about 90 ms with the flash cache off.
// Five minutes apart, that is one late frame, not a stutter.
//
// WIPED with everything else: the PIN lock's wipe calls wipe(), which erases
// every slot that holds anything.
#pragma once
#include <stdint.h>
#include <stddef.h>

#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
#define SQW_LORA_BOOK 1
#else
#define SQW_LORA_BOOK 0
#endif

#if SQW_LORA_BOOK
namespace Lora {
namespace Book {

// The region is ours: the chip reaches past it and no partition overlaps it.
bool   available();
// The newest good record into `buf`; its length, 0 for none.
size_t restore(uint8_t* buf, size_t cap);
// Writes `len` bytes as the newest record. False on a flash error or when
// the region is off; the caller then keeps NVS.
bool   save(const uint8_t* data, size_t len);
// Erases every slot that holds anything.
void   wipe();
// The biggest record a slot holds.
size_t capacity();

}  // namespace Book
}  // namespace Lora
#endif
