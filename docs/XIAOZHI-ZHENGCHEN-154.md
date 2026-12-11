# Xiaozhi cube 1.54" and zhengchen 1.54" — board adapters

Bring-up profiles for two ESP32-S3 boards with a 1.54" 240x240 ST7789 and
no touch panel. They are **not** in `default_envs` and not in the web
flasher's board list: the shipping trio (CYD family) is unchanged. No
hardware was flashed while adding them; the builds below are compile-only
proofs. Flash only a board you have in hand and identified (see
"Identifying the board" at the end).

Pin maps and flash/PSRAM settings are taken from the verified
`xiaozhi-cube-154` / `zhengchen-154` envs in PotsWatch (`42712a0`) and
PotsCharm (`60e0e50`), audited in task `t_a779b43d`. This CYD tree keeps
its own build flavour: `SQUACH_MESH=1`, no voice stack. Nothing from
PotsCharm's voice stack (Opus, `POTS_VOICE`, `VOICE_*`) is ported here.

## Profiles

| | `xiaozhi-cube-154` | `zhengchen-154` | CYD (`cyd` / `cyd-ili9341`, unchanged) |
|---|---|---|---|
| SoC / board | ESP32-S3, `esp32-s3-devkitc-1` | ESP32-S3, `esp32-s3-devkitc-1` | ESP32 classic, `esp32dev` |
| Flash / PSRAM | 16 MB / 8 MB OPI PSRAM, `qio_opi`, flash `qio` 80 MHz | 16 MB / 8 MB OPI PSRAM, `dio_opi`, flash `dio` 80 MHz | 4 MB / no PSRAM |
| Display | ST7789 240x240, SPI 40 MHz, inversion on, **no rotation** (native portrait) | same | 240x320 ST7789 or ILI9341, `TFT_ROTATION 1` (logical 320x240), inversion off |
| Display pins MOSI/SCLK/CS/DC/RST | 10 / 9 / 14 / 8 / 18 | 41 / 42 / 21 / 40 / 45 | 13 / 14 / 15 / 2 / none |
| MISO | none (-1) | none (-1) | 12 |
| Backlight | GPIO13 (`BL_PIN_S3` for `XIAOZHI_CUBE`) | GPIO20 (`BL_PIN_S3` for `XIAOZHI_ZHENGCHEN`) | GPIO21 (`TFT_BL`) |
| Partitions | `partitions_twatch.csv` (see below) | same | `partitions_ota.csv` (2 x 1.92 MB app slots) |
| Serial | native USB-CDC, 115200 | UART0 via CH340, 115200 | CH340, 2000000 baud |
| Touch | none | none | XPT2046 resistive (original CYD) / capacitive (JC2432W328C), auto-detected |

User setups: `include/xiaozhi_cube_154_user_setup.h`,
`include/zhengchen_154_user_setup.h` (forced with `-include`, like the
other small boards). Fonts loaded: GLCD + font 2 — all this tree calls.

### Partitions (`partitions_twatch.csv`, both S3 boards)

| Offset | Size | Partition |
|---|---|---|
| 0x009000 | 20 KB | nvs |
| 0x00E000 | 8 KB | otadata |
| 0x010000 | 4 MB | app0 (OTA slot 0) |
| 0x410000 | 4 MB | app1 (OTA slot 1) |
| 0x810000 | 128 KB | unnamed gap (black box) |
| 0x830000 | 64 KB | coredump |

NVS and otadata sit at the same offsets as on CYD, so settings survive.

## Keys (both S3 boards)

Three keys, `INPUT_PULLUP`, **active LOW**, read by the new
`smallKeysRead()` branch for `XIAOZHI_CUBE || XIAOZHI_ZHENGCHEN`
(`src/main.cpp`), modelled on the verified PotsWatch/PotsCharm logic:

