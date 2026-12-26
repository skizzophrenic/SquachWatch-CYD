// SquachWatch-CYD — the decoded messages, kept instead of printed and
// forgotten.
//
// Until now a MeshCore GRP_TXT or a Meshtastic text frame went to the console
// as one line and nowhere else: the key opened it, the counter went up, the
// words were gone. The CHANS view can say that thirteen keys are held and how
// many frames each has opened, which is a list of locks and not a list of what
// came through them. This is the ring behind "tap a channel and read it".
//
// ONE RING, NOT ONE PER CHANNEL, and the reason is where the traffic is: a
// board can hold twenty-four MeshCore channels and thirty-four Meshtastic ones,
// and on a real band nearly everything arrives on one or two of them. Sixty
// per-channel rings would spend nearly all of their memory on channels that
// never say anything, and the quiet channel somebody actually wants to read
// would get the same three slots as the busy one. One ring, filtered on the way
// out, gives the quiet channel its messages for as long as CAP total messages
// take to arrive -- hours on a quiet band. The cost is the honest one and it is
// written down here: a busy channel does push a quiet channel's older messages
// out, and dropped() says how many have gone.
//
// WHAT IS NOT KEPT
//
//   A channel with no key opens nothing, so there is nothing to keep. Its row
//   in the CHANS view shows zero frames and this ring holds nothing for it;
//   that is not a bug to work around, it is what encryption is.
//
//   A MeshCore GRP_DATA is a frame the key DID open, carrying something that is
//   not text -- a position, a sensor reading, a binary payload this firmware
//   does not parse. It is counted where every opened frame is counted
//   (Lora::ChannelRow::frames) and it is not kept here, because a ring of
//   messages holding a row that says "12 bytes of something" is a ring with the
//   messages pushed out of it. The difference between ChannelRow::frames and
//   what this ring holds for that channel is the honest way for a view to say
//   "opened more than it could read".
//
//   A direct message between two MeshCore nodes never decrypts at all: it is
//   sealed to a key pair this board does not have half of.
//
// Standalone, and the store is handed in the way the survey's is, so a board
// with no PSRAM and no radio pays nothing for the file being compiled.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "lora_pkt.h"

