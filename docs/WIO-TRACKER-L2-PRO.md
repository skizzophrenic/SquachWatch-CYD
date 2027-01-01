# Seeed Studio Wio Tracker L2 Pro

The L2 Pro runs the SquachWatch handheld interface on its 320 × 240 touchscreen. This PlatformIO target supports the 3.2-inch IPS LCD model.

## Install over USB

Connect the L2 Pro with a USB data cable. Save a copy of any firmware and settings you want to restore before the first install. From the root of this repository, run

```sh
pio run -e wio-tracker-l2-pro
pio run -e wio-tracker-l2-pro -t upload
```

If more than one board is plugged in, add `--upload-port PORT` to the second command. The serial monitor runs at 115200 baud. The release workflow uses the same environment name for the USB installer and signed updates.

## LoRa and touch controls

Tap **SETTINGS** in the top-right corner of the LoRa page, then **RADIO**. Set **REGION** to match your other radio and restart. **AUTO** uses the SquachWatch time zone. Set **LISTEN TO** and **PRESET** to match the other node. For example, US Meshtastic LongFast uses **906.875 MHz** on the default channel. A radio sold as “915 MHz” can use several frequencies and presets in that band. The serial command `LORA` shows the active profile, frequency and packet counters.

Tap **SEND** on the LoRa page or in a chat to open the keyboard. **OK** sends the text and **Back** cancels the edit. The button between **BACK** and **SEND** shows the channel you send on; tap it for the next one. To reply privately, open the sender from the Meshtastic chat, or select a known peer from the radar. The LoRa settings use the same keyboard for the node name and channel details. Channel keys open masked. Sending is off until you set **SENDING > POWER**. The L2 Pro offers up to 14 dBm on EU868 and 22 dBm on US915. [LoRa channels, presets and direct messages](LORA.md#on-the-lilygo-t-deck-plus)

Press **WAKE** or **BOOT** to toggle pocket mode. To wake from **Power Off**, press **BOOT**. The speaker starts at 85% and the volume setting keeps your chosen level. The battery readout uses cell voltage and a percentage estimate. Insert a FAT-formatted microSD card for detection logs and WiGLE CSV files. With `field_guide.sqb` on it, **MODE > FIELD GUIDE** opens the [field guide](FAQ.md#whats-the-field-guide). GPS-tagged records require a current position fix. `GPS STATUS` reports receiver activity, satellites and fix state.

## Hardware

| Peripheral | L2 Pro connection |
| --- | --- |
| NV3031B LCD | SPI3 QSPI, GPIO42 clock, GPIO41/40/39/38 data, GPIO46 chip select |
| GT911 touch | GPIO47 SDA, GPIO48 SCL, I²C address 0x5D |
| SX1262 LoRa | SPI2, GPIO4 clock, 5 MISO, 6 MOSI, 21 select, 7 reset, 8 busy, 9 DIO1. DIO3 supplies the 3.0 V TCXO |
| microSD | 1-bit SDMMC, GPIO2 clock, 3 command, 1 data |
| GNSS | Receiver output to GPIO18 at 9600 baud |
| ES8311 speaker | GPIO10 MCLK, 11 BCLK, 12 WS, 16 data. TCA9535 port 1 bit 4 enables the amplifier |
| Power and backlight | TCA9535 at 0x21, LP5814 at 0x2C, ADS1115 at 0x48 |

Hardware references include the [Seeed L2 series guide](https://wiki.seeedstudio.com/meshtastic_wio_tracker_l2_intro/), the [Meshtastic L2 board variant](https://github.com/meshtastic/firmware/tree/develop/variants/esp32s3/seeed_wio_tracker_L2) and the [L2 panel configuration](https://github.com/meshtastic/device-ui/blob/master/include/graphics/LGFX/LGFX_WIO_TRACKER_L2.h).