| Key | xiaozhi-cube-154 | zhengchen-154 | Behaviour |
|---|---|---|---|
| BOOT (GPIO0) | GPIO0 | GPIO0 | press at the cursor; held past 600 ms → HOME |
| VOL+ (next) | GPIO40 (code default) | **GPIO10** (`-DCUBE_KEY_UP=10` in env) | edge step, auto-repeat 420 ms → 110 ms; hold > 600 ms → `nextLong` |
| VOL- (prev) | GPIO39 | GPIO39 | edge step, auto-repeat; hold > 600 ms → `prevLong` |

`nextLong`/`prevLong` are carried on `SmallKeys` (as in the old tree);
no consumer reads them in this CYD tree yet — the follow-up button-focus
task (`t_6e6771db`) owns wiring them to the alert bubble. On zhengchen
the env override is
load-bearing: GPIO40 is `TFT_DC` there, so the shared default VOL+ pin
would drive the display instead of the key.

CYD is untouched by all of this: it has no key cursor
(`SQW_KEYCURSOR` is 0), touch stays the input, and BOOT GPIO0 keeps its
pocket/charge behaviour.

## Hardware capability boundaries (what these boards cannot do in this build)

- **No touch.** Navigation is the key cursor over the same rectangles
  the CYD touch path uses (`uiXStops`/`uiXTap` pairs). Screens without
  stops fall back to BACK + a coarse 3x4 grid.
- **No voice, no microphone path, no speaker.** Sound-less build by
  design; PotsCharm's voice stack stays in PotsCharm.
- **No battery gauge.** No `BATT_*` defines; nothing in this tree reads
  one on these boards.
- **Human Sensing: single page.** `SENSE_RICH` (SENSING/SCOPE/SNEAK/
  VITALS pages) is not enabled for these profiles — that stays with
  TDeck/Freenove-S3/Tab5/sim. With PSRAM present there is no
  `SENSE_NO_BLE` restart on sensing entry (that restart is CYD-only,
  because CYD has no PSRAM).
- **240x240 logical screen.** Compact-layout (`SQW_SMALL`) screens and
  stops are used as-is; nothing assumes the CYD's 320x240 landscape.

## Builds (compile proof, 2026-12-11, this tree)

Reproducible protocol (raw logs live as card artifacts, not in git):

```sh
pio run -e xiaozhi-cube-154
pio run -e zhengchen-154
pio run -e cyd
make -C test -j4
```

| Env | Result | RAM | Flash used / slot | `firmware.bin` |
|---|---|---|---|---|
| `xiaozhi-cube-154` | SUCCESS | 94100 / 327680 (28.7%) | 1779365 / 4194304 (42.4%) | 1779728 B |
| `zhengchen-154` | SUCCESS | 93220 / 327680 (28.4%) | 1770269 / 4194304 (42.2%) | 1770640 B |
| `cyd` (regression) | SUCCESS | 97704 / 327680 (29.8%) | 1865945 / 1966080 (94.9%) | 1872240 B |

`make -C test -j4`: exit 0, "all passed", 2380 lines matching ` ok`.

Note: `firmware.bin` sizes are **not byte-reproducible across days** —
`src/clock.cpp` embeds `__DATE__`, so rebuilds of the same commit on a
different date differ by a few bytes (observed −16 B). Treat the sizes
above as this run's measurement, not a checksum; do not use a bin
sha256 as build proof.

One bug found by the zhengchen build and fixed here:
`Serial.setTxTimeoutMs()` exists only on the native-USB Serial class.
The three call sites (setup + sense shot) were guarded by board name
(`SQW_S3`…), which also matches zhengchen's UART0 Serial. The guard now
also requires `ARDUINO_USB_CDC_ON_BOOT` (numeric — the core defines it
as 0 when unset, so a bare `#ifdef` is not enough). The cube (USB-CDC)
keeps the timeout behaviour; zhengchen compiles clean.

## Flashing

Build first, flash second. `pio run -t upload` writes bootloader (0x0),
partitions (0x8000) and the app (0x10000) only — **NVS at 0x9000 is not
touched**, so settings survive a firmware flash. Never write a merged
(factory) image at 0x0 without checking: its 0xFF padding would erase
NVS.

Addresses of the parts PlatformIO uploads for the S3 boards:

