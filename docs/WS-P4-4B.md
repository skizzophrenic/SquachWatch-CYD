# Waveshare ESP32-P4-WIFI6-Touch-LCD-4B: BETA (build it yourself)

A 4" square board: an **ESP32-P4** with a 720×720 ST7703 MIPI-DSI panel and
GT911 capacitive touch, and an **ESP32-C6** beside it for the radios. That is
the Tab5's arrangement, so this build is the Tab5 build (`TAB5`) plus
`WS_P4_4B` for the parts that differ: the panel, the touch pins, the backlight
and the C6's reset line. Everything else (the UI, the C6 radio over
ESP-Hosted, the embedded C6 image and its RADIO UPDATE) is the Tab5's code.

| | M5Stack Tab5 | Waveshare 4B |
|---|---|---|
| Screen | 5" 1280×720, M5GFX | **4" 720×720 ST7703**, esp_lcd (two DSI lanes) |
| What the app draws | 640×360, doubled | **360×360, doubled** to fill the square |
| Touch | in the panel chip | **GT911** on SDA 7 / SCL 8, reset 23 |
| Backlight | M5GFX | GPIO26, LEDC, active low |
| C6 link | SDIO CLK 12 CMD 13 D0-3 11 10 9 8, reset 15 | ESP-Hosted's defaults: CLK 18 CMD 19 D0-3 14-17, reset 54 |
| Console and flashing | the P4's USB-serial-JTAG | the **USB TO UART** port (a CH343P on UART0) |

## Building and flashing

```
pio run -e ws-p4-4b
```

Flash through the port marked **USB TO UART**. On that port the CH343P cannot
reset the chip into download mode, so hold **BOOT** while plugging the board
in, write the four images with esptool (`--before no_reset`: bootloader at
0x2000, partitions at 0x8000, `boot_app0.bin` at 0xE000, firmware at 0x10000),
then unplug and replug it (no buttons) to boot. That is how this build was
tested; `pio run -e ws-p4-4b -t upload` has not been tried on it. Not on the
web flasher.

On the first boot a board whose C6 still runs Waveshare's stock ESP-Hosted
image shows **RADIO UPDATE**. Tap UPDATE and keep it plugged in; the board
restarts with the radio working.

`-DWS4B_WIDE` in the env's `build_flags` keeps the Tab5's 640×360 layout
instead, scaled 9/8 to the full width and letterboxed top and bottom.

HUMAN SENSING's screens: the Tab5's own (`ui_sensing_tab5.cpp`) are drawn for
640 wide, so the square build uses the smaller boards' (`ui_sensing_cyd.cpp`,
all four pages) with a 360×360 row in their layout table, as the JC4880P443C
does. `-DWS4B_WIDE` keeps the Tab5's.

There is no M5-Bus, and GPIO37/38 (the Tab5's M5-Bus UART) are UART0, the
console, on this board. So the build never looks for a Monster C5 there:
HUMAN SENSING goes straight to the onboard C6.

## What has been checked on hardware

- The panel, touch and the square 360×360 picture filling the glass.
- The backlight: at duty 420 of 1023 the panel reads as black, so any nonzero
  brightness starts at `WS4B_BL_MIN` (775 of 1023, the lowest level seen
  readable) in `include/ws_p4_4b_board.h`. The app's dim step during radio
  start no longer blanks the screen, which also means that dim barely dims
  here, and the brightness setting covers 76-100%.
- RADIO UPDATE from the factory C6 image to SquachWatch's (ESP-Hosted slave
  2.12.13); after it the C6 answers, WiFi and the Bluetooth controller start,
  and scanning starts.
- HUMAN SENSING's boot path on the onboard C6: the console keeps printing
  through the radio start and scanning (no Monster C5 probe on GPIO37/38).
- HUMAN SENSING's 360×360 screens, checked by eye on the board and in the
  emulator (every room and all four pages fit).

## Not checked yet

- Every screen at 360 wide. The Tab5's layouts are drawn for 640, and the
  radio and screen-check prompts were narrowed for this board; others may be
  tight.
- Sound, battery and OTA (not in the Tab5 build either).
- The Tab5's SD card logging, SPECTRUM, full-colour Theater film and ALLEY
  CAT: not wired up for the 4B yet.

## Sources

The pins, panel init and backlight come from Waveshare's BSP
(`waveshare/esp32_p4_wifi6_touch_lcd_4b` 3.0.1), Waveshare's pin table for the
board and its example repository (`waveshareteam/ESP32-P4-WIFI6-Touch-LCD-4B`);
details in
`include/ws_p4_4b_board.h`. The ST7703 driver in `src/ws4b_st7703/` is
Waveshare's `esp_lcd_st7703` 2.0.0 (Apache-2.0), vendored with only its version
macros added.
