// SquachWatch-CYD: the CYD GPS builds' repeat table, for which devices already
// have a recent row from about here. See wardrive_capture.h.
//
// 128 entries, searched in full, since a CYD hears far fewer devices a minute
// than it has entries. When all are in use, the entry written longest ago
// makes room. Every other board compiles this file empty.
#if defined(CYD_GPS) && !defined(TDECK_PLUS) && !defined(WIO_TRACKER_L2_PRO)   // those two: wardrive.cpp
#include "wardrive_capture.h"
#include "wardrive.h"

namespace Wardrive {

bool seenWorthWriting(SeenTable& t, uint8_t kind, const uint8_t* mac, int32_t lat7, int32_t lon7, uint32_t epoch) {
    static const uint8_t NOBODY[6] = {};
    const uint16_t LOW15 = 0x7FFF, ble = kind == KIND_BLE ? 0x8000 : 0;
    const uint16_t t2 = (uint16_t)(epoch / 2) & LOW15;
    const int16_t la = (int16_t)(lat7 / 1000), lo = (int16_t)(lon7 / 1000);
    Heard* free = nullptr;
    Heard* oldest = nullptr;
    uint16_t oldestAge = 0;
    for (uint8_t b = 0; b < SeenTable::BLOCKS; b++) {
        Heard* blk = t.block[b];
        if (!blk) continue;
        for (uint16_t i = 0; i < SeenTable::PER; i++) {
            Heard& s = blk[i];
            if (!memcmp(s.mac, NOBODY, 6)) { if (!free) free = &s; continue; }
            const uint16_t age = (uint16_t)(t2 - s.when) & LOW15;
            if ((s.when & 0x8000) == ble && !memcmp(s.mac, mac, 6)) {
                const int32_t dla = (int16_t)(la - s.la), dlo = (int16_t)(lo - s.lo);
                if (age < AGAIN_S / 2 && metres(lat7, 0, lat7 + dla * 1000, dlo * 1000) < AGAIN_M) return false;
                s.la = la; s.lo = lo; s.when = ble | t2;
                return true;
            }
            if (!oldest || age > oldestAge) { oldest = &s; oldestAge = age; }
        }
    }
    Heard* s = free ? free : oldest;
    if (!s) return true;          // no table at all: nothing to compare against
    memcpy(s->mac, mac, 6);
    s->la = la; s->lo = lo; s->when = ble | t2;
    return true;
}

}  // namespace Wardrive
#endif
