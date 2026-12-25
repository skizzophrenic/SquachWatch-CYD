// SquachWatch-CYD -- SIGNAL MODE. See ui_signal.h.
// Not in the old two-slot stepping-stone build (extra_script.py).
#if !defined(SQW_STEPPING_STONE)
#include "plain_words.h"
#include "due.h"
#include <string>
#include "film_sound.h"
#include "word_ram.h"
#include "row_pen.h"
#include "ui_signal.h"
#include "kittens_back.h"   // movie night: Kittens from behind
#include "backrow_art.h"    // movie night: the rest of the back row, from behind
#include "void_eye.h"       // the Void Squachy's stars, as his outfit runs them
#include "show_fonts.h"
#include "art_shelf.h"
#include "updater_screen.h"   // its plain letters, for when the shelf is not there
#include "theme.h"
#include "squachy.h"
#include "settings.h"
#include "clock.h"
#include "privacy.h"
#include "detection_info.h"
#include "device_info.h"
#include "show_memory.h"
#include "regulars.h"
#include "sound.h"
#include "pet.h"
#include "news_feed.h"   // THE WIRE and the ticker's HEADLINES
#include "ui_notice.h"   // the games on the card say an alert over their picture
#include "police_card.h"
#include "theater.h"     // SQUACHWATCH THEATER: a real film off the SD card
#include "alley/alley_mode.h"   // the cat lets go of her memory while the show is on
#include "frame_push.h"  // ... and, on the S3 boards, its film in full colour (SQW_FILM16)
#include <esp_heap_caps.h>
#include "december.h"    // [sw]: the chef's hat goes on without the Santa one
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <algorithm>
#if SQUACH_MESH
#include "meshtalk.h"
#include "meshmsg.h"
#endif

namespace {

// ---- colours (the broadcast's own, not the palette's) ----------------------
// One copy of a sum the show does thousands of times, called rather than pasted
// in at every use: SX() and SY() alone are used about 5,000 times.
#define SHARED __attribute__((noinline, pure))
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
constexpr uint16_t C_INK    = rgb(6, 6, 26);
constexpr uint16_t C_PANEL  = rgb(20, 18, 42);
constexpr uint16_t C_LINE   = rgb(42, 39, 64);
constexpr uint16_t C_MUTE   = rgb(154, 149, 180);
constexpr uint16_t C_TEXT   = rgb(199, 195, 220);
constexpr uint16_t C_CYAN   = rgb(56, 232, 255);
constexpr uint16_t C_PINK   = rgb(255, 63, 176);
constexpr uint16_t C_YEL    = rgb(255, 210, 63);
constexpr uint16_t C_GRN    = rgb(92, 255, 122);
constexpr uint16_t C_RED    = rgb(255, 59, 59);
constexpr uint16_t C_GOLD   = rgb(168, 128, 31);
constexpr uint16_t C_ORANGE = rgb(255, 138, 61);
constexpr uint16_t C_PURPLE = rgb(190, 120, 255);
constexpr uint16_t C_WHITE  = 0xFFFF;
constexpr uint16_t C_BLACK  = 0x0000;

// The ribbed panels: two tones each.
struct Pal { uint16_t a, b; };
constexpr Pal PAL_CAM   = { rgb(18, 28, 72),  rgb(30, 48, 110) };
constexpr Pal PAL_HOT   = { rgb(70, 10, 60),  rgb(120, 20, 95) };
constexpr Pal PAL_RED   = { rgb(80, 10, 14),  rgb(130, 20, 24) };
constexpr Pal PAL_GRN   = { rgb(8, 48, 30),   rgb(14, 82, 50) };
constexpr Pal PAL_GOLD  = { rgb(70, 50, 8),   rgb(110, 82, 16) };
constexpr Pal PAL_PURP  = { rgb(40, 14, 70),  rgb(66, 24, 110) };
constexpr Pal PAL_DARK  = { rgb(11, 10, 34),  rgb(18, 15, 51) };
constexpr Pal PAL_LIT   = { rgb(58, 10, 10),  rgb(96, 16, 16) };   // the set, lit red for BREAKING
constexpr Pal PAL_CLEAR = { rgb(10, 58, 30),  rgb(15, 79, 42) };   // and green when it's over

// ---- a little randomness that is the same for the same frame ---------------
uint32_t s_rng = 0x9E3779B9u;
inline uint32_t rnd() { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
inline uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
SHARED float unit(uint32_t x) { return (hash32(x) & 0xFFFF) / 65536.0f; }
// Motion: how far through [a, b) t is, and two curves.
SHARED float prog(uint32_t t, uint32_t a, uint32_t b) { return t <= a ? 0.0f : t >= b ? 1.0f : (float)(t - a) / (float)(b - a); }
inline float out3(float x) { const float y = 1.0f - x; return 1.0f - y * y * y; }
inline float ease(float x) { return x < 0.5f ? 2 * x * x : 1 - (-2 * x + 2) * (-2 * x + 2) / 2; }
uint16_t mix565(uint16_t a, uint16_t b, float k) {
    const int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)(((int)(ar + (br - ar) * k) << 11) | ((int)(ag + (bg - ag) * k) << 5) | (int)(ab + (bb - ab) * k));
}

bool isTracker(DetectionType t) { return t == DetectionType::AIRTAG || t == DetectionType::SAMSUNG_TAG || t == DetectionType::GOOGLE_TAG || t == DetectionType::TILE; }
bool isCamera(DetectionType t)  { return t == DetectionType::AXON || t == DetectionType::CAMERA || t == DetectionType::RING || t == DetectionType::FLOCK || t == DetectionType::ALPR || t == DetectionType::RAVEN; }
bool isHacker(DetectionType t)  { return t == DetectionType::HACKER || t == DetectionType::DEAUTH || t == DetectionType::EVILTWIN || t == DetectionType::SKIMMER; }
bool isListen(DetectionType t)  { return t == DetectionType::LISTENER || t == DetectionType::META; }

// The real headlines the show may use: NEWS FEED on, and fetched (news_feed.h).
// Off means off at once, not at the next boot.
inline uint8_t newsN() { return Settings::newsFeed() ? NewsFeed::count() : 0; }

// ---- the rundown -------------------------------------------------------------
enum class Seg : uint8_t { STATIC, HIJACK, OPEN, DESK, GUEST, BREAKING, FIELD, BUMPER, AD, WEATHER, MAIL, NUMBERS, MUSIC, SIGNOFF, IDENT,
                          PREV, GUIDE, CAST, SQUAD, WEEK, TELETHON, COLLECT, CALL, OFFAIR, NYE, BDAY,
                          BLOOPER, KNOW, AFTER, REMOTEHOW, CATCHNUM, ROUNDUP, BACKROW, SHORT,
                          CREATURE, TRAILER, CLIFFIE,     // (CLIFFIE: the serial; SERIAL is taken by Arduino)
                          TRAFFIC, MARKETS, MEMORIAM, CORRECT, COLDCASE, HILITES, PANEL, INVEST, LETTERS,   // the newsroom's own (ui_signal_staff.h)
                          WIRE,     // real headlines (ui_signal_wire.h)
                          SW_CARD, SW_BUMP, SW_BIT, HEADROOM, CARDBUMP,   // [sw] squachwatch, the 3 AM block (ui_signal_sw.h)
                          GREETZ, CHOPPER,                // drawn by code: the cracktro and the helicopter (ui_signal_fx.h)
                          APART, FIGHT };                 // the teardown and the boxing game (ui_signal_apart.h, ui_signal_fight.h)
// MOVIE NIGHT (ui_signal_riff.h): the feature, the short, the double bill, the trailer, the serial.
constexpr uint16_t BACKROW_MS = 34000, SHORT_MS = 30000, CREATURE_MS = 54000, TRAILER_MS = 12000, CLIFFIE_MS = 24000;
constexpr uint16_t GREETZ_MS = 18000, CHOPPER_MS = 18400, APART_MS = 27000, FIGHT_MS = 60000;
struct Item { Seg kind; uint16_t ms; uint8_t arg; };   // arg: the guest slot or the ad
constexpr uint8_t RUN_CAP = 32;
Item     s_run[RUN_CAP];
uint8_t  s_runN = 0, s_idx = 0;
uint32_t s_segStart = 0, s_loop = 0, s_lastNow = 0;
// The show's own clock: real time scaled by the remote's SPEED. Segments
// start, run and end on it; the sleep timer and ad spacing keep real time.
uint32_t s_showClock = 0, s_showLast = 0; uint8_t s_showFrac = 0;
bool     s_fresh = true;

// A guest is a copy, not a pointer: the log moves under us.
struct Guest {
    uint8_t       mac[6];
    DetectionType type;
    int8_t        rssi;
    uint32_t      firstSeen, lastSeen;
    uint8_t       stops;
    uint16_t      hits;
    uint8_t       ch;
    bool          hot;          // breaking
    char          title[22];
};
constexpr uint8_t GUEST_CAP = 4;
Guest   s_guest[GUEST_CAP];
uint8_t s_guestN = 0;
uint32_t s_lastBreakAt = 0;   // the last cut-in
uint16_t s_heldBreaks = 0;    // catches held off it since, for the crawl
int8_t  s_story = -1;           // the guest a tap opens, or -1
Guest   s_break;                // a fresh catch that cut in
constexpr uint16_t BREAK_MS = 21000;   // the cut-in: card, anchor, WHAT TO DO (7 s, then Kittens), how it ends
// YAH, I KNOW: the ticker's button on WHAT TO DO. A tap snoozes the device
// for an hour (main.cpp, through uiSignalTakeSnooze) and the show goes on.
bool     s_knowOn = false; int16_t s_knowX = 0, s_knowY = 0, s_knowW = 0, s_knowH = 0;
uint8_t  s_knowMac[6]; bool s_knowPending = false;
bool    s_breakPending = false;
bool    s_breakMust = false;   // ...and it is police gear or the like: movie night stops for it
uint32_t s_tearUntil = 0;
// The field report: who it's about (-1: the quiet room), where, and
// whether the feed drops this time.
int8_t  s_fieldG = -1;
uint8_t s_fieldPlace = 0;
bool    s_fieldLost = false;

// Where things were drawn, for taps.
int16_t s_monX = 0, s_monY = 0, s_monW = 0, s_monH = 0;
int16_t s_modeX = 0, s_modeY = 0, s_modeW = 0, s_modeH = 0;
int16_t s_hostX = 0, s_hostY = 0, s_hostW = 0, s_hostH = 0;
inline void tapArea(int x, int y, int w, int h) { s_monX = (int16_t)x; s_monY = (int16_t)y; s_monW = (int16_t)w; s_monH = (int16_t)h; }

// ---- outfits (OutfitId order in squachy.cpp) ---------------------------------
constexpr int8_t O_PLAIN = 0, O_TANOOKI = 1, O_UNICORN = 2, O_TINFOIL = 3, O_SHADOW = 4, O_PLUMBER = 5, O_TALL = 6, O_SPACE = 7,
                 O_BLUR = 8, O_CAPTAIN = 9, O_WOLF = 10, O_CHROME = 11, O_VOID = 12, O_PARKA = 13, O_SHARK = 14,
                 O_YZZERD = 15, O_9000 = 16, O_SHAMBLER = 17, O_ONE = 18, O_STRIPES = 19, O_MOTH = 20, O_REDWINGS = 21;
// The cast: a base outfit and a second worn over it (-1 for none).
struct Costume { int8_t base, top; };
constexpr Costume CAST_HOST   = { -1, -1 };            // the user's own outfit
constexpr Costume CAST_BAND   = { O_9000, O_ONE };     // the hair, and the glasses
constexpr Costume CAST_WX     = { O_PARKA, -1 };
inline Costume wear(int8_t o) { return { o, -1 }; }

// ---- what kind of night it is ------------------------------------------------
// The clock picks the slot and the holiday; once a loop a roll picks a rare
// event. All three dress the same rundown: the set's colours, who sits at the
// desk, the titles and the lines. The emulator can force any of them.
enum Slot : uint8_t { SL_NEWS = 0, SL_MORNING, SL_LATE, SL_FRIDAY, SL_OFFAIR };
enum Hol  : uint8_t { HO_NONE = 0, HO_HALLOWEEN, HO_SQUACHMAS, HO_NYE, HO_NEWYEAR, HO_FOOLS, HO_BIRTHDAY };
enum Rare : uint8_t { RA_NONE = 0, RA_HIJACK, RA_STANDIN, RA_1957, RA_TELETHON, RA_DOUBLE };
uint8_t s_slot = SL_NEWS, s_hol = HO_NONE, s_rare = RA_NONE;
int8_t  s_forceSlot = -1, s_forceHol = -1, s_forceRare = -1;
int8_t  s_soloKind = -1; uint8_t s_soloArg = 0;   // the emulator: one segment, over and over
// The emulator's movie night: which feature (-1: tonight's catch), the film
// snapping, and a sequel's part.
int8_t  s_forceMovie = -1; bool s_forceSnap = false; uint8_t s_forcePart = 0;
// A movie stopped for a serious catch picks up here: its slot in the run, and how far in.
int8_t  s_movieResumeIdx = -1; uint32_t s_movieResumeT = 0;
// The creature double feature's nights: Fridays, Halloween, and every fourth movie night.
inline bool creatureNight() { return s_hol == HO_HALLOWEEN || s_slot == SL_FRIDAY || (s_loop / 3) % 4 == 3; }
inline bool isMovieNight(Seg k) { return k == Seg::BACKROW || k == Seg::SHORT || k == Seg::CREATURE || k == Seg::TRAILER || k == Seg::CLIFFIE; }
uint32_t s_adOkAt = 0;                              // no commercial break before this (0: any time)
bool    s_hijackDesk = false;     // the band has the desk (RA_HIJACK's DESK)
// The remote: open or not, the sleep timer, the channel number after a skip,
// and where its chip on the strip was drawn.
bool     s_remote = false;
// The remote's NOW SHOWING: FILMS opens it (the key is there only when the
// card has films). The list is on the heap only while it is open; its tab
// shows the films (0) or the games (1).
bool     s_picker = false;
bool     s_remoteFilms = false;   // the card had films when the remote opened: MOVIES is on it
bool     s_remoteGames = false;   // and games: GAMES on the news remote
bool     s_remoteMovie = false;   // the remote opened over movie night: NEXT reads NEWSROOM
bool     s_showsPage = false;     // the remote's SHOWS page (the six toggles) is up
uint32_t s_packHintAt = 0;   // when MOVIES or GAMES was tapped with nothing on the card: the footer says where to get the pack
uint8_t  s_remoteFilmN = 0, s_remoteGameN = 0;   // what the card had when the remote opened
uint8_t  s_pickTab = 0;
int      s_pickPage = 0;    // NOW SHOWING's page, when a tab has more than fit
bool     s_textPage = false;   // the remote's TEXT page is up
Theater::Listing* s_pickList = nullptr;
int      s_pickN = 0;
constexpr int PICK_MAX = 32;   // films and games together (was 8: anything past that never showed)
int s_pickCap = 0;             // how many s_pickList holds: 32 needs 2.8 KB in one piece, more than a busy CYD has
// The NOW SHOWING list: as big as the heap allows (32, else 16, 8, 4), so a
// classic ESP32 with only a small block free still lists the first few.
static bool pickAlloc() {
    if (s_pickList) return true;
#if !defined(BOARD_HAS_PSRAM)
    // A board without PSRAM lists into Theater's fixed kilobyte of scratch: taken off
    // the heap at tap time the list left the card no room to open its folder (errno
    // 12), and the scratch is idle until a game's clip reads into it, which is after
    // the remote has closed and let the list go (drawFrame below).
    { size_t n = 0; char* s = Theater::scratch(&n); s_pickList = (Theater::Listing*)s; s_pickCap = (int)(n / sizeof(Theater::Listing)); return s_pickCap > 0; }
#endif
    for (int n = PICK_MAX; n >= 4; n /= 2) {
        s_pickList = (Theater::Listing*)malloc(sizeof(Theater::Listing) * n);
        if (s_pickList) { s_pickCap = n; return true; }
    }
    s_pickCap = 0; return false;
}
static void pickFree() {
#if !defined(BOARD_HAS_PSRAM)
    if (s_pickList != (Theater::Listing*)Theater::scratch(nullptr)) free(s_pickList);
#else
    free(s_pickList);
#endif
    s_pickList = nullptr; s_pickCap = 0;
}
// The open tab's films or games only: each tab fits the room a CYD can spare.
static int pickRelist() {
    const int n = pickAlloc() ? Theater::list(s_pickList, s_pickCap, s_pickTab ? 1 : 0) : 0;
    Serial.printf("[remote] %s: %d listed (room %d)\n", s_pickTab ? "games" : "films", n, s_pickCap);
    return n;
}
// MOVIE on the remote: movie after movie (a pre-show, then a feature) until
// NEXT, or a tag following you, which cuts in and then goes back to the movie.
bool     s_movieMode = false;
// A card film or game picked on NOW SHOWING: the next back row plays it.
// Otherwise the back row (and every movie night) is the show's own films.
bool     s_filmWant = false;
// [sw] squachwatch (ui_signal_sw.h): the run is a [sw] block; when a takeover
// ends (show clock); when the next one is due with no clock; the day one ran
// with a clock; NEXT out of the 3 AM block keeps the news on till then.
bool     s_swOn = false, s_swDress = false;
uint32_t s_bumpNextAt = 0, s_swBumpAt = 0;   // the news's next bumper, and [sw]'s (sooner: every two to four minutes)
uint32_t s_swUntil = 0, s_swNextAt = 0, s_swDay = 0, s_swSkipUntil = 0;
uint8_t  s_swBump = 0, s_swBit = 0;
uint32_t s_swMovieAt = 0;   // the show clock when [sw] last ran its late movie (0: not tonight yet)
constexpr uint8_t SW_BITS_N = 5, SW_COUNT_N = 10, SW_BUMP_MOV = 20;   // the bits, the bumps, and the late movie's two bumps
constexpr uint16_t SW_CARD_MS = 4500, SW_BUMP_MS = 4500;
constexpr uint16_t HEADROOM_MS = 3800;
constexpr uint16_t CARDBUMP_MS = 16000;   // a card bumper (ui_signal_riff.h): set to the clip's own length once it's open   // the Max Headroom interruption (ui_signal_headroom.h)
// It cuts in between segments about once an hour of show. Its cast: four the
// show draws (ui_signal_headroom.h) and the painted Squachy, which is the boot
// intro's short cut, played by main.cpp (uiSignalTakeIntro).
constexpr uint8_t  HR_PAINTED = 4;
uint32_t s_hrNextAt = 0;   // the show clock it is next due at (0: not set yet)
uint8_t  s_hrLast = 0xFF;  // who cut in last, so nobody does twice running
bool     s_introOk = false, s_introWant = false;
uint16_t swBitMs(uint8_t b);
void swFireFree();   // the cooking hour's fires (ui_signal_sw.h)
uint32_t s_remoteAt = 0;        // the last tap on it: left alone 15 s, it closes
uint32_t s_sleepAt = 0;
bool     s_sleepDue = false, s_sleepSignoff = false;
uint32_t s_chUntil = 0;
int16_t  s_tvX = 0, s_tvY = 0, s_tvW = 0, s_tvH = 0;
int16_t  s_rgX = 0, s_rgY = 0, s_rgW = 0, s_rgH = 0;   // IN RANGE on the strip: the log
// Local day -> year, month, day (Howard Hinnant's civil-from-days).
void civil(uint32_t day, int& y, int& m, int& d) {
    const int32_t z = (int32_t)day + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    const uint32_t doe = (uint32_t)(z - era * 146097);
    const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1); m = (int)(mp < 10 ? mp + 3 : mp - 9); y = (int)yoe + era * 400 + (m <= 2);
}
uint8_t slotNow() {
    if (s_forceSlot >= 0) return (uint8_t)s_forceSlot;
    if (!Clock::trusted()) return SL_NEWS;
    const uint8_t h = Clock::hour();
    if (h >= 3 && h < 6) return SL_OFFAIR;
    if (h >= 6 && h < 10) return SL_MORNING;
    if (h >= 23 || h < 3) return SL_LATE;
    if (Clock::weekday() == 5 && h >= 19) return SL_FRIDAY;
    return SL_NEWS;
}
uint8_t holidayNow() {
    if (s_forceHol >= 0) return (uint8_t)s_forceHol;
    if (!Clock::trusted()) return HO_NONE;
    int y, m, d; civil(Clock::localDay(), y, m, d);
    if (m == 10 && d == 31) return HO_HALLOWEEN;
    if (m == 12 && (d == 24 || d == 25)) return HO_SQUACHMAS;
    if (m == 12 && d == 31 && Clock::hour() >= 20) return HO_NYE;
    if (m == 1 && d == 1 && Clock::hour() < 3) return HO_NEWYEAR;
    if (m == 4 && d == 1) return HO_FOOLS;
    if (m == 8 && d == 26) return HO_BIRTHDAY;          // the first commit, 2026
    return HO_NONE;
}
// ---- the staff -----------------------------------------------------------------------
// Squachy anchors most nights; the rest of the newsroom have their shifts,
// their own segments and seats on THE PANEL (ui_signal_staff.h). One outfit
// each; Meaty the intern is a pet.
enum Staff : uint8_t { ST_SQUACHY = 0, ST_TINFOIL, ST_ELDER, ST_DALE, ST_CAPTAIN, ST_SUNNY, ST_JAWS, ST_ORBIT, ST_LEFTY, ST_NIGHT, ST_MEATY, ST_N };
struct StaffInfo { const char* name; const char* role; int8_t outfit; uint16_t c; };
const StaffInfo STAFF[ST_N] = {
    { "SQUACHY",         "ANCHOR * HTP NEWS",             -1,         C_PINK },
    { "AGENT TINFOIL",   "INVESTIGATIONS * LATE",         O_TINFOIL,  C_GRN },
    { "THE ELDER",       "ANCHOR EMERITUS * 2400 BAUD",   O_YZZERD,   C_PURPLE },
    { "OVERNIGHT DALE",  "OVERNIGHT DESK * HOUR 72",      O_SHAMBLER, rgb(150, 210, 120) },
    { "CAPTAIN SIGNAL",  "WEEKEND DESK * SEA STORIES",    O_CAPTAIN,  C_YEL },
    { "SUNNY",           "GOOD NEWS DESK",                O_UNICORN,  C_PINK },
    { "BIG JAWS",        "SPORTS * SIGNAL STRENGTH",      O_SHARK,    C_CYAN },
    { "COMMANDER ORBIT", "FIELD DESK * FROM ORBIT",       O_SPACE,    C_CYAN },
    { "LEFTY",           "CONSUMER WATCH * WORK RELEASE", O_STRIPES,  C_ORANGE },
    { "NIGHTDESK",       "ANCHOR * SUNGLASSES ON",        O_ONE,      C_GRN },
    { "MEATY",           "INTERN * CUE CARDS",            -1,         C_ORANGE },
};
uint8_t s_anchor = ST_SQUACHY; int8_t s_forceAnchor = -1;
inline Costume staffLook(uint8_t st) { return STAFF[st].outfit >= 0 ? wear(STAFF[st].outfit) : CAST_HOST; }
// Who sits at the desk tonight.
Costume castHost() {
    if (s_hijackDesk) return CAST_BAND;
    if (s_rare == RA_STANDIN) return wear(O_SHARK);
    if (s_hol == HO_HALLOWEEN) return wear(O_SHAMBLER);
    if (s_hol == HO_SQUACHMAS) return wear(O_PARKA);
    return staffLook(s_anchor);
}
// The set's colours tonight.
constexpr Pal PAL_MORN  = { rgb(96, 54, 20),  rgb(140, 84, 30) };
constexpr Pal PAL_LATE  = { rgb(6, 7, 26),    rgb(11, 13, 40) };
constexpr Pal PAL_SPOOK = { rgb(70, 30, 4),   rgb(110, 50, 8) };
constexpr Pal PAL_XMAS  = { rgb(8, 52, 26),   rgb(90, 14, 18) };
constexpr Pal PAL_GREY  = { rgb(40, 40, 40),  rgb(58, 58, 58) };
Pal deskPal() {
    if (s_hijackDesk) return PAL_RED;
    if (s_rare == RA_1957) return PAL_GREY;
    if (s_hol == HO_HALLOWEEN) return PAL_SPOOK;
    if (s_hol == HO_SQUACHMAS) return PAL_XMAS;
    if (s_slot == SL_MORNING) return PAL_MORN;
    if (s_slot == SL_LATE) return PAL_LATE;
    if (s_slot == SL_FRIDAY) return PAL_PURP;
    return PAL_CAM;
}
// The name on the anchor's strap.
const char* anchorName() { return s_hijackDesk ? "KILOWATT" : s_rare == RA_STANDIN ? "BRUCE" : s_rare == RA_1957 ? "SQUACHY SR." : STAFF[s_anchor].name; }
const char* callName() {
    static const char* const CALL[ST_N] = { "SQUACHY", "TINFOIL", "ELDER", "DALE", "CAPTAIN", "SUNNY", "JAWS", "COMMANDER", "LEFTY", "NIGHTDESK", "MEATY" };
    return s_hijackDesk ? "KILOWATT" : s_rare == RA_STANDIN ? "BRUCE" : CALL[s_anchor];
}
uint16_t anchorC() { return s_hijackDesk ? C_RED : s_rare == RA_NONE ? STAFF[s_anchor].c : C_PINK; }
const char* anchorRole() {
    if (s_hijackDesk) return "ANCHOR * SELF-APPOINTED";
    if (s_rare == RA_STANDIN) return "FILLING IN * NOT AN ANCHOR";
    if (s_rare == RA_1957) return "ANCHOR * 1957";
    if (s_anchor != ST_SQUACHY) return STAFF[s_anchor].role;
    if (s_slot == SL_MORNING) return "GOOD MORNING HTP";
    if (s_slot == SL_LATE) return "HTP AFTER DARK";
    if (s_slot == SL_FRIDAY) return "FRIDAY NIGHT SPECIAL";
    // The name card's running joke: a new title most nights.
    static const char* const ROLES[] = { "ANCHOR * HTP NEWS", "HOST, ALLEGEDLY", "ANCHOR * SOMEHOW", "LEGALLY A NEWS GUY",
                                         "ANCHOR * NOT A COSTUME", "31337 YEARS ON THE AIR", "BIGFOOT. NOT A FOOT.", "ANCHOR * HAS A BADGE" };
    return ROLES[(s_loop * 5 + 1) % (sizeof(ROLES) / sizeof(ROLES[0]))];
}
// The show's title tonight, for the open.
const char* showTitle() {
    if (s_rare == RA_1957) return "HTP NEWSREEL";
    if (s_hol == HO_HALLOWEEN) return "HORROR HOUR";
    if (s_hol == HO_SQUACHMAS) return "SQUACHMAS";
    if (s_slot == SL_MORNING) return "GOOD MORNING";
    if (s_slot == SL_LATE) return "AFTER DARK";
    if (s_slot == SL_FRIDAY) return "FRIDAY NIGHT";
    return "HTP NEWS";
}

using VP = Squachy::VisitPose;
using BS = Theme::BangersSize;
#include "ui_signal_parts.h"

// The field reporter goes where the story is. Each place has its weather
// (a real background) and its coat.
struct Place { const char* name; Settings::Background bg; int8_t outfit; };
const Place PLACES[] = {
    { "THE BACK YARD",   Settings::Background::SNOWFALL,  O_PARKA },
    { "THE KITCHEN",     Settings::Background::FIRE,      O_SHADOW },
    { "THE PARKING LOT", Settings::Background::SYNTHWAVE, O_SHADOW },
    { "THE PORCH",       Settings::Background::FIREFLIES, O_SHADOW },
    { "THE CAR",         Settings::Background::STARFIELD, O_SPACE },
    { "THE SERVER ROOM", Settings::Background::DIGITAL,   O_SHADOW },
};
constexpr uint8_t PLACES_N = sizeof(PLACES) / sizeof(PLACES[0]);

// ---- the words ---------------------------------------------------------------
// Lines are templates: %N the guest's name, %T its type, %D its dBm, %M minutes
// since it was first seen, %P how many places it has been with us, %K how
// many devices are on the log, %C the busiest WiFi channel, %B the Bluetooth
// count. '|' breaks a line. Who says it: H host, B band, G the guest (on the
// monitor), W weather, S scores.
struct Line { char who; const char* s; };
const Line L_DESK[] = {
    { 'H', "GOOD EVENING,|%K DEVICES.|ONE OF YOU IS A CAMERA." },
    { 'H', "GOOD EVENING.|I'M THE HOST.|SIT DOWN." },
    { 'H', "GOOD EVENING.|I HAVE A BAND NOW.|IT'S NOT GOING WELL." },
    { 'H', "TONIGHT: A CAMERA,|A TAG, AND WHATEVER|IS ON CHANNEL %C." },
    { 'B', "AND ME.|ONE GUY.|LEGALLY A BAND." },
    { 'H', "AND THE BAND.|HE'S ON WORK|RELEASE." },
    { 'B', "AND ME.|I'M ON 2.4 GHz.|ALWAYS." },
    { 'H', "TONIGHT: CAMERAS.|ALSO MY FEELINGS.|MOSTLY CAMERAS." },
    { 'H', "GOOD EVENING.|THE PLANET WON'T|HACK ITSELF." },
    { 'H', "SHOUT OUT TO|COLONEL PANIC.|HE STARTED ALL THIS." },
    { 'H', "LIVE FROM DEF CON.|NOT REALLY.|IT'S MY ROOM." },
    { 'B', "I GOT A BADGE.|IT BLINKS. THAT'S|MY WHOLE THING." },
    { 'H', "TONIGHT'S STORY|IS IN THAT PLACE|WHERE I PUT IT." },
    { 'B', "WE'RE NOT A GANG.|WE'RE A BAND.|OF ONE." },
};
const Line L_QUIET[] = {
    { 'H', "QUIET NIGHT.|%K ON THE LOG.|I'LL ALLOW IT." },
    { 'B', "NOBODY'S HERE.|PLAY THE AD." },
    { 'H', "NOTHING HAPPENED.|THEN SOME OF IT|STOPPED." },
    { 'H', "NO DEVICES.|I ALPHABETIZED|THEM ANYWAY." },
    { 'H', "SO QUIET I CAN|HEAR A PACKET|DROP." },
    { 'B', "NOBODY'S AROUND.|LIKE THE MOON.|BUT WITH WIFI." },
    { 'H', "EMPTY ROOM.|THE WALL OF SHEEP|IS JUST A WALL." },
};
// Guests, by what they are. Slot 0 is the introduction; the rest are the
// interview, and the band gets a word in.
const Line L_GUEST[] = {   // anything without a bank of its own
    { 'H', "OUR NEXT GUEST:|%N." },
    { 'H', "%N. -%D dBm.|IT'S IN THIS ROOM.|NOBODY LICK IT." },
    { 'B', "DO YOU GET|DENTAL?" },
    { 'G', "[ %T ]|[ -%D dBm ]" },
    { 'H', "%M WITH US.|THAT'S A REGULAR." },
    { 'H', SHOW_K_GUEST "|SEE HOW DEEP|THIS GOES." },
    { 'B', "IT BEEPS.|I BEEP. WE'RE|BASICALLY FAMILY." },
    { 'H', "IT HAS A NAME.|I'M NOT SAYING IT.|" SHOW_K_INFO " FOR THAT." },
    { 'B', "IT ASKED FOR A|GLASS OF WATER.|IT CAN'T DRINK." },
    { 'H', "%N. NICE NAME.|SOUNDS LIKE A|DEF CON TALK." },
    { 'B', "LET'S POKE IT|WITH A STICK.|A SMALL STICK." },
    { 'H', "WHAT'S IN THE|BRIEFCASE?|IT'S %T. IT GLOWS." },
};
const Line L_G_CAM[] = {
    { 'H', "OUR NEXT GUEST|IS A CAMERA.|SMILE." },
    { 'H', "IT WATCHES A|PARKING LOT.|IT HAS SEEN THINGS." },
    { 'B', "IT'S RECORDING.|I'M NOT SIGNING|A RELEASE." },
    { 'H', "ACT NATURAL.|BLINK. NOT|THAT MUCH." },
    { 'G', "[ NO COMMENT ]" },
    { 'H', "YOU'RE ON SOMEBODY|ELSE'S CAMERA.|WAVE. OR DON'T." },
    { 'B', "DOES IT HAVE|A GOOD SIDE?|I HAVE ONE." },
    { 'H', "%M OF|FOOTAGE. ALL OF|IT ME. TALKING." },
    { 'H', "THERE'S NO LIGHT|ON IT. THAT'S|THE POINT." },
    { 'H', "A FLOCK CAMERA?|COLONEL PANIC|SAW IT FIRST." },
    { 'B', "SPOT THE FED.|IT'S THE CAMERA.|IT'S ALWAYS THE CAMERA." },
    { 'H', "IT READS PLATES.|I READ COMICS.|WE ALL READ." },
};
const Line L_G_TAG[] = {
    { 'H', "A TAG.|IT'S NOT YOURS.|IS IT YOURS?" },
    { 'H', "%P.|SAME TAG.|THAT'S A PATTERN." },
    { 'B', "CHECK YOUR BAG.|CHECK YOUR CAR.|CHECK YOUR HAT." },
    { 'G', "[ BEEP ]" },
    { 'H', "IT KNOWS WHERE|YOU ARE. SO DO I.|I'M NICER." },
    { 'H', SHOW_K_GUEST "|FIND OUT WHOSE." },
    { 'B', "IT'S TINY.|THAT'S HOW|THEY GET YOU." },
    { 'H', "%M.|THAT'S NOT A TAG.|THAT'S A PET." },
    { 'B', "THAT'S NOT YOUR|BRIEFCASE. IT|GLOWS FOR A REASON." },
    { 'H', "WE SHOULD|PROBABLY PUT IT|BACK. WE WON'T." },
};
const Line L_G_DRONE[] = {
    { 'H', "A DRONE.|LOOK UP. WAVE.|OR DON'T." },
    { 'B', "I'M NOT GOING|UP THERE.|I'M A BAND." },
    { 'H', "%N, -%D dBm.|THAT'S OVER THE|HOUSE. ROUGHLY." },
    { 'G', "[ BZZZZZZ ]" },
    { 'H', "NOT A BIRD.|NOT A PLANE.|IT HAS A CAMERA." },
    { 'H', "IT CAN SEE THE|ROOF. THE ROOF|IS FINE. I THINK." },
    { 'B', "CAN IT CARRY|A SANDWICH?|ASKING FOR ME." },
    { 'B', "IT'S A BIRD.|IT'S A PLANE.|IT'S A SUBSCRIPTION." },
    { 'H', "SOMEBODY PAID|$900 TO LOOK AT|MY GUTTERS." },
};
const Line L_G_HACK[] = {
    { 'H', "A HACKER.|MESS WITH THE BEST.|YOU KNOW THE REST." },
    { 'B', "IS IT ELITE?|IT'S NOT ELITE.|IT'S A DOLPHIN." },
    { 'H', "FOR EDUCATIONAL|PURPOSES ONLY.|DON'T BE A SKID." },
    { 'G', "[ 31337 ]" },
    { 'H', "I TOLD YOU.|CHANGE YOUR|PASSWORD." },
    { 'H', "THAT WIFI IS NOT|YOUR WIFI. DON'T|ASK WHOSE." },
    { 'B', "TYPE FASTER.|THAT'S HOW|IT WORKS. RIGHT?" },
    { 'H', "HACK THE PLANET.|NOT THE ROOM.|THE ROOM IS MINE." },
    { 'B', "RISC IS GOING|TO CHANGE|EVERYTHING." },
    { 'H', "TYPE 'COOKIE'.|NO. DON'T.|I'M ALLERGIC." },
    { 'H', "THEY HACKED THE|GIBSON. THE GIBSON|IS A TOASTER." },
};
const Line L_G_LISTEN[] = {
    { 'H', "IT'S LISTENING.|SAY SOMETHING|NICE." },
    { 'B', "IT'S LISTENING.|I STARTED SINGING.|IT LEFT." },
    { 'H', "SMART GLASSES.|SMARTER THAN|THE GLASSES GUY." },
    { 'G', "[ RECORDING ]" },
    { 'H', "%N IS TAKING|NOTES. SO IS|THE BAND. BADLY." },
    { 'H', "WHISPER.|IT STILL HEARS YOU.|WHISPER ANYWAY." },
    { 'B', "I SAID NOTHING.|FOR THE RECORD.|THEIR RECORD." },
    { 'B', "IT HEARD THAT.|IT HEARD THAT TOO.|IT'S A FAN." },
    { 'H', "%N HEARS|EVERYTHING. EVEN|THE BAND. SORRY." },
};
// A guest who has been with us a while: the introduction changes.
const Line L_REGULAR[] = {
    { 'H', "BACK AGAIN.|%M.|GET A HOBBY." },
    { 'H', "%N. STILL HERE.|WE SHOULD CHARGE|RENT." },
    { 'B', "OH. IT'S YOU.|AGAIN." },
    { 'H', "A REGULAR.|%M.|THAT'S A SHIFT." },
};
// Eleven at night to five in the morning.
const Line L_LATE[] = {
    { 'H', "IT'S LATE.|GO TO BED.|I CAN'T. I'M A SHOW." },
    { 'B', "WHO'S UP?|NOBODY. GOOD.|PLAY THE AD." },
    { 'H', "LATE NIGHT.|THE DEVICES ARE|STILL UP. SO AM I." },
    { 'H', "A GUY IS SELLING|KNIVES ON CHANNEL 9.|HE LOOKS TIRED." },
    { 'H', "3 A.M. ONLY THE|HACKERS AND THE|BAND ARE UP." },
    { 'B', "LATE NIGHT.|PERFECT TIME FOR|A ROYALE. WITH WIFI." },
};
// The running gag: one a day, set up at the desk, paid off at the sign-off.
struct Gag { const char* setup; const char* payoff; };
const Gag GAGS[] = {
    { "I LOST A SPOON|TODAY. KEEP AN|EYE OUT.",            "FOUND THE SPOON.|THERE WAS NO|SPOON." },
    { "THE BAND OWES|ME TWENTY BUCKS.|WATCH HIM.",         "HE PAID ME.|IN COINS.|FROM A FOUNTAIN." },
    { "WE HAVE A NEW|SPONSOR. THEY|SEEM NICE.",            "THE SPONSOR WAS|A TENTACLE.|GOOD NIGHT." },
    { "A CAT WALKED BY|TWICE. SAME CAT.|NOTED.",            "THE CAT LEFT.|IT WAS NEVER|THE SAME CAT." },
    { "I HAVE A|HOVERBIKE NOW.|NO I DON'T.",               "THE HOVERBIKE|IS A LADDER.|TALL BRO KNEW." },
    { "TONIGHT: WE FIND|OUT WHAT CHANNEL|11 IS HIDING.",   "CHANNEL 11 WAS|EMPTY. LIKE MY|INBOX. NIGHT." },
    { "MY PASSWORD IS|'HUNTER2'. DON'T|TELL ANYONE.",          "SOMEBODY TOLD|EVERYONE. NEW ONE:|'HUNTER3'." },
    { "THE WEATHER MAN|IS A PARKA.|WE'RE LOOKING INTO IT.", "THE PARKA IS|FINE. THE MAN|IS ON VACATION." },
    { "SOMEBODY LEFT A|GARBAGE FILE ON|MY DESK. OPENING IT.", "THE GARBAGE FILE|WAS A RECIPE.|FOR GARBAGE." },
};
constexpr uint8_t GAGS_N = sizeof(GAGS) / sizeof(GAGS[0]);
// The narrator, who was there: what the anchor says at the desk, what was
// true, and where it had got to by the end of the show.
struct Truth { const char* says; const char* truth; const char* later; };
const Truth TRUTHS[] = {
    { "TONIGHT'S SHOW|IS FULLY|SCRIPTED.",              "THE SCRIPT WAS A NAPKIN.",         "SOMEBODY USED THE NAPKIN." },
    { "I'VE DONE THIS|A THOUSAND TIMES.|SUPER SIMPLE.",  "HE HAD DONE IT FOUR TIMES.",       "FIVE, NOW." },
    { "WE FIXED THE|TELEPROMPTER. IT'S|SO FREAKING COOL.", "THEY HAD MADE IT WORSE.",       "IT NOW ONLY SAYS 'GARY'." },
    { "I BUILT THIS|DESK MYSELF.|WITH SCIENCE.",         "IT WAS STICKS AND DUCT TAPE.",     "THE DESK HAS SINCE LEANED." },
    { "%K DEVICES.|I NAMED EVERY|ONE OF THEM.",          "HE NAMED TWO. BOTH ARE GARY.",     "ONE GARY LEFT EARLY." },
    { "I DIDN'T TOUCH|ANYTHING.",                        "HE HAD TOUCHED EVERYTHING.",       "SOME OF IT IS STILL BEEPING." },
    { "THE BAND AND I|GET ALONG GREAT.",           "THEY WERE NOT SPEAKING.",          "THEY SHARED A RIDE HOME. QUIETLY." },
    { "THAT NOISE WAS|PART OF THE SHOW.",                "THE NOISE WAS NOT PART OF IT.",    "THE NOISE HAS ITS OWN SHOW NOW." },
    { "I'M NOT NERVOUS.|YOU'RE NERVOUS.",                "HE WAS ON HIS THIRD SANDWICH.",    "IT WAS NOT HIS SANDWICH." },
    { "WE HAVE A|BUDGET NOW.",                           "IT WAS ELEVEN DOLLARS.",           "IT IS NOW FOUR DOLLARS." },
    { "CHANNEL %C IS|TOTALLY FINE.",                     "CHANNEL %C WAS NOT FINE.",         "NOBODY HAS CHECKED ON CHANNEL %C." },
    { "I CHANGED MY|PASSWORD. NOBODY|WILL EVER GUESS IT.", "IT WAS 'PASSWORD2'.",            "IT IS NOW 'PASSWORD3'." },
};
constexpr uint8_t TRUTHS_N = sizeof(TRUTHS) / sizeof(TRUTHS[0]);
// This show's, or none: every other show, on an ordinary night with Squachy in the chair.
const Truth* truthTonight();
// What the band plays us out with.
const char* const SONGS[] = { "THERE IS NO SPOON", "CHANNEL 6", "GARBAGE FILE", "HALCYON (ONE NOTE)", "DEJA VU (AGAIN)", "ONE DESOTO",
                        "MESS WITH THE BEST", "ROOT ACCESS BLUES", "2.4 GHz FOREVER", "THE TAG IN YOUR BAG", "I'M LEGALLY A BAND" };
constexpr uint8_t SONGS_N = sizeof(SONGS) / sizeof(SONGS[0]);
// BREAKING comes in two kinds: a tag that has been with us across places
// (a tail), and something serious in the room right now.
const Line L_BREAK[] = {
    { 'H', "BREAKING: %N.|%M.|IT'S NOT A FAN." },
    { 'B', "CUT THE MUSIC.|I'VE SEEN THIS|CAT BEFORE." },
    { 'H', "STILL HERE.|%P.|NOT A COINCIDENCE." },
    { 'H', SHOW_K_GUEST "|KNOW YOUR TAIL." },
    { 'B', "CUT THE MUSIC.|IT'S AT -%D.|THAT'S YOUR BAG." },
    { 'H', "STILL HERE.|YOU'RE NOT ELITE.|YOU'RE CLINGY." },
};
const Line L_BREAK_NOW[] = {
    { 'H', "BREAKING: %N.|IN THIS ROOM.|RIGHT NOW." },
    { 'B', "CUT THE MUSIC.|THIS ONE'S|NOT A GUEST." },
    { 'H', "-%D dBm.|THAT'S CLOSE.|THAT'S TOO CLOSE." },
    { 'H', SHOW_K_GUEST "|KNOW WHAT|IT IS." },
    { 'B', "I'M UNPLUGGING.|I'M NOT. I CAN'T.|I'M A BAND." },
    { 'H', "DON'T TYPE|ANYTHING. NOT|EVEN 'HI'." },
    { 'B', "NOBODY MOVE.|NOBODY PANIC.|NOBODY LICK IT." },
};
const Line L_WX[] = {
    { 'W', "SIGNAL WEATHER.|CH %C: PACKED." },
    { 'W', "CH %C IS A HIGHWAY|WITH NO EXIT." },
    { 'W', "BLUETOOTH: %B.|NINE ARE WATCHES." },
    { 'W', "WEAR A PARKA.|I AM A PARKA." },
    { 'W', "NOT A JOKE.|RAIN EATS|2.4 GHz." },
    { 'W', "CH %C: PACKED.|CH 11: EMPTY.|GO THERE." },
};
const Line L_SCORES[] = {
    { 'S', "THE SCORES.|NOBODY ELSE|IS KEEPING THEM." },
    { 'S', "%K DEVICES.|ONE SANDWICH." },
    { 'S', "THE SCORES.|I PRINTED THEM|OUT. FOR NO ONE." },
};
const Line L_MAIL[] = {
    { 'H', "VIEWER MAIL.|NO STAMP.|ONE HOP." },
    { 'H', "VIEWER MAIL.|I LOVE MAIL.|I FEAR MAIL." },
    { 'H', "YES. WE ALL|SAW IT." },
    { 'H', "A LETTER FROM|A VIEWER. IT'S|TYPED IN ALL CAPS." },
};
const Line L_MUSIC[] = {
    { 'H', "PLAY US OUT.|SOMETHING|HALCYON." },
    { 'B', "THIS ONE'S CALLED|'I WROTE THIS|DURING THE SHOW'." },
    { 'H', "IT'S MOSTLY|ONE NOTE.|A GOOD ONE." },
    { 'B', "THIS ONE'S CALLED|'CHANNEL %C'.|IT'S CROWDED." },
    { 'B', "THIS ONE GOES|OUT TO COLONEL|PANIC. LEGEND." },
};
const Line L_HIJACK[] = {
    { 'B', "YOUR SHOW HAD|A WEAK PASSWORD.|IT WAS 'HUNTER2'." },
    { 'B', "FOR SOMETHING|WITH A BAND." },
    { 'B', "THIS IS A|TAKEOVER.|BRING SNACKS." },
};
const Line L_SIGNOFF[] = {
    { 'B', "MESS WITH THE BEST..." },
    { 'H', "THAT'S OUR SHOW.|CHANGE YOUR|PASSWORD." },
    { 'H', "THAT'S OUR SHOW.|%K DEVICES.|ONE WAS A CAMERA." },
    { 'H', "THIS SHOW EXISTS|BECAUSE OF|COLONEL PANIC." },
    { 'B', "HYDRATE.|CHANGE PASSWORDS.|HACK THE PLANET." },
    { 'H', "YOU GUYS ARE|ABSOLUTE LEGENDS.|CATCH YOU NEXT TIME." },
};

// Lines for the kind of night it is.
const Line L_MORNING[] = {
    { 'H', "GOOD MORNING!|COFFEE IS ON.|SO ARE %K DEVICES." },
    { 'H', "RISE AND SHINE.|CHANNEL %C IS|ALREADY AWAKE." },
    { 'B', "TOO EARLY.|TOO BRIGHT.|TOO MANY BARS." },
};
const Line L_FRIDAY[] = {
    { 'H', "IT'S FRIDAY.|NO NEWS TONIGHT.|ONLY VIBES." },
    { 'B', "FRIDAY NIGHT.|THE BAND IS|THE NEWS NOW." },
    { 'H', "%K DEVICES AT|THE PARTY. NOBODY|BROUGHT CHIPS." },
};
const Line L_STANDIN[] = {
    { 'H', "UH. GOOD EVENING.|SQUACHY IS OUT.|I AM A SHARK." },
    { 'H', "TOP STORY:|THERE IS A FISH|NEAR YOU. NOM." },
    { 'B', "WHO HIRED|THE SHARK." },
};
const Line L_HIJACKDESK[] = {
    { 'B', "TOP STORY:|ME.|MORE AFTER THIS." },
    { 'B', "THE SHOW IS|MINE NOW.|SQUACHY IS FINE." },
    { 'B', "TONIGHT'S NEWS|IS A GUITAR SOLO." },
};
const Line L_1957[] = {
    { 'H', "THE TRANSISTOR|RADIO IS HERE.|IT IS A FAD." },
    { 'H', "GOOD EVENING,|AMERICA. %K|RADIOS ARE ON." },
};
const Line L_SPOOKY[] = {
    { 'H', "BRAAAINS.|ALSO %K DEVICES.|MOSTLY BRAINS." },
    { 'B', "SPOOKY.|SCARY.|STILL ON 2.4 GHz." },
};
const Line L_XMAS[] = {
    { 'H', "HAPPY HOLIDAYS.|THE TAG IN YOUR|STOCKING IS MINE." },
    { 'B', "ALL I WANT|FOR SQUACHMAS IS|CHANNEL 11." },
};
const Line L_CALL[] = {
    { 'H', "GO AHEAD, CALLER." },
    { 'H', "YOU'RE ON THE AIR.|DON'T SAY HI." },
};

// The no-repeat memory: the last line drawn from each bank.
uint8_t s_lastPick[32];
uint8_t gagToday() { return (uint8_t)((Clock::trusted() ? Clock::localDay() : s_loop / 4) % GAGS_N); }

// The facts the slots are filled from, refreshed once a frame.
struct Facts { uint8_t k, c, b, inRange; } s_facts = { 0, 6, 0, 0 };

// Draw a bank's line for this moment: which of the bank's lines is said
// `slot`-th in this segment, this loop. Never the line said in that slot last
// loop.
// Lines come off a deck: every line in a bank is said once before any of
// them comes round again, and the deck keeps its place from loop to loop.
// The same moment of the same segment always draws the same card (the memo),
// so a line holds still while it's on screen.
constexpr uint8_t DECK_N = 208;   // 196-201: THE WIRE
// The classic ESP32 keeps the marks in the part of its heap that only takes
// whole words, which nothing else wants. No room there: no marks, and a line
// may come round again sooner.
#if defined(CONFIG_IDF_TARGET_ESP32)
volatile uint32_t* s_deckUsed = nullptr;
#else
uint16_t s_deckUsed[DECK_N];
#endif
struct PickMemo { uint32_t tag; uint8_t i; };
PickMemo s_memo[16]; uint8_t s_memoAt = 0;
uint8_t deckPick(uint8_t n, uint8_t bankId, uint8_t slot) {
    if (n <= 1) return 0;
    const uint32_t tag = hash32(s_loop * 2654435761u ^ (s_idx * 40503u + 1u) ^ (bankId * 977u) ^ (slot * 131u + 7u)) | 1u;
    for (const PickMemo& m : s_memo) if (m.tag == tag) return m.i < n ? m.i : 0;
    const uint8_t row = bankId < DECK_N ? bankId : DECK_N - 1;
#if defined(CONFIG_IDF_TARGET_ESP32)
    if (!s_deckUsed) {
        s_deckUsed = (volatile uint32_t*)heap_caps_malloc(DECK_N * sizeof(uint32_t), MALLOC_CAP_32BIT | MALLOC_CAP_INTERNAL);
        if (s_deckUsed) for (int k = 0; k < DECK_N; k++) s_deckUsed[k] = 0;
    }
    uint16_t used = s_deckUsed ? (uint16_t)s_deckUsed[row] : 0;
#else
    uint16_t used = s_deckUsed[row];
#endif
    const uint16_t full = (uint16_t)(n >= 16 ? 0xFFFFu : (1u << n) - 1u);
    if ((used & full) == full) used = 0;
    uint8_t i = (uint8_t)(hash32(tag) % n);
    for (uint8_t k = 0; k < n; k++) { const uint8_t j = (uint8_t)((i + k) % n); if (!(used & (1u << (j & 15)))) { i = j; break; } }
    used |= (uint16_t)(1u << (i & 15));
#if defined(CONFIG_IDF_TARGET_ESP32)
    if (s_deckUsed)
#endif
    s_deckUsed[row] = used;
    s_memo[s_memoAt] = { tag, i }; s_memoAt = (uint8_t)((s_memoAt + 1) & 15);
    return i;
}
const Line* pickLine(const Line* bank, uint8_t n, uint8_t bankId, uint8_t slot) {
    if (!n) return nullptr;
    return &bank[deckPick(n, bankId, slot)];
}

// Fill the slots. out holds up to 3 lines, each ends at '|' or the end.
void fillLine(const char* in, const Guest* g, char* out, size_t cap) {
    size_t o = 0;
    for (const char* p = in; *p && o + 1 < cap; p++) {
        if (*p != '%') { out[o++] = *p; continue; }
        p++;
        char tmp[24]; tmp[0] = 0;
        switch (*p) {
            case 'N': snprintf(tmp, sizeof tmp, "%s", g ? g->title : "NOBODY"); break;
            case 'T': snprintf(tmp, sizeof tmp, "%s", g ? Plain::shortName(g->type) : "UNKNOWN"); break;
            case 'D': snprintf(tmp, sizeof tmp, "%d", g ? -(int)g->rssi : 0); break;
            case 'M': { uint32_t m = g ? (g->lastSeen - g->firstSeen) / 60000u : 0; if (!m) m = 1; snprintf(tmp, sizeof tmp, "%lu MINUTE%s", (unsigned long)m, m == 1 ? "" : "S"); break; }
            case 'P': { const int pl = g ? (g->stops ? g->stops : 1) : 1; snprintf(tmp, sizeof tmp, "%d PLACE%s", pl, pl == 1 ? "" : "S"); break; }
            case 'K': snprintf(tmp, sizeof tmp, "%d", s_facts.k); break;
            case 'C': snprintf(tmp, sizeof tmp, "%d", s_facts.c); break;
            case 'B': snprintf(tmp, sizeof tmp, "%d", s_facts.b); break;
            default: tmp[0] = *p; tmp[1] = 0; break;
        }
        for (const char* q = tmp; *q && o + 1 < cap; q++) out[o++] = *q;
    }
    out[o] = 0;
}


// ---- drawing primitives --------------------------------------------------------
int W = 320, H = 240;
// Bigger screens: Squachy grows with the height, the words go to the 12x16
// font, and the strip and the lower third grow with the words.
float   K  = 1.0f;   // H / 240
uint8_t TS = 1;      // text size: 1 on the 2.8in, 2 on the 3.5in and up
int STRIP_H = 26;    // the newsreel strip's height
int NAME_H = 20, ROLE_H = 13;   // the lower third's two tiers
int LOW_Y   = 61;    // the lower third's top, measured from the bottom
int ANCHOR_FEET = 65;
SHARED int SX(int v) { return v * W / 320; }
SHARED int SY(int v) { return v * H / 240; }
// ---- the tape --------------------------------------------------------------
// The look is a VHS recording of a broadcast: no snow, but scanlines, colour
// that slips off its edges, the wobble and the ragged bottom rows a tape has,
// the deck's own moments (PLAY, PAUSE, REW), and once in a while a glitch.
uint8_t* s_fb = nullptr; int s_fbW = 0, s_fbH = 0;
void (*s_pull)() = nullptr; void (*s_push)() = nullptr;
bool s_demo = false; uint32_t s_demoT0 = 0;
uint8_t  s_look = 5;
// Picture-only effects a segment asks the tape for, this frame: a part of the
// picture in grey (the infomercial's BEFORE), and the feed breaking into
// blocks (a field report losing its signal).
int      s_greyX0 = 0, s_greyX1 = 0, s_greyY0 = 0, s_greyY1 = 0;   // Y1 <= Y0: the whole height
uint32_t s_blocks = 0;
// RGB332 (RRRGGGBB) tables: a scanline's dimmer copy, a tracking line's
// lifted one, and the grey a dropped colour signal leaves.
// Not kept while the show is off: these, the text queue and the tape's row
// are about 9 KB, and a plain CYD needs that heap for its SD card
// (2026-12-18: the card would not mount until they moved). showMem()
// takes them when the show starts and uiSignalRelease() gives them back.
// The three tables are fixed, so they sit in flash (show_lut.h, made by the formulas
// that used to build them here): 768 bytes the CYD's heap gets back (2026-12-21).
#include "show_lut.h"
static const uint8_t* const s_dim  = SHOW_LUT_DIM;
static const uint8_t* const s_lift = SHOW_LUT_LIFT;
static const uint8_t* const s_grey = SHOW_LUT_GREY;
// The deck's moment this loop: a PAUSE or a REW at a cut.
struct Deck { uint8_t kind, idx; uint16_t at, len; } s_deck = { 0, 0, 0, 0 };   // kind 1 pause, 2 rew
// A glitch: which, and how far through it (0..1).
enum class Gl : uint8_t { NONE, TEAR, ROLL, DROP, BURST };
struct Glitch { Gl kind; float p; uint32_t seed; };

int monW(); int monH(); int rightL(); int rightC();
constexpr uint32_t LINE_MS = 3400, LINE_UP = 3000;
void sizeUp() {
    K = H / 240.0f; TS = H >= 320 ? 2 : 1;
    STRIP_H = 18 + 8 * TS;
    NAME_H = TS > 1 ? 28 : 20; ROLE_H = 8 * TS + 5;
    LOW_Y = STRIP_H + NAME_H + ROLE_H + 2;
    ANCHOR_FEET = LOW_Y + 4;
}

// Words are drawn after the tape, so the scanlines and the colour slip never
// touch them: a broadcast's graphics were laid over the picture, and the
// tape's faults are in the picture. While the frame is being drawn, txt()
// queues; the queue is drawn once the tape has had the pixels. The title
// face (Bangers) queues the same way.
struct TxtQ { int16_t x, y, cl, cr; uint16_t c, off; uint8_t size, digits, font; };
// Sized for the panel when the show starts (showMem): a bouncing number is 6 a letter
// and the 3.5" ran out at 160, so the big panels keep 250 entries and 3400 bytes; a
// 320x240 panel peaked at 60 entries / 664 bytes over every segment (emulator sweep,
// 2026-12-21), so it gets 96 / 1200 and the CYD keeps 4.7 KB. Past the cap the text
// draws at once instead of queueing, so a tight cap costs a scanline, not a word.
constexpr int TQ_N_BIG = 250, TQ_N_SMALL = 96;
int      s_tqCap = TQ_N_BIG;
TxtQ*    s_tq = nullptr;     // may sit in memory that takes only whole words (word_ram.h): tqGet and tqPut, never s_tq[i]
static_assert(sizeof(TxtQ) == 16, "tqGet and tqPut copy four words");
inline TxtQ tqGet(int i) {
    const volatile uint32_t* p = (const volatile uint32_t*)(s_tq + i);
    const uint32_t w[4] = { p[0], p[1], p[2], p[3] };
    TxtQ e; memcpy(&e, w, sizeof e); return e;
}
inline void tqPut(int i, const TxtQ& e) {
    uint32_t w[4]; memcpy(w, &e, sizeof w);
    volatile uint32_t* p = (volatile uint32_t*)(s_tq + i);
    for (int k = 0; k < 4; k++) p[k] = w[k];
}
uint8_t  s_tqN = 0;
constexpr size_t TQ_BUF_BIG = 3400, TQ_BUF_SMALL = 1200;
size_t   s_tqBufCap = TQ_BUF_BIG;
char*    s_tqBuf = nullptr;
uint16_t s_tqUsed = 0;
uint8_t  s_tqPeakN = 0;      // the queue's high-water marks since boot, printed as they rise:
uint16_t s_tqPeakUsed = 0;   // what the caps need to be on this board
bool     s_defer = false;
uint8_t s_face = 0;   // the heading face of the segment on now (show_fonts.h)
uint8_t sfPx(uint8_t face, int capPx);
// A heading size, in the segment's own face: LG, MD and SM at the cap
// heights the old title face had, so the layouts built round it still fit.
inline uint8_t bsCode(BS z) { return sfPx(s_face, z == BS::LG ? 21 : z == BS::MD ? 17 : 13); }
int sfW(const char* s, uint8_t code);
int sfCapOf(uint8_t code);
inline int bnH(BS z) { return sfCapOf(bsCode(z)) + 3; }
inline int bnW(const char* s, BS z) { return sfW(s, bsCode(z)); }
inline BS fontBS(uint8_t f) { return f == 1 ? BS::LG : f == 2 ? BS::MD : BS::SM; }
inline uint8_t bsFont(BS z) { return bsCode(z); }
// The biggest title size that fits in maxW.
BS bnFit(const char* s, int maxW, BS want) {
    if (want == BS::LG && bnW(s, BS::LG) <= maxW) return BS::LG;
    if (want != BS::SM && bnW(s, BS::MD) <= maxW) return BS::MD;
    return BS::SM;
}
inline void txtNow(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size) {
    t.setTextFont(1); t.setTextSize(size); t.setTextColor(c); t.setCursor(x, y); t.print(s);
}
// A string drawn only where its glyphs fall inside [cl, cr): the crawls.
// digits: numbers in yellow, the newsreel's habit.
void txtClipNow(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size, int cl, int cr, bool digits) {
    const int cw = 6 * size;
    for (const char* q = s; *q; q++, x += cw) {
        if (x < cl || x + cw > cr || *q == ' ') continue;
        char g[2] = { *q, 0 };
        txtNow(t, x, y, g, digits && *q >= '0' && *q <= '9' ? 0xFE60 : c, size);
    }
}
// A viewport that starts at the very corner reads as a resize to the
// frame's own sprite (main.cpp's ResizableSprite), so a clip never starts there.
void vpSet(TFT_eSPI& t, int x, int y, int w, int h) { if (x <= 0 && y <= 0) { w += x; h += y - 1; x = 0; y = 1; } t.setViewport(x, y, w, h, false); }
void bnNow(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, BS z, int cl, int cr) {
    const bool clip = cl > -30000 && s_fb;
    if (clip) { if (cr <= cl) return; vpSet(t, cl, y - 2, cr - cl, bnH(z) + 6); }
    Theme::drawBangersText(t, x, y, s, c, z);
    if (clip) t.resetViewport();
}
// ---- the show's own faces (show_fonts.h) -------------------------------------
// A queued word's font byte: 0 the 6x8, 1-3 Bangers, 16 and up a show face:
// 16 + face * 8 + size. Sizes are cap heights; sf() picks one for this panel.
enum FaceId : uint8_t { F_NEWS = ShowFonts::NEWS, F_SHOUT = ShowFonts::SHOUT, F_SCRIPT = ShowFonts::SCRIPT, F_BLOCK = ShowFonts::BLOCK,
                        F_ARCADE = ShowFonts::ARCADE, F_CREEP = ShowFonts::CREEP, F_ROUND = ShowFonts::ROUND };
inline bool isSf(uint8_t code) { return code >= 16; }
inline const ShowFonts::Size& sfSz(uint8_t code) { const ShowFonts::Face& f = ShowFonts::FACES[(code - 16) >> 3]; uint8_t i = (code - 16) & 7; if (i >= f.n) i = f.n - 1; return f.sizes[i]; }
// Without the shelf (art_shelf.h: a board whose updater is not this release's
// yet) the show's words are the plain 5x7, blown up to the size asked for.
#if defined(SHELF_CAN_MISS)
#if defined(ARDUINO_ARCH_ESP32)
inline const uint8_t* plainFace() { return UpdScreen::plainFace(); }
#else
inline const uint8_t* plainFace() { return font; }
#endif
inline int plainK(const ShowFonts::Size& z) { return z.cap < 14 ? 1 : z.cap / 7; }
SHARED const ShowFonts::G& plainG(const ShowFonts::Size& z, char c) {
    static ShowFonts::G g; const int k = plainK(z);
    g = { (uint8_t)(c == ' ' ? 0 : 5 * k), (uint8_t)(c == ' ' ? 0 : 7 * k), 0, (int8_t)((z.cap - 7 * k) / 2), (uint8_t)(6 * k), (uint16_t)(uint8_t)c };
    return g;
}
#endif
// A glyph, or the empty one past the end of a face's table (faces without lowercase stop at '_').
inline const ShowFonts::G& sfG(const ShowFonts::Size& z, char c) {
    static const ShowFonts::G none = { 0, 0, 0, 0, 0, 0 }; const int i = c - 32;
    if (i < 0 || i >= z.n) return none;
#if defined(SHELF_CAN_MISS)
    if (!Shelf::g_base) return plainG(z, c);
#endif
    return ((const ShowFonts::G*)(Shelf::g_base + z.g))[i];
}
// The glyph's pixels as runs (show_fonts.h): fn(row, x, len) for each lit run, split at the row ends.
template <class F> inline void sfRuns(const ShowFonts::Size& z, const ShowFonts::G& g, F fn) {
#if defined(SHELF_CAN_MISS)
    const uint8_t* shelf = Shelf::g_base;   // once: a refresh of the updater can take it away
    if (!shelf) {
        const uint8_t* f = plainFace() + (g.off & 127) * 5; const int k = plainK(z);
        for (int r = 0; r < g.h; r++) for (int x = 0; x < 5; x++) if (pgm_read_byte(f + x) >> (r / k) & 1) fn(r, x * k, k);
        return;
    }
#else
    const uint8_t* shelf = Shelf::g_base;
#endif
    const uint8_t* b = shelf + z.bits + g.off; const int total = g.w * g.h;
    int pos = 0, i = 0, r = 0, x = 0; bool on = false;
    while (pos < total) {
        const uint8_t v = (i & 1) ? (b[i >> 1] & 15) : (b[i >> 1] >> 4); i++;
        pos += v;
        for (int left = v; left > 0; ) {
            const int n = (g.w - x) < left ? (g.w - x) : left;
            if (on) fn(r, x, n);
            x += n; left -= n;
            if (x >= g.w) { x = 0; r++; }
        }
        if (v < 15) on = !on;
    }
}
SHARED int sfCap(uint8_t code) { return sfSz(code).cap; }
int sfCapOf(uint8_t code) { return sfCap(code); }
inline int sfLine(uint8_t code) { return sfSz(code).lineH; }
inline bool tiny() { return H < 180; }   // the 1.14in panels: one thing at a time
inline bool slim() { return W < 300 || W < H; }   // upright and square panels: the words need the whole width
uint8_t sfPx(uint8_t face, int capPx);
inline uint8_t talkSm() { return tiny() ? sfPx(F_NEWS, 11) : sfPx(F_ROUND, 10); }   // speech, where room is short
// The face at the cap height closest to `cap` (in 2.8in pixels, scaled for this panel), never bigger.
uint8_t sf(uint8_t face, int cap) {
    const ShowFonts::Face& f = ShowFonts::FACES[face]; const int want = (int)(cap * K + 0.5f);
    uint8_t best = 0; for (uint8_t i = 0; i < f.n; i++) if (f.sizes[i].cap <= want) best = i;
    return (uint8_t)(16 + face * 8 + best);
}
// The script face reads in Title Case: the show's words are all capitals.
inline char sfCh(uint8_t code, const char* s, const char* p) {
    char c = *p;
    if (((code - 16) >> 3) == ShowFonts::SCRIPT && c >= 'A' && c <= 'Z' && p > s && ((p[-1] >= 'A' && p[-1] <= 'Z') || (p[-1] >= 'a' && p[-1] <= 'z') || p[-1] == '\'')) c = (char)(c + 32);
    if ((c >= 'a' && c <= 'z') && !sfG(sfSz(code), c).adv) c = (char)(c - 32);
    return c;
}
int sfW(const char* s, uint8_t code) {
    const ShowFonts::Size& z = sfSz(code); int w = 0;
    for (const char* p = s; *p; p++) { const char c = sfCh(code, s, p); if (c >= 32 && c < 127) w += sfG(z, c).adv; }
    return w;
}
// A face at an exact cap height in pixels (the nearest one not bigger).
uint8_t sfPx(uint8_t face, int capPx) {
    const ShowFonts::Face& f = ShowFonts::FACES[face];
    uint8_t best = 0; for (uint8_t i = 0; i < f.n; i++) if (f.sizes[i].cap <= capPx) best = i;
    return (uint8_t)(16 + face * 8 + best);
}
int wrapPx(char* buf, uint8_t code, int maxW, const char** ln, int maxN);
int plainC(TFT_eSPI& t, uint8_t face, int cx, int y, const char* s, int maxW, int capPx, uint16_t c);
int textBlock(TFT_eSPI& t, uint8_t face, int cx, int y, const char* s, int maxW, int capPx, uint16_t c, int maxN = 3);
int bigC(TFT_eSPI& t, uint8_t face, int cx, int y, const char* s, int maxW, int capPx, uint16_t c, uint16_t o, uint16_t drop, int depth);
// The biggest size of `face`, up to `cap`, that fits s in maxW.
uint8_t sfFit(uint8_t face, const char* s, int maxW, int cap) {
    uint8_t code = sf(face, cap);
    while (((code - 16) & 7) > 0 && sfW(s, code) > maxW) code--;
    return code;
}
// fat: every run grown by that much on all four sides, which is what a copy at
// each step around it adds up to -- an outline, in one go.
void sfNow(TFT_eSPI& t, int x, int y, const char* s, uint16_t col, uint8_t code, int cl, int cr, int fat = 0) {
    const ShowFonts::Size& z = sfSz(code);
    RowPen pen(t);
    for (const char* p = s; *p; p++) {
        const char c = sfCh(code, s, p); if (c < 32 || c >= 127) continue;
        const ShowFonts::G& g = sfG(z, c);
        if (g.w && x + g.xo >= cl && x + g.xo + g.w <= cr) {
            const int gx = x + g.xo, gy = y + g.yo;
            int at = -1; bool in = false;
            if (fat) sfRuns(z, g, [&](int r, int rx, int n) {
                for (int d = -fat; d <= fat; d++) if (pen.row(gy + r + d)) pen.run(gx + rx - fat, n + 2 * fat, col);
            });
            else sfRuns(z, g, [&](int r, int rx, int n) {
                if (r != at) { at = r; in = pen.row(gy + r); }
                if (in) pen.run(gx + rx, n, col);
            });
        }
        x += g.adv;
    }
}
// A show face blown up k times, square pixels: for words bigger than any size we carry.
void sfBig(TFT_eSPI& t, int x, int y, const char* s, uint16_t col, uint8_t code, int k, int cl = -30000, int cr = 30000) {
    const ShowFonts::Size& z = sfSz(code);
    for (const char* p = s; *p; p++) {
        const char c = sfCh(code, s, p); if (c < 32 || c >= 127) continue;
        const ShowFonts::G& g = sfG(z, c);
        if (g.w) sfRuns(z, g, [&](int r, int rx, int n) {
            int a = x + (g.xo + rx) * k, b = x + (g.xo + rx + n) * k; if (a < cl) a = cl; if (b > cr) b = cr;
            if (b > a) t.fillRect(a, y + (g.yo + r) * k, b - a, k, col);
        });
        x += g.adv * k;
    }
}
// The biggest a word can be in a box: the size and blow-up that fill it most.
// Drawn at once, with a black outline and a drop: call it after the tape.
bool sfPick(uint8_t face, const char* s, int maxW, int maxH, uint8_t& bc, int& bk) {
    const ShowFonts::Face& f = ShowFonts::FACES[face];
    int bestA = 0; bc = 0; bk = 1;
    for (uint8_t i = 0; i < f.n; i++) for (int k = 1; k <= 8; k++) {
        const uint8_t code = (uint8_t)(16 + face * 8 + i);
        const int w = sfW(s, code) * k, h = sfCap(code) * k;
        if (w <= maxW && h <= maxH && w * h > bestA) { bestA = w * h; bc = code; bk = k; }
    }
    return bestA > 0;
}
int sfHuge(TFT_eSPI& t, uint8_t face, int cx, int y, const char* s, int maxW, int maxH, uint16_t col, uint16_t drop) {
    uint8_t bc; int bk; if (!sfPick(face, s, maxW, maxH, bc, bk)) return 0;
    const int w = sfW(s, bc) * bk, x = cx - w / 2, o = bk / 2 + 1;
    sfBig(t, x + o + 2, y + o + 2, s, drop, bc, bk);
    for (int dy = -o; dy <= o; dy += o) for (int dx = -o; dx <= o; dx += o) if (dx || dy) sfBig(t, x + dx, y + dy, s, C_BLACK, bc, bk);
    sfBig(t, x, y, s, col, bc, bk);
    return sfCap(bc) * bk;
}
void tq(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size, int cl, int cr, bool digits, uint8_t font = 0) {
    const size_t n = strlen(s) + 1;
    if (!s_defer || s_tqN >= s_tqCap || s_tqUsed + n > s_tqBufCap) {
#if defined(SQW_AD_LAB)
        if (s_defer) { static uint32_t warned = 0; if (millis() - warned > 1000) { warned = millis(); fprintf(stderr, "[tq] full at \"%s\"\n", s); } }
#endif
        if (isSf(font)) sfNow(t, x, y, s, c, font, cl, cr, size - 1);
        else if (font) bnNow(t, x, y, s, c, fontBS(font), cl, cr);
        else if (cl > -30000) txtClipNow(t, x, y, s, c, size, cl, cr, digits); else txtNow(t, x, y, s, c, size);
        return;
    }
    memcpy(s_tqBuf + s_tqUsed, s, n);
    tqPut(s_tqN++, { (int16_t)x, (int16_t)y, (int16_t)cl, (int16_t)cr, c, s_tqUsed, size, (uint8_t)digits, font });
    s_tqUsed = (uint16_t)(s_tqUsed + n);
    if (s_tqN > s_tqPeakN || s_tqUsed > s_tqPeakUsed) {
        if (s_tqN > s_tqPeakN) s_tqPeakN = s_tqN;
        if (s_tqUsed > s_tqPeakUsed) s_tqPeakUsed = s_tqUsed;
        Serial.printf("[show] text queue peak: %u of %d entries, %u of %u bytes\n", (unsigned)s_tqPeakN, s_tqCap, (unsigned)s_tqPeakUsed, (unsigned)s_tqBufCap);
    }
}
inline void txt(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size = 1) { tq(t, x, y, s, c, size, -32000, 32000, false); }
inline void txtClip(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size, int cl, int cr, bool digits) { tq(t, x, y, s, c, size, cl, cr, digits); }
inline void bng(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, BS z, int cl = -32000, int cr = 32000) { tq(t, x, y, s, c, 1, cl, cr, false, bsFont(z)); }
inline void bngC(TFT_eSPI& t, int cx, int y, const char* s, uint16_t c, BS z) {
    // A title steps down a size until it fits its own side of the panel; on a panel where it already fits, nothing changes.
    uint8_t k = bsCode(z); int mw = 2 * std::min(cx, W - cx) - 6; if (mw < 40) mw = 32000;
    while (((k - 16) & 7) > 0 && sfW(s, k) > mw) k--;
    tq(t, cx - sfW(s, k) / 2, y, s, c, 1, -32000, 32000, false, k);
}
// A title with a hard drop shadow: the infomercial's, the WordArt's.
inline void bngShadow(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint16_t sh, BS z, int d = 2) { bng(t, x + d, y + d, s, sh, z); bng(t, x, y, s, c, z); }
// The show faces, queued like any other word.
inline void ft(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t code) { tq(t, x, y, s, c, 1, -32000, 32000, false, code); }
inline void ftClip(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t code, int cl, int cr) { tq(t, x, y, s, c, 1, cl, cr, false, code); }
inline void ftC(TFT_eSPI& t, int cx, int y, const char* s, uint16_t c, uint8_t code) { ft(t, cx - sfW(s, code) / 2, y, s, c, code); }
// A label that reads on the 2.8in: the round face at 12 (16 on the 3.5in),
// shrinking only if it must to fit maxW; cy is the line's middle.
inline uint8_t lblCode(const char* s, int maxW, int cap = 12) { return sfFit(F_ROUND, s, maxW, cap); }
// (buf holds the cut copy when the label does not fit even at the smallest size)
inline const char* lblClip(char* buf, size_t n, const char* s, uint8_t k, int maxW) {
    if (maxW <= 0 || sfW(s, k) <= maxW) return s;
    snprintf(buf, n, "%s", s); size_t l = strlen(buf);
    while (l > 1 && sfW(buf, k) + sfW("..", k) > maxW) buf[--l] = 0;
    snprintf(buf + l, n - l, ".."); return buf;
}
inline void lbl(TFT_eSPI& t, int x, int cy, const char* s, uint16_t c, int maxW, int cap = 12) { const uint8_t k = lblCode(s, maxW, cap); ft(t, x, cy - sfCap(k) / 2, s, c, k); }
// lbl, but cut with dots when even the smallest size is wider than maxW (for rows that must not run into a neighbour)
inline void lblCut(TFT_eSPI& t, int x, int cy, const char* s, uint16_t c, int maxW, int cap = 12) { const uint8_t k = lblCode(s, maxW, cap); char b[48]; ft(t, x, cy - sfCap(k) / 2, lblClip(b, sizeof b, s, k, maxW), c, k); }
// The portrait and square panels (2.8in upright, 3.5in upright, 240x240): where the show's tags and labels have less room than they were drawn for.
inline bool narrowPanel() { return W < 300 || H > W; }
// lblC, but cut with dots when even the smallest size is wider than maxW (names on tags side by side)
inline void lblCutC(TFT_eSPI& t, int cx, int cy, const char* s, uint16_t c, int maxW, int cap = 12) { const uint8_t k = lblCode(s, maxW, cap); char b[48]; const char* o = lblClip(b, sizeof b, s, k, maxW); ft(t, cx - sfW(o, k) / 2, cy - sfCap(k) / 2, o, c, k); }
inline void lblC(TFT_eSPI& t, int cx, int cy, const char* s, uint16_t c, int maxW, int cap = 12) { const uint8_t k = lblCode(s, maxW, cap); ft(t, cx - sfW(s, k) / 2, cy - sfCap(k) / 2, s, c, k); }
inline void lblR(TFT_eSPI& t, int rx, int cy, const char* s, uint16_t c, int maxW, int cap = 12) { const uint8_t k = lblCode(s, maxW, cap); ft(t, rx - sfW(s, k), cy - sfCap(k) / 2, s, c, k); }
inline void ftR(TFT_eSPI& t, int rx, int y, const char* s, uint16_t c, uint8_t code) { ft(t, rx - sfW(s, code), y, s, c, code); }
// A hard drop shadow, d pixels down and right.
inline void ftShadow(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint16_t sh, uint8_t code, int d = 2) { ft(t, x + d, y + d, s, sh, code); ft(t, x, y, s, c, code); }
// An outline all round, then the face: signage, the cans, the WordArt.
// Room left in the text queue. A layered title that won't fit whole draws
// just its face: a face that went out first (the queue full) and then got its
// own outline queued over it is how a letter came out black.
inline int tqRoom() { return s_defer ? s_tqCap - s_tqN : 1000; }
void ftOutline(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint16_t o, uint8_t code, int d = 1) {
    if (tqRoom() < 2) { ft(t, x, y, s, c, code); return; }
    tq(t, x, y, s, o, (uint8_t)(1 + d), -32000, 32000, false, code);   // a show face's size byte: 1 and how fat
    ft(t, x, y, s, c, code);
}
// Outline, then a deep drop, then the face: the loudest a title gets.
void ftLoud(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint16_t o, uint16_t drop, uint8_t code, int depth = 3) {
    if (tqRoom() < depth + 2) { ft(t, x, y, s, c, code); return; }
    for (int k = depth; k >= 1; k--) ft(t, x + k, y + k, s, drop, code);
    ftOutline(t, x, y, s, c, o, code);
}
// The queue, drawn: `dy` follows the picture when the hold slips.
// A letter at a time (the bouncing words): one drop, a cross for the outline,
// the face -- 6 entries, not 13, so a whole line of them fits the queue.
void ftPop(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint16_t o, uint16_t drop, uint8_t code) {
    if (tqRoom() < 6) { ft(t, x, y, s, c, code); return; }
    ft(t, x + 2, y + 2, s, drop, code);
    ft(t, x - 1, y, s, o, code); ft(t, x + 1, y, s, o, code); ft(t, x, y - 1, s, o, code); ft(t, x, y + 1, s, o, code);
    ft(t, x, y, s, c, code);
}
void flushText(TFT_eSPI& t, int dy, int h) {
    for (uint8_t i = 0; i < s_tqN; i++) {
        const TxtQ e = tqGet(i);
        if (!e.size) continue;
        if (e.y >= h || e.y < -64) continue;   // off the screen: never rolled round to the top
        int y = e.y + dy; if (y >= h) y -= h;
        const char* str = s_tqBuf + e.off;
        if (isSf(e.font)) sfNow(t, e.x, y, str, e.c, e.font, e.cl, e.cr, e.size - 1);
        else if (e.font) bnNow(t, e.x, y, str, e.c, fontBS(e.font), e.cl, e.cr);
        else if (e.cl > -30000) txtClipNow(t, e.x, y, str, e.c, e.size, e.cl, e.cr, e.digits);
        else txtNow(t, e.x, y, str, e.c, e.size);
    }
    s_tqN = 0; s_tqUsed = 0;
}
inline int tw(TFT_eSPI& t, const char* s, uint8_t size = 1) { t.setTextFont(1); t.setTextSize(size); return t.textWidth(s); }
inline void txtC(TFT_eSPI& t, int cx, int y, const char* s, uint16_t c, uint8_t size = 1) { txt(t, cx - tw(t, s, size) / 2, y, s, c, size); }
inline void txtR(TFT_eSPI& t, int rx, int y, const char* s, uint16_t c, uint8_t size = 1) { txt(t, rx - tw(t, s, size), y, s, c, size); }
// Break `buf` into lines of at most maxC characters at the spaces (or at
// its own '|'s, when they already fit). Returns how many.
int wrapLines(char* buf, int maxC, const char** ln, int maxN) {
    bool fits = true; int run = 0;
    for (char* p = buf; ; p++) { if (!*p || *p == '|') { if (run > maxC) fits = false; run = 0; if (!*p) break; } else run++; }
    if (!fits) for (char* p = buf; *p; p++) if (*p == '|') *p = ' ';
    int n = 0; ln[n++] = buf;
    if (fits) { for (char* p = buf; *p && n < maxN; p++) if (*p == '|') { *p = 0; ln[n++] = p + 1; } return n; }
    char* start = buf;
    while ((int)strlen(start) > maxC && n < maxN) {
        char* cut = start + maxC; while (cut > start && *cut != ' ') cut--;
        if (cut == start) cut = start + maxC;
        *cut = 0; start = cut + 1; ln[n++] = start;
    }
    return n;
}

// The ribbed panels: diagonal bars drifting down-right.
void ribsIn(TFT_eSPI& t, int x0, int x1, int y0, int y1, const Pal& p, uint32_t now) {
    const int period = 28, half = 14;
    const int shift = (int)((now / 24) % period);
    RowPen pen(t);
    for (int y = y0; y < y1; y++) {
        if (!pen.row(y)) continue;
        pen.run(x0, x1 - x0, p.a);
        for (int x = -((y * 3 / 4 + shift) % period); x < x1; x += period) {
            const int a = x < x0 ? x0 : x, b = x + half > x1 ? x1 : x + half;
            if (b > a) pen.run(a, b - a, p.b);
        }
    }
}
void ribs(TFT_eSPI& t, int y0, int y1, const Pal& p, uint32_t now) { ribsIn(t, 0, W, y0, y1, p, now); }
// Light static over the picture: a few hundred specks.
void noise(TFT_eSPI& t, int n, int y0, int y1) {
    if (s_look >= 1) return;   // a tape, not a weak signal: no specks
    for (int i = 0; i < n; i++) {
        const uint32_t r = rnd();
        const int x = r % W, y = y0 + (r >> 9) % (y1 - y0);
        t.drawPixel(x, y, (r >> 20) & 1 ? C_WHITE : C_INK);
    }
}
// The picture tearing: bright glitch bars across a few rows.
void tear(TFT_eSPI& t) {
    for (int i = 0; i < 7; i++) {
        const uint32_t r = rnd();
        const int y = r % H, h = 1 + (r >> 8) % 3, x = (r >> 12) % W, w = 20 + (r >> 20) % 120;
        t.fillRect(x, y, w, h, (i & 1) ? C_CYAN : C_WHITE);
    }
}
// Full-screen snow for the STATIC beat: chunks of random grey per row.
void snow(TFT_eSPI& t) {
    for (int y = 0; y < H; y++) {
        int x = 0;
        while (x < W) {
            const uint32_t r = rnd();
            const int w = 2 + r % 11;
            const uint8_t v = 20 + (r >> 8) % 200;
            t.drawFastHLine(x, y, w, rgb(v, v, v + 10 > 255 ? 255 : v + 10));
            x += w;
        }
    }
}
// Ground the tape leaves alone on the 2.8in (the speech bubbles): see tape().
int16_t s_clean[6][4]; uint8_t s_cleanN = 0;
int16_t s_filmZ[4]; bool s_filmZOn = false;   // the full-colour film's place: kept off the tape on every screen size, or its key colour turns
void cleanZone(int x, int y, int w, int h) { if (s_cleanN < 6) { s_clean[s_cleanN][0] = (int16_t)x; s_clean[s_cleanN][1] = (int16_t)y; s_clean[s_cleanN][2] = (int16_t)(x + w); s_clean[s_cleanN][3] = (int16_t)(y + h); s_cleanN++; } }
// Anything painted over queued words hides them, as it would have if the
// words had been drawn straight away.
void coverText(int x, int y, int w, int h) {
    if (!s_defer) return;
    for (uint8_t i = 0; i < s_tqN; i++) {
        TxtQ e = tqGet(i);
        if (!e.size) continue;
        const char* str = s_tqBuf + e.off;
        int ex = e.x, ew, eh;
        if (isSf(e.font)) { ew = sfW(str, e.font); eh = sfCap(e.font) + 2; }
        else if (e.font) { ew = bnW(str, fontBS(e.font)); eh = bnH(fontBS(e.font)); }
        else { ew = 6 * e.size * (int)strlen(str); eh = 8 * e.size; }
        if (e.cl > -30000) { if (ex < e.cl) { ew -= e.cl - ex; ex = e.cl; } if (ex + ew > e.cr) ew = e.cr - ex; }
        if (ex < x + w && ex + ew > x && e.y < y + h && e.y + eh > y) { e.size = 0; tqPut(i, e); }
    }
}
void bar(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c) { if (w <= 0 || h <= 0) return; coverText(x, y, w, h); t.fillRect(x, y, w, h, c); }
// The deck's own words: big blocky white letters with a black edge, the way a
// VCR printed over whatever the tape was showing.
constexpr uint16_t C_VCR_BLUE = rgb(20, 24, 176);
void osdText(TFT_eSPI& t, int x, int y, const char* s, uint8_t size) {
    for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++)
        if (dx || dy) { t.setTextFont(1); t.setTextSize(size); t.setTextColor(C_BLACK); t.setCursor(x + dx, y + dy); t.print(s); }
    t.setTextColor(C_WHITE); t.setCursor(x, y); t.print(s);
}
// PLAY with its arrow, PAUSE with its bars, REW with its two arrows, STOP with its square.
void osdMark(TFT_eSPI& t, int x, int y, char kind, uint8_t size) {
    const int h = 7 * size, w = 6 * size;
    auto shape = [&](uint16_t c, int o) {
        switch (kind) {
            case 'P': t.fillTriangle(x + o, y + o, x + o, y + h + o, x + w + o, y + h / 2 + o, c); break;
            case 'I': t.fillRect(x + o, y + o, w / 3, h, c); t.fillRect(x + w - w / 3 + o, y + o, w / 3, h, c); break;
            case 'R': t.fillTriangle(x + w + o, y + o, x + w + o, y + h + o, x + w / 2 + o, y + h / 2 + o, c);
                      t.fillTriangle(x + w / 2 + o, y + o, x + w / 2 + o, y + h + o, x + o, y + h / 2 + o, c); break;
            case 'S': t.fillRect(x + o, y + o, h, h, c); break;
        }
    };
    shape(C_BLACK, 1); shape(C_WHITE, 0);
}
void osdLine(TFT_eSPI& t, char mark, const char* word) {
    const uint8_t sz = (uint8_t)(TS + 1);
    osdMark(t, 12, 28, mark, sz);
    osdText(t, 12 + 6 * sz + 6 * sz, 28, word, sz);
}
// The tape counter, bottom left, as the deck counts it.
void osdCounter(TFT_eSPI& t, uint32_t ms, int y) {
    char c[16]; const uint32_t s = ms / 1000;
    snprintf(c, sizeof c, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    osdText(t, 12, y, c, (uint8_t)(TS + 1));
}
void vcrBlue(TFT_eSPI& t, uint32_t now, char mark, const char* word) {
    t.fillRect(0, 0, W, H, C_VCR_BLUE);
    osdLine(t, mark, word);
    osdText(t, W - 12 - 6 * (TS + 1) * 2, 28, "SP", (uint8_t)(TS + 1));
    osdCounter(t, now, H - 12 - 8 * (TS + 1));
}


// ---- shapes ----------------------------------------------------------------------
// A starburst: the infomercial's AS SEEN ON, the local ad's ZERO DOWN.
void starburst(TFT_eSPI& t, int cx, int cy, int r, int n, uint16_t c, float rot) {
    coverText(cx - r, cy - r, 2 * r, 2 * r);
    for (int i = 0; i < 2 * n; i++) {
        const float a0 = rot + i * 3.14159265f / n, a1 = rot + (i + 1) * 3.14159265f / n;
        const float r0 = (i & 1) ? r * 0.72f : (float)r, r1 = ((i + 1) & 1) ? r * 0.72f : (float)r;
        t.fillTriangle(cx, cy, cx + (int)(cosf(a0) * r0), cy + (int)(sinf(a0) * r0), cx + (int)(cosf(a1) * r1), cy + (int)(sinf(a1) * r1), c);
    }
}
// Everything outside a five-point star, in one colour: the star wipe.
void starOutside(TFT_eSPI& t, int cx, int cy, float r, float rot, uint16_t c, int y0, int y1) {
    float px[10], py[10];
    for (int i = 0; i < 10; i++) { const float a = rot + i * 3.14159265f / 5, rr = (i & 1) ? r * 0.45f : r; px[i] = cx + cosf(a) * rr; py[i] = cy + sinf(a) * rr; }
    for (int y = y0; y < y1; y++) {
        float xs[10]; int n = 0; const float yc = y + 0.5f;
        for (int i = 0; i < 10; i++) {
            const int j = (i + 1) % 10;
            if ((py[i] <= yc && py[j] > yc) || (py[j] <= yc && py[i] > yc)) xs[n++] = px[i] + (yc - py[i]) * (px[j] - px[i]) / (py[j] - py[i]);
        }
        for (int a = 1; a < n; a++) { const float v = xs[a]; int b = a - 1; while (b >= 0 && xs[b] > v) { xs[b + 1] = xs[b]; b--; } xs[b + 1] = v; }
        int prev = 0;
        for (int k = 0; k + 1 < n; k += 2) { const int a = (int)xs[k], b = (int)xs[k + 1]; if (a > prev) t.drawFastHLine(prev, y, a - prev, c); if (b > prev) prev = b; }
        if (prev < W) t.drawFastHLine(prev, y, W - prev, c);
    }
}
// The signal heard: arcs either side of a thing, spreading out.
void sideArcs(TFT_eSPI& t, int cx, int cy, int r, uint16_t c) {
    for (int s = -9; s <= 9; s++) { const float a = s * 0.09f; const int dx = (int)(cosf(a) * r), dy = (int)(sinf(a) * r); t.drawPixel(cx + dx, cy + dy, c); t.drawPixel(cx - dx, cy + dy, c); }
}
void waves(TFT_eSPI& t, int cx, int cy, uint32_t now, uint16_t c, int base, int span) {
    for (int i = 0; i < 3; i++) sideArcs(t, cx, cy, base + (int)((now / 30 + i * span / 3) % span), c);
}
// A spinning globe of dots: the open's.
void dotGlobe(TFT_eSPI& t, int cx, int cy, int r, uint32_t now, uint16_t c, uint16_t c2) {
    const float a = now / 1800.0f;
    for (int lat = -75; lat <= 75; lat += 15) for (int lon = 0; lon < 360; lon += 15) {
        const float la = lat * 0.0174533f, lo = lon * 0.0174533f + a;
        const float x = cosf(la) * sinf(lo), z = cosf(la) * cosf(lo), y = sinf(la);
        if (z < 0) continue;
        const int px = cx + (int)(x * r), py = cy - (int)(y * r);
        if (z > 0.6f) t.fillRect(px, py, 2, 2, c); else t.drawPixel(px, py, c2);
    }
}
// A note: the jingle, seen.
void note(TFT_eSPI& t, int x, int y, uint16_t c) {
    const int s = TS;
    t.fillEllipse(x + 3 * s, y + 10 * s, 3 * s, 2 * s, c);
    t.fillRect(x + 5 * s, y, s + 1, 10 * s, c);
    t.fillRect(x + 5 * s, y, 4 * s, 2 * s, c);
}
// A background, from the home screen's own set, between rows y0 and y1.
void drawBg(TFT_eSPI& t, Settings::Background bg, const DetectionEngine& eng, uint32_t now, int y0, int y1) {
    switch (bg) {
        case Settings::Background::STARFIELD: Theme::drawStarfield(t, now, y0, y1); break;
        case Settings::Background::TOASTERS:  Theme::drawFlyingToasters(t, now, y0, y1); break;
        case Settings::Background::AQUARIUM:  Theme::drawAquarium(t, now, y0, y1); break;
        case Settings::Background::TERMINAL:  Theme::drawTerminalLog(t, now, y0, y1); break;
        case Settings::Background::FIREFLIES: Theme::drawFireflies(t, now, y0, y1); break;
        case Settings::Background::FIRE:      Theme::drawFire(t, now, y0, y1); break;
        case Settings::Background::SNOWFALL:  Theme::drawSnowfall(t, now, y0, y1); break;
        case Settings::Background::SPECTRUM:  Theme::drawGibson(t, now, y0, y1, eng); break;
        case Settings::Background::SYNTHWAVE: Theme::drawSynthwave(t, now, y0, y1); break;
        default:                              Theme::drawDigitalRain(t, now, y0, y1, true); break;
    }
}
// A picture inside a box, cut off at the box's edges, the way a broadcast
// frames a guest. Only where the frame is a whole buffer.
bool clipOn(TFT_eSPI& t, int x, int y, int w, int h) { if (!s_fb) return false; vpSet(t, x, y, w, h); return true; }
void clipOff(TFT_eSPI& t) { t.resetViewport(); }

// Kinds of guest: a word and a colour for the card's header and portrait.
struct Kind { const char* word; uint16_t c; Pal pal; };
Kind kindOf(DetectionType ty) {
    if (isTracker(ty)) return { "TRACKER",   C_PINK,   PAL_HOT };
    if (isCamera(ty))  return { "CAMERA",    C_ORANGE, PAL_RED };
    if (ty == DetectionType::DRONE) return { "DRONE", C_CYAN, PAL_CAM };
    if (isHacker(ty))  return { "HACKER",    C_GRN,    PAL_GRN };
    if (isListen(ty))  return { "LISTENING", C_PURPLE, PAL_PURP };
    if (ty == DetectionType::LORAWAN || ty == DetectionType::MINE) return { "RADIO", C_YEL, PAL_GOLD };
    return { "DEVICE", C_CYAN, PAL_CAM };
}

// ---- the graphics package ----------------------------------------------------------
// One look for everything: dark glass panels with a gloss line, a logo bug
// that turns over now and then, a clock, LIVE that pulses.
void logoBug(TFT_eSPI& t, int x, int y, uint32_t now) {
    const int w = 6 * TS * 3 + 12, h = 8 * TS + 6;
    bar(t, x, y, w, h, C_INK); bar(t, x, y + h - 2, w, 2, C_PINK);
    const uint32_t c = now % 6000;
    const float sx = c < 800 ? fabsf(cosf(c / 800.0f * 3.14159265f)) : 1.0f;
    const int cx = x + w / 2;
    if (sx > 0.7f) txtC(t, cx, y + 3, "HTP", C_PINK, TS);
    else { const int ew = (int)((w / 2 - 3) * sx); if (ew < 1) t.drawFastVLine(cx, y + 2, h - 5, C_PINK); else t.fillEllipse(cx, y + (h - 2) / 2, ew, (h - 6) / 2, C_PINK); }
}
int clockBug(TFT_eSPI& t, int rx, int y, uint32_t now) {
    char tm[12] = "11:04";
    if (Clock::trusted()) Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr);
    char ss[6]; snprintf(ss, sizeof ss, ":%02u", (unsigned)(Clock::trusted() ? Clock::nowEpoch() % 60 : (now / 1000) % 60));
    const int w = tw(t, tm, TS) + tw(t, ss, TS) + 10, h = 8 * TS + 6, x = rx - w;
    bar(t, x, y, w, h, C_INK);
    txt(t, x + 5, y + 3, tm, C_YEL, TS);
    txt(t, x + 5 + tw(t, tm, TS), y + 3, ss, C_MUTE, TS);
    return w;
}
void bug(TFT_eSPI& t, uint32_t now) {
    const int w = clockBug(t, W - 4, 4, now);
    logoBug(t, W - 4 - w - 4 - (6 * TS * 3 + 12), 4, now);
}
void live(TFT_eSPI& t, uint32_t now, const char* word, uint16_t c) {
    const int w = 6 * TS * (int)strlen(word) + 18, h = 8 * TS + 6;
    bar(t, 4, 4, w, h, c);
    if ((now / 500) & 1) t.fillCircle(11, 4 + h / 2, 3, C_WHITE);
    txt(t, 18, 7, word, C_WHITE, TS);
}
// A tag under LIVE: DEVELOPING, ON AIR.
void tagUnder(TFT_eSPI& t, const char* word, uint16_t bg, uint16_t fg) {
    const int h = 8 * TS + 6, y = 4 + h + 2, w = tw(t, word, TS) + 10;
    bar(t, 4, y, w, h - 2, bg); txt(t, 9, y + 2, word, fg, TS);
}
// The lower third. It wipes on from the left, the name types itself, the
// role grows out under it, and every few seconds the role flips over like a
// card to a second fact.
void lowerThird(TFT_eSPI& t, uint32_t segT, uint32_t t0, const char* name, const char* role, const char* fact, uint16_t c) {
    if (segT < t0) return;
    const uint32_t e = segT - t0;
    const int y = H - LOW_Y, w1 = W * 78 / 100, w2 = W * 64 / 100;
    const int x = (int)(-W + W * out3(prog(e, 0, 350)));
    bar(t, x, y, w1, NAME_H, C_INK);
    bar(t, x, y, w1, 1, C_LINE);
    bar(t, x, y, 5, NAME_H, c);
    const uint8_t nc = sfPx(F_NEWS, NAME_H - 6);
    const size_t len = strlen(name);
    size_t n = e < 250 ? 0 : (size_t)((e - 250) / 35); if (n > len) n = len;
    char nm[28]; snprintf(nm, sizeof nm, "%.*s", (int)n, name);
    if (n) ft(t, x + 12, y + (NAME_H - sfCap(nc)) / 2, nm, C_WHITE, nc);
    if (!role) return;
    const float k2 = out3(prog(e, 500, 850));
    const int ry = y + NAME_H, rw = (int)(w2 * k2);
    if (rw < 4) return;
    const char* line = role; float sq = 1.0f;
    if (fact && e > 1150) {
        const uint32_t ph = (e - 1000) % 6000;
        if (ph >= 3000) line = fact;
        const uint32_t since = ph % 3000, until = 3000 - since;
        if (since < 150) sq = since / 150.0f; else if (until < 150) sq = until / 150.0f;
    }
    const int sh = (int)(ROLE_H * sq);
    bar(t, x, ry, rw, ROLE_H, C_INK);
    bar(t, x, ry + (ROLE_H - sh) / 2, rw, sh, line == fact ? C_CYAN : c);
    if (sq > 0.7f && k2 > 0.9f) { const uint8_t rc = sfFit(F_ROUND, line, rw - 14, (int)((ROLE_H - 5) / K)); ft(t, x + 10, ry + (ROLE_H - sfCap(rc)) / 2, line, C_INK, rc); }
}
// The newsreel along the bottom: a section at a time, each with its label
// chip that flips over to the next; the count of what's in range now; and
// MODE, the way out.
struct Sect { const char* label; uint16_t c; };
const Sect SECTS[] = { { "TRACKERS", C_PINK }, { "CAMERAS", C_ORANGE }, { "DRONES", C_CYAN }, { "HACKERS", C_GRN },
                       { "LISTENING", C_PURPLE }, { "GADGETS", C_YEL }, { "WEATHER", C_CYAN }, { "HEADLINES", C_WHITE } };
uint8_t sectOf(DetectionType ty) {
    if (isTracker(ty)) return 0; if (isCamera(ty)) return 1; if (ty == DetectionType::DRONE) return 2;
    if (isHacker(ty)) return 3; if (isListen(ty)) return 4; return 5;
}
uint8_t  s_inRangeLast = 0;
uint32_t s_inRangeFlash = 0;
#if SQUACH_MESH
// ---- SQUAD MAIL -------------------------------------------------------------
// Messages are numbered as they arrive (MeshTalk::inboxTotal() is the newest).
// Told: it has been along the news bar. Aired: read out in VIEWER MAIL, once.
// Read: opened by the person, here or on the main screen. The card itself is
// ui_signal_mail.h.
constexpr uint16_t MAIL_MS = 8600;
uint32_t s_mailTold = 0, s_mailAired = 0, s_mailRead = 0, s_mailNoted = 0;
uint32_t s_mailOnAir = 0, s_mailSeg = 0;      // the one VIEWER MAIL is reading, and the segment it is reading it in
uint32_t s_mailShown = 0, s_mailDrawn = 0;    // how long the bar has had this one up, while it was on screen
int16_t  s_mbX = 0, s_mbY = 0, s_mbW = 0, s_mbH = 0;   // the bar, to tap
int16_t  s_letX = 0, s_letY = 0, s_letW = 0, s_letH = 0;   // the letter in VIEWER MAIL
bool     s_mailPage = false, s_mailDirect = false, s_mailSent = false;
bool     s_typeWant = false, s_inviteWant = false, s_mailInsert = false;
uint8_t  s_mailAt = 0;
uint32_t s_mailSaidAt = 0;
const char* s_mailSay = "";
bool inviteAsked() {
#if !defined(ESP32)
    static const bool sim = getenv("SQUACHSIM_INVITE") != nullptr; if (sim) return true;
#endif
    return MeshTalk::inviteState() == MeshTalk::InviteState::ASKED;
}
void mailSync() {
    const uint32_t tot = MeshTalk::inboxTotal(), gone = tot - MeshTalk::inboxCount();
    if (!MeshTalk::inboxCount() || !MeshTalk::inbox().unread) s_mailRead = tot;
    if (s_mailRead < gone) s_mailRead = gone;
    if (s_mailTold < s_mailRead) { s_mailTold = s_mailRead; s_mailShown = 0; }
    if (s_mailAired < s_mailRead) s_mailAired = s_mailRead;      // opened already: no need to read it out
    if (tot > 3 && s_mailAired < tot - 3) s_mailAired = tot - 3;  // back from a long way off: the last three
}
uint32_t mailUnopened() { return MeshTalk::inboxTotal() - s_mailRead; }
bool     mailToAir()    { return MeshTalk::inboxTotal() > s_mailAired; }
// Is there something for the bar? Fills in its label, words and color.
bool mailBar(uint32_t now, const char*& label, char* text, size_t cap, uint16_t& col) {
    mailSync();
    const bool inv = inviteAsked();
    const uint32_t tot = MeshTalk::inboxTotal();
    if (!inv && s_mailTold >= tot) { s_mailShown = 0; return false; }
    // Its own clock: it only runs while the bar is on screen, so nothing
    // goes by behind an ad.
    const uint32_t dt = now - s_mailDrawn; s_mailDrawn = now;
    if (dt < 400) s_mailShown += dt;
    if (inv) {
        const char* who = MeshTalk::invitePeerName();
        snprintf(text, cap, "# %s WANTS YOU IN THE SQUAD  # " SHOW_K_MAIL "  ", who && who[0] ? who : "SOMEONE");
        label = "INVITE"; col = C_YEL;
    } else {
        const MeshTalk::Message& m = MeshTalk::inboxAt((uint8_t)(tot - (s_mailTold + 1)));
        snprintf(text, cap, "# %s: %s  # " SHOW_K_MAIL "  ", m.from, MeshTalk::lineText(m));
        label = "SQUAD MAIL"; col = C_PINK;
    }
    for (char* q = text; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
    if (s_mailShown < 1400 && ((s_mailShown / 200) & 1)) col = C_WHITE;   // it flashes in
    return true;
}
#endif
void strip(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, const char* alertLabel = nullptr, const char* alertText = nullptr, uint16_t alertC = C_RED) {
    const int y = H - STRIP_H, h = STRIP_H;
    bar(t, 0, y, W, h, s_swDress ? 0 : C_INK);
    bar(t, 0, y, W, 2, s_swDress ? rgb(60, 60, 60) : C_YEL);
    // A message from the squad, or an invite, has the bar until it has gone by;
    // a serious catch (the red labels) goes first.
    bool mail = false; uint32_t mailN = 0;
#if SQUACH_MESH
    char mailTx[MeshMsg::TEXT_MAX + 64];
    s_mbW = 0;
    if (!(alertLabel && alertC == C_RED)) {
        const char* ml = nullptr; uint16_t mc = 0;
        if (mailBar(now, ml, mailTx, sizeof mailTx, mc)) { alertLabel = ml; alertText = mailTx; alertC = mc; mail = true; }
    }
    mailSync(); mailN = mailUnopened();
#endif
    // Which sections have anything to say. WEATHER always does; HEADLINES
    // when NEWS FEED brought some (news_feed.h).
    uint8_t have[8]; uint8_t nh = 0;
    {
        bool any[7] = { false, false, false, false, false, false, false };
        for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d) any[sectOf(d->type)] = true; }
        for (uint8_t s = 0; s < 6; s++) if (any[s]) have[nh++] = s;
        have[nh++] = 6;
        if (newsN()) have[nh++] = 7;
    }
    // Each section of the crawl stays until its whole line has gone by
    // once, at a pace you can read: about five letters a second.
    static uint8_t secI = 0; static uint32_t secAt = 0;
    if (!secAt) secAt = now ? now : 1;
    const uint8_t cur = have[secI % nh];
#if SQUACH_MESH
    const uint32_t into = mail ? s_mailShown : alertLabel ? now : now - secAt;
#else
    const uint32_t into = alertLabel ? now : now - secAt;
#endif
    static char reel[220]; static uint8_t reelSect = 255; static uint32_t reelAt = 0;
    if (alertLabel) snprintf(reel, sizeof reel, "%s", alertText ? alertText : "");
    else if (cur != reelSect || now - reelAt > 2000) {
        const bool entering = cur != reelSect;
        reelSect = cur; reelAt = now;
        size_t o = 0; reel[0] = 0;
        if (cur == 7) {
            // Three real headlines at a time, taking turns, each with who said it.
            static uint8_t headI = 0; static bool headOnce = false;
            const uint8_t hn = newsN();
            if (entering && hn) { if (headOnce) headI = (uint8_t)((headI + 3) % hn); headOnce = true; }
            for (uint8_t k = 0; k < 3 && k < hn && o < sizeof reel - 20; k++) {
                const NewsFeed::Item* it = NewsFeed::at((uint8_t)((headI + k) % hn));
                if (it) o += snprintf(reel + o, sizeof reel - o, "# %s  VIA %s  ", it->text, NewsFeed::sourceLong(*it));
            }
        } else if (cur == 6) {
            o += snprintf(reel, sizeof reel, "# CH %d CROWDED  # BLUETOOTH %s  # %d ON THE LOG  ", s_facts.c, s_facts.b > 24 ? "HEAVY" : s_facts.b > 8 ? "STEADY" : "LIGHT", s_facts.k);
        } else {
            // In a crowded room the log is thirty of the same thing: the crawl
            // says "14 AIRTAGS", once, and keeps its words for anything
            // following you.
            struct Grp { char label[16]; uint16_t n; uint32_t ago; };
            Grp grp[8]; uint8_t ng = 0;
            for (uint8_t i = 0; i < eng.logCount() && o < sizeof reel - 40; i++) {
                const Detection* d = eng.logAt(i);
                if (!d || sectOf(d->type) != cur) continue;
                char nm[22]; const char* pn = Privacy::name(d->name, nm, sizeof nm);
                const char* tl = DetectionInfo::titleFor(d->type, d->vendor, pn);
                char label[16]; snprintf(label, sizeof label, "%s", tl && tl[0] ? tl : Plain::shortName(*d));
                for (char* q = label; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
                const uint32_t ago = (now - d->lastSeen) / 60000u;
                if (d->stops >= 2) { o += snprintf(reel + o, sizeof reel - o, "# %s FOLLOWING %lu MIN  ", label, (unsigned long)((d->lastSeen - d->firstSeen) / 60000u)); continue; }
                uint8_t g = 0; while (g < ng && strcmp(grp[g].label, label)) g++;
                if (g == ng) { if (ng == 8) continue; snprintf(grp[ng].label, sizeof grp[ng].label, "%s", label); grp[ng].n = 0; grp[ng].ago = ago; ng++; }
                grp[g].n++; if (ago < grp[g].ago) grp[g].ago = ago;
            }
            for (uint8_t g = 0; g < ng && o < sizeof reel - 40; g++) {
                if (grp[g].n > 1)          o += snprintf(reel + o, sizeof reel - o, "# %u %sS AROUND  ", (unsigned)grp[g].n, grp[g].label);
                else if (grp[g].ago == 0)  o += snprintf(reel + o, sizeof reel - o, "# %s NOW  ", grp[g].label);
                else                       o += snprintf(reel + o, sizeof reel - o, "# %s %lu MIN AGO  ", grp[g].label, (unsigned long)grp[g].ago);
            }
        }
        if (s_heldBreaks && o < sizeof reel - 48) o += snprintf(reel + o, sizeof reel - o, "# +%u MORE CATCHES. WE CAN'T COVER THEM ALL.  ", (unsigned)s_heldBreaks);
        if ((s_loop & 3) == 1 && o < sizeof reel - 40) snprintf(reel + o, sizeof reel - o, "# " SHOW_K_LEAVE "  ");
        else if ((s_loop & 3) == 3 && o < sizeof reel - 40) snprintf(reel + o, sizeof reel - o, "# " SHOW_K_REMOTE " FOR THE REMOTE  ");
    }
    // The label chip, and its flip: a line rolling down through it.
    const char* lab = alertLabel ? alertLabel : SECTS[cur].label;
    const uint16_t lc = alertLabel ? alertC : SECTS[cur].c;
    const int badge = mailN && W >= 200 ? 6 * TS + 7 : 0;   // the TV key's count of unopened mail
    const int modeW = 40 + 10 * TS, tvW = tw(t, "TV", TS) + 12 + badge, knowW = tw(t, "YAH, I KNOW", TS) + 16;
    const int lw0 = tw(t, lab, TS) + 10, ty = y + (h - 8 * TS) / 2;
    // A narrow panel: the button takes the count's place, and the label's too if it must.
    const bool tight = s_knowOn && W - modeW - tvW - knowW < lw0 + 18 + tw(t, "IN RANGE 88", TS);
    // Mail on a narrow bar: the count goes first, then the label (a pink
    // tab is left), so there is always room to read who and what.
    char cnt[16]; snprintf(cnt, sizeof cnt, "IN RANGE %d", s_facts.inRange);
    const int cw0 = tw(t, cnt, TS) + 10, need = 14 * 6 * TS;
    const bool noCount = mail && W - modeW - tvW - lw0 - cw0 < need, tab = mail && W - modeW - tvW - lw0 < need;
    const int lw = tight && W - modeW - tvW - 8 - lw0 < knowW - 12 ? 0 : tab ? 3 * TS + 1 : lw0;
    const bool flipping = !alertLabel && into < 240;
    bar(t, 0, y + 2, lw, h - 2, flipping ? C_INK : lc);
    if (flipping) bar(t, 0, y + 2 + (int)(into * (h - 4) / 240), lw, 2, lc);
    else if (lw && !tab) txt(t, 5, ty, lab, C_INK, TS);
    // The count, and MODE.
    if (s_facts.inRange > s_inRangeLast) s_inRangeFlash = now + 600;
    s_inRangeLast = s_facts.inRange;
    const int cw = tight || noCount ? 0 : cw0, cx = W - modeW - tvW - cw;
    s_tvX = (int16_t)(W - modeW - tvW); s_tvY = (int16_t)y; s_tvW = (int16_t)tvW; s_tvH = (int16_t)h;
    bar(t, s_tvX, y + 2, tvW, h - 2, C_PANEL); bar(t, s_tvX, y + 2, 2, h - 2, C_PINK);
    if (mailN) {
        char nb[4]; snprintf(nb, sizeof nb, "%u", (unsigned)(mailN > 9 ? 9 : mailN));
        if (badge) {
            txtC(t, s_tvX + (tvW - badge) / 2 + 2, ty, "TV", C_PINK, TS);
            t.fillRoundRect(W - modeW - badge - 2, ty - 2, 6 * TS + 5, 8 * TS + 3, 3, C_PINK); txtC(t, W - modeW - badge - 2 + (6 * TS + 5) / 2 + 1, ty, nb, C_INK, TS);
        } else {   // no room beside it: the key itself lights, and takes turns
            bar(t, s_tvX, y + 2, tvW, h - 2, C_PINK);
            txtC(t, s_tvX + tvW / 2 + 1, ty, (now / 900) & 1 ? nb : "TV", C_INK, TS);
        }
    } else txtC(t, s_tvX + tvW / 2 + 1, ty, "TV", C_PINK, TS);
    const bool fl = now < s_inRangeFlash && ((now / 120) & 1);
    s_rgX = (int16_t)cx; s_rgY = (int16_t)y; s_rgW = (int16_t)cw; s_rgH = (int16_t)h;
    if (cw) {
        bar(t, cx, y + 2, cw, h - 2, fl ? C_WHITE : C_PANEL);
        bar(t, cx, y + 2, 2, h - 2, C_GRN);
        txt(t, cx + 6, ty, cnt, fl ? C_INK : C_GRN, TS);
    }
    // YAH, I KNOW: on the cut-in's last card, the button sits where the crawl runs.
    const bool know = s_knowOn; s_knowOn = false; s_knowW = 0;
    if (know) {
        const int l0 = lw + 4, room = cx - 4;
        const int bw = std::min(knowW, room - l0);
        const bool lit = (now / 450) & 1;
        s_knowX = (int16_t)l0; s_knowY = (int16_t)y; s_knowW = (int16_t)bw; s_knowH = (int16_t)h;
        bar(t, l0, y + 3, bw, h - 4, lit ? C_YEL : C_ORANGE);
        txtC(t, l0 + bw / 2, ty, "YAH, I KNOW", C_INK, TS);
        if (room - l0 - bw > tw(t, "SNOOZE 1 HR", TS) + 8) txt(t, l0 + bw + 6, ty, "SNOOZE 1 HR", C_MUTE, TS);
    }
    // The crawl between them, the '#' drawn as a little diamond.
    if (!flipping && !know) {
        const int l0 = lw + 4, room = cx - 4, cwid = 6 * TS;
        const int len = tw(t, reel, TS) + 30;
        const int span = room - l0;
        const uint32_t pps = (uint32_t)(32 * K + 0.5f);           // pixels a second
        const uint32_t moved = (uint32_t)((uint64_t)into * pps / 1000u);
        int x = room - (int)(moved % (uint32_t)(len + span));
        if (!alertLabel && moved >= (uint32_t)(len + span)) { secI++; secAt = now ? now : 1; }
#if SQUACH_MESH
        if (mail) {
            const int up = Theater::game() ? 0 : 8 * TS;   // a little above the bar counts too, where nothing else is tapped
            s_mbX = 0; s_mbY = (int16_t)(y - up); s_mbW = (int16_t)cx; s_mbH = (int16_t)(h + up);
            // Twice past, or once if that is a good while already.
            if (!inviteAsked() && moved >= (uint32_t)(len + span) * (((len + span) * 1000u / pps) > 11000u ? 1u : 2u)) { s_mailTold++; s_mailShown = 0; }
        }
#endif
        static char words[220];
        int xs = x;
        for (const char* p = reel; *p; p++, xs += cwid) {
            if (xs >= room) break;
            if (*p == '#' && xs >= l0) { const int m = y + h / 2, d = 5 * TS; t.fillTriangle(xs + cwid / 2, m - d, xs + cwid, m, xs + cwid / 2, m + d, C_YEL); t.fillTriangle(xs + cwid / 2, m - d, xs, m, xs + cwid / 2, m + d, C_YEL); }
        }
        size_t k = 0; for (const char* p = reel; *p && k < sizeof words - 1; p++) words[k++] = *p == '#' ? ' ' : *p; words[k] = 0;
        txtClip(t, x, ty, words, s_swDress ? rgb(170, 170, 170) : C_WHITE, TS, l0, room, true);
    }
    s_modeX = W - modeW; s_modeY = y; s_modeW = modeW; s_modeH = h;
    bar(t, s_modeX, y + 2, modeW, h - 2, C_PANEL);
    bar(t, s_modeX, y + 2, 2, h - 2, C_YEL);
    txtC(t, s_modeX + modeW / 2, ty, "MODE", C_CYAN, TS);
}
// The branded wipe between segments: pink and cyan bars sweep across, the
// logo lands in the middle, and they sweep off onto the next shot. k: 0..0.5
// on, 0.5..1 off. Drawn last, over everything.
void wipe(TFT_eSPI& t, float k) {
    const int band = (H + 11) / 12;
    const float slope = 0.4f;
    const int span = W + (int)(H * slope) + 4;
    const int edge = (int)(ease(k < 0.5f ? k * 2 : (k - 0.5f) * 2) * span);
    for (int y = 0; y < H; y++) {
        const uint16_t c = ((y / band) & 1) ? C_CYAN : C_PINK;
        const int e = edge - (int)(y * slope);
        if (k < 0.5f) { const int xr = e > W ? W : e; if (xr > 0) t.drawFastHLine(0, y, xr, c); }
        else { const int xl = e < 0 ? 0 : e; if (xl < W) t.drawFastHLine(xl, y, W - xl, c); }
    }
    if (fabsf(k - 0.5f) < 0.22f) {
        // HTP, huge: chunky block letters most of the screen tall, a deep drop
        // and a black outline, punched in a little as the wipe peaks.
        static const uint8_t L[3][7] = {   // six wide, strokes two cells thick
            { 0x33, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33 },   // H
            { 0x3F, 0x3F, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C },   // T
            { 0x3E, 0x33, 0x33, 0x3E, 0x30, 0x30, 0x30 },   // P
        };
        const float punch = 1.0f + 0.08f * (1.0f - fabsf(k - 0.5f) / 0.22f);
        int c = (int)(H * 46 / 100 / 7 * punch); if (c * 20 > W * 88 / 100) c = W * 88 / 100 / 20; if (c < 3) c = 3;
        const int tw = 20 * c, th = 7 * c, x0 = W / 2 - tw / 2, y0 = H / 2 - th / 2, pad = c;
        t.fillRect(x0 - pad, y0 - pad, tw + 2 * pad, th + 2 * pad, C_INK);
        t.drawRect(x0 - pad, y0 - pad, tw + 2 * pad, th + 2 * pad, C_PINK);
        t.drawRect(x0 - pad + 2, y0 - pad + 2, tw + 2 * pad - 4, th + 2 * pad - 4, C_CYAN);
        const int o = c / 3 + 1, d = c / 2 + 1;
        for (int pass = 0; pass < 3; pass++)
            for (int ch = 0; ch < 3; ch++) for (int r = 0; r < 7; r++) for (int col = 0; col < 6; col++) {
                if (!((L[ch][r] >> (5 - col)) & 1)) continue;
                const int x = x0 + (ch * 7 + col) * c, y = y0 + r * c;
                if (pass == 0) t.fillRect(x + d, y + d, c, c, rgb(110, 0, 70));                 // the drop
                else if (pass == 1) t.fillRect(x - o, y - o, c + 2 * o, c + 2 * o, C_BLACK);   // the outline
                else { t.fillRect(x, y, c, c, C_PINK); if (r == 0 || !((L[ch][r - 1] >> (5 - col)) & 1)) t.fillRect(x, y, c, c / 4 + 1, rgb(255, 170, 220)); }
            }
    }
}

// ---- the set ----------------------------------------------------------------------
// The desk: in front of the anchor, its top at his chest.
void desk(TFT_eSPI& t, int top) {
    const int l = rightL() - 6, b = H - LOW_Y, topH = 6 + 4 * TS;
    const uint16_t TOP = rgb(92, 84, 160), TOP2 = rgb(70, 64, 130), FRONT = rgb(34, 30, 78), SEAM = rgb(52, 46, 108);
    t.fillTriangle(l, top + 4, W, top - 2, W, top + 4, TOP);
    t.fillRect(l, top + 4, W - l, topH, TOP2);
    t.drawLine(l, top + 4, W, top - 2, C_CYAN);
    t.drawFastHLine(l, top + 4 + topH - 1, W - l, C_CYAN);
    const int fy = top + 4 + topH;
    t.fillRect(l, fy, W - l, b - fy, FRONT);
    for (int x = l + 22 * TS; x < W; x += 30 * TS) t.drawFastVLine(x, fy + 2, b - fy - 2, SEAM);
    const int ty = fy + (b - fy) / 2;
    t.drawFastHLine(l, ty - 1, W - l, C_PINK);
    t.drawFastHLine(l, ty + 1, W - l, C_PINK);
    const char* name = "HTP NEWS";
    const int nw = tw(t, name, TS) + 12, nx = (l + W) / 2 - nw / 2, nh = 8 * TS + 6;
    bar(t, nx, ty - nh / 2, nw, nh, C_INK);
    t.drawRect(nx, ty - nh / 2, nw, nh, C_PINK);
    txt(t, nx + 6, ty - nh / 2 + 3, name, C_PINK, TS);
}
// Who is talking: where his feet are and how big he is drawn. Squachy's
// head is about 44 px tall at scale 1 and sits 72 px above his feet.
struct Spk { int cx, baseY; float sc; };
// Everyone drawn on screen this frame, so a speech bubble can keep off the
// faces of the people who are not talking.
struct CastBox { int16_t cx, x, y, w, h; };
CastBox s_castB[8]; uint8_t s_castN = 0;
inline void castAdd(int cx, int baseY, float sc) {
    if (s_castN >= 8) return;
    const int w = (int)(48 * sc * K), h = (int)(78 * sc * K);
    s_castB[s_castN++] = { (int16_t)cx, (int16_t)(cx - w / 2), (int16_t)(baseY - h), (int16_t)w, (int16_t)h };
}
inline int headTopY(const Spk& k)  { return k.baseY - (int)(72 * k.sc * K); }
inline int headMidY(const Spk& k)  { return k.baseY - (int)(50 * k.sc * K); }
inline int headR(const Spk& k)     { const int r = (int)(21 * k.sc * K); return r < 4 ? 4 : r; }
// A speech bubble for `k`, over his head when there is room, else beside him.
int s_bubbleMaxR = 0;   // when set, a bubble stays left of this x
int s_bubbleTop = 22;   // a bubble's top stays at or below this y (a title above)
uint8_t s_bubblePx = 0;   // the words' size, set by a scene with less room
void bubble(TFT_eSPI& t, const char* lines, const Spk& k, int avoidX) {
    char buf[80]; snprintf(buf, sizeof buf, "%s", lines);
    const char* ln[6]; int n = 0; ln[n++] = buf;
    for (char* p = buf; *p && n < 3; p++) if (*p == '|') { *p = 0; ln[n++] = p + 1; }
    // Boxed in beside a chart: the words wrap to the room there is.
    if (s_bubbleMaxR) {
        const uint8_t c0 = tiny() ? talkSm() : sfPx(F_ROUND, TS > 1 ? 14 : 12); const int room = s_bubbleMaxR - 16;
        int wide = 0; for (int i = 0; i < n; i++) { const int ww = sfW(ln[i], c0); if (ww > wide) wide = ww; }
        if (wide > room) { for (int i = 1; i < n; i++) ((char*)ln[i])[-1] = ' '; n = wrapPx(buf, c0, room, ln, 6); }
    }
    const int ax = k.cx, top = headTopY(k), mid = headMidY(k), r = headR(k);
    int x = 0, y = 0, w = 0, h = 0, LH = 0;
    // Speech is in the round face: wider and friendlier than the terminal's,
    // and a size up wherever the bigger bubble fits.
    auto codeFor = [&](uint8_t ts) { return tiny() ? talkSm() : s_bubblePx ? sfPx(F_ROUND, s_bubblePx) : sfPx(F_ROUND, TS > 1 ? (ts > TS ? 17 : 14) : (ts > 1 ? 14 : 12)); };
    auto place = [&](uint8_t ts) {
        const uint8_t code = codeFor(ts);
        LH = sfCap(code) + (tiny() ? 3 : ts > 1 ? 5 : 4);
        w = 0; for (int i = 0; i < n; i++) { const int ww = sfW(ln[i], code); if (ww > w) w = ww; }
        w += ts > 1 ? 14 : 12; h = n * LH + (ts > 1 ? 8 : 7);
        x = ax - w / 2; y = top - h - 9;
        if (avoidX && x < avoidX + 2) x = avoidX + 2;
        if (x + w > W - 2) x = W - 2 - w;
        if (x < 2) x = 2;
        bool over = y >= s_bubbleTop && !(avoidX && ax < avoidX);
        if (!over) {
            y = mid - h / 2; if (y < s_bubbleTop) y = s_bubbleTop; if (y + h > H - LOW_Y - 2) y = H - LOW_Y - 2 - h;
            x = ax + r + 10;
            if (avoidX && x < avoidX + 2) x = avoidX + 2;
            if (x + w > W - 2) x = s_bubblePx && W - 2 - w >= ax + r / 2 ? W - 2 - w : ax - r - 10 - w;
            if (x < 2) x = 2;
        }
        if (s_bubbleMaxR && x + w > s_bubbleMaxR) {
            // No room beside him: sit it above his head, inside the space we have.
            x = s_bubbleMaxR - w; if (x < 2) x = 2;
            y = top - h - 9; if (y < s_bubbleTop) y = s_bubbleTop;
            if (tiny() && y + h > H - LOW_Y - 2) y = H - LOW_Y - 2 - h;
        }
    };
    // On the 2.8in the words were too small to read from across a desk: they
    // go up a size wherever the bigger bubble still fits on screen and clear
    // of his face, and are drawn heavier where it does not.
    uint8_t ts = TS;
    if (!s_bubbleMaxR) {
        place(TS + 1);
        const bool onScreen = x >= 2 && x + w <= W - 2 && y >= s_bubbleTop && y + h <= H - LOW_Y - 2;
        const bool clearOfFace = x + w <= ax - r || x >= ax + r || y + h <= top || y >= mid + r;
        const bool clearOfWall = !avoidX || x >= avoidX + 2;
        const bool inRoom = !s_bubbleMaxR || x + w <= s_bubbleMaxR;
        if (onScreen && clearOfFace && clearOfWall && inRoom) ts = TS + 1;
    }
    place(ts);
    // Never over someone else's face: try the other sides, then the corners.
    auto hitsOther = [&](int bx, int by) {
        for (uint8_t i = 0; i < s_castN; i++) {
            const CastBox& c = s_castB[i];
            if (abs(c.cx - ax) < 6) continue;
            const int fh = c.h * 55 / 100;
            if (bx < c.x + c.w && bx + w > c.x && by < c.y + fh && by + h > c.y) return true;
        }
        return false;
    };
    if (hitsOther(x, y)) {
        const int cand[6][2] = { { ax - w / 2, top - h - 9 }, { ax + r + 10, mid - h / 2 }, { ax - r - 10 - w, mid - h / 2 },
                                 { ax - w / 2, s_bubbleTop }, { 2, s_bubbleTop }, { W - 2 - w, s_bubbleTop } };
        for (const auto& c : cand) {
            int cx = c[0], cy = c[1];
            if (cx < 2) cx = 2; if (cx + w > W - 2) cx = W - 2 - w;
            if (cy < s_bubbleTop) cy = s_bubbleTop; if (cy + h > H - LOW_Y - 2) cy = H - LOW_Y - 2 - h;
            const bool clearOfFace = cx + w <= ax - r || cx >= ax + r || cy + h <= top || cy >= mid + r;
            if (clearOfFace && !hitsOther(cx, cy)) { x = cx; y = cy; break; }
        }
    }
    coverText(x, y, w, h);
    cleanZone(x, y, w, h);
    t.fillRoundRect(x, y, w, h, 3, C_WHITE);
    t.drawRoundRect(x, y, w, h, 3, C_INK);
    int bx = ax < x ? x : ax > x + w ? x + w : ax;
    int by = mid < y ? y : mid > y + h ? y + h : mid;
    float dx = (float)(ax - bx), dy = (float)(mid - by);
    float len = sqrtf(dx * dx + dy * dy); if (len < 1) len = 1;
    const int tipX = ax - (int)(dx / len * r), tipY = mid - (int)(dy / len * r);
    const bool horiz = (by == y || by == y + h);
    if (horiz) t.fillTriangle(bx - 4, by, bx + 4, by, tipX, tipY, C_WHITE);
    else       t.fillTriangle(bx, by - 4, bx, by + 4, tipX, tipY, C_WHITE);
    const uint8_t code = codeFor(ts);
    for (int i = 0; i < n; i++) ftC(t, x + w / 2, y + (ts > 1 ? 5 : 4) + i * LH, ln[i], C_INK, code);
}
// Squachy, in a given outfit (or his own with -1), feet at (cx, baseY).
void squachy(TFT_eSPI& t, Costume c, int cx, int baseY, uint32_t now, float scale, bool talking, VP pose, bool wave = false) {
    Squachy::setOutfitPreview(c.base);
    Squachy::setOutfitTop(c.top);
    // On a set they sit still: a slow breath, not the splash's bounce. The
    // bigger he is drawn the less of it he keeps, so a close-up does not heave.
    Squachy::setBobDamp(scale * K > 2.0f ? 0.06f : 0.15f);
    Squachy::drawWaving(t, cx, baseY, now, scale * K, nullptr, talking, 0, wave, 34, false, false, false, pose);
    Squachy::setBobDamp(1.0f);
    Squachy::setOutfitTop(-1);
    Squachy::setOutfitPreview(-1);
    castAdd(cx, baseY, scale);
}

// The story box: over the anchor's shoulder, on the left of the set.
int monW() { return TS > 1 ? W * 150 / 320 : W * 132 / 320; }
int monH() { return H * 108 / 240; }
int rightL() { return 8 + monW() + 8; }                 // where the right side of the set starts
int rightC() { return (rightL() + W) / 2; }             // its middle: where the anchor sits
// The guest's second line: its kind, or how it talks when the name already says that.
const char* subOf(const Guest& g, char* buf, size_t n) {
    const char* tn = Plain::shortName(g.type);
    char up[24]; snprintf(up, sizeof up, "%s", tn); for (char* q = up; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
    if (strncmp(up, g.title, strlen(g.title)) && strncmp(g.title, up, strlen(up))) { snprintf(buf, n, "%s", up); return buf; }
    if (g.ch >= 1 && g.ch <= 14) snprintf(buf, n, "WIFI CH %d", g.ch); else snprintf(buf, n, "BLUETOOTH");
    return buf;
}
// The signal as phone bars: four of them, filled by how strong it is.
void sigBars(TFT_eSPI& t, int x, int y, int8_t rssi, int scale) {
    const int lit = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
    const uint16_t c = lit >= 4 ? C_RED : lit == 3 ? C_YEL : C_GRN;
    for (int i = 0; i < 4; i++) {
        const int bh = (3 + i * 2) * scale, bw = 3 * scale;
        bar(t, x + i * (bw + scale), y + 9 * scale - bh, bw, bh, i < lit ? c : C_LINE);
    }
}
// How the guest is doing, in a few words, and a colour for it.
const char* statusOf(const Guest& g, uint32_t now, char* buf, size_t n, uint16_t& c) {
    const uint32_t ago = (now - g.lastSeen) / 60000u, with = (g.lastSeen - g.firstSeen) / 60000u;
    c = C_TEXT;
    if (g.stops >= 2)  { snprintf(buf, n, "FOLLOWING %luM", (unsigned long)with); c = C_RED; }
    else if (ago == 0) { snprintf(buf, n, "%s", g.rssi > -60 ? "IN THE ROOM" : "NEARBY"); c = g.rssi > -60 ? C_PINK : C_GRN; }
    else               snprintf(buf, n, "%luM AGO", (unsigned long)ago);
    return buf;
}
// The over-the-shoulder panel leans, the way a real one sits in the set:
// its top edge `lean` px right of its bottom.
inline int leanAt(int lean, int r, int h) { return h > 1 ? lean * (h - 1 - r) / (h - 1) : 0; }
void shearPanel(TFT_eSPI& t, int x, int y, int w, int h, int lean, const Pal& p, uint16_t edge, uint32_t now) {
    coverText(x, y, w + lean, h);
    for (int r = 0; r < h; r++) {
        const int o = leanAt(lean, r, h);
        ribsIn(t, x + o, x + o + w, y + r, y + r + 1, p, now);
        t.drawFastHLine(x + o, y + r, 2, edge); t.drawFastHLine(x + o + w - 2, y + r, 2, edge);
    }
    t.drawFastHLine(x + lean, y, w, edge); t.drawFastHLine(x + lean, y + 1, w, edge);
    t.drawFastHLine(x, y + h - 2, w, edge); t.drawFastHLine(x, y + h - 1, w, edge);
}
// A band across the panel's rows [r0, r1), leaning with it.
void shearBand(TFT_eSPI& t, int x, int y, int w, int h, int lean, int r0, int r1, uint16_t c) {
    coverText(x, y + r0, w + lean, r1 - r0);
    for (int r = r0; r < r1; r++) t.drawFastHLine(x + leanAt(lean, r, h), y + r, w, c);
}
// The story box with a guest in it: the live picture (the device's own icon,
// its signal rippling out), the slug, LIVE, the TAP corner, and the dots for
// where we are in tonight's stories.
// A detection's picture, sized so all of it stays inside radius r and
// centred on what it draws. Each icon's reach at size 40, measured in the
// emulator: left, right, up, down.
void iconIn(TFT_eSPI& t, DetectionType ty, int cx, int cy, int r) {
    static const uint8_t REACH[21][4] = { {40,40,40,40},
        {48,44,44,43}, {28,47,49,39}, {56,62,27,26}, {40,57,50,39}, {51,50,50,49}, {38,41,66,51}, {68,68,22,32},
        {40,43,34,42}, {52,51,32,29}, {38,37,40,39}, {28,31,52,51}, {34,35,29,56}, {24,23,44,43}, {53,53,44,38},
        {40,48,16,39}, {44,43,48,14}, {48,48,20,21}, {40,40,60,43}, {53,48,46,41}, {30,29,28,43} };
    const uint8_t* q = REACH[(uint8_t)ty < 21 ? (uint8_t)ty : 0];
    const float hx = (q[0] + q[1]) / 2.0f, hy = (q[2] + q[3]) / 2.0f;
    float e = hx > hy ? hx : hy; const float dg = 0.8f * sqrtf(hx * hx + hy * hy); if (dg > e) e = dg;
    const float k = r / e;
    int sz = (int)(40 * k); if (sz < 4) sz = 4;
    Theme::drawTypeIcon(t, ty, cx - (int)((q[1] - q[0]) * k / 2), cy - (int)((q[3] - q[2]) * k / 2), sz);
}
// The picture for one device: its own gadget when HACKER knows which (a
// Pwnagotchi is not drawn as a Flipper), else its kind's icon, fitted.
void iconFor(TFT_eSPI& t, DetectionType ty, const char* title, int cx, int cy, int r) {
    const uint8_t gd = ty == DetectionType::HACKER ? Theme::gadgetOf(title) : 0;
    if (gd) { int s = (int)(r / 1.3f); if (s < 3) s = 3; Theme::drawGadgetIcon(t, gd, cx, cy, s); }
    else iconIn(t, ty, cx, cy, r);
}
// The box at the desk before the guests: tonight's rundown, the rows lit in
// turn; on a quiet night, the room itself as a radar.
void otsRundown(TFT_eSPI& t, uint32_t now, int x, int y, int w, int h, int lean) {
    shearPanel(t, x, y, w, h, lean, PAL_HOT, C_PINK, now);
    const int hh = 8 * TS + 8, LH = 8 * TS + 7;
    shearBand(t, x, y, w, h, lean, 2, hh, C_PINK);
    txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "COMING UP", C_INK, TS);
    const int maxC = (w - 18 - 12 * TS) / (6 * TS);
    const uint8_t n = s_guestN < 4 ? s_guestN : 4;
    for (uint8_t i = 0; i < n; i++) {
        const int r = hh + 5 + i * LH, o = x + leanAt(lean, r + LH / 2, h);
        const bool on = ((now / 900) % n) == i;
        if (on) bar(t, o + 3, y + r - 2, w - 6, LH - 1, C_PANEL);
        iconFor(t, s_guest[i].type, s_guest[i].title, o + 8 + 4 * TS, y + r + 4 * TS - 1, 4 * TS);
        char tl[22]; snprintf(tl, sizeof tl, "%.*s", maxC, s_guest[i].title);
        txt(t, o + 14 + 8 * TS, y + r, tl, s_guest[i].hot ? C_RED : on ? C_WHITE : C_TEXT, TS);
    }
    tapArea(x - 4, y - 4, w + lean + 8, h + 8);
}
// The room from above: rings by how strong a signal is, a dot for each
// thing on the log at its own bearing, the sweep going round, you in the
// middle.
void roomRadar(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, int cx, int cy, int r) {
    const uint16_t ring = rgb(14, 60, 30);
    for (int k = 1; k <= 3; k++) t.drawCircle(cx, cy, r * k / 3, ring);
    t.drawFastHLine(cx - r, cy, 2 * r, ring); t.drawFastVLine(cx, cy - r, 2 * r, ring);
    const float a = (now % 4000) / 4000.0f * 6.2831853f;
    t.drawLine(cx, cy, cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), C_GRN);
    for (uint8_t i = 0; i < eng.logCount() && i < 32; i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        const float ang = unit(d->mac[3] * 977u + d->mac[4] * 131u + d->mac[5]) * 6.2831853f;
        int dist = (-(int)d->rssi - 30) * r / 65; if (dist < 3) dist = 3; if (dist > r) dist = r;
        float da = a - ang; while (da < 0) da += 6.2831853f;
        const uint16_t c = da < 0.6f ? C_WHITE : isTracker(d->type) ? C_PINK : isCamera(d->type) ? C_ORANGE : d->type == DetectionType::DRONE ? C_CYAN : C_GRN;
        const int s = da < 0.6f ? 2 * TS : TS;
        t.fillCircle(cx + (int)(cosf(ang) * dist), cy + (int)(sinf(ang) * dist), s, c);
    }
    t.fillCircle(cx, cy, 2 + TS, C_WHITE);
}
void otsRadar(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, int x, int y, int w, int h, int lean) {
    shearPanel(t, x, y, w, h, lean, PAL_GRN, C_GRN, now);
    const int hh = 8 * TS + 8;
    shearBand(t, x, y, w, h, lean, 2, hh, C_GRN);
    txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "THE ROOM", C_INK, TS);
    const int r = (h - hh) / 2 - 6;
    roomRadar(t, eng, now, x + w / 2 + lean / 2, y + hh + (h - hh) / 2, r);
    char k[12]; snprintf(k, sizeof k, "%d HERE", s_facts.k); txtR(t, x + w - 4, y + h - 8 * TS - 4, k, C_GRN, TS);
    tapArea(0, 0, 0, 0);
}
// The band's box under the story box.
void bandBox(TFT_eSPI& t, uint32_t now, bool playing, bool speaking) {
    // Kilowatt is only on the desk when he has something to say, and then he
    // says it from the talk spot (captionLeft), face and all.
    if (!playing) return;
    const int w = monW(), h = H - LOW_Y - 6 - (30 + monH() + 12), x = 8, y = 30 + monH() + 12;
    if (h < 16) return;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE);
    bar(t, x, y, w, h, C_INK);
    if (playing) for (int i = 0; i < 8; i++) { const int v = 4 + (int)(unit(now / 90 + i * 7) * 24); bar(t, x + 4 + i * 11, y + h - 4 - v, 8, v, i % 3 == 0 ? C_PINK : i % 3 == 1 ? C_CYAN : C_GRN); }
    const float sc = 0.8f;
    if (clipOn(t, x, y, w, h)) {
        squachy(t, CAST_BAND, x + w - (int)(34 * K), y + 3 + (int)(72 * sc * K), now, sc, speaking || playing, playing ? VP::DANCE : VP::NONE);
        clipOff(t);
    } else squachy(t, CAST_BAND, x + w - 30, y + h - 1, now, 0.42f, speaking || playing, playing ? VP::DANCE : VP::NONE);
    bar(t, x, y + h - 8 * TS - 6, 6 * TS * 8 + 8, 8 * TS + 6, C_INK);
    txt(t, x + 3, y + h - 8 * TS - 3, "KILOWATT", C_CYAN, TS);
}
// The host: a medium shot behind the desk, or a close-up -- the framing
// changes only when the line does, the way a director cuts on a sentence.
struct Head { Spk k; bool close; };
Head host(TFT_eSPI& t, uint32_t now, uint32_t segT, uint8_t seed, bool talking, VP pose) {
    const uint32_t shot = segT / LINE_MS + seed;
    const bool meatball = s_anchor == ST_MEATY && !s_hijackDesk && s_rare == RA_NONE;
    const bool close = unit(shot * 3 + 1) < 0.34f && !slim();   // up close on an upright screen, his words land on his mouth
    const int hx = rightC();
    const int headTop = (int)(30 * K);
    // Cutting to a close-up snaps in, unless it was one already.
    const bool snap = close && !(shot > seed && unit((shot - 1) * 3 + 1) < 0.34f);
    const float sc = close ? 2.7f - (snap ? 0.6f * (1.0f - out3(prog(segT % LINE_MS, 0, 260))) : 0.0f) : 2.0f;
    const int baseY = headTop + (int)(72 * sc * K);
    s_hostX = rightL(); s_hostY = 20; s_hostW = W - rightL(); s_hostH = H - LOW_Y - 20;
    if (meatball) {
        // the intern: a meatball on a stack of phone books, behind the desk
        const int dt = baseY - (int)(28 * sc * K);
        bar(t, hx - (int)(26 * K), dt - (int)(14 * K), (int)(52 * K), (int)(14 * K), rgb(200, 180, 60));
        int mk = (int)((close ? 4 : 3) * K + 0.5f); while (mk > 1 && 17 * mk > W - hx) mk--;   // both his sides on the screen
        Pet::drawCameo(t, 6, hx, dt - (int)(14 * K), mk, now, talking, false);
        if (!close) desk(t, dt);
        return { { hx, dt, sc }, close };
    }
    squachy(t, castHost(), hx, baseY, now, sc, talking, pose);
    if (!close) desk(t, baseY - (int)(28 * sc * K));
    return { { hx, baseY, sc }, close };
}

// Which bank line plays `slot` seconds into a segment: a line every 3.4 s,
// up for 3 s of it -- long enough to read twice, the pace of a newsreader.
const Line* said(const Line* bank, uint8_t n, uint8_t bankId, uint32_t segT, uint32_t startMs, uint8_t& slot) {
    if (segT < startMs) return nullptr;
    const uint32_t k = (segT - startMs) / LINE_MS;
    if ((segT - startMs) % LINE_MS > LINE_UP) return nullptr;
    slot = (uint8_t)k;
    return pickLine(bank, n, bankId, (uint8_t)k);
}
#define BANK(b) b, (uint8_t)(sizeof(b) / sizeof(b[0]))

// A caption on the right side of the set, the speaker's name on a tab.
void caption(TFT_eSPI& t, const char* who, uint16_t wc, char* buf) {
    int l = rightL(), cw = W - l - 4;
    if (slim()) { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[8]; if (wrapPx(probe, talkSm(), cw - 14, q, 8) > (tiny() ? 3 : 4)) { l = 6; cw = W - 10; } }   // too much for a corner: the whole width
    // The 2.8in reads its lines a size up when they wrap to three lines or
    // fewer there, and heavier when they do not (see bubble()).
    uint8_t code = tiny() ? talkSm() : sfPx(F_ROUND, TS > 1 ? 17 : 14);
    { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[8]; if (wrapPx(probe, code, cw - 14, q, 8) > 3) code = tiny() ? talkSm() : sfPx(F_ROUND, TS > 1 ? 14 : 12); }
    { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[8]; if (wrapPx(probe, code, cw - 14, q, 8) > 4) code = sfPx(F_ROUND, TS > 1 && !slim() ? 14 : 10); }
    const char* ln[6]; const int n = wrapPx(buf, code, cw - 14, ln, 6);
    const int LH = sfCap(code) + (tiny() ? 3 : 4) + (TS > 1 ? 2 : 0), ch = n * LH + (tiny() ? 6 : 10) + (TS > 1 ? 4 : 0);
    const int cy = H - LOW_Y - 4 - ch;
    bar(t, l, cy, cw, ch, C_WHITE);
    bar(t, l, cy, 3, ch, wc);
    cleanZone(l, cy, cw, ch);
    const uint8_t tc = sfPx(F_NEWS, TS > 1 ? 17 : 12);
    const int tabW = sfW(who, tc) + 12, tabH = sfCap(tc) + 6, tl = std::min(l, W - tabW);
    if (cy >= tabH) { bar(t, tl, cy - tabH, tabW, tabH, wc); ft(t, tl + 6, cy - tabH + 3, who, C_INK, tc); }
    for (int i = 0; i < n; i++) ft(t, l + 9, cy + 6 + (TS > 1 ? 2 : 0) + i * LH, ln[i], C_INK, code);
}
// The same across the whole width, just over the strip: for shots where
// nobody is at the desk (the field, the big graphics, the pushed-in card).
int captionWideH() { return 2 * (8 * TS + 3) + 8 + 8 * TS + 5; }
// The talk spot: the lower left of the desk, under the story box, where the
// words never sit on the anchor's face. It grows upward if it has to.
bool s_talkLeft = false;
int  s_talkLift = 0;   // how far up the words move, to leave a pet its head
void captionLeft(TFT_eSPI& t, const char* who, uint16_t wc, char* buf, bool kilowatt) {
    const int x = 8, faceL = rightC() - (int)(21 * 2.7f * K) - 10;     // the close-up's face, the widest he gets
    const int pw = kilowatt ? SX(46) : 0; int w = faceL - x;
    if (slim()) { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[8]; const int qn = wrapPx(probe, talkSm(), w - 14 - pw, q, 8);
        bool wide = qn > (tiny() ? 3 : 4); for (int i = 0; i < qn && i < 8; i++) if (sfW(q[i], talkSm()) > w - 14 - pw) wide = true;   // or one word is
        if (wide) w = W - 2 * x; }
    const int tw0 = w - 14 - pw;
    uint8_t code = tiny() ? talkSm() : sfPx(F_ROUND, TS > 1 ? 17 : 14);
    { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[8]; if (wrapPx(probe, code, tw0, q, 8) > 3) code = tiny() ? talkSm() : sfPx(F_ROUND, TS > 1 ? 14 : 12); }
    { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[8]; if (wrapPx(probe, code, tw0, q, 8) > 3) code = sfPx(F_ROUND, TS > 1 && !slim() ? 14 : 10); }
    if (slim()) { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[8]; const int qn = wrapPx(probe, code, tw0, q, 8);
        for (int i = 0; i < qn && i < 8; i++) if (sfW(q[i], code) > tw0) { code = talkSm(); break; } }   // a long word goes down a size rather than out of the box
    const char* ln[6]; const int n = wrapPx(buf, code, tw0, ln, 6);
    const int LH = sfCap(code) + (tiny() ? 3 : 4) + (TS > 1 ? 2 : 0);
    int ch = n * LH + (tiny() ? 6 : 10) + (TS > 1 ? 4 : 0); if (kilowatt && ch < SY(40)) ch = SY(40);
    const int cy = H - LOW_Y - 4 - ch - s_talkLift;
    // it slides in from the left with each new line
    static uint32_t hash = 0, at = 0; uint32_t hh = 5381; for (const char* p = buf; *p; p++) hh = hh * 33 + (uint8_t)*p;
    if (hh != hash) { hash = hh; at = s_lastNow; }
    const int ox = -(int)((w + 16) * (1.0f - out3(prog(s_lastNow - at, 0, 220))));
    bar(t, x + ox, cy, w, ch, C_WHITE);
    bar(t, x + ox, cy, 3, ch, wc);
    if (kilowatt) {
        const int px = x + ox + 5, py = cy + 4, pww = pw - 8, phh = ch - 8;
        bar(t, px, py, pww, phh, C_INK);
        const float sc = 0.78f;
        if (clipOn(t, px, py, pww, phh)) { squachy(t, CAST_BAND, px + pww / 2, py + 2 + (int)(72 * sc * K), s_lastNow, sc, true, VP::NONE); clipOff(t); }
    }
    cleanZone(x + ox, cy, w, ch);
    const uint8_t tc = sfPx(F_NEWS, TS > 1 ? 17 : 12);
    const int tabW = sfW(who, tc) + 12, tabH = sfCap(tc) + 6;
    if (cy >= tabH) { bar(t, x + ox, cy - tabH, tabW, tabH, wc); ft(t, x + ox + 6, cy - tabH + 3, who, C_INK, tc); }
    const int ty = cy + (ch - n * LH) / 2 + 1;
    for (int i = 0; i < n; i++) ft(t, x + ox + 9 + pw, ty + i * LH, ln[i], C_INK, code);
}
void captionWide(TFT_eSPI& t, const char* who, uint16_t wc, const char* text, int topY = -1, int maxW = 0) {   // maxW: narrower than the panel
    char buf[110]; snprintf(buf, sizeof buf, "%s", text);
    const int l = 6, cw = maxW ? maxW : W - 12;
    uint8_t code = sfPx(F_ROUND, TS > 1 ? 14 : 12);
    { char probe[110]; snprintf(probe, sizeof probe, "%s", buf); const char* q[6]; if (wrapPx(probe, code, cw - 14, q, 6) > 3) code = sfPx(F_ROUND, TS > 1 && !slim() ? 14 : 10); }
    const char* ln[7]; const int n = wrapPx(buf, code, cw - 14, ln, 7);   // seven: the narrowest panels
    const int LH = sfCap(code) + 4, ch = n * LH + 8;
    const int cy = topY >= 0 ? std::max(topY, who ? sfCap(sfPx(F_NEWS, TS > 1 ? 17 : 12)) + 7 : 0) : H - STRIP_H - 4 - ch;
    bar(t, l, cy, cw, ch, C_WHITE);
    bar(t, l, cy, 3, ch, wc);
    if (who) {
        const uint8_t tc = sfPx(F_NEWS, TS > 1 ? 17 : 12);
        const int tabW = sfW(who, tc) + 12, tabH = sfCap(tc) + 6;
        bar(t, l, cy - tabH, tabW, tabH, wc);
        ft(t, l + 6, cy - tabH + 3, who, C_INK, tc);
    }
    for (int i = 0; i < n; i++) ft(t, l + 9, cy + 5 + i * LH, ln[i], C_INK, code);
    cleanZone(l, cy, cw, ch);
}
void say(TFT_eSPI& t, const Line* l, const Guest* g, Spk wx) {
    if (!l) return;
    char buf[110]; fillLine(l->s, g, buf, sizeof buf);
    switch (l->who) {
        case 'H': if (s_talkLeft) captionLeft(t, anchorName(), anchorC(), buf, false); else caption(t, anchorName(), anchorC(), buf); break;
        case 'B': if (s_talkLeft) captionLeft(t, "KILOWATT", C_CYAN, buf, true); else caption(t, "KILOWATT", C_CYAN, buf); break;
        case 'G': { char who[16]; snprintf(who, sizeof who, "%.12s", g ? g->title : "GUEST"); if (s_talkLeft) captionLeft(t, who, g ? kindOf(g->type).c : C_YEL, buf, false); else caption(t, who, g ? kindOf(g->type).c : C_YEL, buf); break; }
        case 'W': case 'S': bubble(t, buf, wx, 0); break;
    }
}

// ---- what the builder keeps about tonight ----------------------------------------
// Tonight's tally, for the score and the episode's record.
uint8_t  s_tonight[3] = { 0, 0, 0 }, s_newTonight[3] = { 0, 0, 0 };   // drones, tags, cameras
uint32_t s_epStart = 0;
int8_t   s_callback = -1;       // a guest who was last episode's biggest story
uint8_t  tallyOf(DetectionType ty) { return ty == DetectionType::DRONE ? 0 : isTracker(ty) ? 1 : isCamera(ty) ? 2 : 255; }
bool s_adNew = false, s_collectDone = false;
#if SQUACH_MESH
struct SquadGuest { char name[16]; int8_t outfit; };
uint8_t squadNearby(uint32_t now, SquadGuest* out, uint8_t cap) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < MeshTalk::rosterCount() && n < cap; i++) {
        const MeshTalk::Member& m = MeshTalk::rosterAt(i);
        if (!MeshTalk::inSquad(m.mac, now)) continue;
        snprintf(out[n].name, sizeof out[n].name, "%s", m.look.custom ? m.look.name : Squachy::nicknameAt(m.look.nick));
        for (char* p = out[n].name; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
        out[n].outfit = (int8_t)(m.look.outfit < 22 ? m.look.outfit : 0);
        n++;
    }
    return n;
}
#endif

// ---- the rundown builder ----------------------------------------------------------
void copyGuest(Guest& g, const Detection& d, uint32_t now) {
    memcpy(g.mac, d.mac, 6);
    g.type = d.type; g.ch = d.channel; g.rssi = d.rssi; g.firstSeen = d.firstSeen; g.lastSeen = d.lastSeen; g.stops = d.stops; g.hits = d.hits;
    g.hot = (isTracker(d.type) && d.stops >= 2) || ((d.type == DetectionType::SKIMMER || d.type == DetectionType::LISTENER || d.type == DetectionType::HACKER || d.type == DetectionType::DEAUTH || d.type == DetectionType::EVILTWIN) && now - d.lastSeen < 300000u);
    char nm[22]; const char* pn = Privacy::name(d.name, nm, sizeof nm);
    const char* title = DetectionInfo::titleFor(d.type, d.vendor, pn);
    snprintf(g.title, sizeof g.title, "%s", title && title[0] ? title : Plain::shortName(d));
    for (char* p = g.title; *p; p++) if (*p == '_') *p = ' ';   // SAMSUNG_TAG is a name for the code
    for (char* p = g.title; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    if (strlen(g.title) > 15) g.title[15] = 0;
}

void refreshFacts(const DetectionEngine& eng, uint32_t now) {
    uint8_t chan[15] = { 0 }; uint8_t ble = 0, in = 0;
    const uint8_t n = eng.logCount();
    for (uint8_t i = 0; i < n; i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        if (d->channel >= 1 && d->channel <= 14) chan[d->channel]++; else ble++;
        if (now - d->lastSeen < 120000u) in++;
    }
    uint8_t best = 6; for (uint8_t c = 1; c <= 14; c++) if (chan[c] > chan[best]) best = c;
    s_facts.k = n; s_facts.c = best; s_facts.b = ble; s_facts.inRange = in;
}

// KNOW YOUR SIGNALS: which device tonight (ui_signal_extras.h draws it).
int16_t s_knowDev = -1;
bool    s_knowTonight = false;
void pickKnow();
void add(Seg k, uint16_t ms, uint8_t arg = 0) { if (s_runN < RUN_CAP) s_run[s_runN++] = { k, ms, arg }; }
// The commercials come about every four minutes, as on real TV (two and a
// half when they are a favourite on the remote), not at every gap in the
// rundown: an empty room makes a short loop, and the breaks used to come
// round almost as often as the news.
uint32_t runMs() { uint32_t m = 0; for (uint8_t i = 0; i < s_runN; i++) m += s_run[i].ms; return m; }
// A break is charged when it airs (advanceTo), not when a rundown plans it:
// a rundown cut short -- a card opened, a restart -- used to spend the gap on
// ads nobody saw, and a busy room went whole evenings without one.
uint32_t s_adGapMs = 240000;   // between the starts of two breaks (the Ad Lab can change it in the emulator)
uint32_t s_adPlanAt = 0;       // where in this rundown a break is already planned (0: none)
uint32_t adGap() { return ShowMem::pick(ShowMem::S_ADS) == ShowMem::P_FAV ? s_adGapMs * 5 / 8 : s_adGapMs; }
bool adBreakDue(uint32_t now) {
    const uint32_t at = now + runMs();                                    // when a break added here would air
    if (s_adPlanAt && at - s_adPlanAt < adGap()) return false;            // one already planned, not long ago enough
    return s_demo || s_adOkAt == 0 || (int32_t)(at - s_adOkAt) >= 0;
}
void adBreakTaken(uint32_t now) { s_adPlanAt = now + runMs(); if (!s_adPlanAt) s_adPlanAt = 1; }   // planned; charged on air
void adBreakAired(uint32_t now) { s_adOkAt = now + adGap(); if (!s_adOkAt) s_adOkAt = 1; }
constexpr uint16_t FIELD_MS = 10000, FIELD_LOST_MS = 12600;

#include "ui_signal_todo.h"    // WHAT TO DO, per device, and Kittens on each
#include "ui_signal_kittens.h" // Kittens up close: her picture, for every scene she is in
#include "ui_signal_staff.h"   // the newsroom: anchors, voices, their segments
#include "ui_signal_wire.h"    // THE WIRE: one real headline, read off the teletype
int8_t numbersGuest();   // ui_signal_catch.h
// [sw] squachwatch: is it on? 3 to 6 AM with the clock set (NEXT out of it
// keeps the news on for an hour). Otherwise a takeover: with no clock, about
// every two hours of the show for 20 minutes ("it is 3 am somewhere"); with
// the clock, now and then by day for 15 minutes, once a day at most.
constexpr uint32_t SW_EVERY = 2u * 3600000u, SW_TAKE_NOCLOCK = 20u * 60000u, SW_TAKE_DAY = 15u * 60000u;
bool swDue() {
    if (s_soloKind >= 0 || s_demo) return false;
    const uint32_t c = s_showClock;
    if (s_slot == SL_OFFAIR) {
        if (s_swSkipUntil && (int32_t)(c - s_swSkipUntil) < 0) { s_slot = SL_LATE; return false; }
        s_swSkipUntil = 0;
        return true;
    }
    if (s_swUntil && (int32_t)(c - s_swUntil) < 0) return true;
    s_swUntil = 0;
    if (!Clock::trusted()) {
        if (!s_swNextAt) s_swNextAt = c + SW_EVERY;
        if ((int32_t)(c - s_swNextAt) < 0) return false;
        s_swUntil = c + SW_TAKE_NOCLOCK;
        s_swNextAt = c + SW_EVERY - 10u * 60000u + (hash32(c) % 20u) * 60000u;   // two hours, give or take ten minutes
        return true;
    }
    const uint32_t day = Clock::localDay();
    if (day == s_swDay || hash32(s_loop * 97u + day) % 30 != 0) return false;
    s_swDay = day; s_swUntil = c + SW_TAKE_DAY;
    return true;
}
// One [sw] block: the card when it starts, then bumps and bits by turns.
// Now and then, only at night, it pretends to go off the air for half a minute.
void buildSw() {
    if (!s_swOn) { add(Seg::SW_CARD, SW_CARD_MS); s_swBumpAt = 0; }   // a fresh [sw]: its first bumper a minute or two in
    s_swOn = true;
    for (uint8_t i = 0; i < 2; i++) {
        add(Seg::SW_BUMP, SW_BUMP_MS, (uint8_t)(s_swBump++ % SW_COUNT_N));
        const uint8_t b = (uint8_t)(s_swBit++ % SW_BITS_N);
        add(Seg::SW_BIT, swBitMs(b), b);
    }
    add(Seg::SW_BUMP, SW_BUMP_MS, (uint8_t)(s_swBump++ % SW_COUNT_N));
    // The late movie: one an hour, in the real 3-6 AM block only (not the
    // takeovers), between a bump that presents it and one that owns up to it.
    if (s_slot == SL_OFFAIR && (!s_swMovieAt || s_showClock - s_swMovieAt >= 3600000u)) {
        s_swMovieAt = s_showClock ? s_showClock : 1;
        add(Seg::SW_BUMP, SW_BUMP_MS, SW_BUMP_MOV); add(Seg::BACKROW, BACKROW_MS); add(Seg::SW_BUMP, SW_BUMP_MS, SW_BUMP_MOV + 1);
    }
    if (s_slot == SL_OFFAIR && hash32(s_loop * 41u + 5) % 9 == 0) add(Seg::OFFAIR, 30000);
    s_deck = { 0, 0, 0, 0 };
    char b[96]; int o = snprintf(b, sizeof b, "[show] [sw] loop %u:", (unsigned)s_loop);
    for (uint8_t i = 0; i < s_runN && o < (int)sizeof b - 8; i++) o += snprintf(b + o, sizeof b - o, " %u.%u", (unsigned)s_run[i].kind, (unsigned)s_run[i].arg);
    Serial.println(b);
}
void build(const DetectionEngine& eng, uint32_t now) {
    s_movieResumeIdx = -1;   // a new running order: nothing to pick up
    s_runN = 0; s_guestN = 0; s_adPlanAt = 0;
    s_slot = slotNow(); s_hol = holidayNow();
    // The rare event: about one loop in forty, never off the air.
    s_rare = RA_NONE;
    if (s_forceRare >= 0) s_rare = (uint8_t)s_forceRare;
    else if (s_slot != SL_OFFAIR && hash32(s_loop * 31u + (Clock::trusted() ? Clock::localDay() : 7u)) % 40 == 0) s_rare = (uint8_t)(1 + hash32(s_loop * 17u + 3) % 5);
    pickAnchor();
    using ShowMem::pick; using ShowMem::P_OFF; using ShowMem::P_FAV;
    // The guests: the newest few, one per type, seen in the last half hour.
    const uint8_t n = eng.logCount();
    memset(s_tonight, 0, sizeof s_tonight); memset(s_newTonight, 0, sizeof s_newTonight);
    for (uint8_t i = 0; i < n; i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        if (now - d->lastSeen > 1800000u) continue;
        const uint8_t k = tallyOf(d->type);
        if (k < 3) { if (s_tonight[k] < 250) s_tonight[k]++; if (d->firstSeen >= s_epStart && s_newTonight[k] < 250) s_newTonight[k]++; }
        if (s_guestN >= GUEST_CAP) continue;
        bool dup = false; for (uint8_t j = 0; j < s_guestN; j++) if (s_guest[j].type == d->type) dup = true;
        if (dup) continue;
        copyGuest(s_guest[s_guestN++], *d, now);
    }
    s_epStart = now;
    // The week's top five, and last episode's story coming back.
    s_callback = -1;
    {
        uint8_t pc[3], pt; const char* ptl; ShowMem::previous(pc, pt, ptl);
        for (uint8_t g = 0; g < s_guestN; g++) {
            const Guest& G = s_guest[g];
            ShowMem::offerTop((uint8_t)G.type, G.title, (uint16_t)((G.lastSeen - G.firstSeen) / 60000u + G.stops * 30u + (G.hot ? 100u : 0u)));
            if (ShowMem::hasPrevious() && (uint8_t)G.type == pt && !strncmp(G.title, ptl, ShowMem::TITLE_N - 1)) s_callback = (int8_t)g;
        }
    }
    s_idx = 0; s_segStart = s_showClock;
    // [sw] squachwatch: 3 to 6 AM, and now and then a takeover at any hour.
    if (swDue()) { buildSw(); return; }
    s_swOn = false;
    // Who the field report is about: a drone if there is one, else the last
    // of the ordinary guests when there are two or more, else the room.
    s_fieldG = -1;
    for (uint8_t g = 0; g < s_guestN; g++) if (!s_guest[g].hot && s_guest[g].type == DetectionType::DRONE) s_fieldG = (int8_t)g;
    if (s_fieldG < 0) { uint8_t calm = 0; int8_t last = -1; for (uint8_t g = 0; g < s_guestN; g++) if (!s_guest[g].hot) { calm++; last = (int8_t)g; } if (calm >= 2) s_fieldG = last; }
    s_fieldPlace = (uint8_t)(hash32(s_loop * 5 + 3) % PLACES_N);
    s_fieldLost = !s_demo && pick(ShowMem::S_SCENE) != P_FAV && hash32(s_loop * 13 + 7) % 3 == 0;
    // The commercials: two of different kinds (three for a favourite), and
    // once all 22 have aired, now and then the secret one.
    const uint8_t adA = (uint8_t)(hash32(s_loop * 7 + 1) % ADS_N);
    uint8_t adB = (uint8_t)(hash32(s_loop * 7 + 2) % ADS_N);
    for (uint8_t k = 0; k < ADS_N && (adB == adA || ADS[adB].fmt == ADS[adA].fmt); k++) adB = (uint8_t)((adB + 1) % ADS_N);
    if (ShowMem::secretUnlocked() && hash32(s_loop * 7 + 9) % 6 == 0) adB = ShowMem::ADS_N;
    const uint8_t adC = (uint8_t)((adA + 11) % ADS_N);
    const bool ads = pick(ShowMem::S_ADS) != P_OFF, open = pick(ShowMem::S_OPEN) != P_OFF, stories = pick(ShowMem::S_STORIES) != P_OFF;
    add(Seg::STATIC, 700);
    if (s_rare == RA_HIJACK || s_rare == RA_DOUBLE) add(Seg::HIJACK, s_rare == RA_DOUBLE ? 6500 : 4300);
    else if (s_loop % 4 == 0 || s_demo) add(Seg::HIJACK, 4300);
    if (open) {
        add(Seg::OPEN, 7400);
        const bool extras = pick(ShowMem::S_OPEN) == P_FAV || s_loop % 3 == 1 || s_demo;
        if (ShowMem::hasPrevious() && extras) add(Seg::PREV, 4400);
        if (extras && Clock::trusted() && s_loop % 3 != 0) add(Seg::GUIDE, 5200);
    }
    if (s_hol == HO_NYE || s_hol == HO_NEWYEAR) add(Seg::NYE, 8000);
    if (s_hol == HO_BIRTHDAY) add(Seg::BDAY, 7000);
    add(Seg::DESK, 12800);   // three lines and the handoff
    // How to work the remote: the first episodes, then now and then.
    // The remote lesson: the first two episodes, then now and then, five times ever.
    if (s_demo || (ShowMem::remoteLessons() < ShowMem::REMOTE_LESSONS && (ShowMem::episode() <= 2 || s_loop % 15 == 7))) add(Seg::REMOTEHOW, 18000);
#if SQUACH_MESH
    { SquadGuest sq[3]; if (squadNearby(now, sq, 3)) add(Seg::SQUAD, 10400); }
#endif
    // Breaking first, then the rest of the guests, then the field report.
    // Two at most get a BREAKING each; three or more share one roundup card.
    { uint8_t nh = 0; for (uint8_t g = 0; g < s_guestN; g++) if (s_guest[g].hot) nh++;
      if (nh >= 3) add(Seg::ROUNDUP, 14000);
      else for (uint8_t g = 0; g < s_guestN; g++) if (s_guest[g].hot) add(Seg::BREAKING, BREAK_MS, g); }
    if (stories) {
        // Three stories a loop at most (two when something's breaking), taking
        // turns from loop to loop: a busy room still gets the rest of the show.
        uint8_t hot = 0; for (uint8_t g = 0; g < s_guestN; g++) if (s_guest[g].hot) hot++;
        const uint8_t cap = pick(ShowMem::S_STORIES) == P_FAV ? 4 : hot ? 2 : 3;
        uint8_t told = 0;
        for (uint8_t k = 0; k < s_guestN && told < cap; k++) {
            const uint8_t g = (uint8_t)((k + s_loop) % s_guestN);
            if (s_guest[g].hot || (int8_t)g == s_fieldG) continue;
            add(Seg::GUEST, pick(ShowMem::S_STORIES) == P_FAV ? 16300 : 13300, g); told++;
        }
    }
    // BY THE NUMBERS on the catch the board has heard most of, every other loop.
    if (stories && s_guestN && ((s_loop & 1) || s_demo)) { const int8_t ng = numbersGuest(); if (ng >= 0 || s_demo) add(Seg::CATCHNUM, 9000, (uint8_t)(ng >= 0 ? ng : 0)); }
    if (Regulars::count() >= 2 && (s_loop % 4 == 2 || s_demo)) add(Seg::CAST, 6000);
    if (pick(ShowMem::S_SCENE) != P_OFF) add(Seg::FIELD, s_fieldLost ? FIELD_LOST_MS : FIELD_MS);
    // The newsroom's own segments: two a loop, three for a favourite, in turn.
    if (stories) staffSegments(eng, now, pick(ShowMem::S_STORIES) == P_FAV ? 3 : 2);
    // THE WIRE: a real headline, when NEWS FEED brought some. One a loop, in turn.
    NewsFeed::setNow(Clock::trusted() ? Clock::nowEpoch() : 0);
    if (stories && newsN()) { add(Seg::WIRE, WIRE_MS); s_wireI++; }
    // KNOW YOUR SIGNALS: between the news and the commercials, every other loop.
    pickKnow();
    if (s_knowDev >= 0 && (s_demo || (s_loop & 1) == 0)) add(Seg::KNOW, 17000);
    if (ads && (s_rare == RA_TELETHON || adBreakDue(now))) {
        add(Seg::BUMPER, 4000);
        if (s_rare == RA_TELETHON) add(Seg::TELETHON, 10200);
        else add(Seg::AD, adMs(ADS[adA]), adA);
        add(Seg::BUMPER, 4000);
        adBreakTaken(now);
    }
    if (Clock::trusted() && Clock::weekday() == 0 && (s_loop & 1)) add(Seg::WEEK, 12000);
    // The middle: the weather and the numbers trade places from loop to loop,
    // and the mail comes between when there is any.
    const bool wxFirst = (s_loop & 1) == 0, nums = pick(ShowMem::S_NUMBERS) != P_OFF;
    if (wxFirst) add(Seg::WEATHER, 7200); else if (nums) add(Seg::NUMBERS, 12000);
#if SQUACH_MESH
    mailSync();
    if (mailToAir()) add(Seg::MAIL, MAIL_MS);   // each message is read out once
#endif
    if (wxFirst) { if (nums) add(Seg::NUMBERS, 12000); } else add(Seg::WEATHER, 7200);
    // The showpieces drawn by code, one a loop, in turn.
    if (stories) {
        static const Seg SHOW[4] = { Seg::CHOPPER, Seg::FIGHT, Seg::GREETZ, Seg::APART }; static const uint16_t LONG[4] = { CHOPPER_MS, FIGHT_MS, GREETZ_MS, APART_MS };
        add(SHOW[s_loop & 3], LONG[s_loop & 3]);
    }
    if (ads && adBreakDue(now)) {
        add(Seg::BUMPER, 4000);
        add(Seg::AD, adB == ShowMem::ADS_N ? 8000 : adMs(ADS[adB]), adB);
        if (pick(ShowMem::S_ADS) == P_FAV) add(Seg::AD, adMs(ADS[adC]), adC);
        if (s_collectDone || (ShowMem::adsSeen() && s_loop % 8 == 5)) { add(Seg::COLLECT, 6000); s_collectDone = false; }
        adBreakTaken(now);
    }
    // MOVIE NIGHT on the back row, every third loop. Before the feature, in
    // turn: a trailer, a public service short, a chapter of the serial. On a
    // Friday, at Halloween and every fourth movie night, the creature double
    // feature instead.
    if (s_demo || s_loop % 3 == 2) {
        const uint8_t pre = s_demo ? 1 : (uint8_t)((s_loop / 3) % 3);
        add(pre == 0 ? Seg::TRAILER : pre == 1 ? Seg::SHORT : Seg::CLIFFIE, pre == 0 ? TRAILER_MS : pre == 1 ? SHORT_MS : CLIFFIE_MS);
        if (creatureNight()) add(Seg::CREATURE, CREATURE_MS); else add(Seg::BACKROW, BACKROW_MS);
    }
    if (pick(ShowMem::S_BAND) != P_OFF) add(Seg::MUSIC, pick(ShowMem::S_BAND) == P_FAV ? 11000 : 7200);
    // The blooper reel, rarely, before we say good night.
    if (s_demo || hash32(s_loop * 53u + 11) % 7 == 0) add(Seg::BLOOPER, 14000);
    add(Seg::SIGNOFF, 6000); add(Seg::IDENT, 4000);
    // After hours: late, the test pattern, and the host asleep at the desk.
    if (s_demo || (Clock::trusted() && Clock::night() && (s_loop & 1))) add(Seg::AFTER, 24000);
#if defined(SQW_AD_LAB)
    if (s_soloKind >= 0) {
        if (const char* gt = getenv("SQUACHSIM_GUEST")) for (uint8_t i = 0; i < s_guestN; i++) {   // "17,FLIPPER ZERO": the story is about this
            s_guest[i].type = (DetectionType)atoi(gt); const char* c = strchr(gt, ','); snprintf(s_guest[i].title, sizeof s_guest[i].title, "%s", c ? c + 1 : detectionTypeName(s_guest[i].type)); }
        uint16_t ms = 12000; for (uint8_t i = 0; i < s_runN; i++) if ((int)s_run[i].kind == s_soloKind) ms = s_run[i].ms;
        if ((Seg)s_soloKind == Seg::AD) ms = s_soloArg >= ADS_N ? 8000 : adMs(ADS[s_soloArg]);
        switch ((Seg)s_soloKind) {   // movie night: arg's low 5 bits the movie + 1, then 32 snap, 64 part III, 128 part II
            case Seg::BACKROW: ms = BACKROW_MS; break; case Seg::SHORT: ms = SHORT_MS; break; case Seg::CREATURE: ms = CREATURE_MS; break;
            case Seg::TRAILER: ms = TRAILER_MS; break; case Seg::CLIFFIE: ms = CLIFFIE_MS; break;
            case Seg::PANEL: ms = PANEL_MS; break; case Seg::DESK: ms = 12800; break; case Seg::GUEST: ms = 13300; break; case Seg::BREAKING: ms = BREAK_MS; break;
            case Seg::WIRE: ms = WIRE_MS; break;
            case Seg::KNOW: ms = 17000; break;   // the full run, sign-off and all
            case Seg::REMOTEHOW: ms = 18000; break;
            case Seg::SW_CARD: ms = SW_CARD_MS; break; case Seg::SW_BUMP: ms = SW_BUMP_MS; break;
            case Seg::SW_BIT: ms = swBitMs(s_soloArg); break;
            case Seg::HEADROOM: ms = HEADROOM_MS; break;
            case Seg::CARDBUMP: ms = CARDBUMP_MS; break;
            case Seg::GREETZ: ms = GREETZ_MS; break; case Seg::CHOPPER: ms = CHOPPER_MS; break;
            case Seg::APART: ms = APART_MS; break; case Seg::FIGHT: ms = FIGHT_MS; break;
            default: if ((Seg)s_soloKind >= Seg::TRAFFIC && (Seg)s_soloKind <= Seg::LETTERS) ms = STAFF_MS; break;
        }
        if ((Seg)s_soloKind == Seg::BACKROW || (Seg)s_soloKind == Seg::CREATURE) {
            s_forceMovie = (s_soloArg & 31) ? (int8_t)((s_soloArg & 31) - 1) : -1; s_forceSnap = (s_soloArg & 32) != 0;
            s_forcePart = (s_soloArg & 64) ? 3 : (s_soloArg & 128) ? 2 : 0;
        }
        s_runN = 0; add((Seg)s_soloKind, ms, s_soloArg); s_deck = { 0, 0, 0, 0 }; return;
    }
#endif
    {   // The rundown, on the console: segment numbers (Seg), when the first ad airs, how long it all runs.
        char b[160]; int o = snprintf(b, sizeof b, "[show] loop %u:", (unsigned)s_loop); uint32_t at = 0, adAt = 0;
        for (uint8_t i = 0; i < s_runN && o < (int)sizeof b - 6; i++) { if (!adAt && s_run[i].kind == Seg::AD) adAt = at + 1; at += s_run[i].ms; o += snprintf(b + o, sizeof b - o, " %u", (unsigned)s_run[i].kind); }
        if (o < (int)sizeof b - 30) snprintf(b + o, sizeof b - o, " | ad %us | %us", adAt ? (unsigned)(adAt / 1000) : 0u, (unsigned)(at / 1000));
        Serial.println(b);
    }
    // One deck moment a loop, at a cut in a talking segment: a PAUSE or a REW.
    s_deck = { 0, 0, 0, 0 };
    if (s_demo) {
        for (uint8_t i = 0; i < s_runN; i++) if (s_run[i].kind == Seg::DESK) { const bool pause = s_look < 5; s_deck = { (uint8_t)(pause ? 1 : 2), i, (uint16_t)(s_run[i].ms * 45 / 100), (uint16_t)(pause ? 850 : 900) }; break; }
    }
    for (uint8_t tries = 0; tries < 8 && !s_deck.kind; tries++) {
        const uint8_t i = (uint8_t)(hash32(s_loop * 31u + tries) % s_runN);
        const Seg k = s_run[i].kind;
        if (k == Seg::DESK || k == Seg::WEATHER || k == Seg::MUSIC) {
            const bool pause = (s_loop & 1) == 0;
            s_deck = { (uint8_t)(pause ? 1 : 2), i, (uint16_t)(s_run[i].ms * 45 / 100), (uint16_t)(pause ? 850 : 900) };
            break;
        }
    }
}

// The episode is over: what it had goes into the show's memory.
void endEpisode() {
    int8_t best = -1; uint32_t bs = 0;
    for (uint8_t g = 0; g < s_guestN; g++) { const uint32_t sc = (s_guest[g].lastSeen - s_guest[g].firstSeen) / 60000u + s_guest[g].stops * 30u + (s_guest[g].hot ? 100u : 0u) + 1; if (sc > bs) { bs = sc; best = (int8_t)g; } }
    ShowMem::endEpisode(s_tonight, best >= 0 ? (uint8_t)s_guest[best].type : 255, best >= 0 ? s_guest[best].title : "", s_newTonight, Clock::trusted() ? Clock::localDay() : 0);
}

void advanceTo(uint8_t idx, uint32_t now) {
    s_idx = idx; s_segStart = s_showClock;
    if (s_movieResumeIdx >= 0 && idx == (uint8_t)s_movieResumeIdx) { s_segStart = s_showClock - s_movieResumeT; s_movieResumeIdx = -1; }
    else if (s_movieResumeIdx >= 0 && idx > (uint8_t)s_movieResumeIdx) s_movieResumeIdx = -1;
    const Seg k = s_run[s_idx].kind;
    swFireFree();   // a segment change gives the kitchen's 3.5 KB back
    if (k != Seg::AD) Pet::cameoFree();
    if (k != Seg::AD && k != Seg::FIELD && k != Seg::PREV && k != Seg::SQUAD) Theme::releaseBackgroundBuffers();   // a backdrop may have taken RAM
    s_story = (k == Seg::GUEST || k == Seg::BREAKING || k == Seg::CATCHNUM) ? (int8_t)s_run[s_idx].arg : k == Seg::FIELD ? s_fieldG : -1;
    if (k == Seg::BREAKING || k == Seg::HIJACK) s_tearUntil = now + 500;
    if (k == Seg::AD || k == Seg::TELETHON) adBreakAired(now);
    if (k == Seg::REMOTEHOW && !s_demo) ShowMem::markRemoteLesson();
    if (k == Seg::HEADROOM && s_run[s_idx].arg == HR_PAINTED) s_introWant = true;   // main.cpp plays him
    s_hijackDesk = s_rare == RA_HIJACK && k == Seg::DESK;
    if (k == Seg::AD) {
        const uint8_t a = s_run[s_idx].arg;
        const uint8_t before = ShowMem::adsSeen();
        s_adNew = a < ShowMem::ADS_N && ShowMem::markAd(a);
        if (s_adNew && before + 1 == ShowMem::ADS_N) s_collectDone = true;
    }
    if (ShowMem::sound()) {
        if (k == Seg::OPEN) Sound::play(Sound::Id::SHOW_STING);
        else if (k == Seg::AD) Sound::play(Sound::Id::SHOW_JINGLE);
        else if (k == Seg::BREAKING) Sound::play(Sound::Id::SHOW_SIREN);
        else if (k == Seg::MUSIC) Sound::play(Sound::Id::SHOW_OUTRO);
    }
    tapArea(0, 0, 0, 0);
}
// Where this guest falls among tonight's stories, and how many there are.
void storyCount(uint8_t& no, uint8_t& of) {
    no = 0; of = 0;
    for (uint8_t i = 0; i < s_runN; i++) if (s_run[i].kind == Seg::GUEST || s_run[i].kind == Seg::BREAKING) { if (i < s_idx) no++; of++; }
}

// ---- the open ---------------------------------------------------------------------
// The sting, tonight's headlines (each with its little live picture), the
// logo wiping on over a turning globe, the clock, then the crane shot: the
// camera starts wide over the dark studio and swoops down onto the desk.
void headlineFor(const Guest& g, char* out, size_t n) {
    if (isTracker(g.type))                 snprintf(out, n, "%s", g.stops >= 2 ? "THE TAG THAT STAYED" : "A TAG DROPS BY");
    else if (isCamera(g.type))             snprintf(out, n, "SMILE: %s", g.title);
    else if (g.type == DetectionType::DRONE) snprintf(out, n, "DRONE OVER THE HOUSE");
    else if (isHacker(g.type))             snprintf(out, n, "SOMEONE'S ON OUR CHANNEL");
    else if (isListen(g.type))             snprintf(out, n, "IT'S LISTENING");
    else if (kindOf(g.type).word[0] == 'R') snprintf(out, n, "RADIO CHATTER");
    else                                   snprintf(out, n, "%s STOPS BY", g.title);
}
// The studio around the set: dark, a rig of lights, a camera with its red light.
void studio(TFT_eSPI& t, uint32_t now) {
    t.fillRect(0, 0, W, H, rgb(5, 4, 12));
    t.fillRect(0, SY(8), W, SY(4), rgb(26, 24, 48));
    const uint16_t beam = rgb(34, 30, 20);
    for (int i = 0; i < 7; i++) {
        const int x = SX(24 + i * 46);
        t.fillTriangle(x - SX(4), SY(20), x + SX(4), SY(20), x + SX(24), SY(130), beam);
        t.fillTriangle(x - SX(4), SY(20), x - SX(24), SY(130), x + SX(24), SY(130), beam);
        t.fillRect(x - SX(5), SY(12), SX(10), SY(8), rgb(44, 42, 72));
    }
    t.fillRect(0, SY(200), W, H - SY(200), rgb(12, 10, 26));
    (void)now;
}
void studioCam(TFT_eSPI& t, int x, int y, bool live) {
    t.fillRect(x, y, SX(34), SY(20), rgb(43, 43, 54)); t.fillRect(x + SX(34), y + SY(5), SX(10), SY(10), rgb(27, 27, 34));
    t.fillRect(x + SX(14), y + SY(20), SX(6), SY(30), rgb(43, 43, 54));
    t.fillRect(x + SX(2), y + SY(2), SX(6), SY(4), live ? C_RED : rgb(68, 17, 17));
}
// The set, drawn at a scale inside the studio: the panel, the anchor, the desk.
void miniSet(TFT_eSPI& t, uint32_t now, int x, int y, int w, int h) {
    const float s = (float)w / W;
    ribsIn(t, x, x + w, y, y + h, deskPal(), now);
    const int hx = x + (int)(rightC() * s), baseY = y + (int)(((30 * K) + 72 * 2.0f * K) * s);
    squachy(t, castHost(), hx, baseY, now, 2.0f * s, false, VP::NONE);
    const int top = y + (int)((30 * K + 72 * 2.0f * K - 56 * K) * s), l = x + (int)((rightL() - 6) * s);
    t.fillRect(l, top, x + w - l, y + h - top, rgb(34, 30, 78));
    t.drawFastHLine(l, top, x + w - l, C_CYAN);
    t.drawFastHLine(l, top + (y + h - top) / 2, x + w - l, C_PINK);
    const int bx = x + (int)(8 * s), by = y + (int)(30 * s), bw = (int)(monW() * s), bh = (int)(monH() * s);
    t.fillRect(bx, by, bw, bh, rgb(70, 10, 60)); t.drawRect(bx, by, bw, bh, C_PINK);
}
// The opener's sky: turning light rays, a star warp, a big globe with two
// tilted orbits and a satellite on each.
void openSky(TFT_eSPI& t, uint32_t now, uint32_t e) {
    t.fillRect(0, 0, W, H, rgb(6, 2, 18));
    const int ocx = W / 2, ocy = SY(96), R = W + H;
    const float a0 = now / 2600.0f;
    for (int i = 0; i < 12; i++) {
        const float a = a0 + i * 0.5236f, b = a + 0.27f;
        t.fillTriangle(ocx, ocy, ocx + (int)(cosf(a) * R), ocy + (int)(sinf(a) * R), ocx + (int)(cosf(b) * R), ocy + (int)(sinf(b) * R), (i & 1) ? rgb(44, 8, 70) : rgb(22, 4, 46));
    }
    // stars: a hard warp as it opens, then a slow drift
    const bool warp = e < 1000;
    for (int i = 0; i < 46; i++) {
        const uint32_t h = hash32(i * 977u + 3u);
        const float ang = (h % 6283) / 1000.0f, sp = 0.5f + ((h >> 12) % 100) / 100.0f;
        const float d = fmodf(now * sp * (warp ? 0.9f : 0.1f) + (h >> 20) % 400, 400.0f) / 400.0f;
        const float r0 = d * d * W * 0.75f, r1 = r0 + (warp ? 26.0f * K * d + 2 : 2.0f * K * d + 1);
        t.drawLine(ocx + (int)(cosf(ang) * r0), ocy + (int)(sinf(ang) * r0), ocx + (int)(cosf(ang) * r1), ocy + (int)(sinf(ang) * r1), (h & 1) ? C_WHITE : C_CYAN);
    }
    // the orbits: the back half behind the globe, the front half over it
    const int gr = SY(80);
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < 2; j++) {
            const float tilt = j ? 0.38f : -0.30f, ct = cosf(tilt), st = sinf(tilt);
            const float rx = gr * 1.55f, ry = gr * 0.34f;
            for (int q = 0; q < 120; q++) {
                const float th = q * 0.05236f, sx = cosf(th) * rx, sy = sinf(th) * ry;
                if ((sinf(th) > 0) != (pass == 1)) continue;
                t.drawPixel(ocx + (int)(sx * ct - sy * st), ocy + (int)(sx * st + sy * ct), pass ? (j ? C_PINK : C_CYAN) : rgb(70, 30, 90));
            }
            const float th = now / (j ? 900.0f : 1300.0f) + j * 3.14f;
            if ((sinf(th) > 0) == (pass == 1)) {
                const float sx = cosf(th) * rx, sy = sinf(th) * ry;
                const int px = ocx + (int)(sx * ct - sy * st), py = ocy + (int)(sx * st + sy * ct);
                t.fillCircle(px, py, 1 + TS, C_WHITE); t.drawFastHLine(px - 3 * TS, py, 6 * TS + 1, j ? C_PINK : C_CYAN);
            }
        }
        if (pass == 0) dotGlobe(t, ocx, ocy, gr, now, rgb(60, 200, 230), rgb(24, 90, 110));
    }
}
// The show's name in thick 3D block letters: each slams down in turn and
// bounces, then a shine runs across. Drawn over the tape, so it stays crisp.
void logo3D(TFT_eSPI& t, const char* s, int cx, int y, int maxW, int maxH, uint32_t e) {
    const int n = (int)strlen(s);
    // Letters get real air between them, or the block sides run them together.
    uint8_t code = 0; int k = 1, gap = 0;
    for (int tries = 0; tries < 4; tries++) {
        if (!sfPick(F_SHOUT, s, maxW - 10 * TS - (n - 1) * gap, maxH, code, k)) return;
        const int want = k + 2; if (gap >= want) break; gap = want;
    }
    const int x0 = cx - (sfW(s, code) * k + (n - 1) * gap) / 2, dep = 2 + 2 * k > 12 ? 12 : 2 + 2 * k;
    const int land = 160 + n * 80 + 260;
    char pre[24], one[2] = { 0, 0 };
    int xs[24];
    for (int i = 0; i < n && i < 23; i++) { memcpy(pre, s, i); pre[i] = 0; xs[i] = x0 + (i ? sfW(pre, code) * k : 0) + i * gap; }
    for (int i = 0; i < n && i < 23; i++) {
        if (s[i] == ' ') continue;
        const uint32_t ti = 160 + i * 80; if (e < ti) continue;
        const float f = prog(e, ti, ti + 240);
        int yy = y - (int)((1 - out3(f)) * (y + maxH + dep));
        if (e > ti + 240 && e < ti + 420) yy += (int)(sinf((e - ti - 240) / 180.0f * 3.14159f) * 2 * k);
        one[0] = s[i]; const int xi = xs[i];
        for (int d = dep; d >= 1; d--) sfBig(t, xi + d, yy + d, one, mix565(rgb(150, 0, 100), rgb(36, 0, 50), d / (float)dep), code, k);
        for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) if (ox || oy) sfBig(t, xi + ox, yy + oy, one, C_BLACK, code, k);
        sfBig(t, xi, yy, one, C_PINK, code, k);
    }
    // the shine: a white band sweeping across, every few seconds
    if (e > (uint32_t)land) {
        const uint32_t ph = (e - land) % 2400;
        if (ph < 700) {
            const int w = xs[n - 1 < 22 ? n - 1 : 22] + sfW(s + (n - 1 < 22 ? n - 1 : 22), code) * k - x0;
            const int bw = 10 * k, sx = x0 - bw + (int)((w + 2 * bw) * (ph / 700.0f));
            for (int i = 0; i < n && i < 23; i++) {
                if (s[i] == ' ') continue; one[0] = s[i];
                sfBig(t, xs[i], y, one, C_WHITE, code, k, sx, sx + bw);
                sfBig(t, xs[i], y, one, rgb(255, 210, 240), code, k, sx - bw / 2, sx);
            }
        }
    }
}
void segOpen(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    constexpr uint32_t HEADS = 2600, LOGO = 6000;
    const BS hz = TS > 1 ? BS::MD : BS::SM;
    if (segT < HEADS) {
        ribs(t, 0, H, PAL_PURP, now);
        bng(t, SX(12), SY(8), "TONIGHT", C_YEL, hz);
        // Up to three headlines: tonight's guests, then the regular segments.
        char hl[3][32]; DetectionType ty[3]; uint16_t hc[3]; uint8_t n = 0;
        for (uint8_t g = 0; g < s_guestN && n < 3; g++) { headlineFor(s_guest[g], hl[n], sizeof hl[n]); ty[n] = s_guest[g].type; hc[n] = s_guest[g].hot ? C_RED : kindOf(s_guest[g].type).c; n++; }
        if (n < 3) { snprintf(hl[n], sizeof hl[n], "THE WEATHER: CH %d", s_facts.c); ty[n] = DetectionType::DRONE; hc[n] = C_CYAN; n++; }
        if (n < 3) { snprintf(hl[n], sizeof hl[n], "%d DEVICES, BY THE NUMBERS", s_facts.k); ty[n] = DetectionType::CAMERA; hc[n] = C_YEL; n++; }
        for (uint8_t i = 0; i < n; i++) {
            const float k = out3(prog(segT, 200 + i * 650, 550 + i * 650)); if (k <= 0) continue;
            const int ph = SY(44), y = SY(40) + i * SY(54), x = W - (int)(W * k);
            bar(t, x + SX(10), y, W - SX(20), ph, C_INK); bar(t, x + SX(10), y, SX(5), ph, hc[i]);
            const int tx = x + SX(22), ty0 = y + SY(4), twd = SX(52), th = ph - SY(8);
            bar(t, tx, ty0, twd, th, rgb(10, 13, 30)); t.drawRect(tx, ty0, twd, th, hc[i]);
            waves(t, tx + twd / 2, ty0 + th / 2, now + i * 300, hc[i], th / 3, th / 2 + 6);
            iconIn(t, ty[i], tx + twd / 2, ty0 + th / 2, th / 3);
            const int hx = tx + twd + SX(10), room = x + W - SX(14) - hx;
            const BS z = bnW(hl[i], hz) <= room ? hz : BS::SM;
            if (bnW(hl[i], z) <= room) bng(t, hx, y + (ph - bnH(z)) / 2, hl[i], C_WHITE, z);
            else txt(t, hx, y + (ph - 8 * TS) / 2, hl[i], C_WHITE, TS);
            if (k < 1) for (int j = 0; j < 6; j++) t.drawFastVLine(x + SX(8) + j * 3, y, ph, mix565(C_WHITE, C_INK, j / 6.0f));
        }
        return;
    }
    if (segT < LOGO) {
        const uint32_t e = segT - HEADS;
        openSky(t, now, e);
        const float shrink = ease(prog(e, 2800, 3400));
        if (shrink < 0.5f) {
            // The logo itself goes on over the tape, in 3D (see logo3D).
            if (e > 1100) plainC(t, F_SHOUT, W / 2, SY(116), "LIVE FROM YOUR POCKET", W - SX(30), 16, C_CYAN);
            if (e > 1200) {
                char tm[24] = "11:04", ss[6];
                if (Clock::trusted()) Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr);
                snprintf(ss, sizeof ss, ":%02u", (unsigned)(Clock::trusted() ? Clock::nowEpoch() % 60 : (now / 1000) % 60));
                strncat(tm, ss, sizeof tm - strlen(tm) - 1);
                txtC(t, W / 2, SY(146), tm, C_YEL, TS + 1);
                char dt[24] = "TONIGHT"; if (Clock::trusted()) Clock::formatDate(dt, sizeof dt);
                txtC(t, W / 2, SY(146) + 8 * (TS + 1) + 6, dt, C_MUTE, TS);
                char ep[28]; const uint32_t e = ShowMem::episode();
                if (e % 50 == 0) snprintf(ep, sizeof ep, "THE %luTH EPISODE!", (unsigned long)e); else snprintf(ep, sizeof ep, "EPISODE %lu", (unsigned long)e);
                bar(t, W / 2 - tw(t, ep, TS) / 2 - 6, SY(146) + 8 * (TS + 1) + 8 * TS + 12, tw(t, ep, TS) + 12, 8 * TS + 6, e % 50 == 0 ? C_PINK : C_YEL);
                txtC(t, W / 2, SY(146) + 8 * (TS + 1) + 8 * TS + 15, ep, C_INK, TS);
            }
        } else {
            // The logo shrinks off into the corner, where the bug will be.
            const float k = (shrink - 0.5f) * 2;
            const BS z = k < 0.5f ? BS::MD : BS::SM;
            const int cx = (int)(W / 2 + (W - SX(60) - W / 2) * k), cy = (int)(SY(70) + (SY(6) - SY(70)) * k);
            bngC(t, cx, cy, "HTP NEWS", C_PINK, z);
        }
        return;
    }
    // The crane.
    const float k = ease(prog(segT - LOGO, 0, 1400));
    studio(t, now);
    const float s = 0.42f + 0.58f * k;
    const int w = (int)(W * s), h = (int)((H - STRIP_H) * s);
    const int x = (W - w) / 2, y = (int)((1 - k) * SY(70));
    miniSet(t, now, x, y, w, h);
    if (k < 0.7f) studioCam(t, SX(18) + (int)(SX(40) * k), SY(160) + (int)(SY(60) * k), true);
    if (k >= 0.99f) bug(t, now);
}
// The station ID: the loop's last word.
void segIdent(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_PURP, now);
    // The station ID fills its band: the channel, big, then the show's name.
    const int y0 = SY(30), bh = SY(168);
    bar(t, 0, y0, W, bh, C_INK); bar(t, 0, y0, W, 3, C_PINK); bar(t, 0, y0 + bh - 3, W, 3, C_CYAN);
    const float k = out3(prog(segT, 0, 400));
    lblC(t, W / 2, y0 + SY(20), "YOU'RE WATCHING", C_WHITE, W - 20, 17);
    const int cy = y0 + SY(40) + (int)((1 - k) * SY(20));
    bigC(t, F_SHOUT, W / 2, cy, "CHANNEL 1337", W - SX(24), 38, C_YEL, C_INK, rgb(150, 0, 90), 2);
    bigC(t, F_BLOCK, W / 2, y0 + SY(104), "HACK THE PLANET", W - SX(24), 24, C_PINK, C_INK, rgb(0, 40, 110), 1);
    char dt[24] = "TONIGHT", tm[12] = "";
    if (Clock::trusted()) { Clock::formatDate(dt, sizeof dt); Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr); }
    char line[40]; snprintf(line, sizeof line, "%s%s%s", dt, tm[0] ? " * " : "", tm);
    lblC(t, W / 2, y0 + bh - SY(18), line, C_CYAN, W - 20, 14);
}

// ---- the segments ----------------------------------------------------------------------
void segStatic(TFT_eSPI& t, uint32_t now) {
    if (s_look >= 1) { vcrBlue(t, now, 'P', "PLAY"); return; }
    snow(t); bar(t, 0, H - 46, W, 8 * TS + 12, C_INK); txtC(t, W / 2, H - 40, "PLEASE STAND BY", C_WHITE, TS); }

void segHijack(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    if (s_rare == RA_DOUBLE && segT > 3000) {
        // The hijacker gets hijacked.
        drawBg(t, Settings::Background::STARFIELD, eng, now, 0, H);
        squachy(t, wear(O_VOID), W / 2, H - 2, now, 1.6f, false, VP::NONE);
        const bool fl = (now % 400) < 80;
        bar(t, 0, H / 2 - SY(30), W, SY(60), fl ? C_WHITE : C_INK);
        bngC(t, W / 2, H / 2 - SY(26), "WE INTERRUPT", C_PURPLE, BS::MD);
        bngC(t, W / 2, H / 2 - SY(26) + bnH(BS::MD) + 2, "THE INTERRUPTION", C_WHITE, BS::MD);
        return;
    }
    if (s_look >= 1) ribs(t, 0, H, PAL_RED, now); else snow(t);
    // The card that cuts in: a slab of red, the words big enough to read across a room.
    const int by = SY(14), bh = SY(70);
    bar(t, 0, by - 3, W, bh + 6, C_INK);
    bar(t, 0, by, W, bh, C_RED);
    bar(t, 0, by + 3, W, 2, rgb(255, 140, 140)); bar(t, 0, by + bh - 5, W, 2, rgb(120, 0, 0));
    const int c1 = bigC(t, F_SHOUT, W / 2, by + SY(8), "WE INTERRUPT THIS PROGRAM", W - 16, 26, C_WHITE, C_INK, rgb(110, 0, 0), 2);
    bigC(t, F_NEWS, W / 2, by + SY(8) + c1 + SY(8), "FOR SOMETHING BETTER.", W - 24, 20, C_YEL, C_INK, rgb(110, 0, 0), 1);
    if (segT > 900) {
        const Spk kw = { W - SX(78), H + SY(30), 2.6f };
        squachy(t, CAST_BAND, kw.cx, kw.baseY, now, kw.sc, segT > 1300, VP::POINT);
        uint8_t slot; const Line* l = said(BANK(L_HIJACK), 0, segT, 1100, slot);
        if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bubble(t, b, kw, 0); }
    }
    if (segT < 400 && s_look == 0) tear(t);
}
// The box's resting place, and where it slides in from for the next story.
void otsRect(int& x, int& y, int& w, int& h, int& lean) { x = 8; y = 30; w = monW(); h = monH(); lean = (int)(10 * K); }
void scorePanel(TFT_eSPI& t, uint32_t now, uint32_t e, int x, int y, int w, int h, int lean);
void callButton(TFT_eSPI& t, uint32_t now);
// The pet's turn at the desk (ui_signal_extras.h): 0, or the pet that is there now.
uint8_t deskPet(uint32_t segT);
bool deskPetTalks(uint32_t segT);
const char* deskPetName(uint8_t p);
const char* deskPetLine(uint8_t p);
const char* deskPetRole();
int deskPetLift();
void drawDeskPet(TFT_eSPI& t, uint8_t p, uint32_t now, uint32_t segT);
void segDesk(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    uint8_t slot = 0;
    // Tonight's lines: the kind of night picks the bank.
    const Line* bank = s_guestN ? L_DESK : L_QUIET; uint8_t bn = s_guestN ? (uint8_t)(sizeof(L_DESK) / sizeof(Line)) : (uint8_t)(sizeof(L_QUIET) / sizeof(Line)), bid = s_guestN ? 1 : 2;
    if (s_hijackDesk)                { bank = L_HIJACKDESK; bn = sizeof(L_HIJACKDESK) / sizeof(Line); bid = 19; }
    else if (s_rare == RA_STANDIN)   { bank = L_STANDIN;    bn = sizeof(L_STANDIN) / sizeof(Line);    bid = 18; }
    else if (s_rare == RA_1957)      { bank = L_1957;       bn = sizeof(L_1957) / sizeof(Line);       bid = 20; }
    else if (s_hol == HO_HALLOWEEN)  { bank = L_SPOOKY;     bn = sizeof(L_SPOOKY) / sizeof(Line);     bid = 21; }
    else if (s_hol == HO_SQUACHMAS)  { bank = L_XMAS;       bn = sizeof(L_XMAS) / sizeof(Line);       bid = 22; }
    else if (s_slot == SL_MORNING)   { bank = L_MORNING;    bn = sizeof(L_MORNING) / sizeof(Line);    bid = 16; }
    else if (s_slot == SL_FRIDAY)    { bank = L_FRIDAY;     bn = sizeof(L_FRIDAY) / sizeof(Line);     bid = 17; }
    const Line* l = said(bank, bn, bid, segT, 200, slot);
    const bool plain = bank == L_DESK || bank == L_QUIET;
    static Line gagLine = { 'H', nullptr };
    if (plain && l && slot == 2) { gagLine.s = GAGS[gagToday()].setup; l = &gagLine; }
    if (plain && l && slot == 1 && Clock::trusted() && Clock::night()) l = pickLine(BANK(L_LATE), 9, (uint8_t)s_loop);
    // A callback: last episode's biggest story is here again.
    static char cb[72]; static Line cbLine = { 'H', cb };
    if (plain && l && slot == 1 && s_callback >= 0) { snprintf(cb, sizeof cb, "REMEMBER|%s|FROM LAST TIME?", s_guest[s_callback].title); l = &cbLine; }
    static char vo[110]; static Line voLine = { 'H', vo };
    if (plain && l && slot == 0 && (s_anchor != ST_SQUACHY || (s_loop & 1))) { snprintf(vo, sizeof vo, "%s", voiceOpen(s_anchor, 0)); l = &voLine; }
    static Line trLine = { 'H', nullptr };
    const Truth* tr = plain ? truthTonight() : nullptr;
    if (tr && l && slot == 0) { trLine.s = tr->says; l = &trLine; }
    static char to[110]; static Line toLine = { 'H', to };
    if (l && slot == 3 && !s_hijackDesk && tossLine(s_anchor, to, sizeof to)) l = &toLine;
    // The pet takes the whole of the second line: everyone else is quiet, and
    // its words go where the show's words go, off every face.
    const uint8_t pet = deskPet(segT);
    if (pet) l = nullptr;
    host(t, now, segT, 3, l && l->who == 'H', VP::NONE);
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    if (ShowMem::hasPrevious() && segT >= 5400 && !s_hijackDesk) scorePanel(t, now, segT - 5400, x, y, w, h, lean);
    else if (s_guestN) otsRundown(t, now, x, y, w, h, lean); else otsRadar(t, eng, now, x, y, w, h, lean);
    if (!s_hijackDesk) bandBox(t, now, false, l && l->who == 'B');
    if (!pet) { s_talkLeft = true; say(t, l, s_guestN ? &s_guest[0] : nullptr, { 0, 0, 1 }); s_talkLeft = false; }
    if (s_anchor == ST_MEATY && l && slot == 1) narrator(t, NARRATION[deckPick(sizeof NARRATION / sizeof NARRATION[0], 180, 1)]);
    bug(t, now); live(t, now, s_hijackDesk ? "HIJACKED" : "LIVE", C_RED);
    if (!s_hijackDesk && s_rare != RA_1957) callButton(t, now);
    if (tr && segT >= 1800 && segT < 200 + LINE_MS) narratorSays(t, tr->truth);   // after the claim has had its moment
    char ep[20]; snprintf(ep, sizeof ep, "EPISODE %lu", (unsigned long)ShowMem::episode());
    if (pet) {   // its own chyron slides on with it, and its words go down last, over everything
        lowerThird(t, segT, 200 + LINE_UP, deskPetName(pet), deskPetRole(), nullptr, C_YEL);
        drawDeskPet(t, pet, now, segT);
        if (deskPetTalks(segT)) { char b[48]; snprintf(b, sizeof b, "%s", deskPetLine(pet)); s_talkLift = deskPetLift(); captionLeft(t, deskPetName(pet), C_YEL, b, false); s_talkLift = 0; }
    } else lowerThird(t, segT, 300, anchorName(), anchorRole(), ep, s_hijackDesk ? C_RED : C_PINK);
    if (s_hijackDesk) strip(t, eng, now, "KILOWATT", "# THE SHOW IS MINE NOW  # SQUACHY IS FINE  # PROBABLY  ", C_RED);
    else strip(t, eng, now);
}
#include "ui_signal_catch.h"   // the monitor, the file, the strap, the numbers
// A guest: the anchor reads it with the monitor over his shoulder and its
// strap along the bottom; on his second line the camera pushes through the
// monitor to the case file, holds, and pulls back out for his reaction.
void segGuest(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const Guest& g = s_guest[s_run[s_idx].arg];
    uint8_t slot = 0;
    const Line* bank; uint8_t n, id;
    if (isCamera(g.type))                    { bank = L_G_CAM;    n = sizeof(L_G_CAM) / sizeof(Line);    id = 3; }
    else if (isTracker(g.type))              { bank = L_G_TAG;    n = sizeof(L_G_TAG) / sizeof(Line);    id = 11; }
    else if (g.type == DetectionType::DRONE) { bank = L_G_DRONE;  n = sizeof(L_G_DRONE) / sizeof(Line);  id = 12; }
    else if (isHacker(g.type))               { bank = L_G_HACK;   n = sizeof(L_G_HACK) / sizeof(Line);   id = 13; }
    else if (isListen(g.type))               { bank = L_G_LISTEN; n = sizeof(L_G_LISTEN) / sizeof(Line); id = 14; }
    else                                     { bank = L_GUEST;    n = sizeof(L_GUEST) / sizeof(Line);    id = 5; }
    const Line* l = said(bank, n, id, segT, 200, slot);
    const bool regular = (g.lastSeen - g.firstSeen) >= 1800000u || g.hits > 200;
    if (l && slot == 0 && regular) l = pickLine(BANK(L_REGULAR), 15, (uint8_t)s_loop);
    // Two nights in three it comes on with something said about this kind of
    // device and no other; the third is the group's bank, or a hard fact.
    const uint8_t way = (uint8_t)((s_loop + s_run[s_idx].arg) % 3); const Todo::Talk& tk = Todo::talk(g.type);
    static char fx[110]; static Line fxLine = { 'H', fx };
    // The group's bank and the anchor's own remarks only fit the group's own
    // kinds: a skimmer is not a guy with a laptop.
    const bool grp = isCamera(g.type) || isTracker(g.type) || g.type == DetectionType::DRONE || g.type == DetectionType::HACKER || isListen(g.type);
    if (l && slot == 0 && !regular && !way && !grp) { snprintf(fx, sizeof fx, "%s", factFor(g)); l = &fxLine; }
    else if (l && slot == 0 && !regular && way) { snprintf(fx, sizeof fx, "%s", tk.in[way - 1]); l = &fxLine; }
    else
    if (l && slot == 0 && !regular && ((s_loop + s_run[s_idx].arg) & 1)) { snprintf(fx, sizeof fx, "%s", factFor(g)); l = &fxLine; }
    constexpr uint32_t IN0 = 3400, IN1 = 4100, OUT0 = 7500, OUT1 = 8200;
    const float push = ease(prog(segT, IN0, IN1)) * (1 - ease(prog(segT, OUT0, OUT1)));
    // Back out of the file, he reacts.
    static char rx[110]; static Line rxLine = { 'H', rx };
    const bool react = segT >= OUT1 && segT < OUT1 + 2500;
    if (react) {
        if (way || !grp || s_anchor == ST_SQUACHY) snprintf(rx, sizeof rx, "%s", tk.out[deckPick(2, 188, 1)]);
        else snprintf(rx, sizeof rx, "%s", voiceTurn(s_anchor, g.type, 0));
        l = &rxLine;
    }
    static char gt[110]; static Line gtLine = { 'H', gt };
    if (segT >= OUT1 + 2600 && tossLine(s_anchor, gt, sizeof gt)) l = &gtLine;
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    uint8_t no, of; storyCount(no, of);
    const uint32_t ms = s_run[s_idx].ms;
    if (push < 1) {
        ribs(t, 0, H - STRIP_H, deskPal(), now);
        const bool looking = slot == 0 && segT >= 200 && segT < 1200;
        host(t, now, segT, 5 + s_run[s_idx].arg, l && l->who == 'H', react ? VP::LAUGH : looking ? VP::LOOK_AROUND : VP::NONE);
        if (push <= 0) bandBox(t, now, false, l && l->who == 'B');
    }
    if (push <= 0) {
        // The story slides in from the left, and pushes in slowly while he reads it.
        const int sx = (int)(-(1 - out3(prog(segT, 0, 500))) * (w + 20));
        catchMonitor(t, g, now, x + sx, y, w, h, lean, false, segT < IN0 ? segT / (float)IN0 : 1.0f);
        s_talkLeft = true; say(t, l, &g, { 0, 0, 1 }); s_talkLeft = false;
        bug(t, now); live(t, now, "LIVE", C_RED);
        if (segT < IN0) catchStrap(t, segT, 400, IN0 - 450, g, no, of);
        else catchStrap(t, segT, OUT1 + 200, ms > OUT1 + 1500 ? ms - 650 : OUT1 + 900, g, no, of);
    } else if (push < 1) {
        // Through the monitor: it grows to fill the screen, with zoom streaks.
        const int fx = (int)(x * (1 - push)), fy = (int)(y * (1 - push));
        const int fw = (int)(w + (W - w) * push), fh = (int)(h + (H - STRIP_H - h) * push);
        catchMonitor(t, g, now, fx, fy, fw, fh, (int)(lean * (1 - push)), false, 1 + push * 3);
        const int cx = W / 2, cy = (H - STRIP_H) / 2;
        for (int i = 0; i < 18; i++) {
            const float a = i / 18.0f * 6.283f + 0.2f, r0 = (40 + push * 60) * K, r1 = r0 + (30 + 40 * push) * K;
            t.drawLine(cx + (int)(cosf(a) * r0), cy + (int)(sinf(a) * r0), cx + (int)(cosf(a) * r1), cy + (int)(sinf(a) * r1), mix565(C_WHITE, C_BLACK, 0.35f));
        }
    } else {
        const uint32_t fe = segT - IN1;
        caseFile(t, g, now, false, 0, 0, W, H - STRIP_H, fe);
        if (fe < 90) t.fillRect(0, 0, W, H - STRIP_H, C_WHITE);           // the flash as it lands
        // LIVE slams in, big then home
        const bool big = fe < 220;
        const int lw = tw(t, "LIVE", big ? TS + 1 : TS) + 14, lh = 8 * (big ? TS + 1 : TS) + 6;
        bar(t, 4, 8 * TS + 14, lw, lh, C_RED); if ((now / 500) & 1) t.fillCircle(9, 8 * TS + 14 + lh / 2, 2 + TS, C_WHITE);
        txt(t, 14, 8 * TS + 17, "LIVE", C_WHITE, big ? TS + 1 : TS);
    }
    strip(t, eng, now);
}
// BREAKING: the stripes and the punch, the alert card with its sirens, the
// anchor tight on a red set beside where the tag has been, what to do, and
// how it ends -- ALL CLEAR when it has gone, still developing when it hasn't.
//
// WHAT TO DO is about this device (ui_signal_todo.h): its name and picture, its
// three steps, a marker that walks down them as they are read, and one thing
// worth knowing. `out` is 0 to 1 as it all slides off for Kittens.
int todoHead(TFT_eSPI& t, const Guest& g) {
    const int bh = SY(18), ph = SY(32);
    bar(t, 0, 0, W, bh, C_YEL);
    lbl(t, SX(8), bh / 2, "WHAT TO DO", C_INK, W - SX(90), TS > 1 ? 14 : 12);
    lblR(t, W - SX(8), bh / 2, kindOf(g.type).word, C_INK, SX(80), 11);
    bar(t, 0, bh, W, ph, C_INK); bar(t, 0, bh + ph, W, 2, C_YEL);
    const int r = ph / 2 - 2, cx = SX(10) + r, cy = bh + ph / 2;
    t.fillCircle(cx, cy, r, rgb(30, 36, 66)); iconFor(t, g.type, g.title, cx, cy, r - 1);
    const int tx = cx + r + SX(8); const uint8_t c = sfFit(F_BLOCK, g.title, W - tx - SX(8), 19);
    ft(t, tx, cy - sfCap(c) / 2, g.title, C_WHITE, c);
    return bh + ph + 2;
}
// Words in a box: the biggest size that shows every one of them.
void fitWords(TFT_eSPI& t, uint8_t face, int cap, const char* s, int x, int y, int w, int h, uint16_t c) {
    for (int k = cap; ; k--) {
        char b[96]; snprintf(b, sizeof b, "%s", s); const char* ln[8];
        const uint8_t code = sf(face, k); const int LH = sfCap(code) + 3 + TS, n = wrapPx(b, code, w, ln, 8);
        bool fits = n * LH - 3 - TS <= h; for (int i = 0; i < n; i++) if (sfW(ln[i], code) > w) fits = false;
        if (!fits && k > 7) continue;
        if (!fits && face != F_NEWS) { face = F_NEWS; k = cap + 1; continue; }   // still too big: the narrow face
        const int y0 = y + (h - (n * LH - 3 - TS)) / 2;
        for (int i = 0; i < n; i++) ft(t, x, y0 + i * LH, ln[i], c, code);
        return;
    }
}
void todoCard(TFT_eSPI& t, const Guest& g, int top, uint32_t e, float out) {
    const Todo::Card& c = Todo::card(g.type, g.title);
    const int gap = SY(3), fh = SY(W > H || (W < 300 && H > W) ? 32 : 42), bot = H - STRIP_H, x0 = SX(8), bw = W - 2 * SX(8);
    if (tiny()) {   // no room for the list: a step at a time, then the fact
        const int i = std::min((int)(e / 1700), 3), y = top + 3, h = bot - y - 3, x = 4 - (int)(W * out), nw = SX(30);
        if (out >= 1.0f) return;
        bar(t, x, y, W - 8, h, i == 3 ? C_CYAN : rgb(44, 54, 100));
        if (i == 3) { lbl(t, x + 7, y + 9, "GOOD TO KNOW", C_INK, W - 30, 14); fitWords(t, F_ROUND, 24, c.fact, x + 7, y + 17, W - 22, h - 20, C_INK); return; }
        const char d[2] = { (char)('1' + i), 0 }; const uint8_t dc = sfFit(F_BLOCK, d, nw - 4, 34);
        bar(t, x, y, nw, h, C_YEL); ftC(t, x + nw / 2, y + (h - sfCap(dc)) / 2, d, C_INK, dc);
        fitWords(t, F_ROUND, 24, c.step[i], x + nw + 6, y + 3, W - 8 - nw - 12, h - 6, C_WHITE);
        return;
    }
    const int rh = (bot - top - gap - fh - 3 * gap) / 3, nb = std::min(rh, (int)SX(34));
    const int at = e < 900 ? 0 : (int)((e - 900) / 1700);   // the step being read; 3 is the fact
    for (int i = 0; i < 3; i++) {
        const float k = out3(prog(e, 60 + i * 160, 460 + i * 160)); if (k <= 0 || out >= 1.0f) continue;
        const int y = top + gap + i * (rh + gap), x = x0 - W + (int)(W * k) - (int)(W * out);
        const bool on = at == i || at > 3;
        bar(t, x, y, bw, rh, on ? rgb(44, 54, 100) : rgb(20, 26, 48)); bar(t, x, y, nb, rh, on ? C_YEL : rgb(150, 116, 20));
        const char d[2] = { (char)('1' + i), 0 }; const uint8_t dc = sfFit(F_BLOCK, d, nb - 4, 20);
        ftC(t, x + nb / 2, y + (rh - sfCap(dc)) / 2, d, C_INK, dc);
        fitWords(t, F_ROUND, 14, c.step[i], x + nb + SX(7), y + 2, bw - nb - SX(12), rh - 4, C_WHITE);
    }
    const float k = out3(prog(e, 620, 1020)); if (k <= 0 || out >= 1.0f) return;
    const int y = bot - fh + (int)((1 - k) * fh) + (int)(out * fh);
    const bool on = at >= 3;
    bar(t, 0, y, W, fh, on ? C_CYAN : rgb(10, 74, 92));
    const uint16_t ink = on ? C_INK : C_WHITE; const uint8_t kc = sf(F_SHOUT, 13); const int kw = std::max(sfW("GOOD", kc), sfW("TO KNOW", kc)), kl = sfCap(kc) + 3;
    ft(t, SX(8), y + fh / 2 - kl + 1, "GOOD", ink, kc); ft(t, SX(8), y + fh / 2 + 2, "TO KNOW", ink, kc);
    t.fillRect(SX(8) + kw + SX(5), y + SY(5), 2, fh - SY(10), ink);
    fitWords(t, F_ROUND, 12, c.fact, SX(8) + kw + SX(13), y + 2, W - SX(8) - kw - SX(20), fh - 4, ink);
}
void segBreaking(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const Guest& g = s_guest[s_run[s_idx].arg];
    const Kind kd = kindOf(g.type);
    constexpr uint32_t CARD = 2200, ANCHOR = 4800, TODO = 9000, END = 19000;
    char crawl[80]; snprintf(crawl, sizeof crawl, "# %s %s  # " SHOW_K_INFO " FOR MORE INFO  ", g.title, g.stops >= 2 ? "FOLLOWING" : "IN RANGE");
    if (segT < CARD) {
        ribs(t, 0, H - STRIP_H, deskPal(), now);
        host(t, now, 0, 7, false, VP::NONE);
        // The stripes sweep across, a globe flashes, the words punch in.
        const float k = prog(segT, 100, 1100);
        for (int i = 0; i < 8; i++) { const int sx = -W + (int)(W * 2.2f * k) - i * SX(40); bar(t, sx, 0, SX(20), H - STRIP_H, (i & 1) ? C_WHITE : C_RED); }
        if (segT > 700 && segT < 1100) dotGlobe(t, W / 2, SY(110), SY(70), now, C_WHITE, C_MUTE);
        if (segT > 1000) {
            // The red band slams open to fill the screen; its words go on over the tape.
            const float pk = out3(prog(segT, 1000, 1150));
            const int full = H - STRIP_H - SY(12), bh = (int)(full * pk), by = SY(6) + (full - bh) / 2;
            bar(t, 0, by, W, bh, C_RED);
            if (bh > SY(20)) { bar(t, 0, by + SY(4), W, SY(4), C_WHITE); bar(t, 0, by + bh - SY(8), W, SY(4), C_WHITE); }
            if (segT < 1080) bar(t, 0, by, W, bh, C_WHITE);
        }
        strip(t, eng, now, "ALERT", crawl, C_RED);
        return;
    }
    if (segT < ANCHOR) {
        // The alert card, full screen, sirens at its edges.
        t.fillRect(0, 0, W, H - STRIP_H, rgb(26, 4, 6));
        const bool on = (segT / 250) & 1;
        bar(t, 0, 0, SX(10), H - STRIP_H, on ? C_RED : rgb(58, 10, 10)); bar(t, W - SX(10), 0, SX(10), H - STRIP_H, on ? rgb(58, 10, 10) : C_RED);
        const int th = 2 + (int)(2 + 2 * sinf(segT / 120.0f));
        const int cx0 = SX(26), cy0 = SY(18), cw = W - 2 * SX(26), ch = H - STRIP_H - SY(30);
        for (int i = 0; i < th; i++) t.drawRect(cx0 - 4 - i, cy0 - 4 - i, cw + 8 + 2 * i, ch + 8 + 2 * i, C_RED);
        bar(t, cx0, cy0, cw, ch, rgb(18, 4, 6));
        const int hh = SY(26);
        bar(t, cx0, cy0, cw, hh, C_RED); plainC(t, F_SHOUT, cx0 + SX(36), cy0 + SY(4), "ALERT", SX(64), 17, C_WHITE);
        // The speaker, sounding off.
        const int spx = cx0 + cw - SX(30), spy = cy0 + hh / 2;
        t.fillRect(spx, spy - 3 * TS, 4 * TS, 6 * TS, C_WHITE); t.fillTriangle(spx + 4 * TS, spy - 3 * TS, spx + 9 * TS, spy - 7 * TS, spx + 4 * TS, spy + 3 * TS, C_WHITE);
        t.fillTriangle(spx + 4 * TS, spy + 3 * TS, spx + 9 * TS, spy - 7 * TS, spx + 9 * TS, spy + 7 * TS, C_WHITE);
        if ((segT / 200) & 1) { sideArcs(t, spx + 9 * TS, spy, 6 * TS, C_WHITE); sideArcs(t, spx + 9 * TS, spy, 10 * TS, C_WHITE); }
        const int icx = cx0 + cw / 4 + SX(4), icy = cy0 + hh + (ch - hh - SY(38)) / 2, ir = SY(40);
        waves(t, icx, icy, now, kd.c, ir, ir + SY(16));
        t.fillCircle(icx, icy, ir, rgb(10, 12, 30)); iconFor(t, g.type, g.title, icx, icy, ir - 4);
        const int fx = cx0 + cw / 2 - SX(6), fw = cx0 + cw - SX(8) - fx, fcx = fx + fw / 2;
        int fy = cy0 + hh + SY(10);
        fy += textBlock(t, F_BLOCK, fcx, fy, g.title, fw, 26, C_WHITE, 2) + SY(8);
        uint16_t sc; char st[24]; statusOf(g, now, st, sizeof st, sc);
        fy += plainC(t, F_SHOUT, fcx, fy, g.stops >= 2 ? "FOLLOWING YOU" : st, fw, 22, C_RED) + SY(8);
        char fl[32]; snprintf(fl, sizeof fl, "%luM * %d PLACE%s", (unsigned long)((g.lastSeen - g.firstSeen) / 60000u), g.stops ? g.stops : 1, g.stops > 1 ? "S" : "");
        plainC(t, F_NEWS, fcx, fy, fl, fw, 16, C_YEL);
        bar(t, cx0, cy0 + ch - SY(34), cw, SY(34), C_YEL);
        plainC(t, F_BLOCK, W / 2, cy0 + ch - SY(27), SHOW_K_INFO " FOR MORE INFO", cw - SX(12), 18, C_INK);
        tapArea(cx0, cy0, cw, ch);
        strip(t, eng, now, "ALERT", crawl, C_RED);
        return;
    }
    if (segT < TODO) {
        // The anchor, tight, on a set lit red; where it has been, beside him.
        ribs(t, 0, H - STRIP_H, PAL_LIT, now);
        uint8_t slot = 0;
        const Line* l = g.stops >= 2 ? said(BANK(L_BREAK), 4, segT, ANCHOR + 200, slot) : said(BANK(L_BREAK_NOW), 6, segT, ANCHOR + 200, slot);
        const float sc = 2.3f;
        const int hx = rightC() + SX(8), baseY = (int)(24 * K) + (int)(72 * sc * K);
        squachy(t, castHost(), hx, baseY, now, sc, l && l->who == 'H', VP::GRR);
        int x, y, w, h, lean; otsRect(x, y, w, h, lean);
        if (g.stops >= 2) {
            shearPanel(t, x, y, w, h, lean, PAL_DARK, C_PINK, now);
            const int hh = 8 * TS + 8;
            shearBand(t, x, y, w, h, lean, 2, hh, C_PINK);
            txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "WHERE IT'S BEEN", C_INK, TS);
            const int np = g.stops > 4 ? 4 : g.stops;
            int px[5], py[5];
            for (int i = 0; i <= np; i++) {
                const float u = (i + 0.5f) / (np + 1);
                px[i] = x + lean / 2 + SX(12) + (int)(u * (w - SX(24)));
                py[i] = y + hh + SY(8) + (int)(unit(g.mac[5] * 31u + i * 7u) * (h - hh - SY(26)));
            }
            const int shown = 1 + (int)(prog((segT - ANCHOR) % 3000, 0, 1500) * np);
            for (int i = 0; i < shown && i < np; i++)
                for (int k = 0; k < 10; k += 2) { const int ax = px[i] + (px[i + 1] - px[i]) * k / 10, ay = py[i] + (py[i + 1] - py[i]) * k / 10, bx = px[i] + (px[i + 1] - px[i]) * (k + 1) / 10, by2 = py[i] + (py[i + 1] - py[i]) * (k + 1) / 10; t.drawLine(ax, ay, bx, by2, C_YEL); }
            for (int i = 0; i <= np; i++) {
                const bool last = i == np;
                t.fillCircle(px[i], py[i], 3 + TS, last ? C_RED : C_WHITE);
                char lb[6]; if (last) snprintf(lb, sizeof lb, "NOW"); else snprintf(lb, sizeof lb, "%d", i + 1);
                txt(t, px[i] + 5 + TS, py[i] - 4 * TS, lb, last ? C_RED : C_MUTE, TS);
            }
            if ((now / 500) & 1) { bar(t, x, y + h + 3, w, 8 * TS + 6, C_YEL); txt(t, x + 4, y + h + 6, SHOW_K_INFO " TO SEE WHERE", C_INK, TS); }
            tapArea(x - 4, y - 4, w + lean + 8, h + 8 + 8 * TS + 8);
        } else catchMonitor(t, g, now, x, y, w, h, lean, true, prog(segT, ANCHOR, TODO));
        say(t, l, &g, { 0, 0, 1 });
        live(t, now, "BREAKING", C_RED);
        char oa[20]; const uint32_t s = (segT - ANCHOR) / 1000 + 14; snprintf(oa, sizeof oa, "ON AIR %02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
        const int ow = tw(t, oa, TS) + 10; bar(t, W - 4 - ow, 4, ow, 8 * TS + 6, C_INK); txt(t, W - ow + 1, 7, oa, C_RED, TS);
        // DEVELOPING: the strap that stays.
        const int dy = H - LOW_Y + 4, dh = LOW_Y - STRIP_H - 8;
        bar(t, 0, dy, W, dh, C_RED);
        const char* st = g.stops >= 2 ? "A TAG IS FOLLOWING THIS DEVICE" : Todo::talk(g.type).strap;
        char dv[64]; snprintf(dv, sizeof dv, "DEVELOPING * %s", st);
        const BS z = TS > 1 ? BS::MD : BS::SM;
        if (bnW(dv, z) <= W - 12) bng(t, 6, dy + (dh - bnH(z)) / 2, dv, C_WHITE, z);
        else { const char* d2 = tw(t, dv, TS) <= W - 12 ? dv : st; const uint8_t c2 = sfFit(F_NEWS, d2, W - 12, 13); ft(t, 6, dy + (dh - sfCap(c2)) / 2, d2, C_WHITE, c2); }
        strip(t, eng, now, "ALERT", crawl, C_RED);
        return;
    }
    if (segT < END) {
        // What to do about this one: its own card, then Kittens.
        t.fillRect(0, 0, W, H - STRIP_H, rgb(10, 16, 32));
        const int top = todoHead(t, g);
        constexpr uint32_t KIT = END - 3100;   // Kittens' beat, at the end
        const float kout = out3(prog(segT, KIT, KIT + 320));
        todoCard(t, g, top, segT - TODO, kout);
        // The last beat: the steps slide off and Kittens slides in, pointing
        // at you, with something to say about this device.
        if (segT >= KIT) {
            const float ki = out3(prog(segT, KIT, KIT + 350)), sc = 1.3f * K;
            const int kw = (int)(KITTENS_FRONT_W * sc);
            const char* kl = Todo::kittens(g.type, g.title, s_loop + g.mac[5]);
            kittensTalking(t, W / 2 + SX(30) + (int)((1.0f - ki) * (W / 2 + kw)), H - STRIP_H, sc, kl, (int32_t)(segT - KIT) - 300, kitPer(kl, 2300), now);
            if (tiny() ? segT > KIT + 1000 : ki > 0.9f) captionWide(t, "KITTENS", C_CYAN, kl, top + SY(20));
        }
        tapArea(0, 0, W, H - STRIP_H);
        s_knowOn = true; memcpy(s_knowMac, g.mac, 6);
        strip(t, eng, now, "ALERT", crawl, C_RED);
        return;
    }
    // How it ends.
    const bool gone = now - g.lastSeen > 90000u;
    ribs(t, 0, H - STRIP_H, gone ? PAL_CLEAR : PAL_LIT, now);
    host(t, now, 0, 9, true, gone ? VP::LAUGH : VP::GRR);
    const float k = out3(prog(segT, END, END + 400));
    const int by = H - LOW_Y + 4, bh = LOW_Y - STRIP_H - 8;
    bar(t, 0, by, (int)(W * k), bh, gone ? C_GRN : C_RED);
    const BS z = TS > 1 ? BS::MD : BS::SM;
    if (k > 0.9f) {
        const char* sl = gone ? "ALL CLEAR * IT HAS GONE" : "STILL DEVELOPING * WE'RE ON IT"; const uint16_t sc = gone ? C_INK : C_WHITE;
        if (bnW(sl, z) <= W - 12) bng(t, 6, by + (bh - bnH(z)) / 2, sl, sc, z);
        else { const uint8_t c2 = sfFit(F_NEWS, sl, W - 12, 13); ft(t, 6, by + (bh - sfCap(c2)) / 2, sl, sc, c2); }
    }
    char cap[64]; snprintf(cap, sizeof cap, "%s", gone ? "AND IT'S GONE.|I WASN'T WORRIED." : "IT'S STILL HERE.|SO ARE WE.");
    caption(t, anchorName(), anchorC(), cap);
    live(t, now, "LIVE", gone ? C_GRN : C_RED); bug(t, now);
    if (!gone) { s_knowOn = true; memcpy(s_knowMac, g.mac, 6); }
    strip(t, eng, now, gone ? "ALL CLEAR" : "ALERT", gone ? "# STORY OVER  # NOTHING FOLLOWING YOU  " : crawl, gone ? C_GRN : C_RED);
}
// LIVE ON SCENE: the toss to the field reporter, the satellite delay, the
// reporter alone in the weather with the HTP flag on his mic, FILE FOOTAGE,
// the story barging through the shot, and BACK TO YOU -- or, now and then,
// the feed breaking up and SIGNAL LOST.
void fieldAnswer(const Guest* g, char* out, size_t n) {
    if (!g) { snprintf(out, n, "%s, IT'S QUIET OUT HERE. TOO QUIET. ALSO COLD.", callName()); return; }
    snprintf(out, n, "%s, %s", callName(), Todo::talk(g->type).field);   // about this kind of device, and no other
}
void segField(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const Guest* g = s_fieldG >= 0 ? &s_guest[s_fieldG] : nullptr;
    const Place& pl = PLACES[s_fieldPlace];
    constexpr uint32_t ASK = 1300, WAIT = 2100, ANS = 3400, FILE = 5600, BUZZ = 7000, BACK = 8600, BLOCKS = 9300, LOST = 10300;
    const DetectionType icon = g ? g->type : DetectionType::DRONE;
    const uint16_t kc = g ? kindOf(g->type).c : C_CYAN;
    // Solo: the reporter alone in the weather.
    const bool file = segT >= FILE && segT < BUZZ, solo = segT >= ANS && segT < BACK && !file;
    if (file) {
        drawBg(t, Settings::Background::TERMINAL, eng, now, 0, H - STRIP_H);
        const int cx = W / 2, cy = (H - STRIP_H) / 2, r = SY(34);
        waves(t, cx, cy, now, kc, r, r + SY(30));
        t.fillCircle(cx, cy, r, rgb(10, 12, 30)); iconFor(t, icon, g ? g->title : nullptr, cx, cy, r - 4);
        const int fb = H - STRIP_H - 8 * TS - 10;
        bar(t, 0, fb, W, 8 * TS + 10, C_INK);
        bar(t, 0, fb, tw(t, "FILE FOOTAGE", TS) + 12, 8 * TS + 10, C_YEL); txt(t, 6, fb + 5, "FILE FOOTAGE", C_INK, TS);
        if (g) txtR(t, W - 8, fb + 5, g->title, C_WHITE, TS);
        tapArea(0, 0, W, H - STRIP_H);
        strip(t, eng, now);
        return;
    }
    if (solo) {
        drawBg(t, pl.bg, eng, now, 0, H - STRIP_H);
        const bool buzz = segT >= BUZZ;
        const int feet = H - LOW_Y - 2;
        squachy(t, wear(pl.outfit), W / 2, feet, now, 2.15f, !buzz && segT < FILE, buzz ? VP::LOOK_AROUND : VP::NONE);
        // The mic stand, with the flag on it.
        const int mx = W / 2 - SX(10), my = feet - SY(78);
        t.fillRect(mx, my, 2 + TS, feet - my, rgb(85, 85, 85));
        t.fillRect(mx - SX(10), my - SY(14), SX(24), SY(16), rgb(34, 34, 34)); t.fillRect(mx - SX(10), my - SY(14), SX(24), SY(3), C_PINK);
        // Where we are: a little map with the pin bouncing on him.
        const int px0 = W - SX(84), py0 = SY(28), pw = SX(78), ph = SY(52);
        bar(t, px0, py0, pw, ph, rgb(12, 26, 20)); t.drawRect(px0, py0, pw, ph, C_GRN);
        for (int i = 1; i < 4; i++) { t.drawFastVLine(px0 + i * pw / 4, py0, ph, rgb(30, 74, 50)); t.drawFastHLine(px0, py0 + i * ph / 4, pw, rgb(30, 74, 50)); }
        t.fillRect(px0 + SX(6), py0 + ph - SY(20), SX(28), SY(14), rgb(20, 64, 42));
        txt(t, px0 + SX(8), py0 + ph - SY(18), "HOME", rgb(45, 122, 82), 1);
        const int bounce = (int)(fabsf(sinf(now / 220.0f)) * 6);
        t.fillCircle(px0 + pw * 2 / 3, py0 + ph / 3 - bounce, 3 + TS, C_RED); t.fillRect(px0 + pw * 2 / 3 - 1, py0 + ph / 3 - bounce, 2, 8, C_RED);
        if (buzz) {
            // The story barges through the shot.
            const float k = prog(segT, BUZZ, BACK - 300);
            const int dx = -SX(50) + (int)((W + SX(100)) * k), dy = SY(40) + (int)(sinf(now / 150.0f) * 4);
            t.fillEllipse(dx, dy + SY(26), SX(26), SY(8), rgb(20, 24, 40));
            waves(t, dx, dy, now, kc, SY(14), SY(30));
            iconFor(t, icon, g ? g->title : nullptr, dx, dy, SY(16));
            { char sb[48]; snprintf(sb, sizeof sb, "SORRY, %s. IT'S BACK.", callName()); captionWide(t, "STATIC", C_CYAN, sb); }
        } else {
            char role[40]; snprintf(role, sizeof role, "FIELD REPORTER * %s", pl.name);
            lowerThird(t, segT, ANS + 200, "STATIC", role, "LIVE VIA SATELLITE", C_CYAN);
        }
        live(t, now, "LIVE", C_RED);
        tapArea(0, 0, W, H - STRIP_H);
        strip(t, eng, now);
        return;
    }
    // The double box: the anchor on the left, the reporter on the right.
    const int capH = captionWideH();
    const int by = SY(34), bh = H - STRIP_H - 4 - capH - 6 - by, bw = (W - SX(24)) / 2, lx = SX(8), rx = lx + bw + SX(8);
    const bool lost = s_fieldLost && segT >= LOST;
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    const bool hostTalks = segT < ASK || (lost && segT > LOST + 300);
    if (clipOn(t, lx, by, bw, bh)) { ribsIn(t, lx, lx + bw, by, by + bh, { rgb(18, 30, 106), rgb(26, 42, 136) }, now); squachy(t, castHost(), lx + bw / 2, by + bh + (int)(8 * K), now, 1.7f, hostTalks, VP::NONE); clipOff(t); }
    if (lost) t.fillRect(rx, by, bw, bh, C_BLACK);
    else if (clipOn(t, rx, by, bw, bh)) {
        drawBg(t, pl.bg, eng, now, by, by + bh);
        const bool waiting = segT >= ASK && segT < WAIT;
        squachy(t, wear(pl.outfit), rx + bw / 2, by + bh + (int)(8 * K), now, 1.7f, (segT >= WAIT && segT < ANS) || (segT >= BACK && segT < BLOCKS), waiting ? VP::LOOK_AROUND : VP::NONE);
        clipOff(t);
    }
    coverText(lx, by, W - 2 * lx, bh);
    for (int i = 0; i < 2; i++) { t.drawRect(lx - i, by - i, bw + 2 * i, bh + 2 * i, C_PINK); t.drawRect(rx - i, by - i, bw + 2 * i, bh + 2 * i, C_CYAN); }
    bar(t, lx, by + bh - 8 * TS - 6, tw(t, anchorName(), TS) + 10, 8 * TS + 6, C_INK); txt(t, lx + 5, by + bh - 8 * TS - 3, anchorName(), C_WHITE, TS);
    if (!lost) {
        bar(t, rx, by + bh - 8 * TS - 6, tw(t, "STATIC", TS) + 10, 8 * TS + 6, C_INK); txt(t, rx + 5, by + bh - 8 * TS - 3, "STATIC", C_WHITE, TS);
        const int lw = tw(t, "LIVE", TS) + 18; bar(t, rx + 4, by + 4, lw, 8 * TS + 6, C_RED); if ((now / 500) & 1) t.fillCircle(rx + 11, by + 4 + (8 * TS + 6) / 2, 3, C_WHITE); txt(t, rx + 18, by + 7, "LIVE", C_WHITE, TS);
        bar(t, rx, by + bh + 2, bw, 8 * TS + 4, C_CYAN); if (tw(t, pl.name, TS) <= bw - 8) txt(t, rx + 4, by + bh + 4, pl.name, C_INK, TS); else ft(t, rx + 4, by + bh + 4, pl.name, C_INK, sfFit(F_NEWS, pl.name, bw - 8, 10));
    } else {
        if ((now / 400) & 1) txtC(t, rx + bw / 2, by + bh / 2 - 8 * TS, "SIGNAL LOST", C_RED, TS + 1);
        char sl[32]; snprintf(sl, sizeof sl, "STATIC * %s", pl.name); txtC(t, rx + bw / 2, by + bh / 2 + 8, sl, C_MUTE, TS);
    }
    bngC(t, W / 2, SY(4), "LIVE ON SCENE", C_YEL, TS > 1 ? BS::MD : BS::SM);
    char ans[96];
    if (segT < ASK) captionWide(t, anchorName(), anchorC(), "LET'S GO LIVE TO STATIC. STATIC, WHAT ARE YOU SEEING?");
    else if (segT < WAIT) captionWide(t, "STATIC", C_CYAN, ". . .");
    else if (segT < ANS) { fieldAnswer(g, ans, sizeof ans); captionWide(t, "STATIC", C_CYAN, ans); }
    else if (lost) captionWide(t, anchorName(), anchorC(), "WE SEEM TO HAVE LOST STATIC. HE'LL BE FINE. PROBABLY.");
    else if (segT < BLOCKS || !s_fieldLost) { char bk[48]; if (s_fieldLost) snprintf(bk, sizeof bk, "BACK TO YOU, %.4s--", callName()); else snprintf(bk, sizeof bk, "BACK TO YOU, %s.", callName()); captionWide(t, "STATIC", C_CYAN, bk); }
    if (s_fieldLost && segT >= BLOCKS && segT < LOST) s_blocks = 1 + (now / 120);
    tapArea(rx, by, bw, bh);
    bug(t, now); live(t, now, "LIVE", C_RED);
    strip(t, eng, now);
}
// BY THE NUMBERS: full-screen graphics that build while the anchor talks
// from his little box in the corner. Every one says where its numbers come from.
void segNumbers(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_DARK, now);
    bng(t, SX(12), SY(6), "BY THE NUMBERS", C_YEL, TS > 1 ? BS::LG : BS::MD);
    const int ty = SY(6) + bnH(TS > 1 ? BS::LG : BS::MD) + 4;
    bar(t, SX(12), ty, boxL() - SX(20), 2, C_YEL);
    // The counts.
    uint8_t trk = 0, cam = 0, drn = 0, oth = 0; DetectionType othT = DetectionType::META; int rs = 0, rn = 0;
    uint8_t chan[15] = { 0 };
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        if (isTracker(d->type)) trk++; else if (isCamera(d->type)) cam++; else if (d->type == DetectionType::DRONE) drn++; else { oth++; othT = d->type; }
        if (d->channel >= 1 && d->channel <= 14) chan[d->channel]++;
        rs += d->rssi; rn++;
    }
    // The last hour, in twelve five-minute buckets, straight from the log.
    int hist[12]; bool trend = now > 900000u;
    for (int b = 0; b < 12; b++) {
        const uint32_t end = now - (uint32_t)(11 - b) * 300000u, start = end > 300000u ? end - 300000u : 0;
        int c = 0; for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && d->firstSeen <= end && d->lastSeen >= start) c++; }
        hist[b] = c;
    }
    uint8_t stage = (uint8_t)(segT / 2400); if (stage > 4) stage = 4;
    if (stage == 3 && !trend) stage = 4;
    const uint32_t tt = segT - stage * 2400u;
    const int top = ty + 8, bot = H - STRIP_H - 4 - (tiny() ? 0 : captionWideH() + 4 + 8 * TS + 4);
    char line[96]; line[0] = 0;
    if (stage == 0) {
        const int n = (int)(s_facts.k * out3(prog(tt, 200, 1400)));
        char num[8]; snprintf(num, sizeof num, "%d", n);
        const uint8_t sz = (uint8_t)(6 * TS);
        txtC(t, W / 2, top + SY(6), num, C_WHITE, sz);
        const float k = out3(prog(tt, 900, 1300));
        const int lw = (int)(SX(170) * k), ly = top + SY(6) + 8 * sz + SY(8);
        bar(t, W / 2 - lw / 2, ly, lw, SY(22), C_PINK);
        if (k > 0.9f) lblC(t, W / 2, ly + SY(11), "DEVICES ON THE LOG", C_INK, lw - 8, 14);
        snprintf(line, sizeof line, "%d OF THEM. I COUNTED. TWICE.", s_facts.k);
    } else if (stage == 1) {
        struct Row { DetectionType ty; const char* name; uint8_t v; uint16_t c; };
        const Row rows[4] = { { DetectionType::AIRTAG, "TRACKERS", trk, C_PINK }, { DetectionType::CAMERA, "CAMERAS", cam, C_ORANGE }, { DetectionType::DRONE, "DRONES", drn, C_CYAN }, { othT, "GADGETS", oth, C_GRN } };
        uint8_t mx = 1; for (int i = 0; i < 4; i++) if (rows[i].v > mx) mx = rows[i].v;
        const int rh = (bot - top) / 4, bx = SX(130), bwMax = boxL() - bx - SX(26);
        for (int i = 0; i < 4; i++) {
            const int y = top + i * rh; const float k = out3(prog(tt, 200 + i * 350, 700 + i * 350));
            iconIn(t, rows[i].ty, SX(24), y + rh / 2, rh / 2 - 3);
            lbl(t, SX(44), y + rh / 2, rows[i].name, C_WHITE, SX(70), 14);
            const int bw = (int)(bwMax * rows[i].v / mx * k);
            bar(t, bx, y + rh / 2 - SY(7), bw > 2 ? bw : 2, SY(14), rows[i].c);
            if (k > 0.95f) { char v[6]; snprintf(v, sizeof v, "%d", rows[i].v); txt(t, bx + bw + 6, y + rh / 2 - 4 * TS, v, rows[i].c, TS); }
        }
        if (cam) snprintf(line, sizeof line, "%d CAMERA%s. SMILE. OR DON'T.", cam, cam == 1 ? "" : "S");
        else if (trk) snprintf(line, sizeof line, "%d TRACKER%s. CHECK YOUR BAG.", trk, trk == 1 ? "" : "S");
        else snprintf(line, sizeof line, "MOSTLY GADGETS. NOBODY PANIC.");
    } else if (stage == 2) {
        const int r = (bot - top) / 2 - 4, cx = W / 2 - SX(78), cy = top + (bot - top) / 2;   // the legend stays left of the corner box
        t.fillCircle(cx, cy, r, rgb(8, 20, 14));
        roomRadar(t, eng, now, cx, cy, r);
        const int lx = cx + r + SX(16);
        const uint16_t lc[3] = { C_PINK, C_ORANGE, C_CYAN }; const char* ln[3] = { "TAGS", "CAMERAS", "DRONES" };
        for (int i = 0; i < 3; i++) { t.fillCircle(lx, top + SY(14) + i * SY(22), 2 + TS, lc[i]); txt(t, lx + 8, top + SY(14) + i * SY(22) - 4 * TS, ln[i], lc[i], TS); }
        lbl(t, lx - 4, top + SY(14) + 3 * SY(22), "YOU: MIDDLE", C_WHITE, W - lx, 11);
        const int avg = rn ? rs / rn : -90;
        snprintf(line, sizeof line, "%s", avg > -70 ? "MOST OF IT IS CLOSE. OF COURSE IT IS." : "EVERYTHING'S FAR AWAY. GOOD.");
    } else if (stage == 3) {
        const int gx = SX(30), gw = boxL() - SX(8) - gx, gy = top, gh = bot - top - 8 * TS - 6;
        bar(t, gx, gy, gw, gh, rgb(10, 9, 32));
        for (int k = 1; k < 4; k++) t.drawFastHLine(gx, gy + k * gh / 4, gw, rgb(29, 26, 68));
        int mn = 255, mx = 0; for (int b = 0; b < 12; b++) { if (hist[b] < mn) mn = hist[b]; if (hist[b] > mx) mx = hist[b]; }
        if (mx == mn) mx = mn + 1;
        const float k = prog(tt, 100, 1500);
        for (int b = 0; b < 11; b++) {
            if ((float)(b + 1) / 11 > k) break;
            const int x0 = gx + 4 + b * (gw - 8) / 11, x1 = gx + 4 + (b + 1) * (gw - 8) / 11;
            const int y0 = gy + gh - 4 - (hist[b] - mn) * (gh - 8) / (mx - mn), y1 = gy + gh - 4 - (hist[b + 1] - mn) * (gh - 8) / (mx - mn);
            t.drawLine(x0, y0, x1, y1, C_CYAN); t.drawLine(x0, y0 + 1, x1, y1 + 1, C_CYAN);
        }
        const int first = hist[0] ? hist[0] : 1, pct = (hist[11] - hist[0]) * 100 / first;
        if (k >= 1) { char up[20]; snprintf(up, sizeof up, "%s %d%%", pct >= 0 ? "UP" : "DOWN", pct >= 0 ? pct : -pct); txtR(t, gx + gw - 6, gy + 6, up, pct >= 0 ? C_GRN : C_PINK, TS + 1); }
        lbl(t, gx, gy + gh + SY(10), "LAST HOUR", C_MUTE, gw);
        snprintf(line, sizeof line, "%s", pct > 5 ? "BUSIER THAN AN HOUR AGO. NOBODY TELLS ME WHY." : pct < -5 ? "QUIETER THAN AN HOUR AGO. I'LL TAKE IT." : "SAME AS AN HOUR AGO. STEADY.");
    } else {
        // The podium: the busiest WiFi channels, gold, silver, bronze.
        uint8_t best[3] = { 0, 0, 0 };
        for (uint8_t c = 1; c <= 14; c++) { if (chan[c] > chan[best[0]]) { best[2] = best[1]; best[1] = best[0]; best[0] = c; } else if (chan[c] > chan[best[1]]) { best[2] = best[1]; best[1] = c; } else if (chan[c] > chan[best[2]]) best[2] = c; }
        lblC(t, W / 2, top + 4, "BUSIEST CHANNELS", C_WHITE, W - SX(40), 14);
        const int base = bot, maxH = bot - top - 8 * (TS + 1) - 8 * (TS + 1) - SY(22);
        const int px[3] = { W / 2, W / 2 - SX(68), W / 2 + SX(68) }, ph[3] = { maxH, maxH * 7 / 10, maxH / 2 };
        const uint16_t pc[3] = { rgb(255, 210, 63), rgb(192, 199, 214), rgb(205, 127, 50) };
        const char* const pl[3] = { "1ST", "2ND", "3RD" };
        for (int i = 0; i < 3; i++) {
            const float k = out3(prog(tt, 200 + i * 300, 700 + i * 300)); const int h = (int)(ph[i] * k);
            bar(t, px[i] - SX(30), base - h, SX(60), h, pc[i]);
            if (k > 0.9f) {
                lblC(t, px[i], base - h + SY(10), pl[i], C_INK, SX(56), 14);
                char cl[8]; if (best[i] && chan[best[i]]) snprintf(cl, sizeof cl, "CH %d", best[i]); else snprintf(cl, sizeof cl, "--");
                lblC(t, px[i], base - h - 4 * (TS + 1) - 4, cl, C_WHITE, SX(64), 16);
            }
        }
        snprintf(line, sizeof line, "CHANNEL %d WINS AGAIN. NOBODY IS SURPRISED.", best[0] ? best[0] : s_facts.c);
    }
    if (!tiny()) lblR(t, W - SX(8), bot + SY(9), "THIS DEVICE * LAST 30 MIN", C_MUTE, W - SX(16), 10);
    // The anchor in the corner, talking over it.
    staffBox(t, s_anchor, now, ((segT / 170) & 1) && (segT % 2400) > 200);
    if (!tiny() || tt > 1300) captionWide(t, anchorName(), anchorC(), line);   // the smallest panel: the picture, then the words
    strip(t, eng, now);
}
void segBumper(TFT_eSPI& t, uint32_t now, uint32_t segT, bool back) {
    (void)segT;
    ribs(t, 0, H, PAL_PURP, now);
    bar(t, 0, H / 2 - SY(50), W, SY(100), C_INK); bar(t, 0, H / 2 - SY(50), W, 3, C_PINK); bar(t, 0, H / 2 + SY(47), W, 3, C_CYAN);
    bigC(t, F_SHOUT, W / 2, H / 2 - SY(40), "HACK THE PLANET!", W - SX(20), 38, C_PINK, C_INK, rgb(0, 40, 110), 2);
    static const char* const AWAY[] = { "WE'LL BE RIGHT BACK", "DON'T TOUCH THAT DIAL. IT'S A SCREEN.", "BACK IN 6 SECONDS. COUNT THEM.", "STAY TUNED. IT'S NOT LIKE YOU'RE BUSY." };
    static const char* const BACK[] = { "AND WE'RE BACK", "WE NEVER LEFT", "STILL ON. STILL WATCHING.", "AND... ACTION" };
    lblC(t, W / 2, H / 2 + SY(28), back ? BACK[(s_loop + s_idx) % 4] : AWAY[(s_loop + s_idx) % 4], C_WHITE, W - 20, 14);
    if (back) squachy(t, CAST_BAND, W - SX(50), H - 2, now, 1.25f, false, VP::NONE, true);
}

// ---- the commercials -----------------------------------------------------------------
// The thing being sold: a can, a box, or (for the hat people) a hat.
#include "ui_signal_props.h"
// ---- the spokespets ----
// Whether the viewer has earned this pet. The ones not yet earned still get
// the part, as a shadow, and the line becomes an invitation.
bool s_petsAll = false;   // the emulator's films: every pet as if earned
bool petEarned(uint8_t p) {
    if (s_petsAll) return true;
    switch ((Squachy::PetId)p) {
        case Squachy::PetId::SHAGGY: case Squachy::PetId::YETI: return Squachy::petUnlocked();
        case Squachy::PetId::CLIPPY:  return Squachy::clippyUnlocked();
        case Squachy::PetId::TOASTER: return Squachy::toasterUnlocked();
        case Squachy::PetId::BALL:    return Squachy::ballUnlocked();
        case Squachy::PetId::MEATY:   return Squachy::meatyUnlocked();
        case Squachy::PetId::MOTHMAN: return Squachy::mothmanUnlocked();
        default: return false;
    }
}
// The pet's word: a small white box above it, the tail down to it.
void petSay(TFT_eSPI& t, int cx, int bottom, int maxW, const char* line) {
    const uint8_t code = sf(F_ROUND, 11); char b[48]; snprintf(b, sizeof b, "%s", line); const char* ln[5];
    const int nl = wrapPx(b, code, maxW - 10, ln, 5);
    int bw = 0; for (int i = 0; i < nl; i++) { const int w = sfW(ln[i], code); if (w > bw) bw = w; }
    bw += 12; const int bh = nl * sfLine(code) + SY(8);
    int x = cx - bw / 2; if (x < 2) x = 2; if (x + bw > W - 2) x = W - 2 - bw;
    const int y = bottom - bh - 7;
    t.fillRoundRect(x, y, bw, bh, 4, C_WHITE); t.drawRoundRect(x, y, bw, bh, 4, C_INK);
    t.fillTriangle(cx - 5, y + bh - 1, cx + 5, y + bh - 1, cx, y + bh + 6, C_WHITE);
    coverText(x, y, bw, bh + 6);
    for (int i = 0; i < nl; i++) ftC(t, x + bw / 2, y + SY(4) + i * sfLine(code), ln[i], C_INK, code);
}
// The ad's pet, feet on (cx, by), k times its own size. Its top comes back
// so the line can sit over it.
int spokespet(TFT_eSPI& t, uint8_t ai, int cx, int by, int k, uint32_t now, bool talking) {
    if (ai >= ADS_N) return by;
    const bool ok = petEarned(AD_PET[ai].pet);
    coverText(cx - 40 * k / 2, by - 48 * k, 40 * k, 48 * k);   // the cameo is 46k tall: 60k reached up into the phone number on the 3.5"
    int top = by - 46 * k;
    if (!Pet::drawCameo(t, AD_PET[ai].pet, cx, by, k, now, talking, !ok, &top)) return by;
    if (!ok) plainC(t, F_SHOUT, cx, (top + by) / 2 - SY(10), "?", SY(30), 20, C_YEL);
    return top;   // where its head is, for the line over it
}
const char* petLine(uint8_t ai) { return ai < ADS_N && petEarned(AD_PET[ai].pet) ? AD_PET[ai].line : "UNLOCK ME*"; }
// ---- the commercials' furniture ----
// Squachy's size in a commercial: two thirds of the screen tall.
constexpr float AD_SC = 2.8f;
// A line of a show face, centred, as big as fits, loud. Returns its cap height.
int bigC(TFT_eSPI& t, uint8_t face, int cx, int y, const char* s, int maxW, int capPx, uint16_t c, uint16_t o, uint16_t drop, int depth = 2) {
    uint8_t code = sf(face, capPx);
    while (((code - 16) & 7) > 0 && sfW(s, code) > maxW) code--;
    ftLoud(t, cx - sfW(s, code) / 2, y, s, c, o, drop, code, depth);
    return sfCap(code);
}
// A plain line of a show face, centred, as big as fits. Returns its line height.
int plainC(TFT_eSPI& t, uint8_t face, int cx, int y, const char* s, int maxW, int capPx, uint16_t c) {
    uint8_t code = sf(face, capPx);
    while (((code - 16) & 7) > 0 && sfW(s, code) > maxW) code--;
    ftC(t, cx, y, s, c, code);
    return sfLine(code);
}
// Words wrapped to a width in a show face; '|' forces a break. Returns how many lines.
int wrapPx(char* buf, uint8_t code, int maxW, const char** ln, int maxN) {
    for (char* p = buf; *p; p++) if (*p == '|') *p = '\n';
    int n = 0; char* start = buf;
    while (*start && n < maxN) {
        char* end = start; char* lastSp = nullptr; char save;
        while (*end && *end != '\n') {
            save = end[1]; end[1] = 0; const int w = sfW(start, code); end[1] = save;
            if (w > maxW && lastSp) break;
            if (*end == ' ') lastSp = end;
            end++;
        }
        if (*end && *end != '\n' && lastSp) end = lastSp;
        const bool more = *end != 0; *end = 0; ln[n++] = start;
        start = more ? end + 1 : end;
        while (*start == ' ') start++;
    }
    return n;
}
// A block of wrapped words, centred under cx.
int textBlock(TFT_eSPI& t, uint8_t face, int cx, int y, const char* s, int maxW, int capPx, uint16_t c, int maxN) {
    char b[96]; snprintf(b, sizeof b, "%s", s); const char* ln[6];
    uint8_t code = sf(face, capPx);
    int mx = maxN > 4 ? 4 : maxN;
    // Every word shows: when they need more lines than there are, the type steps down.
    for (; ((code - 16) & 7) > 0; code--) { char p[96]; snprintf(p, sizeof p, "%s", s); const char* q[8]; const int need = wrapPx(p, code, maxW, q, 8); bool wide = false; for (int i = 0; i < need; i++) if (sfW(q[i], code) > maxW) wide = true; if (need <= mx && !wide) break; }
    { char p[96]; snprintf(p, sizeof p, "%s", s); const char* q[6]; mx = std::max(mx, wrapPx(p, code, maxW, q, 6)); }   // the smallest type and still more lines: it gets them
    int n = wrapPx(b, code, maxW, ln, mx);
    // a narrow panel wraps to more lines than the caller counted on: step down until the block ends on the screen
    while (((code - 16) & 7) > 0 && y + n * sfLine(code) > H - 2) { code--; snprintf(b, sizeof b, "%s", s); n = wrapPx(b, code, maxW, ln, mx); }
    if (n > 1) {
        // Even the lines out, so no word is left on its own at the bottom.
        int best = maxW;
        for (int w = maxW - 6; w >= maxW * 55 / 100; w -= 6) {
            char p2[96]; snprintf(p2, sizeof p2, "%s", s); const char* q[7];
            if (wrapPx(p2, code, w, q, mx + 1) != n) break;   // one more than it may have, or a dropped word looks like a fit
            best = w;
        }
        snprintf(b, sizeof b, "%s", s); n = wrapPx(b, code, best, ln, mx);
    }
    for (int i = 0; i < n; i++) ftC(t, cx, y + i * sfLine(code), ln[i], c, code);
    return n * sfLine(code);
}
// A cone of light from above, every other row, so the set shows through.
void beam(TFT_eSPI& t, int x0, int y0, int x1, int y1, int w0, int w1, uint16_t c) {
    if (y1 <= y0) return;
    for (int y = y0; y < y1; y += 3) {
        const float f = (float)(y - y0) / (y1 - y0); const int cx = x0 + (int)((x1 - x0) * f), hw = (int)(w0 + (w1 - w0) * f) / 2;
        t.drawFastHLine(cx - hw, y, 2 * hw, c);
    }
}
// The pedestal a product stands on: a lit drum.
void pedestal(TFT_eSPI& t, int cx, int top, int w, int h, uint16_t c) {
    const int ry = w / 10 + 1;
    t.fillEllipse(cx, top + h, w / 2, ry, tone(c, -0.55f));
    cylSide(t, cx - w / 2, w, top, top + h, c, 0.45f);
    t.fillEllipse(cx, top, w / 2, ry, tone(c, 0.3f));
    t.drawFastHLine(cx - w / 2 + 2, top + 2, w - 4, tone(c, 0.6f));
}
// A sunburst of stripes turning behind a word card.
void rays(TFT_eSPI& t, int cx, int cy, uint16_t a, uint16_t b, float rot) {
    t.fillRect(0, 0, W, H, a);
    const int r = W + H;
    for (int i = 0; i < 12; i++) {
        const float a0 = rot + i * 0.5236f, a1 = a0 + 0.2618f;
        t.fillTriangle(cx, cy, cx + (int)(cosf(a0) * r), cy + (int)(sinf(a0) * r), cx + (int)(cosf(a1) * r), cy + (int)(sinf(a1) * r), b);
    }
}
// Speed lines going past.
void speed(TFT_eSPI& t, uint32_t now, int n, int y0, int y1, uint16_t c) {
    for (int i = 0; i < n; i++) t.fillRect((int)((now * 2 + i * 70) % (uint32_t)(W + 80)) - 80, y0 + (int)(unit(i * 7 + now / 700) * (y1 - y0)), SX(30 + (i % 3) * 14), 2, c);
}
// The phone number on its strip, blinking, the operators standing by.
void phoneBar(TFT_eSPI& t, const Ad& ad, uint32_t now, bool blink) {
    const int ph = SY(26), y = H - ph;
    bar(t, 0, y, W, ph, rgb(26, 12, 64)); bar(t, 0, y, W, 2, C_YEL);
    const char* num = ad.phone ? ad.phone : "1-800-SQUACHY";
    const uint16_t c = blink && ((now / 300) & 1) ? C_WHITE : C_YEL;
    const uint8_t code = sfFit(F_SHOUT, num, W * 62 / 100, 18);
    ftShadow(t, 8, y + (ph - sfCap(code)) / 2, num, c, rgb(120, 0, 0), code, 1);
    const char* sb = ((now / 700) & 1) ? "OPERATORS" : "STANDING BY";
    const uint8_t sc = sf(F_NEWS, 10);
    ftR(t, W - 8, y + (ph - sfCap(sc)) / 2, sb, C_CYAN, sc);
}
// The price, old and struck, then new and dropped in.
void priceCard(TFT_eSPI& t, const Ad& ad, int x, int y, int w, int h, uint32_t tt, uint32_t now) {
    char p0[24], p1[24]; piece(ad.a, 0, p0, sizeof p0); piece(ad.a, 1, p1, sizeof p1);
    bar(t, x, y, w, h, C_INK); t.drawRect(x, y, w, h, C_YEL); bar(t, x, y + h, w, SY(15), C_RED);
    const uint8_t oc = sfFit(F_NEWS, p0, w / 2, 16);
    ft(t, x + 6, y + 5, p0, C_MUTE, oc);
    const float k = prog(tt, 200, 500); if (k > 0) t.drawLine(x + 4, y + 5 + sfCap(oc), x + 4 + (int)((sfW(p0, oc) + 4) * k), y + 3, C_RED), t.drawLine(x + 4, y + 6 + sfCap(oc), x + 4 + (int)((sfW(p0, oc) + 4) * k), y + 4, C_RED);
    int cap = 26; while (cap > 10 && sfCap(sf(F_SHOUT, cap)) > h - 11 - sfCap(oc) && sfW(p0, oc) + sfW(p1, sf(F_SHOUT, cap)) + 20 > w) cap--;
    const uint8_t nc = sfFit(F_SHOUT, p1, w - 12, cap), shc = sf(F_NEWS, 8);
    if (sfW("PLUS S&H", shc) + sfW(p1, nc) + 18 <= w) ft(t, x + 6, y + h - SY(11), "PLUS S&H", C_MUTE, shc);
    else ftR(t, x + w - 6, y + 4, "PLUS S&H", C_MUTE, shc);   // a narrow card: up beside the old price
    if (tt > 600) {
        const float d = out3(prog(tt, 600, 900));
        ftLoud(t, x + w - 6 - sfW(p1, nc), y + h - 4 - sfCap(nc) - (int)((1 - d) * SY(40)), p1, C_YEL, C_INK, rgb(150, 0, 0), nc, 2);
    }
    char cl[28]; snprintf(cl, sizeof cl, "CALL IN THE NEXT 0:%02u", (unsigned)(59 - (now / 1000) % 60));
    ftC(t, x + w / 2, y + h + (SY(15) - sfCap(sf(F_NEWS, 9))) / 2, cl, C_WHITE, sf(F_NEWS, 9));
}

// The fine print along the bottom of an ad.
void adFine(TFT_eSPI& t, const char* s) {
    const int bh = std::max((int)SY(16), 13); bar(t, 0, H - bh, W, bh, C_INK);
    plainC(t, F_NEWS, W / 2, H - std::max((int)SY(13), 10), s, W - 8, 9, C_MUTE);
}
// Words in the middle of a burst: as many lines as they need, as big as fits.
void blockMid(TFT_eSPI& t, uint8_t face, int cx, int cy, const char* s, int w, int h, int cap, uint16_t c) {
    for (int k = cap; ; k--) {
        char b[96]; snprintf(b, sizeof b, "%s", s); const char* ln[8]; const uint8_t code = sf(face, k); const int LH = sfCap(code) + 3 * TS, n = wrapPx(b, code, w, ln, 8);
        bool fits = n * LH <= h; for (int i = 0; i < n; i++) if (sfW(ln[i], code) > w) fits = false;
        if (!fits && k > 7) continue;
        if (!fits && face != F_NEWS) { face = F_NEWS; k = cap + 1; continue; }   // still too big: the narrow face
        for (int i = 0; i < n; i++) ftC(t, cx, cy - (n * LH - 3 * TS) / 2 + i * LH, ln[i], c, code);
        return;
    }
}
// Where each local ad's real customer* sits: the ad's own place, not an office.
void localPlace(TFT_eSPI& t, int8_t outfit, uint8_t ai, uint32_t now) {
    auto wash = [&](uint16_t a, uint16_t b) { for (int y = 0; y < H; y += 2) t.fillRect(0, y, W, 2, mix565(a, b, (float)y / H)); };
    if (outfit == O_SHARK) {   // the office is under water
        wash(rgb(20, 120, 170), rgb(4, 30, 70));
        for (int i = 0; i < 5; i++) for (int y = SY(150); y < H; y += 3) t.fillRect(SX(8 + i * 34) + (int)(sinf(y / 14.0f + now / 500.0f + i) * SX(4)), y, 2 + TS, 3, rgb(30, 130, 80));
        for (int i = 0; i < 14; i++) t.drawCircle((int)(unit(i * 5 + 2) * W), H - (int)((now / (14 + i % 5) + i * 60) % (uint32_t)(H + 10)), 2 + (i % 3) * TS, rgb(170, 220, 240));
        bar(t, SX(124), SY(12), SX(54), std::max((int)SY(34), 26), C_WHITE); plainC(t, F_NEWS, SX(151), SY(16), "DAYS DRY", SX(50), 9, C_INK); plainC(t, F_BLOCK, SX(151), std::max((int)SY(29), SY(16) + 11), "0", SX(40), 13, C_RED);
    } else if (outfit == O_PLUMBER) {   // the bathroom, and the leak
        t.fillRect(0, 0, W, H, rgb(196, 224, 226));
        for (int y = 0; y < H; y += SY(20)) t.drawFastHLine(0, y, W, rgb(160, 196, 200));
        for (int x = 0; x < W; x += SX(20)) t.drawFastVLine(x, 0, H, rgb(160, 196, 200));
        bar(t, SX(20), 0, SX(16), SY(64), rgb(60, 160, 70)); bar(t, SX(16), SY(56), SX(24), SY(12), rgb(80, 190, 90));
        for (int i = 0; i < 3; i++) t.fillCircle(SX(28), SY(72) + (int)((now / 6 + i * 55) % (uint32_t)SY(150)), 2 + TS, rgb(60, 140, 220));
        bar(t, 0, H - SY(34), W, SY(34), rgb(90, 160, 220)); for (int x = 0; x < W; x += SX(16)) t.fillCircle(x + (int)(sinf(now / 300.0f) * 4), H - SY(33), SX(8), rgb(90, 160, 220));
    } else if (outfit == O_CAPTAIN) {   // the island. still
        wash(rgb(250, 170, 90), rgb(255, 220, 150));
        t.fillCircle(SX(150), SY(40), SY(20), rgb(255, 240, 180)); t.fillRect(0, SY(128), W, H - SY(128), rgb(40, 130, 170)); t.fillEllipse(SX(86), H - SY(8), SX(120), SY(44), rgb(230, 200, 130));
        for (int y = SY(60); y < SY(190); y++) t.fillRect(SX(20) + (int)(sinf(y / 60.0f) * SX(8)), y, SX(7), 1, rgb(120, 80, 40));
        for (int i = 0; i < 5; i++) for (int d = 0; d < 3; d++) t.drawLine(SX(28), SY(60) + d, SX(28) + (int)(cosf(i * 0.8f - 0.2f) * SX(34)), SY(56) + (int)(sinf(i * 0.8f - 0.2f) * SY(14)) + SY(6) + d, rgb(40, 130, 60));
        for (int i = 0; i < 12; i++) t.drawLine(SX(118 + (i % 6) * 6), SY(140 + (i / 6) * 14), SX(118 + (i % 6) * 6), SY(149 + (i / 6) * 14), C_INK);   // the days, counted
    } else if (outfit == O_TANOOKI) {   // the woods, and the last customer
        wash(rgb(60, 100, 70), rgb(24, 44, 34));
        for (int i = 0; i < 7; i++) { const int x = SX(10 + i * 48); bar(t, x, 0, SX(12), H, rgb(60, 44, 30)); }
        t.fillEllipse(SX(28), H - SY(18), SX(26), SY(8), rgb(110, 110, 116)); bar(t, SX(14), SY(140), SX(28), SY(80), rgb(140, 140, 146)); t.fillCircle(SX(28), SY(134), SX(15), rgb(150, 150, 156)); t.fillCircle(SX(23), SY(132), 1 + TS, C_INK); t.fillCircle(SX(33), SY(132), 1 + TS, C_INK);
        for (int i = 0; i < 8; i++) t.fillRect((int)(unit(i * 3) * W) + (int)(sinf(now / 400.0f + i) * SX(12)), (int)((now / 18 + i * 40) % (uint32_t)H), 3 * TS, 2 * TS, rgb(210, 130, 40));
    } else if (outfit == O_PARKA) {   // it's snowing. inside
        wash(rgb(180, 206, 226), rgb(110, 140, 170));
        bar(t, SX(16), SY(18), SX(52), SY(44), rgb(90, 70, 50)); bar(t, SX(20), SY(22), SX(44), SY(36), rgb(210, 236, 250)); bar(t, SX(41), SY(22), 2, SY(36), rgb(90, 70, 50));
        for (int i = 0; i < 9; i++) { const int x = SX(6 + i * 36); t.fillTriangle(x, 0, x + SX(12), 0, x + SX(6), SY(16 + (i % 3) * 8), C_WHITE); }
        for (int i = 0; i < 40; i++) t.fillRect((int)(unit(i * 7) * W), (int)((now / 12 + i * 37) % (uint32_t)H), 1 + TS, 1 + TS, C_WHITE);
        t.fillEllipse(W / 2, H - SY(6), W * 6 / 10, SY(30), C_WHITE);
    } else if (outfit == O_SHADOW) {   // the squad room; the evidence shelf is empty
        wash(rgb(96, 84, 60), rgb(44, 38, 30));
        for (int y = SY(14); y < SY(70); y += SY(7)) bar(t, SX(12), y, SX(60), SY(4), rgb(220, 200, 140));
        bar(t, SX(96), SY(14), SX(70), SY(46), rgb(130, 90, 50)); plainC(t, F_BLOCK, SX(131), SY(18), "EVIDENCE", SX(64), 8, C_WHITE); bar(t, SX(100), SY(46), SX(62), 2, rgb(200, 160, 110));
        for (int i = 0; i < 9; i++) t.fillRect(SX(106 + i * 6), SY(43 - (i % 2)), 1 + TS, 1 + TS, rgb(230, 200, 140));   // crumbs
    } else {   // the porch, at night, with help
        wash(rgb(20, 18, 50), rgb(50, 34, 70));
        t.fillCircle(SX(150), SY(30), SY(14), rgb(240, 236, 200)); bar(t, 0, H - SY(40), W, SY(40), rgb(110, 78, 50)); for (int x = 0; x < W; x += SX(26)) t.drawFastVLine(x, H - SY(40), SY(40), rgb(70, 48, 30));
        for (int y = 0; y < SY(170); y += 2) { const int x = SX(22) + (int)(sinf(y / 26.0f + now / 500.0f) * SX(12)), r = SX(10) - y * SX(6) / SY(170); bar(t, x - r / 2, y, r, 2, rgb(150, 70, 190)); if ((y / SY(10)) % 2 == 0) t.fillRect(x + r / 2 - 2, y, 2, 2, rgb(240, 180, 250)); }
    }
}

// ---- the infomercial ----
#include "ui_signal_sig.h"   // every ad's own scene
void adInfo(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint32_t now, uint32_t e) {
    const uint8_t ai = (uint8_t)(&ad - ADS); const AdStyle& st = AD_STYLE[ai];
    const int phH = SY(26);
    if (e < 3200) {
        // The problem, asked of a grey, sad man; then the answer walks in.
        t.fillRect(0, 0, W, H, rgb(58, 58, 68));
        for (int y = 0; y < H; y += 3) t.drawFastHLine(0, y, W, rgb(50, 50, 60));
        if (e < 1300) {
            squachy(t, wear(O_PLAIN), W / 2, H - SY(36), now, AD_SC, false, VP::SAD);
            s_greyX0 = 0; s_greyX1 = W;
            bar(t, 0, H - SY(30), W, SY(30), C_INK);
            textBlock(t, F_SHOUT, W / 2, H - SY(27), ad.b, W - 16, 14, C_WHITE, 2);
            bigC(t, F_NEWS, W / 2, SY(10), "SOUND FAMILIAR?", W - 20, 18, C_MUTE, C_INK, C_BLACK, 1);
            return;
        }
        const float k = out3(prog(e, 1300, 1700));
        const int split = W / 2 + (int)((1 - k) * W / 2);
        ribsIn(t, split, W, 0, H, ad.pal, now);
        // The panel pushes him over, and the answer rides in on it: neither one
        // is ever in a new place without having crossed to it.
        squachy(t, wear(O_PLAIN), split / 2, H - SY(36), now, AD_SC, false, VP::SAD);
        s_greyX0 = 0; s_greyX1 = split;
        const int ride = split - W / 2;
        squachy(t, wear(ad.outfit), W * 3 / 4 - SX(12) + ride, H - SY(36), now, AD_SC, true, VP::CHEER);
        if (k > 0.6f) adProp(t, ai, W - std::max((int)SX(26), (int)SY(25)) + ride, H - SY(34), SY(46), now);
        bar(t, split - 2, 0, 4, H, C_WHITE);
        bigC(t, F_SHOUT, W / 4, SY(8), "BEFORE", W / 2 - 10, 18, C_MUTE, C_INK, C_BLACK, 1);
        if (k > 0.6f) bigC(t, F_SHOUT, W * 3 / 4, SY(8), "AFTER", W / 2 - 10, 18, C_YEL, C_INK, rgb(150, 0, 0), 2);
        bar(t, 0, H - SY(32), W, SY(32), C_INK);
        textBlock(t, F_SHOUT, W / 2, H - SY(29), ad.b, W - 16, 12, C_WHITE, 2);
        return;
    }
    if (e < 10000) {
        const uint32_t tt = e - 3200;
        if (tt < 160) { snow(t); return; }   // a cut: he is about to be on the other side of the screen
        drawBg(t, ad.bg, eng, now, 0, H);
        // The product, lit, on its drum.
        const int pcx = SX(232), ptop = SY(122), ph = SY(66) + (int)(sinf(now / 400.0f) * 2);
        beam(t, pcx - SX(40), 0, pcx, ptop, SX(10), SX(92), tone(st.accent, -0.6f));
        pedestal(t, pcx, ptop, SX(76), SY(16), rgb(150, 150, 178));
        adProp(t, ai, pcx, ptop, ph, now);
        squachy(t, wear(ad.outfit), SX(74), H - phH - SY(4), now, AD_SC * 0.86f, true, VP::POINT);
        // The name, in the brand's own face.
        bar(t, 0, 0, W, SY(36), C_INK); bar(t, 0, SY(36), W, 2, st.accent);
        brandTitle(t, ai, W / 2, SY(6), W - 12, 22, C_WHITE, C_BLACK, tone(st.accent, -0.3f));
        // AS SEEN ON.
        starburst(t, SX(290), SY(64), SY(24), 12, C_YEL, -(float)now / 1300.0f);
        if (!tiny()) { plainC(t, F_NEWS, SX(290), SY(64) - SY(11), "AS SEEN", SX(40), 8, C_INK); plainC(t, F_NEWS, SX(290), SY(64) - SY(1), "ON", SX(40), 8, C_INK); }
        plainC(t, F_SHOUT, SX(290), SY(64) + (tiny() ? -4 : SY(8)), "1337", SX(40), 10, C_RED);
        // A second one flies in.
        if (tt > 3000) {
            const float k = out3(prog(tt, 3000, 3500));
            adProp(t, ai, W + SX(40) - (int)(SX(58) * k), ptop - SY(6), SY(46), now + 300);
            if (k > 0.9f) { starburst(t, SX(176), SY(60), SY(26), 10, C_RED, (float)now / 900.0f); bigC(t, F_SHOUT, SX(176), SY(54), "2 FOR 1", SY(44), 12, C_WHITE, C_INK, C_BLACK, 1); }
        }
        // BUT WAIT.
        if (tt > 600 && tt < 2200) {
            const int jx = tt < 800 ? (int)((hash32(now / 40) % 7) - 3) : 0;
            const int c1 = bigC(t, F_SHOUT, W / 2 + jx, SY(58), "BUT WAIT!", W - 30, 34, C_YEL, C_INK, rgb(200, 0, 0), 4);
            bigC(t, F_SHOUT, W / 2 + jx, SY(58) + c1 + SY(10), AD_OWN[ai].more, W - 40, 18, C_WHITE, C_INK, rgb(200, 0, 0), 2);
        }
        if (tt > 2200) priceCard(t, ad, SX(146), SY(146), W - SX(146) - 4, SY(40), tt - 2200, now);
        // The fine print, far too fast to read.
        char fine[140]; snprintf(fine, sizeof fine, "RESULTS NOT TYPICAL. %s SQUACHY IS NOT A DOCTOR. VOID WHERE SIGNALS EXIST.", ad.legal);
        const int fy = H - phH - 10, fw = tw(t, fine, 1);
        bar(t, 0, fy - 1, W, 10, C_INK);
        txtClip(t, W - (int)((now / 3) % (uint32_t)(fw + W)), fy, fine, C_MUTE, 1, 0, W, false);
        phoneBar(t, ad, now, true);
        return;
    }
    if (e < 11500) {
        // Real customers*, each with a word to say.
        drawBg(t, Settings::Background::SYNTHWAVE, eng, now, 0, H);
        const int8_t cast[3] = { (int8_t)((ai & 1) ? O_SHARK : O_CAPTAIN), (int8_t)((ai & 2) ? O_PLUMBER : O_WOLF), (int8_t)((ai & 4) ? O_YZZERD : O_PARKA) };
        for (int i = 0; i < 2; i++) squachy(t, wear(cast[i]), SX(56 + i * 104), H - SY(16), now + i * 200, 2.15f, true, VP::CHEER);
        spokespet(t, ai, SX(264), H - SY(18), (int)(3 * K + 0.5f), now, e >= (slim() ? 10960u : 10700u));
        bigC(t, F_SHOUT, W / 2, SY(4), "REAL CUSTOMERS*", W - 16, 20, C_YEL, C_INK, rgb(150, 0, 0), 2);
        for (int i = 0; i < 3; i++) {
            // Upright, three bubbles side by side sat on each other: there each
            // has the air to itself, wide enough to read, and the next one takes it.
            if (slim() ? (e < 10100 + i * 430u || (i < 2 && e >= 10100 + (i + 1) * 430u)) : e < 10100 + i * 300u) continue;
            char q[48]; if (i == 2) snprintf(q, sizeof q, "%s", petLine(ai)); else piece(ad.c, i, q, sizeof q);
            const int cw = slim() ? W * 60 / 100 : SX(96), mx = SX(56 + i * 104), x = std::max(4, std::min(W - 4 - cw, mx - cw / 2)), y = SY(34);
            const uint8_t code = sf(F_ROUND, 11); char b[48]; snprintf(b, sizeof b, "%s", q); const char* ln[6];
            const int nl = wrapPx(b, code, cw - 8, ln, 6), bh = nl * sfLine(code) + SY(8);
            t.fillRoundRect(x, y, cw, bh, 4, C_WHITE); t.fillTriangle(mx - 5, y + bh - 1, mx + 5, y + bh - 1, mx, y + bh + 6, C_WHITE);
            coverText(x, y, cw, bh);
            for (int k = 0; k < nl; k++) ftC(t, x + cw / 2, y + SY(4) + k * sfLine(code), ln[k], C_INK, code);
        }
        adFine(t, "*PAID ACTORS. MOSTLY SQUACHY.");
        return;
    }
    if (e < 13000) {
        if (adSignature(t, eng, ad, ai, now, e, 11500, 13000)) return;   // this ad's own scene
        // Theirs: grey, broken, on fire. Ours: glowing.
        drawBg(t, Settings::Background::FIRE, eng, now, 0, H);
        ribsIn(t, W / 2, W, 0, H, ad.pal, now);
        squachy(t, wear(O_PLAIN), W / 4 - SX(10), H - SY(20), now, AD_SC, false, VP::SAD);
        prop(t, st.prop, W / 2 - SX(22), H - SY(14), SY(40), rgb(110, 110, 110), rgb(80, 80, 80), "CHEAP", F_NEWS, 0);
        const int gl = SY(34) + (int)(sinf(now / 200.0f) * SY(4));
        for (int k = 3; k >= 1; k--) t.drawCircle(W * 3 / 4 + SX(40), H - SY(50), gl + k * 3, tone(st.accent, -0.15f * k));
        squachy(t, wear(ad.outfit), W * 3 / 4 - SX(12), H - SY(20), now, AD_SC, true, VP::CHEER);
        adProp(t, ai, W - SX(26), H - SY(14), SY(48), now);
        bigC(t, F_SHOUT, W / 4, SY(8), "THEIRS", W / 2 - 12, 20, C_MUTE, C_INK, C_BLACK, 1);
        bigC(t, F_SHOUT, W * 3 / 4, SY(8), "OURS", W / 2 - 12, 20, C_YEL, C_INK, rgb(150, 0, 0), 2);
        if (e > 11900) for (int d = -3; d <= 3; d++) { t.drawLine(SX(20) + d, SY(50), SX(140) + d, SY(200), C_RED); t.drawLine(SX(140) + d, SY(50), SX(20) + d, SY(200), C_RED); }
        return;
    }
    // The operators, standing by, and the thing itself, turning on a drum.
    ribs(t, 0, H, PAL_PURP, now * 2);
    bigC(t, F_NEWS, (W - SX(86)) / 2, SY(6), AD_OWN[ai].sub, W - SX(96), 14, C_CYAN, C_INK, C_BLACK, 1);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 5; c++) {
        const bool on = unit(r * 9 + c + now / 200) > 0.5f; const int x = SX(14 + c * 40), y = SY(30 + r * 28);
        bar(t, x, y, SX(32), SY(22), rgb(34, 32, 64)); bar(t, x + SX(4), y + SY(4), SX(8), SY(8), on ? C_RED : rgb(68, 17, 17)); bar(t, x + SX(14), y + SY(6), SX(14), SY(10), rgb(58, 56, 96));
    }
    pedestal(t, SX(262), SY(112), SX(70), SY(12), rgb(150, 150, 178));
    adProp(t, ai, SX(262), SY(112), SY(64) + (int)(sinf(now / 250.0f) * 2), now);
    char ord[40]; snprintf(ord, sizeof ord, "%s: %d", AD_OWN[ai].count, 1300 + (int)(prog(e, 13000, 14200) * 37));
    plainC(t, F_ARCADE, W / 2, SY(130), ord, W - 16, 8, C_YEL);
    if (e > 13500) bigC(t, F_SHOUT, W / 2, SY(150), AD_OWN[ai].last, W - 20, 34, C_WHITE, C_INK, rgb(200, 0, 0), 4);
    phoneBar(t, ad, now, false);
}

// ---- the glossy product spot ----
void adSpot(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint32_t now, uint32_t e) {
    const uint8_t ai = (uint8_t)(&ad - ADS); const AdStyle& st = AD_STYLE[ai];
    const uint16_t deep = mix565(rgb(4, 6, 20), st.body, 0.22f), glow = mix565(rgb(4, 6, 20), tone(st.body, 0.15f), 0.6f);
    // The stage: a glow behind the product, a floor that shines.
    auto stage = [&]() {
        t.fillRect(0, 0, W, H, deep);
        for (int i = 0; i < 6; i++) t.fillCircle(W / 2, SY(96), SY(200) - i * SY(32), mix565(deep, glow, (i + 1) / 6.0f));
        for (int y = SY(176); y < H; y += 3) t.drawFastHLine(0, y, W, mix565(deep, glow, 0.25f));
    };
    char f[3][12]; for (int i = 0; i < 3; i++) piece(ad.b, i, f[i], sizeof f[i]);
    const int heroH = SY(106);
    if (e < 2600) {
        // The reveal: lights find it, it rises out of the drum.
        stage();
        const float k = out3(prog(e, 200, 1600));
        const float sw = sinf(now / 500.0f);
        beam(t, SX(30), 0, W / 2 + (int)(sw * SX(14)), SY(160), SX(8), SX(70), mix565(deep, C_WHITE, 0.22f));
        beam(t, W - SX(30), 0, W / 2 - (int)(sw * SX(14)), SY(160), SX(8), SX(70), mix565(deep, C_WHITE, 0.22f));
        const int top = SY(170);
        pedestal(t, W / 2, top, SX(96), SY(22), rgb(110, 110, 140));   // the stand first: the product sits on it
        if (ai % 3 == 1) adProp(t, ai, W / 2, top - (int)((1 - k) * SY(200)) + (k > 0.98f ? 0 : (int)(sinf(k * 12) * 3)), heroH, now);
        else if (k > 0.98f) adProp(t, ai, W / 2, top, heroH, now);
        else if (clipOn(t, 0, 0, W, top + 1)) { adProp(t, ai, W / 2, top + (int)((1 - k) * heroH), heroH, now); clipOff(t); coverText(0, top, W, H - top); }   // rising out of the drum
        if (k > 0.95f) { glint(t, W / 2 - SX(26), top - heroH + SY(16), 3 + (int)((now / 90) % 3)); }
        brandTitle(t, ai, W / 2, SY(8), W - 16, 24, C_WHITE, C_BLACK, tone(st.accent, -0.3f));
        return;
    }
    if (e < 5400) {
        // Quick cuts: him, a word, him, a word.
        // Each shot counts from its own start. (Counted from the ad's, the run
        // began again partway through the shot and he jumped back.)
        const uint32_t c = (e - 2600) / 700, ct = (e - 2600) % 700;
        if ((c & 1) == 0) {
            drawBg(t, ad.bg, eng, now * 3, 0, H);
            speed(t, now, 12, 0, H, C_WHITE);
            const int sx = (c == 0 ? SX(110) : SX(210)) + (int)(SX(50) * ct / 700);
            squachy(t, wear(ad.outfit), sx, H - SY(18), now, AD_SC, true, VP::DANCE);
            adProp(t, ai, sx + (c == 0 ? SX(96) : -SX(96)), H - SY(14), SY(64), now);
        } else {
            rays(t, W / 2, H / 2, st.accent, tone(st.accent, -0.25f), (float)now / 1800.0f);
            char wd[20]; piece(ad.a, c == 1 ? 0 : 1, wd, sizeof wd);
            const uint8_t code = sfFit(st.face, wd, W - 24, 52);
            const int z = (int)(ct / 60);
            ftLoud(t, W / 2 - sfW(wd, code) / 2 - z / 2, H / 2 - sfCap(code) / 2, wd, C_WHITE, C_BLACK, tone(st.body, -0.3f), code, 4);
        }
        return;
    }
    if (e < 9000) {
        // The pack shot: it, big, on the left; the words on the right.
        stage();
        const int cx = SX(86), top = SY(176);
        beam(t, cx, 0, cx, top, SX(10), SX(100), mix565(deep, C_WHITE, 0.18f));
        pedestal(t, cx, top, SX(100), SY(18), rgb(110, 110, 140));
        int hh = SY(120); while (propW(st.prop, hh) > SX(164)) hh -= 4;   // a wide one stays on a tall panel
        adProp(t, ai, cx, top, hh, now);
        const int rx = SX(170), rw = W - rx - 8, rcx = rx + rw / 2;
        brandTitle(t, ai, rcx, SY(30), rw, 22, C_WHITE, C_BLACK, tone(st.accent, -0.3f));
        const int ny = std::max((int)SY(146), SY(96) + textBlock(t, F_NEWS, rcx, SY(96), ad.tag, rw, 11, C_CYAN, 3) + SY(14));   // the tune plays under the words, never on them
        const uint32_t n3 = (e - 5400) / 350;
        for (uint32_t i = 0; i < 3 && i < n3; i++) note(t, rcx - SX(30) + (int)i * SX(24), ny - (int)i * SY(6), i == 0 ? C_PINK : i == 1 ? C_CYAN : C_YEL);
        if (n3 >= 3) { const float s = (now % 600) / 600.0f; starburst(t, rcx + SX(50), ny, (int)(SY(6) + s * SY(10)), 4, C_WHITE, s); }
        if (n3 >= 4 && !(tiny() && ny > SY(150))) blockMid(t, F_SCRIPT, rcx, SY(190), ad.c, rw, SY(62), 17, C_WHITE);
        adFine(t, ad.legal);
        return;
    }
    if (e < 10500) {
        if (adSignature(t, eng, ad, ai, now, e, 9000, 10500)) return;   // this ad's own scene
        // Slow motion: it falls, drops flying off it, the light following.
        stage();
        const float k = prog(e, 9000, 10500); const int by = SY(40) + (int)(SY(160) * k), x = W / 2 + (int)(sinf(k * 6) * SX(10));
        adProp(t, ai, x, by, SY(96), now / 4);
        for (int i = 0; i < 18; i++) {
            const float a = unit(i) * 6.28f, d = SY(30) + k * SY(90) * unit(i + 3);
            const int px = x + (int)(cosf(a) * d), py = by - SY(48) + (int)(sinf(a) * d);
            if (st.prop == PR_CAN || st.prop == PR_PERFUME || st.prop == PR_PILLS) { t.fillRect(px, py, 2 + TS, 3 + TS, rgb(199, 230, 255)); t.drawPixel(px, py, C_WHITE); }
            else glint(t, px, py, 1 + (i % 3), i & 1 ? st.accent : C_WHITE);
        }
        const uint8_t sc = sf(F_NEWS, 12);
        bar(t, SX(8), SY(8), sfW("SLOW-MO", sc) + 12, sfCap(sc) + 8, C_INK); ft(t, SX(8) + 6, SY(8) + 4, "SLOW-MO", C_WHITE, sc);
        return;
    }
    if (e < 11800) {
        // The grab: he tears past, and it goes with him.
        stage();
        const int top = SY(170);
        pedestal(t, W / 2, top, SX(96), SY(22), rgb(110, 110, 140));
        if (e < 10950) adProp(t, ai, W / 2, top, heroH, now);
        else {
            const float k = prog(e, 10950, 11500);
            for (int r = 0; r < 4; r++) t.drawCircle(W / 2, top - heroH / 2, SY(6) + (int)(SY(36) * k) + r * 3, mix565(C_WHITE, glow, k));
            if (e > 11300 && e < 11420) bigC(t, F_SHOUT, W / 2, SY(60), "?!", W, 48, C_YEL, C_INK, rgb(150, 0, 0), 3);
            if (e >= 11420) {   // and something else takes the stand
                const int pk = (int)(2 * K + 0.5f), ty = spokespet(t, ai, W / 2, top, pk, now, true);
                petSay(t, W / 2, ty, W - SX(60), petLine(ai));
            }
        }
        const float k = prog(e, 10700, 11200);
        if (k > 0 && k < 1) { squachy(t, wear(ad.outfit), -SX(80) + (int)((W + SX(160)) * k), H - SY(16), now, AD_SC, true, VP::DANCE); speed(t, now, 10, SY(60), SY(190), C_WHITE); }
        return;
    }
    // The family: three of them, rising, one each.
    stage();
    const uint16_t fc[3] = { st.body, rgb(225, 29, 72), rgb(22, 163, 74) };
    const int hh = SY(84), pw = propW(st.prop, hh), gap = (W - 3 * pw) / 4 > 4 ? (W - 3 * pw) / 4 : 4;
    const int fh = pw * 3 + gap * 2 > W - 8 ? hh * (W - 8 - gap * 2) / (pw * 3) : hh;
    const int pw2 = propW(st.prop, fh);
    for (int i = 0; i < 3; i++) {
        const float k = out3(prog(e, 11800 + i * 40, 11900 + i * 40));
        const int cx = W / 2 + (i - 1) * (pw2 + gap), by = SY(156) + (int)((1 - k) * SY(90));
        floorShadow(t, cx, SY(156), pw2 * 6 / 10);
        prop(t, st.prop, cx, by, fh, fc[i], st.accent, f[i], st.face, now + i * 400);
    }
    starburst(t, W - SX(36), SY(30), SY(24), 12, C_RED, (float)now / 700.0f);
    bigC(t, F_SHOUT, W - SX(36), SY(30) - SY(7), AD_OWN[ai].last, SY(40), 13, C_WHITE, C_INK, C_BLACK, 1);
    brandTitle(t, ai, W / 2, SY(166), W - 16, 18, C_WHITE, C_BLACK, tone(st.accent, -0.3f));
    plainC(t, F_NEWS, W / 2, H - SY(16), AD_OWN[ai].sub, W - 16, 11, C_CYAN);
}

// ---- the late-night local ad ----
void adLocal(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint32_t now, uint32_t e) {
    const uint8_t ai = (uint8_t)(&ad - ADS); const AdStyle& st = AD_STYLE[ai];
    const int8_t owner = ad.outfit == O_CAPTAIN ? O_SHARK : ad.outfit == O_PLUMBER ? O_TALL : ad.outfit == O_TANOOKI ? O_REDWINGS : ad.outfit == O_PARKA ? O_WOLF : ad.outfit == O_SHADOW ? O_STRIPES : ad.outfit == O_VOID ? O_MOTH : O_CAPTAIN;   // the police supply is run by a man in stripes
    char s1[28], s2[32], s3[24]; piece(ad.c, 0, s1, sizeof s1); piece(ad.c, 1, s2, sizeof s2); piece(ad.c, 2, s3, sizeof s3);
    const int cbH = SY(26);
    auto comeOnDown = [&](uint32_t n) {
        bar(t, 0, H - cbH, W, cbH, C_RED); bar(t, 0, H - cbH, W, 2, C_YEL);
        bigC(t, F_BLOCK, W / 2, H - cbH + SY(5), ((n / 250) & 1) ? "COME ON DOWN!!!" : "COME ON DOWN!", W - 16, 15, C_WHITE, C_BLACK, rgb(120, 0, 0), 1);
    };
    // The end card, behind the star wipe.
    auto endCard = [&]() {
        drawBg(t, ad.bg, eng, now, 0, H);
        squachy(t, wear(ad.outfit), SX(70), H - SY(22), now, AD_SC * 0.92f, false, VP::CHEER);
        adProp(t, ai, SX(140), H - SY(10), SY(44), now);
        const int rx = SX(168), rw = W - rx - 6, rcx = rx + rw / 2;
        brandTitle(t, ai, rcx, SY(18), rw, 20, C_WHITE, C_BLACK, rgb(0, 49, 74));
        textBlock(t, F_NEWS, rcx, SY(88), ad.tag, rw, 11, C_WHITE, 3);
        bar(t, rx, SY(150), rw, SY(30), C_INK); t.drawRect(rx, SY(150), rw, SY(30), C_YEL);
        bigC(t, F_SHOUT, rcx, SY(155), ad.phone, rw - 8, 18, C_YEL, C_INK, rgb(150, 0, 0), 1);
    };
    if (e < 4200) {
        // The real customer*, in an office, talking to camera, his purchase on the shelf.
        localPlace(t, ad.outfit, ai, now);
        t.fillRect(SX(188), SY(86), SX(124), SY(5), rgb(120, 84, 50)); t.drawFastHLine(SX(188), SY(86), SX(124), rgb(170, 124, 80));
        adProp(t, ai, SX(250), SY(86), SY(54), now);
        squachy(t, wear(ad.outfit), SX(86), H - SY(20), now, AD_SC, true, VP::NONE);
        const int ly = SY(188), lx = SX(176), lwid = W - lx - 4;
        bar(t, lx, ly, lwid, SY(34), C_INK); bar(t, lx, ly, 4, SY(34), rgb(45, 108, 223));
        const uint8_t nc = sfFit(F_BLOCK, ad.word, lwid - 16, 15);
        ft(t, lx + 10, ly + SY(3), ad.word, C_WHITE, nc);
        ft(t, lx + 10, ly + SY(34) - SY(12), "REAL CUSTOMER*", C_YEL, sfFit(F_NEWS, "REAL CUSTOMER*", lwid - 14, 10));
        // Five stars, one by one.
        for (int i = 0; i < 5; i++) { const bool lit = e > 600u + i * 250u; starburst(t, SX(200 + i * 24), SY(108), SY(10), 5, lit ? C_YEL : rgb(60, 60, 80), -1.5708f); }
        // His quote, typed out.
        if (e > 1900) {
            // Wrapped whole first, then typed through, so words never jump lines.
            uint8_t code = sf(slim() ? F_NEWS : F_ROUND, 10); const char* ln[7]; char b[96]; int nl; const int bw = SX(138);
            for (;; code--) { snprintf(b, sizeof b, "\"%s\"", ad.a); nl = wrapPx(b, code, bw - 16, ln, 7); if (nl * sfLine(code) + 10 <= SY(60) || ((code - 16) & 7) == 0) break; }
            size_t left = (e - 1900) / 45 + 1;
            t.fillRoundRect(SX(176), SY(122), bw, nl * sfLine(code) + 10, 4, C_WHITE); coverText(SX(176), SY(122), bw, nl * sfLine(code) + 10);
            for (int i = 0; i < nl && left; i++) {
                char part[64]; const size_t L = strlen(ln[i]), k = left < L ? left : L; snprintf(part, sizeof part, "%.*s", (int)k, ln[i]); left -= k;
                ft(t, SX(176) + 7, SY(122) + 5 + i * sfLine(code), part, C_INK, code);
            }
        }
        char ft2[64]; snprintf(ft2, sizeof ft2, "%s", ad.b); for (char* p = ft2; *p; p++) if (*p == '|') *p = ' ';
        adFine(t, ft2);
        return;
    }
    if (e < 6800) {
        // The owner bursts in from the side, shouting, and cannot stand still.
        ribs(t, 0, H, { rgb(255, 210, 63), rgb(255, 176, 32) }, now * 3);
        const float in = out3(prog(e, 4200, 4550));
        const int x = SX(84) - (int)((1 - in) * SX(180)) + (int)(sinf(now / 90.0f) * 3), feet = H - cbH - 2;
        if (e < 4800) speed(t, now, 10, SY(60), SY(190), C_WHITE);
        floorShadow(t, x, feet - SY(4), SX(46));
        squachy(t, wear(owner), x, feet - SY(6), now, AD_SC, true, VP::HANDS_UP);
        const bool fl = (now / 250) & 1;
        starburst(t, SX(236), SY(62), SY(54), 14, fl ? C_RED : C_WHITE, (float)now / 500.0f);
        blockMid(t, F_BLOCK, SX(236), SY(62), s1, SX(82), SY(58), 15, fl ? C_WHITE : C_RED);
        if (e > 5300) {
            starburst(t, SX(234), SY(160), SY(48), 12, rgb(45, 108, 223), -(float)now / 600.0f);
            blockMid(t, F_BLOCK, SX(234), SY(160), s2, SX(74), SY(54), 12, C_WHITE);
        }
        comeOnDown(now);
        return;
    }
    if (e < 9000) {
        endCard();
        if (e < 7500) starOutside(t, W / 2, H / 2, SY(4) + out3(prog(e, 6800, 7500)) * SY(400), (float)now / 300.0f, rgb(255, 233, 74), 0, H);
        return;
    }
    if (e < 10500) {
        if (adSignature(t, eng, ad, ai, now, e, 9000, 10500)) return;   // this ad's own scene
        // The price board, every line flapping over.
        ribs(t, 0, H, { rgb(255, 210, 63), rgb(255, 176, 32) }, now * 2);
        squachy(t, wear(owner), SX(62), H - cbH - SY(6), now, AD_SC * 0.92f, true, VP::POINT);
        const int bx = SX(126), by = SY(18), bw = W - bx - 8, bh = SY(160);
        bar(t, bx, by, bw, bh, rgb(17, 17, 17)); t.drawRect(bx, by, bw, bh, rgb(150, 150, 150));
        const char* const L[3] = { "$0 DOWN", "$0 A MONTH", s3 };
        int longest = 0; for (int r = 0; r < 3; r++) { const int n = (int)strlen(L[r]); if (n > longest) longest = n; }
        const int cells = longest < 10 ? 10 : longest > 14 ? 14 : longest, cellW = (bw - 12) / cells, cellH = SY(36);
        const uint8_t code = sfFit(F_NEWS, "W", cellW - 4, (int)(cellH * 6 / 10 / K));
        for (int r = 0; r < 3; r++) {
            const int flip = (int)(prog(e, 9100 + r * 300, 9700 + r * 300) * 6);
            for (int c = 0; c < cells; c++) {
                const int x = bx + 6 + c * cellW, y = by + SY(12) + r * (cellH + SY(14));
                bar(t, x, y, cellW - 2, cellH, rgb(38, 38, 46)); t.drawFastHLine(x, y + cellH / 2, cellW - 2, C_BLACK);
                char ch[2] = { flip >= 6 ? (c < (int)strlen(L[r]) ? L[r][c] : ' ') : "0123456789$AB"[(c + flip * 3 + r) % 13], 0 };
                if (ch[0] != ' ') ftC(t, x + (cellW - 2) / 2, y + (cellH - sfCap(code)) / 2, ch, flip >= 6 && r == 2 ? C_YEL : C_WHITE, code);
            }
        }
        comeOnDown(now);
        return;
    }
    if (e < 11800) {
        // Home-made WordArt: a rainbow, a deep shadow, a wobble.
        ribs(t, 0, H, { rgb(45, 108, 223), rgb(255, 63, 176) }, now * 4);
        static const uint16_t rainbow[5] = { rgb(255, 59, 59), rgb(255, 210, 63), rgb(92, 255, 122), rgb(56, 232, 255), rgb(196, 92, 255) };
        const char* const words[2] = { AD_OWN[ai].more, AD_OWN[ai].last };
        for (int wi = 0; wi < 2; wi++) {
            const char* s = words[wi]; const uint8_t code = sfFit(F_BLOCK, s, W - 20, wi ? 44 : 28); const int ww = sfW(s, code);
            int x = W / 2 - ww / 2; const int y0 = wi ? SY(80) : SY(24);
            for (int i = 0; s[i]; i++) {
                char ch[2] = { s[i], 0 }; const int dy = (int)(sinf(now / 180.0f + i * 0.7f) * 4);
                ftPop(t, x, y0 + dy, ch, rainbow[(i + wi) % 5], C_BLACK, C_BLACK, code);
                x += sfW(ch, code);
            }
        }
        bar(t, 0, SY(160), W, SY(42), C_INK);
        plainC(t, F_SHOUT, W / 2, SY(164), AD_OWN[ai].count, W - 16, 15, C_YEL);
        plainC(t, F_NEWS, W / 2, SY(186), AD_OWN[ai].sub, W - 16, 11, C_WHITE);
        return;
    }
    // The tube man on the lot, flags, the thing for sale, and the number bouncing.
    for (int y = 0; y < SY(150); y++) t.drawFastHLine(0, y, W, mix565(rgb(125, 211, 252), rgb(186, 230, 253), (float)y / SY(150)));
    t.fillRect(0, SY(150), W, H - SY(150), rgb(107, 114, 128));
    for (int x = 0; x < W; x += SX(40)) t.fillRect(x, SY(196), SX(20), 2, C_WHITE);
    for (int i = 0; i < 8; i++) { const int x = SX(10 + i * 42); t.fillRect(x, SY(14), 2, SY(30), rgb(68, 68, 68)); t.fillRect(x + 2, SY(14) + (int)(sinf(now / 200.0f + i) * 2), SX(14), SY(9), (i & 1) ? C_RED : C_YEL); }
    const int sway = (int)(sinf(now / 140.0f) * SX(14));
    squachy(t, wear(O_PLAIN), SX(74) + sway, SY(212), now, AD_SC * 0.92f, true, VP::DANCE);
    t.fillRect(SX(74) - SX(24), SY(206), SX(48), SY(20), rgb(51, 51, 51));
    adProp(t, ai, SX(214), SY(200), SY(56), now);
    starburst(t, SX(214), SY(128), SY(16), 10, C_YEL, (float)now / 600.0f); plainC(t, F_BLOCK, SX(214), SY(123), "SALE", SY(28), 9, C_RED);
    const char* num = ad.phone; const int rcx = SX(214), rw = W - SX(150);
    const uint8_t code = sfFit(F_SHOUT, num, rw, 30);
    int x = rcx - sfW(num, code) / 2;
    for (int i = 0; num[i]; i++) { char ch[2] = { num[i], 0 }; const int b = (int)(fmaxf(0, sinf(now / 120.0f - i * 0.6f)) * 10); ftPop(t, x, SY(slim() ? 74 : 56) - b, ch, C_YEL, C_INK, rgb(150, 0, 0), code); x += sfW(ch, code); }
    brandTitle(t, ai, rcx, SY(22), rw, tiny() ? 11 : 22, C_WHITE, C_BLACK, rgb(0, 49, 74));
    {   // the lot's spokespet, by the sign, with the last word
        const int ty = spokespet(t, ai, SX(284), SY(214), (int)(2 * K + 0.5f), now, true);
        petSay(t, SX(276), ty, SX(tiny() ? 150 : 110), petLine(ai));   // on the short screens wide and low, under the number
    }
}
void adStamp(TFT_eSPI& t, uint32_t now, uint32_t segT, uint32_t ms, uint8_t ad);
void adSecret(TFT_eSPI& t, uint32_t now, uint32_t e);
void segAd(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const uint8_t a = s_run[s_idx].arg;
    if (a >= ADS_N) { adSecret(t, now, segT); return; }
    const Ad& ad = ADS[a];
    const uint32_t e = adWarp(ad.fmt, segT);
    if (ad.fmt == F_INFO) adInfo(t, eng, ad, now, e);
    else if (ad.fmt == F_SPOT) adSpot(t, eng, ad, now, e);
    else adLocal(t, eng, ad, now, e);
    adStamp(t, now, segT, s_run[s_idx].ms, a);
}
void segWeather(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    // Outside, live: snow on a quiet night, stars on an ordinary one, and the
    // whole sky on fire when the air is packed.
    int busy = s_facts.inRange;
#if defined(SQW_AD_LAB)
    if (const char* f = getenv("SQUACHSIM_WXBUSY")) busy = atoi(f);   // the emulator's quiet and busy nights
#endif
    const Settings::Background sky = busy <= 4 ? Settings::Background::SNOWFALL : busy >= 15 ? Settings::Background::FIRE : Settings::Background::STARFIELD;
    if (sky == Settings::Background::FIRE) {
        // the flames stand above the name strap, where you can see them
        drawBg(t, sky, eng, now, 0, H - LOW_Y);
        t.fillRect(0, H - LOW_Y, W, LOW_Y - STRIP_H, rgb(60, 8, 0));
    } else drawBg(t, sky, eng, now, 0, H - STRIP_H);
    uint8_t slot = 0; const Line* l = said(BANK(L_WX), 6, segT, 200, slot);
    const int wx = W * 146 / 320 / 2;
    squachy(t, CAST_WX, wx, H - ANCHOR_FEET, now, H > W ? 1.5f : 1.85f, l != nullptr, l ? VP::POINT : VP::NONE);
    const int x = W * 146 / 320, y = 30, w = W - x - 6, h = H * 118 / 240;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE); bar(t, x, y, w, h, C_INK);
    const uint8_t hc = sf(F_ROUND, 12), fcode = sf(F_NEWS, 11);
    const int hb = sfCap(hc) + SY(8), fy = y + hb + SY(4);
    bar(t, x, y, w, hb, C_CYAN);
    { const char* wt = "SIGNAL WEATHER"; uint8_t wc = hc; while (((wc - 16) & 7) > 0 && sfW(wt, wc) > w - 10) wc--;
      if (sfW(wt, wc) > w - 10) wt = "WEATHER";   // the short name on a narrow panel
      ft(t, x + 5, y + SY(4), wt, C_INK, wc); }
    const char* fc = sky == Settings::Background::SNOWFALL ? "FORECAST: SNOW DAY" : sky == Settings::Background::FIRE ? "FORECAST: SCORCHER" : "FORECAST: CLEAR";
    const uint16_t fcc = sky == Settings::Background::FIRE ? rgb(255, 120, 60) : sky == Settings::Background::SNOWFALL ? C_WHITE : C_YEL;
    uint8_t chan[15] = { 0 }; uint8_t mx = 1;
    for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && d->channel >= 1 && d->channel <= 14) { chan[d->channel]++; if (chan[d->channel] > mx) mx = chan[d->channel]; } }
    const int bw = (w - 12) / 14, base = y + h - 8 * TS * 2 - 10, bh = base - (fy + sfCap(fcode) + SY(8));
    for (int c = 1; c <= 14; c++) {
        const int v = chan[c] * bh / mx;
        bar(t, x + 6 + (c - 1) * bw, base - v, bw - 2, v, c == s_facts.c ? C_PINK : (c == 1 || c == 6 || c == 11) ? C_CYAN : C_GRN);
        if ((c == 1 || c == 6 || c == 11 || c == 14) && !(c == 14 && 3 * bw < tw(t, "14", TS) + 4)) { char d[3]; snprintf(d, sizeof d, "%d", c); txt(t, x + 6 + (c - 1) * bw, base + 3, d, C_MUTE, TS); }
    }
    char bt[28]; snprintf(bt, sizeof bt, "BLUETOOTH: %s (%d)", s_facts.b > 24 ? "HEAVY" : s_facts.b > 8 ? "STEADY" : "LIGHT", s_facts.b);
    if (tw(t, bt, TS) > w - 8) snprintf(bt, sizeof bt, "BT: %s", s_facts.b > 24 ? "HEAVY" : s_facts.b > 8 ? "STEADY" : "LIGHT");   // short form on a narrow panel
    txtR(t, x + w - 4, y + h - 3 - 8 * TS, bt, C_PINK, TS);
    ft(t, x + 5, fy, fc, fcc, fcode);          // after the bars, which would cover it
    s_bubbleMaxR = x - 8;
    say(t, l, nullptr, { wx, H - ANCHOR_FEET, 1.5f });
    s_bubbleMaxR = 0;
    bug(t, now); live(t, now, "LIVE", C_RED);
    char fact[24]; snprintf(fact, sizeof fact, "CH %d IS PACKED", s_facts.c);
    static const char* const NB[] = { "SIGNAL WEATHER", "WEATHER * IS A PARKA", "WEATHER * GUESSING", "METEOROLOGIST-ISH" };
    lowerThird(t, segT, 300, "NIMBUS", NB[(s_loop * 7 + 1) % (sizeof(NB) / sizeof(NB[0]))], fact, C_CYAN);
    strip(t, eng, now);
}
void segMail(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    uint8_t slot = 0; const Line* l = said(BANK(L_MAIL), 8, segT, 200, slot);
#if SQUACH_MESH
    // His line first, then the letter itself, out loud: the bubble is the one
    // place it can be read whole on every panel.
    static char readOut[MeshMsg::TEXT_MAX + 24]; static Line readLine = { 'H', readOut };
    if (segT >= 2700 && s_mailSeg == s_segStart && MeshTalk::inboxCount()) {
        const uint32_t back = MeshTalk::inboxTotal() - s_mailOnAir;
        const MeshTalk::Message& m = MeshTalk::inboxAt(back < MeshTalk::inboxCount() ? (uint8_t)back : 0);
        // A short panel's bubble holds three lines and a narrow one's are twelve
        // letters: there the name leads the message instead of taking a line.
        const bool tight = H < 160 || W < 200; const int wrap = W < 200 ? 12 : H < 160 ? 24 : 18;
        int o = snprintf(readOut, sizeof readOut, tight ? "%s:" : "%s SAYS:|", m.from), col = tight ? o : 0;
        for (const char* p = MeshTalk::lineText(m); p && *p && o < (int)sizeof readOut - 1; ) {
            int n = 0; while (p[n] && p[n] != ' ') n++;
            if (col && col + 1 + n > wrap) { readOut[o++] = '|'; col = 0; } else if (col) { readOut[o++] = ' '; col++; }
            for (; n && o < (int)sizeof readOut - 1; n--, col++) readOut[o++] = *p++;
            while (*p == ' ') p++;
        }
        readOut[o < (int)sizeof readOut ? o : (int)sizeof readOut - 1] = 0;
        for (char* q = readOut; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
        l = &readLine;
    }
#endif
    host(t, now, segT, 13, l && l->who == 'H', VP::NONE);
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    shearPanel(t, x, y, w, h, lean, PAL_CAM, C_CYAN, now);
    const int hh = 8 * TS + 8;
    shearBand(t, x, y, w, h, lean, 2, hh, C_CYAN);
    ft(t, x + leanAt(lean, hh / 2, h) + 6, y + (hh - sfCap(sf(F_NEWS, 12))) / 2, "VIEWER MAIL", C_INK, sf(F_NEWS, 12));
    // The envelope: open, with the letter out, when the squad wrote in;
    // sealed, with a sad little stamp, when nobody did.
    {
        const int ex = x + lean / 3 + SX(10), ew = w - SX(20) - lean / 3, ey = y + hh + SY(10), eh = h - hh - SY(18);
        const uint16_t paper = rgb(246, 236, 210), edge = rgb(170, 150, 110);
        bool any = false; const char* from = nullptr; const char* body = nullptr;
#if SQUACH_MESH
        // The oldest one not read out yet, held for the length of the segment.
        const uint32_t tot = MeshTalk::inboxTotal();
        if (s_mailSeg != s_segStart) { s_mailSeg = s_segStart; mailSync(); if (s_mailAired < tot) s_mailAired++; s_mailOnAir = s_mailAired;
            if (s_mailTold < s_mailOnAir) { s_mailTold = s_mailOnAir; s_mailShown = 0; } }   // read out: the bar need not say it as well
        if (MeshTalk::inboxCount()) {
            const uint32_t back = tot - s_mailOnAir;
            const MeshTalk::Message& m = MeshTalk::inboxAt(back < MeshTalk::inboxCount() ? (uint8_t)back : 0);
            any = true; from = m.from; body = MeshTalk::lineText(m);
            s_letX = (int16_t)ex; s_letY = (int16_t)(ey - SY(8)); s_letW = (int16_t)ew; s_letH = (int16_t)(eh + SY(8));
        }
#endif
        const float bob = sinf(now / 700.0f) * SY(2);
        const int top = ey + (int)bob;
        t.fillRect(ex + 3, top + 4, ew, eh, rgb(4, 8, 20));                       // shadow
        t.fillRect(ex, top, ew, eh, paper); t.drawRect(ex, top, ew, eh, edge);
        t.drawLine(ex, top + eh - 1, ex + ew / 2, top + eh / 2, edge); t.drawLine(ex + ew - 1, top + eh - 1, ex + ew / 2, top + eh / 2, edge);
        const int sw = SX(22), sh = SY(18), sx = ex + ew - sw - SX(5), sy = top + SY(5);
        t.fillRect(sx, sy, sw, sh, any ? C_PINK : rgb(120, 120, 140));
        for (int k = 0; k < sw; k += 3) { t.drawPixel(sx + k, sy, paper); t.drawPixel(sx + k, sy + sh - 1, paper); }
        if (!any) {
            t.fillTriangle(ex, top, ex + ew - 1, top, ex + ew / 2, top + eh / 2, mix565(paper, edge, 0.25f));
            t.drawLine(ex, top, ex + ew / 2, top + eh / 2, edge); t.drawLine(ex + ew - 1, top, ex + ew / 2, top + eh / 2, edge);
            t.fillCircle(ex + ew / 2, top + eh / 2, SY(6), rgb(190, 30, 40));
            plainC(t, F_SCRIPT, ex + ew / 2, top + eh * 64 / 100, "No Mail Tonight", ew - SX(12), 17, rgb(140, 30, 50));
        } else {
            // the letter, out of the envelope and up
            const int lx = ex + SX(8), lw = ew - SX(16), lh = eh - SY(4), ly = top - SY(8);
            t.fillRect(lx, ly, lw, lh, C_WHITE); t.drawRect(lx, ly, lw, lh, edge);
            for (int r = ly + SY(16); r < ly + lh - 2; r += SY(10)) t.drawFastHLine(lx + 4, r, lw - 8, rgb(190, 210, 240));
            char fb[24]; snprintf(fb, sizeof fb, "FROM %s", from); for (char* q = fb; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
            ft(t, lx + 5, ly + 4, fb, C_PINK, sf(F_NEWS, 11));
            char bb[64]; snprintf(bb, sizeof bb, "%s", body);
            textBlock(t, F_ROUND, lx + lw / 2, ly + SY(18), bb, lw - 10, 10, C_INK, 4);
        }
    }
    bandBox(t, now, false, l && l->who == 'B');
    s_talkLeft = true; say(t, l, nullptr, { 0, 0, 1 }); s_talkLeft = false;
    bug(t, now); live(t, now, "LIVE", C_RED);
    lowerThird(t, segT, 300, "VIEWER MAIL", "FROM THE SQUAD", SHOW_K_LETTER, C_CYAN);
    strip(t, eng, now);
}
void segMusic(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_HOT, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_MUSIC), 9, segT, 200, slot);
    const int bx = W * 96 / 320;
    squachy(t, CAST_BAND, bx, H - ANCHOR_FEET, now, 2.1f, l && l->who == 'B', VP::DANCE);
    squachy(t, castHost(), W - (int)(52 * K), H - ANCHOR_FEET, now, 1.8f, l && l->who == 'H', VP::NONE);
    for (int i = 0; i < 9; i++) { const int v = 6 + (int)(unit(now / 80 + i * 7) * 36); bar(t, W * 200 / 320 + i * 7, H - ANCHOR_FEET - 6 - v, 5, v, i % 3 == 0 ? C_PINK : i % 3 == 1 ? C_CYAN : C_GRN); }
    if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bubble(t, b, l->who == 'B' ? Spk{ bx, H - ANCHOR_FEET, 2.1f } : Spk{ W - (int)(52 * K), H - ANCHOR_FEET, 1.8f }, 0); }
    bug(t, now); live(t, now, "LIVE", C_RED);
    char song[40]; snprintf(song, sizeof song, "\"%s\"", SONGS[(s_loop * 7 + 3) % SONGS_N]);
    static const char* const KW[] = { "ONE GUY. LEGALLY A BAND.", "THE ENTIRE BAND", "ON 2.4 GHz. ALWAYS.", "BAND * ALSO THE BAND", "BANDLEADER * BAND * LEADER" };
    lowerThird(t, segT, 300, "KILOWATT", song, KW[(s_loop * 3 + 2) % (sizeof(KW) / sizeof(KW[0]))], C_PINK);
    strip(t, eng, now);
}
void segSignoff(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_HOT, now);
    squachy(t, castHost(), W * 78 / 320, H + SY(8), now, 2.5f, true, VP::CHEER);
    squachy(t, CAST_BAND, W * 242 / 320, H + SY(8), now, 2.5f, true, VP::CHEER);
    const int bh = SY(78);
    bar(t, 0, SY(4), W, bh, C_INK); bar(t, 0, SY(4), W, 3, C_CYAN); bar(t, 0, SY(4) + bh - 3, W, 3, C_CYAN);
    const int c1 = bigC(t, F_SCRIPT, W / 2, SY(10), "HACK THE PLANET!", W - 16, 38, (segT / 1200) % 2 ? C_YEL : C_PINK, C_INK, rgb(90, 0, 60), 2);
    plainC(t, F_NEWS, W / 2, SY(10) + c1 + SY(14), "SAME TIME. SAME CHANNEL. 1337.", W - 20, 14, C_WHITE);
    // The credit that never rotates out: the show, and the project, exist because of him.
    if (s_demo || hash32(s_loop * 97u + 5) % 6 == 0) {   // a rare one
        bar(t, W / 2 - SX(96), SY(4) + bh, SX(192), SY(15), C_INK);
        plainC(t, F_ARCADE, W / 2, SY(4) + bh + SY(4), "INSPIRED BY COLONEL PANIC", SX(186), TS > 1 ? 11 : 8, C_GRN);
    }
    uint8_t slot = 0; const Line* l = said(BANK(L_SIGNOFF), 10, segT, 200, slot);
    static Line gagLine = { 'H', nullptr };
    if (l && slot == 0) { gagLine.s = GAGS[gagToday()].payoff; l = &gagLine; }
    const Truth* tr = truthTonight(); static Line laterLine = { 'N', nullptr };
    if (tr && l && slot == 1) { laterLine.s = tr->later; l = &laterLine; }   // the narrator gets the last word
    if (l) {
        char b[96]; fillLine(l->s, nullptr, b, sizeof b); for (char* p = b; *p; p++) if (*p == '|') *p = ' ';
        const uint8_t code = sf(F_ROUND, 12); const char* ln[4]; const int n = wrapPx(b, code, W - 16, ln, 4), LH = sfLine(code), bh = n * LH + SY(10);
        bar(t, 0, H - bh - 2, W, bh, C_INK);
        for (int i = 0; i < n; i++) ftC(t, W / 2, H - bh + SY(4) + i * LH, ln[i], l->who == 'B' ? C_CYAN : l->who == 'N' ? C_WHITE : C_YEL, code);
    }
}
#include "ui_signal_more.h"
#include "ui_signal_mail.h"     // SQUAD MAIL: the card over the show
#include "ui_signal_extras.h"
#include "ui_signal_riff.h"     // MOVIE NIGHT: the back row, and the safety short
#include "ui_signal_adv.h"     // the point-and-click games off the card
#include "ui_signal_sw.h"       // [sw] squachwatch: the 3 AM block
#include "ui_signal_headroom.h" // the Max Headroom interruption (draft)
#include "ui_signal_fx.h"       // GREETZ and CHOPPER 1337
#include "ui_signal_apart.h"    // TAKE IT APART
#include "ui_signal_fight.h"    // THE MAIN EVENT

// ---- the tape, worked on the pixels ----------------------------------------
// A glitch now and then: about one every twelve seconds, never two at once.
Glitch glitchAt(uint32_t now) {
    if (s_look < 5) return { Gl::NONE, 0, 0 };
    if (s_demo) {   // one of each, a few seconds apart
        static const uint32_t at[4] = { 6500, 11000, 15500, 20000 }; static const Gl k[4] = { Gl::TEAR, Gl::DROP, Gl::ROLL, Gl::BURST };
        static const uint32_t len[4] = { 170, 320, 420, 650 };
        const uint32_t e = now - s_demoT0;
        for (int i = 0; i < 4; i++) if (e >= at[i] && e < at[i] + len[i]) return { k[i], (float)(e - at[i]) / len[i], hash32(i * 977u + 5u) };
        return { Gl::NONE, 0, 0 };
    }
    const uint32_t slot = now / 1000, h = hash32(slot * 2654435761u + 77u);
    if (h % 100 >= 4) return { Gl::NONE, 0, 0 };
    const Gl k = (Gl)(1 + (h >> 16) % 4);
    const uint32_t len = k == Gl::TEAR ? 170 : k == Gl::ROLL ? 420 : k == Gl::DROP ? 320 : 650;
    const uint32_t at = (h >> 8) % (1000 - len), into = now % 1000;
    if (into < at || into >= at + len) return { Gl::NONE, 0, 0 };
    return { k, (float)(into - at) / len, h };
}
constexpr int ROW_TMP_BIG = 1024, ROW_TMP_SMALL = 320;   // a row of the panel: 320 either way up on a 320x240 one
static int s_rowCap = 0;
static uint8_t* s_rowTmp = nullptr;   // with the tables: see s_dim
inline void shiftRow(uint8_t* row, int w, int sh) {
    if (sh <= 0 || sh >= w) return;
    memmove(row + sh, row, (size_t)(w - sh));
    memset(row, 0, (size_t)sh);   // what a slipped line leaves is the blanking: black
}
// The colour slipping off its edges, along one row: red trails RED pixels to
// the right, blue leads one to the left, and at either end the last pixel is
// used again. dim: a scanline, each channel at 13/16 (what SHOW_LUT_DIM holds:
// one step down from 3 up). Four pixels to a word, so a row has to be a whole
// number of words: the caller looks first.
template <int RED> void slipRow(uint8_t* row, int w, bool dim) {
    typedef uint32_t __attribute__((__may_alias__)) Four;
    Four* const p = (Four*)row;
    constexpr int a = 8 * RED, b = 32 - a;
    const int n = w >> 2;
    const uint32_t end = row[w - 1] * 0x01010101u;
    uint32_t was = row[0] * 0x01010101u, me = p[0];
    for (int i = 0; i < n; i++) {
        const uint32_t next = i + 1 < n ? p[i + 1] : end;
        uint32_t v = ((me << a | was >> b) & 0xE0E0E0E0u) | (me & 0x1C1C1C1Cu) | ((me >> 8 | next << 24) & 0x03030303u);
        if (dim) { const uint32_t two = v >> 1 & v; v -= ((v >> 2 | two) & 0x24242424u) | (two & 0x01010101u); }
        p[i] = v; was = me; me = next;
    }
}
int tape(TFT_eSPI& t, uint32_t now, uint32_t segT, bool decking) {
    (void)segT;
    int dy = 0;
    if (s_look == 0) { if (pending(now, s_tearUntil)) tear(t); return 0; }
    // Movie mode, and any movie night: the picture holds still. No roll, no
    // tears, no tracking band riding down over the film and its words.
    const bool movieOn = s_movieMode || (s_runN && isMovieNight(s_run[s_idx].kind));
    const Glitch g = movieOn ? Glitch{ Gl::NONE, 0, 0 } : glitchAt(now);
    if (s_fb && s_rowTmp && s_fbW <= s_rowCap) {
        if (s_pull) s_pull();
        uint8_t* fb = s_fb; const int w = s_fbW, h = s_fbH;
        // BLOCKS: the feed breaking up, a 16-pixel block at a time, some slid
        // sideways and a few gone green.
        if (s_blocks) for (int by = 0; by < h; by += 16) for (int y = by; y < by + 16 && y < h; y++) {
            uint8_t* row = fb + (size_t)y * w; memcpy(s_rowTmp, row, (size_t)w);
            for (int bx = 0; bx < w; bx += 16) {
                const float r = unit(bx * 7u + by * 13u + s_blocks);
                if (r < 0.5f) continue;
                const int dx = (int)((unit(bx + by + s_blocks * 3u) - 0.5f) * 48);
                for (int x = bx; x < bx + 16 && x < w; x++) { int sx = x + dx; if (sx < 0) sx = 0; if (sx >= w) sx = w - 1; row[x] = r > 0.93f ? 0x1C : s_rowTmp[sx]; }
            }
        }
        // ROLL: the vertical hold slips and comes back, the blanking bar with it.
        if (g.kind == Gl::ROLL) {
            const int d = (int)((1.0f - g.p) * (1.0f - g.p) * h * 0.4f);
            if (d > 0 && d < h) {
                std::rotate(fb, fb + (size_t)(h - d) * w, fb + (size_t)h * w);
                dy += d;
                const int b0 = d > 5 ? d - 5 : 0;
                memset(fb + (size_t)b0 * w, 0, (size_t)(d - b0) * w);
            }
        }
        // PAUSE: the frame jitters a line up and down.
        if (decking && s_deck.kind == 1 && ((now / 70) & 1)) { std::rotate(fb, fb + (size_t)(h - 1) * w, fb + (size_t)h * w); dy += 1; }
        // The tracking band: a few lines that ride down the picture now and
        // then, and two of them parked low during a PAUSE or a REW.
        const bool rolling = !movieOn && s_look >= 3 && (now % 30000) < 2600;
        const int bandY = rolling ? (int)((now % 30000) * (uint32_t)(h + 30) / 2600) - 15 : -100;
        const int burstY = g.kind == Gl::BURST ? (int)(unit(g.seed) * (h - 40)) + 10 : -100;
        const int deckY = decking ? h * 7 / 10 : -100;
        const int tearY = g.kind == Gl::TEAR ? (int)(unit(g.seed + 1) * (h - 50)) : -100;
        const int tearH = 12 + (int)(unit(g.seed + 2) * 30), tearS = 16 + (int)(unit(g.seed + 3) * 50);
        const bool breakTear = pending(now, s_tearUntil);   // the cut into BREAKING
        const int cr = TS, cb = 1;                   // how far red and blue slip
        // On the 2.8in the words sit on clean ground: the scanlines and the
        // colour slip are kept off a small margin round every queued word and
        // off the speech bubbles, or the 6x8 letters read as striped. The
        // bigger screens keep the tape over everything.
        int16_t cz[40][4]; int nz = 0;
        if (TS == 1) {
            for (uint8_t i = 0; i < s_tqN && nz < 40; i++) {
                const TxtQ e = tqGet(i); if (!e.size || isSf(e.font) || e.font) continue;   // only the tiny 6x8 letters; the show faces carry their own outline
                const char* str = s_tqBuf + e.off; int ex = e.x, ew, eh;
                if (isSf(e.font)) { ew = sfW(str, e.font); eh = sfLine(e.font); } else if (e.font) { ew = bnW(str, fontBS(e.font)); eh = bnH(fontBS(e.font)); } else { ew = 6 * e.size * (int)strlen(str); eh = 8 * e.size; }
                if (e.cl > -30000) { if (ex < e.cl) { ew -= e.cl - ex; ex = e.cl; } if (ex + ew > e.cr) ew = e.cr - ex; }
                if (ew <= 0) continue;
                int y0 = e.y + dy - 2; if (y0 >= h) y0 -= h;
                cz[nz][0] = (int16_t)(ex - 2); cz[nz][1] = (int16_t)y0; cz[nz][2] = (int16_t)(ex + ew + 2); cz[nz][3] = (int16_t)(y0 + eh + 4); nz++;
            }
            for (uint8_t i = 0; i < s_cleanN && nz < 40; i++) { int y0 = s_clean[i][1] + dy; if (y0 >= h) y0 -= h; cz[nz][0] = s_clean[i][0]; cz[nz][1] = (int16_t)y0; cz[nz][2] = s_clean[i][2]; cz[nz][3] = (int16_t)(y0 + s_clean[i][3] - s_clean[i][1]); nz++; }
        }
        if (s_filmZOn && nz < 40) { int y0 = s_filmZ[1] + dy; if (y0 >= h) y0 -= h; cz[nz][0] = s_filmZ[0]; cz[nz][1] = (int16_t)y0; cz[nz][2] = s_filmZ[2]; cz[nz][3] = (int16_t)(y0 + s_filmZ[3] - s_filmZ[1]); nz++; }
        // sinf(y * 0.09f + now * 0.0021f), turned on by one row's step at a time.
        float wS = sinf(now * 0.0021f), wC = cosf(now * 0.0021f);
        const float stS = sinf(0.09f), stC = cosf(0.09f);
        for (int y = 0; y < h; y++) {
            uint8_t* row = fb + (size_t)y * w;
            int sh = 0; bool lift = false;
            const float wave = wS; wS = wave * stC + wC * stS; wC = wC * stC - wave * stS;
            bool zoned = false; for (int z = 0; z < nz && !zoned; z++) zoned = y >= cz[z][1] && y < cz[z][3];
            if (s_look >= 3) {
                // The picture flags a pixel now and then, in slow bands.
                if (wave > 0.95f) sh += 1;
                // The head switch: the last few lines ride right and shake.
                if (y >= h - 5) sh += 3 + (int)(hash32(now / 60 + y) % 4);
                if (y >= bandY && y < bandY + 5) { sh += 2 + (int)(hash32(now / 40 + y) % 3); lift = (y == bandY + 2); }
                if (y >= deckY && y < deckY + 6) { sh += 4 + (int)(hash32(now / 30 + y) % 6); lift = (y & 1); }
            }
            if (y >= burstY && y < burstY + 16) { sh += 5 + (int)(hash32(now / 25 + y) % 9); lift = (y % 3 == 0); }
            if (y >= tearY && y < tearY + tearH) sh += tearS;
            if (breakTear && (y / 9) % 3 == 0) sh += 6 + (int)(hash32(now / 30 + y / 9) % 20);
            if (sh) shiftRow(row, w, sh);
            if (s_greyX1 > s_greyX0 && (s_greyY1 <= s_greyY0 || (y >= s_greyY0 && y < s_greyY1))) { for (int x = s_greyX0; x < s_greyX1 && x < w; x++) row[x] = s_grey[row[x]]; }
            const bool four = s_look >= 2 && cr >= 1 && cr <= 3 && !(w & 3) && !((uintptr_t)row & 3);
            const uint8_t* dim = !lift && (y & 1) ? s_dim : nullptr;   // the scanlines
            if (zoned && (s_look < 2 || four)) memcpy(s_rowTmp, row, (size_t)w);
            if (four) {
                const bool both = g.kind != Gl::DROP;
                if (cr == 1) slipRow<1>(row, w, both && dim); else if (cr == 2) slipRow<2>(row, w, both && dim); else slipRow<3>(row, w, both && dim);
                if (both) dim = nullptr;
            } else if (s_look >= 2) {
                // The colour slips off its edges: red trails right, blue leads left.
                memcpy(s_rowTmp, row, (size_t)w);
                for (int x = 0; x < w; x++) {
                    const int xr = x - cr < 0 ? 0 : x - cr, xb = x + cb >= w ? w - 1 : x + cb;
                    row[x] = (uint8_t)((s_rowTmp[xr] & 0xE0) | (s_rowTmp[x] & 0x1C) | (s_rowTmp[xb] & 0x03));
                }
            }
            if (g.kind == Gl::DROP) for (int x = 0; x < w; x++) row[x] = s_grey[row[x]];
            if (lift) for (int x = 0; x < w; x++) row[x] = s_lift[row[x]];
            else if (dim) for (int x = 0; x < w; x++) row[x] = dim[row[x]];
            if (zoned) for (int z = 0; z < nz; z++) if (y >= cz[z][1] && y < cz[z][3]) {
                int x0 = cz[z][0] < 0 ? 0 : cz[z][0], x1 = cz[z][2] > w ? w : cz[z][2];
                if (x1 > x0) memcpy(row + x0, s_rowTmp + x0, (size_t)(x1 - x0));
            }
        }
        s_cleanN = 0; s_filmZOn = false;
        if (s_push) s_push();
    }
    return dy;
}


} // namespace

// The show's working memory, taken when it starts. Three blocks rather
// than one, so a heap in pieces still finds room; a block that can't be had
// leaves its part off (words drawn straight away, no tape) and is asked for
// again next frame.
// Each part only while it leaves the board its usual spare heap: a plain CYD
// with its SD card mounted is about 13 KB free at rest, and the show taking
// all 9 KB of this left it a 500-byte largest block (soak board, 2026-12-18).
// The tape first (its look), then the word queue. Asked again every 2 s.
// (2026-12-21: the floor was 9 KB against heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), which counts the 32-bit-only
// pool -- 8.5 KB on a CYD that no byte buffer can use. Against the honest figure the
// same bar is 1 KB; the CYD with a card in was running the show down to ~2.4 KB.)
constexpr uint32_t SHOW_FLOOR = 1 * 1024;
bool showRoom(size_t n) {
    return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= n + SHOW_FLOOR
        && heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= n + 1024;
}
static void showMem() {
    AlleyMode::release();   // nothing if she is not out; on a CYD she holds the room the films and the card need
    if (s_tq && s_tqBuf && s_rowTmp) return;
    static uint32_t s_asked = 0;
    const uint32_t ms = millis();
    if (s_asked && ms - s_asked < 2000) return;
    s_asked = ms ? ms : 1;
    const bool small = (uint32_t)W * (uint32_t)H <= 320u * 240u;
    if (!s_rowTmp) { s_rowCap = small ? ROW_TMP_SMALL : ROW_TMP_BIG; if (showRoom((size_t)s_rowCap)) s_rowTmp = (uint8_t*)malloc((size_t)s_rowCap); }
    s_tqCap = small ? TQ_N_SMALL : TQ_N_BIG; s_tqBufCap = small ? TQ_BUF_SMALL : TQ_BUF_BIG;
    if (!s_tq && !s_tqBuf && showRoom(sizeof(TxtQ) * s_tqCap + s_tqBufCap)) {
        s_tq = (TxtQ*)wordRam(sizeof(TxtQ) * s_tqCap);
        if (!s_tq) s_tq = (TxtQ*)malloc(sizeof(TxtQ) * s_tqCap);
        s_tqBuf = (char*)malloc(s_tqBufCap);
        if (!s_tq || !s_tqBuf) { free(s_tq); free(s_tqBuf); s_tq = nullptr; s_tqBuf = nullptr; }
    }
}

void uiSignalRelease() {
    if (advOn()) advClose(true);   // a game was on: back to its title when the show is
    if (Theater::ready()) Theater::close();   // the reel's file slot back for the log
    if (s_pickList) { pickFree(); s_pickN = 0; s_picker = false; }
    if (!s_tq && !s_tqBuf && !s_rowTmp) return;
    s_defer = false; s_tqN = 0; s_tqUsed = 0;
    free(s_tq); s_tq = nullptr;
    free(s_tqBuf); s_tqBuf = nullptr;
    free(s_rowTmp); s_rowTmp = nullptr;
}

// ---- entry points -------------------------------------------------------------------------
uint32_t s_lastTickAt = 0;   // millis() of the show's last frame
bool     s_resumeSkip = false;   // back from a story's card: on to the next segment
void uiSignalInit(TFT_eSPI& t) {
    Shelf::ready();
    riffRelease();
    W = t.width(); H = t.height(); sizeUp();
    s_demoT0 = 0;   // set by the first frame
    t.fillRect(0, 0, W, H, Theme::BG);
    s_story = -1; s_breakPending = false; s_remote = false;
    // Back within ten minutes (a card, an update check): pick up where it
    // left off. Starting from the top every time was a loop of news, over and
    // over, in a room busy enough to keep opening cards.
    const uint32_t ms = millis();
    if (s_runN && !s_fresh && s_soloKind < 0 && s_lastTickAt && ms - s_lastTickAt < 600000u) {
        const Seg k = s_run[s_idx].kind;
        s_resumeSkip = k == Seg::GUEST || k == Seg::BREAKING || k == Seg::ROUNDUP || k == Seg::CATCHNUM;   // that one was just seen, close up
        return;
    }
    s_fresh = true; s_movieMode = false; s_swOn = false;   // a fresh show starts with the news ([sw] with its card)
    s_loop = Clock::trusted() ? (Clock::nowEpoch() / 97) % 4096 : (millis() / 977) % 4096;   // a different show after every restart
    memset(s_lastPick, 0xFF, sizeof s_lastPick);
    ShowMem::begin();
    s_remote = false;
}

// The segments the branded wipe runs between.
static bool newsy(Seg k) { return k == Seg::DESK || k == Seg::GUEST || k == Seg::CATCHNUM || k == Seg::ROUNDUP || k == Seg::FIELD || k == Seg::NUMBERS || k == Seg::WEATHER || k == Seg::MAIL || k == Seg::MUSIC || (k >= Seg::TRAFFIC && k <= Seg::WIRE); }

// The interruption's timing: about once an hour of show (45 to 75 minutes),
// the first one half an hour to an hour in. The emulator can make it sooner.
#if !defined(ESP32)
int g_simHrCast = -1, g_simHrEvery = 0;   // the emulator (sw_hr): who cuts in, and every how many seconds
#endif
uint32_t hrGap(uint32_t now) {
#if !defined(ESP32)
    if (g_simHrEvery > 0) return (uint32_t)g_simHrEvery * 1000u;
    if (const char* e = getenv("SQUACHSIM_HREVERY")) return (uint32_t)atoi(e) * 1000u;
#endif
    return 45u * 60000u + hash32(now * 2654435761u) % (30u * 60000u);
}
// Due, and nothing it would cut across: never over BREAKING or a roundup,
// movie night, [sw], the sleep timer's sign-off, or a catch waiting to cut in.
void uiSignalMovie(uint32_t now);
void uiSignalNewsroom(uint32_t now);
bool headroomDue(uint32_t now) {
    if (s_soloKind >= 0 || s_demo || !s_runN || s_runN >= RUN_CAP) return false;
    if (!s_hrNextAt) {
        s_hrNextAt = s_showClock + hrGap(now) - 15u * 60000u;
#if !defined(ESP32)
        if (g_simHrEvery > 0 || getenv("SQUACHSIM_HREVERY")) s_hrNextAt = s_showClock + hrGap(now);
#endif
        return false;
    }
    if ((int32_t)(s_showClock - s_hrNextAt) < 0) return false;
    if (s_swOn || s_movieMode || s_sleepSignoff || s_breakPending) return false;
    auto busy = [](Seg k) { return isMovieNight(k) || k == Seg::BREAKING || k == Seg::ROUNDUP || k == Seg::SIGNOFF || k == Seg::HEADROOM || k == Seg::CARDBUMP || k == Seg::OPEN; };
    if (busy(s_run[s_idx].kind)) return false;
    if (s_idx + 1 < s_runN && busy(s_run[s_idx + 1].kind)) return false;
    return true;
}
// A card bumper (the theater folder's bumpers/): one every eight to fourteen
// minutes of news, the first a few minutes in, never over movie night,
// BREAKING, [sw] or the like. No bumpers on the card: looked for again in
// twenty minutes.
uint32_t bumpGap(uint32_t now) {
#if !defined(ESP32)
    if (const char* e = getenv("SQUACHSIM_BUMPEVERY")) return (uint32_t)atoi(e) * 1000u;
#endif
    if (s_swOn) return 2u * 60000u + hash32(now * 40503u + 29u) % (2u * 60000u);
    return 8u * 60000u + hash32(now * 40503u + 17u) % (6u * 60000u);
}
bool bumpDue(uint32_t now) {
    if (s_soloKind >= 0 || s_demo || !s_runN || s_runN >= RUN_CAP) return false;
    uint32_t& at = s_swOn ? s_swBumpAt : s_bumpNextAt;
    if (!at) { at = s_showClock + bumpGap(now) / 2; return false; }
    if ((int32_t)(s_showClock - at) < 0) return false;
    if (s_movieMode || s_filmWant || s_sleepSignoff || s_breakPending) return false;
    auto busy = [](Seg k) { return isMovieNight(k) || k == Seg::BREAKING || k == Seg::ROUNDUP || k == Seg::SIGNOFF || k == Seg::HEADROOM || k == Seg::CARDBUMP || k == Seg::OPEN; };
    if (busy(s_run[s_idx].kind)) return false;
    if (s_idx + 1 < s_runN && busy(s_run[s_idx + 1].kind)) return false;
    if (!Theater::openBumper(hash32(now ^ s_showClock), s_swOn)) { at = s_showClock + 20u * 60000u; return false; }
    return true;
}
// From the console (THEATER PLAY <name> / THEATER PICK <n>): kept until the
// show's next frame, which is where they're safe to act on.
void uiSignalPlayFilm(const char* base, uint32_t now);
static char s_benchFilm[40] = "";
static volatile int8_t s_benchPick = -1;
static volatile bool s_benchFilmOn = false;
void uiSignalConsoleFilm(const char* base) { snprintf(s_benchFilm, sizeof s_benchFilm, "%s", base ? base : ""); s_benchFilmOn = true; }
void uiSignalConsolePick(int i) { s_benchPick = (int8_t)i; }
// A game riff's {SEEN1}, {SEEN2} and {TAG}: what the board itself has seen
// tonight (its guest list's names), so the story is about this room. Kept
// on the screen, never sent anywhere.
void theaterFill(char* s, size_t cap) {
    const char* seen[2] = { "THE PRINTER", "A SMART FRIDGE" }; const char* tag = "A TRACKER";
    int n = 0;
    for (uint8_t i = 0; i < s_guestN && n < 2; i++) seen[n++] = s_guest[i].title;
    for (uint8_t i = 0; i < s_guestN; i++) if (isTracker(s_guest[i].type)) { tag = s_guest[i].title; break; }
    char out[100]; size_t o = 0;
    for (const char* p = s; *p && o + 1 < sizeof out; ) {
        const char* v = nullptr; int skip = 0;
        if (!strncmp(p, "{SEEN1}", 7)) { v = seen[0]; skip = 7; }
        else if (!strncmp(p, "{SEEN2}", 7)) { v = seen[1]; skip = 7; }
        else if (!strncmp(p, "{TAG}", 5)) { v = tag; skip = 5; }
        if (v) { for (; *v && o + 1 < sizeof out; v++) out[o++] = *v; p += skip; }
        else out[o++] = *p++;
    }
    out[o] = 0;
    snprintf(s, cap, "%s", out);
}
// The remote and its pages, over whatever is on. True while one is up.
bool remoteLayer(TFT_eSPI& t, uint32_t now) {
#if SQUACH_MESH
    mailPageTick(now);
    if (s_remote && now - s_remoteAt > (s_mailPage ? 45000u : 15000u)) s_remote = false;   // a message takes longer to answer
    if (!s_remote) s_mailPage = false;
#else
    if (s_remote && now - s_remoteAt > 15000) s_remote = false;
#endif
    if (!s_remote && s_pickList) { pickFree(); s_pickN = 0; s_picker = false; }
    if (!s_remote) { s_textPage = false; s_showsPage = false; }
#if SQUACH_MESH
    if (s_remote && s_mailPage) drawMailPage(t, now); else
#endif
    if (s_remote && s_textPage) drawTextPage(t);
    else if (s_remote && s_picker) drawPicker(t, now);
    else if (s_remote) drawRemote(t);
    return s_remote;
}
void uiSignalTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    struct Studio { Studio() { Squachy::studioLight(true); } ~Studio() { Squachy::studioLight(false); } } studio;   // on every way out
#if !defined(ESP_PLATFORM)
    // The emulator, filming a game: SQUACHSIM_FILM=<name> starts it, and
    // SQUACHSIM_PICKS="0012..." answers each choice in turn after 1.8 s
    // (7 = mash it, 8 = rewind).
    {
        static bool started = false; static uint32_t chooseAt = 0; static size_t pos = 0;
        static uint32_t firstAt = now;
        if (!started && s_runN && now - firstAt > 1500) { started = true; if (const char* f = getenv("SQUACHSIM_FILM")) uiSignalConsoleFilm(f); }
        // SQUACHSIM_REMOTEPAGE: 1 the remote, 2 NOW SHOWING's films, 3 its games, 4 the movie remote, 5 [sw], 6 the SHOWS page (a look for the labs)
        static bool paged = false;
        if (!paged && s_runN && now - firstAt > 1500) if (const char* rp = getenv("SQUACHSIM_REMOTEPAGE")) {
            paged = true;
            if (rp[0] == '4') uiSignalMovie(now);
            if (rp[0] == '6') { uiSignalOpenRemote(now); s_showsPage = true; } else
            if (rp[0] == '5') { s_swUntil = s_showClock + SW_TAKE_NOCLOCK; s_swSkipUntil = 0; s_movieMode = false; s_fresh = true; }   // 5: [sw] on, no remote
            else uiSignalOpenRemote(now);
            if (rp[0] == '2' || rp[0] == '3') {
                s_pickTab = rp[0] == '3'; s_pickN = pickRelist(); s_picker = s_pickN > 0; s_pickPage = rp[1] >= '0' && rp[1] <= '9' ? rp[1] - '0' : 0;   // "22": films, page 3
            }
        }
        if (s_remote && getenv("SQUACHSIM_REMOTEPAGE")) s_remoteAt = now;
        if (const char* hv = getenv("SQUACHSIM_HOLD")) s_gDown = atoi(hv) != 0;   // the emulator: a finger held for hold to hide (1) or not (0)
        // SQUACHSIM_SPOTTAP="7.5:240:15,11.5:90:53": tap the film at x,y (280x210) when the clip is that far in (seconds)
        if (const char* st = getenv("SQUACHSIM_SPOTTAP")) {
            static int done = 0;
            const Theater::GameNode* g = Theater::game() ? Theater::gameNode() : nullptr;
            int k = 0;
            for (const char* q = st; *q && g && s_gState == G_PLAY && s_gFilm[2] > 0; k++) {
                float sec = 0; int fx = 0, fy = 0, clip = -1;   // "4@3.5:x:y": only in clip 4
                const char* q2 = q; if (strchr(q, '@') && (!strchr(q, ',') || strchr(q, '@') < strchr(q, ','))) { clip = atoi(q); q2 = strchr(q, '@') + 1; }
                if (sscanf(q2, "%f:%d:%d", &sec, &fx, &fy) != 3) break;
                if (!(done >> k & 1) && (clip < 0 || clip == Theater::gameAt()) && s_filmMs >= g->start + (uint32_t)(sec * 1000)) {
                    done |= 1 << k;
                    gameTap(s_gFilm[0] + fx * s_gFilm[2] / 280, s_gFilm[1] + fy * s_gFilm[3] / 210, now);
                }
                const char* c = strchr(q, ','); if (!c) break; q = c + 1;
            }
        }
        const char* picks = getenv("SQUACHSIM_PICKS");
        if (picks && (s_gState == G_CHOOSE || (s_filmEnd && s_gAgain)) && pos < strlen(picks)) {
            if (!chooseAt) chooseAt = now;
            else if (now - chooseAt > 1800) { s_benchPick = (int8_t)(picks[pos++] - '0'); chooseAt = 0; }
        } else chooseAt = 0;
    }
#endif
    if (s_benchFilmOn) {
        s_benchFilmOn = false;
        if (!strcasecmp(s_benchFilm, "!SOUND")) { ShowMem::setSound(!ShowMem::sound()); Serial.printf("[show] the remote's SOUND is %s\n", ShowMem::sound() ? "ON" : "OFF"); }   // its key, pressed
        else if (!strncasecmp(s_benchFilm, "!BUMPER", 7)) {   // a card bumper, now ("!BUMPER sw": one of [sw]'s)
            const bool ok = s_runN && s_runN < RUN_CAP && Theater::openBumperAs(hash32(now ^ s_showClock), s_benchFilm[7] ? 1 : 0);
            Serial.printf("[show] bumper from the console: %s\n", ok ? Theater::title() : "none to play");
            if (ok) {
                s_filmWant = false;
                for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1];
                s_run[s_idx + 1] = { Seg::CARDBUMP, CARDBUMP_MS, 0 }; s_runN++;
                advanceTo(s_idx + 1, now);
            }
        }
        else uiSignalPlayFilm(s_benchFilm, now);
    }
    if (s_benchPick >= 0) {   // a game's choice: as if its button was tapped
        const int i = s_benchPick; s_benchPick = -1;
        if (i == 9 && s_gAgain) gameTap(s_gBtn[4][0] + 1, s_gBtn[4][1] + 1, now + 1000);
        else if (i == 8 && s_gRew) gameTap(s_gBtn[5][0] + 1, s_gBtn[5][1] + 1, now + 1000);
        else if (i == 7 && s_gBtnN) for (int k = 0; k < 40 && s_gState == G_CHOOSE && Theater::gameNode() && Theater::gameNode()->mash; k++) gameTap(s_gBtn[0][0] + 1, s_gBtn[0][1] + 1, now + 1000 + 100 * k);   // mash it all at once
        else if (i < s_gBtnN) gameTap(s_gBtn[i][0] + 1, s_gBtn[i][1] + 1, now + 1000);
        Serial.printf("[theater] game: pick %d -> clip %d\n", i, Theater::gameAt());
    }
    W = t.width(); H = t.height();   // before showMem: the text queue is sized for the panel
    if (s_advBack[0]) { if (millis() - s_advBackAt < 600000u) advStart(s_advBack); s_advBack[0] = 0; }
    if (advOn()) {   // a point-and-click has the whole screen; the show's clock stands still
        sizeUp();
        advTick(t, now, advance);
        if (s_showLast) s_showLast = now ? now : 1;
        s_lastTickAt = millis();
        if (advOn()) { remoteLayer(t, now); return; }
        s_fresh = true;
    }
    showMem();
    sizeUp();
    if (s_runN && !isMovieNight(s_run[s_idx].kind)) {   // the row's silhouettes back; a bumper keeps its reel
        riffRelease(s_run[s_idx].kind == Seg::CARDBUMP);
    }
    if (!s_showLast) s_showClock = now;
    else {
        uint32_t dt = now - s_showLast; if (dt > 500) dt = 500;      // a stall is not a fast-forward
        const uint32_t q = dt * ShowMem::speed() + s_showFrac;
        s_showClock += q / 4; s_showFrac = (uint8_t)(q % 4);
    }
    s_showLast = now ? now : 1;
    if (s_demo && !s_demoT0) s_demoT0 = now ? now : 1;
    s_rng = hash32(now / 50) | 1;         // the static is the same inside one frame's bands
    refreshFacts(eng, now);
    sampleHist(eng, now);
    if (s_fresh) { s_fresh = false; s_resumeSkip = false; build(eng, now); advanceTo(0, now); }
    if (s_resumeSkip) { s_resumeSkip = false; if (s_idx + 1 < s_runN) advanceTo(s_idx + 1, now); else s_fresh = true; }
    s_lastTickAt = millis();
#if SQUACH_MESH
    // A message that came in goes out at the next break: after this segment,
    // behind any news that is waiting, and never in the middle of a movie or
    // of [sw] squachwatch (it is read when the news is back on).
    if (advance) {
        mailSync();
        const uint32_t tot = MeshTalk::inboxTotal();
        if (tot != s_mailNoted) { s_mailNoted = tot; s_mailInsert = mailToAir(); }
        if (s_run[s_idx].kind == Seg::MAIL && s_mailSeg == s_segStart && mailToAir()) s_mailInsert = true;   // another one waiting behind this
        if (s_mailInsert && s_segStart && !s_swOn) {
            s_mailInsert = false;
            uint8_t w = s_idx + 1;
            for (uint8_t i = s_idx + 1; i < s_runN; i++) if (s_run[i].kind != Seg::MAIL) s_run[w++] = s_run[i];   // one waiting already moves up
            s_runN = w;
            uint8_t at = s_idx + 1;
            if (isMovieNight(s_run[s_idx].kind)) while (at < s_runN && isMovieNight(s_run[at].kind)) at++;
            // An episode says hello before it reads the mail.
            for (uint8_t i = at; i < s_runN && i < s_idx + 5; i++) if (s_run[i].kind == Seg::DESK) { at = i + 1; break; }
            while (at < s_runN && (s_run[at].kind == Seg::BREAKING || s_run[at].kind == Seg::ROUNDUP)) at++;
            if (mailToAir() && s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > at; i--) s_run[i] = s_run[i - 1]; s_run[at] = { Seg::MAIL, MAIL_MS, 0 }; s_runN++; }
        }
    }
#endif
    if (advance) {
        // A catch that cut in: it becomes BREAKING right now.
        if (s_breakPending) {
            s_breakPending = false;
            if (s_guestN < GUEST_CAP) { s_guest[s_guestN] = s_break; s_guest[s_guestN].hot = true; }
            else s_guest[GUEST_CAP - 1] = s_break;
            const uint8_t g = s_guestN < GUEST_CAP ? s_guestN++ : GUEST_CAP - 1;
            // Never on top of another: a roundup already up or next just takes it;
            // a BREAKING next becomes the roundup (and the ones after it fold in).
            const Seg cur = s_run[s_idx].kind, nxt = s_idx + 1 < s_runN ? s_run[s_idx + 1].kind : Seg::STATIC;
            if (cur == Seg::ROUNDUP || nxt == Seg::ROUNDUP || cur == Seg::BREAKING) {
                // it is on the card already (the roundup lists every hot catch), or waits its turn
            } else if (isMovieNight(cur) && ((s_break.stops >= 2 && isTracker(s_break.type)) || (s_breakMust && !Theater::ready())) && s_runN + 2 <= RUN_CAP) {
                // A tag that is following you is the one thing that stops the
                // movie: BREAKING now, then back to the movie where it was
                // (a second and a half before, so you catch up).
                const uint32_t off = s_showClock - s_segStart;
                const Item movie = s_run[s_idx];
                for (uint8_t i = s_runN + 1; i > s_idx + 2; i--) s_run[i] = s_run[i - 2];
                s_run[s_idx + 1] = { Seg::BREAKING, BREAK_MS, g }; s_run[s_idx + 2] = movie; s_runN += 2;
                s_movieResumeIdx = (int8_t)(s_idx + 2); s_movieResumeT = off > 1500 ? off - 1500 : 0;
                advanceTo(s_idx + 1, now);
            } else if (isMovieNight(cur)) {
                // Anything else never cuts into movie night: the news waits for
                // the credits, straight after the feature (after the pre-show and
                // the feature both).
                uint8_t at = s_idx + 1; while (at < s_runN && isMovieNight(s_run[at].kind)) at++;
                bool queued = false; for (uint8_t i = at; i < s_runN; i++) if (s_run[i].kind == Seg::BREAKING || s_run[i].kind == Seg::ROUNDUP) queued = true;
                if (queued) { if (at < s_runN && s_run[at].kind == Seg::BREAKING) s_run[at] = { Seg::ROUNDUP, 14000, 0 }; }
                else if (s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > at; i--) s_run[i] = s_run[i - 1]; s_run[at] = { Seg::BREAKING, BREAK_MS, g }; s_runN++; }
            } else if (nxt == Seg::BREAKING) {
                s_run[s_idx + 1] = { Seg::ROUNDUP, 14000, 0 };
                uint8_t w = s_idx + 2;
                for (uint8_t i = s_idx + 2; i < s_runN; i++) if (s_run[i].kind != Seg::BREAKING) s_run[w++] = s_run[i];
                s_runN = w;
                advanceTo(s_idx + 1, now);
            } else {
                if (s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1]; s_run[s_idx + 1] = { Seg::BREAKING, BREAK_MS, g }; s_runN++; }
                advanceTo(s_idx + 1, now);
            }
        }
        if (s_showClock - s_segStart >= s_run[s_idx].ms && s_movieMode && isMovieNight(s_run[s_idx].kind) &&
            !(s_idx + 1 < s_runN && isMovieNight(s_run[s_idx + 1].kind))) {
            // movie mode: the next one plays in this same slot, so the news waits
            const Seg cur = s_run[s_idx].kind;
            if (cur == Seg::BACKROW || cur == Seg::CREATURE) {
                s_loop++;   // a new feature next time
                const uint8_t pre = (uint8_t)((s_loop / 3) % 3);
                s_run[s_idx] = pre == 0 ? Item{ Seg::TRAILER, TRAILER_MS, 0 } : pre == 1 ? Item{ Seg::SHORT, SHORT_MS, 0 } : Item{ Seg::CLIFFIE, CLIFFIE_MS, 0 };
            } else s_run[s_idx] = creatureNight() ? Item{ Seg::CREATURE, CREATURE_MS, 0 } : Item{ Seg::BACKROW, BACKROW_MS, 0 };
            advanceTo(s_idx, now);
        }
        if (s_showClock - s_segStart >= s_run[s_idx].ms && headroomDue(now)) {
            // The interruption: between this segment and the next one
            uint8_t who = (uint8_t)(hash32(now ^ s_showClock) % (s_introOk ? HR_PAINTED + 1 : HR_PAINTED));
            if (who == s_hrLast) who = (uint8_t)((who + 1) % (s_introOk ? HR_PAINTED + 1 : HR_PAINTED));
#if !defined(ESP32)
            if (g_simHrCast >= 0) who = (uint8_t)g_simHrCast;
#endif
            s_hrLast = who;
            for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1];
            s_run[s_idx + 1] = { Seg::HEADROOM, HEADROOM_MS, who }; s_runN++;
            s_hrNextAt = s_showClock + hrGap(now);
            Serial.printf("[show] headroom: cast %u, next in %lu s\n", (unsigned)who, (unsigned long)((s_hrNextAt - s_showClock) / 1000));
            advanceTo(s_idx + 1, now);
        }
        if (s_showClock - s_segStart >= s_run[s_idx].ms && bumpDue(now)) {
            // a card bumper, between this segment and the next
            for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1];
            s_run[s_idx + 1] = { Seg::CARDBUMP, CARDBUMP_MS, 0 }; s_runN++;
            uint32_t& at = s_swOn ? s_swBumpAt : s_bumpNextAt;
            at = s_showClock + bumpGap(now);
            Serial.printf("[show] bumper%s: %s, next in %lu s\n", s_swOn ? " [sw]" : "", Theater::title(), (unsigned long)((at - s_showClock) / 1000));
            advanceTo(s_idx + 1, now);
        }
        if (s_showClock - s_segStart >= s_run[s_idx].ms) {
            if (s_sleepSignoff && s_run[s_idx].kind == Seg::SIGNOFF) { s_sleepDue = true; s_sleepSignoff = false; s_sleepAt = 0; ShowMem::setSleepMin(0); }
            if (s_idx + 1 >= s_runN) { if (!s_swOn) endEpisode(); s_loop++; s_heldBreaks = 0; build(eng, now); advanceTo(0, now); }
            else advanceTo(s_idx + 1, now);
        }
        // The sleep timer ran out: the show signs off, and then the board
        // goes back to its main screen.
        if (s_sleepAt && now >= s_sleepAt && !s_sleepSignoff) {
            s_sleepSignoff = true;
            if (s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1]; s_run[s_idx + 1] = { Seg::SIGNOFF, 6000, 0 }; s_runN++; }
            advanceTo(s_idx + 1, now);
        }
    }
    const uint32_t segT0 = s_showClock - s_segStart;
    // PAUSE freezes the picture; REW runs it backwards, fast. Only the
    // drawing sees it: the rundown keeps real time.
    uint32_t vnow = now, segT = segT0;
    bool decking = false;
    if (s_look >= 4 && s_deck.kind && s_idx == s_deck.idx && segT0 >= s_deck.at && segT0 < (uint32_t)s_deck.at + s_deck.len) {
        decking = true;
        const uint32_t into = segT0 - s_deck.at;
        if (s_deck.kind == 1) { segT = s_deck.at; vnow = now - into; }
        else { const uint32_t back = into * 4; segT = s_deck.at > back ? s_deck.at - back : 0; vnow = now - into - back; }
    }
    const Item& it = s_run[s_idx];
    s_tqN = 0; s_tqUsed = 0; s_castN = 0;
    s_greyX0 = s_greyX1 = s_greyY0 = s_greyY1 = 0; s_blocks = 0; s_callW = 0;
#if SQUACH_MESH
    s_mbW = 0; s_letW = 0;
#endif
    s_defer = s_look >= 1 && s_fb != nullptr && s_tq && s_tqBuf;
    switch (it.kind) {
        case Seg::WEATHER: case Seg::CAST: case Seg::CALL:                  s_face = F_ROUND; break;
        case Seg::MAIL: case Seg::SIGNOFF: case Seg::NYE: case Seg::BDAY:   s_face = F_SCRIPT; break;
        case Seg::MUSIC: case Seg::SQUAD: case Seg::COLLECT:                s_face = F_BLOCK; break;
        case Seg::BLOOPER: case Seg::CATCHNUM: case Seg::ROUNDUP:           s_face = F_SHOUT; break;
        case Seg::REMOTEHOW: case Seg::BACKROW: case Seg::SHORT:
        case Seg::CREATURE: case Seg::TRAILER: case Seg::CLIFFIE:          s_face = F_ROUND; break;
        case Seg::AFTER:                                                    s_face = F_ARCADE; break;
        case Seg::HIJACK: case Seg::OFFAIR: case Seg::IDENT: case Seg::STATIC: s_face = F_ARCADE; break;
        case Seg::WEEK: case Seg::TELETHON: case Seg::BUMPER:               s_face = F_SHOUT; break;
        default:                                                            s_face = F_NEWS; break;
    }
    switch (it.kind) {
        case Seg::STATIC:   segStatic(t, vnow); break;
        case Seg::HIJACK:   segHijack(t, eng, vnow, segT); break;
        case Seg::PREV:     segPrev(t, eng, vnow, segT); break;
        case Seg::GUIDE:    segGuide(t, vnow, segT); break;
        case Seg::CAST:     segCast(t, vnow, segT); break;
        case Seg::SQUAD:    segSquad(t, eng, vnow, segT); break;
        case Seg::WEEK:     segWeek(t, eng, vnow, segT); break;
        case Seg::TELETHON: segTelethon(t, eng, vnow, segT); break;
        case Seg::COLLECT:  segCollect(t, vnow, segT); break;
        case Seg::CALL:     segCall(t, eng, vnow, segT); break;
        case Seg::OFFAIR:   segOffAir(t, vnow, segT); break;
        case Seg::NYE:      segNye(t, eng, vnow, segT); break;
        case Seg::BDAY:     segBirthday(t, eng, vnow, segT); break;
        case Seg::OPEN:     segOpen(t, vnow, segT); break;
        case Seg::DESK:     segDesk(t, eng, vnow, segT); break;
        case Seg::GUEST:    segGuest(t, eng, vnow, segT); break;
        case Seg::BREAKING: segBreaking(t, eng, vnow, segT); break;
        case Seg::FIELD:    segField(t, eng, vnow, segT); break;
        case Seg::BUMPER:   segBumper(t, vnow, segT, s_idx > 0 && s_run[s_idx - 1].kind == Seg::AD); break;
        case Seg::AD:       segAd(t, eng, vnow, segT); break;
        case Seg::WEATHER:  segWeather(t, eng, vnow, segT); break;
        case Seg::MAIL:     segMail(t, eng, vnow, segT); break;
        case Seg::NUMBERS:  segNumbers(t, eng, vnow, segT); break;
        case Seg::CATCHNUM: segCatchNum(t, eng, vnow, segT); break;
        case Seg::ROUNDUP:  segRoundup(t, eng, vnow, segT); break;
        case Seg::MUSIC:    segMusic(t, eng, vnow, segT); break;
        case Seg::SIGNOFF:  segSignoff(t, vnow, segT); break;
        case Seg::IDENT:    segIdent(t, vnow, segT); break;
        case Seg::BLOOPER:  segBlooper(t, eng, vnow, segT); break;
        case Seg::KNOW:     segKnow(t, eng, vnow, segT); break;
        case Seg::AFTER:    segAfterHours(t, eng, vnow, segT); break;
        case Seg::REMOTEHOW: segRemoteHow(t, eng, vnow, segT); break;
        case Seg::BACKROW:  segBackRow(t, eng, vnow, segT); break;
        case Seg::SHORT:    segShort(t, eng, vnow, segT); break;
        case Seg::CREATURE: segCreature(t, eng, vnow, segT); break;
        case Seg::TRAILER:  segTrailer(t, eng, vnow, segT); break;
        case Seg::CLIFFIE:   segSerial(t, eng, vnow, segT); break;
        case Seg::TRAFFIC:  segTraffic(t, eng, vnow, segT); break;
        case Seg::MARKETS:  segMarkets(t, eng, vnow, segT); break;
        case Seg::MEMORIAM: segMemoriam(t, eng, vnow, segT); break;
        case Seg::CORRECT:  segCorrect(t, eng, vnow, segT); break;
        case Seg::COLDCASE: segColdCase(t, eng, vnow, segT); break;
        case Seg::HILITES:  segHilites(t, eng, vnow, segT); break;
        case Seg::PANEL:    segPanel(t, eng, vnow, segT); break;
        case Seg::INVEST:   segInvest(t, eng, vnow, segT); break;
        case Seg::LETTERS:  segLetters(t, eng, vnow, segT); break;
        case Seg::WIRE:     segWire(t, eng, vnow, segT); break;
        case Seg::SW_CARD:  segSwCard(t, eng, vnow, segT); break;
        case Seg::SW_BUMP:  segSwBump(t, eng, vnow, segT, it.arg); break;
        case Seg::SW_BIT:   segSwBit(t, eng, vnow, segT, it.arg); break;
        case Seg::HEADROOM: segHeadroom(t, eng, vnow, segT, it.arg); break;
        case Seg::CARDBUMP: segCardBump(t, eng, vnow, segT); break;
        case Seg::GREETZ:   segGreetz(t, vnow, segT); break;
        case Seg::CHOPPER:  segChopper(t, eng, vnow, segT); break;
        case Seg::APART:    segApart(t, eng, vnow, segT, it.arg); break;
        case Seg::FIGHT:    segFight(t, eng, vnow, segT); break;
    }
    if (s_rare == RA_1957) { s_greyX0 = 0; s_greyX1 = W; }        // the lost episode is in black and white
    const int dy = tape(t, now, segT0, decking);
    s_defer = false;
    flushText(t, dy, H);
    // The branded wipe between two news segments: on over the last 300 ms of
    // one, off over the first 300 ms of the next. Clean, over everything.
    if (newsy(it.kind)) {
        const bool fromPrev = s_idx > 0 && newsy(s_run[s_idx - 1].kind) && !(it.kind == Seg::GUEST && s_run[s_idx - 1].kind == Seg::GUEST);
        const bool toNext = s_idx + 1 < s_runN && newsy(s_run[s_idx + 1].kind) && !(it.kind == Seg::GUEST && s_run[s_idx + 1].kind == Seg::GUEST);
        if (fromPrev && segT0 < 300) wipe(t, 0.5f + segT0 / 600.0f);
        else if (toNext && it.ms > segT0 && it.ms - segT0 < 300) wipe(t, (300 - (it.ms - segT0)) / 600.0f);
    }
#if defined(SQW_AD_LAB)
    { static const char* wt = getenv("SQUACHSIM_WIPETEST"); if (wt) wipe(t, atof(wt)); }   // the emulator's look at the wipe
    if (getenv("SQUACHSIM_GADGETSHOW")) {   // the hacker gadgets side by side, big and small, for the labs
        t.fillRect(0, 0, W, H, rgb(10, 12, 30));
        static const char* const TL[5] = { "FLIPPER ZERO", "PWNAGOTCHI", "PINEAPPLE", "DEAUTHER", "WARDRIVER" };
        for (int i = 0; i < 5; i++) { const int cx = W * (2 * i + 1) / 10;
            iconFor(t, DetectionType::HACKER, TL[i], cx, H / 3, W / 12);
            iconFor(t, DetectionType::HACKER, TL[i], cx, H * 3 / 4, W / 40); } }
    { static int f = 0; if (getenv("SQUACHSIM_ICONSHOW")) {   // one icon per frame, big, for the labs
        const int ty = 1 + (f++ % 20); t.fillRect(0, 0, W, H, 0); Theme::drawTypeIcon(t, (DetectionType)ty, W / 2, H / 2, 60); } }
    { static bool done = false; if (!done && getenv("SQUACHSIM_ICONMEASURE")) { done = true;   // every icon's real reach at s = 40
        for (int ty = 1; ty < 24; ty++) {
            t.fillRect(0, 0, W, H, 0); Theme::drawTypeIcon(t, (DetectionType)ty, W / 2, H / 2, 40);
            int x0 = W, x1 = -1, y0 = H, y1 = -1;
            for (int yy = 0; yy < H; yy++) for (int xx = 0; xx < W; xx++) if (t.readPixel(xx, yy)) { if (xx < x0) x0 = xx; if (xx > x1) x1 = xx; if (yy < y0) y0 = yy; if (yy > y1) y1 = yy; }
            printf("ICON %d L%d R%d T%d B%d\n", ty, W / 2 - x0, x1 - W / 2, H / 2 - y0, y1 - H / 2);
        } } }
#endif
    // The opener's 3D logo, clean over the tape.
    if (it.kind == Seg::OPEN && segT0 >= 2600 && segT0 < 6000 && ease(prog(segT0 - 2600, 2800, 3400)) < 0.5f)
        logo3D(t, showTitle(), W / 2, SY(30), W - SX(20), SY(62), segT0 - 2600);
    // BREAKING NEWS, as big as the screen allows, clean over the tape.
    if (it.kind == Seg::BREAKING && segT0 > 1150 && segT0 < 2200) {
        // The red band (segBreaking): SY(6) down, H - STRIP_H - SY(12) tall, white rules SY(8) in from each edge.
        const int full = H - STRIP_H - SY(12), top = SY(20), room = full - SY(28), gap = SY(10);
        uint8_t face = F_BLOCK;
#if defined(SQW_AD_LAB)
        if (const char* bf = getenv("SQUACHSIM_BREAKFACE")) face = (uint8_t)atoi(bf);
#endif
        // Sized first, then the pair centred in the room, not hung from the top.
        uint8_t b1 = 0, b2 = 0; int k1 = 0, k2 = 0;
        const int h1 = sfPick(face, "BREAKING", W - SX(20), room * 56 / 100, b1, k1) ? sfCap(b1) * k1 : 0;
        const int h2 = sfPick(face, "NEWS", W - SX(20), room - h1 - gap, b2, k2) ? sfCap(b2) * k2 : 0;
        const int y = top + (room - h1 - gap - h2) / 2;
        sfHuge(t, face, W / 2, y, "BREAKING", W - SX(20), room * 56 / 100, C_WHITE, rgb(110, 0, 0));
        sfHuge(t, face, W / 2, y + h1 + gap, "NEWS", W - SX(20), room - h1 - gap, C_YEL, rgb(110, 0, 0));
    }
    // The deck's words go on last: a VCR printed them over everything.
    if (s_look >= 4 && decking) { if (s_deck.kind == 1) osdLine(t, 'I', "PAUSE"); else osdLine(t, 'R', "REW"); }
    if (s_look >= 4 && s_idx == 1 && segT0 < 1800 && ((segT0 / 400) & 1) == 0) osdLine(t, 'P', "PLAY");
    if (s_look >= 1 && it.kind == Seg::IDENT && segT0 + 700 >= it.ms) vcrBlue(t, now, 'S', "STOP");
    // The remote's on-screen numbers: the channel after a skip, the sleep timer.
    if (pending(now, s_chUntil)) { char ch[8]; snprintf(ch, sizeof ch, "CH %02d", s_idx + 1); txtNow(t, 8 + 1, 6 + 1, ch, C_BLACK, TS * 3); txtNow(t, 8, 6, ch, C_GRN, TS * 3); }
    if (s_sleepAt && now + 60000u > s_sleepAt) { char sl[12]; snprintf(sl, sizeof sl, "SLEEP %lu", (unsigned long)((s_sleepAt > now ? s_sleepAt - now : 0) / 1000)); txtNow(t, 9, H - STRIP_H - 8 * (TS + 1) - 5, sl, C_BLACK, TS + 1); txtNow(t, 8, H - STRIP_H - 8 * (TS + 1) - 6, sl, C_GRN, TS + 1); }
    if (remoteLayer(t, now)) {}
    else if (it.kind == Seg::REMOTEHOW && segT0 >= 4500 && segT0 < 14500) remoteHowOverlay(t, now, segT0 - 4500);
    // April Fools: the whole show upside down, and nobody mentions it.
    if (s_hol == HO_FOOLS && s_fb && !s_remote) {
        if (s_pull) s_pull();
        std::reverse(s_fb, s_fb + (size_t)s_fbW * s_fbH);
        if (s_push) s_push();
    }
    // Remember what was said, so the next loop says something else.
    if (advance && (now / LINE_MS) != (s_lastNow / LINE_MS)) {
        for (uint8_t b = 0; b < 32; b++) s_lastPick[b] = (uint8_t)(hash32(s_loop * 977u + b * 131u) % 8);
    }
    s_lastNow = now;
}

// A crowded room is dozens of catches an hour. The show cuts in for one,
// then holds the rest for a while (longer for the everyday kinds), counting
// them on the crawl; a tag that is following you gets in sooner.
// BREAKING is for news: a device's first catch, and once more on the day it
// starts following you. A device coming round again is not news: it's on the
// log and in the stories, not cut in. Kept for the power-on (48 devices; the
// oldest go first).
struct BrokeSeen { uint32_t mac; bool follow; uint16_t min; };   // min: minutes of uptime, last on the air
BrokeSeen s_broke[48]; uint8_t s_brokeN = 0, s_brokeAt = 0;
// Police gear is news again after half an hour. Asking marks nothing: a catch
// held off the air used to be marked as shown, and then never was.
constexpr uint16_t NEWS_AGAIN_MIN = 30;
static bool breakingIsNews(const Detection& d, uint32_t now, bool aired) {
    const bool must = MustHear::is(d);
    const uint16_t nowMin = (uint16_t)(now / 60000u);
    uint32_t mh = 2166136261u; for (int i = 0; i < 6; i++) mh = (mh ^ d.mac[i]) * 16777619u;
    const bool follow = d.stops >= 2 && isTracker(d.type);
    for (uint8_t i = 0; i < s_brokeN; i++) {
        if (s_broke[i].mac != mh) continue;
        const bool again = must && (uint16_t)(nowMin - s_broke[i].min) >= NEWS_AGAIN_MIN;
        if (!again && (!follow || s_broke[i].follow)) return false;
        if (aired) { if (follow) s_broke[i].follow = true; s_broke[i].min = nowMin; }
        return true;   // it was news; now it's following you
    }
    if (!aired) return true;
    s_broke[s_brokeAt] = { mh, follow, nowMin };
    s_brokeAt = (uint8_t)((s_brokeAt + 1) % 48); if (s_brokeN < 48) s_brokeN++;
    return true;
}
void uiSignalBreaking(const Detection& d, uint32_t now) {
    if (advOn()) { if (s_heldBreaks < 999) s_heldBreaks++; return; }
    if (fightOn() && !MustHear::is(d)) { if (s_heldBreaks < 999) s_heldBreaks++; return; }   // a game being played: only the serious ones cut in
    // A tracker (an AirTag and the like) only breaks in once it is following
    // you, seen at two places or more: one just passing is a guest story,
    // not BREAKING (2026-12-19).
    if (isTracker(d.type) && d.stops < 2) return;
    if (!breakingIsNews(d, now, false)) return;
    const bool must = MustHear::is(d);
    const bool follow = d.stops >= 2;
    const Seg nxt = s_runN && s_idx + 1 < s_runN ? s_run[s_idx + 1].kind : Seg::STATIC;
    const uint32_t gap = follow ? 90000u : isTracker(d.type) || d.type == DetectionType::RING ? 300000u : 180000u;
    const Seg cur = s_runN ? s_run[s_idx].kind : Seg::STATIC;
    if (s_breakPending || cur == Seg::BREAKING || cur == Seg::ROUNDUP || (!must && s_lastBreakAt && now - s_lastBreakAt < gap && nxt != Seg::BREAKING)) { if (s_heldBreaks < 999) s_heldBreaks++; return; }
    copyGuest(s_break, d, now);
    s_break.hot = true;
    s_breakMust = must;
    breakingIsNews(d, now, true);
    s_breakPending = true;
    s_lastBreakAt = now ? now : 1;
}

bool uiSignalMovieHolds(const Detection& d) {
    if (advOn()) return true;   // a game keeps the screen: the loop says it over the picture
    if (!s_runN || !isMovieNight(s_run[s_idx].kind)) return false;
    if (d.stops >= 2 && isTracker(d.type)) return false;
    return !MustHear::is(d) || Theater::ready();   // a film off the card keeps its place; the loop says it over the picture
}
// Room for a serious catch right now? Not on top of another: it waits its few
// seconds, still owed.
bool uiSignalCanBreak() {
    if (advOn()) return true;
    if (!s_runN) return false;
    const Seg cur = s_run[s_idx].kind;
    return !s_breakPending && cur != Seg::BREAKING && cur != Seg::ROUNDUP;
}

// Upside down on April Fools: a tap lands where the picture is.
static void flipTap(int& x, int& y) { if (s_hol == HO_FOOLS && s_fb && !s_remote) { x = W - 1 - x; y = H - 1 - y; } }
bool uiSignalHitMonitor(int x, int y) {
    flipTap(x, y);
    if (s_remote) return false;
    return s_story >= 0 && s_monW > 0 && x >= s_monX && x < s_monX + s_monW && y >= s_monY && y < s_monY + s_monH;
}
bool uiSignalHitRange(int x, int y) {
    if (s_remote || !s_rgW) return false;
    return x >= s_rgX && x < s_rgX + s_rgW && y >= s_rgY && y < s_rgY + s_rgH;
}
bool uiSignalHitMode(int x, int y, int, int) {
    flipTap(x, y);
    if (s_remote) return false;
    return x >= s_modeX && x < s_modeX + s_modeW && y >= s_modeY && y < s_modeY + s_modeH;
}
// The remote's MOVIE: tonight's feature (or the double bill), next and now.
void uiSignalMovie(uint32_t now) {
    advClose();
    if (!s_runN) return;
    s_movieMode = true;
    if (isMovieNight(s_run[s_idx].kind)) return;
    if (s_runN >= RUN_CAP) s_runN = RUN_CAP - 1;
    for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1];
    s_run[s_idx + 1] = creatureNight() ? Item{ Seg::CREATURE, CREATURE_MS, 0 } : Item{ Seg::BACKROW, BACKROW_MS, 0 }; s_runN++;
    advanceTo(s_idx + 1, now);
}
// NOW SHOWING's pick: the film plays next, in movie mode (the reels then
// take turns after it), whatever was on.
void uiSignalPlayFilm(const char* base, uint32_t now) {
    if (advStart(base)) return;   // a point-and-click: it has the screen, not a segment
    if (!s_runN) return;
    Theater::pick(base);
    s_filmTry = 0; s_filmWant = true;
    if (s_swOn) { s_swUntil = 0; s_swOn = false; }
    s_movieMode = true;
    if (s_runN >= RUN_CAP) s_runN = RUN_CAP - 1;
    for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1];
    s_run[s_idx + 1] = Item{ Seg::BACKROW, BACKROW_MS, 0 }; s_runN++;
    advanceTo(s_idx + 1, now);
}
void uiSignalSkip(uint32_t now) {
    advClose();
    s_filmWant = false;   // NEXT out of a card film: the show's own from here
    if (s_movieMode) { s_movieMode = false; while (s_idx + 1 < s_runN && isMovieNight(s_run[s_idx + 1].kind)) s_idx++; }   // NEXT ends movie mode: on to the news
    else if (s_swOn && s_runN && !isMovieNight(s_run[s_idx].kind)) {   // NEXT ends [sw]: back to the news (an hour of it, at 3 AM)
        if (slotNow() == SL_OFFAIR) s_swSkipUntil = s_showClock + 3600000u;
        s_swUntil = 0; s_swOn = false; s_fresh = true; s_chUntil = now + 1200;
        return;
    }
    if (s_idx + 1 < s_runN) advanceTo(s_idx + 1, now);
    else s_fresh = true;
    s_chUntil = now + 1200;
}
// The movie remote's NEWSROOM: out of movie night (ours or a card film),
// straight on to the news.
void uiSignalNewsroom(uint32_t now) {
    advClose();
    s_filmWant = false; s_movieMode = false;
    while (s_idx + 1 < s_runN && isMovieNight(s_run[s_idx + 1].kind)) s_idx++;
    if (s_idx + 1 < s_runN) advanceTo(s_idx + 1, now);
    else s_fresh = true;
    s_chUntil = now + 1200;
}
// MENU on the remote: main.cpp opens Settings (once), and BACK comes to the show.
static bool s_menuWant = false;
bool uiSignalTakeMenu() { const bool w = s_menuWant; s_menuWant = false; return w; }
static bool s_modeWant = false;
bool uiSignalTakeMode() { const bool w = s_modeWant; s_modeWant = false; return w; }
void uiSignalTouch(bool down) {
    if (advOn()) { advTouch(down); return; }
    if (s_gDown && !down && gameBusy(millis())) s_gBusyUntil = millis() + 1500;   // a finger lifted mid-game: its tap stays the game's
    s_gDown = down;
}
bool uiSignalWantsHold() { return advOn() ? advWantsHold() : gameHoldNear(); }
bool uiSignalTakeSnooze(uint8_t* mac) {
    if (!s_knowPending) return false;
    s_knowPending = false; memcpy(mac, s_knowMac, 6); return true;
}
bool uiSignalTap(int x, int y, uint32_t now) {
    if (advOn() && !s_remote) return advTap(x, y, now);
    flipTap(x, y);
    if (!s_remote && s_runN && (s_run[s_idx].kind == Seg::HEADROOM || s_run[s_idx].kind == Seg::CARDBUMP)) { uiSignalSkip(now); return true; }   // a tap: back to the show
    if (!s_remote && s_knowW && x >= s_knowX && x < s_knowX + s_knowW && y >= s_knowY && y < s_knowY + s_knowH) {
        // YAH, I KNOW: snoozed (main.cpp), and on with the show.
        s_knowPending = true; s_knowW = 0;
        if (s_idx + 1 < s_runN) advanceTo(s_idx + 1, now); else s_fresh = true;
        return true;
    }
    if (s_remote) {
        s_remoteAt = now;
#if SQUACH_MESH
        if (s_mailPage) { mailTap(x, y, now); return true; }
#endif
        if (s_textPage) { if (textPageTap(x, y)) s_textPage = false; return true; }   // MOVIE TEXT: the next choice, or BACK
        if (s_picker) {   // NOW SHOWING: a film or game, SURPRISE ME, a tab, or BACK to the remote
            const int k = pickerTap(x, y);
            if (k == PICK_BACK) s_picker = false;
            else if (k == PICK_TAB0 || k == PICK_TAB1) { s_pickTab = k == PICK_TAB1; s_pickPage = 0; s_pickN = pickRelist(); if (!s_pickN) s_picker = false; }
            else if (k == PICK_PREV) { if (s_pickPage > 0) s_pickPage--; }
            else if (k == PICK_MORE) s_pickPage++;      // pickerCell holds it to the last page
            else if (k == PICK_ANY) {   // one of this tab's, at random
                int n = 0; for (int i = 0; i < s_pickN; i++) n += pickShown(i);
                if (n) { int r = (int)(hash32(now) % (uint32_t)n); for (int i = 0; i < s_pickN; i++) if (pickShown(i) && r-- == 0) { char b[40]; snprintf(b, sizeof b, "%s", s_pickList[i].base); s_remote = false; uiSignalPlayFilm(b, now); break; } }
            }
            else if (k >= 0 && k < s_pickN) { char b[40]; snprintf(b, sizeof b, "%s", s_pickList[k].base); s_remote = false; uiSignalPlayFilm(b, now); }
            return true;
        }
        const int r = remoteTap(x, y, now);
        if (r == 5) { s_textPage = true; return true; }
#if SQUACH_MESH
        if (r == 10) { openMail(now, false); return true; }
#endif
        if (r == 6 || r == 7) {   // MOVIES or GAMES: the card's, to pick from
            s_pickTab = r == 7; s_pickPage = 0;
            if (s_pickTab == 1 && !s_remoteGameN) s_pickTab = 0; else if (s_pickTab == 0 && !s_remoteFilmN && s_remoteGameN) s_pickTab = 1;
            s_pickN = pickRelist();
            if (s_pickN > 0) s_picker = true; else s_remoteFilms = s_remoteGames = false;
            return true;
        }
        if (r) s_remote = false;
        if (r == 8) s_menuWant = true;
        if (r == 9) s_modeWant = true;
        if (r == 2 && s_remoteMovie) uiSignalNewsroom(now);
        else if (r == 2) uiSignalSkip(now);
        if (r == 3) uiSignalMovie(now);
        if (r == 4) {   // the hidden [sw]: on for twenty minutes, or off again (as NEXT)
            if (s_swOn) uiSignalSkip(now);
            else { advClose(); s_swUntil = s_showClock + SW_TAKE_NOCLOCK; s_swSkipUntil = 0; s_movieMode = false; s_fresh = true; s_chUntil = now + 1200; }
        }
        return true;
    }
    // TV on the strip opens the remote at any time, a game included: the way out
    // of a game is the remote (NEXT, SWT3K, the menu, MODE), and the game's own
    // taps are all above the strip.
    if (s_tvW && x >= s_tvX && x < s_tvX + s_tvW && y >= s_tvY && y < s_tvY + s_tvH) { uiSignalOpenRemote(now); return true; }
#if SQUACH_MESH
    // The news bar while it has a message or an invite, and the letter Squachy
    // is reading out.
    if (s_mbW && x >= s_mbX && x < s_mbX + s_mbW && y >= s_mbY && y < s_mbY + s_mbH) { uiSignalMailKey(now); return true; }
    if (s_letW && s_run[s_idx].kind == Seg::MAIL && x >= s_letX && x < s_letX + s_letW && y >= s_letY && y < s_letY + s_letH) {
        const uint32_t seq = s_mailOnAir; uiSignalOpenRemote(now); openMail(now, true, seq); return true;
    }
#endif
    if (gameTap(x, y, now)) return true;   // a game reel's choices
    if (s_run[s_idx].kind == Seg::APART && apartTap(x, y, now)) return true;
    if (s_run[s_idx].kind == Seg::FIGHT && fightTap(x, y, now)) return true;
    // The call-in line, from the desk.
    if (s_run[s_idx].kind == Seg::DESK && s_callW && x >= s_callX && x < s_callX + s_callW && y >= s_callY && y < s_callY + s_callH && s_runN < RUN_CAP) {
        for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1];
        s_run[s_idx + 1] = { Seg::CALL, 9300, 0 }; s_runN++;
        advanceTo(s_idx + 1, now);
        return true;
    }
    return false;
}
void uiSignalOpenRemote(uint32_t now) {
    s_remote = true; s_remoteAt = now;
    // MOVIES and GAMES only for what the card has; the movie remote over movie night
    s_remoteFilms = s_remoteGames = false; s_remoteFilmN = s_remoteGameN = 0; s_showsPage = false; s_packHintAt = 0;
    {   int f = 0, g = 0; Theater::count(&f, &g);   // no list needed just to count: the CYD has no 2.8 KB block to spare
        s_remoteFilmN = (uint8_t)(f > 255 ? 255 : f); s_remoteGameN = (uint8_t)(g > 255 ? 255 : g); }
    s_remoteFilms = s_remoteFilmN > 0; s_remoteGames = s_remoteGameN > 0;
    s_remoteMovie = s_movieMode || s_filmWant || (s_runN && isMovieNight(s_run[s_idx].kind));
}
#if SQUACH_MESH
// Answer whatever the news bar is showing: an invite, else the mail.
void uiSignalMailKey(uint32_t now) {
    if (inviteAsked()) { s_inviteWant = true; return; }
    const uint32_t seq = s_mailTold < MeshTalk::inboxTotal() ? s_mailTold + 1 : 0;
    uiSignalOpenRemote(now); openMail(now, true, seq);
}
bool uiSignalTakeType()   { const bool w = s_typeWant;   s_typeWant = false;   return w; }
bool uiSignalTakeInvite() { const bool w = s_inviteWant; s_inviteWant = false; return w; }
#endif
void uiSignalSetIntroOk(bool ok) { s_introOk = ok; }
bool uiSignalTakeIntro() { const bool w = s_introWant; s_introWant = false; return w; }
bool uiSignalRemoteUp() { return s_remote; }
uint8_t uiSignalRemoteKeys(int16_t* xs, int16_t* ys, int16_t* ws, int16_t* hs, uint8_t cap) {
    uint8_t n = 0;
    auto add = [&](int x, int y, int w, int h) {
        if (n >= cap || w <= 0 || h <= 0) return;
        xs[n] = (int16_t)x; ys[n] = (int16_t)y; ws[n] = (int16_t)w; hs[n] = (int16_t)h; n++;
    };
    int x, y, w, h;
    if (advOn() && !s_remote) { advStops(add); return n; }
    if (!s_remote && s_runN && s_run[s_idx].kind == Seg::FIGHT) {   // THE MAIN EVENT: TV first, then PLAY; in a game its own keys, then TV
        if (!s_bt.play) add(s_tvX, s_tvY, s_tvW, s_tvH);
        if (s_bt.play && s_bt.ph == P_PICK) for (int i = 0; i < BOXERS; i++) { boxCell(i, x, y, w, h); add(x, y, w, h); }
        for (const auto& k : s_fb4) add(k[0], k[1], k[2], k[3]);
        if (s_bt.play) add(s_tvX, s_tvY, s_tvW, s_tvH);
        return n;
    }
    if (!s_remote) {   // no remote up: a game's choices, then TV for the way out
        if (!Theater::game() || !s_runN || s_run[s_idx].kind != Seg::BACKROW) return 0;
        if (s_gState == G_CHOOSE && !s_filmEnd) for (uint8_t i = 0; i < s_gBtnN; i++) add(s_gBtn[i][0], s_gBtn[i][1], s_gBtn[i][2], s_gBtn[i][3]);
        if (s_gAgain) add(s_gBtn[4][0], s_gBtn[4][1], s_gBtn[4][2], s_gBtn[4][3]);
        if (s_gRew)   add(s_gBtn[5][0], s_gBtn[5][1], s_gBtn[5][2], s_gBtn[5][3]);
        if (n) add(s_tvX, s_tvY, s_tvW, s_tvH);
        return n;
    }
#if SQUACH_MESH
    if (s_mailPage) {   // the three answers, TYPE, the older and newer keys, BACK
        for (int i : { MC_R0, MC_R0 + 1, MC_R0 + 2, MC_TYPE, MC_OLDER, MC_NEWER, MC_BACK }) { mailCell(i, x, y, w, h); add(x, y, w, h); }
        return n;
    }
#endif
    if (s_textPage) {
        for (int i = 0; i < TXT_N; i++) { textCell(i, x, y, w, h); add(x, y, w, h); }
        textCell(TXT_BACK, x, y, w, h); add(x, y, w, h);
        return n;
    }
    if (s_picker) {   // NOW SHOWING: this page's, SURPRISE ME, the page keys, the tabs, BACK
        for (int i = 0; i <= s_pickN; i++) {
            const int c = i == s_pickN ? PICK_ANY : i;
            if (c >= 0 && !pickShown(c)) continue;
            pickerCell(c, x, y, w, h); add(x, y, w, h);
        }
        for (int c : { PICK_PREV, PICK_MORE }) { pickerCell(c, x, y, w, h); add(x, y, w, h); }
        if (pickTabs()) for (int c : { PICK_TAB0, PICK_TAB1 }) { pickerCell(c, x, y, w, h); add(x, y, w, h); }
        pickerCell(PICK_BACK, x, y, w, h); add(x, y, w, h);
        return n;
    }
    int keys[ShowMem::S_N + 14];
    const int nk = remoteKeys(keys);   // NEXT first: where the ball lands
    for (int k = 0; k < nk; k++) { remoteCell(keys[k], x, y, w, h); add(x, y, w, h); }
    return n;
}
void uiSignalRemoteBack() {
    s_remoteAt = millis();
#if SQUACH_MESH
    if (s_mailPage) { s_mailPage = false; if (s_mailDirect) s_remote = false; return; }
#endif
    if (s_textPage) s_textPage = false;
    else if (s_picker) s_picker = false;
    else if (s_showsPage) s_showsPage = false;
    else s_remote = false;
}
bool uiSignalKeyAt(char c, int& x, int& y) {
    if (s_remote || !s_runN) return false;
    auto at = [&](int bx, int by, int bw, int bh) { x = bx + bw / 2; y = by + bh / 2; return bw > 0 && bh > 0; };
    bool ok = false;
    if (c == 'm') ok = at(s_modeX, s_modeY, s_modeW, s_modeH);
    else if (c == 't') ok = at(s_tvX, s_tvY, s_tvW, s_tvH);
    else if (c == 'i') ok = s_story >= 0 && at(s_monX, s_monY, s_monW, s_monH);
    else if (c == 'c') ok = s_run[s_idx].kind == Seg::DESK && at(s_callX, s_callY, s_callW, s_callH);
    else if (c == 'y') ok = at(s_knowX, s_knowY, s_knowW, s_knowH);
    else if (c == 'l') return at(s_rgX, s_rgY, s_rgW, s_rgH);   // the one test that reads the screen unflipped
    if (ok) flipTap(x, y);
    return ok;
}
bool uiSignalSleepDue() { const bool d = s_sleepDue; s_sleepDue = false; return d; }

#if defined(SQW_AD_LAB)
// ---- the Ad Lab (the emulator's editor) ------------------------------------------
namespace {
struct PalName { const char* n; Pal p; };
const PalName PALS[] = { { "CAM", PAL_CAM }, { "HOT", PAL_HOT }, { "RED", PAL_RED }, { "GRN", PAL_GRN }, { "GOLD", PAL_GOLD },
                         { "PURP", PAL_PURP }, { "DARK", PAL_DARK }, { "LIT", PAL_LIT }, { "CLEAR", PAL_CLEAR }, { "MORN", PAL_MORN },
                         { "LATE", PAL_LATE }, { "SPOOK", PAL_SPOOK }, { "XMAS", PAL_XMAS }, { "GREY", PAL_GREY } };
const char* const POSES[] = { "NONE", "HIGH_FIVE", "LOW_FIVE", "FIST", "STARTLED", "DANCE", "PUMP", "SLEEPY", "STRETCH", "LAUGH", "SALUTE", "BOW",
                        "HUG", "SAD", "GRR", "CROUCH", "PULL", "WIGGLE", "CHEER", "SELFIE", "HOWL", "POINT", "STRAIN", "COVER",
                        "LOOK_AROUND", "HANDS_UP", "SCRATCH", "KICK", "KICK_LEFT" };
std::string s_json;
void jstr(const char* k, const char* v, bool comma = true) {
    s_json += '"'; s_json += k; s_json += "\":\"";
    for (const char* p = v ? v : ""; *p; p++) { if (*p == '"' || *p == '\\') s_json += '\\'; s_json += *p; }
    s_json += comma ? "\"," : "\"";
}
void jnum(const char* k, int v, bool comma = true) { char b[48]; snprintf(b, sizeof b, "\"%s\":%d%s", k, v, comma ? "," : ""); s_json += b; }
int palIndex(const Pal& p) { for (int i = 0; i < (int)(sizeof PALS / sizeof PALS[0]); i++) if (PALS[i].p.a == p.a && PALS[i].p.b == p.b) return i; return 0; }
}
const char* uiSignalLabJson() {
    s_json = "{\"ads\":[";
    for (uint8_t i = 0; i < ADS_N; i++) {
        const Ad& a = ADS[i]; s_json += i ? ",{" : "{";
        jnum("outfit", a.outfit); jnum("pose", (int)a.pose); jnum("bg", (int)a.bg); jnum("pal", palIndex(a.pal)); jnum("fmt", a.fmt);
        jstr("name", a.name); jstr("tag", a.tag); jstr("legal", a.legal); jstr("word", a.word); jstr("a", a.a); jstr("b", a.b); jstr("c", a.c); jstr("phone", a.phone, false);
        s_json += "}";
    }
    s_json += "],\"beats\":[";
    for (uint8_t f = 0; f < 3; f++) { s_json += f ? ",[" : "["; for (uint8_t i = 0; i < AD_BEATS[f].n; i++) { char b[12]; snprintf(b, sizeof b, "%s%u", i ? "," : "", (unsigned)AD_BEATS[f].ms[i]); s_json += b; } s_json += "]"; }
    s_json += "],\"outfits\":[";
    for (uint8_t i = 0; i < Squachy::outfitCount(); i++) { s_json += i ? ",\"" : "\""; s_json += Squachy::outfitNameAt(i); s_json += "\""; }
    s_json += "],\"poses\":[";
    for (int i = 0; i < (int)(sizeof POSES / sizeof POSES[0]); i++) { s_json += i ? ",\"" : "\""; s_json += POSES[i]; s_json += "\""; }
    s_json += "],\"bgs\":[";
    for (uint8_t i = 0; i < Settings::BACKGROUND_COUNT; i++) { s_json += i ? ",\"" : "\""; s_json += Settings::backgroundName((Settings::Background)i); s_json += "\""; }
    s_json += "],\"pals\":[";
    for (int i = 0; i < (int)(sizeof PALS / sizeof PALS[0]); i++) { s_json += i ? ",\"" : "\""; s_json += PALS[i].n; s_json += "\""; }
    char g[48]; snprintf(g, sizeof g, "],\"gap\":%u}", (unsigned)(s_adGapMs / 1000)); s_json += g;
    return s_json.c_str();
}
void uiSignalLabSet(int i, const char* field, const char* v) {
    if (i < 0 || i >= ADS_N || !field || !v) return;
    Ad& a = ADS[i]; const int n = atoi(v);
    if (!strcmp(field, "outfit")) a.outfit = (int8_t)n;
    else if (!strcmp(field, "pose")) a.pose = (VP)n;
    else if (!strcmp(field, "bg")) a.bg = (Settings::Background)n;
    else if (!strcmp(field, "pal")) { if (n >= 0 && n < (int)(sizeof PALS / sizeof PALS[0])) a.pal = PALS[n].p; }
    else if (!strcmp(field, "fmt")) a.fmt = (uint8_t)(n < 0 ? 0 : n > 2 ? 2 : n);
    else {
        const char* d = strdup(v);   // a few bytes leaked per edit: the emulator's editor only
        if (!strcmp(field, "name")) a.name = d; else if (!strcmp(field, "tag")) a.tag = d; else if (!strcmp(field, "legal")) a.legal = d;
        else if (!strcmp(field, "word")) a.word = d; else if (!strcmp(field, "a")) a.a = d; else if (!strcmp(field, "b")) a.b = d;
        else if (!strcmp(field, "c")) a.c = d; else if (!strcmp(field, "phone")) a.phone = d;
    }
}
void uiSignalLabBeat(int fmt, int i, int ms) { if (fmt >= 0 && fmt < 3 && i >= 0 && i < AD_BEATS[fmt].n) AD_BEATS[fmt].ms[i] = (uint16_t)(ms < 200 ? 200 : ms > 20000 ? 20000 : ms); }
void uiSignalLabGap(int sec) { s_adGapMs = (uint32_t)(sec < 0 ? 0 : sec) * 1000u; }
#endif
#if !defined(ESP_PLATFORM)   // the emulator's hook (sim/main_sim.cpp), lab build or not
void uiSignalSolo(int kind, int arg) { s_soloKind = (int8_t)kind; s_soloArg = (uint8_t)arg; s_fresh = true; if (getenv("SQUACHSIM_PETSALL")) s_petsAll = true; }
#endif
void uiSignalForce(int slot, int hol, int rare) { s_forceSlot = (int8_t)slot; s_forceHol = (int8_t)hol; s_forceRare = (int8_t)rare; s_fresh = true; }
void uiSignalSetBuffer(uint8_t* fb, int w, int h) { s_fb = fb; s_fbW = w; s_fbH = h; }
void uiSignalSetLook(uint8_t pass) { s_look = pass > 5 ? 5 : pass; }
void uiSignalSetBufferHooks(void (*pull)(), void (*push)()) { s_pull = pull; s_push = push; }
void uiSignalSetDemo(bool on) { s_demo = on; }
void uiSignalSetAnchor(int st) { s_forceAnchor = (int8_t)st; s_fresh = true; }
// SERIOUS MODE's alert borrows the advice: the three lines, nothing else.
const char* const* uiSignalSteps(DetectionType t, const char* title) { return Todo::card(t, title).step; }
const uint8_t* uiSignalStoryMac() { return s_story >= 0 ? s_guest[s_story].mac : nullptr; }
#endif // !SQW_STEPPING_STONE
