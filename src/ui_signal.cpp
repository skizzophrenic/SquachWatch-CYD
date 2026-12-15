// SquachWatch-CYD -- SIGNAL MODE. See ui_signal.h.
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
// Who plays each kind of guest on the monitor.
Costume guestCostume(DetectionType ty) {
    switch (ty) {
        case DetectionType::AIRTAG: case DetectionType::SAMSUNG_TAG:
        case DetectionType::GOOGLE_TAG: case DetectionType::TILE:   return { O_VOID, -1 };
        case DetectionType::AXON:                                   return { O_SHADOW, O_CAPTAIN };
        case DetectionType::CAMERA: case DetectionType::RING:
        case DetectionType::FLOCK: case DetectionType::ALPR:
        case DetectionType::RAVEN:                                  return { O_SHADOW, -1 };
        case DetectionType::DRONE:                                  return { O_SPACE, O_REDWINGS };
        case DetectionType::HACKER:                                 return { O_ONE, -1 };
        case DetectionType::LISTENER:                               return { O_MOTH, O_ONE };
        case DetectionType::META:                                   return { -1, O_ONE };
        case DetectionType::DEAUTH: case DetectionType::EVILTWIN:   return { O_SHAMBLER, O_TINFOIL };
        case DetectionType::SKIMMER:                                return { O_STRIPES, -1 };
        case DetectionType::LORAWAN:                                return { O_SPACE, -1 };
        case DetectionType::MINE:                                   return { O_UNICORN, -1 };
        default:                                                    return { O_TINFOIL, -1 };
    }
}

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
    { 'H', "%M MINUTES WITH US.|THAT'S A REGULAR." },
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
    { 'H', "%M MINUTES OF|FOOTAGE. ALL OF|IT ME. TALKING." },
    { 'H', "THERE'S NO LIGHT|ON IT. THAT'S|THE POINT." },
};
const Line L_G_TAG[] = {
    { 'H', "A TAG.|IT'S NOT YOURS.|IS IT YOURS?" },
    { 'H', "%P PLACES.|SAME TAG.|THAT'S A PATTERN." },
    { 'B', "CHECK YOUR BAG.|CHECK YOUR CAR.|CHECK YOUR HAT." },
    { 'G', "[ BEEP ]" },
    { 'H', "IT KNOWS WHERE|YOU ARE. SO DO I.|I'M NICER." },
    { 'H', "TAP THE MONITOR.|FIND OUT WHOSE." },
    { 'B', "IT'S TINY.|THAT'S HOW|THEY GET YOU." },
    { 'H', "%M MINUTES.|THAT'S NOT A TAG.|THAT'S A PET." },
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
    { 'H', "BACK AGAIN.|%M MINUTES.|GET A HOBBY." },
    { 'H', "%N. STILL HERE.|WE SHOULD CHARGE|RENT." },
    { 'B', "OH. IT'S YOU.|AGAIN." },
    { 'H', "A REGULAR.|%M MINUTES.|THAT'S A SHIFT." },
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
    { 'H', "BREAKING: %N.|%M MINUTES.|IT'S NOT A FAN." },
    { 'B', "CUT THE MUSIC.|I'VE SEEN THIS|CAT BEFORE." },
    { 'H', "STILL HERE.|%P PLACES.|NOT A COINCIDENCE." },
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
            case 'M': { uint32_t m = g ? (g->lastSeen - g->firstSeen) / 60000u : 0; snprintf(tmp, sizeof tmp, "%lu", (unsigned long)(m ? m : 1)); break; }
            case 'P': snprintf(tmp, sizeof tmp, "%d", g ? (g->stops ? g->stops : 1) : 1); break;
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
void sizeUp() { K = H / 240.0f; TS = H >= 320 ? 2 : 1; STRIP_H = 18 + 8 * TS; LOW_Y = STRIP_H + 14 + 8 * TS + 6; ANCHOR_FEET = LOW_Y + 4; }

inline void txt(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, uint8_t size = 1) {
    t.setTextFont(1); t.setTextSize(size); t.setTextColor(c); t.setCursor(x, y); t.print(s);
}
inline int tw(TFT_eSPI& t, const char* s, uint8_t size = 1) { t.setTextFont(1); t.setTextSize(size); return t.textWidth(s); }
inline void txtC(TFT_eSPI& t, int cx, int y, const char* s, uint16_t c, uint8_t size = 1) { txt(t, cx - tw(t, s, size) / 2, y, s, c, size); }
inline void txtR(TFT_eSPI& t, int rx, int y, const char* s, uint16_t c, uint8_t size = 1) { txt(t, rx - tw(t, s, size), y, s, c, size); }

// The ribbed panels: diagonal bars drifting down-right.
void ribs(TFT_eSPI& t, int y0, int y1, const Pal& p, uint32_t now) {
    const int period = 28, half = 14;
    const int shift = (int)((now / 24) % period);
    for (int y = y0; y < y1; y++) {
        t.drawFastHLine(0, y, W, p.a);
        int x = -((y * 3 / 4 + shift) % period);
        for (; x < W; x += period) t.drawFastHLine(x < 0 ? 0 : x, y, x < 0 ? half + x : half, p.b);
    }
}
// Light static over the picture: a few hundred specks.
void noise(TFT_eSPI& t, int n, int y0, int y1) {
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
void bar(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c) { t.fillRect(x, y, w, h, c); }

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
    // Clip by hand: TFT_eSprite has no clip rect, so draw the glyphs that fit.
    const char* p = reel;
    for (; *p; p++) {
        if (x >= room) break;
        if (x > -cw - 2) {
            if (*p == '#') { const int m = y + h / 2, d = 5 * TS; t.fillTriangle(x + cw / 2, m - d, x + cw, m, x + cw / 2, m + d, C_YEL); t.fillTriangle(x + cw / 2, m - d, x, m, x + cw / 2, m + d, C_YEL); }
            else { char c[2] = { *p, 0 }; txt(t, x, ty, c, (*p >= '0' && *p <= '9') ? C_YEL : C_WHITE, TS); }
        }
        x += cw;
    }
    // MODE: the way out.
    s_modeX = W - modeW; s_modeY = y; s_modeW = modeW; s_modeH = h;
    bar(t, s_modeX, y + 2, modeW, h - 2, C_PANEL);
    bar(t, s_modeX, y + 2, 2, h - 2, C_YEL);
    txtC(t, s_modeX + modeW / 2, ty, "MODE", C_CYAN, TS);
}
// The desk: in front of the anchor's legs, its top just under his arms.
void desk(TFT_eSPI& t) {
    const int y = H - ANCHOR_FEET - 44;
    t.fillTriangle(W * 15 / 32, y, W, y - 6, W, H - LOW_Y, C_PANEL);
    t.fillTriangle(W * 15 / 32, y, W, H - LOW_Y, W * 15 / 32, H - LOW_Y, C_PANEL);
    t.drawLine(W * 15 / 32, y, W, y - 6, C_CYAN);
    t.drawLine(W * 15 / 32, y + 1, W, y - 5, C_CYAN);
    txtR(t, W - 6, y + 16, "HTP", C_PINK, TS);   // the logo on the desk front, clear of the band's bubble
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
    Squachy::drawWaving(t, cx, baseY, now, scale * K, nullptr, talking, 0, wave, 34, false, false, false, pose);
    Squachy::setOutfitTop(-1);
    Squachy::setOutfitPreview(-1);
}

// The monitor: the guest, picture in picture.
int monW() { return TS > 1 ? W * 150 / 320 : W * 124 / 320; }
void monitor(TFT_eSPI& t, const Guest& g, uint32_t now, bool hot) {
    const int w = monW(), h = H * 104 / 240, x = 8, y = 30, hh = 8 * TS + 8, fx = x + (int)(50 * K), LH = 8 * TS + 3;
    s_monX = x - 4; s_monY = y - 4; s_monW = w + 8; s_monH = h + 8;
    bar(t, x - 4, y - 4, w + 8, h + 8, hot && ((now / 250) & 1) ? C_RED : C_LINE);
    bar(t, x, y, w, h, C_INK);
    const bool rec = (g.type == DetectionType::AXON || g.type == DetectionType::CAMERA || g.type == DetectionType::RING || g.type == DetectionType::FLOCK) && ((now / 900) & 1);
    const uint16_t hc = (hot || rec) ? C_RED : C_CYAN;
    bar(t, x, y, w, hh, hc);
    txt(t, x + 4, y + 4, hot ? "BREAKING" : rec ? "* RECORDING" : "TONIGHT'S GUEST", (hot || rec) ? C_WHITE : C_INK, TS);
    // The guest, played by Squachy in costume, on the left; the facts beside him.
    squachy(t, guestCostume(g.type), x + (int)(24 * K), y + (int)(72 * K), now, 0.68f, hot && ((now / 700) & 1), hot ? VP::STARTLED : VP::LOOK_AROUND);
    Theme::drawTypeIcon(t, g.type, x + w - 10, y + hh / 2, 5);
    // The facts, cut to the room beside him.
    const int maxC = (w - (fx - x) - 4) / (6 * TS);
    char tl[22]; snprintf(tl, sizeof tl, "%.*s", maxC, g.title);
    txt(t, fx, y + hh + 4, tl, C_WHITE, TS);
    snprintf(tl, sizeof tl, "%.*s", maxC, detectionTypeName(g.type));
    txt(t, fx, y + hh + 4 + LH, tl, C_YEL, TS);
    char db[12]; snprintf(db, sizeof db, "%d dBm", g.rssi);
    txt(t, fx, y + hh + 4 + 2 * LH, db, C_MUTE, TS);
    // The meter.
    const int mw = w - (fx - x) - 6, my = y + hh + 4 + 3 * LH + 1;
    bar(t, fx, my, mw, 5, C_LINE);
    int fill = (g.rssi + 100) * mw / 70; if (fill < 2) fill = 2; if (fill > mw) fill = mw;
    bar(t, fx, my, fill, 5, g.rssi > -55 ? C_RED : g.rssi > -75 ? C_YEL : C_GRN);
    char l2[24];
    const uint32_t ago = (now - g.lastSeen) / 60000u;
    if (g.stops >= 2) snprintf(l2, sizeof l2, "FOLLOWING %lu MIN", (unsigned long)((g.lastSeen - g.firstSeen) / 60000u));
    else if (ago == 0) snprintf(l2, sizeof l2, "SEEN JUST NOW");
    else snprintf(l2, sizeof l2, "SEEN %lu MIN AGO", (unsigned long)ago);
    txt(t, x + 6, y + (int)(74 * K), l2, C_TEXT, TS);
    // The cue.
    const bool on = (now / 600) & 1;
    const char* cue = "> TAP FOR MORE";
    const int cw = tw(t, cue, TS) + 8, chh = 8 * TS + 7;
    bar(t, x + w - cw - 3, y + h - chh - 2, cw, chh, on ? C_YEL : C_GOLD);
    txt(t, x + w - cw + 1, y + h - chh + 2, cue, C_INK, TS);
}
// The band's box under the monitor.
void bandBox(TFT_eSPI& t, uint32_t now, bool playing, bool speaking) {
    const int w = monW(), h = (int)(46 * K), x = 8, y = H * 138 / 240;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE);
    bar(t, x, y, w, h, C_INK);
    if (playing) for (int i = 0; i < 8; i++) { const int v = 4 + (int)(unit(now / 90 + i * 7) * 24); bar(t, x + 4 + i * 11, y + h - 4 - v, 8, v, i % 3 == 0 ? C_PINK : i % 3 == 1 ? C_CYAN : C_GRN); }
    squachy(t, CAST_BAND, x + w - 30, y + h - 1, now, 0.42f, speaking || playing, playing ? VP::DANCE : VP::NONE);
    bar(t, x, y + h - 8 * TS - 6, 6 * TS * 8 + 8, 8 * TS + 6, C_INK);
    txt(t, x + 3, y + h - 8 * TS - 3, "KILOWATT", C_CYAN, TS);
}
// The host: wide at the desk, or punched in. Returns where his head is.
struct Head { Spk k; bool close; };
Head host(TFT_eSPI& t, uint32_t now, uint32_t segT, uint8_t seed, bool talking, VP pose) {
    const uint32_t shot = segT / 900 + seed;
    const bool close = unit(shot) < 0.42f;
    const int hx = W - 84 * W / 320;
    if (close) {
        const float z = 3.2f + unit(shot + 3) * 0.6f;
        const int dx = (int)((unit(shot + 7) - 0.5f) * 20);
        // Punched in: his face in the middle of the picture, feet off the bottom.
        const int baseY = (int)(100 + 55 * z) + (int)(unit(shot + 9) * 20) - 10;
        s_hostX = hx - 70; s_hostY = 20; s_hostW = 140; s_hostH = H - 80;
        squachy(t, CAST_HOST, hx + dx, baseY, now, z, talking, pose);
        return { { hx + dx, baseY, z }, true };
    }
    squachy(t, CAST_HOST, hx, H - ANCHOR_FEET, now, 1.5f, talking, pose);
    desk(t);
    s_hostX = hx - 56; s_hostY = H - ANCHOR_FEET - 130; s_hostW = 112; s_hostH = 130;
    return { { hx, H - ANCHOR_FEET, 1.5f }, false };
}