| Offset | File |
|---|---|
| 0x0000 | `bootloader.bin` |
| 0x8000 | `partitions.bin` |
| 0x10000 | `firmware.bin` (app0; app1 at 0x410000 is for OTA) |

### xiaozhi-cube-154 (native USB, `/dev/ttyACM0` on the bench host)

1. Check nothing else holds the port: `lsof /dev/ttyACM0` (opening the
   port toggles DTR and resets the chip; a stray monitor breaks a flash).
2. `pio run -e xiaozhi-cube-154 -t upload`
3. Serial monitor at 115200: expect
   `Xiaozhi cube 1.54 -- no touch panel; BOOT on GPIO0, VOL+ 40, VOL- 39.`

### zhengchen-154 (CH340, `/dev/ttyUSB0` on the bench host)

1. Put the board in download mode by hand (BOOT button while plugging
   in / resetting).
2. Flash in **one** esptool call, no reset mid-flash:
   `pio run -e zhengchen-154 -t upload` handled this way on the bench,
   or directly:
   `esptool.py --chip esp32s3 --port /dev/ttyUSB0 --baud 115200 write_flash 0x0 bootloader.bin 0x8000 partitions.bin 0x10000 firmware.bin`
   (files from `.pio/build/zhengchen-154/`; keep 115200 — the verified
   rate for this board's stub).
3. Reset. Serial (UART0/CH340) at 115200: expect
   `Zhengchen -- no touch panel; BOOT on GPIO0, VOL+ 10, VOL- 39.`

## Rollback

- Re-flash the previous firmware the same way (correct env, correct
  parts at the offsets above). CYD rollback = flash your panel's env
  (`cyd` ↔ `cyd-ili9341` are interchangeable on the same glass; a wrong
  panel driver shows as a solid white screen, see `docs/BUILD.md`).
- NVS/settings survive `pio run -t upload`; a merged-image write at 0x0
  or an `erase_flash` does not — settings then reset to defaults
  (namespace on the S3 boards is the same `squachwatch`/`squachy` as
  CYD, so a board moved between CYD and S3 trees keeps its settings
  only if you avoid the erase paths above).

## Identifying the board (before flashing anything)

- CYD 2.8": ESP32 classic, 4 MB flash, white-screen check per
  `docs/BUILD.md` decides ST7789 vs ILI9341. Nothing here changes that.
- Cube vs zhengchen: both are ESP32-S3 16 MB + 8 MB PSRAM with a
  240x240 ST7789, but **different pin maps and different flash modes**
  (`qio_opi` vs `dio_opi`) and different serial (native USB vs CH340).
  `esptool flash_id` + the USB description (USB-JTAG/CDC vs CH340)
  distinguish them. When in doubt, do not flash: the wrong profile
  drives the wrong pins.

## Hardware test protocol (for whoever flashes the real boards)

1. `esptool flash_id` matches 16 MB; serial opens at 115200 without
   resets from other processes (`lsof` clear).
2. Boot log line names the right board and VOL pins (above).
3. Screen: portrait 240x240, not mirrored/rotated, colours sane
   (inversion on), backlight dims from Settings.
4. Keys: VOL+/VOL- move the highlighted stop once per press; holding
   repeats after 420 ms then every 110 ms; BOOT presses the stop;
   BOOT held > 600 ms goes HOME; VOL hold > 600 ms reports
   nextLong/prevLong (alert-bubble like/dislike wiring is the
   `t_6e6771db` follow-up, not this task).
5. Walk the main screens (menu tiles, a settings list, a modal, the
   keyboard, dex, desk clock) — every element reachable by cursor.
6. Human Sensing: opens without a reboot on these boards; banner and
   RECAL reachable by cursor; leaving returns radio to the detector.
7. Mesh: node appears on the peers' lists (same `SQUACH_MESH=1` wire
   format as CYD; cross-tree mesh compat was not proven by this task).
8. CYD regression (if a CYD is handy): touch still works, BOOT still
   does pocket/charge, sensing entry behaviour unchanged.