namespace Lora {
namespace Msgs {

// How many messages are held, all channels together. 256 of them is 71,696
// bytes -- 70 kB, measured by test/lora_msgs_test.cpp printing bytesNeeded() --
// of the CrowPanel 7's 7.6 MB of PSRAM, and at the traffic this board sees on
// 869.618 -- a handful of GRP_TXT an hour outside a net -- it is a day's worth
// rather than an afternoon's. A view lists the newest first and scrolls.
static const uint16_t CAP = 256;

struct Msg {
    Proto    proto;
    // The DECODER'S own channel index, not a row in the CHANS view: the view's
    // rows are MeshCore's list and Meshtastic's flattened together and the
    // flattening changes as quiet presets start being listed.
    // Lora::channelRowKey() turns a tapped row into this pair.
    uint8_t  chan;
    // The network's OWN type byte for this message, so a view can label a line
    // rather than showing every kind of text as chat: Meshtastic's portnum
    // (Meshtastic::PORT_TEXT, or PORT_ALERT for a critical alert, which is text
    // and is worth reading and would otherwise be thrown away), and MeshCore's
    // frame type (MeshCore::TYPE_GRP_TXT -- the only one that reaches here).
    uint8_t  port;
    uint32_t ms;      // millis() at reception
    uint32_t epoch;   // the wall clock's second, or 0 when the clock was not trusted
    int16_t  rssi;    // dBm of the copy we heard -- see `direct`
    int8_t   snr4;    // SNR x 4
    // Repeaters this copy crossed, as far as the frame says. 0xFF means the
    // frame gave no way to tell -- a Meshtastic sender before firmware 2.3
    // sends no hop_start, so hops away is unknowable (include/lora_nodes.h).
    uint8_t  hops;
    // Whether the frame came off the transmitter of the station that sent it,
    // by the same per-network rule the node table uses (include/lora_nodes.h).
    // False means rssi and snr4 measure the last relay's link to here and say
    // nothing about how far away the sender is.
    bool     direct;
    // Who it says sent it.
    //
    // MeshCore: whatever came before ": " in the plaintext. CLAIMED, NOT
    // VERIFIED -- a group message carries no signature and the sender field is
    // a string the sender typed. Anyone on the channel can type anyone's name.
    // Meshtastic: the node number, or the short name once a NodeInfo has
    // arrived, which is the node's own claim about itself in the same way.
    char     sender[40];
    // Meshtastic's node number, so a view can reach the node row. Zero for
    // MeshCore, where a group message identifies its sender only by that
    // claimed string -- the frame's source hash is one byte of a public key
    // and naming a node from one byte is wrong most of the time
    // (include/lora_feed.h).
    uint64_t senderId;
    // 201 bytes: MeshCore's GroupText::text holds 160 and Meshtastic's text
    // 200, so nothing arrives truncated by this ring.
    char     text[201];
    // A Meshtastic direct message (chan == DM_CHAN): the other node in the
    // conversation, both ways -- the sender of one to us, the node one of
    // ours went to. 0 on a channel message.
    uint32_t peer;
    // One we sent (sender "YOU"), its packet id, and how it is doing: a
    // Lora::Dm::State, which the ACK moves on after the row is written.
    bool     mine;
    uint32_t pktId;
    uint8_t  dmState;
    // Came back from flash after a restart (the T-Deck keeps its chats; see
    // lora_chat_store.h). `ms` belongs to the boot that heard it, so it means
    // nothing until the clock is trusted and dateRestored() works it out
    // from `epoch`: SAVED_UNDATED until then (a view says "old"), SAVED_DATED
    // after. Never counted as unread: it was there before this boot.
    uint8_t  saved;
};
static const uint8_t SAVED_UNDATED = 1;
static const uint8_t SAVED_DATED   = 2;
// The chan of a direct message: no channel, the two nodes' own keys.
static const uint8_t DM_CHAN = 0xFF;

// Exactly what begin() wants, and the same contract as the survey's: until a
// block is handed over, note() is a no-op and every read is empty.
size_t bytesNeeded();
bool   begin(void* mem, size_t bytes);
bool   ready();

// One decoded message. Called from Lora::Nodes' decoders, which are the one
// place a frame off the air is decoded exactly once -- decode() also runs for
// every row the LIST and CHANS views redraw, so a call from a screen would
// record the refresh rate.
//
// `key` is the message's identity on the air, and a key already held from the
// last SEEN_MS is a copy, not a message: dropped. Both networks flood, so one
// message reaches here once from its sender and again from every relay in
// earshot -- and our OWN sends come back the same way, which is how a sent
// line used to show up twice in the chat (owners, 2026-10-14). 0 = no identity,
// never merged. meshtasticKey() and meshCoreKey() make them.
void note(Proto p, uint8_t chan, uint8_t port, const char* sender, uint64_t senderId, const char* text,
          const Packet& pk, uint32_t now, bool direct, uint8_t hops, uint32_t key = 0);
// Meshtastic: the sender's node number and its packet id, which every relay
// keeps. MeshCore: no id travels in a group message, so the sender's claimed
// name, its own timestamp and the text -- the same three every relay carries.
uint32_t meshtasticKey(uint32_t from, uint32_t packetId);
uint32_t meshCoreKey(const char* sender, const char* text, uint32_t timestamp);
static const uint32_t SEEN_MS = 10u * 60u * 1000u;

// A direct message, to us or from us; the conversation is `peer`'s. The
// same dedupe as note() by `key`.
void noteDm(uint32_t peer, bool mine, uint32_t pktId, uint8_t dmState, const char* sender, const char* text,
            const Packet& pk, uint32_t now, bool direct, uint8_t hops, uint32_t key,
            Proto p = Proto::MESHTASTIC);
// Our DM `pktId` has moved on (delivered, failed): its row's mark follows.
// Returns whether a row was found.
bool     setDmState(uint32_t pktId, uint8_t dmState);
// One conversation, newest first, as pageFor.
uint16_t countForPeer(uint32_t peer);
uint16_t pageForPeer(uint32_t peer, Msg* out, uint16_t cap, uint16_t from = 0);
// The nodes there are conversations with, the latest first, each once.
uint16_t dmPeers(uint32_t* out, uint16_t cap);

// A sender's name learned after its messages arrived (a Meshtastic NodeInfo
// comes every few hours): every held message from that network and sender id
// takes the new name. Returns how many rows changed.
uint16_t renameSender(Proto p, uint64_t senderId, const char* sender);

// How many are held in total, and how many have been pushed out since boot.
uint16_t count();
uint32_t total();
uint32_t dropped();
// Newest first, across every channel. False past the end.
bool     at(uint16_t idxFromNewest, Msg& out);

// The same, for one channel. `count` walks the whole ring, which is 256
// comparisons -- cheaper than a per-channel index and paid only when a view is
// open on a channel.
uint16_t countFor(Proto p, uint8_t chan);
bool     atFor(Proto p, uint8_t chan, uint16_t idxFromNewest, Msg& out);
// A page of one channel in one pass over the ring, newest first: the shape
// Lora::nodeSnapshot has, for the same reason -- a caller that draws fourteen
// rows should walk the ring once, not fourteen times, and on the device every
// one of those walks happens inside the sniffer's lock.
uint16_t pageFor(Proto p, uint8_t chan, Msg* out, uint16_t cap, uint16_t from = 0);

void clear();

// ---- kept across a restart --------------------------------------------------
// Bumped by everything that changes what a saved copy would hold: a new
// message, a DM's mark moving, a sender renamed, a clear. A saver compares
// it with the value it last wrote.
uint32_t rev();
// The ring as bytes, oldest first: what a saved copy holds. save() returns
// the length written, 0 when `cap` is short (saveBytesMax() is always
// enough). load() replaces the ring with a copy and refuses one written by a
// build whose Msg is a different size. Every loaded row is SAVED_UNDATED, a
// DM of ours still in flight is FAILED (its retries died with the old boot),
// and the dedupe memory and the dropped count start empty.
size_t   saveBytesMax();
size_t   save(uint8_t* out, size_t cap);
bool     load(const uint8_t* in, size_t len);
// How many rows the last load() brought back; 0 after a clear(). A view's
// unread count is what arrived since boot, so it takes these off.
uint16_t restored();
// Gives every SAVED_UNDATED row with a wall-clock stamp an `ms` that is the
// right age before `nowMs` (at most 40 days, where millis() arithmetic
// would wrap), and marks it SAVED_DATED. Returns how many changed.
uint16_t dateRestored(uint32_t nowEpoch, uint32_t nowMs);

}
}