// Which bank line plays `slot` seconds into a segment: a line every 2.2 s,
// shown for 1.9 s of it.
const Line* said(const Line* bank, uint8_t n, uint8_t bankId, uint32_t segT, uint32_t startMs, uint8_t& slot) {
    if (segT < startMs) return nullptr;
    const uint32_t k = (segT - startMs) / 2200;
    if ((segT - startMs) % 2200 > 1900) return nullptr;
    slot = (uint8_t)k;
    return pickLine(bank, n, bankId, (uint8_t)k);
}
#define BANK(b) b, (uint8_t)(sizeof(b) / sizeof(b[0]))

// Say a line from a bank: draws the bubble on whoever speaks.
Spk bandSpk()  { return { 8 + monW() - 30, H * 138 / 240 + (int)(46 * K) - 1, 0.42f }; }
Spk guestSpk() { return { 8 + (int)(24 * K), 30 + (int)(72 * K), 0.68f }; }
void say(TFT_eSPI& t, const Line* l, const Guest* g, Head hd, Spk band, Spk wx) {
    if (!l) return;
    char buf[96]; fillLine(l->s, g, buf, sizeof buf);
    const int avoid = monW() + 12;
    switch (l->who) {
        case 'H':
            if (hd.close) {
                // Punched in: a caption band beside the monitor, under his chin.
                const char* ln[3]; int n = 0; ln[n++] = buf;
                for (char* p = buf; *p && n < 3; p++) if (*p == '|') { *p = 0; ln[n++] = p + 1; }
                const int LH = 8 * TS + 2, ch = n * LH + 6;
                const int cy = H - LOW_Y - 2 - ch;
                bar(t, avoid, cy, W - avoid - 4, ch, C_WHITE);
                bar(t, avoid, cy, 3, ch, C_PINK);
                for (int i = 0; i < n; i++) txt(t, avoid + 8, cy + 3 + i * LH, ln[i], C_INK, TS);
            } else bubble(t, buf, hd.k, avoid);
            break;
        case 'B': bubble(t, buf, band, avoid); break;
        case 'G': bubble(t, buf, guestSpk(), avoid); break;
        case 'W': case 'S': bubble(t, buf, wx, 0); break;
    }
}

