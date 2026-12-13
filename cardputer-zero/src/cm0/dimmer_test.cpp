// dimmer_test -- auto-dim (dimmer.cpp) on a fake backlight directory: dims
// after the idle time, the waking key is swallowed through its release,
// other keys pass, exit restores the user's level, never 0.
#include "dimmer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

static int g_checks = 0, g_failures = 0;
#define CHECK(cond, what) do { g_checks++; if (cond) std::printf("ok  : %s\n", what); \
    else { g_failures++; std::printf("FAIL: %s\n", what); } } while (0)

static std::string g_dir;
static void put(const char* f, const char* v) {
    FILE* o = fopen((g_dir + "/" + f).c_str(), "wb"); fputs(v, o); fclose(o);
}
static int level() {
    FILE* i = fopen((g_dir + "/brightness").c_str(), "rb");
    char b[16] = {0};
    if (i) { size_t n = fread(b, 1, sizeof b - 1, i); b[n] = 0; fclose(i); }
    return atoi(b);
}

int main() {
    CHECK(cm0::dimLevelFor(30, 100) == 2, "dim level: 2% of 100");
    CHECK(cm0::dimLevelFor(1, 100) == 1, "dim level: never above the user's level");
    CHECK(cm0::dimLevelFor(30, 10) == 1, "dim level: never 0 (small range)");
    CHECK(cm0::dimLevelFor(200, 255) == 5, "dim level: 255 range -> 5 (half catputer's 10)");

    char tmpl[] = "/tmp/dimmer_test.XXXXXX";
    if (!mkdtemp(tmpl)) { std::perror("mkdtemp"); return 1; }
    g_dir = tmpl;

    CHECK(!cm0::dimmerOpenAt(g_dir.c_str(), 0), "no brightness file: dimming off");

    put("max_brightness", "100\n");
    put("brightness", "30\n");
    const uint32_t t0 = 1000;
    CHECK(cm0::dimmerOpenAt(g_dir.c_str(), t0), "open on a backlight dir");

    cm0::dimmerTick(t0 + cm0::DIM_AFTER_MS - 1);
    CHECK(!cm0::dimmed() && level() == 30, "not dimmed before the idle time");
    CHECK(!cm0::dimmerKey(28, true, t0 + 30000), "a key while bright passes through");
    CHECK(!cm0::dimmerKey(28, false, t0 + 30100), "...and its release");
    cm0::dimmerTick(t0 + cm0::DIM_AFTER_MS + 5000);
    CHECK(!cm0::dimmed(), "a key restarts the idle time");
    const uint32_t t1 = t0 + 30100 + cm0::DIM_AFTER_MS;
    cm0::dimmerTick(t1);
    CHECK(cm0::dimmed() && level() == 2, "dimmed to 2 after 60 s without a key");

    // Wake with ESC (1): swallowed down, repeats and up; the next key passes.
    CHECK(cm0::dimmerKey(1, true, t1 + 10), "waking key down swallowed");
    CHECK(!cm0::dimmed() && level() == 30, "...and the user's level is back");
    CHECK(cm0::dimmerKey(1, true, t1 + 500), "...its auto-repeat swallowed");
    CHECK(cm0::dimmerKey(1, false, t1 + 900), "...its release swallowed");
    CHECK(!cm0::dimmerKey(1, true, t1 + 2000), "the NEXT ESC press goes to the app");
    CHECK(!cm0::dimmerKey(1, false, t1 + 2100), "...and its release");

    // The user changed brightness meanwhile (launcher settings): that level
    // is the one restored.
    put("brightness", "55\n");
    const uint32_t t2 = t1 + 2100 + cm0::DIM_AFTER_MS;
    cm0::dimmerTick(t2);
    CHECK(cm0::dimmed() && level() == 2, "dims again after another idle minute");
    cm0::dimmerClose();
    CHECK(level() == 55, "exit while dimmed restores the current user level (55)");

    // The app's own BRIGHTNESS (the firmware's 0..255 duty) is the awake
    // level; the dim still overrides it; exit gives the launcher its own.
    CHECK(cm0::levelForDuty(0, 100) == 1, "duty 0: never 0 (screen off to the launcher)");
    CHECK(cm0::levelForDuty(32, 100) == 13, "duty 32 (BRIGHTNESS minimum) of 100 -> 13");
    CHECK(cm0::levelForDuty(255, 100) == 100, "duty 255 -> full");
    put("brightness", "30\n");
    const uint32_t t3 = 500000;
    CHECK(cm0::dimmerOpenAt(g_dir.c_str(), t3), "reopen for the app level");
    cm0::dimmerSetAppDuty(255);
    CHECK(level() == 100, "BRIGHTNESS 255: the panel goes to full");
    cm0::dimmerSetAppDuty(128);
    CHECK(level() == 50, "BRIGHTNESS 128: half");
    cm0::dimmerTick(t3 + cm0::DIM_AFTER_MS + 1);
    CHECK(cm0::dimmed() && level() == 2, "the idle dim still wins over the app level");
    cm0::dimmerSetAppDuty(64);
    CHECK(level() == 2, "a new app level while dimmed waits");
    CHECK(cm0::dimmerKey(28, true, t3 + cm0::DIM_AFTER_MS + 100), "a key wakes it (swallowed)");
    CHECK(!cm0::dimmed() && level() == 25, "...to the app's latest level (64 -> 25)");
    cm0::dimmerKey(28, false, t3 + cm0::DIM_AFTER_MS + 200);
    cm0::dimmerSetAppDuty(16);
    CHECK(level() == 6, "POWER SAVER's dim duty (16) dims the real panel");
    cm0::dimmerClose();
    CHECK(level() == 30, "exit puts back the launcher's level, not the app's");

    // A second writer on wake (the system's zeropowerd, 2026-11-30): it
    // turned the screen off after 5 idle minutes, saving the level it found
    // -- ours, dimmed -- and writes that back on the same key that wakes us.
    // Whoever writes last wins, so for a short while after a wake the dimmer
    // puts its level back over any other non-zero one.
    put("brightness", "30\n");
    const uint32_t t4 = 900000;
    CHECK(cm0::dimmerOpenAt(g_dir.c_str(), t4), "reopen for the wake guard");
    cm0::dimmerSetAppDuty(128);                       // the app's level: 50
    cm0::dimmerTick(t4 + cm0::DIM_AFTER_MS + 1);
    CHECK(cm0::dimmed() && level() == 2, "guard: dimmed to 2");
    put("brightness", "0\n");                         // zeropowerd: screen off
    const uint32_t tw = t4 + 400000;
    CHECK(cm0::dimmerKey(28, true, tw), "guard: the key wakes it (swallowed)");
    CHECK(level() == 50, "guard: the dimmer writes 50");
    put("brightness", "2\n");                         // zeropowerd: its saved level, after ours
    cm0::dimmerTick(tw + 40);
    CHECK(!cm0::dimmed() && level() == 50, "guard: a stale 2 written after the wake goes back to 50");
    put("brightness", "2\n");                         // and again, a second later
    cm0::dimmerTick(tw + 1000);
    CHECK(level() == 50, "guard: ...every time within the window");
    put("brightness", "0\n");                         // a screen-off is not ours to undo
    cm0::dimmerTick(tw + 1500);
    CHECK(level() == 0, "guard: a 0 (screen off) is left alone");
    put("brightness", "40\n");                        // after the window: someone else's choice
    cm0::dimmerTick(tw + cm0::WAKE_GUARD_MS + 10);
    CHECK(level() == 40, "guard: after the window, another level is left alone");
    cm0::dimmerKey(28, false, tw + 100);
    cm0::dimmerClose();

    // Exit with someone else's level up, the app's level the same as the
    // launcher's (the device, 2026-11-30: both 50; zeropowerd's stale 2 was
    // showing, the dimmer believed 50, wrote nothing on exit, and the
    // launcher came back at 2): the launcher's level goes back regardless.
    put("brightness", "50\n");
    const uint32_t t5 = 2000000;
    CHECK(cm0::dimmerOpenAt(g_dir.c_str(), t5), "reopen for the exit check");
    cm0::dimmerSetAppDuty(128);                        // 50: the launcher's level too
    put("brightness", "2\n");                         // a stale level, outside any guard window
    cm0::dimmerClose();
    CHECK(level() == 50, "exit: the launcher's level back over a level written by someone else");

    // An alert wakes the screen (dimmerWake, no key) while zeropowerd still
    // believes it is off; the NEXT key makes zeropowerd write its stale
    // level. That key is not a wake for the dimmer, so the guard is armed
    // on every key press too.
    put("brightness", "50\n");
    const uint32_t t6 = 3000000;
    CHECK(cm0::dimmerOpenAt(g_dir.c_str(), t6), "reopen for the alert wake");
    cm0::dimmerSetAppDuty(128);
    cm0::dimmerTick(t6 + cm0::DIM_AFTER_MS + 1);
    put("brightness", "0\n");                          // zeropowerd: screen off
    const uint32_t ta = t6 + 500000;
    CHECK(cm0::dimmerWake(ta), "alert: dimmerWake lights a dimmed screen");
    CHECK(level() == 50, "alert: to the app's level");
    const uint32_t tk = ta + 20000;                    // long after the wake's guard
    CHECK(!cm0::dimmerKey(28, true, tk), "alert: the next key goes to the app");
    put("brightness", "2\n");                          // zeropowerd: "key: screen back on"
    cm0::dimmerTick(tk + 40);
    CHECK(level() == 50, "alert: zeropowerd's stale write on that key is put back");
    cm0::dimmerKey(28, false, tk + 100);
    cm0::dimmerClose();

    // Screen already off (brightness 0) when the minute is up: left alone.
    put("brightness", "0\n");
    CHECK(cm0::dimmerOpenAt(g_dir.c_str(), 0), "reopen");
    cm0::dimmerTick(cm0::DIM_AFTER_MS + 1);
    CHECK(!cm0::dimmed() && level() == 0, "backlight already 0: not touched");
    cm0::dimmerClose();

    unlink((g_dir + "/brightness").c_str());
    unlink((g_dir + "/max_brightness").c_str());
    rmdir(g_dir.c_str());
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
