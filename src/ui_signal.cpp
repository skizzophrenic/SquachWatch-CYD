// SquachWatch-CYD -- SIGNAL MODE. See ui_signal.h.
// Not in the old two-slot stepping-stone build (extra_script.py).
#if !defined(SQW_STEPPING_STONE)
#include "ui_signal.h"
#include "theme.h"
#include "squachy.h"
#include "settings.h"
#include "clock.h"
#include "privacy.h"
#include "detection_info.h"
#include "show_memory.h"
#include "regulars.h"
#include "sound.h"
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
inline float unit(uint32_t x) { return (hash32(x) & 0xFFFF) / 65536.0f; }
// Motion: how far through [a, b) t is, and two curves.
inline float prog(uint32_t t, uint32_t a, uint32_t b) { return t <= a ? 0.0f : t >= b ? 1.0f : (float)(t - a) / (float)(b - a); }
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

// ---- the rundown -------------------------------------------------------------
enum class Seg : uint8_t { STATIC, HIJACK, OPEN, DESK, GUEST, BREAKING, FIELD, BUMPER, AD, WEATHER, MAIL, NUMBERS, MUSIC, SIGNOFF, IDENT,
                          PREV, GUIDE, CAST, SQUAD, WEEK, TELETHON, COLLECT, CALL, OFFAIR, NYE, BDAY };
