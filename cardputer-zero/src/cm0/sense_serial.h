// SquatchWatch-CM0 -- the HUMAN SENSING radio's serial feed.
//
// The radio is the ESP32-S3 coprocessor (sense-s3/, Phase 1): upstream's CSI
// motion engine run headless, streaming the firmware's
// tools/tab5-c6/sense/sense_proto.h line protocol over its USB CDC port.
// Ten $S reports a second, a $T per modelled transmitter once a second,
// $V vitals frames while vitals is enabled, $I on boot/info/once a minute,
// '#' notes for a human. Bare '\n' line endings.
//
// The feed is tick-driven on the UI thread (no thread of its own), exactly
// like wifiMonPump()/blePump(): senseFeedTick(now) drains the port into a
// line accumulator, updates the latest values and the loss state. The live
// port is opened by senseFeedPreopen() from startLive(), before userFsIds(),
// like the GPS's root:dialout node (the ACM node is root:plugdev).
// --shot and --selftest never open a port; senseFeedTestInject() feeds the
// same accumulator from a capture or a synthetic line.
//
// The USB CDC stream drops bytes (a mid-capture replug leaves records
// concatenated without their newline and lines cut mid-field), so the
// splitter resyncs on '$' instead of trusting line boundaries: a record
// that fails to parse is retried from its next '$' (and from the tail of a
// '#' note, where a data record may be glued on).
//
// Device policy: SQUACH_SENSE_DEV (any path) else /dev/ttyACM0 ..
// /dev/ttyACM7 in order. USB CDC only -- /dev/ttyS0 and /dev/serial0 are
// the Cap LoRa-1262 HAT's GPS UART (GPIO14/15, gps_serial) and are never
// probed. The HAT's Grove connector is I2C (i2c-1), not a UART, so the S3
// rides USB (docs/HUMAN_SENSING.md, decision 1).
#pragma once
#include <cstddef>
#include <cstdint>

// The protocol itself (SenseReport, SenseTarget, SENSE_STATE_*,
// SENSE_MODE_*, senseParseLine/senseParseTarget): the firmware's header,
// the single source of truth for the line format.
#include "sense_proto.h"

namespace cm0 {

// Live mode only (called from startLive(), before userFsIds()): open the
// device if present. False = no device now; senseFeedTick() keeps probing
// on SENSE_REPROBE_MS so a later plug-in is picked up.
bool senseFeedPreopen();
void senseFeedClose();             // stopLive(): close the port
void senseFeedTick(uint32_t now);  // one harness step, virtual or real ms
void senseFeedTestInject(const uint8_t* data, size_t n);  // bytes as read()
                                                           // would return them

const char*    senseFeedPath();            // the port in use, or ""
bool     senseFeedPresent();               // a port is open right now
bool     senseFeedFresh(uint32_t now);     // any line under SENSE_FRESH_MS old
uint32_t senseFeedAgeMs(uint32_t now);     // ms since the last line
                                             // (UINT32_MAX: never heard)
const SenseReport& senseFeedReport();      // latest $S; zeroed before the first
bool     senseFeedTarget(uint8_t idx, SenseTarget& out);  // latest $T 0..3
void     senseFeedSend(const char* cmd);   // command line ("cal\n"); no-op
                                             // with no port

// How the page reads the feed: NoDevice until the first line (the page
// shows the FEATURE COMING SOON fallback), Live under SENSE_FRESH_MS,
// Stale under SENSE_STALE_MS (last data, dimmed), Lost past that.
enum class SenseScreenState { NoDevice, Live, Stale, Lost };
SenseScreenState senseScreenState(uint32_t now);

// The page's key state, drawn and keyed by main_linux.cpp. The firmware's
// state is AppState::SENSING (41): inert in this build (SENSE_CYD_APP off),
// and a screen with no back-point, so BACK on it goes home -- the LORA
// page's behaviour.
void sensePageEnter();
void sensePageLeave();
bool sensePageUp();
// The page's BACK: SETTINGS when the page was opened from its HUMAN SENSING
// row, home otherwise.
void sensePageBack();

}   // namespace cm0

// Page state thresholds (ms) and the probe cadence for a lost/absent port.
inline constexpr uint32_t SENSE_FRESH_MS   = 2000;
inline constexpr uint32_t SENSE_STALE_MS   = 5000;
inline constexpr uint32_t SENSE_REPROBE_MS = 2000;
// Line accumulator: a $S line is <= 160 bytes (SENSE_LINE_MAX); 1 KB covers
// a run of concatenated records between newlines.
inline constexpr std::size_t SENSE_BUF_MAX = 1024;
