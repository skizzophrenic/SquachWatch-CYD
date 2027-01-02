# Building SquachWatch-CYD

The friendliest possible walkthrough. If you have a CYD board and
a computer, you can flash this in about ten minutes.

Just want it on a board? The web flasher at
[squachwatch.com](https://squachwatch.com/) does it from a browser, no
toolchain needed. This page is for building it yourself. It walks
through the classic 2.8" CYD; other board builds use the environment
names in [Which build?](#which-build). The DIYmalls JC2432W328C shares
the CYD environments.

## What you need

- **ESP32-2432S028R** (the "Cheap Yellow Display" / CYD) — about $15
  on Amazon.
- A **USB-C cable** that supports data (some cables are charge-only —
  those won't work).
- A computer running **Windows, macOS, or Linux**.
- About **250 MB of free disk space** for the toolchain.

That's it. No soldering, no extra components.

## Install PlatformIO

**Option A — VS Code (recommended for beginners):**
1. Install [VS Code](https://code.visualstudio.com/).
2. Open VS Code → Extensions panel (`Ctrl+Shift+X` / `Cmd+Shift+X`).
3. Search for `PlatformIO IDE` and install it.
4. Restart VS Code when prompted.

**Option B — Command line:**
```sh
# macOS
brew install platformio

# Linux / WSL
pipx install platformio
# (or: python3 -m pip install --user platformio)

# Windows
pipx install platformio
```

## Get the code

```sh
git clone https://github.com/skizzophrenic/SquachWatch-CYD
cd SquachWatch-CYD
```

If you don't have `git`, you can also download a ZIP from GitHub
and unzip it.

## Install the USB driver (Windows only)

Most operating systems already know the CYD's CH340 / CP2102 USB
bridge. On Windows 7 or older, install the CH340 driver manually:
- [CH340 driver download](http://www.wch-ic.com/downloads/CH341SER_EXE.html)

## Which build?

Each board has its own environment in `platformio.ini`. The ones the
web flasher offers:

| Environment | Board |
|---|---|
| `cyd-fast` | Original 2.8" CYD, ST7789 screen (ESP32-2432S028R), or DIYmalls 2.8" JC2432W328C; display at 80 MHz. The flasher's default for these options. |
| `cyd` | The same ST7789 boards at the stock display clock. Use it if `cyd-fast` gives you speckles or a white screen. Runtime touch detection selects capacitive touch on the JC2432W328C or resistive touch on the original CYD. |
| `cyd-ili9341` | Original 2.8" CYD with the older ILI9341 screen. The JC2432W328C uses ST7789 and should use `cyd` or `cyd-fast`. (`cyd-ili9341-fast` exists, but this panel usually can't keep up at 80 MHz.) |
| `freenove32` | 3.2" resistive, Freenove FNK0103 |
| `cyd32c` | 3.2" capacitive, ESP32-2432S032C (already runs at 80 MHz) |
| `cyd35-fast` | 3.5" resistive, ESP32-3248S035R |
| `cyd35c-fast` | 3.5" capacitive, ESP32-3248S035C |
| `awok` | AWOK 2.4", ESP32 Marauder v6.1 |
| `rlphantom-r` | RL Phantom 2.4", ESP32-2432S024R |
| `cyd24-st7789` | 2.4" CYD, ST7789 resistive touch (ESP32-2432S024R wiring) |
| `freenove-s3` | Freenove ESP32-S3 2.8", FNK0104, display at 80 MHz: a tick away under Advanced on the flasher. Some of these panels flicker or tear at 80 |
| `freenove-s3-40mhz` | The same Freenove 2.8" with the screen at 40 MHz: the flasher's default for this board and the one to use |
| `freenove-s3-gps` | The same Freenove 2.8" with a GPS module on its UART port (TX into GPIO44); see [PINOUT](PINOUT.md). Display at 80 MHz |
| `freenove-s3-gps-40mhz` | The GPS build with the screen at 40 MHz: the flasher's default for the GPS row, as for the plain 2.8" |
| `freenove-s3-35` | Freenove ESP32-S3 3.5", FNK0104N (BETA) |
| `freenove-s3-40` | Freenove ESP32-S3 4.0", FNK0104S, ST7796 SPI (community board, first release in `?lab=1`); see [FREENOVE-S3-40](FREENOVE-S3-40.md) |
| `waveshare-s3-35` | Waveshare ESP32-S3-Touch-LCD-3.5 / 3.5-C, ST7796: [WAVESHARE-S3-35](WAVESHARE-S3-35.md). On the flasher's test list (?lab=1) |
| `waveshare-s3-35b` | Waveshare ESP32-S3-Touch-LCD-3.5B / 3.5B-C, AXS15231B: a different board from the 3.5, same doc. On the flasher's test list (?lab=1) |
| `crowpanel7` | Elecrow CrowPanel Advance 7.0 (BETA) — see below |
| `ws-s3-amoled175` | Waveshare ESP32-S3-Touch-AMOLED-1.75C, round (community board, `?lab=1`) — see [WAVESHARE-S3-AMOLED-175](WAVESHARE-S3-AMOLED-175.md) |
| `nm-cyd-c5` | RockBase NM-CYD-C5, ESP32-C5 — see [NM-CYD-C5](NM-CYD-C5.md) |
| `marauder-v8` | Marauder V8 (justcallmekoko), ESP32-C5 |
| `tdeck-plus` | LilyGo T-Deck Plus |
| `wio-tracker-l2-pro` | [Seeed Studio Wio Tracker L2 Pro (LCD)](WIO-TRACKER-L2-PRO.md) |
| `sticks3` | M5Stack StickS3 |
| `cardputer-adv` | M5Stack Cardputer ADV — not the original Cardputer |
| `twatch-s3` | LilyGo T-Watch S3 / S3 Plus |

The rest are not on the flasher: `meowkit` is the retail
MeowKit-S3 (see [MEOWKIT](MEOWKIT.md)); `waveshare-c5-28` is the
Waveshare ESP32-C5-Touch-LCD-2.8, and `waveshare-c5-28-gps` adds a wired GPS
module with WiGLE wardriving (see [WAVESHARE-C5-28](WAVESHARE-C5-28.md));
`waveshare-s3-35-40mhz` is the Waveshare 3.5 with the screen at 40 MHz;
`cyd-gps`, `cyd-ili9341-gps`, `freenove-s3-35-gps` and `waveshare-s3-35-gps` are
the GPS builds for a module you wire on (see [PINOUT](PINOUT.md));
`rlphantom-r-alt` is for the RL Phantom batch that shows a noise band,
mirrored text and washed-out colours on `rlphantom-r`; `*-crowd`, `*-flood`,
`twatch-s3-loratx` and the `crowpanel7-*` extras are bench builds,
`cyd35` is the frozen 3.5" build, and `rlphantom` (the Phantom's
capacitive build) has never run on a real board. `tab5` is the M5Stack
Tab5, experimental, and its C6 radio needs our firmware first; see
[TAB5](TAB5.md). `tab5-paneltest` and `tab5-radiotest` are its bench
builds.

The DIYmalls JC2432W328C does not need its own environment: `cyd` and
`cyd-fast` probe for its capacitive I²C touch controller at startup and fall
back to the original CYD's resistive touch when that controller is absent.
The named flasher option shares the existing ST7789 manifests.

**Don't know which screen you have?** Nobody can tell from the outside.
For a 2.8" CYD, start with `cyd-fast`; a solid white screen means try
`cyd`, then `cyd-ili9341`. For a 2.4" 240×320 CYD with an ST7789 and
resistive touch, use `cyd24-st7789`; its touch controller shares the
display bus, unlike the 2.8" profile.

## E32R28T

The 2.8" ILI9341 **cyd-e32r28t** build uses GPIO34 for battery monitoring,
GPIO26 for the speaker and GPIO4 for amplifier shutdown. The red LED is
on GPIO22. This build does not target the ST7789 panel.

The old two-slot layout is too small for current firmware. This board now
uses the same 4 MB layout as `cyd-ili9341-next`. **Install both images over
USB** when moving from the old layout. A plain `-t upload` alone does not
install the updater, which also holds shared artwork. Back up your settings
before changing layouts. Build both images from the same checkout (POSIX shell):

```sh
pio run -e cyd-e32r28t
SQW_UPDATER=1 PLATFORMIO_BUILD_DIR=.pio/updater pio run -e cyd-e32r28t
```

For the USB install, follow the classic ESP32 offsets in
[`flash_next`](../tools/flash_known.py). Use the bootloader at `0x1000`,
partitions at `0x8000` and firmware at `0x110000` from
`.pio/build/cyd-e32r28t/`. Use the framework's `boot_app0.bin` at `0xe000`
and `.pio/updater/cyd-e32r28t/firmware.bin` at `0x10000`.

In **Settings → SOUND**, try the volume preview at 0, 25, 50, 75 and
100 percent. Device sounds start off. Choose ALERTS or ALL to enable them.
The serial command `SOUND 0` previews the tracker sound at the current level.

## Build and flash

**From VS Code:**
1. Open the `SquachWatch-CYD` folder (File → Open Folder).
2. Click the PlatformIO sidebar icon (the alien-head).
3. Under "Project Tasks" → "cyd-fast" (or your board's environment) →
   "General" → click **Upload**.

**From the command line:**
```sh
pio run -e cyd-fast -t upload
```

Always name the environment with `-e`. A bare `pio run` builds the
default set (`cyd`, `cyd-ili9341`, `awok`), and a bare `pio run -t upload`
would try to flash all three to your one board.

The first build downloads the toolchain + libraries (~200 MB, takes
a few minutes). Subsequent builds are quick.

If asked to select a serial port, pick the one labeled
`USB-SERIAL CH340` (Windows), `/dev/cu.usbserial-*` (macOS), or
`/dev/ttyUSB0` (Linux).

The serial console on the CYD builds runs at **2,000,000 baud**
(`pio device monitor -e cyd-fast` picks that up from `platformio.ini`).
At 115200 it reads as garbage. The AWOK uses 921600, and the ESP32-S3
and C5 boards 115200.

At every start it prints the name, the board, the version and why it
started. Type `HELP` for the commands worth knowing, `HELLO` for the
greeting again in color, and `CRASH` for what to copy into a report after
a crash. The S3, C5 and Tab5 boards drop their port while they restart, so
a window opened late misses the greeting: `HELLO` brings it back.

## First boot

The CYD will reboot and:
1. Ask for a **touch calibration**: five targets, tap and hold each
   for a second, then one more dot to check it landed. Boards updating
   from older firmware get a **SKIP** button that keeps the touch they
   had. Walk away and it carries on booting and asks again next time.
2. Show the **SquachWatch splash** for about three seconds.
3. On the very first boot, show the **colour check**: the words RED,
   GREEN and BLUE. If they don't match their colours, tap **INVERT**
   and **ORDER** until they do, then **DONE**.
4. Drop into the **main screen** — Squachy the sasquatch on an animated
   background, live counters along the top, and the button bar, with a
   short walkthrough the first time.

That's it. You're running. Both checks can be redone later from
SETTINGS: **CALIBRATE TOUCH** and **CHECK COLORS**.

## Test it

To verify the detector works:
- Hold the CYD near **any BLE device** with the name `HC-05` or
  `HC-06` (an old BT speaker or a friend's Arduino). The `SKIMMER`
  counter should fire.
- Walk past a **Wyze, Hikvision or Axis** camera (`CAMERA`) or a
  **Ring** doorbell (`RING`). It should show up in the LOG.
- For Flock: walk past a Flock Safety ALPR (if you live in a city
  with them). Or use the [flock-spoof](https://github.com/0xD34D/flock-spoof)
  tool to broadcast a Flock probe request on a second ESP32.

If a microSD card is inserted (and FAT32-formatted), every detection
is also written to `squachwatch-<day>.log` on the card.

## Elecrow CrowPanel Advance 7.0 (ESP32-S3, 800×480 RGB)

Its own target, because nothing about it is a CYD:

```sh
pio run -e crowpanel7
pio run -e crowpanel7 -t upload
pio device monitor -b 115200
```

The console is a real UART through a CH340K (macOS needs WCH's driver);
there is no native USB. No touch calibration on first boot: the GT911
reports panel pixels. Power it from a supply that gives two amps -- the
panel's backlight plus WiFi joining a network browned a unit out on a
laptop port. See [CrowPanel notes](CROWPANEL7.md) for the pin map, why it
draws 400×240 doubled, and what has and has not been tested.

## Troubleshooting

### "A fatal error occurred: Failed to connect to ESP32"

The CYD isn't entering flash mode. Try:
1. **Hold the BOOT button on the back** of the CYD while plugging
   in the USB cable. Some boards need this to enter download mode.
2. **Try a different USB cable** — charge-only cables are the most
   common cause.
3. **Check the USB driver** (Windows): Device Manager → Ports (COM
   & LPT) → should show `USB-SERIAL CH340`. If it's missing, install
   the CH340 driver.
4. **Reduce upload speed** in `platformio.ini`: change
   `upload_speed = 921600` to `upload_speed = 115200`.

### Screen stays white / blank

Usually the wrong screen driver for your batch: flash `cyd` instead of
`cyd-fast`, and if it's still white, `cyd-ili9341` (see
[Which build?](#which-build)). Each environment pulls in its display
setup with `-include` in its `build_flags` in
[`platformio.ini`](../platformio.ini).

### "WiFi: Unknown" / detections not firing

The detection engine needs ~5–10 seconds to warm up after boot
(WiFi promiscuous mode + BLE scan initialization). If you walk past
a target immediately on boot, you may miss it.

### Out of memory / reboot loop

The **DIAGNOSTICS** screen shows free heap, the largest free block and
the last crash. After a crash the splash also holds for a few seconds
with the crash on it. Those are the things to put in a bug report.

## For developers

- **Host tests:** `make -C test` builds and runs the decoder and logic
  tests on your computer (just `g++` and `make`). CI runs them on every
  push to master and on pull requests.
- **Emulator:** `sim/` runs the firmware's real UI code on a PC and
  writes PNGs, so a screen change doesn't need a flash. See
  [sim/README.md](../sim/README.md); on Windows it runs inside WSL.
- **The C5 has its own toolchain.** `nm-cyd-c5` uses a different
  platform (pioarduino, Arduino 3.3) whose installer can break `pio`
  for every other board. Build it with its own `PLATFORMIO_CORE_DIR`.
  The same goes for `marauder-v8` and `tab5`.
  The C5 boards and the Tab5 pin different releases of it (`platformio.ini`
  says why), so give those two a folder each or it downloads again at every
  switch. Run its first install from PowerShell: it refuses Git Bash.
- **`marauder-v8` and `zlx-esp32-2` are two programs**, like the classic
  boards: SquachWatch at `0x190000` and the updater at `0x10000`
  (`partitions_updater_8mb.csv`). `python tools/flash_known.py COMx` builds
  and writes both.
- **One `pio run` at a time.** Two builds running at once can wipe
  each other's `.pio/build` folders.
- **CI builds every board.** Each board in `tools/boards.json` builds on
  its own runner, all at once, on every push and pull request. Build the
  board you are working on locally; CI covers the rest.
- **What to flash before a release:** `python tools/boards.py touched`
  lists the boards that changed since the last release, and one board
  per chip if shared code changed.

### Adding a board

1. An `[env:<name>]` in `platformio.ini`.
2. One entry in `tools/boards.json`: chip, platform, flash size, and
   `"status": "release"` to publish it or `"compile"` to only build it
   in CI. The file's `_readme` explains each field.
3. For a released board, also:
   - `web-flasher/manifest-<name>.json`, its four files and offsets
     (copy a board with the same chip);
   - its `<option>` in `web-flasher/index.html`, with `data-keys="..."`:
     the words people search for it by (maker, nicknames, codes, and
     what it has, like keyboard, GPS, LoRa, battery);
   - its name in `BOARDS` in `tools/install-counter/worker.js`, and the
     counter redeployed (see its README).

`python tools/boards.py check` says what is missing, and CI runs it.
The release builds, signs, attaches and publishes the board from that
entry; the release workflow itself needs no edit.

### Community boards

A board the maintainer does not own is a **community board**: its
`boards.json` entry has `"owner": "<GitHub name>"`, the person who added it
and tests it. Its `<option>` goes under the COMMUNITY BOARDS group in
`web-flasher/index.html` with `data-owner="<same name>"`, and the flasher
says "tested by <owner>, not by us".

- **Never holds a release up.** A community board is always optional: if
  it fails to build, it comes off that release's page and the rest ships.
- **The owner tests it.** CI builds a test image of the board a pull
  request is about (artifact `firmware-<env>`, written at 0x0, steps on
  the run's Summary page). The pull request template asks for a photo or
  clip, the start of the serial log, and what was tested.
- **Shared code is the maintainer's to test.** The pull request's Build run
  lists which bench boards to flash before merging (`boards.py touched`).
- **Hidden for its first release.** A new board gets `"stage": "lab"`: it
  ships, but the flasher offers it only under `?lab=1` until its owner has
  flashed it from the page and confirmed. Then the `stage` line comes out.
- **When nobody looks after it.** If its owner does not answer bug reports
  for a release or two, set its `status` to `compile`: still built, off the
  flasher, nothing deleted. It goes back when someone tests it again.

## Next steps

- **Customize the matrix rain glyphs**: edit the `GLYPHS[]` string in
  `drawDigitalRain()` in `src/theme.cpp`. Add your own character set.
- **How long a sighting stays live**: `STALE_MS` (60 seconds) in
  `include/detection.h`. Some Flock cameras only probe every 30+
  seconds, so don't drop it much lower.
- **Add a new signature**: append to `kOuiTable` in
  `src/signatures.cpp`, with the matching `DetectionType` from
  `include/state.h` and a confidence grade (see
  [DETECTIONS.md](DETECTIONS.md)). Run `make -C test` — it checks for
  duplicate prefixes and labels too long for the screen — then
  re-flash.
- **Port to another board**: add an `[env:yourboard]` to
  `platformio.ini` with its own display header
  (`include/yourboard_user_setup.h`, pulled in with `-include`) and a
  `-D` flag for anything board-specific; touch, backlight and pin
  differences live in `#if` blocks keyed on that flag. After editing
  any `*_user_setup.h`, delete `.pio/build/<env>/lib*/TFT_eSPI` before
  building, or the board keeps the old display settings.