struct Item { Seg kind; uint16_t ms; uint8_t arg; };   // arg: the guest slot or the ad
constexpr uint8_t RUN_CAP = 24;
Item     s_run[RUN_CAP];
uint8_t  s_runN = 0, s_idx = 0;
uint32_t s_segStart = 0, s_loop = 0, s_lastNow = 0;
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
int8_t  s_story = -1;           // the guest a tap opens, or -1
Guest   s_break;                // a fresh catch that cut in
bool    s_breakPending = false;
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
bool    s_hijackDesk = false;     // the band has the desk (RA_HIJACK's DESK)
// The remote: open or not, the sleep timer, the channel number after a skip,
// and where its chip on the strip was drawn.
bool     s_remote = false;
uint32_t s_remoteAt = 0;        // the last tap on it: left alone 15 s, it closes
uint32_t s_sleepAt = 0;
bool     s_sleepDue = false, s_sleepSignoff = false;
uint32_t s_chUntil = 0;
int16_t  s_tvX = 0, s_tvY = 0, s_tvW = 0, s_tvH = 0;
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
// Who sits at the desk tonight.
Costume castHost() {
    if (s_hijackDesk) return CAST_BAND;
    if (s_rare == RA_STANDIN) return wear(O_SHARK);
    if (s_hol == HO_HALLOWEEN) return wear(O_SHAMBLER);
    if (s_hol == HO_SQUACHMAS) return wear(O_PARKA);
    return CAST_HOST;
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
const char* anchorName() { return s_hijackDesk ? "KILOWATT" : s_rare == RA_STANDIN ? "BRUCE" : s_rare == RA_1957 ? "SQUACHY SR." : "SQUACHY"; }
const char* anchorRole() {
    if (s_hijackDesk) return "ANCHOR * SELF-APPOINTED";
    if (s_rare == RA_STANDIN) return "FILLING IN * NOT AN ANCHOR";
    if (s_rare == RA_1957) return "ANCHOR * 1957";
    if (s_slot == SL_MORNING) return "GOOD MORNING HTP";
    if (s_slot == SL_LATE) return "HTP AFTER DARK";
    if (s_slot == SL_FRIDAY) return "FRIDAY NIGHT SPECIAL";
    return "ANCHOR * HTP NEWS";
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
};
const Line L_QUIET[] = {
    { 'H', "QUIET NIGHT.|%K ON THE LOG.|I'LL ALLOW IT." },
    { 'B', "NOBODY'S HERE.|PLAY THE AD." },
    { 'H', "A QUIET ROOM IS|STILL A ROOM.|BACK AFTER THIS." },
    { 'H', "NOTHING ON THE|MONITOR. THAT'S|THE GOOD KIND." },
};
// Guests, by what they are. Slot 0 is the introduction; the rest are the
// interview, and the band gets a word in.
const Line L_GUEST[] = {   // anything without a bank of its own
    { 'H', "OUR NEXT GUEST:|%N." },
    { 'H', "%N. -%D dBm.|IT'S IN THIS ROOM.|NOBODY LICK IT." },
    { 'B', "DO YOU GET|DENTAL?" },
    { 'G', "[ %T ]|[ -%D dBm ]" },
    { 'H', "%M WITH US.|THAT'S A REGULAR." },
    { 'H', "TAP THE MONITOR.|SEE HOW DEEP|THIS GOES." },
    { 'B', "IT BEEPS.|I BEEP. WE'RE|BASICALLY FAMILY." },
    { 'H', "IT HAS A NAME.|I'M NOT SAYING IT.|TAP FOR THAT." },
};
const Line L_G_CAM[] = {
    { 'H', "OUR NEXT GUEST|IS A CAMERA.|SMILE." },
    { 'H', "SO. WHO'S|WATCHING WHO?|DON'T ANSWER." },
    { 'B', "IT'S RECORDING.|I'M NOT SIGNING|A RELEASE." },
    { 'H', "ACT NATURAL.|BLINK. NOT|THAT MUCH." },
    { 'G', "[ NO COMMENT ]" },
    { 'H', "YOU'RE ON SOMEBODY|ELSE'S CAMERA.|WAVE. OR DON'T." },
    { 'B', "DOES IT HAVE|A GOOD SIDE?|I HAVE ONE." },
    { 'H', "%M OF|FOOTAGE. ALL OF|IT ME. TALKING." },
    { 'H', "THERE'S NO LIGHT|ON IT. THAT'S|THE POINT." },
};
const Line L_G_TAG[] = {
    { 'H', "A TAG.|IT'S NOT YOURS.|IS IT YOURS?" },
    { 'H', "%P.|SAME TAG.|THAT'S A PATTERN." },
    { 'B', "CHECK YOUR BAG.|CHECK YOUR CAR.|CHECK YOUR HAT." },
    { 'G', "[ BEEP ]" },
    { 'H', "IT KNOWS WHERE|YOU ARE. SO DO I.|I'M NICER." },
    { 'H', "TAP THE MONITOR.|FIND OUT WHOSE." },
    { 'B', "IT'S TINY.|THAT'S HOW|THEY GET YOU." },
    { 'H', "%M.|THAT'S NOT A TAG.|THAT'S A PET." },
};
const Line L_G_DRONE[] = {
    { 'H', "A DRONE.|LOOK UP. WAVE.|OR DON'T." },
    { 'B', "I'M NOT GOING|UP THERE.|I'M A BAND." },
    { 'H', "%N, -%D dBm.|THAT'S OVER THE|HOUSE. ROUGHLY." },
    { 'G', "[ BZZZZZZ ]" },
    { 'H', "NOT A BIRD.|NOT A PLANE.|IT HAS A CAMERA." },
    { 'H', "IT CAN SEE THE|ROOF. THE ROOF|IS FINE. I THINK." },
    { 'B', "CAN IT CARRY|A SANDWICH?|ASKING FOR ME." },
};
const Line L_G_HACK[] = {
    { 'H', "A HACKER.|MESS WITH THE BEST.|YOU KNOW THE REST." },
    { 'B', "IS IT ELITE?|IT'S NOT ELITE.|IT'S A DOLPHIN." },
    { 'H', "SOMEBODY'S|PLAYING ON|OUR CHANNEL." },
    { 'G', "[ 31337 ]" },
    { 'H', "I TOLD YOU.|CHANGE YOUR|PASSWORD." },
    { 'H', "THAT WIFI IS NOT|YOUR WIFI. DON'T|ASK WHOSE." },
    { 'B', "TYPE FASTER.|THAT'S HOW|IT WORKS. RIGHT?" },
    { 'H', "HACK THE PLANET.|NOT THE ROOM.|THE ROOM IS MINE." },
};
const Line L_G_LISTEN[] = {
    { 'H', "IT'S LISTENING.|SAY SOMETHING|NICE." },
    { 'B', "HI, LISTENER.|THIS ONE'S|FOR YOU." },
    { 'H', "SMART GLASSES.|SMARTER THAN|THE GLASSES GUY." },
    { 'G', "[ RECORDING ]" },
    { 'H', "%N IS TAKING|NOTES. SO IS|THE BAND. BADLY." },
    { 'H', "WHISPER.|IT STILL HEARS YOU.|WHISPER ANYWAY." },
    { 'B', "I SAID NOTHING.|FOR THE RECORD.|THEIR RECORD." },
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
    { 'H', "THE ROOM IS DARK.|THE ROOM IS|STILL A ROOM." },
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
    { "MY PASSWORD IS|'GOD'. DON'T|TELL ANYONE.",          "SOMEBODY TOLD|EVERYONE. NEW|PASSWORD: 'LOVE'." },
    { "THE WEATHER MAN|IS A PARKA.|WE'RE LOOKING INTO IT.", "THE PARKA IS|FINE. IT'S THE|MAN WE LOST." },
    { "SOMEBODY LEFT A|GARBAGE FILE ON|MY DESK. OPENING IT.", "THE GARBAGE FILE|WAS A RECIPE.|FOR GARBAGE." },
};
constexpr uint8_t GAGS_N = sizeof(GAGS) / sizeof(GAGS[0]);
// What the band plays us out with.
const char* SONGS[] = { "THERE IS NO SPOON", "CHANNEL 6", "GARBAGE FILE", "HALCYON (ONE NOTE)", "DEJA VU (AGAIN)", "ONE DESOTO",
                        "MESS WITH THE BEST", "ROOT ACCESS BLUES", "2.4 GHz FOREVER", "THE TAG IN YOUR BAG", "I'M LEGALLY A BAND" };
constexpr uint8_t SONGS_N = sizeof(SONGS) / sizeof(SONGS[0]);
// BREAKING comes in two kinds: a tag that has been with us across places
// (a tail), and something serious in the room right now.
const Line L_BREAK[] = {
    { 'H', "BREAKING: %N.|%M.|IT'S NOT A FAN." },
    { 'B', "CUT THE MUSIC.|I'VE SEEN THIS|CAT BEFORE." },
    { 'H', "STILL HERE.|%P.|NOT A COINCIDENCE." },
    { 'H', "TAP THE MONITOR.|KNOW YOUR TAIL." },
    { 'B', "CUT THE MUSIC.|IT'S AT -%D.|THAT'S YOUR BAG." },
    { 'H', "STILL HERE.|YOU'RE NOT ELITE.|YOU'RE CLINGY." },
};
const Line L_BREAK_NOW[] = {
    { 'H', "BREAKING: %N.|IN THIS ROOM.|RIGHT NOW." },
    { 'B', "CUT THE MUSIC.|THIS ONE'S|NOT A GUEST." },
    { 'H', "-%D dBm.|THAT'S CLOSE.|THAT'S TOO CLOSE." },
    { 'H', "TAP THE MONITOR.|KNOW WHAT|IT IS." },
    { 'B', "I'M UNPLUGGING.|I'M NOT. I CAN'T.|I'M A BAND." },
    { 'H', "DON'T TYPE|ANYTHING. NOT|EVEN 'HI'." },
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
};
const Line L_MUSIC[] = {
    { 'H', "PLAY US OUT.|SOMETHING|HALCYON." },
    { 'B', "THIS ONE'S CALLED|'I WROTE THIS|DURING THE SHOW'." },
    { 'H', "IT'S MOSTLY|ONE NOTE.|A GOOD ONE." },
    { 'B', "THIS ONE'S CALLED|'CHANNEL %C'.|IT'S CROWDED." },
};
const Line L_HIJACK[] = {
    { 'B', "YOUR SHOW HAD|A WEAK PASSWORD.|IT WAS 'GOD'." },
    { 'B', "FOR SOMETHING|WITH A BAND." },
    { 'B', "THIS IS A HOSTAGE|SITUATION.|BRING SNACKS." },
};
const Line L_SIGNOFF[] = {
    { 'B', "MESS WITH THE BEST..." },
    { 'H', "THAT'S OUR SHOW.|CHANGE YOUR|PASSWORD." },
    { 'H', "THAT'S OUR SHOW.|%K DEVICES.|ONE WAS A CAMERA." },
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
const Line* pickLine(const Line* bank, uint8_t n, uint8_t bankId, uint8_t slot) {
    if (!n) return nullptr;
    uint32_t h = hash32(s_loop * 977u + bankId * 131u + slot * 17u);
    uint8_t i = (uint8_t)(h % n);
    if (n > 1 && i == s_lastPick[bankId]) i = (uint8_t)((i + 1 + (h >> 8) % (n - 1)) % n);
    return &bank[i];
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
            case 'T': snprintf(tmp, sizeof tmp, "%s", g ? detectionTypeName(g->type) : "UNKNOWN"); break;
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
inline int SX(int v) { return v * W / 320; }
inline int SY(int v) { return v * H / 240; }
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
int      s_greyX0 = 0, s_greyX1 = 0;
uint32_t s_blocks = 0;
// RGB332 (RRRGGGBB) tables: a scanline's dimmer copy, a tracking line's
// lifted one, and the grey a dropped colour signal leaves.
uint8_t  s_dim[256], s_lift[256], s_grey[256];
bool     s_lut = false;
void buildLut() {
    for (int i = 0; i < 256; i++) {
        const int r = (i >> 5) & 7, g = (i >> 2) & 7, b = i & 3;
        s_dim[i]  = (uint8_t)((((r * 13 + 8) / 16) << 5) | (((g * 13 + 8) / 16) << 2) | ((b * 13 + 8) / 16));   // gentle: white stays bright
        const int lr = r + 2 > 7 ? 7 : r + 2, lg = g + 2 > 7 ? 7 : g + 2, lb = b + 1 > 3 ? 3 : b + 1;
        s_lift[i] = (uint8_t)((lr << 5) | (lg << 2) | lb);
        const int l = (r * 3 + g * 5 + b * 2 * 7 / 3) / 9;   // 0..7
        s_grey[i] = (uint8_t)((l << 5) | (l << 2) | (l >> 1));
    }
    s_lut = true;
}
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
constexpr int TQ_N = 160;
TxtQ     s_tq[TQ_N];
uint8_t  s_tqN = 0;
char     s_tqBuf[2600];
uint16_t s_tqUsed = 0;
bool     s_defer = false;
inline int bnH(BS z) { return z == BS::LG ? 27 : z == BS::MD ? 22 : 16; }
inline int bnW(const char* s, BS z) { return Theme::bangersTextWidth(s, z); }
inline BS fontBS(uint8_t f) { return f == 1 ? BS::LG : f == 2 ? BS::MD : BS::SM; }
inline uint8_t bsFont(BS z) { return z == BS::LG ? 1 : z == BS::MD ? 2 : 3; }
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
void tq(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size, int cl, int cr, bool digits, uint8_t font = 0) {
    const size_t n = strlen(s) + 1;
    if (!s_defer || s_tqN >= TQ_N || s_tqUsed + n > sizeof s_tqBuf) {
        if (font) bnNow(t, x, y, s, c, fontBS(font), cl, cr);
        else if (cl > -30000) txtClipNow(t, x, y, s, c, size, cl, cr, digits); else txtNow(t, x, y, s, c, size);
        return;
    }
    memcpy(s_tqBuf + s_tqUsed, s, n);
    s_tq[s_tqN++] = { (int16_t)x, (int16_t)y, (int16_t)cl, (int16_t)cr, c, s_tqUsed, size, (uint8_t)digits, font };
    s_tqUsed = (uint16_t)(s_tqUsed + n);
}
inline void txt(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size = 1) { tq(t, x, y, s, c, size, -32000, 32000, false); }
inline void txtClip(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size, int cl, int cr, bool digits) { tq(t, x, y, s, c, size, cl, cr, digits); }
inline void bng(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, BS z, int cl = -32000, int cr = 32000) { tq(t, x, y, s, c, 1, cl, cr, false, bsFont(z)); }
inline void bngC(TFT_eSPI& t, int cx, int y, const char* s, uint16_t c, BS z) { bng(t, cx - bnW(s, z) / 2, y, s, c, z); }
// A title with a hard drop shadow: the infomercial's, the WordArt's.
inline void bngShadow(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint16_t sh, BS z, int d = 2) { bng(t, x + d, y + d, s, sh, z); bng(t, x, y, s, c, z); }
// The queue, drawn: `dy` follows the picture when the hold slips.
void flushText(TFT_eSPI& t, int dy, int h) {
    for (uint8_t i = 0; i < s_tqN; i++) {
        const TxtQ& e = s_tq[i];
        if (!e.size) continue;
        int y = e.y + dy; if (y >= h) y -= h;
        const char* str = s_tqBuf + e.off;
        if (e.font) bnNow(t, e.x, y, str, e.c, fontBS(e.font), e.cl, e.cr);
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
    for (int y = y0; y < y1; y++) {
        t.drawFastHLine(x0, y, x1 - x0, p.a);
        for (int x = -((y * 3 / 4 + shift) % period); x < x1; x += period) {
            const int a = x < x0 ? x0 : x, b = x + half > x1 ? x1 : x + half;
            if (b > a) t.drawFastHLine(a, y, b - a, p.b);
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
// Anything painted over queued words hides them, as it would have if the
// words had been drawn straight away.
void coverText(int x, int y, int w, int h) {
    if (!s_defer) return;
    for (uint8_t i = 0; i < s_tqN; i++) {
        TxtQ& e = s_tq[i];
        if (!e.size) continue;
        const char* str = s_tqBuf + e.off;
        int ex = e.x, ew, eh;
        if (e.font) { ew = bnW(str, fontBS(e.font)); eh = bnH(fontBS(e.font)); }
        else { ew = 6 * e.size * (int)strlen(str); eh = 8 * e.size; }
        if (e.cl > -30000) { if (ex < e.cl) { ew -= e.cl - ex; ex = e.cl; } if (ex + ew > e.cr) ew = e.cr - ex; }
        if (ex < x + w && ex + ew > x && e.y < y + h && e.y + eh > y) e.size = 0;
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
    const BS z = TS > 1 ? BS::MD : BS::SM;
    const size_t len = strlen(name);
    size_t n = e < 250 ? 0 : (size_t)((e - 250) / 35); if (n > len) n = len;
    char nm[28]; snprintf(nm, sizeof nm, "%.*s", (int)n, name);
    if (n) bng(t, x + 12, y + (NAME_H - bnH(z)) / 2, nm, C_WHITE, z);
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
    if (sq > 0.7f && k2 > 0.9f) txt(t, x + 10, ry + 3, line, C_INK, TS);
}
// The newsreel along the bottom: a section at a time, each with its label
// chip that flips over to the next; the count of what's in range now; and
// MODE, the way out.
struct Sect { const char* label; uint16_t c; };
const Sect SECTS[] = { { "TRACKERS", C_PINK }, { "CAMERAS", C_ORANGE }, { "DRONES", C_CYAN }, { "HACKERS", C_GRN },
                       { "LISTENING", C_PURPLE }, { "GADGETS", C_YEL }, { "WEATHER", C_CYAN } };
uint8_t sectOf(DetectionType ty) {
    if (isTracker(ty)) return 0; if (isCamera(ty)) return 1; if (ty == DetectionType::DRONE) return 2;
    if (isHacker(ty)) return 3; if (isListen(ty)) return 4; return 5;
}
uint8_t  s_inRangeLast = 0;
uint32_t s_inRangeFlash = 0;
void strip(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, const char* alertLabel = nullptr, const char* alertText = nullptr, uint16_t alertC = C_RED) {
    const int y = H - STRIP_H, h = STRIP_H;
    bar(t, 0, y, W, h, C_INK);
    bar(t, 0, y, W, 2, C_YEL);
    // Which sections have anything to say. WEATHER always does.
    uint8_t have[7]; uint8_t nh = 0;
    {
        bool any[7] = { false, false, false, false, false, false, false };
        for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d) any[sectOf(d->type)] = true; }
        for (uint8_t s = 0; s < 6; s++) if (any[s]) have[nh++] = s;
        have[nh++] = 6;
    }
    constexpr uint32_t SEC = 3600;
    const uint8_t cur = have[(now / SEC) % nh];
    const uint32_t into = alertLabel ? now : now % SEC;
    static char reel[220]; static uint8_t reelSect = 255; static uint32_t reelAt = 0;
    if (alertLabel) snprintf(reel, sizeof reel, "%s", alertText ? alertText : "");
    else if (cur != reelSect || now - reelAt > 2000) {
        reelSect = cur; reelAt = now;
        size_t o = 0; reel[0] = 0;
        if (cur == 6) {
            o += snprintf(reel, sizeof reel, "# CH %d CROWDED  # BLUETOOTH %s  # %d ON THE LOG  ", s_facts.c, s_facts.b > 24 ? "HEAVY" : s_facts.b > 8 ? "STEADY" : "LIGHT", s_facts.k);
        } else for (uint8_t i = 0; i < eng.logCount() && o < sizeof reel - 40; i++) {
            const Detection* d = eng.logAt(i);
            if (!d || sectOf(d->type) != cur) continue;
            char nm[22]; const char* pn = Privacy::name(d->name, nm, sizeof nm);
            const char* tl = DetectionInfo::titleFor(d->type, d->vendor, pn);
            char label[16]; snprintf(label, sizeof label, "%s", tl && tl[0] ? tl : detectionTypeName(d->type));
            for (char* q = label; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
            const uint32_t ago = (now - d->lastSeen) / 60000u;
            if (d->stops >= 2)  o += snprintf(reel + o, sizeof reel - o, "# %s FOLLOWING %lu MIN  ", label, (unsigned long)((d->lastSeen - d->firstSeen) / 60000u));
            else if (ago == 0)  o += snprintf(reel + o, sizeof reel - o, "# %s NOW  ", label);
            else                o += snprintf(reel + o, sizeof reel - o, "# %s %lu MIN AGO  ", label, (unsigned long)ago);
        }
    }
    // The label chip, and its flip: a line rolling down through it.
    const char* lab = alertLabel ? alertLabel : SECTS[cur].label;
    const uint16_t lc = alertLabel ? alertC : SECTS[cur].c;
    const int lw = tw(t, lab, TS) + 10, ty = y + (h - 8 * TS) / 2;
    const bool flipping = !alertLabel && into < 240;
    bar(t, 0, y + 2, lw, h - 2, flipping ? C_INK : lc);
    if (flipping) bar(t, 0, y + 2 + (int)(into * (h - 4) / 240), lw, 2, lc);
    else txt(t, 5, ty, lab, C_INK, TS);
    // The count, and MODE.
    const int modeW = 40 + 10 * TS;
    if (s_facts.inRange > s_inRangeLast) s_inRangeFlash = now + 600;
    s_inRangeLast = s_facts.inRange;
    char cnt[16]; snprintf(cnt, sizeof cnt, "IN RANGE %d", s_facts.inRange);
    const int tvW = tw(t, "TV", TS) + 12;
    const int cw = tw(t, cnt, TS) + 10, cx = W - modeW - tvW - cw;
    s_tvX = (int16_t)(W - modeW - tvW); s_tvY = (int16_t)y; s_tvW = (int16_t)tvW; s_tvH = (int16_t)h;
    bar(t, s_tvX, y + 2, tvW, h - 2, C_PANEL); bar(t, s_tvX, y + 2, 2, h - 2, C_PINK);
    txtC(t, s_tvX + tvW / 2 + 1, ty, "TV", C_PINK, TS);
    const bool fl = now < s_inRangeFlash && ((now / 120) & 1);
    bar(t, cx, y + 2, cw, h - 2, fl ? C_WHITE : C_PANEL);
    bar(t, cx, y + 2, 2, h - 2, C_GRN);
    txt(t, cx + 6, ty, cnt, fl ? C_INK : C_GRN, TS);
    // The crawl between them, the '#' drawn as a little diamond.
    if (!flipping) {
        const int l0 = lw + 4, room = cx - 4, cwid = 6 * TS;
        const int len = tw(t, reel, TS) + 30;
        const int span = room - l0;
        int x = room - (int)((into / (uint32_t)(9 / TS)) % (uint32_t)(len + span));
        static char words[220];
        int xs = x;
        for (const char* p = reel; *p; p++, xs += cwid) {
            if (xs >= room) break;
            if (*p == '#' && xs >= l0) { const int m = y + h / 2, d = 5 * TS; t.fillTriangle(xs + cwid / 2, m - d, xs + cwid, m, xs + cwid / 2, m + d, C_YEL); t.fillTriangle(xs + cwid / 2, m - d, xs, m, xs + cwid / 2, m + d, C_YEL); }
        }
        size_t k = 0; for (const char* p = reel; *p && k < sizeof words - 1; p++) words[k++] = *p == '#' ? ' ' : *p; words[k] = 0;
        txtClip(t, x, ty, words, C_WHITE, TS, l0, room, true);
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
        const int bw = bnW("HTP", BS::LG) + 30, bh = bnH(BS::LG) + 16;
        t.fillRect(W / 2 - bw / 2, H / 2 - bh / 2, bw, bh, C_INK);
        t.drawRect(W / 2 - bw / 2, H / 2 - bh / 2, bw, bh, C_PINK);
        Theme::drawBangersText(t, W / 2 - bnW("HTP", BS::LG) / 2, H / 2 - bnH(BS::LG) / 2, "HTP", C_PINK, BS::LG);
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
inline int headTopY(const Spk& k)  { return k.baseY - (int)(72 * k.sc * K); }
inline int headMidY(const Spk& k)  { return k.baseY - (int)(50 * k.sc * K); }
inline int headR(const Spk& k)     { const int r = (int)(21 * k.sc * K); return r < 4 ? 4 : r; }
// A speech bubble for `k`, over his head when there is room, else beside him.
int s_bubbleMaxR = 0;   // when set, a bubble stays left of this x
void bubble(TFT_eSPI& t, const char* lines, const Spk& k, int avoidX) {
    char buf[80]; snprintf(buf, sizeof buf, "%s", lines);
    const char* ln[3]; int n = 0; ln[n++] = buf;
    for (char* p = buf; *p && n < 3; p++) if (*p == '|') { *p = 0; ln[n++] = p + 1; }
    const int LH = 8 * TS + 2;
    int w = 0; for (int i = 0; i < n; i++) { const int ww = tw(t, ln[i], TS); if (ww > w) w = ww; }
    w += 10; const int h = n * LH + 6;
    const int ax = k.cx, top = headTopY(k), mid = headMidY(k), r = headR(k);
    int x = ax - w / 2, y = top - h - 9;
    if (avoidX && x < avoidX + 2) x = avoidX + 2;
    if (x + w > W - 2) x = W - 2 - w;
    if (x < 2) x = 2;
    bool over = y >= 22 && !(avoidX && ax < avoidX);
    if (!over) {
        y = mid - h / 2; if (y < 22) y = 22; if (y + h > H - LOW_Y - 2) y = H - LOW_Y - 2 - h;
        x = ax + r + 10;
        if (avoidX && x < avoidX + 2) x = avoidX + 2;
        if (x + w > W - 2) x = ax - r - 10 - w;
        if (x < 2) x = 2;
    }
    if (s_bubbleMaxR && x + w > s_bubbleMaxR) {
        // No room beside him: sit it above his head, inside the space we have.
        x = s_bubbleMaxR - w; if (x < 2) x = 2;
        y = top - h - 9; if (y < 22) y = 22;
    }
    coverText(x, y, w, h);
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
    for (int i = 0; i < n; i++) txt(t, x + 5, y + 3 + i * LH, ln[i], C_INK, TS);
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
}

// The story box: over the anchor's shoulder, on the left of the set.
int monW() { return TS > 1 ? W * 150 / 320 : W * 132 / 320; }
int monH() { return H * 108 / 240; }
int rightL() { return 8 + monW() + 8; }                 // where the right side of the set starts
int rightC() { return (rightL() + W) / 2; }             // its middle: where the anchor sits
// The guest's second line: its kind, or how it talks when the name already says that.
const char* subOf(const Guest& g, char* buf, size_t n) {
    const char* tn = detectionTypeName(g.type);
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
void otsGuest(TFT_eSPI& t, const Guest& g, uint32_t now, int x, int y, int w, int h, int lean, bool hot, uint8_t no, uint8_t of) {
    const Kind kd = kindOf(g.type);
    const uint16_t ec = hot && ((now / 500) & 1) ? C_RED : kd.c;
    shearPanel(t, x, y, w, h, lean, hot ? PAL_RED : kd.pal, ec, now);
    const int sh = 8 * TS + 8;
    shearBand(t, x, y, w, h, lean, h - sh, h - 2, hot ? C_RED : kd.c);
    char tl[22]; snprintf(tl, sizeof tl, "%.*s", (w - 12) / (6 * TS), g.title);
    txt(t, x + leanAt(lean, h - sh / 2, h) + 6, y + h - sh + 4, tl, hot ? C_WHITE : C_INK, TS);
    const int cx = x + w / 2 + lean / 2, cy = y + (h - sh) / 2 + 4, ir = (h - sh) / 2 - 8;
    waves(t, cx, cy, now, kd.c, ir, ir + 18);
    t.fillCircle(cx, cy, ir, rgb(10, 12, 30));
    Theme::drawTypeIcon(t, g.type, cx, cy, ir - 3);
    const bool fresh = now - g.lastSeen < 120000u;
    const char* lw = isCamera(g.type) && ((now / 900) & 1) ? "REC" : fresh ? "LIVE" : "FILE";
    const int lx = x + lean + 5, ly = y + 5, lww = tw(t, lw, TS) + 8;
    bar(t, lx, ly, lww, 8 * TS + 4, fresh ? C_RED : C_PANEL); txt(t, lx + 4, ly + 2, lw, C_WHITE, TS);
    // The TAP corner: a folded-over yellow tab.
    const int tri = 16 + 10 * TS, rx = x + lean + w - 1;
    coverText(rx - tri, y, tri, tri);
    t.fillTriangle(rx, y, rx - tri, y, rx, y + tri, C_YEL);
    if ((now / 500) & 1) txt(t, rx - tri + tri / 2 - 1, y + 2, "TAP", C_INK, 1);
    // The dots: one for each story tonight, this one lit.
    for (uint8_t i = 0; i < of && i < 6; i++) {
        const int dx = x + 6 + i * (8 + 2 * TS), dy = y + h + 4;
        if (i == no) t.fillCircle(dx, dy, 2 + TS / 2, kd.c); else t.drawCircle(dx, dy, 2 + TS / 2, C_MUTE);
    }
    tapArea(x - 4, y - 4, w + lean + 8, h + 8);
}
// The same story, the camera pushed all the way in: the whole card.
void fullCard(TFT_eSPI& t, const Guest& g, uint32_t now, bool hot, int x, int y, int w, int h) {
    const Kind kd = kindOf(g.type);
    const uint16_t hc = hot ? C_RED : kd.c;
    ribsIn(t, x, x + w, y, y + h, hot ? PAL_RED : kd.pal, now);
    coverText(x, y, w, h);
    const int hh = 8 * TS + 10;
    bar(t, x, y, w, hh, hc);
    txt(t, x + 8, y + 5, hot ? "BREAKING" : kd.word, hot ? C_WHITE : C_INK, TS);
    const bool fresh = now - g.lastSeen < 120000u;
    if (fresh && ((now / 500) & 1)) t.fillCircle(x + w - 60 * TS, y + hh / 2, 3 * TS, C_RED);
    txtR(t, x + w - 24 - 20 * TS, y + 5, fresh ? "LIVE" : "FILE", hot ? C_WHITE : C_INK, TS);
    // The portrait.
    const int capRes = 2 * (8 * TS + 3) + 8 + 8 * TS + 5 + 8;   // the anchor's caption sits under the card
    const int pw = w * 36 / 100, ph = h - hh - capRes - 8, px = x + 10, py = y + hh + 6;
    bar(t, px, py, pw, ph, rgb(10, 12, 30));
    t.drawRect(px - 1, py - 1, pw + 2, ph + 2, hc);
    const int icx = px + pw / 2, icy = py + ph / 2, ir = (pw < ph ? pw : ph) / 2 - 6;
    waves(t, icx, icy, now, hc, ir / 2, ir);
    Theme::drawTypeIcon(t, g.type, icx, icy, ir * 2 / 3);
    // The facts, big.
    const int fx = px + pw + 10, fw = x + w - 8 - fx;
    const BS z = bnFit(g.title, fw, TS > 1 ? BS::LG : BS::MD);
    char tl[22]; snprintf(tl, sizeof tl, "%s", g.title);
    if (bnW(tl, z) <= fw) bng(t, fx, py, tl, C_WHITE, z); else { snprintf(tl, sizeof tl, "%.*s", fw / (6 * TS), g.title); txt(t, fx, py + 2, tl, C_WHITE, TS); }
    const int big = TS + 1 > 3 ? 3 : TS + 1, LH = 8 * big + 4;
    int ly = py + bnH(z) + 6;
    char sb[24]; char s2[24];
    snprintf(s2, sizeof s2, "%.*s", fw / (6 * TS), subOf(g, sb, sizeof sb)); txt(t, fx, ly, s2, C_YEL, TS); ly += 8 * TS + 6;
    sigBars(t, fx, ly, g.rssi, big); char db[12]; snprintf(db, sizeof db, "%d dBm", g.rssi); txt(t, fx + 18 * big + 6, ly + 2 * big, db, C_MUTE, TS); ly += 9 * big + 6;
    uint16_t sc; char st[24]; statusOf(g, now, st, sizeof st, sc);
    if (tw(t, st, big) <= fw) { txt(t, fx, ly, st, sc, big); ly += LH; } else { txt(t, fx, ly, st, sc, TS); ly += 8 * TS + 4; }
    const uint32_t with = (g.lastSeen - g.firstSeen) / 60000u;
    if (with >= 1 && g.stops < 2 && ly + 8 * TS < py + ph) { char wu[24]; snprintf(wu, sizeof wu, "WITH US %luM", (unsigned long)with); txt(t, fx, ly, wu, C_MUTE, TS); }
    // The TAP corner.
    const int tri = 26 + 12 * TS, rx = x + w - 1;
    coverText(rx - tri, y, tri, tri);
    t.fillTriangle(rx, y, rx - tri, y, rx, y + tri, C_YEL);
    if ((now / 500) & 1) txt(t, rx - tri / 2 - 2, y + 3, "TAP", C_INK, TS);
    t.drawRect(x, y, w, h, hc);
    tapArea(x, y, w, h);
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
        Theme::drawTypeIcon(t, s_guest[i].type, o + 8 + 4 * TS, y + r + 4 * TS - 1, 4 * TS);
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
    const bool close = unit(shot * 3 + 1) < 0.34f;
    const int hx = rightC();
    const int headTop = (int)(30 * K);
    const float sc = close ? 2.7f : 2.0f;
    const int baseY = headTop + (int)(72 * sc * K);
    s_hostX = rightL(); s_hostY = 20; s_hostW = W - rightL(); s_hostH = H - LOW_Y - 20;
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
    const int l = rightL(), cw = W - l - 4, maxC = (cw - 14) / (6 * TS);
    const char* ln[4]; const int n = wrapLines(buf, maxC, ln, 4);
    const int LH = 8 * TS + 3, ch = n * LH + 8;
    const int cy = H - LOW_Y - 4 - ch;
    bar(t, l, cy, cw, ch, C_WHITE);
    bar(t, l, cy, 3, ch, wc);
    const int tabW = tw(t, who, TS) + 10, tabH = 8 * TS + 5;
    bar(t, l, cy - tabH, tabW, tabH, wc);
    txt(t, l + 5, cy - tabH + 3, who, C_INK, TS);
    for (int i = 0; i < n; i++) txt(t, l + 9, cy + 5 + i * LH, ln[i], C_INK, TS);
}
// The same across the whole width, just over the strip: for shots where
// nobody is at the desk (the field, the big graphics, the pushed-in card).
int captionWideH() { return 2 * (8 * TS + 3) + 8 + 8 * TS + 5; }
void captionWide(TFT_eSPI& t, const char* who, uint16_t wc, const char* text) {
    char buf[110]; snprintf(buf, sizeof buf, "%s", text);
    const int l = 6, cw = W - 12, maxC = (cw - 14) / (6 * TS);
    const char* ln[3]; const int n = wrapLines(buf, maxC, ln, 3);
    const int LH = 8 * TS + 3, ch = n * LH + 8;
    const int cy = H - STRIP_H - 4 - ch;
    bar(t, l, cy, cw, ch, C_WHITE);
    bar(t, l, cy, 3, ch, wc);
    if (who) {
        const int tabW = tw(t, who, TS) + 10, tabH = 8 * TS + 5;
        bar(t, l, cy - tabH, tabW, tabH, wc);
        txt(t, l + 5, cy - tabH + 3, who, C_INK, TS);
    }
    for (int i = 0; i < n; i++) txt(t, l + 9, cy + 5 + i * LH, ln[i], C_INK, TS);
}
void say(TFT_eSPI& t, const Line* l, const Guest* g, Spk wx) {
    if (!l) return;
    char buf[110]; fillLine(l->s, g, buf, sizeof buf);
    switch (l->who) {
        case 'H': caption(t, "SQUACHY", C_PINK, buf); break;
        case 'B': caption(t, "KILOWATT", C_CYAN, buf); break;
        case 'G': { char who[16]; snprintf(who, sizeof who, "%.12s", g ? g->title : "GUEST"); caption(t, who, g ? kindOf(g->type).c : C_YEL, buf); break; }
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
    snprintf(g.title, sizeof g.title, "%s", title && title[0] ? title : detectionTypeName(d.type));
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

void add(Seg k, uint16_t ms, uint8_t arg = 0) { if (s_runN < RUN_CAP) s_run[s_runN++] = { k, ms, arg }; }
constexpr uint16_t FIELD_MS = 10000, FIELD_LOST_MS = 12600;

void build(const DetectionEngine& eng, uint32_t now) {
    s_runN = 0; s_guestN = 0;
    s_slot = slotNow(); s_hol = holidayNow();
    // The rare event: about one loop in forty, never off the air.
    s_rare = RA_NONE;
    if (s_forceRare >= 0) s_rare = (uint8_t)s_forceRare;
    else if (s_slot != SL_OFFAIR && hash32(s_loop * 31u + (Clock::trusted() ? Clock::localDay() : 7u)) % 40 == 0) s_rare = (uint8_t)(1 + hash32(s_loop * 17u + 3) % 5);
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
    s_idx = 0; s_segStart = now;
    // Off the air: the bars, and nothing else until morning.
    if (s_slot == SL_OFFAIR) { add(Seg::OFFAIR, 30000); s_deck = { 0, 0, 0, 0 }; return; }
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
    add(Seg::DESK, 10400);
#if SQUACH_MESH
    { SquadGuest sq[3]; if (squadNearby(now, sq, 3)) add(Seg::SQUAD, 10400); }
#endif
    // Breaking first, then the rest of the guests, then the field report.
    for (uint8_t g = 0; g < s_guestN; g++) if (s_guest[g].hot) add(Seg::BREAKING, 13000, g);
    if (stories) for (uint8_t g = 0; g < s_guestN; g++) if (!s_guest[g].hot && (int8_t)g != s_fieldG) add(Seg::GUEST, pick(ShowMem::S_STORIES) == P_FAV ? 13600 : 10400, g);
    if (Regulars::count() >= 2 && (s_loop % 4 == 2 || s_demo)) add(Seg::CAST, 6000);
    if (pick(ShowMem::S_SCENE) != P_OFF) add(Seg::FIELD, s_fieldLost ? FIELD_LOST_MS : FIELD_MS);
    if (ads) {
        add(Seg::BUMPER, 2000);
        if (s_rare == RA_TELETHON) add(Seg::TELETHON, 10200);
        else add(Seg::AD, adMs(ADS[adA]), adA);
        add(Seg::BUMPER, 1800);
    }
    if (Clock::trusted() && Clock::weekday() == 0 && (s_loop & 1)) add(Seg::WEEK, 12000);
    // The middle: the weather and the numbers trade places from loop to loop,
    // and the mail comes between when there is any.
    const bool wxFirst = (s_loop & 1) == 0, nums = pick(ShowMem::S_NUMBERS) != P_OFF;
    if (wxFirst) add(Seg::WEATHER, 7200); else if (nums) add(Seg::NUMBERS, 12000);
#if SQUACH_MESH
    if (MeshTalk::inboxCount()) add(Seg::MAIL, 7200);
#endif
    if (wxFirst) { if (nums) add(Seg::NUMBERS, 12000); } else add(Seg::WEATHER, 7200);
    if (ads) {
        add(Seg::BUMPER, 1800);
        add(Seg::AD, adB == ShowMem::ADS_N ? 8000 : adMs(ADS[adB]), adB);
        if (pick(ShowMem::S_ADS) == P_FAV) add(Seg::AD, adMs(ADS[adC]), adC);
        if (s_collectDone || (ShowMem::adsSeen() && s_loop % 8 == 5)) { add(Seg::COLLECT, 6000); s_collectDone = false; }
    }
    if (pick(ShowMem::S_BAND) != P_OFF) add(Seg::MUSIC, pick(ShowMem::S_BAND) == P_FAV ? 11000 : 7200);
    add(Seg::SIGNOFF, 5400); add(Seg::IDENT, 2400);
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
    s_idx = idx; s_segStart = now;
    const Seg k = s_run[s_idx].kind;
    if (k != Seg::AD && k != Seg::FIELD && k != Seg::PREV && k != Seg::SQUAD) Theme::releaseBackgroundBuffers();   // a backdrop may have taken RAM
    s_story = (k == Seg::GUEST || k == Seg::BREAKING) ? (int8_t)s_run[s_idx].arg : k == Seg::FIELD ? s_fieldG : -1;
    if (k == Seg::BREAKING || k == Seg::HIJACK) s_tearUntil = now + 500;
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
            Theme::drawTypeIcon(t, ty[i], tx + twd / 2, ty0 + th / 2, th / 3);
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
        ribs(t, 0, H, PAL_DARK, now);
        dotGlobe(t, W / 2, SY(100), SY(72), now, rgb(60, 200, 230), rgb(24, 90, 110));
        const float shrink = ease(prog(e, 2800, 3400));
        if (shrink < 0.5f) {
            const char* logo = showTitle();
            const int lw = bnW(logo, BS::LG), lx = W / 2 - lw / 2, ly = SY(66);
            const int rx = (int)(prog(e, 200, 700) * (W + 40));
            if (rx > 0) {
                bar(t, lx - 10, ly - 6, lw + 20, bnH(BS::LG) + 12, C_INK);
                bng(t, lx, ly, logo, C_PINK, BS::LG, 0, rx);
                if (rx < W + 40) for (int j = 0; j < 8; j++) t.drawFastVLine(rx - j * 4, ly - 14, bnH(BS::LG) + 28, mix565(C_WHITE, rgb(5, 4, 14), j / 8.0f));
            }
            if (e > 900) txtC(t, W / 2, SY(124), "LIVE FROM YOUR POCKET", C_CYAN, TS);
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
    const int y0 = SY(54), bh = SY(116);
    bar(t, 0, y0, W, bh, C_INK); bar(t, 0, y0, W, 3, C_PINK); bar(t, 0, y0 + bh - 3, W, 3, C_CYAN);
    const float k = out3(prog(segT, 0, 400));
    bngC(t, W / 2, y0 + SY(10) + (int)((1 - k) * SY(20)), "1337", C_YEL, BS::LG);
    txtC(t, W / 2, y0 + SY(10) + bnH(BS::LG) + SY(12), "YOU'RE WATCHING HTP", C_WHITE, TS + 1);
    char dt[24] = "TONIGHT", tm[12] = "";
    if (Clock::trusted()) { Clock::formatDate(dt, sizeof dt); Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr); }
    char line[40]; snprintf(line, sizeof line, "%s%s%s", dt, tm[0] ? " * " : "", tm);
    txtC(t, W / 2, y0 + bh + SY(10), line, C_MUTE, TS);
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
    const int by = H * 34 / 240;
    bar(t, 0, by, W, 24 + 16 * TS, C_RED);
    txtC(t, W / 2, by + 8, "WE INTERRUPT THIS PROGRAM", C_WHITE, TS);
    txtC(t, W / 2, by + 8 + 8 * TS + 4, "FOR SOMETHING BETTER.", C_WHITE, TS);
    if (segT > 900) {
        squachy(t, CAST_BAND, W - 66, H + 16, now, 1.5f, segT > 1300, VP::POINT);
        uint8_t slot; const Line* l = said(BANK(L_HIJACK), 0, segT, 1100, slot);
        if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bubble(t, b, { W - 66, H + 16, 1.5f }, 0); }
    }
    if (segT < 400 && s_look == 0) tear(t);
}
// The box's resting place, and where it slides in from for the next story.
void otsRect(int& x, int& y, int& w, int& h, int& lean) { x = 8; y = 30; w = monW(); h = monH(); lean = (int)(10 * K); }
void scorePanel(TFT_eSPI& t, uint32_t now, uint32_t e, int x, int y, int w, int h, int lean);
void callButton(TFT_eSPI& t, uint32_t now);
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
    host(t, now, segT, 3, l && l->who == 'H', VP::NONE);
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    if (ShowMem::hasPrevious() && segT >= 5400 && !s_hijackDesk) scorePanel(t, now, segT - 5400, x, y, w, h, lean);
    else if (s_guestN) otsRundown(t, now, x, y, w, h, lean); else otsRadar(t, eng, now, x, y, w, h, lean);
    if (!s_hijackDesk) bandBox(t, now, false, l && l->who == 'B');
    say(t, l, s_guestN ? &s_guest[0] : nullptr, { 0, 0, 1 });
    bug(t, now); live(t, now, s_hijackDesk ? "HIJACKED" : "LIVE", C_RED);
    if (!s_hijackDesk && s_rare != RA_1957) callButton(t, now);
    char ep[20]; snprintf(ep, sizeof ep, "EPISODE %lu", (unsigned long)ShowMem::episode());
    lowerThird(t, segT, 300, anchorName(), anchorRole(), ep, s_hijackDesk ? C_RED : C_PINK);
    if (s_hijackDesk) strip(t, eng, now, "KILOWATT", "# THE SHOW IS MINE NOW  # SQUACHY IS FINE  # PROBABLY  ", C_RED);
    else strip(t, eng, now);
}
// A guest: the anchor reads it with the story box over his shoulder; on his
// second line the camera pushes into the box until it fills the screen, holds
// on the whole card, and pulls back out to him.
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
    const float push = ease(prog(segT, 3600, 4400)) * (1 - ease(prog(segT, 6800, 7600)));
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    uint8_t no, of; storyCount(no, of);
    if (push < 1) {
        ribs(t, 0, H - STRIP_H, deskPal(), now);
        // He turns to the box as he introduces it.
        const bool looking = slot == 0 && segT >= 200 && segT < 1200;
        host(t, now, segT, 5 + s_run[s_idx].arg, l && l->who == 'H', looking ? VP::LOOK_AROUND : VP::NONE);
        if (push <= 0) bandBox(t, now, false, l && l->who == 'B');
    }
    if (push <= 0) {
        // The next story slides in from the left.
        const int sx = (int)(-(1 - out3(prog(segT, 0, 500))) * (w + 20));
        otsGuest(t, g, now, x + sx, y, w, h, lean, false, no, of);
        say(t, l, &g, { 0, 0, 1 });
        bug(t, now); live(t, now, "LIVE", C_RED);
        char sb[24]; char fact[24]; const uint32_t with = (g.lastSeen - g.firstSeen) / 60000u;
        snprintf(fact, sizeof fact, "WITH US %luM", (unsigned long)(with ? with : 1));
        lowerThird(t, segT, 400, g.title, subOf(g, sb, sizeof sb), fact, kindOf(g.type).c);
    } else if (push < 1) {
        const int fx = (int)(x * (1 - push)), fy = (int)(y * (1 - push));
        const int fw = (int)(w + (W - w) * push), fh = (int)(h + (H - STRIP_H - h) * push);
        const Kind kd = kindOf(g.type);
        shearPanel(t, fx, fy, fw, fh, (int)(lean * (1 - push)), kd.pal, kd.c, now);
        const int cx = fx + fw / 2, cy = fy + fh / 2, ir = (fh < fw ? fh : fw) / 4;
        waves(t, cx, cy, now, kd.c, ir, ir + 18);
        Theme::drawTypeIcon(t, g.type, cx, cy, ir);
    } else {
        fullCard(t, g, now, false, 0, 0, W, H - STRIP_H);
        if (l) { char buf[110]; fillLine(l->s, &g, buf, sizeof buf); for (char* p = buf; *p; p++) if (*p == '|') *p = ' ';
                 captionWide(t, l->who == 'B' ? "KILOWATT" : l->who == 'G' ? g.title : "SQUACHY", l->who == 'B' ? C_CYAN : l->who == 'G' ? kindOf(g.type).c : C_PINK, buf); }
    }
    strip(t, eng, now);
}
// BREAKING: the stripes and the punch, the alert card with its sirens, the
// anchor tight on a red set beside where the tag has been, what to do, and
// how it ends -- ALL CLEAR when it has gone, still developing when it hasn't.
void whatToDo(const Guest& g, const char* s[3]) {
    if (isTracker(g.type))                    { s[0] = "CHECK YOUR BAG, COAT AND CAR."; s[1] = "OPEN ITS CARD. MAKE IT BEEP."; s[2] = "STILL THERE? TELL SOMEONE."; }
    else if (g.type == DetectionType::SKIMMER) { s[0] = "DON'T USE THAT CARD READER."; s[1] = "PAY ANOTHER WAY TODAY."; s[2] = "TELL THE STORE. NICELY."; }
    else if (isHacker(g.type))                { s[0] = "STAY OFF OPEN WIFI FOR NOW."; s[1] = "FORGET NETWORKS YOU DON'T KNOW."; s[2] = "OPEN ITS CARD FOR MORE."; }
    else if (isListen(g.type))                { s[0] = "MIND WHAT YOU SAY NEARBY."; s[1] = "OPEN ITS CARD. SEE WHAT IT IS."; s[2] = "ASK WHO'S WEARING IT."; }
    else                                      { s[0] = "OPEN ITS CARD. SEE WHAT IT IS."; s[1] = "NOTE THE TIME AND PLACE."; s[2] = "WATCH THE STRIP FOR MORE."; }
}
void segBreaking(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const Guest& g = s_guest[s_run[s_idx].arg];
    const Kind kd = kindOf(g.type);
    constexpr uint32_t CARD = 2200, ANCHOR = 4800, TODO = 9000, END = 11000;
    char crawl[80]; snprintf(crawl, sizeof crawl, "# %s %s  # TAP THE STORY FOR WHAT IT IS  ", g.title, g.stops >= 2 ? "FOLLOWING" : "IN RANGE");
    if (segT < CARD) {
        ribs(t, 0, H - STRIP_H, deskPal(), now);
        host(t, now, 0, 7, false, VP::NONE);
        // The stripes sweep across, a globe flashes, the words punch in.
        const float k = prog(segT, 100, 1100);
        for (int i = 0; i < 8; i++) { const int sx = -W + (int)(W * 2.2f * k) - i * SX(40); bar(t, sx, 0, SX(20), H - STRIP_H, (i & 1) ? C_WHITE : C_RED); }
        if (segT > 700 && segT < 1100) dotGlobe(t, W / 2, SY(110), SY(70), now, C_WHITE, C_MUTE);
        if (segT > 1000) {
            const float pk = out3(prog(segT, 1000, 1150));
            const int bh = (int)(SY(92) * pk), by = SY(70) + (SY(92) - bh) / 2;
            bar(t, 0, by, W, bh, C_RED);
            if (segT < 1080) bar(t, 0, by, W, bh, C_WHITE);
            if (pk > 0.95f) { bngC(t, W / 2 + 2, SY(76) + 2, "BREAKING", rgb(122, 0, 0), BS::LG); bngC(t, W / 2, SY(76), "BREAKING", C_WHITE, BS::LG);
                              bngC(t, W / 2 + 2, SY(76) + bnH(BS::LG) + 8, "NEWS", rgb(122, 0, 0), BS::LG); bngC(t, W / 2, SY(76) + bnH(BS::LG) + 6, "NEWS", C_YEL, BS::LG); }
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
        const int hh = 8 * TS + 10;
        bar(t, cx0, cy0, cw, hh, C_RED); txt(t, cx0 + 8, cy0 + 5, "ALERT", C_WHITE, TS);
        // The speaker, sounding off.
        const int spx = cx0 + cw - SX(30), spy = cy0 + hh / 2;
        t.fillRect(spx, spy - 3 * TS, 4 * TS, 6 * TS, C_WHITE); t.fillTriangle(spx + 4 * TS, spy - 3 * TS, spx + 9 * TS, spy - 7 * TS, spx + 4 * TS, spy + 3 * TS, C_WHITE);
        t.fillTriangle(spx + 4 * TS, spy + 3 * TS, spx + 9 * TS, spy - 7 * TS, spx + 9 * TS, spy + 7 * TS, C_WHITE);
        if ((segT / 200) & 1) { sideArcs(t, spx + 9 * TS, spy, 6 * TS, C_WHITE); sideArcs(t, spx + 9 * TS, spy, 10 * TS, C_WHITE); }
        const int icx = cx0 + cw / 4, icy = cy0 + hh + (ch - hh - SY(30)) / 2, ir = SY(28);
        waves(t, icx, icy, now, kd.c, ir, ir + SY(16));
        t.fillCircle(icx, icy, ir, rgb(10, 12, 30)); Theme::drawTypeIcon(t, g.type, icx, icy, ir - 4);
        const int fx = cx0 + cw / 2 - SX(10), fw = cx0 + cw - 8 - fx;
        const BS z = bnFit(g.title, fw, BS::MD);
        bng(t, fx, cy0 + hh + SY(14), g.title, C_WHITE, z);
        uint16_t sc; char st[24]; statusOf(g, now, st, sizeof st, sc);
        txt(t, fx, cy0 + hh + SY(14) + bnH(z) + 8, g.stops >= 2 ? "FOLLOWING YOU" : st, C_RED, TS + (TS == 1 && tw(t, "FOLLOWING YOU", 2) <= fw ? 1 : 0));
        char fl[32]; snprintf(fl, sizeof fl, "%luM * %d PLACE%s", (unsigned long)((g.lastSeen - g.firstSeen) / 60000u), g.stops ? g.stops : 1, g.stops > 1 ? "S" : "");
        txt(t, fx, cy0 + hh + SY(14) + bnH(z) + 8 + 8 * (TS + 1) + 6, fl, C_YEL, TS);
        bar(t, cx0, cy0 + ch - SY(26), cw, SY(26), C_YEL);
        txtC(t, W / 2, cy0 + ch - SY(26) + (SY(26) - 8 * TS) / 2, "TAP FOR WHAT IT IS", C_INK, TS);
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
            if ((now / 500) & 1) { bar(t, x, y + h + 3, w, 8 * TS + 6, C_YEL); txt(t, x + 4, y + h + 6, "TAP TO SEE WHERE", C_INK, TS); }
            tapArea(x - 4, y - 4, w + lean + 8, h + 8 + 8 * TS + 8);
        } else otsGuest(t, g, now, x, y, w, h, lean, true, 0, 1);
        say(t, l, &g, { 0, 0, 1 });
        live(t, now, "BREAKING", C_RED);
        char oa[20]; const uint32_t s = (segT - ANCHOR) / 1000 + 14; snprintf(oa, sizeof oa, "ON AIR %02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
        const int ow = tw(t, oa, TS) + 10; bar(t, W - 4 - ow, 4, ow, 8 * TS + 6, C_INK); txt(t, W - ow + 1, 7, oa, C_RED, TS);
        // DEVELOPING: the strap that stays.
        const int dy = H - LOW_Y + 4, dh = LOW_Y - STRIP_H - 8;
        bar(t, 0, dy, W, dh, C_RED);
        char dv[64]; snprintf(dv, sizeof dv, "DEVELOPING * %s", g.stops >= 2 ? "A TAG IS FOLLOWING THIS DEVICE" : isHacker(g.type) ? "SOMEONE IS ON THE AIR NEARBY" : "SOMETHING IS IN THE ROOM");
        const BS z = TS > 1 ? BS::MD : BS::SM;
        if (bnW(dv, z) <= W - 12) bng(t, 6, dy + (dh - bnH(z)) / 2, dv, C_WHITE, z); else txt(t, 6, dy + (dh - 8 * TS) / 2, dv, C_WHITE, TS);
        strip(t, eng, now, "ALERT", crawl, C_RED);
        return;
    }
    if (segT < END) {
        // What to do: a safety card, three steps.
        t.fillRect(0, 0, W, H - STRIP_H, rgb(10, 16, 32));
        bngC(t, W / 2, SY(6), "WHAT TO DO", C_YEL, BS::LG);
        const char* st[3]; whatToDo(g, st);
        for (int i = 0; i < 3; i++) {
            const float k = out3(prog(segT, TODO + 200 + i * 400, TODO + 600 + i * 400)); if (k <= 0) continue;
            const int y = SY(46) + i * SY(50), x = -W + (int)(W * k), bw = W - 2 * SX(16), bh = SY(40);
            bar(t, x + SX(16), y, bw, bh, rgb(20, 26, 48)); bar(t, x + SX(16), y, bh, bh, C_YEL);
            char d[2] = { (char)('1' + i), 0 };
            bngC(t, x + SX(16) + bh / 2, y + (bh - bnH(BS::MD)) / 2, d, C_INK, BS::MD);
            const int tx = x + SX(16) + bh + 8, room = (bw - bh - 12) / (6 * TS);
            char line[48]; snprintf(line, sizeof line, "%s", st[i]);
            const char* ln[2]; const int n = wrapLines(line, room, ln, 2);
            for (int j = 0; j < n; j++) txt(t, tx, y + (bh - n * (8 * TS + 3)) / 2 + j * (8 * TS + 3), ln[j], C_WHITE, TS);
        }
        tapArea(0, 0, W, H - STRIP_H);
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
    if (k > 0.9f) bng(t, 6, by + (bh - bnH(z)) / 2, gone ? "ALL CLEAR * IT HAS GONE" : "STILL DEVELOPING * WE'RE ON IT", gone ? C_INK : C_WHITE, z);
    char cap[64]; snprintf(cap, sizeof cap, "%s", gone ? "AND IT'S GONE.|I WASN'T WORRIED." : "IT'S STILL HERE.|SO ARE WE.");
    caption(t, "SQUACHY", C_PINK, cap);
    live(t, now, "LIVE", gone ? C_GRN : C_RED); bug(t, now);
    strip(t, eng, now, gone ? "ALL CLEAR" : "ALERT", gone ? "# STORY OVER  # NOTHING FOLLOWING YOU  " : crawl, gone ? C_GRN : C_RED);
}
// LIVE ON SCENE: the toss to the field reporter, the satellite delay, the
// reporter alone in the weather with the HTP flag on his mic, FILE FOOTAGE,
// the story barging through the shot, and BACK TO YOU -- or, now and then,
// the feed breaking up and SIGNAL LOST.
void fieldAnswer(const Guest* g, char* out, size_t n) {
    if (!g) { snprintf(out, n, "SQUACHY, IT'S QUIET OUT HERE. TOO QUIET. ALSO COLD."); return; }
    if (isTracker(g->type))                  snprintf(out, n, "SQUACHY, THERE'S A TAG OUT HERE. IT'S BEEN HERE %lu MIN.", (unsigned long)((g->lastSeen - g->firstSeen) / 60000u + 1));
    else if (isCamera(g->type))              snprintf(out, n, "SQUACHY, A CAMERA. IT'S FILMING ME FILMING IT.");
    else if (g->type == DetectionType::DRONE) snprintf(out, n, "SQUACHY, I'M NEXT TO A DRONE. IT IS STANDING OVER ME.");
    else if (isHacker(g->type))              snprintf(out, n, "SQUACHY, SOMEONE'S ON OUR CHANNEL. I CAN HEAR TYPING.");
    else                                     snprintf(out, n, "SQUACHY, I'M NEXT TO %s. IT'S AT %d dBm.", g->title, g->rssi);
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
        t.fillCircle(cx, cy, r, rgb(10, 12, 30)); Theme::drawTypeIcon(t, icon, cx, cy, r - 4);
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
        squachy(t, wear(pl.outfit), W / 2, feet, now, 1.7f, !buzz && segT < FILE, buzz ? VP::LOOK_AROUND : VP::NONE);
        // The mic stand, with the flag on it.
        const int mx = W / 2 - SX(10), my = feet - SY(62);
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
            Theme::drawTypeIcon(t, icon, dx, dy, SY(16));
            captionWide(t, "STATIC", C_CYAN, "SORRY, SQUACHY. IT'S BACK.");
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
    bar(t, lx, by + bh - 8 * TS - 6, tw(t, "SQUACHY", TS) + 10, 8 * TS + 6, C_INK); txt(t, lx + 5, by + bh - 8 * TS - 3, "SQUACHY", C_WHITE, TS);
    if (!lost) {
        bar(t, rx, by + bh - 8 * TS - 6, tw(t, "STATIC", TS) + 10, 8 * TS + 6, C_INK); txt(t, rx + 5, by + bh - 8 * TS - 3, "STATIC", C_WHITE, TS);
        const int lw = tw(t, "LIVE", TS) + 18; bar(t, rx + 4, by + 4, lw, 8 * TS + 6, C_RED); if ((now / 500) & 1) t.fillCircle(rx + 11, by + 4 + (8 * TS + 6) / 2, 3, C_WHITE); txt(t, rx + 18, by + 7, "LIVE", C_WHITE, TS);
        bar(t, rx, by + bh + 2, bw, 8 * TS + 4, C_CYAN); txt(t, rx + 4, by + bh + 4, pl.name, C_INK, TS);
    } else {
        if ((now / 400) & 1) txtC(t, rx + bw / 2, by + bh / 2 - 8 * TS, "SIGNAL LOST", C_RED, TS + 1);
        char sl[32]; snprintf(sl, sizeof sl, "STATIC * %s", pl.name); txtC(t, rx + bw / 2, by + bh / 2 + 8, sl, C_MUTE, TS);
    }
    bngC(t, W / 2, SY(4), "LIVE ON SCENE", C_YEL, TS > 1 ? BS::MD : BS::SM);
    char ans[96];
    if (segT < ASK) captionWide(t, "SQUACHY", C_PINK, "LET'S GO LIVE TO STATIC. STATIC, WHAT ARE YOU SEEING?");
    else if (segT < WAIT) captionWide(t, "STATIC", C_CYAN, ". . .");
    else if (segT < ANS) { fieldAnswer(g, ans, sizeof ans); captionWide(t, "STATIC", C_CYAN, ans); }
    else if (lost) captionWide(t, "SQUACHY", C_PINK, "WE SEEM TO HAVE LOST STATIC. HE'LL BE FINE. PROBABLY.");
    else if (segT < BLOCKS || !s_fieldLost) captionWide(t, "STATIC", C_CYAN, s_fieldLost ? "BACK TO YOU, SQUA--" : "BACK TO YOU, SQUACHY.");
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
    bar(t, SX(12), ty, W - SX(90), 2, C_YEL);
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
    const int top = ty + 8, bot = H - STRIP_H - 4 - captionWideH() - 4 - 8 * TS - 4;
    char line[96]; line[0] = 0;
    if (stage == 0) {
        const int n = (int)(s_facts.k * out3(prog(tt, 200, 1400)));
        char num[8]; snprintf(num, sizeof num, "%d", n);
        const uint8_t sz = (uint8_t)(6 * TS);
        txtC(t, W / 2, top + SY(6), num, C_WHITE, sz);
        const float k = out3(prog(tt, 900, 1300));
        const int lw = (int)(SX(170) * k), ly = top + SY(6) + 8 * sz + SY(8);
        bar(t, W / 2 - lw / 2, ly, lw, 8 * TS + 8, C_PINK);
        if (k > 0.9f) txtC(t, W / 2, ly + 4, "DEVICES ON THE LOG", C_INK, TS);
        snprintf(line, sizeof line, "%d OF THEM. I COUNTED. TWICE.", s_facts.k);
    } else if (stage == 1) {
        struct Row { DetectionType ty; const char* name; uint8_t v; uint16_t c; };
        const Row rows[4] = { { DetectionType::AIRTAG, "TRACKERS", trk, C_PINK }, { DetectionType::CAMERA, "CAMERAS", cam, C_ORANGE }, { DetectionType::DRONE, "DRONES", drn, C_CYAN }, { othT, "GADGETS", oth, C_GRN } };
        uint8_t mx = 1; for (int i = 0; i < 4; i++) if (rows[i].v > mx) mx = rows[i].v;
        const int rh = (bot - top) / 4, bx = SX(130), bwMax = W - bx - SX(40);
        for (int i = 0; i < 4; i++) {
            const int y = top + i * rh; const float k = out3(prog(tt, 200 + i * 350, 700 + i * 350));
            Theme::drawTypeIcon(t, rows[i].ty, SX(24), y + rh / 2, rh / 2 - 3);
            txt(t, SX(44), y + rh / 2 - 4 * TS, rows[i].name, C_WHITE, TS);
            const int bw = (int)(bwMax * rows[i].v / mx * k);
            bar(t, bx, y + rh / 2 - SY(7), bw > 2 ? bw : 2, SY(14), rows[i].c);
            if (k > 0.95f) { char v[6]; snprintf(v, sizeof v, "%d", rows[i].v); txt(t, bx + bw + 6, y + rh / 2 - 4 * TS, v, rows[i].c, TS); }
        }
        if (cam) snprintf(line, sizeof line, "%d CAMERA%s. SMILE. OR DON'T.", cam, cam == 1 ? "" : "S");
        else if (trk) snprintf(line, sizeof line, "%d TRACKER%s. CHECK YOUR BAG.", trk, trk == 1 ? "" : "S");
        else snprintf(line, sizeof line, "MOSTLY GADGETS. NOBODY PANIC.");
    } else if (stage == 2) {
        const int r = (bot - top) / 2 - 4, cx = W / 2 - SX(40), cy = top + (bot - top) / 2;
        t.fillCircle(cx, cy, r, rgb(8, 20, 14));
        roomRadar(t, eng, now, cx, cy, r);
        const int lx = cx + r + SX(16);
        const uint16_t lc[3] = { C_PINK, C_ORANGE, C_CYAN }; const char* ln[3] = { "TAGS", "CAMERAS", "DRONES" };
        for (int i = 0; i < 3; i++) { t.fillCircle(lx, top + SY(14) + i * SY(22), 2 + TS, lc[i]); txt(t, lx + 8, top + SY(14) + i * SY(22) - 4 * TS, ln[i], lc[i], TS); }
        txt(t, lx - 4, top + SY(14) + 3 * SY(22) - 4 * TS, "YOU: MIDDLE", C_WHITE, TS);
        const int avg = rn ? rs / rn : -90;
        snprintf(line, sizeof line, "%s", avg > -70 ? "MOST OF IT IS CLOSE. OF COURSE IT IS." : "EVERYTHING'S FAR AWAY. GOOD.");
    } else if (stage == 3) {
        const int gx = SX(30), gw = W - 2 * SX(30) - SX(40), gy = top, gh = bot - top - 8 * TS - 6;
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
        txt(t, gx, gy + gh + 4, "LAST HOUR", C_MUTE, TS);
        snprintf(line, sizeof line, "%s", pct > 5 ? "BUSIER THAN AN HOUR AGO. NOBODY TELLS ME WHY." : pct < -5 ? "QUIETER THAN AN HOUR AGO. I'LL TAKE IT." : "SAME AS AN HOUR AGO. STEADY.");
    } else {
        // The podium: the busiest WiFi channels, gold, silver, bronze.
        uint8_t best[3] = { 0, 0, 0 };
        for (uint8_t c = 1; c <= 14; c++) { if (chan[c] > chan[best[0]]) { best[2] = best[1]; best[1] = best[0]; best[0] = c; } else if (chan[c] > chan[best[1]]) { best[2] = best[1]; best[1] = c; } else if (chan[c] > chan[best[2]]) best[2] = c; }
        txtC(t, W / 2, top, "BUSIEST CHANNELS", C_MUTE, TS);
        const int base = bot, maxH = bot - top - 8 * (TS + 1) - 8 * (TS + 1) - SY(22);
        const int px[3] = { W / 2, W / 2 - SX(68), W / 2 + SX(68) }, ph[3] = { maxH, maxH * 7 / 10, maxH / 2 };
        const uint16_t pc[3] = { rgb(255, 210, 63), rgb(192, 199, 214), rgb(205, 127, 50) };
        const char* pl[3] = { "1ST", "2ND", "3RD" };
        for (int i = 0; i < 3; i++) {
            const float k = out3(prog(tt, 200 + i * 300, 700 + i * 300)); const int h = (int)(ph[i] * k);
            bar(t, px[i] - SX(30), base - h, SX(60), h, pc[i]);
            if (k > 0.9f) {
                txtC(t, px[i], base - h + 4, pl[i], C_INK, TS);
                char cl[8]; if (best[i] && chan[best[i]]) snprintf(cl, sizeof cl, "CH %d", best[i]); else snprintf(cl, sizeof cl, "--");
                txtC(t, px[i], base - h - 8 * (TS + 1) - 4, cl, C_WHITE, TS + 1);
            }
        }
        snprintf(line, sizeof line, "CHANNEL %d WINS AGAIN. NOBODY IS SURPRISED.", best[0] ? best[0] : s_facts.c);
    }
    txtR(t, W - SX(8), bot + 4, "SOURCE: THIS DEVICE * LAST 30 MIN", C_MUTE, 1);
    // The anchor in the corner, talking over it.
    const int cw = SX(62) + 10 * TS, ch = SY(44) + 8 * TS, cx0 = W - 4 - cw, cy0 = 4;
    bar(t, cx0 - 2, cy0 - 2, cw + 4, ch + 4, C_PINK);
    if (clipOn(t, cx0, cy0, cw, ch)) { ribsIn(t, cx0, cx0 + cw, cy0, cy0 + ch, deskPal(), now); squachy(t, castHost(), cx0 + cw / 2, cy0 + ch + (int)(18 * K), now, 0.9f, ((segT / 170) & 1) && (segT % 2400) > 200, VP::NONE); clipOff(t); }
    else bar(t, cx0, cy0, cw, ch, C_INK);
    captionWide(t, "SQUACHY", C_PINK, line);
    strip(t, eng, now);
}
void segBumper(TFT_eSPI& t, uint32_t now, uint32_t segT, bool back) {
    (void)segT;
    ribs(t, 0, H, PAL_PURP, now);
    bar(t, 0, H / 2 - 30, W, 52 + 8 * TS, C_INK);
    const char* title = "HACK THE PLANET!";
    bngC(t, W / 2, H / 2 - 24, title, C_PINK, BS::MD);
    static const char* AWAY[] = { "WE'LL BE RIGHT BACK", "DON'T TOUCH THAT DIAL. IT'S A SCREEN.", "BACK IN 6 SECONDS. COUNT THEM.", "STAY TUNED. IT'S NOT LIKE YOU'RE BUSY." };
    static const char* BACK[] = { "AND WE'RE BACK", "WE NEVER LEFT", "STILL ON. STILL WATCHING.", "AND... ACTION" };
    txtC(t, W / 2, H / 2 + 12, back ? BACK[(s_loop + s_idx) % 4] : AWAY[(s_loop + s_idx) % 4], C_WHITE, TS);
    if (back) squachy(t, CAST_BAND, W - 44, H - 2, now, 0.9f, false, VP::NONE, true);
}

// ---- the commercials -----------------------------------------------------------------
// The thing being sold: a can, a box, or (for the hat people) a hat.
void can(TFT_eSPI& t, int cx, int cy, int w, int h, uint16_t body, uint16_t band, const char* word) {
    coverText(cx - w / 2, cy - h / 2, w, h);
    t.fillRect(cx - w / 2, cy - h / 2, w, h, body);
    t.fillRect(cx - w / 2, cy - h / 2, w, h / 16 + 2, rgb(229, 231, 235)); t.fillRect(cx - w / 2, cy + h / 2 - h / 16 - 2, w, h / 16 + 2, rgb(229, 231, 235));
    t.fillRect(cx - w / 2 + 3, cy - h / 5, w - 6, h / 3, band);
    txtC(t, cx, cy - h / 5 + (h / 3 - 8 * TS) / 2, word, C_INK, TS);
}
void canShine(TFT_eSPI& t, int cx, int cy, int w, int h, uint32_t now) {
    const int sx = cx - w / 2 + (int)((now / 8) % (uint32_t)(w + 30)) - 15;
    for (int r = 0; r < h; r++) { const int x = sx - r / 6; if (x > cx - w / 2 && x + 4 < cx + w / 2) t.drawFastHLine(x, cy - h / 2 + r, 4, rgb(200, 220, 255)); }
}
int canW(const char* word) { const int n = (int)strlen(word); return (n * 6 * TS + 12 > (int)(34 * K)) ? n * 6 * TS + 12 : (int)(34 * K); }
void product(TFT_eSPI& t, const Ad& ad, int cx, int cy) {
    if (!strcmp(ad.word, "HAT")) {
        coverText(cx - SX(30), cy - SY(14), SX(60), SY(50));
        t.fillTriangle(cx - SX(26), cy + SY(30), cx, cy - SY(12), cx + SX(26), cy + SY(30), rgb(207, 214, 230));
        t.fillTriangle(cx - SX(8), cy + SY(2), cx - SX(2), cy - SY(6), cx + SX(2), cy + SY(6), C_WHITE);
    } else {
        const int w = canW(ad.word) + SX(10), h = SY(36);
        coverText(cx - w / 2, cy - SY(6), w, h + SY(6));
        t.fillRect(cx - w / 2, cy - SY(6), w, h, ad.pal.b); t.drawRect(cx - w / 2, cy - SY(6), w, h, C_WHITE);
        t.fillRect(cx - w / 2 + 3, cy - SY(6) + 3, w - 6, 3, ad.pal.a);
        txtC(t, cx, cy - SY(6) + (h - 8 * TS) / 2, ad.word, C_WHITE, TS);
    }
    t.fillRect(cx - SX(30), cy + SY(30), SX(60), SY(8), rgb(89, 96, 121));
}
// A title, as big as it fits, centred.
void adTitle(TFT_eSPI& t, const char* s, int cx, int y, int maxW, uint16_t c, uint16_t sh) {
    const BS z = bnFit(s, maxW, BS::LG);
    if (bnW(s, z) <= maxW) { bngShadow(t, cx - bnW(s, z) / 2, y, s, c, sh, z); return; }
    char b[48]; snprintf(b, sizeof b, "%s", s); const char* ln[2]; const int n = wrapLines(b, (int)strlen(b) / 2 + 2, ln, 2);
    for (int i = 0; i < n; i++) bngShadow(t, cx - bnW(ln[i], BS::SM) / 2, y + i * (bnH(BS::SM) + 2), ln[i], c, sh, BS::SM);
}
void phoneBar(TFT_eSPI& t, const Ad& ad, uint32_t now, bool blink) {
    const int ph = 8 * (TS + 1) + 10, y = H - ph;
    bar(t, 0, y, W, ph, rgb(26, 12, 64)); bar(t, 0, y, W, 2, C_YEL);
    txt(t, 8, y + 6, ad.phone ? ad.phone : "1-800-SQUACHY", blink && ((now / 300) & 1) ? C_WHITE : C_YEL, TS + 1);
    txtR(t, W - 8, y + 6 + 4 * TS, ((now / 700) & 1) ? "OPERATORS" : "STANDING BY", C_CYAN, TS);
}
void adInfo(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint32_t now, uint32_t e) {
    char p0[24], p1[24];
    const int phH = 8 * (TS + 1) + 10;
    if (e < 3200) {
        // Before and after.
        t.fillRect(0, 0, W / 2, H, rgb(58, 58, 68));
        ribsIn(t, W / 2, W, 0, H, PAL_CAM, now);
        squachy(t, wear(O_PLAIN), W / 4, H - SY(30), now, 1.3f, false, VP::SAD);
        if (e > 1200) squachy(t, wear(ad.outfit), W * 3 / 4, H - SY(30), now, 1.3f, true, VP::CHEER);
        s_greyX0 = 0; s_greyX1 = W / 2;
        bar(t, W / 4 - SX(32), SY(8), SX(64), 8 * TS + 8, C_INK); txtC(t, W / 4, SY(8) + 4, "BEFORE", C_MUTE, TS);
        if (e > 1200) { bar(t, W * 3 / 4 - SX(32), SY(8), SX(64), 8 * TS + 8, C_YEL); txtC(t, W * 3 / 4, SY(8) + 4, "AFTER", C_INK, TS); }
        bar(t, 0, H - SY(26), W, SY(26), C_INK); txtC(t, W / 2, H - SY(26) + (SY(26) - 8 * TS) / 2, ad.b, C_WHITE, TS);
        return;
    }
    if (e < 10000) {
        const uint32_t tt = e - 3200;
        drawBg(t, ad.bg, eng, now, 0, H);
        squachy(t, wear(ad.outfit), SX(84), H - phH - 2, now, 1.5f, true, VP::POINT);
        bar(t, 0, 0, W, SY(34), C_INK); bar(t, 0, SY(34), W, 2, C_YEL);
        const BS nz = bnFit(ad.name, W - 12, BS::MD);
        bngC(t, W / 2, (SY(34) - bnH(nz)) / 2, ad.name, C_WHITE, nz);
        const int pyy = SY(92) + (int)(sinf(now / 400.0f) * 3);
        product(t, ad, SX(236), pyy);
        // AS SEEN ON.
        starburst(t, SX(30), SY(62), SY(26), 12, C_YEL, -(float)now / 1300.0f);
        txtC(t, SX(30), SY(62) - 12 * TS, "AS SEEN", C_INK, 1); txtC(t, SX(30), SY(62) - 4 * TS, "ON CH", C_INK, 1); txtC(t, SX(30), SY(62) + 4 * TS, "1337", C_INK, 1);
        // A second one flies in.
        if (tt > 3000) {
            const float k = out3(prog(tt, 3000, 3500));
            product(t, ad, W + SX(40) - (int)(SX(70) * k), pyy + SY(4));
            if (k > 0.9f) { starburst(t, SX(282), SY(60), SY(24), 10, C_RED, (float)now / 900.0f); txtC(t, SX(282), SY(60) - 4 * TS, "2 FOR 1!", C_WHITE, 1); }
        }
        // BUT WAIT.
        if (tt > 600 && tt < 2200) {
            const int jx = tt < 800 ? (int)((hash32(now / 40) % 7) - 3) : 0;
            const BS z1 = TS > 1 ? BS::LG : BS::MD;
            bngShadow(t, SX(150) - bnW("BUT WAIT!", z1) / 2 + jx, SY(84), "BUT WAIT!", C_YEL, C_RED, z1, 3);
            bngShadow(t, SX(150) - bnW("THERE'S MORE!", BS::SM) / 2 + jx, SY(84) + bnH(z1) + 4, "THERE'S MORE!", C_WHITE, C_RED, BS::SM);
        }
        // The price.
        if (tt > 2200) {
            piece(ad.a, 0, p0, sizeof p0); piece(ad.a, 1, p1, sizeof p1);
            const int bx = SX(150), by = SY(132), bw = W - bx - 4, bh = SY(48);
            bar(t, bx, by, bw, bh, C_INK);
            txt(t, bx + 6, by + 4, p0, C_MUTE, TS + 1);
            const float k = prog(tt, 2400, 2700); bar(t, bx + 4, by + 4 + 4 * (TS + 1), (int)((tw(t, p0, TS + 1) + 4) * k), 2 + TS, C_RED);
            if (tt > 2800) { const float d = out3(prog(tt, 2800, 3100)); txtR(t, bx + bw - 6, by - SY(24) + (int)(SY(40) * d) - 8 * TS, p1, C_YEL, TS + 1 + (tw(t, p1, TS + 2) < bw / 2 ? 1 : 0)); }
            txt(t, bx + 6, by + bh - 8 * TS - 3, "PLUS S&H", C_MUTE, TS);
            char cl[28]; snprintf(cl, sizeof cl, "CALL IN THE NEXT 0:%02u", (unsigned)(59 - (now / 1000) % 60));
            bar(t, bx, by + bh + 2, bw, 8 * TS + 6, C_RED); txt(t, bx + 6, by + bh + 5, cl, C_WHITE, TS);
        }
        // The fine print, far too fast to read.
        char fine[140]; snprintf(fine, sizeof fine, "RESULTS NOT TYPICAL. %s SQUACHY IS NOT A DOCTOR. VOID WHERE SIGNALS EXIST.", ad.legal);
        const int fy = H - phH - 10, fw = tw(t, fine, 1);
        bar(t, 0, fy - 1, W, 10, C_INK);
        txtClip(t, W - (int)((now / 3) % (uint32_t)(fw + W)), fy, fine, C_MUTE, 1, 0, W, false);
        phoneBar(t, ad, now, true);
        return;
    }
    if (e < 11500) {
        // Real customers*.
        drawBg(t, Settings::Background::SYNTHWAVE, eng, now, 0, H);
        const int8_t cast[3] = { O_SHARK, O_PLUMBER, O_YZZERD };
        for (int i = 0; i < 3; i++) squachy(t, wear(cast[i]), SX(64 + i * 96), H - SY(22), now + i * 200, 1.0f, true, VP::CHEER);
        bngShadow(t, W / 2 - bnW("REAL CUSTOMERS*", BS::MD) / 2, SY(4), "REAL CUSTOMERS*", C_YEL, C_INK, BS::MD);
        for (int i = 0; i < 3; i++) {
            if (e < 10100 + i * 300u) continue;
            char q[24]; piece(ad.c, i, q, sizeof q);
            const int cw = SX(92), x = SX(18) + i * SX(96) - SX(16) + SX(14), y = SY(36);
            bar(t, x, y, cw, 8 * TS + 10, C_WHITE); txtC(t, x + cw / 2, y + 5, q, C_INK, TS);
        }
        bar(t, 0, H - SY(16), W, SY(16), C_INK); txtC(t, W / 2, H - SY(16) + (SY(16) - 8) / 2, "*PAID ACTORS. ALL OF THEM SQUACHY.", C_MUTE, 1);
        return;
    }
    if (e < 13000) {
        // Theirs, on fire. Ours, glowing.
        drawBg(t, Settings::Background::FIRE, eng, now, 0, H);
        ribsIn(t, W / 2, W, 0, H, PAL_CAM, now);
        squachy(t, wear(O_PLAIN), W / 4, H - SY(14), now, 1.2f, false, VP::SAD);
        const int gl = SY(36) + (int)(sinf(now / 200.0f) * SY(4));
        t.fillCircle(W * 3 / 4, H - SY(14) - (int)(52 * 1.2f * K), gl, rgb(90, 90, 60));
        squachy(t, wear(ad.outfit), W * 3 / 4, H - SY(14), now, 1.2f, true, VP::CHEER);
        bar(t, W / 4 - SX(50), SY(6), SX(100), 8 * TS + 10, C_INK); txtC(t, W / 4, SY(6) + 5, "THEIRS", C_MUTE, TS);
        bar(t, W * 3 / 4 - SX(50), SY(6), SX(100), 8 * TS + 10, C_YEL); txtC(t, W * 3 / 4, SY(6) + 5, "OURS", C_INK, TS);
        if (e > 11900) for (int d = -3; d <= 3; d++) { t.drawLine(SX(30) + d, SY(50), SX(130) + d, SY(190), C_RED); t.drawLine(SX(130) + d, SY(50), SX(30) + d, SY(190), C_RED); }
        return;
    }
    // The operators, standing by.
    ribs(t, 0, H, PAL_PURP, now * 2);
    txtC(t, W / 2, SY(6), "OPERATORS", C_CYAN, TS + 1);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 6; c++) {
        const bool on = unit(r * 9 + c + now / 200) > 0.5f; const int x = SX(40 + c * 42), y = SY(32 + r * 30);
        bar(t, x, y, SX(32), SY(22), rgb(34, 32, 64)); bar(t, x + SX(4), y + SY(4), SX(8), SY(8), on ? C_RED : rgb(68, 17, 17)); bar(t, x + SX(14), y + SY(6), SX(14), SY(10), rgb(58, 56, 96));
    }
    char ord[32]; snprintf(ord, sizeof ord, "ORDERS TODAY: %d", 1300 + (int)(prog(e, 13000, 14200) * 37));
    txtC(t, W / 2, SY(128), ord, C_YEL, TS + 1);
    if (e > 13500) { const BS z = BS::LG; bngShadow(t, W / 2 - bnW("ORDER NOW!", z) / 2, SY(150), "ORDER NOW!", C_WHITE, C_RED, z, 3); }
    phoneBar(t, ad, now, false);
}
void adSpot(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint32_t now, uint32_t e) {
    // The stage: a glow behind the product.
    auto stage = [&]() {
        t.fillRect(0, 0, W, H, rgb(5, 10, 42));
        for (int i = 0; i < 6; i++) t.fillCircle(W / 2, SY(100), SY(200) - i * SY(32), mix565(rgb(5, 10, 42), rgb(29, 79, 209), (i + 1) / 6.0f));
    };
    const int cw = canW(ad.word), chh = (int)(94 * K);
    char f[3][12]; for (int i = 0; i < 3; i++) piece(ad.b, i, f[i], sizeof f[i]);
    if (e < 2600) {
        stage();
        const int w = cw + (int)(fabsf(sinf(now / 900.0f)) * 4 * K);
        t.fillRect(W / 2 - SX(40), SY(112) + chh / 2 + SY(4), SX(80), SY(10), rgb(10, 15, 48)); t.drawFastHLine(W / 2 - SX(40), SY(112) + chh / 2 + SY(4), SX(80), C_CYAN);
        can(t, W / 2, SY(112), w, chh, ad.pal.b, C_YEL, ad.word); canShine(t, W / 2, SY(112), w, chh, now);
        adTitle(t, ad.name, W / 2, SY(8), W - 12, C_WHITE, rgb(10, 26, 110));
        return;
    }
    if (e < 5400) {
        // Quick cuts: him, a word, him, a word.
        const uint32_t c = (e - 2600) / 700;
        if ((c & 1) == 0) {
            drawBg(t, ad.bg, eng, now * 3, 0, H);
            squachy(t, wear(ad.outfit), SX(120) + (int)((e % 700) / 5), H - SY(12), now, 1.4f, true, VP::DANCE);
            for (int i = 0; i < 12; i++) bar(t, (int)((now * 2 + i * 70) % (uint32_t)(W + 80)) - 80, (int)(unit(i + c * 13) * H), SX(50), 2, C_WHITE);
        } else {
            t.fillRect(0, 0, W, H, rgb(10, 26, 110));
            char wd[20]; piece(ad.a, c == 1 ? 0 : 1, wd, sizeof wd);
            const BS z = bnFit(wd, W - 20, BS::LG);
            bngShadow(t, W / 2 - bnW(wd, z) / 2, H / 2 - bnH(z) / 2, wd, C_WHITE, C_INK, z, 3);
        }
        return;
    }
    if (e < 9000) {
        // The pack shot.
        stage();
        const int cx = SX(80), cy = SY(110);
        t.fillRect(cx - SX(40), cy + chh / 2 + SY(4), SX(80), SY(10), rgb(10, 15, 48));
        can(t, cx, cy, cw, chh, ad.pal.b, C_YEL, ad.word); canShine(t, cx, cy, cw, chh, now);
        const int rx = SX(146), rw = W - rx - 6, rcx = rx + rw / 2;
        adTitle(t, ad.name, rcx, SY(30), rw, C_WHITE, rgb(10, 26, 110));
        char tg[80]; snprintf(tg, sizeof tg, "%s", ad.tag); const char* ln[3]; const int n = wrapLines(tg, rw / (6 * TS), ln, 3);
        for (int i = 0; i < n; i++) txtC(t, rcx, SY(96) + i * (8 * TS + 3), ln[i], C_CYAN, TS);
        const uint32_t n3 = (e - 5400) / 350;
        for (uint32_t i = 0; i < 3 && i < n3; i++) note(t, rcx - SX(30) + (int)i * SX(24), SY(140) - (int)i * SY(6), i == 0 ? C_PINK : i == 1 ? C_CYAN : C_YEL);
        if (n3 >= 3) { const float s = (now % 600) / 600.0f; starburst(t, rcx + SX(50), SY(140), (int)(SY(6) + s * SY(10)), 4, C_WHITE, s); }
        if (n3 >= 4) txtC(t, rcx, SY(172), ad.c, C_WHITE, 1);
        bar(t, 0, H - SY(16), W, SY(16), C_INK); txtC(t, W / 2, H - SY(16) + (SY(16) - 8) / 2, ad.legal, C_MUTE, 1);
        return;
    }
    if (e < 10500) {
        // Slow motion: it falls, turning, drops flying off it.
        stage();
        const float k = prog(e, 9000, 10500); const int y = -SY(60) + (int)(SY(230) * k), x = W / 2 + (int)(sinf(k * 6) * SX(10));
        can(t, x, y, cw, chh, ad.pal.b, C_YEL, ad.word);
        for (int i = 0; i < 14; i++) { const float a = unit(i) * 6.28f, d = SY(20) + k * SY(80) * unit(i + 3); bar(t, x + (int)(cosf(a) * d), y + (int)(sinf(a) * d), 2 + TS, 2 + TS, (i & 1) ? rgb(124, 196, 255) : rgb(199, 230, 255)); }
        bar(t, SX(8), SY(8), tw(t, "SLOW-MO", TS) + 10, 8 * TS + 6, C_INK); txt(t, SX(8) + 5, SY(8) + 3, "SLOW-MO", C_WHITE, TS);
        return;
    }
    if (e < 11800) {
        // The grab: he tears past, and the can goes with him.
        stage();
        t.fillRect(W / 2 - SX(40), SY(112) + chh / 2 + SY(4), SX(80), SY(10), rgb(10, 15, 48)); t.drawFastHLine(W / 2 - SX(40), SY(112) + chh / 2 + SY(4), SX(80), C_CYAN);
        if (e < 10950) can(t, W / 2, SY(112), cw, chh, ad.pal.b, C_YEL, ad.word);
        else { const float k = prog(e, 10950, 11500); t.fillCircle(W / 2, SY(140), SY(6) + (int)(SY(20) * k), mix565(C_WHITE, rgb(29, 79, 209), k)); if (e > 11300) bngShadow(t, W / 2 - bnW("?!", BS::LG) / 2, SY(70), "?!", C_YEL, C_INK, BS::LG); }
        const float k = prog(e, 10700, 11200);
        if (k > 0 && k < 1) squachy(t, wear(ad.outfit), -SX(60) + (int)((W + SX(120)) * k), H - SY(20), now, 1.4f, true, VP::DANCE);
        for (int i = 0; i < 10; i++) bar(t, (int)((now * 3 / 2 + i * 60) % (uint32_t)(W + 80)) - 80, SY(60) + (int)(unit(i) * SY(120)), SX(40), 2, C_WHITE);
        return;
    }
    // The family.
    stage();
    const uint16_t fc[3] = { ad.pal.b, rgb(225, 29, 72), rgb(22, 163, 74) };
    int fw = 0; for (int i = 0; i < 3; i++) { const int w = canW(f[i]); if (w > fw) fw = w; }
    for (int i = 0; i < 3; i++) { const float k = out3(prog(e, 11800 + i * 200, 12200 + i * 200)); can(t, W / 2 + (i - 1) * (fw + SX(14)), SY(104) + (int)((1 - k) * SY(160)), fw, chh, fc[i], i == 0 ? C_YEL : C_WHITE, f[i]); }
    starburst(t, W - SX(40), SY(30), SY(24), 12, C_RED, (float)now / 700.0f); txtC(t, W - SX(40), SY(30) - 4 * TS, "NEW!", C_WHITE, TS);
    adTitle(t, ad.name, W / 2, SY(176), W - 12, C_WHITE, rgb(10, 26, 110));
    txtC(t, W / 2, H - 8 * TS - 6, "NOW IN THREE FLAVOURS.", C_CYAN, TS);
}
void adLocal(TFT_eSPI& t, const DetectionEngine& eng, const Ad& ad, uint32_t now, uint32_t e) {
    const int8_t owner = ad.outfit == O_CAPTAIN ? O_TALL : O_CAPTAIN;
    char s1[28], s2[32], s3[24]; piece(ad.c, 0, s1, sizeof s1); piece(ad.c, 1, s2, sizeof s2); piece(ad.c, 2, s3, sizeof s3);
    const int cbH = 8 * (TS + 1) + 10;
    auto comeOnDown = [&](uint32_t n) { bar(t, 0, H - cbH, W, cbH, C_RED); txtC(t, W / 2, H - cbH + 5, ((n / 250) & 1) ? "COME ON DOWN!!!" : "COME ON DOWN!", C_WHITE, TS + 1); };
    // The end card, behind the star wipe.
    auto endCard = [&]() {
        drawBg(t, ad.bg, eng, now, 0, H);
        squachy(t, wear(ad.outfit), SX(72), H - SY(14), now, 1.3f, false, VP::CHEER);
        const int rx = SX(140), rw = W - rx - 6, rcx = rx + rw / 2;
        adTitle(t, ad.name, rcx, SY(24), rw, C_WHITE, rgb(0, 49, 74));
        char tg[80]; snprintf(tg, sizeof tg, "%s", ad.tag); const char* ln[3]; const int n = wrapLines(tg, rw / (6 * TS), ln, 3);
        for (int i = 0; i < n; i++) txtC(t, rcx, SY(90) + i * (8 * TS + 3), ln[i], C_WHITE, TS);
        bar(t, rx, SY(150), rw, 8 * (TS + 1) + 10, C_INK); txtC(t, rcx, SY(150) + 5, ad.phone, C_YEL, TS + 1);
    };
    if (e < 4200) {
        // The real customer*, in an office, talking to camera.
        for (int y = 0; y < H; y++) t.drawFastHLine(0, y, W, mix565(rgb(59, 74, 110), rgb(27, 34, 54), (float)y / H));
        t.fillRect(SX(200), SY(30), SX(90), SY(70), rgb(75, 90, 128)); t.fillRect(SX(204), SY(34), SX(82), SY(62), rgb(122, 164, 214));
        t.drawFastVLine(SX(245), SY(34), SY(62), rgb(75, 90, 128));
        squachy(t, wear(ad.outfit), SX(110), H - SY(24), now, 1.45f, true, VP::NONE);
        const int ly = H - SY(66);
        bar(t, 0, ly, SX(150), SY(36), C_INK); bar(t, 0, ly, 4, SY(36), rgb(45, 108, 223));
        bng(t, 10, ly + 2, ad.word, C_WHITE, TS > 1 ? BS::MD : BS::SM); txt(t, 10, ly + SY(36) - 8 * TS - 3, "REAL CUSTOMER*", C_YEL, TS);
        // Five stars, one by one.
        for (int i = 0; i < 5; i++) { const bool lit = e > 600u + i * 250u; starburst(t, SX(196 + i * 24), SY(116), SY(10), 5, lit ? C_YEL : rgb(60, 60, 80), -1.5708f); }
        // His quote, typed out.
        if (e > 1900) {
            const size_t len = strlen(ad.a); size_t n = (e - 1900) / 45; if (n > len) n = len;
            char q[64]; snprintf(q, sizeof q, "\"%.*s%s", (int)n, ad.a, n == len ? "\"" : "");
            const char* ln[3]; const int nl = wrapLines(q, (SX(130) - 10) / (6 * TS), ln, 3);
            bar(t, SX(180), SY(132), SX(134), nl * (8 * TS + 3) + 10, C_WHITE);
            for (int i = 0; i < nl; i++) txt(t, SX(180) + 5, SY(132) + 5 + i * (8 * TS + 3), ln[i], C_INK, TS);
        }
        char ft[64]; snprintf(ft, sizeof ft, "%s", ad.b); for (char* p = ft; *p; p++) if (*p == '|') *p = ' ';
        bar(t, 0, H - SY(16), W, SY(16), C_INK); txtC(t, W / 2, H - SY(16) + (SY(16) - 8) / 2, ft, C_MUTE, 1);
        return;
    }
    if (e < 6800) {
        // The owner bursts in, shouting, his cheap green screen showing.
        ribs(t, 0, H, { rgb(255, 210, 63), rgb(255, 176, 32) }, now * 3);
        const int x = SX(90) + (int)(sinf(now / 90.0f) * 3), feet = H - cbH - 2;
        const int jit = (int)(hash32(now / 80) % 3);
        t.fillRoundRect(x - SX(46) - jit, feet - (int)(118 * K), SX(92) + 2 * jit, (int)(118 * K), 10, rgb(45, 255, 106));
        squachy(t, wear(owner), x, feet, now, 1.5f, true, VP::HANDS_UP);
        const bool fl = (now / 250) & 1;
        starburst(t, SX(238), SY(64), SY(52), 14, fl ? C_RED : C_WHITE, (float)now / 500.0f);
        char a1[16], a2[16]; snprintf(a1, sizeof a1, "%s", s1); char* sp = strchr(a1, ' '); a2[0] = 0; if (sp) { *sp = 0; snprintf(a2, sizeof a2, "%s", sp + 1); }
        bngC(t, SX(238), SY(64) - bnH(BS::SM) - 1, a1, fl ? C_WHITE : C_RED, BS::SM); bngC(t, SX(238), SY(64) + 1, a2, fl ? C_YEL : C_INK, BS::SM);
        if (e > 5300) {
            starburst(t, SX(236), SY(160), SY(46), 12, rgb(45, 108, 223), -(float)now / 600.0f);
            char b[32]; snprintf(b, sizeof b, "%s", s2); const char* ln[2]; const int n = wrapLines(b, 12, ln, 2);
            for (int i = 0; i < n; i++) txtC(t, SX(236), SY(160) - n * (4 * TS + 2) + i * (8 * TS + 4), ln[i], C_WHITE, TS);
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
        // The price board, every line flapping over.
        ribs(t, 0, H, { rgb(255, 210, 63), rgb(255, 176, 32) }, now * 2);
        squachy(t, wear(owner), SX(66), H - cbH - 2, now, 1.4f, true, VP::POINT);
        const int bx = SX(140), by = SY(24), bw = W - bx - 8, bh = SY(150);
        bar(t, bx, by, bw, bh, rgb(17, 17, 17)); t.drawRect(bx, by, bw, bh, rgb(150, 150, 150));
        const char* L[3] = { "$0 DOWN", "$0 A MONTH", s3 };
        int longest = 0; for (int r = 0; r < 3; r++) { const int n = (int)strlen(L[r]); if (n > longest) longest = n; }
        const uint8_t fs = (6 * (TS + 1) + 4) * longest <= bw - 12 ? TS + 1 : TS;
        const int cellW = 6 * fs + 4, cells = (bw - 12) / cellW, cellH = 8 * fs + 10;
        for (int r = 0; r < 3; r++) {
            const int flip = (int)(prog(e, 9100 + r * 300, 9700 + r * 300) * 6);
            for (int c = 0; c < cells; c++) {
                const int x = bx + 6 + c * cellW, y = by + SY(14) + r * (cellH + SY(14));
                bar(t, x, y, cellW - 2, cellH, rgb(38, 38, 46)); t.drawFastHLine(x, y + cellH / 2, cellW - 2, C_BLACK);
                char ch[2] = { flip >= 6 ? (c < (int)strlen(L[r]) ? L[r][c] : ' ') : "0123456789$AB"[(c + flip * 3 + r) % 13], 0 };
                if (ch[0] != ' ') txt(t, x + (cellW - 2 - 6 * fs) / 2, y + 5, ch, C_WHITE, fs);
            }
        }
        comeOnDown(now);
        return;
    }
    if (e < 11800) {
        // Home-made WordArt: a rainbow, a hard shadow, a wobble.
        ribs(t, 0, H, { rgb(45, 108, 223), rgb(255, 63, 176) }, now * 4);
        const uint16_t rainbow[5] = { rgb(255, 59, 59), rgb(255, 210, 63), rgb(92, 255, 122), rgb(56, 232, 255), rgb(196, 92, 255) };
        const char* words[2] = { "AS LOW AS", "FREE!" };
        for (int wi = 0; wi < 2; wi++) {
            const char* s = words[wi]; const BS z = BS::LG; const int ww = bnW(s, z);
            int x = W / 2 - ww / 2; const int y0 = SY(36) + wi * (bnH(z) + SY(14));
            for (int i = 0; s[i]; i++) {
                char ch[2] = { s[i], 0 }; const int dy = (int)(sinf(now / 180.0f + i * 0.7f) * 4);
                bngShadow(t, x, y0 + dy, ch, rainbow[(i + wi) % 5], C_BLACK, z, 3);
                x += bnW(ch, z);
            }
        }
        bar(t, 0, SY(160), W, SY(40), C_INK);
        txtC(t, W / 2, SY(164), "1337 SIGNAL BLVD", C_YEL, TS + 1);
        txtC(t, W / 2, SY(164) + 8 * (TS + 1) + 4, "NEXT TO THE TOWER", C_WHITE, TS);
        return;
    }
    // The tube man on the lot, flags, and the number bouncing.
    for (int y = 0; y < SY(150); y++) t.drawFastHLine(0, y, W, mix565(rgb(125, 211, 252), rgb(186, 230, 253), (float)y / SY(150)));
    t.fillRect(0, SY(150), W, H - SY(150), rgb(107, 114, 128));
    for (int i = 0; i < 8; i++) { const int x = SX(10 + i * 42); t.fillRect(x, SY(18), 2, SY(30), rgb(68, 68, 68)); t.fillRect(x + 2, SY(18) + (int)(sinf(now / 200.0f + i) * 2), SX(14), SY(9), (i & 1) ? C_RED : C_YEL); }
    const int sway = (int)(sinf(now / 140.0f) * SX(14));
    squachy(t, wear(O_PLAIN), W / 2 + sway, SY(210), now, 1.4f, true, VP::DANCE);
    t.fillRect(W / 2 - SX(20), SY(206), SX(40), SY(18), rgb(51, 51, 51));
    const char* num = ad.phone; const BS z = TS > 1 ? BS::LG : BS::MD;
    int x = W / 2 - bnW(num, z) / 2;
    for (int i = 0; num[i]; i++) { char ch[2] = { num[i], 0 }; const int b = (int)(fmaxf(0, sinf(now / 120.0f - i * 0.6f)) * 10); bngShadow(t, x, SY(156) - b, ch, C_YEL, C_INK, z); x += bnW(ch, z); }
    adTitle(t, ad.name, W / 2, SY(56), W - 12, C_WHITE, rgb(0, 49, 74));
}
void adStamp(TFT_eSPI& t, uint32_t now, uint32_t segT, uint32_t ms, uint8_t ad);
void adSecret(TFT_eSPI& t, uint32_t now, uint32_t e);
void segAd(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const uint8_t a = s_run[s_idx].arg;
    if (a >= ADS_N) { adSecret(t, now, segT); return; }
    const Ad& ad = ADS[a];
    if (ad.fmt == F_INFO) adInfo(t, eng, ad, now, segT);
    else if (ad.fmt == F_SPOT) adSpot(t, eng, ad, now, segT);
    else adLocal(t, eng, ad, now, segT);
    adStamp(t, now, segT, s_run[s_idx].ms, a);
}
void segWeather(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    uint8_t slot = 0; const Line* l = said(BANK(L_WX), 6, segT, 200, slot);
    const int wx = W * 146 / 320 / 2;
    squachy(t, CAST_WX, wx, H - ANCHOR_FEET, now, 1.6f, l != nullptr, l ? VP::POINT : VP::NONE);
    const int x = W * 146 / 320, y = 30, w = W - x - 6, h = H * 118 / 240;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE); bar(t, x, y, w, h, C_INK);
    bar(t, x, y, w, 8 + 6 * TS, C_CYAN); txt(t, x + 4, y + 3, "SIGNAL WEATHER", C_INK, TS);
    txt(t, x + 4, y + 12 + 6 * TS, "WIFI BY CHANNEL", C_MUTE, TS);
    uint8_t chan[15] = { 0 }; uint8_t mx = 1;
    for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && d->channel >= 1 && d->channel <= 14) { chan[d->channel]++; if (chan[d->channel] > mx) mx = chan[d->channel]; } }
    const int bw = (w - 12) / 14, base = y + h - 24, bh = h - 60;
    for (int c = 1; c <= 14; c++) {
        const int v = chan[c] * bh / mx;
        bar(t, x + 6 + (c - 1) * bw, base - v, bw - 2, v, c == s_facts.c ? C_PINK : (c == 1 || c == 6 || c == 11) ? C_CYAN : C_GRN);
        if (c == 1 || c == 6 || c == 11 || c == 14) { char d[3]; snprintf(d, sizeof d, "%d", c); txt(t, x + 6 + (c - 1) * bw, base + 3, d, C_MUTE, TS); }
    }
    char bt[28]; snprintf(bt, sizeof bt, "BLUETOOTH: %s (%d)", s_facts.b > 24 ? "HEAVY" : s_facts.b > 8 ? "STEADY" : "LIGHT", s_facts.b);
    txtR(t, x + w - 4, y + h - 3 - 8 * TS, bt, C_PINK, TS);
    s_bubbleMaxR = x - 8;
    say(t, l, nullptr, { wx, H - ANCHOR_FEET, 1.6f });
    s_bubbleMaxR = 0;
    bug(t, now); live(t, now, "LIVE", C_RED);
    char fact[24]; snprintf(fact, sizeof fact, "CH %d IS PACKED", s_facts.c);
    lowerThird(t, segT, 300, "NIMBUS", "SIGNAL WEATHER", fact, C_CYAN);
    strip(t, eng, now);
}
void segMail(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, deskPal(), now);
    uint8_t slot = 0; const Line* l = said(BANK(L_MAIL), 8, segT, 200, slot);
    host(t, now, segT, 13, l && l->who == 'H', VP::NONE);
    int x, y, w, h, lean; otsRect(x, y, w, h, lean);
    shearPanel(t, x, y, w, h, lean, PAL_CAM, C_CYAN, now);
    const int hh = 8 * TS + 8;
    shearBand(t, x, y, w, h, lean, 2, hh, C_CYAN);
    txt(t, x + leanAt(lean, hh / 2, h) + 6, y + 4, "VIEWER MAIL", C_INK, TS);
#if SQUACH_MESH
    if (MeshTalk::inboxCount()) {
        const MeshTalk::Message& m = MeshTalk::inboxAt(0);
        char from[20]; snprintf(from, sizeof from, "FROM %s", m.from);
        txt(t, x + lean / 2 + 6, y + hh + 6, from, C_YEL, TS);
        const char* body = m.text ? m.body : (m.canned < MeshMsg::CANNED_N ? MeshMsg::CANNED[m.canned] : "...");
        const int LH = 8 * TS + 2, mc = (w - 12) / (6 * TS) - 2;
        char b[40]; snprintf(b, sizeof b, "\"%.*s\"", mc, body); txt(t, x + lean / 3 + 6, y + hh + 6 + LH + 4, b, C_WHITE, TS);
        if ((int)strlen(body) > mc) { snprintf(b, sizeof b, "%.*s", mc, body + mc); txt(t, x + lean / 4 + 6, y + hh + 6 + 2 * LH + 4, b, C_WHITE, TS); }
    }
#endif
    bandBox(t, now, false, l && l->who == 'B');
    say(t, l, nullptr, { 0, 0, 1 });
    bug(t, now); live(t, now, "LIVE", C_RED);
    lowerThird(t, segT, 300, "VIEWER MAIL", "FROM THE SQUAD", "ONE HOP. NO STAMP.", C_CYAN);
    strip(t, eng, now);
}
void segMusic(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_HOT, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_MUSIC), 9, segT, 200, slot);
    const int bx = W * 96 / 320;
    squachy(t, CAST_BAND, bx, H - ANCHOR_FEET, now, 1.5f, l && l->who == 'B', VP::DANCE);
    squachy(t, castHost(), W - (int)(40 * K), H - ANCHOR_FEET, now, 1.0f, l && l->who == 'H', VP::NONE);
    for (int i = 0; i < 9; i++) { const int v = 6 + (int)(unit(now / 80 + i * 7) * 36); bar(t, W * 200 / 320 + i * 7, H - ANCHOR_FEET - 6 - v, 5, v, i % 3 == 0 ? C_PINK : i % 3 == 1 ? C_CYAN : C_GRN); }
    if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bubble(t, b, l->who == 'B' ? Spk{ bx, H - ANCHOR_FEET, 1.5f } : Spk{ W - (int)(40 * K), H - ANCHOR_FEET, 1.0f }, 0); }
    bug(t, now); live(t, now, "LIVE", C_RED);
    char song[40]; snprintf(song, sizeof song, "\"%s\"", SONGS[(s_loop * 7 + 3) % SONGS_N]);
    lowerThird(t, segT, 300, "KILOWATT", song, "ONE GUY. LEGALLY A BAND.", C_PINK);
    strip(t, eng, now);
}
void segSignoff(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_HOT, now);
    squachy(t, castHost(), W * 80 / 320, H - 2, now, 1.35f, true, VP::CHEER);
    squachy(t, CAST_BAND, W * 240 / 320, H - 2, now, 1.35f, true, VP::CHEER);
    bar(t, 0, 6, W, 62 + 8 * TS, C_INK); bar(t, 0, 6, W, 3, C_CYAN); bar(t, 0, 65 + 8 * TS, W, 3, C_CYAN);
    bngC(t, W / 2, 12, "HACK THE PLANET!", (segT / 1200) % 2 ? C_YEL : C_PINK, BS::MD);
    txtC(t, W / 2, 54, "SAME TIME. SAME CHANNEL. 1337.", C_WHITE, TS);
    uint8_t slot = 0; const Line* l = said(BANK(L_SIGNOFF), 10, segT, 200, slot);
    static Line gagLine = { 'H', nullptr };
    if (l && slot == 0) { gagLine.s = GAGS[gagToday()].payoff; l = &gagLine; }
    if (l) {
        char b[96]; fillLine(l->s, nullptr, b, sizeof b); for (char* p = b; *p; p++) if (*p == '|') *p = ' ';
        const char* ln[2]; const int n = wrapLines(b, (W - 12) / (6 * TS), ln, 2), LH = 8 * TS + 3, bh = n * LH + 10;
        bar(t, 0, H - bh - 2, W, bh, C_INK);
        for (int i = 0; i < n; i++) txtC(t, W / 2, H - bh + 3 + i * LH, ln[i], l->who == 'B' ? C_CYAN : C_YEL, TS);
    }
}
#include "ui_signal_more.h"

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
static uint8_t s_rowTmp[1024];
inline void shiftRow(uint8_t* row, int w, int sh) {
    if (sh <= 0 || sh >= w) return;
    memmove(row + sh, row, (size_t)(w - sh));
    memset(row, 0, (size_t)sh);   // what a slipped line leaves is the blanking: black
}
int tape(TFT_eSPI& t, uint32_t now, uint32_t segT, bool decking) {
    (void)segT;
    int dy = 0;
    if (s_look == 0) { if (now < s_tearUntil) tear(t); return 0; }
    const Glitch g = glitchAt(now);
    if (s_fb && s_fbW <= (int)sizeof s_rowTmp) {
        if (!s_lut) buildLut();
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
        const bool rolling = s_look >= 3 && (now % 30000) < 2600;
        const int bandY = rolling ? (int)((now % 30000) * (uint32_t)(h + 30) / 2600) - 15 : -100;
        const int burstY = g.kind == Gl::BURST ? (int)(unit(g.seed) * (h - 40)) + 10 : -100;
        const int deckY = decking ? h * 7 / 10 : -100;
        const int tearY = g.kind == Gl::TEAR ? (int)(unit(g.seed + 1) * (h - 50)) : -100;
        const int tearH = 12 + (int)(unit(g.seed + 2) * 30), tearS = 16 + (int)(unit(g.seed + 3) * 50);
        const bool breakTear = now < s_tearUntil;   // the cut into BREAKING
        const int cr = TS, cb = 1;                   // how far red and blue slip
        for (int y = 0; y < h; y++) {
            uint8_t* row = fb + (size_t)y * w;
            int sh = 0; bool lift = false;
            if (s_look >= 3) {
                // The picture flags a pixel now and then, in slow bands.
                if (sinf(y * 0.09f + now * 0.0021f) > 0.95f) sh += 1;
                // The head switch: the last few lines ride right and shake.
                if (y >= h - 5) sh += 3 + (int)(hash32(now / 60 + y) % 4);
                if (y >= bandY && y < bandY + 5) { sh += 2 + (int)(hash32(now / 40 + y) % 3); lift = (y == bandY + 2); }
                if (y >= deckY && y < deckY + 6) { sh += 4 + (int)(hash32(now / 30 + y) % 6); lift = (y & 1); }
            }
            if (y >= burstY && y < burstY + 16) { sh += 5 + (int)(hash32(now / 25 + y) % 9); lift = (y % 3 == 0); }
            if (y >= tearY && y < tearY + tearH) sh += tearS;
            if (breakTear && (y / 9) % 3 == 0) sh += 6 + (int)(hash32(now / 30 + y / 9) % 20);
            if (sh) shiftRow(row, w, sh);
            if (s_greyX1 > s_greyX0) { if (!s_lut) buildLut(); for (int x = s_greyX0; x < s_greyX1 && x < w; x++) row[x] = s_grey[row[x]]; }
            if (s_look >= 2) {
                // The colour slips off its edges: red trails right, blue leads left.
                memcpy(s_rowTmp, row, (size_t)w);
                for (int x = 0; x < w; x++) {
                    const int xr = x - cr < 0 ? 0 : x - cr, xb = x + cb >= w ? w - 1 : x + cb;
                    row[x] = (uint8_t)((s_rowTmp[xr] & 0xE0) | (s_rowTmp[x] & 0x1C) | (s_rowTmp[xb] & 0x03));
                }
            }
            if (g.kind == Gl::DROP) for (int x = 0; x < w; x++) row[x] = s_grey[row[x]];
            if (lift) for (int x = 0; x < w; x++) row[x] = s_lift[row[x]];
            else if (y & 1) for (int x = 0; x < w; x++) row[x] = s_dim[row[x]];   // the scanlines
        }
        if (s_push) s_push();
    }
    return dy;
}


} // namespace

// ---- entry points -------------------------------------------------------------------------
void uiSignalInit(TFT_eSPI& t) {
    W = t.width(); H = t.height(); sizeUp();
    s_demoT0 = 0;   // set by the first frame
    t.fillRect(0, 0, W, H, Theme::BG);
    s_fresh = true; s_story = -1; s_breakPending = false;
    s_loop = Clock::trusted() ? (Clock::nowEpoch() / 97) % 4096 : (millis() / 977) % 4096;   // a different show after every restart
    memset(s_lastPick, 0xFF, sizeof s_lastPick);
    ShowMem::begin();
    s_remote = false;
}

// The segments the branded wipe runs between.
static bool newsy(Seg k) { return k == Seg::DESK || k == Seg::GUEST || k == Seg::FIELD || k == Seg::NUMBERS || k == Seg::WEATHER || k == Seg::MAIL || k == Seg::MUSIC; }

void uiSignalTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    W = t.width(); H = t.height(); sizeUp();
    if (s_demo && !s_demoT0) s_demoT0 = now ? now : 1;
    s_rng = hash32(now / 50) | 1;         // the static is the same inside one frame's bands
    refreshFacts(eng, now);
    if (s_fresh) { s_fresh = false; build(eng, now); advanceTo(0, now); }
    if (advance) {
        // A catch that cut in: it becomes BREAKING right now.
        if (s_breakPending) {
            s_breakPending = false;
            if (s_guestN < GUEST_CAP) { s_guest[s_guestN] = s_break; s_guest[s_guestN].hot = true; }
            else s_guest[GUEST_CAP - 1] = s_break;
            const uint8_t g = s_guestN < GUEST_CAP ? s_guestN++ : GUEST_CAP - 1;
            if (s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1]; s_run[s_idx + 1] = { Seg::BREAKING, 13000, g }; s_runN++; }
            advanceTo(s_idx + 1, now);
        }
        if (now - s_segStart >= s_run[s_idx].ms) {
            if (s_sleepSignoff && s_run[s_idx].kind == Seg::SIGNOFF) { s_sleepDue = true; s_sleepSignoff = false; s_sleepAt = 0; ShowMem::setSleepMin(0); }
            if (s_idx + 1 >= s_runN) { endEpisode(); s_loop++; build(eng, now); advanceTo(0, now); }
            else advanceTo(s_idx + 1, now);
        }
        // The sleep timer ran out: the show signs off, and then the board
        // goes back to its main screen.
        if (s_sleepAt && now >= s_sleepAt && !s_sleepSignoff) {
            s_sleepSignoff = true;
            if (s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1]; s_run[s_idx + 1] = { Seg::SIGNOFF, 5400, 0 }; s_runN++; }
            advanceTo(s_idx + 1, now);
        }
    }
    const uint32_t segT0 = now - s_segStart;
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
    s_tqN = 0; s_tqUsed = 0;
    s_greyX0 = s_greyX1 = 0; s_blocks = 0; s_callW = 0;
    s_defer = s_look >= 1 && s_fb != nullptr;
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
        case Seg::MUSIC:    segMusic(t, eng, vnow, segT); break;
        case Seg::SIGNOFF:  segSignoff(t, vnow, segT); break;
        case Seg::IDENT:    segIdent(t, vnow, segT); break;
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
    // The deck's words go on last: a VCR printed them over everything.
    if (s_look >= 4 && decking) { if (s_deck.kind == 1) osdLine(t, 'I', "PAUSE"); else osdLine(t, 'R', "REW"); }
    if (s_look >= 4 && s_idx == 1 && segT0 < 1800 && ((segT0 / 400) & 1) == 0) osdLine(t, 'P', "PLAY");
    if (s_look >= 1 && it.kind == Seg::IDENT && segT0 + 700 >= it.ms) vcrBlue(t, now, 'S', "STOP");
    // The remote's on-screen numbers: the channel after a skip, the sleep timer.
    if (now < s_chUntil) { char ch[8]; snprintf(ch, sizeof ch, "CH %02d", s_idx + 1); txtNow(t, 8 + 1, 6 + 1, ch, C_BLACK, TS * 3); txtNow(t, 8, 6, ch, C_GRN, TS * 3); }
    if (s_sleepAt && now + 60000u > s_sleepAt) { char sl[12]; snprintf(sl, sizeof sl, "SLEEP %lu", (unsigned long)((s_sleepAt > now ? s_sleepAt - now : 0) / 1000)); txtNow(t, 9, H - STRIP_H - 8 * (TS + 1) - 5, sl, C_BLACK, TS + 1); txtNow(t, 8, H - STRIP_H - 8 * (TS + 1) - 6, sl, C_GRN, TS + 1); }
    if (s_remote && now - s_remoteAt > 15000) s_remote = false;
    if (s_remote) drawRemote(t);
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

