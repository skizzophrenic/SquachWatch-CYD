// SquachWatch-CYD -- the board's name and its start count. See squachy.h.
#include "squachy.h"
#include <Preferences.h>

namespace Squachy {

static const char* const NICKNAMES[] = {
    "SQUACHY", "BIGSY", "FOOTS", "STOMPER", "SHADOW",
    "TRACKER", "CHONK", "WOODS", "YETI", "SASSY",
};
static const uint8_t NICKNAMES_N = sizeof(NICKNAMES) / sizeof(NICKNAMES[0]);

static Preferences   s_prefs;
static bool          s_loaded    = false;
static uint32_t      s_bootCount = 0;
static uint8_t       s_nickIdx   = 0;
static char          s_customName[CUSTOM_NAME_MAX + 1] = {0};

static void load() {
    if (s_loaded) return;
    s_prefs.begin("squachy", false);
    s_bootCount = s_prefs.getUInt("boots", 0);
    s_nickIdx   = s_prefs.getUChar("nick", 0);
#if SQUACH_MESH
    s_prefs.getString("cname", s_customName, sizeof(s_customName));
#endif
    s_loaded = true;
}

const char* nickname() {
    load();
    // A typed name wins over the curated list.
    if (s_customName[0]) return s_customName;
    return NICKNAMES[s_nickIdx % NICKNAMES_N];
}

void cycleNickname() {
    load();
    s_nickIdx = (s_nickIdx + 1) % NICKNAMES_N;
    s_prefs.putUChar("nick", s_nickIdx);
}

uint8_t     nicknameIndex()         { load(); return s_nickIdx; }
const char* nicknameAt(uint8_t idx) { return NICKNAMES[idx % NICKNAMES_N]; }

const char* customName() {
    load();
    return s_customName[0] ? s_customName : nullptr;
}

void setCustomName(const char* n) {
    load();
    uint8_t len = 0;
    if (n) while (len < CUSTOM_NAME_MAX && n[len]) { s_customName[len] = n[len]; len++; }
    s_customName[len] = '\0';
    // putString() on an empty value does not write, so the old name would come
    // back at the next start: take the key out instead.
    if (len == 0) s_prefs.remove("cname");
    else          s_prefs.putString("cname", s_customName);
}

void     noteBoot()  { load(); s_prefs.putUInt("boots", ++s_bootCount); }
uint32_t bootCount() { load(); return s_bootCount; }


}  // namespace Squachy
