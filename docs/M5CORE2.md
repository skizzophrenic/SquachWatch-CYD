# M5Stack Core2

The Core2 is the first board here whose every rail belongs to a power chip:
the AXP192 (v1.0/v1.3) or the AXP2101 (the 2023+ v1.1) owns the panel's
power, the backlight, the speaker's amplifier and the vibration motor, and
the panel and the touch chip come out of reset together from a pin on that
chip rather than an ESP32 one. The firmware probes which chip answered
(register `0x03`: `0x03` on an AXP192, `0x4A` on an AXP2101 — M5Unified's
own probe order) and drives whichever it found, so both revisions run the
same build.

- **Build it yourself**: `pio run -e m5core2 -t upload` (not on the web
  flasher; build it from source).
- **Chip**: ESP32-D0WDQ6-V3, 16 MB flash, two 6 MB OTA slots. 8 MB of quad
  PSRAM is fitted and deliberately left off — see below.

## What works

- **Display**: the ILI9342C, 320×240. This panel is **landscape-native**
  (320×240 RAM), unlike the CYDs' portrait ILI9341 — the stock TFT_eSPI
  rotation table turns the picture 90° with a mirror and drives 320
  addresses down the panel's 240-row axis, so this board uses M5Stack's own
  MADCTL values for it (`madctlRotationBits()` in `include/panel_colors.h`).
  Colours are BGR. The DMA frame push runs at 40 MHz, ~70 fps on the main
  screen.
- **Touch**: an FT6336 on the shared I2C bus (SDA 21 / SCL 22, 0x38). It
  reports the landscape screen's own pixels — 320 wide, 280 deep, the last
  40 rows being the three capacitive buttons under the glass — so the
  compiled-in mapping is an axis-swapped affine built by hand in
  `initTouchFit()` (`fromRanges()` cannot express a swap). The five-target
  calibration perfects it; SKIP is safe since the default is already right.
- **Power**: AXP192 recipe (v1.0/v1.3) verbatim from m5stack/M5Core2, or
  XPowersLib (v1.1). Battery percentage and the cable state come from the
  chip. The motor's rail (LDO3 on the AXP192) is **forced off** at boot:
  the chip is battery-backed and keeps its registers across resets and
  reflashes, so a rail an older build switched on stays on until a newer
  build switches it off.
- **Backlight**: the AXP192's DCDC3 (the v1.1's BLDO1) — brightness is a
  PMIC register, not a PWM pin. `applyBrightness()` writes it over I2C.
- **SD card**: shares the display's SPI bus (CS 4, MISO 38). Mounts the
  card, logs, saves. The status light is disabled on this board precisely
  because GPIO4 is the card's chip select.
- **Speaker**: an NS4168 on I2S (BCLK 12, LRCK 0, DATA 2), woken by the
  AXP192's GPIO2. No codec. Because the board's PSRAM is off, sounds are
  made on the fly by the tone-synthesis path the Cardputer ADV uses
  (`sound.cpp`), not rendered into the big buffer every PSRAM board uses.
  The console's `SOUND 0..10` plays them on demand.
- **Vibration**: the motor on the AXP192's LDO3 (the v1.1's DLDO1) is a
  dumb ERM on a rail, not a driver chip, so the alert patterns are timed
  on/off lists walked from the loop (`hapticBuzz()` in `main.cpp`, the
  same hook the T-Watch's DRV2605 hangs on; renamed from `twatchBuzz` so
  both boards can share it). A **BUZZ** row sits in the main settings --
  OFF/HIGH/MED/LOW like the T-Watch's, a tap plays the level so the
  choice is made by feel -- the HUNT tick is felt as well as heard, and
  the console's `BUZZ` plays the sample.
- **Bluetooth updates**: kept — the 16 MB layout has the room the classic
  CYDs lack, so this build carries the GATT server the 4 MB boards drop.

## Not yet

- **PSRAM.** On (remove the `build_unflags` line in `[env:m5core2]`), the
  8 MB would enable the film soundtracks and the whole-sound buffers at
  the cost of the frame push's speed (the frame sprite would live in
  PSRAM) and about 5 KB of IRAM the build does not have to spare — the
  link is already within a few KB of the plain-ESP32 IRAM ceiling with it
  off. Take it as a deliberate project of its own, not a flag to flip.

## Bring-up history (2026-12-28, on hardware)

Booted on the bench the same day: AXP192 answered at the first try, the
FT6336 at the second, and the board was catching AirTags before the hour
was out. The three real faults found on the glass, all fixed the same day:

1. **The picture sideways and clipped** — the portrait-panel rotation table
   on a landscape-native panel (see Display above).
2. **Red and blue swapped** — the ILI9342C wants BGR.
3. **The motor buzzing from the first second** — the bring-up enabled its
   rail with the others'; cleared explicitly now.

One trap worth knowing again: tapping **SKIP** on the first boot's touch
setup persists whatever the compiled-in mapping is as the saved
calibration, so a wrong default survives reflashes until the hold-anywhere
reset (a finger held anywhere on the screen right after boot wipes it and
the five targets run again). A settings wipe on the serial console's
order of battle: `esptool erase_region 0x9000 0x5000` clears NVS — with the
SD card out, or the card's save re-imports its hardware settings on the
next boot.
