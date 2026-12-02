// ESP32-C5 forced 8-bit L-LTF on a 20 MHz link: 53 complex tones,
// ordered 0..26 then -26..-1 (imaginary byte, real byte per tone).
// A 40 MHz L-LTF is also 106 bytes, but covers different frequencies;
// length alone cannot distinguish the two layouts.
#pragma once

#include <stdint.h>

static constexpr uint16_t kC5Lltf20Bytes = 106;
static constexpr uint8_t kC5Lltf20Tones = 53;

static constexpr bool c5Lltf20Usable(uint16_t length, bool noSecondaryChannel,
                                     bool channelEstimateValid) {
  return length == kC5Lltf20Bytes && noSecondaryChannel && channelEstimateValid;
}
