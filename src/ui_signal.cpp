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
constexpr uint16_t C_WHITE  = 0xFFFF;
constexpr uint16_t C_BLACK  = 0x0000;

// The ribbed panels: two tones each.
struct Pal { uint16_t a, b; };
constexpr Pal PAL_CAM  = { rgb(18, 28, 72),  rgb(30, 48, 110) };
constexpr Pal PAL_HOT  = { rgb(70, 10, 60),  rgb(120, 20, 95) };
constexpr Pal PAL_RED  = { rgb(80, 10, 14),  rgb(130, 20, 24) };
constexpr Pal PAL_GRN  = { rgb(8, 48, 30),   rgb(14, 82, 50) };
constexpr Pal PAL_GOLD = { rgb(70, 50, 8),   rgb(110, 82, 16) };
constexpr Pal PAL_PURP = { rgb(40, 14, 70),  rgb(66, 24, 110) };

// ---- a little randomness that is the same for the same frame ---------------
uint32_t s_rng = 0x9E3779B9u;
inline uint32_t rnd() { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
inline uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
inline float unit(uint32_t x) { return (hash32(x) & 0xFFFF) / 65536.0f; }

bool isTracker(DetectionType t) { return t == DetectionType::AIRTAG || t == DetectionType::SAMSUNG_TAG || t == DetectionType::GOOGLE_TAG || t == DetectionType::TILE; }
bool isCamera(DetectionType t)  { return t == DetectionType::AXON || t == DetectionType::CAMERA || t == DetectionType::RING || t == DetectionType::FLOCK || t == DetectionType::ALPR || t == DetectionType::RAVEN; }

// ---- the rundown -------------------------------------------------------------
enum class Seg : uint8_t { STATIC, HIJACK, TITLE, DESK, GUEST, BREAKING, BUMPER, AD, WEATHER, MAIL, SCORES, MUSIC, SIGNOFF };
struct Item { Seg kind; uint16_t ms; uint8_t arg; };   // arg: the guest slot or the ad
constexpr uint8_t RUN_CAP = 22;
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
int8_t  s_story = -1;           // the guest on the monitor, or -1
Guest   s_break;                // a fresh catch that cut in
bool    s_breakPending = false;
uint32_t s_tearUntil = 0;

// Where things were drawn, for taps.
int16_t s_monX = 0, s_monY = 0, s_monW = 0, s_monH = 0;
int16_t s_modeX = 0, s_modeY = 0, s_modeW = 0, s_modeH = 0;
int16_t s_hostX = 0, s_hostY = 0, s_hostW = 0, s_hostH = 0;

// ---- outfits (OutfitId order in squachy.cpp) ---------------------------------
constexpr int8_t O_TANOOKI = 1, O_UNICORN = 2, O_TINFOIL = 3, O_SHADOW = 4, O_PLUMBER = 5, O_TALL = 6, O_SPACE = 7,
                 O_BLUR = 8, O_CAPTAIN = 9, O_WOLF = 10, O_CHROME = 11, O_VOID = 12, O_PARKA = 13, O_SHARK = 14,
                 O_YZZERD = 15, O_9000 = 16, O_SHAMBLER = 17, O_ONE = 18, O_STRIPES = 19, O_MOTH = 20, O_REDWINGS = 21;
// The cast: a base outfit and a second worn over it (-1 for none).
struct Costume { int8_t base, top; };
constexpr Costume CAST_HOST   = { -1, -1 };            // the user's own outfit
constexpr Costume CAST_BAND   = { O_9000, O_ONE };     // the hair, and the glasses
constexpr Costume CAST_WX     = { O_PARKA, -1 };
constexpr Costume CAST_SPORTS = { O_CAPTAIN, -1 };

// ---- the commercials ---------------------------------------------------------
using VP = Squachy::VisitPose;
struct Ad { int8_t outfit; int8_t top; VP pose; const char* name; const char* tag; const char* legal; Settings::Background bg; Pal pal; };
const Ad ADS[] = {
    { O_TINFOIL, -1,  VP::HANDS_UP,    "TINFOIL HAT CO.",        "BLOCKS 5G, 4G AND SOME THOUGHTS.",            "DOES NOT BLOCK BLUETOOTH. NOTHING DOES.",      Settings::Background::DIGITAL,   PAL_GRN  },
    { O_PLUMBER, -1,  VP::POINT,       "BRO BROS PLUMBING",      "WE FIX LEAKS. THE DATA KIND. ALSO THE WET KIND.", "WARP ZONES EXTRA. PRINCESS NOT INCLUDED.", Settings::Background::SPECTRUM,  PAL_RED  },
    { O_BLUR, -1,     VP::DANCE,       "BLUE BLUR ENERGY",       "FAST. TOO FAST. NO REFUNDS.",                 "SIDE EFFECTS INCLUDE RINGS, LOOPS AND DROWNING.", Settings::Background::SYNTHWAVE, PAL_CAM },
    { O_SHARK, -1,    VP::GRR,         "SHARK SUIT INSURANCE",   "YOU'RE GONNA NEED A BIGGER POLICY. WE HAVE ONE.", "NOT VALID IN WATER.",                   Settings::Background::AQUARIUM,  PAL_CAM  },
    { O_YZZERD, -1,   VP::HANDS_UP,    "YZZERD'S SCHOOL OF MAGIC","LEARN XYZZY FROM HOME. NOTHING HAPPENS. AT FIRST.", "PLUGH SOLD SEPARATELY.",            Settings::Background::STARFIELD, PAL_PURP },
    { O_SHAMBLER, -1, VP::LOOK_AROUND, "SHAMBLER DENTAL",        "BRAAAINS. SORRY. FLOSS.",                     "SHAMBLE-INS WELCOME.",                        Settings::Background::FIRE,      PAL_GRN  },
    { O_STRIPES, -1,  VP::SAD,         "STRIPES: THE FRAGRANCE", "NOTES OF CONCRETE, REGRET, AND MESH.",        "TEN MINUTES TO A SENTENCE.",                  Settings::Background::TERMINAL,  PAL_GOLD },
    { O_VOID, -1,     VP::NONE,        "VOID OPTICAL",           "SEE NOTHING. KNOW EVERYTHING. BLINK ANYWAY.", "THE VOID ALSO SEES YOU.",                     Settings::Background::STARFIELD, PAL_PURP },
    { O_ONE, -1,      VP::POINT,       "RED PILL PHARMACY",      "ASK YOUR DOCTOR IF REALITY IS RIGHT FOR YOU. NOW IN GUMMY.", "THERE IS NO SPOON. OR REFUND.", Settings::Background::DIGITAL, PAL_RED },
    { O_SPACE, -1,    VP::NONE,        "MOONBASE TIMESHARES",    "LOW_Y GRAVITY. LOWER RATES. ZERO NETS.",        "AIR NOT INCLUDED.",                           Settings::Background::TOASTERS,  PAL_CAM  },
    { O_CAPTAIN, -1,  VP::NONE,        "CAPTAIN'S CRUISES",      "A THREE HOUR TOUR. BRING A RADIO.",           "TOUR MAY EXCEED THREE HOURS. OR YEARS.",      Settings::Background::AQUARIUM,  PAL_GOLD },
    { O_WOLF, -1,     VP::CHEER,       "HOWLING ACADEMY",        "HOWL AT YOUR OWN PACE. FULL MOON NOT REQUIRED.", "MOON NOT GUARANTEED.",                     Settings::Background::FIREFLIES, PAL_PURP },
    { O_TANOOKI, -1,  VP::HANDS_UP,    "TANOOKI LEAF DELIVERY",  "FLY. TURN TO STONE. REPEAT. IT'S A LIVING.",  "STATUE MODE IS PERMANENT IN SOME AREAS.",     Settings::Background::SNOWFALL,  PAL_GOLD },
    { O_UNICORN, -1,  VP::CHEER,       "GLITTER DEFENSE SYSTEMS","PROTECTION THAT SPARKLES. THE HORN IS REAL.", "GLITTER IS FOREVER.",                         Settings::Background::SYNTHWAVE, PAL_HOT  },
    { O_PARKA, -1,    VP::NONE,        "PARKA OUTLET",           "40% OFF. ALSO THE TEMPERATURE.",              "NO RETURNS. YOU'LL NEED IT.",                 Settings::Background::SNOWFALL,  PAL_CAM  },
    { O_TALL, -1,     VP::POINT,       "TALL BRO LADDER CO.",    "WE'LL GET IT. IT'S FINE. HOLD THE BOTTOM.",   "IT WAS NOT FINE.",                            Settings::Background::SPECTRUM,  PAL_GRN  },
    { O_CHROME, -1,   VP::CHEER,       "CHROMEWING CHOPPERS",    "NO ROAD. ONLY THROTTLE. NO BRAKES, EITHER.",  "WHENEVER YOU SMELL ASPHALT, THINK OF US.",    Settings::Background::SYNTHWAVE, PAL_RED  },
    { O_MOTH, -1,     VP::LOOK_AROUND, "MOTH HOOD PORCH LIGHTS", "HE WILL COME. HE ALWAYS DOES. LOOK UP.",      "HE ALWAYS COMES.",                            Settings::Background::FIREFLIES, PAL_PURP },
    { O_REDWINGS, -1, VP::DANCE,       "RED WINGS DELIVERY",     "IT GIVES YOU WINGS. DECORATIVE ONES.",        "WINGS ARE DECORATIVE.",                       Settings::Background::FIRE,      PAL_RED  },
    { O_9000, -1,     VP::GRR,         "SCOUTER WORLD",          "READINGS OVER 9000. dBm NOT INCLUDED.",       "SCOUTER MAY EXPLODE.",                        Settings::Background::TERMINAL,  PAL_GOLD },
    { O_SHADOW, -1,   VP::NONE,        "FREELANCE POLICE SUPPLY","CRIME SOLVED. MOSTLY. WE ATE THE EVIDENCE.",  "A DOG AND A RABBIT THING ARE NOT LIABLE.",    Settings::Background::SPECTRUM,  PAL_CAM  },
    { O_VOID, -1,     VP::HANDS_UP,    "TENTACLE HOME SECURITY", "TAKES ON THE WORLD. STARTS WITH YOUR PORCH.", "TENTACLE MAY TAKE OVER THE WORLD.",           Settings::Background::AQUARIUM,  PAL_PURP },
};
constexpr uint8_t ADS_N = sizeof(ADS) / sizeof(ADS[0]);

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

// The no-repeat memory: the last line drawn from each bank.
uint8_t s_lastPick[16];
uint8_t gagToday() { return (uint8_t)((Clock::trusted() ? Clock::localDay() : s_loop / 4) % GAGS_N); }

// The facts the slots are filled from, refreshed once a frame.
struct Facts { uint8_t k, c, b; } s_facts = { 0, 6, 0 };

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
int STRIP_H = 26;      // the newsreel strip's height
int LOW_Y   = 54;      // the lower third's top, measured from the bottom
int ANCHOR_FEET = 58;
// ---- the tape --------------------------------------------------------------
// The look is a VHS recording of a broadcast: no snow, but scanlines, colour
// that slips off its edges, the wobble and the ragged bottom rows a tape has,
// the deck's own moments (PLAY, PAUSE, REW), and once in a while a glitch.
uint8_t* s_fb = nullptr; int s_fbW = 0, s_fbH = 0;
void (*s_pull)() = nullptr; void (*s_push)() = nullptr;
bool s_demo = false; uint32_t s_demoT0 = 0;
uint8_t  s_look = 5;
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
void sizeUp() { K = H / 240.0f; TS = H >= 320 ? 2 : 1; STRIP_H = 18 + 8 * TS; LOW_Y = STRIP_H + 14 + 8 * TS + 6; ANCHOR_FEET = LOW_Y + 4; }

// Words are drawn after the tape, so the scanlines and the colour slip never
// touch them: a broadcast's graphics were laid over the picture, and the
// tape's faults are in the picture. While the frame is being drawn, txt()
// queues; the queue is drawn once the tape has had the pixels.
struct TxtQ { int16_t x, y, cl, cr; uint16_t c, off; uint8_t size, digits; };
constexpr int TQ_N = 110;
TxtQ     s_tq[TQ_N];
uint8_t  s_tqN = 0;
char     s_tqBuf[1800];
uint16_t s_tqUsed = 0;
bool     s_defer = false;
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
void tq(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size, int cl, int cr, bool digits) {
    const size_t n = strlen(s) + 1;
    if (!s_defer || s_tqN >= TQ_N || s_tqUsed + n > sizeof s_tqBuf) {
        if (cl > -30000) txtClipNow(t, x, y, s, c, size, cl, cr, digits); else txtNow(t, x, y, s, c, size);
        return;
    }
    memcpy(s_tqBuf + s_tqUsed, s, n);
    s_tq[s_tqN++] = { (int16_t)x, (int16_t)y, (int16_t)cl, (int16_t)cr, c, s_tqUsed, size, (uint8_t)digits };
    s_tqUsed = (uint16_t)(s_tqUsed + n);
}
inline void txt(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size = 1) { tq(t, x, y, s, c, size, -32000, 32000, false); }
inline void txtClip(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size, int cl, int cr, bool digits) { tq(t, x, y, s, c, size, cl, cr, digits); }
// The queue, drawn: `dy` follows the picture when the hold slips.
void flushText(TFT_eSPI& t, int dy, int h) {
    for (uint8_t i = 0; i < s_tqN; i++) {
        const TxtQ& e = s_tq[i];
        if (!e.size) continue;
        int y = e.y + dy; if (y >= h) y -= h;
        const char* str = s_tqBuf + e.off;
        if (e.cl > -30000) txtClipNow(t, e.x, y, str, e.c, e.size, e.cl, e.cr, e.digits);
        else txtNow(t, e.x, y, str, e.c, e.size);
    }
    s_tqN = 0; s_tqUsed = 0;
}
inline int tw(TFT_eSPI& t, const char* s, uint8_t size = 1) { t.setTextFont(1); t.setTextSize(size); return t.textWidth(s); }
inline void txtC(TFT_eSPI& t, int cx, int y, const char* s, uint16_t c, uint8_t size = 1) { txt(t, cx - tw(t, s, size) / 2, y, s, c, size); }
inline void txtR(TFT_eSPI& t, int rx, int y, const char* s, uint16_t c, uint8_t size = 1) { txt(t, rx - tw(t, s, size), y, s, c, size); }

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
        int ex = e.x, ew = 6 * e.size * (int)strlen(s_tqBuf + e.off);
        if (e.cl > -30000) { if (ex < e.cl) { ew -= e.cl - ex; ex = e.cl; } if (ex + ew > e.cr) ew = e.cr - ex; }
        const int eh = 8 * e.size;
        if (ex < x + w && ex + ew > x && e.y < y + h && e.y + eh > y) e.size = 0;
    }
}
void bar(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c) { coverText(x, y, w, h); t.fillRect(x, y, w, h, c); }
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

