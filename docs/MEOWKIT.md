# MeowKit-S3

The retail MeowKit (MeowKit-S3, the Kickstarter unit): an ESP32-S3 handheld
with a 320×240 IPS screen, capacitive touch, a joystick, two buttons, a
speaker, an SD slot and a battery. It builds as `meowkit`.

**Status: on the web flasher** from the release after v1.51.2 (BETA until v1.53.0). Runs on a
retail unit: screen, touch, joystick, buttons, power button, SD card and
detection all work. See [What works](#what-works).

## Build and install

**From the web flasher:** pick **MeowKit-S3**, and when the browser lists two
ports, pick the **CH340** one (USB-SERIAL CH340K). It resets the S3 into
install mode by itself, no BOOT button: tested 2026-12-06 with SquachWatch
running. If it does not answer from the maker's firmware, use the BOOT-button
steps below and try again.

**From source:**

```bash
pio run -e meowkit -t upload --upload-port COMxx
```

The board has one USB-C, into a small USB hub with the S3's own USB and a
CH340K behind it. Uploads work through either; the CH340K's port is the
dependable one (2026-12-06: the S3's own port in download mode did not answer
esptool, the CH340K's did). If it is running the maker's
firmware, put it in download mode first (the maker's steps): power it off,
unplug it, hold the BOOT button through the hole on the back (a jumper wire
fits), hold the power button for 1–2 s, let go of power and then BOOT, and
plug the USB-C in. The screen stays dark, and a new COM port appears whose
serial number is the board's MAC (not the CH340K's). Once SquachWatch is on it,
uploads reset it into download mode by themselves.

**The first boot cleans up after the maker's firmware.** An install only writes
SquachWatch's own regions, and the maker's firmware keeps its settings in the
same place SquachWatch does: its own config, the WiFi store (the network and
password it was given, in the clear) and radio calibration. On its first boot
SquachWatch finds none of its own settings there, erases all of it once, along
with its black box and crash summary areas, and leaves a mark so it never does
it again (`MeowKit::firstInstallClean()`). A board already running SquachWatch
keeps its settings. Tested 2026-11-29 by writing the maker's settings area
back from a backup: 27 entries found and erased, a clean start.

**Back the maker's firmware up first** if you may want it back: the whole
16 MB, in download mode. On the unit here a single `read-flash` of it stalled
("The chip stopped responding") at the same few sectors every time, first at
0x14E000: esptool's stub over the S3's USB chokes on them. Read it 1 MB at a
time, and any 64 KB piece that stalls with `--no-stub` (the ROM's slower
reader, which gets them), then join the pieces:

```bash
python -m esptool --chip esp32s3 --port COMxx read-flash 0x100000 0x100000 part01.bin
python -m esptool --chip esp32s3 --port COMxx --no-stub read-flash 0x140000 0x10000 piece.bin
```

and check the joined file against the chip, which is fast (the chip hashes it):

```bash
python -m esptool --chip esp32s3 --port COMxx verify-flash 0 meowkit_factory.bin
```

and to put it back:

```bash
python -m esptool --chip esp32s3 --port COMxx --baud 115200 write-flash 0 meowkit_factory.bin
```

## Controls

| Control | Does |
|---|---|
| Touch | everything, as on every touch board |
| Joystick up / left | the cursor to the stop before (held, it repeats) |
| Joystick down / right | the cursor to the next stop |
| A | press where the cursor is (held is a long press). With the cursor hidden, the first press only shows it |
| B | BACK; held, HOME |
| Power, short press | POCKET MODE: screen off; another press turns it back on |
| Power, long press | off (the power chip's own; press it again to turn on) |

The screen is landscape only; the rotate button is hidden.

## Hardware

From the maker's published v1.0.4 pin map, checked on a unit (see
[What works](#what-works) for what was checked how).

| Part | Pins |
|---|---|
| Module | ESP32-S3-WROOM-1-N16R8: 16 MB QIO flash, 8 MB OPI PSRAM |
| USB | the S3's own, GPIO19/20 (the console), behind a hub on the USB-C; a CH340K shares the hub |
| ST7789 IPS 240×320, held landscape | SPI MOSI 40, SCLK 41, DC 39, no MISO. **CS and RESET are on the PCA9557** (IO1, IO0). Inversion on, RGB, rotation 3, SPI mode 3; 80 MHz, on SPI3 |
| Backlight | GPIO42, PWM, **active low** (HIGH is off) |
| I2C (shared) | SDA 1, SCL 2, 100 kHz |
| AXP173 power chip | 0x34. DCDC1 and LDO2/3/4 at 3.3 V feed the board; battery voltage and charge flag; PEK is the power button. PMU IRQ on GPIO43 (unused: polled) |
| PCA9557 I/O expander | 0x19. IO0 LCD reset, IO1 LCD CS, IO2 W25Q64 CS, IO3 speaker amp enable (high on), IO6 touch reset |
| FT6336 touch | 0x38; reports panel pixels in the panel's portrait frame. Reset is the expander's IO6 |
| Speaker | ES8311 codec 0x18 over I2S MCLK 15, BCLK 14, WS 13, DOUT 16, into an NS4150B (enable on the expander's IO3) |
| SD card | SDMMC 1-bit: CLK 47, CMD 48, D0 21 |
| Status light | one WS2812 on GPIO38 |
| Joystick | up 12, down 18, left 17, right 8 (to ground, pulled up) |
| Buttons | A 6, B 4 (to ground, pulled up) |
| Not used | ES7210 mic ADC 0x41 (I2S DIN 3), PCF8563 RTC 0x51, BMI270 0x68, SHT30 0x44, ST25R3916 NFC 0x50, IR TX 7 / RX 5, the W25Q64 on 9/10/11 |

The bring-up order matters: the AXP173's rails, then the expander and the
panel's reset, then the SPI bus (a first `tft.init()`), and only then the
panel's chip select and a second `tft.init()`. The panel is alone on its SPI
bus, so its chip select is simply held low from then on.
`src/meowkit_board.cpp` does it.

## What works

On one retail unit (MAC ending a0:58), 2026-11-29:

| | |
|---|---|
| Screen | **works**: right way up in landscape, colours right, about 40 fps. By the DMA frame push on SPI3, at 80 MHz |
| Touch | **works**: taps land under the finger with no calibration (the FT6336 reports panel pixels). The five-target calibration measured a worst tap of 6 px |
| Joystick, A, B | **work** (A and B also seen on the console) |
| Power button | **works**: short press is POCKET MODE, screen off and on |
| WiFi and Bluetooth detection | **work**: scanning from boot, detections made |
| Battery | **works**: percent and voltage from the AXP173 (94%, 4.14 V on USB) |
| Speaker | **works** (the ES8311 answers as id 8311; heard on the unit) |
| Status light | **works** (the WS2812 on the front) |
| SD card | **works** (2026-12-06): a 32 GB card mounted, and new detections were written to its log file and read back |

How it was checked: an I2C scan at boot (0x18 codec, 0x19 expander, 0x34
AXP173, 0x38 touch, 0x41 ES7210, 0x51 RTC, 0x68 BMI270 answer; the SHT30
0x44 and the NFC chip 0x50 did not), the expander and power chip read back
with `MEOW` on the console, the key lines with `TBALL`, and the rest by eye
and finger on the unit.

### Known limits and what was learned

- **The panel's chip select is held low for good** (it is an expander pin),
  so the panel never gets a CS edge to resync on. It is selected only once
  the SPI bus is up, and initialised again after that; selected earlier, it
  stays lit but black.
- **SPI mode 3 (TFT_eSPI's default) at 80 MHz.** A clean build with mode 0 at
  40 MHz gave a lit but black panel (2026-11-29). An earlier note here
  credited mode 0 with the fix: wrong. That image had been built
  incrementally, and PlatformIO does not recompile TFT_eSPI when the
  force-included `meowkit_user_setup.h` changes, so its library still ran
  mode 3 at 80 MHz. **After any edit to that header, delete
  `.pio/build/meowkit` before building.**
- **The DMA push needs SPI3.** The Freenove's and T-Deck's DMA route
  (`frame_push`) works here, at 2 ms a frame instead of `pushSprite()`'s
  24 ms (about 40 fps instead of 30), but only on the S3's SPI3
  (`USE_HSPI_PORT`). On the default SPI2, TFT_eSPI turns a `TFT_MISO` of -1
  into `TFT_MOSI` (`Processors/TFT_eSPI_ESP32_S3.h`), so `initDMA()` gives
  the IDF driver pin 40 as MISO as well, and the driver rewires GPIO40's
  output from FSPID to FSPIQ. From then on the panel hears nothing, the
  library's own push included: lit and black (found 2026-11-29 by reading
  `GPIO_FUNC40_OUT_SEL` before and after, 0x67 then 0x66).
- **Uploading.** The USB-C goes through a small hub with a CH340K on it as
  well; the CH340K is not the way in, the S3's own USB is. From SquachWatch,
  esptool's USB reset reaches the bootloader by itself. Its RTS "hard reset"
  afterwards does not always start the app: if the board stays dark after an
  upload, `python -m esptool --chip esp32s3 --port COMxx --before no-reset
  --after watchdog-reset read-mac` starts it.
- **Serial monitors must open the port with DTR and RTS off**, or the
  console goes quiet.
- The rest of the board (microphones, RTC, IMU, IR, NFC, the W25Q64) is not
  used by SquachWatch.
