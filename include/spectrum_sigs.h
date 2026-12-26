#pragma once
// Who is on the band: SpectrumModel's levels sorted into signals, each with a
// name and how well it fits that name. Rules of thumb on width, on how much of
// the time it is there and on whether it stays put -- nothing is decoded. No
// radio and no screen in here, so the emulator and the host tests run it.
#include <stdint.h>
namespace SpectrumSigs {
enum class Kind : uint8_t { JAMMER, CAMERA, MICROWAVE, WIFI, BLUETOOTH, ZIGBEE };
struct Sig {
    Kind     kind;
    uint8_t  ch;           // WIFI: its channel
    uint8_t  half;         // half its width in MHz; 0: it hops about
    uint8_t  duty;         // % of the time
    uint8_t  sure;         // how well it fits its own name, %
    uint8_t  alt[2], altPct[2];   // the next best fits: matchName(), %
    uint16_t mhz;          // its middle
    uint32_t since, seen;  // first and last heard, ms
    uint64_t cells;        // half seconds it was heard in, the newest in bit 0
};
constexpr int MAX = 10;
void reset();
void endSweep(uint32_t now);       // after SpectrumModel::endSweep()
int  count();
const Sig& at(int i);              // the odd ones out first, then WiFi, then the small fry
int  find(uint16_t key);           // -1: gone
uint16_t key(const Sig& s);        // the same signal gives the same key, on any day
bool same(uint16_t a, uint16_t b);  // two keys that could be one signal, allowing for a channel or two of blur
inline bool odd(const Sig& s) { return s.kind <= Kind::MICROWAVE; }   // not something every house has
void name(const Sig& s, char* out, int n);
const char* matchName(uint8_t m);
// Thin bursts in this sweep: where the hoppers landed.
int  bursts();
uint16_t burstMhz(int i);
uint8_t  burstLevel(int i);
}
