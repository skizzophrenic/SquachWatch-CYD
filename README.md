# DSQWatch

> **Attribution:** DSQWatch is a modified version of
> [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) by
> TalkingSasquach and contributors, licensed under the GNU GPL v3.0. This file was
> changed for DSQWatch in December 2026 and stays under the same license, see
> [LICENSE](LICENSE).

DSQWatch is the degamified, desasquatched, no-nonsense, minimal, detector-only
version of [SquachWatch](https://github.com/skizzophrenic/SquachWatch-CYD).

> **This is currently only an experiment, not a properly maintained project.**
> For the maintained original, go to
> [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD).

> Surveillance-device detector for the ESP32-2432S028R ("Cheap Yellow Display") and its 3.2" and 3.5" siblings.

DSQWatch sniffs WiFi and Bluetooth for known wireless signatures
of Flock Safety cameras, Axon body cameras, recording glasses, card
skimmers, AirTags, drones, proximity beacons and pentest hardware. It
listens on 2.4 GHz and runs standalone on the bare board: no PC, no extras,
just plug it into USB (see [Boards](#boards)).

The screen is a plain readout: what is in range, how close it is and when it
was last heard, with a full-screen alert when something new turns up.

<p align="center">
  <img src="docs/screens.png" width="640"
       alt="Four DSQWatch screens on a 2.8 inch CYD: the summary with its counts by kind, an AirTag alert with WHAT TO DO steps, the log, and the settings buttons">
</p>

## The main screen

It shows how many devices are in range, one row per kind with the closest
one's signal, and an hour of Bluetooth traffic along the bottom. **SCAN** and
**LOG** are underneath, and the three lines at the top left open the settings.

## What it detects

| Type | What | How |
|---|---|---|
| `FLOCK` | Flock Safety ALPR cameras | 49 WiFi OUI prefixes + `flock-` and bare `Flock` SSIDs + BLE names (Flock, Penguin, Pigvision, a bare ten-digit battery serial) + company ID `0x09C8` + Flock's own BLE service UUID + the two factory-default addresses of a not-yet-set-up Flock radio |
| `AXON` | Axon body cameras, TASERs, LE equipment, and other police body and in-car video (BodyWorn, VIEVU, PRO-VISION, Zepcam, Digital Barriers) | WiFi OUI + SSID prefixes `AB2-`/`AB3-`/`AB4-`/`AXON-` |
| `META` | Camera glasses — Ray-Ban Meta, Snap Spectacles | BLE service UUID `0xFD5F` + Meta / Luxottica / Snap company IDs + Snap's own WiFi OUI |
| `SKIMMER` | Bluetooth card skimmers (HC-05/06/03, RN42, BT04-A) | BLE advertised-name match + SPP UUID `0x1101` + 3 OUI |
| `RAVEN` | Raven gunshot detector | Any service UUID from `0x3100` to `0x3500` |
| `AIRTAG` | Apple AirTag / Find My trackers, set up or not | Company ID `0x004C` + the Find My bits that say tag, not iPhone |
| `DRONE` | Remote ID drones, and police and military drones (Teal, Shield AI) | Teal and Shield AI WiFi OUI; Remote ID in a BLE advert's service data (`0xFFFA`), in a WiFi beacon's vendor element or over WiFi NAN, then the ASTM F3411 message **decoded** — aircraft position, altitude, serial, and the operator's location |
| `ALPR` | Plate readers and traffic cameras: Motorola Solutions, Genetec, Carmen, Redflex | WiFi OUI (Motorola, Genetec, Carmen ANPR, Redflex) |
| `CAMERA` | Generic / covert IP cameras, action and 360° cameras | WiFi OUI (Wyze, Amazon, Tuya, Verkada, Avigilon, Axis, Dahua, EZVIZ, Insta360, …) + Verkada's, GoPro's and Insta360's Bluetooth IDs and Axis's company ID |
| `SAMSUNG_TAG` | Samsung Galaxy SmartTag / SmartTag+ | BLE service UUID `0xFD5A` |
| `GOOGLE_TAG` | Google Find My Device trackers (Chipolo, Pebblebee, Moto Tag) | BLE service UUID `0xFEAA` |
| `TILE` | Tile BLE trackers | BLE service UUID `0xFEED` / `0xFEEC` |
| `RING` | Ring doorbells / cameras | 15 WiFi OUI (Ring LLC's registered block + Amazon's) |
| `DEAUTH` | WiFi deauthentication floods | Rate-detected burst, not a signature: 12 deauth or disassociation frames in 3 s from one transmitter, or 6 of them to the broadcast address, or 24 broadcast ones from any mix of senders (a tool spoofing many networks at once) |
| `EVILTWIN` | Rogue / spoofed access points | One SSID beaconing from two BSSIDs that disagree about encryption |
| `IBEACON` | Retail proximity beacons | Exact Apple header `4C 00 02 15` — **off by default**, see below |
| `MY ALERT` | WiFi networks whose names match your own patterns | Settings → MY ALERTS; see [Alert controls](#alert-controls) |
| `HACKER` | Flipper Zero, Pwnagotchi, WiFi Pineapple, ESP deauthers, wardrivers (WardriveESP, GhostESP, Piglet), a Biscuit, a nyanBOX | Flipper Zero's service UUIDs `0x3081`–`0x3083` and its name (not Flipper's company ID or OUI, which the BUSY Bar desk sign uses); the Pwnagotchi's own beacon payload; the nyanBOX's own service ID; `Pineapple_` and `pwned` SSIDs |
| `LISTENER` | Smart speakers with microphones (Sonos, HomePod; Echo and Google speakers only while being set up) | 15 Sonos WiFi OUI, Sonos company ID `0x05A7` and UUID `0xFE07`, a HomePod's "Hey Siri" block, the `GoogleHome` setup hotspot — **off by default**, see below. PLAUD AI voice recorders (company ID `0x0FB2` + their OUI) have a **RECORDER** switch of their own, **on by default** |

### Confidence is per signature, not per type

Every hardware prefix in the firmware was checked against the IEEE registry
rather than against other detectors. Of 97 rows: **33 High, 4 Medium, 60
Low** at the time; today, with everything added since, it is 338 rows:
**180 High, 94 Medium, 64 Low**.

That grading matters most on `FLOCK`, where exactly **one** of 49 prefixes is
registered to Flock Safety and the rest are the generic chip and module
makers' blocks they build on (Espressif, Liteon, Silicon Labs and friends) —
real evidence, shared with every dev board on earth.
`ALERT FILTER` is a minimum-confidence gate, so setting it to High keeps a
passing ESP32 in the log without taking over the screen.

The audit also removed `00:0E:58`, which sat here for eleven releases
labelled "Vigilant" and is registered to **Sonos**. Every speaker in range
was being logged as a plate reader. It is back now as what it is: a Sonos,
under `LISTENER`.

`IBEACON` ships switched off — not a judgement about importance, one about
volume. One shop can put more beacons in range than this device would
otherwise see all week. It is one tap away in `TYPE FILTER`.

`LISTENER` ships switched off too: a speaker on your own kitchen counter is
not news. Turn it on for a hotel or rental check. Voice recorders are the
exception: RECORDER is its own row in `TYPE FILTER` and starts on, since
nobody leaves one running in a room by accident. It counts in the main
screen's CAMERAS, MICS row, with the cameras, because that is the question the
row answers in a strange room: what in here is recording? Sonos is
certain as the maker and likely as a microphone (a few Sonos models have
none). A HomePod shows only when someone near it says "Hey Siri", and then
it is certain. An Echo or a Google speaker on the room's WiFi looks like any
other Amazon or Google device, so it shows only in setup mode.

## Boards

The **2.8" CYD** (ESP32-2432S028R) is about $15 and is the board everything
here is designed on: built-in 320×240 TFT, resistive touch, a microSD slot and
an RGB light, and nothing else to add.

| Board | Build | Worth knowing |
|---|---|---|
| 2.8" CYD — ESP32-2432S028R | `cyd`, `cyd-fast`, `cyd-ili9341`, `cyd-ili9341-fast` | Ships with an ST7789 or an ILI9341 screen depending on the batch. A solid white screen means try the other one. |
| 3.2" capacitive — ESP32-2432S032C | `cyd32c` | IPS screen, capacitive touch |
| 3.5" resistive / capacitive — ESP32-3248S035R / C | `cyd35`, `cyd35-fast` / `cyd35c-fast` | 480×320. No status light |

The `-fast` builds run the display at 80 MHz. All of them are in
`platformio.ini`.

## Build

Three steps:

1. Install [PlatformIO](https://platformio.org/) (CLI or VS Code extension).
2. Clone the repo:
   ```sh
   git clone <this repository> DSQWatch
   cd DSQWatch
   ```
3. Build and flash:
   ```sh
   pio run -e cyd-fast -t upload
   ```
   Name the build for your board, from the table above.

The first build pulls the TFT_eSPI, XPT2046, and NimBLE-Arduino
libraries; after that it's incremental.

A full beginner-friendly walkthrough is in [docs/BUILD.md](docs/BUILD.md).

## Updating

Over USB: build the new version and upload it the same way. The upload writes
only the firmware, so your settings and log stay put.

A board that still runs a version with two firmware slots, or with the small
updater, moves to this version's flash layout with the same USB upload. Its
settings and log sit where they always have, so they come along.

## Usage

1. Plug the CYD into USB-C.
2. The splash comes up with the version and what is running: WiFi, Bluetooth,
   the alert filter and the clock. After a crash it shows the
   crash card instead. The first boot also shows a page saying what the
   main buttons do.
3. The main screen appears: how many devices are in range, a row for each
   kind, and the last hour of radio traffic.
4. The two buttons at the bottom:
   - **`[ SCAN ]`** asks **`[ BLE ]`** or **`[ WIFI ]`**, listens, and lists
     everything it hears in plain words. Tap a result for its card. Alerts
     pause while it listens, and the WiFi sweep only listens; it sends nothing.
   - **`[ LOG ]`** opens the detection log, each device once, with what is
     here now on top. The arrows turn the page, and dragging works too. It
     survives a restart: about 1,800 sightings are kept in flash.
   - On the LOG screen **`[ CLR ]`** wipes the log. It asks once.
5. When something is detected, a **full-screen alert** says what it is, the
   vendor and the device's own name where it broadcasts one, how strong the
   signal is, where it has been with you, and WHAT TO DO about it. It clears
   itself after 10 seconds. A device on your watch list waits for you instead
   (see [Alert controls](#alert-controls)).

If a microSD card is present, every detection is also appended to
`squachwatch-YYYYMMDD.log`, one file per day (`squachwatch-nodate.log` until
the clock is set). Each row is CSV: `time,type,rssi,mac,channel,vendor,name`,
where the time is UTC once the clock is set and milliseconds since boot
before that.

**Settings** (the three lines, top left) opens on four big buttons, and
nothing in it scrolls:

| Button | What is in it |
|---|---|
| **ALERTS** | What to detect, how sure it must be, your watch list, MY ALERTS, what you ignored, the status light |
| **SCREEN** | Brightness, text size, colour check |
| **CLOCK** | The time and your time zone |
| **SYSTEM** | Touch calibration, diagnostics, card backup, restore defaults |

Each opens as two columns of buttons, with **MORE** where there are more. A
setting with a list of choices shows all of them at once: tap the one you
want. **?** and then a setting says what it does. A setting you have changed
wears a dot. **RESTORE DEFAULTS** under SYSTEM puts every setting back,
keeping your time zone, MY ALERTS and log. Removing a MY ALERT or an ignored device
happens at once, with a six-second **UNDO** strip in case your thumb slipped.

### The clock

You set it by hand. The board never goes online for the time, and it has no
battery for its clock, so it needs setting again after the power has been off.

- **On the board:** pick your **TIME ZONE** under **Settings > CLOCK**, then
  tap **SET CLOCK** and type the year, month, day, hour and minute, for example
  `2026 12 29 14 32`. Hours run from 0 to 23. Something that is not a time is
  refused and stays there to be put right.
- **Over USB:** send a `TIME <epoch>` line on the serial console at 2,000,000
  baud. `ZONE US EASTERN` sets the zone the same way.

If the clock is set over USB with no zone chosen, a card on the main screen asks
for one, with the live time in the zone it shows so you can see when it's
right. Daylight saving takes care of itself.

Until the clock is set, timestamps count from boot. The board keeps a
note of the time in flash every ten minutes, and a cold boot with no clock
starts from that note: not the right time, since nobody knows how long the
power was off, but never earlier than the note, which keeps the day count
honest. Such a clock is used for the date only; the LOG times and the night
tag wait for a real answer.

Once it is set, the LOG shows the real time of each catch (or the date, for
one from another day).

## The alert card

A catch takes the screen as a card with a verdict on it: new, a regular (with
its name), **FOLLOWING YOU**, or a spam flood. Under that is the trail: a line
of the places you have stopped at since the device was first heard, with the
time at each, and how long it has been with you. **WHAT TO DO** gives a few
steps for that kind of device. Catches that arrive while a card is up wait
behind it. In a crowd, catches heard while a waiting card is up go to the LOG,
and after a busy run the main screen gets 15 seconds before the next card. A
device you WATCH always gets through.

**FOLLOWING** means the device was heard at three or more of your stops
over at least a quarter of an hour, and at every stop in between. A "stop"
is where the WiFi around you changes wholesale. A phone changes its
Bluetooth address every quarter hour and never earns FOLLOWING; a tag away from
its owner keeps its address for most of a day, which is exactly what makes the
check work.

Five buttons along the bottom: **HUNT**, **WATCH**, **SNOOZE**, **IGNORE**,
**INFO**.

**INFO** shows the rest: how sure it is, the address, first and last seen, how
often and where, and what the thing is.

**Tap a LOG row** and that device's card opens, the same card a catch
brings up. A card opened this way stays until you close it, goes back to LOG,
and is not counted as a new catch.

## Alert controls

A detector that cries wolf gets switched off, so there are a few ways to
tell it what you care about. Apart from TYPE FILTER, none of these stop
anything being scanned, counted or logged; they only decide what takes over
the screen.

| Control | Where | What it does |
|---|---|---|
| **IGNORE** | The alert card, or a LOG row | That one device never raises an alert again, and its LOG row wears an IGNORED tag. UN-IGNORE undoes it; Settings → IGNORED lists them all, and under them whatever is snoozed, with the time left and a WAKE button |
| **SNOOZE** | The alert card | The same, for a while: tap it and pick 10 MIN, 30 MIN, 1 HOUR or 4 HOURS from the chips that come up |
| **AUTO SNOOZE** | Settings: OFF, AFTER 5, AFTER 10 | After that many alerts a device has to come 7 dB closer than it ever has before it may interrupt again. Its allowance comes back after half an hour. |
| **ALERT FILTER** | Settings: ALL, MED+, HIGH ONLY | The lowest confidence allowed to take over the screen |
| **TYPE FILTER** | Settings | Whole detection types on or off. An off type is dropped, not logged. IBEACON and LISTENER start off; RECORDER starts on |
| **MY ALERTS** | Settings | Up to eight WiFi names of your own to alert on, each with an optional label for the alert card. Plain text catches names that start with it; `*` stands for anything and `?` for one character, so `veh*` catches `veh912` and `veh9??` catches `veh901`. Patterns need at least two fixed characters. |
| **Watch list** | WATCH on the alert card, or tap a LOG row for its card, then WATCH | When that device turns up you get its alert card, headed IT IS BACK, IT LEFT or IT IS CLOSER, which stays until you tap it. STOP WATCH on it ends the watch. A watched device always gets through AUTO SNOOZE and spam floods. Settings → ALERTS → **WATCH LIST** holds up to eight: tap one for its last two weeks, HUNT, NAME, REMOVE, and whether to be told when it comes back, leaves or moves closer |
| **HUNT** | HUNT on the alert card, or tap a LOG row or a SCAN result | One device's signal, big: the number in dBm, whether it is CLOSER, STEADY or FARTHER, and a graph of SIGNAL OVER TIME. While the screen is up the board stays on that device's WiFi channel. A phone changes its Bluetooth address every 15 minutes or so: hunting one picked from SCAN, the board notices when it goes quiet and a new one of its kind turns up, and asks whether to follow it |
| **Phone labels** | SCAN | Devices that give no name are labelled from their broadcast when it says what they are: (iPhone?), (Android?), (Samsung?), (AirPods?), (Apple). Best guesses, hence the question marks. iPhones never broadcast their own name over Bluetooth |
| **Spam floods** | Automatic | A storm of fake tags (piles of addresses heard for a moment and never again) gets one alert headed SPAM FLOOD, then quiet logging until it dies down |

## Power

- The **BOOT** button turns the screen off, and
  only another press turns it on (**POCKET MODE**: a touch won't, so a
  board in a pocket stays dark). Alerts still light it for their card,
  then it goes dark again.

## The status light

The RGB LED on the back of the 2.8" and 3.2" CYD tells you what the screen is
doing without the screen. Dark when nothing is happening; three white flashes
and a hold when something is, for as long as the alert card is up.

**Settings → ALERTS → STATUS LIGHT**: the master switch, alerts on or off,
brightness in seven steps, and a TEST row that plays the lot. The 3.5" boards'
LED pins have not been checked, so there the light is left out and that screen
says so.

## Project layout

```
DSQWatch/
├── platformio.ini
├── README.md
├── LICENSE
├── docs/
│   ├── FAQ.md                    (what it does, hardware, legality)
│   ├── DESIGN.md                 (the contract — single source of truth)
│   ├── BUILD.md                  (friendly walkthrough)
│   ├── PINOUT.md                 (CYD pin map)
│   ├── DETECTIONS.md             (per-signature provenance)
│   └── IDEAS.md                  (things worth building, with their cost)
├── include/
│   ├── state.h                   (DetectionType, Detection, Confidence)
│   ├── theme.h                   (palette, icons, chrome)
│   ├── signatures.h              (the tables and their lookups)
│   ├── detection.h
│   ├── remote_id.h               (ASTM F3411 decoder)
│   ├── clock.h                   (wall clock: set by hand, zones, the calendar)
│   ├── ignore_list.h             (per-device alert suppression)
│   ├── status_light.h            (the RGB LED and its rules)
│   ├── settings.h
│   ├── bangers_font.h            (generated 1bpp display face)
│   ├── cyd_user_setup.h          (TFT_eSPI config for the CYD)
│   └── ui_*.h
├── src/
│   ├── main.cpp                  (setup/loop, state machine, touch)
│   ├── theme.cpp                 (per-type icons, chrome)
│   ├── ui_serious.cpp            (the summary, alert, info, hunt and scan screens)
│   ├── signatures.cpp
│   ├── detection.cpp             (WiFi promiscuous + NimBLE scan)
│   ├── remote_id.cpp
│   ├── clock.cpp
│   ├── ignore_list.cpp
│   ├── status_light.cpp
│   ├── sd_log.cpp
│   └── ui_*.cpp
├── test/                         (host tests -- `make -C test`, no framework)
└── sim/                          (PC emulator — compiles src/ natively)
    ├── Makefile                  (`make` for the CLI, `make live` for the real app)
    ├── gui.py                    (a window onto it, in your browser)
    └── *.h                       (Arduino/TFT_eSPI/NVS shims)
```

## License

**GNU General Public License v3.0 (GPL-3.0).** See [LICENSE](LICENSE).

DSQWatch is a derivative work of [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD)
by TalkingSasquach and contributors, which is itself GPL-3.0. It was modified in
December 2026: the mascot, the games and most of the extras were removed, leaving
the detector. The full history of both is in this repository's git log. DSQWatch
comes with no warranty, and the SquachWatch authors neither maintain nor endorse it.

## Credits

- The original firmware, which nearly everything here comes from:
  [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) by
  **TalkingSasquach** and contributors (GPL-3.0). The credits below are carried
  over from it, and the version and issue numbers in them are SquachWatch's.

- Flock Safety OUI research, and the Flock and Raven signatures added in
  v1.24.0: [@NitekryDPaul](https://x.com/NitekryDPaul),
  DeFlockJoplin, [`colonelpanichacks/flock-you`](https://github.com/colonelpanichacks/flock-you)
  (MIT).
- Axon / skimmer / SSID prefix data: compiled with assistance from
  Gemini (Google), expanded against public sources.
- 178 camera and glasses makers' OUIs, four camera company IDs and the
  HeyCyan glasses UUID: based on MaxIntel Scout by Ned Walsch,
  maxintel.org (MIT).
- Signatures added in v1.54.0 (police video, plate and traffic cameras,
  Verkada and Axis Bluetooth, Teal and Shield AI drones, Snap, GoPro,
  Insta360, PLAUD, wardrivers): identifiers from the open detectors listed
  in [docs/DETECTIONS.md](docs/DETECTIONS.md), including
  [OUI-SPY](https://github.com/colonelpanichacks) by **colonelpanichacks**,
  checked against the IEEE and Bluetooth SIG registries. Wardriver
  detection was asked for by **bakerandrewc** (#202).
- AirTag manufacturer-data format: public Apple FindMy spec. The first AirTag
  payload check came from [nyanBOX](https://github.com/jbohack/nyanBOX)
  by **jbohack** (MIT). Telling a tag from an iPhone by the status byte follows
  [AirGuard](https://github.com/seemoo-lab/AirGuard) by **seemoo-lab**.
- The SD log's dates (PR #46): **jotra7**.
- 3.5" capacitive (ESP32-3248S035C) build: **VV-B0Y**.
- The emulator building on macOS, and its incremental build: **aroth**.
- Testing every single build, boot loops and green skies included: **Houdini**.
- Bug reports that found real bugs: **rrahmani** (Remote ID never caught a
  real drone; photos and a diagnosis of the 3.5" drawing half its screen
  twice), **bradshapiro59** (phantom Flock alerts from garbage Bluetooth
  names; Bluetooth addresses printed back to front) and **philchamp51**
  (that same 3.5" bug).

## Status

Detection is reliable for the high-priority targets (Flock, Axon, skimmer,
camera glasses). Remote ID and iBeacon are exact-format matches. Raven,
generic ALPR and the Google tracker network are best-effort — see
[docs/DETECTIONS.md](docs/DETECTIONS.md) for per-signature provenance and
the confidence each one earns.

Verified on real hardware. There is also a PC emulator in `sim/` that
compiles the actual `src/` against shims, and a host test suite in `test/`
(`make -C test`) covering the decoders, the signature tables and the
emulator's own fidelity to the display library.
