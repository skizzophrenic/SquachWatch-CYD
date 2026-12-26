#pragma once
// What SPECTRUM knows about the 2.4 GHz band, and what it makes of it. No
// radio and no screen in here, so the emulator and the host tests run it.
//
// 512 bins of 156.25 kHz, 2402 to 2482 MHz, fed a piece at a time. The
// receiver hears a usable 25 MHz, so it listens on 1, 6 and 11 -- each of the
// three channels nearly every WiFi network sits on is heard whole, in one go
// -- and on 13 for the last of the band.
#include <stdint.h>
namespace SpectrumModel {
constexpr int HOPS = 4, BINS = 512, HOP_MAX = 160;
constexpr uint8_t  HOP_CHANNEL[HOPS] = { 1, 6, 11, 13 };
constexpr uint16_t HOP_AT[HOPS + 1]  = { 0, 144, 304, 464, BINS };   // first bin of each
constexpr int hopBins(int h) { return HOP_AT[h + 1] - HOP_AT[h]; }

enum class Kind : uint8_t { LISTENING, QUIET, BUSY, STEADY, FLOODED };
struct Verdict {
    Kind     kind;
    uint8_t  busyCh, busyPct;   // the busiest WiFi channel and how much of the time it is in use
    uint8_t  bestCh, bestPct;   // the quietest of 1, 6 and 11
    uint16_t mhz;               // STEADY: the middle of it
    uint8_t  wide;              // ...and how many MHz across
};

void reset();
// One hop, hopBins() of each: for each bin the strongest level (half dB over the quiet floor)
// and how many of `looks` looks found something there.
void feed(int hop, const uint8_t* level, const uint8_t* hits, uint8_t looks);
// Once every hop has been fed. `now` in ms.
void endSweep(uint32_t now);
const uint8_t* level();         // this sweep, half dB over the floor
const uint8_t* peak();          // the same, falling slowly
uint8_t  busyPct(int bin);      // % of the time in use, lately
uint8_t  channelPct(int ch);    // ...over a WiFi channel's 20 MHz, 1..13
uint16_t binMhz(int bin);
int      mhzBin(int mhz);
const Verdict& verdict();
void headline(char* a, int an, char* b, int bn);   // the verdict in words
}
