// Dual LR2021 routing. Two modems, one profile each: radio A stays on the
// Meshtastic row and radio B on the MeshCore row, and a frame is stamped
// with the row of the radio that heard it. That assignment is pure data
// (include/lora_dual.h); the radio driver only applies whatever profile it
// is handed. These checks pin the assignment against the band plan, which
// is the thing that would silently swap the two networks.
#include "lora_dual.h"
#include "lora_profiles.h"
#include "test_util.h"
#include <cstring>

using namespace Lora;
using namespace LoraDual;

static const Profile* byName(const char* name) {
    for (uint8_t i = 0; i < profileCount(); i++)
        if (strcmp(profile(i).name, name) == 0) return &profile(i);
    return nullptr;
}

static void expectLock(const char* region, uint32_t mtHz, uint8_t mtSf, uint16_t mtBw,
                       uint32_t mcHz, uint8_t mcSf, uint16_t mcBw) {
    const int16_t mt = meshPresetFind(Proto::MESHTASTIC, nullptr);
    const int16_t mc = meshPresetFind(Proto::MESHCORE, nullptr);
    ck(region, mt >= 0 && mc >= 0 && mt != mc);
    const Lock L = plan(true, (uint8_t)mt, true, (uint8_t)mc);
    ck("both radios armed", L.active && L.haveA && L.haveB && armed(Radio::A, L) && armed(Radio::B, L));
    ck("A stamp is the Meshtastic row", profileFor(Radio::A, L) == (uint8_t)mt);
    ck("B stamp is the MeshCore row", profileFor(Radio::B, L) == (uint8_t)mc);
    ck("A hint is Meshtastic", profile(L.profileA).hint == Proto::MESHTASTIC);
    ck("B hint is MeshCore", profile(L.profileB).hint == Proto::MESHCORE);
    const Air a = airOf(profile(profileFor(Radio::A, L)));
    const Air b = airOf(profile(profileFor(Radio::B, L)));
    ck("the two modems are not the same settings", independent(a, b));
    ck("A is the Meshtastic preset", a.freqHz == mtHz && a.sf == mtSf && a.bwKhz10 == mtBw && a.cr == 5 && a.sync == 0x2B);
    ck("B is the MeshCore preset", b.freqHz == mcHz && b.sf == mcSf && b.bwKhz10 == mcBw && b.sync == 0x12);
}

int main() {
    suite("dual lock, one profile per radio");
    setRegion(REGION_EU);
    expectLock("EU rows exist", 869525000, 11, 2500, 869618000, 8, 625);
    setRegion(REGION_US);
    expectLock("US rows exist", 906875000, 11, 2500, 910525000, 7, 625);
    setRegion(REGION_AU);
    expectLock("AU rows exist", 919875000, 11, 2500, 915075000, 9, 1250);

    suite("a missing network idles that radio");
    setRegion(REGION_EU);
    const int16_t mt = meshPresetFind(Proto::MESHTASTIC, nullptr);
    const int16_t mc = meshPresetFind(Proto::MESHCORE, nullptr);
    const Lock onlyMt = plan(true, (uint8_t)mt, false, 0);
    ck("Meshtastic alone still locks", onlyMt.active && onlyMt.haveA && !onlyMt.haveB);
    ck("radio B idle", onlyMt.profileB == 0xFF && !armed(Radio::B, onlyMt));
    ck("radio A still the Meshtastic row", profileFor(Radio::A, onlyMt) == (uint8_t)mt);
    const Lock onlyMc = plan(false, 0, true, (uint8_t)mc);
    ck("MeshCore alone still locks", onlyMc.active && !onlyMc.haveA && onlyMc.haveB);
    ck("radio A idle", onlyMc.profileA == 0xFF);
    const Lock none = plan(false, 0, false, 0);
    ck("neither network does not lock", !none.active && none.profileA == 0xFF && none.profileB == 0xFF);

    suite("where a transmit goes");
    ck("Meshtastic transmits on A", radioFor(Proto::MESHTASTIC) == Radio::A);
    ck("MeshCore transmits on B", radioFor(Proto::MESHCORE) == Radio::B);
    ck("LoRaWAN stays on A", radioFor(Proto::LORAWAN) == Radio::A);
    ck("an unknown frame stays on A", radioFor(Proto::UNKNOWN) == Radio::A);

    suite("sync word alone is two modems");
    setRegion(REGION_EU);
    const Profile* fast = byName("MT LongFast");
    const Profile* old = byName("MC EU old");
    ck("both rows are in the EU table", fast && old);
    if (fast && old) {
        ck("same frequency", fast->freqHz == old->freqHz && fast->freqHz == 869525000);
        ck("same SF BW CR", fast->sf == old->sf && fast->bwKhz10 == old->bwKhz10 && fast->cr == old->cr);
        ck("sync words differ", fast->sync == 0x2B && old->sync == 0x12);
        ck("a sync-word difference is independent", independent(airOf(*fast), airOf(*old)));
    }
    ck("one profile is not two modems", fast && !independent(airOf(*fast), airOf(*fast)));

    const Lock swapped = plan(true, (uint8_t)mc, true, (uint8_t)mt);
    ck("a swapped plan would put MeshCore on A", profile(swapped.profileA).hint == Proto::MESHCORE);
    ck("the real plan does not", profile(plan(true, (uint8_t)mt, true, (uint8_t)mc).profileA).hint == Proto::MESHTASTIC);

    return report();
}
