# MeowKit-S3 — LAB

The retail MeowKit (MeowKit-S3, the Kickstarter unit): an ESP32-S3 handheld
with a 320×240 IPS screen, capacitive touch, a joystick, two buttons, a
speaker, an SD slot and a battery. It builds as `meowkit`.

**Status: bring-up.** Not on the web flasher. See [What works](#what-works).

## Build and install

```bash
pio run -e meowkit -t upload --upload-port COMxx
```

The board has one USB-C, the S3's own USB. If it is running the maker's
firmware, put it in download mode first (the maker's steps): power it off,
unplug it, hold the BOOT button through the hole on the back (a jumper wire
fits), hold the power button for 1–2 s, let go of power and then BOOT, and
plug the USB-C in. The screen stays dark. Once SquachWatch is on it, uploads
reset it into download mode by themselves.

**Back the maker's firmware up first** if you may want it back. The whole
16 MB, in download mode:

```bash
python -m esptool --chip esp32s3 --port COMxx --baud 115200 read-flash 0 0x1000000 meowkit_factory.bin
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
| USB | native only, GPIO19/20 (the console) |
| ST7789 IPS 240×320, held landscape | SPI MOSI 40, SCLK 41, DC 39, no MISO. **CS and RESET are on the PCA9557** (IO1, IO0). Inversion on, RGB, rotation 3; 80 MHz by DMA |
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

The bring-up order matters: the AXP173's rails, then the expander, then the
panel's reset and chip select, and only then the panel. The panel is alone on
its SPI bus, so its chip select is simply held low from then on.
`src/meowkit_board.cpp` does it.

## What works

To be filled in from the bench.
