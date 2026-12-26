# Waveshare ESP32-S3-Touch-LCD-3.5 / -C

> **Two different Waveshare boards, two builds.**
> - **ESP32-S3-Touch-LCD-3.5 / 3.5-C** (ST7796 display on SPI, FT6336 touch): `waveshare-s3-35`.
> - **ESP32-S3-Touch-LCD-3.5B / 3.5B-C** (AXS15231B display + touch on QSPI): `waveshare-s3-35b`.
>
> The silkscreen on the back says which you have: `ESP32-S3-Touch-LCD-3.5` or `ESP32-S3-Touch-LCD-3.5B`.
> Flashing the wrong build gives a screen of random coloured pixels. Both boards come in PCB
> revisions that Waveshare says run the same programs.
>
> **The 3.5B build is new.** It was written from Waveshare's examples, and a 3.5B owner
> (issue #177) has reported that it works. The 3.5B-C has not been tried, though it should
> be the same board with a different finish. Anything beyond the display and touch (SD card,
> speaker, RTC) is untested on a 3.5B.
> Differences from the 3.5: display on QSPI (CS 12, CLK 5, D0-D3 1-4) at 40 MHz (whole frames only: the panel ignores windows), touch at I2C
> 0x3B, the codec's master clock on GPIO44 (GPIO12 is the display's chip select), and no GPS
> build (header RXD is GPIO44).

Build: `pio run -e waveshare-s3-35 -t upload` (or `waveshare-s3-35-gps`; 3.5B: `waveshare-s3-35b`).
First flash over USB-C; hold BOOT while plugging in if the port does not appear.

The screen runs at 80 MHz. If you see torn rows or speckle, build
`waveshare-s3-35-40mhz` instead (Waveshare's own firmware runs the panel at 40).

| Function | Wiring |
|---|---|
| Display | ST7796 320x480, SPI MOSI 1 / SCLK 5 / DC 3, no CS, backlight GPIO6, reset = TCA9554 EXIO1 |
| I2C (shared) | SDA 8 / SCL 7: AXP2101 0x34, TCA9554 0x20, FT6336 touch 0x38, ES8311 0x18, PCF85063 0x51, QMI8658 0x6B |
| SD card | SDMMC 1-bit: CLK 11 / CMD 10 / D0 9 |
| Audio | ES8311 I2S: MCLK 12, BCLK 13, LRCK 15, DOUT 16; amp enable = EXIO7 (held high) |
| Buttons | BOOT = GPIO0 (hold 3 s = POWER OFF), PWR = EXIO6 |
| GPS (`-gps` build) | module TX to the header's RXD (GPIO44), 5V, GND |

## Status
Checked on a real ESP32-S3-Touch-LCD-3.5-C: the display (at 80 MHz), touch and its
calibration, running on the battery from 100% down to 0%, the SD card (SquachWatch Theater,
with the HD movie pack) and the speaker.

Written from the schematic and Waveshare's examples, **not tested on hardware yet**: the RTC
with a backup battery fitted, and the GPS build.

The `waveshare-s3-35` and `waveshare-s3-35b` envs list the JPEG decoder (JPEGDEC) that
SquachWatch Theater HD needs, as the Freenove S3 envs do, so the HD pack plays; the 40 MHz and
GPS variants inherit it. HD playback has been run on the 3.5-C only.

On a 3.5 (Rev 2.0, not a -C), a second owner (issue #177) ran earlier builds of the standard
build and of `waveshare-s3-35-40mhz` (the same code with the screen clock at 40 MHz instead
of 80) and reported both working.

On a real 3.5B (not the 3.5B-C): reported working by its owner after the whole-frame fix, since
the AXS15231B display ignores windows and needs complete frames. The same owner's report is
the only 3.5B testing so far.

Implemented: detection (WiFi + BLE), touch, backlight, SD logging and wardriving, speaker,
battery % and charging read from the AXP2101, RTC (PCF85063, kept in UTC), BOOT power-off.

## Not on this board / not wired
LoRa (no radio), status light (no addressable LED), IMU shake (the shake code is BMI270-only;
the QMI8658 is not driven), camera.

## Notes
- Touch runs the five-target calibration on first boot. The compiled-in default is the
  panel's native 320x480 (identity), and SKIP is offered.
- Wrong colours: tap ORDER / INVERT in Settings (the color check screen).
- The clock has no battery by default: join WiFi (Settings > System > WIFI NETWORKS) to get
  the time over NTP. The RTC keeps it only if a battery is fitted to the RTC header.
- EXIO7 as speaker-amp enable is inferred from the schematic and Waveshare's firmware.
- The AXP2101 watchdog Waveshare's firmware arms is switched off here.
