// DSQWatch — main firmware
// Wires the state machine (DESIGN.md §9) across the UI modules
// and the DetectionEngine.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

#include <Arduino.h>
#include "serial_drain.h"
#include "serial_flush.h"
#include <SPI.h>
#if defined(ESP32)
#include <SD.h>
#endif
#include <Wire.h>
#include <TFT_eSPI.h>
#if defined(CYD32C) || defined(CYD35C)
#include "gt911_touch.h"
#endif
// The 3.5" comes resistive (ESP32-3248S035R: touch on the display's own bus)
// and capacitive (ESP32-3248S035C: a GT911, the 3.2" capacitive's chip on the
// same pins). CYD35 is both, for the panel and its two-band drawing; CYD35R
// is the resistive one's touch, and CYD35C's touch is the 3.2" capacitive's.
#if defined(CYD35) && !defined(CYD35C)
#define CYD35R 1
#endif
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>
#include <esp_heap_caps.h>   // heap_caps_get_largest_free_block() -- diagnostics screen
#include <esp_system.h>      // esp_reset_reason() -- diagnostics screen
#if defined(ESP32)
#include <driver/rtc_io.h>   // the pull-up that keeps BOOT high through that sleep
#include <esp_wifi.h>        // and WiFi stopped before it
#endif
// The core dump's own summary -- which task, and where. The emulator has
// neither header, and nothing to summarise.
#if __has_include(<esp_core_dump.h>)
#include <esp_core_dump.h>
#include <esp_ota_ops.h>
#define HAVE_COREDUMP_SUMMARY (CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF)
#else
#define HAVE_COREDUMP_SUMMARY 0
#endif
#include <esp_heap_caps.h>
#include "ui_diagnostics.h"   // CrashReport, used by the breadcrumb below
#include "blackbox.h"
#include "regulars.h"
#include "places.h"
#include "theme.h"            // the crash card on the splash
#include "clock.h"
#include "scan_num.h"            // ...and the ten-minute IGNORE on it

// Written every second, read once on the next boot. RTC_NOINIT_ATTR is the
// point: it survives a software reset WITHOUT being zeroed on the way back
// up, which is exactly what a post-mortem needs and what a normal static
// cannot do. The magic is how we tell a real breadcrumb from whatever was in
// RTC RAM after a cold boot.
static const uint32_t CRUMB_MAGIC = 0x5175A0FEu;
RTC_NOINIT_ATTR static struct {
    uint32_t magic;
    uint32_t uptimeMs;
    uint32_t heapFree;
    uint32_t heapBlock;
    uint32_t lifetime;
    uint8_t  screen;
} g_crumb;
// Why this boot happened, for the black box's boot record.
static esp_reset_reason_t g_resetReason = ESP_RST_UNKNOWN;

// Snapshotted at boot, before the live breadcrumb starts overwriting it.
static CrashReport g_lastCrash = {};

static void crashReportInit() {
    const esp_reset_reason_t r = esp_reset_reason();
    g_resetReason = r;
    const bool panicked = (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT ||
                           r == ESP_RST_TASK_WDT || r == ESP_RST_WDT);
    // A magic that survived with garbage behind it -- 31 days up and 20 MB
    // free, on a photo -- is RTC RAM that half-survived a power dip.
    if (g_crumb.magic == CRUMB_MAGIC &&
        (g_crumb.uptimeMs > 30UL * 24 * 3600 * 1000 || g_crumb.heapFree > 400000)) g_crumb.magic = 0;
    if (panicked && g_crumb.magic == CRUMB_MAGIC) {
        g_lastCrash.valid     = true;
        g_lastCrash.uptimeMs  = g_crumb.uptimeMs;
        g_lastCrash.heapFree  = g_crumb.heapFree;
        g_lastCrash.heapBlock = g_crumb.heapBlock;
        g_lastCrash.lifetime  = g_crumb.lifetime;
        g_lastCrash.screen    = g_crumb.screen;
    }
#if HAVE_COREDUMP_SUMMARY
    // The resets that write a core dump are the panics and the two watchdogs
    // that panic -- not the RTC watchdog, after which the dump in flash is an
    // earlier crash's. The summary is what the esp-coredump tool leads with.
    if (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT) {
        // On the stack: it is read once, here, and ~200 bytes of BSS for
        // the life of the board would be paying for it forever.
        esp_core_dump_summary_t s;
        if (esp_core_dump_get_summary(&s) == ESP_OK) {
            g_lastCrash.haveDump = true;
            strncpy(g_lastCrash.task, s.exc_task, sizeof g_lastCrash.task - 1);
            g_lastCrash.task[sizeof g_lastCrash.task - 1] = '\0';
            g_lastCrash.pc    = s.exc_pc;
            g_lastCrash.cause = s.ex_info.exc_cause;
            g_lastCrash.vaddr = s.ex_info.exc_vaddr;
            // The backtrace usually starts at the faulting PC itself; the
            // frames above it are the ones worth the screen space.
            uint32_t i = (s.exc_bt_info.depth && s.exc_bt_info.bt[0] == s.exc_pc) ? 1 : 0;
            uint8_t  n = 0;
            for (; i < s.exc_bt_info.depth && i < 16 && n < 4; i++) g_lastCrash.bt[n++] = s.exc_bt_info.bt[i];
            g_lastCrash.btN = n;
            char running[APP_ELF_SHA256_SZ] = { 0 };
            esp_ota_get_app_elf_sha256(running, sizeof running);
            g_lastCrash.dumpOlder =
                strncmp((const char*)s.app_elf_sha256, running, sizeof running - 1) != 0;
        }
    }
#endif
    g_crumb.magic = CRUMB_MAGIC;
}

// Once a second is plenty: this is for telling a slow heap death from a
// sudden one, and a second's resolution answers that.
static void crashCrumbTick(uint32_t now, uint32_t lifetime, uint8_t screen) {
    static uint32_t last = 0;
    if (now - last < 1000) return;
    last = now;
    g_crumb.uptimeMs  = now;
    g_crumb.heapFree  = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    // Internal SRAM: the number read AFTER a panic, on the splash card, on
    // DIAGNOSTICS and in the black box, to say whether the board died of a
    // fragmented heap.
    //
    // It also has to match the line above it. heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) on this core
    // is heap_caps_get_free_size(MALLOC_CAP_INTERNAL), so heapFree was already
    // internal -- the pair was an internal free size printed beside an
    // external largest block, two different pools read as one reading.
    // (2026-12-21: INTERNAL alone also counts the 32-bit-only IRAM pool, 8.5 KB on
    // a CYD that no byte buffer can use; a block-by-block dump showed 2.4 KB of
    // real room where this said 11. So every reading asks for INTERNAL | 8BIT.)
    //
    // See the long note at the top of src/detection.cpp for why the mask is
    // MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT and not MALLOC_CAP_INTERNAL alone.
    g_crumb.heapBlock = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    g_crumb.lifetime  = lifetime;
    g_crumb.screen    = screen;
}

// The crash, on the splash. DIAGNOSTICS has shown the last crash since
// v1.7.x, and a user in a boot loop cannot reach DIAGNOSTICS: the board
// dies before the menu. So on a boot after a panic the splash holds for
// nine seconds with the same lines in a box at the bottom, and a photo of
// the splash is the bug report.
static bool crashCardWanted() { return g_lastCrash.valid || g_lastCrash.haveDump; }
static const char* resetReasonName();
#if !defined(CYD35)
static void drawCrashCard(TFT_eSPI& t) {
    const int w = t.width(), h = t.height();
    const int lines = 1 + (g_lastCrash.haveDump ? 2 : (g_lastCrash.valid ? 1 : 0));
    const int bh = 8 + lines * 11;
    const int y0 = h - bh - 4;
    t.fillRoundRect(4, y0, w - 8, bh, 4, Theme::BG);
    t.drawRoundRect(4, y0, w - 8, bh, 4, Theme::RED);
    t.setTextSize(1);
    t.setTextWrap(false);
    t.setTextColor(Theme::RED, Theme::BG);
    int y = y0 + 4;
    char line[64];
    if (g_lastCrash.valid)
        snprintf(line, sizeof line, "LAST CRASH: %lum%02lus up, %lu free, %lu block",
                 (unsigned long)(g_lastCrash.uptimeMs / 60000), (unsigned long)((g_lastCrash.uptimeMs / 1000) % 60),
                 (unsigned long)g_lastCrash.heapFree, (unsigned long)g_lastCrash.heapBlock);
    else
        snprintf(line, sizeof line, "LAST RESET: %s", resetReasonName());
    t.setCursor(10, y); t.print(line); y += 11;
    if (g_lastCrash.haveDump) {
        snprintf(line, sizeof line, "IN: %s @ %08lX%s", g_lastCrash.task, (unsigned long)g_lastCrash.pc,
                 g_lastCrash.dumpOlder ? " (old fw)" : "");
        t.setCursor(10, y); t.print(line); y += 11;
        size_t o = snprintf(line, sizeof line, "BT:");
        for (uint8_t i = 0; i < g_lastCrash.btN && i < 4; i++)
            o += snprintf(line + o, sizeof line - o, " %08lX", (unsigned long)g_lastCrash.bt[i]);
        t.setCursor(10, y); t.print(line); y += 11;
    } else if (g_lastCrash.valid) {
        snprintf(line, sizeof line, "ON: screen %u, %lu detections", (unsigned)g_lastCrash.screen,
                 (unsigned long)g_lastCrash.lifetime);
        t.setCursor(10, y); t.print(line); y += 11;
    }
}
#endif
#include "state.h"
#include "theme.h"
#include "detection.h"
#include "clock.h"
#include "ui_zone.h"
#include "ui_myalerts.h"
#include "my_alerts.h"
#include "flood_bench.h"
#include "ui_boot.h"
#include "ui_clear.h"
#include "ui_alert.h"
#include "ui_log.h"
#include "ui_rawscan.h"
#include "ui_settings.h"
#include "ui_ask.h"
#include "ui_diagnostics.h"
#include "ui_hunt.h"
#include "ui_colorcheck.h"
#include "detection_info.h"
#include "info_card.h"
#include "trail.h"
#include "ui_ignorelist.h"
#include "ui_watchlist.h"
#include "ui_notice.h"
#include "ui_busy.h"
#include "plain_words.h"
#include "frame_push.h"
#include "draw_band.h"
#include "frame_prof.h"
#include "fast_sprite.h"
#include "serial_hello.h"
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_partition.h>
#endif
#include "ignore_list.h"
#include "ui_detfilter.h"
#include "ui_beaconwarn.h"
#include "sd_save.h"
#include "touch_cal.h"
#include "serious.h"
#include "settings.h"
#include "signatures.h"
#include "fastmem.h"
#include "boot_count.h"
#include "version.h"
#include "ui_keyboard.h"
#include "status_light.h"
#include "ui_light.h"

// The boards this firmware is for:
//   - 2.8" CYD (ESP32-2432S028R): resistive XPT2046 touch on its own SPI
//     bus, backlight on GPIO21.
//       display: DC=2 MISO=12 MOSI=13 SCK=14 CS=15 BL=21  (via TFT_eSPI)
//       touch:   CS=33 IRQ=36 SCK=25  MOSI=32 MISO=39      (independent bus)
//   - 3.2" capacitive (ESP32-2432S032C, -DCYD32C): a GT911 over I2C,
//     SDA=33 SCL=32 reset=25, backlight on GPIO27.
//   - 3.5" resistive (ESP32-3248S035R, -DCYD35): an XPT2046 on the DISPLAY's
//     SPI bus, CS=33. Two peripherals driving one set of pins produced
//     constant garbage reads, so touch.begin() is never called there and raw
//     reads go through TFT_eSPI's own accessors.
//   - 3.5" capacitive (ESP32-3248S035C, -DCYD35 -DCYD35C): the same panel with
//     the 3.2"'s GT911.
// Every board's raw values go through the same TouchFit mapping (pollTouch()).
#if defined(CYD35R)
    #define TOUCH_SCK  TFT_SCLK
    #define TOUCH_MOSI TFT_MOSI
    #define TOUCH_MISO TFT_MISO
#else
    #define TOUCH_SCK  25
    #define TOUCH_MOSI 32
    #define TOUCH_MISO 39
#endif
#ifndef TOUCH_CS
#define TOUCH_CS   33
#endif
#define TOUCH_IRQ  36
// Backlight brightness (Settings menu): GPIO21 on the 2.8", GPIO27 on the
// others, each on its own LEDC channel, so ledcWrite can dim whichever one is
// real without needing to know which board this is.
#define BL_PIN_ORIG 21
#define BL_PIN_CAP  27
#define BL_CH_ORIG  0
#define BL_CH_CAP   1

// PANEL_NEEDS_INVERSION, the panel's own colour baseline, and why it is
// XORed with Settings::inverted(): include/panel_colors.h.
#include "panel_colors.h"


// ---- Globals ----
TFT_eSPI            tft = TFT_eSPI();
// All screens draw into this off-screen buffer, pushed to the physical
// display in one shot at the end of each loop(). Without it, every
// screen's erase-then-redraw sequence is briefly visible on real
// hardware — most noticeable as flickering text.
//
// cyd35 exception: at 320x480 this sprite needs ~150KB contiguous heap
// (8-bit), and that board's largest free block measured ~110KB on real
// hardware (WiFi/BLE fragment the heap before setup()
// even runs) -- createSprite() reliably fails there. Rather than a
// banded/partial-height rewrite of every draw call, cyd35 skips the
// double buffer entirely and draws straight to the panel via `canvas`
// below, accepting the erase/redraw flicker the buffer normally hides.
FastSprite          frame = FastSprite(&tft);
// A pointer, not a reference: when the frame cannot be had at boot, the board
// draws straight into `tft` for the rest of the session, the same tradeoff
// cyd35 already accepts by default.
#if defined(CYD35)
    TFT_eSPI*        canvas = &tft;
#else
    TFT_eSPI*        canvas = &frame;
#endif
XPT2046_Touchscreen touch(TOUCH_CS, TOUCH_IRQ);
// cyd35's touch bus IS the display's bus, shared via CS rather than a
// separate peripheral — see the CYD35 touch-init branch in setup(),
// which uses tft.getSPIinstance() instead of this object. A second,
// independent SPIClass(VSPI) pointed at the same pins TFT_eSPI already
// owns fights it at the GPIO-matrix level rather than sharing cleanly;
// touchSPI here is only ever used on the original (HSPI) board.
SPIClass         touchSPI(HSPI);
// Set once in setup(): the GT911 answered.
bool                usingCapTouch = false;
// False when there was no memory for the frame at boot. cyd35's CLEAR screen
// checks this to fall back from its banded render to direct-to-tft; the other
// boards' `canvas` pointer gets reseated to &tft at the point of failure.
bool                frameBufferOk = true;
DetectionEngine     engine;
AppState            state     = AppState::BOOT;
uint32_t            bootStart = 0;
uint32_t            alertStart= 0;
uint32_t            lastTouch = 0;
bool                prevTouchValid = false; // last frame's tp.valid, for true press/release edge detection (see loop())
DetectionType       lastAlertType = DetectionType::UNKNOWN;
Confidence          lastAlertConf = Confidence::HIGH_CONF;
uint32_t            lastAlertHits = 1; // times this exact MAC+type has ever matched
int8_t              lastAlertRssi = 0; // signal strength of that hit
const uint16_t      TOUCH_DEBOUNCE_MS = 200;
// The longest a touch can last and still be a tap on a list. A thumb that
// rests on a row for longer was reaching in to scroll, not choosing -- people
// kept opening rows they were only scrolling past -- so a long touch that
// never moved is spent, not acted on. Long presses that mean something (a
// LOG row's WATCH/HUNT) are timed separately and unaffected.
static const uint32_t TAP_MAX_MS = 500;

// The ALERT screen carries real information (type, confidence, MAC,
// RSSI) — tapping it away is the expected dismiss, but the automatic
// fallback still needs to actually clear itself in a reasonable time
// if nobody's there to tap it.
const uint32_t      ALERT_AUTO_DISMISS_MS = 10000;
// A card that waited in the pile gets a shorter turn: five cards in a row at
// ten seconds each was most of a minute of alerts in a busy street. The
// first card keeps its ten; everything behind it is in the LOG anyway.
const uint32_t      ALERT_QUEUED_DISMISS_MS = 4000;
// The way up the screen sits, as TFT_eSPI counts it: landscape. Fixed.
static const uint8_t SCREEN_ROTATION = 1;
// Timestamp of the last screen change.
uint32_t            transitionStart = 0;

// RGB/BGR color order (Settings menu): setRotation() bakes the
// compile-time TFT_RGB_ORDER into the MADCTL byte it writes, same as
// every rotation -- there's no library API to change just that one bit
// afterward, so this reissues MADCTL by hand. The 0x36/0x80/0x40/0x20/
// 0x08 values are the standard MIPI DCS MADCTL command and MY/MX/MV/BGR
// bits, confirmed identical across this project's own vendored
// TFT_eSPI driver headers for ST7789, ILI9341, and ST7796 -- not
// reachable as named macros from here (they live in each driver's own
// TFT_Drivers/<X>_Defines.h, which main.cpp has no normal include path
// to), so hardcoded directly rather than re-derived by guesswork.
// MADCTL_* and madctlRotationBits(): include/panel_colors.h

// Same XOR-against-a-compile-time-baseline convention
// PANEL_NEEDS_INVERSION/Settings::inverted() already uses, for the same
// reason: the header's TFT_RGB_ORDER is this panel's own correct
// default, and Settings::rgbSwapped() is a "no, actually swap it" user
// override on top for boards whose panel batch disagrees with the
// header's guess -- not a replacement for it. Call after every
// setRotation(), since the rotation-dependent bits above have to be
// reissued alongside it either way.
static void applyColorOrder() {
#ifdef TFT_RGB_ORDER
    bool baselineBgr = (TFT_RGB_ORDER != TFT_RGB);
#else
    bool baselineBgr = true;
#endif
    bool wantBgr = baselineBgr != Settings::rgbSwapped();
    uint8_t bits = madctlRotationBits(SCREEN_ROTATION) | (wantBgr ? MADCTL_BGR : 0);
    tft.writecommand(MADCTL_CMD);
    tft.writedata(bits);
}

// ---- Touch helpers ----
struct TouchPoint { bool valid; int x; int y; };


// Capacitive raw range, for a board with no calibration yet. Not const:
// overwritten at boot if a calibration older firmware saved exists.
static uint16_t CAP_NX_MIN = 32,  CAP_NX_MAX = 166;
static uint16_t CAP_NY_MIN = 10,  CAP_NY_MAX = 308;
// Resistive XPT2046 raw ADC range — same idea, factory default was a
// flat 200-3800 for both axes; not const for the same reason.
static uint16_t RAW_X_MIN = 200, RAW_X_MAX = 3800;
static uint16_t RAW_Y_MIN = 200, RAW_Y_MAX = 3800;

// Minimum acceptable raw-unit spread for a calibration axis to count
// as valid -- see TouchCal::load()/runInteractive()'s header comment
// for the full reasoning. Capacitive touch's whole legitimate range is
// naturally small (factory default X span is just 134 units,
// CAP_NX_MIN/MAX above), so it needs a much looser floor than
// resistive, whose real range should span most of a 12-bit ADC (up to
// 4095). Confirmed on real hardware: a resistive calibration with a
// spread of ~180-190 -- comfortably clearing a capacitive-safe
// threshold -- was still nowhere near a real full-range calibration
// and left touch unusable.
static const int16_t CAP_TOUCH_MIN_SPREAD = 50;
static const int16_t RESISTIVE_MIN_SPREAD = 800;

#if defined(CYD35R)
// TFT_eSPI::setTouch()'s own calibration format, as older firmware saved it
// on the 3.5": [0] and [2] are the raw readings at the low edge of
// each axis, [1] and [3] the SPANS from there (calibrateTouch() subtracts
// before it exports), and [4] a bitflag byte where only bits 0-2
// (swap/invert_x/invert_y) mean anything -- see Touch.cpp. Checked before it
// is trusted, since an interrupted NVS write is a confirmed real-world way
// to get garbage here.
static bool touchCalPlausible(const uint16_t* p) {
    if (p[4] > 7) return false;
    auto ok = [](uint16_t lo, uint16_t span) {
        return lo >= 1 && lo <= 4095 && span >= RESISTIVE_MIN_SPREAD && lo + span <= 4200;
    };
    return ok(p[0], p[1]) && ok(p[2], p[3]);
}
#endif

// ---- The mapping in force: raw touch -> screen, every board ----
// A TouchFit::Fit (touch_fit.h) from the five-target calibration, or, until
// a board has one, whatever it used before -- see initTouchFit() below.
// Rotation is applied after the Fit, so one calibration serves all four.
static TouchFit::Fit s_touchFit = TouchFit::fromRanges(RAW_X_MIN, RAW_X_MAX, RAW_Y_MIN, RAW_Y_MAX, 240, 320);


// Where s_touchFit came from, for the diagnostics screen and for deciding
// whether boot has to ask for a calibration.
enum class CalSource : uint8_t { BUILT_IN, OLD_SAVED, SAVED };
static CalSource s_calSource = CalSource::BUILT_IN;

#if defined(CYD35R)
// ---- Calibrations older firmware saved through TFT_eSPI ----
// The 3.5" used to hand touch to TFT_eSPI's calibrateTouch() /
// getTouch(). Its blob is only read now, once, so an owner who SKIPs the
// new calibration keeps the touch they had: fromTftEspi() turns it into a
// Fit. The 3.5" kept one per rotation, because the blob bakes in the
// rotation it was taken at; any one of them is enough for a Fit, which
// does not.
static const char* TFT_ESPI_TOUCH_NS = "cyd35touch";

static bool loadTftEspiBlob(const char* key, uint16_t* out) {
    Preferences p;
    p.begin(TFT_ESPI_TOUCH_NS, true);
    bool has = p.isKey(key) && p.getBytes(key, out, 5 * sizeof(uint16_t)) == 5 * sizeof(uint16_t);
    p.end();
    return has && touchCalPlausible(out);
}

// The hold-at-boot reset clears these too, or SKIP would bring back the
// very calibration the owner was trying to get rid of.
static void clearTftEspiBlobs() {
    Preferences p;
    p.begin(TFT_ESPI_TOUCH_NS, false);
    p.clear();
    p.end();
}