void uiSignalBreaking(const Detection& d, uint32_t now) {
    copyGuest(s_break, d, now);
    s_break.hot = true;
    s_breakPending = true;
}

// Upside down on April Fools: a tap lands where the picture is.
static void flipTap(int& x, int& y) { if (s_hol == HO_FOOLS && s_fb && !s_remote) { x = W - 1 - x; y = H - 1 - y; } }
bool uiSignalHitMonitor(int x, int y) {
    flipTap(x, y);
    if (s_remote) return false;
    return s_story >= 0 && s_monW > 0 && x >= s_monX && x < s_monX + s_monW && y >= s_monY && y < s_monY + s_monH;
}
bool uiSignalHitMode(int x, int y, int, int) {
    flipTap(x, y);
    if (s_remote) return false;
    return x >= s_modeX && x < s_modeX + s_modeW && y >= s_modeY && y < s_modeY + s_modeH;
}
void uiSignalSkip(uint32_t now) {
    if (s_idx + 1 < s_runN) advanceTo(s_idx + 1, now);
    else s_fresh = true;
    s_chUntil = now + 1200;
}
bool uiSignalTap(int x, int y, uint32_t now) {
    flipTap(x, y);
    if (s_remote) { s_remoteAt = now; if (remoteTap(x, y, now)) s_remote = false; return true; }
    if (s_tvW && x >= s_tvX && x < s_tvX + s_tvW && y >= s_tvY && y < s_tvY + s_tvH) { s_remote = true; s_remoteAt = now; return true; }
    // The call-in line, from the desk.
    if (s_run[s_idx].kind == Seg::DESK && s_callW && x >= s_callX && x < s_callX + s_callW && y >= s_callY && y < s_callY + s_callH && s_runN < RUN_CAP) {
        for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1];
        s_run[s_idx + 1] = { Seg::CALL, 9300, 0 }; s_runN++;
        advanceTo(s_idx + 1, now);
        return true;
    }
    return false;
}
bool uiSignalSleepDue() { const bool d = s_sleepDue; s_sleepDue = false; return d; }
void uiSignalForce(int slot, int hol, int rare) { s_forceSlot = (int8_t)slot; s_forceHol = (int8_t)hol; s_forceRare = (int8_t)rare; s_fresh = true; }
void uiSignalSetBuffer(uint8_t* fb, int w, int h) { s_fb = fb; s_fbW = w; s_fbH = h; }
void uiSignalSetLook(uint8_t pass) { s_look = pass > 5 ? 5 : pass; }
void uiSignalSetBufferHooks(void (*pull)(), void (*push)()) { s_pull = pull; s_push = push; }
void uiSignalSetDemo(bool on) { s_demo = on; }
const uint8_t* uiSignalStoryMac() { return s_story >= 0 ? s_guest[s_story].mac : nullptr; }
#endif // !SQW_STEPPING_STONE
