// SquachWatch-CYD -- what SIGNAL MODE remembers between episodes.
//
// One small NVS blob ("htpshow"): the episode count, what happened in the
// last episode (for PREVIOUSLY ON HTP and the score), the week's tally and
// its top five (for the Sunday recap), which commercials have aired (for
// the collection and the secret one), and the remote's choices (which
// segments air, favourites, the show's sound). Written once an episode, at
// most; the show runs a loop every two or three minutes.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace ShowMem {

constexpr uint8_t ADS_N   = 23;      // the commercials; the 24th is the secret
constexpr uint8_t TOP_N   = 5;
constexpr uint8_t TITLE_N = 16;

// The segments the remote can switch. OFF skips it, FAV airs it more.
enum Seg : uint8_t { S_OPEN = 0, S_STORIES, S_SCENE, S_NUMBERS, S_ADS, S_BAND, S_N };
enum Pick : uint8_t { P_ON = 0, P_FAV, P_OFF };

struct Top { uint8_t type; char title[TITLE_N]; uint16_t score; };

void begin();

// ---- episodes ---------------------------------------------------------------
uint32_t episode();                     // the one airing now, from 1
// The last one: its counts and its biggest guest, for PREVIOUSLY ON HTP.
bool     hasPrevious();
void     previous(uint8_t counts[3], uint8_t& type, const char*& title);
// An episode ended. counts: drones, tags, cameras seen in it; the biggest
// guest of the night (type 255: none). newCounts: what was new this episode,
// added to the week. Saves.
void     endEpisode(const uint8_t counts[3], uint8_t bestType, const char* bestTitle, const uint8_t newCounts[3], uint32_t localDay);

// ---- the week (Monday to Sunday) --------------------------------------------
void        weekCounts(uint16_t thisWeek[3], uint16_t lastWeek[3]);
uint8_t     topCount();
const Top&  topAt(uint8_t i);           // 0 is the biggest
// A candidate for the week's top five; the same device is kept once.
void        offerTop(uint8_t type, const char* title, uint16_t score);

// ---- commercials ------------------------------------------------------------
bool     markAd(uint8_t i);             // true the first time it airs
bool     adSeen(uint8_t i);
uint8_t  adsSeen();                     // of ADS_N
bool     secretUnlocked();              // all ADS_N seen

// ---- the remote ---------------------------------------------------------------
Pick     pick(Seg s);
void     setPick(Seg s, Pick p);
bool     sound();
void     setSound(bool on);
uint8_t  sleepMin();                    // 0 off, 30, 60, 90 (not kept across restarts)
void     setSleepMin(uint8_t m);
// How fast the show runs, in quarters of real time: 1 is 1/2X, 2 is the
// show's 1X (half real time, so every screen has time to be read), 3 is 1.5X, 4 is 2X.
uint8_t  speed();
void     setSpeed(uint8_t q);
// The movie's text, off the remote's TEXT page. Captions: 1 small, 2
// medium, 3 big, 4 off; the banter bubbles: 1 small, 2 medium, 3 big.
// Both 0 until first set (the board's own default).
uint8_t  ccSize();
void     setCcSize(uint8_t z);
uint8_t  bnSize();
void     setBnSize(uint8_t z);
// Where the movie's text sits, off the remote's TEXT page: 1 captions on
// the film's top and the gang's bubbles on the seats, 2 swapped (captions
// just over the heads, bubbles up top), 3 both up top; 0 until first set.
uint8_t  ccPlace();
void     setCcPlace(uint8_t p);
// A game reel's choice clocks, off the TEXT page: 1 normal, 2 hard (every
// choice timed, and quicker), 3 off (only the mashing ones); 0 until set.
uint8_t  gameTimers();
void     setGameTimers(uint8_t m);
// The remote's VHS LOOK: scanlines, colour slip, wobble and glitches over
// the show. On until it is switched off.
bool     tape();
void     setTape(bool on);
// The endings found in a game reel, one bit each, kept by its name.
uint32_t gameEnds(const char* film);
void     addGameEnd(const char* film, int idx);
// The remote lesson (REMOTE 101) airs at most REMOTE_LESSONS times ever;
// the count only goes up when one actually starts.
constexpr uint8_t REMOTE_LESSONS = 5;
uint8_t  remoteLessons();
void     markRemoteLesson();

void     reset();
// The week index of a local day: Monday-start weeks.
uint32_t weekOf(uint32_t localDay);

}  // namespace ShowMem