// Blob -> Fit. True if a usable blob was found.
static bool fitFromTftEspiBlobs(TouchFit::Fit& out) {
    // The screen size rotation `r` has, from the one we are in now.
    const int w = tft.width(), h = tft.height();
    auto dims = [&](uint8_t r, int& rw, int& rh) {
        const bool same = (r & 1) == (SCREEN_ROTATION & 1);
        rw = same ? w : h;
        rh = same ? h : w;
    };
    uint16_t blob[5];
    for (uint8_t i = 0; i < 4; i++) {
        const uint8_t r = (uint8_t)((SCREEN_ROTATION + i) & 3);   // this rotation's first
        char key[8];
        snprintf(key, sizeof(key), "cal5_%u", r);
        if (!loadTftEspiBlob(key, blob)) continue;
        int rw, rh;
        dims(r, rw, rh);
        if (TouchFit::fromTftEspi(blob, r, rw, rh, out)) return true;
    }
    return false;
}
#endif  // CYD35R

static bool readTouchRaw(int16_t& a, int16_t& b);


static uint32_t s_logClearArmedAt = 0;  // LOG's CLR tapped once; a second tap clears
// Settings opened one of its own screens and the user has not been home
// since: coming back to Settings resumes the page and scroll they left.
static bool s_settingsTrip = false;
static const uint32_t LOG_CLEAR_ARM_MS = 3000;
static bool s_infoPending    = false;   // MORE INFO is up
static bool s_scanPickerOpen = false;  // CLEAR's SCAN picker [BLE][WIFI][BACK] is up
// SCAN: the radio listening now, or in SERIOUS MODE the one asked for. Over
// once it is done; everyone else's goes on to WiFi first.
static bool s_rawScanIsBle = true;
static bool s_rawScanOver = false;
static uint32_t s_rawScanAt = 0;       // when this half of it began



// Raw touch -> screen, the same way on every board: the Fit gives a point
// in the panel's native (rotation 0) frame, and the rotation step turns it
// into this rotation's coordinates. No board has its own maths any more.
static TouchPoint pollTouch() {
    TouchPoint tp = { false, 0, 0 };
    int16_t a, b;
    const bool gotTouch = readTouchRaw(a, b);
#if defined(CYD35R)
    // A moving finger on these panels fails rawReadFiltered()'s "two reads
    // agree" test now and then, and each failure looked like a lift: the
    // drag ended, the next good read began a new press, and lifting off
    // that one was a tap on whatever lay under it -- scrolling picked rows
    // at random (#134). Gaps this short are now ridden over at the last
    // good point; only a longer silence is a release.
    static TouchPoint s_held = { false, 0, 0 };
    static uint32_t   s_heldMs = 0;
    constexpr uint32_t HOLD_OVER_MS = 120;
    if (!gotTouch) {
        if (s_held.valid && millis() - s_heldMs <= HOLD_OVER_MS) return s_held;
        s_held.valid = false;
        return tp;
    }
#else
    if (!gotTouch) return tp;
#endif
    const int w = tft.width(), h = tft.height();
    float sx, sy;
    TouchFit::toScreen(s_touchFit, a, b, SCREEN_ROTATION, sx, sy);
    // Truncated, as the map() calls this replaced were.
    tp.x = (int)sx;
    tp.y = (int)sy;
    // Clamp into bounds instead of invalidating -- the map extrapolates, it
    // doesn't clip, so a touch landing just past a calibrated edge
    // (completely normal: fingers don't land exactly on the pixel a
    // calibration sampled) used to read as "no touch at all" rather than
    // "slightly imprecise at the edge". Confirmed on real hardware that even
    // a technically-valid calibration could leave EVERY touch just outside
    // bounds and the whole screen unresponsive, since a rejected touch and
    // no touch look identical downstream. A hard sanity cap (2x the screen
    // dimension either direction) still rejects genuinely wild readings.
    bool sane = tp.x > -w && tp.x < 2 * w && tp.y > -h && tp.y < 2 * h;
    if (sane) {
        if (tp.x < 0) tp.x = 0; else if (tp.x >= w) tp.x = w - 1;
        if (tp.y < 0) tp.y = 0; else if (tp.y >= h) tp.y = h - 1;
    }
    tp.valid = sane;
#if defined(CYD35R)
    if (sane) { s_held = tp; s_heldMs = millis(); }
#endif
    return tp;
}


#if !defined(CYD32C) && !defined(CYD35C)
static bool rawReadResistive(int16_t& a, int16_t& b) {
#if defined(CYD35R)
    // This board's `touch` (XPT2046_Touchscreen) object is never
    // begin()'d -- a second SPI driver on the display's own bus produced
    // garbage -- so this goes through TFT_eSPI's raw-touch accessors.
    // getTouchRaw() alone always returns true in TFT_eSPI 2.5.43, so the
    // actual "is a finger down" gate is the pressure threshold.
    if (tft.getTouchRawZ() < 350) return false;
    uint16_t rx, ry;
    tft.getTouchRaw(&rx, &ry);
    a = (int16_t)rx;
    b = (int16_t)ry;
    return true;
#else
    if (!touch.tirqTouched() || !touch.touched()) return false;
    TS_Point p = touch.getPoint();
    a = (int16_t)p.x;
    b = (int16_t)p.y;
    return true;
#endif
}
#endif

#if defined(CYD35R)
// The 3.5" used TFT_eSPI's getTouch(), whose filtering is part of
// how their touch feels. It is private to the library (validTouch()), so it
// is repeated here step for step: wait for the pressure to stop rising,
// then two reads that must agree within _RAWERR (20).
//
// A cheap pressure read comes FIRST. The debounce loop pays a delay(1) per
// turn even when nobody is touching, and on the 3.5" that measured 12.9 ms
// of a 106 ms frame -- more than a tenth of the device's time asking a
// screen nobody was touching. Same 600 threshold the library uses, so a
// touch it would have seen is a touch this sees.
static bool rawReadFiltered(int16_t& a, int16_t& b) {
    const uint16_t THRESHOLD = 600, RAWERR = 20;
    if (tft.getTouchRawZ() <= THRESHOLD) return false;
    uint16_t z1 = 1, z2 = 0;
    while (z1 > z2) { z2 = z1; z1 = tft.getTouchRawZ(); delay(1); }
    if (z1 <= THRESHOLD) return false;
    uint16_t x1, y1, x2, y2;
    tft.getTouchRaw(&x1, &y1);
    delay(1);
    if (tft.getTouchRawZ() <= THRESHOLD) return false;
    delay(2);
    tft.getTouchRaw(&x2, &y2);
    if (abs((int)x1 - (int)x2) > RAWERR || abs((int)y1 - (int)y2) > RAWERR) return false;
    a = (int16_t)x1;
    b = (int16_t)y1;
    return true;
}
#endif

// The one reader pollTouch(), the calibration and the diagnostics screen all
// use, so what the calibration measures is exactly what touch then reads.
static bool readTouchRaw(int16_t& a, int16_t& b) {
#if defined(CYD32C) || defined(CYD35C)
    // The GT911 already reports panel pixels; TouchFit divides by the scale,
    // so nothing else differs.
    uint16_t x, y;
    if (!Gt911::read(x, y)) return false;
    a = (int16_t)x; b = (int16_t)y;
    return true;
#elif defined(CYD35R)
    return rawReadFiltered(a, b);
#else
    return rawReadResistive(a, b);
#endif
}


// The backlight is off: POCKET MODE, with nothing borrowing the screen.
static bool s_screenOff = false;
// The BOOT button (GPIO0): a press turns the screen off or on.
#if defined(ESP32)
#define SQW_BOOT_BTN 1
#else
#define SQW_BOOT_BTN 0
#endif
#if SQW_BOOT_BTN
static constexpr uint8_t BOOT_BUTTON_PIN = 0;
// POCKET MODE. A press of the BOOT button with the screen on
// turns it off at once, cable or not, and only another press turns it back
// on: a touch does not, so a board in a pocket or a bag cannot be woken by
// whatever it is rubbing against. Alerts still borrow the screen while they
// are up (see POCKET MODE in loop()), then it goes dark again.
static bool     s_crownDark   = false;
// When the button was pressed: an alert already on screen then is one the
// press was meant to put out, so only alerts after it light the screen.
static uint32_t s_crownPressAt = 0;
// The first time ever, the screen stays on a moment to say how to get out.
static uint32_t s_pocketNoteUntil = 0;
static const uint32_t POCKET_NOTE_MS = 4000;
static const char* const POCKET_HOW = "Press BOOT again to wake";

// Every short press of the button: in or out of pocket mode.
static void pocketPress(uint32_t now) {
    if (s_crownDark) {
        s_crownDark = false;
        s_pocketNoteUntil = 0;
        lastTouch = now;
        Serial.println("[pocket] off");
    } else {
        s_crownDark = true;
        s_crownPressAt = now;
        if (!Settings::pocketNoteShown()) {
            Settings::markPocketNoteShown();
            s_pocketNoteUntil = now + POCKET_NOTE_MS;
            if (!s_pocketNoteUntil) s_pocketNoteUntil = 1;
            Theme::showToast("POCKET MODE", POCKET_HOW, Theme::CYAN, POCKET_NOTE_MS);
        }
        Serial.println("[pocket] on");
    }
}
#endif

static void applyCpuClock();
static void applyBrightness() {
    const uint8_t duty = s_screenOff ? 0 : Settings::brightness();
    ledcWrite(BL_CH_ORIG, duty);
    ledcWrite(BL_CH_CAP,  duty);
}

// 240 MHz, or 80 at rest. Never lower: the radio needs an 80 MHz APB clock, and
// the display's SPI divisor and the console's baud divisor are both derived
// from it, so going under would take out scanning, the panel and the serial
// console in one move. Only called when the value actually changes --
// setCpuFrequencyMhz() reconfigures peripherals, so calling it every frame
// would be both wasteful and a good way to find a driver's re-entrancy bug.
static uint16_t s_cpuMhzApplied = 240;
// At rest (see restBudgetUs): 80 MHz.
static bool s_resting = false;
static void applyCpuClock() {
    const uint16_t want = s_resting ? 80 : 240;
    if (want == s_cpuMhzApplied) return;
    setCpuFrequencyMhz(want);
    s_cpuMhzApplied = want;
}

static int16_t minSpread() {
    return usingCapTouch ? CAP_TOUCH_MIN_SPREAD : RESISTIVE_MIN_SPREAD;
}

// Loads the saved Fit, or builds the mapping this board used before the
// five-target calibration existed, so a board that has not calibrated yet
// (or skips it) behaves exactly as it did.
//   - 2.8" boards: their old min/max calibration if one is
//     saved, else the compiled-in ranges. The old pollTouch() maths was
//     exactly fromRanges() plus rotation; test/touchfit_test.cpp checks it.
//   - 3.5" resistive: its old TFT_eSPI blob, converted.
static void initTouchFit() {
    const int w0 = tft.height(), h0 = tft.width();   // the panel's own way up is portrait

    TouchFit::Fit saved;
    if (TouchCal::loadFit(saved) && saved.w0 == w0 && saved.h0 == h0) {
        s_touchFit = saved;
        s_calSource = CalSource::SAVED;
        Serial.println("Loaded saved touch calibration.");
        return;
    }

    s_calSource = CalSource::BUILT_IN;
#if defined(CYD35R)
    TouchFit::Fit old;
    if (fitFromTftEspiBlobs(old)) {
        s_touchFit = old;
        s_calSource = CalSource::OLD_SAVED;
        Serial.println("Touch: using the calibration older firmware saved.");
        return;
    }
#endif
    TouchCal::Cal cal;
    if (TouchCal::load(cal, minSpread())) {
        // How older firmware's applyCal() read the four numbers.
        if (usingCapTouch) {
            CAP_NX_MAX = (uint16_t)cal.aTop;  CAP_NX_MIN = (uint16_t)cal.aBottom;
            CAP_NY_MIN = (uint16_t)cal.bLeft; CAP_NY_MAX = (uint16_t)cal.bRight;
        } else {
            RAW_X_MAX = (uint16_t)cal.aTop;   RAW_X_MIN = (uint16_t)cal.aBottom;
            RAW_Y_MIN = (uint16_t)cal.bLeft;  RAW_Y_MAX = (uint16_t)cal.bRight;
        }
        s_calSource = CalSource::OLD_SAVED;
        Serial.println("Touch: using the calibration older firmware saved.");
    }
    s_touchFit = usingCapTouch
        ? TouchFit::fromRanges(CAP_NX_MIN, CAP_NX_MAX, CAP_NY_MIN, CAP_NY_MAX, w0, h0)
        : TouchFit::fromRanges(RAW_X_MIN, RAW_X_MAX, RAW_Y_MIN, RAW_Y_MAX, w0, h0);
}

// esp_reset_reason() as a short, human-readable string -- the
// diagnostics screen's answer to "did it actually crash", the exact
// question a live serial monitor was needed for earlier today.
static const char* resetReasonName() {
    switch (g_resetReason) {
        case ESP_RST_POWERON:   return "power-on";
        case ESP_RST_SW:        return "software";
        case ESP_RST_PANIC:     return "PANIC/crash";
        case ESP_RST_INT_WDT:   return "interrupt watchdog";
        case ESP_RST_TASK_WDT:  return "task watchdog";
        case ESP_RST_WDT:       return "other watchdog";
        case ESP_RST_DEEPSLEEP: return "deep sleep wake";
        case ESP_RST_BROWNOUT:  return "brownout";
        case ESP_RST_SDIO:      return "SDIO";
        default:                return "unknown";
    }
}

// ---- State transitions ----
#if defined(CYD35)
// BOOT/CLEAR/ALERT all share the one half-height `frame` sprite for
// their two-pass rendering (see each state's case in loop()), but each
// screen's own xxxInit() clears *canvas -- the real display for this
// board, not `frame` itself -- so it never actually touches the
// buffer the two-pass rendering reads from. Harmless back when only
// CLEAR ever used `frame` (its own content was always self-consistent
// frame to frame), but once BOOT/ALERT started reusing that same
// buffer, switching screens could leave one screen's leftover pixels
// sitting in whatever region the next screen's own drawing never
// touches (confirmed on real hardware: CLEAR's background animation
// stops short of the button bar row's gaps, so BOOT's last frame was
// showing through there as colored noise after switching to CLEAR).
// One full clear of the real physical buffer on entry to any of these
// three screens is enough -- nothing after that leaves stray pixels
// behind on its own.
static void clearSharedFrameBuffer() {
    if (frameBufferOk) frame.fillRect(0, 0, frame.width(), frame.height(), Theme::BG);
}
#endif

// The device the MORE INFO page is about.
static uint8_t s_confirmMac[6];
// Which DEVICE the MORE INFO page is about, not just which type: the label
// and name off the log entry, which is what device_info.cpp matches on. The
// alert keeps its own copy for when its MORE INFO is tapped.
static char s_confirmVendor[16] = "";
static char s_confirmName[sizeof(Detection::name)]     = "";
static char s_alertVendor[16]   = "";
static char s_alertName[sizeof(Detection::name)]       = "";
static bool s_alertSpam     = false;   // this alert is a spam flood's one announcement

// The sighting a screen should announce now, or null: one the engine has
// pointed latest() at since a screen last asked (latestSeq() moved), and only
// while it is fresh. Asking consumes it, so each catch is announced once.
//
// This replaced "firstSeen within 200 ms of this pass", which dropped any
// catch the loop did not look at quickly enough: at rest a pass can be
// 500 ms, and one slow pass (an SD append, a flash erase) was enough. The
// catch stayed in the LOG and the counters, with no card, no sound and no
// heads-up. A catch made while a screen that does not announce was up
// (SETTINGS, LOG) is still let go: by the time the main screen is back it is
// older than ALERT_FRESH_MS, as it was before.
static const uint32_t ALERT_FRESH_MS = 2000;
static uint32_t s_alertSeqSeen = 0;
// The serious ones (must_hear.h) are not on that clock: police gear, the
// owner's own patterns. They are owed a card from the moment they are heard,
// through boot, menus, the first-boot pages and the crowd rules, and come out of
// here first, until alertMayInterrupt() has had its say.
static bool ownerSilenced(const Detection& d) {
    return d.conf < Settings::minConfidence() || IgnoreList::silenced(d.mac);
}
static const Detection* owedCatch() {
    while (const Detection* o = engine.owedAlert()) {
        if (!ownerSilenced(*o)) return o;
        if (o == engine.latest()) s_alertSeqSeen = engine.latestSeq();
        engine.owedSet(o->mac, o->type, MustHear::PAID);   // ALERT FILTER, IGNORE or a snooze: the owner's own call
    }
    return nullptr;
}
static const Detection* freshCatch(uint32_t now) {
    const uint32_t seq = engine.latestSeq();
    if (const Detection* o = owedCatch()) {
        if (o == engine.latest()) s_alertSeqSeen = seq;   // this is its announcement: not a second one below
        return o;
    }
    if (seq == s_alertSeqSeen) return nullptr;
    const Detection* d = engine.latest();
    if (!d) { s_alertSeqSeen = seq; return nullptr; }
    // Stamped on a radio task a moment after `now` was read: the next pass.
    const int32_t age = (int32_t)(now - d->firstSeen);
    if (age < 0) return nullptr;
    s_alertSeqSeen = seq;
    return age <= (int32_t)ALERT_FRESH_MS ? d : nullptr;
}

// Whether a sighting may take the screen, and AUTO SNOOZE's bookkeeping
// with it. Call it once for each alert about to be raised and obey the
// answer -- it counts, so asking twice spends two of the device's allowance.
//
// The WATCH target is exempt outright. Asking to be told about one device is
// the clearest statement of intent this board takes, and a feature whose
// whole job is to interrupt less must never be the thing that overrides it.
// BUSY HERE: after a run of cards in a crowded place, the home screen gets a
// breather before the next automatic card. A new device every six seconds
// used to keep the card up for good: each catch joined the line behind the
// card on screen, so the line never emptied. Catches in the breather (and
// any the line had no room for) are in the LOG; a toast counts them when it
// ends. Set by leaveAlert() only when the run that ended was busy, so a
// quiet street never sees it.
static const uint32_t ALERT_BREATHER_MS = 15000;
static uint32_t s_breatherUntil = 0;   // 0 = none
static uint16_t s_alertHeld     = 0;   // caught, gated in, never shown as a card
static bool alertBreathing(uint32_t now) {
    return s_breatherUntil && (int32_t)(s_breatherUntil - now) > 0;
}
// A catch that passed every gate but gets no card of its own: counted for the
// toast.
static void holdCatch() { s_alertHeld++; }
static bool alertMayInterrupt(const Detection& d) {
    const bool exempt = engine.isWatched(d.mac, true) || engine.isWatched(d.mac, false);
    // A serious catch skips the breather, and the most serious the flood rule;
    // not AUTO SNOOZE:
    // that one is the owner's. This is its card, so the debt is paid here.
    const bool must  = MustHear::is(d);
    if (d.owed) engine.owedSet(d.mac, d.type, MustHear::PAID);
    // The breather: held before AUTO SNOOZE counts it, so a device that was
    // never shown does not spend one of its cards -- and before a flood's one
    // announcement, which is then still there to be made when it ends.
    if (!exempt && !must && alertBreathing(millis())) { holdCatch(); return false; }
    // A flood of fake tags of this type: one alert says so, and the rest are
    // logged without interrupting until it has been quiet five minutes. See
    // spam_watch.h. A device you asked to WATCH still always gets through.
    s_alertSpam = false;
    if (!exempt && !MustHear::skipsFlood(d) && d.channel == 0 && engine.spam().active((uint8_t)d.type, millis())) {
        if (!engine.spam().takeAnnounce((uint8_t)d.type)) return false;
        s_alertSpam     = true;
        Serial.printf("[spam] %s flood announced: %u fakes so far\n", detectionTypeName(d.type),
                      (unsigned)engine.spam().fakes((uint8_t)d.type));
        return true;
    }
    return engine.alertGate(d.mac, Settings::autoQuietAfter(), exempt, false) != DetectionEngine::AlertGate::HOLD;
}

// The current alert's target, captured in enterAlert(). Kept separate
// from the s_confirm* trio above on purpose: those belong to LOG's
// long-press confirm panel, and an alert arriving while that panel is
// open would otherwise redirect a WATCH/HUNT the user was part-way
// through choosing at a completely different device.
static uint8_t s_alertMac[6];
static char    s_alertLabel[24];
static bool    s_alertIsBle = true;
// Captured alongside mac/label at row-hold time (LOG) or straight from
// the current alert (ALERT, see enterAlert()) so MORE INFO knows what
// to explain without needing the original Detection* to still be valid
// by the time it's tapped. RAWSCAN's own results aren't necessarily
// matched to any known type at all, so its panel has no INFO button
// and never touches this.
static DetectionType s_confirmType = DetectionType::UNKNOWN;

// The MORE INFO explanation panel, opened by ALERT's button.
// s_infoShowingPrimer tracks
// which of the (at most) two pages is up: the one-time RSSI/confidence
// primer first if it's never been shown (see Settings::infoPrimerShown()),
// then s_confirmType's own explanation either way.
static bool          s_infoShowingPrimer = false;
// The touch that opened the panel is ignored until it lets go: the panel
// comes up under a finger still down, and would close itself at once.
static bool          s_infoArmed         = false;
// Every way into touch calibration goes through here: first boot, the
// title-bar long-press, and Settings > CALIBRATE TOUCH. Callers decide where
// to go afterwards, which is the only thing that ever differed between them.
//
// Drawn straight onto tft, not *canvas -- canvas is an offscreen sprite on
// most boards and nothing in the flow pushes it. The frame push remembers
// what it last sent, so it is told the panel changed under it.
//
// SKIP (offered whenever there is a mapping to fall back on) keeps the
// current one, and saves it as the calibration so first boot never asks
// again; from SETTINGS it is simply a cancel.
// The compiled-in ranges are a 2.8" board's. On the 3.5" resistive they put taps nowhere near the finger, so a
// board with nothing better has no SKIP to offer.
#if defined(CYD35R)
static const bool DEFAULT_TOUCH_USABLE = false;
#else
static const bool DEFAULT_TOUCH_USABLE = true;
#endif

