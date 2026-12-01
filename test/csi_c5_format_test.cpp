#include "../src/sense_cyd/csi_c5_format.h"
#include "../src/sense_cyd/csi_motion_model.h"

#include <assert.h>

int main() {
  // 20 MHz LLTF has the same 53-tone layout on either WiFi band.
  assert(c5Lltf20Usable(106, true, true));
  assert(!c5Lltf20Usable(106, false, true)); // 40 MHz: same length, different tones
  assert(!c5Lltf20Usable(104, true, true));  // 12-bit LLTF is not 8-bit I/Q
  assert(!c5Lltf20Usable(114, true, true));  // HT-LTF is not LLTF
  assert(!c5Lltf20Usable(106, true, false)); // invalid channel estimate

  int8_t iq[kC5Lltf20Bytes];
  for (uint16_t i = 0; i < kC5Lltf20Bytes; i += 2) {
    iq[i] = static_cast<int8_t>(i / 2 + 1);
    iq[i + 1] = 20;
  }
  CsiMotionModel model;
  model.reset(0);
  model.addSample(iq, sizeof iq, -50, 1, false, CsiMotionModel::SampleEncoding::SIGNED_8_IMAG_REAL);
  assert(model.carriers() == kC5Lltf20Tones);
  model.addSample(iq, sizeof iq, -50, 2, true, CsiMotionModel::SampleEncoding::SIGNED_8_IMAG_REAL);
  assert(model.carriers() == kC5Lltf20Tones - 2); // first four bytes invalid
}
