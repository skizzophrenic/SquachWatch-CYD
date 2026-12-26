// SquachWatch-CYD — "is it time yet", across the 49 days the clock runs
//
// millis() starts again from nothing after 49.7 days. `now >= at` then waited
// another 49 for whatever was scheduled just before: a board left on a shelf
// lost its chatter, its naps and its focus timer. A time still to come is at
// most a day off; anything else has been. 0 is "never set", so it has been.
#pragma once
#include <stdint.h>

inline bool pending(uint32_t now, uint32_t at) { return at && at != now && at - now <= 86400000UL; }
inline bool due(uint32_t now, uint32_t at)     { return !pending(now, at); }