static bool s_calRanThisBoot = false;
static void runTouchCalibration() {
    s_calRanThisBoot = true;
    TouchFit::Fit fit;
    const bool canSkip = s_calSource != CalSource::BUILT_IN || DEFAULT_TOUCH_USABLE;
    const TouchCal::Outcome r =
        TouchCal::runInteractive(tft, readTouchRaw, SCREEN_ROTATION,
                                 canSkip ? &s_touchFit : nullptr, minSpread(),
                                 Theme::BG, Theme::WHITE, Theme::CYAN, fit);
    if (r == TouchCal::Outcome::SAVED) {
        TouchCal::saveFit(fit);
        s_touchFit = fit;
        s_calSource = CalSource::SAVED;
    } else if (r == TouchCal::Outcome::SKIPPED && s_calSource != CalSource::SAVED) {
        TouchCal::saveFit(s_touchFit);
        s_calSource = CalSource::SAVED;
    }
    FramePush::invalidate();
    // The finger that just did all that counts as a touch: lastTouch was
    // still 0 from boot, and the home screen would come back already at rest.
    lastTouch = millis();
}


static void enterBoot() {
    state = AppState::BOOT;
    bootStart = millis();
    transitionStart = bootStart;
    uiBootInit(*canvas);
#if defined(CYD35)
    clearSharedFrameBuffer();
#endif
}

// True while CLEAR's SCAN button has swapped the bottom bar to the
// [BLE][WIFI][BACK] picker (see the CLEAR case's touch handling in
// loop()). Reset on every enterClear() so returning here from
// anywhere else never leaves a stale picker showing.


// The card on screen was opened on a SCAN result: closed, it goes back to
// that list.
static bool s_cardFromRawScan = false;

// A serious catch that took the screen from something you were in the middle
// of: closing its card goes back there. CLEAR is the usual way home.
static AppState s_cardReturn = AppState::CLEAR;
static uint32_t s_scanBackAt = 0;            // when SCAN's sweep ended and alerts came back on

// The watch list has news: which device is DetectionEngine::watchFocus().
static WatchList::Event s_watchEv = WatchList::Event::NONE;
static bool takeWatch() {
    const WatchList::Event e = engine.watchEvent();
    if (e == WatchList::Event::NONE) return false;
    s_watchEv = e;
    return true;
}
// The extra button on a card that is in front of something else.
static void cardChip() {
    char b[24] = "";
    if      (s_cardReturn == AppState::RAWSCAN) snprintf(b, sizeof b, "BACK TO SCAN");
    else if (s_cardReturn == AppState::HUNT)    snprintf(b, sizeof b, "BACK TO HUNT");
    else if (s_cardReturn == AppState::ALERT) snprintf(b, sizeof b, "NEXT: %s", engine.watchLabel());
    uiAlertSetChip(b);
}

// The screens that run the raw scan, which switches detection off while it
// runs. Leaving one by anything but its own BACK -- the lock icon, the gear,
// an auto-lock -- has to stop it, or detection stays off until a restart.
// A card opened from SCAN's list counts: the scan is still on behind it.
static bool onRawScanScreen() {
    return state == AppState::RAWSCAN
        || (state == AppState::ALERT && (s_cardFromRawScan || s_cardReturn == AppState::RAWSCAN));
}
static void enterClear() {
    s_logClearArmedAt = 0;          // a CLR armed on LOG does not outlive it
    uiLogArmClear(false);
    state = AppState::CLEAR;
    transitionStart = millis();
    s_scanPickerOpen = false;
    uiClearInit(*canvas);
#if defined(CYD35)
    clearSharedFrameBuffer();
#endif
}

// The alert card takes no touch until the finger that opened it has lifted.
// Opened by a press-and-hold on NEARBY, the card appeared under a finger that
// was still down, and the first frame read that as a tap and closed it.
static bool s_alertArmed = true;

// SNOOZE on the alert card: each tap steps through these, and the pick
// locks in SNOOZE_PICK_MS after the last tap. 0 = not picking.
struct SnoozeStep { IgnoreList::SnoozeDuration dur; const char* label; const char* toast; };
static const SnoozeStep SNOOZE_STEP[] = {
    { IgnoreList::SnoozeDuration::MIN_10, "10 MIN",  "for 10 min"  },
    { IgnoreList::SnoozeDuration::MIN_30, "30 MIN",  "for 30 min"  },
    { IgnoreList::SnoozeDuration::HOUR_1, "1 HOUR",  "for an hour" },
    { IgnoreList::SnoozeDuration::HOUR_4, "4 HOURS", "for 4 hours" },
};
static const uint8_t  SNOOZE_STEPS   = sizeof SNOOZE_STEP / sizeof SNOOZE_STEP[0];
static const uint32_t SNOOZE_PICK_MS = 3000;
static uint8_t  s_snoozeStep  = 0;

// Catches that arrive while a card is up wait their turn behind it (the +N
// MORE chip): the address and type, since the log row can be overwritten.
struct QueuedCatch { uint8_t mac[6]; DetectionType type; uint8_t rank; };   // rank: must_hear.h, the serious ahead of the rest
static QueuedCatch s_queue[4];
// The card on screen came out of the pile (nextQueued), so it gets the
// shorter ALERT_QUEUED_DISMISS_MS. Every enterAlert() clears it.
static bool s_alertFromQueue = false;
static uint8_t     s_queueN = 0;
// This run of cards met a crowd: something waited in the line, was held for
// want of room, or the run began hard on the heels of the last one (tapping a
// card away only to have the next device's card up a second later is the same
// crowd). Its end starts the breather (see ALERT_BREATHER_MS).
static bool        s_runBusy = false;
static uint32_t    s_runEndAt = 0;   // when the last automatic run closed; 0 = never
static const uint32_t ALERT_RUN_GAP_MS = 5000;
static bool nextQueued();

// The card on screen was opened by hand (holding a LOG row), not by a catch:
// no timeout, back to LOG when it closes. Every enterAlert() clears it; openCardFromLog() sets it after.
static bool s_alertByHand = false;
// The card is a watched device's news: no timeout either, and home when it
// closes. Every enterAlert() clears it; enterWatchCard() sets it after.
static bool s_alertWatch = false;
static uint32_t alertStaysMs() {
    return Settings::readingMs(s_alertFromQueue ? ALERT_QUEUED_DISMISS_MS : ALERT_AUTO_DISMISS_MS);
}
// Where the black box last had it, for a card opened from LOG: the old LOG
// panel's SEEN AT line, now at the top of the card's INFO page. Empty when
// it was never logged with a position.

static void dropQueue();   // below, with the line behind a card
static void enterAlert(const Detection& d) {
    s_alertByHand = false;
    s_alertFromQueue = false;
    s_alertWatch = false;
    s_cardFromRawScan = false;
    const bool fresh = state != AppState::ALERT;
    if (fresh) {   // a fresh card starts with nothing behind it
        dropQueue();
        s_cardReturn = AppState::CLEAR;
        s_runBusy = s_runEndAt && (millis() - s_runEndAt) < ALERT_RUN_GAP_MS;
    }
    s_snoozeStep = 0;
    state = AppState::ALERT;
    // First: uiAlertInit() clears the card's flags.
    s_infoPending = false;
    uiAlertInit(*canvas, d);
    engine.surerSaid(d.mac, d.type);   // that it is sure now has been announced
    // The lifetime count for the type includes this one, so one means first.
    {
        const bool first = engine.lifetimeTypeCount(d.type) == 1;
        uiAlertSetFirst(first);
        // Spent here: a card opened by hand (NEARBY) must not inherit a
        // flood's banner from the last automatic one.
        uiAlertSetSpam(s_alertSpam);
        s_alertSpam = false;
    }
    s_alertArmed = false;
    alertStart = millis();
    transitionStart = alertStart;
    lastAlertType = d.type;
    snprintf(s_alertVendor, sizeof s_alertVendor, "%s", vendorText(d));
    memcpy(s_alertName,   d.name,   sizeof s_alertName);
    lastAlertConf = d.conf;
    lastAlertHits = d.hits;
    lastAlertRssi = d.rssi;
    // Copied rather than kept as a Detection* -- the log is a ring
    // buffer that keeps being written while the alert is up, so the
    // entry this came from can be overwritten before HUNT is tapped.
    memcpy(s_alertMac, d.mac, 6);
    s_alertIsBle = (d.channel == 0);   // same discriminator LOG's long-press uses
    uiAlertSetWatching(engine.isWatched(d.mac, s_alertIsBle));
    uiAlertSetQueue(s_queueN);
    cardChip();
    {
        const char* lbl = d.name[0] ? d.name : vendorText(d);
        strncpy(s_alertLabel, lbl, sizeof(s_alertLabel) - 1);
        s_alertLabel[sizeof(s_alertLabel) - 1] = 0;
    }
#if defined(CYD35)
    clearSharedFrameBuffer();
#endif
}

// A catch heard while a card was up: behind it, once, unless it is the card.
// False when the line is full (the caller holds it for the toast).
static int queuePlace(uint8_t rank) {
    uint8_t ranks[sizeof s_queue / sizeof s_queue[0]];
    for (uint8_t i = 0; i < s_queueN; i++) ranks[i] = s_queue[i].rank;
    return MustHear::linePlace(ranks, s_queueN, sizeof s_queue / sizeof s_queue[0], rank);
}
// Letting the line go: a serious catch in it goes back to being owed.
static void dropQueue() {
    for (uint8_t i = 0; i < s_queueN; i++)
        if (s_queue[i].rank) engine.owedSet(s_queue[i].mac, s_queue[i].type, MustHear::BACK);
    s_queueN = 0;
}
static bool queueCatch(const Detection& d) {
    if (memcmp(d.mac, s_alertMac, 6) == 0 && d.type == lastAlertType) return true;
    for (uint8_t i = 0; i < s_queueN; i++)
        if (memcmp(s_queue[i].mac, d.mac, 6) == 0 && s_queue[i].type == d.type) return true;
    const uint8_t cap = sizeof s_queue / sizeof s_queue[0];
    const uint8_t rank = MustHear::rank(d);
    const int     at   = queuePlace(rank);
    if (at < 0) return false;
    if (s_queueN == cap) {   // the last one gives up its place: owed again if it matters, else for the toast
        const QueuedCatch& last = s_queue[--s_queueN];
        if (last.rank) engine.owedSet(last.mac, last.type, MustHear::BACK);
        else s_alertHeld++;
    }
    for (uint8_t i = s_queueN; i > at; i--) s_queue[i] = s_queue[i - 1];
    memcpy(s_queue[at].mac, d.mac, 6);
    s_queue[at].type = d.type;
    s_queue[at].rank = rank;
    s_queueN++;
    uiAlertSetQueue(s_queueN);
    return true;
}
// The next waiting catch's card, if its row is still in the log. False when
// nothing waits, so the caller goes home.
static bool nextQueued() {
    while (s_queueN) {
        const QueuedCatch q = s_queue[0];
        for (uint8_t i = 1; i < s_queueN; i++) s_queue[i - 1] = s_queue[i];
        s_queueN--;
        for (uint8_t i = 0; i < engine.logCount(); i++) {
            const Detection* d = engine.logAt(i);
            if (d && memcmp(d->mac, q.mac, 6) == 0 && d->type == q.type) {
                const Detection copy = *d;
                enterAlert(copy);
                s_alertFromQueue = true;
                return true;
            }
        }
    }
    return false;
}
// What the crowd kept off the screen: one toast, when a busy run of cards
// ends and again when the breather does, if anything was held meanwhile.
static void alertHeldToast() {
    if (!s_alertHeld) return;
    char sub[32];
    snprintf(sub, sizeof sub, "%u more in the LOG", (unsigned)s_alertHeld);
    Theme::showToast("BUSY HERE", sub, Theme::CYAN);
    s_alertHeld = 0;
}
static const uint32_t OWED_IDLE_MS = 10000;
static bool readingScreen() {
    switch (state) {
        case AppState::LOG:         case AppState::SETTINGS:
        case AppState::DIAGNOSTICS: case AppState::DETECTION_FILTER: case AppState::IGNORE_LIST:
        case AppState::WATCH_LIST:
        case AppState::STATUS_LIGHT:
        return true;
        default:
            return false;
    }
}
// Leaving the card by any route that acknowledges it: the next waiting catch takes the screen, or the main screen does.
static void enterLog(bool back = false);   // further down; a card opened from LOG goes back to it
static void backToRawScan();   // ...and one opened from SCAN's list, to that
static void enterHunt();
static void enterWatchCard();
static void enterSettings();
// A card shown over something else: that, again. False for the usual way home.
static bool cardReturn() {
    const AppState back = s_cardReturn;
    s_cardReturn = AppState::CLEAR;
    if (back == AppState::RAWSCAN) { backToRawScan(); return true; }
    if (back == AppState::LOG) { enterLog(true); return true; }
    if (back == AppState::SETTINGS) { s_settingsTrip = true; enterSettings(); return true; }
    if (back == AppState::HUNT && engine.huntKind() != DetectionEngine::WatchKind::NONE) { enterHunt(); return true; }
    if (back == AppState::ALERT && engine.watchFocus() >= 0) { enterWatchCard(); return true; }
    return false;
}
static void enterAlertOver(const Detection& d, AppState back) {
    const Detection copy = d;
    enterAlert(copy);
    s_cardReturn = back;
    cardChip();
}
static void leaveAlert() {
    // A card opened from LOG goes back to LOG, and is not a catch:
    // this device was counted when it was caught.
    if (s_alertByHand) {
        s_alertByHand = false;
        if (s_cardFromRawScan) { s_cardFromRawScan = false; backToRawScan(); return; }
        if (!nextQueued()) enterLog(true);
        return;
    }
    if (s_alertWatch) { s_alertWatch = false; enterClear(); return; }
    if (nextQueued()) return;
    // The run is over. A busy one buys the home screen its breather, and the
    // toast says what did not get a card.
    s_runEndAt = millis();
    if (!s_runEndAt) s_runEndAt = 1;
    if (s_runBusy) {
        s_runBusy = false;
        s_breatherUntil = millis() + ALERT_BREATHER_MS;
        if (!s_breatherUntil) s_breatherUntil = 1;
    }
    if (cardReturn()) return;
    enterClear();
    alertHeldToast();
}

// A LOG row, tapped or held: that device's full card -- the trail, its owner state,
// the ladder, the facts -- rather than the old WATCH / HUNT / INFO panel, in
// whichever skin is picked. A copy, because the log keeps being written.
static void openCardFromLog(const Detection& d) {
    const Detection copy = d;
    enterAlert(copy);
    s_alertByHand = true;
}

// The MORE INFO card (info_card.h) for the device INFO is about: its lines,
// its colours, and what this board has seen of it. Fed every frame the page
// is up; the panel draws it while it is fresh.
static void feedInfoCard(const char* body, uint32_t now) {
    InfoCard::Card c{};
    const char* nm = s_confirmName;
    const DetectionInfo::CardLines L = DetectionInfo::cardLines(s_confirmType, s_confirmVendor, nm);
    c.name  = DetectionInfo::titleFor(s_confirmType, s_confirmVendor, nm);
    c.head  = L.head; c.why = L.why; c.tip = L.tip;
    c.kindA = L.kindA; c.kindB = L.kindB;
    c.body  = body;
    c.type  = s_confirmType;
    // The alert's own confidence when INFO came from one (a SCAN device is
    // in no log row); the log row's below wins when there is one.
    const Confidence cf = lastAlertConf;
    c.conf  = cf == Confidence::HIGH_CONF ? 2 : cf == Confidence::MED_CONF ? 1 : 0;
    for (uint8_t i = 0; i < engine.logCount(); i++) {
        const Detection* d = engine.logAt(i);
        if (!d || memcmp(d->mac, s_confirmMac, 6) || d->type != s_confirmType) continue;
        c.conf = d->conf == Confidence::HIGH_CONF ? 2 : d->conf == Confidence::MED_CONF ? 1 : 0;
        c.history = true;
        snprintf(c.seen, sizeof c.seen, "%uX", (unsigned)(d->hits ? d->hits : 1));
        uint8_t places = 0;
        for (uint8_t a = 0; a < d->stops; a++) {
            bool dup = false;
            for (uint8_t b = 0; b < a; b++) if (d->stopPlace[b] == d->stopPlace[a]) dup = true;
            if (!dup) places++;
        }
        snprintf(c.places, sizeof c.places, "%u", (unsigned)(places ? places : 1));
        char stamp[24];
        if (d->restored) Clock::formatEpochStamp(d->firstSeen, stamp, sizeof stamp);
        else             Clock::formatStamp(d->firstSeen, stamp, sizeof stamp);
        stamp[5] = 0;
        snprintf(c.first, sizeof c.first, "%s", stamp);
        c.following = Trail::following(*d);
        break;
    }
    InfoCard::feed(c, now);
}

// The watch list has news: that device's alert card, saying what happened. It
// stays until it is tapped, since it is what somebody asked to be told about.
static void enterWatchCard() {
    const int i = engine.watchFocus();
    if (i < 0) return;
    const uint8_t* mac = WatchList::mac((uint8_t)i);
    const bool ble = WatchList::ble((uint8_t)i);
    Detection d{};
    bool logged = false;
    for (uint8_t k = 0; k < engine.logCount() && !logged; k++) {
        const Detection* e = engine.logAt(k);
        if (e && memcmp(e->mac, mac, 6) == 0 && (e->channel == 0) == ble) { d = *e; logged = true; }
    }
    if (!logged) {      // kept from another day, or it matches nothing: the list knows it
        memcpy(d.mac, mac, 6);
        d.type = WatchList::type((uint8_t)i);
        d.rssi = WatchList::rssi((uint8_t)i);
        d.channel = ble ? 0 : 1;
        d.hits = 1;
        d.active = s_watchEv != WatchList::Event::LEFT;
        d.firstSeen = d.lastSeen = millis();
    }
    // Its own card would say the same thing twice.
    engine.owedSet(mac, WatchList::type((uint8_t)i), MustHear::PAID);
    enterAlert(d);
    s_alertWatch = true;
    uiAlertSetWatchNews(s_watchEv == WatchList::Event::LEFT ? "IT LEFT" : s_watchEv == WatchList::Event::CLOSER ? "IT IS CLOSER" : "IT IS BACK",
                        WatchList::name((uint8_t)i));
}


// WHILE YOU WERE BUSY: a minute or more in a menu, on a hunt or with the
// radio lent out, and what turned up meanwhile. The serious ones still here
// keep their own card, which comes as soon as this is closed.
static const uint32_t AWAY_MS = 60000;
static uint32_t s_awaySince = 0;     // 0 = on a screen that announces
static bool announces(AppState s) {
    switch (s) {
        case AppState::CLEAR: case AppState::ALERT:
        case AppState::BOOT: case AppState::BUSY_LIST: return true;
        default: return false;
    }
}
static void awayTick(uint32_t now) {
    if (!announces(state)) { if (!s_awaySince) s_awaySince = now ? now : 1; return; }
    const uint32_t since = s_awaySince;
    s_awaySince = 0;
    if (!since || state != AppState::CLEAR || now - since < AWAY_MS) return;
    if (uiBusyCollect(engine, since, now) < 2) return;
    state = AppState::BUSY_LIST;
    transitionStart = now;
}

static void huntWatched(int i) {
    if (i < 0) return;
    // A phone changes its address: with its kind known, the hunt can follow it.
    const uint8_t* mac = WatchList::mac((uint8_t)i);
    if (WatchList::ble((uint8_t)i)) engine.huntBle(mac, WatchList::name((uint8_t)i), engine.rawBleKindFor(mac));
    else                            engine.huntWifi(mac, WatchList::name((uint8_t)i));
    enterHunt();
}

// back: from a card opened on one of its rows, so the list is where it was.
static void enterLog(bool back) {
    state = AppState::LOG;
    transitionStart = millis();
    s_logClearArmedAt = 0;          // a SURE? left armed elsewhere must not clear on one tap
    uiLogArmClear(false);
    s_infoPending    = false;
    uiLogInit(*canvas, back);
}

// Back to SCAN's results from a card opened on one of them: the same scan,
// the list where it was.
static void backToRawScan() {
    state = AppState::RAWSCAN;
    transitionStart = millis();
    uiRawScanResume(*canvas);
}

static void enterRawScan(bool isBle) {
    state = AppState::RAWSCAN;
    transitionStart = millis();
    s_rawScanIsBle = isBle;
    s_rawScanOver = false;
    s_rawScanAt = millis();
    if (isBle) engine.startRawBleScan();
    else       engine.startRawWifiScan();
    uiRawScanInit(*canvas, isBle);
}

// The home screen's SCAN.
static void pressScan() {
    s_scanPickerOpen = true;           // both, one after the other
}

static void enterSettings() {
    state = AppState::SETTINGS;
    transitionStart = millis();
    // Which mode it was opened from: the list leaves out what that mode has no
    // use for (SHOW ALL, at the end of it, brings the rest back).
    if (s_settingsTrip) uiSettingsResume(*canvas);
    else                uiSettingsInit(*canvas);
    s_settingsTrip = false;
}



// A page of buttons: a press is settled once the finger has left, by where it
// was while it was down (uiCardsPress). Hands the code after it the finished
// tap; false while there is none.
static bool cardPress(const TouchPoint& tp, bool& down, bool& up, uint32_t now, bool& active, bool& moved, int& x, int& y, uint32_t& at) {
    if (tp.valid) lastTouch = now;
    if (!uiCardsPress(tp.valid, down, tp.x, tp.y, now, x, y)) return false;
    lastTouch = at = now;
    active = up = true;
    down = moved = false;
    return true;
}
// ...on one of the pages behind Settings, which turn themselves.
static bool cardPageTap(const TouchPoint& tp, bool& down, bool& up, uint32_t now, bool& active, bool& moved, int& x, int& y, uint32_t& at) {
    if (!cardPress(tp, down, up, now, active, moved, x, y, at)) return false;
    if (!uiCardsTurn(x, y)) return true;
    active = false;
    return false;
}
// BACK along the bottom of a page behind Settings.
static bool pageBackHit(int x, int y) {
    return uiCardsHit(x, y) == UI_CARDS_BACK;
}
// Which way a - / + row was tapped.
static int stepSide(int x) {
    return uiCardsSide(x);
}
// Which page of Settings is up, for the slide and for whose finger it is.
static uint8_t settingsPlace() {
    return uiSettingsGridPlace();
}


static void enterDiagnostics() {
    state = AppState::DIAGNOSTICS;
    transitionStart = millis();
    uiDiagnosticsInit(*canvas);
}

