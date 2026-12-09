# Elecrow CrowPanel Advanced 10.1" ESP32-P4: BETA (build it yourself)

A 10.1" 1024×600 IPS panel on an **ESP32-P4**, with an **ESP32-C6** beside it
for the radios: the same pairing as the [M5Stack Tab5](TAB5.md), in a bigger
frame. The build reuses all of the Tab5's app, radio and sensing code
(`-DTAB5=1`) and swaps the parts that differ (`-DCROWPANEL_P4=1`): the panel,
the blit, the touch, the radio's pins and the console.

| | M5Stack Tab5 | CrowPanel Advanced 10.1" P4 |
|---|---|---|
| Main chip | ESP32-P4 | ESP32-P4 (v1.3 on the unit this was brought up on) |
| Radio | ESP32-C6 over SDIO | ESP32-C6 over SDIO, 4-bit |
| Screen | 5" 1280×720 MIPI-DSI, portrait glass turned | **10.1" 1024×600** MIPI-DSI (EK79007), landscape as wired |
| Touch | ST7123 (or GT911) through M5GFX | **GT911** on I2C, driven by `gt911_touch.cpp` |
| Flash / PSRAM | 16 MB / 32 MB | 16 MB / 32 MB |
| USB | the P4's USB-serial-JTAG | **CH340** on UART0 (GPIO 37/38) |

**Status: BETA, build it yourself.** Not on the web flasher. Brought up on one
V1.2 board (2026-12-08): the whole UI, touch, WiFi detection, Bluetooth
detection and HUMAN SENSING work.

## What works and what does not

