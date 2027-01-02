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
// What 700 looks in a row at that socket heard, a fifth of a second apart: 0 still, 1 moving, else the beat.
static const uint8_t HEARD[] = {
    15, 1, 1, 1, 1, 30, 15, 1, 15, 15, 30, 1, 15, 1, 30, 30, 30, 30, 31, 15, 31, 15, 1, 15, 30, 31, 30, 15, 15, 15, 15, 15, 30, 1, 15,
    1, 15, 1, 1, 1, 1, 22, 1, 1, 1, 0, 0, 0, 1, 1, 0, 0, 1, 32, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 19, 24, 22, 1, 1, 1,
    1, 17, 1, 1, 1, 1, 1, 1, 1, 30, 1, 1, 1, 1, 1, 20, 1, 1, 1, 1, 1, 1, 20, 1, 26, 1, 1, 32, 1, 1, 1, 21, 1, 1, 1,
    1, 24, 1, 32, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 28, 1, 21, 1, 1, 30, 1, 30, 1, 32, 32, 1, 1, 15, 31, 21, 1, 1,
    1, 15, 1, 1, 1, 1, 1, 1, 15, 1, 1, 1, 1, 21, 20, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 20, 1, 1, 31, 1, 26, 1, 22, 32,
    1, 1, 1, 1, 1, 1, 1, 1, 20, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 1, 1, 1, 1, 32, 1, 0, 1,
    1, 0, 0, 1, 32, 1, 1, 1, 1, 1, 32, 1, 1, 32, 0, 1, 22, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 32, 1, 1, 1, 1, 1, 1, 1,
    1, 0, 1, 0, 1, 28, 30, 30, 30, 1, 1, 30, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 15, 15, 30, 1, 15, 15, 1,
    1, 1, 1, 1, 1, 29, 1, 1, 1, 1, 1, 1, 1, 1, 1, 30, 1, 1, 1, 1, 24, 1, 24, 1, 1, 1, 1, 15, 1, 15, 1, 1, 15, 30, 30,
    30, 15, 30, 15, 15, 1, 1, 15, 1, 1, 30, 31, 1, 1, 15, 31, 1, 1, 1, 1, 30, 1, 1, 1, 30, 30, 1, 30, 1, 1, 30, 1, 1, 30, 1,
    30, 1, 15, 1, 30, 1, 1, 15, 1, 1, 1, 1, 1, 1, 1, 32, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 23, 1, 30, 30, 1, 1, 15,
    1, 1, 15, 1, 15, 30, 1, 1, 1, 31, 31, 22, 30, 1, 1, 1, 30, 30, 1, 30, 15, 15, 15, 30, 30, 15, 1, 30, 1, 15, 30, 15, 1, 1, 1,
    15, 30, 15, 30, 15, 30, 15, 1, 15, 1, 1, 15, 15, 1, 30, 15, 15, 15, 30, 30, 15, 30, 30, 30, 1, 15, 30, 15, 1, 30, 30, 30, 31, 31, 15,
    1, 30, 29, 1, 15, 15, 1, 15, 1, 15, 1, 15, 1, 30, 15, 30, 1, 15, 1, 1, 15, 15, 15, 1, 30, 15, 15, 1, 30, 15, 30, 1, 15, 15, 15,
    30, 15, 15, 0, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 31, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1,
    1, 32, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 32, 0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1,
    1, 1, 0, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 32, 0, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 0, 0, 1,
    1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 31, 1, 1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0,
    0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 1, 1, 0, 0, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1,
};
// As the board comes to hear them: the one of that moment.
static uint8_t heardAt(uint32_t ms, uint32_t start) { return HEARD[(start + ms / 190) % sizeof HEARD]; }