static uint32_t s_settingsSay = 0;         // a message SETTINGS draws itself, until then
static void settingsSay(const char* head, const char* sub, uint32_t ms) {
    Theme::showToast(head, sub, Theme::CYAN, ms);
    s_settingsSay = millis() + ms;
}
// INVERT on the console -- see clock.cpp. Consumed in loop().
volatile bool g_consoleInvert = false;
volatile bool g_consoleAdc = false;     // ADC: the spare analog inputs, for finding a battery sense line
volatile uint8_t g_consoleHello = 0;      // 1 HELLO, 2 CRASH
volatile bool g_consolePins = false;    // PINS: digital levels, for finding a button
volatile bool g_consoleI2c = false;     // I2C: a scan of the touch bus
volatile bool g_consoleWatchTest = false; // WATCHTEST: watch the newest Bluetooth device, fire its alert
volatile bool g_consoleScreen  = false;   // SCREEN: say why the screen is dark, and light it (the BOOT-button boards)

// ---- UNDO for the three removals ------------------------------------------------------
// A MY ALERT, a watched or an ignored device goes at once, and the
// UNDO strip (Theme::showUndo) holds what it was for six seconds. This is the
// strip's button: it puts the thing back through the same call that added it.
enum class UndoKind : uint8_t { NONE, ALERT, IGNORE, WATCH };
static UndoKind      s_undoKind = UndoKind::NONE;
static char          s_undoA[65] = {0}, s_undoB[65] = {0};   // pattern + label
static uint8_t       s_undoMac[6] = {0};
static DetectionType s_undoType = DetectionType::UNKNOWN;
static void undoRemoval() {
    switch (s_undoKind) {
        case UndoKind::ALERT: {
            const int8_t slot = MyAlerts::add(s_undoA, s_undoB);
            if (slot >= 0) { uiMyAlertsSelect(slot); Theme::showToast("PUT BACK", s_undoA, Theme::CYAN); }
            else Theme::showToast("COULD NOT PUT IT BACK", "The list is full", Theme::AMBER);
            break;
        }
        case UndoKind::WATCH:
            if (WatchList::putBack()) Theme::showToast("WATCHING AGAIN", nullptr, Theme::CYAN);
            else Theme::showToast("COULD NOT PUT IT BACK", "The list is full", Theme::AMBER);
            break;
        case UndoKind::IGNORE:
            if (IgnoreList::add(s_undoMac, s_undoType)) Theme::showToast("IGNORED AGAIN", nullptr, Theme::CYAN);
            else Theme::showToast("COULD NOT PUT IT BACK", "The list is full", Theme::AMBER);
            uiIgnoreListScroll(0);
            break;
        default: break;
    }
    s_undoKind = UndoKind::NONE;
}

static bool cardsUp() {      // a page of buttons (ui_cards.h)
    return state == AppState::SETTINGS ||
           state == AppState::DETECTION_FILTER || state == AppState::STATUS_LIGHT;
}
// The corner button (the gear) takes a 55x50 box round a 28x20
// glyph, and it is checked before any screen sees the touch -- so the
// first Settings row left Settings, and an outer counter tile on the home
// screen opened Settings. On the glyph itself (and a few px round it)
// the button always wins; off it, a touch on something the screen drew is
// that thing's. On a screen other than home, the box stops at
// the title band, where every list starts.
static bool cornerClaimed(int x, int y) {
    if (cardsUp() && state != AppState::SETTINGS) return true;            // a title strip, with no corner button on it
    if (state == AppState::DIAGNOSTICS) return true;
    const int glyphH = Theme::TITLE_ICON_BAND_H + 4;
    if (y < glyphH && x < Theme::TITLE_ICON_W + 4) return false;
    if (cardsUp() && y >= Theme::TITLE_ICON_BAND_H + 2) return true;      // the first row of buttons starts there
    if (state != AppState::CLEAR && y >= Theme::TITLE_ICON_BAND_H + 10) return true;
    return false;
}

// MY ALERTS, and the two trips to the keyboard it makes: the pattern, then
// its label (or a new label for one already saved). This says what the
// keyboard is typing for; a watched device's name and SET CLOCK use it too.
enum class AlertTyping : uint8_t { NONE, PATTERN, LABEL_NEW, RELABEL, WATCH_NAME, CLOCK };
static AlertTyping s_alertTyping = AlertTyping::NONE;
static char        s_alertPattern[MyAlerts::PAT_MAX + 1] = "";
static uint8_t     s_alertSlot = 0;
static void enterMyAlerts() {
    state = AppState::MY_ALERTS;
    transitionStart = millis();
    uiMyAlertsInit(*canvas);
}
// WATCH LIST: from Settings, or the WATCH pill on the home screen, and back
// to whichever it was.
static bool s_watchFromHome = false;
static uint8_t s_watchNameMac[6];
static bool    s_watchNameBle = true;
static void enterWatchList() {
    if (state != AppState::KEYBOARD) s_watchFromHome = state == AppState::CLEAR;
    state = AppState::WATCH_LIST;
    transitionStart = millis();
    uiWatchListInit(*canvas);
}
static void enterAlertKeyboard(AlertTyping what, const char* prompt, const char* subject, const char* initial,
                               uint8_t maxLen, bool allowEmpty) {
    s_alertTyping = what;
    state = AppState::KEYBOARD;
    transitionStart = millis();
    uiKeyboardInit(*canvas, prompt, subject, initial, maxLen, allowEmpty);
}
// The keyboard came back with OK or BACK.
static void typed(KeyResult r) {
    const AlertTyping what = s_alertTyping;
    s_alertTyping = AlertTyping::NONE;
    char text[MyAlerts::PAT_MAX + 1];
    snprintf(text, sizeof text, "%s", uiKeyboardText());
    uiKeyboardClear();
    if (what == AlertTyping::WATCH_NAME) {
        // By address: a tag can move up the list, or off it, while its name is typed.
        const int i = WatchList::find(s_watchNameMac, s_watchNameBle);
        if (r == KeyResult::OK && i >= 0) {
            WatchList::rename((uint8_t)i, text);
            Theme::showToast("NAMED", text, Theme::CYAN);
        }
        enterWatchList();
        return;
    }
    if (what == AlertTyping::CLOCK) {
        if (r == KeyResult::OK) {
            if (!Clock::setLocalText(text)) {     // still there to be put right
                enterAlertKeyboard(AlertTyping::CLOCK, "NOT A TIME", "YEAR MONTH DAY HOUR MINUTE", text, 16, false);
                return;
            }
            char now[24];
            Clock::formatClock(now, sizeof now);
            Theme::showToast("CLOCK SET", now, Theme::CYAN);
        }
        s_settingsTrip = true;
        enterSettings();
        return;
    }
    if (r == KeyResult::BACK) {
        if (what == AlertTyping::LABEL_NEW) Theme::showToast("NOT ADDED", nullptr, Theme::AMBER);
        enterMyAlerts();
        return;
    }
    switch (what) {
        case AlertTyping::PATTERN:
            if (MyAlerts::check(text) == MyAlerts::Check::TOO_WIDE) {
                // A star alone, or one letter and a star, is every network in the street.
                Theme::showToast("TOO WIDE", "Needs 2+ letters besides * and ?", Theme::AMBER);
                enterMyAlerts();
                return;
            }
            snprintf(s_alertPattern, sizeof s_alertPattern, "%s", text);
            enterAlertKeyboard(AlertTyping::LABEL_NEW, "LABEL (OPTIONAL) FOR", s_alertPattern, "",
                               MyAlerts::LABEL_MAX, true);
            return;
        case AlertTyping::LABEL_NEW: {
            const int8_t slot = MyAlerts::add(s_alertPattern, text);
            if (slot < 0) {
                Theme::showToast("LIST FULL", "Remove one first", Theme::AMBER);
            } else {
                uiMyAlertsSelect(slot);
                if (MyAlerts::check(s_alertPattern) == MyAlerts::Check::WIDE)
                    Theme::showToast("SAVED, BUT WIDE", "Short patterns catch other networks", Theme::AMBER);
                else
                    Theme::showToast("WATCHING", s_alertPattern, Theme::CYAN);
            }
            break;
        }
        case AlertTyping::RELABEL:
            MyAlerts::setLabel(s_alertSlot, text);
            Theme::showToast(text[0] ? "LABEL SAVED" : "LABEL CLEARED", nullptr, Theme::CYAN);
            break;
        default: break;
    }
    enterMyAlerts();
}


static void enterHunt() {
    state = AppState::HUNT;
    transitionStart = millis();
    uiHuntInit(*canvas);
}

// true when reached via the first-boot flow (DONE -> CLEAR, straight
// into the normal onboarding overlay if this is also a first boot),
// false when reached later via Settings' "CHECK COLORS" row
// (DONE -> back to SETTINGS, back-to-where-you-
// came-from feel).
static bool s_colorCheckFromSettings = false;

static void enterColorCheck(bool fromSettings) {
    state = AppState::COLOR_CHECK;
    transitionStart = millis();
    s_colorCheckFromSettings = fromSettings;
    uiColorCheckInit(*canvas);
}

static void enterIgnoreList() {
    state = AppState::IGNORE_LIST;
    transitionStart = millis();
    uiIgnoreListInit(*canvas);
}

static void enterDetFilter(bool keepScroll = false) {
    state = AppState::DETECTION_FILTER;
    transitionStart = millis();
    uiDetFilterInit(*canvas, keepScroll);
}

static void enterBeaconWarn() {
    state = AppState::BEACON_WARN;
    transitionStart = millis();
    uiBeaconWarnInit(*canvas);
}

#if SQW_SD_SAVE
static void loadSaveAndRestart();     // next to PANEL, below
#endif



static void enterLight() {
    state = AppState::STATUS_LIGHT;
    transitionStart = millis();
    uiLightInit(*canvas);
}









// Runtime UART speed -- set per-board in platformio.ini (-DSERIAL_BAUD=...)
// for hardware confirmed to hold a faster rate cleanly; boards without
// an explicit override fall back to this conservative default rather
// than inheriting cyd's verified-fast rate on unverified hardware.
#ifndef SERIAL_BAUD
#define SERIAL_BAUD 921600
#endif

// The serial greeting: serial_hello.h draws it. FIRMWARE_VERSION is stamped
// from the git tag at build time by extra_script.py, never typed in.
#ifndef SQW_ENV
#define SQW_ENV "emulator"
#endif
static const char* startedHow() {
    switch (g_resetReason) {
        case ESP_RST_POWERON:   return "switched on";
        case ESP_RST_PANIC:     return "after a crash";
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:       return "after a freeze";
        case ESP_RST_DEEPSLEEP: return "woke from sleep";
        case ESP_RST_BROWNOUT:  return "after a power dip";
        default:                return "restarted";
    }
}
static bool startedBadly() {
    return g_resetReason == ESP_RST_PANIC || g_resetReason == ESP_RST_INT_WDT ||
           g_resetReason == ESP_RST_TASK_WDT || g_resetReason == ESP_RST_WDT;
}
static void printCrashFacts() {
    if (!g_lastCrash.haveDump) return;
    char b[160];
    snprintf(b, sizeof b, "[crash] in task %s at 0x%08lx (cause %lu, address 0x%08lx)%s",
             g_lastCrash.task, (unsigned long)g_lastCrash.pc,
             (unsigned long)g_lastCrash.cause, (unsigned long)g_lastCrash.vaddr,
             g_lastCrash.dumpOlder ? " -- written by other firmware" : "");
    serialSay(b);
    int n = snprintf(b, sizeof b, "[crash] backtrace:");
    for (uint8_t i = 0; i < g_lastCrash.btN; i++)
        n += snprintf(b + n, sizeof b - n, " 0x%08lx", (unsigned long)g_lastCrash.bt[i]);
    serialSay(b);
}
static void printHello() {
    const SerialHello::Info in = { SQW_ENV, FIRMWARE_VERSION, startedHow(), startedBadly() && g_lastCrash.haveDump };
    SerialHello::print(serialSay, in);
}
static void printBootBanner() {
    printHello();
    // In the log whoever is recording it, not only for somebody typing CRASH.
    if (startedBadly()) printCrashFacts();
}
// CRASH: what to copy into a report, and where the whole of it is. The lines
// are enough for most; the file holds pieces of memory, so it says so.
static void printCrashHelp() {
    if (!g_lastCrash.haveDump) { serialSay("No crash to report. The last start was a clean one."); return; }
    serialSay("Copy these lines into a report at");
    serialSay("https://github.com/84n4n4/SquachWatch-CYD/issues");
    char b[120];
    snprintf(b, sizeof b, "[crash] %s %s, started %s", SQW_ENV, FIRMWARE_VERSION, startedHow());
    serialSay(b);
    printCrashFacts();
#if defined(ARDUINO_ARCH_ESP32)
    // Where it is differs from board to board, so it is looked up.
    if (const esp_partition_t* c = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr)) {
        serialSay("If you are asked for the whole crash, this saves it. It can hold private");
        serialSay("things from the board's memory, so don't post that file in public:");
        snprintf(b, sizeof b, "  esptool read_flash 0x%lx 0x%lx crash.bin", (unsigned long)c->address, (unsigned long)c->size);
        serialSay(b);
    }
#endif
}

// ---- Arduino setup / loop ----

// ---- text straight at the panel ----------------------------------------------
// A few screens write at the panel rather than into the frame: the clock's
// message at boot and the calibration-reset prompt.
static inline void pushFrame(int x, int y);
#define PANEL tft
static bool panelTextOk() { return true; }
static void panelShow()   {}

#if SQW_SD_SAVE
// The save back into the store, and a restart to read it. Said on the panel
// itself: it takes a second or two, and the buffer is not drawn meanwhile.
static void loadSaveAndRestart() {
    if (panelTextOk()) {
        PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
        PANEL.setTextFont(1);
        PANEL.setTextSize(1);
        PANEL.setTextColor(Theme::CYAN, Theme::BG);
        const char* m = "PUTTING IT ALL BACK...";
        PANEL.setCursor((tft.width() - PANEL.textWidth(m)) / 2, tft.height() / 2 - 4);
        PANEL.print(m);
        panelShow();
    }
#if defined(ARDUINO_ARCH_ESP32)
    const bool ok = SdSave::load();
    Serial.printf("[save] %s, restarting\n", ok ? "loaded" : "NOT loaded");
    delay(ok ? 600 : 1500);
    esp_restart();
#else
    SdSave::load();
#endif
}
#endif



// Start-up's way out of a bad touch calibration: a finger held anywhere while
// the board starts. It used to be a 1.2 s wait on every start, for something
// almost nobody ever does. Now it is looked for between the other steps -- the
// words stay up the whole time -- and only a finger that is there costs
// anything: still there 0.8 s later, the calibration goes and the board
// starts again, into the five targets.
static void bootHoldCheck() {
    auto down = []() -> bool {
        int16_t a, b;
#if defined(CYD35R)
        return rawReadResistive(a, b);
#else
        return readTouchRaw(a, b);
#endif
    };
    for (const uint32_t t0 = millis(); millis() - t0 < 800; delay(10)) if (!down()) return;
    TouchCal::reset();
#if defined(CYD35R)
    // TouchCal::reset() clears the Fit and the 2.8"-style calibration; this
    // board's old TFT_eSPI blobs live in a namespace of their own, and SKIP
    // would bring them straight back.
    clearTftEspiBlobs();
#endif
    applyBrightness();     // the radios' start may have it turned down
    PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
    PANEL.setTextColor(Theme::AMBER, Theme::BG);
    PANEL.setTextSize(2);
    const char* msg = "CALIBRATION RESET";
    PANEL.setCursor((tft.width() - PANEL.textWidth(msg)) / 2, tft.height() / 2 - 8);
    PANEL.print(msg);
    panelShow();
    delay(1200);
    ESP.restart();
}

void setup() {
#if defined(ARDUINO_ARCH_ESP32)
    g_frameSprite = &frame;
#endif
    // Before anything else can allocate: the breadcrumb has to be read out
    // while it is still the previous life's, not this one's.
    crashReportInit();
    Serial.begin(SERIAL_BAUD);
#if SQW_BOOT_BTN
    pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);   // BOOT: see bootButtonTick()
#endif
    Serial.println();
    printBootBanner();
    FastMem::begin();   // the program chip at 80 MHz, on a board that has passed its own test (fastmem.h)
#if defined(CYD35)
#endif

    // Backlight: GPIO21 on the 2.8", GPIO27 on the others. Not 21 on the
    // capacitive boards, where it is the touch controller's INTERRUPT line.
#if !defined(CYD32C) && !defined(CYD35C)
    pinMode(21, OUTPUT); digitalWrite(21, HIGH);
#endif
    pinMode(27, OUTPUT); digitalWrite(27, HIGH);

    tft.init();


    // Load persisted settings before the first real pixel is drawn, so
    // boot itself already reflects the saved theme/invert choice
    // instead of flashing the defaults for a moment first.
#if SQW_SD_SAVE
    SdSave::early(engine.sd());   // an empty board with a save on its card: the touch setup back first
#endif
    Settings::load();
    Clock::begin();   // after Settings: the zone is applied there, the history here
    tft.setRotation(SCREEN_ROTATION);
    {
        const int sw = tft.width(), sh = tft.height();
        Theme::setLarge((sw < sh ? sw : sh) >= 320);
    }
    // See PANEL_NEEDS_INVERSION's definition up top for why this XORs
    // against a per-board baseline instead of calling invertDisplay()
    // with Settings::inverted() directly.
    tft.invertDisplay(PANEL_NEEDS_INVERSION != Settings::inverted());
    applyColorOrder();
    tft.fillScreen(Theme::BG);

    // Hand the backlight pins above off to LEDC PWM so the settings-menu
    // brightness slider can dim them.
#if !defined(CYD32C) && !defined(CYD35C)
    ledcSetup(BL_CH_ORIG, 5000, 8);
    ledcAttachPin(BL_PIN_ORIG, BL_CH_ORIG);
#endif
    ledcSetup(BL_CH_CAP, 5000, 8);
    ledcAttachPin(BL_PIN_CAP, BL_CH_CAP);
    applyBrightness();
    // The light on the back, and its half-second sweep during the splash.
    StatusLight::begin();
    StatusLight::boot(millis());

#if defined(CYD35)
    // No FULL-screen double buffer on this board — confirmed on real
    // hardware that the 320x480 panel's ~150KB sprite need exceeds the
    // largest contiguous free heap block (~110KB). `canvas`
    // aliases `tft` directly for this build (see its declaration up
    // top) and is what most screens draw into, unbuffered.
    //
    // The CLEAR screen is the exception: it's the most visibly animated
    // (a rate, counts and a clock), so it gets a real half-height
    // sprite (~76KB at 8-bit, comfortably fits) and renders in two
    // bands via setViewport() -- see the AppState::CLEAR case in
    // loop().
    canvas->setTextSize(1);
    frame.setColorDepth(8);
    if (!frame.createSprite(tft.width(), tft.height() / 2)) {
        Serial.println("ERROR: cyd35 half-height frame buffer allocation failed");
        frameBufferOk = false;
    }
    frame.setTextSize(1);
#else
    // 8-bit (palette) mode: 320x240 needs ~75KB instead of ~150KB at
    // 16-bit — the full 16-bit buffer didn't fit in the available
    // contiguous heap on this board.
    frame.setColorDepth(8);
    if (!frame.createSprite(tft.width(), tft.height())) {
        Serial.println("ERROR: frame buffer allocation failed (low memory)");
        frameBufferOk = false;
        canvas = &tft;           // slower, and it flickers, but there is a picture
    }
    frame.setTextSize(1);
#endif

    // Builds a 512-byte lookup table and nothing else; it touches no bus
    // and can go anywhere after the display is up.
    FramePush::begin();

#if defined(CYD35R)
    // The standalone XPT2046_Touchscreen library (own SPIClass, own
    // IRQ pin) produced constant garbage reads and a free-running IRQ
    // here -- not a wrong-pin problem, a second SPI master fighting
    // TFT_eSPI for the same physical bus. So all touch reads
    // go through TFT_eSPI (rawReadFiltered()), which shares the bus properly.
    Serial.println("cyd35 build -- XPT2046 on shared VSPI bus via TFT_eSPI.");
#elif defined(CYD32C) || defined(CYD35C)
    // The GT911, on the CYD's capacitive I2C pins. Raw panel pixels in the
    // panel's own portrait frame, so the five-target calibration maps them
    // onto the screen like any other capacitive CYD.
    usingCapTouch = Gt911::begin();
    Serial.println(usingCapTouch ? "GT911 capacitive touch answered."
                                 : "GT911 did not answer; no touch.");
