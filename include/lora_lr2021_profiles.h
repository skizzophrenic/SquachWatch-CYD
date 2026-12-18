// SquachWatch-CYD — 2.4 GHz LoRa and FLRC on a Semtech LR2021.
//
// The sub-GHz profile table does not know about these modems. This file is
// the whole of that knowledge the host tests can see: which rows exist, which
// numbers RadioLib 7.7.1 will accept, how long an FLRC burst is on the air,
// and what a captured payload should be called. The SPI that programs the
// chip lives in lora_lr2021_modem.cpp and is not part of a host build.
//
// Nothing in here is compiled into an SX1262 or SX1276 image unless that
// image was built with the flags below. The rows are appended after the band
// plan, so every existing profile index stays where it was.
#pragma once
#include "lora_pkt.h"
#include <stddef.h>

namespace Lr2021Hf {

// -DLORA_LR2021_24GHZ adds the 2.4 GHz LoRa rows. -DLORA_LR2021_FLRC adds the
// FLRC rows. Either one is meaningful; env:lr2021 defines both. The chip
// itself still has to be an LR2021 (LORA_LR2021): an SX1262 cannot tune here.

enum class Air : uint8_t {
    LORA24 = 1,    // explicit-header LoRa at 2.4 GHz (Meshtastic LORA_24)
    ELRS_LORA,     // ExpressLRS 2.4 GHz LoRa: implicit, long interleave
    FLRC,          // variable-length FLRC, RadioLib's own sync word
    ELRS_FLRC,     // ExpressLRS FLRC: implicit 8 bytes, binding-phrase sync
};

// RadioLib's FLRC coding-rate field, same values as RADIOLIB_LR2021_FLRC_CR_*.
enum class FlrcCr : uint8_t {
    HALF = 0,         // 1/2
    THREE_QUARTERS,   // 3/4
    UNCODED,          // 1/1
    TWO_THIRDS,       // 2/3
};

enum class Shape : uint8_t { NONE = 0, BT_0_3, BT_0_5, BT_0_7, BT_1_0 };

enum class Reject : uint8_t {
    OK = 0,
    FREQ,
    BW,
    SF,
    CR,
    INTERLEAVE,
    PREAMBLE,
    BITRATE,
    FLRC_CR,
    CRC,
    PAYLOAD,
};
const char* rejectName(Reject r);

// How many extra rows this build has, and one of them. profile() is clamped.
uint8_t            count();
const Lora::Profile& profile(uint8_t i);

// True when `p` is one of those rows (name match), not merely any PF_HF.
bool isOurs(const Lora::Profile& p);

// What the modem has to be told, for a row of ours. False otherwise.
struct Plan {
    Air      air;
    uint32_t freqHz;
    uint32_t bwHz;           // exact LoRa bandwidth; 0 for FLRC
    uint16_t bwKhz10;        // the Profile field, which is 100 Hz units
    uint8_t  sf;
    uint8_t  cr;             // LoRa denominator, 4..8
    bool     longInterleave;
    uint16_t preamble;       // LoRa symbols, or FLRC preamble bits
    uint8_t  syncByte;       // the one byte a LoRa profile carries
    uint32_t flrcSync;       // the four-byte FLRC sync actually programmed
    bool     syncFromUid;   // flrcSync came from setElrsUid, not the default
    uint16_t bitrateKbps;
    FlrcCr   flrcCr;
    Shape    shape;
    uint8_t  crcBytes;       // 0, 2, 3 or 4 (RadioLib rejects a 1-byte FLRC CRC)
    bool     variable;       // variable length; otherwise implicitLen
    uint8_t  implicitLen;
    bool     crcOn;
};
bool planFor(const Lora::Profile& p, Plan& out);

// Meshtastic's on-air slot for a 2.4 GHz preset name ("LongFast", ...).
// Bandwidth in Hz. This is the firmware's floor division, which is what a
// node transmits. Lora::meshtasticSlotHz rounds instead, and for an 812.5 kHz
// channel those two counts disagree (102 slots against 103), so a 2.4 GHz
// row must not be built from that helper. docs/LR2021_24GHZ_FLRC.md.
uint32_t meshtastic24SlotHz(const char* presetName, uint32_t bwHz);

// RadioLib 7.7.1's LoRa bandwidth list, in Hz. 1.625 MHz is what an SX1280
// calls ShortTurbo at 2.4 GHz; this library does not offer it on the LR2021.
bool loraBandwidthOk(uint32_t bwHz);
// 2400.0 to 2500.0 MHz, the chip's high band. ISM use of a row is tighter
// (the occupied channel inside 2400.0-2483.5) and is checked separately.
bool chipFrequencyOk(uint32_t freqHz);
bool ismChannelOk(uint32_t freqHz, uint32_t bwHz);

struct Lora24Spec {
    uint32_t freqHz;
    uint32_t bwHz;
    uint8_t  sf;
    uint8_t  cr;
    bool     longInterleave;
    uint16_t preamble;
};
Reject validateLora24(const Lora24Spec& s);

struct FlrcSpec {
    uint32_t freqHz;
    uint16_t bitrateKbps;
    FlrcCr   cr;
    uint16_t preambleBits;
    uint8_t  crcBytes;
    bool     variable;
    uint8_t  fixedLen;
};
Reject validateFlrc(const FlrcSpec& s);
bool   flrcBitrateOk(uint16_t kbps);

// RadioLib 7.7.1 LR2021::getTimeOnAir for FLRC, in microseconds, truncated
// the way that float is stored in an integer. `preambleBits` is the value
// passed to beginFLRC, and the library expands it as (preamble+1)*4 bits
// before adding the sync word. crcBytes is 0, 2, 3 or 4.
uint32_t flrcTimeOnAirUs(uint16_t bitrateKbps, FlrcCr cr, uint16_t preambleBits,
                         uint8_t syncBytes, uint8_t payloadLen, uint8_t crcBytes,
                         bool variable);

// ExpressLRS builds the FLRC sync word and the CRC seed from the 6-byte UID
// of the binding phrase (UID[3], UID[4], UID[5], UID[2] in that order). The
// seed is recorded for the tests; RadioLib 7.7.1's FLRC CRC call does not
// take one, so a bound link's CRC will not match. See the doc.
uint32_t elrsSyncWord(const uint8_t uid[6]);
uint16_t elrsCrcSeed(const uint8_t uid[6]);
// 12 hex digits, no separators. False leaves the previous UID alone.
bool     setElrsUidHex(const char* hex);
void     clearElrsUid();
bool     elrsUidSet();
// The sync word the next ELRS FLRC apply() will program.
uint32_t elrsSyncNow();

// What a captured payload is, once the radio was on one of these rows.
enum class BurstKind : uint8_t {
    NONE = 0,
    LORA24,       // 2.4 GHz LoRa, and not a Meshtastic header
    MESHTASTIC,   // the same 16-byte header the sub-GHz decoder already owns
    FLRC,
    ELRS,         // implicit ELRS-shaped burst; the bytes are obfuscated
};

struct Burst {
    BurstKind kind;
    char      label[8];     // "2.4", "MT", "FLRC", "ELRS"
    bool      obfuscated;   // ELRS: do not read the low bits as a packet type
};

// False when `pk` was not heard on one of these rows.
bool describeBurst(const Lora::Packet& pk, Burst& out);
// One line for the sniffer's summary, including a CRC-failed frame (those
// never reach a decoder). False when describeBurst is.
bool burstSummary(const Lora::Packet& pk, char* out, size_t cap);

}
