#pragma once
// DSQWatch -- WHAT TO DO: three steps for the device that is actually
// there, on its alert card (ui_serious.cpp).
//
// The steps go by the device first (a DeviceInfo title: FLIPPER ZERO, HIDDEN
// CAMERA), then by its kind (a DetectionType). test/todo_test.cpp fails when a
// new kind arrives without its words.
//
// The steps are advice people may act on: keep them true, short and calm.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "detection.h"
#include <string.h>

namespace Todo {
struct Card { DetectionType type; const char* dev; const char* step[3]; };   // dev: titles, '|' between them; null for the rest of that kind
const Card CARDS[] = {
    { DetectionType::AIRTAG, "NEW AIRTAG",
      { "NOTHING URGENT. NOBODY HAS SET IT UP YET.", "YOURS? HOLD AN IPHONE NEXT TO IT.", "NOT YOURS? SOMEBODY CLOSE BY JUST UNBOXED IT." } },
    { DetectionType::AIRTAG, nullptr,
      { "CHECK BAGS, POCKETS AND UNDER THE CAR.", "FOUND IT? HOLD YOUR PHONE TO IT FOR ITS SERIAL.", "PHOTO FIRST. THEN TWIST OFF THE BACK. BATTERY OUT." } },
    { DetectionType::SAMSUNG_TAG, nullptr,
      { "CHECK BAGS, POCKETS AND UNDER THE CAR.", "THE SMARTTHINGS APP CAN SCAN FOR UNKNOWN TAGS.", "FOUND IT? PHOTO FIRST. THEN PULL THE BATTERY." } },
    { DetectionType::GOOGLE_TAG, nullptr,
      { "CHECK BAGS, POCKETS AND UNDER THE CAR.", "PHONE SAYS 'UNKNOWN TRACKER'? TAP PLAY SOUND.", "FOUND IT? PHOTO FIRST. THEN PULL THE BATTERY." } },
    { DetectionType::TILE, nullptr,
      { "CHECK BAGS, POCKETS AND UNDER THE CAR.", "THE TILE APP CAN SCAN FOR IT. NO ACCOUNT NEEDED.", "FOUND IT? PHOTO FIRST. THEN TELL SOMEONE." } },
    { DetectionType::SKIMMER, "BT SERIAL",
      { "BY A GAS PUMP OR ATM? DON'T USE IT.", "IN AN OFFICE? IT'S PROBABLY A PRINTER.", "WALK AWAY. DOES IT GET WEAKER? THAT'S THE SPOT." } },
    { DetectionType::SKIMMER, nullptr,
      { "DON'T PUT A CARD IN THAT READER. PAY INSIDE.", "WIGGLE THE CARD SLOT. LOOSE IS BAD.", "TELL THE CLERK. THEN WATCH YOUR STATEMENT." } },
    { DetectionType::DEAUTH, nullptr,
      { "WIFI DROPPING? USE MOBILE DATA OR A CABLE.", "DON'T TYPE A PASSWORD INTO ANY PAGE THAT POPS UP.", "AT HOME: TURN ON WPA3. IT BLOCKS THIS TRICK." } },
    { DetectionType::EVILTWIN, nullptr,
      { "DON'T JOIN THE OPEN ONE. USE MOBILE DATA.", "ALREADY JOINED? FORGET THAT NETWORK.", "TYPED A PASSWORD THERE? CHANGE IT TODAY." } },
    { DetectionType::HACKER, "FLIPPER ZERO",
      { "POPUPS ON YOUR PHONE? TURN BLUETOOTH OFF.", "SAY NO TO ANY PAIRING YOU DIDN'T START.", "KEEP YOUR WORK BADGE IN A POCKET, NOT ON A CLIP." } },
    { DetectionType::HACKER, "PWNAGOTCHI",
      { "DID YOUR WIFI JUST BLINK? THIS MAY BE WHY.", "AT HOME: USE A LONG WIFI PASSWORD. 15 OR MORE.", "TURN ON WPA3 IF YOUR ROUTER HAS IT." } },
    { DetectionType::HACKER, "PINEAPPLE",
      { "DON'T JOIN ANY OPEN WIFI HERE.", "TURN OFF AUTO-JOIN. YOUR PHONE IS TOO FRIENDLY.", "USE MOBILE DATA UNTIL IT'S GONE." } },
    { DetectionType::HACKER, "DEAUTHER",
      { "WIFI DROPPING? USE MOBILE DATA OR A CABLE.", "DON'T TYPE A PASSWORD INTO ANY PAGE THAT POPS UP.", "AT HOME: TURN ON WPA3. IT BLOCKS THIS TRICK." } },
    { DetectionType::HACKER, "WARDRIVER|BISCUIT",
      { "NOTHING URGENT. IT'S MAKING A MAP OF WIFI.", "IS YOUR WIFI OPEN? PUT A PASSWORD ON IT.", "STRANGE LOGIN PAGE? CLOSE IT." } },
    { DetectionType::HACKER, "NYANBOX",
      { "LOOK FOR A PURPLE BOX WITH FOUR SHORT ANTENNAS.", "POPUPS ON YOUR PHONE? TURN BLUETOOTH OFF.", "WIFI DROPPING? USE MOBILE DATA OR A CABLE." } },
    { DetectionType::HACKER, nullptr,
      { "SKIP OPEN WIFI UNTIL IT'S GONE.", "SAY NO TO ANY PAIRING YOU DIDN'T START.", "SEEING IT IN TWO PLACES? OPEN ITS CARD. WATCH IT." } },
    { DetectionType::LISTENER, nullptr,
      { "FIND IT. LOOK FOR A MUTE BUTTON WITH A LIGHT.", "IN A RENTAL? ASK THE HOST, OR UNPLUG IT.", "YOURS? DELETE ITS OLD RECORDINGS IN THE APP." } },
    { DetectionType::META, "META DEVICE",
      { "LOOK FOR GLASSES. THEN LOOK FOR A HEADSET.", "WHITE LIGHT ON THE FRAME? IT'S RECORDING.", "NOT OKAY WITH IT? SAY SO. OR MOVE." } },
    { DetectionType::META, "ROKID|LUXOTTICA|VUZIX",
      { "LOOK FOR THICK FRAMES WITH A LENS IN A CORNER.", "IT MIGHT HAVE NO CAMERA AT ALL.", "NOT OKAY WITH IT? ASK IF IT'S RECORDING." } },
    { DetectionType::META, nullptr,
      { "LOOK FOR A LENS IN THE CORNER OF THE FRAME.", "LIGHT ON THE FRAME? IT'S RECORDING.", "NOT OKAY WITH IT? SAY SO. OR MOVE." } },
    { DetectionType::AXON, "AXON SIGNAL",
      { "AN OFFICER OR A PATROL CAR IS CLOSE.", "ASSUME THE BODY CAMERAS JUST TURNED ON.", "NOTE THE TIME AND PLACE." } },
    { DetectionType::AXON, "VIEVU|PRO-VISION|ZEPCAM|DIGI BARRIERS|DIGITAL ALLY",
      { "LOOK FOR A UNIFORM, A BUS OR AN AMBULANCE.", "ASSUME YOU'RE ON VIDEO. SOUND TOO.", "NEED THE FOOTAGE LATER? NOTE THE TIME AND PLACE." } },
    { DetectionType::AXON, nullptr,
      { "ASSUME YOU'RE ON VIDEO. SOUND TOO.", "NOTE THE TIME AND PLACE. A BADGE NUMBER HELPS.", "NEED THE FOOTAGE? ASK THE DEPARTMENT SOON." } },
    { DetectionType::FLOCK, "FLOCK SETUP|FLOCK POWER",
      { "LOOK FOR A NEW POLE, OR A CREW WORKING ON ONE.", "NOTE WHERE IT IS.", "ASK YOUR CITY OR HOA WHO ORDERED IT." } },
    { DetectionType::FLOCK, "LITEON CHIP|WIFI MODULE|FACTORY MAC|FLOCK MAYBE|FLOCK BLE",
      { "IT'S A MAYBE. LOOK FOR A BLACK CAMERA ON A POLE.", "NO POLE? IT'S PROBABLY SOMEBODY'S GADGET.", "KNOW WHAT IT IS? OPEN ITS CARD AND IGNORE IT." } },
    { DetectionType::FLOCK, nullptr,
      { "LOOK UP: BLACK CAMERA, POLE, SMALL SOLAR PANEL.", "IT LOGS EVERY PLATE THAT GOES BY. YOURS TOO.", "ASK YOUR CITY HOW LONG IT KEEPS THEM." } },
    { DetectionType::ALPR, "REDFLEX",
      { "SLOW DOWN. IT'S A SPEED OR RED-LIGHT CAMERA.", "A FLASH WENT OFF? WATCH YOUR MAIL.", "GOT A TICKET? ASK TO SEE THE PHOTO." } },
    { DetectionType::ALPR, "MOTOROLA",
      { "LOOK FOR A CAMERA ON A CAR ROOF OR A POLE.", "NO CAMERA? IT MAY BE A POLICE RADIO.", "NOTE THE TIME AND PLACE." } },
    { DetectionType::ALPR, nullptr,
      { "LOOK FOR CAMERAS ON A CAR ROOF, OR A POLE.", "IT LOGS EVERY PLATE THAT GOES BY. YOURS TOO.", "ASK WHO RUNS IT AND HOW LONG THEY KEEP IT." } },
    { DetectionType::RAVEN, nullptr,
      { "LOOK UP: A BOX ON A POLE OR A ROOF.", "IT LISTENS ALL THE TIME. TALK INDOORS.", "ASK YOUR CITY WHO GETS TO HEAR IT." } },
    { DetectionType::DRONE, nullptr,
      { "LISTEN FIRST, THEN LOOK UP.", "OPEN ITS CARD. IT MAY SHOW THE PILOT ON A MAP.", "LEAVE IT ALONE. IT COUNTS AS AN AIRCRAFT." } },
    { DetectionType::RING, nullptr,
      { "ASSUME THE PORCH IS ON VIDEO. SOUND TOO.", "SAVE THE GOSSIP FOR THE SIDEWALK.", "YOURS? TURN ON END-TO-END ENCRYPTION IN THE APP." } },
    { DetectionType::CAMERA, "HIDDEN CAMERA",
      { "CHECK CLOCKS, CHARGERS AND SMOKE ALARMS.", "LIGHTS OFF. PHONE LIGHT ON. A LENS GLINTS BACK.", "FOUND ONE? DON'T TOUCH IT. PHOTO. CALL THE POLICE." } },
    { DetectionType::CAMERA, "DASHCAM|FLEET CAMERA",
      { "LOOK FOR A LENS BEHIND A WINDSHIELD.", "NOTHING TO DO. IT'S FILMING THE ROAD.", "HAD AN ACCIDENT? ASK THEM TO SAVE THE CLIP." } },
    { DetectionType::CAMERA, "GOPRO|INSTA360",
      { "LOOK FOR A HELMET, A CHEST STRAP OR A STICK.", "SOMEBODY'S FILMING THEIR DAY. STEP ASIDE.", "DON'T WANT TO BE IN IT? JUST ASK." } },
    { DetectionType::CAMERA, "REALTEK|TUYA|AMAZON|WYZE MODULE|IMILAB|NEST|FLIR|EZVIZ|BOSCH|SIMPLISAFE",
      { "IT MIGHT NOT BE A CAMERA. LOOK FOR A LENS.", "NO LENS? IT'S SOME OTHER GADGET.", "KNOW WHAT IT IS? OPEN ITS CARD AND IGNORE IT." } },
    { DetectionType::CAMERA, "WYZE|ARLO|BLINK|REOLINK|YI|AMCREST|LOREX|SWANN",
      { "LOOK FOR IT OVER A DOOR OR IN A WINDOW.", "IN A RENTAL? ONE INDOORS IS A PROBLEM. REPORT IT.", "YOURS? NEW PASSWORD. TWO-STEP LOGIN ON." } },
    { DetectionType::CAMERA, nullptr,
      { "LOOK UP: CEILING DOMES AND CORNERS.", "IN A CHANGING ROOM OR BATHROOM? LEAVE. REPORT IT.", "NOTE THE TIME IF YOU'LL NEED THE FOOTAGE." } },
    { DetectionType::IBEACON, nullptr,
      { "NOTHING URGENT. IT ONLY SHOUTS ITS OWN NUMBER.", "CHECK WHICH APPS CAN USE BLUETOOTH.", "TURN OFF LOCATION FOR THE SHOPPING APPS." } },
    { DetectionType::MINE, nullptr,
      { "YOU ASKED FOR THIS ONE. GO LOOK.", "IS IT WHERE IT SHOULD BE?", "DON'T JOIN IT JUST BECAUSE YOU KNOW THE NAME." } },
    { DetectionType::UNKNOWN, nullptr,
      { "OPEN ITS CARD. READ THE NAME AND THE MAKER.", "NEW PLACE, SAME DEVICE? TAP WATCH.", "KNOW WHAT IT IS? TAP IGNORE." } },
};
constexpr uint8_t CARDS_N = sizeof(CARDS) / sizeof(CARDS[0]);

inline bool inList(const char* list, const char* name) {
    const size_t n = strlen(name); if (!n) return false;
    for (const char* p = list; p && *p; ) {
        const char* e = strchr(p, '|'); const size_t L = e ? (size_t)(e - p) : strlen(p);
        if (L == n && !strncmp(p, name, n)) return true;
        p = e ? e + 1 : nullptr;
    }
    return false;
}
inline const Card& card(DetectionType t, const char* title) {
    const Card* any = nullptr;
    for (const Card& c : CARDS) if (c.type == t) { if (!c.dev) any = &c; else if (inList(c.dev, title)) return c; }
    return any ? *any : CARDS[CARDS_N - 1];   // the last one is UNKNOWN's
}
}  // namespace Todo