// Chrome: the channel bug, the LIVE badge.
void bug(TFT_eSPI& t, uint32_t now) {
    char tm[12] = "21:04";
    if (Clock::trusted()) Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour(), nullptr);
    const int w = 118 * TS, x = W - w - 4, h = 8 * TS + 6;
    bar(t, x, 4, w, h, C_INK);
    txt(t, x + 4, 7, "HTP", C_PINK, TS);
    txt(t, x + 30 * TS, 7, "CH 1337", C_WHITE, TS);
    txtR(t, x + w - 4, 7, tm, C_YEL, TS);
}
void live(TFT_eSPI& t, uint32_t now, const char* word, uint16_t c) {
    const int w = 6 * TS * (int)strlen(word) + 18, h = 8 * TS + 6;
    bar(t, 4, 4, w, h, c);
    if ((now / 500) & 1) t.fillCircle(11, 4 + h / 2, 3, C_WHITE);
    txt(t, 18, 7, word, C_WHITE, TS);
}
// The lower third: a tag chip and a line.
void lower(TFT_eSPI& t, const char* tag, uint16_t c, const char* line) {
    const int y = H - LOW_Y, h = 8 * TS + 14;
    bar(t, 0, y, W, h, C_INK);
    bar(t, 0, y, W, 2, c);
    const int tagW = 6 * TS * (int)strlen(tag) + 10;
    bar(t, 0, y + 2, tagW, h - 2, c);
    txt(t, 5, y + 8, tag, C_INK, TS);
    txt(t, tagW + 6, y + 8, line, C_WHITE, TS);
}
// The newsreel strip along the bottom, and the MODE chip at its end.
void strip(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now) {
    const int y = H - STRIP_H, h = STRIP_H;
    bar(t, 0, y, W, h, C_INK);
    bar(t, 0, y, W, 2, C_YEL);
    // The text: the log, newest first.
    static char reel[260];
    static uint32_t reelAt = 0;
    if (now - reelAt > 2000 || !reel[0]) {
        reelAt = now;
        size_t o = 0;
        const uint8_t n = eng.logCount();
        for (uint8_t i = 0; i < n && o < sizeof reel - 40; i++) {
            const Detection* d = eng.logAt(i);
            if (!d) continue;
            char nm[22]; const char* pn = Privacy::name(d->name, nm, sizeof nm);
            const char* tl = DetectionInfo::titleFor(d->type, d->vendor, pn);
            char label[16]; snprintf(label, sizeof label, "%s", tl && tl[0] ? tl : detectionTypeName(d->type));
            for (char* q = label; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
            const uint32_t ago = (now - d->lastSeen) / 60000u;
            if (d->stops >= 2)
                o += snprintf(reel + o, sizeof reel - o, "# %s FOLLOWING %lu MIN  ", label, (unsigned long)((d->lastSeen - d->firstSeen) / 60000u));
            else if (ago == 0)
                o += snprintf(reel + o, sizeof reel - o, "# %s NOW  ", label);
            else
                o += snprintf(reel + o, sizeof reel - o, "# %s %lu MIN AGO  ", label, (unsigned long)ago);
        }
        if (!o) snprintf(reel, sizeof reel, "# QUIET ROOM  # %d ON THE LOG  # CH %d CROWDED  # NEXT: THE WEATHER  ", s_facts.k, s_facts.c);
    }
    // Scroll it, drawing the '#' as a little diamond.
    const int cw = 6 * TS, modeW = 40 + 10 * TS, room = W - modeW - 4, ty = y + (h - 8 * TS) / 2;
    const int len = tw(t, reel, TS) + 40;
    int x = room - (int)((now / (9 / TS)) % (uint32_t)(len + room));
    // The diamonds are shapes; the words go on clean, clipped to the room.
    static char words[260];
    int xs = x;
    for (const char* p = reel; *p; p++, xs += cw) {
        if (xs >= room) break;
        if (*p == '#' && xs > -cw - 2) { const int m = y + h / 2, d = 5 * TS; t.fillTriangle(xs + cw / 2, m - d, xs + cw, m, xs + cw / 2, m + d, C_YEL); t.fillTriangle(xs + cw / 2, m - d, xs, m, xs + cw / 2, m + d, C_YEL); }
    }
    size_t k = 0; for (const char* p = reel; *p && k < sizeof words - 1; p++) words[k++] = *p == '#' ? ' ' : *p; words[k] = 0;
    txtClip(t, x, ty, words, C_WHITE, TS, 0, room, true);
    // MODE: the way out.
    s_modeX = W - modeW; s_modeY = y; s_modeW = modeW; s_modeH = h;
    bar(t, s_modeX, y + 2, modeW, h - 2, C_PANEL);
    bar(t, s_modeX, y + 2, 2, h - 2, C_YEL);
    txtC(t, s_modeX + modeW / 2, ty, "MODE", C_CYAN, TS);
}
// The desk: in front of the anchor, its top at his chest.
void desk(TFT_eSPI& t, int top) {
    // A news desk: a lit top surface in perspective, a panelled front with a
    // neon trim and the show's name, so it reads as furniture, not a hole.
    const int l = rightL() - 6, b = H - LOW_Y, topH = 6 + 4 * TS;
    const uint16_t TOP = rgb(92, 84, 160), TOP2 = rgb(70, 64, 130), FRONT = rgb(34, 30, 78), SEAM = rgb(52, 46, 108);
    // The top: a slab that rises a little to the right.
    t.fillTriangle(l, top + 4, W, top - 2, W, top + 4, TOP);
    t.fillRect(l, top + 4, W - l, topH, TOP2);
    t.drawLine(l, top + 4, W, top - 2, C_CYAN);
    t.drawFastHLine(l, top + 4 + topH - 1, W - l, C_CYAN);
    // The front.
    const int fy = top + 4 + topH;
    t.fillRect(l, fy, W - l, b - fy, FRONT);
    for (int x = l + 22 * TS; x < W; x += 30 * TS) t.drawFastVLine(x, fy + 2, b - fy - 2, SEAM);
    // Neon trim and the name plate.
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
// head is about 44 px tall at scale 1 and sits 72 px above his feet, so the
// same figures place the bubble whether he is the small band in his box or
// the big weather man.
struct Spk { int cx, baseY; float sc; };
inline int headTopY(const Spk& k)  { return k.baseY - (int)(72 * k.sc * K); }
inline int headMidY(const Spk& k)  { return k.baseY - (int)(50 * k.sc * K); }
inline int headR(const Spk& k)     { const int r = (int)(21 * k.sc * K); return r < 4 ? 4 : r; }

// A speech bubble for `k`. Up to 3 lines of 6x8. It sits over his head when
// there is room; when there isn't (he is small and low, or something is in
// the way), it goes beside him and the tail reaches across to his head.
// `avoidX` is the left column the bubble must stay clear of (the monitor's
// right edge), 0 for none.
void bubble(TFT_eSPI& t, const char* lines, const Spk& k, int avoidX) {
    char buf[80]; snprintf(buf, sizeof buf, "%s", lines);
    const char* ln[3]; int n = 0; ln[n++] = buf;
    for (char* p = buf; *p && n < 3; p++) if (*p == '|') { *p = 0; ln[n++] = p + 1; }
    const int LH = 8 * TS + 2;
    int w = 0; for (int i = 0; i < n; i++) { const int ww = tw(t, ln[i], TS); if (ww > w) w = ww; }
    w += 10; const int h = n * LH + 6;
    const int ax = k.cx, top = headTopY(k), mid = headMidY(k), r = headR(k);
    // First choice: over his head, a tail's length up.
    int x = ax - w / 2, y = top - h - 9;
    if (avoidX && x < avoidX + 2) x = avoidX + 2;
    if (x + w > W - 2) x = W - 2 - w;
    if (x < 2) x = 2;
    bool over = y >= 22 && !(avoidX && ax < avoidX);   // he is not inside the thing we avoid
    if (!over) {
        // Beside him instead, level with his head: to the right unless that
        // runs off the screen, then to the left.
        y = mid - h / 2; if (y < 22) y = 22; if (y + h > H - LOW_Y - 2) y = H - LOW_Y - 2 - h;
        x = ax + r + 10;
        if (avoidX && x < avoidX + 2) x = avoidX + 2;
        if (x + w > W - 2) x = ax - r - 10 - w;
        if (x < 2) x = 2;
    }
    coverText(x, y, w, h);
    t.fillRoundRect(x, y, w, h, 3, C_WHITE);
    t.drawRoundRect(x, y, w, h, 3, C_INK);
    // The tail: from the box's nearest edge to the edge of his head.
    int bx = ax < x ? x : ax > x + w ? x + w : ax;          // nearest point on the box to his head
    int by = mid < y ? y : mid > y + h ? y + h : mid;
    float dx = (float)(ax - bx), dy = (float)(mid - by);
    float len = sqrtf(dx * dx + dy * dy); if (len < 1) len = 1;
    const int tipX = ax - (int)(dx / len * r), tipY = mid - (int)(dy / len * r);
    // The tail's base straddles the nearest point along the box edge.
    const bool horiz = (by == y || by == y + h);          // base on the top or bottom edge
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

// A picture inside a box: Squachy drawn big and cut off at the box's edges,
// the way a broadcast frames a guest. Only where the frame is a whole
// buffer (the viewport is the band trick on the 3.5in CYD).
bool clipOn(TFT_eSPI& t, int x, int y, int w, int h) { if (!s_fb) return false; t.setViewport(x, y, w, h, false); return true; }
void clipOff(TFT_eSPI& t) { t.resetViewport(); }
// Kinds of guest: a word and a colour for the card's header and portrait.
struct Kind { const char* word; uint16_t c; Pal pal; };
Kind kindOf(DetectionType ty);

// The monitor: the guest, picture in picture.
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
void monitor(TFT_eSPI& t, const Guest& g, uint32_t now, bool hot) {
    const int w = monW(), h = monH(), x = 8, y = 30, hh = 8 * TS + 8, LH = 8 * TS + 3;
    s_monX = x - 4; s_monY = y - 4; s_monW = w + 8; s_monH = h + 8;
    const Kind kd = kindOf(g.type);
    bar(t, x - 4, y - 4, w + 8, h + 8, hot && ((now / 500) & 1) ? C_RED : C_LINE);
    bar(t, x, y, w, h, C_INK);
    // The header: what kind of guest, in its colour; BREAKING in red.
    const uint16_t hc = hot ? C_RED : kd.c;
    bar(t, x, y, w, hh, hc);
    txt(t, x + 4, y + 4, hot ? "BREAKING" : kd.word, hot ? C_WHITE : C_INK, TS);
    const bool cam = isCamera(g.type);
    if (cam && ((now / 900) & 1)) { const int rx = x + w - 12 - 10 * TS - 6 * TS * 4; t.fillCircle(rx, y + hh / 2, 2 * TS + 1, C_RED); txt(t, rx + 4 + 2 * TS, y + 4, "REC", hot ? C_WHITE : C_INK, TS); }
    // The portrait: the detection's own icon, big, on a dark plate in its colour.
    const int pw = (int)(46 * K), ph = h - hh - 8 - (8 * TS + 9), px = x + 4, py = y + hh + 4;
    bar(t, px, py, pw, ph, rgb(10, 12, 30));
    const int icx = px + pw / 2, icy = py + ph / 2, ir = (pw < ph ? pw : ph) / 2 - 3;
    // A slow pulse ring behind it: the signal, heard.
    const int pr = ir - 2 + (int)((now / 140) % 6);
    if (pr < pw / 2) t.drawCircle(icx, icy, pr, hc);
    Theme::drawTypeIcon(t, g.type, icx, icy, ir - 3);
    t.drawRect(px - 1, py - 1, pw + 2, ph + 2, hc);
    // The facts beside him.
    const int fx = px + pw + 6, maxC = (x + w - 4 - fx) / (6 * TS);
    char tl[22];
    snprintf(tl, sizeof tl, "%.*s", maxC, g.title);                    txt(t, fx, py + 1, tl, C_WHITE, TS);
    char sb[24]; snprintf(tl, sizeof tl, "%.*s", maxC, subOf(g, sb, sizeof sb));  txt(t, fx, py + 1 + LH, tl, C_YEL, TS);
    sigBars(t, fx, py + 2 * LH + 1, g.rssi, TS);
    char db[12]; snprintf(db, sizeof db, "%d", g.rssi); txt(t, fx + 18 * TS, py + 2 * LH + 2, db, C_MUTE, TS);
    char l2[24]; uint16_t sc2 = C_TEXT;
    const uint32_t ago = (now - g.lastSeen) / 60000u, with = (g.lastSeen - g.firstSeen) / 60000u;
    if (g.stops >= 2)       { snprintf(l2, sizeof l2, "FOLLOWING %luM", (unsigned long)with); sc2 = C_RED; }
    else if (ago == 0)      { snprintf(l2, sizeof l2, "%s", g.rssi > -60 ? "IN THE ROOM" : "NEARBY"); sc2 = g.rssi > -60 ? C_PINK : C_GRN; }
    else                      snprintf(l2, sizeof l2, "%luM AGO", (unsigned long)ago);
    snprintf(tl, sizeof tl, "%.*s", maxC, l2); txt(t, fx, py + 3 * LH + 3, tl, sc2, TS);
    if (with >= 1 && g.stops < 2 && 4 * LH + 3 < ph) { snprintf(l2, sizeof l2, "WITH US %luM", (unsigned long)with); snprintf(tl, sizeof tl, "%.*s", maxC, l2); txt(t, fx, py + 4 * LH + 3, tl, C_MUTE, TS); }
    // The cue: the whole bottom of the card, an arrow that moves.
    const int cy = y + h - (8 * TS + 7);
    bar(t, x, cy, w, 8 * TS + 7, C_YEL);
    txt(t, x + 6, cy + 4, "TAP FOR MORE", C_INK, TS);
    const int ax = x + w - 10 - 4 * TS + (int)((now / 120) % 4) * TS;
    t.fillTriangle(ax, cy + 2, ax, cy + 8 * TS + 4, ax + 4 * TS + 2, cy + 4 * TS + 3, C_INK);
}
// The empty monitor at the desk: what's coming up tonight, or, on a quiet
// night, the room itself as a radar.
void monitorRundown(TFT_eSPI& t, uint32_t now) {
    const int w = monW(), h = monH(), x = 8, y = 30, hh = 8 * TS + 8, LH = 8 * TS + 6;
    s_monX = x - 4; s_monY = y - 4; s_monW = w + 8; s_monH = h + 8;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE); bar(t, x, y, w, h, C_INK);
    bar(t, x, y, w, hh, C_PINK); txt(t, x + 4, y + 4, "COMING UP", C_INK, TS);
    const int maxC = (w - 14 - 12 * TS) / (6 * TS);
    for (uint8_t i = 0; i < s_guestN && i < 4; i++) {
        const int ry = y + hh + 5 + i * LH;
        // Each row lights in turn, as if the producer were reading them out.
        const bool on = ((now / 900) % (s_guestN < 4 ? s_guestN : 4)) == i;
        if (on) bar(t, x + 2, ry - 2, w - 4, LH - 1, C_PANEL);
        Theme::drawTypeIcon(t, s_guest[i].type, x + 6 + 4 * TS, ry + 4 * TS - 1, 4 * TS);
        char tl[22]; snprintf(tl, sizeof tl, "%.*s", maxC, s_guest[i].title);
        txt(t, x + 12 + 8 * TS, ry, tl, s_guest[i].hot ? C_RED : on ? C_WHITE : C_TEXT, TS);
    }
}
void monitorRadar(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now) {
    const int w = monW(), h = monH(), x = 8, y = 30, hh = 8 * TS + 8;
    s_monX = x - 4; s_monY = y - 4; s_monW = w + 8; s_monH = h + 8;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE); bar(t, x, y, w, h, C_INK);
    bar(t, x, y, w, hh, C_GRN); txt(t, x + 4, y + 4, "THE ROOM", C_INK, TS);
    const int cx = x + w / 2, cy = y + hh + (h - hh) / 2, r = (h - hh) / 2 - 4;
    for (int k = 1; k <= 3; k++) t.drawCircle(cx, cy, r * k / 3, rgb(14, 60, 30));
    t.drawFastHLine(cx - r, cy, 2 * r, rgb(14, 60, 30)); t.drawFastVLine(cx, cy - r, 2 * r, rgb(14, 60, 30));
    const float a = (now % 4000) / 4000.0f * 6.2831853f;
    t.drawLine(cx, cy, cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), C_GRN);
    for (uint8_t i = 0; i < eng.logCount() && i < 24; i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        const float ang = unit(d->mac[3] * 977u + d->mac[4] * 131u + d->mac[5]) * 6.2831853f;
        int dist = (-(int)d->rssi - 30) * r / 65; if (dist < 3) dist = 3; if (dist > r) dist = r;
        float da = a - ang; while (da < 0) da += 6.2831853f;
        const uint16_t c = da < 0.6f ? C_WHITE : isTracker(d->type) ? C_PINK : isCamera(d->type) ? C_RED : C_GRN;
        t.fillCircle(cx + (int)(cosf(ang) * dist), cy + (int)(sinf(ang) * dist), da < 0.6f ? 2 : 1, c);
    }
    char k[12]; snprintf(k, sizeof k, "%d HERE", s_facts.k); txtR(t, x + w - 4, y + h - 8 * TS - 3, k, C_GRN, TS);
}
// The band's box under the monitor.
void bandBox(TFT_eSPI& t, uint32_t now, bool playing, bool speaking) {
    const int w = monW(), h = H - LOW_Y - 6 - (30 + monH() + 8), x = 8, y = 30 + monH() + 8;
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
// His head sits in the middle of the right side of the set either way.
struct Head { Spk k; bool close; };
void desk(TFT_eSPI& t, int top);
Head host(TFT_eSPI& t, uint32_t now, uint32_t segT, uint8_t seed, bool talking, VP pose) {
    const uint32_t shot = segT / LINE_MS + seed;
    const bool close = unit(shot * 3 + 1) < 0.34f;
    const int hx = rightC();
    const int headTop = (int)(30 * K);
    const float sc = close ? 2.7f : 2.0f;
    const int baseY = headTop + (int)(72 * sc * K);
    s_hostX = rightL(); s_hostY = 20; s_hostW = W - rightL(); s_hostH = H - LOW_Y - 20;
    squachy(t, CAST_HOST, hx, baseY, now, sc, talking, pose);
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

// Say a line from a bank. At the desk every line is a caption on the right
// side of the set, with the speaker's name on a tab -- nothing covers a face.
// The weather man and the captain stand alone, so theirs is a bubble.
Spk bandSpk()  { return { 8 + monW() - (int)(34 * K), 30 + monH() + 8 + 3 + (int)(72 * 0.8f * K), 0.8f }; }
void caption(TFT_eSPI& t, const char* who, uint16_t wc, char* buf) {
    const int l = rightL(), cw = W - l - 4, maxC = (cw - 14) / (6 * TS);
    // The writers broke lines for the small screen; break them again by
    // words for this one, so nothing runs off the edge.
    bool fits = true; int run = 0;
    for (char* p = buf; ; p++) { if (!*p || *p == '|') { if (run > maxC) fits = false; run = 0; if (!*p) break; } else run++; }
    if (!fits) for (char* p = buf; *p; p++) if (*p == '|') *p = ' ';
    const char* ln[4]; int n = 0; ln[n++] = buf;
    if (fits) { for (char* p = buf; *p && n < 4; p++) if (*p == '|') { *p = 0; ln[n++] = p + 1; } }
    else {
        char* start = buf;
        while ((int)strlen(start) > maxC && n < 4) {
            char* cut = start + maxC; while (cut > start && *cut != ' ') cut--;
            if (cut == start) cut = start + maxC;
            *cut = 0; start = cut + 1; ln[n++] = start;
        }
    }
    const int LH = 8 * TS + 3, ch = n * LH + 8;
    const int cy = H - LOW_Y - 4 - ch;
    bar(t, l, cy, cw, ch, C_WHITE);
    bar(t, l, cy, 3, ch, wc);
    const int tabW = tw(t, who, TS) + 10, tabH = 8 * TS + 5;
    bar(t, l, cy - tabH, tabW, tabH, wc);
    txt(t, l + 5, cy - tabH + 3, who, C_INK, TS);
    for (int i = 0; i < n; i++) txt(t, l + 9, cy + 5 + i * LH, ln[i], C_INK, TS);
}
void say(TFT_eSPI& t, const Line* l, const Guest* g, Head hd, Spk band, Spk wx) {
    (void)hd; (void)band;
    if (!l) return;
    char buf[96]; fillLine(l->s, g, buf, sizeof buf);
    switch (l->who) {
        case 'H': caption(t, "SQUACHY", C_PINK, buf); break;
        case 'B': caption(t, "KILOWATT", C_CYAN, buf); break;
        case 'G': { char who[16]; snprintf(who, sizeof who, "%.12s", g ? g->title : "GUEST"); caption(t, who, g ? kindOf(g->type).c : C_YEL, buf); break; }
        case 'W': case 'S': bubble(t, buf, wx, 0); break;
    }
}

// ---- the rundown builder ----------------------------------------------------------
Kind kindOf(DetectionType ty) {
    if (isTracker(ty))                         return { "TRACKER",   C_PINK, PAL_HOT };
    if (isCamera(ty))                          return { "CAMERA",    rgb(255, 120, 60), PAL_RED };
    switch (ty) {
        case DetectionType::DRONE:             return { "DRONE",     C_CYAN, PAL_CAM };
        case DetectionType::HACKER: case DetectionType::DEAUTH:
        case DetectionType::EVILTWIN: case DetectionType::SKIMMER:
                                               return { "HACKER",    C_GRN,  PAL_GRN };
        case DetectionType::LISTENER: case DetectionType::META:
                                               return { "LISTENING", rgb(190, 120, 255), PAL_PURP };
        case DetectionType::LORAWAN: case DetectionType::MINE:
                                               return { "RADIO",     C_YEL,  PAL_GOLD };
        default:                               return { "DEVICE",    C_CYAN, PAL_CAM };
    }
}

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
    uint8_t chan[15] = { 0 }; uint8_t ble = 0;
    const uint8_t n = eng.logCount();
    for (uint8_t i = 0; i < n; i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        if (d->channel >= 1 && d->channel <= 14) chan[d->channel]++; else ble++;
    }
    uint8_t best = 6; for (uint8_t c = 1; c <= 14; c++) if (chan[c] > chan[best]) best = c;
    s_facts.k = n; s_facts.c = best; s_facts.b = ble;
}

void add(Seg k, uint16_t ms, uint8_t arg = 0) { if (s_runN < RUN_CAP) s_run[s_runN++] = { k, ms, arg }; }

void build(const DetectionEngine& eng, uint32_t now) {
    s_runN = 0; s_guestN = 0;
    // The guests: the newest few, one per type, seen in the last half hour.
    const uint8_t n = eng.logCount();
    for (uint8_t i = 0; i < n && s_guestN < GUEST_CAP; i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        if (now - d->lastSeen > 1800000u) continue;
        bool dup = false; for (uint8_t j = 0; j < s_guestN; j++) if (s_guest[j].type == d->type) dup = true;
        if (dup) continue;
        copyGuest(s_guest[s_guestN++], *d, now);
    }
    const uint8_t adA = (uint8_t)(hash32(s_loop * 7 + 1) % ADS_N);
    uint8_t adB = (uint8_t)(hash32(s_loop * 7 + 2) % ADS_N); if (adB == adA) adB = (adB + 1) % ADS_N;
    add(Seg::STATIC, 700);
    if (s_loop % 4 == 0 || s_demo) add(Seg::HIJACK, 4300);
    add(Seg::TITLE, 3200); add(Seg::DESK, 10400);
    // Breaking first, then the rest of the guests.
    for (uint8_t g = 0; g < s_guestN; g++) if (s_guest[g].hot) add(Seg::BREAKING, 11000, g);
    for (uint8_t g = 0; g < s_guestN; g++) if (!s_guest[g].hot) add(Seg::GUEST, 10400, g);
    add(Seg::BUMPER, 2000); add(Seg::AD, 7000, adA); add(Seg::BUMPER, 1800);
    // The middle: the weather and the scores trade places from loop to loop,
    // and the mail comes between when there is any.
    const bool wxFirst = (s_loop & 1) == 0;
    add(wxFirst ? Seg::WEATHER : Seg::SCORES, 7200);
#if SQUACH_MESH
    if (MeshTalk::inboxCount()) add(Seg::MAIL, 7200);
#endif
    add(wxFirst ? Seg::SCORES : Seg::WEATHER, 7200);
    add(Seg::BUMPER, 1800); add(Seg::AD, 7000, adB);
    add(Seg::MUSIC, 7200); add(Seg::SIGNOFF, 5400);
    s_idx = 0; s_segStart = now;
    // One deck moment a loop, at a cut in a talking segment: a PAUSE or a REW.
    s_deck = { 0, 0, 0, 0 };
    if (s_demo) {
        for (uint8_t i = 0; i < s_runN; i++) if (s_run[i].kind == Seg::DESK) { const bool pause = s_look < 5; s_deck = { (uint8_t)(pause ? 1 : 2), i, (uint16_t)(s_run[i].ms * 45 / 100), (uint16_t)(pause ? 850 : 900) }; break; }
    }
    for (uint8_t tries = 0; tries < 8 && !s_deck.kind; tries++) {
        const uint8_t i = (uint8_t)(hash32(s_loop * 31u + tries) % s_runN);
        const Seg k = s_run[i].kind;
        if (k == Seg::DESK || k == Seg::GUEST || k == Seg::WEATHER || k == Seg::SCORES || k == Seg::MUSIC) {
            const bool pause = (s_loop & 1) == 0;
            s_deck = { (uint8_t)(pause ? 1 : 2), i, (uint16_t)(s_run[i].ms * 45 / 100), (uint16_t)(pause ? 850 : 900) };
            break;
        }
    }
}

void advanceTo(uint8_t idx, uint32_t now) {
    s_idx = idx; s_segStart = now;
    const Seg k = s_run[s_idx].kind;
    if (k != Seg::AD) Theme::releaseBackgroundBuffers();   // a commercial's backdrop may have taken RAM
    s_story = (k == Seg::GUEST || k == Seg::BREAKING) ? (int8_t)s_run[s_idx].arg : -1;
    if (k == Seg::BREAKING || k == Seg::HIJACK) s_tearUntil = now + 500;
}

// ---- the segments ----------------------------------------------------------------------
void segStatic(TFT_eSPI& t, uint32_t now) {
    if (s_look >= 1) { vcrBlue(t, now, 'P', "PLAY"); return; }
    snow(t); bar(t, 0, H - 46, W, 8 * TS + 12, C_INK); txtC(t, W / 2, H - 40, "PLEASE STAND BY", C_WHITE, TS); }

void segHijack(TFT_eSPI& t, uint32_t now, uint32_t segT) {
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
void segTitle(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_HOT, now);
    squachy(t, CAST_HOST, W * 80 / 320, H - 2, now, 1.35f, true, VP::CHEER);
    squachy(t, CAST_BAND, W * 240 / 320, H - 2, now, 1.35f, true, VP::CHEER);
    bar(t, 0, 6, W, 68 + 16 * TS, C_INK); bar(t, 0, 6, W, 3, C_CYAN); bar(t, 0, 71 + 16 * TS, W, 3, C_CYAN);
    const uint16_t c = (segT / 1200) % 2 ? C_YEL : C_PINK;
    const char* title = "HACK THE PLANET!";
    Theme::drawBangersText(t, W / 2 - Theme::bangersTextWidth(title, Theme::BangersSize::MD) / 2, 14, title, c, Theme::BangersSize::MD);
    txtC(t, W / 2, 56, "WITH SQUACHY", C_WHITE, TS);
    char sub[48]; snprintf(sub, sizeof sub, "TONIGHT: %d GUESTS * THE WEATHER * THE SCORES", s_guestN);
    txtC(t, W / 2, 56 + 8 * TS + 6, sub, C_MUTE, TS);
    noise(t, 120, 0, H);
}
void segDesk(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_CAM, now);
    uint8_t slot = 0;
    const Line* l = s_guestN ? said(BANK(L_DESK), 1, segT, 200, slot) : said(BANK(L_QUIET), 2, segT, 200, slot);
    static Line gagLine = { 'H', nullptr };
    if (l && slot == 2) { gagLine.s = GAGS[gagToday()].setup; l = &gagLine; }
    if (l && slot == 1 && Clock::trusted() && Clock::night()) l = pickLine(BANK(L_LATE), 9, (uint8_t)s_loop);
    const bool hostTalks = l && l->who == 'H';
    Head hd = host(t, now, segT, 3, hostTalks, VP::NONE);
    if (s_guestN) monitorRundown(t, now); else monitorRadar(t, eng, now);
    bandBox(t, now, false, l && l->who == 'B');
    say(t, l, s_guestN ? &s_guest[0] : nullptr, hd, bandSpk(), { 0, 0, 1 });
    noise(t, 60, 0, H - STRIP_H);
    bug(t, now); live(t, now, "LIVE", C_RED);
    lower(t, "HOST", C_PINK, "SQUACHY * YOUR HOST");
    strip(t, eng, now);
}
void segGuest(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, bool hot) {
    const Guest& g = s_guest[s_run[s_idx].arg];
    ribs(t, 0, H - STRIP_H, hot ? PAL_RED : PAL_CAM, now);
    uint8_t slot = 0;
    const Line* l;
    if (hot) l = g.stops >= 2 ? said(BANK(L_BREAK), 4, segT, 1300, slot) : said(BANK(L_BREAK_NOW), 6, segT, 1300, slot);
    else {
        const Line* bank; uint8_t n, id;
        if (isCamera(g.type))                                             { bank = L_G_CAM;    n = sizeof(L_G_CAM) / sizeof(Line);    id = 3; }
        else if (isTracker(g.type))                                       { bank = L_G_TAG;    n = sizeof(L_G_TAG) / sizeof(Line);    id = 11; }
        else if (g.type == DetectionType::DRONE)                          { bank = L_G_DRONE;  n = sizeof(L_G_DRONE) / sizeof(Line);  id = 12; }
        else if (g.type == DetectionType::HACKER || g.type == DetectionType::DEAUTH || g.type == DetectionType::EVILTWIN || g.type == DetectionType::SKIMMER)
                                                                          { bank = L_G_HACK;   n = sizeof(L_G_HACK) / sizeof(Line);   id = 13; }
        else if (g.type == DetectionType::LISTENER || g.type == DetectionType::META)
                                                                          { bank = L_G_LISTEN; n = sizeof(L_G_LISTEN) / sizeof(Line); id = 14; }
        else                                                              { bank = L_GUEST;    n = sizeof(L_GUEST) / sizeof(Line);    id = 5; }
        l = said(bank, n, id, segT, 200, slot);
        // A regular gets a different welcome.
        const bool regular = (g.lastSeen - g.firstSeen) >= 1800000u || g.hits > 200;
        if (l && slot == 0 && regular) l = pickLine(BANK(L_REGULAR), 15, (uint8_t)s_loop);
    }
    Head hd = host(t, now, segT, hot ? 11 : 5 + s_run[s_idx].arg, l && l->who == 'H', hot ? VP::GRR : VP::NONE);
    monitor(t, g, now, hot);
    bandBox(t, now, false, l && l->who == 'B');
    say(t, l, &g, hd, bandSpk(), { 0, 0, 1 });
    if (hot && segT < 1200) { bar(t, 0, H / 2 - 18, W, 36, C_RED); txtC(t, W / 2, H / 2 - 8, "BREAKING NEWS", C_WHITE, 2); }
    noise(t, hot ? 160 : 60, 0, H - STRIP_H);
    bug(t, now); live(t, now, hot ? "BREAKING" : "LIVE", C_RED);
    char ln[40];
    if (hot) snprintf(ln, sizeof ln, "%s * %s", g.title, g.stops >= 2 ? "FOLLOWING" : "IN RANGE");
    else { char sb[24]; snprintf(ln, sizeof ln, "%s * %s", g.title, subOf(g, sb, sizeof sb)); }
    lower(t, hot ? "ALERT" : "GUEST", hot ? C_RED : C_CYAN, ln);
    strip(t, eng, now);
}
void segBumper(TFT_eSPI& t, uint32_t now, uint32_t segT, bool back) {
    ribs(t, 0, H, PAL_PURP, now);
    bar(t, 0, H / 2 - 30, W, 52 + 8 * TS, C_INK);
    const char* title = "HACK THE PLANET!";
    Theme::drawBangersText(t, W / 2 - Theme::bangersTextWidth(title, Theme::BangersSize::MD) / 2, H / 2 - 24, title, C_PINK, Theme::BangersSize::MD);
    static const char* AWAY[] = { "WE'LL BE RIGHT BACK", "DON'T TOUCH THAT DIAL. IT'S A SCREEN.", "BACK IN 6 SECONDS. COUNT THEM.", "STAY TUNED. IT'S NOT LIKE YOU'RE BUSY." };
    static const char* BACK[] = { "AND WE'RE BACK", "WE NEVER LEFT", "STILL ON. STILL WATCHING.", "AND... ACTION" };
    txtC(t, W / 2, H / 2 + 12, back ? BACK[(s_loop + s_idx) % 4] : AWAY[(s_loop + s_idx) % 4], C_WHITE, TS);
    if (back) squachy(t, CAST_BAND, W - 44, H - 2, now, 0.9f, false, VP::NONE, true);
    noise(t, 80, 0, H);
}
void segAd(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const Ad& ad = ADS[s_run[s_idx].arg % ADS_N];
    switch (ad.bg) {
        case Settings::Background::STARFIELD: Theme::drawStarfield(t, now, 0, H); break;
        case Settings::Background::TOASTERS:  Theme::drawFlyingToasters(t, now, 0, H); break;
        case Settings::Background::AQUARIUM:  Theme::drawAquarium(t, now, 0, H); break;
        case Settings::Background::TERMINAL:  Theme::drawTerminalLog(t, now, 0, H); break;
        case Settings::Background::FIREFLIES: Theme::drawFireflies(t, now, 0, H); break;
        case Settings::Background::FIRE:      Theme::drawFire(t, now, 0, H); break;
        case Settings::Background::SNOWFALL:  Theme::drawSnowfall(t, now, 0, H); break;
        case Settings::Background::SPECTRUM:  Theme::drawGibson(t, now, 0, H, eng); break;
        case Settings::Background::SYNTHWAVE: Theme::drawSynthwave(t, now, 0, H); break;
        default:                              Theme::drawDigitalRain(t, now, 0, H, true); break;
    }
    const int adFeet = H - (22 + 8 * TS) - 2;
    squachy(t, { ad.outfit, ad.top }, W * 84 / 320, adFeet, now, 1.6f, false, ad.pose, ad.pose == VP::NONE);
    bar(t, 0, 0, W, 52, C_INK); bar(t, 0, 52, W, 3, C_YEL);
    const int nw = Theme::bangersTextWidth(ad.name, Theme::BangersSize::MD);
    if (nw <= W - 12) Theme::drawBangersText(t, W / 2 - nw / 2, 12, ad.name, C_WHITE, Theme::BangersSize::MD);
    else { const int sw = Theme::bangersTextWidth(ad.name, Theme::BangersSize::SM); Theme::drawBangersText(t, W / 2 - sw / 2, 18, ad.name, C_WHITE, Theme::BangersSize::SM); }
    // The tagline on a card, wrapped by hand.
    const int cx = W * 162 / 320, cw = W - cx - 6;
    char buf[120]; snprintf(buf, sizeof buf, "%s", ad.tag);
    const char* ln[5]; int n = 0; char* p = buf; ln[n++] = p;
    const int gw = 6 * TS, LH = 8 * TS + 2;
    int lineW = 0; char* lastSp = nullptr;
    for (char* q = buf; *q; q++) {
        if (*q == ' ') lastSp = q;
        lineW += gw;
        if (lineW > cw - 10 && lastSp && n < 5) { *lastSp = 0; ln[n++] = lastSp + 1; lineW = (int)(q - lastSp) * gw; lastSp = nullptr; }
    }
    const int th = n * LH + 10, ty = H * 100 / 240;
    bar(t, cx, ty, cw, th, C_YEL); bar(t, cx + 3, ty + 3, cw - 6, th - 6, C_WHITE);
    for (int i = 0; i < n; i++) txtC(t, cx + cw / 2, ty + 6 + i * LH, ln[i], C_INK, TS);
    // The legal crawl.
    const int ch = 22 + 8 * TS, adw = tw(t, "ADVERTISEMENT", TS) + 30;
    bar(t, 0, H - ch, W, ch, C_INK);
    txt(t, 6, H - ch + 10, "ADVERTISEMENT", C_MUTE, TS);
    const int lw = tw(t, ad.legal, TS), room = W - adw;
    int x = W - (int)((segT / (14 / TS)) % (uint32_t)(lw + room));
    txtClip(t, x, H - ch + 10, ad.legal, C_MUTE, TS, adw, W - 4, false);
    noise(t, 40, 0, H);
}
void segWeather(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_CAM, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_WX), 6, segT, 200, slot);
    const int wx = W * 146 / 320 / 2;
    squachy(t, CAST_WX, wx, H - ANCHOR_FEET, now, 1.6f, l != nullptr, l ? VP::POINT : VP::NONE);
    // The chart: detections per WiFi channel.
    const int x = W * 146 / 320, y = 30, w = W - x - 6, h = H * 122 / 240;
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
    say(t, l, nullptr, { { 0, 0, 1 }, false }, bandSpk(), { wx, H - ANCHOR_FEET, 1.6f });
    noise(t, 50, 0, H - STRIP_H);
    bug(t, now); live(t, now, "LIVE", C_RED);
    lower(t, "WX", C_CYAN, "NIMBUS * SIGNAL WEATHER");
    strip(t, eng, now);
}
void segScores(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_GOLD, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_SCORES), 7, segT, 200, slot);
    const int sx = W * 146 / 320 / 2;
    squachy(t, CAST_SPORTS, sx, H - ANCHOR_FEET, now, 1.6f, l != nullptr, VP::NONE);
    uint8_t trk = 0, cam = 0, drn = 0, oth = 0;
    for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (!d) continue; if (isTracker(d->type)) trk++; else if (isCamera(d->type)) cam++; else if (d->type == DetectionType::DRONE) drn++; else oth++; }
    const int x = W * 146 / 320, y = 30, w = W - x - 6, h = H * 122 / 240;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE); bar(t, x, y, w, h, C_INK);
    bar(t, x, y, w, 8 + 6 * TS, C_YEL); txt(t, x + 4, y + 3, "THE SCORES", C_INK, TS);
    const char* k[5] = { "DEVICES SEEN", "TRACKERS", "CAMERAS", "DRONES", "EVERYTHING ELSE" };
    const int v[5] = { eng.logCount(), trk, cam, drn, oth };
    const int rh = 9 + 8 * TS, ty = y + 8 + 8 * TS;
    for (int i = 0; i < 5; i++) {
        char n[8]; snprintf(n, sizeof n, "%d", v[i]);
        txt(t, x + 6, ty + i * rh, k[i], C_TEXT, TS); txtR(t, x + w - 6, ty + i * rh, n, C_YEL, TS);
        bar(t, x + 6, ty + 10 + 8 * (TS - 1) + i * rh, w - 12, 1, C_LINE);
    }
    say(t, l, nullptr, { { 0, 0, 1 }, false }, bandSpk(), { sx, H - ANCHOR_FEET, 1.6f });
    noise(t, 50, 0, H - STRIP_H);
    bug(t, now); live(t, now, "LIVE", C_RED);
    lower(t, "SPORTS", C_GOLD, "THE CAPTAIN * THE SCORES");
    strip(t, eng, now);
}
void segMail(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_CAM, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_MAIL), 8, segT, 200, slot);
    Head hd = host(t, now, segT, 13, l && l->who == 'H', VP::NONE);
    // The letter on the monitor.
    const int w = monW(), h = monH(), x = 8, y = 30, hh = 8 * TS + 8;
    s_monX = x - 4; s_monY = y - 4; s_monW = w + 8; s_monH = h + 8;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE); bar(t, x, y, w, h, C_INK);
    bar(t, x, y, w, hh, C_CYAN); txt(t, x + 4, y + 4, "VIEWER MAIL", C_INK, TS);
