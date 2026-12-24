// SquachWatch-CYD — a film's soundtrack (SQUACHWATCH THEATER), on the boards
// with a speaker and PSRAM: <name>.wav beside <name>.sqr on the card, made by
// tools/theater/make_sound.py. No file, or SOUND not on ALL: a silent film.
//
// The sound leads and the picture follows: sync() is called once a frame with
// where the film would be by the show's own clock, and gives back where the
// speaker is. Nobody has to say pause: a film that stops asking (the remote is
// up, a game waits for its answer, the news cut in) goes quiet by itself, and
// picks up at the right word when it asks again.
//
// One task on core 0 does all the card work and keeps about eight seconds
// ahead in PSRAM; sound.cpp's task takes the samples from there.
#pragma once
#include <stdint.h>
#include <sound.h>   // not "sound.h": the Cardputer Zero has its own, first on its path

#if SQW_SPEAKER && defined(BOARD_HAS_PSRAM) && !defined(ZLX_ESP32_2)
#define SQW_FILM_SOUND 1
#else
#define SQW_FILM_SOUND 0
#endif

namespace FilmSound {
#if SQW_FILM_SOUND
void open(const char* base);        // the reel's path without its ending; returns at once
void close();                       // returns at once
// Film time in, film time out. The remote's SOUND key turns it on and off. A
// film somebody picked needs nothing else; a bumper (picked = false) comes on by
// itself, so it keeps the show's own rules too: SOUND on ALL, not dimmed, not night.
uint32_t sync(uint32_t filmMs, bool picked = true);
bool bumperMay();                   // a bumper would be heard right now
// sound.cpp's task:
bool wanted();                      // a film is running and wants the speaker
int  pull(int16_t* out, int n);     // up to n samples; fewer when the card is behind or it is over
void wrote(int n);                  // n of the film's samples went to the speaker's queue
void started();                     // the speaker is awake for the film
void stopped();                     // and asleep again
#else
inline void open(const char*) {}
inline void close() {}
inline bool bumperMay() { return false; }
inline uint32_t sync(uint32_t filmMs, bool = true) { return filmMs; }
#endif
}
