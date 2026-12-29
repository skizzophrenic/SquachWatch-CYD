# Pinout — ESP32-2432S028R ("CYD")

> **Attribution:** DSQWatch is a modified version of
> [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) by
> TalkingSasquach and contributors, licensed under the GNU GPL v3.0. This file was
> changed for DSQWatch in December 2026 and stays under the same license, see
> [LICENSE](../LICENSE).

Pin assignments used by DSQWatch. Verified against the most
common Sunton "USB-C" revision of the board. (The 3.2" and 3.5" boards' pins are
in `include/cyd32c_user_setup.h` and `include/cyd35_user_setup.h`.) Other CYD revisions
may differ — check your board's silkscreen and the
[witnessmenow/ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display)
repo for variants.

## TFT (ILI9341 / ILI9342C) — VSPI bus

| Signal | GPIO |
|---|---|
| MOSI   | 27   |
| SCLK   | 14   |
| CS     | 15   |
| DC     |  2   |
| RST    |  4   |
| BL (backlight, PWM) | 21 |

## Touch (XPT2046) — HSPI bus

| Signal | GPIO |
|---|---|
| CS     | 33   |
| IRQ    | 36   |
| MOSI   | 32   |
| MISO   | 39   |
| SCLK   | 25   |

## SD card — VSPI bus (shared with TFT)

| Signal | GPIO |
|---|---|
| CS     |  5   |
| MOSI   | 23   |
| MISO   | 19   |
| SCLK   | 18   |

The SD card shares `MOSI` and `SCLK` with the TFT. The firmware
selects between them via their respective `CS` lines. The SD card
is optional — if no card is inserted at boot, the firmware just
skips SD logging and everything else works.

## Spare GPIOs

The spare pins on the connectors are GPIO 22 and 35. GPIO 27 on CN1 is
also free, but the firmware drives it high at boot. GPIO 35 is input only.

The pins an older version of this list called unused are in use:

| GPIO | Used for |
|---|---|
| 0 | BOOT button |
| 1, 3 | USB serial console |
| 4, 16, 17 | status light (RGB LED) |
| 12, 13 | display bus |
| 21 | backlight |
| 26 | speaker |
| 34 | light sensor |
| 37, 38 | not on the connectors |

## Sources

- [witnessmenow/ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) (MIT)
- [Fr4nkFletcher/ESP32-Marauder-Cheap-Yellow-Display](https://github.com/Fr4nkFletcher/ESP32-Marauder-Cheap-Yellow-Display)
- Sunton schematic for the ESP32-2432S028R (publicly available in
  the witnessmenow wiki).
