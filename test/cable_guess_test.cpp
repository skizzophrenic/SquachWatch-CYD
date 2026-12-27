// On the cable or not, and full or not, from one voltage (cable_guess.h).
#include "test_util.h"
#include "cable_guess.h"
struct Bench {
    CableGuess g; uint32_t t = 0; uint16_t load = 1; bool host = false;
    void run(int secs, int from, int to) { const int k = secs / 2; for (int i = 1; i <= k; i++) { t += 2000; g.sample(t, (uint16_t)(from + (to - from) * i / k + (i * 7) % 5 - 2), load, host); } }
};
int main() {
    suite("On the cable");
    { Bench b; b.run(60, 3800, 3799); ck("resting: no cable", !b.g.cable);
      b.run(8, 3870, 3872); ck("plugged in: seen in under ten seconds", b.g.cable);
      b.run(1200, 3872, 3990); ck("and still there twenty minutes on", b.g.cable);
      b.run(8, 3920, 3919); ck("pulled out: seen in under ten seconds", !b.g.cable);
      b.run(600, 3919, 3900); ck("and stays out", !b.g.cable); }
    suite("What used to pass for a cable");
    { Bench b; b.run(60, 3700, 3699); b.load = 2; b.run(60, 3760, 3762); ck("the screen went dark: no cable", !b.g.cable); }
    { Bench b; b.run(60, 3700, 3699); for (int i = 0; i < 40; i++) { b.run(4, 3640, 3640); b.run(20, 3700, 3699); } ck("a radio talking, over and over: no cable", !b.g.cable); }
    { Bench b; b.run(60, 3700, 3699); b.run(4, 3790, 3790); b.run(60, 3700, 3699); ck("two odd readings: no cable", !b.g.cable); }
    { Bench b; b.run(6, 4120, 4180); ck("the first seconds after a start: no cable", !b.g.cable); }
    suite("Full, and unplugged");
    { Bench b; b.run(60, 4090, 4090); b.run(20, 4150, 4152); ck("on the cable at the top", b.g.cable); b.run(3600, 4152, 4200); ck("still on", b.g.cable);
      b.run(400, 4172, 4165); ck("it only drops 30 mV: seen out within a few minutes", !b.g.cable); }
    { Bench b; b.host = true; b.run(600, 4200, 4150); ck("a computer on the USB is a cable whatever the voltage does", b.g.cable); b.host = false; b.run(600, 4150, 4140); ck("until it is not", !b.g.cable); }
    suite("CHARGE MODE: is it full?");
    { FullGuess f; f.begin(0); uint32_t t = 0; int m = 0; for (; m < 150; m++) { t += 60000; f.sample(t, (uint16_t)(3700 + m * 500 / 150)); } ck("climbing: not yet", !f.full);
      for (int i = 0; i < 50; i++) { t += 60000; f.sample(t, (uint16_t)(4198 + i % 3)); } ck("flat for fifty minutes: still topping up", !f.full);
      for (int i = 0; i < 15; i++) { t += 60000; f.sample(t, (uint16_t)(4198 + i % 3)); } ck("flat for an hour: full", f.full); }
    { FullGuess f; f.begin(0); uint32_t t = 0; for (int m = 0; m < 60; m++) { t += 60000; f.sample(t, (uint16_t)(4100 + m * 100 / 60)); } for (int i = 0; i < 12; i++) { t += 60000; f.sample(t, 4178); } ck("the charger let go and it eased back: full", f.full);
      const uint32_t was = f.fullAt; for (int i = 0; i < 300; i++) { t += 60000; f.sample(t, 4100); } ck("and once full it stays said", f.full && f.fullAt == was); }
    { FullGuess f; f.begin(0); uint32_t t = 0; for (int m = 0; m < 400; m++) { t += 60000; f.sample(t, 3900); } ck("flat a long way down is not full", !f.full); }
    { FullGuess f; f.begin(0); uint32_t t = 0; for (int m = 0; m < 200; m++) { t += 60000; f.sample(t, (uint16_t)(4140 - m)); } ck("nothing plugged in, and falling: not full", !f.full); }
    { FullGuess f; f.begin(0); for (uint32_t t = 0; t < 9000000u; t += 60000) f.sample(t, 1200); ck("no battery: never", !f.full); }
    return report();
}
