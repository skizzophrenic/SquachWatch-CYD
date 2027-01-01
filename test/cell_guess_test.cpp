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
static uint8_t recorded(const uint16_t* v, int from) {
    uint16_t s[CellGuess::N]; uint8_t n = 0;
    for (int i = from; i < 125 && n < CellGuess::N; i += 2) s[n++] = v[i];
    return CellGuess::beat(s, n);
}
// The same board on 2027-01-01, 2 ms apart, around 4190 mV: the beat under a
// drift. Six whole looks, none of which the check can hear.
static const int8_t DRIFT[][64] = {
    { -20, -12, -28, -18, -36, -10, -3, 3, 8, 6, 7, 1, 2, -2, -5, -13, -19, -24, -31, -30, -19, -19, 4, 6, 1, 7, 2, -4, -3, -6, -12, -18, -25, -29, -32, -19, -8, 1, 5, 6, 15, 6, 16, 4, -5, -12, -19, -23, -29, -34, -20, -7, 0, 7, 11, 29, 41, 56, 61, 63, 62, 63, 63, 59 },
    { -11, -15, -15, -11, 9, 21, 35, 40, 42, 43, 41, 41, 36, 35, 30, 18, 19, 6, 4, -10, -16, -25, -37, -41, -43, -41, -35, -22, -3, -12, -11, -14, -14, -17, -20, -26, -30, -33, -45, -49, -54, -40, -28, -18, -15, -14, 8, 18, 35, 38, 41, 43, 44, 41, 38, 34, 25, 17, 11, 3, 1, -8, -13, -22 },
    { 31, 30, 32, 41, 28, 24, 19, 12, 2, -11, -10, -15, -25, -32, -38, -50, -56, -63, -50, -45, -29, -26, -25, -24, -23, -26, -3, 20, 27, 30, 34, 36, 31, 31, 14, 26, 35, 23, 4, 0, -7, -6, -12, 2, 18, 30, 42, 39, 38, 42, 36, 29, 25, 6, 15, 4, -1, -8, -17, -24, -31, -37, -50, -54 },
    { 14, 4, 0, -4, -14, -17, -26, -35, -43, -54, -59, -71, -53, -37, -12, -2, 18, 22, 26, 29, 23, 24, 22, 27, 7, 2, -3, -2, 18, 25, 32, 51, 43, 39, 45, 14, 36, 44, 46, 46, 48, 45, 45, 42, 31, 26, 22, 16, 3, -3, -8, -20, -27, -32, -40, -51, -57, -53, -48, -39, -31, -24, -27, -25 },
    { 2, -3, -8, 1, -22, -27, -33, -36, -29, -18, -13, 1, 1, 4, 2, 1, -1, -9, -8, -17, -17, -30, -36, -37, -19, -12, 0, 14, 27, 48, 56, 56, 58, 58, 56, 55, 62, 46, 44, 33, 23, 19, 8, 6, -6, -19, -23, -28, -33, -20, -14, -1, 0, 5, 1, 3, 0, -18, -1, -18, -20, -26, -46, -36 },
    { 36, 33, 36, 8, 16, 31, 42, 46, 49, 52, 50, 43, 41, 38, 32, 28, 17, 6, 3, -5, -12, -21, -33, -37, -17, -50, -55, -47, -29, -22, -20, -17, -25, -13, -24, -25, -19, -35, -46, -50, -55, -70, -46, -33, -24, -20, -17, -11, 7, 27, 34, 38, 39, 41, 36, 34, 33, 27, 22, 11, 6, -5, -8, -12 },
};
static constexpr int DRIFTS = sizeof DRIFT / sizeof DRIFT[0];
static uint8_t drift(int k) {
    uint16_t s[CellGuess::N];
    for (int i = 0; i < CellGuess::N; i++) s[i] = (uint16_t)(4190 + DRIFT[k][i]);
    return CellGuess::beat(s, CellGuess::N);
}
// What the looks at that empty socket heard: 69 of 120 nothing, the rest a beat.
static uint8_t drifting() { return rand() % 120 < 69 ? drift(rand() % DRIFTS) : recorded(rand() % 2 ? EMPTY_A : EMPTY_B, rand() % 30); }
static int fails = 0;
static void ck(const char* what, bool ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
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
    for (int i = 0; i < 20000; i++) wrong += battery(4150, 0, 0) != CellGuess::STILL;
    ck("a battery sitting still has none", wrong == 0);
    wrong = 0;
    for (int i = 0; i < 20000; i++) wrong += battery(4150, 40, 12) > CellGuess::MOVES;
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
    {
        bool quiet = true;
        for (int k = 0; k < DRIFTS; k++) quiet = quiet && drift(k) == CellGuess::MOVES;
        ck("the drifting looks move, and their beat goes unheard", quiet);
        CellGuess g; uint32_t t = 1000, known = 0; long wrongly = 0;
        for (long i = 0; i < 1800L * 2000; i++, t += 2000) {      // two thousand hours
            if (g.sample(t, (uint16_t)(4190 + DRIFT[i % DRIFTS][i % 64]))) g.heard(t, drifting());
            if (!known && g.is != CellGuess::ASKING) known = t;
            if (g.is == CellGuess::CELL) wrongly++;
        }
        printf("      known after %u s, wrong for %ld readings of 3600000\n", (unsigned)(known / 1000), wrongly);
        ck("a drifting empty socket is never a battery, two thousand hours running", wrongly == 0);
        ck("a battery plugged into it is one within a minute", watch(60, 1, 4180, 10, nullptr, &g) == CellGuess::CELL);
        ck("and a jumpy one within five", ([] { CellGuess e; e.is = CellGuess::EMPTY; e.votes = CellGuess::MOST; e.looked = true; return watch(300, 1, 4150, 40, nullptr, &e); })() == CellGuess::CELL);
    }
    { CellGuess g; g.sample(1000, 300); ck("a pin that just floats: none", g.is == CellGuess::EMPTY); }
    printf(fails ? "%d FAILED\n" : "cell_guess: all ok\n", fails);
    return fails ? 1 : 0;
}
