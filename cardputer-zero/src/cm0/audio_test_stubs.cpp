// SquachWatch-CM0 -- test-only seam for audio_test.
//
// settings.o calls Serious::palette() on every Settings::load(); the
// only undefined reference it leaves after the sound objects are linked
// is that one. Linking the real ui_serious.o would drag the whole render
// pipeline (Theme, Security, DetectionEngine) into a test that never
// draws, so this no-op is exactly right here: the test asserts on
// Sound state and bytes, never on colours.
#include "serious.h"

void Serious::palette() {
}
