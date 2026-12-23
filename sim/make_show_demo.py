#!/usr/bin/env python3
"""Renders a release's show-off clip: captioned scenes, one after another.

    python3 make_show_demo.py --render-only [--clip NAME]   # under WSL, after `make`
    python  make_show_demo.py --encode-only [--clip NAME]   # wherever Pillow is installed

Every scene is a run of the one-shot emulator, so every frame is the shipping
code deciding what to draw; the caption under it is the only thing staged.
Output lands in the firmware's docs/ so the release notes can embed it from
the tag -- which is the whole reason this is a script in the repo and not a
one-off: the v1.13.0 clip was rendered from a heredoc, never copied into
docs/, and shipped in no release notes at all.

A scene is (screen, warm-up frames, captured frames, extra args, env, hold
ms, caption). A scene whose captured-frames field is a list is a scroll
sweep: one run per --scroll value, one frame each, which is how a list
scrolling to its stop is shown.

The clock is pinned (SQUACH_EPOCH) so the clip renders the same on any day.
"""
import json, os, shutil, subprocess, sys

HERE  = os.path.dirname(os.path.abspath(__file__))
FONT  = os.path.join(HERE, "Bangers-Regular.ttf")
EPOCH = "1789396740"   # Mon 14 Sep 2026, 14:39 UTC -- the desk clip's moment too
W, H  = 320, 240       # the default panel; CLIP_SIZE overrides it per clip
ZOOM  = 2              # integer only: nearest-neighbour keeps device pixels square
MS    = 66             # per captured frame: two 33 ms steps, about real time
BAND  = 52             # the caption band under the screen, in output pixels
CYAN  = (0, 214, 214)

# ---- the clips ----

