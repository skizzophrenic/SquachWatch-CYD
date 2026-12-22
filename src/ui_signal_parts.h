// SquachWatch-CYD -- SIGNAL MODE's commercials: who sells what, and how.
// Included once, by ui_signal.cpp, inside its namespace.
//
// Three kinds of ad, the three everyone knows:
//   F_INFO   the 2 AM infomercial: before and after, BUT WAIT, the price
//            slashed, real customers*, theirs vs ours, the operators.
//            word: the product. a: "WAS|NOW". b: the problem. c: three
//            customer quotes. phone: the number.
//   F_SPOT   the glossy product spot: a can on a pedestal, quick cuts, the
//            pack shot, slow motion, the grab, the family.
//            word: the can. a: the two cut words. b: three flavours.
//            c: the end line.
//   F_LOCAL  the late-night local ad: a real customer*, five stars, the
//            owner bursting in, a star wipe, the price board, home-made
//            WordArt, the tube man.
//            word: the customer's name. a: the quote. b: the footnotes.
//            c: two shouts and the board's last line. phone: the number.
#pragma once

enum : uint8_t { F_INFO, F_SPOT, F_LOCAL };
struct Ad {
    int8_t outfit; VP pose; const char* name; const char* tag; const char* legal; Settings::Background bg; Pal pal;
    uint8_t fmt; const char* word; const char* a; const char* b; const char* c; const char* phone;
};
// The emulator's editor (the Ad Lab artifact) changes them as it plays.
#if defined(SQW_AD_LAB)
#define AD_TABLE
#else
#define AD_TABLE const
#endif
AD_TABLE Ad ADS[] = {
    // ---- the infomercials ----
    { O_TINFOIL, VP::HANDS_UP, "TINFOIL HAT CO.", "BLOCKS 5G, 4G AND SOME THOUGHTS.", "DOES NOT BLOCK BLUETOOTH. NOTHING DOES.", Settings::Background::DIGITAL, PAL_GRN,
      F_INFO, "HAT", "$49.99|$19.99", "TIRED OF YOUR THOUGHTS BEING READ?", "IT WORKED!*|I FEEL SAFE*|NO MORE 5G*", "1-800-SQUACHY" },
    { O_YZZERD, VP::HANDS_UP, "YZZERD'S SCHOOL OF MAGIC", "LEARN XYZZY FROM HOME. NOTHING HAPPENS. AT FIRST.", "PLUGH SOLD SEPARATELY.", Settings::Background::STARFIELD, PAL_PURP,
      F_INFO, "XYZZY", "$99.99|$9.99", "TIRED OF NOTHING HAPPENING?", "A HOLLOW VOICE*|IT SAID PLUGH*|I'M A NEWT*", "1-800-XYZZY" },
    { O_SHAMBLER, VP::LOOK_AROUND, "SHAMBLER DENTAL", "BRAAAINS. SORRY. FLOSS.", "SHAMBLE-INS WELCOME.", Settings::Background::FIRE, PAL_GRN,
      F_INFO, "FLOSS", "$39.99|$12.99", "BRAINS STUCK IN YOUR TEETH?", "MRRRGH!*|SMILE AGAIN*|BRAAAINS*", "1-800-SHAMBLE" },
    { O_SPACE, VP::NONE, "MOONBASE TIMESHARES", "LOW GRAVITY. LOWER RATES. ZERO NETS.", "AIR NOT INCLUDED.", Settings::Background::TOASTERS, PAL_CAM,
      F_INFO, "MOON", "$1,000,000|$999,999", "TIRED OF GRAVITY?", "SO LIGHT!*|NO NETS!*|AIR IS EXTRA*", "1-800-MOONBASE" },
    { O_TALL, VP::POINT, "TALL BRO LADDER CO.", "WE'LL GET IT. IT'S FINE. HOLD THE LADDER.", "IT WAS NOT FINE.", Settings::Background::SPECTRUM, PAL_GRN,
      F_INFO, "LADDER", "$79.99|$29.99", "CAN'T REACH THE TOP SHELF?", "I'M TALLER*|IT WAS FINE*|IT WASN'T*", "1-800-TALLBRO" },
    { O_UNICORN, VP::CHEER, "GLITTER DEFENSE SYSTEMS", "PROTECTION THAT SPARKLES. THE HORN IS REAL.", "GLITTER IS FOREVER.", Settings::Background::SYNTHWAVE, PAL_HOT,
      F_INFO, "GLITTER", "$59.99|$19.99", "INTRUDERS? SPARKLE THEM.", "SO SHINY*|STILL SHINY*|FOREVER SHINY*", "1-800-SPARKLE" },
    { O_WOLF, VP::CHEER, "HOWLING ACADEMY", "HOWL AT YOUR OWN PACE. FULL MOON NOT REQUIRED.", "MOON NOT GUARANTEED.", Settings::Background::FIREFLIES, PAL_PURP,
      F_INFO, "HOWL", "$49.99|$14.99", "CAN'T HOWL ON KEY?", "AWOOOO!*|AWOO*|AWO?*", "1-800-AWOOOO" },
    { O_MOTH, VP::LOOK_AROUND, "MOTH HOOD PORCH LIGHTS", "HE SHOWS UP. HE ALWAYS DOES. LOOK UP.", "HE ALWAYS SHOWS UP.", Settings::Background::FIREFLIES, PAL_PURP,
      F_INFO, "LAMP", "$29.99|$9.99", "NOT ENOUGH MOTHS?", "HE'S HERE!*|HE STAYED*|HE'S STILL HERE*", "1-800-MOTHMAN" },
    // ---- the product spots ----
    { O_BLUR, VP::DANCE, "BLUE BLUR ENERGY", "FAST. TOO FAST. NO REFUNDS.", "SIDE EFFECTS INCLUDE RINGS, LOOPS AND SPEED.", Settings::Background::SYNTHWAVE, PAL_CAM,
      F_SPOT, "BLUR", "FAST.|TOO FAST.", "BLUR|WINGS|LIME", "WHEREVER SIGNALS ARE SOLD", nullptr },
    { O_STRIPES, VP::SAD, "STRIPES: THE FRAGRANCE", "NOTES OF CONCRETE, REGRET, AND MESH.", "TEN MINUTES TO A FIRST IMPRESSION.", Settings::Background::TERMINAL, PAL_GOLD,
      F_SPOT, "EAU", "CONCRETE.|REGRET.", "EAU|NOIR|MESH", "FOR THE ONE WHO DID IT", nullptr },
    { O_VOID, VP::NONE, "VOID OPTICAL", "SEE NOTHING. KNOW EVERYTHING. BLINK ANYWAY.", "THE VOID ALSO SEES YOU.", Settings::Background::STARFIELD, PAL_PURP,
      F_SPOT, "VOID", "BLINK.|DON'T.", "VOID|DARK|NULL", "NOW SEEING YOU", nullptr },
    { O_ONE, VP::POINT, "NO SPOON PHARMACY", "ASK YOUR DOCTOR IF REALITY IS RIGHT FOR YOU. NOW IN GUMMY.", "THERE IS NO SPOON. OR REFUND.", Settings::Background::DIGITAL, PAL_RED,
      F_SPOT, "RED", "WAKE UP.|STAY UP.", "RED|BLUE|GUMMY", "THE RABBIT HOLE GOES DEEP", nullptr },
    { O_REDWINGS, VP::DANCE, "RED WINGS DELIVERY", "WINGS INCLUDED. FLYING IS NOT.", "WINGS ARE DECORATIVE.", Settings::Background::FIRE, PAL_RED,
      F_SPOT, "WINGS", "IT FLIES.|SORT OF.", "WINGS|WINGS|WINGS", "FLIGHT NOT INCLUDED", nullptr },
    { O_CHROME, VP::CHEER, "CHROMEWING CHOPPERS", "NO ROAD. ONLY THROTTLE. NO BRAKES, EITHER.", "WHENEVER YOU SMELL ASPHALT, THINK OF US.", Settings::Background::SYNTHWAVE, PAL_RED,
      F_SPOT, "VROOM", "NO ROAD.|NO BRAKES.", "VROOM|FLAME|NIGHT", "ONE DESOTO. NO WAITING", nullptr },
    { O_9000, VP::GRR, "SCOUTER WORLD", "READINGS OVER 9000. dBm NOT INCLUDED.", "SCOUTER MAY EXPLODE.", Settings::Background::TERMINAL, PAL_GOLD,
      F_SPOT, "9001", "OVER 9000.|WAY OVER.", "9001|9002|9003", "IT'S OVER 9000", nullptr },
    // ---- the local ads ----
    { O_SHARK, VP::GRR, "SHARK SUIT INSURANCE", "YOU'RE GONNA NEED A BIGGER POLICY. WE HAVE ONE.", "NOT VALID IN WATER.", Settings::Background::AQUARIUM, PAL_CAM,
      F_LOCAL, "BRUCE", "THEY COVERED MY FIN. AND MY OTHER FIN.", "*NOT A REAL CUSTOMER.|*IS A SHARK.", "ZERO DOWN!|NO SHARK LEFT BEHIND!|0 SHARKS LEFT", "555-CHOMP" },
    { O_PLUMBER, VP::POINT, "BRO BROS PLUMBING", "WE FIX LEAKS. THE DATA KIND. ALSO THE WET KIND.", "WARP ZONES EXTRA. PRINCESS NOT INCLUDED.", Settings::Background::SPECTRUM, PAL_RED,
      F_LOCAL, "VINNIE", "THEY FOUND A WARP ZONE IN MY SINK.", "*PIPES MAY CONTAIN TURTLES.|*NO PRINCESS ON SITE.", "WE FIX IT!|OR WE JUMP ON IT!|0 LEAKS LEFT", "555-PIPES" },
    { O_CAPTAIN, VP::NONE, "CAPTAIN'S CRUISES", "A THREE HOUR TOUR. BRING A RADIO.", "TOUR MAY EXCEED THREE HOURS. OR YEARS.", Settings::Background::AQUARIUM, PAL_GOLD,
      F_LOCAL, "DORIS", "THREE HOURS, THEY SAID. IT'S BEEN THREE YEARS.", "*STILL ON THE ISLAND.|*SEND HELP.", "SET SAIL!|NO REFUNDS!|0 BOATS LEFT", "555-AHOY" },
    { O_TANOOKI, VP::HANDS_UP, "TANOOKI LEAF DELIVERY", "FLY. TURN TO STONE. REPEAT. IT'S A LIVING.", "STATUE MODE IS PERMANENT IN SOME AREAS.", Settings::Background::SNOWFALL, PAL_GOLD,
      F_LOCAL, "KENJI", "MY PACKAGE CAME. IT WAS A STATUE.", "*STATUE MODE PERMANENT.|*WE'RE SORRY.", "WE FLY!|WE TURN TO STONE!|0 LEAVES LEFT", "555-LEAF" },
    { O_PARKA, VP::NONE, "PARKA OUTLET", "40% OFF. ALSO THE TEMPERATURE.", "NO RETURNS. YOU'LL NEED IT.", Settings::Background::SNOWFALL, PAL_CAM,
      F_LOCAL, "FRANK", "I BOUGHT ONE. I LIVE IN IT NOW.", "*IT'S WARM IN THERE.|*SEND SNACKS.", "40% OFF!|SO IS THE HEAT!|0 DEGREES LEFT", "555-BRRR" },
    { O_SHADOW, VP::NONE, "FREELANCE POLICE SUPPLY", "CRIME SOLVED. MOSTLY. WE ATE THE EVIDENCE.", "A DOG AND A RABBIT THING ARE NOT LIABLE.", Settings::Background::SPECTRUM, PAL_CAM,
      F_LOCAL, "LOU", "THEY SOLVED MY CASE. THEN THEY ATE IT.", "*CASE NOT SOLVED.|*CASE EATEN.", "CRIME SOLVED!|MOSTLY!|0 CLUES LEFT", "555-COPS" },
    { O_VOID, VP::HANDS_UP, "TENTACLE HOME SECURITY", "TAKES ON THE WORLD. STARTS WITH YOUR PORCH.", "TENTACLE MAY TAKE OVER THE WORLD.", Settings::Background::AQUARIUM, PAL_PURP,
      F_LOCAL, "MAUREEN", "MY PORCH IS SAFE. THE WORLD IS NOT.", "*TENTACLE MAY TAKE OVER.|*THE WORLD.", "TAKE OVER!|THE WORLD!|0 PORCHES LEFT", "555-SUCTION" },
    // ---- late, the 23rd: a diamond the size of a toaster, from the 2 AM shopping channel ----
    { O_ONE, VP::POINT, "ROCK BOTTOM DIAMONDS", "A GORGEOUS NINE-THOUSAND CARAT DIAMOND. YOURS. TONIGHT.", "*DIAMOND MAY BE GLASS. POWERS NOTHING. PROBABLY.", Settings::Background::SYNTHWAVE, PAL_HOT,
      F_INFO, "DIAMOND", "$4,000,000|$2,000,000", "TIRED OF ORDINARY ROCKS?", "SO SPARKLY*|SO HEAVY*|CAN'T LIFT IT*", "555-ROCKS" },
};
constexpr uint8_t ADS_N = sizeof(ADS) / sizeof(ADS[0]);
// Each ad's spokespet (a Squachy::PetId) and its one line. The infomercials
// cast it as the third real customer, the spots sit it on the empty stand
// after the grab, and the local ads stand it on the lot by the sale sign.
// A pet not yet earned turns up as a shadow and asks to be unlocked.
struct AdPet { uint8_t pet; const char* line; };
enum : uint8_t { P_SHAGGY = 1, P_YETI, P_CLIPPY, P_TOASTER, P_BALL, P_MEATY, P_MOTH };
const AdPet AD_PET[] = {
    { P_CLIPPY,  "LOOKS LIKE YOU'RE WATCHED*" },   // tinfoil hats
    { P_SHAGGY,  "I WAS A NEWT*" },                         // the school of magic
    { P_MEATY,   "I WAS IN HIS TEETH*" },                   // shambler dental
    { P_TOASTER, "I TOAST IN SPACE*" },                     // moonbase
    { P_YETI,    "I DON'T NEED IT*" },                      // the ladder
    { P_BALL,    "I CAN'T LEAVE*" },                        // glitter: forever
    { P_CLIPPY,  "LOOKS LIKE YOU'RE HOWLING*" },         // the howling academy
    { P_MOTH,    "I'M HE*" },                               // porch lights
    { P_TOASTER, "I'M FASTER. I'M TOAST." },                // blue blur
    { P_BALL,    "I'M THE ACCESSORY." },                    // stripes
    { P_MOTH,    "I SEE YOU TOO." },                        // void optical
    { P_CLIPPY,  "LOOKS LIKE A SIMULATION." }, // red pill
    { P_MEATY,   "SAUCE ON THE SIDE." },                    // red wings
    { P_YETI,    "I WALK." },                               // choppers
    { P_SHAGGY,  "MY POWER LEVEL? VAPOR." },                // scouters
    { P_MEATY,   "I'M THE BAIT." },                         // shark suits
    { P_TOASTER, "I'M MOSTLY CRUMBS." },             // plumbing
    { P_TOASTER, "I SINK." },     // cruises
    { P_MOTH,    "I FLY. NO LEAF." },                       // tanooki
    { P_MOTH,    "I\'M ALREADY FUZZY." },                       // parkas
    { P_BALL,    "I DID THE CRIME." },                      // police supply
    { P_SHAGGY,  "I'M ON THE PORCH." },                     // tentacle security
    { P_TOASTER, "I'D PLUG IT IN*" },                       // rock bottom diamonds
};
static_assert(sizeof(AD_PET) / sizeof(AD_PET[0]) == sizeof(ADS) / sizeof(ADS[0]), "one spokespet per ad");
// What each ad says that no other ad does. The infomercials: what the MORE is
// after BUT WAIT, what the counter counts, the last shout, and who is standing
// by. The spots: the burst on the family shot, and the line under it. The local
// ads: the home-made lettering (two lines), the address, and how to find it.
struct AdOwn { const char* more; const char* count; const char* last; const char* sub; };
const AdOwn AD_OWN[] = {
    { "IT'S ALSO A BOWL!", "IDEAS KEPT IN", "WRAP IT UP!", "WE ALREADY KNOW YOUR NUMBER" },   // TINFOIL HAT CO.
    { "YOU'RE A FROG!", "CUSTOMERS, NOW FROGS", "RIBBIT NOW!", "OPERATORS ARE MOSTLY FROGS" },   // YZZERD'S SCHOOL OF MAGIC
    { "MORE TEETH!", "TEETH FOUND", "SHAMBLE IN!", "OPERATORS ARE HUNGRY" },   // SHAMBLER DENTAL
    { "NO AIR!", "BUYERS WHO FLOATED OFF", "LIFT OFF!", "OPERATORS ARE HOLDING THEIR BREATH" },   // MOONBASE TIMESHARES
    { "A SMALLER LADDER!", "PEOPLE STILL UP THERE", "CLIMB NOW!", "THE OPERATOR CAN'T GET DOWN" },   // TALL BRO LADDER CO.
    { "IT'S IN YOUR BED!", "YEARS TO VACUUM", "SPARKLE NOW!", "OPERATORS ARE STILL SHINY" },   // GLITTER DEFENSE SYSTEMS
    { "AWOOOOO!", "NEIGHBORS WHO MOVED", "HOWL NOW!", "OPERATORS ARE HOWLING" },   // HOWLING ACADEMY
    { "HE BROUGHT FRIENDS!", "MOTHS PER LAMP", "LOOK UP!", "HE ANSWERS THE PHONE HIMSELF" },   // MOTH HOOD PORCH LIGHTS
    { "", "", "ZOOM!", "NOW IN THREE SPEEDS. ALL TOO FAST." },   // BLUE BLUR ENERGY
    { "", "", "GUILTY!", "THREE SCENTS. FIVE TO TEN YEARS." },   // STRIPES: THE FRAGRANCE
    { "", "", "BOO!", "THREE LENSES. NONE OF THEM HELP." },   // VOID OPTICAL
    { "", "", "GULP!", "TAKE ONE. DON'T ASK WHICH." },   // NO SPOON PHARMACY
    { "", "", "WINGS!", "THREE FLAVORS. THEY'RE ALL WINGS." },   // RED WINGS DELIVERY
    { "", "", "VROOM!", "THREE PAINT JOBS. ZERO BRAKES." },   // CHROMEWING CHOPPERS
    { "", "", "BOOM!", "THREE SIZES. ALL OF THEM OVER." },   // SCOUTER WORLD
    { "NOW COVERING", "100 FATHOM WAY", "LEGS!", "PARK ABOVE. SWIM DOWN." },   // SHARK SUIT INSURANCE
    { "ASK ABOUT OUR", "THE GREEN PIPE", "TURTLES!", "NOT THAT ONE. THE OTHER ONE." },   // BRO BROS PLUMBING
    { "WE LEAVE AT", "DOCK 3, PROBABLY", "NOON-ISH!", "LOOK FOR THE SMOKE SIGNAL" },   // CAPTAIN'S CRUISES
    { "YOUR PACKAGE IS", "THE BIG TREE", "A STATUE!", "DON'T KNOCK. HE'S STONE." },   // TANOOKI LEAF DELIVERY
    { "BUY ONE, GET", "40 BELOW STREET", "FROSTBITE!", "FOLLOW THE PENGUIN" },   // PARKA OUTLET
    { "EVIDENCE:", "THE CAR ON THE LAWN", "DELICIOUS!", "KNOCK FIRST. WE'RE JUMPY." },   // FREELANCE POLICE SUPPLY
    { "NOW WITH", "UNDER YOUR PORCH", "NINE ARMS!", "WE'RE ALREADY HERE" },   // TENTACLE HOME SECURITY
    { "IT DOES NOTHING!", "FORKLIFTS SOLD", "LIFT NOW!", "OPERATORS CAN'T LIFT IT" },   // ROCK BOTTOM DIAMONDS
};
static_assert(sizeof(AD_OWN) / sizeof(AD_OWN[0]) == sizeof(ADS) / sizeof(ADS[0]), "every ad needs its own words");
// How long each scene of a commercial runs. `orig` is where each scene ended
// when the ads were written (and what the drawing code still counts in);
// `ms` is how long it is shown for now. The scenes were a second and a half
// each and the ads went by too fast to follow, so the show stretches each
// scene to its `ms`, animation and all (adWarp).
struct Beats { uint8_t n; uint16_t orig[6]; uint16_t ms[6]; };
AD_TABLE Beats AD_BEATS[3] = {
    // Show time, at the show's 1X (half real time): no scene under 4000 here,
    // so none is on screen for less than eight seconds.
    //      sound familiar  before/after  pitch  customers  theirs  operators
    { 6, { 1300, 3200, 10000, 11500, 13000, 14500 }, { 4000, 4000, 10000, 4500, 4000, 4500 } },  // F_INFO
    //        reveal   cuts   pack shot slow-mo  grab  family
    { 6, { 2600, 5400, 9000, 10500, 11800, 13000 }, { 4000, 4000, 5500, 4000, 4000, 4500 } },   // F_SPOT
    //       customer  owner  end card  board  wordart tube man
    { 6, { 4200, 6800, 9000, 10500, 11800, 13000 }, { 6000, 4500, 4000, 4000, 4000, 4000 } },   // F_LOCAL
};
inline uint32_t adLen(uint8_t f) { uint32_t m = 0; for (uint8_t i = 0; i < AD_BEATS[f].n; i++) m += AD_BEATS[f].ms[i]; return m; }
inline uint16_t adMs(const Ad& a) { const uint32_t m = adLen(a.fmt); return (uint16_t)(m > 60000 ? 60000 : m); }
// Show time into the ad -> the time the drawing code counts in.
inline uint32_t adWarp(uint8_t f, uint32_t t) {
    const Beats& b = AD_BEATS[f]; uint32_t s0 = 0, o0 = 0;
    for (uint8_t i = 0; i < b.n; i++) {
        const uint32_t len = b.ms[i] ? b.ms[i] : 1, olen = b.orig[i] - o0;
        if (t < s0 + len) return o0 + (uint32_t)((uint64_t)(t - s0) * olen / len);
        s0 += len; o0 = b.orig[i];
    }
    return o0 + (t - s0);
}

// The n-th '|' piece of s into out.
const char* piece(const char* s, int n, char* out, size_t cap) {
    out[0] = 0; if (!s) return out;
    for (int i = 0; i < n; i++) { s = strchr(s, '|'); if (!s) return out; s++; }
    size_t k = 0; while (s[k] && s[k] != '|' && k + 1 < cap) { out[k] = s[k]; k++; }
    out[k] = 0; return out;
}
