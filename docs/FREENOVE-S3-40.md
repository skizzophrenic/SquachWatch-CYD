# Freenove ESP32-S3 4.0 inch (FNK0104S)

Community board maintained by XxYouDeaDPunKxX. Build: `freenove-s3-40`.
The FNK0104S has 16 MB flash, 8 MB OPI PSRAM, a 320x480 ST7796 SPI panel
and FT6336 capacitive touch. Its landscape canvas is 480x320.
The 3.5 inch FNK0104N uses an ST77922 QSPI panel and a different pin layout.
`freenove-s3-40mhz` selects the 2.8 inch board at 40 MHz.

## Hardware

The display definitions are in `include/freenove_s3_40_user_setup.h`, based
on Freenove's `FNK0104S_4.0_320x480_ST7796.h` in its TFT_eSPI setup archive.
The other interfaces use the existing Freenove S3 drivers.

| Interface | Pins / configuration |
| --- | --- |
| Display | MOSI 11, SCLK 12, CS 10, DC 46, reset not wired, no MISO |
| Backlight | 45, active high |
| Display format | RGB, inversion on, 80 MHz SPI (40 MHz override available) |
| FT6336 touch | SDA 16, SCL 15, reset 18; address 0x38 |
| ES8311 codec | Same I2C bus, address 0x18 |
| Speaker | MCLK 4, BCLK 5, WS 7, DOUT 8, amplifier enable 1 active low |
| SDMMC | CLK 38, CMD 40, D0 39, D1 41, D2 48, D3 47 |
| Status LED | WS2812 on 42 |
| Battery | ADC 9, divider ratio 2 |

## Build and installation

```sh
pio run -e freenove-s3-40
python tools/boards.py check
```

After changing the display setup, remove that environment's cached
TFT_eSPI objects before rebuilding, as described in [BUILD.md](BUILD.md).
The environment uses `partitions_ota_16mb.csv` with a 4 MB application slot.
For USB installation from a local build:

```sh
pio run -e freenove-s3-40 -t upload
```

The first release is available through the web flasher's `?lab=1` list.

## Display, touch, SD and audio

Keep the frame and second push buffer in PSRAM. The existing DMA push sends
the image from its bounce buffers.

Use SETTINGS / SYSTEM / CHECK COLORS to check red, green and blue before
changing inversion or byte order. A saved display override takes precedence
over the compiled setup. Capacitive touch uses the existing five-target
calibration.

A FAT32 card can hold `packs/ALLEYCAT.PAK`, `packs/OUTFITS.PAK` and the
project's Theater pack under `theater/`. The large Alley Cat rendering path
is enabled for this panel. Theater HD JPEG reels use the second core and
PSRAM; audio uses the existing ES8311 driver and upstream defaults.

## Tested features and limits

Display, menu touch, rotation, speaker, SD playback, WiFi, Bluetooth, rear LED
and settings retained across USB power cycles have been tested on one board.
Battery operation, BOOT/deep-sleep wake, SD removal/error recovery, SD settings
restore and OTA installation remain unverified. Touch accuracy near the
edges has not been measured. A permanently stalled SD driver can block the
decoder drain when closing or switching a reel.

Host regressions cover FT6336 contact reports, JPEG buffer lifetime and
concurrent game seek hints and decode statistics:

```sh
make -C test run-cap_touch_test run-theater_sync_test run-theater_lifetime_test
```
