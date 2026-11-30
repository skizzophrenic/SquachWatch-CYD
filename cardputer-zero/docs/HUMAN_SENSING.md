# HUMAN SENSING on the Cardputer Zero

**Status:** Phases 0–3 built. The AtomS3 Lite radio is done and live on
the bench; `squachd` parses its stream and draws the HUMAN SENSING page. The
CM0 connection is USB through a hub (the HAT's Grove is I²C — decision 1
below); live-verification on the device is the open item.

## How the design evolved

The original plan in this file was to compile upstream's `sense_cyd.cpp`
unmodified on an ESP32-S3. The radio that shipped instead is a **standalone
port of the firmware's Tab5 C6 sensing engine**
(`firmware/tools/tab5-c6/sense/sense_c6.cpp`, the ESP32-C6 behind
ESP-Hosted): the ESP-Hosted link becomes a plain console, and the station
(join + 50 Hz gateway ping) runs on the S3 itself. The engine
(`csi_motion_model.*`, `csi_vitals.*`) compiles unmodified from the
firmware submodule. It lives in `sense-s3/` (its own build, untracked WIP)
and is **not** part of the firmware submodule.

The two sides agree on exactly one thing: the line protocol
(`firmware/tools/tab5-c6/sense/sense_proto.h`). The CM0 build includes that
firmware header directly — the single source of truth for the line format,
no vendored copy, no sync check.

## Phase 0/1 — the radio (done, live)

An M5Stack **AtomS3 Lite** (ESP32-S3, USB-C) builds under `sense-s3/`
(`pio run -e atoms3`) and streams the `sense_proto.h` line protocol at
10 Hz over USB CDC with bare `\n` endings: ten `$S` motion reports a
second, one `$T` per modelled transmitter a second, `$I` on boot/info/once
a minute, `$V` vitals while vitals is on, and `#` notes for a human. CSI is
built in (`CONFIG_ESP_WIFI_CSI_ENABLED=y` — without it the S3's radio works
fine but no samples ever arrive); 2.4 GHz only.

On this bench it is **live** on `/dev/ttyACM0`; a six-second capture of it
is the test corpus and the `--replay` fixture.

The transport is imperfect, and that is the parser's real spec: the USB CDC
stream drops bytes, so records arrive **concatenated without their newline**
(a mid-capture replug leaves `$S,1898495,33,4,72,$S,1898597,…,1`) and lines
get **truncated mid-field** (`$S,166466` + the next record glued on). The
S3's console runs on both transports at once (USB CDC and the Grove UART);
which one it lands on at the CM0 is the decision below.

## Phase 2 — the CM0 side (built)

- **The feed** (`src/cm0/sense_serial.{h,cpp}`): tick-driven on the UI
  thread, no thread of its own (a 10 Hz stream is about 2 KB/s; a 4 KB
  `read()` per 33 ms tick is plenty). The port is opened by
  `senseFeedPreopen()` from `startLive()` **before `userFsIds()`** — the
  ACM node is root:plugdev, like the GPS's root:dialout node.
  `senseFeedTick(now)` drains it into a 1 KB line accumulator and updates
  the latest values and the loss state; `--shot`/`--selftest` never open a
  port — `senseFeedTestInject()` feeds the same accumulator from a capture
  or a synthetic line. The splitter **resyncs on `$`** instead of trusting
  line boundaries: a record that fails to parse is retried from its next
  `$`, a data record glued onto the tail of a `#` note is handed over, and
  pure garbage is counted and dropped. Device policy: probe
  `/dev/ttyACM0`..`/dev/ttyACM7` in order — USB CDC only; `/dev/ttyS0`
  (`/dev/serial0`) is the Cap LoRa-1262 HAT's GPS UART and is never
  probed. (A sniff-based ttyS0 fallback was tried and removed 2026-11-28:
  run on every 2 s reprobe with no S3 present, it read the GPS's NMEA off
  the port and blocked the UI thread up to 500 ms each time.)
  `SQUACH_SENSE_DEV` overrides the path (honored only for development
  copies without capabilities, like `SQUACH_GPS_DEV`). Loss and return
  follow the Wi-Fi adapter's pattern — one log line per transition
  (`[sense] port /dev/ttyACM0`, `[sense] no device (probed
  /dev/ttyACM0..7; SQUACH_SENSE_DEV overrides)`,
  `[sense] device lost: no line for 5 s`, `[sense] device back after N s`)
  — and a lost port is reprobed every 2 s, so a later plug-in is picked up.
