// DSQWatch — one set of plain words for what was caught
//
// The card, the LOG, HUNT and Settings each had their own: AXON,
// AXON BODY, HIGH CONF, -48 dBm. What a device is, how close it is and how
// sure the match is read the same everywhere now, from here.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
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


// SURE, LIKELY or MAYBE.
const char* sureWord(Confidence c);

// Which way it is going, from the sign of a trend: "GETTING CLOSER", or
// "CLOSER" where there is no room. Every screen uses these six.
const char* trendWord(int way, bool brief = true);

}  // namespace Plain