#if SQUACH_MESH
    if (MeshTalk::inboxCount()) {
        const MeshTalk::Message& m = MeshTalk::inboxAt(0);
        char from[20]; snprintf(from, sizeof from, "FROM %s", m.from);
        txt(t, x + 6, y + hh + 6, from, C_YEL, TS);
        const char* body = m.text ? m.body : (m.canned < MeshMsg::CANNED_N ? MeshMsg::CANNED[m.canned] : "...");
        const int LH = 8 * TS + 2, mc = (w - 12) / (6 * TS) - 2;
        char b[40]; snprintf(b, sizeof b, "\"%.*s\"", mc, body); txt(t, x + 6, y + hh + 6 + LH + 4, b, C_WHITE, TS);
        if ((int)strlen(body) > mc) { snprintf(b, sizeof b, "%.*s", mc, body + mc); txt(t, x + 6, y + hh + 6 + 2 * LH + 4, b, C_WHITE, TS); }
    }
#endif
    bandBox(t, now, false, l && l->who == 'B');
    say(t, l, nullptr, hd, bandSpk(), { 0, 0, 1 });
    noise(t, 50, 0, H - STRIP_H);
    bug(t, now); live(t, now, "LIVE", C_RED);
    lower(t, "MAIL", C_CYAN, "VIEWER MAIL * THE SQUAD");
    strip(t, eng, now);
}
void segMusic(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_HOT, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_MUSIC), 9, segT, 200, slot);
    // The band, big, playing; the host small at the side.
    const int bx = W * 96 / 320;
    squachy(t, CAST_BAND, bx, H - ANCHOR_FEET, now, 1.5f, l && l->who == 'B', VP::DANCE);
    squachy(t, CAST_HOST, W - (int)(40 * K), H - ANCHOR_FEET, now, 1.0f, l && l->who == 'H', VP::NONE);
    for (int i = 0; i < 9; i++) { const int v = 6 + (int)(unit(now / 80 + i * 7) * 36); bar(t, W * 200 / 320 + i * 7, H - ANCHOR_FEET - 6 - v, 5, v, i % 3 == 0 ? C_PINK : i % 3 == 1 ? C_CYAN : C_GRN); }
    // The band's and the host's words in bubbles here: nobody is at the desk.
    if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bubble(t, b, l->who == 'B' ? Spk{ bx, H - ANCHOR_FEET, 1.5f } : Spk{ W - (int)(40 * K), H - ANCHOR_FEET, 1.0f }, 0); }
    noise(t, 60, 0, H - STRIP_H);
    bug(t, now); live(t, now, "LIVE", C_RED);
    char song[48]; snprintf(song, sizeof song, "KILOWATT * \"%s\"", SONGS[(s_loop * 7 + 3) % SONGS_N]);
    lower(t, "MUSIC", C_PINK, song);
    strip(t, eng, now);
}
void segSignoff(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_HOT, now);
    squachy(t, CAST_HOST, W * 80 / 320, H - 2, now, 1.35f, true, VP::CHEER);
    squachy(t, CAST_BAND, W * 240 / 320, H - 2, now, 1.35f, true, VP::CHEER);
    bar(t, 0, 6, W, 62 + 8 * TS, C_INK); bar(t, 0, 6, W, 3, C_CYAN); bar(t, 0, 65 + 8 * TS, W, 3, C_CYAN);
    const char* title = "HACK THE PLANET!";
    Theme::drawBangersText(t, W / 2 - Theme::bangersTextWidth(title, Theme::BangersSize::MD) / 2, 12, title, (segT / 1200) % 2 ? C_YEL : C_PINK, Theme::BangersSize::MD);
    txtC(t, W / 2, 54, "SAME TIME. SAME CHANNEL. 1337.", C_WHITE, TS);
    uint8_t slot = 0; const Line* l = said(BANK(L_SIGNOFF), 10, segT, 200, slot);
    static Line gagLine = { 'H', nullptr };
    if (l && slot == 0) { gagLine.s = GAGS[gagToday()].payoff; l = &gagLine; }
    if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bar(t, 0, H - 22 - 8 * TS, W, 18 + 8 * TS, C_INK); for (char* p = b; *p; p++) if (*p == '|') *p = ' '; txtC(t, W / 2, H - 13 - 8 * TS, b, l->who == 'B' ? C_CYAN : C_YEL, TS); }
    noise(t, 80 + (segT > 2600 ? 200 : 0), 0, H);
    if (s_look >= 1 && segT + 700 >= s_run[s_idx].ms) vcrBlue(t, now, 'S', "STOP");
}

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
}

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
            // Splice it in after the current segment.
            if (s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1]; s_run[s_idx + 1] = { Seg::BREAKING, 11000, g }; s_runN++; }
            advanceTo(s_idx + 1, now);
        }
        if (now - s_segStart >= s_run[s_idx].ms) {
            if (s_idx + 1 >= s_runN) { s_loop++; build(eng, now); advanceTo(0, now); }
            else advanceTo(s_idx + 1, now);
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
    s_defer = s_look >= 1 && s_fb != nullptr;
    switch (it.kind) {
        case Seg::STATIC:   segStatic(t, vnow); break;
        case Seg::HIJACK:   segHijack(t, vnow, segT); break;
        case Seg::TITLE:    segTitle(t, vnow, segT); break;
        case Seg::DESK:     segDesk(t, eng, vnow, segT); break;
        case Seg::GUEST:    segGuest(t, eng, vnow, segT, false); break;
        case Seg::BREAKING: segGuest(t, eng, vnow, segT, true); break;
        case Seg::BUMPER:   segBumper(t, vnow, segT, s_idx > 0 && s_run[s_idx - 1].kind == Seg::AD); break;
        case Seg::AD:       segAd(t, eng, vnow, segT); break;
        case Seg::WEATHER:  segWeather(t, eng, vnow, segT); break;
        case Seg::MAIL:     segMail(t, eng, vnow, segT); break;
        case Seg::SCORES:   segScores(t, eng, vnow, segT); break;
        case Seg::MUSIC:    segMusic(t, eng, vnow, segT); break;
        case Seg::SIGNOFF:  segSignoff(t, vnow, segT); break;
    }
    const int dy = tape(t, now, segT0, decking);
    s_defer = false;
    flushText(t, dy, H);
    // The deck's words go on last: a VCR printed them over everything.
    if (s_look >= 4 && decking) { if (s_deck.kind == 1) osdLine(t, 'I', "PAUSE"); else osdLine(t, 'R', "REW"); }
    if (s_look >= 4 && s_idx == 1 && segT0 < 1800 && ((segT0 / 400) & 1) == 0) osdLine(t, 'P', "PLAY");
    // Remember what was said, so the next loop says something else.
    if (advance && (now / LINE_MS) != (s_lastNow / LINE_MS)) {
        // Cheap: the bank ids map to slots in s_lastPick through pickLine's hash; recompute the pick for slot 0.
        for (uint8_t b = 0; b < 12; b++) s_lastPick[b] = (uint8_t)(hash32(s_loop * 977u + b * 131u) % 8);
    }
    s_lastNow = now;
}

