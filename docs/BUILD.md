# Building DSQWatch

> **Attribution:** DSQWatch is a modified version of
> [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) by
> TalkingSasquach and contributors, licensed under the GNU GPL v3.0. This file was
> changed for DSQWatch in December 2026 and stays under the same license, see
> [LICENSE](../LICENSE).

The friendliest possible walkthrough. If you have a CYD board and
a computer, you can flash this in about ten minutes.

It walks through the classic 2.8" CYD; the other boards use the environment
names in [Which build?](#which-build).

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
git clone <this repository> DSQWatch
cd DSQWatch
```

If you don't have `git`, you can also download a ZIP from GitHub
and unzip it.

## Install the USB driver (Windows only)

Most operating systems already know the CYD's CH340 / CP2102 USB
bridge. On Windows 7 or older, install the CH340 driver manually:
- [CH340 driver download](http://www.wch-ic.com/downloads/CH341SER_EXE.html)

## Which build?

Each board has its own environment in `platformio.ini`:

| Environment | Board |
|---|---|
| `cyd-fast` | 2.8" CYD, ST7789 screen (ESP32-2432S028R), display at 80 MHz. Start here. |
| `cyd` | The same board at the stock display clock. Use it if `cyd-fast` gives you speckles or a white screen. |
| `cyd-ili9341` | 2.8" CYD with the older ILI9341 screen. (`cyd-ili9341-fast` exists, but this panel usually can't keep up at 80 MHz.) |
| `cyd32c` | 3.2" capacitive, ESP32-2432S032C (already runs at 80 MHz) |
| `cyd35-fast` | 3.5" resistive, ESP32-3248S035R, display at 80 MHz |
| `cyd35` | The same at the stock display clock |
| `cyd35c-fast` | 3.5" capacitive, ESP32-3248S035C |

`cyd-fast-flood` is a bench build that feeds the scanner made-up traffic.

**Don't know which screen you have?** Nobody can tell from the outside.
For a 2.8" CYD, start with `cyd-fast`; a solid white screen means try
`cyd`, then `cyd-ili9341`.

## Build and flash

**From VS Code:**
1. Open the `DSQWatch` folder (File → Open Folder).
2. Click the PlatformIO sidebar icon (the alien-head).
3. Under "Project Tasks" → "cyd-fast" (or your board's environment) →
   "General" → click **Upload**.

**From the command line:**
```sh
pio run -e cyd-fast -t upload
```

Always name the environment with `-e`. A bare `pio run` builds the
default set (one per board), and a bare `pio run -t upload`
would try to flash all of them to your one board.

The first build downloads the toolchain + libraries (~200 MB, takes
a few minutes). Subsequent builds are quick.

If asked to select a serial port, pick the one labeled
`USB-SERIAL CH340` (Windows), `/dev/cu.usbserial-*` (macOS), or
`/dev/ttyUSB0` (Linux).

The serial console on the CYD builds runs at **2,000,000 baud**
(`pio device monitor -e cyd-fast` picks that up from `platformio.ini`).
At 115200 it reads as garbage.

At every start it prints the name, the board, the version and why it
started. Type `HELP` for the commands worth knowing, `HELLO` for the
greeting again in color, and `CRASH` for what to copy into a report after
a crash.

## First boot

The CYD will reboot and:
1. Ask for a **touch calibration**: five targets, tap and hold each
   for a second, then one more dot to check it landed. (The capacitive
   boards need none.) Boards updating
   from older firmware get a **SKIP** button that keeps the touch they
   had. Walk away and it carries on booting and asks again next time.
2. Show the **DSQWatch splash** for about three seconds.
3. On the very first boot, show the **colour check**: the words RED,
   GREEN and BLUE. If they don't match their colours, tap **INVERT**
   and **ORDER** until they do, then **DONE**.
4. Drop into the **main screen**: what is in range by kind, the last hour of
   radio traffic, and the button bar, with a page about the four buttons
   the first time.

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
  tests on your computer (just `g++` and `make`).
- **Emulator:** `sim/` runs the firmware's real UI code on a PC and
  writes PNGs, so a screen change doesn't need a flash. See
  [sim/README.md](../sim/README.md); on Windows it runs inside WSL.
- **One `pio run` at a time.** Two builds running at once can wipe
  each other's `.pio/build` folders.

## Next steps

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