// ---- the rundown builder ----------------------------------------------------------
bool isTracker(DetectionType t) { return t == DetectionType::AIRTAG || t == DetectionType::SAMSUNG_TAG || t == DetectionType::GOOGLE_TAG || t == DetectionType::TILE; }
bool isCamera(DetectionType t)  { return t == DetectionType::AXON || t == DetectionType::CAMERA || t == DetectionType::RING || t == DetectionType::FLOCK || t == DetectionType::ALPR || t == DetectionType::RAVEN; }

void copyGuest(Guest& g, const Detection& d, uint32_t now) {
    memcpy(g.mac, d.mac, 6);
    g.type = d.type; g.rssi = d.rssi; g.firstSeen = d.firstSeen; g.lastSeen = d.lastSeen; g.stops = d.stops; g.hits = d.hits;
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
    add(Seg::STATIC, 500);
    if (s_loop % 4 == 0) add(Seg::HIJACK, 2300);
    add(Seg::TITLE, 2400); add(Seg::DESK, 7000);
    // Breaking first, then the rest of the guests.
    for (uint8_t g = 0; g < s_guestN; g++) if (s_guest[g].hot) add(Seg::BREAKING, 8800, g);
    for (uint8_t g = 0; g < s_guestN; g++) if (!s_guest[g].hot) add(Seg::GUEST, 8800, g);
    add(Seg::BUMPER, 1500); add(Seg::AD, 6000, adA); add(Seg::BUMPER, 1400);
    // The middle: the weather and the scores trade places from loop to loop,
    // and the mail comes between when there is any.
    const bool wxFirst = (s_loop & 1) == 0;
    add(wxFirst ? Seg::WEATHER : Seg::SCORES, wxFirst ? 7000 : 5600);
#if SQUACH_MESH
    if (MeshTalk::inboxCount()) add(Seg::MAIL, 6400);
#endif
    add(wxFirst ? Seg::SCORES : Seg::WEATHER, wxFirst ? 5600 : 7000);
    add(Seg::BUMPER, 1400); add(Seg::AD, 6000, adB);
    add(Seg::MUSIC, 6600); add(Seg::SIGNOFF, 4600);
    s_idx = 0; s_segStart = now;
}