#else
    // The resistive XPT2046 on its own dedicated SPI bus.
    touchSPI.begin(TOUCH_SCK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
    touch.begin(touchSPI);
    touch.setRotation(0);
#endif

    // Recovery escape hatch: a finger resting ANYWHERE on the glass while the
    // board starts wipes a saved calibration (see bootHoldCheck()). A bad
    // calibration can make touch too inaccurate to reliably re-tap a
    // "recalibrate" button, so this needs no precision at all.
    PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
    PANEL.setTextColor(Theme::AMBER, Theme::BG);
    PANEL.setTextSize(1);
    PANEL.setCursor(4, 4);
    PANEL.print("Hold anywhere now to reset touch calibration...");
    panelShow();
    bootHoldCheck();

    // Touch calibration. Every board gets the five-target calibration once:
    // at first boot, and once more after updating from a firmware that used
    // the old corner calibrations, which were wrong in portrait on the 2.8".
    // A board with a mapping worth
    // keeping is offered SKIP, which keeps it and stops asking.
    //
    // Nobody touching the screen (a board on a desk, powered from USB) is
    // not an answer: the flow times out, boot carries on with the old
    // mapping, and it asks again next boot.
    //
    // Hardware only. The emulators build this file too, and their taps are
    // injected against the compiled-in ranges -- a calibration screen would
    // just sit there waiting for a finger.
    initTouchFit();
#if defined(ESP32)
    if (s_calSource != CalSource::SAVED) {
        Serial.println("Touch: no five-target calibration yet -- running it now.");
        runTouchCalibration();
    }
#endif

    // Seed the PRNG so the digital rain starts in a fresh-looking state
    // on every boot.
    // Analog read on a floating pin is plenty.
    randomSeed(analogRead(34));

    // The backlight goes down while the radios come up, and back to your
    // setting once they are running.
    //
    // WiFi calibrates its RF front end when it starts and Bluetooth does the
    // same a moment later, and together they are the largest current the
    // board ever draws. On top of a full-brightness backlight that was more
    // than a weak USB port could hold: one board
    // browned out at exactly this point on every boot -- three seconds a
    // cycle, forever -- off any supply short of a powered hub. The backlight
    // is the one large load that nobody misses for a second at boot.
    ledcWrite(BL_CH_ORIG, 24);
    ledcWrite(BL_CH_CAP,  24);

    // The black box, before the radios: this boot's record -- with the crash
    // in it when there was one -- then the log as the last boot left it, so
    // nothing live has landed in the log yet.
    if (BlackBox::begin()) {
        BlackBox::BootRecord br;
        memset(&br, 0, sizeof br);
        br.reason = (uint8_t)g_resetReason;
        br.epoch  = Clock::trusted() ? Clock::nowEpoch() : 0;
        if (g_lastCrash.valid) {
            br.flags    |= BlackBox::BOOT_CRUMB;
            br.upSec     = g_lastCrash.uptimeMs / 1000u;
            br.heapFree  = g_lastCrash.heapFree;
            br.heapBlock = g_lastCrash.heapBlock;
            br.screen    = g_lastCrash.screen;
        }
        if (g_lastCrash.haveDump) {
            br.flags |= BlackBox::BOOT_DUMP;
            if (g_lastCrash.dumpOlder) br.flags |= BlackBox::BOOT_DUMP_OLDER;
            br.pc    = g_lastCrash.pc;
            br.cause = g_lastCrash.cause;
            strncpy(br.task, g_lastCrash.task, sizeof br.task - 1);
        }
        BlackBox::noteBoot(br);
    }

    bootHoldCheck();

    engine.init();
    bootHoldCheck();
    Regulars::begin();
    WatchList::begin();   // before the radios: they feed it
    // The trail: where the board has been.
    Places::begin();
    MyAlerts::begin();
    bootHoldCheck();
    PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);   // the last chance is over: its words go
    panelShow();
    applyBrightness();
    BootCount::note();
    enterBoot();
}

// ---- PRIM: what each drawing primitive costs on the real sprite ----
// Every framerate conversation before this was a guess about whether a
// fillCircle is expensive or a gradient is, made without a single number.
// PRIM on the console draws each primitive N times into the frame buffer
// and prints the microseconds per call. The frame it scribbles on is
// repainted on the very next pass, so nothing is visible.
// Off in every normal build, -DPRIM_BENCH puts it back: 5 KB nobody but a
// developer with a serial cable ever runs.
#if defined(ARDUINO_ARCH_ESP32) && defined(PRIM_BENCH)   // the board only: the emulator's sprite has none of this
volatile bool g_benchPrimNow = false;
template <typename F>
static void primTime(const char* name, uint32_t n, F body) {
    const uint32_t t0 = micros();
    for (uint32_t i = 0; i < n; i++) body(i);
    const uint32_t us = micros() - t0;
    Serial.printf("[prim] %-28s %6lu.%02lu us/call  (%lu x)\n", name,
                  (unsigned long)(us / n), (unsigned long)((us * 100UL / n) % 100), (unsigned long)n);
}
static void runPrimBench() {
    if (!frameBufferOk) { Serial.println("[prim] no frame buffer"); return; }
    FastSprite& f = frame;
    const int w = f.width(), h = f.height();
    volatile uint32_t sink = 0;
    Serial.printf("[prim] sprite %dx%d, 8-bit\n", w, h);
    primTime("drawFastHLine 320",   2000, [&](uint32_t i){ f.drawFastHLine(0, (int)(i & 127), w, (uint16_t)i); });
    primTime("drawFastVLine 200",   2000, [&](uint32_t i){ f.drawFastVLine((int)(i & 255), 0, 200, (uint16_t)i); });
    primTime("fillRect 20x20",      2000, [&](uint32_t i){ f.fillRect((int)(i & 255), (int)((i >> 2) & 127), 20, 20, (uint16_t)i); });
    primTime("fillRect full screen",  20, [&](uint32_t i){ f.fillRect(0, 0, w, h, (uint16_t)i); });
    primTime("drawPixel",          20000, [&](uint32_t i){ f.drawPixel((int)(i & 255), (int)((i >> 4) & 127), (uint16_t)i); });
    primTime("drawLine 100x60",     1000, [&](uint32_t i){ f.drawLine((int)(i & 127), 0, (int)(i & 127) + 100, 60, (uint16_t)i); });
    primTime("fillCircle r10",      1000, [&](uint32_t i){ f.fillCircle(20 + (int)(i & 255), 20 + (int)((i >> 2) & 127), 10, (uint16_t)i); });
    primTime("fillCircle r30",       300, [&](uint32_t i){ f.fillCircle(40 + (int)(i & 127), 40 + (int)((i >> 1) & 127), 30, (uint16_t)i); });
    primTime("fillRoundRect 30x20 r5",1000,[&](uint32_t i){ f.fillRoundRect((int)(i & 255), (int)((i >> 2) & 127), 30, 20, 5, (uint16_t)i); });
    primTime("fillEllipse 12x8",    1000, [&](uint32_t i){ f.fillEllipse(20 + (int)(i & 255), 20 + (int)((i >> 2) & 127), 12, 8, (uint16_t)i); });
    primTime("fillTriangle 30x20",  1000, [&](uint32_t i){ int x = (int)(i & 255), y = (int)((i >> 2) & 127); f.fillTriangle(x, y + 20, x + 15, y, x + 30, y + 20, (uint16_t)i); });
    f.setTextSize(1); f.setTextColor(Theme::CYAN, Theme::BG);
    primTime("print 11 chars size 1", 300, [&](uint32_t i){ f.setCursor((int)(i & 127), (int)((i >> 1) & 127)); f.print("HELLO WORLD"); });
    f.setTextSize(2);
    primTime("print 11 chars size 2", 300, [&](uint32_t i){ f.setCursor((int)(i & 63), (int)((i >> 1) & 127)); f.print("HELLO WORLD"); });
    f.setTextSize(1);
    f.setTextFont(2);
    primTime("print 11 chars font 2",  300, [&](uint32_t i){ f.setCursor((int)(i & 127), (int)((i >> 1) & 127)); f.print("HELLO WORLD"); });
    f.setTextFont(1);
    primTime("Bangers NEARBY LG",      50, [&](uint32_t i){ Theme::drawBangersText(f, 40, 60, "NEARBY", Theme::AMBER, Theme::BangersSize::LG); });
    primTime("Bangers NEARBY MD",      50, [&](uint32_t i){ Theme::drawBangersText(f, 40, 60, "NEARBY", Theme::AMBER, Theme::BangersSize::MD); });
    primTime("Theme::blend",        20000, [&](uint32_t i){ sink += Theme::blend((uint16_t)i, (uint16_t)(i * 3), (uint16_t)(i & 255)); });
    primTime("color565",            20000, [&](uint32_t i){ sink += f.color565((uint8_t)i, (uint8_t)(i >> 2), (uint8_t)(i >> 4)); });
    primTime("sinf",                20000, [&](uint32_t i){ sink += (uint32_t)(sinf((float)i * 0.01f) * 100.0f); });
    primTime("float mul+add",       20000, [&](uint32_t i){ sink += (uint32_t)((float)i * 1.7f + 3.2f); });
    primTime("int mul+add",         20000, [&](uint32_t i){ sink += i * 17u + 3u; });
    // The library's own versions of the four the sprite subclass takes over,
    // so the gain is on the record next to the cost. And then the proof.
    primTime("drawPixel (library)",  20000, [&](uint32_t i){ f.basePixel((int)(i & 255), (int)((i >> 4) & 127), (uint16_t)i); });
    primTime("drawFastVLine 200 (library)", 2000, [&](uint32_t i){ f.baseVLine((int)(i & 255), 0, 200, (uint16_t)i); });
    primTime("drawLine 100x60 (library)",   1000, [&](uint32_t i){ f.baseLine((int)(i & 127), 0, (int)(i & 127) + 100, 60, (uint16_t)i); });
    primTime("11 chars size 1 (library)",    300, [&](uint32_t i){ for (int k = 0; k < 11; k++) f.baseChar((int)(i & 127) + k * 6, (int)((i >> 1) & 127), (uint16_t)('A' + k), Theme::CYAN, Theme::BG, 1); });
    primTime("11 chars size 1 (fast)",       300, [&](uint32_t i){ for (int k = 0; k < 11; k++) f.drawChar((int)(i & 127) + k * 6, (int)((i >> 1) & 127), (uint16_t)('A' + k), Theme::CYAN, Theme::BG, 1); });
    primTime("11 chars size 2 (library)",    300, [&](uint32_t i){ for (int k = 0; k < 11; k++) f.baseChar((int)(i & 63) + k * 12, (int)((i >> 1) & 127), (uint16_t)('A' + k), Theme::CYAN, Theme::BG, 2); });
    primTime("11 chars size 2 (fast)",       300, [&](uint32_t i){ for (int k = 0; k < 11; k++) f.drawChar((int)(i & 63) + k * 12, (int)((i >> 1) & 127), (uint16_t)('A' + k), Theme::CYAN, Theme::BG, 2); });
    const int bad = f.selfCheck(Serial);
    Serial.printf("[check] %s\n", bad == 0 ? "every fast path is pixel-identical to the library" : "FAST PATHS DIFFER -- do not ship");
    primTime("index arithmetic only",20000, [&](uint32_t i){ sink += (uint32_t)((int)(i & 255) + (int)((i >> 4) & 127)); });
    Serial.printf("[prim] done (%lu)\n", (unsigned long)sink);
}
#endif

// ---- Frame timing ----
// Wall-clock cost of the two things that actually set the frame rate:
// pushing the sprite over SPI, and everything else put together. Both
// are exponentially smoothed (1/8 per frame) because the raw per-frame
// numbers jitter by several ms and are unreadable on a live screen.
//
// The push is the interesting one: it's a fixed 153,600 bytes at
// 16bpp, so it costs whatever SPI_FREQUENCY says it costs and nothing
// else in the firmware can move it. At 40MHz that's ~30.7ms, which is
// most of a frame -- reading the real number here is the only way to
// tell whether a change to that clock did what the arithmetic claims.
static uint32_t s_pushUsAvg  = 0;
static uint32_t s_frameUsAvg = 0;
static uint32_t s_loopsSinceSay = 0;
static uint32_t s_pushAccumUs = 0;   // summed within a frame: cyd35 pushes twice
#if defined(CYD35)
static uint32_t s_bandUs[2] = {0, 0};      // measurement: the 3.5"'s two draw passes
#endif

static inline void pushFrame(int x, int y) {
    // A backlight at 0 (POCKET MODE on the BOOT-button boards) shows nothing: the 15-30 ms push of a
    // frame nobody can see is battery and loop time the radios could have.
    // The panel keeps the last frame it was sent, so the first push after
    // the light comes back is a full one (the row record is stale by then).
    {
        static bool skipped = false;
        if (s_screenOff) { skipped = true; return; }
        if (skipped) { skipped = false; FramePush::invalidate(); }
    }
    uint32_t t0 = micros();
    // The overlapped push converts the next 64 bytes while the previous 64
    // are on the wire, instead of spinning -- see frame_push.h. It declines
    // rather than half-draws, and the ordinary push is what it declines to;
    // both leave the frame fully on the panel before the clock below stops,
    // so DIAGNOSTICS and the [frame] line measure the same thing either way.
    // The buffer and its REAL size: with a viewport set the sprite reports the
    // viewport's size, not the buffer's, and cyd35 pushes through one.
    if (frame.getColorDepth() != 8 ||
        !FramePush::push(tft, frame.buf(), frame.bufW(), frame.bufH(), x, y)) {
        frame.pushSprite(x, y);
        FramePush::invalidate();   // the panel now holds something push() did not record
    }
    s_pushAccumUs += micros() - t0;
}

// Draw a whole screen the way the 3.5" has to: into the half-height sprite
// twice, once for each band, and push each band as it is finished.
//
// Every screen except the main one, boot and the alerts has always drawn
// STRAIGHT AT THE PANEL on that board -- canvas points at tft there, because
// the sprite is only half a screen -- so you watch each rectangle and each
// line land, one at a time. That is the flicker. It also means a menu, which
// does not change from one frame to the next, is re-sent to the panel in full
// forever: on every other board it goes through the sprite, the row hashes
// all match and it sends nothing at all.
//
// `draw` is called once per band and handed the sprite and an `advance` flag,
// false on the second pass, for anything that steps on its own clock. A
// screen has to be safe to draw twice with the same `now` to come through
// here: no random(), no state that moves by the call rather than by the
// clock. The UI screens use no random() at all, and the two things that do
// move by the call -- the animated background and the mascot -- both already
// take the flag, because the main screen needed exactly this.
//
// Everywhere else this is one call on the full-screen sprite, which is what
// those boards already did, and loop()'s own push at the end still ships it.
template <typename F>
static inline void drawTwoBand(F&& draw) {
#if defined(CYD35)
    if (frameBufferOk) {
        const int halfH = tft.height() / 2;
        // The sprite is cleared before each band. It is ONE half-height
        // buffer used for both, so whatever a screen does not repaint is the
        // OTHER band's picture, and it showed: a screen that fills its
        // background once in its Init and then draws rows over it (the
        // diary) had the top half's leftovers under the bottom half, which
        // read as the screen drawn twice (issue #25). Every Init fills with
        // Theme::BG, so that is what an unpainted pixel should be.
        DrawBand::set(0, halfH);
        frame.setViewport(0, 0, tft.width(), tft.height(), true);
        frame.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
        draw((TFT_eSPI&)frame, true);
        pushFrame(0, 0);
        DrawBand::set(halfH, tft.height());
        frame.setViewport(0, -halfH, tft.width(), tft.height(), true);
        frame.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
        draw((TFT_eSPI&)frame, false);
        pushFrame(0, halfH);
        DrawBand::all();
        frame.resetViewport();
        return;
    }
#endif
    draw(*canvas, true);
}


static inline uint32_t emaUpdate(uint32_t avg, uint32_t sample) {
    return avg ? avg + ((int32_t)sample - (int32_t)avg) / 8 : sample;
}

// The frame time of the last screen worth timing, for DIAGNOSTICS: the whole
// frame (drawing, push and everything else in the loop), not the backdrop
// alone, and not the menu the reading is taken from. Its own average, begun
// afresh on each such screen once it has settled, so none of the screen
// before it is mixed in.
static const uint32_t TIMED_AFTER_MS = 220;
static const char* timedScreenName(AppState s) {
    switch (s) {
        case AppState::CLEAR:       return "MAIN";
        case AppState::LOG:         return "LOG";
        case AppState::RAWSCAN:     return "SCAN";
        case AppState::HUNT:        return "HUNT";
        case AppState::ALERT:       return "ALERT";
        default:                    return nullptr;
    }
}
static const char* s_lastScreenName = nullptr;
static uint32_t    s_lastScreenUs   = 0;
static uint32_t    s_lastScreenAt   = 0;     // transitionStart of the screen being timed

#if SQW_BOOT_BTN
// BOOT, polled every pass: a press turns the screen off, or back on, when it
// is let go. 30 ms of contact before it counts.
static void bootButtonTick(uint32_t now) {
    static bool was = false, armed = false;
    static uint32_t downAt = 0;
    const bool down = digitalRead(BOOT_BUTTON_PIN) == LOW;
    // A press that was already down when the firmware started is not a
    // press. Counted, it put the screen into POCKET MODE the moment it came
    // on. Nothing counts until the first release.
    if (!down) armed = true;
    if (!armed) { was = down; return; }
    if (down && !was) downAt = now;
    if (!down && was && now - downAt >= 30) {
        Serial.println("[button] press");
        pocketPress(now);
    }
    was = down;
}
#endif

// ---- the home screen at rest ------------------------------------------------
// The home screen is text and numbers: once nobody has touched it for a few
// seconds it redraws four times a second, and twice after half a minute, with
// the CPU at 80 MHz. The radios lose nothing: the loop's radio work runs every
// 20 ms through the wait (restWait), as it does at full speed. A touch, the
// BOOT button or a new catch ends the rest at once.
static const uint32_t HOME_REST_AFTER_MS = 3000;
static const uint32_t HOME_SLOWER_AFTER_MS = 30000;
static uint32_t       s_wokeAt = 0;   // an input ended the last rest

static void restSet(bool on) {
    if (on == s_resting) return;
    s_resting = on;
    applyCpuClock();
    Serial.printf("[rest] %s (CPU %u MHz)\n", on ? "resting" : "awake", (unsigned)s_cpuMhzApplied);
}

// The frame budget at rest, in microseconds; 0 while nothing rests.
//
// A dark screen (POCKET MODE): ten passes a second, enough to raise a card
// and work the clocks, and the slow CPU clock. Lit, a page that only lists
// things redraws twenty times a second from two seconds after the last touch.
static const uint32_t STILL_REST_AFTER_MS = 2000;
static uint32_t restBudgetUs(uint32_t now, uint32_t idleMs) {
    if (s_screenOff) {
        restSet(state != AppState::BOOT);
        return 100000UL;
    }
    if (readingScreen() && idleMs > STILL_REST_AFTER_MS) { restSet(false); return 50000UL; }
    const bool rest = state == AppState::CLEAR &&
                      idleMs > HOME_REST_AFTER_MS &&
                      (int32_t)(now - transitionStart) > (int32_t)HOME_REST_AFTER_MS &&   // a screen opened this pass is newer than now
                      now - s_wokeAt > 1000 &&
                      !Theme::toastUp(now);
    restSet(rest);
    if (!rest) return 0;
    return idleMs > HOME_SLOWER_AFTER_MS ? 500000UL : 250000UL;
}

// The wait of everything that rests: a dark screen, a still one, the home
// screen. The radio work runs every 20 ms through it, and a catch, a finger, a key or the BOOT button ends it. As a plain
// delay() it left the WiFi queue's seven places to overflow, and lost a tap
// or a press that began and ended inside it.
static void restWait(uint32_t ms) {
    const uint32_t until = millis() + ms;
    const uint32_t seq = engine.latestSeq();
    for (;;) {
        const int32_t left = (int32_t)(until - millis());
        if (left <= 0) return;
        delay(left > 20 ? 20 : (uint32_t)left);
        engine.loop();   // the WiFi queue holds 8 frames; the hop keeps its own clock
        // A catch: draw it now. The clock stays where it is -- in a busy room
        // catches come every second, and the clock is not switched that often.
        if (engine.latestSeq() != seq) return;
        bool input = false;
        int16_t a, b;
        if (readTouchRaw(a, b)) input = true;
#if defined(ESP32) && SQW_BOOT_BTN
        if (digitalRead(BOOT_BUTTON_PIN) == LOW) input = true;
#endif
        if (input) break;
    }
    // A finger, a key or the ball: full speed for it, and no rest again for a
    // second even if the loop never counts it as a touch (a light brush), so
    // the clock is not switched every frame.
    s_wokeAt = millis();
    restSet(false);
}


// A list that is dragged to scroll and acts on a tap: true once, when a touch
// that never moved lets go, with where it was in s_listTapX/Y. One screen is
// up at a time, so one set of state does for them all.
static int s_listTapX = 0, s_listTapY = 0;
static bool listTap(bool valid, bool down, bool up, int x, int y, void (*scroll)(int)) {
    static bool active = false, moved = false;
    static int  lastY = 0;
    if (down) { active = true; moved = false; s_listTapX = x; s_listTapY = lastY = y; }
    if (valid && active && abs(y - lastY) > 10) { moved = true; scroll(y > lastY ? -1 : 1); lastY = y; }
    if (!up || !active) return false;
    active = false;
    return !moved;
}


