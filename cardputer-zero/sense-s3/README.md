# sense-s3 — CSI human sensing on the M5Stack AtomS3 Lite

The sensing radio for the Cardputer Zero's HUMAN SENSING screen (see
`../docs/HUMAN_SENSING.md`). A standalone port of the Tab5's own sensing
radio (`../../tools/tab5-c6/sense/sense_c6.cpp`, the ESP32-C6 behind
ESP-Hosted): the ESP-Hosted link becomes a console, and the station (join +
50 Hz gateway ping) runs on the S3 itself. The engine
(`csi_motion_model.*`, `csi_vitals.*`) is a **byte-identical** copy of
`../../tools/tab5-c6/sense/`.

## Hardware

- M5Stack AtomS3 Lite (ESP32-S3FN8, 8 MB flash, no PSRAM), USB-C.
- Grove port (HY2.0-4P): **GPIO1 = S3 TX → the CM0's Grove RX (white),
  GPIO2 = S3 RX ← the CM0's Grove TX (yellow)**, plus GND and the red wire
  (the CM0's Grove supplies 3 V3; the S3's 5 V→3 V3 rail runs from it).
- Console: **both** transports at once — the USB-Serial-JTAG (USB-C;
  flashing and the bench terminal) and the Grove UART (115200 8N1).
  Commands can come in on either.

## Build and flash

```sh
pio run -e atoms3              # build
pio run -e atoms3 -t upload    # flash (USB-C; the S3's USB-Serial-JTAG)
```

First build downloads the ESP-IDF framework and toolchains. Console:
`/dev/ttyACM0` (USB CDC; any baud, 115200 nominal), e.g.
`minicom -D /dev/ttyACM0 -b 115200` or `screen /dev/ttyACM0 115200`.

CSI must be built in: `CONFIG_ESP_WIFI_CSI_ENABLED=y` (in
`sdkconfig.defaults` and `sdkconfig.atoms3`). Without it the firmware
accepts `esp_wifi_set_csi_config()` but `esp_wifi_set_csi(true)` fails with
`ESP_FAIL` and no samples ever arrive — the S3's radio works fine, sensing
just has no CSI. It needs the static mgmt + static RX buffers already set.

## Protocol

Lines and commands are `../../tools/tab5-c6/sense/sense_proto.h`, byte
for byte: `$S` fused status at 10 Hz, `$T` per modelled transmitter, `$I`
info, `$V` vitals, `# ...` notes; commands `join <ssid> <pass>` (saved, used
on every boot), `forget`, `park <chan>|auto`, `off`, `cal`, `win <ms>`,
`caltime <ms>`, `hold <ms>`, `vitals on|off`, `info`, `rates`, `scan`,
`raw 0|1|2`, `help`. Differences from the C6 radio:

- `join`/`forget` are real (the C6's station was the tablet's); a saved
  network is re-joined on every boot and sensing starts in station mode.
- `park` while joined drops the connection first (parked is not joined).
- No `vitals frames` mode: the S3 has the RAM for the full window.
- 2.4 GHz only (as the C6): `park` takes 1-14.

S3 specifics the driver and model already handle: CSI samples are two bytes
per tone (imaginary, real) — the model's `SIGNED_8_IMAG_REAL`; on the S3 the
first four bytes of a sample are invalid (`first_word_invalid`), which the
model takes per sample.

## Bench procedure (the gate for CM0 wiring)

1. Flash, open the console. Expect: `# sense-s3 up ...`, a `$I` line, then
   `# joining ...` if a network is saved.
2. `join <ssid> <pass>` → `# connected ...`, `# pinging the router every 20
   ms`, `# station: the router ...` → `$S` lines with `cal` climbing to 100
   (hold the room still for the calibration time, default 30 s).
3. `raw 1` → `# csi ... len <104|112|228> fwi <0|1>`: confirms the sample
   format and the S3's first-word quirk.
4. Walk/wave through the router's path: `score` climbs, `state` reaches
   4 (MOTION), `pres` 1. Step away: it settles to 2 (STILL).
5. `rates` / the `# s3 heap ...` health line: task < ~60 %, no growing
   `dropped`, ping ok climbing.

Then the CM0 side (Phase 2 in `../docs/HUMAN_SENSING.md`): wire the Grove
(GPS displaced — decision pending), and `src/cm0/sense_serial.cpp` reads
these lines from `/dev/ttyACM*`/the Grove UART.