void uiSignalBreaking(const Detection& d, uint32_t now) {
    copyGuest(s_break, d, now);
    s_break.hot = true;
    s_breakPending = true;
}

bool uiSignalHitMonitor(int x, int y) {
    return s_story >= 0 && x >= s_monX && x < s_monX + s_monW && y >= s_monY && y < s_monY + s_monH;
}
bool uiSignalHitMode(int x, int y, int, int) {
    return x >= s_modeX && x < s_modeX + s_modeW && y >= s_modeY && y < s_modeY + s_modeH;
}
void uiSignalSkip(uint32_t now) {
    if (s_idx + 1 < s_runN) advanceTo(s_idx + 1, now);
    else s_fresh = true;
}
void uiSignalSetBuffer(uint8_t* fb, int w, int h) { s_fb = fb; s_fbW = w; s_fbH = h; }
void uiSignalSetLook(uint8_t pass) { s_look = pass > 5 ? 5 : pass; }
void uiSignalSetBufferHooks(void (*pull)(), void (*push)()) { s_pull = pull; s_push = push; }
void uiSignalSetDemo(bool on) { s_demo = on; }
const uint8_t* uiSignalStoryMac() { return s_story >= 0 ? s_guest[s_story].mac : nullptr; }
#endif // !SQW_STEPPING_STONE