static int fails = 0;
static void ck(const char* what, bool ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static int noise(int mv) { int s = 0; for (int i = 0; i < 6; i++) s += rand() % (2 * mv + 1) - mv; return s / 3; }
// A battery: steady, with our own load coming and going as it likes.
static uint8_t battery(int mv, int load, int often) {
    uint16_t s[CellGuess::N]; int l = 0;
    for (uint8_t i = 0; i < CellGuess::N; i++) { if (rand() % 100 < often) l = rand() % 2 ? load : 0; s[i] = (uint16_t)(mv - l + noise(5)); }
    return CellGuess::beat(s, CellGuess::N);
}
// `secs` of plain readings two seconds apart. heard: 0 the recording that hunts,
// 1 the 700 looks that drift, 2 dead still, 3 a battery with a load of `load` mV.
static CellGuess::Is run(CellGuess& g, uint32_t& t, long secs, int kind, int mv, int load = 0, uint32_t* when = nullptr) {
    const uint32_t t0 = t, from = (uint32_t)rand(); const CellGuess::Is was = g.is;
    for (long i = 0; i < secs / 2; i++, t += 2000) {
        const int now = kind == 3 ? mv - (rand() % 2 ? load : 0) + noise(3) : mv + noise(50);
        if (g.sample(t, (uint16_t)now)) g.heard(t, kind == 0 ? recorded(rand() % 2 ? EMPTY_A : EMPTY_B, rand() % 30) : kind == 1 ? heardAt(t, from) : kind == 2 ? CellGuess::STILL : battery(mv, load, 12));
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
    bool quiet = true;
    for (int k = 0; k < DRIFTS; k++) quiet = quiet && drift(k) == CellGuess::MOVES;
    ck("the drifting looks move, and their beat goes unheard", quiet);

    // Nothing plugged in: never a battery, whatever it is doing.
    for (int kind = 0; kind < 3; kind++) {
        static const char* const SAY[] = { "an empty socket that hunts is never a battery", "nor one that drifts", "nor one that holds dead still" };
        int lit = 0;
        for (int k = 0; k < 200; k++) { CellGuess g; uint32_t t = 1000 + rand() % 9000; for (int h = 0; h < 10; h++) { run(g, t, 3600, kind, 4170); lit += g.is == CellGuess::CELL; } }
        ck(SAY[kind], lit == 0);                       // two thousand hours of each
    }
    { CellGuess g; uint32_t t = 1000, when = 0; run(g, t, 60, 0, 4170, 0, &when); ck("the hunting one is known for what it is within ten seconds", g.is == CellGuess::EMPTY && when <= 10000); }
    { CellGuess g; uint32_t t = 1000; for (int i = 0; i < 400; i++, t += 2000) g.sample(t, i % 15 ? 3800 : 4170); ck("a voltage that only dips now and then proves nothing", g.is != CellGuess::CELL); }
    { CellGuess g; g.sample(1000, 300); ck("a pin that just floats: none", g.is == CellGuess::EMPTY); }

    // A battery.
    { CellGuess g; uint32_t t = 1000, when = 0; run(g, t, 60, 3, 3750, 40, &when); ck("a battery in use is one within half a minute", g.is == CellGuess::CELL && when <= 30000); }
    { CellGuess g; uint32_t t = 1000; run(g, t, 60, 0, 4170); run(g, t, 60, 3, 3800, 20); ck("also one plugged in where there was none", g.is == CellGuess::CELL); }
    {
        CellGuess g; uint32_t t = 1000; bool kept = true;
        run(g, t, 60, 3, 3800, 20);
        for (int h = 0; h < 300; h++) kept = kept && run(g, t, 3600, 3, 4180, 15) == CellGuess::CELL;
        ck("and still one on the charger, three hundred hours on", kept);
        for (int h = 0; h < 300; h++) kept = kept && run(g, t, 3600, 3, 4000, 45) == CellGuess::CELL;
        ck("and off it with our load pulling it about", kept);
        ck("pulled out, it is gone within five minutes of hunting", run(g, t, 300, 0, 4170) == CellGuess::EMPTY);
    }
    { CellGuess g; g.is = CellGuess::CELL; uint32_t t = 1000; ck("remembered from before a restart, full and on the charger", run(g, t, 3600, 3, 4180, 15) == CellGuess::CELL); }
    printf(fails ? "%d FAILED\n" : "cell_guess: all ok\n", fails);
    return fails ? 1 : 0;
}