void loop() {
    // Cheap and unconditional: available() is a register read, and this
    // is the only way in for the one serial command the firmware takes.
    Clock::pollSerial();
#if SQW_SD_SAVE
    if (state != AppState::SAVE_ASK && uiSettingsConfirmRow() != SettingsRow::SD_LOAD) SdSave::done();   // the question went away unanswered
    { static AppState was = AppState::BOOT; if (was == AppState::SETTINGS && state != was) SdSave::soon(); was = state; }
    SdSave::tick(millis(), state != AppState::BOOT && state != AppState::SAVE_ASK);
#endif
#if SQW_BOOT_BTN
    bootButtonTick(millis());
    // SCREEN on the console: says whether the screen is dark and
    // why, and lights it -- for a board on the bench that went dark and
    // nobody is sure which switch did it.
    if (g_consoleScreen) {
        g_consoleScreen = false;
        Serial.printf("[screen] pocket mode %d, dark %d -> lit\n", (int)s_crownDark, (int)s_screenOff);
        s_crownDark = false;
        if (s_screenOff) { s_screenOff = false; applyBrightness(); }
        lastTouch = millis();
    }
#endif
    uint32_t frameStartUs = micros();
    s_loopsSinceSay++;   // the real loop rate, pacing delays included; on the [frame] line
    FrameProf::begin();
    s_pushAccumUs = 0;
    FramePush::newFrame();
    uint32_t now = millis();
    // A board left on the LOG or in a menu asked nobody about new catches. A
    // serious one takes the screen there too, once the buttons have been left
    // alone for ten seconds: never under a finger, and never over something
    // being typed, hunted, scanned or installed (it waits for those).
    // SCAN's results and a watched device's card wait behind it, and come back
    // when it closes.
    {
        const bool over = state == AppState::RAWSCAN ? !engine.detectionPaused()
                        : state == AppState::ALERT && s_alertWatch && !s_infoPending && !uiAlertSnoozePicking() && !uiAlertIgnoredUp();
        const Detection* owed = engine.owedAlert();   // police gear waits only for the finger to be gone
        if (owed && (over || readingScreen()) &&   // a minute at most, and all but police gear can wait it out
            (int32_t)(now - lastTouch) > (int32_t)(over || MustHear::police(owed->type, owed->conf) ? 2500 : OWED_IDLE_MS)) {
            const Detection* d = freshCatch(now);
            if (d && d->owed && alertMayInterrupt(*d)) enterAlertOver(*d, over || state == AppState::LOG || state == AppState::SETTINGS ? state : AppState::CLEAR);
        }
    }
    awayTick(now);
    // The breather's end: the toast for whatever it held, on the main screen
    // only (a card or a menu opened meanwhile leaves it for later).
    if (s_breatherUntil && !alertBreathing(now) && state == AppState::CLEAR) {
        s_breatherUntil = 0;
        alertHeldToast();
    }
    Clock::tick(now);   // the note to self, when it is due
#if defined(ARDUINO_ARCH_ESP32) && defined(PRIM_BENCH)
    if (g_benchPrimNow) { g_benchPrimNow = false; runPrimBench(); }
#endif
    Regulars::tick(now);

    TouchPoint tp = pollTouch();
    // True only on the exact frame a touch begins/ends -- unlike
    // TOUCH_DEBOUNCE_MS below (a cooldown timer that still re-fires on a
    // long-held finger once the cooldown elapses), these compare this
    // frame's tp.valid against last frame's, so they each fire exactly
    // once per physical press no matter how long it's held.
    bool touchJustDown = tp.valid && !prevTouchValid;
    bool touchJustUp    = !tp.valid && prevTouchValid;

    // A tap on a dark screen does nothing. Without this, feeling
    // for the device in the dark cycles a background or opens a menu on the
    // way, because every screen's own handlers see that first touch as a real
    // press. Swallowed for the whole gesture, not just the frame it lands on,
    // so a wake tap that turns into a drag cannot scroll a list either.
    //
    // Nor does it light the screen: only the button does (POCKET MODE).
    static bool s_swallowTouch = false;
    if (s_screenOff && touchJustDown) {
        s_swallowTouch = true;
        lastTouch = now;
    }
    // One press, one action. Many handlers fire while the finger is down and
    // again every TOUCH_DEBOUNCE_MS it stays there, so a slow press on the
    // gear opened Settings, closed it and opened it again; SCAN opened its
    // picker and the same finger then started a Bluetooth scan. Whatever
    // changes the screen -- the state, the Settings page, the SCAN picker
    // -- the finger that did it is spent until it lifts.
    {
        const uint32_t sig = ((uint32_t)state << 16)
                           | ((uint32_t)(state == AppState::SETTINGS ? settingsPlace() : 0xFF) << 8)
                           | ((uint32_t)s_scanPickerOpen << 4);
        static uint32_t s_screenSig = sig;
        // Where a trip out of Settings stands: leaving it for one of its
        // screens starts one, reaching home ends it.
        static AppState s_prevState = state;
        if (state != s_prevState) {
            if (s_prevState == AppState::SETTINGS) s_settingsTrip = true;
            if (state == AppState::CLEAR) s_settingsTrip = false;
            s_prevState = state;
        }
        if (sig != s_screenSig) {
            s_screenSig = sig;
            if (tp.valid && !touchJustDown) s_swallowTouch = true;
        }
    }
    if (!tp.valid) s_swallowTouch = false;
    if (s_swallowTouch) {
        tp.valid = false;
        touchJustDown = false;
        touchJustUp = false;
    }
    Theme::setFinger(tp.valid ? tp.x : -1, tp.valid ? tp.y : -1);   // the button under it lights up
    engine.setHuntFocus(state == AppState::HUNT);
    engine.loop();
    if (state != AppState::LOG) uiLogLeave();
    floodTick();   // nothing outside a FLOOD_BENCH build
    // The heap at the first pass of loop(), for DIAGNOSTICS' BOOT line.
    static uint32_t s_loopHeapFree = 0, s_loopHeapLargest = 0;
    if (!s_loopHeapFree) {
        s_loopHeapFree    = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        s_loopHeapLargest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
        Serial.printf("[boot] heap at the first loop: %lu free, %lu largest\n",
                      (unsigned long)s_loopHeapFree, (unsigned long)s_loopHeapLargest);
    }
    crashCrumbTick(now, engine.lifetimeTotal(), (uint8_t)state);
    FastMem::tick(now);

    if (g_consoleHello) {
        const uint8_t k = g_consoleHello; g_consoleHello = 0;
        if (k == 1) printHello(); else printCrashHelp();
    }
#if defined(ESP32)   // hardware only: the emulators build this too
    // ADC: every input-only analog pin the CYDs leave free, in millivolts,
    // averaged over 16 reads. A battery divider shows up as about half the
    // cell's voltage, and moves when the cell is unplugged.
    if (g_consoleAdc) {
        g_consoleAdc = false;
        const uint8_t pins[] = { 34, 35, 36, 39 };
        char line[96]; int n = snprintf(line, sizeof line, "[adc]");
        for (uint8_t p : pins) {
            uint32_t mv = 0;
            for (int k = 0; k < 16; k++) mv += analogReadMilliVolts(p);
            n += snprintf(line + n, sizeof line - n, "  GPIO%u %lu mV", p, (unsigned long)(mv / 16));
        }
        Serial.println(line);
    }
    // PINS: the digital level of every pin a button could be on, for finding
    // one by pressing it. GPIO22 is the only spare the CYDs never configure,
    // so it gets a pull-up here; the rest are read as they stand.
    if (g_consolePins) {
        g_consolePins = false;
        static bool once = false;
        if (!once) { once = true; pinMode(22, INPUT_PULLUP); }
        const uint8_t pins[] = { 0, 22, 5, 18, 19, 23, 26, 35, 36, 39 };
        char line[120]; int n = snprintf(line, sizeof line, "[pins]");
        for (uint8_t p : pins) n += snprintf(line + n, sizeof line - n, " %u=%d", p, digitalRead(p));
        Serial.println(line);
    }
    // I2C: what answers on the touch bus. A power chip with a button and a
    // fuel gauge (an IP5306 at 0x75, say) would show up beside the touch chip.
    if (g_consoleI2c) {
        g_consoleI2c = false;
        char line[160]; int n = snprintf(line, sizeof line, "[i2c]");
        for (uint8_t a = 8; a < 120; a++) {
            Wire.beginTransmission(a);
            if (Wire.endTransmission() == 0 && n < (int)sizeof line - 8) n += snprintf(line + n, sizeof line - n, " 0x%02X", a);
        }
        Serial.println(line);
    }
#endif
    if (g_consoleInvert) {
        g_consoleInvert = false;
        Settings::toggleInvert();
        tft.invertDisplay(PANEL_NEEDS_INVERSION != Settings::inverted());
        Serial.printf("[console] invert setting %s (panel baseline %s)\n", Settings::inverted() ? "ON" : "OFF",
                      PANEL_NEEDS_INVERSION ? "inverted" : "normal");
    }
    // WATCHTEST: put the newest device in the log on the watch list and count
    // this as its first hit, so its alert card comes up at the next
    // home-screen tick and then fills in from its real signal. Live Bluetooth
    // first, then live WiFi, then anything the black box brought back. It is a
    // real watch: STOP WATCH on the card ends it.
    if (g_consoleWatchTest) {
        g_consoleWatchTest = false;
        const Detection* pick = nullptr;
        for (uint8_t pass = 0; pass < 3 && !pick; pass++)
            for (uint8_t i = 0; i < engine.logCount() && !pick; i++) {
                const Detection* d = engine.logAt(i);
                if (!d) continue;
                const bool ble = d->channel == 0;
                if (pass == 2 || (!d->restored && (pass == 0) == ble)) pick = d;
            }
        if (!pick) {
            Serial.println("[watch] test: the log is empty; wait for a detection");
        } else {
            const bool ble = pick->channel == 0;
            const char* label = pick->name[0] ? pick->name : Plain::shortName(*pick);
            if (!(ble ? engine.watchBle(pick->mac, label, pick->type) : engine.watchWifi(pick->mac, label, pick->type)))
                Serial.println("[watch] test: the watch list is full");
            engine.forceWatchHit(pick->mac, ble, pick->rssi);
            Serial.printf("[watch] test: watching %s (%s over %s, %d dBm%s); the alert shows on the home screen\n",
                          engine.watchLabel(), detectionTypeName(pick->type), ble ? "Bluetooth" : "WiFi",
                          (int)pick->rssi, pick->restored ? ", from before this boot" : "");
        }
    }
    // Settings button lives in the title bar's top-left corner, shown
    // on the screens with a title bar. Tapping it while
    // already on the SETTINGS screen backs out to CLEAR instead of
    // re-entering itself, the same toggle-off feel as the LOG button. From
    // DETECTION_FILTER (only reachable from SETTINGS' own rows) it backs out
    // to SETTINGS instead, matching where it was entered from: its own taps
    // are all claimed by row toggles.
    if (tp.valid &&
        (state == AppState::CLEAR || state == AppState::LOG ||
                      state == AppState::SETTINGS ||
                      state == AppState::RAWSCAN || state == AppState::DETECTION_FILTER ||
                      state == AppState::STATUS_LIGHT) &&
        Theme::settingsButtonHit(tp.x, tp.y) && !cornerClaimed(tp.x, tp.y) &&
        // ...but not where the watch/hunt pill is sitting. The gear's tap box
        // is 55x50, much larger than its 28px glyph, so it reaches into the
        // title bar's middle where the pill lives. The pill is only ever drawn
        // while a target is set, so this gives up nothing the rest of the time.
        !(state == AppState::CLEAR && uiClearWatchPillHit(tp.x, tp.y)) &&
        (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
        lastTouch = now;
        if (state == AppState::STATUS_LIGHT || state == AppState::DETECTION_FILTER) enterSettings();
        else if (state == AppState::SETTINGS) {
            // The gear on a sub-page goes back up a level, the way it does
            // from every other screen Settings opens.
            if (uiSettingsGridBack()) enterClear();
        }
        else {
            // Leaving RAWSCAN via the settings icon, same as BACK does
            // -- otherwise the raw scan (and the continuous detection
            // scan it's pausing) would just sit there indefinitely
            // while the user is off in Settings.
            if (onRawScanScreen()) engine.stopRawScan();
            enterSettings();
        }
    }

    // Long-press the middle of the title bar (between the settings and
    // BOTTOM centre now, not the title bar -- the bar is gone. A 1.5 second
    // hold on the middle of the button bar on CLEAR recalibrates touch. (Not on
    // LOG, where holding the button there turns page after page.)
    //
    // It lands where SCAN and LOG meet; neither has a hold of its own.
    //
    // Still no confirmation panel. This is the way back when touch is
    // already too far out to hit a button, which is exactly when a CONFIRM
    // button would be the thing standing between you and a working screen.
    //
    // Honest trade against what it replaces: the old target was a 220x20
    // strip and this is a third of the bar, so the escape hatch is less than
    // half the size. It is also one somebody might actually find.
    static uint32_t calHoldStart = 0;
    const int calW = tft.width(), calH = tft.height();
    bool overBottomMid = tp.valid && tp.x >= calW / 3 && tp.x < (calW * 2) / 3
                         && tp.y >= calH - 34;
    if (state == AppState::CLEAR && overBottomMid) {
        if (calHoldStart == 0) calHoldStart = now;
        else if (now - calHoldStart > 1500) {
            calHoldStart = 0;
            lastTouch = now;
            // Swallow the rest of this gesture, or the finger coming off
            // the button acts the moment calibration finishes. Same
            // whole-gesture swallow the dim-wake tap uses above.
            s_swallowTouch = true;
            runTouchCalibration();
            enterClear();
        }
    } else {
        calHoldStart = 0;
    }

    FrameProf::lap(FrameProf::PRE);
    const AppState drawnState = state;
    const uint32_t drawnAt    = transitionStart;
    switch (state) {
        case AppState::BOOT: {
#if defined(CYD35)
            if (frameBufferOk) {
                // Same two-pass half-height `frame` trick CLEAR uses --
                // reuses that same already-allocated sprite (see its
                // setup() comment) rather than needing a second
                // allocation, since BOOT/CLEAR/ALERT are never on
                // screen at the same time.
                int halfH = tft.height() / 2;
                frame.setViewport(0, 0, tft.width(), tft.height(), true);
                uiBootTick(frame, now);
                pushFrame(0, 0);
                frame.setViewport(0, -halfH, tft.width(), tft.height(), true);
                uiBootTick(frame, now);
                pushFrame(0, halfH);
                frame.resetViewport();
            } else {
                uiBootTick(tft, now);
            }
#else
                uiBootTick(*canvas, now);
                if (crashCardWanted()) drawCrashCard(*canvas);
#endif
            const bool leave = uiBootDone(bootStart, crashCardWanted() ? 9000 : 3000);
            if (leave) {
                // First-ever boot only -- the page that says where
                // everything is comes after its DONE button.
#if SQW_SD_SAVE
                if (SdSave::wantAsk()) { state = AppState::SAVE_ASK; transitionStart = millis(); lastTouch = now; }
                else
#endif
                if (!Settings::colorChecked())    enterColorCheck(false);
                else                              enterClear();
            }
            break;
        }
#if SQW_SD_SAVE
        case AppState::SAVE_ASK: {
            // An empty board, and a save on its card. Nothing is written over
            // until this is answered (sd_save.h).
            const Ask::Q& q = SdSave::question(false);
            drawTwoBand([&](TFT_eSPI& t, bool) { t.fillRect(0, 0, t.width(), t.height(), Theme::BG); Ask::draw(t, q); });
            const Ask::Tap a = touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS ? Ask::hit(tp.x, tp.y, true) : Ask::Tap::NONE;
            // Nobody there: a board that starts by itself in a car has to get on
            // with its job. Nothing is saved over, and the next start asks again.
            const bool alone = a == Ask::Tap::NONE && now - transitionStart > 90000;
            if (a == Ask::Tap::NONE && !alone) break;
            lastTouch = now;
            if (a == Ask::Tap::NO) loadSaveAndRestart();   // the lit one, BRING IT BACK
            if (alone) SdSave::done(); else SdSave::decline();
            if (!Settings::colorChecked()) enterColorCheck(false);
            else                           enterClear();
            break;
        }
#endif
        case AppState::CLEAR: {
#if defined(CYD35)
            if (frameBufferOk) {
                // Two passes through the half-height `frame` sprite
                // instead of one direct-to-tft pass -- see the setup()
                // comment by its creation.
                int halfH = tft.height() / 2;
                uint32_t tBand = micros();
                // The rows each pass can actually paint. Drawing that lands
                // entirely outside them is declined a block at a time rather
                // than clipped a pixel at a time -- see draw_band.h.
                DrawBand::set(0, halfH);
                frame.setViewport(0, 0, tft.width(), tft.height(), true);
                uiClearTick(frame, now, engine, s_scanPickerOpen);
                s_bandUs[0] = micros() - tBand;
                pushFrame(0, 0);
                tBand = micros();
                DrawBand::set(halfH, tft.height());
                frame.setViewport(0, -halfH, tft.width(), tft.height(), true);
                uiClearTick(frame, now, engine, s_scanPickerOpen);
                s_bandUs[1] = micros() - tBand;
                pushFrame(0, halfH);
                DrawBand::all();
                frame.resetViewport();
            } else {
                // No memory for `frame` at boot -- same direct-to-tft
                // path this board already uses for every other screen.
                uiClearTick(tft, now, engine, s_scanPickerOpen);
            }
#else
            uiClearTick(*canvas, now, engine, s_scanPickerOpen);
#endif
            FrameProf::lap(FrameProf::CHROME);
            // Toasts on the main screen too. They were only drawn on LOG and
            // NEARBY, so SNOOZED and READ, both raised on the way here or while
            // here, went unseen.
            Theme::drawToast(*canvas, now);
            // The clock is set and no zone was ever picked: the card, over
            // everything, until THIS IS RIGHT. A tap on it is the card's; a
            // tap beside it is the main screen's.
            if (uiZoneCardWanted()) {
                uiZoneCardDraw(*canvas, now);
                if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                    const ZoneHit zh = uiZoneCardHit(tp.x, tp.y, tft.width(), tft.height());
                    if (zh != ZoneHit::NONE) {
                        lastTouch = now;
                        if      (zh == ZoneHit::PREV) Settings::stepTimeZone(-1);
                        else if (zh == ZoneHit::NEXT) Settings::stepTimeZone(1);
                        else if (zh == ZoneHit::OK)   Settings::markTimeZoneChosen();
                        break;
                    }
                }
            }
            // Check for new detection — gated by the settings-menu
            // confidence filter (LOW_CONF/default = no filtering, every
            // match still interrupts with the ALERT screen).
            // A watched target coming back takes priority over a
            // routine signature-match alert -- it's not filtered by
            // the confidence setting either, since it isn't a
            // signature guess at all, it's the exact thing the user
            // explicitly asked to be told about.
            const Detection* latest = freshCatch(now);
            if (takeWatch()) {
                enterWatchCard();
            } else {
                if (latest &&
                    // This sighting's grade, not the type's -- which is what
                    // finally makes ALERT FILTER mean something. Set it to
                    // High and an ESP32 probe request matching a
                    // module-vendor OUI stays in the log without taking over
                    // the screen.
                    latest->conf >= Settings::minConfidence() &&
                    // Your own AirTag and your own doorbell are true
                    // positives every single time, and a detector that
                    // shouts about them constantly is one you stop reading.
                    // Only the ALERT is suppressed -- the detection is
                    // still counted and still written to the LOG above, so
                    // the device stays visible and un-ignorable.
                    !IgnoreList::silenced(latest->mac) &&
                    alertMayInterrupt(*latest)) {
                    enterAlert(*latest);
                }
            }
            ButtonId barBtn = tp.valid ? Theme::hitTestButtonBar(tp.x, tp.y, tft.width(), tft.height(),
                                                                          s_scanPickerOpen ? Theme::ButtonBarMode::SCAN_PICKER : Theme::ButtonBarMode::MAIN) : ButtonId::NONE;

            // The button bar, tracked across frames from the moment a touch
            // lands on it until the finger lifts.
            static bool     barAim     = false;
            static ButtonId barAimAt   = ButtonId::NONE;
            static uint32_t barAimFrom = 0;

            if (touchJustDown) {
                barAim       = false;
                barAimFrom   = now;
            }

            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                uiClearWatchPillHit(tp.x, tp.y)) {
                // The watch/hunt pill. With a watch set it opens the watch
                // list. With only a hunt it opens HUNT MODE, whose STOP HUNT
                // is the way out.
                lastTouch = now;
                if (!engine.watching() &&
                    engine.huntKind()  != DetectionEngine::WatchKind::NONE) enterHunt();
                else                                                         enterWatchList();
            } else if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                // While the picker is open the bar is [BLE][WIFI][BACK] instead.
                lastTouch = now;
                if (barBtn != ButtonId::NONE) barAim = true;
            }

            // SCAN and LOG go when the finger lifts: the one
            // under it is lit until then, and sliding off it changes your mind.
            if (barAim && tp.valid) { barAimAt = barBtn; lastTouch = now; }
            else if (barAim) {
                barAim = false;
                if (!touchJustUp || barAimFrom < transitionStart) barAimAt = ButtonId::NONE;
                if (s_scanPickerOpen) {
                    if (barAimAt != ButtonId::NONE) s_scanPickerOpen = false;
                    if (barAimAt == ButtonId::SCAN || barAimAt == ButtonId::LOG) enterRawScan(barAimAt == ButtonId::SCAN);
                } else if (barAimAt == ButtonId::LOG)  enterLog();
                else if (barAimAt == ButtonId::SCAN)  pressScan();
            }
            break;
        }
        case AppState::ALERT: {
            const char* alertInfoText = s_infoShowingPrimer ? DetectionInfo::rssiConfidencePrimer()
                                                              : DetectionInfo::explainFor(s_confirmType, s_confirmVendor, s_confirmName, engine, s_confirmMac);
            // It ends with the numbers the card itself puts into words.
            if (s_infoPending && !s_infoShowingPrimer) {
                // The text is made again every frame.
                static char infoFull[1024];
                const size_t infoCap = sizeof infoFull;
                char mac[24]; snprintf(mac, sizeof mac, "%02X:%02X:%02X:%02X:%02X:%02X", s_alertMac[0], s_alertMac[1], s_alertMac[2], s_alertMac[3], s_alertMac[4], s_alertMac[5]);
                int rssi = lastAlertRssi; unsigned ch = 0;
                for (uint8_t i = 0; i < engine.logCount(); i++) {
                    const Detection* d = engine.logAt(i);
                    if (d && d->type == s_confirmType && !memcmp(d->mac, s_alertMac, 6)) { rssi = d->rssi; ch = d->channel; break; }
                }
                char tail[72];
                int n = snprintf(tail, sizeof tail, " THE NUMBERS: %s, %d dBm", mac, rssi);
                if (ch) snprintf(tail + n, sizeof tail - n, ", channel %u.", ch); else snprintf(tail + n, sizeof tail - n, ".");
                snprintf(infoFull, infoCap, "%.*s%s",
                         (int)(infoCap - sizeof tail - 80), alertInfoText, tail);
                alertInfoText = infoFull;
            }
            // No heading during the primer page -- it's about RSSI/
            // confidence in general, not any one detection type.
            const char* alertInfoTypeName = s_infoShowingPrimer ? nullptr
                                          : DetectionInfo::titleFor(s_confirmType, s_confirmVendor, s_confirmName);
            if (s_infoPending && !s_infoShowingPrimer) feedInfoCard(alertInfoText, now);
#if defined(CYD35)
            if (frameBufferOk) {
                // Same two-pass half-height `frame` trick CLEAR/BOOT
                // use, reusing that same already-allocated sprite.
                // uiAlertTick() (and everything it calls) is a pure
                // function of `now`/the alert's own fixed detection
                // data, so calling it twice with the same `now` is safe.
                int halfH = tft.height() / 2;
                frame.setViewport(0, 0, tft.width(), tft.height(), true);
                uiAlertTick(frame, now, engine, s_infoPending, alertInfoTypeName, alertInfoText);
                pushFrame(0, 0);
                frame.setViewport(0, -halfH, tft.width(), tft.height(), true);
                uiAlertTick(frame, now, engine, s_infoPending, alertInfoTypeName, alertInfoText);
                pushFrame(0, halfH);
                frame.resetViewport();
            } else {
                uiAlertTick(tft, now, engine, s_infoPending, alertInfoTypeName, alertInfoText);
            }
#else
            uiAlertTick(*canvas, now, engine, s_infoPending, alertInfoTypeName, alertInfoText);
#endif
            // The finger that opened the card has to lift before the card
            // listens: see s_alertArmed. The auto-dismiss timer below still
            // runs, so a hand left resting on the screen can't pin it open.
            if (!s_alertArmed) {
                if (!tp.valid) s_alertArmed = true;
                else           tp.valid = false;
            }

            // Same "ignore the touch that opened this until it releases"
            // gate LOG's info panel uses, applied here too -- MORE INFO
            // appears on the exact tap that opened it, so without this
            // the still-held finger could instantly dismiss it.
            if (s_infoPending) {
                if (!s_infoArmed) {
                    if (!tp.valid) s_infoArmed = true;
                } else if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                           Theme::infoPanelHitDismiss(tp.x, tp.y, tft.width(), tft.height())) {
                    lastTouch = now;
                    if (s_infoShowingPrimer) {
                        // First page done -- move straight to this
                        // alert's own explanation rather than closing,
                        // and only mark the primer seen once its page
                        // has actually been read past.
                        Settings::markInfoPrimerShown();
                        s_infoShowingPrimer = false;
                        s_infoArmed = false;
                    } else {
                        // GOT IT on the actual explanation (not the
                        // primer) closes the whole alert, straight back
                        // to CLEAR -- same as tapping anywhere else on
                        // the alert screen. Previously this just closed
                        // the info panel back to the plain ALERT screen,
                        // which read as an extra, redundant tap-to-
                        // dismiss step once you'd already read the
                        // explanation.
                        s_infoPending = false;
                        leaveAlert();
                    }
                }
                break;
            }

            // Catches that arrive while a card is up are not dropped any more:
            // they wait behind it, through the same gates the main screen
            // applies, and the chip says how many. Only behind the FIRST card,
            // though: one caught while a card from the line is up goes to the
            // LOG, or a new device every six seconds kept the line from ever
            // emptying and the card never closed. A WATCH target still waits.
            // Nothing waits behind a watched device's card: it may be up for hours.
            if (const Detection* f = s_alertWatch ? nullptr : freshCatch(now)) {
                if (f->conf >= Settings::minConfidence() && !IgnoreList::silenced(f->mac)) {
                    const bool watched = engine.isWatched(f->mac, true) || engine.isWatched(f->mac, false);
                    const bool must = MustHear::is(*f);
                    if (must && queuePlace(MustHear::rank(*f)) < 0) {
                        // Four of its kind are waiting already: still owed, so
                        // it is asked about again when one of them has had its card.
                    } else if (s_alertFromQueue && !watched && !must) {
                        holdCatch();
                        s_runBusy = true;
                    } else if (alertMayInterrupt(*f)) {
                        if (!queueCatch(*f)) holdCatch();
                        s_runBusy = true;
                    }
                }
            }

            // SNOOZE: its four time chips are up over the facts. A chip
            // snoozes the device and closes the card; a tap anywhere else
            // puts the chips away and the card stays.
            if (uiAlertSnoozePicking()) {
                if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                    lastTouch = now;
                    const int c = uiAlertHitSnoozeChip(tp.x, tp.y, tft.width(), tft.height());
                    uiAlertSetSnoozePicking(false);
                    if (c >= 0) {
                        const SnoozeStep& st = SNOOZE_STEP[c];
                        char sub[28];
                        if (IgnoreList::snooze(s_alertMac, st.dur, lastAlertType)) {
                            snprintf(sub, sizeof sub, "This one, %s", st.toast);
                            Theme::showToast("SNOOZED", sub, Theme::AMBER);
                            leaveAlert();
                        } else {
                            Theme::showToast("NOT SNOOZED", "The snooze list is full", Theme::RED);
                            alertStart = now;   // still here to be ignored instead
                        }
                    } else {
                        alertStart = now;   // the card stays; its timer starts again
                    }
                }
                break;
            }
            // IGNORED is up: UNDO puts it back and the card stays; anywhere
            // else, or five seconds, closes both.
            if (uiAlertIgnoredUp()) {
                const bool tap = tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS;
                if (tap) lastTouch = now;
                if (tap && uiAlertHitUndo(tp.x, tp.y, tft.width(), tft.height())) {
                    IgnoreList::remove(s_alertMac);
                    uiAlertSetIgnored(false);
                    Theme::showToast("NOT IGNORED", "You'll hear about it again", Theme::GREEN);
                    alertStart = now;
                } else if (tap || now - alertStart > 5000) {
                    uiAlertSetIgnored(false);
                    leaveAlert();
                }
                break;
            }
            if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                lastTouch = now;
                if (uiAlertHitMoreInfo(tp.x, tp.y, tft.width(), tft.height())) {
                    s_confirmType        = lastAlertType;
                    memcpy(s_confirmMac, s_alertMac, 6);   // the card's history comes from this row
                    memcpy(s_confirmVendor, s_alertVendor, sizeof s_confirmVendor);
                    memcpy(s_confirmName,   s_alertName,   sizeof s_confirmName);
                    s_infoShowingPrimer  = !Settings::infoPrimerShown();
                    s_infoPending        = true;
                    s_infoArmed          = false;
                } else if (uiAlertHitIgnore(tp.x, tp.y, tft.width(), tft.height())) {
                    // Toggle, not just add: the button reads MUTED once the
                    // device is on the list, so tapping it again has to be
                    // the way back off.
                    alertStart = now;
                    if (IgnoreList::contains(s_alertMac)) {
                        IgnoreList::remove(s_alertMac);
                        Theme::showToast("NOT IGNORED", "You'll hear about it again", Theme::GREEN);
                    } else if (IgnoreList::add(s_alertMac, lastAlertType)) {
                        uiAlertSetIgnored(true);
                        s_alertArmed = false;
                    } else {
                        Theme::showToast("NOT IGNORED", "The list is full. Remove one", Theme::RED);
                    }
                } else if (uiAlertHitSnooze(tp.x, tp.y, tft.width(), tft.height())) {
                    // The chips come up; the pick is made on the next tap.
                    uiAlertSetSnoozePicking(true);
                    s_alertArmed = false;
                    alertStart = now;
                } else if (uiAlertHitWatch(tp.x, tp.y, tft.width(), tft.height())) {
                    // WATCH from the card, as LOG's panel does it, and a
                    // second tap takes it back. The card stays up.
                    if (engine.isWatched(s_alertMac, s_alertIsBle)) {
                        engine.unwatch(s_alertMac, s_alertIsBle);
                        Theme::showToast("STOPPED WATCHING", "It is off your watch list", Theme::CYAN);
                    } else if (s_alertIsBle ? engine.watchBle(s_alertMac, s_alertLabel, lastAlertType)
                                            : engine.watchWifi(s_alertMac, s_alertLabel, lastAlertType)) {
                        Theme::showToast("WATCHING", "STOP WATCH here ends it", Theme::CYAN);
                    } else {
                        Theme::showToast("WATCH LIST FULL", "Eight already. Remove one first", Theme::AMBER);
                    }
                    uiAlertSetWatching(engine.isWatched(s_alertMac, s_alertIsBle));
                    alertStart = now;
                } else if (uiAlertHitQueue(tp.x, tp.y, tft.width(), tft.height())) {
                    // +N MORE skips the whole pile, not just this card: a tap
                    // anywhere else on the card still steps to the next one.
                    // The skipped catches are all in the LOG.
                    if (s_queueN) Theme::showToast("SKIPPED", "The rest are in the LOG", Theme::CYAN);
                    dropQueue();
                    leaveAlert();
                } else if (uiAlertHitHunt(tp.x, tp.y, tft.width(), tft.height())) {
                    // Same call pair LOG's confirm panel makes. Leaving via
                    // HUNT is still the user acknowledging this alert.
                    // From SCAN's list: end the scan (detection is off while it
                    // runs), and give a phone its kind, which turns on the
                    // ID-change watch (DetectionEngine::checkHuntSwap).
                    uint8_t rawKind = 0;
                    if (s_cardFromRawScan || s_cardReturn == AppState::RAWSCAN) {
                        if (s_alertIsBle) rawKind = engine.rawBleKindFor(s_alertMac);
                        engine.stopRawScan();
                        s_cardFromRawScan = false;
                    }
                    if (s_alertIsBle) engine.huntBle(s_alertMac, s_alertLabel, rawKind);
                    else              engine.huntWifi(s_alertMac, s_alertLabel);
                    s_alertByHand = false;
                    dropQueue();
                    enterHunt();
                } else {
                    leaveAlert();
                }
            } else if ((now - alertStart) > alertStaysMs() &&
                       !s_alertByHand && !s_alertWatch) {
                leaveAlert();   // one opened from LOG, or a watched device's, stays until it is closed
            }
            break;
        }
        case AppState::BUSY_LIST: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiBusyTick(t, now); });
            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS && now - transitionStart > 400) {
                const int hit = uiBusyHit(tp.x, tp.y, tft.width(), tft.height());
                if (hit) { lastTouch = now; uiBusySeen(engine); }
                if (hit == 1) enterClear();
                else if (hit == 2) enterLog();
            } else if (now - transitionStart > 30000) enterClear();   // nobody there: the cards are waiting
            break;
        }
        case AppState::LOG: {
            drawTwoBand([&](TFT_eSPI& t, bool) {
                uiLogTick(t, now, engine);
                Theme::drawToast(t, now);
            });

            if (tp.valid) lastTouch = now;
            if (s_logClearArmedAt && now - s_logClearArmedAt >= LOG_CLEAR_ARM_MS) {
                s_logClearArmedAt = 0;      // the moment passed: back to CLR
                uiLogArmClear(false);
            }
            // Pages, drags and the buttons on top are uiLogTouch()'s own.
            int row = -1;
            switch (uiLogTouch(engine, tft.width(), tft.height(), tp.x, tp.y, tp.valid, touchJustDown, touchJustUp, now, row)) {
                case LogTap::BACK: enterClear(); break;
                // CLR asks first. It sits where MODE sits on the home
                // screen, so a home-screen habit wiped the whole log in
                // one tap. First tap arms it (SURE?), a second within
                // LOG_CLEAR_ARM_MS clears.
                case LogTap::CLEAR:
                    if (s_logClearArmedAt) {
                        s_logClearArmedAt = 0;
                        engine.clearLog();
                        BlackBox::markCleared();   // or a restart brings it all back
                        Theme::showToast("LOG CLEARED", "starting fresh", Theme::GREEN);
                        enterClear();
                    } else {
                        s_logClearArmedAt = now ? now : 1;
                        uiLogArmClear(true);
                        Theme::showToast("TAP SURE? TO CLEAR", "the whole log goes", Theme::AMBER, LOG_CLEAR_ARM_MS);
                    }
                    break;
                // Its card. Past the rows held in RAM this reads the black box.
                case LogTap::OPEN: if (const Detection* d = uiLogRow(engine, row)) openCardFromLog(*d); break;
                default: break;
            }
            break;
        }
        case AppState::RAWSCAN: {
            if (!s_rawScanOver) {
                s_scanBackAt = 0;
                const bool half = s_rawScanIsBle ? engine.rawBleScanDone() : engine.rawWifiScanDone();
                if (half || now - s_rawScanAt > 15000) {
                    // Detection is off for the sweep and not a moment longer:
                    // the list stays to read, and the radio goes back to work
                    // under it. (15 s: the radio never took the scan.)
                    if (half) engine.finishRawScan(); else engine.stopRawScan();
                    s_rawScanOver = true;
                    s_scanBackAt = now ? now : 1;
                }
            }
            const bool done = s_rawScanOver;
            const bool backOn = s_scanBackAt && now - s_scanBackAt < 6000;
            uiRawScanSetFoot((!done || backOn) ? Notice::stripH() + 2 : 0);
            const uint32_t leftMs = engine.rawScanLeftMs() + (0);
            drawTwoBand([&](TFT_eSPI& t, bool advance) {
                uiRawScanTick(t, now, engine, s_rawScanIsBle, done, leftMs, backOn, advance);
                const int nb = Theme::computeButtonBar(t.width(), t.height()).y - 4;
                if (!done)  Notice::paused(t, nb, leftMs, s_rawScanIsBle ? 8000 : 2500);
                else if (backOn) Notice::strip(t, nb, "LISTENING AGAIN", "Sweep done. Alerts are back on.", Theme::GREEN);
                Theme::drawToast(t, now);
            });

            if (tp.valid) lastTouch = now;
            Detection d{};
            switch (uiRawScanTouch(engine, s_rawScanIsBle, tft.width(), tft.height(), tp.x, tp.y, tp.valid, touchJustDown, touchJustUp, now, d)) {
                case ScanTap::BACK:   engine.stopRawScan(); enterClear(); break;
                case ScanTap::SWITCH: enterRawScan(!s_rawScanIsBle); break;
                case ScanTap::AGAIN:  enterRawScan(true); break;
                // Its alert card, the one LOG opens: WATCH,
                // HUNT, IGNORE and the rest are all on it.
                case ScanTap::OPEN:   openCardFromLog(d); s_cardFromRawScan = true; break;
                default: break;
            }
            break;
        }
        case AppState::SETTINGS: {
            // Nothing on this screen moves by the call -- no background, no
            // mascot -- so both passes are the same picture and the row
            // hashes find nothing to send once it has settled.
            // Its own messages over it; one raised somewhere else (a catch, an
            // unlock) is for the screen it was raised on.
            drawTwoBand([&](TFT_eSPI& t, bool) {
                uiSettingsTick(t, now, engine);
                if ((int32_t)(s_settingsSay - now) > 0) Theme::drawToast(t, now);
            });
            // Row taps commit on release, not on press, and only if
            // the touch never moved past the scroll threshold -- same
            // fix as LOG/raw-scan: firing on press meant a swipe that
            // started on a row acted on it instantly, before the drag
            // could be recognized as a scroll instead.
            static bool gestureActive = false;
            static bool gestureMoved  = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            // A tap is short. A thumb that rests on a row for half a second
            // was reaching for the list to scroll it, not choosing the row --
            // people kept opening things they were only scrolling past -- so
            // a long touch that never moved is spent, not acted on. Buttons
            // that need a hold (nothing on this screen) are unaffected.
            static uint32_t gestureDownMs = 0;
            // While a confirm panel is up it owns the screen: it answers the
            // tap, and the list underneath neither scrolls nor acts. Handled
            // before the gesture machinery rather than inside it so a drag
            // that starts on the panel cannot scroll the list out from under
            // the question being asked.
            static int confirmDownX = 0, confirmDownY = 0;
            if (uiSettingsConfirmRow() != SettingsRow::NONE) {
                // Where the finger went DOWN, not where it came up: tp is not
                // reliable on the release edge, which is why the row hit test
                // below keeps its own start coordinates too.
                if (touchJustDown) { confirmDownX = tp.x; confirmDownY = tp.y; }
                if (touchJustUp) {
                    lastTouch = now;
                    const SettingsRow pending = uiSettingsConfirmRow();
                    const SettingsConfirmTap ct =
                        uiSettingsHitConfirm(confirmDownX, confirmDownY);
                    if (ct == SettingsConfirmTap::CONFIRM) {
                        uiSettingsSetConfirm(SettingsRow::NONE);
                        if (pending == SettingsRow::CALIBRATE) {
                            runTouchCalibration();
                            s_settingsTrip = true;   // back on the page CALIBRATE is on
                            enterSettings();
#if SQW_SD_SAVE
                        } else if (pending == SettingsRow::SD_LOAD) {
                            loadSaveAndRestart();
#endif
                        } else if (pending == SettingsRow::RESTORE_DEFAULTS) {
                            uiSettingsRestoreDefaults();
                            // What lives outside Settings: the backlight, the
                            // radio's bands.
                            // The panel's colours stay as CHECK COLORS left them.
                            applyBrightness();
                            Theme::showToast("AS NEW", "Lists, clock and log kept", Theme::CYAN);
                        }
                    } else if (ct == SettingsConfirmTap::CANCEL) {
                        uiSettingsSetConfirm(SettingsRow::NONE);
#if SQW_SD_SAVE
                        // OLDER ONE: the same question about the next save.
                        if (pending == SettingsRow::SD_LOAD) { if (SdSave::next()) uiSettingsSetConfirm(pending); else SdSave::done(); }
#endif
                    }
                }
                gestureActive = false;
                break;
            }
            // Buttons, a page at a time: what the tap was is the page's to say.
            SettingsRow gridRow = SettingsRow::NONE;
            {
                if (!cardPress(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
                bool out = false;
                gridRow = uiSettingsGridTap(*canvas, gestureStartX, gestureStartY, out);
                if (out) { enterClear(); gestureActive = false; break; }
                if (gridRow == SettingsRow::NONE) { gestureActive = false; break; }
            }
            if (touchJustUp && gestureActive) {
                if (!gestureMoved && now - gestureDownMs > TAP_MAX_MS) {
                    gestureActive = false;
                    break;
                }
                if (!gestureMoved) {
                    lastTouch = now;
                    const SettingsRow row = gridRow;
                    uiSettingsNoteChanged(row, now);
                    switch (row) {
                        case SettingsRow::TURNED_OFF:
                            Settings::turnAllBackOn();
                            Theme::showToast("ALL BACK ON", "It looks for everything again", Theme::GREEN);
                            break;
                        // Tapping a tracking row stops it. This and the pill on
                        // CLEAR are the only two ways to end a watch short of a
                        // reboot; before either existed there were none.
                        case SettingsRow::WATCH_TARGET:
                            enterWatchList();
                            break;
                        case SettingsRow::HUNT_TARGET:
                            engine.clearHunt();
                            Theme::showToast("HUNT STOPPED", nullptr, Theme::CYAN);
                            break;
#if SQW_SD_SAVE
                        case SettingsRow::SD_SAVE:         Settings::toggleSdSave();          break;
                        case SettingsRow::SD_LOAD:
                            if (SdSave::look()) uiSettingsSetConfirm(row);
                            else settingsSay("NO OTHER SAVE", "The card has what the board has", 3000);
                            break;
#endif
                        case SettingsRow::SET_CLOCK: {
                            // The zone first: a time typed for the wrong one would
                            // move by hours the moment the zone was put right.
                            if (!Settings::timeZoneChosen()) { settingsSay("PICK A TIME ZONE", "Then set the clock", 3000); break; }
                            char was[20];
                            Clock::localText(was, sizeof was);
                            enterAlertKeyboard(AlertTyping::CLOCK, "SET CLOCK", "YEAR MONTH DAY HOUR MINUTE", was, 16, false);
                            break;
                        }
                        case SettingsRow::TIME_ZONE:
                            // Left half back, right half forward -- see the row's label.
                            Settings::stepTimeZone(gestureStartX < tft.width() / 2 ? -1 : 1);
                            Settings::markTimeZoneChosen();
                            break;
                        case SettingsRow::INVERT:
                            Settings::toggleInvert();
                            // XOR against the panel's own baseline, not an
                            // absolute call -- see PANEL_NEEDS_INVERSION.
                            tft.invertDisplay(PANEL_NEEDS_INVERSION != Settings::inverted());
                            break;
                        case SettingsRow::RGB_SWAP:
                            Settings::toggleRgbSwap();
                            applyColorOrder();
                            break;
                        case SettingsRow::BRIGHTNESS: {
                            // Only the row's - and + buttons move it; a tap on
                            // the label or the number does nothing.
                            const int d = stepSide(gestureStartX);
                            if (d) { Settings::adjustBrightness((int8_t)(d * 16)); applyBrightness(); }
                            break;
                        }
                        case SettingsRow::CONFIDENCE: Settings::cycleMinConfidence(); break;
                        case SettingsRow::AUTO_QUIET:  Settings::cycleAutoQuiet(); break;
                        case SettingsRow::DETECTION_FILTER: enterDetFilter(); break;
                        case SettingsRow::STATUS_LIGHT: enterLight(); break;
                        case SettingsRow::IGNORED_DEVICES:  enterIgnoreList(); break;
                        case SettingsRow::MY_ALERTS:        enterMyAlerts(); break;
                        // These ask first -- see the confirm panel over in
                        // ui_settings. A row earns one when tapping it a
                        // second time does not put things back: calibration
                        // overwrites the calibration you are using.
                        case SettingsRow::CALIBRATE:
                        case SettingsRow::RESTORE_DEFAULTS:
                            uiSettingsSetConfirm(row);
                            break;
                        case SettingsRow::CHECK_COLORS: enterColorCheck(true); break;
                        case SettingsRow::DIAGNOSTICS:  enterDiagnostics(); break;
                        case SettingsRow::TEXT_SPEED:   Settings::cycleTextSpeed(); break;
                        case SettingsRow::FONTS:        uiSettingsOpenPage(SettingsPage::FONTS); break;
                        default: break;
                    }
                }
                gestureActive = false;
            }
            break;
        }
        case AppState::KEYBOARD: {
            // Somebody typing is somebody there: no rest, and no owed alert.
            lastTouch = now;
            // The board redraws only what changed, so it is the same with the
            // frame buffer and without it.
            drawTwoBand([&](TFT_eSPI& t, bool) {
#if defined(CYD35)
                // This screen repaints only what changed, which needs a
                // buffer that still holds the rest. The 3.5" has half a
                // buffer shared by two bands, so there it draws everything,
                // every band: the keyboard's top half was being pushed to
                // the bottom half as well (issue #25).
                if (frameBufferOk) uiKeyboardRedrawAll();
#endif
                uiKeyboardTick(t, now);
            });
            if (touchJustDown)    uiKeyboardTouch(tp.x, tp.y, now, KeyTouch::DOWN);
            else if (tp.valid)    uiKeyboardTouch(tp.x, tp.y, now, KeyTouch::MOVE);
            else if (touchJustUp) uiKeyboardTouch(tp.x, tp.y, now, KeyTouch::UP);
            const KeyResult r = uiKeyboardResult();
            if (r != KeyResult::NONE) typed(r);
            break;
        }
        case AppState::WATCH_LIST: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiWatchListTick(t, now); Theme::drawUndo(t, now); });
            if (touchJustDown && Theme::undoUp(now) &&
                Theme::undoTap(tp.x, tp.y, tft.width(), tft.height(), now)) { lastTouch = now; break; }
            if (!listTap(tp.valid, touchJustDown, touchJustUp, tp.x, tp.y, uiWatchListScroll)) break;
            int row = 0;
            const WatchListHit hit = uiWatchListHit(*canvas, s_listTapX, s_listTapY, &row);
            const int pick = uiWatchListPicked();
            if (hit != WatchListHit::NONE) lastTouch = now;
            switch (hit) {
                case WatchListHit::ROW:  uiWatchListTap(row); break;
                case WatchListHit::PAGE: uiWatchListPage(*canvas); break;
                case WatchListHit::DONE: uiWatchListCloseWhen(); break;
                case WatchListHit::BACK: if (s_watchFromHome) enterClear(); else enterSettings(); break;
                case WatchListHit::WHEN:
                    if (pick >= 0) WatchList::setWhen((uint8_t)pick, WatchList::when((uint8_t)pick) ^ (uint8_t)row);
                    break;
                case WatchListHit::HUNT:
                    huntWatched(pick);
                    break;
                case WatchListHit::NAME:
                    if (pick >= 0) {
                        memcpy(s_watchNameMac, WatchList::mac((uint8_t)pick), 6);
                        s_watchNameBle = WatchList::ble((uint8_t)pick);
                        enterAlertKeyboard(AlertTyping::WATCH_NAME, "NAME FOR",
                                           Plain::shortName(WatchList::type((uint8_t)pick)),
                                           WatchList::name((uint8_t)pick), WatchList::LABEL_MAX, false);
                    }
                    break;
                case WatchListHit::REMOVE:
                    if (pick >= 0) {
                        WatchList::removeAt((uint8_t)pick);
                        uiWatchListCloseWhen();
                        s_undoKind = UndoKind::WATCH;
                        Theme::showUndo("NOT WATCHING", undoRemoval);
                    }
                    break;
                default: break;
            }
            break;
        }
        case AppState::MY_ALERTS: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiMyAlertsTick(t, now); Theme::drawUndo(t, now); });
            if (touchJustDown && Theme::undoUp(now) &&
                Theme::undoTap(tp.x, tp.y, tft.width(), tft.height(), now)) { lastTouch = now; break; }
            if (listTap(tp.valid, touchJustDown, touchJustUp, tp.x, tp.y, uiMyAlertsScroll)) {
                int slot = -1;
                const int sel = uiMyAlertsSelected();
                const bool haveSel = sel >= 0 && MyAlerts::used((uint8_t)sel);
                switch (uiMyAlertsHit(*canvas, s_listTapX, s_listTapY, &slot)) {
                    case MyAlertsHit::ROW: uiMyAlertsSelect(slot); break;
                    case MyAlertsHit::MORE: uiMyAlertsMore(*canvas); break;
                    case MyAlertsHit::ADD:
                        if (MyAlerts::count() >= MyAlerts::MAX)
                            Theme::showToast("LIST FULL", "Remove one first", Theme::AMBER);
                        else
                            enterAlertKeyboard(AlertTyping::PATTERN, "WIFI NAME TO WATCH", "* = anything, ? = one",
                                               "", MyAlerts::PAT_MAX, false);
                        break;
                    case MyAlertsHit::LABEL:
                        if (haveSel) {
                            s_alertSlot = (uint8_t)sel;
                            enterAlertKeyboard(AlertTyping::RELABEL, "LABEL FOR", MyAlerts::pattern((uint8_t)sel),
                                               MyAlerts::label((uint8_t)sel), MyAlerts::LABEL_MAX, true);
                        }
                        break;
                    case MyAlertsHit::REMOVE:
                        if (haveSel) {
                            strncpy(s_undoA, MyAlerts::pattern((uint8_t)sel), sizeof s_undoA - 1); s_undoA[sizeof s_undoA - 1] = 0;
                            strncpy(s_undoB, MyAlerts::label((uint8_t)sel),   sizeof s_undoB - 1); s_undoB[sizeof s_undoB - 1] = 0;
                            s_undoKind = UndoKind::ALERT;
                            MyAlerts::remove((uint8_t)sel);
                            uiMyAlertsSelect(MyAlerts::nth(0));
                            Theme::showUndo("ALERT REMOVED", undoRemoval);
                        }
                        break;
                    case MyAlertsHit::BACK: enterSettings(); break;
                    default: break;
                }
            }
            break;
        }
        case AppState::IGNORE_LIST: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiIgnoreListTick(t, now); Theme::drawUndo(t, now); });
            if (touchJustDown && Theme::undoUp(now) &&
                Theme::undoTap(tp.x, tp.y, tft.width(), tft.height(), now)) { lastTouch = now; break; }
            if (!listTap(tp.valid, touchJustDown, touchJustUp, tp.x, tp.y, uiIgnoreListScroll)) break;
            int hit = 0;
            const IgnoreHit what = uiIgnoreListHit(*canvas, s_listTapX, s_listTapY, &hit);
            if (what != IgnoreHit::NONE) lastTouch = now;
            if (what == IgnoreHit::BACK) enterSettings();
            else if (what == IgnoreHit::MORE) uiIgnoreListMore(*canvas);
            else if (what == IgnoreHit::ROW) {
                const uint8_t* mac = IgnoreList::macAt((uint8_t)hit);
                uint8_t sm[6]; uint32_t left; bool always;
                if (mac) {
                    // Copied first: remove() backfills the hole with the last
                    // entry, so the pointer stops meaning what it meant. The
                    // copy is also what UNDO puts back.
                    memcpy(s_undoMac, mac, 6);
                    s_undoType = IgnoreList::typeAt((uint8_t)hit);
                    s_undoKind = UndoKind::IGNORE;
                    IgnoreList::remove(s_undoMac);
                    Theme::showUndo("UN-IGNORED", undoRemoval);
                } else if (IgnoreList::snoozeInfo((uint8_t)(hit - IgnoreList::count()), sm, left, always)) {
                    IgnoreList::unsnooze(sm);
                    Theme::showToast("AWAKE AGAIN", "It can alert you now", Theme::CYAN);
                }
            }
            break;
        }
        case AppState::DETECTION_FILTER: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiDetFilterTick(t, now, engine); });
            // Same drag-to-scroll / tap-on-release-to-toggle gesture
            // the Settings screen above uses, and for the same reason:
            // committing on press would make a swipe that starts on a
            // row toggle it before the drag is recognized as a scroll.
            static bool gestureActive = false;
            static bool gestureMoved  = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            static int  lastY = -1;
            static uint32_t gestureDownMs = 0;
            if (uiDetFilterAsking()) {     // the question owns the screen
                gestureActive = false;
                if (touchJustDown) {
                    const Ask::Tap a = Ask::hit(tp.x, tp.y);
                    if (a != Ask::Tap::NONE) { lastTouch = now; uiDetFilterAnswer(a == Ask::Tap::YES); }
                }
                break;
            }
            if (!cardPageTap(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
            if (touchJustDown) {
                gestureActive = true;
                gestureMoved  = false;
                gestureStartX = tp.x;
                gestureStartY = tp.y;
                lastY = tp.y;
                gestureDownMs = now;
            }
            if (tp.valid && gestureActive) {
                int dy = tp.y - lastY;
                if (abs(dy) > 10) {
                    gestureMoved = true;
                    uiDetFilterScroll(dy > 0 ? -1 : 1);
                    lastY = tp.y;
                }
            }
            if (touchJustUp && gestureActive) {
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS && pageBackHit(gestureStartX, gestureStartY)) {
                    gestureActive = false;
                    lastTouch = now;
                    enterSettings();
                    break;
                }
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS) {
                    lastTouch = now;
                    DetectionType hit = uiDetFilterHitTest(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height());
                    // iBeacons ask first, on the way ON only: see
                    // ui_beaconwarn.h for why this one type does.
                    if (hit == DetectionType::IBEACON && !Settings::typeEnabled(hit)) enterBeaconWarn();
                    else uiDetFilterTap(hit);
                }
                gestureActive = false;
            }
            break;
        }
        case AppState::BEACON_WARN: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiBeaconWarnTick(t, now, engine, advance); });
            if (touchJustDown) {
                switch (uiBeaconWarnHitTest(*canvas, tp.x, tp.y)) {
                    case BeaconWarnHit::ENABLE:
                        if (!Settings::typeEnabled(DetectionType::IBEACON))
                            Settings::toggleType(DetectionType::IBEACON);
                        enterDetFilter(true);
                        break;
                    case BeaconWarnHit::KEEP_OFF: enterDetFilter(true); break;
                    default: break;
                }
            }
            break;
        }
        case AppState::STATUS_LIGHT: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiLightTick(t, now, engine); });
            static bool gestureActive = false;
            static bool gestureMoved  = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            static int  lastY = -1;
            static uint32_t gestureDownMs = 0;
            if (!cardPageTap(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
            if (touchJustDown) {
                gestureActive = true; gestureMoved = false;
                gestureStartX = tp.x; gestureStartY = tp.y; lastY = tp.y; gestureDownMs = now;
            }
            if (tp.valid && gestureActive) {
                int dy = tp.y - lastY;
                if (abs(dy) > 10) {
                    gestureMoved = true;
                    uiLightScroll(dy > 0 ? -1 : 1);
                    lastY = tp.y;
                }
            }
            if (touchJustUp && gestureActive) {
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS && pageBackHit(gestureStartX, gestureStartY)) {
                    gestureActive = false;
                    lastTouch = now;
                    enterSettings();
                    break;
                }
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS) {
                    lastTouch = now;
                    LightRow hit = uiLightHitTest(*canvas, gestureStartX, gestureStartY,
                                                  tft.width(), tft.height());
                    switch (hit) {
                        case LightRow::ENABLED:    Settings::toggleLight(); break;
                        case LightRow::ALERTS:     Settings::toggleLightAlerts(); break;
                        case LightRow::BRIGHTNESS: Settings::cycleLightBrightness(); break;
                        case LightRow::TEST:       StatusLight::test(now); break;
                        default: break;
                    }
                }
                gestureActive = false;
            }
            break;
        }
        case AppState::DIAGNOSTICS: {
            DiagnosticsInfo info;
            {
                int16_t a = 0, b = 0;
                info.hasRaw = true;
                info.rawTouching = readTouchRaw(a, b);
                info.rawA = a;
                info.rawB = b;
                info.usingSavedCal = s_calSource == CalSource::SAVED;
                info.calSource = s_calSource == CalSource::SAVED     ? "saved"
                               : s_calSource == CalSource::OLD_SAVED ? "older firmware's"
                                                                     : "compiled-in default";
                // What the panel's top-left and bottom-right corners read
                // as, raw -- the old min/max pairs, for a Fit.
                float a0 = 0, b0 = 0, a1 = 0, b1 = 0;
                TouchFit::toRaw(s_touchFit, 0, 0, a0, b0);
                TouchFit::toRaw(s_touchFit, s_touchFit.w0, s_touchFit.h0, a1, b1);
                info.calA0 = (int16_t)lroundf(a0); info.calA1 = (int16_t)lroundf(a1);
                info.calB0 = (int16_t)lroundf(b0); info.calB1 = (int16_t)lroundf(b1);
            }
            info.usingCapTouch = usingCapTouch;
#if defined(CYD35C)
            info.boardName = "cyd35c";
#elif defined(CYD35)
            info.boardName = "cyd35";
#else
            info.boardName = "cyd";
#endif
            info.touchValid = tp.valid;
            info.mappedX = tp.x;
            info.mappedY = tp.y;
            info.crash   = g_lastCrash;
            info.pushUs  = s_pushUsAvg;
            info.frameUs = s_frameUsAvg;
            info.lastScreenName = s_lastScreenName;
            info.lastScreenUs   = s_lastScreenUs;
            info.freeHeap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            info.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
            info.resetReason = resetReasonName();
            info.loopFree    = s_loopHeapFree;
            info.loopLargest = s_loopHeapLargest;
            info.bbReady   = BlackBox::ready();
            info.bbKept    = BlackBox::detectionsKept();
            info.bbCrashes = BlackBox::crashesKept();
            info.bbHaveLast = BlackBox::lastCrash(info.bbLast);

            drawTwoBand([&](TFT_eSPI& t, bool) { uiDiagnosticsTick(t, now, engine, info); });
            if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                uiDiagnosticsHitBack(tp.x, tp.y, tft.width(), tft.height())) {
                lastTouch = now;
                enterSettings();
            } else if (touchJustDown) {
                lastTouch = now;
                uiDiagnosticsNextPage();
            }
            break;
        }
        case AppState::HUNT: {
            // A card would take the gauge away mid-step. A serious catch gets a
            // panel, and its card waits: until OPEN, or until the hunt is over.
            const Detection* wait = owedCatch();
            if (wait && engine.isHunted(wait->mac, wait->channel == 0)) {
                engine.owedSet(wait->mac, wait->type, MustHear::PAID);
                wait = nullptr;
            }
            uiHuntSetOffer(wait);
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiHuntTick(t, now, engine, advance); });
            // Anything else says so in a line; the LOG has the rest.
            if (const Detection* f = wait ? nullptr : freshCatch(now)) {
                if (!engine.isHunted(f->mac, f->channel == 0) && f->conf >= Settings::minConfidence() &&
                    !IgnoreList::silenced(f->mac) && alertMayInterrupt(*f))
                    Theme::showToast(Plain::shortName(*f), "New. It is in the LOG", Theme::colorFor(f->type), 2500);
            }
            // On the touch going down only: the ID question and the ending put
            // other words on these buttons, and a finger already resting there
            // must not press one that appeared under it.
            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                const HuntAct act = uiHuntHit(tp.x, tp.y, tft.width(), tft.height());
                if (act != HuntAct::NONE) lastTouch = now;
                switch (act) {
                    case HuntAct::YES:
                        engine.huntSwapAccept(now);
                        Theme::showToast("FOLLOWING ITS NEW ID", nullptr, Theme::GREEN);
                        break;
                    case HuntAct::NO:    engine.huntSwapDecline(); break;
                    case HuntAct::OPEN:
                        if (const Detection* d = owedCatch()) {
                            engine.owedSet(d->mac, d->type, MustHear::PAID);
                            enterAlertOver(*d, AppState::HUNT);
                        }
                        break;
                    case HuntAct::BACK:
                        enterClear();
                        break;
                    case HuntAct::STOP:
                        engine.clearHunt();
                        Theme::showToast("HUNT STOPPED", nullptr, Theme::CYAN);
                        enterClear();
                        break;
                    default: break;
                }
            }
            break;
        }
        case AppState::COLOR_CHECK: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiColorCheckTick(t, now); });
            if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                ColorCheckTap ctap = uiColorCheckHitTest(tp.x, tp.y, tft.width(), tft.height());
                if (ctap == ColorCheckTap::INVERT) {
                    lastTouch = now;
                    Settings::toggleInvert();
                    // XOR against the panel's own baseline, not an
                    // absolute call -- see PANEL_NEEDS_INVERSION.
                    tft.invertDisplay(PANEL_NEEDS_INVERSION != Settings::inverted());
                } else if (ctap == ColorCheckTap::ORDER) {
                    lastTouch = now;
                    Settings::toggleRgbSwap();
                    applyColorOrder();
                } else if (ctap == ColorCheckTap::DONE) {
                    lastTouch = now;
                    Settings::markColorChecked();
                    if (s_colorCheckFromSettings) enterSettings();
                    else if (!Settings::seriousToured()) { state = AppState::TOUR; transitionStart = millis(); }
                    else                           enterClear();
                }
            }
            break;
        }
        case AppState::TOUR: {
            // Once ever, after the first boot's color check: the one page that
            // says where everything is.
            drawTwoBand([&](TFT_eSPI& t, bool) { Serious::tour(t); });
            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS && Serious::tourHit(tp.x, tp.y)) {
                lastTouch = now;
                Settings::markSeriousToured();
                FramePush::invalidate(); enterClear();
            }
            break;
        }
    }

    // Handed over to a screen that has not had its turn to draw. Only the ones
    // that draw whole, at once, on their first pass: the rest may say something
    // and then block, and that something has to go out.
    const bool undrawn = (state != drawnState || transitionStart != drawnAt) &&
                         (state == AppState::CLEAR || state == AppState::ALERT || state == AppState::LOG || state == AppState::HUNT ||
                          state == AppState::RAWSCAN || state == AppState::SETTINGS);

