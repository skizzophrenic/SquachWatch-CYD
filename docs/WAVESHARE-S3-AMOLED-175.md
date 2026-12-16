# Waveshare ESP32-S3-Touch-AMOLED-1.75C (`ws-s3-amoled175`)

A 1.75" **round** AMOLED on an ESP32-S3: 466×466 CO5300 panel on a four-lane
QSPI bus, CST9217 capacitive touch, AXP2101 power chip, QMI8658 IMU, 8 MB octal
PSRAM and 32 MB flash. Everything behind `-DWS_S3_AMOLED175`; the other S3
boards are untouched. BETA: bring-up started 2026-11-30, see **Status** for what
has been looked at on a board and what has not.

## Build / flash

A community board, not tested by the maintainer. For its first release the web
flasher offers it only under `?lab=1`. Or build it:

```
pio run -e ws-s3-amoled175 -t upload
```

The flasher's FIND MY BOARD matches by chip and flash size. This board has
32 MB of flash and the build is a 16 MB image, so pick it from the list by name.

The board has no USB-UART chip: the S3's own USB-Serial/JTAG is the console
(115200) and the loader. The env passes `--before=usb_reset`, which enters the
loader over USB with no button when the port is already there. If no port
appears, **hold BOOT while plugging the USB cable in**, or hold BOOT, tap
PWR/RESET, release BOOT. If the board comes up dark and enumerates as
`USB JTAG_serial debug unit`, BOOT is being held at reset; in the aluminium case
it can be pressed by the case itself. Loosen it and power-cycle.

Opening the serial port resets the chip. Use a reader that leaves DTR and RTS
alone (`pio device monitor` is fine; some pyserial scripts are not).

## How the round screen is handled

SquachWatch has no notion of a round screen, and a 466 px panel is about 2.6×
as dense as a CYD's, so drawing the normal layout 1:1 would be tiny text on a
disc with its corners cut off. Instead the app draws the **T-Watch's 240×240
layout** (every layout keys off `tft.width()` and `tft.height()`, so the watch's
screens come out as they do on the watch) and the push scales it by 4/3: the UI
is a 320 px square in the middle of the disc. Its corners are 226 px from the
centre and the disc's radius is 233, so nothing is clipped and every button is
reachable.

Left like that, the UI is a square on a black disc. So the frame is bigger than
the UI: a **336 px canvas** with the UI in a 240 px datum viewport at its centre
(`width()` and `height()` report the viewport, so no screen knows). The
backgrounds are drawn without the viewport, across the whole canvas
(`Theme::RoundCanvas`, around each background draw), and the push scales the
canvas to 448 px. The remaining margin to the panel's 466 px is filled with the
canvas's own edge pixels, which for art made of horizontal bands carries the
bands on, and the disc has no black sliver at its sides. The ring outside the UI
square is reset to the background colour every frame, so a screen with no art
(TERMINAL MODE, alerts) gets a plain ring and not a stale one.

The scale is `SQW_ROUND_NUM` / `SQW_ROUND_DEN` (4/3), and the geometry, with the
mapping the push, the direct draws and the touch all share, is
`include/ws_s3_amoled175_board.h`. `make -C test` checks that a tap lands on the
pixel that was drawn there. Rotation is fixed: a square canvas on a round panel
has nothing to rotate to. The env builds with `-DSQW_BG_MAX_W=336` for the
backgrounds' buffers.

Not done: the corner controls (the title icons, the BACK strip) still sit where
the watch has them, in the corners of the UI square.

## Pin map

| Function | Detail |
|---|---|
| Display (CO5300) | QSPI CS 12, CLK 38, D0 4, D1 5, D2 6, D3 7; RST 39. No backlight pin: brightness is the panel's own command `0x51` |
| Touch (CST9217) | I2C SDA 15 / SCL 14, addr `0x5A`, RST 40, INT 11 (polled) |
| AXP2101 | on the touch bus; battery readout only |
| Buttons | BOOT on GPIO0 (POCKET MODE), PWR |

Pins are from Waveshare's schematic as used by a working firmware on this board.

## Board-specific notes

- **The visible area starts at column 6.** The CO5300's RAM is 480 wide and the
  panel shows 466 of it from column 6, so the driver adds 6 to every column
  address. The controller also takes its window **without rounding**: an odd
  start or width leaves coloured streaks on the right edge, which is why spans
  are whole even rows and the canvas origin is even.
- **Wire protocol** is the ST77922's (the Freenove 3.5"): `0x02` one-lane
  register writes, `0x32` with `0x2C`/`0x3C` for four-lane pixels, RGB565 high
  byte first. A pink screen means the byte order is wrong.
- **The panel is not on the S3's IO_MUX pins**, so the bus runs through the GPIO
  matrix at 40 MHz. 80 MHz is untried (`-DSQW_QSPI_HZ=80000000`).
- **Touch axes are mirrored** against the panel; the driver flips both, then
  maps the panel pixel back to the canvas. A touch in the black ring is ignored.
- **The AXP2101 is read, not configured.** The panel runs on the chip's default
  rails and nothing here changes them.
- **Not wired up yet:** the SD slot, the ES8311 speaker, the QMI8658 IMU. They
  are left off rather than guessed at.
- The env stays on the pinned `espressif32@6.5.0` and declares 16 MB with the
  same partition table as the other S3 boards (the black box assumes it); the
  other 16 MB of flash is unused.

## Status

BETA, checked on one board (2026-11-30). Seen working: the picture (colours right,
centred, no streaks at the edges), the backgrounds running out to the round edge,
touch (taps land where the finger is), the AXP2101 battery readout, the brightness
setting, the screen timeout dimming and waking, BOOT as POCKET MODE, and WiFi and
BLE detection.

Not tested: the QSPI bus at 80 MHz (`-DSQW_QSPI_HZ=80000000`; it runs at 40 MHz),
the panel's sleep for POWER OFF (not wired up), the battery gauge with no cell
fitted, and anything on the SD slot, the ES8311 speaker or the QMI8658 IMU, which
this port does not use.

`-DSQW_QSPI_TEST=1` draws four colour quadrants across the whole panel for five
seconds at boot (red | green over blue | white), which tells a wrong byte order or
a column-offset fault apart from everything else.
