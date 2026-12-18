// 2.4 GHz LoRa and FLRC on the LR2021: the rows, the validators, the airtime,
// the ExpressLRS sync word, and the rule that a short 2.4 GHz burst is not a
// MeshCore packet. Compiled with the three flags. The unflagged build is
// test/lora_airtime_test.cpp, which still sees the sub-GHz table alone.
#include "lora_pkt.h"
#include "lora_profiles.h"
#include "lora_classify.h"
#include "lora_lr2021_profiles.h"
#include "test_util.h"
#include <cstring>
#include <cstdio>

using namespace Lora;
using namespace Lr2021Hf;

static Packet blank() {
    Packet pk;
    memset(&pk, 0, sizeof pk);
    return pk;
}

int main() {
    suite("Sub-GHz table, with the 2.4 rows appended");
    {
        setRegion(REGION_EU);
        ck("EU still starts on LongFast", strcmp(Lora::profile(0).name, "MT LongFast") == 0 && Lora::profile(0).freqHz == 869525000u);
        ck("LongFast airtime is untouched",
           timeOnAirUs(11, 2500, 5, 16, 66, true, false, false) == 722944u);
        uint8_t base = 0;
        while (base < profileCount() && !(Lora::profile(base).flags & PF_HF)) base++;
        ck("43 sub-GHz rows before the new ones", base == 43);
        ck("seventeen 2.4 / FLRC rows", count() == 17 && profileCount() == base + count());
        ck("the survey mask still has room, CUSTOM included", profileCount() + 2 <= 64);
        int16_t mt = meshPresetFind(Proto::MESHTASTIC, "LongFast");
        ck("LongFast is still the sub-GHz row", mt == 0);
        ck("a 2.4 name is not a mesh preset", meshPresetFind(Proto::MESHTASTIC, "24 MT LongFast") == 0);
        Custom c{ 869525000u, 0, 0, 0 };
        setCustom(c, "LongFast");
        ck("CUSTOM still inserts two rows", customOn() && profileCount() == base + 2 + count());
        ck("and the 2.4 rows follow them", (Lora::profile((uint8_t)(base + 2)).flags & PF_HF) != 0);
        setCustom(Custom{ 0, 0, 0, 0 }, nullptr);
        setRegion(REGION_US);
        ck("US LongFast is still 906.875", strcmp(Lora::profile(0).name, "MT LongFast") == 0 && Lora::profile(0).freqHz == 906875000u);
        bool saw = false;
        for (uint8_t i = 0; i < profileCount(); i++) if (strcmp(Lora::profile(i).name, "24 MT LongFast") == 0) saw = true;
        ck("the 2.4 rows are on the US plan too", saw);
        setRegion(REGION_EU);
    }

    suite("Meshtastic's 2.4 GHz slots, the firmware's floor");
    {
        ck("LongFast 2404.46875", meshtastic24SlotHz("LongFast", 812500u) == 2404468750u);
        ck("MediumFast 2410.15625", meshtastic24SlotHz("MediumFast", 812500u) == 2410156250u);
        ck("ShortFast 2445.09375", meshtastic24SlotHz("ShortFast", 812500u) == 2445093750u);
        ck("ShortSlow 2476.78125", meshtastic24SlotHz("ShortSlow", 812500u) == 2476781250u);
        ck("MediumSlow 2441.84375", meshtastic24SlotHz("MediumSlow", 812500u) == 2441843750u);
        ck("LongModerate 2427.828125", meshtastic24SlotHz("LongModerate", 406250u) == 2427828125u);
        ck("LongSlow 2435.140625", meshtastic24SlotHz("LongSlow", 406250u) == 2435140625u);
        // The rounded helper does not produce LongFast. Pin the disagreement
        // so nobody "simplifies" the 2.4 table onto meshtasticSlotHz.
        const uint32_t rounded = meshtasticSlotHz(2400000000u, 2483500000u, 8125, 0, 0, "LongFast");
        ck("the rounded helper is a different channel", rounded != 2404468750u);
    }

    suite("Every row the radio would be asked to run");
    {
        bool names = true, unique = true, band = true, valid = true, group = true;
        for (uint8_t i = 0; i < count(); i++) {
            const Profile& p = Lr2021Hf::profile(i);
            if (!p.name || strlen(p.name) > 14 || !(p.flags & PF_HF) || p.group != PG_24GHZ) names = false;
            for (uint8_t j = 0; j < i; j++) if (strcmp(Lr2021Hf::profile(j).name, p.name) == 0) unique = false;
            Plan hp;
            if (!planFor(p, hp)) { valid = false; continue; }
            if (hp.freqHz != p.freqHz) valid = false;
            if (hp.air == Air::LORA24 || hp.air == Air::ELRS_LORA) {
                Lora24Spec s{ hp.freqHz, hp.bwHz, hp.sf, hp.cr, hp.longInterleave, hp.preamble };
                if (validateLora24(s) != Reject::OK) valid = false;
                if (!ismChannelOk(hp.freqHz, hp.bwHz)) band = false;
                if (hp.air == Air::LORA24 && (hp.longInterleave || p.sync != 0x2B || p.preamble != 16)) valid = false;
                if (hp.air == Air::ELRS_LORA && (!hp.longInterleave || p.sync != 0x12 || !(p.flags & PF_IMPLICIT))) valid = false;
            } else {
                FlrcSpec s{ hp.freqHz, hp.bitrateKbps, hp.flrcCr, hp.preamble, hp.crcBytes, hp.variable, hp.implicitLen };
                if (validateFlrc(s) != Reject::OK) valid = false;
                if (!ismChannelOk(hp.freqHz, hp.bwHz)) band = false;
                if (hp.flrcSync != 0x2D014B1Du) valid = false;
            }
            if (strcmp(profileGroupName(p.group), "2.4 GHZ") != 0) group = false;
        }
        ck("names fit the column and carry the flag", names);
        ck("names are unique", unique);
        ck("each row validates and sits in the ISM band", valid && band);
        ck("the group is labelled", group);
        const Profile& lf = Lr2021Hf::profile(0);
        ck("first extra row is Meshtastic LongFast", strcmp(lf.name, "24 MT LongFast") == 0 && lf.freqHz == 2404468750u);
        bool sawSlow = false, saw500 = false, sawElrs = false;
        for (uint8_t i = 0; i < count(); i++) {
            Plan hp;
            planFor(Lr2021Hf::profile(i), hp);
            if (strcmp(Lr2021Hf::profile(i).name, "24 MT LongSlow") == 0)
                sawSlow = hp.bwHz == 406250u && Lr2021Hf::profile(i).bwKhz10 == 4063 && hp.sf == 12 && hp.cr == 8;
            if (strcmp(Lr2021Hf::profile(i).name, "ELRS L500") == 0)
                saw500 = hp.longInterleave && hp.sf == 5 && hp.cr == 6 && hp.implicitLen == 8 && hp.freqHz == 2440400000u;
            if (strcmp(Lr2021Hf::profile(i).name, "FLRC ELRS") == 0)
                sawElrs = hp.air == Air::ELRS_FLRC && hp.bitrateKbps == 650 && hp.flrcCr == FlrcCr::HALF &&
                          hp.shape == Shape::BT_1_0 && hp.crcBytes == 3 && hp.preamble == 32 && hp.implicitLen == 8;
        }
        ck("LongSlow is 406.25 kHz, shown as 406.3", sawSlow);
        ck("ELRS 500 Hz is SF5, 4/6, eight bytes, 2440.4", saw500);
        ck("ELRS FLRC is 650 kbps, 1/2, BT 1.0, three-byte CRC", sawElrs);
    }

    suite("What RadioLib will refuse");
    {
        ck("812.5 kHz is a bandwidth", loraBandwidthOk(812500u));
        ck("1625 kHz is not, on this library", !loraBandwidthOk(1625000u) &&
           validateLora24(Lora24Spec{ 2440000000u, 1625000u, 7, 5, false, 12 }) == Reject::BW);
        ck("below 2400 MHz is not this band", validateLora24(Lora24Spec{ 2399999999u, 812500u, 7, 5, false, 12 }) == Reject::FREQ);
        ck("2500 MHz still tunes", chipFrequencyOk(2500000000u));
        ck("SF 4 does not", validateLora24(Lora24Spec{ 2440000000u, 812500u, 4, 5, false, 12 }) == Reject::SF);
        ck("long-interleave 4/7 does not", validateLora24(Lora24Spec{ 2440000000u, 812500u, 7, 7, true, 12 }) == Reject::INTERLEAVE);
        ck("a preamble under six symbols does not", validateLora24(Lora24Spec{ 2440000000u, 812500u, 7, 5, false, 4 }) == Reject::PREAMBLE);
        ck("650 kbps is a bitrate", flrcBitrateOk(650));
        ck("600 kbps is not", validateFlrc(FlrcSpec{ 2440000000u, 600, FlrcCr::TWO_THIRDS, 16, 2, true, 0 }) == Reject::BITRATE);
        ck("a one-byte FLRC CRC is not", validateFlrc(FlrcSpec{ 2440000000u, 650, FlrcCr::HALF, 16, 1, true, 0 }) == Reject::CRC);
        ck("an empty fixed payload is not", validateFlrc(FlrcSpec{ 2440000000u, 650, FlrcCr::HALF, 16, 2, false, 0 }) == Reject::PAYLOAD);
        const uint32_t edge = 2400200000u;
        ck("a channel that spills under 2400 is not ISM", !ismChannelOk(edge, 812500u));
    }

    suite("FLRC time on air, RadioLib 7.7.1");
    {
        // 650 kbps, CR 2/3, preamble value 16, 4-byte sync, 8-byte payload,
        // 2-byte CRC, fixed length. Uncoded 121 bits, coded 120, 241/0.65 µs.
        ck("370 us at 2/3", flrcTimeOnAirUs(650, FlrcCr::TWO_THIRDS, 16, 4, 8, 2, false) == 370u);
        // 650 kbps, CR 1/2, preamble value 32, 4-byte sync, 8 bytes, 3-byte
        // CRC, fixed. Uncoded 185, coded scaled to 200, 385/0.65 µs.
        ck("592 us at 1/2", flrcTimeOnAirUs(650, FlrcCr::HALF, 32, 4, 8, 3, false) == 592u);
        ck("no bitrate is no time", flrcTimeOnAirUs(0, FlrcCr::HALF, 16, 4, 8, 2, false) == 0u);
    }

    suite("ExpressLRS binding sync word");
    {
        const uint8_t uid[6] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
        ck("sync is UID 3,4,5,2", elrsSyncWord(uid) == 0x04050603u);
        ck("CRC seed is UID 0,1", elrsCrcSeed(uid) == 0x0102u);
        ck("no UID yet", !elrsUidSet() && elrsSyncNow() == 0x2D014B1Du);
        ck("twelve hex digits take", setElrsUidHex("010203040506"));
        ck("and the next apply uses them", elrsUidSet() && elrsSyncNow() == 0x04050603u);
        ck("a short string does not", !setElrsUidHex("01020304050") && elrsSyncNow() == 0x04050603u);
        ck("a non-hex digit does not", !setElrsUidHex("01020304050g"));
        clearElrsUid();
        ck("cleared back to the library default", !elrsUidSet() && elrsSyncNow() == 0x2D014B1Du);
    }

    suite("A captured burst");
    {
        Packet pk = blank();
        pk.pflags = PF_HF;
        pk.sf = 11;
        pk.sync = 0x2B;
        pk.len = 20;
        pk.data[8] = 0x01;
        Burst b;
        ck("a Meshtastic header is Meshtastic", describeBurst(pk, b) && b.kind == BurstKind::MESHTASTIC);
        pk.sync = 0x12;
        pk.len = 8;
        pk.sf = 5;
        pk.pflags = PF_HF | PF_IMPLICIT;
        pk.data[0] = 0x04;
        ck("an ELRS LoRa dwell is not decoded", describeBurst(pk, b) && b.kind == BurstKind::ELRS && b.obfuscated);
        pk.sf = 0;
        ck("an implicit FLRC dwell is ELRS too", describeBurst(pk, b) && b.kind == BurstKind::ELRS);
        pk.pflags = PF_HF;
        pk.sf = 0;
        ck("a variable FLRC row is just FLRC", describeBurst(pk, b) && b.kind == BurstKind::FLRC && !b.obfuscated);
        pk.sf = 9;
        pk.sync = 0x12;
        pk.len = 4;
        ck("anything else 2.4 is unnamed LoRa", describeBurst(pk, b) && b.kind == BurstKind::LORA24);
        pk.pflags = 0;
        ck("a sub-GHz frame is not a burst", !describeBurst(pk, b));
        char line[80];
        pk = blank();
        pk.pflags = PF_HF | PF_IMPLICIT;
        pk.sf = 5;
        pk.sync = 0x12;
        pk.len = 2;
        pk.data[0] = 0xab;
        pk.data[1] = 0xcd;
        pk.flags = PK_CRC_ERR;
        ck("the summary names the CRC on an ELRS burst", burstSummary(pk, line, sizeof line) && strstr(line, "ELRS") && strstr(line, "crc"));
    }

    suite("The classifier does not guess MeshCore at 2.4");
    {
        // route 0, type 1, a zero path length: looksMeshCore on eight bytes.
        Packet pk = blank();
        pk.sync = 0x12;
        pk.sf = 7;
        pk.len = 8;
        pk.data[0] = 0x04;
        pk.data[6] = 0x11;
        pk.data[7] = 0x22;
        classify(pk);
        ck("the same bytes on a sub-GHz row are MeshCore", pk.proto == Proto::MESHCORE);
        pk.proto = Proto::UNKNOWN;
        pk.flags = 0;
        pk.pflags = PF_HF;
        classify(pk);
        ck("on a 2.4 row they are not", pk.proto == Proto::UNKNOWN && !(pk.flags & PK_DECODED));
        pk = blank();
        pk.pflags = PF_HF;
        pk.sync = 0x2B;
        pk.sf = 11;
        pk.len = 20;
        pk.data[8] = 0x3c;
        classify(pk);
        ck("a real 2.4 Meshtastic header still decodes", pk.proto == Proto::MESHTASTIC && (pk.flags & PK_DECODED));
        pk.flags = PK_CRC_ERR;
        classify(pk);
        ck("a broken CRC still names nobody", pk.proto == Proto::UNKNOWN);
    }

    return report();
}