void advanceTo(uint8_t idx, uint32_t now) {
    s_idx = idx; s_segStart = now;
    const Seg k = s_run[s_idx].kind;
    if (k != Seg::AD) Theme::releaseBackgroundBuffers();   // a commercial's backdrop may have taken RAM
    s_story = (k == Seg::GUEST || k == Seg::BREAKING) ? (int8_t)s_run[s_idx].arg : -1;
    if (k == Seg::BREAKING || k == Seg::HIJACK) s_tearUntil = now + 500;
}

// ---- the segments ----------------------------------------------------------------------
void segStatic(TFT_eSPI& t) { snow(t); bar(t, 0, H - 46, W, 8 * TS + 12, C_INK); txtC(t, W / 2, H - 40, "PLEASE STAND BY", C_WHITE, TS); }

void segHijack(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    snow(t);
    bar(t, 0, H / 2 - 44, W, 24 + 16 * TS, C_RED);
    txtC(t, W / 2, H / 2 - 36, "WE INTERRUPT THIS PROGRAM", C_WHITE, TS);
    txtC(t, W / 2, H / 2 - 36 + 8 * TS + 4, "FOR SOMETHING BETTER.", C_WHITE, TS);
    if (segT > 900) {
        squachy(t, CAST_BAND, W - 66, H + 16, now, 1.5f, segT > 1300, VP::POINT);
        uint8_t slot; const Line* l = said(BANK(L_HIJACK), 0, segT, 1300, slot);
        if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bubble(t, b, { W - 66, H + 16, 1.5f }, 0); }
    }
    if (segT < 400) tear(t);
}
void segTitle(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_HOT, now);
    squachy(t, CAST_HOST, W * 80 / 320, H - 2, now, 1.15f, true, VP::CHEER);
    squachy(t, CAST_BAND, W * 240 / 320, H - 2, now, 1.15f, true, VP::CHEER);
    bar(t, 0, 6, W, 68 + 16 * TS, C_INK); bar(t, 0, 6, W, 3, C_CYAN); bar(t, 0, 71 + 16 * TS, W, 3, C_CYAN);
    const uint16_t c = (segT % 300) < 150 ? C_PINK : C_YEL;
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
    bar(t, s_monX = 4, s_monY = 26, s_monW = monW() + 8, s_monH = H * 104 / 240 + 8, C_LINE);
    bar(t, 8, 30, monW(), H * 104 / 240, C_INK);
    txtC(t, 8 + monW() / 2, 30 + H * 52 / 240 - 4 * TS, "NO GUEST", C_MUTE, TS);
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
    if (hot) l = g.stops >= 2 ? said(BANK(L_BREAK), 4, segT, 900, slot) : said(BANK(L_BREAK_NOW), 6, segT, 900, slot);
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
    if (hot && segT < 900) { bar(t, 0, H / 2 - 16, W, 32, C_RED); txtC(t, W / 2, H / 2 - 4, "BREAKING", C_WHITE, 2); }
    noise(t, hot ? 160 : 60, 0, H - STRIP_H);
    bug(t, now); live(t, now, hot ? "BREAKING" : "LIVE", C_RED);
    char ln[40];
    if (hot) snprintf(ln, sizeof ln, "%s * %s", g.title, g.stops >= 2 ? "FOLLOWING" : "IN RANGE");
    else snprintf(ln, sizeof ln, "%s * %s", g.title, detectionTypeName(g.type));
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
    squachy(t, { ad.outfit, ad.top }, W * 84 / 320, H - 4, now, 1.7f, false, ad.pose, ad.pose == VP::NONE);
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
    for (const char* q = ad.legal; *q; q++, x += gw) if (x >= adw && x < W - gw) { char c[2] = { *q, 0 }; txt(t, x, H - ch + 10, c, C_MUTE, TS); }
    noise(t, 40, 0, H);
}
void segWeather(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_CAM, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_WX), 6, segT, 200, slot);
    const int wx = W * 70 / 320;
    squachy(t, CAST_WX, wx, H - ANCHOR_FEET, now, 1.5f, l != nullptr, l ? VP::POINT : VP::NONE);
    // The chart: detections per WiFi channel.
    const int x = W * 146 / 320, y = 30, w = W - x - 6, h = H * 122 / 240;
    bar(t, x - 4, y - 4, w + 8, h + 8, C_LINE); bar(t, x, y, w, h, C_INK);
    bar(t, x, y, w, 8 + 6 * TS, C_CYAN); txt(t, x + 4, y + 3, "SIGNAL WEATHER", C_INK, TS);
    txt(t, x + 4, y + 12 + 6 * TS, "WIFI BY CHANNEL", C_MUTE);
    uint8_t chan[15] = { 0 }; uint8_t mx = 1;
    for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && d->channel >= 1 && d->channel <= 14) { chan[d->channel]++; if (chan[d->channel] > mx) mx = chan[d->channel]; } }
    const int bw = (w - 12) / 14, base = y + h - 24, bh = h - 60;
    for (int c = 1; c <= 14; c++) {
        const int v = chan[c] * bh / mx;
        bar(t, x + 6 + (c - 1) * bw, base - v, bw - 2, v, c == s_facts.c ? C_PINK : (c == 1 || c == 6 || c == 11) ? C_CYAN : C_GRN);
        if (c == 1 || c == 6 || c == 11 || c == 14) { char d[3]; snprintf(d, sizeof d, "%d", c); txt(t, x + 6 + (c - 1) * bw, base + 3, d, C_MUTE); }
    }
    char bt[28]; snprintf(bt, sizeof bt, "BLUETOOTH: %s (%d)", s_facts.b > 24 ? "HEAVY" : s_facts.b > 8 ? "STEADY" : "LIGHT", s_facts.b);
    txtR(t, x + w - 4, y + h - 3 - 8 * TS, bt, C_PINK, TS);
    say(t, l, nullptr, { { 0, 0, 1 }, false }, bandSpk(), { wx, H - ANCHOR_FEET, 1.5f });
    noise(t, 50, 0, H - STRIP_H);
    bug(t, now); live(t, now, "LIVE", C_RED);
    lower(t, "WX", C_CYAN, "NIMBUS * SIGNAL WEATHER");
    strip(t, eng, now);
}
void segScores(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_GOLD, now);
    uint8_t slot = 0; const Line* l = said(BANK(L_SCORES), 7, segT, 200, slot);
    const int sx = W * 70 / 320;
    squachy(t, CAST_SPORTS, sx, H - ANCHOR_FEET, now, 1.5f, l != nullptr, VP::NONE);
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
    say(t, l, nullptr, { { 0, 0, 1 }, false }, bandSpk(), { sx, H - ANCHOR_FEET, 1.5f });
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
    const int w = monW(), h = H * 104 / 240, x = 8, y = 30, hh = 8 * TS + 8;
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
    const int bx = W * 110 / 320;
    squachy(t, CAST_BAND, bx, H - ANCHOR_FEET, now, 1.5f, l && l->who == 'B', VP::DANCE);
    squachy(t, CAST_HOST, W - 46, H - ANCHOR_FEET, now, 0.9f, l && l->who == 'H', VP::NONE);
    for (int i = 0; i < 9; i++) { const int v = 6 + (int)(unit(now / 80 + i * 7) * 36); bar(t, W * 200 / 320 + i * 7, H - ANCHOR_FEET - 6 - v, 5, v, i % 3 == 0 ? C_PINK : i % 3 == 1 ? C_CYAN : C_GRN); }
    say(t, l, nullptr, { { W - 46, H - ANCHOR_FEET, 0.9f }, false }, { bx, H - ANCHOR_FEET, 1.5f }, { 0, 0, 1 });
    noise(t, 60, 0, H - STRIP_H);
    bug(t, now); live(t, now, "LIVE", C_RED);
    char song[48]; snprintf(song, sizeof song, "KILOWATT * \"%s\"", SONGS[(s_loop * 7 + 3) % SONGS_N]);
    lower(t, "MUSIC", C_PINK, song);
    strip(t, eng, now);
}
void segSignoff(TFT_eSPI& t, uint32_t now, uint32_t segT) {
    ribs(t, 0, H, PAL_HOT, now);
    squachy(t, CAST_HOST, W * 80 / 320, H - 2, now, 1.15f, true, VP::CHEER);
    squachy(t, CAST_BAND, W * 240 / 320, H - 2, now, 1.15f, true, VP::CHEER);
    bar(t, 0, 6, W, 62 + 8 * TS, C_INK); bar(t, 0, 6, W, 3, C_CYAN); bar(t, 0, 65 + 8 * TS, W, 3, C_CYAN);
    const char* title = "HACK THE PLANET!";
    Theme::drawBangersText(t, W / 2 - Theme::bangersTextWidth(title, Theme::BangersSize::MD) / 2, 12, title, (segT % 300) < 150 ? C_PINK : C_YEL, Theme::BangersSize::MD);
    txtC(t, W / 2, 54, "SAME TIME. SAME CHANNEL. 1337.", C_WHITE, TS);
    uint8_t slot = 0; const Line* l = said(BANK(L_SIGNOFF), 10, segT, 200, slot);
    static Line gagLine = { 'H', nullptr };
    if (l && slot == 0) { gagLine.s = GAGS[gagToday()].payoff; l = &gagLine; }
    if (l) { char b[96]; fillLine(l->s, nullptr, b, sizeof b); bar(t, 0, H - 22 - 8 * TS, W, 18 + 8 * TS, C_INK); for (char* p = b; *p; p++) if (*p == '|') *p = ' '; txtC(t, W / 2, H - 13 - 8 * TS, b, l->who == 'B' ? C_CYAN : C_YEL, TS); }
    noise(t, 80 + (segT > 2600 ? 200 : 0), 0, H);
}

} // namespace

