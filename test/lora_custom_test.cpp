// CUSTOM on LORA SETTINGS -- Lora::parseCustom and the two rows setCustom
// adds (src/lora_profiles.cpp).
//
// The line a user types becomes a frequency the radio transmits on, so it is
// pinned hard: it must refuse anything outside the band plan's own band (a
// T-Deck in the US must not be talked into 868 MHz), read "906.875" as exactly
// 906875000 Hz, and the rows it makes must keep the preset's Meshtastic
// channel (the hash a stock node checks) while moving only the frequency.
#include "lora_profiles.h"
#include "test_util.h"
#include <cstring>

using namespace Lora;

int main() {
    char why[40];
    Custom c;

    suite("Reading the typed line (US 915)");
    setRegion(REGION_US);
    ck("empty is off, and fine", parseCustom("", c, why, sizeof why) && c.freqHz == 0);
    ck("spaces only is off too", parseCustom("   ", c, why, sizeof why) && c.freqHz == 0);
    ck("915 is 915.000 MHz", parseCustom("915", c, why, sizeof why) && c.freqHz == 915000000u);
    ck("915.0 the same", parseCustom("915.0", c, why, sizeof why) && c.freqHz == 915000000u && !c.bwKhz10 && !c.sf && !c.cr);
    ck("906.875 exactly, no float rounding", parseCustom("906.875", c, why, sizeof why) && c.freqHz == 906875000u);
    ck("digits past kHz are dropped", parseCustom("915.0004", c, why, sizeof why) && c.freqHz == 915000000u);
    ck("with BW SF CR", parseCustom("915.0 250 11 5", c, why, sizeof why) &&
                        c.freqHz == 915000000u && c.bwKhz10 == 2500 && c.sf == 11 && c.cr == 5);
    ck("62.5 kHz", parseCustom("910.525 62.5 7 5", c, why, sizeof why) && c.bwKhz10 == 625);
    ck("the band's edges are in", parseCustom("902", c, why, sizeof why) && parseCustom("928", c, why, sizeof why));
    ck("868 refused in the US", !parseCustom("869.525", c, why, sizeof why) && strstr(why, "902-928"));
    ck("928.001 refused", !parseCustom("928.001", c, why, sizeof why));
    ck("not a number refused", !parseCustom("abc", c, why, sizeof why) && why[0]);
    ck("915x refused", !parseCustom("915x", c, why, sizeof why));
    ck("an odd bandwidth refused", !parseCustom("915 200 11 5", c, why, sizeof why) && strstr(why, "BANDWIDTH"));
    ck("a bandwidth needs SF and CR", !parseCustom("915 250", c, why, sizeof why) && !parseCustom("915 250 11", c, why, sizeof why));
    ck("SF 13 refused", !parseCustom("915 250 13 5", c, why, sizeof why));
    ck("CR 9 refused", !parseCustom("915 250 11 9", c, why, sizeof why));
    ck("anything after CR refused", !parseCustom("915 250 11 5 x", c, why, sizeof why));
    ck("a null reason buffer is fine", !parseCustom("1", c, nullptr, 0));

    suite("The other band plans");
    setRegion(REGION_EU);
    ck("EU: 869.525 in", parseCustom("869.525", c, why, sizeof why) && c.freqHz == 869525000u);
    ck("EU: 915 refused", !parseCustom("915", c, why, sizeof why) && strstr(why, "863-870"));
    setRegion(REGION_AU);
    ck("AU: 915.8 in", parseCustom("915.8", c, why, sizeof why));
    ck("AU: 906.875 refused (AU starts at 915)", !parseCustom("906.875", c, why, sizeof why));
    setRegion(REGION_TW);
    ck("TW: reject frequencies outside 920-925 MHz",
       !parseCustom("919.999", c, why, sizeof why) && !parseCustom("925.001", c, why, sizeof why));
    ck("TW: MediumFast slot 1 accepted", parseCustom("920.125 250 9 5", c, why, sizeof why) &&
       c.freqHz == 920125000u && c.bwKhz10 == 2500 && c.sf == 9 && c.cr == 5);
    ck("TW: the old EU frequency is rejected",
       !parseCustom("869.525", c, why, sizeof why) && strstr(why, "920-925"));
    setRegion(REGION_JP);
    ck("JP: 920.5-923.5 MHz only (#192)", parseCustom("923.375", c, why, sizeof why) &&
       !parseCustom("920.4", c, why, sizeof why) && !parseCustom("923.6", c, why, sizeof why) && strstr(why, "920.5-923.5"));
    ck("JP: LongFast at 923.375, Meshtastic only", regionName() && !strcmp(regionName(), "JP 920") &&
       profileCount() == 1 && profile(0).freqHz == 923375000u && profile(0).hint == Proto::MESHTASTIC);

    suite("The rows CUSTOM adds (US 915)");
    setRegion(REGION_US);
    const uint8_t plain = profileCount();
    ck("off: no custom rows", !customOn() && customRow(Proto::MESHTASTIC) < 0 && customRow(Proto::MESHCORE) < 0);
    parseCustom("915.0", c, why, sizeof why);
    setCustom(c, "MediumFast");
    ck("on: two rows after the table", customOn() && profileCount() == plain + 2);
    const int16_t mt = customRow(Proto::MESHTASTIC), mc = customRow(Proto::MESHCORE);
    ck("the rows are where it says", mt == plain && mc == plain + 1);
    const Profile& pm = profile((uint8_t)mt);
    const Profile& pc = profile((uint8_t)mc);
    ck("MT CUSTOM on 915.000", strcmp(pm.name, "MT CUSTOM") == 0 && pm.freqHz == 915000000u);
    ck("...with MediumFast's modulation (SF9 250k)", pm.sf == 9 && pm.bwKhz10 == 2500 && pm.sync == 0x2B);
    ck("its channel is still MediumFast's", strcmp(customBase(pm).name, "MT MediumFast") == 0);
    ck("MC CUSTOM on 915.000, MeshCore US modulation", strcmp(pc.name, "MC CUSTOM") == 0 && pc.freqHz == 915000000u &&
                                                      pc.sf == 7 && pc.bwKhz10 == 625 && pc.sync == 0x12);
    ck("a band-plan row is its own base", &customBase(profile(0)) == &profile(0));
    ck("the preset picker never sees them", meshPresetFind(Proto::MESHTASTIC, "CUSTOM") == 0);
    uint8_t rows[24];
    const uint8_t nr = meshPresetRows(Proto::MESHTASTIC, rows, 24);
    bool none = true;
    for (uint8_t i = 0; i < nr; i++) if (rows[i] >= plain) none = false;
    ck("...nor the preset list", none);
    parseCustom("915.0 250 11 5", c, why, sizeof why);
    setCustom(c, "");
    ck("BW SF CR typed: both rows take them", profile((uint8_t)customRow(Proto::MESHCORE)).sf == 11 &&
                                              profile((uint8_t)customRow(Proto::MESHCORE)).bwKhz10 == 2500 &&
                                              profile((uint8_t)customRow(Proto::MESHTASTIC)).cr == 5);
    ck("an empty preset is LongFast's channel", strcmp(customBase(profile((uint8_t)customRow(Proto::MESHTASTIC))).name, "MT LongFast") == 0);
    setCustom(Custom{ 0, 0, 0, 0 }, "");
    ck("off again: the table as it was", !customOn() && profileCount() == plain);
    parseCustom("915.0", c, why, sizeof why);
    setCustom(c, "");
    setRegion(REGION_EU);
    ck("a new band plan drops them (set again after)", !customOn() && customRow(Proto::MESHTASTIC) < 0);

    return report();
}
