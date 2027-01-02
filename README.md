# SquachWatch-CYD

> Surveillance-device detector for the ESP32-2432S028R ("Cheap Yellow Display"), and a growing list of other ESP32 boards.

SquachWatch-CYD sniffs WiFi and Bluetooth for known wireless signatures
of Flock Safety cameras, Axon body cameras, recording glasses, card
skimmers, AirTags, drones, proximity beacons and pentest hardware. On the
2.8" CYD it listens on 2.4 GHz and runs standalone on the bare board — no
PC, no extras, just plug it into USB. A few other boards hear more: the
ESP32-C5 boards scan 5 GHz as well, the T-Watch S3 and the T-Deck Plus listen
to LoRa, and some boards have GPS (see [Boards](#boards)).

The UI is a vaporwave-themed take on the **SquachWare** aesthetic: matrix
digital rain, Squachy the mascot, full-screen dramatic ALERT overlays, and
the glitchy SquachWatch wordmark.

<p align="center">
  <a href="https://squachwatch.com/emulator/" title="Drive it in your browser">
    <img src="docs/demo.gif" width="640"
         alt="SquachWatch booting with the Cold Open: static, WE INTERRUPT, the painted Squachy and THIS IS SQUACHWATCH; then NEWSROOM, with the anchor desk and BREAKING NEWS for a drone; then Squachy as the SHAMBLER zombie on the synthwave sunset, a Flock camera detection card, his reaction, and a visiting SquachWatch in VOID EYE saying hello; and last, the signal hijacked by Kittens up close, yelling about a file called PASSWORDS">
  </a>
</p>

<p align="center">
  <b>That is the firmware itself, not a mockup.</b><br>
  Every frame above was rendered by the same C++ that runs on the board,
  compiled for a PC.<br>
  <a href="https://squachwatch.com/emulator/"><b>Click it to drive it in your browser &rarr;</b></a>
</p>

## Four modes: Squachy, the desk, the data, or the news

<p align="center">
  <img src="docs/modes.png" width="880"
       alt="The same board in its three modes: Squachy on the main screen, the desk clock, and TERMINAL MODE's dashboard of windows">
</p>

The **MODE** button, bottom right, steps through four ways of using the same
detector. Detection never changes between them; only the screen does.

- **Normal.** Squachy, the counters, the backgrounds and the pets. The fun one.
- **NEWSROOM.** The detection log as a late-night newscast: every device in
  the room is a guest, a serious catch is BREAKING NEWS, and every third
  episode the cast goes to the movies. See [NEWSROOM](#newsroom) below.
- **TERMINAL MODE.** No mascot, no animation: a desktop of windows built for
  people who want the tool. A **LOG** of every device you can sort by time,
  kind, device or signal (tap a heading, tap again to flip it), an **AIR**
  graph of how busy the airwaves are, **COUNTS** by kind, and the **LATEST**
  catch. Tap a line (or LATEST) for WATCH, HUNT, INFO or IGNORE. Alerts still
  take the full screen. It stays on through restarts until you change it.
  Left alone for 3 seconds it rests: 4 redraws a second, then 2 after 30
  seconds with the processor slowed down. Scanning carries on at full speed,
  and a touch, a key or a new catch wakes it at once. (Not on the Tab5 or
  the 7" CrowPanel.)
- **Desk.** A big clock with Squachy under it, a focus timer, and a small card
  when something turns up. Made to sit on a desk all day.

From the main screen MODE opens NEWSROOM; the MODE chip on the show goes to
TERMINAL MODE; MODE there opens the desk; MODE on the desk brings Squachy
back. (On the StickS3 that button is FOB, its
keychain mode, so NEWSROOM and TERMINAL MODE are rows in its Settings
instead.)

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
| `HACKER` | Flipper Zero, Pwnagotchi, WiFi Pineapple, ESP deauthers, wardrivers (WardriveESP, GhostESP, Piglet), a Biscuit, a nyanBOX | Flipper Zero's service UUIDs `0x3081`–`0x3083` and its name (not Flipper's company ID or OUI, which the BUSY Bar desk sign uses); the Pwnagotchi's own beacon payload; the nyanBOX's own service ID; `Pineapple_` and `pwned` SSIDs; one radio using four or more network names in two minutes (karma) |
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
screen's CAM column, with the cameras, because that is the question the
column answers in a strange room: what in here is recording? Sonos is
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
| 2.8" CYD — ESP32-2432S028R | Yes | Ships with an ST7789 or an ILI9341 screen depending on the batch, and the flasher has both. A solid white screen means try the other one. Plug a GPS module into P3 and it is found by itself, for positions and wardriving: [docs/PINOUT.md](docs/PINOUT.md#gps-module-on-a-cyd) |
| DIYmalls 2.8" — JC2432W328C (capacitive) | Yes | Uses the shared ST7789 `cyd` / `cyd-fast` firmware with runtime touchscreen detection. [Hardware guide](docs/DIYMALLS-28.md) |
| 3.2" capacitive — ESP32-2432S032C | Yes | IPS screen, capacitive touch |
| 3.2" resistive — Freenove FNK0103 | Yes | IPS screen |
| RL Phantom 2.4" — ESP32-2432S024R | Yes | Status light on the front |
| AWOK 2.4" — ESP32 Marauder v6.1 | Yes | |
| 3.5" resistive / capacitive — ESP32-3248S035R / C | Yes | Finds a [GPS module](docs/PINOUT.md#gps-module-on-a-cyd) plugged into P3, as the 2.8" does |
| ESP32-32E 2.8" / 3.5" — E32R28T / E32R35T | Via another build | Takes the 2.8" CYD ILI9341 build and the 3.5" resistive one; type the code into the flasher's board finder. The 3.5" finds a [GPS module](docs/PINOUT.md#gps-module-on-a-cyd) on its I2C plug. For battery monitoring and speaker support on the 2.8" ILI9341, use the [cyd-e32r28t USB build](docs/BUILD.md#e32r28t). |
| Freenove ESP32-S3 2.8" — FNK0104B | Yes | Capacitive touch, SDMMC card slot, WS2812 light, battery connector. Runs its screen at 40 MHz, the flasher's default and the one to use. 80 MHz under Advanced is a little faster but flickers or tears on some of these panels. A GPS module on its UART port has its own row on the flasher's test list (?lab=1) for now, tested by imubergeek, also on 40 MHz by default. Pins in [docs/PINOUT.md](docs/PINOUT.md) |
| Freenove ESP32-S3 4.0" — FNK0104S | Community BETA, first release in `?lab=1` | 320×480 ST7796 SPI, FT6336 touch, ES8311 speaker, SDMMC and PSRAM. `pio run -e freenove-s3-40`. See [board notes and tested features](docs/FREENOVE-S3-40.md). |
| Freenove ESP32-S3 3.5" — FNK0104N | BETA | The black 3.5": a 320×480 panel on its own QSPI driver, capacitive touch, SDMMC card slot, WS2812 light, battery connector. Big text, and pets at double size |
| Waveshare ESP32-S3-Touch-LCD-3.5 / -C | Community, test list (?lab=1) | 320×480 ST7796, FT6336 touch, AXP2101 battery gauge, RTC, speaker, SD. No LoRa or status light. Tested by Heerinks on a 3.5-C (display, touch, battery, SD card with the Theater HD pack, speaker); the RTC backup and the GPS build are untested. `pio run -e waveshare-s3-35 -t upload`. [docs/WAVESHARE-S3-35.md](docs/WAVESHARE-S3-35.md) |
| Waveshare ESP32-S3-Touch-LCD-3.5B / 3.5B-C | Community, test list (?lab=1) | The 3.5's sibling with an AXS15231B display on QSPI, a different board: `pio run -e waveshare-s3-35b -t upload`. Tested by Jester-X1 on a 3.5B (display and touch); the 3.5B-C is untried, and SD card, speaker and the RTC are untested. [docs/WAVESHARE-S3-35.md](docs/WAVESHARE-S3-35.md) |
| Elecrow CrowPanel Advance 7.0 | BETA | 800×480, drawn at 400×240 doubled on purpose. Has a buzzer, silent unless you switch it on. [docs/CROWPANEL7.md](docs/CROWPANEL7.md) |
| RockBase NM-CYD-C5 | Yes | The 2.8" CYD's glass on an ESP32-C5, the first RISC-V chip here. Scans **5 GHz** too (WIFI BANDS in Settings). [docs/NM-CYD-C5.md](docs/NM-CYD-C5.md) |
| Marauder V8 (justcallmekoko) | Yes | The ESP32-C5 Marauder: 2.8" screen, GPS for **wardriving** to the SD card (a WiGLE file), and a battery gauge. Scans 5 GHz too |
| Waveshare ESP32-C5-Touch-LCD-3.5 | BETA (build it yourself) | An ESP32-C5 with a 3.5" 320×480 capacitive touchscreen, speaker and battery. Scans 5 GHz too. `pio run -e ws-c5-35 -t upload`, or `ws-c5-35-gps` with Waveshare's LC76G GPS on the header. [docs/WAVESHARE-C5-35.md](docs/WAVESHARE-C5-35.md) |
| Waveshare ESP32-C5-Touch-LCD-2.8 | BETA | An ESP32-C5 with a 2.8" capacitive touchscreen and 32 MB flash. Scans 5 GHz too. Not yet on the flasher: `pio run -e waveshare-c5-28 -t upload`. [docs/WAVESHARE-C5-28.md](docs/WAVESHARE-C5-28.md) |
| LilyGo T-Deck Plus | Yes | ESP32-S3 handheld: 2.8" screen, capacitive touch, a real keyboard that types into the message and password screens, speaker, GPS for **wardriving**, SD card, 2000 mAh battery, and **LoRa**: it listens to Meshtastic and MeshCore at once like the T-Watch, and can **send** to their public channels from the keyboard (off until you turn on LORA TX), with private messages too. The trackball moves a cursor through every screen and presses where it is; Backspace is BACK. LoRa details in [docs/LORA.md](docs/LORA.md#on-the-lilygo-t-deck-plus), pins in [docs/PINOUT.md](docs/PINOUT.md) |
| MeowKit-S3 (the Kickstarter MeowKit) | Yes | ESP32-S3 handheld: 320×240 screen, capacitive touch, joystick and A/B buttons that drive the cursor (A presses, B is BACK), the power button for POCKET MODE, battery readout, SD card. On the web flasher: pick the CH340 port when the browser asks. Back its own firmware up first if you may want it back. [docs/MEOWKIT.md](docs/MEOWKIT.md) |
| M5Stack Tough | Community, test list (?lab=1) | 320×240 screen with capacitive touch, microSD, speaker. No status light and no BOOT button. Tested by electromechpro. `pio run -e m5tough` |
| M5Stack CoreS3 | Experimental | 320×240 capacitive touchscreen, PMIC-controlled brightness, 2.4 GHz WiFi, BLE, microSD, speaker alerts and battery gauge. Build with `pio run -e cores3`. Upload over USB-C with `pio run -e cores3 -t upload`. Optional M5Stack CardKB on red Port A (I²C): arrows move the highlight, Tab cycles targets, Enter selects, and Esc goes back. Type directly in name, message, WiFi and PIN fields. Optional NMEA GPS on blue Port C (module TX to GPIO18). Use the serial command GPS STATUS to check reception. |
| Seeed Studio Wio Tracker L2 Pro (LCD) | BETA | 320×240 touch, Wi-Fi and BLE, GPS, microSD, speaker and SX1262. Tap the LoRa compose field to type a channel message or DM. [Board notes and build instructions](docs/WIO-TRACKER-L2-PRO.md) |
| M5Stack StickS3 | Yes | 1.14" screen, landscape, two buttons. A keychain: shake and knock poke Squachy, FOB MODE. [docs/SMALL-BOARDS.md](docs/SMALL-BOARDS.md) |
| M5Stack Cardputer ADV | Yes | Driven from its keyboard, with hotkeys. Not the original Cardputer. SD card, the XL mod EXT screen, and a Grove GPS for **wardriving**. [docs/SMALL-BOARDS.md](docs/SMALL-BOARDS.md) |
| LilyGo T-Watch S3 / S3 Plus | Yes | On your wrist, with a battery and a buzz. Listens to **LoRa**; the S3 Plus adds **GPS**. See [On the watch](#on-the-watch) |
| M5Stack Tab5 | Yes | 5" 1280×720 tablet on an ESP32-P4, whose radio is a separate ESP32-C6. WiFi and Bluetooth detection both work. On its first boot it offers a one-time update for the radio chip (about 15 seconds; keep it plugged in). Reads a microSD card (the HD movie pack), and Alley Cat is built in. Has its speaker and a battery meter. [docs/TAB5.md](docs/TAB5.md) |
| Elecrow CrowPanel Advanced 10.1" ESP32-P4 | Community, test list (?lab=1) | 1024×600 touchscreen on an ESP32-P4 with an ESP32-C6 radio: the Tab5's build in a bigger frame. WiFi and Bluetooth detection both work. Tested by ak-rex. `pio run -e crowpanel-p4`. [docs/CROWPANEL-P4.md](docs/CROWPANEL-P4.md) |
| 2.4" CYD with an ST7789 — ESP32-2432S024R | Community, test list (?lab=1) | The RL Phantom's wiring with an ST7789 screen. Tested by IMXNOOBX |
| Hosyond / LCDWiki 4.0" CYD — E32R40T | Community, test list (?lab=1) | 320×480 ST7796S, resistive touch, speaker. Tested by mjwgeek |
| 2.8" ILI9341 CYD with dead touch — Freenove FNK0114F and others | Community, test list (?lab=1) | The 2.8" CYD's screen and pins with the touch chip on the screen's own wires: on the usual ILI9341 build the picture is right and touch does nothing. Wiring and fix by jabone. `pio run -e cyd-ili9341-shared` |
| Elecrow CrowPanel ESP32 Miner 2.8" — DHM04728D | Community, test list (?lab=1) | ILI9341, resistive touch on the screen's wires. No status light. Pins from erikpunch. `pio run -e crowpanel28` |
| Wireless-Tag WT32-SC01 | Community, test list (?lab=1) | 3.5" ST7796 with FT6336 capacitive touch on an ESP32-WROVER. Tested by thumpersecure. `pio run -e wt32-sc01` |
| M5Stack Cardputer Zero | BETA, Linux app ([download](#cardputer-zero)) | Not firmware: SquachWatch as a Linux program on the Cardputer Zero (Raspberry Pi CM0). **Needs a USB WiFi adapter that supports monitor mode**: the built-in WiFi can't sniff, so without one it only sees Bluetooth. Grove GPS and the Cap LoRa-1262 optional. By Bratag-labs. See [Cardputer Zero](#cardputer-zero) |
| ZLX-ESP32-2 | Community, test list (?lab=1) | An ESP32-C5 with a 2.8" ST7789 and resistive touch, GPS header, speaker. Scans 5 GHz too. Tested by Alpine74Rocket |
| NMTech NM-Display 2.8 | Community, test list (?lab=1) | ESP32-S3, 2.8" ST7789, capacitive touch, SDMMC card slot, speaker, battery through its AXP2101, QMI8658 motion sensor (shake to wake, the screen turns with the board). No status light (the board has none). Tested by jcarr. `pio run -e nmtech28`. Pins in [docs/PINOUT.md](docs/PINOUT.md) |
| Waveshare ESP32-S3-Touch-AMOLED-1.75C | Community, test list (?lab=1) | A 1.75" round 466×466 AMOLED with capacitive touch and a battery gauge. Draws the T-Watch's 240×240 layout scaled into the disc. [docs/WAVESHARE-S3-AMOLED-175.md](docs/WAVESHARE-S3-AMOLED-175.md) |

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
While it downloads, the screen turns into a broadcast: "UPDATE IN PROGRESS.
DON'T TOUCH THAT DIAL." (on boards with PSRAM, and on every classic board,
whose updater draws it; the others keep the plain progress bar).

### More room on the classic boards (v1.54.0)

The ESP32 CYDs and their cousins (every 2.4", 2.8", 3.2", 3.5" and 4.0" CYD,
the AWOK and the RL Phantom) used to keep two copies of SquachWatch, each
in 1.9 MB, and were 96% full. From v1.54.0 they keep a small **updater**
(1 MB) and one **2.75 MB** SquachWatch: about 900 KB more room, which is
where the boot intro came from. Your settings, log and history come along.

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
something newer knows without touching WiFi. Either way a **SquachWatch
Setup** window opens over the main screen after the intro, run by an actual
wizard, with what's new in it. **Update now** downloads and installs it
without asking again. **Later** (or a tap outside) closes it and keeps it
away for the next five starts, unless something newer still comes out. Left
alone for a minute, it closes by itself and asks again at the next start.
Until you install it, the SYSTEM row reads UPDATE and UPDATE FIRMWARE names
the version.

**NEWS FEED** under Settings > WIFI (off from new) rides along on that boot
visit: the board also asks news.squachwatch.com for about a dozen real
headlines from Hacker News, CISA, EFF and OWASP's tool releases, already
cleaned up and filtered there (tools/news-feed). NEWSROOM then runs them
along the bottom as HEADLINES, and the anchor reads one on THE WIRE.
Headlines older than a day and a half drop out. It only ever fetches at
boot, so a board left running for days shows the show's own news after that.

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
2. **Cold Open** plays: a pirate broadcast on CH 1337, Squachy talking to
   camera, the SQUACHWATCH banner with the build's own version (from
   `git describe`, so a working-tree build says so), then straight to the
   main screen. About 6.5 seconds on power-on and on the first boot of a
   new version, 3.6 when the board restarts itself; a tap skips it. After
   a crash the old splash comes back with the crash card instead.
3. The main screen appears: your chosen background, Squachy, and a counter
   button along the top for each kind of thing in range. He says something
   reassuring every thirty seconds.
4. The three soft buttons at the bottom:
   - **`[ SCAN ]`** — listens to Bluetooth, then WiFi, one after the other,
     and shows everything it hears on a radar: the closer to the middle, the
     stronger the signal. (The rings are real; the direction isn't, because
     one antenna can't tell.) Then it's a list with tabs for Bluetooth and
     WiFi, in plain words. Tap a result for its card, **MAP** for the radar
     again, **AGAIN** for another go. Alerts pause while it listens, and the
     WiFi sweep only listens; it sends nothing. **SERIOUS MODE** keeps its
     plain picker: **`[ BLE ]`** **`[ WIFI ]`** **`[ BACK ]`**.
   - **`[ LOG ]`** — open the detection log, each device once, with what is
     here now on top. The four buttons above it show everything, the serious
     ones, trackers or cameras. **`[ 1/2 > ]`** at the bottom turns the page
     (hold it to keep turning), and dragging still works. It survives a
     restart: about 1,800 sightings are kept in flash.
   - **`[ MODE ]`** — the next mode: the desk clock, then TERMINAL MODE,
     then NEWSROOM, then back to Squachy (see [Four modes](#four-modes-squachy-the-desk-the-data-or-the-news)).
   - On the LOG screen **`[ CLR ]`** wipes the log. It asks once.

   A tap near the left or right edge of the main screen changes the
   background (right edge forward, left edge back), unless **LOCK
   BACKGROUND** is on. Squachy likes a tap or a stroke (that's petting him);
   a fast swipe across him sends him sliding into the wall; press and hold
   to pick him up.
5. When something is detected, the device **flashes a full-screen ALERT**:
   a header strip in the detection's own colour with the type in the
   Bangers face, a data plate with the vendor, the device's own name where
   it broadcasts one, its MAC and a signal meter, and a gauge showing what
   was found with the instrument grid over it. Tap anywhere to dismiss
   early, or it clears itself after 10 seconds. A device on your watch list
   gets LOCKED ON instead, which waits for your tap (see
   [Alert controls](#alert-controls)).
6. **Police gear** (body cameras, in-car video, holster sensors: what an
   officer or a patrol car carries) is meant to be impossible to miss.
   The whole screen goes red and blue, then a card of its own says what it is,
   how close and where to look, with its lights going for as long as it's up:
   30 seconds, or until you tap **GOT IT**, **HUNT** or **SNOOZE**. It comes up over the menus, the desk
   clock and NEWSROOM, plays its sound and buzzes again, and turns the screen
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

On the Freenove S3 boards and the T-Deck, **Settings → WIFI → SHARE LOGS** serves those
files and the black box to a browser on your own WiFi; see
[docs/LOG-SHARE.md](docs/LOG-SHARE.md).

**Settings** (the three lines, top left) opens on eight big buttons, and
nothing in it scrolls:

| Button | What is in it |
|---|---|
| **ALERTS** | What to detect, how sure it must be, your watch list, MY ALERTS, what you ignored, the alert card's look, the status light, sound |
| **SQUACHY** | Outfit, pet, size, shades, how much he talks, random encounters |
| **SCREEN** | Brightness, theme, background, button style, text size, rotation lock |
| **TOOLS** | RADIO TOOLS (Human Sensing and Spectrum), the desk clock, SERIOUS MODE, power saver, wardriving |
| **TROPHIES** | Bingo, the SQUACHY-DEX, the cryptid guide, the field journal, his diary |
| **SQUAD** | SquachMesh |
| **WIFI** | Your networks, updates, news headlines |
| **SYSTEM** | PIN lock, privacy, touch calibration, diagnostics, resets |

Each opens as two columns of buttons, with **MORE** where there are more. A
setting with a list of choices shows all of them at once: tap the one you
want. **?** and then a setting says what it does. A setting you have changed
wears a dot. **BIGGER BUTTONS** under SYSTEM shows fewer at twice the size,
for a screen that is hard to hit or for gloves. **RESTORE DEFAULTS** there
puts every setting back, keeping your squad, WiFi networks, MY ALERTS, log
and unlocks. Removing a saved network, a MY ALERT or an ignored device
happens at once, with a six-second **UNDO** strip in case your thumb slipped.
(The StickS3 and the Cardputer ADV have no touch screen, so theirs is still a
list, with APPEARANCE and SYSTEM pages.)

**MODE** on the main screen opens a page of its own: SQUACHY, NEWSROOM,
TERMINAL, DESK CLOCK, SERIOUS MODE and RADIO TOOLS. Tap the one you want.
Each has MODE or BACK on it, so none of them is a dead end.

### The clock

Most boards have no GPS. The ones that do (the T-Watch S3 Plus, the T-Deck
Plus, the Marauder V8, the Cardputer ADV with a Grove GPS, the Freenove S3
GPS builds, and a CYD with a module plugged in) set their clock from it when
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
tag, the hour lines and the desk digits wait for a real answer. After seven
cold boots in a row on a guess, the December look stops trusting it too.

Once it is set, the LOG shows the real time of each catch (or the date, for
one from another day); the alert card says **AT NIGHT** for anything caught
between eleven and five, and Squachy's line sharpens to match; he says hello
once a day with the date in it, knows whether it's Monday, lunch, the three
o'clock slump or two in the morning, and counts the days since the board
first knew the date: a week, a month, a hundred days, a year.

**BANTER** under Settings > SQUACHY sets how much he talks when nothing is
happening: IMPORTANT (idle chatter off; he still speaks for a catch, a
message, a newer release and the daily hello), LESS, NORMAL or MORE. The
set pieces two Squachys act out follow the same setting.

### Desk mode

<p align="center">
  <img src="docs/desk-mode.gif" width="640"
       alt="Desk mode: the date and time in big digits over the fire scene with Squachy talking below; a catch appears as a small card; a squad message drops out from behind the clock with the sender's polaroid; the focus timer starts; the LOG shows real times; the time zone card asks once.">
</p>

**MODE** and then **DESK CLOCK** turns the board
into the thing beside the keyboard: your background, the date and the time in big seven-segment
digits on a plate over it, Squachy underneath doing what he does, and a
focus timer. **FOCUS 25** starts twenty-five minutes: the scene clears, he
goes still and quiet, and when it runs out the light on the back goes
green, he tells you to stand up, and a five-minute break counts down on its
own. A tap on the running timer stops it. The desk keeps its own
background, picked with a tap at the left or right edge and remembered
separately from the main screen's; a tap at either end of the DIGITAL or
BANGERS clock changes what plays inside it. Detection keeps running behind all of
it: by default a catch shows as a small card by the buttons instead of the
full ALERT (tap it for the full card; DESK ALERT below changes that), and a
squad message stands where Squachy
stands, as a polaroid of the sender's Squachy with his name in the margin,
the message on a note beside it and the time it came, until you tap it.
The power saver never dims this screen.

**Settings → DESK SETTINGS** is the desk's own page (the gear on the desk
opens it too):

| Row | What it does |
|---|---|
| **OPEN DESK** | Goes to the desk |
| **BACKGROUND** | The desk's scene, separate from the main screen's |
| **CLOCK STYLE** | DIGITAL (seven-segment), BANGERS, FLIP CLOCK (the cards drop as the time changes) or GLOW TUBES (lit glass tubes on a wooden base) |
| **CLOCK SIZE** | SMALL, MEDIUM, LARGE or X-LARGE. A size that would not fit across the screen is held back, so on narrow or upright screens X-LARGE may look no bigger than LARGE |
| **CLOCK BG** | What plays inside the clock: PLAIN, RAIN, SNOW, TOASTERS, FIRE, STARFIELD or FIREFLIES. Only DIGITAL and BANGERS have it, the other two come in cases of their own |
| **CLOCK FORMAT** | 12 HOUR or 24 HOUR |
| **DESK ALERT** | What a catch does on the desk: CARD (the small card, the default), BIG CARD (a box over most of the screen for a few seconds) or FULL SCREEN (straight to the full ALERT). A tap on either card opens the full alert |
| **ZONE** | Your time zone |
| **SQUAD ON DESK** | Whether visiting squad members turn up under the clock at all. OFF by default |
| **HOW MANY** | How many of them, the same choices as the SquachMesh menu's CROWD. Follows CROWD until you change it |
| **VISITOR** | With one visitor: CHATS (the two of them talk in place, bigger, with their words up on the clock) or FULL VISIT (the main screen's whole visit: walk in, high five, set pieces, emotes) |

### NEWSROOM

<p align="center">
  <img src="docs/newsroom.gif" width="640"
       alt="NEWSROOM on a 2.8 inch CYD: the TONIGHT headlines and the HTP NEWS logo over a turning globe; Squachy at the anchor desk with a COMING UP list; BREAKING NEWS in big block letters on a red band, then a DRONE alert card with TAP FOR MORE INFO; the anchor reading an OWASP release off the wire; movie night from the back row, five heads in the dark heckling the screen; and a rainbow shooting star with The More You Know written along its trail.">
</p>

**MODE** on the main screen turns the board into a late-night news channel
about the room it's in. Detection is exactly the same as on every other
screen; the show is the log told better. It stays on through restarts until
MODE moves you on to TERMINAL MODE.

<p align="center">
  <img src="docs/sw.gif" width="640"
       alt="[sw] squachwatch on a 2.8 inch CYD: white words on black; the late-night call-in set with a caller in signal bars and then Kittens on line 2; the [sw] KITCHEN going up in flames until colour bars and TECHNICAL DIFFICULTIES; an ad for this ad zooming into itself; then WE INTERRUPT THIS PROGRAM and Kittens up close, yelling about a file called PASSWORDS.">
</p>

- **The desk.** Squachy or one of ten other anchors (each with a shift: the
  Elder on mornings, Dale or Nightdesk late, Captain Signal on weekends)
  reads the night's stories. Each catch walks on as a guest on the monitor
  over the anchor's shoulder, played by Squachy in a costume for its kind.
  **TAP FOR MORE INFO** opens its real alert card, and BACK returns to the
  show where it left off.
- **Between stories.** Field reports, case files, BY THE NUMBERS, the signal
  weather (WiFi by channel), the staff's own segments (Signal Traffic, The
  Markets, In Memoriam, Corrections, Cold Case and more), commercials for
  the outfits and pets, viewer mail from your squad, and bloopers. The lines
  come off a deck, so nobody repeats until the rest have been said.
- **The showpieces.** One a show, in turn. **CHOPPER 1337** flies over hills
  that are tonight's devices, taller for a stronger signal. **THE MAIN
  EVENT** is two of tonight's gadgets boxing, best of three: tap **PLAY** to
  take over, then PUNCH, BLOCK and SPECIAL. **GREETZ** is a 1980s cracktro
  that thanks what the board caught. **TAKE IT APART** opens up one gadget
  and says what each part does; tap the words for the next part.
- **The band.** Every other show closes with Kilowatt, a one-man band with a
  guitar made from a CYD. The WiFi router is on drums: it hits one each time
  your board hears a packet. There are 11 songs with words to follow, one
  solo with one note in it, and four ways for it to go wrong. Set **THE BAND**
  to **FAV** under **SHOWS** on the remote for a song every show, or **OFF** for
  none.
- **BREAKING NEWS.** A serious catch cuts in, but only the first time the
  show sees that device, and again if a tracker starts following you.
  Repeats stay in the log and the stories. Its WHAT TO DO card has steps for
  that kind of device, and a
  **YAH, I KNOW** button in the ticker: a tap snoozes that device for an
  hour, the same as SNOOZE on the alert card. Three or more at once share
  one ROUNDUP.
- **Movie night.** Every third episode: a feature picked from what the board
  heard tonight, a 1950s safety short, trailers and serials, heckled from
  the back row. Twenty-seven features, twelve of them parodies: Pulp
  Firmware, The Mactrix, Hackers in the Break Room, The Boonies, Project Hail
  Packet, Silicon Hollow, Arrested Download, Hungry Teen Router Force,
  Jurassic Parking, T.A.G. Phones Home, Mission: Impractical, and Back to the
  Factory. Every one has two sets of heckles, so a rerun is not a rerun.
  **SWT3K** on the remote stays at the movies. Only a tracker that has
  followed you through two stops interrupts, and the movie picks up after.
- **SquachWatch Theater.** Boards with a microSD slot play real films and
  games from the card: unzip a movie pack onto it (the flasher's MOVIE PACK
  button, or the zips on the
  [v1.55.2 release page](https://github.com/skizzophrenic/SquachWatch-CYD/releases/tag/v1.55.2))
  and the remote grows **MOVIES** and **GAMES**. Five films with the back row
  talking through every one (A Trip to the Moon, A Is for Atom,
  Design for Dreaming, Destination Earth, and Tears of Steel,
  (CC) Blender Foundation, mango.blender.org), five
  pick-what-happens games (HACK THE PLANET, SQUACHY ON THE MOON, MARS NEEDS
  A SASQUATCH, BLURRY, and THE THING IN THE PINES, a campfire horror with
  nine endings and things to find), and bumpers between the shows. NOW
  SHOWING lists what the card holds; a game puts its choices in big buttons
  under the picture, and **TV** on the strip opens the remote if you want
  out. The regular pack is
  for the classic ESP32 boards, the HD pack for the S3 boards and the Tab5;
  the flasher offers the one your board plays. Films keep playing with the
  detector running, and a catch still gets its ticker line. On the S3 boards
  with a speaker a film can carry a soundtrack (a `.wav` beside it; Tears of
  Steel in the HD pack has one); **SOUND** on the remote turns it on and off.
- **It remembers.** Episodes count up, devices seen on three days join THE
  CAST OF HTP, mornings, Fridays and holidays look different, Sundays get THIS
  WEEK ON HTP, and from 3 to 6 AM the channel turns into **[sw] squachwatch**
  (below).
- **[sw] squachwatch.** White lowercase words on black, a call-in hour on a
  late-night set where the guest only answers in signal bars until Kittens
  takes line 2, a cooking hour with M3@TY that burns the kitchen down to
  TECHNICAL DIFFICULTIES, infomercials for nothing (one is an ad for this
  ad, punching into itself), a loop the back row notices, and a late movie
  once an hour. With no clock set it takes over for twenty minutes about
  every two hours anyway ("it is 3 am somewhere"). NEXT sends it back to the
  news; the faint **[sw]** in the remote's bottom-left corner turns it on or
  off any time.
- **WE INTERRUPT THIS PROGRAM.** About once an hour the signal gets hijacked
  between segments: static, the WE INTERRUPT card, and one of the cast up
  close on spinning wireframe, stuttering through a line (the Void, M3@TY,
  T0@$TY, Kittens, or on boards with the boot intro, the painted Squachy).
  Never during movie night, BREAKING NEWS or [sw]. A tap sends it away.
- **Real headlines.** With **NEWS FEED** on (Settings → SYSTEM, off from new)
  the ticker runs real security headlines and the anchor reads one on THE
  WIRE. See [Knowing there is an update](#knowing-there-is-an-update) for
  what it fetches and when.

**Working it:**

| Do this | What happens |
|---|---|
| Tap an empty spot | The remote: **NEXT** skips, **SWT3K** goes to the show's own movie night, **MOVIES** and **GAMES** list the card (NOW SHOWING), **SHOWS** sets each segment on, favourite or off. Along the bottom: **SOUND** (speaker boards), a **SLEEP** timer, **SPEED** (1/2X to 2X) and **TEXT**. It closes itself after 15 seconds |
| **MODE** and the **☰** key on the remote | MODE steps to TERMINAL MODE (then the desk, then Squachy); ☰ opens Settings, and BACK returns to the show |
| Tap the faint **[sw]** in the remote's bottom-left corner | [sw] squachwatch now, or back to the news if it's on |
| Tap during WE INTERRUPT | Back to the show straight away |
| Tap **IN RANGE** on the strip | Opens the LOG; BACK comes back to the show |
| Tap **CALL** on the desk | The anchor takes your call with true facts about the room |
| Tap **TAP FOR MORE INFO** | The catch's real alert card |
| Hold anywhere for 1.5 s | Leaves the show for the main screen |
| **MODE** chip | On to TERMINAL MODE (then the desk, then Squachy) |
| T-Deck keyboard light | Settings → SCREEN → **KEYBOARD LIGHT**: on, the keys are lit while the screen is. Off, ALT+B switches them as before |
| T-Deck trackball | Press for the remote, roll right to skip; with the remote up the ball moves between its keys. Holding it 2 s is still POCKET MODE |

The serial console's `NEWSROOM` command opens it from any home screen. It
is not in the old two-slot build a classic CYD uses only to make the
[move to the new layout](#more-room-on-the-classic-boards-v1540); once the
board is on the new layout, MODE finds it.

### Field guide

<p align="center">
  <img src="docs/field-guide.png" width="656"
       alt="Four pages of the field guide on a 2.8 inch CYD: the front page with OUTDOORS, HOUSE, CAR, WEATHER, SPY STUFF, TECH, WORKSHOP and GET READY; I FOUND A TRACKER asking if you feel safe right now; a figure eight loop tying itself; and the night sky with the North Star marked">
</p>

**BETA, on the 2.8" CYD and the Wio Tracker L2 Pro.** A book on the SD card for
when you're in a jam: outdoors, the house, the car, the weather, trackers, the
internet, a board that won't flash. It asks a short question, you tap yes or no, and it gives you the
next thing to do. There are knots that tie themselves, a compass that uses the
sun, a unit converter, packing lists you can tick off, big phrases to hold up
in twelve languages, and a look inside an AirTag and a doorbell. It works with
no WiFi and no phone, and alerts still come through.

Copy `field_guide.sqb` (13 MB, from the flasher's FIELD GUIDE button or the
[v2.0.0 release page](https://github.com/skizzophrenic/SquachWatch-CYD/releases/tag/v2.0.0))
to the top of a FAT32 card, or into its `theater` folder, and restart. **MODE >
FIELD GUIDE** appears once the board finds it. Every page names whose advice it
is. We put it in short words; the people it came from didn't write those or
approve them. [More in the FAQ](docs/FAQ.md#whats-the-field-guide).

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
| **SURF REPORT** | The band as waves rolling in, taller where it is busier. Squachy surfs the busiest channel and goes after the coins, which are Bluetooth hops. He throws tricks, rides the barrel and sometimes falls in, and the channel buoys hold up scorecards. Tap him and he jumps |

**LOOK** changes the colors, **-** and **+** zoom, and a tap puts a marker on
one frequency.

**What BUG SWEEP cannot do:** a WiFi camera looks like any other WiFi, and one
that records to a card says nothing at all. CLEAR means no jammer and no
non-stop video sender on 2.4 GHz. It does not mean the room is clean.

It only listens, and only on WiFi channels 1 to 13. It is on the ESP32,
ESP32-S3 and ESP32-C5 boards with a touch screen, except the CrowPanel 7 and
the Waveshare 3.5B; an ESP32 board needs the new flash layout. The Tab5 has it
too: the first time you open it there, it offers a one-minute update for the
Tab5's radio. On the ESP32-C5 boards it is 2.4 GHz like the rest: their 5 GHz
side is not part of this. It is new: the names it gives signals are guesses.

## The alert card

A catch takes the screen as a card with a verdict on it: **NEW**, **MET
BEFORE** (a regular, with its name), **FOLLOWING**, or **SPAM FLOOD**, beside
the type and its icon. Under that is the trail: a line of the places you have
stopped at since the device was first heard, with the time at each, the
distance between them where the board has a position, and a YOU pin
standing on HERE. A row of ticks says why the verdict is what it is (AWAY from its
owner, at EVERY STOP, how many MIN it has been with you, CLOSER), a ladder
shows the last minute of its signal, and the rows under it give the rest:
who, the address, first and last seen, and for a tracker an OWNER row (WITH
OWNER, AWAY and for how long, or NOT SET UP for a tag nobody has paired),
then confidence. Every skin keeps the OWNER row; on a card short of room,
confidence goes first. Catches that arrive while a card
is up wait behind it and the **+N MORE** chip steps through them; before
this they were dropped. Only the first card gathers a line: in a crowd,
catches heard while a waiting card is up go to the LOG, and after a busy run
the main screen gets 15 seconds before the next card, with a **BUSY HERE**
toast counting what went to the LOG instead. A device you WATCH always
gets through.

**FOLLOWING** means the device was heard at three or more of your stops
over at least a quarter of an hour, and at every stop in between. A "stop"
is where the WiFi around you changes wholesale (or, on a board with a GPS
fix, 300 m from the last one), so it works without GPS; with GPS the stops
are spaced to scale and the legs carry distances. A tracker's card also says
whether it is **WITH OWNER** or **AWAY** from its owner, read from the
tag's own advert, with how long. A phone changes its Bluetooth address every
quarter hour and never earns FOLLOWING; a tag away from its owner keeps its
address for most of a day, which is exactly what makes the check work.

Five buttons along the bottom: **RING** (or **HUNT** where RING does not
apply), **WATCH**, **SNOOZE**, **IGNORE**, **INFO**. On the keyboards they
are their first letters, and **N** steps to the next waiting catch.

**INFO** opens the MORE INFO card, in the type's colour: a plain-English
headline, a **SURE**, **LIKELY** or **MAYBE** pill and WHY it says that,
the description (MORE pages through it), a TIP, and tiles for how often and
where you have seen it. On the T-Deck, the 3.5" and a sideways 2.8" it opens
inside your alert card skin.

**Tap a LOG row** and that device's card opens, the same card a catch
brings up, so its trail, owner state and signal are a press away. A card
opened this way stays until you close it, goes back to LOG, and is not
counted as a new catch; a tracker's card puts **HUNT** where SNOOZE was,
next to RING, and its INFO page starts with where it was seen when the board
had a position.

### Alert card skins

**Settings > ALERTS > ALERT CARD** puts the card in a window from
another operating system. Same card, same buttons, eleven looks:

| Skin | What it is |
|---|---|
| **TRAIL** | The card above, as it has always been drawn |
| **SUNSET 95** | Windows 95 bones in sunset colours: the verdict in the title bar, the chips in a menu bar |
| **NEON DESKTOP** | The card split into TRAIL, SIGNAL and DETAILS windows, the buttons a taskbar |
| **SYSTEM 7** | A classic Mac at dusk: menu bar, pinstriped title, RING as the default button. Opens with zoom rectangles |
| **GLASS** | Frosted glass over the sunset. Grows out of the middle, then a band of light sweeps across |
| **TILING** | A tiling window manager: tiles, a status bar with the queue as workspaces, hotkeys on the dock |
| **BEOS** | The yellow tab and a Deskbar. The tab slides in and the window unrolls under it |
| **AMIGA** | Workbench blue and orange. The alert is its own screen and rises over the Workbench |
| **NEXTSTEP** | Black title bar, grey bevels, a Dock with a tile for each catch |
| **XP LUNA** | Luna blue and a green RING. Dissolves in; a balloon pops up for a new catch |
| **AQUA** | Traffic lights, pinstripes and gel buttons, RING throbbing. Drops in like a sheet |
| **TERMINAL** | Nothing but characters. Types itself out, scanlines and all |

**STYLE** opens a made-up AirTag that has been following you, drawn in the
current style, with an arrow in each bottom corner: step through the styles
each one is kept as you land on it. Tap anywhere else to go back. The page's other two rows:
**OPEN WITH ANIMATION** (each style's opening, or none) and **SUNSET
BEHIND** (the sunset behind the window, or a plain colour). The sunset holds
still: a moving one tore across the screen.

Every skin follows the colour theme: its colours are worked out from the
theme's own, and a theme with a black background keeps it black inside the
window. **DU5K**, a seventh theme, is the dusk the skins were designed in.
The ESP32 CYDs and the C5 boards carry seven of the eleven, for flash: SUNSET
95, SYSTEM 7, GLASS, AMIGA, XP LUNA, AQUA and TERMINAL. The S3 boards carry
all eleven. Screens too small for a window (the T-Watch, the StickS3, the
Cardputer, a CYD turned portrait) always show TRAIL. New boards come up in SYSTEM 7 on the
ESP32 CYDs and GLASS on the S3 boards.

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
| **WHILE YOU WERE BUSY** | Automatic | Come back to the main screen after a minute or more in a menu or on a hunt, and if two or more new devices turned up meanwhile, one page lists them, the serious ones first. A serious one that is still around gets its own alert card right after |
| **ALERT FILTER** | Settings: ALL, MED+, HIGH ONLY | The lowest confidence allowed to take over the screen |
| **TYPE FILTER** | Settings | Whole detection types on or off. An off type is dropped, not logged. IBEACON and LISTENER start off; RECORDER starts on |
| **MY ALERTS** | Settings | Up to eight WiFi names of your own to alert on, each with an optional label for the alert card. Plain text catches names that start with it; `*` stands for anything and `?` for one character, so `veh*` catches `veh912` and `veh9??` catches `veh901`. Patterns need at least two fixed characters. A duress wipe clears the list |
| **Watch list** | WATCH on the alert card, or tap a LOG row for its card, then WATCH | When that device turns up you get **LOCKED ON**: a radar scope with its signal and whether it is getting closer, which stays until you tap it. A watched device always gets through AUTO SNOOZE and spam floods. Settings → ALERTS → **WATCH LIST** holds up to eight: tap one for its last two weeks, HUNT, NAME, REMOVE, and whether to be told when it comes back, leaves or moves closer. **ADD** takes an address you type in, WiFi or Bluetooth, for something it has not heard yet |
| **RING** | RING on a tracker's alert card, or tap its LOG row → RING IT | On the S3 and C5 boards, for an AirTag, Samsung, Google or Tile tracker: the board connects for a few seconds and asks it to play its sound, then says how it went (RINGING, NO ANSWER, NO SOUND or IT SAID NO). Trackers only beep for strangers while they are away from their owner's phone, so one sitting next to its owner will usually say no. The idea came from JBoHack and Hedge |
| **SAY HI** | SAY HI on a Pwnagotchi's alert card, or tap its LOG row | Puts a message on the Pwnagotchi's own screen: pick a ready-made one or type up to 24 characters. It sends for a minute, or until you tap STOP, and shows the face the Pwnagotchi is making meanwhile. What goes out is in the [FAQ](docs/FAQ.md#does-it-transmit-anything). Not on the Tab5, the CrowPanel P4 or the Cardputer Zero, and not in Serious Mode |
| **HUNT MODE** | HUNT on the alert card (a tracker's card opened from LOG has it in SNOOZE's place, next to RING), or tap a LOG row or a SCAN result | A game of hot and cold with the device. The gauge runs from ice blue (far) to red (in your hand) and says RIGHT HERE, CLOSE, NEARBY or FAR OFF with the signal in dBm; the edge of the screen glows the same colour and beats faster as you close in. The line on top says GETTING WARMER, GETTING COLDER or HOLDING STEADY, then QUIET or LOST with the seconds when the device stops talking. **YOUR TRAIL** is the last minute as footprints, with a flag where the signal was best and how long ago you stood there. **TURN** finds a direction without a compass: hold the board to your chest and turn right, once round, with the hand on the screen (8 seconds, up to 24 for a tag that rarely speaks). Your body blocks the signal behind you, so it can point at the loudest side, or say NOT SURE when there isn't one. The arrow counts from where you faced at the start, so go straight away: the board can't tell when you move. Get there and **FOUND IT!** shows your time, the signal from start to finish, how many turns it took and your best time; a tracker can be rung from there on boards with RING. While the screen is up the board stays on that device's WiFi channel, and the screen doesn't dim. Boards with a speaker (or the watch's buzzer) can **click**: faster and higher as you get closer; the little speaker in the title row (CLICKS on the smallest screens) turns it on and off. While a hunt runs, the HUNTING pill on the main screen takes you back to it; STOP HUNT ends it, and so does a tap on the **HUNTING** row in Settings. A phone changes its Bluetooth address every 15 minutes or so: hunting one picked from SCAN, the board notices when it goes quiet and a new one of its kind turns up, and asks whether to follow it |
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
- **The battery lamp** on every board that can read its battery: a lava
  lamp under the menu button, with the percent under it.
  The wax is as high as the charge: cyan, then magenta below half, then red
  at 15%. On the cable it plugs into a wall outlet. How long is left is
  under **Settings → SYSTEM → BATTERY**. **Settings → SCREEN → LAVA LAMP** turns it
  off; TERMINAL MODE shows the battery in the LOG's title bar instead.
- **POWER OFF** on the Freenove ESP32-S3 2.8" and 3.5": hold **BOOT** for three
  seconds; press it to turn the board back on. (CHARGE MODE is on the
  Settings list there.) A short press is POCKET MODE.
- **The speaker** on the Freenove ESP32-S3 2.8" and 3.5", the T-Deck Plus, the Tab5, the StickS3,
  the Cardputer ADV and the NM-CYD-C5 (with a small 8 ohm speaker in its SPEAK socket): SOUND in Settings opens a page with six sound sets, a
  pick for each kind of alert, how often it may speak, and a separate switch
  and volume for movies and bumpers. OFF until you turn it on. Quiet at night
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
builds and a CYD with a GPS plugged in -- **WARDRIVE** in Settings (WATCH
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
tells you what the screen is doing without the screen. A slow breathe in the
theme's colour when nothing is happening; three flashes and a hold in the
detection's own colour when something is, for as long as the alert card is
up; a double-blink for an unread message; a blip when a squad member walks
on; cyan while an update downloads and green or red for how it went. It goes
dark on the lock screen and through a wipe, so a duress restart looks like any
other restart from the back too.

**Settings → ALERTS → STATUS LIGHT**: the master switch, alerts and
messages on or off, idle breathe or solid or off, an idle colour that follows
the theme, the background, or one of nine fixed colours, brightness in seven
steps, and a TEST row that plays the lot in six seconds. Boards whose LED pins
have not been checked (the AWOK and the 3.5") compile it out and say so on
that screen.

## SquachMesh

> **Work in progress.** It is in this release because it works — two boards
> find each other and each draws the other's Squachy — but it has had days of
> testing, not months. Both halves are **off** until you turn them on, and one
> of them costs you something; the device asks before it lets you near the
> switch.

<p align="center">
  <img src="docs/squachmesh.gif" width="640"
       alt="Two SquachWatches in range of each other. One Squachy walks in, they greet each other, and the pair stand around talking.">
</p>

Two SquachWatches in range of each other notice, and each one draws the
other's Squachy as a visitor. He walks in, they high five, they stand around
talking — now and then breaking into one of the thirty-odd emotes on their
own, a pie fight, a coin toss, a selfie, a dance-off, the same one on both
screens with the same result — and he goes home when the other board does.
His outfit, his shades and his name all travelled over the air in a
twenty-byte BLE advert. The name is one row, **NAME** under SQUACHMESH: a
curated one until somebody types one on the payphone, where **SHUFFLE**
steps through the curated list for anyone who would rather not type.
Whichever it is, the visitor wears it on a sticker on his chest.

**Goblins visit too.** A [Network Goblin Scout](https://github.com/skizzophrenic/SquachWatch-CYD/issues/37)
goblin in range walks in when no Squachy is visiting: a high five (he has to
jump for it), his name and level over his head, a sack of loot that grows
with his hoard, a hat if he wears one, and a bit of chat. He stays about 45
seconds, says goodbye, and the same goblin is not hosted again for half an
hour. A goblin is never a detection: nothing about him is logged or kept.
SQUACHMESH's DETECT switch and CROWD NONE turn goblins off with the squad.

That was where it started. Since then the squad has picked up
[messages](#messages), and thirty-five emotes you can send from the message
screen; a **CROWD** setting that puts up to eight boards on screen
together, roaming rather than standing in line;
joining [without typing](#joining-without-typing); a roster and a fox hunt;
[UPDATE SQUAD](#updating-the-squad), one board telling the rest to update;
and **HEADS-UP**. That last one means a serious catch on your board (Flock,
Axon, a skimmer, Raven, a plate reader, a deauth flood, an evil twin or
hacking gear; never trackers) shows on your squad's screens as an amber
banner for eight seconds, at most once a minute. HEADS-UP in the SquachMesh
menu switches it off.

It is deliberately not a network. No pairing, no connection, no
acknowledgement, no retry — a broadcast that says who is here, and anybody in
earshot may or may not catch it. A peer is recognised inside the scan callback
and returns before the signature tables ever see it, so two of these can never
set each other off.

**Settings → SQUACHMESH**, and it asks first. `DETECT` is receive-only: you
see other people's Squachys and broadcast nothing at all. `TRANSMIT` is the
half that makes you visible, and a full-screen warning stands in front of that
menu spelling out what goes out, how often, and what somebody with a scanner
can reconstruct from it — a fixed address that never changes is a trail of
where you have been. Nothing is transmitted until you have read that and
chosen YES.

That warning is not a formality. Broadcasting a stable identifier at strangers
is the exact behaviour this device exists to catch other people's hardware
doing. Offering it is defensible; switching it on quietly would not be.

### Messages

<p align="center">
  <img src="docs/squachmesh-messages.gif" width="640"
       alt="A visiting Squachy sends a typed message that lands in a red speech bubble; a ready-made reply is chosen, confirmed and sent, the visitor answers, and the phrase picker shows its big alphabet and word list.">
</p>

Two SquachWatches that share a five-word phrase can message each other: one
of 48 ready-made lines, or up to 48 characters typed on the payphone or the
QWERTY board. A message arrives as a **red** bubble with the sender's name in
it, so it is never mistaken for the Squachys' own chatter, and nothing is sent
until you have confirmed it.

The on-screen keyboard is the same one everywhere, and it helps. It learns
which way your finger leans and takes that off, a press between two keys goes
to the one that makes a word, and three guesses at the whole word stand over
the keys: tap one and it is typed, with a space after it. Slide to change your
mind before you let go, hold delete to keep deleting, and tap SHIFT twice for
capitals until you tap it again. A WiFi password gets none of the guessing:
the key you see is the key you get.

**Settings → SQUACHMESH → MESSAGES**, then **PHRASE**: one of you ROLLs five
words and reads them out, the other ENTERs the same five. Setting a phrase
freezes the screen for about three seconds on purpose — it is 20,000 rounds of
PBKDF2, which every guess at your phrase has to pay too. A seven-card tutorial
runs the first time MESSAGES is switched on, and the **?** on the message
screen replays it; it never transmits anything.

Messages are AES-128-CCM, keyed from the phrase, with a nonce that cannot
repeat even across a crash, and every board checks its cipher against frames
made by an independent implementation at each boot. What stays visible is
that you sent something, and when: the contents are encrypted, the fact of a
message is not.

### Joining without typing

<p align="center">
  <img src="docs/squad-invite.gif" width="640"
       alt="Two boards side by side: one taps ADD TO SQUAD, the other's board asks and accepts, both show the same four digits, the phrase goes over, and the second board is in without typing anything.">
</p>

The typed phrase is the reliable way in and always will be. The convenient
way is **ADD**, beside INVITE and HUNT on the SQUAD screen (the **+N** next to
a visitor). Pick a board in range and tap it; their board asks them whether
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
Each member shows in the outfit from their latest advert, with how many
separate times you have met, those in range first. INVITE works when they
are here, AWAY says when they are not, and FORGET drops them after asking
once; they come back the next time they are heard with the phrase. A new
phrase clears the roster, because a new phrase is a new squad.

### Fox hunt

**HUNT** on either SQUAD screen aims HUNT MODE's signal gauge at that board.
It is the same meter the detector uses for a tag: no compass, so you turn
your body and walk toward where the needle does not fall. Two readings in a
row at arm's length and the gauge says **CAUGHT!**, Squachy bounces, and the
light on the back flashes green. The fox needs TRANSMIT on; the hunters need
DETECT on, which they have if they can see the SQUAD screen at all.

The eye on the PHRASE screen says **SHOWN** out of the box. Tap it to hide
them: the five words become dashes, the board never prints them, and the only way into the squad
from that board's side is ADD TO SQUAD, in person.

### Smaller things

- **CROWD** in the SquachMesh menu: NONE (no visits or crowd on the main
  screen; the squad badge, messages and heads-ups carry on), ONE (the
  ordinary visit, one guest at a time) or UP TO 3 to UP TO 8 (the roaming
  crowd). The desk has its own copy on the DESK SETTINGS page.
- **The inbox.** The SQUAD screen keeps the last few messages beside the
  visitor, newest first; tap one to reply. They live in memory only and are
  gone after a restart.
- **Arrows on NEARBY.** Each device shows a green up-arrow while it is coming
  closer and a red down-arrow while it is moving away;
  the few dB a still device wobbles by show nothing.
- **First of its kind.** The first time this board ever catches a type, the
  card says so and Squachy marks the occasion when you get back to him.
- **FILL on the message screen.** Eight openings that end in a blank, MEET AT,
  I'M AT, BACK IN and the rest; pick one and the keyboard opens with it typed.
- **Read receipts.** When a squad member opens your message their board says
  so, and yours shows a READ toast with their name. A reader with TRANSMIT off
  can't send one, so you see sent and never read, which is the truth.
- **Banter about something.** Two Squachys now talk about the weather on
  screen, what was caught earlier, each other's outfits, how many times
  they've met, the squad's size, and the length of the day, one exchange in
  three, when there's something to say.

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

## Squachy's extras

None of this finds anything. All of it is why you leave him on.

**He has moods, and a long memory.** What happens to him shows for a quarter of
an hour or so: pet him and he bounces, throw him about and he sulks, and a
catch can leave him jumpy. Leave him alone a while and he gets bored. Off to
one side he is building something, a part at a time, and it is still there
after a restart. He starts stories he only finishes half an hour later. And if
you leave him on for hours there are a few things you will see no other way,
up to one sunrise.

| What | Where | |
|---|---|---|
| **THEME** | Settings → SCREEN | Seven palettes: VAPRW4VE, CYB3RGR33N, AMB3RTERM, BUBBL3GUM, GH0ST, BL00D and DU5K, the dusk the alert card skins were designed in |
| **ALERT CARD** | Settings → ALERTS | The alert card's window: TRAIL or one of eleven operating-system skins, picked from a live card with arrows; whether it opens with its animation; the sunset behind it or not (see [Alert card skins](#alert-card-skins)) |
| **BACKGROUND** | Settings → SCREEN | Ten animated scenes: DIGITAL RAIN, STARFIELD, FLYING TOASTERS, AQUARIUM, TERMINAL LOG, FIREFLIES, FIRE, SNOWFALL (a night on the ski hill), THE GIBSON (drawn from your own log) and SYNTHWAVE. Some of them hide things. A tap at the left or right edge of the main screen changes it too |
| **SEASONAL** | Settings → SCREEN | AUTO: from December 1 to 26 the main screen snows, three strings of lights hang across the top (the bulbs are the detection colours, and one flares at each new catch) and he wears a Santa hat over any outfit. The first time it comes on each year a HOLIDAY MODE card offers KEEP IT or TURN OFF. OFF keeps December plain. It needs the board to know the date |
| **BUTTON STYLE** | Settings → SCREEN | How every button is drawn: LIT CARDS, GLOSSY, ONE DOCK, ARCADE KEYS, NEON or CLASSIC, the plain outlines it always had. Each choice is drawn in itself, they all follow your theme, and the one under your finger lights up. Touch screens only |
| **LOCK BACKGROUND** | Settings → SCREEN | ON stops edge taps from changing the background, on the main screen and the desk |
| **OUTFIT** | Settings → SQUACHY | Pick from the costumes he has earned; see [Every outfit](#every-outfit) |
| **LOOK** | Settings → SQUACHY | DRAWN or 3D, on the ESP32-S3 boards with extra memory and the Tab5. His 21 outfits in 3D are an art pack: **ADD ART PACKS** on the flasher page puts it on a T-Deck, Wio, MeowKit or Freenove S3 (the Tab5 has it built in), and a WiFi update keeps it fresh. Without the pack he is drawn whenever he is dressed |
| **SIZE** | Settings → SQUACHY | How big he is drawn: SMALL, MEDIUM or LARGE |
| **SHADES COLOR** | Settings → SQUACHY | The tint of his shades. CYAN to start; PINK, GREEN and PURPLE come as you pet him (10, 25 and 50 pets) |
| **AURA** | Settings → SQUACHY | Once he is a Legend: LIT or OUT for his flame aura |
| **TOP BOXES** | Settings → SCREEN | The counts along the top, one box per kind in range (tap one for the closest). ICONS: a picture, a number and how close it is. WORDS: the name and the number, no picture. CLASSIC: the old rows of counters |
| **PET** | Settings → SQUACHY | Someone to keep him company, once earned: VAPOR SHAGGY, THE YETI, C1iPPY, T0@$TY, BALL & CHAIN, M3@ty (knock on the igloo in the snow) or MOTHMAN |
| **TEXT SIZE** | Settings → SCREEN | One button for each kind of text: MENUS, TEXT, BUTTONS, BUBBLES, PETS, the TOP BOXES and TERMINAL. Each opens every size and face your screen can show, with a sample at the top |
| **TEXT SPEED** | Settings → SCREEN → TEXT SIZE | How long words stay up: NORMAL, SLOW (half as long again) or SLOWER (twice as long). His bubbles, the pets, pop-up notes, alert cards and the whole NEWSROOM, which slows down with its words so nothing overlaps |
| **CRYPTID FIELD GUIDE** | Settings → TROPHIES | A page for every cryptid he has found, and a clue for the ones he has not. EQUIP puts a found one out as his pet |
| **SQUACHY-DEX** | Settings → TROPHIES | A card per detection type: lore, habitat, radio, rarity, and your own record with it. Whatever you catch most, ten or more, becomes his nemesis |
| **RANDOM ENCOUNTERS** | Settings → SQUACHY; the FIELD JOURNAL is under TROPHIES | Every so often something turns up on the main screen: a stranger Squachy, a wandering goblin, your last catch on little legs, the pet's zoomies, a giant Mothman over the horizon, a lost WiFi signal to tap home, an evil twin, a UFO, or -- rarely -- the Elder, who gets his photo taken if you tap him in time. (A tenth, the mimic, only the free roll can find: see below.) The board rolls its own dice every ten minutes of main-screen time, and what it has caught tilts them. On average it is one every hour and a quarter of screen time, never more than four hours. You see the roll: a gold d20 drops in by his feet and shows its number (6 and up is a hit, the rarer the higher, and a 20 is a shiny), so nobody takes a made-up visitor for a SquachWatcher in range. The three that come as visitors fall out of a hole in the sky, boot the die off the screen, and leave by the same hole; somebody really in range walks in from the edge. About one empty roll in four is shown as well: the die lands on a dud and Squachy cannot work out what it wanted. A 1 is worse: it bounces up off the floor and onto his head, and he sees stars. A 20 turns gold with rays behind it, and he cheers. There is also a **FREE ROLL** anybody can make: one is waiting after the update and another turns up after every twelve hours the board has been running (counted across restarts, so pulling the plug earns nothing). Its die sits on the floor by the right-hand edge of the main screen for thirty seconds, then rolls off if nobody has touched it; tap it and it goes up and comes down as an honest d20 that the journal counts (1 to 5 nothing, 6 to 12 COMMON, 13 to 16 UNCOMMON, 17 and 18 RARE, 19 LEGENDARY, 20 a shiny). With no touch screen, press **P** on a Cardputer ADV or T-Deck Plus, or select **FREE ROLL** on the FIELD JOURNAL page, which also says how long until the next one. While the die waits, it now and then rolls over and bumps Squachy's foot, and he boots it off the edge of the screen and back to its spot. And about one time in eight it was never a die: touch it and it opens its eyes, grows teeth and goes for him (**THE MIMIC**, the journal's tenth entry). A shiny one looks it for as long as it is there: sparkles round it and a trail of them behind, the Legend's aura on a shiny Squachy, gold skin on a shiny goblin, and a Mothman or an Elder that is gold all through. Once you have done the unlock-everything hold, **P** plays the next dice scene on demand instead: a miss, a 1, each of the nine the dice pick in turn, a 20, and the mimic. Those are only played, and the journal does not count them. **ENCOUNTERS** sets OFF, RARE, NORMAL or OFTEN; the **FIELD JOURNAL** keeps who has turned up, how often and when, and the shinies (one in 64) |
| **BINGO** | Settings → TROPHIES | A weekly card of sixteen detection types. Four in a row is a line, and finished weeks make a streak |
| **SQUACHY'S DIARY** | Settings → TROPHIES | Lifetime catches, most caught, first ever catch, best streaks, times petted. Its TODAY button opens the daily recap |
| **DAILY RECAP** | Settings → ALERTS, or TODAY in the diary | The last 24 hours on one page: how many devices, whether anything followed you, the busy hours, and each kind with its count (police gear always first; tap one for its LOG). OFF, or an hour from 6 to 10 PM for it to come up by itself; it never does while you are touching the screen or watching a film |
| **SHOW OFF** | Settings → TROPHIES | Every pose he knows, back to back, each one named |
| **REPLAY INTRO** | Settings → TROPHIES | Runs the first-boot walkthrough again, after asking |
| **RESET STATS** | Settings → SYSTEM | Clears every detection total, after asking. Outfits earned by count lock again; ones you found stay yours |
| **Regulars** | Automatic | A device seen on three different days gets a name, on its LOG row and when he greets it |
| **TERMINAL MODE** | MODE → TERMINAL (Settings on the StickS3) | Swaps Squachy and the pets for a desktop of windows: a LOG you can sort by time, kind, device or signal (tap a heading, tap again to flip), the AIR graph, COUNTS by kind and the LATEST catch. Tap a picked line again, or LATEST, and its alert card opens; closing it goes back to the terminal. For when you just want a detector (it used to be BORING MODE) |
| **SERIOUS MODE** | MODE → SERIOUS MODE, Settings → TOOLS, or picked at first boot | The same detector with nobody in it: no Squachy, no jokes, big plain readouts in field, night red or daylight colors. MODE has the summary, the live log (TERMINAL MODE's, sorting and all) and the desk. **HOME SCREEN** under TOOLS picks which of the first two it starts on |
| **SHOW ALL** | The last button of a settings page, away from the main screen | Settings opened from NEWSROOM, the desk or TERMINAL MODE leaves out what that mode has no use for. This brings the rest back until you leave |
| **DESK MODE** | MODE → DESK CLOCK; its settings in Settings → TOOLS → DESK SETTINGS | The clock, [above](#desk-mode) |
| **NEWSROOM** | MODE → NEWSROOM | The log as a newscast, with movie night every third episode and films and games from a microSD card, [above](#newsroom) |

And he can be thrown: press and hold him until he notices, drag, and let go
while your finger is still moving. Some of the pets can be thrown too. They
keep count.

He grows up as the lifetime catch count climbs: his fur changes at 25, at
100 and at 500 catches. At 500 he is a Legend, gold, with a sheet of
blue-to-gold flame behind him, and the AURA row appears.

## Every outfit

Squachy has twenty-one costumes, picked in **Settings → SQUACHY → OUTFIT**:
a rack of them, with him wearing the one you tap. A locked one shows how many
catches it takes, or a question mark, and **RANDOM** picks for you.
TANOOKI and UNICORN are his from the start. Seven are earned by lifetime
catches: TINFOIL at 5, SHADOW at 15, PLUMBER BRO at 25, TALL BRO at 40, SPACE
at 60, BLUE BLUR at 100 and CAPTAIN at 150. The other twelve are hidden behind
things nobody tells you about, most of them on the background they belong
to, and one of those is a punishment rather than a prize. Two of them are
in the animation at the top of this page.

<p align="center">
  <img src="docs/outfits.png" width="880"
       alt="All twenty-one of Squachy's outfits, rendered by the firmware">
</p>

No fabricated marketing shots, which was the promise here before there was
anything to show. Every panel above was drawn by the firmware, one render
per costume, and the labels are read out of the source rather than typed
next to it — so a renamed or newly added outfit cannot end up captioned
wrongly. Regenerate with `python3 make_gallery.py` in `sim/`.

### Hints for the hidden ones

No spoilers here, only where to look. Each hidden outfit and pet arrived in
a release, and that release's notes drop a hint. Read them on the
[releases page](https://github.com/skizzophrenic/SquachWatch-CYD/releases).

| Hidden thing | Hint is in |
|---|---|
| WOLF PELT | v1.5.4 |
| CHROME WING | v1.5.6 |
| VOID EYE, SNOW PARKA | v1.5.16 |
| VAPOR SHAGGY | v1.5.18 |
| SHARK SUIT, THE YETI | v1.13.0 |
| YZZERD, and the aura | v1.27.0 |
| OVER 9000 | v1.28.0 |
| SHAMBLER | v1.29.0 |
| TH3 0N3 | v1.30.0 |
| C1iPPY | v1.31.0 |
| T0@$TY | v1.32.0 |
| STRIPES and BALL & CHAIN | v1.33.0 |
| M3@ty | v1.37.0 |
| MOTHMAN, MOTH HOOD, RED WINGS | v1.47.0 |

Impatient? Some say the button that used to read CLR never forgot what it
was for, and that whoever holds on to it long enough walks away with
everything. Squachy won't confirm it. He won't deny it either.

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
│   ├── IDEAS.md                  (things worth building, with their cost)
│   └── SQUACHWARE-AESTHETIC.md   (CSS → RGB565 mapping)
├── include/
│   ├── state.h                   (DetectionType, Detection, Confidence)
│   ├── theme.h                   (palette, backgrounds, icons, chrome)
│   ├── signatures.h              (the tables and their lookups)
│   ├── detection.h
│   ├── remote_id.h               (ASTM F3411 decoder)
│   ├── clock.h                   (wall clock: NTP at the boot check, zones, the calendar)
│   ├── ignore_list.h             (per-device alert suppression)
│   ├── status_light.h            (the RGB LED and its rules)
│   ├── meshmsg.h                 (sealed frames: messages, emotes, nudges, invites)
│   ├── squachmesh.h              (the SquachMesh wire format -- read first)
│   ├── settings.h
│   ├── squachy.h                 (the mascot)
│   ├── bangers_font.h            (generated 1bpp display face)
│   ├── cyd_user_setup.h          (TFT_eSPI config for the CYD)
│   └── ui_*.h
├── src/
│   ├── main.cpp                  (setup/loop, state machine, touch)
│   ├── theme.cpp                 (backgrounds, per-type icons, chrome)
│   ├── squachy.cpp               (the mascot, his outfits and his lines)
│   ├── signatures.cpp
│   ├── detection.cpp             (WiFi promiscuous + NimBLE scan)
│   ├── remote_id.cpp
│   ├── clock.cpp
│   ├── ignore_list.cpp
│   ├── pet.cpp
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
    ├── make_readme_demo.py       (renders the animation at the top of this file)
    ├── make_demo.py              (the older background tour)
    ├── make_mesh_demo.py         (renders the SquachMesh clip above)
    ├── make_gallery.py           (renders the outfit sheet above)
    ├── make_social.py            (renders the repo's social preview card)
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
- Seeed Studio Wio Tracker L2 Pro port (PR #170): **valleytechsolutions**. Its
  screen's start-up sequence is from
  [LovyanGFX](https://github.com/lovyan03/LovyanGFX) by **lovyan03** and
  **mverch67** (FreeBSD licence).
- ALLEY CAT, the cat, her alley, her box and her words: pixel art by
  **Alley Cat**, used with her permission.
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
- NMTech NM-Display 2.8 port: **jcarr**.
- Waveshare ESP32-S3-Touch-LCD-3.5 port (PR #158): **Heerinks**. The 3.5B was
  tested by **Jester-X1**.
- Waveshare ESP32-S3-Touch-AMOLED-1.75C port (PR #176): **dandinu**.
- M5Stack CoreS3 port (PR #183), and squad menus that take every tap
  (PR #212): **H3llawts**.
- M5Stack Tough port (PR #219): **electromechpro**.
- Wireless-Tag WT32-SC01 build (PR #228): **thumpersecure**.
- 2.8" boards with touch on the screen's own wires: wiring by **jabone**. The
  CrowPanel Miner 2.8's pins: **erikpunch**.
- SHARE LOGS (PR #98), the SD log that writes every row (PR #216) and catching a
  karma attack by what it does (PR #218): **SteamWolfAU**.
- DAILY RECAP (PR #262), Parrot drones over WiFi (PR #257), and moving LoRa's
  and Bluetooth's tables to the roomier memory (PRs #258, #259):
  **retrodroid32**.
- Battery readout on the 4.0" CYD (PR #246): **crashf**.
- Taiwan's LoRa plan and the Taipei time zone (PR #162): **ninedter**.
- The E32R28T's speaker (PR #130): **infyrno1010101**.
- A Tab5 power-up that no longer counts as a crash (PR #236):
  **RamiNoodle733**.
- The Cardputer Zero app's log rows and window size (PRs #229, #230):
  **Afrodoc555**. The CI's updater build (PR #238): **anphonic**.
- Freenove 3.2" pin work: **DevOpsDAdams**.
- 3.5" capacitive (ESP32-3248S035C) build: **VV-B0Y**.
- Waveshare ESP32-C5-Touch-LCD-2.8 port, and its speaker, battery, GPS and
  clock (PR #80): **bobsdinner-cell**.
- Waveshare ESP32-C5-Touch-LCD-3.5 port and its LC76G GPS: **slickrick773**.
- The E32R28T build with its battery reading: **phreakmonkey**.
- Meshtastic channels with 32-byte keys: **rbales79**. The Meshtastic Turbo
  presets: **Bandicoot**.
- The emulator building on macOS, and its incremental build: **aroth**.
- Testing every single build, boot loops and green skies included: **Houdini**.
- Goblin visitors: **MostlyWithinSpec**, maker of Network Goblin Scout, who
  published the goblin beacon format in issue #37 so a goblin could visit a
  Squachy. The goblin drawn here is our own.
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
