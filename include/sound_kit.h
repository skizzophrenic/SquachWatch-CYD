// SquachWatch-CYD -- the sounds themselves: the sets, what each one plays for
// each thing that happens, and the maths that turns a recipe into samples.
//
// No Arduino in here, so test/sound_kit_test.cpp can render every sound on the
// PC. The speaker, its queue and the rules for when a sound may play are in
// sound.cpp; what the owner picked is in settings.h.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "state.h"

namespace SoundKit {

// What can make a sound that the owner can choose. The order is saved in
// flash (Settings::soundPick), so new ones go at the end.
enum Event : uint8_t {
    EV_TRACKER = 0, EV_CAMERA, EV_POLICE, EV_DRONE, EV_HACKER, EV_OTHER,
    EV_WATCH, EV_SQUAD, EV_LOW,
    EV_MSG, EV_VISIT, EV_THROW, EV_LAND, EV_PLUG, EV_UNPLUG,
    EV_FIX, EV_LOST,
    EV_COUNT
};
// The sets. Saved too: CLASSIC is what every board played before there were sets.
enum Set : uint8_t { SET_TALK = 0, SET_WOODS, SET_NIGHT, SET_TOON, SET_CONTROL, SET_CLASSIC, SET_COUNT };
constexpr uint8_t SET_DEFAULT = SET_NIGHT;
constexpr uint8_t PICK_OFF = 255;                 // this event stays silent

const char* setName(uint8_t set);                 // "LATE NIGHT"
const char* soundName(uint8_t set, uint8_t ev);   // "TWO NOTES UP"; "SILENT" for PICK_OFF

// Which event a newly found device is.
Event eventFor(DetectionType t);

// HOW OFTEN new devices may speak.
enum Often : uint8_t { CALM = 0, RARE, EVERY_ONE, OFTEN_COUNT };
// CALM: a gap between any two, and each kind speaks once and then rests; odds
// and ends stay quiet; drones and hacking tools do not wait for the gap.
// RARE: drones and hacking tools only. A must-hear catch (must_hear.h) always
// plays, whatever this is set to. Pure, for the tests; the caller keeps `g`.
constexpr uint32_t CALM_GAP_MS = 8000, KIND_REST_MS = 120000;
struct Gate { uint32_t lastAt = 0; uint32_t kindAt[EV_COUNT] = {}; bool any = false; bool kindAny[EV_COUNT] = {}; };
bool mayPlay(Gate& g, uint8_t often, Event ev, bool mustHear, uint32_t now);

// ---- recipes (sound_kit.cpp explains the fields) ----------------------------
struct Part {
    uint8_t  kind, wave, flags;
    int16_t  off;
    uint16_t ms, gap;
    uint8_t  a, h, lv;
    uint16_t p[4];
    uint8_t  v[4];
    float    k[4];
};
struct Recipe { const Part* p; uint8_t n; uint16_t echoMs; float fb, mix, gain; const char* name; };
enum : uint8_t { TONE = 0, NOISE, VOICE, BELL, AIR, PLUCK, KALIMBA };
enum : uint8_t { SQ = 0, TRI, SIN, SAW };
enum : uint8_t { WITH = 1, COS = 2 };
constexpr uint32_t RATE = 16000;                  // plenty for tones under 4 kHz
constexpr uint8_t  PARTS_MAX = 12;

// The recipe a set plays for an event.
const Recipe& recipe(uint8_t set, uint8_t ev);
// The sounds outside the sets: a pet's own, and the show's.
enum Extra : uint8_t { X_CLIPPY = 0, X_TOAST_POP, X_LAND_TOASTER, X_LAND_YETI, X_WD_TICK,
                       X_SHOW_STING, X_SHOW_JINGLE, X_SHOW_SIREN, X_SHOW_OUTRO, X_DRONE, X_OINK, X_COUNT };
const Recipe& extra(uint8_t x);

// When each part starts, in ms; the return is how long the parts run.
int layOut(const Recipe& s, int* start);
// The whole sound at full level, `mul` times its written pitch. `alloc` and
// `release` find the memory; nullptr if there was none. release() the result.
float* render(const Recipe& s, float mul, int& total, void* (*alloc)(size_t), void (*release)(void*));
// A soft limiter: untouched under 0.7, then rounding off toward 1.
float  soft(float v);
// Helpers for a board that has no room for a whole sound and makes it as it
// plays: the pitch at u = 0..1, and the envelope at sample n of N.
float  along(const uint16_t* p, float u);
float  envelope(const Part& st, int n, int N);

}  // namespace SoundKit