- **The page** (`main_linux.cpp`, the LORA page's pattern: `s_sensePage` +
  enter/leave + `frameFor()` compositing + `cardKeyEvent` intercepts):
  **SETTINGS > HUMAN SENSING** (upstream's row, among the detector rows),
  hotkey **H** on the home screen (next to **R** for LORA) or console
  **G** opens it. The firmware's `AppState::SENSING` (41) is inert in this
  build (`SENSE_CYD_APP` off) and has no back point, so **BACK goes home**
  — exactly the LORA page's behaviour — except when the page was opened
  from the SETTINGS row, where BACK returns to SETTINGS as upstream's does.
  The row is compiled in through a patched copy of `ui_settings.h`
  (`GEN_INC` in the Makefile) and `ui_settings.cpp`; its action is the
  `SENSE_ROW_CM0` patch of main.cpp → `cm0SenseFromSettings()`.
  The page's design is deliberately the CM0's own (user, 2026-11-30: it
  suits 320×170 better than upstream's look); don't restyle it to match. The page is a compressed port of
  upstream's `drawSensingScreen` to 320×170: a state banner (CAL / LOW DATA
  / CLEAR / POSSIBLE / MOTION) with the score (and `cal NN%` while
  calibrating), the SPECTRUM window (last 10 s of `live`), the MOTION
  window (last 30 s of `score`) with the threshold line and the four `$T`
  transmitter mini-bars (dimmed when the slot is stale), NOW/FLOOR/PEAK/
  MARGIN tiles over the last 80 s, and a **PRESS: RECAL** hint — LEVEL or
  ENTER sends the radio its `cal` command.
- **Fallbacks:** never heard a line (NoDevice) → the FEATURE COMING SOON
  fallback plus a plug-in hint; no line for 5 s (Lost) → DEVICE LOST and a
  waiting note. Data under 2 s old is Live, 2–5 s is Stale (the last data,
  dimmed).
- **Deliberately not ported:** upstream's vitals page (the `$V` chest-signal
  decode, touch gestures) — `$V` lines are accepted but unused — and the
  network/join UI (SSID, station mode), which stays on the bench console.
  The CM0 page is display + RECAL only.

## Phase 3 — tests (built)

- `src/cm0/sense_serial_test.cpp` (`build/sense_serial_test`, part of
  `make test`): a device-free unit test of the splitter and the
  NoDevice → Live → Stale → Lost state machine, on a virtual clock, from a
  corpus taken from the live capture — a 17-field and a 16-field `$S`
  (pres derived from state), a `$T` whose 6-hex-digit tag truncates to the
  low 16 bits, a truncated `$S`, records concatenated without a newline
  (glued to a `$S` and to a `$T`), `$V`/`$I`/`#`/blank lines, and pure
  garbage. `--replay <file>` feeds a captured stream through the same
  intake the live feed uses (fixed virtual cadence), asserts at least one
  report parsed and the buffer drained, and prints
  `reports=N targets=N ignored=N bad=N resync=N`. The QA gate replays a
  fresh live capture through it.
- The `--selftest` sense section: the same state machine and the page's
  key cycle (enter → firmware state 41 → BACK → home) through the real
  `step()`/`loop()` in virtual time, no device.

## User decisions (open)

1. **Grove vs USB on the CM0 — decided: USB via a hub (user, 2026-11-28).**
   The Cap LoRa-1262's (SKU U214) HY2.0-4P "Grove" connector is **I²C, not
   UART** (GND / 5 V / SDA / SCL), and on the CM0 it is wired to **i2c-1
   (GPIO2/3)** — verified on the device: the HAT's PI4IOE expander answers
   at 0x43 there, beside the keyboard, codec, RTC, m5ioe1, gauge and IMU.
   The S3's UART stream has no path through it. Re-firmwaring the S3 as an
   I²C slave was rejected: it would share the system bus (keyboard,
   display expander) and the CM0's I²C has the BCM clock-stretching bug.
   The HAT's GPS is on GPIO14/15 = `/dev/ttyS0`, which the sense probe
   never touches. → The S3's USB-C goes into a small hub on the CM0's
   USB-A (shared with the Wi-Fi adapter) and appears as `/dev/ttyACM*`.
   See `HARDWARE.md` for the full HAT wiring.
2. **Confirm the transport on the device:** the S3 streams over USB CDC
   (`/dev/ttyACM0` on the bench host); on the CM0 it should appear as
   `/dev/ttyACM*` behind the hub, with `[sense] port …` in `squachd.log`
   and the GPS fix unaffected. Open until tested with the hub.
3. **Screen scope:** the page shows $S state/score/spectrum/tiles + $T bars
   with RECAL; the upstream **vitals page ($V decode, touch gestures) is
   not ported** — $V lines are accepted but unused. The network/join UI
   (SSID, station mode) stays on the bench console; the CM0 page is
   display + RECAL only. Both are deliberate cuts — flag now if either is
   wanted this phase.
