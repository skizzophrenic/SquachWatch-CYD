// SquachWatch-CYD — the receive profiles. See include/lora_profiles.h and
// docs/LORA.md section 4 for where each number comes from.
#include "lora_profiles.h"
#include "lora_crypto.h"
#include <stdio.h>
#include <stdlib.h>

namespace Lora {

// name, freq, bw(x100Hz), sf, cr, sync, preamble, flags, implicitLen, hint, group
static const Profile PROFILES_EU[] = {
    // ---- Meshtastic and MeshCore on 869 MHz: what Germany actually runs ----
    // Every 250 kHz Meshtastic preset in EU_868 lands on 869.525; the SF is
    // what tells LongFast, MediumFast and ShortSlow apart.
    { "MT LongFast",    869525000, 2500, 11, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    { "MT MediumFast",  869525000, 2500,  9, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    { "MT ShortSlow",   869525000, 2500,  8, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    // MeshCore's EU/UK Narrow: SF8 at 62.5 kHz, 32-symbol preamble since 1.16.
    { "MC EU Narrow",   869618000,  625,  8, 8, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_EU },
    // The old MeshCore EU preset: the same PHY as LongFast, only the sync word differs.
    { "MC EU old",      869525000, 2500, 11, 5, 0x12, 16, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_EU },
    { "MT NarrowSlow",  869442000,  625,  8, 6, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    // NarrowFast (2.8, EU_N_868): NarrowSlow's slot at SF7. Slot 1 is
    // 869.4 + 0.03125 + 0.0104 padding = 869.44165 MHz, well inside the
    // radio's tolerance of 869.442. What Norway's mesh moved to in Oct 2026.
    { "MT NarrowFast",  869442000,  625,  7, 6, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    { "MT LongSlow",    869462500, 1250, 12, 8, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    { "MT LongMod",     869587500, 1250, 11, 8, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    { "MT MediumSlow",  869525000, 2500, 10, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    { "MT ShortFast",   869525000, 2500,  7, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_EU },
    { "MC CZ Narrow",   869432000,  625,  7, 5, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_EU },

    // ---- LoRaWAN EU868 ------------------------------------------------------
    // Uplinks: sync 0x34, CRC on, normal IQ. One channel and one SF at a
    // time; the three mandatory channels first, the TTN five after.
    { "WAN 868.1 SF7",  868100000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 868.1 SF12", 868100000, 1250, 12, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 868.3 SF7",  868300000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 868.5 SF7",  868500000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 868.1 SF9",  868100000, 1250,  9, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 868.3 SF12", 868300000, 1250, 12, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 868.5 SF12", 868500000, 1250, 12, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 867.1 SF7",  867100000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 867.3 SF7",  867300000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 867.5 SF7",  867500000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 867.7 SF7",  867700000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 867.9 SF7",  867900000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    // RX2 downlinks: inverted IQ, no CRC, 10-symbol preamble. TTN uses SF9
    // here, the spec (and Helium) SF12.
    { "WAN RX2 SF9",    869525000, 1250,  9, 5, 0x34, 10, PF_INVERT,       0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN RX2 SF12",   869525000, 1250, 12, 5, 0x34, 10, PF_INVERT,       0, Proto::LORAWAN,    PG_LORAWAN },
    // The Class B beacon: implicit header, 17 bytes, no CRC, every 128 s.
    { "WAN Beacon",     869525000, 1250,  9, 5, 0x34, 10, PF_IMPLICIT,    17, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 868.3 SF7B", 868300000, 2500,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN }, // DR6

    // ---- Aviation -------------------------------------------------------------
    { "FANET",          868200000, 2500,  7, 5, 0xF1,  8, PF_CRC,          0, Proto::FANET,      PG_AIR },

    // ---- 433 MHz: the amateur allocations and the 433 mesh presets ---------
    // Below the module's band. It hears strong signals here and nothing else,
    // and it must never transmit here; see docs/LORA.md section 1.
    { "APRS 433.775",   433775000, 1250, 12, 5, 0x12,  8, PF_CRC|PF_HAM|PF_433, 0, Proto::APRS,    PG_HAM_433 },
    { "APRS 433.900",   433900000, 1250, 12, 5, 0x12,  8, PF_CRC|PF_HAM|PF_433, 0, Proto::APRS,    PG_HAM_433 },
    { "MeshCom",        433175000, 2500, 11, 6, 0x2B, 32, PF_CRC|PF_HAM|PF_433, 0, Proto::MESHCOM, PG_HAM_433 },
    { "MT EU433 LF",    433875000, 2500, 11, 5, 0x2B, 16, PF_CRC|PF_433,   0, Proto::MESHTASTIC, PG_HAM_433 },
    { "MT 70cm Narrow", 433650000,  625,  8, 6, 0x2B, 16, PF_CRC|PF_HAM|PF_433, 0, Proto::MESHTASTIC, PG_HAM_433 },
    { "MC EU433 Nrw",   433650000,  625,  8, 8, 0x12, 32, PF_CRC|PF_433,   0, Proto::MESHCORE,   PG_HAM_433 },
    { "MC EU433 LR",    433650000, 2500, 11, 5, 0x12, 16, PF_CRC|PF_433,   0, Proto::MESHCORE,   PG_HAM_433 },
    { "MT 434.100",     434100000, 1250, 11, 8, 0x2B, 16, PF_CRC|PF_HAM|PF_433, 0, Proto::MESHTASTIC, PG_HAM_433 }, // DARC band plan

    // ---- Other ---------------------------------------------------------------
    { "RadioLib dflt",  434000000, 1250,  9, 7, 0x12,  8, PF_CRC|PF_433,   0, Proto::UNKNOWN,    PG_OTHER },
    { "Heltec demo",    868000000, 1250,  7, 5, 0x12,  8, PF_CRC,          0, Proto::UNKNOWN,    PG_OTHER },
    { "LoRaMesher",     869900000, 1250,  7, 5, 0x14,  8, PF_CRC,          0, Proto::UNKNOWN,    PG_OTHER },
    { "RNode 867.2",    867200000, 1250,  8, 5, 0x12, 18, PF_CRC,          0, Proto::RETICULUM,  PG_OTHER },
    { "MT LiteFast",    866300000, 1250,  9, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_OTHER },
    { "TS011 WOR",      865100000, 1250,  9, 5, 0x34,  8, PF_CRC|PF_INVERT, 0, Proto::LORAWAN,   PG_OTHER },
};

// The Americas: the 902-928 MHz ISM band. Meshtastic's US presets sit where
// its slot rule puts each preset's own name (meshtasticSlotHz(), checked
// against LongFast's well-known 906.875); MeshCore's US/Canada preset;
// LoRaWAN US915 sub-band 2, the one TTN and Helium use, uplinks and
// downlinks. The 433 rows are the same amateur allocations as the EU table.
static const Profile PROFILES_US[] = {
    { "MT LongFast",    906875000, 2500, 11, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MC US",          910525000,  625,  7, 5, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_US },
    { "MT MediumFast",  913125000, 2500,  9, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT MediumSlow",  914875000, 2500, 10, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT MediumTurbo", 925250000, 5000,  9, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT ShortFast",   918875000, 2500,  7, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT ShortSlow",   920625000, 2500,  8, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT ShortTurbo",  926750000, 5000,  7, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT LongSlow",    905312500, 1250, 12, 8, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT LongMod",     912812500, 1250, 11, 8, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT LongTurbo",   908750000, 5000, 11, 8, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },

    // ---- LoRaWAN US915, sub-band 2 ---------------------------------------------
    { "WAN 903.9 SF7",  903900000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 903.9 SF10", 903900000, 1250, 10, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 904.1 SF7",  904100000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 904.3 SF7",  904300000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 904.5 SF7",  904500000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 904.7 SF7",  904700000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 904.9 SF7",  904900000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 905.1 SF7",  905100000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 905.3 SF7",  905300000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 904.6 SF8W", 904600000, 5000,  8, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN }, // DR4, 500 kHz
    // Downlinks: 500 kHz, inverted IQ, no CRC. RX2 is 923.3 at SF12.
    { "WAN RX2 SF12",   923300000, 5000, 12, 5, 0x34,  8, PF_INVERT,       0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN DN 923.9",   923900000, 5000,  9, 5, 0x34,  8, PF_INVERT,       0, Proto::LORAWAN,    PG_LORAWAN },

    // ---- 433 MHz: the amateur allocations, as in the EU table -------------------
    { "APRS 433.775",   433775000, 1250, 12, 5, 0x12,  8, PF_CRC|PF_HAM|PF_433, 0, Proto::APRS,    PG_HAM_433 },
    { "MT 70cm Narrow", 433650000,  625,  8, 6, 0x2B, 16, PF_CRC|PF_HAM|PF_433, 0, Proto::MESHTASTIC, PG_HAM_433 },
};

// Australia and New Zealand: 915-928 MHz (#129). Meshtastic's ANZ region is
// 915-928, so its slot rule lands each preset somewhere else than in the US
// (LongFast slot 20 = 919.875; the two plans agree only where the slot
// numbers happen to). MeshCore's Australian presets as its app lists them,
// Mid first. LoRaWAN AU915 sub-band 2, the one TTN uses: the US plan's
// channel grid moved up to 915.2, with the same downlinks.
static const Profile PROFILES_AU[] = {
    { "MT LongFast",    919875000, 2500, 11, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MC AU Mid",      915075000, 1250,  9, 5, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_US },
    { "MT MediumFast",  926125000, 2500,  9, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT MediumSlow",  927875000, 2500, 10, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT ShortFast",   918875000, 2500,  7, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT ShortSlow",   920625000, 2500,  8, 5, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT LongSlow",    918312500, 1250, 12, 8, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MT LongMod",     925812500, 1250, 11, 8, 0x2B, 16, PF_CRC,          0, Proto::MESHTASTIC, PG_MESH_US },
    { "MC AU Narrow",   916575000,  625,  7, 8, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_US },
    { "MC AU Wide",     915800000, 2500, 11, 5, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_US },
    { "MC AU SA/WA/Q",  923125000,  625,  8, 8, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_US },
    { "MC AU Legacy",   915800000, 2500, 10, 5, 0x12, 32, PF_CRC,          0, Proto::MESHCORE,   PG_MESH_US },

    // ---- LoRaWAN AU915, sub-band 2 ---------------------------------------------
    { "WAN 916.8 SF7",  916800000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 916.8 SF10", 916800000, 1250, 10, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 917.0 SF7",  917000000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 917.2 SF7",  917200000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 917.4 SF7",  917400000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 917.6 SF7",  917600000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 917.8 SF7",  917800000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 918.0 SF7",  918000000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 918.2 SF7",  918200000, 1250,  7, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN 917.5 SF8W", 917500000, 5000,  8, 5, 0x34,  8, PF_CRC,          0, Proto::LORAWAN,    PG_LORAWAN }, // 500 kHz
    // Downlinks: 500 kHz, inverted IQ, no CRC. RX2 is 923.3 at SF12.
    { "WAN RX2 SF12",   923300000, 5000, 12, 5, 0x34,  8, PF_INVERT,       0, Proto::LORAWAN,    PG_LORAWAN },
    { "WAN DN 923.9",   923900000, 5000,  9, 5, 0x34,  8, PF_INVERT,       0, Proto::LORAWAN,    PG_LORAWAN },

    // ---- 433 MHz: the amateur allocations, as in the other tables ---------------
    { "APRS 433.775",   433775000, 1250, 12, 5, 0x12,  8, PF_CRC|PF_HAM|PF_433, 0, Proto::APRS,    PG_HAM_433 },
    { "MT 70cm Narrow", 433650000,  625,  8, 6, 0x2B, 16, PF_CRC|PF_HAM|PF_433, 0, Proto::MESHTASTIC, PG_HAM_433 },
};

// Taiwan uses explicit Meshtastic slot 1 for MediumFast (920 MHz + half the bandwidth).
static const Profile PROFILES_TW[] = {
    { "MT MediumFast", 920125000, 2500, 9, 5, 0x2B, 16, PF_CRC, 0, Proto::MESHTASTIC, PG_MESH_US },
};

// Japan (upstream issue #192): Meshtastic's JP plan is 920.5-923.5 MHz at
// 13 dBm (RadioInterface.cpp's RDEF(JP, ...)); LongFast's slot there is
// djb2("LongFast") % 12 = 11: 920.5 + 0.125 + 11 x 0.25 = 923.375 MHz.
// Meshtastic only, like Taiwan: MeshCore has no Japan preset to match.
static const Profile PROFILES_JP[] = {
    { "MT LongFast", 923375000, 2500, 11, 5, 0x2B, 16, PF_CRC, 0, Proto::MESHTASTIC, PG_MESH_US },
};

static const Profile* s_tab = PROFILES_EU;
static uint8_t        s_n   = (uint8_t)(sizeof(PROFILES_EU) / sizeof(PROFILES_EU[0]));
static uint8_t        s_region = REGION_EU;

// CUSTOM's rows, after the table's: [0] Meshtastic, [1] MeshCore. s_cuN is
// how many there are (0 with CUSTOM off); s_cuIdx where each sits in the
// whole list (-1 for a network with no row); s_cuBase the band-plan row each
// was made from.
static Profile s_cu[2];
static uint8_t s_cuN = 0;
static int16_t s_cuIdx[2]  = { -1, -1 };
static uint8_t s_cuBase[2] = { 0, 0 };

void setRegion(uint8_t r) {
    s_region = (r == REGION_US || r == REGION_AU || r == REGION_TW || r == REGION_JP) ? r : (uint8_t)REGION_EU;
    if (s_region == REGION_US)      { s_tab = PROFILES_US; s_n = (uint8_t)(sizeof(PROFILES_US) / sizeof(PROFILES_US[0])); }
    else if (s_region == REGION_AU) { s_tab = PROFILES_AU; s_n = (uint8_t)(sizeof(PROFILES_AU) / sizeof(PROFILES_AU[0])); }
    else if (s_region == REGION_TW) { s_tab = PROFILES_TW; s_n = (uint8_t)(sizeof(PROFILES_TW) / sizeof(PROFILES_TW[0])); }
    else if (s_region == REGION_JP) { s_tab = PROFILES_JP; s_n = (uint8_t)(sizeof(PROFILES_JP) / sizeof(PROFILES_JP[0])); }
    else                            { s_tab = PROFILES_EU; s_n = (uint8_t)(sizeof(PROFILES_EU) / sizeof(PROFILES_EU[0])); }
    s_cuN = 0; s_cuIdx[0] = s_cuIdx[1] = -1;   // made from the old table: set again after this
}
uint8_t     region()     { return s_region; }
const char* regionName() {
    switch (s_region) {
        case REGION_US: return "US 915";
        case REGION_AU: return "AU 915";
        case REGION_TW: return "TW 920";
        case REGION_JP: return "JP 920";
        default: return "EU 868";
    }
}

const Profile* profiles()     { return s_tab; }
uint8_t        profileCount() { return (uint8_t)(s_n + s_cuN); }
const Profile& profile(uint8_t i) {
    if (i < s_n) return s_tab[i];
    if (i < s_n + s_cuN) return s_cu[i - s_n];
    return s_tab[0];
}
uint8_t        defaultProfile() { return 0; }

bool parseCustom(const char* s, Custom& out, char* why, size_t cap) {
    out = Custom{ 0, 0, 0, 0 };
    if (why && cap) why[0] = '\0';
    auto fail = [&](const char* m) { if (why && cap) snprintf(why, cap, "%s", m); return false; };
    while (s && (*s == ' ' || *s == '\t')) s++;
    if (!s || !*s) return true;                     // empty: CUSTOM off
    // MHz, in whole kHz: "915", "915.0", "906.875". No float, so 906.875
    // is exactly 906875000 Hz and never 906874999.
    uint32_t mhz = 0, frac = 0, scale = 1000;
    const char* p = s;
    if (*p < '0' || *p > '9') return fail("TYPE A FREQUENCY IN MHz, e.g. 915.0");
    while (*p >= '0' && *p <= '9') { mhz = mhz * 10 + (uint32_t)(*p - '0'); if (mhz > 10000) return fail("NOT A FREQUENCY"); p++; }
    if (*p == '.') {
        p++;
        while (*p >= '0' && *p <= '9') {
            if (scale > 1) { scale /= 10; frac += (uint32_t)(*p - '0') * scale; }
            p++;
        }
    }
    if (*p && *p != ' ' && *p != '\t') return fail("TYPE A FREQUENCY IN MHz, e.g. 915.0");
    const uint32_t hz = mhz * 1000000u + frac * 1000u;
    struct Band { uint32_t lo, hi; const char* say; };
    const Band b = s_region == REGION_US ? Band{ 902000000u, 928000000u, "US 915 IS 902-928 MHz" }
                 : s_region == REGION_AU ? Band{ 915000000u, 928000000u, "AU 915 IS 915-928 MHz" }
                 : s_region == REGION_TW ? Band{ 920000000u, 925000000u, "TW 920 IS 920-925 MHz" }
                 : s_region == REGION_JP ? Band{ 920500000u, 923500000u, "JP 920 IS 920.5-923.5 MHz" }
                 :                         Band{ 863000000u, 870000000u, "EU 868 IS 863-870 MHz" };
    if (hz < b.lo || hz > b.hi) return fail(b.say);
    out.freqHz = hz;
    // Then, optionally: bandwidth in kHz, SF, CR. The bandwidths a mesh uses.
    char* end = nullptr;
    const double bw = strtod(p, &end);
    if (end == p) return true;
    p = end;
    static const uint16_t BW[] = { 625, 1250, 2500, 5000 };
    uint16_t bw10 = 0;
    for (uint16_t v : BW) if (bw * 10.0 > v - 1 && bw * 10.0 < v + 1) bw10 = v;
    if (!bw10) return fail("BANDWIDTH: 62.5, 125, 250 OR 500");
    out.bwKhz10 = bw10;
    const long sf = strtol(p, &end, 10);
    if (end == p) return fail("THEN THE SF (5-12)");
    if (sf < 5 || sf > 12) return fail("SF IS 5 TO 12");
    out.sf = (uint8_t)sf;
    p = end;
    const long cr = strtol(p, &end, 10);
    if (end == p) return fail("THEN THE CODING RATE (5-8)");
    if (cr < 5 || cr > 8) return fail("CODING RATE IS 5 TO 8");
    out.cr = (uint8_t)cr;
    p = end;
    while (*p == ' ' || *p == '\t') p++;
    if (*p) return fail("MHz, THEN BW SF CR: 915.0 250 11 5");
    return true;
}

void setCustom(const Custom& c, const char* mtPreset) {
    s_cuN = 0; s_cuIdx[0] = s_cuIdx[1] = -1;
    if (!c.freqHz) return;
    static const char* const NAME[2] = { "MT CUSTOM", "MC CUSTOM" };
    for (int k = 0; k < 2; k++) {
        const int16_t base = meshPresetFind(k ? Proto::MESHCORE : Proto::MESHTASTIC, k ? nullptr : mtPreset);
        if (base < 0) continue;
        Profile r = s_tab[base];
        r.name = NAME[k];
        r.freqHz = c.freqHz;
        if (c.bwKhz10) r.bwKhz10 = c.bwKhz10;
        if (c.sf)      r.sf = c.sf;
        if (c.cr)      r.cr = c.cr;
        s_cu[s_cuN] = r;
        s_cuBase[k] = (uint8_t)base;
        s_cuIdx[k] = (int16_t)(s_n + s_cuN);
        s_cuN++;
    }
}
bool    customOn() { return s_cuN > 0; }
int16_t customRow(Proto p) {
    if (p == Proto::MESHTASTIC) return s_cuIdx[0];
    if (p == Proto::MESHCORE)   return s_cuIdx[1];
    return -1;
}
const Profile& customBase(const Profile& p) {
    for (int k = 0; k < 2; k++)
        if (s_cuIdx[k] >= 0 && &p == &s_cu[s_cuIdx[k] - s_n]) return s_tab[s_cuBase[k]];
    return p;
}

int16_t meshPresetFind(Proto p, const char* preset) {
    int16_t first = -1;
    for (uint8_t i = 0; i < s_n; i++) {
        const Profile& r = s_tab[i];
        if (r.hint != p || (r.group != PG_MESH_EU && r.group != PG_MESH_US)) continue;
        if (first < 0) first = i;
        if (!preset || !*preset) return first;
        // "MT LongFast" answers to "LongFast"; the prefix is the table's.
        const char* n = r.name;
        if (n[0] && n[1] && n[2] == ' ') n += 3;
        bool same = true;
        for (size_t k = 0; ; k++) {
            char a = n[k], b = preset[k];
            if (a >= 'a' && a <= 'z') a = (char)(a - 32);
            if (b >= 'a' && b <= 'z') b = (char)(b - 32);
            if (a != b) { same = false; break; }
            if (!a) break;
        }
        if (same) return i;
    }
    return first;
}

uint8_t meshPresetRows(Proto p, uint8_t* out, uint8_t cap) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < s_n && n < cap; i++) {
        const Profile& r = s_tab[i];
        if (r.hint == p && (r.group == PG_MESH_EU || r.group == PG_MESH_US)) out[n++] = i;
    }
    return n;
}

uint32_t meshtasticSlotHz(uint32_t startHz, uint32_t endHz, uint16_t bwKhz10,
                          uint32_t spacingHz, uint32_t paddingHz, const char* name) {
    const uint32_t bwHz = (uint32_t)bwKhz10 * 100u;
    const uint32_t slotWidth = spacingHz + 2 * paddingHz + bwHz;
    if (!slotWidth) return startHz;
    // round((end - start + spacing) / slotWidth)
    const uint32_t span = endHz - startHz + spacingHz;
    uint32_t numSlots = (span + slotWidth / 2) / slotWidth;
    if (!numSlots) numSlots = 1;
    const uint32_t slot = LoraCrypto::djb2(name) % numSlots;
    return startHz + bwHz / 2 + paddingHz + slot * slotWidth;
}

uint16_t dutyLimitPermille(uint32_t freqHz) {
    // BNetzA Vfg. 91/2025, the sub-band table copied out of docs/LORA.md
    // section 8 (which carries the URL). Ascending, first match wins, both
    // edges inclusive -- so at a shared edge (865.0, 868.0) the earlier and
    // stricter row is the one that answers, which is the right way round for a
    // ceiling. The unlisted slivers between rows -- 868.6-868.7, 869.2-869.4,
    // 869.65-869.7 -- and anything off the band get 0: no figure rather than a
    // guessed one, and a node heard there is not flagged at all.
    struct Band { uint32_t lo, hi; uint16_t permille; };
    static const Band BANDS[] = {
        // 433.05-434.79: 1 mW with no duty limit, or 10 mW at 10 %. The 10 %
        // row is the one a transmitter heard here is most likely under. An
        // amateur station on 433.775 / 433.175 is not under this general
        // licence at all and has no duty limit, so a flag raised here says
        // "over the SRD ceiling for this band", never "unlawful".
        { 433050000u, 434790000u, 100 },
        {  863000000u, 865000000u,   1 },   // 25 mW, 0.1 %
        {  865000000u, 868000000u,  10 },   // 25 mW, 1 %. The four 200 kHz
        // network channels inside 865.6-867.6 are allowed 2.5 % (10 % for a
        // network access point), but docs/LORA.md does not give their centre
        // frequencies, so whether WAN 867.1/867.3/867.5 are those channels is
        // unverified and the 1 % row stands for them. The stricter reading is
        // the one to be wrong in.
        {  868000000u, 868600000u,  10 },   // 25 mW, 1 %
        {  868700000u, 869200000u,   1 },   // 25 mW, 0.1 %
        {  869400000u, 869650000u, 100 },   // 500 mW, 10 % -- the mesh band
        {  869700000u, 870000000u,  10 },   // 5 mW at no limit, or 25 mW at 1 %
    };
    for (size_t i = 0; i < sizeof BANDS / sizeof BANDS[0]; i++)
        if (freqHz >= BANDS[i].lo && freqHz <= BANDS[i].hi) return BANDS[i].permille;
    return 0;
}

void formatMHz(uint32_t hz, char* out, size_t cap) {
    const uint32_t khz = (hz + 500) / 1000;
    snprintf(out, cap, "%lu.%03lu", (unsigned long)(khz / 1000), (unsigned long)(khz % 1000));
}

void formatBw(uint16_t bwKhz10, char* out, size_t cap) {
    if (bwKhz10 % 10 == 0) snprintf(out, cap, "%uk", (unsigned)(bwKhz10 / 10));
    else                   snprintf(out, cap, "%u.%uk", (unsigned)(bwKhz10 / 10), (unsigned)(bwKhz10 % 10));
}

}