// ---- entry points -------------------------------------------------------------------------
void uiSignalInit(TFT_eSPI& t) {
    W = t.width(); H = t.height(); sizeUp();
    t.fillRect(0, 0, W, H, Theme::BG);
    s_fresh = true; s_story = -1; s_breakPending = false;
    s_loop = Clock::trusted() ? (Clock::nowEpoch() / 97) % 4096 : (millis() / 977) % 4096;   // a different show after every restart
    memset(s_lastPick, 0xFF, sizeof s_lastPick);
}

void uiSignalTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    W = t.width(); H = t.height(); sizeUp();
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
            if (s_runN < RUN_CAP) { for (uint8_t i = s_runN; i > s_idx + 1; i--) s_run[i] = s_run[i - 1]; s_run[s_idx + 1] = { Seg::BREAKING, 8800, g }; s_runN++; }
            advanceTo(s_idx + 1, now);
        }
        if (now - s_segStart >= s_run[s_idx].ms) {
            if (s_idx + 1 >= s_runN) { s_loop++; build(eng, now); advanceTo(0, now); }
            else advanceTo(s_idx + 1, now);
        }
    }
    const uint32_t segT = now - s_segStart;
    const Item& it = s_run[s_idx];
    switch (it.kind) {
        case Seg::STATIC:   segStatic(t); break;
        case Seg::HIJACK:   segHijack(t, now, segT); break;
        case Seg::TITLE:    segTitle(t, now, segT); break;
        case Seg::DESK:     segDesk(t, eng, now, segT); break;
        case Seg::GUEST:    segGuest(t, eng, now, segT, false); break;
        case Seg::BREAKING: segGuest(t, eng, now, segT, true); break;
        case Seg::BUMPER:   segBumper(t, now, segT, s_idx > 0 && s_run[s_idx - 1].kind == Seg::AD); break;
        case Seg::AD:       segAd(t, eng, now, segT); break;
        case Seg::WEATHER:  segWeather(t, eng, now, segT); break;
        case Seg::MAIL:     segMail(t, eng, now, segT); break;
        case Seg::SCORES:   segScores(t, eng, now, segT); break;
        case Seg::MUSIC:    segMusic(t, eng, now, segT); break;
        case Seg::SIGNOFF:  segSignoff(t, now, segT); break;
    }
    if (now < s_tearUntil) tear(t);
    // Remember what was said, so the next loop says something else.
    if (advance && (now / 2200) != (s_lastNow / 2200)) {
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
const uint8_t* uiSignalStoryMac() { return s_story >= 0 ? s_guest[s_story].mac : nullptr; }
