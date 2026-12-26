// SquachWatch-CYD — one set of plain words for what was caught
//
// The card, the LOG, the desk, HUNT and Settings each had their own: AXON,
// AXON BODY, HIGH CONF, -48 dBm. What a device is, how close it is and how
// sure the match is read the same everywhere now, from here.
#pragma once
#include "state.h"

namespace Plain {

// "POLICE BODY CAMERA": what it is, in capitals. `vendor` tells a voice
// recorder from a smart speaker; null is fine.
const char* name(DetectionType t, const char* vendor = nullptr);
// The same in eleven letters or fewer: "BODY CAMERA".
const char* shortName(DetectionType t, const char* vendor = nullptr);
inline const char* name(const Detection& d)      { return name(d.type, d.vendor); }
inline const char* shortName(const Detection& d) { return shortName(d.type, d.vendor); }

// VERY CLOSE, NEAR or FAR. A guess from the signal, so three steps and no more.
enum class Range : uint8_t { FAR, NEAR, CLOSE };
Range       range(int rssi);
const char* rangeWord(int rssi);

// SURE, LIKELY or MAYBE.
const char* sureWord(Confidence c);

// Which way it is going, from the sign of a trend: "GETTING CLOSER", or
// "CLOSER" where there is no room. Every screen uses these six.
const char* trendWord(int way, bool brief = true);

}  // namespace Plain
