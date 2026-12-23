// SquachWatch-CYD — program an LR2021 for one 2.4 GHz LoRa or FLRC row.
//
// Firmware only. The host tests never include this: it names RadioLib's
// LR2021, which a desktop build does not have. lora_radio.cpp is the only
// caller, and only when LORA_LR2021 and one of the two feature flags are set.
#pragma once
#include "lora_lr2021_profiles.h"

class LR2021;

namespace Lr2021Hf {

// Put the chip in FLRC and apply `p`. `alreadyFlrc` skips beginFLRC, which
// resets the die (RadioLib's findChip). The first visit pays that reset;
// a later FLRC row only rewrites the modulation. `tcxoVolts` is 0 for the
// crystal. Returns a RadioLib status, 0 on success.
int16_t applyFlrc(LR2021& radio, const Lora::Profile& p, float tcxoVolts, bool alreadyFlrc);

}
