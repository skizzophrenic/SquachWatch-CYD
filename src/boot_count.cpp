// DSQWatch -- how many times this board has started. See boot_count.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "boot_count.h"
#include <Preferences.h>

namespace BootCount {

static Preferences s_prefs;
static bool        s_loaded = false;
static uint32_t    s_boots  = 0;

static void load() {
    if (s_loaded) return;
    s_prefs.begin("squachy", false);
    s_boots  = s_prefs.getUInt("boots", 0);
    s_loaded = true;
}

void     note() { load(); s_prefs.putUInt("boots", ++s_boots); }
uint32_t get()  { load(); return s_boots; }

}  // namespace BootCount
