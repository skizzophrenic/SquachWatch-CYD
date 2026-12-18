// SquachWatch-CYD — 2.4 GHz LoRa and FLRC profiles. See the header.
#include "lora_lr2021_profiles.h"
#include "lora_crypto.h"
#include <stdio.h>
#include <string.h>

namespace Lr2021Hf {

const char* rejectName(Reject r) {
    switch (r) {
        case Reject::OK:         return "ok";
        case Reject::FREQ:       return "frequency";
        case Reject::BW:         return "bandwidth";
        case Reject::SF:         return "spreading factor";
        case Reject::CR:         return "coding rate";
        case Reject::INTERLEAVE: return "long interleave";
        case Reject::PREAMBLE:   return "preamble";
        case Reject::BITRATE:    return "bitrate";
        case Reject::FLRC_CR:    return "FLRC coding rate";
        case Reject::CRC:        return "CRC length";
        case Reject::PAYLOAD:    return "payload length";
        default:                 return "rejected";
    }
}

static const uint32_t BW_HZ[] = {
    31250u, 41670u, 62500u, 83340u, 101560u, 125000u,
    203125u, 250000u, 406250u, 500000u, 812500u, 1000000u,
};
static const uint16_t BR_KBPS[] = { 260, 325, 520, 650, 1040, 1300, 2080, 2600 };

bool loraBandwidthOk(uint32_t bwHz) {
    for (uint32_t b : BW_HZ) if (b == bwHz) return true;
    return false;
}
bool flrcBitrateOk(uint16_t kbps) {
    for (uint16_t b : BR_KBPS) if (b == kbps) return true;
    return false;
}
bool chipFrequencyOk(uint32_t freqHz) {
    return freqHz >= 2400000000u && freqHz <= 2500000000u;
}
bool ismChannelOk(uint32_t freqHz, uint32_t bwHz) {
    if (!bwHz || bwHz > freqHz) return false;
    const uint32_t half = bwHz / 2u;
    return freqHz - half >= 2400000000u && freqHz + half <= 2483500000u;
}

uint32_t meshtastic24SlotHz(const char* presetName, uint32_t bwHz) {
    // RadioInterface.cpp, the LORA_24 region: 2400.0 to 2483.5 MHz, spacing 0.
    // numChannels = floor((end - start) / bw), then
    // freq = start + bw/2 + (djb2(name) % numChannels) * bw.
    // US LongFast is the check that this is the firmware and not the rounded
    // helper: 902-928 at 250 kHz is 104 slots either way, 812.5 kHz is not.
    const uint32_t start = 2400000000u;
    const uint32_t end   = 2483500000u;
    if (!presetName || !bwHz || end <= start) return 0;
    const uint32_t num = (end - start) / bwHz;
    if (!num) return 0;
    const uint32_t slot = LoraCrypto::djb2(presetName) % num;
    return start + bwHz / 2u + slot * bwHz;
}

Reject validateLora24(const Lora24Spec& s) {
    if (!chipFrequencyOk(s.freqHz)) return Reject::FREQ;
    if (!loraBandwidthOk(s.bwHz)) return Reject::BW;
    if (s.sf < 5 || s.sf > 12) return Reject::SF;
    if (s.longInterleave) {
        // RadioLib::setCodingRate(..., true) accepts 4, 5, 6 and 8. 4/7 is not
        // a long-interleave rate on this chip, and 4/4 is uncoded.
        if (s.cr != 4 && s.cr != 5 && s.cr != 6 && s.cr != 8) return Reject::INTERLEAVE;
    } else if (s.cr < 5 || s.cr > 8) {
        return Reject::CR;
    }
    if (s.preamble < 6) return Reject::PREAMBLE;
    return Reject::OK;
}

Reject validateFlrc(const FlrcSpec& s) {
    if (!chipFrequencyOk(s.freqHz)) return Reject::FREQ;
    if (!flrcBitrateOk(s.bitrateKbps)) return Reject::BITRATE;
    if ((uint8_t)s.cr > (uint8_t)FlrcCr::TWO_THIRDS) return Reject::FLRC_CR;
    if (!s.preambleBits) return Reject::PREAMBLE;
    if (s.crcBytes == 1 || s.crcBytes > 4) return Reject::CRC;
    if (!s.variable && s.fixedLen == 0) return Reject::PAYLOAD;
    return Reject::OK;
}

uint32_t flrcTimeOnAirUs(uint16_t bitrateKbps, FlrcCr cr, uint16_t preambleBits,
                         uint8_t syncBytes, uint8_t payloadLen, uint8_t crcBytes,
                         bool variable) {
    if (!bitrateKbps) return 0;
    // LR2021::getTimeOnAir, the FLRC case, RadioLib 7.7.1. The preamble term
    // is (stored value + 1) * 4, which is how that function is written; the
    // argument beginFLRC calls "bits" is what gets stored.
    uint32_t uncoded = (uint32_t)(preambleBits + 1u) * 4u + 21u + (uint32_t)syncBytes * 8u;
    if (variable) uncoded += 16u;
    uint32_t coded = (uint32_t)payloadLen * 8u;
    const uint8_t crcCode = crcBytes ? (uint8_t)(crcBytes - 1u) : 0;
    if (crcCode) coded += (uint32_t)(crcCode + 1u) * 8u;
    if ((uint8_t)cr <= (uint8_t)FlrcCr::THREE_QUARTERS) coded += 6u;
    uint32_t scaled = coded;
    if (cr == FlrcCr::HALF) {
        coded += 6u;
        scaled = coded * 2u;
    } else if (cr == FlrcCr::THREE_QUARTERS) {
        coded += 6u;
        // (coded * 4 / 3) + 0.5, truncated, which rounds only when the
        // remainder is 2/3.
        const uint32_t num = coded * 4u;
        scaled = num / 3u;
        if (num % 3u == 2u) scaled++;
    } else if (cr == FlrcCr::TWO_THIRDS) {
        const uint32_t num = coded * 3u;
        scaled = num / 2u;
        if (num % 2u) scaled++;
    }
    return (uint32_t)(((uint64_t)(uncoded + scaled) * 1000ull) / bitrateKbps);
}

uint32_t elrsSyncWord(const uint8_t uid[6]) {
    if (!uid) return 0;
    return ((uint32_t)uid[3] << 24) | ((uint32_t)uid[4] << 16) |
           ((uint32_t)uid[5] << 8) | (uint32_t)uid[2];
}
uint16_t elrsCrcSeed(const uint8_t uid[6]) {
    if (!uid) return 0;
    return (uint16_t)(((uint16_t)uid[0] << 8) | uid[1]);
}

// RadioLib::beginFLRC writes {0x2D, 0x01, 0x4B, 0x1D} unless told otherwise.
static const uint32_t FLRC_SYNC_DEFAULT = 0x2D014B1Du;

static uint8_t  s_uid[6];
static bool     s_uidSet = false;

static int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
bool setElrsUidHex(const char* hex) {
    if (!hex) return false;
    uint8_t uid[6];
    for (int i = 0; i < 6; i++) {
        const int hi = hexNibble(hex[i * 2]);
        const int lo = hexNibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        uid[i] = (uint8_t)((hi << 4) | lo);
    }
    if (hex[12] != '\0') return false;
    memcpy(s_uid, uid, 6);
    s_uidSet = true;
    return true;
}
void clearElrsUid() { s_uidSet = false; memset(s_uid, 0, sizeof s_uid); }
bool elrsUidSet() { return s_uidSet; }
uint32_t elrsSyncNow() { return s_uidSet ? elrsSyncWord(s_uid) : FLRC_SYNC_DEFAULT; }

#if defined(LORA_LR2021_24GHZ) || defined(LORA_LR2021_FLRC)

static const uint32_t ELRS_HZ = 2440400000u;   // 2400.4 + 40 * 1 MHz, an on-grid dwell
static const uint32_t FLRC_HZ = 2440000000u;
static const uint32_t BW812   = 812500u;
static const uint32_t BW406   = 406250u;

struct Row {
    const char* name;
    Air         air;
    const char* mtPreset;     // non-null: frequency comes from meshtastic24SlotHz
    uint32_t    freqHz;        // used when mtPreset is null
    uint32_t    bwHz;
    uint16_t    bwKhz10;
    uint8_t     sf, cr, sync;
    uint16_t    preamble;
    uint8_t     flags;
    uint8_t     implicitLen;
    Lora::Proto hint;
    uint16_t    bitrateKbps;
    FlrcCr      flrcCr;
    Shape       shape;
    uint8_t     crcBytes;
    bool        variable;
    bool        elrsSync;      // take elrsSyncNow() instead of the default
};

static const Row ROWS[] = {
#if defined(LORA_LR2021_24GHZ)
    // Meshtastic LORA_24. Sync 0x2B, 16-symbol preamble, CRC on, explicit
    // header: the same packet the sub-GHz decoder already reads. Coding rate
    // is the preset's own (4/5 or 4/8), not long-interleaved.
    { "24 MT LongFast", Air::LORA24, "LongFast",     0, BW812, 8125, 11, 5, 0x2B, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::MESHTASTIC, 0, FlrcCr::HALF, Shape::NONE, 2, true,  false },
    { "24 MT MedFast",  Air::LORA24, "MediumFast",   0, BW812, 8125,  9, 5, 0x2B, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::MESHTASTIC, 0, FlrcCr::HALF, Shape::NONE, 2, true,  false },
    { "24 MT ShortF",   Air::LORA24, "ShortFast",    0, BW812, 8125,  7, 5, 0x2B, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::MESHTASTIC, 0, FlrcCr::HALF, Shape::NONE, 2, true,  false },
    { "24 MT ShortS",   Air::LORA24, "ShortSlow",    0, BW812, 8125,  8, 5, 0x2B, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::MESHTASTIC, 0, FlrcCr::HALF, Shape::NONE, 2, true,  false },
    { "24 MT MedSlow",  Air::LORA24, "MediumSlow",   0, BW812, 8125, 10, 5, 0x2B, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::MESHTASTIC, 0, FlrcCr::HALF, Shape::NONE, 2, true,  false },
    { "24 MT LongMod",  Air::LORA24, "LongModerate", 0, BW406, 4063, 11, 8, 0x2B, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::MESHTASTIC, 0, FlrcCr::HALF, Shape::NONE, 2, true,  false },
    { "24 MT LongSlow", Air::LORA24, "LongSlow",     0, BW406, 4063, 12, 8, 0x2B, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::MESHTASTIC, 0, FlrcCr::HALF, Shape::NONE, 2, true,  false },
    // ExpressLRS 2.4 GHz LoRa, current air-rate table: BW 812.5, long
    // interleave, CRC off (the frame carries its own), implicit length, sync
    // 0x12. One dwell at 2440.4 MHz. The link hops; this hears the hops that
    // land here. 500 Hz is OTA4 (8 bytes) at SF5 CR 4/6; 333 Hz full-res is
    // OTA8 (13 bytes).
    { "ELRS L500", Air::ELRS_LORA, nullptr, ELRS_HZ, BW812, 8125, 5, 6, 0x12, 12, Lora::PF_IMPLICIT | Lora::PF_HF,  8, Lora::Proto::UNKNOWN, 0, FlrcCr::HALF, Shape::NONE, 0, false, false },
    { "ELRS L333", Air::ELRS_LORA, nullptr, ELRS_HZ, BW812, 8125, 5, 8, 0x12, 12, Lora::PF_IMPLICIT | Lora::PF_HF, 13, Lora::Proto::UNKNOWN, 0, FlrcCr::HALF, Shape::NONE, 0, false, false },
    { "ELRS L250", Air::ELRS_LORA, nullptr, ELRS_HZ, BW812, 8125, 6, 8, 0x12, 14, Lora::PF_IMPLICIT | Lora::PF_HF,  8, Lora::Proto::UNKNOWN, 0, FlrcCr::HALF, Shape::NONE, 0, false, false },
    { "ELRS L150", Air::ELRS_LORA, nullptr, ELRS_HZ, BW812, 8125, 7, 8, 0x12, 12, Lora::PF_IMPLICIT | Lora::PF_HF,  8, Lora::Proto::UNKNOWN, 0, FlrcCr::HALF, Shape::NONE, 0, false, false },
    { "ELRS L50",  Air::ELRS_LORA, nullptr, ELRS_HZ, BW812, 8125, 8, 8, 0x12, 12, Lora::PF_IMPLICIT | Lora::PF_HF,  8, Lora::Proto::UNKNOWN, 0, FlrcCr::HALF, Shape::NONE, 0, false, false },
#endif
#if defined(LORA_LR2021_FLRC)
    // One row per octave of the bitrate list, at 2440 MHz, coding 2/3, BT 0.5,
    // 16-bit preamble, 2-byte CRC, variable length, RadioLib's sync word.
    // The other four bitrates are legal (flrcBitrateOk) and not given a row,
    // so a survey round stays short. Occupied bandwidth is what the datasheet
    // pairs with that bitrate, in the bw field, for the list and the ISM check.
    { "FLRC 260",  Air::FLRC, nullptr, FLRC_HZ, 444000u,  4440, 0, 0, 0x1D, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::UNKNOWN,  260, FlrcCr::TWO_THIRDS, Shape::BT_0_5, 2, true,  false },
    { "FLRC 650",  Air::FLRC, nullptr, FLRC_HZ, 888000u,  8880, 0, 0, 0x1D, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::UNKNOWN,  650, FlrcCr::TWO_THIRDS, Shape::BT_0_5, 2, true,  false },
    { "FLRC 1300", Air::FLRC, nullptr, FLRC_HZ, 1333000u, 13330, 0, 0, 0x1D, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::UNKNOWN, 1300, FlrcCr::TWO_THIRDS, Shape::BT_0_5, 2, true,  false },
    { "FLRC 2600", Air::FLRC, nullptr, FLRC_HZ, 2666000u, 26660, 0, 0, 0x1D, 16, Lora::PF_CRC | Lora::PF_HF, 0, Lora::Proto::UNKNOWN, 2600, FlrcCr::HALF,        Shape::BT_0_5, 2, true,  false },
    // ExpressLRS FLRC is 650 kbps, CR 1/2, BT 1.0, 32-bit preamble, implicit
    // 8 bytes, a 3-byte CRC. The sync word is the binding UID when one has
    // been set, and RadioLib's default until then.
    { "FLRC ELRS", Air::ELRS_FLRC, nullptr, ELRS_HZ, 888000u, 8880, 0, 0, 0x00, 32, Lora::PF_CRC | Lora::PF_IMPLICIT | Lora::PF_HF, 8, Lora::Proto::UNKNOWN, 650, FlrcCr::HALF, Shape::BT_1_0, 3, false, true },
#endif
};

static const uint8_t ROW_N = (uint8_t)(sizeof ROWS / sizeof ROWS[0]);
static Lora::Profile s_prof[sizeof ROWS / sizeof ROWS[0]];
static bool          s_ready = false;

static uint32_t rowFreq(const Row& r) {
    if (r.mtPreset) return meshtastic24SlotHz(r.mtPreset, r.bwHz);
    return r.freqHz;
}

static void build() {
    if (s_ready) return;
    for (uint8_t i = 0; i < ROW_N; i++) {
        const Row& r = ROWS[i];
        Lora::Profile p{};
        p.name        = r.name;
        p.freqHz      = rowFreq(r);
        p.bwKhz10     = r.bwKhz10;
        p.sf          = r.sf;
        p.cr          = r.cr;
        p.sync        = r.sync;
        p.preamble    = r.preamble;
        p.flags       = r.flags;
        p.implicitLen = r.implicitLen;
        p.hint        = r.hint;
        p.group       = Lora::PG_24GHZ;
        s_prof[i] = p;
    }
    s_ready = true;
}

uint8_t count() { build(); return ROW_N; }
const Lora::Profile& profile(uint8_t i) {
    build();
    if (!ROW_N) {
        static const Lora::Profile empty{ "none", 0, 0, 0, 0, 0, 0, 0, 0, Lora::Proto::UNKNOWN, 0 };
        return empty;
    }
    if (i >= ROW_N) i = 0;
    return s_prof[i];
}

static int rowIndex(const Lora::Profile& p) {
    build();
    for (uint8_t i = 0; i < ROW_N; i++) if (p.name && s_prof[i].name == p.name) return i;
    for (uint8_t i = 0; i < ROW_N; i++) if (p.name && strcmp(p.name, ROWS[i].name) == 0) return i;
    return -1;
}
bool isOurs(const Lora::Profile& p) { return rowIndex(p) >= 0; }

bool planFor(const Lora::Profile& p, Plan& out) {
    const int i = rowIndex(p);
    if (i < 0) return false;
    const Row& r = ROWS[i];
    out = Plan{};
    out.air            = r.air;
    out.freqHz         = s_prof[i].freqHz;
    out.bwHz           = r.bwHz;
    out.bwKhz10        = r.bwKhz10;
    out.sf             = r.sf;
    out.cr             = r.cr;
    out.longInterleave = r.air == Air::ELRS_LORA;
    out.preamble       = r.preamble;
    out.syncByte       = r.sync;
    out.bitrateKbps    = r.bitrateKbps;
    out.flrcCr         = r.flrcCr;
    out.shape          = r.shape;
    out.crcBytes       = r.crcBytes;
    out.variable       = r.variable;
    out.implicitLen    = r.implicitLen;
    out.crcOn          = (r.flags & Lora::PF_CRC) != 0;
    out.syncFromUid    = false;
    out.flrcSync       = FLRC_SYNC_DEFAULT;
    if (r.elrsSync) {
        out.syncFromUid = s_uidSet;
        out.flrcSync    = elrsSyncNow();
    }
    return true;
}

#else

uint8_t count() { return 0; }
const Lora::Profile& profile(uint8_t) {
    static const Lora::Profile empty{ "none", 0, 0, 0, 0, 0, 0, 0, 0, Lora::Proto::UNKNOWN, 0 };
    return empty;
}
bool isOurs(const Lora::Profile&) { return false; }
bool planFor(const Lora::Profile&, Plan&) { return false; }

#endif

static bool meshtasticHeader(const Lora::Packet& pk) {
    return pk.len >= 17 && (pk.data[8] | pk.data[9] | pk.data[10] | pk.data[11]) != 0;
}

bool describeBurst(const Lora::Packet& pk, Burst& out) {
    out = Burst{};
    if (!(pk.pflags & Lora::PF_HF)) return false;
    // The air is in the packet, not looked up by profile index, so a host
    // test does not need the band plan. sf 0 is FLRC (LoRa starts at SF5).
    // Implicit plus the private sync word is an ExpressLRS LoRa dwell; an
    // implicit FLRC row is the ExpressLRS FLRC dwell. Anything else 2.4 GHz
    // with sync 0x2B and a Meshtastic-sized header is Meshtastic.
    Air air = Air::LORA24;
    if (pk.sf == 0 && (pk.pflags & Lora::PF_IMPLICIT)) air = Air::ELRS_FLRC;
    else if (pk.sf == 0) air = Air::FLRC;
    else if ((pk.pflags & Lora::PF_IMPLICIT) && pk.sync == 0x12) air = Air::ELRS_LORA;

    if (air == Air::FLRC) {
        out.kind = BurstKind::FLRC;
        memcpy(out.label, "FLRC", 5);
        return true;
    }
    if (air == Air::ELRS_FLRC || air == Air::ELRS_LORA) {
        out.kind = BurstKind::ELRS;
        out.obfuscated = true;
        memcpy(out.label, "ELRS", 5);
        return true;
    }
    if (pk.sync == 0x2B && meshtasticHeader(pk)) {
        out.kind = BurstKind::MESHTASTIC;
        memcpy(out.label, "MT", 3);
        return true;
    }
    out.kind = BurstKind::LORA24;
    memcpy(out.label, "2.4", 4);
    return true;
}

bool burstSummary(const Lora::Packet& pk, char* out, size_t cap) {
    Burst b;
    if (!out || !cap || !describeBurst(pk, b)) return false;
    char hex[3 * 8 + 1];
    size_t o = 0;
    const uint8_t n = pk.len < 8 ? pk.len : 8;
    for (uint8_t i = 0; i < n; i++) o += (size_t)snprintf(hex + o, sizeof hex - o, "%02x ", pk.data[i]);
    if (o && hex[o - 1] == ' ') hex[o - 1] = '\0';
    const char* note = "";
    if (pk.flags & Lora::PK_CRC_ERR) note = b.obfuscated ? " crc (seed)" : " crc";
    else if (b.obfuscated) note = " obfuscated";
    snprintf(out, cap, "%-4s %3u B  %s%s", b.label, (unsigned)pk.len, hex, note);
    return true;
}

}