CLIPS = {
    # v1.53.0 "Follow the Black Cat", 320x240 doubled:
    # ALLEY CAT first (six more boards now), then the T-Deck's LORA page in
    # its four LOOKs (SQUACHSIM_LORALOOK steps the setting as the LOOK row does).
    # v1.56.0, 320x240 doubled: SquachWatch Theater. The remote with its
    # MOVIES and GAMES keys, NOW SHOWING, Tears of Steel from the card, THE
    # THING IN THE PINES with SQUACHSIM_PICKS answering; the reworked show (a
    # WHAT TO DO card, a back-row movie, the [sw] kitchen); then Alley Cat on
    # the Freenove S3 3.5in's 480x320. The card is a folder of the movie
    # pack's "theater" files linked at sim/out/th (a short path: the reel
    # code's path buffers are 128 bytes). The show scenes play one segment
    # (SQUACHSIM_SIGSOLO), which takes a build with SQW_AD_LAB, kept at
    # sim/out/lab: make squachsim EXTRA_CXXFLAGS=-DSQW_AD_LAB=1.
    "theater": [
        ("signal", 120, 40, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_THEATER": "out/th", "SQUACHSIM_REMOTEPAGE": "1"}, 1200, "THE REMOTE GREW MOVIES AND GAMES. FROM A CARD."),
        ("signal", 120, 30, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_THEATER": "out/th", "SQUACHSIM_REMOTEPAGE": "2"}, 1200, "FIVE REAL FILMS. FIVE GAMES. ALL HECKLED."),
        ("signal", 2400, 170, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_THEATER": "out/th", "SQUACHSIM_FILM": "tears_of_steel"}, 700, "TEARS OF STEEL. THE BACK ROW HAS NOTES."),
        ("signal", 260, 270, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_THEATER": "out/th", "SQUACHSIM_FILM": "the_thing_in_the_pines", "SQUACHSIM_PICKS": "0"}, 1100, "THE THING IN THE PINES: A CAMPFIRE STORY. NINE ENDINGS."),
        ("signal", 640, 80, [], {"_EVERY": 2, "_NVS": 1, "_SIM": "out/lab", "SQUACHSIM_SIGSOLO": "5,0", "SQUACHSIM_GUEST": "17,FLIPPER ZERO"}, 1900, "WHAT TO DO NOW KNOWS WHAT IT'S TALKING ABOUT."),
        ("signal", 1010, 100, [], {"_EVERY": 2, "_NVS": 1, "_SIM": "out/lab", "SQUACHSIM_SIGSOLO": "32,12"}, 300, "NEW MOVIES. NEW ENDINGS. NO REFUNDS."),
        ("signal", 1570, 120, [], {"_EVERY": 2, "_NVS": 1, "_SIM": "out/lab", "SQUACHSIM_SIGSOLO": "32,12"}, 500, "NEW MOVIES. NEW ENDINGS. NO REFUNDS."),
        ("signal", 1290, 110, [], {"_EVERY": 2, "_NVS": 1, "_SIM": "out/lab", "SQUACHSIM_SIGSOLO": "49,2"}, 500, "3 AM. [SW] KITCHEN. THIS IS FINE."),
        ("signal", 2290, 40, [], {"_EVERY": 2, "_NVS": 1, "_SIM": "out/lab", "SQUACHSIM_SIGSOLO": "49,2"}, 1100, "3 AM. [SW] KITCHEN. THIS IS FINE."),
        ("clear", 120, 80, ["--pet", "8"], {"_EVERY": 2, "_NVS": 1, "_SIZE": "480x320", "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 1500, "AND ALLEY CAT MOVED INTO THE 3.5\" S3 AND THE TAB5."),
    ],
    "follow-the-black-cat": [
        ("clear", 120, 150, ["--pet", "8"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 1400, "FOLLOW THE BLACK CAT. SIX MORE BOARDS, NO CARD."),
        ("lora", 40, 40, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_LORATX": "1", "SQUACHSIM_LORALOOK": "0"}, 1000, "THE T-DECK'S LORA PAGE. FANCY..."),
        ("lora", 40, 40, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_LORATX": "1", "SQUACHSIM_LORALOOK": "1"}, 1000, "...CALM..."),
        ("lora", 40, 40, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_LORATX": "1", "SQUACHSIM_LORALOOK": "2"}, 1200, "...PLAIN..."),
        ("lora", 40, 40, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_LORATX": "1", "SQUACHSIM_LORALOOK": "3"}, 1400, "...OR JUST THE CHATS. YOUR PICK."),
    ],
    # v1.52.0 "Stray Cat Strut", 320x240 doubled: ALLEY CAT (her pack from
    # packs/alleycat, the emulator's card) in her alley, then tapped so she
    # bolts; the Settings scroll bar; LORA SETTINGS' CUSTOM row typed in; and
    # a camera alert from the MaxIntel Scout makers.
    "stray-cat-strut": [
        ("clear", 120, 150, ["--pet", "8"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 900, "A STRAY MOVED IN. ART BY ALLEY CAT."),
        ("clear", 60, 90, ["--pet", "8", "--tap", "70:62:186"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 700, "BOOP HER. SHE HAS THINGS TO SAY."),
        ("settings", 20, 20, [], {"_EVERY": 2, "_NVS": 1}, 1300, "SETTINGS GOT A BIG SCROLL BAR."),
        ("lorasettings", 60, 30, ["--tap", "10:100:100"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_LORATYPE": "915.0|"}, 1500, "T-DECK: LORA ON YOUR OWN FREQUENCY."),
        ("alert", 40, 30, ["--alert", "9"], {"_EVERY": 2, "_NVS": 1}, 1500, "THE CAMERA LIST GREW BY 178 MAKERS."),
    ],
    # v1.51.2 "Learning to Fly", 320x240 doubled: the emulator's drone, which
    # now sends a made-up Remote ID broadcast (sim/sim_remote_id.h), its alert
    # and then its INFO page with the aircraft's and the pilot's positions.
    "learning-to-fly": [
        ("alert", 40, 40, ["--alert", "7"], {"_EVERY": 2, "_NVS": 1}, 1300, "A DRONE OVERHEAD. TAP INFO."),
        ("info", 20, 30, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_INFO_TYPE": "7"}, 2600, "WHERE IT FLIES. WHERE THE PILOT STANDS."),
    ],
    # v1.51.1 "Bad Touch", 320x240 doubled: still snowing, the new icons on
    # the DEX, an AirTag alert in its new icon, TERMINAL MODE (TIME taps sort
    # now), and HUMAN SENSING on the 2.8in CYD's own size.
    "bad-touch": [
        ("clear", 120, 120, ["--bg", "5"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_XMAS": "1", "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 900, "1.51.1: TAPS LAND WHERE YOU AIM NOW."),
        ("dex", 20, 30, [], {"_EVERY": 2, "_NVS": 1}, 1500, "20 NEW DETECTION ICONS."),
        ("alert", 40, 30, ["--alert", "17"], {"_EVERY": 2, "_NVS": 1}, 1400, "THE FLIPPER LOOKS LIKE A FLIPPER NOW."),
        ("clear", 60, 40, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_TERMINAL": "1", "SQUACHSIM_BATT": "80"}, 1400, "TERMINAL MODE: TAP TIME. IT SORTS. NO MENU."),
        ("sensing", 60, 40, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_PAGE": "0", "SQUACHSIM_SENSE": "motion"}, 1600, "HUMAN SENSING ON THE 2.8\" CYD. FIXED."),
    ],
    # v1.51.0 "Let It Snow", 320x240 doubled, December forced on
    # (SQUACHSIM_XMAS=1): the snow, lights and Santa hat on two outfits, the
    # HOLIDAY MODE card, YZZERD's own hat gone red, then SCAN.LOG listening,
    # the new MORE INFO card, and a never-set-up AirTag's OWNER row on System 7.
    "let-it-snow": [
        ("clear", 120, 150, ["--bg", "5"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_XMAS": "1", "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 900, "IT'S DECEMBER. LET IT SNOW."),
        ("holidaycard", 30, 30, ["--bg", "5"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_XMAS": "1", "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_BATT": "80"}, 1500, "NOT FEELING FESTIVE? ONE TAP TURNS IT OFF."),
        ("clear", 120, 110, ["--bg", "5", "--outfit", "10"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_XMAS": "1", "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 900, "EVERY OUTFIT GETS A SANTA HAT."),
        ("clear", 120, 110, ["--bg", "5", "--outfit", "15"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_XMAS": "1", "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_HUSH": "1", "SQUACHSIM_BATT": "80"}, 900, "EVEN THE WIZARD'S."),
        ("rawscan", 20, 80, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_SCANNING": "1"}, 900, "SCAN.LOG: WATCH IT LISTEN."),
        ("info", 20, 20, [], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_INFO_TYPE": "6"}, 1700, "A NEW MORE INFO CARD. PLAIN ENGLISH."),
        ("alert", 40, 30, ["--alert", "6", "--skin", "3"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_OWNER": "0"}, 1700, "AN AIRTAG NOBODY SET UP? EVERY CARD SAYS SO."),
    ],
    # v1.50.0 "Roll With It", 320x240 doubled, every second frame at real
    # time ("_EVERY"), each scene on a settings store of its own ("_NVS", so a
    # waiting free roll never turns up in a scene it was not asked into): the
    # FREE ROLL's die tapped and thrown, a natural 20 bringing a shiny
    # visitor through the hole in the sky, a natural 1 off his head, the
    # mimic, then the Trail card (SYSTEM 7, the CYDs' default) and two more skins.
    "roll-with-it": [
        ("clear", 90, 210, ["--bg", "5", "--tap", "124:294:200"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_FREEROLL": "1", "SQUACHSIM_T0": "9000", "SQUACHSIM_BATT": "80"}, 900, "A DIE TURNED UP. TAP IT. ROLL WITH IT."),
        ("clear", 20, 230, ["--bg", "5"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_T0": "9000", "SQUACHSIM_BATT": "80", "SQUACHSIM_SAYAT": "4:@ENC 0 SHINY"}, 900, "NATURAL 20! SHINIES SPARKLE NOW."),
        ("clear", 20, 170, ["--bg", "5"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_T0": "9000", "SQUACHSIM_BATT": "80", "SQUACHSIM_SAYAT": "4:@MISS 1"}, 700, "NATURAL 1. IT BOUNCES OFF HIS HEAD."),
        ("clear", 20, 190, ["--bg", "5"], {"_EVERY": 2, "_NVS": 1, "SQUACHSIM_FREEROLL": "0", "SQUACHSIM_T0": "9000", "SQUACHSIM_BATT": "80", "SQUACHSIM_SAYAT": "4:@ENC 9"}, 900, "SOMETIMES IT ISN'T A DIE."),
        ("alert", 40, 40, ["--alert", "6"], {"_EVERY": 2, "_NVS": 1}, 1500, "WHO'S FOLLOWING YOU? THE TRAIL CARD KNOWS."),
        ("alert", 40, 40, ["--alert", "6", "--skin", "9"], {"_EVERY": 2, "_NVS": 1}, 1100, "DRESS IT UP: XP..."),
        ("alert", 40, 40, ["--alert", "6", "--skin", "10"], {"_EVERY": 2, "_NVS": 1}, 1300, "...AQUA, GLASS, AMIGA AND MORE."),
    ],
    # v1.49.0 "Ring Ding Dong", 320x240 doubled: a Blender opener (3D
    # Squachy, a T-Deck showing the emulator's real alert, an AirTag going
    # ding dong; sim/out/ring-3d holds its frames), then RING on the AirTag
    # alert (squachsim-ring from build_ring_sim.sh: SQW_RING=1, as the S3 and
    # C5 boards), the RINGING toast, the T-Deck's POCKET MODE note, and
    # TERMINAL MODE, which now rests between catches.
    "ring-ding-dong": [
        ("_png", 0, 0, [], {"_DIR": "out/ring-3d"}, 900, "DING DONG! WHO'S FOLLOWING WHO?"),
        ("alert", 40, 30, ["--alert", "6"], {"_SIM": "squachsim-ring"}, 1400, "A TRACKER TAGGING ALONG? HIT RING."),
        ("clear", 60, 30, ["--bg", "5"], {"_SIM": "squachsim-ring", "SQUACHSIM_BATT": "80", "SQUACHSIM_TOAST": "RINGING|Listen for a beep"}, 1400, "IT BEEPS. NOW GO FIND IT."),
        ("clear", 60, 30, ["--bg", "10"], {"SQUACHSIM_BATT": "80", "SQUACHSIM_TOAST": "POCKET MODE|Press the trackball to wake"}, 1400, "T-DECK: HOLD THE BALL 2 SECONDS. LIGHTS OUT."),
        ("clear", 60, 40, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "SQUACHSIM_BATT": "80"}, 1600, "TERMINAL MODE NAPS WHEN YOU DO."),
    ],
    # v1.48.0 "Every Breath You Take", on the Tab5's 640x360 (its own screens,
    # squachsim-tab5 from build_tab5_sim.sh: "_SIM" picks the binary): the
    # four HUMAN SENSING pages, then VITALS on the Freenove S3 3.5in (480x320)
    # and SCOPE on the T-Deck Plus's 320x240, letterboxed.
    "every-breath": [
        ("sensing", 60, 40, [], {"_SIM": "squachsim-tab5", "SQUACHSIM_PAGE": "0", "SQUACHSIM_SENSE": "presence"}, 1500, "THE TAB5 SENSES THE ROOM NOW. ITS OWN RADIO."),
        ("sensing", 60, 40, [], {"_SIM": "squachsim-tab5", "SQUACHSIM_PAGE": "1", "SQUACHSIM_SENSE": "motion"}, 1500, "SCOPE: EVERY WIFI PATH ON RADAR."),
        ("sensing", 60, 40, [], {"_SIM": "squachsim-tab5", "SQUACHSIM_PAGE": "2", "SQUACHSIM_SENSE": "clear"}, 1500, "SNEAK: CROSS THE ROOM. DON'T GET CAUGHT."),
        ("sensing", 60, 40, [], {"_SIM": "squachsim-tab5", "SQUACHSIM_PAGE": "3", "SQUACHSIM_SENSE": "presence"}, 1800, "VITALS: SIT STILL. IT COUNTS YOUR BREATHS."),
        ("sensing", 60, 40, [], {"_SIZE": "480x320", "SQUACHSIM_PAGE": "3", "SQUACHSIM_SENSE": "presence"}, 1500, "ON THE FREENOVE S3 BOARDS TOO."),
        ("sensing", 60, 40, [], {"_SIZE": "320x240", "SQUACHSIM_PAGE": "1", "SQUACHSIM_SENSE": "motion"}, 1600, "AND THE T-DECK PLUS. SWIPE FOR PAGES."),
    ],
    # v1.47.0 "You Break it You Bought It", 320x240: MODE's three stops
    # (Squachy, the desk with the X-LARGE clock, TERMINAL MODE, each with the
    # card the button shows), the desk's BIG CARD alert, then Mothman out on
    # FIREFLIES (--pet 7) and his page in the Cryptid Field Guide.
    "you-break-it": [
        ("clear", 60, 40, ["--bg", "5"], {"SQUACHSIM_BATT": "80", "SQUACHSIM_TOAST": "NORMAL MODE|Squachy's back"}, 1400, "NEW: ONE BUTTON, THREE MODES. MEET MODE."),
        ("desk", 30, 40, [], {"SQUACHSIM_EPOCH": "1789396740", "SQUACHSIM_CLOCK": "1,3,0", "SQUACHSIM_TOAST": "DESK MODE|MODE again for terminal"}, 1500, "MODE ONCE: THE DESK. NOW EXTRA LARGE."),
        ("clear", 60, 40, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "SQUACHSIM_BATT": "80", "SQUACHSIM_TOAST": "TERMINAL MODE|MODE again for Squachy"}, 1600, "TWICE: TERMINAL MODE. ALL TOOL, NO MASCOT."),
        ("desk", 30, 40, [], {"SQUACHSIM_EPOCH": "1789396740", "SQUACHSIM_CLOCK": "1,3,0", "SQUACHSIM_DESKALERT": "1", "SQUACH_ALERT": "1"}, 1500, "THE DESK CAN SHOUT NOW. BIG CARD."),
        ("clear", 60, 60, ["--bg", "5", "--pet", "7"], {"SQUACHSIM_BATT": "80"}, 1600, "SOMETHING IN THE TREELINE. HE'S OUT NOW."),
        ("fieldguide", 10, 20, ["--pet", "7"], {}, 1700, "THE CRYPTID FIELD GUIDE. ONE DOWN."),
    ],
    # v1.46.0 "They See Me Rollin", 320x240: the main screen, MY ALERTS with
    # the seeded patrol-car list, a MY ALERT card (--alert 19, MINE) and a
    # LoRaWAN operator's (--alert 18), HUNT after a long run (no bubble
    # leftovers up top), and SYNTHWAVE for the trackball and the AU band.
    "they-see-me-rollin": [
        ("clear", 60, 40, ["--bg", "5"], {"SQUACHSIM_BATT": "80"}, 1400, "THEY SEE ME ROLLIN'. I SEE THEM TOO."),
        ("myalerts", 10, 1, [], {}, 2400, "NEW: MY ALERTS. YOUR OWN WIFI NAMES, * AND ?"),
        ("alert", 40, 40, ["--alert", "19"], {}, 1700, "VEH912? THAT'S A PATROL CAR'S HOTSPOT."),
        ("alert", 40, 40, ["--alert", "18"], {}, 1600, "LORA BOARDS NAME WHOSE LORAWAN IS NEARBY."),
        ("hunt", 1500, 30, [], {}, 1400, "HUNT STOPPED HOARDING SPEECH BUBBLES."),
        ("clear", 60, 40, ["--bg", "10"], {"SQUACHSIM_BATT": "80"}, 1600, "T-DECK TRACKBALL. AUSSIE LORA. ROLL ON."),
    ],
    # v1.45.0 "Skate Better", 320x240: the main screen on FIREFLIES, a deauth
    # flood's alert (--alert 14 DEAUTH) and an AirTag's (--alert 6), the
    # AQUARIUM with the memory the release handed back, TERMINAL MODE (one tap
    # now, no panel), and SYNTHWAVE for the self-review.
    "skate-better": [
        ("clear", 60, 40, ["--bg", "5"], {"SQUACHSIM_BATT": "80"}, 1500, "SKATE BETTER. SAME BOARD, FEWER FALLS."),
        ("alert", 40, 40, ["--alert", "14"], {}, 1500, "DEAUTH FLOODS DON'T SNEAK PAST."),
        ("alert", 40, 40, ["--alert", "6"], {}, 1400, "EVERY CATCH GETS ITS ALERT. EVERY ONE."),
        ("clear", 60, 40, ["--bg", "3"], {"SQUACHSIM_BATT": "80"}, 1500, "9 KB LIGHTER. MORE ROOM FOR THE RADIOS."),
        ("clear", 60, 40, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "SQUACHSIM_BATT": "80"}, 1500, "TERMINAL MODE: ONE TAP. NO LECTURE."),
        ("clear", 60, 40, ["--bg", "10"], {"SQUACHSIM_BATT": "80"}, 1600, "WE PENTESTED OURSELVES. IT FOUND THINGS."),
    ],
    # v1.44.0 "Unbreaking Bad", 320x240: the main screen hearing the room
    # again, SCAN > BLE with its phone labels (the emulator's seeded room,
    # sim/detection_sim.cpp), HUNT asking about a phone's new ID (--pose 2),
    # TERMINAL MODE's battery in the LOG title bar, and Squachy back on the
    # boot screen with TERMINAL MODE on.
    "unbreaking-bad": [
        ("clear", 60, 40, ["--bg", "5"], {"SQUACHSIM_BATT": "80"}, 1500, "SCANS HEAR THE ROOM AGAIN. MY BAD."),
        ("rawscan", 30, 30, [], {}, 1600, "UNNAMED PHONES GET A BEST GUESS."),
        ("hunt", 30, 30, ["--pose", "2"], {}, 1800, "PHONE CHANGED ITS ID? FOLLOW IT."),
        ("clear", 60, 40, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "SQUACHSIM_BATT": "80"}, 1500, "TERMINAL MODE GOT A BATTERY."),
        ("boot", 60, 40, [], {"SQUACHSIM_TERMINAL": "1"}, 1400, "AND SQUACHY STILL WAVES AT BOOT."),
    ],
    # v1.43.0 "When You're Bored Then You're Boring", 320x240: TERMINAL MODE
    # (SQUACHSIM_TERMINAL) on the live log, then sorted by KIND, dBm and
    # DEVICE (SQUACHSIM_TMSORT), then the StickS3 / Cardputer panel.
    # SQUACHSIM_T0 pins the first frame's time so the AIR graph is the same
    # on every render.
    "bored-then-boring": [
        ("clear", 60, 40, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000"}, 1500, "NEW: TERMINAL MODE. SQUACHY CLOCKS OUT."),
        ("clear", 60, 30, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "SQUACHSIM_TMSORT": "1"}, 1400, "TAP A HEADING TO SORT. BY KIND..."),
        ("clear", 60, 30, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "SQUACHSIM_TMSORT": "3"}, 1400, "...BY SIGNAL, CLOSEST ON TOP..."),
        ("clear", 60, 30, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "SQUACHSIM_TMSORT": "2"}, 1400, "...OR A TO Z. TAP AGAIN TO FLIP IT."),
        ("clear", 60, 30, [], {"SQUACHSIM_TERMINAL": "1", "SQUACHSIM_T0": "200000", "_SIZE": "240x135"}, 1600, "ON THE STICKS3 AND CARDPUTER TOO."),
    ],
    # v1.42.0, HUMAN SENSING at the 2.8in's 320x240 (the emulator's pretend
    # radio, sim/sense_cyd_sim.cpp; SQUACHSIM_SENSE picks the room): a still
    # room, someone walking through, someone sitting still, the watch's and
    # the Cardputer's layouts (_SIZE), and a router saying no.
    "breathe-the-pressure": [
        ("sensing", 30, 40, [], {"SQUACHSIM_SENSE": "clear"}, 1400, "NEW: HUMAN SENSING. YOUR WIFI, WATCHING THE ROOM."),
        ("sensing", 30, 50, [], {"SQUACHSIM_SENSE": "motion"}, 1500, "WALK IN. THE ROOM NOTICES."),
        ("sensing", 30, 40, [], {"SQUACHSIM_SENSE": "presence"}, 1500, "SIT STILL. IT STILL KNOWS YOU'RE THERE."),
        ("sensing", 30, 40, [], {"SQUACHSIM_SENSE": "motion", "_SIZE": "240x240"}, 1300, "ON THE WATCH TOO."),
        ("sensing", 30, 40, [], {"SQUACHSIM_SENSE": "presence", "_SIZE": "240x135"}, 1300, "AND THE CARDPUTER. AND THE T-DECK. AND..."),
        ("sensing", 30, 30, [], {"SQUACHSIM_SENSE": "join"}, 1500, "ROUTER SAYS NO? IT WAITS. POLITELY."),
    ],
    # v1.41.0 "Return to Sender", at the T-Deck Plus's 320x240: the LORA page
    # on its DMs tab (--tab 2), the chats' DMs list, a private line typed to
    # YETI on Meshtastic (SQUACHSIM_DMPEER; dots, then its tick), the MeshCore
    # one with JERSEY DVL (SQUACHSIM_DMNET), then the CYD's main screen for
    # the new Waveshare C5 board.
    "return-to-sender": [
        ("lora", 40, 40, ["--tab", "2"], {"SQUACHSIM_LORATX": "1"}, 1500, "THE T-DECK LEARNED TO WHISPER."),
        ("lorachat", 20, 40, ["--tab", "2"], {"SQUACHSIM_LORATX": "1"}, 1500, "DMS: MESHTASTIC AND MESHCORE, ONE LIST."),
        ("lorachat", 20, 80, ["--tab", "2"], {"SQUACHSIM_LORATX": "1", "SQUACHSIM_DMPEER": "3b1c9a00", "SQUACHSIM_LORATYPE": "SAVE ME SOME JERKY|"}, 1700, "TYPE IT. ONLY YETI HEARS IT."),
        ("lorachat", 20, 40, ["--tab", "2"], {"SQUACHSIM_LORATX": "1", "SQUACHSIM_DMPEER": "4e0a7f12", "SQUACHSIM_DMNET": "1"}, 1600, "THE TICK MEANS IT GOT THERE."),
        ("clear", 60, 40, ["--bg", "5"], {"SQUACHSIM_BATT": "80"}, 1400, "NEW BOARD: WAVESHARE C5 2.8 (BETA)"),
    ],
    # v1.40.0 "Wake Me Up Before You Go-Go", 320x240: SNOOZE mid-pick on the
    # alert card (SQUACHSIM_SNOOZE is the step it shows, its bar running out
    # over the capture), the SNOOZED toast it leaves on CLEAR
    # (SQUACHSIM_TOAST), then the T-Deck: Meshtastic names on the LORA page,
    # the chats with a channel picked (SQUACHSIM_LORACH), and LORA SETTINGS.
    "wake-me-up": [
        ("alert", 40, 30, [], {"SQUACHSIM_SNOOZE": "10 MIN"}, 1300, "SNOOZE COUNTS TAPS NOW. ONE TAP: 10 MIN."),
        ("alert", 40, 46, [], {"SQUACHSIM_SNOOZE": "4 HOURS"}, 1300, "FOUR TAPS: FOUR HOURS OF PEACE."),
        ("clear", 40, 40, ["--bg", "5"], {"SQUACHSIM_TOAST": "SNOOZED|This one, for 4 hours", "SQUACHSIM_BATT": "80"}, 1600, "SQUACHY WILL WAKE YOU. LATER."),
        ("lora", 40, 40, [], {"SQUACHSIM_LORATX": "1"}, 1500, "MESHTASTIC FOLKS HAVE NAMES NOW, NOT NUMBERS."),
        ("lorachat", 20, 60, [], {"SQUACHSIM_LORATX": "1", "SQUACHSIM_LORACH": "Yowie", "SQUACHSIM_LORATYPE": "ANYONE SEEN MY LEFT BOOT?"}, 1700, "PICK A CHANNEL. YELL INTO IT."),
        ("lorasettings", 20, 30, [], {}, 1700, "THE T-DECK GOT ITS OWN LORA SETTINGS."),
    ],
    # v1.39.0 "Radar Love", at the T-Deck Plus's 320x240: the LORA page on the
    # emulator's made-up band (sim/lora_sim.cpp: Bluff Creek, cryptids only).
    # A packet lands 0.7 s into every capture, on the open tab's network, so
    # each scene opens with a loud ping on the radar and a new chat line. The
    # Meshtastic tab, the radar, a quiet band (SQUACHSIM_LORAQUIET: nothing
    # for 30 s, so the SPECTRUM twinkles and the meteor has the strip to
    # itself), the MeshCore tab (--tab 1), and a line typed and sent
    # (SQUACHSIM_LORATYPE). SQUACHSIM_LORATX turns LORA TX on, so the compose
    # line reads as it does on a board that can send.
    "radar-love": [
        ("lora", 30, 40, [], {"SQUACHSIM_LORATX": "1"}, 1500, "THE T-DECK GOT A RADIO PAGE. PRESS ENTER."),
        ("lora", 75, 40, [], {"SQUACHSIM_LORATX": "1"}, 1600, "A RADAR THAT ONLY TELLS THE TRUTH"),
        ("lora", 120, 50, [], {"SQUACHSIM_LORAQUIET": "30", "SQUACHSIM_LORATX": "1"}, 1500, "QUIET AIR? IT STILL PUTS ON A SHOW."),
        ("lora", 40, 40, ["--tab", "1"], {"SQUACHSIM_LORATX": "1"}, 1500, "TAP A TAB: MESHTASTIC OR MESHCORE"),
        ("lora", 20, 60, ["--tab", "1"], {"SQUACHSIM_LORATYPE": "WHO TOOK MY TRAIL MIX?"}, 1800, "TYPE. ENTER. THE WHOLE FOREST KNOWS."),
    ],
    # v1.38.0 "Snoop Onto Them", 320x240: an Axon body-cam alert and a gunshot
    # sensor's (--alert picks the kind), M3@ty's bad dance (SQUACHSIM_MEATY=4)
    # and a wave while he talks (=5), the FONTS page with BUBBLES slid to
    # HUGE and its preview (SQUACHSIM_FONTS digits are MENUS TEXT BUTTONS
    # BUBBLES XP PETS, 0-4 around 2; FONTPREVIEW 3 = bubbles), and the main
    # screen saying a line in that bubble, under the tiles.
    "snoop-onto-them": [
        ("alert", 40, 30, ["--alert", "2"], {}, 1800, "AXON BODY CAMS, NOW HEARD OVER BLUETOOTH."),
        ("alert", 40, 30, ["--alert", "5"], {}, 1800, "GUNSHOT SENSORS: RAVEN, AND NOW SHOTSPOTTER."),
        ("clear", 40, 110, ["--noseed", "--bg", "7", "--pet", "6"], {"SQUACHSIM_MEATY": "4", "SQUACHSIM_BATT": "80"}, 1500, "M3@TY GREW ARMS. NOBODY ASKED HIM TO."),
        ("clear", 40, 60, ["--noseed", "--bg", "7", "--pet", "6"], {"SQUACHSIM_MEATY": "5", "SQUACHSIM_BATT": "80"}, 1500, "ONLY WHEN HE NEEDS THEM."),
        ("settings", 10, 14, ["--scroll", "0"], {"SQUACHSIM_PAGE": "5", "SQUACHSIM_FONTS": "222322", "SQUACHSIM_FONTPREVIEW": "3"}, 1900, "APPEARANCE > FONTS. SLIDE UNTIL YOU CAN READ IT."),
        ("clear", 40, 50, ["--bg", "5"], {"SQUACHSIM_FONTS": "222322", "SQUACHSIM_SAY": "Is this big enough for you?", "SQUACHSIM_BATT": "80"}, 1800, "BIGGER BUBBLES. AND UNDER THE TILES NOW."),
    ],
    # v1.37.0 "Video Killed the Radio Star", 320x240: the igloo crossing SNOWFALL with two
    # eyes in its door, then M3@ty out beside Squachy (--pet 6) talking, eating
    # a catch (SQUACHSIM_CLIPCATCH drops one in), the hot dog (SQUACHSIM_MEATY=1),
    # a throw hard enough to split him in three, and the igloo hide (=0).
    "video-killed-the-radio-star": [
        ("clear", 105, 70, ["--noseed", "--bg", "7"], {"SQUACHSIM_BATT": "80"}, 1500, "SOMEBODY LIVES IN THAT IGLOO. KNOCK THREE TIMES."),
        ("clear", 40, 90, ["--noseed", "--bg", "7", "--pet", "6"], {"SQUACHSIM_BATT": "80"}, 1500, "MEET M3@TY. HE'S HELPING. YOU JUST CAN'T TELL YET."),
        ("clear", 40, 80, ["--noseed", "--bg", "0", "--pet", "6"], {"SQUACHSIM_CLIPCATCH": "0"}, 1500, "HE EATS EVERY CATCH. PLEASE STOP EATING THE EVIDENCE."),
        ("clear", 40, 90, ["--noseed", "--bg", "5", "--pet", "6"], {"SQUACHSIM_MEATY": "1"}, 1300, "YOU WANNA SEE A HOT DOG? HE CAN DO A HOT DOG."),
        ("clear", 40, 100, ["--noseed", "--bg", "5", "--pet", "6"], {"SQUACHSIM_THROW": "c:-1:0:-150:-120"}, 1800, "THROW HIM. OKAY, NOW THERE'S THREE OF HIM."),
        ("clear", 40, 80, ["--noseed", "--bg", "7", "--pet", "6"], {"SQUACHSIM_MEATY": "0"}, 1500, "SCARE HIM AND HE'S AN IGLOO. NOBODY'S HOME."),
    ],
    # v1.36.0 "Highway to the Danger Zone", at the Marauder V8's 320x240: the
    # GPS fix on the main screen over SYNTHWAVE (--gps feeds the sample's
    # fix, at a Sydney Harbour landmark; the battery lamp at its new double
    # size), DIAGNOSTICS mid-drive (--gps fills the wardrive lines), then the
    # yeti: tapped into the disco (SQUACHSIM_YETI=0), the floss (=1), and
    # thrown mid-disco (SQUACHSIM_YETI brings him on first), landing "OOF."
    # and stomping off "NOT TOY."
    "highway-to-the-danger-zone": [
        ("clear", 40, 50, ["--noseed", "--bg", "10", "--gps"], {"SQUACHSIM_BATT": "80"}, 1500, "NEW BOARD: THE MARAUDER V8. GPS LOCKED."),
        ("diagnostics", 10, 1, ["--gps"], {}, 2300, "WARDRIVE IT. A WIGLE FILE, STRAIGHT TO THE SD CARD."),
        ("clear", 40, 70, ["--noseed", "--bg", "5", "--pet", "2"], {"SQUACHSIM_YETI": "0", "SQUACHSIM_BATT": "80"}, 1300, "TAP THE YETI: SATURDAY NIGHT YETI"),
        ("clear", 40, 70, ["--noseed", "--bg", "5", "--pet", "2"], {"SQUACHSIM_YETI": "1", "SQUACHSIM_BATT": "80"}, 1300, "TAP AGAIN: THE FLOSS"),
        ("clear", 40, 90, ["--noseed", "--bg", "5", "--pet", "2"], {"SQUACHSIM_YETI": "0", "SQUACHSIM_THROW": "c:-1:0:170:-110", "SQUACHSIM_BATT": "80"}, 2000, "THROW HIM. OOF. HE IS NOT A TOY."),
    ],
    # v1.35.0 "Pump Up the Jam", shot on the 3.5in CBD (480x320). A GIF has no
    # sound, so the captions carry it: the SOUND and VOLUME rows
    # (SQUACHSIM_SPEAKER lists them; the emulator has no speaker), then each
    # moment that makes a noise -- a throw and its landing, C1iPPY thrown, a
    # catch popping toast, a visitor walking in, the cable going in -- then
    # BRIGHT's new buttons and the POWER OFF note (SQUACHSIM_POWEROFF).
    "pump-up-the-jam": [
        ("settings", 10, 14, ["--scroll", "0"], {"SQUACHSIM_SPEAKER": "1"}, 1900, "SQUACHY GOT A SPEAKER. IT STARTS AT 25%. TRUST US."),
        ("clear", 40, 70, ["--noseed", "--bg", "5"], {"SQUACHSIM_THROW": "s:200:190:330:150", "SQUACHSIM_BATT": "80"}, 1300, "THROW HIM: WHEEE... SPLAT."),
        ("clear", 30, 60, ["--noseed", "--bg", "5", "--pet", "3"], {"SQUACHSIM_THROW": "c:-1:0:-220:-120", "SQUACHSIM_BATT": "80"}, 1300, "C1IPPY GOES BOING"),
        ("clear", 10, 64, ["--noseed", "--bg", "2", "--pet", "4"], {"SQUACHSIM_CLIPCATCH": "1", "SQUACHSIM_BATT": "80"}, 1300, "A CATCH: THE TOASTER GOES PTOING"),
        ("clear", 4, 60, ["--noseed", "--bg", "10", "--peer", "2", "--peername", "YETI"], {"SQUACHSIM_BATT": "80"}, 1300, "A VISITOR WALKS IN: YOO-HOO!"),
        ("clear", 40, 45, ["--noseed", "--bg", "5"], {"SQUACHSIM_BATT": "54c"}, 1300, "PLUG IN: POWER UP!"),
        ("settings", 10, 12, ["--scroll", "6"], {"SQUACHSIM_PAGE": "1"}, 1600, "BRIGHT GOT REAL - AND + BUTTONS"),
        ("clear", 20, 24, ["--noseed", "--bg", "5"], {"SQUACHSIM_POWEROFF": "1", "SQUACHSIM_BATT": "80"}, 1900, "HOLD BOOT THREE SECONDS: LIGHTS OUT"),
    ],
    # v1.34.0 "Lava Lamp", shot on the 3.5in CBD (480x320): the battery lamp
    # (SQUACHSIM_BATT gives the emulator a cell: 54, 54c on the cable, 6 nearly
    # flat), the big text on the SquachMesh warning and the alert, a visitor at
    # the new size, C1iPPY hopping across when Squachy reaches the edge
    # (SQUACHSIM_WANDERAT starts the wander in the warm-up, so the capture
    # opens just before the swap), and his bold balloon after he is thrown.
    "lava-lamp": [
        ("clear", 40, 45, ["--noseed", "--bg", "5"], {"SQUACHSIM_BATT": "54"}, 1300, "YOUR BATTERY IS A LAVA LAMP NOW"),
        ("clear", 40, 50, ["--noseed", "--bg", "5"], {"SQUACHSIM_BATT": "54c"}, 1300, "PLUG IN: BUBBLES AND A RAINBOW"),
        ("clear", 40, 40, ["--noseed", "--bg", "5"], {"SQUACHSIM_BATT": "6"}, 1300, "NEARLY FLAT: A DYING BULB"),
        ("meshwarn", 10, 1, [], {}, 2200, "BIG TEXT ON THE 3.5 INCH"),
        ("alert", 40, 1, [], {}, 2000, "AND IGNORE, IN BOLD"),
        ("clear", 90, 40, ["--noseed", "--bg", "10", "--peer", "2", "--peername", "YETI"], {"SQUACHSIM_BATT": "80"}, 1300, "VISITORS STAND BIGGER"),
        ("clear", 200, 36, ["--noseed", "--bg", "5", "--pet", "3"], {"SQUACHSIM_WANDER": "1", "SQUACHSIM_WANDERAT": "0", "SQUACHSIM_BATT": "80"}, 1300, "PETS HOP. NO MORE TELEPORTING."),
        ("clear", 30, 88, ["--noseed", "--bg", "5", "--pet", "3"], {"SQUACHSIM_THROW": "c:-1:0:-220:-120", "SQUACHSIM_BATT": "80"}, 2200, "THROW C1IPPY. HE HAS NOTES. IN BOLD."),
    ],
    # v1.33.0 "Doin Time": the arrest (SQUACHSIM_JAIL=1 runs the sirens and
    # the ball drop from frame 0), the sentence in STRIPES with the ball
    # talking (=2 is already serving), a throw the chain stops short, the
    # clock over the ball once he has said his piece (~6.6 s in), the ball
    # kept as a pet (--pet 5; his first line is due six seconds in), the
    # Settings row, and the flash that came back.
    "doin-time": [
        ("clear", 4, 60, ["--noseed", "--bg", "8", "--pet", "4"], {"SQUACHSIM_JAIL": "1"}, 1500, "TEN PET THROWS IN A MINUTE. SIRENS."),
        ("clear", 20, 60, ["--noseed", "--bg", "8", "--pet", "4"], {"SQUACHSIM_JAIL": "2"}, 1600, "TEN MINUTES IN STRIPES, CHAINED TO A CRITIC"),
        ("clear", 40, 70, ["--noseed", "--bg", "5", "--pet", "4"], {"SQUACHSIM_JAIL": "2", "SQUACHSIM_THROW": "s:160:150:120:30"}, 1500, "THROW HIM ANYWAY. THE CHAIN HAS OPINIONS."),
        ("clear", 200, 50, ["--noseed", "--bg", "8", "--pet", "4"], {"SQUACHSIM_JAIL": "2"}, 1500, "THE CLOCK HANGS OVER THE BALL"),
        ("clear", 175, 70, ["--noseed", "--bg", "5", "--pet", "5"], {}, 1600, "SERVE IT ALL AND YOU CAN KEEP HIM"),
        ("settings", 10, 16, ["--pet", "5", "--scroll", "3"], {"SQUACHSIM_PAGE": "1"}, 1300, "SETTINGS > PET > BALL & CHAIN"),
        ("clear", 100, 40, ["--bg", "2", "--pet", "3"], {}, 1600, "AND 70 KB OF FLASH BACK. NOBODY NOTICED."),
    ],
    # v1.32.0 "Put On Your Brave Face": T0@$TY on the TOASTERS background he
    # is earned on (--pet 4 unlocks him; his first tip is due eight seconds
    # in), a catch popping toast that Squachy eats (SQUACHSIM_CLIPCATCH goes
    # to whichever pet is out), a hard throw that lands him on his back at
    # Squachy's feet, C1iPPY's new landing lines, the reworked counter
    # buttons, and the StickS3 taking a third row.
    "brave-face": [
        ("clear", 112, 44, ["--noseed", "--bg", "2", "--pet", "4"], {}, 1500, "TAP ONE FLYING TOASTER THREE TIMES. MEET T0@$TY."),
        ("clear", 10, 64, ["--noseed", "--bg", "0", "--pet", "4"], {"SQUACHSIM_CLIPCATCH": "1"}, 1500, "EVERY CATCH POPS TOAST. SQUACHY EATS IT."),
        ("clear", 30, 70, ["--noseed", "--bg", "8", "--pet", "4"], {"SQUACHSIM_THROW": "c:-1:0:-150:-90"}, 1500, "THROW HIM. HE LANDS LIKE A TOASTER."),
        ("clear", 30, 60, ["--noseed", "--bg", "2", "--pet", "3"], {"SQUACHSIM_THROW": "c:-1:0:-120:-70"}, 1400, "A DOZEN NEW LANDING LINES EACH. THEY COUNT, TOO."),
        ("clear", 6, 40, ["--bg", "5", "--pet", "4"], {}, 1400, "THE BUTTONS: BLACK LETTERS WITH ROOM TO BREATHE"),
        ("clear", 60, 30, ["--bg", "5", "--pet", "4"], {"_SIZE": "240x135"}, 1600, "THE STICK BORROWS A THIRD ROW ON A BUSY DAY"),
    ],
    # v1.31.0 "Need Help?": C1iPPY (earned at ten catches) and his first tip
    # (due six seconds in), the keyboard shortcut that also unlocks him, Squachy thrown (SQUACHSIM_THROW holds him for
    # the hold time, then flings), C1iPPY thrown, and the counters as XP
    # taskbar buttons with the seeded catches in range.
    "need-help": [
        ("clear", 185, 44, ["--noseed", "--bg", "0", "--pet", "3"], {}, 1500, "CATCH TEN THINGS. MEET C1iPPY."),
        ("phone", 0, 24, [], {}, 1400, "OR BACKSPACE TEN TIMES. HE NOTICES."),
        ("clear", 120, 40, ["--noseed", "--bg", "4", "--pet", "3"], {"SQUACHSIM_CLIPCATCH": "1"}, 1400, "EVERY CATCH GETS HIS EXPERT OPINION"),
        ("clear", 120, 76, ["--noseed", "--bg", "2", "--pet", "3"], {"SQUACHSIM_THROW": "s:160:120:250:40"}, 1300, "PICK SQUACHY UP. FLING. HE'LL ALLOW IT."),
        ("clear", 120, 62, ["--noseed", "--bg", "2", "--pet", "3"], {"SQUACHSIM_THROW": "c:-1:0:-120:-70"}, 1400, "C1iPPY BOUNCES BETTER. HE'S WIRE."),
        ("clear", 6, 44, ["--bg", "5", "--pet", "3"], {}, 1400, "NEARBY RETIRED. TASKBAR HIRED. NEW ONES FLASH."),
        ("settings", 10, 16, ["--scroll", "5"], {"SQUACHSIM_PAGE": "1"}, 1300, "MISS THE OLD LOOK? APPEARANCE > DETECTIONS"),
        ("clear", 200, 24, ["--bg", "5", "--pet", "3"], {"SQUACHSIM_CLASSIC": "1"}, 1300, "CLASSIC BRINGS NEARBY BACK"),
        ("clear", 40, 40, ["--noseed", "--bg", "1", "--pet", "3"], {"SQUACHSIM_HEADSUP": "1|NESSIE"}, 1600, "SQUAD HEADS-UP: A FLOCK NEAR A FRIEND? YOU KNOW."),
        ("clear", 100, 30, ["--bg", "0", "--pet", "3"], {"_SIZE": "240x135"}, 1300, "NEW BOARD: M5STACK STICKS3 (BETA)"),
        ("clear", 100, 30, ["--bg", "6", "--pet", "3"], {"_SIZE": "240x135"}, 1600, "AND THE M5STACK CARDPUTER ADV (BETA)"),
    ],
    # v1.30.0 "No Spoon": the red glyph that falls in the DIGITAL rain now and
    # then (picked ~1100 steps in, column 5, so the tap lands on it ~25 steps
    # later), the TH3 0N3 it earns, his red lenses with something serious
    # seeded nearby, bullet time and the duck (the second bullet, ~19 s in,
    # clear of --outfit's six-second party shimmer), a pill, the spoon, and
    # the payphone answering for him.
    "no-spoon": [
        ("clear", 1095, 22, ["--noseed", "--bg", "0"], {}, 1500, "ONE GLYPH IN THE RAIN FALLS RED..."),
        ("clear", 1117, 40, ["--noseed", "--bg", "0", "--tap", "1125:29:93"], {}, 1800, "TAP IT"),
        ("clear", 260, 40, ["--noseed", "--bg", "0", "--outfit", "18"], {}, 1500, "TH3 0N3"),
        ("clear", 260, 30, ["--bg", "0", "--outfit", "18"], {}, 1600, "SOMETHING SERIOUS NEARBY? THE CODE RUNS RED"),
        ("clear", 572, 52, ["--noseed", "--bg", "0", "--outfit", "18", "--tap", "586:160:110"], {}, 1500, "BULLET TIME. TAP HIM AND HE DUCKS"),
        ("clear", 260, 40, ["--noseed", "--bg", "0", "--outfit", "18", "--tap", "268:144:66"], {}, 1500, "TAP A LENS. RED OR BLUE?"),
        ("clear", 260, 40, ["--noseed", "--bg", "0", "--outfit", "18"], {"SQUACHSIM_GRAB": "160:70"}, 1500, "PICK HIM UP. THERE IS NO SPOON."),
        ("phone", 0, 50, ["--outfit", "18"], {}, 1600, "AND THE PAYPHONE RINGS FOR HIM"),
    ],
    # v1.29.0 "What Reeks": the FIRE owl's new line and the tap that answers
    # it (the clock is millis from boot, so ~910 frames in is his third quip
    # slot, the one he asks in), the SHAMBLER it earns, a Legend visiting in
    # his own aura, SQUAD's SEND, NEARBY keeping quiet about your own things,
    # and the C5's faster screen.
    "what-reeks": [
        ("clear", 915, 30, ["--noseed", "--bg", "6"], {}, 1600, "THE OWL ON THE CAMPFIRE HAS A QUESTION"),
        ("clear", 945, 60, ["--noseed", "--bg", "6", "--tap", "935:33:68"], {}, 1800, "TAP HIM WHILE HE ASKS"),
        ("clear", 260, 40, ["--noseed", "--bg", "6", "--outfit", "17"], {}, 1600, "MEET THE SHAMBLER"),
        ("clear", 260, 40, ["--noseed", "--bg", "1", "--outfit", "17"], {"SQUACHSIM_LEGEND": "1"}, 1500, "FLIES INCLUDED. AURA OPTIONAL."),
        ("clear", 400, 36, ["--noseed", "--bg", "2", "--peer", "16", "--peername", "NESSIE"], {"SQUACHSIM_PEERAURA": "1"}, 1600, "LEGENDS VISIT IN THEIR AURA NOW"),
        ("squad", 30, 12, ["--pose", "1"], {}, 1500, "SQUAD GOT A SEND BUTTON"),
        ("clear", 120, 24, ["--bg", "2"], {"SQUACHSIM_SNOOZEALL": "1"}, 1700, "YOUR OWN STUFF STOPS SHOUTING NEARBY"),
        ("clear", 200, 30, ["--noseed", "--bg", "3"], {}, 1600, "AND THE C5 DRAWS TWICE AS FAST"),
    ],
    # v1.28.0 "Over 9000": the scouter unlock (a tap on his shades with the
    # aura lit, which --tap lands on him), the outfit it earns, and the tank
    # redrawn in whole numbers. The C5 is a chip, not a screen, so it gets a
    # caption. SQUACHSIM_LEGEND lights the aura without the catches.
    "over-9000": [
        ("clear", 260, 30, ["--noseed", "--bg", "5"], {"SQUACHSIM_LEGEND": "1"}, 1500, "A LEGEND. THOSE SHADES READ MORE THAN LIGHT..."),
        ("clear", 30, 104, ["--noseed", "--bg", "5", "--tap", "40:160:88"], {"SQUACHSIM_LEGEND": "1"}, 1800, "TAP THEM. HOLD STILL. READING..."),
        ("clear", 260, 36, ["--noseed", "--bg", "1", "--outfit", "16"], {"SQUACHSIM_LEGEND": "1"}, 1600, "OVER 9000. OBVIOUSLY."),
        ("clear", 260, 36, ["--noseed", "--bg", "8", "--outfit", "16"], {}, 1400, "GOLD HAIR, TORN SLEEVE, STATIC. IT'S A LOOK."),
        ("clear", 200, 36, ["--noseed", "--bg", "3"], {}, 1600, "THE TANK DRAWS IN WHOLE NUMBERS NOW. SAME FISH."),
        ("clear", 200, 30, ["--noseed", "--bg", "7"], {}, 1800, "AND A NEW CHIP: THE ESP32-C5. FIRST RISC-V BOARD."),
    ],
    # v1.27.0 "Power-Up": the Legend's aura replaces the top hat, and the
    # YZZERD wizard, unlocked by tapping XYZZY on the TERMINAL background.
    # SQUACHSIM_LEGEND wears the Legend look without the catches; the
    # SQUACHSIM_XYZZY scenes keep the word up and tap it three times.
    "power-up": [
        ("clear", 260, 36, ["--noseed", "--bg", "5"], {"SQUACHSIM_LEGEND": "1"}, 1500, "500 CATCHES USED TO GET YOU A TOP HAT"),
        ("clear", 260, 36, ["--noseed", "--bg", "8"], {"SQUACHSIM_LEGEND": "1"}, 1500, "NOW YOU GET THIS"),
        ("clear", 40, 24, ["--noseed", "--bg", "4"], {"SQUACHSIM_XYZZY": "1"}, 1200, "SOMETHING KEEPS TYPING ON THE TERMINAL..."),
        ("clear", 400, 30, ["--noseed", "--bg", "4", "--tap", "40:64:80", "--tap", "200:256:80", "--tap", "380:64:80"],
         {"SQUACHSIM_XYZZY": "1"}, 1500, "TAP IT THREE TIMES. SOMETHING HAPPENS."),
        ("clear", 260, 36, ["--noseed", "--bg", "4", "--outfit", "15"], {}, 1500, "MEET YZZERD"),
        ("clear", 260, 36, ["--noseed", "--bg", "1", "--outfit", "15"], {"SQUACHSIM_LEGEND": "1"}, 1600, "A LEGENDARY WIZARD. ON FIRE. ON PURPOSE."),
        ("settings", 10, 14, ["--scroll", "0"], {"SQUACHSIM_PAGE": "1", "SQUACHSIM_LEGEND": "1"}, 1600, "SETTINGS > APPEARANCE > AURA"),
    ],
    # v1.26.0 "Off the Grid": LoRa on the watches (not something the emulator
    # can draw: it is not the watch build and has no LoRa radio), so the clip
    # shows what IS on every screen: PRIVACY MODE, the same LOG before and
    # after, an alert under it, and its row on the SYSTEM page.
    "off-the-grid": [
        ("clear", 200, 30, ["--noseed", "--bg", "8"], {}, 1500, "SQUACHY GREW A THIRD EAR: LORA, ON THE WATCHES"),
        ("log", 20, 20, [], {}, 1700, "FILMING? YOUR LOG LOOKS LIKE THIS..."),
        ("log", 20, 20, [], {"SQUACHSIM_PRIVACY": "1"}, 2200, "...PRIVACY MODE MAKES IT THIS"),
        ("alert", 40, 30, [], {"SQUACHSIM_PRIVACY": "1"}, 1800, "SAME ALERT. NOBODY'S NAME ON IT."),
        ("settings", 10, 14, ["--scroll", "0"], {"SQUACHSIM_PAGE": "2", "SQUACHSIM_PRIVACY": "1"}, 1800, "SETTINGS > SYSTEM > PRIVACY MODE"),
    ],
    # v1.25.0 "Trailhead": wardriving on the T-Watch S3 Plus, which the
    # emulator cannot show (it is not the watch build), so Squachy sets off
    # and the notes carry the watch. Then the two things that ARE on screen:
    # the status light's new bottom steps, and headings that no longer fold.
    "trailhead": [
        ("clear", 200, 36, ["--noseed", "--bg", "7"], {}, 1500, "SQUACHY IS GOING WARDRIVING"),
        ("clear", 200, 30, ["--noseed", "--bg", "1"], {}, 1500, "EVERY NETWORK HE HEARS, AND WHERE"),
        ("light", 10, 14, [], {"SQUACHSIM_LTBRIGHT": "1"}, 1500, "THE STATUS LIGHT GOES DIMMER NOW"),
        ("settings", 10, 14, ["--scroll", "0"], {}, 1500, "SETTINGS STOPPED FOLDING UP ON YOU"),
    ],
    # v1.24.1 "Ghost Town": a hotfix with nothing new on screen -- the fix is
    # the absence of phantom FLOCK rows, so the clip is the log as it should
    # read, and Squachy at rest.
    "ghost-town": [
        ("log", 20, 30, [], {}, 1800, "NO MORE PHANTOM FLOCKS"),
        ("clear", 200, 30, ["--noseed", "--bg", "3"], {}, 1800, "SAME SQUACHY. FEWER GHOSTS."),
    ],
    # v1.24.0 "Look Up": drones are really detected now (the page is the
    # emulator's seeded aircraft, decoded), ignored devices wear a tag, and
    # eighteen more time zones, shown on the zone card.
    "look-up": [
        ("log", 20, 40, ["--info", "7"], {}, 1800, "REAL DRONES SHOW UP NOW. PILOT INCLUDED."),
        ("log", 20, 30, [], {}, 1400, "IGNORED DEVICES WEAR A TAG NOW"),
        ("zonecard", 30, 20, [], {"SQUACHSIM_ZONE": "33"}, 1100, "18 MORE TIME ZONES. HELLO, BANGKOK."),
        ("zonecard", 30, 20, [], {"SQUACHSIM_ZONE": "26"}, 1100, "HELLO, JOHANNESBURG."),
        ("zonecard", 30, 20, [], {"SQUACHSIM_ZONE": "35"}, 1400, "HELLO, SEOUL."),
    ],
    # v1.23.0 "Locked On": the new watch-list alert. One scene per line
    # Squachy says (they change every 7 s), each started a little after its
    # line so the bubble has typed out and the sweep has come round.
    "locked-on": [
        ("watchalert", 20,  60, [], {}, 1200, "SOMETHING ON YOUR WATCH LIST IS BACK"),
        ("watchalert", 250, 50, [], {}, 1200, "THE NEARER THE MIDDLE, THE NEARER TO YOU"),
        ("watchalert", 460, 50, [], {}, 1600, "AND IT WAITS UNTIL YOU TAP. NO RUSH."),
    ],
    # v1.22.0 "Costume Drama": the wardrobe, redrawn. One outfit a scene on
    # CLEAR, long enough for each one's moving part (the propeller, the
    # headband, the blinking chest lights) to do its thing. Warm-up 200 so
    # the "every outfit unlocked" bubble --outfit brings with it has gone.
    "costume-drama": [
        ("clear", 200, 16, ["--outfit", "1",  "--noseed", "--bg", "3"],  {}, 800, "THE TANOOKI SUIT. THE WHOLE SUIT."),
        ("clear", 200, 16, ["--outfit", "3",  "--noseed", "--bg", "4"],  {}, 800, "TINFOIL HAT NOW HAS A PROPELLER. FOR SCIENCE."),
        ("clear", 200, 16, ["--outfit", "4",  "--noseed", "--bg", "10"], {}, 800, "THE NINJA IS VISIBLE NOW. BAD NINJA."),
        ("clear", 200, 16, ["--outfit", "5",  "--noseed", "--bg", "8"],  {}, 800, "THE S IS FOR SQUACHY. LAWYERS, RELAX."),
        ("clear", 200, 16, ["--outfit", "6",  "--noseed", "--bg", "5"],  {}, 700, "TALL BRO. SAME, BUT TALLER."),
        ("clear", 200, 16, ["--outfit", "7",  "--noseed", "--bg", "1"],  {}, 800, "THE SPACE SUIT HAS ARMS NOW"),
        ("clear", 200, 16, ["--outfit", "8",  "--noseed", "--bg", "0"],  {}, 700, "GOTTA DETECT FAST"),
        ("clear", 200, 16, ["--outfit", "9",  "--noseed", "--bg", "3"],  {}, 800, "A PIRATE HAT, NOT A TENT"),
        ("clear", 200, 16, ["--outfit", "10", "--noseed", "--bg", "6"],  {}, 800, "THE WOLF PELT GREW PAWS"),
        ("clear", 200, 16, ["--outfit", "11", "--noseed", "--bg", "2"],  {}, 800, "CHROME WING IS ACTUALLY CHROME"),
        ("clear", 200, 16, ["--outfit", "12", "--noseed", "--bg", "1"],  {}, 900, "THE VOID BLINKS BACK"),
    ],
    # v1.21.0 "All Ears": the watch hears again, the buzz grew up, and the
    # watch rows got a page. Shot on the watch's 240x240 like v1.20.0's; the
    # emulator is not the watch build, so the page itself is the notes' to
    # describe and the captions carry the story.
    "all-ears": [
        ("clear",  60, 36, ["--noseed", "--bg", "7"],  {}, 1600, "HE HEARS AGAIN. EVERY BOOT. WE CHECKED."),
        ("alert",  30, 16, [],                          {}, 1600, "THE BUZZ GREW A BACKBONE. MED BY DEFAULT."),
        ("clear",  60, 36, ["--noseed", "--bg", "10"], {}, 1500, "WORN ALL DAY. NOT ONE DEAF MINUTE."),
    ],
    # v1.20.0 "SquachWatch^2": he moves onto a wrist. Shot on the T-Watch S3's
    # own 240x240 panel (see CLIP_SIZE). The emulator is not the watch build,
    # so the corner clock and the WATCH settings are the notes' to describe.
    "squachwatch-squared": [
        ("clear",  60, 36, ["--noseed", "--bg", "7"],                                  {}, 1500, "SQUACHWATCH. ON A WATCH."),
        ("clear",  60, 36, ["--peer", "3", "--peername", "POOTS", "--noseed", "--bg", "6"], {}, 1600, "SQUAD VISITS STAY PUT NOW"),
        ("clear", 716, 32, ["--showoff", "--noseed", "--bg", "10"],                    {},  900, "240 BY 240. HE FITS. MOSTLY."),
    ],
    # v1.19.1 "Crash Override": the WiFi update that finishes, the label he
    # reads now, and the shark suit that survives a visit.
    "crash-override": [
        ("sysprops", 20, 24, ["--tab", "0"],                                                  {}, 1500, "THE WIFI UPDATE FINISHES NOW. ALL OF IT."),
        ("sysprops", 20, 24, ["--tab", "0"],                                                  {}, 1500, "ON 1.13 TO 1.19? DO THIS ONE BY USB OR BLUETOOTH"),
        ("clear",    60, 36, ["--peer", "14", "--peername", "STOMPY", "--noseed", "--bg", "6"], {}, 1500, "THE SHARK SUIT SURVIVES THE TRIP"),
    ],
    # v1.19.0 "Neighbourhood Watch": the regulars, the nemesis, what he
    # notices, the seven moves, the shark. The moves come from SHOW OFF: the
    # emulator runs it at half tempo, so a step is ~34 frames from frame 204.
    "neighbourhood-watch": [
        ("clear", 716, 32, ["--showoff", "--noseed", "--bg", "6"],  {},  700, "HE HEARD SOMETHING. HE ALWAYS HEARS SOMETHING."),
        ("clear", 750, 30, ["--showoff", "--noseed", "--bg", "6"],  {},  700, "HE TRIPS OVER NOTHING. DON'T MENTION IT."),
        ("clear", 922, 34, ["--showoff", "--noseed", "--bg", "6"],  {},  900, "FLICK HIM. GO ON. HE WALKS BACK. SLOWLY."),
        ("log",    20, 24, [],                                       {}, 1500, "THE RING YOU PASS EVERY DAY IS CALLED VERN NOW"),
        ("dex",    20, 24, ["--pose", "6", "--bg", "4"],             {}, 1500, "THE ONE YOU CATCH MOST IS HIS NEMESIS"),
        ("clear",  60, 36, ["--outfit", "14", "--noseed", "--bg", "10"], {}, 1300, "THE SHARK GOT AN OUTLINE. AND NOSTRILS."),
    ],
    # v1.18.0 "Field Guide": the SQUACHY-DEX, the LOG showing each device once,
    # and the tap that has to be quick.
    "field-guide": [
        ("dex",      20, 30, ["--pose", "0", "--bg", "4"], {}, 1300, "SEVENTEEN CRYPTIDS. SQUACHY HAS A BINDER."),
        ("dex",      20, 30, ["--pose", "6", "--bg", "4"], {}, 1600, "EVERY CATCH GETS A CARD. LORE INCLUDED."),
        ("dex",      20, 30, ["--pose", "5", "--bg", "4"], {}, 1500, "NOT CAUGHT? YOU GET A HINT AND A SILHOUETTE"),
        ("log",      20, 30, [],                            {}, 1300, "THE LOG SHOWS EACH DEVICE ONCE. FINALLY."),
        ("settings", 10, 24, ["--scroll", "0"],             {}, 1300, "AND A SLOW THUMB IS NOT A TAP ANY MORE"),
    ],
    # v1.17.0 "Hold Still": touch calibration, done over. The touchcal screen
    # is the real flow played by a scripted finger (see main_sim.cpp), and
    # --frames there skips into it rather than warming an animation up.
    "hold-still": [
        ("touchcal",   0, 16, [],            {},  900, "SQUACHY WANTS TO KNOW WHERE YOUR FINGER IS"),
        ("touchcal",  16, 62, [],            {},  500, "FIVE TARGETS. NONE HIDING UNDER YOUR CASE"),
        ("touchcal", 104, 44, [],            {},  500, "HOLD ONE SECOND. NOT FOREVER. ONE."),
        ("touchcal", 150, 38, [],            {}, 1200, "THEN IT GRADES ITS OWN HOMEWORK"),
        ("clear",     60, 40, ["--bg", "4"], {}, 1400, "PORTRAIT TOUCH: FINALLY NOT HAUNTED"),
    ],
    # v1.14.0 "Stoop Kid": what changed, in the order it matters to a viewer.
    "stoop-kid": [
        ("clear",    60, 36, ["--bg", "4"],            {},  700, "TEXT DRAWS SIX TIMES FASTER"),
        ("clear",    60, 36, ["--bg", "0"],            {},  700, "15 TO 21 FPS ON THE MAIN SCREEN"),
        ("alert",    30, 16, ["--lastfree"],           {}, 1900, "AUTO SNOOZE: FIVE ALERTS, THEN IT HAS TO COME CLOSER"),
        ("alert",    30, 16, ["--first", "--night"],   {}, 1500, "TWO BANNERS THAT NEVER DREW, DRAWING"),
        ("settings", 10, 12, ["--scroll", "0"],        {}, 1500, "SETTINGS > BEHAVIOR > AUTO SNOOZE"),
        ("log",      20, list(range(0, 13)), [],       {}, 1300, "EVERY LIST STOPS AT THE BOTTOM NOW"),
    ],
    # v1.16.1 "Good Company": the pet was standing on the wrong Squachy, and
    # the 3.5" reached the flasher's picker without reaching its files.
    "good-company": [
        ("clear", 400, 44, ["--peer", "2", "--peername", "GUEST", "--pet", "1"], {},  900, "A VISITOR, AND THE PET THAT FOLLOWED THE WRONG ONE"),
        ("clear", 460, 44, ["--peer", "2", "--peername", "GUEST", "--pet", "1"], {},  900, "IT RIDES ITS OWN SQUACHY'S BOUNCE AGAIN"),
        ("boot",   20, 22, [],                 {}, 1500, "AND THE 3.5 INCH IS ON THE FLASHER FOR REAL"),
    ],
    # v1.16.0 "The Big Screen": the 3.5" ships, and it is the screen itself
    # that is the news -- so the clip is shot on it.
    "the-big-screen": [
        ("boot",     20, 24, [],                        {}, 1200, "THE 3.5 INCH SHIPS, AS A BETA"),
        ("clear",    60, 40, ["--bg", "5"],             {},  900, "IT STOPPED CRASHING: A WRITE 76KB PAST THE BUFFER"),
        ("settings", 10, 14, ["--scroll", "0"],         {}, 1500, "MENUS ARE BUFFERED NOW, AND SEND NOTHING AT ALL"),
        ("alert",    20, 20, [],                        {}, 1500, "AND EVERYTHING USES THE SCREEN IT HAS"),
    ],
    # v1.15.0 "Blast Processing": the frame rate, and the mascot keeping his
    # pace in spite of it. The row-skipping push and the numbers are the
    # board's; the captions carry them.
    "blast-processing": [
        ("clear",    60, 40, ["--bg", "10"],           {},  900, "THIRTY FRAMES A SECOND ON THE 2.8 INCH"),
        ("clear",    60, 40, ["--bg", "3"],            {},  900, "ROWS THAT DID NOT CHANGE ARE NOT SENT"),
        ("settings", 10, 10, ["--scroll", "0"],        {}, 1500, "A MENU SENDS NOTHING AT ALL"),
        ("clear",    60, 46, ["--bg", "4"],            {},  900, "SQUACHY KEEPS HIS OWN PACE: 120 / 70"),
    ],
}

# A clip can be shot on another panel. The emulator takes --size WxH and every
# screen composes itself for whatever it is given, so a release about the 3.5"
# can be SHOWN on the 3.5" instead of described on a 2.8". Zoom comes down to
# 1 there: 480x320 doubled is a 960-pixel GIF, which is more than the notes
# embed at anyway.
CLIP_SIZE = {
    "pump-up-the-jam": (480, 320, 1),
    "lava-lamp":      (480, 320, 1),
    "all-ears":            (240, 240, 2),
    "squachwatch-squared": (240, 240, 2),
    "the-big-screen": (480, 320, 1),
    "good-company":   (480, 320, 1),
    "every-breath":   (640, 360, 1),
}

def clip_geom(clip):
    w, h, z = CLIP_SIZE.get(clip, (W, H, ZOOM))
    return w, h, z

def out_dir(clip):
    return os.path.join(HERE, "out", "show-" + clip)

def gif_path(clip):
    return os.path.join(HERE, "..", "docs", clip + ".gif")

# ---- render ----

def run(cmd, env):
    e = dict(os.environ, SQUACH_EPOCH=EPOCH)
    e.update(env)
    if subprocess.call(cmd, cwd=HERE, env=e, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) != 0:
        sys.exit("render failed: " + " ".join(cmd))

def render(clip):
    cw, ch, _ = clip_geom(clip)
    sim = os.path.join(HERE, "squachsim")
    if not os.path.exists(sim):
        sys.exit("build the emulator first: make -j8 squachsim")
    out = out_dir(clip)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    man = []
    for i, (screen, warm, n, extra, env, hold, caption) in enumerate(CLIPS[clip]):
        if screen == "_png":
            # Frames made elsewhere (a Blender opener): every PNG in "_DIR",
            # a folder under sim/out, in name order, scaled to the clip.
            src = env["_DIR"]
            files = sorted(f for f in os.listdir(os.path.join(HERE, src)) if f.endswith(".png"))
            if not files:
                sys.exit("scene %d: no PNG frames in %s" % (i, src))
            for k, fn in enumerate(files):
                man.append({"png": src + "/" + fn, "ms": MS if k < len(files) - 1 else MS + hold, "caption": caption})
            continue
        if isinstance(n, list):
            # A scroll sweep: one frame per value.
            for k, sc in enumerate(n):
                raw = os.path.join(out, "scene%d_%d.raw" % (i, k))
                run([sim, screen, os.path.join(out, "x.png"), "--frames", str(warm),
                     "--sequence", "1", "--raw", raw, "--scroll", str(sc),
                     "--size", "%dx%d" % (cw, ch)] + extra, env)
                if os.path.getsize(raw) != cw * ch * 3:
                    sys.exit("scene %d/%d: bad frame size" % (i, k))
                last = (k == len(n) - 1)
                man.append({"raw": os.path.basename(raw), "index": 0,
                            "ms": (MS * 2) if not last else MS + hold, "caption": caption})
            continue
        raw = os.path.join(out, "scene%d.raw" % i)
        # A scene can be shot on another panel ("_SIZE": "240x135" in its
        # env, for the StickS3); encode() letterboxes it into the clip.
        env = dict(env)
        sw, sh = cw, ch
        # "_EVERY": keep every Nth captured frame -- 2 plays a long scene at
        # about real time. "_NVS": the scene gets a settings store of its
        # own, fresh, under out/ (the emulator's own store is left alone).
        every = int(env.pop("_EVERY", 1))
        if env.pop("_NVS", None):
            nvs = os.path.join(out, "nvs%d" % i)
            shutil.rmtree(nvs, ignore_errors=True)
            os.makedirs(nvs)
            env["SQUACHSIM_NVS"] = nvs
        # "_SIM": another emulator binary beside this one (squachsim-tab5).
        ssim = os.path.join(HERE, env.pop("_SIM")) if "_SIM" in env else sim
        if "_SIZE" in env:
            sw, sh = (int(v) for v in env.pop("_SIZE").split("x"))
        run([ssim, screen, os.path.join(out, "x.png"), "--frames", str(warm),
             "--sequence", str(n), "--raw", raw,
             "--size", "%dx%d" % (sw, sh)] + extra, env)
        if os.path.getsize(raw) != sw * sh * 3 * n:
            sys.exit("scene %d: %d bytes, expected %d" % (i, os.path.getsize(raw), sw * sh * 3 * n))
        keep = list(range(0, n, every))
        for j, k in enumerate(keep):
            man.append({"raw": os.path.basename(raw), "index": k, "w": sw, "h": sh,
                        "ms": MS if j < len(keep) - 1 else MS + hold, "caption": caption})
    json.dump(man, open(os.path.join(out, "manifest.json"), "w"))
    print("%d frames rendered into %s" % (len(man), out))

# ---- encode ----

def caption_band(text, width):
    """The band under the screen: the caption in Bangers, leaning forward,
    the way the v1.13.0 clip had it."""
    from PIL import Image, ImageDraw, ImageFont
    band = Image.new("RGB", (width, BAND), (0, 0, 0))
    if not text:
        return band
    size = 30
    f = ImageFont.truetype(FONT, size)
    probe = ImageDraw.Draw(band)
    while size > 14:
        f = ImageFont.truetype(FONT, size)
        a, b, c, d = probe.textbbox((0, 0), text, font=f)
        if c - a <= width - 40:
            break
        size -= 2
    tw, th = c - a, d - b
    # Render upright on a transparent layer, then shear it for the lean.
    layer = Image.new("RGBA", (tw + 24, BAND), (0, 0, 0, 0))
    ImageDraw.Draw(layer).text((12 - a, (BAND - th) // 2 - b), text, font=f, fill=CYAN + (255,))
    shear = 0.18
    layer = layer.transform(layer.size, Image.AFFINE, (1, shear, -shear * BAND / 2, 0, 1, 0),
                            resample=Image.BICUBIC)
    band.paste(layer, ((width - layer.width) // 2, 0), layer)
    return band

def encode(clip):
    from PIL import Image
    cw, ch, zoom = clip_geom(clip)
    out = out_dir(clip)
    mp = os.path.join(out, "manifest.json")
    if not os.path.exists(mp):
        sys.exit("no frames -- run --render-only under WSL first")
    man = json.load(open(mp))
    raws, ims = {}, []
    bands = {}
    for f in man:
        if "png" in f:
            im = Image.open(os.path.join(HERE, f["png"])).convert("RGB")
            if im.size != (cw * zoom, ch * zoom):
                im = im.resize((cw * zoom, ch * zoom), Image.LANCZOS)
            if f["caption"] not in bands:
                bands[f["caption"]] = caption_band(f["caption"], im.width)
            page = Image.new("RGB", (im.width, im.height + BAND), (0, 0, 0))
            page.paste(im, (0, 0))
            page.paste(bands[f["caption"]], (0, im.height))
            ims.append(page)
            continue
        if f["raw"] not in raws:
            raws[f["raw"]] = open(os.path.join(out, f["raw"]), "rb").read()
        b = raws[f["raw"]]
        sw, sh = f.get("w", cw), f.get("h", ch)
        off = f["index"] * sw * sh * 3
        im = Image.frombytes("RGB", (sw, sh), b[off:off + sw * sh * 3])
        z = max(1, min(zoom, cw * zoom // sw, ch * zoom // sh))   # a panel bigger than the clip's is not cropped
        if z > 1:
            im = im.resize((sw * z, sh * z), Image.NEAREST)
        if (sw, sh) != (cw, ch):
            # A smaller panel, centred on black with a one-pixel cyan edge
            # so it reads as a different screen rather than a cropped one.
            box = Image.new("RGB", (cw * zoom, ch * zoom), (0, 0, 0))
            x0, y0 = (box.width - im.width) // 2, (box.height - im.height) // 2
            from PIL import ImageDraw
            ImageDraw.Draw(box).rectangle([x0 - 3, y0 - 3, x0 + im.width + 2, y0 + im.height + 2], outline=CYAN, width=2)
            box.paste(im, (x0, y0))
            im = box
        if f["caption"] not in bands:
            bands[f["caption"]] = caption_band(f["caption"], im.width)
        page = Image.new("RGB", (im.width, im.height + BAND), (0, 0, 0))
        page.paste(im, (0, 0))
        page.paste(bands[f["caption"]], (0, im.height))
        ims.append(page)
    # One palette for the emulator's frames, so nothing shimmers between
    # scenes; rendered PNG frames (3D, all gradients) get one of their own.
    # 128 colours for those: every pixel of a moving 3D shot changes each
    # frame, and at 256 the v1.49.0 opener alone was 5.9 MB.
    def palette(group, colors):
        sheet = Image.new("RGB", (group[0].width, group[0].height * len(group)))
        for i, im in enumerate(group):
            sheet.paste(im, (0, group[0].height * i))
        return sheet.quantize(colors=colors, dither=Image.NONE)
    is_png = ["png" in f for f in man]
    refs = {}
    for kind in (False, True):
        group = [im for im, p in zip(ims, is_png) if p == kind]
        if group:
            refs[kind] = palette(group, 128 if kind else 256)
    frames = [im.quantize(palette=refs[p], dither=Image.NONE) for im, p in zip(ims, is_png)]
    gif = gif_path(clip)
    os.makedirs(os.path.dirname(gif), exist_ok=True)
    frames[0].save(gif, save_all=True, append_images=frames[1:],
                   duration=[f["ms"] for f in man], loop=0, optimize=True, disposal=1)
    total = sum(f["ms"] for f in man) / 1000.0
    print("%d frames, %.1fs, %dx%d -> %s (%d KB)"
          % (len(frames), total, frames[0].width, frames[0].height,
             os.path.normpath(gif), os.path.getsize(gif) // 1024))

if __name__ == "__main__":
    clip = "stoop-kid"
    if "--clip" in sys.argv:
        clip = sys.argv[sys.argv.index("--clip") + 1]
    if clip not in CLIPS:
        sys.exit("no clip called %s; one of: %s" % (clip, ", ".join(CLIPS)))
    if "--render-only" in sys.argv:   render(clip)
    elif "--encode-only" in sys.argv: encode(clip)
    else:                             render(clip); encode(clip)
