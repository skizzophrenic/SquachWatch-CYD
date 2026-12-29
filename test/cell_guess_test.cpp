// The empty battery socket (include/cell_guess.h), against readings taken off a
// real one: a Freenove 2.8" S3 with no battery, 2026-12-29, 0.88 ms apart.
#include "cell_guess.h"
#include <cstdio>
#include <cstdlib>
static const uint16_t EMPTY_A[] = {
    4178, 4174, 4183, 4184, 4188, 4176, 4163, 4160, 4157, 4169, 4158, 4145, 4155, 4148, 4149, 4144, 4138, 4134, 4132, 4143,
    4133, 4154, 4158, 4166, 4158, 4174, 4165, 4173, 4175, 4167, 4174, 4174, 4171, 4176, 4173, 4170, 4169, 4169, 4169, 4163,
    4163, 4159, 4157, 4152, 4154, 4148, 4153, 4147, 4144, 4142, 4141, 4132, 4128, 4138, 4141, 4152, 4156, 4164, 4168, 4165,
    4170, 4171, 4173, 4174, 4175, 4179, 4183, 4171, 4175, 4174, 4173, 4172, 4170, 4172, 4168, 4165, 4163, 4159, 4159, 4153,
    4154, 4142, 4154, 4149, 4147, 4146, 4143, 4136, 4127, 4133, 4145, 4145, 4153, 4158, 4161, 4169, 4169, 4172, 4172, 4171,
    4174, 4169, 4174, 4173, 4176, 4173, 4172, 4171, 4172, 4168, 4162, 4152, 4163, 4161, 4157, 4156, 4155, 4151, 4153, 4150,
    4149, 4145, 4142, 4140, 4137,
};
static const uint16_t EMPTY_B[] = {
    4146, 4141, 4135, 4126, 4148, 4140, 4155, 4153, 4172, 4170, 4169, 4168, 4170, 4168, 4158, 4180, 4166, 4177, 4170, 4172,
    4173, 4169, 4167, 4163, 4162, 4154, 4152, 4156, 4152, 4151, 4149, 4145, 4147, 4147, 4138, 4132, 4133, 4133, 4143, 4145,
    4152, 4150, 4161, 4168, 4169, 4172, 4173, 4174, 4176, 4175, 4175, 4174, 4176, 4174, 4178, 4164, 4166, 4172, 4169, 4169,
    4168, 4161, 4161, 4156, 4156, 4152, 4145, 4150, 4151, 4147, 4142, 4134, 4136, 4132, 4136, 4140, 4153, 4154, 4160, 4160,
    4165, 4169, 4170, 4171, 4173, 4179, 4176, 4181, 4175, 4174, 4174, 4173, 4175, 4171, 4171, 4171, 4170, 4166, 4155, 4165,
    4164, 4157, 4155, 4154, 4150, 4156, 4145, 4143, 4144, 4139, 4131, 4134, 4131, 4139, 4143, 4146, 4154, 4157, 4164, 4165,
    4169, 4167, 4171, 4172, 4175,
};
static int fails = 0;
static void ck(const char* what, bool ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static uint8_t recorded(const uint16_t* v, int from) {
    uint16_t s[CellGuess::N]; uint8_t n = 0;
    for (int i = from; i < 125 && n < CellGuess::N; i += 2) s[n++] = v[i];
    return CellGuess::beat(s, n);
}
static int noise(int mv) { int s = 0; for (int i = 0; i < 6; i++) s += rand() % (2 * mv + 1) - mv; return s / 3; }
// A battery: steady, with our own load coming and going as it likes.
static uint8_t battery(int mv, int load, int often) {
    uint16_t s[CellGuess::N]; int l = 0;
    for (uint8_t i = 0; i < CellGuess::N; i++) { if (rand() % 100 < often) l = rand() % 2 ? load : 0; s[i] = (uint16_t)(mv - l + noise(5)); }
    return CellGuess::beat(s, CellGuess::N);
}
static CellGuess::Is watch(int secs, int kind, int mv, int load, uint32_t* when = nullptr, CellGuess* keep = nullptr) {
    CellGuess own; CellGuess& g = keep ? *keep : own;
    static uint32_t t = 1000;
    const uint32_t t0 = t;
    const CellGuess::Is was = g.is;
    for (int i = 0; i < secs / 2; i++, t += 2000) {
        const uint16_t now = kind ? (uint16_t)(mv - (rand() % 2 ? load : 0) + noise(3)) : EMPTY_A[rand() % 125];
        if (g.sample(t, now)) g.heard(t, kind ? battery(mv, load, 12) : recorded(rand() % 2 ? EMPTY_A : EMPTY_B, rand() % 30));
        if (when && g.is != was) { *when = t - t0; when = nullptr; }
    }
    return g.is;
}
int main() {
    srand(7);
    bool all = true;
    for (int i = 0; i < 40; i++) { const uint8_t a = recorded(EMPTY_A, i), b = recorded(EMPTY_B, i); all = all && a >= 15 && a <= 20 && b >= 15 && b <= 20; }
    ck("the empty socket's beat is heard from wherever the look starts", all);
    int wrong = 0;
    for (int i = 0; i < 20000; i++) wrong += battery(4150, 0, 0) != 0;
    ck("a battery sitting still has none", wrong == 0);
    wrong = 0;
    for (int i = 0; i < 20000; i++) wrong += battery(4150, 40, 12) != 0;
    ck("and hardly ever with our load jumping 40 mV about", wrong < 2000);
    uint32_t when = 0;
    ck("nothing plugged in: no battery", watch(60, 0, 0, 0, &when) == CellGuess::EMPTY);
    ck("known within ten seconds", when > 0 && when <= 10000);
    bool ever = false;
    for (int i = 0; i < 300; i++) ever = ever || watch(3600, 1, 4150, 40) != CellGuess::CELL;
    ck("a full battery under a jumpy load is a battery, three hundred hours running", !ever);
    when = 0;
    ck("a half empty one at the first reading", watch(4, 1, 3800, 20, &when) == CellGuess::CELL && when == 0);
    { CellGuess g; watch(60, 0, 0, 0, nullptr, &g); ck("one plugged in later", watch(40, 1, 3900, 10, nullptr, &g) == CellGuess::CELL); }
    { CellGuess g; watch(60, 0, 0, 0, nullptr, &g); ck("a full one plugged in later", watch(40, 1, 4180, 10, nullptr, &g) == CellGuess::CELL);
      ck("and pulled out again, within ten minutes", watch(600, 0, 0, 0, nullptr, &g) == CellGuess::EMPTY); }
    { CellGuess g; g.sample(1000, 300); ck("a pin that just floats: none", g.is == CellGuess::EMPTY); }
    printf(fails ? "%d FAILED\n" : "cell_guess: all ok\n", fails);
    return fails ? 1 : 0;
}
