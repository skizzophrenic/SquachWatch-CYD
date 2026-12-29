# SquachWatch-CYD

> Surveillance-device detector for the ESP32-2432S028R ("Cheap Yellow Display"), and a growing list of other ESP32 boards.

SquachWatch-CYD sniffs WiFi and Bluetooth for known wireless signatures
of Flock Safety cameras, Axon body cameras, recording glasses, card
skimmers, AirTags, drones, proximity beacons and pentest hardware. On the
2.8" CYD it listens on 2.4 GHz and runs standalone on the bare board — no
PC, no extras, just plug it into USB. A few other boards hear more: the
ESP32-C5 boards scan 5 GHz as well, the T-Watch S3 and the T-Deck Plus listen
to LoRa, and some boards have GPS (see [Boards](#boards)).

The screen is a plain readout: what is in range, how close it is and when it
was last heard, with a full-screen alert when something new turns up.

<p align="center">
  <img src="docs/screens.png" width="640"
       alt="Four SquachWatch screens on a 2.8 inch CYD: the summary with its counts by kind, a drone alert with WHAT TO DO steps, the log, and the settings buttons">
</p>

## Three screens: the summary, the live log and the desk

<p align="center">
  <img src="docs/modes.png" width="880"
       alt="The same board on its three screens: the summary, the live log and the desk clock">
</p>

The **MODE** button, bottom right, opens a page with a button for each way of
using the same detector. Detection never changes between them; only the screen
does.

- **SUMMARY.** How many devices are in range, one row per kind with the closest
  one's signal, and an hour of radio traffic along the bottom.
- **LIVE LOG.** Every device, newest first, sorted by time, kind, device or
  signal: tap a heading, tap again to flip it. Tap a line for its card.
- **DESK CLOCK.** The time in big digits, a focus timer, and a small card when
  something turns up. See [Desk mode](#desk-mode).
- **RADIO TOOLS.** [Human sensing](#human-sensing) and [Spectrum](#spectrum),
  on the boards that have them.

**HOME SCREEN** under Settings > TOOLS picks whether the board starts on the
summary or the live log. (On the StickS3 the desk's button is FOB, its keychain
mode.)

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
| `LORAWAN` | A LoRaWAN operator's network in range (a utility's meters, city sensors, The Things Network) | LoRa boards only, with LORA set to LORAWAN: the DevAddr prefix of a data frame, looked up in the LoRa Alliance NetID registry. One alert per operator, not per device |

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

Not sure which to buy? The **2.8" CYD** (ESP32-2432S028R) is about $15 and
is the board everything here is designed on: built-in 320×240 TFT,
resistive touch, a microSD slot and an RGB light, and nothing else to add.
No GPS, no extra modules; the board is the whole device. Every board below
is on the [web flasher](https://squachwatch.com/). BETA means it runs the
whole firmware but has not passed the release check yet. A board loses
BETA when all three are true: it has been on the flasher for at least two
releases; someone has run the current release on the real board (it boots,
touch or buttons work, it scans, and it stays up a full day without a
crash); and no open bug report is about that board alone. The longer
answer is in [docs/FAQ.md](docs/FAQ.md).

| Board | Flasher | Worth knowing |
|---|---|---|
| 2.8" CYD — ESP32-2432S028R | Yes | Ships with an ST7789 or an ILI9341 screen depending on the batch, and the flasher has both. A solid white screen means try the other one. Wire on a GPS module and build `cyd-gps` (or `cyd-ili9341-gps`) yourself for positions and wardriving: [docs/PINOUT.md](docs/PINOUT.md#gps-module-cyd-gps-builds) |
| DIYmalls 2.8" — JC2432W328C (capacitive) | Yes | Uses the shared ST7789 `cyd` / `cyd-fast` firmware with runtime touchscreen detection. [Hardware guide](docs/DIYMALLS-28.md) |
| 3.2" capacitive — ESP32-2432S032C | Yes | IPS screen, capacitive touch |
| 3.2" resistive — Freenove FNK0103 | Yes | IPS screen |
| RL Phantom 2.4" — ESP32-2432S024R | Yes | Status light on the front |
| AWOK 2.4" — ESP32 Marauder v6.1 | Yes | |
| 3.5" resistive / capacitive — ESP32-3248S035R / C | Yes | |
| ESP32-32E 2.8" / 3.5" — E32R28T / E32R35T | Via another build | Takes the 2.8" CYD ILI9341 build and the 3.5" resistive one; type the code into the flasher's board finder. The 2.8" also has a build of its own that reads its battery: `pio run -e cyd-e32r28t -t upload` |
| Freenove ESP32-S3 2.8" — FNK0104B | Yes | Capacitive touch, SDMMC card slot, WS2812 light, battery connector. Runs its screen at 40 MHz, the flasher's default and the one to use. 80 MHz under Advanced is a little faster but flickers or tears on some of these panels. A GPS module on its UART port has its own row on the flasher's test list (?lab=1) for now, tested by imubergeek, also on 40 MHz by default. Pins in [docs/PINOUT.md](docs/PINOUT.md) |
| Freenove ESP32-S3 4.0" — FNK0104S | BETA (build it yourself) | The 2.8"'s board with a 320×480 ST7796: `pio run -e freenove-s3-40 -t upload`. Not on the flasher yet |
| Freenove ESP32-S3 3.5" — FNK0104N | BETA | The black 3.5": a 320×480 panel on its own QSPI driver, capacitive touch, SDMMC card slot, WS2812 light, battery connector. Big text |
| Elecrow CrowPanel Advance 7.0 | BETA | 800×480, drawn at 400×240 doubled on purpose. Has a buzzer, silent unless you switch it on. [docs/CROWPANEL7.md](docs/CROWPANEL7.md) |
| RockBase NM-CYD-C5 | Yes | The 2.8" CYD's glass on an ESP32-C5, the first RISC-V chip here. Scans **5 GHz** too (WIFI BANDS in Settings). [docs/NM-CYD-C5.md](docs/NM-CYD-C5.md) |
| Marauder V8 (justcallmekoko) | Yes | The ESP32-C5 Marauder: 2.8" screen, GPS for **wardriving** to the SD card (a WiGLE file), and a battery gauge. Scans 5 GHz too |
| Waveshare ESP32-C5-Touch-LCD-3.5 | BETA (build it yourself) | An ESP32-C5 with a 3.5" 320×480 capacitive touchscreen, speaker and battery. Scans 5 GHz too. `pio run -e ws-c5-35 -t upload`, or `ws-c5-35-gps` with Waveshare's LC76G GPS on the header. [docs/WAVESHARE-C5-35.md](docs/WAVESHARE-C5-35.md) |
| Waveshare ESP32-C5-Touch-LCD-2.8 | BETA | An ESP32-C5 with a 2.8" capacitive touchscreen and 32 MB flash. Scans 5 GHz too. Not yet on the flasher: `pio run -e waveshare-c5-28 -t upload`. [docs/WAVESHARE-C5-28.md](docs/WAVESHARE-C5-28.md) |
| LilyGo T-Deck Plus | Yes | ESP32-S3 handheld: 2.8" screen, capacitive touch, a real keyboard that types into the message and password screens, speaker, GPS for **wardriving**, SD card, 2000 mAh battery, and **LoRa**: it listens to Meshtastic and MeshCore at once like the T-Watch, and can **send** to their public channels from the keyboard (off until you turn on LORA TX), with private messages too. The trackball moves a cursor through every screen and presses where it is; Backspace is BACK. LoRa details in [docs/LORA.md](docs/LORA.md#on-the-lilygo-t-deck-plus), pins in [docs/PINOUT.md](docs/PINOUT.md) |
| MeowKit-S3 (the Kickstarter MeowKit) | Yes | ESP32-S3 handheld: 320×240 screen, capacitive touch, joystick and A/B buttons that drive the cursor (A presses, B is BACK), the power button for POCKET MODE, battery readout, SD card. On the web flasher: pick the CH340 port when the browser asks. Back its own firmware up first if you may want it back. [docs/MEOWKIT.md](docs/MEOWKIT.md) |
| Seeed Studio Wio Tracker L2 Pro (LCD) | BETA | 320×240 touch, Wi-Fi and BLE, GPS, microSD, speaker and SX1262. Tap the LoRa compose field to type a channel message or DM. [Board notes and build instructions](docs/WIO-TRACKER-L2-PRO.md) |
| M5Stack StickS3 | Yes | 1.14" screen, landscape, two buttons. A keychain, with FOB MODE. [docs/SMALL-BOARDS.md](docs/SMALL-BOARDS.md) |
| M5Stack Cardputer ADV | Yes | Driven from its keyboard, with hotkeys. Not the original Cardputer. SD card, the XL mod EXT screen, and a Grove GPS for **wardriving**. [docs/SMALL-BOARDS.md](docs/SMALL-BOARDS.md) |
| LilyGo T-Watch S3 / S3 Plus | Yes | On your wrist, with a battery and a buzz. Listens to **LoRa**; the S3 Plus adds **GPS**. See [On the watch](#on-the-watch) |
| M5Stack Tab5 | Yes | 5" 1280×720 tablet on an ESP32-P4, whose radio is a separate ESP32-C6. WiFi and Bluetooth detection both work. On its first boot it offers a one-time update for the radio chip (about 15 seconds; keep it plugged in). Reads a microSD card. No sound or battery yet. [docs/TAB5.md](docs/TAB5.md) |
| Elecrow CrowPanel Advanced 10.1" ESP32-P4 | Community, test list (?lab=1) | 1024×600 touchscreen on an ESP32-P4 with an ESP32-C6 radio: the Tab5's build in a bigger frame. WiFi and Bluetooth detection both work. Tested by ak-rex. `pio run -e crowpanel-p4`. [docs/CROWPANEL-P4.md](docs/CROWPANEL-P4.md) |
| 2.4" CYD with an ST7789 — ESP32-2432S024R | Community, test list (?lab=1) | The RL Phantom's wiring with an ST7789 screen. Tested by IMXNOOBX |
| Hosyond / LCDWiki 4.0" CYD — E32R40T | Community, test list (?lab=1) | 320×480 ST7796S, resistive touch, speaker. Tested by mjwgeek |
| M5Stack Cardputer Zero | BETA, Linux app ([download](#cardputer-zero)) | Not firmware: SquachWatch as a Linux program on the Cardputer Zero (Raspberry Pi CM0). **Needs a USB WiFi adapter that supports monitor mode**: the built-in WiFi can't sniff, so without one it only sees Bluetooth. Grove GPS and the Cap LoRa-1262 optional. By Bratag-labs. See [Cardputer Zero](#cardputer-zero) |
| ZLX-ESP32-2 | Community, test list (?lab=1) | An ESP32-C5 with a 2.8" ST7789 and resistive touch, GPS header, speaker. Scans 5 GHz too. Tested by Alpine74Rocket |

Board builds and their confirmed hardware support are listed in
`platformio.ini`. Compatible variants can share an environment when runtime
detection handles their hardware differences, as with the original CYD and
the DIYmalls JC2432W328C.

## Web Flash

No build tools, no IDE, no cloning anything — flash a board straight
from your browser:

**[https://squachwatch.com/](https://squachwatch.com/)**

Works in Firefox, Chrome, Edge, or Brave on desktop. Pick your board from
the list, or search it by name, the code printed on its back, its maker or
what it has ("keyboard", "gps lora"). Not sure? Plug it in and press
**PLUG IN & FIND MY BOARD**: the flasher reads the chip and picks the board,
with a sparkle. Then click Connect & Install, done. Leave the page open a moment afterwards: once the board
reaches its main screen, the page sets its clock and time zone.

### Cardputer Zero

The Cardputer Zero runs Linux, so there is nothing to flash: SquachWatch is an app you install on it, and it opens from the Zero's app menu.

> **You need extra hardware: a USB WiFi adapter that supports monitor mode**, in the Zero's USB-A port. The Zero's own WiFi can't listen in monitor mode, so without the adapter SquachWatch only sees Bluetooth. Tested: the EDUP EP-AX1672 (MediaTek MT7921AU, 2.4 and 5 GHz).

1. Download **[squachwatch-cardputer-zero_arm64.deb](https://github.com/skizzophrenic/SquachWatch-CYD/releases/latest/download/squachwatch-cardputer-zero_arm64.deb)** (also on every [release](https://github.com/skizzophrenic/SquachWatch-CYD/releases), and on [squachwatch.com](https://squachwatch.com/) under LINUX APP).
2. Put the Zero on your WiFi, plug in the adapter, and copy the file over: `scp squachwatch-cardputer-zero_arm64.deb user@cardputer:` (your Zero's user name and address).
3. Install it: `ssh -t user@cardputer "sudo apt install ./squachwatch-cardputer-zero_arm64.deb"`
4. Open **SquachWatch** from the Zero's app menu.

To update, download the new file and install it the same way. Optional: a Grove GPS for wardriving. Everything else (the speaker fix, keys, building it yourself) is in [cardputer-zero/README.md](cardputer-zero/README.md). It is BETA until it has passed the [three checks](docs/FAQ.md#which-board-should-i-buy) on a real Zero.

## Build

Three steps:

1. Install [PlatformIO](https://platformio.org/) (CLI or VS Code extension).
2. Clone the repo:
   ```sh
   git clone https://github.com/skizzophrenic/SquachWatch-CYD
   cd SquachWatch-CYD
   ```
3. Build and flash:
   ```sh
   pio run -t upload
   ```
   For a board that is not the default three, name its build, e.g.
   `pio run -e freenove-s3 -t upload`.

The first build pulls the TFT_eSPI, XPT2046, and NimBLE-Arduino
libraries; after that it's incremental.

A full beginner-friendly walkthrough is in [docs/BUILD.md](docs/BUILD.md).

## Updating

Your settings, PIN and squad stay put whichever way you go.

| How | Where | Boards |
|---|---|---|
| **UPDATE OVER WIFI** | Settings → SYSTEM → UPDATE FIRMWARE | Every board except the StickS3 (it has no way to type a password, so it updates over Bluetooth) and the Tab5 (not yet). It joins a saved network (or lists the ones in range and takes the password) and downloads the release for its exact board from squachwatch.com |
| **UPDATE OVER BLUETOOTH (BETA)** | The same screen, then [squachwatch.com/update](https://squachwatch.com/update/) in a desktop browser | The T-Watch S3 and the other ESP32-S3 boards. Every other board dropped it to make room |
| **USB** | The [web flasher](https://squachwatch.com/) | Every board, and the way back if the other two can't get through. **USB LINK** on UPDATE FIRMWARE shows a QR code for this board's own flasher link (`squachwatch.com/?board=<build>`), which opens the flasher with your board already picked |
| **UPDATE SQUAD** | The same screen | Tells your squad to update themselves; see [Updating the squad](#updating-the-squad) |

Every over-the-air update is signed, and a board refuses anything not signed
by this project or not built for its own board. A new version starts on trial: if
it crashes or loses power in its first 30 seconds the board goes back to
the one it had, and **GO BACK TO** on the same screen goes back by hand.
A progress bar shows how the download is going.

### More room on the classic boards (v1.54.0)

The ESP32 CYDs and their cousins (every 2.4", 2.8", 3.2", 3.5" and 4.0" CYD,
the AWOK and the RL Phantom) used to keep two copies of SquachWatch, each
in 1.9 MB, and were 96% full. From v1.54.0 they keep a small **updater**
(1 MB) and one **2.75 MB** SquachWatch: about 900 KB more room. Your settings,
log and history come along.

- **Over WiFi:** the first update to v1.54.0 offers **MOVE + UPDATE**. It
  downloads the updater, rewrites the board's storage map (about a tenth of
  a second, under a red DO NOT UNPLUG screen), restarts into the updater,
  and the updater downloads the new SquachWatch. **Keep it plugged in**: a
  power cut during that tenth of a second means one USB install.
- **Over USB:** the flasher installs the new layout directly.
- **GO BACK TO** goes away on these boards: there is one SquachWatch, not
  two. If an update fails, the updater keeps trying, and the flasher always
  works.

The **Marauder V8** and the **ZLX-ESP32-2** get the same treatment in the
release after v1.56.0: a 1.5 MB updater and one **5.5 MB** SquachWatch, where
two 3.5 MB copies were nearly full. These two can't rewrite their own storage
map, so it takes **one USB install** from the flasher. Settings and history
stay, as long as you don't tick erase. WiFi updates work as usual after that.

When a WiFi update can't get through, the screen says which thing is in the
way: a hotel or school network that wants a sign-in page first, a network
that blocks the site, a router that can't look the name up (the board then
tries the site's fixed addresses), or the site being slow, down or
secure-only. Each message ends in a short code in brackets to quote if you
ask for help. Those messages arrived in v1.33.0, so a board on anything
older that can't reach the site needs one USB install to get them.

### Knowing there is an update

Two ways, neither of which installs anything. At boot, a board with a saved
WiFi network joins it for about a second, asks squachwatch.com for the latest
version of its own build, and lets go again, all before Bluetooth starts;
**UPDATE CHECK** under Settings > WIFI turns that off. And every board's hello
to its squad carries its version, so a board that hears a member running
something newer knows without touching WiFi. Either way a **System
Properties** window opens over the main screen after the splash, and waits
for you. Its **Update** tab says what you are running, what is out and where
it was heard; **Notes** has the release's own lines when the site sent them;
**Board** has the build, both firmware slots, uptime and memory. **Update
now** downloads and installs it, **Later** (or a tap outside) closes it, and
the **Look for updates every boot** box is the same switch as UPDATE CHECK.
Until you install it, the SYSTEM row reads UPDATE and UPDATE FIRMWARE names
the version.

**WIFI NETWORKS** under Settings > WIFI is where the board keeps the networks it
knows: up to six, with USED FIRST on the one it tries first. Tap another and
press USE to make it that one. ADD picks one from
a scan and takes the password on the board's keyboard; it is not checked by
joining, since joining means giving Bluetooth up until a restart, but at the
next boot check, and each row then says how that went: joined, wrong
password, or not found. At boot the board scans, joins the USED FIRST network if it
is there and otherwise the strongest saved one that is, so home and work both
just work. The update flow does the same, and only shows its own list when
none of the saved networks is in range. REMOVE takes one off the list.

## Usage

1. Plug the CYD into USB-C.
2. The splash comes up with the version and what is running: WiFi, Bluetooth,
   the squad radio, the alert filter and the clock. After a crash it shows the
   crash card instead. The first boot also shows a page saying what the four
   main buttons do.
3. The main screen appears: how many devices are in range, a row for each
   kind, and the last hour of radio traffic.
4. The three soft buttons at the bottom:
   - **`[ SCAN ]`** asks **`[ BLE ]`** or **`[ WIFI ]`**, listens, and lists
     everything it hears in plain words. Tap a result for its card. Alerts
     pause while it listens, and the WiFi sweep only listens; it sends nothing.
   - **`[ LOG ]`** opens the detection log, each device once, with what is
     here now on top. The arrows turn the page, and dragging works too. It
     survives a restart: about 1,800 sightings are kept in flash.
   - **`[ MODE ]`** opens the page of screens (see
     [Three screens](#three-screens-the-summary-the-live-log-and-the-desk)).
   - On the LOG screen **`[ CLR ]`** wipes the log. It asks once.
5. When something is detected, a **full-screen alert** says what it is, the
   vendor and the device's own name where it broadcasts one, how strong the
   signal is, where it has been with you, and WHAT TO DO about it. It clears
   itself after 10 seconds. A device on your watch list waits for you instead
   (see [Alert controls](#alert-controls)).
6. **Police gear** (body cameras, in-car video, holster sensors: what an
   officer or a patrol car carries) is meant to be impossible to miss.
   The whole screen goes red and blue, then a card of its own says what it is,
   how close and where to look, with its lights going for as long as it's up:
   30 seconds, or until you tap **GOT IT**, **HUNT** or **SNOOZE**. It comes up over the menus and the desk
   clock, plays its sound and buzzes again, and turns the screen
   to full brightness by day. Afterwards a red and blue strip stays on the
   home screen until the signal is gone. SNOOZE, IGNORE and the night quiet
   hours still count. The lights never swap faster than twice a second.
   Flock cameras, plate readers and gunshot sensors get the ordinary card:
   they hang on poles, and no officer has to be near one.

If a microSD card is present, every detection is also appended to
`squachwatch-YYYYMMDD.log`, one file per day (`squachwatch-nodate.log` until
the clock is set). Each row is CSV: `time,type,rssi,mac,channel,vendor,name`,
where the time is UTC once the clock is set and milliseconds since boot
before that. Boards with GPS add `lat,lon,accuracy` columns, filled in
while they have a fresh fix.

**Settings** (the three lines, top left) opens on six big buttons, and
nothing in it scrolls:

| Button | What is in it |
|---|---|
| **ALERTS** | What to detect, how sure it must be, your watch list, MY ALERTS, what you ignored, the status light, sound |
| **SCREEN** | Brightness, text size, rotation lock, colour check |
| **TOOLS** | RADIO TOOLS (Human Sensing and Spectrum), the desk clock, power saver, wardriving, the **LOOK** (FIELD, NIGHT RED or DAYLIGHT colours) and the home screen |
| **SQUAD** | SquachMesh |
| **WIFI** | Your networks, updates |
| **SYSTEM** | PIN lock, privacy, touch calibration, diagnostics, resets |

Each opens as two columns of buttons, with **MORE** where there are more. A
setting with a list of choices shows all of them at once: tap the one you
want. **?** and then a setting says what it does. A setting you have changed
wears a dot. **BIGGER BUTTONS** under SYSTEM shows fewer at twice the size,
for a screen that is hard to hit or for gloves. **RESTORE DEFAULTS** there
puts every setting back, keeping your squad, WiFi networks, MY ALERTS and
log. Removing a saved network, a MY ALERT or an ignored device
happens at once, with a six-second **UNDO** strip in case your thumb slipped.
(The StickS3 and the Cardputer ADV have no touch screen, so theirs is still a
list, with APPEARANCE and SYSTEM pages.)

### The clock

Most boards have no GPS. The ones that do (the T-Watch S3 Plus, the T-Deck
Plus, the Marauder V8, the Cardputer ADV with a Grove GPS, and the GPS
builds for the 2.8" CYD and the Freenove S3) set their clock from it when
they have a fix. The board never joins a network to scan. But it
does join one for the update check at boot, and for UPDATE OVER WIFI, and the
clock rides along: one NTP round trip while the radio is up anyway, about a
second. The zone is yours to pick, and there are three ways: the web
flasher sends this computer's clock and zone down the same cable after
every install (and its **Set Time & Zone** button does it again any time); the first time the clock is set
with no zone chosen, a card on the main screen asks, with the live time in
the zone it shows so you can see when it's right; and the **TIME ZONE** button on
the DESK SETTINGS page changes it later: every zone is there to pick from. Daylight saving takes care of itself. Without
a saved network the clock can still be set over serial with a `TIME <epoch>`
line, and `ZONE US EASTERN` sets the zone the same way. The console runs at
2,000,000 baud on the classic CYDs; your board's speed is the `monitor_speed`
in `platformio.ini`.
And every squad hello carries the sender's clock and zone, so a board with
neither takes them from the first member it hears: update one board by USB
and the rest of the squad know the time within a minute of meeting it.
Until the clock is set, timestamps count from boot. The board keeps a
note of the time in flash every ten minutes, and a cold boot with no clock
starts from that note: not the right time, since nobody knows how long the
power was off, but never earlier than the note, which keeps the day count
honest. Such a clock is used for the date only; the LOG times, the night
tag and the desk digits wait for a real answer.

Once it is set, the LOG shows the real time of each catch (or the date, for
one from another day).

### Desk mode

**MODE** and then **DESK CLOCK** turns the board into the thing beside the
keyboard: the time in big digits, the date under it, and a focus timer.
**FOCUS 25** starts twenty-five minutes; when it runs out the light on the back
goes green and a five-minute break counts down on its own. A tap on the running
timer stops it. Detection keeps running: by default a catch shows as a small
card by the buttons instead of the full alert (tap it for the full card; DESK
ALERT below changes that). The power saver never dims this screen.

**Settings → DESK SETTINGS** is the desk's own page (the gear on the desk
opens it too):

| Row | What it does |
|---|---|
| **OPEN DESK** | Goes to the desk |
| **CLOCK FORMAT** | 12 HOUR or 24 HOUR |
| **DESK ALERT** | What a catch does on the desk: CARD (the small card, the default), BIG CARD (a box over most of the screen for a few seconds) or FULL SCREEN (straight to the full ALERT). A tap on either card opens the full alert |
| **ZONE** | Your time zone |

### Human sensing

<p align="center">
  <img src="docs/breathe-the-pressure.gif" width="640"
       alt="HUMAN SENSING: the SPECTRUM waterfall, the NOW, FLOOR, PEAK and MARGIN tiles and the MOTION graph on a still room, then someone walking through, then someone sitting still; the same screen on the watch and the Cardputer; and a router turning the board away, with the board waiting before it tries again.">
</p>

**MODE > RADIO TOOLS > HUMAN SENSING** (it is under **Settings > TOOLS**
too) turns the board's WiFi radio into a motion
sensor. It joins your saved network (add one in **SETTINGS > WIFI
NETWORKS** first), pings the router fifty times a second, and watches how
the radio signal between them changes. A person moving through that path
changes it a lot; an empty room barely at all. It is ready about a second
after it joins, and you don't have to stand still for it. (The Tab5 still
takes 15 seconds to learn the empty room first.)
Detection is off while it is open, and it says so before it opens.
Of the ESP32-C5 boards, the Marauder V8 and the NM-CYD-C5 have it so far.

The screen shows **SPECTRUM** (how fast the signal is changing, the newest
on top and the last 11 seconds sliding down), the **NOW / FLOOR / PEAK /
MARGIN** tiles, **MOTION** (the last 30 seconds against the line that
counts as movement) and a banner you can read from across the room:

| Banner | What it means |
|---|---|
| **ALL QUIET** | Nobody. The line under it says when it last saw somebody and for how long, so you can walk back in and see who came by |
| **MOVEMENT!** | Something is moving right now |
| **JUST MOVED** | It stopped less than 15 seconds ago |
| **SITTING STILL** | It stopped, but somebody still seems to be there. This is the hardest one, and it can be wrong |

It can't tell you where somebody is, or how many there are.

**RECAL** learns the room as it is now, for ten seconds: step out first, or
keep still. **SLEEP** turns the screen off while sensing carries on (a tap or a
key wakes it), and **BACK** goes to Settings. Detection pauses while this
screen is up: there is one radio. On the T-Deck, Backspace, R and S do the
same, and O hands the radio straight back to the detector; on the StickS3
and the Cardputer, the cursor's press re-calibrates and HOME leaves.

**Three more pages** on the boards with the room for them (the Freenove S3
3.5in and 2.8in, the T-Deck Plus, the Tab5, the Marauder V8 and the
NM-CYD-C5): swipe, or press , and . on
the T-Deck, to turn the page. The dots at the top say which page you are on,
and the board comes back to the same page after a restart. These three are
**EXPERIMENTAL** and say so at the top of the screen: telling more than "something
moved" from one router's signal is hard, and they can be wrong. SENSING itself
is not.

| Page | What it shows |
|---|---|
| **SCOPE** | A radar of the WiFi paths around the board (your router plus the busiest other transmitters), each one lighting up as something moves through it |
| **SNEAK** | A game: START RUN, then cross the room without tripping the sensor. LEVEL sets how still you have to be (the Tab5 also keeps a high score table) |
| **VITALS** | Sit still between the board and the router and it reads your breathing from the signal: breaths a minute, a waterfall of the rhythm, a breath loop and a session log. NEW SESSION starts the log again. It is a toy, not a medical device |

<p align="center">
  <img src="docs/every-breath.gif" width="640"
       alt="The Tab5's four HUMAN SENSING pages (SENSING, SCOPE, SNEAK, VITALS), then VITALS on the Freenove S3 3.5 inch and SCOPE on the T-Deck Plus.">
</p>

It works best with you somewhere between the board and the router. If the
router refuses the board, it waits longer each time before trying again
(20 seconds, then 40, up to 5 minutes) instead of getting itself blocked.
A board switched off on this screen comes back to it. Privacy Mode keeps
the network's name and address off the screen and the console. Every
ESP32 and ESP32-S3 board has it, and so does the Tab5, which senses with
its own ESP32-C6 radio (it joins your network over the C6, so add one in
**SETTINGS > WIFI NETWORKS** first). The ESP32-C5 boards do not yet.

### Spectrum

**MODE > RADIO TOOLS > SPECTRUM** (or **Settings > TOOLS**) shows the whole 2.4 GHz band live: not just the WiFi
and Bluetooth the detector can read, but anything using it, a microwave oven
and an analog video camera included. The board restarts into the screen and
restarts again when you press **BACK**. **Detection is off while it is open, so
there are no alerts**: there is one radio. It asks before it opens, and says so
at the top.

**MODE** turns the page:

| Page | What it shows |
|---|---|
| **SIGNAL CITY** | A skyline, one building per slice of the band, taller where it is busier. The river underneath is the last while: tap it to go back in time |
| **SCANNER** | Tap a signal and it says what it probably is and how sure it is. **NAME** gives it a name the board remembers |
| **BUG SWEEP** | A plain signal meter for walking a room: how strong, which way it is going, and what is not usually here. **LEARN THIS PLACE** teaches it what is normal, **LOG** notes the level at a door, a clock, a vent |
| **SURF REPORT** | The band as waves coming in, and Squachy surfing the biggest one |

**LOOK** changes the colors, **-** and **+** zoom, and a tap puts a marker on
one frequency.

**What BUG SWEEP cannot do:** a WiFi camera looks like any other WiFi, and one
that records to a card says nothing at all. CLEAR means no jammer and no
non-stop video sender on 2.4 GHz. It does not mean the room is clean.

It only listens, and only on WiFi channels 1 to 13. It is on the ESP32 and
ESP32-S3 boards with a touch screen, except the 3.5" and 4" CYDs, the CrowPanel 7
and the Wio Tracker L2 Pro; an ESP32 board needs the new flash layout. The Tab5
has it too: the first time you open it there, it offers a one-minute update for
the Tab5's radio. It is new: the names it gives signals are guesses.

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
is where the WiFi around you changes wholesale (or, on a board with a GPS
fix, 300 m from the last one), so it works without GPS. A phone changes its
Bluetooth address every quarter hour and never earns FOLLOWING; a tag away from
its owner keeps its address for most of a day, which is exactly what makes the
check work.

Five buttons along the bottom: **HUNT** (or **RING** for a tracker on the
boards that can), **WATCH**, **SNOOZE**, **IGNORE**, **INFO**. On the keyboards
they are their first letters.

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
| **AUTO SNOOZE** | Settings: OFF, AFTER 5, AFTER 10 | After that many alerts a device has to come 7 dB closer than it ever has before it may interrupt again. Its allowance comes back after half an hour. The alert that uses up the last one says QUIET UNLESS IT NEARS |
| **ALERT FILTER** | Settings: ALL, MED+, HIGH ONLY | The lowest confidence allowed to take over the screen |
| **TYPE FILTER** | Settings | Whole detection types on or off. An off type is dropped, not logged. IBEACON and LISTENER start off; RECORDER starts on |
| **MY ALERTS** | Settings | Up to eight WiFi names of your own to alert on, each with an optional label for the alert card. Plain text catches names that start with it; `*` stands for anything and `?` for one character, so `veh*` catches `veh912` and `veh9??` catches `veh901`. Patterns need at least two fixed characters. A duress wipe clears the list |
| **Watch list** | WATCH on the alert card, or tap a LOG row for its card, then WATCH | When that device turns up you get a card of its own, with its signal and whether it is getting closer, which stays until you tap it. A watched device always gets through AUTO SNOOZE and spam floods. Settings → ALERTS → **WATCH LIST** holds up to eight: tap one for its last two weeks, HUNT, NAME, REMOVE, and whether to be told when it comes back, leaves or moves closer |
| **RING** | RING on a tracker's alert card, or tap its LOG row → RING IT | On the S3 and C5 boards, for an AirTag, Samsung, Google or Tile tracker: the board connects for a few seconds and asks it to play its sound, then says how it went (RINGING, NO ANSWER, NO SOUND or IT SAID NO). Trackers only beep for strangers while they are away from their owner's phone, so one sitting next to its owner will usually say no. The idea came from JBoHack and Hedge |
| **HUNT** | HUNT on the alert card, or tap a LOG row or a SCAN result | One device's signal, big: the number in dBm, whether it is CLOSER, STEADY or FARTHER, and a graph of SIGNAL OVER TIME. While the screen is up the board stays on that device's WiFi channel, and the screen doesn't dim. Boards with a speaker (or the watch's buzzer) can **click**: faster and higher as you get closer. A phone changes its Bluetooth address every 15 minutes or so: hunting one picked from SCAN, the board notices when it goes quiet and a new one of its kind turns up, and asks whether to follow it |
| **Phone labels** | SCAN | Devices that give no name are labelled from their broadcast when it says what they are: (iPhone?), (Android?), (Samsung?), (AirPods?), (Apple). Best guesses, hence the question marks. iPhones never broadcast their own name over Bluetooth |
| **Spam floods** | Automatic | A storm of fake tags (piles of addresses heard for a moment and never again) gets one alert with a SPAM: N FAKE TAGS banner, then quiet logging until it dies down |
| **HEADS-UP** | Settings → SQUACHMESH | Serious catches from your squad's boards arrive as a banner; see [SquachMesh](#squachmesh) |

## Security and privacy

**Settings → SECURITY** puts a PIN on the board: 4, 6 or 8 digits, with
LOCK AT BOOT, AUTO-LOCK (when the screen sleeps, or after 1 to 30 idle
minutes), ALERTS LOCKED (what an alert shows while locked: FULL, TYPE ONLY
or NONE) and WIPE AFTER 10 wrong guesses. LOCK AT BOOT starts on when you
set your first PIN, so pressing reset or pulling the cable does not unlock
the board. It says plainly what it is for: people at the table, not someone
with a USB cable.

A **DURESS PIN** is a second PIN of the same length. Typed at the lock
screen, it erases the squad phrase and messages, the ignore list, the saved
WiFi passwords, the list of devices seen on several days, the LoRa DM keys
and the names heard on LoRa, and the log (in flash and on the SD card, and
the watch's GPS log), then restarts quietly, with the status light dark and no splash, and
comes back unlocked on the main screen. To anyone watching, it was an
unlock.

**PRIVACY MODE** (Settings → SYSTEM) is for filming and screenshots:
addresses show as `AA:BB:CC:XX:XX:XX`, and device and network names are cut
to three characters. It changes the screen only; nothing stored changes.

## Power

- **POWER SAVER** (Settings): the LOW POWER master switch, then SCREEN
  TIMEOUT, DIM TO, IDLE FRAMES and IDLE AFTER (a slower frame rate once
  nothing is happening), CPU CLOCK and WAKE ON ALERT.
- **CHARGE MODE** (Settings, or hold **BOOT** on the CYD boards): radios,
  status light and screen off while it charges.
  On boards that can read their battery, the
  screen says FULL when it is done and lights up for 15 seconds to tell
  you.
- **BOOT** on the CYD boards: a short press turns the screen off, and
  only another press turns it on (**POCKET MODE**: a touch won't, so a
  board in a pocket stays dark). Alerts still light it for their card,
  then it goes dark again. On the T-Deck Plus, hold the **trackball** down
  for 2 seconds instead; a press of it wakes the screen.
- **POWER OFF** on the Freenove ESP32-S3 2.8" and 3.5": hold **BOOT** for three
  seconds; press it to turn the board back on. (CHARGE MODE is on the
  Settings list there.) A short press is POCKET MODE.
- **The speaker** on the Freenove ESP32-S3 2.8" and 3.5", the T-Deck Plus, the Tab5, the StickS3,
  the Cardputer ADV and the NM-CYD-C5 (with a small 8 ohm speaker in its SPEAK socket): SOUND in Settings opens a page with six sound sets, a
  pick for each kind of alert, and how often it may speak. OFF until you turn it on. Quiet at night
  and while the screen is dimmed, except for a watch-list hit.
- **BATTERY** (Settings → SYSTEM) on the Freenove ESP32-S3 boards, the
  Marauder V8 and the T-Deck Plus: the charge as a percentage and a voltage,
  or NONE with no battery plugged in.
- **LAST RUN** (Settings → SYSTEM): how long the previous power-up lasted.

## On the watch

The LilyGo T-Watch S3 and S3 Plus run the whole firmware on a
240×240 screen, plus a few things only a watch needs. They live under
**WATCH SETTINGS**, in Settings > TOOLS.

- **The crown** turns the screen off and only the crown turns it back on
  (POCKET MODE), and alerts buzz on your wrist
  (BUZZ: OFF, HIGH, MED or LOW).
- **LoRa**, on both models and receive only: Meshtastic and MeshCore at
  once, with public channels decoded into **LORA CHATS**, one tab per
  network. **LORA** picks BOTH, MESHTASTIC, MESHCORE, LORAWAN (operator
  alerts only, no mesh chats) or OFF, and the band (EU 868, US 915 or AU 915)
  follows your time zone. A LORA NEW pill on the main
  screen says something arrived. The radio research behind it is in
  [docs/LORA.md](docs/LORA.md).
- **TAGS + RINGS**: LOG ONLY by default, so trackers and Ring cameras are
  logged without waking the screen or buzzing. ALERT puts them back.
- **BATTERY** and **CHIP TEMP** at the top and bottom of WATCH SETTINGS are
  readings: the charge, and the chip's temperature in °C.
- **Wardriving**, S3 Plus only: **WARDRIVE** opens the WARDRIVE page (see
  [Wardriving](#wardriving)). WiFi networks (with their security) and
  Bluetooth devices are logged with position, altitude and accuracy while
  there is a fresh fix, kept in the watch's own flash across restarts.

## Wardriving

On the boards with a GPS -- the T-Deck Plus, the T-Watch S3 Plus, the
Cardputer ADV with its Grove GPS, the Marauder V8, the Freenove S3 GPS
builds and a CYD with a GPS wired on -- **WARDRIVE** in Settings (WATCH
SETTINGS on the watch) opens a page of its own:

- **WARDRIVE** switches the GPS and the log on together. Only sightings made
  with a fresh fix are kept.
- **GPS**: the fix, the satellites, or why there is none yet.
- **THIS DRIVE**: networks and Bluetooth devices written since it was turned on.
- **FILE** (SD boards): the WiGLE file this drive is writing, `/wigle-YYYYMMDD-HHMM.csv`.
  **KEPT** (the watch): how much of its flash log is used.

**Getting it to WiGLE.** Every board can go through the web flasher:
**UPLOAD TO WIGLE** under AFTER INSTALLING takes your API name and token
from [wigle.net/account](https://wigle.net/account) and sends files straight
from the page to WiGLE: the watch's log from DOWNLOAD WIGLE FILE, or the
`wigle-*.csv` files off an SD card. Nothing passes through squachwatch.com,
and the name and token stay in your browser only if you tick the box.

The S3 boards with room for it -- **T-Deck Plus, T-Watch S3 Plus and the
Freenove S3 GPS builds** -- upload by themselves. **SEND KEY TO MY BOARD** on
the same panel gives the board your key over the cable, once. Then the
WARDRIVE page has:

- **UPLOAD NOW**: pauses the radios the way a WiFi update does, joins the
  strongest saved network (SETTINGS > WIFI NETWORKS), and sends what is new
  over HTTPS. The SD boards send each finished drive's file and move it to
  `/wigle-sent`; the watch sends what it has kept since its last upload.
- **AUTO UPLOAD**: ON CHARGER does that by itself, at most every half hour,
  when the board is on the charger, on the main screen and untouched for a
  minute.
- **WIGLE KEY** (whose it is) and **LAST UPLOAD** (when, and how many rows).

The CYDs and the Cardputer do not have the room for HTTPS, so their page says
to upload at squachwatch.com. A duress wipe forgets the key along with the
logs.

## The status light

The RGB LED on the back of the 2.8" CYD (on the front of the RL Phantom, and
a WS2812 on the Freenove ESP32-S3 2.8")
tells you what the screen is doing without the screen. Dark
when nothing is happening; three white flashes and a hold when something is,
for as long as the alert card is up; a double-blink for an unread message;
cyan while an update downloads and green or red for how it went. It goes
dark on the lock screen and through a wipe, so a duress restart looks like any
other restart from the back too.

**Settings → ALERTS → STATUS LIGHT**: the master switch, alerts and
messages on or off, brightness in seven steps, and a TEST row that plays the lot in six seconds. Boards whose LED pins
have not been checked (the AWOK and the 3.5") compile it out and say so on
that screen.

## SquachMesh

> **Work in progress.** Both halves are **off** until you turn them on, and one
> of them costs you something; the device asks before it lets you near the
> switch.

Two SquachWatches in range of each other notice, over a twenty-byte BLE advert.
On top of that a squad gets [messages](#messages), joining
[without typing](#joining-without-typing), a roster and a fox hunt,
[UPDATE SQUAD](#updating-the-squad) (one board telling the rest to update) and
**HEADS-UP**: a serious catch on your board (Flock, Axon, a skimmer, Raven, a
plate reader, a deauth flood, an evil twin or hacking gear; never trackers)
shows on your squad's screens as a banner for eight seconds, at most once a
minute. HEADS-UP in the SquachMesh menu switches it off.

The name others see is one row, **NAME** under SQUACHMESH: a curated one until
somebody types one on the payphone, where **SHUFFLE** steps through the curated
list. The wire format is unchanged, so boards on the original firmware still
see this one, in its default look, and the two can share a squad.

It is deliberately not a network. No pairing, no connection, no
acknowledgement, no retry — a broadcast that says who is here, and anybody in
earshot may or may not catch it. A peer is recognised inside the scan callback
and returns before the signature tables ever see it, so two of these can never
set each other off.

**Settings → SQUACHMESH**, and it asks first. `DETECT` is receive-only: you see
who is around and broadcast nothing at all. `TRANSMIT` is the
half that makes you visible, and a full-screen warning stands in front of that
menu spelling out what goes out, how often, and what somebody with a scanner
can reconstruct from it — a fixed address that never changes is a trail of
where you have been. Nothing is transmitted until you have read that and
chosen YES.

That warning is not a formality. Broadcasting a stable identifier at strangers
is the exact behaviour this device exists to catch other people's hardware
doing. Offering it is defensible; switching it on quietly would not be.

### Messages

Two SquachWatches that share a five-word phrase can message each other: one
of 48 ready-made lines, or up to 48 characters typed on the payphone or the
QWERTY board. A message arrives with the sender's name on it, and nothing is
sent until you have confirmed it.

**Settings → SQUACHMESH → MESSAGES**, then **PHRASE**: one of you ROLLs five
words and reads them out, the other ENTERs the same five. Setting a phrase
freezes the screen for about three seconds on purpose — it is 20,000 rounds of
PBKDF2, which every guess at your phrase has to pay too.

Messages are AES-128-CCM, keyed from the phrase, with a nonce that cannot
repeat even across a crash, and every board checks its cipher against frames
made by an independent implementation at each boot. What stays visible is
that you sent something, and when: the contents are encrypted, the fact of a
message is not.

### Joining without typing

The typed phrase is the reliable way in and always will be. The convenient
way is **ADD**, beside INVITE and HUNT on the SQUAD screen. Pick a board in range and tap it; their board asks them whether
they want in. Both screens then show the same four digits, which the two of
you compare out loud, and the phrase goes across sealed under a key that
exists for that one exchange and no other. The digits are derived from both
boards' keys, so a third board in the middle pretending to be each of you to
the other leaves the two screens disagreeing — say NO and nothing was sent.
The new member's board answers with a sealed hello the moment it has the
phrase, the inviter's shows **ADDED**, and both drop back to the main screen
on their own. If nothing comes back, the inviter's screen says so and offers
to show the phrase for typing.

Boards that have shown they hold your phrase read **MEMBER** on that screen,
and ADD only offers itself to strangers. Anyone with the phrase can invite
anyone; the phrase is the membership, and leaving somebody out means a new
phrase on every board.

### Your squad

**Settings → SQUACHMESH → SQUAD** is the roster: everybody who has ever been
heard holding your phrase, here or not, up to sixteen, kept across restarts.
Each member shows how many separate times you have met, those in range first. INVITE works when they
are here, AWAY says when they are not, and FORGET drops them after asking
once; they come back the next time they are heard with the phrase. A new
phrase clears the roster, because a new phrase is a new squad.

### Fox hunt

**HUNT** on either SQUAD screen aims HUNT MODE's signal gauge at that board.
It is the same meter the detector uses for a tag: no compass, so you turn
your body and walk toward where the needle does not fall. Two readings in a
row at arm's length and it counts as caught, and the light on the back
flashes green. The fox needs TRANSMIT on; the hunters need
DETECT on, which they have if they can see the SQUAD screen at all.

The eye on the PHRASE screen says **SHOWN** out of the box. Tap it to hide
them: the five words become dashes, the board never prints them, and the only way into the squad
from that board's side is ADD TO SQUAD, in person.

### Smaller things

- **The inbox.** The SQUAD screen keeps the last few messages, newest first; tap one to reply. They live in memory only and are
  gone after a restart.
- **Arrows on NEARBY.** Each device shows a green up-arrow when it has come
  closer since its last reading and a red down-arrow when it has moved away;
  under four dB of change shows nothing, which is what a still device does.
- **FILL on the message screen.** Eight openings that end in a blank, MEET AT,
  I'M AT, BACK IN and the rest; pick one and the keyboard opens with it typed.
- **Read receipts.** When a squad member opens your message their board says
  so, and yours shows a READ toast with their name. A reader with TRANSMIT off
  can't send one, so you see sent and never read, which is the truth.

### Updating the squad

**Settings → SYSTEM → UPDATE FIRMWARE → UPDATE SQUAD** tells every board in
range with your phrase to install the version this one is running. Each of
them shows a thirty-second countdown with SKIP, joins WiFi, installs the
signed release from squachwatch.com, restarts, and reports back by name to
the board that asked. The sender can share its own saved network with the
nudge, sealed with the phrase; the receiving boards use it once and forget it.

A board listens because it holds your phrase, which is the same trust it
already gives you for messages and the invite; **REMOTE UPDATE** on its
SECURITY screen turns that off for anyone who wants it off. A locked board
ignores the whole thing regardless. So the order on release day is: update
one board by hand, then UPDATE SQUAD from it.

## Project layout

```
SquachWatch-CYD/
├── platformio.ini
├── README.md
├── LICENSE
├── docs/
│   ├── FAQ.md                    (what it does, hardware, legality)
│   ├── DESIGN.md                 (the contract — single source of truth)
│   ├── BUILD.md                  (friendly walkthrough)
│   ├── PINOUT.md                 (CYD pin map)
│   ├── DETECTIONS.md             (per-signature provenance)
│   ├── CROWPANEL7.md             (the 7" CrowPanel: setup and testing)
│   ├── NM-CYD-C5.md              (the ESP32-C5 board: esptool route, every pin)
│   ├── TAB5.md                   (the M5Stack Tab5: P4 + C6, the radio link, status)
│   ├── CROWPANEL-P4.md           (the 10.1" CrowPanel P4: the Tab5 build on a GT911 panel, radio pins)
│   ├── WAVESHARE-C5-28.md        (the Waveshare C5 2.8": helper chip, touch, pins)
│   ├── LORA.md                   (LoRa research and the decoders behind it)
│   └── IDEAS.md                  (things worth building, with their cost)
├── include/
│   ├── state.h                   (DetectionType, Detection, Confidence)
│   ├── theme.h                   (palette, icons, chrome)
│   ├── signatures.h              (the tables and their lookups)
│   ├── detection.h
│   ├── remote_id.h               (ASTM F3411 decoder)
│   ├── clock.h                   (wall clock: NTP at the boot check, zones, the calendar)
│   ├── ignore_list.h             (per-device alert suppression)
│   ├── status_light.h            (the RGB LED and its rules)
│   ├── meshmsg.h                 (sealed frames: messages, emotes, nudges, invites)
│   ├── squachmesh.h              (the SquachMesh wire format -- read first)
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
│   ├── squachmesh.cpp            (SquachMesh encode/decode, no radio)
│   ├── meshtalk.cpp              (messages, the squad update, the invite)
│   ├── meshcrypto.cpp            (AES-CCM, PBKDF2, and X25519 for invites)
│   ├── status_light.cpp
│   ├── sd_log.cpp
│   └── ui_*.cpp
├── test/                         (host tests -- `make -C test`, no framework)
└── sim/                          (PC emulator — compiles src/ natively)
    ├── Makefile                  (`make` for the CLI, `make wasm` for the web build)
    ├── *.h                       (Arduino/TFT_eSPI/NVS shims)
    └── web/                      (the browser build)
```

## License

**GNU General Public License v3.0 (GPL-3.0).** See [LICENSE](LICENSE).

## Credits

- Flock Safety OUI research, and the Flock and Raven signatures added in
  v1.24.0: [@NitekryDPaul](https://x.com/NitekryDPaul),
  DeFlockJoplin, [`colonelpanichacks/flock-you`](https://github.com/colonelpanichacks/flock-you)
  (MIT).
- Axon / skimmer / SSID prefix data: compiled with assistance from
  Gemini (Google), expanded against public sources.
- 178 camera and glasses makers' OUIs, four camera company IDs and the
  HeyCyan glasses UUID: based on MaxIntel Scout by Ned Walsch,
  maxintel.org (MIT).
- The Cardputer Zero app (PR #159): **Bratag-labs**, with **apeacock**.
- Signatures added in v1.54.0 (police video, plate and traffic cameras,
  Verkada and Axis Bluetooth, Teal and Shield AI drones, Snap, GoPro,
  Insta360, PLAUD, wardrivers): identifiers from the open detectors listed
  in [docs/DETECTIONS.md](docs/DETECTIONS.md), including
  [OUI-SPY](https://github.com/colonelpanichacks) by **colonelpanichacks**,
  checked against the IEEE and Bluetooth SIG registries. Wardriver
  detection was asked for by **bakerandrewc** (#202).
- Seeed Studio Wio Tracker L2 Pro port (PR #170): **valleytechsolutions**.
- CHARGE MODE's battery gauge and voltage (PR #168): **MisterLotto**.
- LCDwiki ES3N28P build, and the silent-touch fix for the Freenove S3
  builds (PR #178): **kevinelliott**.
- AirTag manufacturer-data format: public Apple FindMy spec. The first AirTag
  payload check came from [nyanBOX](https://github.com/jbohack/nyanBOX)
  by **jbohack** (MIT). Telling a tag from an iPhone by the status byte follows
  [AirGuard](https://github.com/seemoo-lab/AirGuard) by **seemoo-lab**.
- SAY HI to a Pwnagotchi: the beacon it speaks is [pwngrid](https://github.com/evilsocket/pwngrid)'s,
  by **evilsocket**, and greeting one from a small board is the idea of
  [Palnagotchi](https://github.com/viniciusbo/m5-palnagotchi) by **viniciusbo**.
- RING, making a tracker play its sound: the idea came from **JBoHack**
  and **Hedge**. The sound commands are the ones
  [AirGuard](https://github.com/seemoo-lab/AirGuard) (seemoo-lab) documents.
- AWOK 2.4" board port (ESP32-Marauder V6.1 hardware): **bkbroiler**,
  who did the actual pin-mapping and shared-bus touch-calibration work
  that made this board possible.
- Elecrow CrowPanel Advance 7.0 port, the ESP32-S3 WiFi fix that keeps the
  S3 boards from waking up deaf, and the LoRa radio driver and every decoder
  on the T-Watches: **DH5DAX**.
- RockBase NM-CYD-C5 port, and its 5 GHz scanning: **quietradio**.
- GPS and wardriving to the SD card on the CYD, and the SD log's dates
  (PR #46): **jotra7**. The Marauder V8 wardrives with it.
- The Marauder V8 itself, and the Marauder project it comes from:
  **justcallmekoko**. HUMAN SENSING got going on
  [ESP32Marauder](https://github.com/justcallmekoko/ESP32Marauder)'s
  CsiMotionModel (MIT), which still runs it on the Tab5.
- SPECTRUM's raw radio capture: from
  [ESP-SDR](https://github.com/ESPARGOS/esp-sdr) by **ESPARGOS**
  (GPL-3.0-or-later).
- Freenove ESP32-S3 Display 2.8" port: **greasy-electronics**.
- Freenove 3.2" pin work: **DevOpsDAdams**.
- 3.5" capacitive (ESP32-3248S035C) build: **VV-B0Y**.
- Waveshare ESP32-C5-Touch-LCD-2.8 port: **bobsdinner-cell**.
- Waveshare ESP32-C5-Touch-LCD-3.5 port and its LC76G GPS: **slickrick773**.
- The E32R28T build with its battery reading: **phreakmonkey**.
- Meshtastic channels with 32-byte keys: **rbales79**. The Meshtastic Turbo
  presets: **Bandicoot**.
- The emulator building on macOS, and its incremental build: **aroth**.
- Testing every single build, boot loops and green skies included: **Houdini**.
- Bug reports that found real bugs: **rrahmani** (Remote ID never caught a
  real drone; photos and a diagnosis of the 3.5" drawing half its screen
  twice), **bradshapiro59** (phantom Flock alerts from garbage Bluetooth
  names; Bluetooth addresses printed back to front) and **philchamp51**
  (that same 3.5" bug).

## Status

**Shipping.** Releases are cut by pushing a `v*.*.*` tag; the flasher above
is rebuilt and redeployed by the same CI run, so the web flasher always
matches the newest release.

Detection is reliable for the high-priority targets (Flock, Axon, skimmer,
camera glasses). Remote ID and iBeacon are exact-format matches. Raven,
generic ALPR and the Google tracker network are best-effort — see
[docs/DETECTIONS.md](docs/DETECTIONS.md) for per-signature provenance and
the confidence each one earns.

Verified on real hardware. There is also a PC emulator in `sim/` that
compiles the actual `src/` against shims, and a host test suite in `test/`
(`make -C test`) covering the decoders, the signature tables and the
emulator's own fidelity to the display library.