#if !defined(CYD35)
    // Not on cyd35, which has pushed its two half-height bands already.
    //
    // A screen that hands over at the end of its turn (a card closing back
    // into the home screen) has already wiped the frame for the next one,
    // which has not drawn yet. That black picture used to go out, and the log's
    // rest then held it for a quarter of a second. The old picture stays up
    // instead, until the new screen has drawn: next pass, at once.
    //
    // frameBufferOk: if there was no memory for
    // `frame` at boot, canvas already points
    // straight at tft and every draw this frame already landed on the
    // real screen -- pushing `frame` here would just paint stale data
    // from the sprite we stopped using back over the top of it.
    if (frameBufferOk && !undrawn
        ) {
        // Between two menu pages the new one slides in, from the right going
        // deeper and from the left coming back. Every other change is a plain cut.
        // Only pages that redraw whole every frame: the slide moves the frame.
        {
            auto page = [](AppState s) {
                return s == AppState::SETTINGS || s == AppState::DETECTION_FILTER ||
                       s == AppState::MY_ALERTS;
            };
            static AppState was = AppState::CLEAR;
            static uint8_t wasPage = 0, wasDepth = 0;
            static uint32_t slideAt = 0;
            static bool back = false;
            const uint8_t pg = settingsPlace();
            const uint8_t depth = uiSettingsGridDepth();
            const bool up = depth < wasDepth;
            if (state != was || (state == AppState::SETTINGS && pg != wasPage)) {
                slideAt = page(state) && page(was) ? now : 0;
                back = state == AppState::SETTINGS && (was != AppState::SETTINGS || up);
                was = state; wasPage = pg; wasDepth = depth;
            }
            if (slideAt && now - slideAt < 170) Theme::drawTransitionSlide(frame, now - slideAt, 170, back);
        }
        FrameProf::lap(FrameProf::POST);
        pushFrame(0, 0);
        FrameProf::lap(FrameProf::PUSH);
    }
