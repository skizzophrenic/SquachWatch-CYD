// SquachWatch-CYD — button-cursor key debounce (include/debounced_key.h).
// The cube/zhengchen VOL/BOOT keys are read raw in smallKeysRead(): a
// mechanical bounce shorter than the debounce window must never become a
// cursor step, a press, or a long-press. Header-only, pure arithmetic.
#include "test_util.h"
#include "debounced_key.h"

int main() {
    suite("A clean press is adopted after the window, once");
    {
        DebouncedKey k;
        bool edge = false;
        edge = k.update(true, 1000) || edge;   // raw falls: window starts
        ck("not adopted on the first sample", !k.down);
        edge = k.update(true, 1024) || edge;   // 24 ms: still inside
        ck("not adopted at 24 ms", !k.down && !edge);
        edge = k.update(true, 1025) || edge;   // 25 ms: adopted
        ck("adopted at 25 ms, one edge", k.down && edge);
        ck("no second edge while held", !k.update(true, 1100) && k.down);
        ck("release adopted after the window", k.update(false, 1200) == false && k.down);
        ck("release lands at +25 ms", k.update(false, 1225) && !k.down);
    }

    suite("A bounce pulse inside the window is swallowed whole");
    {
        DebouncedKey k;
        k.update(true, 0);              // bounce: down for 10 ms...
        k.update(false, 10);            // ...and back up before adoption
        bool everDown = k.down;
        for (uint32_t t = 11; t < 500; t += 7) everDown = everDown || k.down, k.update(false, t);
        ck("a 10 ms pulse never becomes a press", !everDown);
        // Bounce ON the real press: down, up at 10 ms, down again for good.
        k.update(true, 500);
        k.update(false, 510);
        k.update(true, 520);            // the real fall restarts the window
        k.update(true, 544);
        ck("press restart needs a fresh window", !k.down);
        k.update(true, 545);
        ck("...and then adopts", k.down);
    }

    suite("Bounce on release does not re-press");
    {
        DebouncedKey k;
        k.update(true, 0);
        k.update(true, 25);             // adopted down
        k.update(false, 100);           // release bounce...
        k.update(true, 110);            // ...back down inside the window
        k.update(true, 500);
        ck("still down, no phantom release", k.down);
        k.update(false, 600);
        k.update(false, 625);
        ck("a sustained release adopts", !k.down);
    }
    return report();
}
