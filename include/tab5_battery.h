// SquachWatch-CYD — the Tab5's battery, from what its power chip reads
//
// Two cells in a row (an NP-F pack), read by an INA226 across a 5 milliohm
// resistor: the pack's voltage, and the current in or out of it. The current
// decides "on the cable". The charger's own status line does not: it reads
// the same charging and not (M5Unified, Power_Class). Plain code, no Arduino,
// so test/battlog_test.cpp can hold it.
#pragma once
#include <stdint.h>
#include "batt_log.h"

namespace Tab5Battery {

constexpr uint16_t NONE_MV    = 5000;   // two cells never rest this low: no pack on
constexpr int16_t  DRAWING_MA = 30;     // more than this out of the pack: it runs the board
constexpr uint16_t PACK_MOHM  = 150;    // what the pack's voltage gives way by, per amp

inline uint16_t mvFromRaw(uint16_t raw) { return (uint16_t)((uint32_t)raw * 5 / 4); }   // 1.25 mV a step
inline int16_t  maFromRaw(int16_t raw)  { return (int16_t)(-(int32_t)raw / 2); }        // 0.5 mA a step; charging reads negative

struct State {
    bool     any = false, cable = false;
    uint8_t  pct = 0;
    int32_t  rest = 0;                  // one cell at rest, in sixteenths of a mV, smoothed
};

// One reading. The voltage sags while the pack is drawn on and rises while it
// charges, so that part is taken off first; then it is smoothed, and a percent
// that wobbles by one or two the wrong way holds still.
inline void note(State& s, uint16_t mv, int16_t ma) {
    if (mv < NONE_MV) { s = State(); return; }
    const bool    cable = ma > -DRAWING_MA;
    const int32_t cell  = ((int32_t)mv - (int32_t)ma * PACK_MOHM / 1000) * 8;   // half of it, in sixteenths
    const bool    fresh = !s.any || cable != s.cable;
    s.rest = s.any ? s.rest + (cell - s.rest) / 8 : cell;
    const uint16_t restMv = (uint16_t)((s.rest + 8) / 16);
    // On the cable and taking next to nothing, near the top: the charger has
    // finished, whatever the voltage has settled back to.
    const uint8_t p = cable && ma < DRAWING_MA && restMv >= 4080 ? 100 : BattLog::cellPct(restMv);
    const int     d = (int)p - s.pct;
    if (fresh || (cable ? d > 0 || d < -2 : d < 0 || d > 2)) s.pct = p;
    s.any = true; s.cable = cable;
}

}  // namespace Tab5Battery