#endif

    s_pushUsAvg  = emaUpdate(s_pushUsAvg, s_pushAccumUs);
    const uint32_t frameUs = micros() - frameStartUs;
    s_frameUsAvg = emaUpdate(s_frameUsAvg, frameUs);
    FrameProf::endFrame();
    if (const char* nm = timedScreenName(state)) {
        if (now - transitionStart >= TIMED_AFTER_MS) {
            if (s_lastScreenAt != transitionStart) {
                s_lastScreenAt   = transitionStart;
                s_lastScreenName = nm;
                s_lastScreenUs   = 0;
            }
            s_lastScreenUs = emaUpdate(s_lastScreenUs, frameUs);
        }
    }
    // The same two numbers DIAGNOSTICS shows, once every ten seconds on
    // serial, so a frame-rate change can be read off a capture rather than
    // off a screen somebody has to navigate to and photograph. Ten seconds
    // is the [scan] restart cadence; the log stays readable.
    {
        static uint32_t lastFrameSay = 0;
        if (s_frameUsAvg && now - lastFrameSay >= 10000) {
            lastFrameSay = now;
            const uint32_t loopsPerS = s_loopsSinceSay / 10;
            s_loopsSinceSay = 0;
            FrameProf::print();
#if defined(CYD35)
            // Measurement, not a feature: where the 3.5"'s frame really goes.
            Serial.printf("[bands] draw %lu / %lu us   hash %lu us   wire %lu us   rows %ld\n",
                          (unsigned long)s_bandUs[0], (unsigned long)s_bandUs[1],
                          (unsigned long)FramePush::hashUs(), (unsigned long)FramePush::wireUs(),
                          (long)FramePush::lastRows());
#endif
            const volatile uint32_t* ak = advertKinds();
            Serial.printf("[frame] avg %lu.%lu ms (%lu fps, loop %lu/s)  push %lu.%lu ms (%ld rows)  screen %u  heap %lu/%lu  wifi %lu  ble %lu/s  adv %lu  kinds %lu/%lu/%lu/%lu/%lu  det %lu\n",
                          (unsigned long)(s_frameUsAvg / 1000), (unsigned long)((s_frameUsAvg / 100) % 10),
                          (unsigned long)(1000000UL / s_frameUsAvg), (unsigned long)loopsPerS,
                          (unsigned long)(s_pushUsAvg / 1000), (unsigned long)((s_pushUsAvg / 100) % 10), (long)FramePush::lastRows(),
                          (unsigned)state, (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                          (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                          (unsigned long)wifiFramesSeen(), (unsigned long)advertRate(), (unsigned long)advertsSeen(),
                          (unsigned long)ak[0], (unsigned long)ak[1], (unsigned long)ak[2], (unsigned long)ak[3], (unsigned long)ak[4],
                          (unsigned long)engine.lifetimeTotal());
        }
    }

#if SQW_BOOT_BTN
    // ---- POCKET MODE ------------------------------------------------------
    // Only the button ends it (pocketPress); a touch never does.
    //
    // Things that need to be seen borrow the screen without ending it: an
    // alert card for as long as it is up on its own (ten seconds; a WATCH
    // card, which waits for a tap, goes dark with the card still on it), and
    // the first-time note. Then it is dark again.
    {
        const bool alertLit = state == AppState::ALERT &&
                              (int32_t)(now - alertStart) < (int32_t)alertStaysMs() &&
                              (int32_t)(alertStart - s_crownPressAt) > 0;
        const bool noteLit = s_pocketNoteUntil && (int32_t)(s_pocketNoteUntil - now) > 0;
        if (!noteLit) s_pocketNoteUntil = 0;
        const bool wantOff = s_crownDark && !alertLit && !noteLit;
        if (wantOff != s_screenOff) {
            s_screenOff = wantOff;
            applyBrightness();
            if (s_crownDark) Serial.println(wantOff ? "[pocket] screen dark" : "[pocket] screen lit for an alert");
        }
    }
#endif

    // Slower while nobody is touching it. delay() hands the core to the RTOS
    // idle task, which parks it in WAITI -- a real saving because the clock
    // gates, though not the same order as a true light sleep, which this
    // firmware cannot take while the radio is scanning.
    {
        const uint32_t budgetUs = undrawn ? 0 : restBudgetUs(now, now - lastTouch);   // undrawn: the next screen has not been seen yet
        const uint32_t spentUs = micros() - frameStartUs;
        if (spentUs < budgetUs) restWait((budgetUs - spentUs) / 1000UL);
    }

    // The light on the back reads the state machine rather than being told
    // about transitions, so there is no exit path it can miss.
    {
        StatusLight::Context lc;
        lc.alert      = state == AppState::ALERT && !s_alertWatch;   // not for hours on end
        // A fox caught on the HUNT gauge flashes the light green, the same
        // three flashes a detection gets in its own colour.
        if (state == AppState::HUNT && uiHuntCaught()) { lc.alert = true; }
        StatusLight::tick(now, lc);
    }
    prevTouchValid = tp.valid;
}
