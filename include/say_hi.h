// SquachWatch-CYD — SAY HI: put a short message on a Pwnagotchi's own screen.
//
// Pwnagotchis find each other by broadcasting a name and a face over WiFi
// (signatures.h, pwnagotchiRead). One that hears another greets it by name:
// "Hello <name>! Nice to meet you." So this broadcasts one of those, once
// somebody has picked what to say, with the message where the name goes.
//
// What goes out, and when: only while the SAY HI screen is up and SENDING, a
// minute at most, on WiFi channels 1 to 11. The message, a face, and an
// identity and address made up on the spot and never used again; nothing that
// is this board's. It leaves out the settings and the handshake counter, so no
// other SquachWatch takes it for a Pwnagotchi. DetectionEngine::beaconOut() is
// what sends it, and will send nothing else.
//
// The idea of greeting them from a small board is Palnagotchi's
// (github.com/viniciusbo/m5-palnagotchi).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "state.h"

// Not on the boards whose WiFi is another chip's (the Tab5 and the CrowPanel
// P4s, all TAB5 here), nor the Cardputer Zero (its Makefile says 0).
#ifndef SQW_SAY_HI
#if defined(TAB5)
#define SQW_SAY_HI 0
#else
#define SQW_SAY_HI 1
#endif
#endif

namespace SayHi {

// What fits on a Pwnagotchi's friend line, beside the bars and the counts.
constexpr uint8_t  TEXT_MAX = 24;
constexpr uint32_t SEND_MS  = 60000;      // how long one goes on for
constexpr uint32_t EVERY_MS = 150;        // and how often

// A face as sixteen bits: they arrive as UTF-8, and only a couple of dozen exist.
constexpr uint16_t faceKey(const char* s, uint32_t h = 2166136261u) {
    return *s ? faceKey(s + 1, (h ^ (uint8_t)*s) * 16777619u) : (uint16_t)(h ^ (h >> 16));
}
// ...in letters our fonts have, and in a word. Both for one it does not know, too.
struct Face { const char* art; const char* word; };
Face face(uint16_t key);

// The ready-made lines. Each reads right inside "Hello ...!", and is 18
// characters at most, which is what half of a 240-wide screen holds.
constexpr uint8_t LINES = 6;
const char* line(uint8_t i);

// Is this something to say hi to? By what the detector writes as its vendor.
bool offered(DetectionType t, const char* vendor);

// From the WiFi callback: a Pwnagotchi was heard, and the face it was making.
void heard(const uint8_t mac[6], uint16_t face);

// The one on the screen. target() forgets whatever was being said.
void target(const uint8_t mac[6], const char* name);
const char* who();
uint16_t theirFace();                     // 0 until it has been heard since target()
uint32_t heardAt();                       // millis(), 0 likewise

bool start(const char* text, uint32_t now);   // false: nothing in it that can be sent
void stop();
bool sending(uint32_t now);
const char* text();
uint8_t  secondsLeft(uint32_t now);
uint16_t sentCount();

// When one is due, the frame to send; 0 when it is not. sent() once it went out:
// one that could not (the radio was on another band, or resting) is due again.
uint16_t due(uint8_t* out, size_t cap, uint32_t now);
void     sent(uint32_t now);
constexpr size_t FRAME_MAX = 320;

// The frame itself, for due() and the tests. 0 when it does not fit.
uint16_t build(uint8_t* out, size_t cap, const char* text, const uint8_t id[32], const uint8_t from[6], uint16_t seconds);
}