| | State |
|---|---|
| Screen, landscape 1024×600 | Works. The app draws the Tab5's 640×360 frame and the blit scales it 1.6× to 1024×576, with a 12-pixel black bar above and below; 70 to 90 fps on the main screen, about 35 on the SENSING page |
| Touch | Works. GT911, no calibration |
| WiFi detection | Works, through the C6 (the Tab5's sniff extension, unchanged) |
| Bluetooth detection | Works, through the C6 |
| Radio update | The C6 takes our firmware over the same ESP-Hosted OTA the Tab5 uses (written and checked on the bench with `crowpanel-p4-c6write`); the in-app RADIO UPDATE screen is the same code but has not been run on this board yet |
| HUMAN SENSING | Works, on the C6, the Tab5's pages as they are. Joined a saved network and pinged the router 50 times a second with none lost; with no network saved it parks on the loudest channel and listens. All four pages (SENSING, SCOPE, SNEAK, VITALS) draw and fit; VITALS locks a chest signal and records, but a full breathing read (a still minute) has not been done yet |
| SquachMesh | Built in, not checked yet |
| Monster C5 | Off. The Tab5 looks for one on its M5-Bus UART (GPIO 37/38); on this board those pins are the console |
| SD card, speaker, LoRa header | Not driven |
| Updates over WiFi or Bluetooth | Not yet, as on the Tab5 |

## Build and flash

Same toolchain as the Tab5: pioarduino (Arduino 3.3.12 / IDF 5.5.5), from its
own PlatformIO home.

```bash
PLATFORMIO_CORE_DIR=~/.pioarduino pio run -e crowpanel-p4
```

Flash `firmware.factory.bin` from the build folder at 0x0:

```bash
esptool --chip esp32p4 -p /dev/ttyUSB0 -b 460800 write_flash 0x0 .pio/build/crowpanel-p4/firmware.factory.bin
```

The console is the CH340 at 115200. Unlike the Tab5's USB-serial-JTAG, **DTR
and RTS reset the P4**: opening the port from most serial tools restarts the
board. To talk to a running board, open the port with DTR and RTS held off,
and send a bare newline before the first command: the port opening leaves a
stray byte in the console's line, and the first command otherwise comes back
"unknown command".

`firmware.factory.bin` at 0x0 rewrites the settings too (saved networks, the
first-boot colour check). To update a board that is already set up, flash only
`firmware.bin` at 0x10000.

The CrowPanel has no WIFI NETWORKS screen, like the Tab5. A network for HUMAN
SENSING goes in with the console's `WIFISAVE <name><TAB><password>` line;
`tools/tab5_wifi.py` sends that for a Tab5, but finds the board by its USB
serial number, so on the CrowPanel send the line from any serial tool.

Two bench builds sit beside it:

- `crowpanel-p4-radiotest`: the C6 link alone. Brings up SDIO, reads the C6's
  ESP-Hosted version, sends the hello, starts WiFi and runs one scan. Writes
  nothing to the C6.
- `crowpanel-p4-c6write`: the same, and if the C6 does not answer the hello it
  writes `tools/tab5-c6/c6_radio.bin` to it once, then restarts to check.

## The radio

| | Pin |
|---|---|
| SDIO CLK | 18 |
| SDIO CMD | 19 |
| SDIO D0 / D1 / D2 / D3 | 17 / 16 / 15 / 14 |
| C6 reset (active high) | **32** |

Slot 1, 4-bit, 40 MHz. The C6 has no power switch to turn on: it is powered
with the board.

**The reset pin is 32 on the board this was brought up on, not 54.** Elecrow's
own V1.2 examples disagree with each other (their IDF lessons say 54, their AI
example says 32). Pulsing 54 left the link up; pulsing 32 dropped it. With the
wrong pin the C6 is never reset between P4 boots, keeps streaming from the last
session, and the link comes up corrupt about two boots in three ("Dropping
packet(s) from stream", a flood of "task still writing Rx data to queue", then
`sdmmc_send_cmd returned 0x107` and a reboot). A board that really resets on 54
builds with `-DCROWPANEL_P4_C6_RESET=54`.

The C6 ships with Elecrow's ESP-Hosted 2.12.3 (stock, no sniff extension).
Elecrow publishes that image and an OTA guide, so it can go back on the same
way if wanted. Its partitions (two 1920 KB OTA slots, 4 MB DIO) take our
`c6_radio.bin` as they are.

## The screen

EK79007 on two MIPI-DSI lanes at 900 Mbps, 51 MHz pixel clock, RGB565, through
`esp_lcd` (no M5GFX). The DSI PHY runs on the P4's LDO3 at 2.5 V. Backlight on
GPIO 31 (PWM). The app's 640×360 8-bit frame sits in internal SRAM, as on the
Tab5; the blit maps logical pixel n to native pixels n×8/5 up to (n+1)×8/5, so
each one lands 1 or 2 pixels wide and tall, and only touches rows that changed.
The 1.6 is not a whole number, so text and pixel art are slightly uneven up
close; it was chosen over a sharp 2× (512×300) because the Tab5's own screens,
HUMAN SENSING above all, are laid out for 640×360 and clipped at 512×300.
Touch maps back the same way (Y 12 to 588 is the frame).

The bigger frame costs internal RAM: about 145 KB free after Bluetooth starts,
130 KB with HUMAN SENSING open.

## Facts that each cost an evening

- **LDO4 breaks the radio.** The core's generic `esp32p4` variant switches the
  P4's LDO4 on at 3.3 V the first time any GPIO from 39 to 48 is used (it is
  sized for Espressif's Function EV board). Touch is on 40-46, so the moment
  the GT911 started, LDO4 came on and the C6's SDIO link failed. This board has
  its own variant (`variants/crowpanel-p4`) without that, and the panel asks
  only for LDO3.
- **The console is a UART, not USB.** The Tab5's code sets a TX timeout on
  `Serial` for its USB-serial-JTAG and opens `Serial1` on GPIO 37/38 to look
  for a Monster C5. On this board both are wrong: the first does not exist on
  a UART, and the second took the console's pins and stalled every print.
- **The C6 reset pin** (above).

## Pinout

| | Pin |
|---|---|
| Touch I2C SDA / SCL | 45 / 46 |
| Touch reset / INT | 40 / 42 |
| GT911 address | 0x5D |
| Backlight | 31 |
| Console TX / RX | 37 / 38 |
