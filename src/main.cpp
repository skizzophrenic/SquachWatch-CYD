// SquachWatch-CYD — main firmware
// Wires the state machine (DESIGN.md §9) across the UI modules
// and the DetectionEngine.

#include <Arduino.h>
#include "cable_guess.h"
#include "cell_guess.h"
#if defined(TDECK_PLUS) && !defined(SQUACHSIM)
#include "soc/usb_serial_jtag_struct.h"
#endif
#include "serial_drain.h"
#include "serial_flush.h"
#include <SPI.h>
#if defined(ESP32)
#include <SD.h>          // the Cardputer's card; the emulator has none
#endif
#include <Wire.h>
#include <TFT_eSPI.h>
#if defined(CORES3)
#include "cores3_display.h"
#include "cores3_board.h"
#endif
#include "sound.h"          // the Freenove S3 speaker; no-ops everywhere else
#include "shake.h"          // the small boards' BMI270; no-ops everywhere else
// The software "hold BOOT to power off" feature (cbdPowerOff) deep-sleeps the
// chip with an ext0 BOOT wake. It is built for the battery boards with no
// hardware power switch -- the Freenove S3 pair and the T-Deck -- and rides on
// SQW_BOOT_POWEROFF (defined in sound.h, which gates it to those boards). The
// Waveshare C5 3.5" is a speaker board too, but it has a PWR button + AXP2101
// PMU (so it needs no software off) and is a RISC-V C5 with NO ext0 wakeup
// (esp_sleep_enable_ext0_wakeup does not even exist there), so sound.h leaves
// it SQW_BOOT_POWEROFF 0: audio stays on SQW_SPEAKER, but the power-off path,
// the power diary and the wake-restart all ride on SQW_BOOT_POWEROFF and so
// compile out on the C5. detection.cpp's BOOT_STAGE follows the same flag.
#if defined(CROWPANEL7)
#include "crowpanel7_board.h"
#include "crowpanel7_display.h"
#include "crowpanel7_rgb.h"
#include "crowpanel7_blit.h"
#include "crowpanel7_backlight.h"
#include "gt911_touch.h"
#include "crowpanel7_probe.h"
#include "crowpanel7_buzzer.h"
// The [frame] line's "rows" is whoever actually wrote them.
#define SQW_PUSH_ROWS() CrowBlit::lastRows()
#elif defined(TAB5)
#include "tab5_board.h"
#include "tab5_battery.h"
#include "tab5_display.h"
#include "tab5_panel.h"
#include "tab5_blit.h"
#include "tab5_radio.h"
#define SQW_PUSH_ROWS() Tab5Blit::lastRows()
#else
#define SQW_PUSH_ROWS() FramePush::lastRows()
#endif
#if defined(SENSE_CYD_APP)
// HUMAN SENSING: WiFi motion sensing on the CYD's own radio (include/sense_cyd.h).
#include "sense_store.h"
#include "ui_sensing_cyd.h"
#include "sense_cyd.h"
// A board with no PSRAM (the 2.8" CYD) cannot run HUMAN SENSING with the
// Bluetooth stack up: about 9 KB is left in one piece, the spectrum buffer
// fails and the join is refused (issue #175, 2026-11-30). There, HUMAN
// SENSING runs on a boot without Bluetooth: opening the screen restarts into
// it (Settings::sensing() brings the screen back), and leaving restarts with
// Bluetooth on again. Never torn down live: a NimBLE re-init that fails for
// want of heap aborts. After PR #154's Ragnar link, which does the same.
// Not on the Tab5 (its Bluetooth is the C6's), and not in the web emulator,
// which compiles this file and has no board to restart.
//
// Where the frame buffer is the plain 8-bit full-screen one, no restart: the
// sensing screen draws in two half-height bands through the top half of it,
// and the bottom half is lent to the sensing buffers for the visit
// (include/sense_arena.h). That leaves the heap to the WiFi join with
// Bluetooth still up (measured 2026-12-02 on the soak board: Bluetooth takes
// 18 KB, sensing's own buffers 15 KB of what the join needs). Leaving may
// still restart, only when the join left the heap in pieces (the stop branch
// in loop()). Not the 3.5", whose frame buffer is already half a screen.
#if defined(ARDUINO_ARCH_ESP32) && !defined(TAB5)
#define SENSE_NO_BLE 1
#include "sense_arena.h"
#if !defined(CYD35)
#define SENSE_ARENA 1
static bool s_senseArenaOn = false;      // the frame buffer's bottom half is sensing's
static bool s_senseArenaVisit = false;   // this visit used it (checked on the way out)
static uint32_t s_senseHeapCheckAt = 0;  // when to look at the heap after such a visit
static bool senseArenaUsable();          // after `frame`, below
static bool senseNeedsNoBle() { return !psramFound() && !senseArenaUsable(); }
#else
#define SENSE_ARENA 0
static bool senseNeedsNoBle() { return !psramFound(); }
#endif
static bool s_senseNoBleBoot = false;   // this boot skipped Bluetooth for it
[[noreturn]] static void senseRestart(const char* why) {
    Serial.printf("[sense] restarting %s\n", why);
    serialDrain();
    delay(200);
    ESP.restart();
    for (;;) {}
}
#else
#define SENSE_NO_BLE 0
#define SENSE_ARENA 0
#endif
#endif
#ifndef SENSE_ARENA
#define SENSE_ARENA 0
#endif
// The frame buffer forced into INTERNAL RAM on the boards whose blit reads it
// scattered (the CrowPanel's twitch, the Tab5's column-wise walk): plain
// calloc() of anything over CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL is served
// from PSRAM on a PSRAM core, so the threshold is raised around the one
// allocation. See the createSprite() calls below.
#if (defined(CROWPANEL7) && CROWPANEL_FRAME_INTERNAL) || (defined(TAB5) && TAB5_FRAME_INTERNAL)
#define SQW_FRAME_FORCE_INTERNAL 1
#else
#define SQW_FRAME_FORCE_INTERNAL 0
#endif
#if defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO)
#include "qspi_display.h"
#endif
#if defined(FREENOVE_S3_35)
#include "st77922_qspi.h"
#include "st77922_touch.h"
#endif
#if defined(WS_S3_AMOLED175)
#include "co5300_display.h"
#include "co5300_qspi.h"
#include "cst9217_touch.h"
#include "ws_s3_amoled175_board.h"
#endif
#if defined(CYD32C) || defined(CYD35C) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
#include "gt911_touch.h"
#endif
#if defined(MEOWKIT)
#include "meowkit_board.h"   // the AXP173 rails, the PCA9557 (panel reset/CS), the backlight
#endif
#if defined(WAVESHARE_C5)
#include "waveshare_c5_board.h"   // the CH32 helper (reset, backlight) and the CST3530
#endif
#if defined(WS_C5_35)
// Waveshare C5 3.5": the 0x24 I/O expander (panel power, LCD/touch reset,
// backlight) and the FT6336 capacitive touch, both on the shared I2C bus.
#include "ws_c5_expander.h"
#include "ws_c5_touch.h"
#endif
#if defined(M5TOUGH)
#include "m5tough_board.h"   // the AXP192: screen power, reset, backlight, battery
#endif

// The 3.5" comes resistive (ESP32-3248S035R: touch on the display's own bus)
// and capacitive (ESP32-3248S035C: a GT911, the 3.2" capacitive's chip on the
// same pins). CYD35 is both, for the panel and its two-band drawing; CYD35R
// is the resistive one's touch, and CYD35C's touch is the 3.2" capacitive's.
#if defined(CYD35) && !defined(CYD35C)
#define CYD35R 1
#endif
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>  // AWOK's own per-rotation touch-cal storage; see the AWOK block below pollTouch()'s globals
#include <esp_heap_caps.h>   // heap_caps_get_largest_free_block() -- diagnostics screen
#if defined(NM_CYD_C5) || defined(TAB5)
#include <esp_memory_utils.h> // esp_ptr_external_ram(): is the frame in PSRAM? (IDF 5 only)
#endif
#if defined(ZLX_ESP32_2)
#include <soc/usb_serial_jtag_reg.h>
#endif
#include <esp_system.h>      // esp_reset_reason() -- diagnostics screen
#if defined(ESP32)
#include <esp_sleep.h>       // deep sleep: the watch's heal cycle, the Freenove boards' POWER OFF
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
// The whole NVS store, for a wipe that really erases -- see physicalNvsWipe().
// The emulator has no flash and gets the logical wipe instead.
#if __has_include(<nvs_flash.h>)
#include <nvs_flash.h>
#include <nvs.h>
#include "nvs_walk.h"
#include <string>
#include <vector>
#define HAVE_NVS_ERASE 1
#else
#define HAVE_NVS_ERASE 0
#endif
#include <esp_heap_caps.h>
#include "ui_diagnostics.h"   // CrashReport, used by the breadcrumb below
#include "blackbox.h"
#include "gnss.h"
#include "gps_find.h"    // gpsHere(): is there a GPS on this board
#include "guide.h"       // THE FIELD GUIDE, off the SD card
#if defined(CYD_GPS_AUTO)
#include "gps_port.h"
#endif
#if defined(CYD_GPS)
#include "ws_c5_gps.h"   // the 3.5"'s LC76G on I2C (CYD_GPS_I2C); empty elsewhere
#include "sd_row.h"
static void cydGpsStart();
static void cydGpsTick(uint32_t now);
#endif
#include "privacy.h"
#include "lora_sniffer.h"   // the watch's SX1262; inline no-ops elsewhere
#include "lora_profiles.h"  // meshPresetFind, for LORASET PRESET
#include "wardrive.h"
#include "wigle_up.h"
#include "encounters.h"
#include "ui_bingo.h"
#include "bingo.h"
#include "dex.h"
#include "ui_dex.h"
#include "ui_cryptid_guide.h"
#include "regulars.h"
#include "places.h"
#include "sdr_radio.h"
#if SQW_SPECTRUM
#include "spectrum_engine.h"
#if defined(CONFIG_IDF_TARGET_ESP32)
#include <esp_bt.h>
#endif
#include "spectrum_model.h"
#include "spectrum_sigs.h"
#include "ui_spectrum.h"
#endif
#include "notices.h"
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

// A wipe restarts the board -- see performWipe() -- and this says how it is to
// come back: unlocked and straight to the main screen after a duress PIN or a
// forgotten-PIN wipe, so the unlock looks like an unlock; locked after the
// tenth wrong guess. RTC RAM survives the restart and nothing else, and it is
// only believed after a software reset, never after a power-on.
static const uint32_t WIPEBOOT_MAGIC = 0x57A1E000u;
enum class WipeBoot : uint8_t { NONE, UNLOCKED, LOCKED };
RTC_NOINIT_ATTR static uint32_t g_wipeBoot;
// The boot update check ran and the frame buffer then failed to allocate:
// restart once without the check rather than run on with no frame buffer.
// Same RTC-memory shape as the wipe flag, and believed only after a software
// reset.
static const uint32_t CHKSKIP_MAGIC = 0x5C1BB00Cu;
RTC_NOINIT_ATTR static uint32_t g_bootCheckSkip;
static bool takeBootCheckSkip() {
    const uint32_t v = g_bootCheckSkip;
    g_bootCheckSkip = 0;
    return esp_reset_reason() == ESP_RST_SW && v == CHKSKIP_MAGIC;
}
#if SQW_BOOT_POWEROFF
// The Freenove boards' wake from POWER OFF restarts once, at the very top of
// setup(), before anything runs. A deep-sleep wake brings the native USB port
// up as a new device while the boot carries on, and with nothing on the other
// end reading it -- a charger, or a computer with no serial monitor open --
// the boot hung starting WiFi, every time: 10 wakes out of 10 on the 3.5"
// (NAPTEST, 2026-10-12), and none at all with a monitor reading the port.
// Stopping the radios before sleep, a timer-only sleep and wiping the radio
// calibration all changed nothing. A software restart leaves the USB port as
// it is, and the boot after one has never hung. The word carries what woke
// it, so the boot still knows it was a wake.
static const uint32_t WAKERESTART_MAGIC = 0x3A4E0000u;
RTC_NOINIT_ATTR static uint32_t g_wakeRestart;
static bool s_wokeFromOff  = false;   // this boot is POWER OFF's wake, by way of that restart
static uint8_t s_offWakeCause = 0;
static void takeWakeRestart() {
    const uint32_t v = g_wakeRestart;
    g_wakeRestart = 0;
    s_wokeFromOff  = esp_reset_reason() == ESP_RST_SW && (v & 0xFFFFFF00u) == WAKERESTART_MAGIC;
    s_offWakeCause = (uint8_t)(v & 0xFF);
}
#endif
#if defined(TWATCH_S3)
// The watch's radio self-heal: how many restarts in a row it has made because
// it heard nothing at all. Same RTC-memory shape as the flags above: a magic
// in the top bits, believed only after the heal's own deep-sleep wake (or a
// software reset, the older way). See
// twatchRadioHealTick().
static const uint32_t HEAL_MAGIC = 0x4EA10000u;
RTC_NOINIT_ATTR static uint32_t g_healWord;
static uint8_t s_healCount = 0;   // this boot's view of it, read once in setup
static void takeHealCount() {
    const uint32_t v = g_healWord;
    g_healWord = 0;
    s_healCount = ((esp_reset_reason() == ESP_RST_DEEPSLEEP || esp_reset_reason() == ESP_RST_SW) && (v & 0xFFFF0000u) == HEAL_MAGIC) ? (uint8_t)(v & 0xFF) : 0;
}
#endif
#if SQW_SPECTRUM
// SPECTRUM is a boot of its own: the capture needs 64 KB at one fixed address
// and the radio to itself, which a running board has neither of. The row
// restarts into it, BACK restarts out. Same RTC-memory shape as the flags
// above, and used once, so a crash in there comes back as SquachWatch.
static const uint32_t SPECBOOT_MAGIC = 0x5BEC7201u;
RTC_NOINIT_ATTR static uint32_t g_specBoot;
static bool s_specBoot = false;
static void takeSpecBoot() {
    const uint32_t v = g_specBoot;
    g_specBoot = 0;
    if (esp_reset_reason() != ESP_RST_SW || v != SPECBOOT_MAGIC) return;
    s_specBoot = SdrRadio::claimBank();
#if defined(CONFIG_IDF_TARGET_ESP32)
    // Bluetooth never runs in this boot: its reserved 60 KB joins the heap.
    if (s_specBoot) esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);
#endif
}
[[noreturn]] static void spectrumRestart(bool into) {
    g_specBoot = into ? SPECBOOT_MAGIC : 0;
    Serial.printf("[spectrum] restarting %s\n", into ? "into it" : "back to SquachWatch");
    serialDrain();
    delay(150);
    esp_restart();
    for (;;) {}
}
#endif
#if SQW_SPECTRUM
void consoleSpectrum() { spectrumRestart(true); }
#endif
static WipeBoot takeWipeBoot() {
    const uint32_t v = g_wipeBoot;
    g_wipeBoot = 0;
    if (esp_reset_reason() != ESP_RST_SW) return WipeBoot::NONE;
    if ((v & 0xFFFFFF00u) != WIPEBOOT_MAGIC) return WipeBoot::NONE;
    const uint8_t m = (uint8_t)(v & 0xFF);
    if (m == (uint8_t)WipeBoot::UNLOCKED) return WipeBoot::UNLOCKED;
    if (m == (uint8_t)WipeBoot::LOCKED)   return WipeBoot::LOCKED;
    return WipeBoot::NONE;
}

static void crashReportInit() {
    const esp_reset_reason_t r = esp_reset_reason();
#if defined(TWATCH_S3)
    takeHealCount();
#endif
    g_resetReason = r;
#if SQW_BOOT_POWEROFF
    takeWakeRestart();
    if (s_wokeFromOff) g_resetReason = ESP_RST_DEEPSLEEP;   // what it really was
#endif
#if defined(TAB5) && !defined(CROWPANEL_P4)
    // Asked before the sanity check below: a breadcrumb that is there but
    // garbled still means the RAM kept its power.
    g_resetReason = (esp_reset_reason_t)BlackBox::tab5BootReason((uint8_t)g_resetReason, g_crumb.magic == CRUMB_MAGIC);
#endif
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
#if CONFIG_IDF_TARGET_ARCH_RISCV
            // Both of these structs are architecture-specific, and the RISC-V
            // ones share no field names with the Xtensa ones -- see
            // espcoredump/include/port/riscv/esp_core_dump_summary_port.h.
            // The Xtensa exc_cause/exc_vaddr pair is mcause/mtval here.
            g_lastCrash.cause = s.ex_info.mcause;
            g_lastCrash.vaddr = s.ex_info.mtval;
            // No backtrace, and not because this is unfinished. RISC-V has no
            // windowed register ABI, so a backtrace cannot be walked on the
            // device at all: the IDF stores a raw stack dump instead and
            // expects GDB or the ELF to turn it into frames on a host. The
            // crash screen therefore shows task, PC, cause and address on this
            // board and no frames, which is the truth rather than a gap.
            g_lastCrash.btN = 0;
#else
            g_lastCrash.cause = s.ex_info.exc_cause;
            g_lastCrash.vaddr = s.ex_info.exc_vaddr;
            // The backtrace usually starts at the faulting PC itself; the
            // frames above it are the ones worth the screen space.
            uint32_t i = (s.exc_bt_info.depth && s.exc_bt_info.bt[0] == s.exc_pc) ? 1 : 0;
            uint8_t  n = 0;
            for (; i < s.exc_bt_info.depth && i < 16 && n < 4; i++) g_lastCrash.bt[n++] = s.exc_bt_info.bt[i];
            g_lastCrash.btN = n;
#endif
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
    // INTERNAL SRAM, and it has to be asked for: MALLOC_CAP_8BIT alone also
    // matches PSRAM on the boards that build with -DBOARD_HAS_PSRAM, and the
    // call hands back the larger of the two pools' blocks -- which there is
    // always PSRAM's megabytes. This is the one number read AFTER a panic, on
    // the splash card, on DIAGNOSTICS and in the black box, and the whole
    // point of it is to say whether the board died of a fragmented heap. A
    // PSRAM board was recording a figure that could not fall however little
    // internal SRAM was left, so it answered "not heap" to every crash,
    // including the heap ones.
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
#include "state.h"
#include "theme.h"
#include "detection.h"
#include "clock.h"
#include "ui_desk.h"
#include "ui_signal.h"
#include "ui_zone.h"
#include "december.h"
#include "ui_wifinets.h"
#include "log_share.h"
#include "ui_logshare.h"
#include "daily_recap.h"
// SHARE LOGS holds the WiFi radio the way an update does: nothing else may
// rest it, scan with it or call it deaf while it is serving.
static inline bool logShareActive() {
#if SQW_LOG_SHARE
    return LogShare::active();
#else
    return false;
#endif
}
#include "ui_myalerts.h"
#include "my_alerts.h"
#include "flood_bench.h"
#include "ui_boot.h"
#include "ui_clear.h"
#include "alley/alley_mode.h"   // ALLEY CAT: her cat takes the touches that land on her
#include "crowd_bench.h"
#include "ui_alert.h"
#include "tag_ring.h"
#include "ui_log.h"
#include "ui_rawscan.h"
#include "ui_watchalert.h"
#include "ui_settings.h"
#include "ui_ask.h"
#include "ui_diagnostics.h"
#include "ui_hunt.h"
#include "ui_colorcheck.h"
#include "detection_info.h"
#include "info_card.h"
#include "trail.h"
#include "ui_diary.h"
#include "ui_outfit.h"
#include "pet.h"
#include "ui_outfit_unlock.h"
#include "ui_ignorelist.h"
#include "ui_watchlist.h"
#include "ui_notice.h"
#include "ui_busy.h"
#include "ui_battery.h"
#include "ui_sayhi.h"
#include "plain_words.h"
#include "police_card.h"
#include "theater.h"        // the kilobyte the INFO page shares with its film list
#include "frame_push.h"
#include "draw_band.h"
#include "frame_prof.h"
#include "fast_sprite.h"
#if SQUACH_MESH
#include "ui_phone.h"
#include "serial_hello.h"
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_partition.h>
#endif
#include "ui_meshmenu.h"
#include "ui_meshwarn.h"
#include "meshtalk.h"
#include "ui_meshphrase.h"
#include "ui_meshcompose.h"
#include "meshtutor.h"
#include "ui_squad.h"
#include "ui_nudge.h"
#include "ui_squadupdate.h"
#include "ui_invite.h"
#include "meshmsg.h"
#endif
#include "ignore_list.h"
#include "ignore_list.h"
#include "ui_detfilter.h"
#include "ui_beaconwarn.h"
#include "ui_power.h"
#include "security.h"
#include "sd_save.h"
#include "store_room.h"
#include "ui_security.h"
#include "squachy.h"
#include "show_memory.h"
#include "cap_touch.h"
#if defined(TWATCH_S3) || defined(WS_C5_35) || defined(WS_S3_AMOLED175)
#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>
#endif
#include "touch_cal.h"
#include "serious.h"
#include "settings.h"
#include "outfit_pack.h"
#include "board_audio.h"
#include "signatures.h"
#include "ota_core.h"
#include "fastmem.h"
#if defined(BOOT_SIGNAL)
#include "updater_screen.h"
#include <Preferences.h>
#endif
#include "ota_ble.h"
#include "ota_wifi.h"
#include "ota_move.h"   // SQW_MOVE: the stepping stone opens MOVE + UPDATE after it comes in
#include "ui_update.h"
#include "ui_wifipass.h"
#include "ui_sysprops.h"
#if SQUACH_MESH
#endif
#include "status_light.h"
#include "ui_light.h"
#if SQUACH_LORA
#include "ui_lorachat.h"
#include "ui_lorahome.h"
#include "ui_lorasettings.h"
#endif

// Two CYD board variants are supported from this one firmware:
//   - jczn_2432s028r (original): resistive XPT2046 touch on its own
//     dedicated SPI bus, backlight on GPIO21. Confirmed against
//     Espressif's official board-variant file for this exact board
//     (arduino-esp32 variants/jczn_2432s028r/pins_arduino.h):
//       display: DC=2 MISO=12 MOSI=13 SCK=14 CS=15 BL=21  (VSPI, via TFT_eSPI)
//       touch:   CS=33 IRQ=36 SCK=25  MOSI=32 MISO=39      (independent bus)
//   - JC2432W328C: capacitive CST816/CST820 touch over I2C, backlight
//     on GPIO27. Confirmed empirically against a physical unit: same
//     display driver/pins as above, touch chip answers at I2C 0x15 on
//     SDA=33/SCL=32 with a reset pulse on GPIO25.
// Both variants route their touch controller through the same
// GPIO25/32/33 trio (SPI vs I2C), so probing for the I2C chip at boot
// tells us which board this is — see setup().
//   - ESP32-3248S035R (3.5", built separately as env:cyd35): resistive
//     XPT2046 again, CS=33 sharing the *display's* SPI bus (SCK/MOSI/
//     MISO = 14/13/12) instead of getting a dedicated peripheral —
//     this board has no capacitive-touch chip at all, so the I2C probe
//     below is skipped entirely rather than just failing. Raw reads go
//     through TFT_eSPI's own touch accessors, same as AWOK below, not
//     the standalone XPT2046_Touchscreen library — a separate SPIClass
//     on the same physical bus as TFT_eSPI produced constant garbage
//     reads and a free-running IRQ when that was tried.
//   - AWOK 2.4" (Marauder V6.1, built separately as env:awok): resistive
//     XPT2046 sharing the display's VSPI bus like cyd35, read the same
//     way. The constructor still gets
//     built below regardless of board (it costs nothing unused), but
//     neither AWOK nor cyd35 ever calls touch.begin() or
//     touchSPI.begin() on it.
// Boards whose resistive touch chip shares the DISPLAY's SPI bus rather than
// getting a dedicated one. Two peripherals driving one set of pins is the
// thing this avoids: the XPT2046_Touchscreen library is never begin()'d on
// any of them, and raw reads go through TFT_eSPI's own accessors.
//
// Every board's raw values then go through the same TouchFit mapping (see
// pollTouch()). The two names below survive for what still differs:
//
//   TOUCH_ON_DISPLAY_BUS  -- AWOK. Reads through the same filter TFT_eSPI's
//     getTouch() applied (rawReadFiltered()), as the 3.5" does, and may have
//     an old TFT_eSPI calibration blob to convert for SKIP.
//
//   TOUCH_RAW_SHARED_BUS  -- the RL Phantom's resistive variant. A plain
//     pressure-gated raw read, and the 2.8"-style old calibration.
#if defined(AWOK)
    #define TOUCH_ON_DISPLAY_BUS 1
#endif
#if defined(RLPHANTOM_R)
    #define TOUCH_RAW_SHARED_BUS 1
#endif
// Everything that is true of BOTH: no dedicated touch peripheral, so nothing
// ever calls touch.begin()/touchSPI.begin().
#if defined(TOUCH_ON_DISPLAY_BUS) || defined(TOUCH_RAW_SHARED_BUS)
    #define TOUCH_SHARES_DISPLAY_BUS 1
#endif

#if defined(CYD35R)
    #define TOUCH_SCK  TFT_SCLK
    #define TOUCH_MOSI TFT_MOSI
    #define TOUCH_MISO TFT_MISO
#elif defined(TOUCH_SHARES_DISPLAY_BUS)
    // No dedicated touch bus on AWOK — TFT_eSPI drives touch on the
    // display's own VSPI. Values below are placeholders so the compile
    // still works; the AWOK branches skip touchSPI.begin() entirely.
    #define TOUCH_SCK  TFT_SCLK
    #define TOUCH_MOSI TFT_MOSI
    #define TOUCH_MISO TFT_MISO
#elif defined(ZLX_ESP32_2)
    #define TOUCH_SCK  4
    #define TOUCH_MOSI 5
    #define TOUCH_MISO 3
#else
    #define TOUCH_SCK  25
    #define TOUCH_MOSI 32
    #define TOUCH_MISO 39
#endif
// AWOK's user setup already #defines TOUCH_CS=21 (pulled in via the
// -include in platformio.ini) — awok_user_setup.h's TFT_eSPI touch
// path needs that value armed, so this can't unconditionally redefine
// it to 33 the way the other two boards share.
#ifndef TOUCH_CS
#if defined(ZLX_ESP32_2)
#define TOUCH_CS   23
#else
#define TOUCH_CS   33
#endif
#endif
#if defined(ZLX_ESP32_2)
#define TOUCH_IRQ  25
#else
#define TOUCH_IRQ  36
#endif
#define CAP_SDA    33
#define CAP_SCL    32
#define CAP_RST    25
// Backlight brightness (Settings menu): all three boards' backlight
// pins are driven at boot regardless of which one is actually wired
// (see the digitalWrite(HIGH) comment in setup() — same reasoning
// applies here), each on its own LEDC channel so ledcWrite can dim
// whichever one is real without needing to know which board this is.
// AWOK's BL sits on GPIO32; the other boards' pins (21, 27) are simply
// unused GPIOs on AWOK, so driving all three is harmless.
#define BL_PIN_ORIG 21
#if defined(WT32SC01)
#define BL_PIN_CAP  23   // the WT32-SC01's backlight
#else
#define BL_PIN_CAP  27
#endif
#define BL_PIN_AWOK 32
#if defined(SQW_SMALL)
#define BL_PIN_S3   38   // the StickS3's and the Cardputer ADV's
#elif defined(WS_S3_35)
#define BL_PIN_S3   6    // the Waveshare 3.5"'s, straight from the pin (HIGH is on)
#elif defined(FREENOVE_S3_35)
#define BL_PIN_S3   41   // the Freenove 3.5"'s, through a BSS138 (HIGH is on)
#elif defined(MEOWKIT)
#define BL_PIN_S3   42   // the MeowKit's, ACTIVE LOW: LEDC drives it inverted (MeowKit::backlightAttach)
#elif defined(TDECK_PLUS)
#define BL_PIN_S3   42   // the T-Deck's 16-step driver chip: HIGH is full, pulses step it (tdeckBacklight)
#elif defined(NMTECH28)
#define BL_PIN_S3   6    // the NMTech 2.8's (HIGH is on); the stock firmware PWMs it too
#else
#define BL_PIN_S3   45   // the T-Watch S3's and the Freenove S3's, both
#endif
#define BL_CH_ORIG  0
#define BL_CH_CAP   1
#define BL_CH_AWOK  2

// PANEL_NEEDS_INVERSION, the panel's own colour baseline, and why it is
// XORed with Settings::inverted(): include/panel_colors.h (the updater
// draws with the same rules).
#include "panel_colors.h"

// TFT_eSprite::createSprite() no-ops (returns the existing buffer
// untouched) if the sprite is already created, so the only way to
// reuse an already-allocated buffer at a new width/height is to poke
// its own bookkeeping fields directly -- createSprite() itself does
// nothing more than this plus the calloc. Both are protected in
// TFT_eSPI/TFT_eSprite, reachable from a subclass. This only produces
// a *valid* buffer when the new w*h matches what was actually
// allocated -- true here because every rotation of a rectangular
// panel needs the same total pixel count (320x240 and 240x320 are
// both 76800 pixels), so one boot-time allocation covers every
// orientation forever and rotate never needs to free/realloc again.
// ...and it sits on FastSprite, which takes over the sprite's slow
// primitives; see fast_sprite.h.
class ResizableSprite : public FastSprite {
public:
    explicit ResizableSprite(TFT_eSPI* tft) : FastSprite(tft) {}
    void resizeInPlace(int16_t w, int16_t h) {
        if (!_created) return;
        _iwidth = _dwidth = _bitwidth = w;
        _iheight = _dheight = h;
        cursor_x = 0;
        cursor_y = 0;
        _sx = 0;
        _sy = 0;
        _sw = w;
        _sh = h;
        rotation = 0;
        setViewport(0, 0, _dwidth, _dheight);
        setPivot(_iwidth / 2, _iheight / 2);
    }
#if defined(ESP32) && !defined(CYD35)
    // For taking back a buffer that was lent out. The allocator only looks
    // for room a size bracket ABOVE the one asked for, so the hole this very
    // buffer left (76,816 bytes for 76,801) is never found, and the board drew
    // straight to the panel at 1 fps until a restart. What it does admit to is
    // taken first, then stretched over the rest of the same hole.
    bool createStretched(int16_t w, int16_t h) {
        const size_t need = (size_t)w * h + 1, most = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
        if (most < need * 3 / 4 || !createSprite(w, (int16_t)std::min((size_t)h, (most - 1) / w))) return false;
        uint8_t* p = (uint8_t*)heap_caps_realloc(_img8, need, MALLOC_CAP_8BIT);
        if (!p) { deleteSprite(); return false; }
        _img8 = _img8_1 = _img8_2 = _img4 = p;
        _img = (uint16_t*)p;
        resizeInPlace(w, h);
        return true;
    }
#endif
};

// ---- Globals ----
#if defined(CROWPANEL7)
// Not a TFT_eSPI: an 800x480 RGB parallel panel driven by ESP-IDF's esp_lcd, wearing
// TFT_eSPI's interface because `canvas` below upcasts the sprite to the
// device type and only this hierarchy gives the two a common base. Nothing
// is ever sent to an SPI display bus on this board -- see the header.
CrowPanelTFT        tft;
#elif defined(TAB5)
// Likewise not a TFT_eSPI: a MIPI-DSI panel driven by M5GFX, wearing the
// library's interface for the same reason -- see tab5_display.h.
Tab5TFT             tft;
#elif defined(CORES3)
CoreS3Display       tft;
#elif defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO)
// Likewise not a TFT_eSPI: an ST77922 on a four-lane QSPI bus, wearing the
// library's interface for the same reason -- see qspi_display.h.
QspiTFT             tft;
#elif defined(WS_S3_AMOLED175)
// And a CO5300 on a four-lane QSPI bus, drawing the T-Watch's 240x240 canvas
// for the push to scale onto the round panel -- see co5300_display.h.
Co5300TFT           tft;
#else
TFT_eSPI            tft = TFT_eSPI();
#endif
// All screens draw into this off-screen buffer, pushed to the physical
// display in one shot at the end of each loop(). Without it, every
// screen's erase-then-redraw sequence is briefly visible on real
// hardware — most noticeable as flickering text.
//
// cyd35 exception: at 320x480 this sprite needs ~150KB contiguous heap
// (8-bit), and that board's largest free block measured ~110KB on real
// hardware (no PSRAM, and WiFi/BLE fragment the heap before setup()
// even runs) -- createSprite() reliably fails there. Rather than a
// banded/partial-height rewrite of every draw call, cyd35 skips the
// double buffer entirely and draws straight to the panel via `canvas`
// below, accepting the erase/redraw flicker the buffer normally hides.
ResizableSprite     frame = ResizableSprite(&tft);
// A pointer, not a reference: confirmed on real hardware that
// re-createSprite()'ing `frame` after a rotation can fail even with
// generous total free heap (NimBLE/WiFi churn fragments it -- see the
// rotate handler in loop()). When that happens we permanently fail
// over to drawing straight into `tft` for the rest of the session,
// same tradeoff cyd35 already accepts by default -- which needs
// `canvas` to be reseatable at runtime, not bound once at startup.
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
// Set once in setup() by probing for the capacitive controller —
// decides which branch pollTouch() takes for the rest of the run.
bool                usingCapTouch = false;
// Set false if a post-boot frame.createSprite() ever fails (rotate —
// see loop()). cyd35's CLEAR screen checks this to fall back from its
// banded render to direct-to-tft; the other board's `canvas` pointer
// gets reseated to &tft directly at the point of failure instead.
bool                frameBufferOk = true;
#if SENSE_ARENA
// The frame buffer HUMAN SENSING can borrow half of: the plain 8-bit sprite
// the size of the screen, pushed by FramePush (which takes a buffer and a
// row count, so the top half can go to either half of the panel).
static bool senseArenaUsable() {
    return frameBufferOk && canvas == &frame && frame.created() && frame.buf() &&
           frame.getColorDepth() == 8 && frame.bufW() == tft.width() && frame.bufH() == tft.height() &&
           (frame.bufH() & 1) == 0 && FramePush::available() && FramePush::enabled();
}
// Lent at the start of a visit, taken back once senseCydStop() and
// SenseStore::end() are done with it.
static void senseArenaTake() {
    const size_t half = (size_t)frame.bufW() * (size_t)(frame.bufH() / 2);
    SenseArena::set(frame.buf() + half, half);
    s_senseArenaOn = true;
    s_senseArenaVisit = true;
    // Anything drawn outside drawTwoBand (the screen-change glitch, a stray
    // overlay) is clipped to the top half from here on, so nothing paints
    // over what sensing keeps below it.
    frame.setRowCap(frame.bufH() / 2);
    frame.setViewportCapped(0, 0, frame.bufW(), frame.bufH());
    Serial.printf("[sense] buffers in the frame's lower half (%u bytes); Bluetooth stays on\n", (unsigned)half);
}
static void senseArenaGive() {
    if (!s_senseArenaOn) return;
    SenseArena::set(nullptr, 0);
    s_senseArenaOn = false;
    frame.setRowCap(0);
    frame.resetViewport();
    // What sensing kept there is not a picture. A screen entered through
    // senseArenaLeave() draws over it in its Init; one entered any other way
    // at least gets a blank lower half rather than noise.
    frame.fillRect(0, frame.bufH() / 2, frame.bufW(), frame.bufH() - frame.bufH() / 2, Theme::BG);
    FramePush::invalidate();
}
// Leaving the screen with the buffer lent out. Called first thing by the
// screens sensing exits to (the main screen, SETTINGS, WIFI ADD, the lock),
// so sensing lets go of the bottom half BEFORE the next screen's Init draws:
// that Init would otherwise be clipped to the top half. The loop's sensing
// block puts the detector back on its next pass, as it always has.
static bool s_senseLeftEarly = false;
static void senseArenaLeave() {
    if (!s_senseArenaOn) return;
    senseCydStop();
    SenseStore::end();
    senseArenaGive();
    s_senseLeftEarly = true;
}
#endif
#if SQW_PUSH_ASYNC
// The frame the push task is reading while the loop draws into `frame`'s
// own; the two trade places every pushFrame(). See FramePush::asyncSubmit().
static uint8_t*     s_frameB = nullptr;
// The screen the last pushed frame belonged to. A new one is carried across
// into the other buffer once (see pushFrame()).
static int          s_pushedState = -1;
// A screen that draws only what changes says so here each time it has: the
// other buffer gets a copy of that frame as well.
static bool         s_frameKeep = false;
#endif
#if defined(NM_CYD_C5) && !defined(WS_C5_35) && !defined(ZLX_ESP32_2)
// The touch sample pushFrame() takes while the bus is free, for pollTouch().
// The C5's touch shares the display's SPI bus; the Freenove S3's is on I2C
// and reads whenever it likes. (Not WS_C5_35: its FT6336 is on I2C too, so it
// reads directly and skips this shared-bus deferral. Also not ZLX_ESP32_2)
static bool         s_tsValid = false, s_tsDown = false;
static int16_t      s_tsA = 0, s_tsB = 0;
static bool readTouchRaw(int16_t& a, int16_t& b);
#endif
DetectionEngine     engine;
AppState            state     = AppState::BOOT;
uint32_t            bootStart = 0;
uint32_t            alertStart= 0;
uint32_t            watchAlertStart = 0;
// Set by the power-saver timer in loop(). Kept out of Settings on purpose:
// it is a live state, not a preference, and it must never be persisted --
// coming back from a reboot into a dimmed screen with no memory of why would
// look exactly like a broken backlight.
static bool         s_screenDimmed = false;
uint32_t            lastTouch = 0;
bool                prevTouchValid = false; // last frame's tp.valid, for true press/release edge detection (see loop())
DetectionType       lastAlertType = DetectionType::UNKNOWN;
Confidence          lastAlertConf = Confidence::HIGH_CONF;
uint32_t            lastAlertHits = 1; // times this exact MAC+type has ever matched — see Squachy's "seen before" reaction
int8_t              lastAlertRssi = 0; // signal strength of that hit — scales how hard Squachy reacts to it
const uint16_t      TOUCH_DEBOUNCE_MS = 200;
// The longest a touch can last and still be a tap on a list. A thumb that
// rests on a row for longer was reaching in to scroll, not choosing -- people
// kept opening rows they were only scrolling past -- so a long touch that
// never moved is spent, not acted on. Long presses that mean something (a
// LOG row's WATCH/HUNT) are timed separately and unaffected.
static const uint32_t TAP_MAX_MS = 500;

#if SQUACH_MESH
// Why there is no free roll to make, for the key and the journal's row.
__attribute__((unused)) static void freeRollToast() {
    static char b[40];
    if (Encounters::level() == 0) { Theme::showToast("FREE ROLL", "Random encounters are off", Theme::AMBER); return; }
    const unsigned m = Encounters::freeInMin();
    snprintf(b, sizeof b, "Next one in %uh %02um of running", m / 60, m % 60);
    Theme::showToast("NO ROLL YET", b, Theme::AMBER, 2200);
}
// The P key on the boards with a keyboard. For everybody it throws the free
// roll's die when one is waiting. For anybody who has done the
// unlock-everything hold it is the next dice scene instead, now: a roll that
// misses, a 1, each of the nine the dice pick in turn, a 20, and the mimic.
// Those are only played: the FIELD JOURNAL does not count them. Not in TERMINAL MODE, where
// nothing could play one and it would sit waiting, holding up the real dice.
__attribute__((unused)) static void diceSceneKey() {
    if (Settings::boringMode()) return;
    if (!Squachy::superUnlocked()) {
        if (!uiClearFreeRoll()) freeRollToast();
        return;
    }
    static uint8_t n = 0;
    if (n == 0)       Encounters::forceMiss(3);
    else if (n == 1)  Encounters::forceMiss(1);
    else if (n == 11) Encounters::force(Encounters::Kind::DRIFTER, true, false);
    else if (n == 12) Encounters::force(Encounters::Kind::MIMIC, false, false);
    else              Encounters::force((Encounters::Kind)(n - 2), false, false);
    Serial.printf("[keys] P: dice scene %u of 13\n", (unsigned)n + 1);
    n = (uint8_t)((n + 1) % 13);
}
#endif

// Hidden "unlock every Squachy outfit" gesture: hold the third button (DESK)
// for CLR_UNLOCK_HOLD_MS on the CLEAR screen (see the CLEAR case's touch
// handling in loop()) -- replaces a fragile 11-tap sequence that broke once
// SCAN stopped being a no-op there. The name is from when that button was CLR.
// The ALERT screen carries real information (type, confidence, MAC,
// RSSI) — tapping it away is the expected dismiss, but the automatic
// fallback still needs to actually clear itself in a reasonable time
// if nobody's there to tap it.
const uint32_t      ALERT_AUTO_DISMISS_MS = 10000;
// A card that waited in the pile gets a shorter turn: five cards in a row at
// ten seconds each was most of a minute of alerts in a busy street. The
// first card keeps its ten; everything behind it is in the LOG anyway.
const uint32_t      ALERT_QUEUED_DISMISS_MS = 4000;
// Longer than an alert's: this one is a reward, not a warning, and the
// reveal animation alone eats the first second of it.
const uint32_t      OUTFIT_UNLOCK_AUTO_MS = 12000;
// TFT_eSPI rotation: all four orientations are supported (0/2 portrait,
// 1/3 landscape), cycled in order by the rotate button in the title
// bar -- except AWOK, which has no rotate button (see loop()) and
// stays fixed at its case's one physical orientation, confirmed on
// real hardware to be portrait/rotation 0.
#if defined(AWOK)
uint8_t             screenRotation = 0;
#else
uint8_t             screenRotation = 1;
#endif
// The Tab5 and the 7in CrowPanel draw landscape only: their display shims
// ignore setRotation(). A rotate there turned the touch map but not the
// picture, so every tap landed somewhere else, and the saved rotation kept
// it that way across power cycles. Those boards stay at rotation 0 (their
// DEFAULT_ROTATION: landscape as wired, and the frame TouchFit's built-in
// map expects) and show no rotate button. v1.51.0 left them at this file's
// default of 1 instead, which turned every tap a quarter turn -- reported on
// a Tab5 2026-11-30.
// The Wio Tracker L2 Pro is fixed too, but its panel is portrait as wired:
// it stays at 1, its landscape, as PR #170 ran it.
// The 1.75C too: a square canvas on a round panel has no landscape, and the
// shim ignores setRotation() the same way (co5300_display.h).
#if defined(TAB5) || defined(CROWPANEL7) || defined(WIO_TRACKER_L2_PRO) || defined(WS_S3_AMOLED175)
#define SQW_FIXED_LANDSCAPE 1
#endif
// Timestamp of the last screen/rotation change — drives a brief CRT
// tear/glitch overlay on the new frame so transitions have some punch
// instead of just snapping straight to the next screen.
uint32_t            transitionStart = 0;
static const uint32_t TRANSITION_MS = 220;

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
#if defined(CORES3)
    tft.swapRedBlue(Settings::rgbSwapped());
#elif defined(WIO_TRACKER_L2_PRO)
    FramePush::busLock();
    WioL2::colorOrder(Settings::rgbSwapped());
    FramePush::busUnlock();
#else
#ifdef TFT_RGB_ORDER
    bool baselineBgr = (TFT_RGB_ORDER != TFT_RGB);
#else
    bool baselineBgr = true;
#endif
    bool wantBgr = baselineBgr != Settings::rgbSwapped();
    uint8_t bits = madctlRotationBits(screenRotation) | (wantBgr ? MADCTL_BGR : 0);
    tft.writecommand(MADCTL_CMD);
    tft.writedata(bits);
#endif
}

// ---- Touch helpers ----
struct TouchPoint { bool valid; int x; int y; };

#if defined(ZLX_ESP32_2)
static uint16_t zlxSoftSpiXfer16(uint8_t cmd) {
    digitalWrite(TOUCH_CS, LOW);
    for (int i = 7; i >= 0; i--) {
        digitalWrite(TOUCH_MOSI, (cmd >> i) & 1);
        digitalWrite(TOUCH_SCK, HIGH);
        delayMicroseconds(1);
        digitalWrite(TOUCH_SCK, LOW);
        delayMicroseconds(1);
    }
    uint16_t val = 0;
    for (int i = 15; i >= 0; i--) {
        digitalWrite(TOUCH_SCK, HIGH);
        delayMicroseconds(1);
        if (digitalRead(TOUCH_MISO)) val |= (1u << i);
        digitalWrite(TOUCH_SCK, LOW);
        delayMicroseconds(1);
    }
    digitalWrite(TOUCH_CS, HIGH);
    return val >> 4;
}
#endif

// Defined further down with the other raw readers, but pollTouch() needs it
// above them on the boards whose touch shares the display bus: there is no
// dedicated peripheral to read from, so the raw values come through here.
static bool rawReadResistive(int16_t& a, int16_t& b);

// CST816/CST820 native coordinate range — factory defaults measured
// against one specific JC2432W328C unit's 4 corners in landscape
// (rotation 1). Not const: overwritten at boot if a saved calibration
// exists (see loadOrDefaultCal()/TouchCal), and by the long-press
// calibration flow (see checkCalibrationTrigger()).
#if defined(CROWPANEL7)
// The GT911 reports panel pixels, so these make initTouchFit()'s affine map a
// plain divide by CROWPANEL_SCALE (2 here, 1 in the -native build) -- no
// calibration is needed or wanted.
static uint16_t CAP_NX_MIN = CROW_CAP_NX_MIN, CAP_NX_MAX = CROW_CAP_NX_MAX;
static uint16_t CAP_NY_MIN = CROW_CAP_NY_MIN, CAP_NY_MAX = CROW_CAP_NY_MAX;
#elif defined(TAB5)
// M5GFX reports panel pixels of the rotated panel; a divide by TAB5_SCALE.
static uint16_t CAP_NX_MIN = TAB5_CAP_NX_MIN, CAP_NX_MAX = TAB5_CAP_NX_MAX;
static uint16_t CAP_NY_MIN = TAB5_CAP_NY_MIN, CAP_NY_MAX = TAB5_CAP_NY_MAX;
#elif defined(WIO_TRACKER_L2_PRO)
static uint16_t CAP_NX_MIN = 239, CAP_NX_MAX = 0;
static uint16_t CAP_NY_MIN = 319, CAP_NY_MAX = 0;
#elif defined(WS_S3_35)
// The Waveshare 3.5"'s FT6336 reports the panel's own 320x480 pixels (Waveshare's
// examples hand them to the display unscaled), so until a five-target
// calibration is saved the map is the identity. The generic default below is a
// 2.8" board's 32..166 x 10..308, which put every tap past x=166 on the right
// edge: a screen that "felt smaller".
static uint16_t CAP_NX_MIN = 0, CAP_NX_MAX = 320;
static uint16_t CAP_NY_MIN = 0, CAP_NY_MAX = 480;
#elif defined(FREENOVE_S3_35)
// The ST77922's own touch reports panel pixels too: a pass-through.
static uint16_t CAP_NX_MIN = St77922Touch::NX_MIN, CAP_NX_MAX = St77922Touch::NX_MAX;
static uint16_t CAP_NY_MIN = St77922Touch::NY_MIN, CAP_NY_MAX = St77922Touch::NY_MAX;
#elif defined(WS_S3_AMOLED175)
// Cst9217::read() reports the app's 240x240 canvas pixels (it undoes the
// mirror and the scale itself): a pass-through.
static uint16_t CAP_NX_MIN = Cst9217::NX_MIN, CAP_NX_MAX = Cst9217::NX_MAX;
static uint16_t CAP_NY_MIN = Cst9217::NY_MIN, CAP_NY_MAX = Cst9217::NY_MAX;
#elif defined(WAVESHARE_C5)
// The CST3530 is expected to report the panel's own 240x320 pixels (Waveshare's
// demo hands its numbers to LVGL unscaled). A starting point only: the
// five-target calibration still runs on first boot.
static uint16_t CAP_NX_MIN = 0, CAP_NX_MAX = 239;
static uint16_t CAP_NY_MIN = 0, CAP_NY_MAX = 319;
#elif defined(CORES3)
static uint16_t CAP_NX_MIN = 0, CAP_NX_MAX = 240;
static uint16_t CAP_NY_MIN = 0, CAP_NY_MAX = 320;
#elif defined(MEOWKIT)
// The FT6336 reports the panel's own 240x320 pixels in its native portrait
// frame (register X across the short side, Y down the long one), the same
// frame the panel's rotation 0 draws in: a pass-through, and initTouchFit()
// turns it with the screen.
static uint16_t CAP_NX_MIN = 0, CAP_NX_MAX = TFT_WIDTH - 1;
static uint16_t CAP_NY_MIN = 0, CAP_NY_MAX = TFT_HEIGHT - 1;
#elif defined(WS_C5_35)
// The FT6336 reports the panel's own 320x480 pixels (WsTouch::read() drops
// anything outside them). Without this the 3.5" fell through to the 2.8"
// ranges below, so a board that timed out of the first-boot calibration put
// taps nowhere near the finger -- most of them on the rotate button.
static uint16_t CAP_NX_MIN = 0, CAP_NX_MAX = TFT_WIDTH - 1;
static uint16_t CAP_NY_MIN = 0, CAP_NY_MAX = TFT_HEIGHT - 1;
#else
static uint16_t CAP_NX_MIN = 32,  CAP_NX_MAX = 166;
static uint16_t CAP_NY_MIN = 10,  CAP_NY_MAX = 308;
#endif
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

#if defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
// TFT_eSPI::setTouch()'s own calibration format, as older firmware saved it
// on AWOK and the 3.5": [0] and [2] are the raw readings at the low edge of
// each axis, [1] and [3] the SPANS from there (calibrateTouch() subtracts
// before it exports), and [4] a bitflag byte where only bits 0-2
// (swap/invert_x/invert_y) mean anything -- see Touch.cpp. Checked before it
// is trusted, since an interrupted NVS write is a confirmed real-world way
// to get garbage here. Both boards are resistive, so the resistive floor.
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

// The phone app's emulator changes its panel while it runs (sim/main_wasm.cpp,
// sw_resize): the band above the lists is the board's own upright screen, full
// screen is phone-shaped. The sim's sprite re-buffers itself on a resizeInPlace()
// to a new size, which a board's never could. The touch fit is rebuilt for the new
// panel too: kept from boot, it stretched a tap near the bottom of the 240x320 band
// past the button bar, so LOG and DESK never answered. Only the emulator calls
// this; on a board it is a few bytes nobody reaches.
void simResizeFrame(int w, int h) {
    if (frame.created()) frame.resizeInPlace((int16_t)w, (int16_t)h);
    const int n0 = w < h ? w : h, n1 = w < h ? h : w;      // the panel's own upright frame
    // With the ranges of whichever digitiser this build reads: the browser's
    // T-Deck build answers in the capacitive chip's numbers (sim/gt911_sim.cpp).
    s_touchFit = usingCapTouch
        ? TouchFit::fromRanges(CAP_NX_MIN, CAP_NX_MAX, CAP_NY_MIN, CAP_NY_MAX, n0, n1)
        : TouchFit::fromRanges(RAW_X_MIN, RAW_X_MAX, RAW_Y_MIN, RAW_Y_MAX, n0, n1);
}

// Where s_touchFit came from, for the diagnostics screen and for deciding
// whether boot has to ask for a calibration.
enum class CalSource : uint8_t { BUILT_IN, OLD_SAVED, SAVED };
static CalSource s_calSource = CalSource::BUILT_IN;

#if defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
// ---- Calibrations older firmware saved through TFT_eSPI ----
// AWOK and the 3.5" used to hand touch to TFT_eSPI's calibrateTouch() /
// getTouch(). Its blob is only read now, once, so an owner who SKIPs the
// new calibration keeps the touch they had: fromTftEspi() turns it into a
// Fit. The 3.5" kept one per rotation, because the blob bakes in the
// rotation it was taken at; any one of them is enough for a Fit, which
// does not.
#if defined(CYD35R)
static const char* TFT_ESPI_TOUCH_NS = "cyd35touch";
#else
static const char* TFT_ESPI_TOUCH_NS = "awoktouch";
#endif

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
        const bool same = (r & 1) == (screenRotation & 1);
        rw = same ? w : h;
        rh = same ? h : w;
    };
    uint16_t blob[5];
#if defined(CYD35R)
    for (uint8_t i = 0; i < 4; i++) {
        const uint8_t r = (uint8_t)((screenRotation + i) & 3);   // this rotation's first
        char key[8];
        snprintf(key, sizeof(key), "cal5_%u", r);
        if (!loadTftEspiBlob(key, blob)) continue;
        int rw, rh;
        dims(r, rw, rh);
        if (TouchFit::fromTftEspi(blob, r, rw, rh, out)) return true;
    }
    return false;
#else
    // AWOK has no rotate button, so its one blob was taken in the rotation
    // it is in now.
    if (!loadTftEspiBlob("cal5", blob)) return false;
    int rw, rh;
    dims(screenRotation, rw, rh);
    return TouchFit::fromTftEspi(blob, screenRotation, rw, rh, out);
#endif
}
#endif  // TOUCH_ON_DISPLAY_BUS || CYD35

static bool readTouchRaw(int16_t& a, int16_t& b);

// The raw touch reading for anything in the loop: pollTouch() and the
// DIAGNOSTICS screen's raw line. On the C5 touch shares the SPI bus with the
// panel and the push runs in a task of its own, so a read from the loop
// either waited for the frame in flight (the push went serial again, pre
// 15 ms, measured) or -- unlocked, as DIAGNOSTICS had it -- talked over it.
// So the sample is taken in pushFrame(), in the moment between one push
// finishing and the next starting, when the bus is free, and this only
// consumes it. Everywhere else it is the plain read.
static bool sampleTouchRaw(int16_t& a, int16_t& b);

#if defined(CORES3)
static int16_t wakeTouchA, wakeTouchB;
static bool wakeTouchPending;
#endif
static bool touchDuringWait() {
    int16_t a, b;
    if (!sampleTouchRaw(a, b)) return false;
#if defined(CORES3)
    wakeTouchA = a;
    wakeTouchB = b;
    wakeTouchPending = true;
#endif
    return true;
}

static bool sampleTouchRaw(int16_t& a, int16_t& b) {
#if defined(NM_CYD_C5) && !defined(WS_C5_35) && !defined(ZLX_ESP32_2)
    if (s_tsValid) { a = s_tsA; b = s_tsB; return s_tsDown; }
    FramePush::busLock();
    const bool down = readTouchRaw(a, b);
    FramePush::busUnlock();
    return down;
#else
    return readTouchRaw(a, b);
#endif
}

// Read by the small boards' cursor stops below; defined here, ahead of them. See their use in
// the LOG and ALERT screens for what they mean.
static uint32_t s_logClearArmedAt = 0;  // LOG's CLR tapped once; a second tap clears
// Settings opened one of its own screens and the user has not been home
// since: coming back to Settings resumes the page and scroll they left.
static bool s_settingsTrip = false;
static const uint32_t LOG_CLEAR_ARM_MS = 3000;
static bool s_infoPending    = false;   // MORE INFO is up
static bool s_scanPickerOpen = false;  // CLEAR's SCAN picker [BLE][WIFI][BACK] is up (SERIOUS MODE; SCAN just starts otherwise)
// SCAN: the radio listening now, or in SERIOUS MODE the one asked for. Over
// once it is done; everyone else's goes on to WiFi first.
static bool s_rawScanIsBle = true;
static bool s_rawScanOver = false;
static uint32_t s_rawScanAt = 0;       // when this half of it began
static bool s_fob = false;             // StickS3 FOB MODE: CLEAR with no chrome, no stops

#if defined(CARDPUTER_ADV)
// ---- EXT SCREEN: a second panel on the Cardputer's EXT header -----------------
// A 2.8" ILI9341 (320x240) wired the way its owner's radar project has it:
// CS 5, RST 3, DC 6, MOSI 14, SCK 40, backlight on 5 V. TFT_eSPI drives one
// panel a build, and that is the built-in one, so this is a small driver of
// its own on the other SPI host: the main scene is drawn into an 8-bit sprite
// and sent as 16-bit rows. With it on, Squachy lives on the big screen and
// the built-in one is left for the menus.
static const int   EXT_CS = 5, EXT_RST = 3, EXT_DC = 6, EXT_MOSI = 14, EXT_SCK = 40;
SPIClass           g_cardSpi(HSPI);   // shared with the SD slot (sd_log.cpp)
static TFT_eSprite frameExt = TFT_eSprite(&tft);
static bool        s_extOk = false;        // the panel was set up and its frame allocated
static bool        s_extOn = false;        // and it is being drawn
static uint8_t     s_extMad = 0xE8;        // MADCTL: landscape, the right way up on its owner's bench
static uint16_t    s_extLut[256];          // 8-bit colour -> 16-bit, bytes already in wire order
volatile int8_t    g_consoleExt = -1;      // EXT ON / EXT OFF / EXT ROT, for the bench

static void extCmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) {
    digitalWrite(EXT_DC, LOW);
    digitalWrite(EXT_CS, LOW);
    g_cardSpi.write(c);
    digitalWrite(EXT_DC, HIGH);
    if (n) g_cardSpi.writeBytes(d, n);
    digitalWrite(EXT_CS, HIGH);
}
static void extMadctl() {
    g_cardSpi.beginTransaction(SPISettings(27000000, MSBFIRST, SPI_MODE0));
    extCmd(0x36, &s_extMad, 1);
    g_cardSpi.endTransaction();
}
static bool extBegin() {
    if (s_extOk) return true;
    pinMode(EXT_CS, OUTPUT);  digitalWrite(EXT_CS, HIGH);
    pinMode(EXT_DC, OUTPUT);  digitalWrite(EXT_DC, HIGH);
    pinMode(EXT_RST, OUTPUT);
    digitalWrite(EXT_RST, HIGH); delay(5);
    digitalWrite(EXT_RST, LOW);  delay(20);
    digitalWrite(EXT_RST, HIGH); delay(150);
    g_cardSpi.begin(EXT_SCK, 39, EXT_MOSI, -1);   // MISO 39 is the SD card's, on the same bus
    // The init list its owner's project sends, command then data.
    static const uint8_t INIT[] = {
        0xEF, 3, 0x03, 0x80, 0x02,
        0xCF, 3, 0x00, 0xC1, 0x30,
        0xED, 4, 0x64, 0x03, 0x12, 0x81,
        0xE8, 3, 0x85, 0x00, 0x78,
        0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
        0xF7, 1, 0x20,
        0xEA, 2, 0x00, 0x00,
        0xC0, 1, 0x23,
        0xC1, 1, 0x10,
        0xC5, 2, 0x3E, 0x28,
        0xC7, 1, 0x86,
        0x3A, 1, 0x55,                  // 16 bits a pixel
        0xB1, 2, 0x00, 0x18,
        0xB6, 3, 0x08, 0x82, 0x27,
        0xF2, 1, 0x00,
        0x26, 1, 0x01,
        0xE0, 15, 0x0F,0x31,0x2B,0x0C,0x0E,0x08,0x4E,0xF1,0x37,0x07,0x10,0x03,0x0E,0x09,0x00,
        0xE1, 15, 0x00,0x0E,0x14,0x03,0x11,0x07,0x31,0xC1,0x48,0x08,0x0F,0x0C,0x31,0x36,0x0F,
    };
    g_cardSpi.beginTransaction(SPISettings(27000000, MSBFIRST, SPI_MODE0));
    for (size_t i = 0; i < sizeof INIT; i += 2 + INIT[i + 1]) extCmd(INIT[i], INIT + i + 2, INIT[i + 1]);
    extCmd(0x36, &s_extMad, 1);
    extCmd(0x11); delay(120);
    extCmd(0x29); delay(20);
    g_cardSpi.endTransaction();
    for (int i = 0; i < 256; i++) {
        const uint16_t c = tft.color8to16((uint8_t)i);
        s_extLut[i] = (uint16_t)((c >> 8) | (c << 8));
    }
    frameExt.setColorDepth(8);
    s_extOk = frameExt.createSprite(320, 240) != nullptr;
    Serial.printf("[ext] ILI9341 on the EXT header: %s (heap %lu, largest %lu)\n", s_extOk ? "frame allocated" : "NO MEMORY for its frame",
                  (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return s_extOk;
}
static void extPush() {
    static uint16_t rows[320 * 8];
    const uint8_t* src = (const uint8_t*)frameExt.getPointer();
    if (!src) return;
    static const uint8_t CA[4] = { 0, 0, (319 >> 8), (319 & 0xFF) }, PA[4] = { 0, 0, 0, 239 };
    g_cardSpi.beginTransaction(SPISettings(27000000, MSBFIRST, SPI_MODE0));
    extCmd(0x2A, CA, 4);
    extCmd(0x2B, PA, 4);
    digitalWrite(EXT_DC, LOW); digitalWrite(EXT_CS, LOW);
    g_cardSpi.write(0x2C);
    digitalWrite(EXT_DC, HIGH);
    for (int y = 0; y < 240; y += 8) {
        const uint8_t* p = src + (size_t)y * 320;
        for (int i = 0; i < 320 * 8; i++) rows[i] = s_extLut[p[i]];
        g_cardSpi.writeBytes((const uint8_t*)rows, sizeof rows);
    }
    digitalWrite(EXT_CS, HIGH);
    g_cardSpi.endTransaction();
}
#endif

// The key cursor below: the boards with no touch panel, and the ones with a
// trackball (SQW_TRACKBALL, set in platformio.ini: the T-Deck Plus), whose
// ball drives the same cursor beside the touch panel (see pollTouch).
#if SQW_TRACKBALL || defined(CORES3)
#define SQW_TOUCH_CURSOR 1
#else
#define SQW_TOUCH_CURSOR 0
#endif
#if defined(SQW_SMALL) || SQW_TOUCH_CURSOR
#define SQW_KEYCURSOR 1
#else
#define SQW_KEYCURSOR 0
#endif
#if defined(ESP32) && !defined(TWATCH_S3)
static bool chargeModeOn();                 // below, with CHARGE MODE
#else
__attribute__((unused)) static bool chargeModeOn() { return false; }   // no CHARGE MODE (the watch, the emulator)
#endif

#if SQW_KEYCURSOR
// ---- the StickS3's two buttons, standing in for a finger -------------------
// No touch panel, so the buttons drive the same tap handling every screen
// already has: KEY2 (the side) steps a cursor through the screen's stops,
// KEY1 (the front) presses where the cursor is, for as long as it is held, so
// a long press is still a long press. KEY2 held is the way home from anywhere.
// A screen with no stops of its own gets BACK and a grid, which reaches
// everything, slowly.
static bool           s_stickKey2Was = false, s_stickKey2Long = false, s_stickKey1Was = false;
static uint32_t       s_stickKey2At = 0;
static const uint32_t STICK_HOLD_MS = 600, STICK_SHOW_MS = 8000;
static const uint32_t TDECK_CURSOR_MS = 15000;
#if SQW_TOUCH_CURSOR
static bool s_tpFromBall = false;   // the last touch read was the ball's, not a finger's
#endif   // the T-Deck's highlight, after the ball last moved
// kind 0 presses; 1 scrolls the list down, 2 up.
struct StickPt { int16_t x, y; uint8_t kind; };
static uint32_t      s_stickHoldUntil = 0;   // a press, held for the screen
static StickPt       s_stickHoldPt;

static const int      STICK_KEY1 = 11, STICK_KEY2 = 12;
// What a board's keys ask of the cursor this frame. `press` is a level --
// held is held -- and the rest happen once.
// `select` and `back` are one-shot: each becomes a scripted tap (see
// stickPoll), at the cursor or at the screen's own way back.
// `ch` is a character typed on the Cardputer's keyboard while a text screen
// is up; `hot` a letter pressed anywhere else, for the hotkeys.
// `dir` is set beside next/prev by the keys that have a way to them (the
// T-Deck's ball, the MeowKit's stick): 1 up, 2 down, 3 left, 4 right. The
// cursor then goes to the stop that way on the screen (stickDirStop), not
// the next one in reading order: up from MODE is the box above it, not LOG.
struct SmallKeys { bool press, next, prev, home, back, select; char ch, hot; uint8_t dir; };
[[maybe_unused]] static const char* const STICK_DIR_NAME[5] = { "-", "up", "down", "left", "right" };
#if SQW_DEVTOOLS
// Dev builds only: keys typed on the serial console (KEY NEXT / PREV / HOME /
// PRESS [ms]), so a screen can be reached without a hand on the device. Set by
// clock.cpp's console, merged into the real keys by stickPoll().
volatile uint8_t  g_devKey = 0;          // 1 next, 2 prev, 3 home, 4 press, 5 back, 6 select
volatile uint16_t g_devKeyMs = 0;        // how long PRESS holds
char              g_devSdPath[48] = "";  // SD CAT: the file to print
volatile bool     g_devGpsLogRearm = false;  // FORGET CLOCK: fill in placeholders again
volatile bool     g_devShot = false;     // SHOT: dump the next frame
volatile bool     g_devShotExt = false;  // SHOT EXT: the Cardputer's EXT panel instead
volatile bool     g_devQuiet = false;    // QUIET: alerts never take the screen (bench only)
volatile uint8_t  g_devImu = 0;          // POKE 1, TOSS 2: a knock or a shake from the console
char              g_devType[48] = "";    // TYPE text: keys from the console, one a poll
volatile uint8_t  g_devTypeAt = 0, g_devTypeN = 0;
static uint32_t   s_devPressUntil = 0;
#if defined(CARDPUTER_ADV)
static bool keyboardTyping();   // with the keyboard, below
#endif
static bool s_devHots = false;   // HOTS: list each stop's hotkey
static bool s_devGpsProbe = false;
static bool s_devExtId = false;
static bool s_devSdCat = false;   // SD CAT: print a file
static bool s_devSdLs = false;    // SD LS: list the card
static bool s_devSdTry = false;   // SDTRY: mount the card at a few speeds   // EXTID: read the EXT panel's ID registers   // GPSPROBE: which pin and baud the GPS talks on
static void devKeysMerge(SmallKeys& k) {
    const uint8_t key = g_devKey;
    if (key) {
        g_devKey = 0;
        if (key == 1) k.next = true;
        else if (key == 2) k.prev = true;
        else if (key == 3) k.home = true;
        else if (key == 4) s_devPressUntil = millis() + (g_devKeyMs ? g_devKeyMs : 120);
        else if (key == 5) k.back = true;
        else if (key == 6) k.select = true;
        else if (key == 7) s_devHots = true;
        else if (key == 8) s_devGpsProbe = true;
        else if (key == 9) s_devExtId = true;
        else if (key == 10) s_devSdTry = true;
        else if (key == 11) s_devSdLs = true;
        else if (key == 12) s_devSdCat = true;
    }
    if (s_devPressUntil) {
        if ((int32_t)(millis() - s_devPressUntil) < 0) k.press = true;
        else s_devPressUntil = 0;
    }
#if defined(CARDPUTER_ADV)
    // TYPE: as if typed on the keyboard, a character a poll. '~' is ENTER
    // and '^' is DEL (a console line cannot carry them).
    if (g_devTypeAt < g_devTypeN) {
        char c = g_devType[g_devTypeAt++];
        if (c == '~') c = '\n'; else if (c == '^') c = '\b';
        if (keyboardTyping()) k.ch = c;
        else if (c >= 'a' && c <= 'z') k.hot = c;
    }
#endif
}
#endif
#if defined(CARDPUTER_ADV) || defined(CORES3)
static bool keyboardTyping() {
    return state == AppState::WIFI_PASS || state == AppState::PIN_ENTRY || state == AppState::LOCKED
#if SQUACH_MESH
        || state == AppState::PHONE
#endif
        ;
}
#endif
#if defined(CARDPUTER_ADV)
// The Cardputer ADV's keyboard: a TCA8418 at 0x34 on SDA 8 / SCL 9, scanning
// a 7x8 matrix that M5 lays out as four rows of fourteen (their own remap,
// from M5Cardputer's TCA8418 reader). Polled, not interrupt-driven: the
// chip keeps a ten-event FIFO and the loop comes round far faster than that.
static bool s_cardKeysOk = false, s_cardEnter = false;
static bool cardReg(uint8_t reg, uint8_t v) {
    Wire.beginTransmission(0x34);
    Wire.write(reg); Wire.write(v);
    return Wire.endTransmission() == 0;
}
static int cardRead(uint8_t reg) {
    Wire.beginTransmission(0x34);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x34, 1) != 1) return -1;
    return Wire.read();
}
static bool cardKeysBegin() {
    Wire.begin(8, 9, 400000);
    bool ok = cardReg(0x1D, 0x7F);      // rows 0-6 are keypad rows
    ok = cardReg(0x1E, 0xFF) && ok;     // columns 0-7
    ok = cardReg(0x1F, 0x00) && ok;
    ok = cardReg(0x01, 0x01) && ok;     // key events into the FIFO
    for (int i = 0; i < 12 && (cardRead(0x03) & 0x0F) > 0; i++) cardRead(0x04);   // whatever was held at boot
    cardReg(0x02, 0x0F);
    s_cardKeysOk = ok;
    return ok;
}
// ESC: a tap is BACK, held for CARD_ESC_HOME_MS it is HOME, from anywhere.
static bool     s_cardEscDown = false, s_cardEscFired = false;
static uint32_t s_cardEscAt = 0;
static const uint32_t CARD_ESC_HOME_MS = 3000;
static bool     s_cardShift = false, s_cardFn = false;
// M5's own layout (M5Cardputer's Keyboard_def.h): four rows of fourteen,
// each key's plain and shifted character. 0 marks a key that types nothing:
// DEL, TAB, FN, SHIFT, ENTER, CTRL, OPT, ALT (handled by position below).
static const char CARD_KEYMAP[4][14][2] = {
    { {'`','~'}, {'1','!'}, {'2','@'}, {'3','#'}, {'4','$'}, {'5','%'}, {'6','^'}, {'7','&'}, {'8','*'}, {'9','('}, {'0',')'}, {'-','_'}, {'=','+'}, {0,0} },
    { {0,0},     {'q','Q'}, {'w','W'}, {'e','E'}, {'r','R'}, {'t','T'}, {'y','Y'}, {'u','U'}, {'i','I'}, {'o','O'}, {'p','P'}, {'[','{'}, {']','}'}, {'\\','|'} },
    { {0,0},     {0,0},     {'a','A'}, {'s','S'}, {'d','D'}, {'f','F'}, {'g','G'}, {'h','H'}, {'j','J'}, {'k','K'}, {'l','L'}, {';',':'}, {'\'','"'}, {0,0} },
    { {0,0},     {0,0},     {0,0},     {'z','Z'}, {'x','X'}, {'c','C'}, {'v','V'}, {'b','B'}, {'n','N'}, {'m','M'}, {',','<'}, {'.','>'}, {'/','?'}, {' ',' '} },
};
// A text screen is up: letters type, and the arrow keys (; , . /) type their
// own characters unless FN is held. ESC still goes back, and held, home.
static char s_cardHot = 0;   // a hotkey letter, for loop()
#if defined(SQUACHSIM)
// The browser emulator's Cardputer keyboard (sw_cardkey in sim/main_wasm.cpp):
// 0 ENTER (a level, as the real key's is), 1 next, 2 previous, 3 ESC or DEL.
// ESC is BACK, as a tap of the real one is. The page sends no key-up for it,
// so there is no hold for HOME; BACK on a screen with no back goes home.
static SmallKeys s_simKeys = {};
void simCardKey(int what, bool down) {
    if (what == 0) s_simKeys.press = down;
    else if (down && what == 1) s_simKeys.next = true;
    else if (down && what == 2) s_simKeys.prev = true;
    else if (down && what == 3) s_simKeys.back = true;
    else if (down && what >= 'a' && what <= 'z') s_simKeys.hot = (char)what;   // a letter, for the hotkeys
}
#endif
static SmallKeys smallKeysRead() {
    SmallKeys k = {};
#if defined(SQUACHSIM)
    k = s_simKeys;
    s_simKeys.next = s_simKeys.prev = s_simKeys.back = false;
    s_simKeys.hot = 0;
    return k;
#endif
    if (!s_cardKeysOk) return k;
    const uint32_t now = millis();
    if (s_cardEscDown && !s_cardEscFired && now - s_cardEscAt >= CARD_ESC_HOME_MS) {
        s_cardEscFired = true;
        k.home = true;
    }
    for (int i = 0; i < 10; i++) {
        const int cnt = cardRead(0x03);
        if (cnt < 0 || (cnt & 0x0F) == 0) break;
        const int ev = cardRead(0x04);
        if (ev <= 0) break;
        const bool down = (ev & 0x80) != 0;
        const int  code = (ev & 0x7F) - 1;
        const int  row = (code % 10) % 4, col = (code / 10) * 2 + ((code % 10) > 3 ? 1 : 0);
        if (row == 2 && col == 1) { s_cardShift = down; continue; }       // SHIFT
        if (row == 2 && col == 0) { s_cardFn = down; continue; }          // FN
        const bool typing = keyboardTyping();
        if (typing && !(row == 0 && col == 0)) {
            if (!down) continue;
            const bool arrow = (row == 2 && col == 11) || (row == 3 && col >= 10 && col <= 12);
            if (arrow && s_cardFn) {                                      // FN + arrow still moves
                if (row == 3 && col >= 11) k.next = true; else k.prev = true;
                continue;
            }
            if (row == 0 && col == 13)      k.ch = '\b';                     // DEL
            else if (row == 2 && col == 13) k.ch = '\n';                     // ENTER
            else if (row == 1 && col == 0)  k.ch = '\t';                     // TAB: SHOW/HIDE
            else if (CARD_KEYMAP[row][col][0]) k.ch = CARD_KEYMAP[row][col][s_cardShift ? 1 : 0];
            continue;
        }
        const bool enter = (row == 2 && col == 13) || (row == 3 && col == 13);     // ENTER, or the space bar
        if (enter) { s_cardEnter = down; continue; }
        if (row == 0 && col == 0) {                                          // ESC
            if (down) { s_cardEscDown = true; s_cardEscFired = false; s_cardEscAt = now; }
            else {
                if (s_cardEscDown && !s_cardEscFired) k.back = true;
                s_cardEscDown = false;
            }
            continue;
        }
        if (!down) continue;
        if ((row == 3 && (col == 11 || col == 12)) || (row == 1 && col == 0)) k.next = true;   // down, right, TAB
        else if ((row == 2 && col == 11) || (row == 3 && col == 10))          k.prev = true;   // up, left
        else if (row == 0 && col == 13)                                       k.back = true;   // DEL
        else if (CARD_KEYMAP[row][col][0] >= 'a' && CARD_KEYMAP[row][col][0] <= 'z') k.hot = CARD_KEYMAP[row][col][0];
        Serial.printf("[keys] key %d,%d\n", row, col);
    }
    cardReg(0x02, 0x0F);
    k.press = s_cardEnter;
    return k;
}
#elif defined(CORES3)
// CardKB sends a byte per keystroke. Keep one pending so the idle wake
// check and the input handler can observe the same event.
static uint8_t pendingCardKey = 0;
static bool tdeckBallPending() {
    if (!pendingCardKey) pendingCardKey = CoreS3::readCardKey();
    return pendingCardKey != 0;
}
static void tdeckBallForget() { pendingCardKey = 0; }
static SmallKeys smallKeysRead() {
    SmallKeys k = {};
    if (!tdeckBallPending()) return k;
    const uint8_t c = pendingCardKey;
    pendingCardKey = 0;
    if (s_screenDimmed) { lastTouch = millis(); return k; }
    if (c == 0x1B) k.back = true;
    else if (keyboardTyping()) {
        if (c < 0x7F) k.ch = c;
    } else {
        switch (c) {
            case 0xB4: k.dir = 3; k.prev = true; break;   // left
            case 0xB5: k.dir = 1; k.prev = true; break;   // up
            case 0xB6: k.dir = 2; k.next = true; break;   // down
            case 0xB7: k.dir = 4; k.next = true; break;   // right
            case '\t': k.next = true; break;
            case '\r': k.select = true; break;
            case '\b': k.back = true; break;
        }
    }
    return k;
}
#elif SQW_TRACKBALL && defined(ES3N28P)
// The LCDwiki ES3N28P: the Freenove 2.8"'s board with no touch panel, and one
// button free to drive the cursor -- BOOT, GPIO0, LOW while pressed, with the
// board's own pull-up (the 2.8" Freenove build gives it no other job: see
// SQW_BOOT_BTN). One button, so its length says what it means:
//
//   tap (< ES_SELECT_MS)          the next stop on the screen
//   held ES_SELECT_MS, released   SELECT: a tap at the cursor
//   held ES_HOME_MS               HOME, at once, without waiting for the release
//
// With the cursor hidden (TDECK_CURSOR_MS after the last key) a tap or a
// SELECT only shows it again, as the trackball's first roll does.
static const int      ES_BTN = 0;
static const uint32_t ES_DEBOUNCE_MS = 30, ES_SELECT_MS = 500, ES_HOME_MS = 1500;
volatile uint8_t g_ballEdgesPerStep = 1;   // TBALL n on the console: unused here, kept for the console's sake
volatile bool    g_ballTrace = false;      // TBALL: print each key as it goes
static bool     s_tbOk = false;
static bool     s_tdeckBackKey = false;    // nothing sets it here; stickPoll's BACK path reads it
static bool     s_esRaw = false, s_esDown = false, s_esHome = false, s_esArmed = false;
static uint32_t s_esRawAt = 0, s_esDownAt = 0;
static bool stickCursorShown(uint32_t now);
static bool stickListBusy();
static void tdeckBallBegin() {
    pinMode(ES_BTN, INPUT_PULLUP);
    // A BOOT still held from the reset is not a press: nothing counts until
    // it has been seen up once.
    s_esArmed = digitalRead(ES_BTN) == HIGH;
    s_tbOk = true;
    Serial.printf("[keys] ES3N28P: BOOT (GPIO %d) is the cursor -- tap next, hold %lu ms select, %lu ms home\n",
                  ES_BTN, (unsigned long)ES_SELECT_MS, (unsigned long)ES_HOME_MS);
}
// TBALL on the console: the button's level now (0 is pressed).
void tdeckBallStatus() {
    Serial.printf("[keys] %s; BOOT %d\n", s_tbOk ? "on" : "NOT STARTED", digitalRead(ES_BTN));
}
// Anything for stickPoll to do: the button down, or a BACK not yet taken.
static bool tdeckBallPending() {
#if SQW_DEVTOOLS
    if (g_devKey || s_devPressUntil) return true;   // KEY NEXT / PRESS from the console
#endif
    if (!s_tbOk) return s_tdeckBackKey;
    return s_tdeckBackKey || s_esDown || s_esRaw || digitalRead(ES_BTN) == LOW;
}
// A finger on the glass (an ES3C28P running this build): drop the press.
static void tdeckBallForget() {
    s_esDown = false; s_esHome = true;   // the release that follows does nothing
}
static SmallKeys smallKeysRead() {
    SmallKeys k = {};
    if (s_tdeckBackKey) { s_tdeckBackKey = false; k.back = true; }
    if (!s_tbOk) return k;
    const uint32_t now = millis();
    const bool raw = digitalRead(ES_BTN) == LOW;
    if (!raw) s_esArmed = true;
    if (!s_esArmed) return k;
    if (raw != s_esRaw) { s_esRaw = raw; s_esRawAt = now; return k; }
    if (now - s_esRawAt < ES_DEBOUNCE_MS) return k;
    if (raw && !s_esDown) {                       // pressed
        s_esDown = true; s_esDownAt = s_esRawAt; s_esHome = false;
    } else if (raw && !s_esHome && now - s_esDownAt >= ES_HOME_MS) {
        s_esHome = true; k.home = true;           // held: home, now
        if (g_ballTrace) Serial.println("[keys] BOOT held: home");
    } else if (!raw && s_esDown) {                // released
        s_esDown = false;
        if (!s_esHome) {
            const uint32_t held = s_esRawAt - s_esDownAt;
            if (held >= ES_SELECT_MS) { k.select = true; if (g_ballTrace) Serial.printf("[keys] BOOT %lu ms: select\n", (unsigned long)held); }
            else                      { k.next = true;   if (g_ballTrace) Serial.printf("[keys] BOOT %lu ms: next\n", (unsigned long)held); }
        }
    }
    return k;
}
#elif SQW_TRACKBALL && defined(MEOWKIT)
// The MeowKit's joystick and its A and B buttons, standing in for the
// T-Deck's trackball: the same cursor beside the touch panel, through the
// same functions (SQW_TRACKBALL is set for it in platformio.ini). Every line
// is a plain switch to ground with a pull-up -- up GPIO12, down 18, left 17,
// right 8, A 6, B 4 (the maker's pin map) -- so they are read as levels, not
// counted as edges.
//
//   up / left     the stop before;  down / right  the next one. Held, it
//                 repeats after JOY_REPEAT_FIRST_MS, every JOY_REPEAT_MS.
//   A             presses at the cursor for as long as it is held, so a long
//                 press is still one. With the cursor hidden it only shows it.
//   B             BACK; held JOY_HOME_MS, HOME.
static const int JOY_PINS[4] = { MeowKit::PIN_JOY_UP, MeowKit::PIN_JOY_LEFT, MeowKit::PIN_JOY_DOWN, MeowKit::PIN_JOY_RIGHT };
static const uint32_t JOY_REPEAT_FIRST_MS = 400, JOY_REPEAT_MS = 140, JOY_HOME_MS = 700, JOY_DEBOUNCE_MS = 20;
volatile uint8_t g_ballEdgesPerStep = 1;   // TBALL n on the console: unused here, kept for the console's sake
volatile bool    g_ballTrace = false;      // TBALL: print each key as it goes
static bool     s_tbOk = false;
static bool     s_tdeckBackKey = false;    // a BACK waiting (B released short)
static bool     s_joyDir = false;          // a direction held, debounced
static int8_t   s_joyWay = 0;              // -1 back, +1 forward
static uint32_t s_joyNextAt = 0;
static bool     s_aRaw = false, s_aDown = false, s_aShowOnly = false;
static uint32_t s_aAt = 0;
static bool     s_bDown = false, s_bHome = false;
static uint32_t s_bAt = 0;
static bool stickCursorShown(uint32_t now);
static bool stickListBusy();
static void tdeckBallBegin() {
    for (int i = 0; i < 4; i++) pinMode(JOY_PINS[i], INPUT_PULLUP);
    pinMode(MeowKit::PIN_BTN_A, INPUT_PULLUP);
    pinMode(MeowKit::PIN_BTN_B, INPUT_PULLUP);
    s_tbOk = true;
    Serial.printf("[keys] joystick on GPIO %d/%d/%d/%d (up/left/down/right), A GPIO %d, B GPIO %d\n",
                  JOY_PINS[0], JOY_PINS[1], JOY_PINS[2], JOY_PINS[3], MeowKit::PIN_BTN_A, MeowKit::PIN_BTN_B);
}
// TBALL on the console: each line's level now (0 is pressed).
void tdeckBallStatus() {
    Serial.printf("[keys] %s; up %d left %d down %d right %d A %d B %d\n", s_tbOk ? "on" : "NOT STARTED",
                  digitalRead(JOY_PINS[0]), digitalRead(JOY_PINS[1]), digitalRead(JOY_PINS[2]), digitalRead(JOY_PINS[3]),
                  digitalRead(MeowKit::PIN_BTN_A), digitalRead(MeowKit::PIN_BTN_B));
}
// The way the stick is pushed, as SmallKeys::dir: 1 up, 2 down, 3 left,
// 4 right; 0 for none, or for two at once (a corner).
static int8_t joyWayNow() {
    const bool u = digitalRead(JOY_PINS[0]) == LOW, l = digitalRead(JOY_PINS[1]) == LOW;
    const bool d = digitalRead(JOY_PINS[2]) == LOW, r = digitalRead(JOY_PINS[3]) == LOW;
    if (u + l + d + r != 1) return 0;
    return u ? 1 : d ? 2 : l ? 3 : 4;
}
// Anything for stickPoll to do: a key down, or a BACK not yet taken.
static bool tdeckBallPending() {
#if SQW_DEVTOOLS
    if (g_devKey || s_devPressUntil) return true;   // KEY NEXT / PRESS from the console
#endif
    if (!s_tbOk) return s_tdeckBackKey;
    return s_tdeckBackKey || s_joyDir || s_aDown || s_aRaw || s_bDown || joyWayNow() != 0 ||
           digitalRead(MeowKit::PIN_BTN_A) == LOW || digitalRead(MeowKit::PIN_BTN_B) == LOW;
}
// A finger on the glass: whatever the keys were doing is dropped.
static void tdeckBallForget() {
    s_joyDir = false; s_joyWay = 0;
}
static SmallKeys smallKeysRead() {
    SmallKeys k = {};
    if (s_tdeckBackKey) { s_tdeckBackKey = false; k.back = true; }
    if (!s_tbOk) return k;
    const uint32_t now = millis();
    // The stick: a step on the way in, then the repeat while it is held.
    const int8_t way = joyWayNow();
    if (way == 0) { s_joyDir = false; s_joyWay = 0; }
    else if (!s_joyDir || way != s_joyWay) {
        s_joyDir = true; s_joyWay = way;
        s_joyNextAt = now + JOY_REPEAT_FIRST_MS;
        k.dir = (uint8_t)way;
    } else if ((int32_t)(now - s_joyNextAt) >= 0 && !stickListBusy()) {
        s_joyNextAt = now + JOY_REPEAT_MS;
        k.dir = (uint8_t)way;
    }
    if (k.dir) { k.next = k.dir == 2 || k.dir == 4; k.prev = !k.next; }
    if (k.dir && g_ballTrace) Serial.printf("[keys] %s\n", STICK_DIR_NAME[k.dir]);
    // A: the press, debounced.
    const bool a = digitalRead(MeowKit::PIN_BTN_A) == LOW;
    if (a != s_aRaw) { s_aRaw = a; s_aAt = now; }
    else if (a != s_aDown && now - s_aAt >= JOY_DEBOUNCE_MS) {
        s_aDown = a;
        if (a) {
            s_aShowOnly = !stickCursorShown(now);
            if (s_aShowOnly) k.select = true;   // with the cursor hidden: only shows it
            if (g_ballTrace) Serial.printf("[keys] A%s\n", s_aShowOnly ? " (shows the cursor)" : "");
        }
    }
    k.press = s_aDown && !s_aShowOnly;
    // B: BACK on a short press, HOME once held.
    const bool b = digitalRead(MeowKit::PIN_BTN_B) == LOW;
    if (b && !s_bDown) { s_bDown = true; s_bAt = now; s_bHome = false; }
    else if (b && !s_bHome && now - s_bAt >= JOY_HOME_MS) { s_bHome = true; k.home = true; if (g_ballTrace) Serial.println("[keys] B held: home"); }
    else if (!b && s_bDown) {
        s_bDown = false;
        if (!s_bHome && now - s_bAt >= JOY_DEBOUNCE_MS) { k.back = true; if (g_ballTrace) Serial.println("[keys] B: back"); }
    }
    return k;
}
#elif SQW_TRACKBALL
// The T-Deck's trackball: four hall sensors round the ball, one line each
// (up GPIO3, down 15, left 1, right 2: LilyGo's utilities.h), each toggling
// as the ball rolls that way, and the ball itself a button on GPIO0 (BOOT,
// LOW while pressed). Every edge is counted in an interrupt; a few edges the
// same way make one step of the cursor, to the stop that way on the screen
// (SmallKeys::dir). Up/down and left/right are counted apart, and a step one
// way throws away what the other had: a roll down that wobbles left on the
// way is still a roll down (on the bench, 2026-11-30, one or two sideways
// edges in every few were pulling a straight roll back a stop). The press is the
// press at the cursor, held as long as the ball is, so a long press is still
// one. With the cursor hidden, the first roll or press only shows it. The
// keyboard's Backspace, off a text screen, is BACK (tdeckKey, below).
static const int TB_UP = 3, TB_DOWN = 15, TB_LEFT = 1, TB_RIGHT = 2, TB_PRESS = 0;
static volatile uint16_t s_tbEdges[4];   // up, down, left, right
static void IRAM_ATTR tbIsrUp()    { s_tbEdges[0]++; }
static void IRAM_ATTR tbIsrDown()  { s_tbEdges[1]++; }
static void IRAM_ATTR tbIsrLeft()  { s_tbEdges[2]++; }
static void IRAM_ATTR tbIsrRight() { s_tbEdges[3]++; }
volatile uint8_t g_ballEdgesPerStep = 4;   // TBALL n on the console
volatile bool    g_ballTrace = false;      // TBALL: print the edges as they come
static uint16_t s_tbSeen[4];
static int16_t  s_tbAccV = 0, s_tbAccH = 0;   // edges down (+) / up (-), right (+) / left (-), not yet a step
static uint32_t s_tbLastEdge = 0;
static bool     s_tbPressRaw = false, s_tbPress = false, s_tbPressShowOnly = false;
static uint32_t s_tbPressAt = 0;
static bool     s_tbOk = false;
static bool     s_tdeckBackKey = false;    // Backspace off a text screen
// A pause this long starts a new roll. It was 400 ms, which threw a slow,
// careful roll away a few edges at a time, so the ball seemed dead until it
// was rolled harder. Nothing counts edges on a ball at rest (none in 90 s on
// the bench), so the longer wait lets nothing stray in.
static const uint32_t TB_ROLL_GAP_MS = 1000;
static bool stickCursorShown(uint32_t now);
static bool stickListBusy();
#if defined(TDECK_PLUS)
static bool tdeckPocketBall(bool pressed, uint32_t pressAt, uint32_t now);
#endif
static void tdeckBallBegin() {
    static const int pins[4] = { TB_UP, TB_DOWN, TB_LEFT, TB_RIGHT };
    static void (*const isr[4])() = { tbIsrUp, tbIsrDown, tbIsrLeft, tbIsrRight };
    for (int i = 0; i < 4; i++) {
        pinMode(pins[i], INPUT_PULLUP);
        attachInterrupt(digitalPinToInterrupt(pins[i]), isr[i], CHANGE);
        s_tbSeen[i] = s_tbEdges[i];
    }
    pinMode(TB_PRESS, INPUT_PULLUP);
    s_tbOk = true;
    Serial.printf("[keys] trackball on GPIO %d/%d/%d/%d, press GPIO %d, %u edges a step\n",
                  TB_UP, TB_DOWN, TB_LEFT, TB_RIGHT, TB_PRESS, (unsigned)g_ballEdgesPerStep);
}
// TBALL on the console: every edge counted since boot and each line's level
// now, so a ball that seems dead can be told from one nobody is rolling.
void tdeckBallStatus() {
    Serial.printf("[ball] %s; edges since boot up %u down %u left %u right %u; lines up %d down %d left %d right %d press %d\n",
                  s_tbOk ? "on" : "NOT STARTED",
                  (unsigned)s_tbEdges[0], (unsigned)s_tbEdges[1], (unsigned)s_tbEdges[2], (unsigned)s_tbEdges[3],
                  digitalRead(TB_UP), digitalRead(TB_DOWN), digitalRead(TB_LEFT), digitalRead(TB_RIGHT), digitalRead(TB_PRESS));
}
// Anything for stickPoll to do: a roll not yet taken, the ball down, BACK.
static bool tdeckBallPending() {
#if SQW_DEVTOOLS
    if (g_devKey || s_devPressUntil) return true;   // KEY NEXT / PRESS from the console
#endif
    if (!s_tbOk) return s_tdeckBackKey;
    for (int i = 0; i < 4; i++) if (s_tbEdges[i] != s_tbSeen[i]) return true;
    const int step = g_ballEdgesPerStep ? g_ballEdgesPerStep : 1;
    return s_tdeckBackKey || s_tbPress || s_tbPressRaw || digitalRead(TB_PRESS) == LOW ||
           abs(s_tbAccV) >= step || abs(s_tbAccH) >= step;
}
// Off the glass: nothing the ball did before the finger counts.
static void tdeckBallForget() {
    for (int i = 0; i < 4; i++) s_tbSeen[i] = s_tbEdges[i];
    s_tbAccV = s_tbAccH = 0;
}
static SmallKeys smallKeysRead() {
    SmallKeys k = {};
    if (s_tdeckBackKey) { s_tdeckBackKey = false; k.back = true; }
    if (!s_tbOk) return k;
    const uint32_t now = millis();
    uint16_t d[4];
    for (int i = 0; i < 4; i++) {
        const uint16_t e = s_tbEdges[i];
        d[i] = (uint16_t)(e - s_tbSeen[i]);
        s_tbSeen[i] = e;
    }
    const int step = g_ballEdgesPerStep ? g_ballEdgesPerStep : 1;
    if (d[0] || d[1] || d[2] || d[3]) {
        if (now - s_tbLastEdge > TB_ROLL_GAP_MS) s_tbAccV = s_tbAccH = 0;   // a new roll: the last one's leftovers don't count
        s_tbLastEdge = now;
        // A hard flick queues at most three steps, not a page of them.
        const int cap = 3 * step;
        s_tbAccV = (int16_t)constrain(s_tbAccV + (int)d[1] - (int)d[0], -cap, cap);
        s_tbAccH = (int16_t)constrain(s_tbAccH + (int)d[3] - (int)d[2], -cap, cap);
        if (g_ballTrace) Serial.printf("[ball] up %u down %u left %u right %u -> v %d h %d\n",
                                       d[0], d[1], d[2], d[3], s_tbAccV, s_tbAccH);
    }
    // One step a poll, along whichever way has gone further; the rest wait
    // while a list step settles.
    if (!stickListBusy()) {
        const int av = abs(s_tbAccV), ah = abs(s_tbAccH);
        if (av >= step && av >= ah) {
            k.dir = s_tbAccV > 0 ? 2 : 1;
            s_tbAccV += s_tbAccV > 0 ? -step : step;
            s_tbAccH = 0;
        } else if (ah >= step) {
            k.dir = s_tbAccH > 0 ? 4 : 3;
            s_tbAccH += s_tbAccH > 0 ? -step : step;
            s_tbAccV = 0;
        }
        if (k.dir) { k.next = k.dir == 2 || k.dir == 4; k.prev = !k.next; }
    }
    const bool raw = digitalRead(TB_PRESS) == LOW;
    if (raw != s_tbPressRaw) { s_tbPressRaw = raw; s_tbPressAt = now; }
    else if (raw != s_tbPress && now - s_tbPressAt >= 20) {   // 20 ms steady: a press, not a bounce
        s_tbPress = raw;
        if (raw) {
            s_tbPressShowOnly = !stickCursorShown(now);
            if (s_tbPressShowOnly) k.select = true;   // with the cursor hidden: only shows it
            if (g_ballTrace) Serial.printf("[ball] press%s\n", s_tbPressShowOnly ? " (shows the cursor)" : "");
        }
    }
#if defined(TDECK_PLUS)
    // POCKET MODE: the press may be its own (held 2 s, or waking a dark
    // screen); then nothing else sees it, nor the ball rolled in the dark.
    if (tdeckPocketBall(s_tbPress, s_tbPressAt, now)) { s_tbAccV = s_tbAccH = 0; return SmallKeys{}; }
#endif
    k.press = s_tbPress && !s_tbPressShowOnly;
    return k;
}
#else
// The StickS3, the same scheme as FUD: FRONT (KEY1) click steps to the next
// stop, FRONT held selects. SIDE (KEY2) click is BACK, SIDE held is HOME.
// A click acts on release, so a hold never also counts as a click.
static bool     s_stickFrontWas = false, s_stickFrontLong = false;
static uint32_t s_stickFrontAt = 0;
static const uint32_t STICK_SELECT_MS = 500;
static SmallKeys smallKeysRead() {
    SmallKeys k = {};
    const uint32_t now = millis();
    const bool k1 = digitalRead(STICK_KEY1) == LOW;
    if (k1 && !s_stickFrontWas) { s_stickFrontAt = now; s_stickFrontLong = false; }
    if (k1 && !s_stickFrontLong && now - s_stickFrontAt >= STICK_SELECT_MS) { s_stickFrontLong = true; k.select = true; }
    if (!k1 && s_stickFrontWas && !s_stickFrontLong && now - s_stickFrontAt > 25) k.next = true;
    s_stickFrontWas = k1;
    const bool k2 = digitalRead(STICK_KEY2) == LOW;
    if (k2 && !s_stickKey2Was) { s_stickKey2At = now; s_stickKey2Long = false; }
    if (k2 && !s_stickKey2Long && now - s_stickKey2At >= STICK_HOLD_MS) { s_stickKey2Long = true; k.home = true; }
    if (!k2 && s_stickKey2Was && !s_stickKey2Long && now - s_stickKey2At > 25) k.back = true;
    s_stickKey2Was = k2;
    return k;
}
#endif
static uint8_t        s_stickStop = 0;
static AppState       s_stickStopState = AppState::BOOT;
static uint32_t       s_stickShownAt = 0;       // the cursor shows for a while after a press
static bool           s_stickHome = false;      // KEY2 held: loop() goes home
static int8_t         s_stickDrag = 0;          // a scripted drag under way: +1 down the list, -1 up
static uint8_t        s_stickDragStep = 0;
#if defined(CORES3)
static const uint8_t  STICK_STOPS_MAX = 32;  // up to 26 initials and two controls on the phrase picker
#else
static const uint8_t  STICK_STOPS_MAX = 24;
#endif

// What is under a point on a list screen, as that screen's own hit test
// sees it, or -1. The stops are found by sweeping this over the screen, so
// they are wherever the rows really are -- headers, tall rows, scrolled or
// not -- and a screen that changes its layout takes its stops with it.
static int stickListId(int x, int y) {
    const int w = tft.width(), h = tft.height();
    switch (state) {
        case AppState::SETTINGS: {
            if (uiSettingsConfirmRow() != SettingsRow::NONE) {
                // The drawn buttons only: the hit test also cancels on a tap
                // outside the panel, and a stop out there lands nowhere visible.
                const SettingsConfirmTap c = uiSettingsConfirmButtonAt(x, y, w, h);
                return c == SettingsConfirmTap::NONE ? -1 : 1000 + (int)c;
            }
            const SettingsRow r = uiSettingsHitTest(*canvas, x, y, w, h);
            if (r == SettingsRow::NONE) return -1;
            // A stepper row (BRIGHT) answers only on its two buttons, each
            // its own stop, so the cursor lands on - or + and never on the
            // label, where a press does nothing.
            if (uiSettingsIsStepper(r)) {
                const int d = uiSettingsStepHit(*canvas, x, y, w, h);
                return d ? 3000 + (int)r * 2 + (d > 0 ? 1 : 0) : -1;
            }
            return (int)r;
        }
        case AppState::POWER_SAVER: {
            const PowerRow r = uiPowerHitTest(*canvas, x, y, w, h);
            return r == PowerRow::NONE ? -1 : (int)r;
        }
        case AppState::SECURITY: {
            if (uiSecurityAsking() != SecurityRow::NONE) { const Ask::Tap a = Ask::hit(x, y, true); return a == Ask::Tap::NONE ? -1 : 1000 + (int)a; }
            const SecurityRow r = uiSecurityHitTest(*canvas, x, y, w, h);
            return r == SecurityRow::NONE ? -1 : (int)r;
        }
        case AppState::LOG: {
            const int r = uiLogRowAt(x, y);
            return r < 0 ? -1 : r % 1000;      // from 1000 up an id is a panel's button
        }
        case AppState::DETECTION_FILTER: {
            if (uiDetFilterAsking()) { const Ask::Tap a = Ask::hit(x, y, true); return a == Ask::Tap::NONE ? -1 : 1000 + (int)a; }
            const DetectionType r = uiDetFilterHitTest(*canvas, x, y, w, h);
            return r == DetectionType::COUNT ? -1 : (int)r;
        }
        case AppState::RAWSCAN: return uiRawScanRowAt(x, y);
#if SQUACH_MESH
        case AppState::MESH_MENU: {
            const MeshMenuRow r = uiMeshMenuHitTest(*canvas, x, y, w, h);
            return r == MeshMenuRow::NONE ? -1 : (int)r;
        }
#endif
        default: return -1;
    }
}
static bool stickIsCards() {     // the pages of buttons (ui_cards.h): swept, every button a stop
#if SQW_GRID
    return state == AppState::SETTINGS || state == AppState::POWER_SAVER || state == AppState::SECURITY ||
           state == AppState::DETECTION_FILTER || state == AppState::STATUS_LIGHT || state == AppState::MESH_MENU;
#else
    return false;
#endif
}
static bool stickIsList() {
    return (!SQW_GRID && (state == AppState::SETTINGS || state == AppState::POWER_SAVER || state == AppState::MESH_MENU ||
                          state == AppState::SECURITY || state == AppState::DETECTION_FILTER)) ||
           state == AppState::LOG ||
           state == AppState::RAWSCAN;
}

// Screens whose every target is found by sweeping one id over the screen:
// each button, and each row with its index, its own id. The stops come out
// in reading order and the highlight grows from the same ids. Only hit tests
// that answer without acting.
static bool stickIsSweep() {
    return stickIsCards() || state == AppState::COLOR_CHECK || state == AppState::UPDATE ||
           state == AppState::WIFI_NETS || state == AppState::WIFI_ADD || state == AppState::MY_ALERTS || state == AppState::LOG_SHARE ||
           state == AppState::WATCH_LIST || state == AppState::SAY_HI || state == AppState::OUTFIT ||
           state == AppState::IGNORE_LIST || state == AppState::CRYPTID_GUIDE
#if SQUACH_MESH
           || state == AppState::INVITE || state == AppState::NUDGE || state == AppState::MESH_WARN ||
           state == AppState::SQUAD_UPDATE
#endif
#if SQW_SERIOUS
           || state == AppState::SERIOUS_ASK
#endif
#if SQW_SD_SAVE
           || state == AppState::SAVE_ASK
#endif
           || state == AppState::BEACON_WARN;
}
static int stickSweepId(int x, int y) {
    const int w = tft.width(), h = tft.height();
#if SQW_GRID
    if (stickIsCards()) {
        // A question over the page owns the cursor.
        if (state == AppState::SETTINGS && uiSettingsConfirmRow() != SettingsRow::NONE) {
            const SettingsConfirmTap c = uiSettingsConfirmButtonAt(x, y, w, h);
            return c == SettingsConfirmTap::NONE ? -1 : 1000 + (int)c;
        }
        if ((state == AppState::SECURITY && uiSecurityAsking() != SecurityRow::NONE) || (state == AppState::DETECTION_FILTER && uiDetFilterAsking())) {
            const Ask::Tap a = Ask::hit(x, y, true);
            return a == Ask::Tap::NONE ? -1 : 1000 + (int)a;
        }
        return uiCardsId(x, y);
    }
#endif
    switch (state) {
        case AppState::COLOR_CHECK: {
            const ColorCheckTap c = uiColorCheckHitTest(x, y, w, h);
            return c == ColorCheckTap::NONE ? -1 : (int)c;
        }
        case AppState::UPDATE: {
            int net = 0;
            const UpdateHit u = uiUpdateHitTest(*canvas, x, y, &net);
            return u == UpdateHit::NONE ? -1 : (int)u * 100 + (u == UpdateHit::NETWORK ? net : 0);
        }
        case AppState::WIFI_NETS: {
            int row = 0;
            const WifiNetsHit r = uiWifiNetsHit(*canvas, x, y, &row);
            return r == WifiNetsHit::NONE ? -1 : (int)r * 100 + (r == WifiNetsHit::ROW ? row : 0);
        }
        case AppState::WIFI_ADD: {
            int row = 0;
            const WifiAddHit r = uiWifiAddHit(*canvas, x, y, engine, &row);
            return r == WifiAddHit::NONE ? -1 : (int)r * 100 + (r == WifiAddHit::ROW ? row : 0);
        }
#if SQW_LOG_SHARE
        case AppState::LOG_SHARE: return uiLogShareHit(*canvas, x, y) == LogShareHit::STOP ? 1 : -1;
#endif
        case AppState::WATCH_LIST: {
            int row = 0;
            const WatchListHit r = uiWatchListHit(*canvas, x, y, &row);
            return r == WatchListHit::NONE ? -1 : (int)r * 100 + (r == WatchListHit::ROW || r == WatchListHit::WHEN ? row : 0);
        }
        case AppState::MY_ALERTS: {
            int slot = 0;
            const MyAlertsHit r = uiMyAlertsHit(*canvas, x, y, &slot);
            return r == MyAlertsHit::NONE ? -1 : (int)r * 100 + (r == MyAlertsHit::ROW ? slot : 0);
        }
#if SQUACH_MESH
        case AppState::INVITE: {
            const InviteHit r = uiInviteHit(*canvas, x, y);
            return r == InviteHit::NONE ? -1 : (int)r;
        }
        case AppState::NUDGE: {
            const NudgeHit r = uiNudgeHit(*canvas, x, y);
            return r == NudgeHit::NONE ? -1 : (int)r;
        }
        case AppState::MESH_WARN: {
            const MeshWarnHit r = uiMeshWarnHitTest(*canvas, x, y);
            return r == MeshWarnHit::NONE ? -1 : (int)r;
        }
        case AppState::SQUAD_UPDATE: {
            const SquadUpdateHit r = uiSquadUpdateHit(*canvas, x, y);
            return r == SquadUpdateHit::NONE ? -1 : (int)r;
        }
#endif
#if SQW_SERIOUS
        case AppState::SERIOUS_ASK: return Serious::tourHit(x, y) ? 9 : Serious::askHit(x, y, w, h);
#endif
#if SQW_SD_SAVE
        case AppState::SAVE_ASK: { const Ask::Tap a = Ask::hit(x, y, true); return a == Ask::Tap::NONE ? -1 : (int)a; }
#endif
        case AppState::BEACON_WARN: {
            const BeaconWarnHit r = uiBeaconWarnHitTest(*canvas, x, y);
            return r == BeaconWarnHit::NONE ? -1 : (int)r;
        }
        case AppState::SAY_HI: { const SayHiHit r = uiSayHiHit(x, y, w, h); return r == SayHiHit::NONE ? -1 : (int)r; }
        case AppState::RECAP: { DetectionType k = DetectionType::UNKNOWN; const RecapHit r = uiRecapHit(*canvas, x, y, k); return r == RecapHit::NONE ? -1 : r == RecapHit::KIND ? 16 + (int)k : (int)r; }
        case AppState::OUTFIT: return uiOutfitHit(*canvas, x, y);
        case AppState::CRYPTID_GUIDE: { const CryptidHit r = uiCryptidGuideHit(*canvas, x, y); return r == CryptidHit::NONE ? -1 : (int)r; }
        case AppState::IGNORE_LIST: {
            int row = 0;
            const IgnoreHit r = uiIgnoreListHit(*canvas, x, y, &row);
            return r == IgnoreHit::NONE ? -1 : (int)r * 100 + (r == IgnoreHit::ROW ? row : 0);
        }
        default: return -1;
    }
}

// The middle of everywhere `hit` answers, as a stop; false if nowhere does.
template <typename F>
static bool stickSweep(F hit, StickPt& at) {
    const int w = tft.width(), h = tft.height();
    int32_t sx = 0, sy = 0, c = 0;
    for (int y = 1; y < h; y += 3)
        for (int x = 2; x < w; x += 4)
            if (hit(x, y)) { sx += x; sy += y; c++; }
    if (!c) return false;
    int cx = sx / c, cy = sy / c;
    // The middle of a region that is not one rectangle can fall outside it,
    // on something else. Never aim there: take the nearest point that does
    // answer.
    if (!hit(cx, cy)) {
        int32_t best = INT32_MAX; int bx = cx, by = cy;
        for (int y = 1; y < h; y += 3)
            for (int x = 2; x < w; x += 4)
                if (hit(x, y)) {
                    const int32_t d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                    if (d < best) { best = d; bx = x; by = y; }
                }
        cx = bx; cy = by;
    }
    at = { (int16_t)cx, (int16_t)cy, 0 };
    return true;
}
static bool clearBubbleAt(int x, int y)   { return uiClearBubbleHit(x, y); }
static bool clearSquadAt(int x, int y)    { return uiClearSquadHit(x, y); }
static bool clearWatchAt(int x, int y)    { return uiClearWatchPillHit(x, y); }

// The buttons along the bottom of LOG and SCAN: how many, now.
static uint8_t barStripN() { return state == AppState::LOG ? uiLogButtons() : uiRawScanButtons(); }

// How many of a list screen's stops are its rows (they come first). The
// stops after them are BACK, or LOG's and SCAN's row of buttons.
static uint8_t s_stickRowsN = 0;
// Whether the screen has anything worth pointing at yet: a scan's results.
static bool    s_stickHasRows = false;
// Screens that hand over their own targets as rectangles (their hit tests
// act, so they cannot be swept): the stops are the centres, the highlight
// fills the rectangle itself.
struct StickRect { int16_t x, y, w, h; };
static StickRect s_stickRect[STICK_STOPS_MAX];
static bool      s_stickRectOn = false;
static bool stickIsRectScreen() {
    return state == AppState::BINGO
#if SQUACH_MESH
        || state == AppState::MESH_COMPOSE || state == AppState::SQUAD || state == AppState::MESH_PHRASE
#endif
        ;
}
static uint8_t stickScreenRects(int16_t* rx, int16_t* ry, int16_t* rw, int16_t* rh, uint8_t cap) {
    switch (state) {
        case AppState::BINGO:        return uiBingoStopRects(*canvas, rx, ry, rw, rh, cap);
#if SQUACH_MESH
        case AppState::MESH_COMPOSE: return uiMeshComposeStopRects(rx, ry, rw, rh, cap);
        case AppState::SQUAD:        return uiSquadStopRects(rx, ry, rw, rh, cap);
        case AppState::MESH_PHRASE:  return uiMeshPhraseStopRects(rx, ry, rw, rh, cap);
#endif
        default: return 0;
    }
}

// How tall `id` is where it is, measured down a column through (cx, cy).
template <typename F>
static int stickIdHeight(F idAt, int id, int cx, int cy) {
    const int h = tft.height();
    int y0 = cy, y1 = cy;
    while (y0 > 0 && idAt(cx, y0 - 1) == id) y0--;
    while (y1 < h - 1 && idAt(cx, y1 + 1) == id) y1++;
    return y1 - y0 + 1;
}
// Rows cut off by the buttons or the top edge are shorter than whole ones.
// They are not stops: the next step scrolls them into view instead of
// lighting a sliver half under BACK. `group` puts ids that are rows of one
// list together (the rest, single buttons, are never dropped).
struct StickCand { int id; int16_t x, y; int16_t ht; int group; };
static uint8_t stickDropPartial(StickCand* c, uint8_t n) {
    uint8_t k = 0;
    for (uint8_t i = 0; i < n; i++) {
        int maxH = 0, members = 0;
        for (uint8_t j = 0; j < n; j++)
            if (c[j].group == c[i].group && c[i].group >= 0) { members++; if (c[j].ht > maxH) maxH = c[j].ht; }
        const bool partial = c[i].group >= 0 && members >= 2 && c[i].ht * 4 < maxH * 3;
        if (!partial) c[k++] = c[i];
    }
    return k;
}

static uint8_t stickStopsBuild(StickPt* out, uint8_t cap) {
    const int16_t w = (int16_t)tft.width(), h = (int16_t)tft.height();
    uint8_t n = 0;
    s_stickRowsN = 0;
    s_stickHasRows = false;
    s_stickRectOn = false;
    auto add = [&](int x, int y, uint8_t kind = 0) { if (n < cap) out[n++] = { (int16_t)x, (int16_t)y, kind }; };
    if (s_infoPending && state == AppState::ALERT) {
        // The info card's own buttons when it is the one up; the old
        // panel's single MORE / GOT IT otherwise (the primer).
        int bx, by;
        if (InfoCard::fresh(millis())) {
            for (uint8_t i = 0; i < 3; i++) if (InfoCard::buttonCenter(i, bx, by)) add(bx, by);
            if (n) return n;
        }
        add(w / 2, h - 17);             // MORE / GOT IT
        return n;
    }
    if (state == AppState::CLEAR && s_fob) return 0;   // FOB MODE: nothing to point at
    if (state == AppState::CLEAR && uiZoneCardWanted()) {
        // The time zone card is up over everything: its buttons are the stops.
        int16_t xs[3], ys[3];
        uiZoneCardStops(w, h, xs, ys);
        for (int i = 0; i < 3; i++) add(xs[i], ys[i]);
        return n;
    }
    if (state == AppState::CLEAR && December::cardWanted(millis())) {
        // The HOLIDAY MODE card: TURN OFF and KEEP IT are the stops.
        int16_t xs[2], ys[2];
        December::cardStops(w, h, xs, ys);
        for (int i = 0; i < 2; i++) add(xs[i], ys[i]);
        return n;
    }
    if (state == AppState::CLEAR && Settings::boringMode()) {
        // TERMINAL MODE: the bar and the menu as on the scene, then the
        // terminal's headings, rows, arrows and LATEST, each lit whole.
        auto addR = [&](int x, int y, int rw, int rh) {
            if (n < cap) { s_stickRect[n] = { (int16_t)x, (int16_t)y, (int16_t)rw, (int16_t)rh }; add(x + rw / 2, y + rh / 2); }
        };
        int barN;
        const Theme::StripGeom bar = Theme::computeHomeBar(w, h, barN);
        for (int b = 0; b < barN; b++) addR(bar.x[b], bar.y, bar.w[b], bar.h);   // SCAN, LOG, LORA where there is one, MODE
        if (n < cap) s_stickRect[n] = { 0, 0, 0, 0 };   // the menu: a frame round it, not lit
        add(13, 11);
        int16_t rx[STICK_STOPS_MAX], ry[STICK_STOPS_MAX], rw[STICK_STOPS_MAX], rh[STICK_STOPS_MAX];
        const uint8_t k = uiTerminalStops(rx, ry, rw, rh, STICK_STOPS_MAX);
        for (uint8_t i = 0; i < k; i++) addR(rx[i], ry[i], rw[i], rh[i]);
        s_stickRectOn = true;
        return n;
    }
    if (state == AppState::CLEAR) {
        // The bar first, left to right, then the menu, the tiles, and any
        // card that is up. Squachy and his pet are not stops on these boards:
        // a cursor parked on him is clutter, and he gets poked by a shake.
        int barN;                       // SCAN, LOG, LORA where there is one, MODE
        const Theme::StripGeom hb = Theme::computeHomeBar(w, h, barN);
        for (int b = 0; b < barN; b++) add(hb.x[b] + hb.w[b] / 2, h - 16);
        add(13, 11);                    // the menu
#if defined(CORES3)
        if (!Settings::rotationLocked()) add(w - 13, 11);
#endif
        {
            int16_t xs[8], ys[8];        // the counter tiles
            const uint8_t k = uiClearCounterStops(xs, ys, 8);
            for (uint8_t i = 0; i < k; i++) add(xs[i], ys[i]);
        }
        StickPt c;
#if SQUACH_MESH && !defined(SQW_SMALL)
        int16_t sx, sy, sw, sh;         // the message tutorial's SKIP
        if (MeshTutor::skipRect(sx, sy, sw, sh)) add(sx + sw / 2, sy + sh / 2);
#endif
        if (stickSweep(clearBubbleAt, c)) add(c.x, c.y);   // a visitor's speech bubble
        if (stickSweep(clearSquadAt, c))  add(c.x, c.y);   // the squad badge
        if (stickSweep(clearWatchAt, c))  add(c.x, c.y);   // the watch / hunt pill
        return n;
    }
    if (state == AppState::SYS_PROPS) {
        int16_t xs[6], ys[6];
        const uint8_t k = uiSysPropsStops(*canvas, xs, ys, 6);
        for (uint8_t i = 0; i < k; i++) add(xs[i], ys[i]);
        return n;
    }
    if (state == AppState::ALERT) {
        // The five buttons, then the +N MORE chip when catches are waiting.
        // No stop on the card itself: BACK dismisses it already.
        int16_t xs[6], ys[6];
        const uint8_t k = uiAlertStops(w, h, xs, ys, 6);
        for (uint8_t i = 0; i < k; i++) add(xs[i], ys[i]);
        return n;
    }
    if (state == AppState::OUTFIT_UNLOCK) return 0;   // a card: SELECT or BACK closes it
#if defined(STICKS3) && SQUACH_MESH
    if (state == AppState::PHONE) return 0;   // the letter wheel: the buttons are its own (stickPoll)
#endif
#if defined(CARDPUTER_ADV) || defined(CORES3)
    if (keyboardTyping()) return 0;   // the keyboard types; ESC is BACK; nothing to point at
#endif
    if (stickIsRectScreen()) {
        int16_t rx[STICK_STOPS_MAX], ry[STICK_STOPS_MAX], rw[STICK_STOPS_MAX], rh[STICK_STOPS_MAX];
        uint8_t k = stickScreenRects(rx, ry, rw, rh, cap);
        // Reading order: by row, then left to right (a row is anything whose
        // tops are within 6 px of each other).
        uint8_t idx[STICK_STOPS_MAX];
        for (uint8_t i = 0; i < k; i++) idx[i] = i;
        for (uint8_t i = 1; i < k; i++)
            for (uint8_t j = i; j > 0; j--) {
                const uint8_t a = idx[j - 1], b = idx[j];
                const bool after = (ry[a] > ry[b] + 6) || (abs(ry[a] - ry[b]) <= 6 && rx[a] > rx[b]);
                if (!after) break;
                idx[j - 1] = b; idx[j] = a;
            }
        for (uint8_t i = 0; i < k; i++) {
            const uint8_t s = idx[i];
            // A screen laid out for a taller panel keeps rectangles for buttons
            // it placed below the bottom edge: never a stop nobody can see.
            const int cx = rx[s] + rw[s] / 2, cy = ry[s] + rh[s] / 2;
            if (cx < 0 || cx >= w || cy < 0 || cy >= h) continue;
            // At least three quarters of it on the screen, both ways.
            const int visH = std::min<int>(ry[s] + rh[s], h) - std::max<int>(ry[s], 0);
            const int visW = std::min<int>(rx[s] + rw[s], w) - std::max<int>(rx[s], 0);
            if (visH * 4 < rh[s] * 3 || visW * 4 < rw[s] * 3) continue;
            // ...or one with a smaller button drawn over its middle (compose's
            // third row of lines sits under BACK / TYPE at 135 rows).
            bool covered = false;
            for (uint8_t j = 0; j < k && !covered; j++) {
                if (j == s) continue;
                const bool in = cx >= rx[j] && cx < rx[j] + rw[j] && cy >= ry[j] && cy < ry[j] + rh[j];
                if (in && (int32_t)rw[j] * rh[j] < (int32_t)rw[s] * rh[s]) covered = true;
            }
            if (covered) continue;
            s_stickRect[n] = { rx[s], ry[s], rw[s], rh[s] };
            add(cx, cy);
        }
        s_stickRectOn = true;
        return n;
    }
    if (stickIsSweep()) {
        // Every id the sweep finds is a stop, at the middle of where it
        // answered (checked, as below), in the order first met: reading order.
        struct Acc { int id; int32_t sx, sy; uint16_t c; } acc[STICK_STOPS_MAX];
        uint8_t an = 0;
        for (int y = 2; y < h; y += 4)
            for (int x = 4; x < w; x += 8) {
                const int id = stickSweepId(x, y);
                if (id < 0) continue;
                uint8_t a = 0;
                while (a < an && acc[a].id != id) a++;
                if (a == an) { if (an == STICK_STOPS_MAX) continue; acc[an++] = { id, 0, 0, 0 }; }
                acc[a].sx += x; acc[a].sy += y; acc[a].c++;
            }
        StickCand cand[STICK_STOPS_MAX];
        uint8_t cn = 0;
        for (uint8_t a = 0; a < an; a++) {
            int cx = acc[a].sx / acc[a].c, cy = acc[a].sy / acc[a].c;
            if (stickSweepId(cx, cy) != acc[a].id) {
                int32_t best = INT32_MAX;
                for (int y = 2; y < h; y += 4)
                    for (int x = 4; x < w; x += 8)
                        if (stickSweepId(x, y) == acc[a].id) {
                            const int32_t d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                            if (d < best) { best = d; cx = x; cy = y; }
                        }
            }
            cand[cn++] = { acc[a].id, (int16_t)cx, (int16_t)cy,
                           (int16_t)stickIdHeight(stickSweepId, acc[a].id, cx, cy), acc[a].id / 100 };
        }
        cn = stickDropPartial(cand, cn);
        // A row is an id whose kind holds more than one: a list.
        for (uint8_t i = 0; i < cn; i++) {
            uint8_t same = 0;
            for (uint8_t j = 0; j < cn; j++) if (cand[j].group == cand[i].group) same++;
            if (same >= 2 || (state == AppState::WIFI_ADD && cand[i].group == (int)WifiAddHit::ROW)) s_stickHasRows = true;
            add(cand[i].x, cand[i].y);
        }
        return n;
    }
    if (stickIsList()) {
        // Each thing the hit test names gets one stop, at the middle of
        // everywhere it answered. In reading order, which for rows is down.
        struct Acc { int id; int32_t sx, sy; uint16_t c; } acc[12];
        uint8_t an = 0;
        for (int y = 2; y < h; y += 4)
            for (int x = 6; x < w; x += 12) {
                const int id = stickListId(x, y);
                if (id < 0) continue;
                uint8_t a = 0;
                while (a < an && acc[a].id != id) a++;
                if (a == an) { if (an == 12) continue; acc[an++] = { id, 0, 0, 0 }; }
                acc[a].sx += x; acc[a].sy += y; acc[a].c++;
            }
        const bool logRows = state == AppState::LOG || state == AppState::RAWSCAN;
        StickCand cand[12];
        uint8_t cn = 0;
        for (uint8_t a = 0; a < an; a++) {
            int cx = acc[a].sx / acc[a].c, cy = acc[a].sy / acc[a].c;
            if (stickListId(cx, cy) != acc[a].id) {
                // The middle missed (an L-shaped or split region): the nearest
                // point that is really this thing.
                int32_t best = INT32_MAX;
                for (int y = 2; y < h; y += 4)
                    for (int x = 6; x < w; x += 12)
                        if (stickListId(x, y) == acc[a].id) {
                            const int32_t d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                            if (d < best) { best = d; cx = x; cy = y; }
                        }
            }
            // Ids from 1000 up are panels' buttons and steppers' halves, not
            // rows: never dropped.
            cand[cn++] = { acc[a].id, (int16_t)cx, (int16_t)cy,
                           (int16_t)stickIdHeight(stickListId, acc[a].id, cx, cy), acc[a].id < 1000 ? 0 : -1 };
        }
        cn = stickDropPartial(cand, cn);
        for (uint8_t i = 0; i < cn; i++) {
            if (cand[i].group == 0) s_stickHasRows = true;
            add(cand[i].x, cand[i].y);
        }
        const bool panel = (state == AppState::SETTINGS && uiSettingsConfirmRow() != SettingsRow::NONE) ||
                           (state == AppState::SECURITY && uiSecurityAsking() != SecurityRow::NONE) ||
                           (state == AppState::DETECTION_FILTER && uiDetFilterAsking());
        // No scroll arrows: stepping past the last row scrolls the list
        // (see stickListStep), so the rows are all the cursor needs.
        if (!panel) s_stickRowsN = n;
        if (logRows) {
            const uint8_t bn = barStripN();
            const Theme::StripGeom bar = Theme::computeStrip(w, h, bn);
            for (int b = 0; b < bn; b++) add(bar.x[b] + bar.w[b] / 2, bar.y + bar.h / 2);
        } else if (!panel) {
            add(w / 2, h - Theme::pinnedBackH(w) / 2);                      // BACK
        }
        return n;
    }
    if (state == AppState::DESK || state == AppState::DEX) {
        int16_t xs[20], ys[20];
        const uint8_t k = state == AppState::DESK ? uiDeskStops(w, h, millis(), xs, ys, 20)
                                                  : uiDexStops(w, h, xs, ys, 20);
        int nx, ny;
        if (state == AppState::DESK && Notice::up(millis()) != Notice::Kind::NONE && Notice::centre(nx, ny)) add(nx, ny);
        for (uint8_t i = 0; i < k; i++) add(xs[i], ys[i]);
        return n;
    }
    if (state == AppState::DIARY) {
        add(w / 2, h - 11);             // BACK, though anywhere goes back
        return n;
    }
    if (state == AppState::DIAGNOSTICS) {
        const Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
        add(w / 2, h / 2 - 10);               // the next page
        add(w / 2, bar.y + bar.h / 2);        // BACK
        return n;
    }
    if (state == AppState::HUNT) {
        HuntBtn b[5];
        const uint8_t nb = uiHuntButtons(w, h, b);
        for (uint8_t i = 0; i < nb; i++) add(b[i].x + b[i].w / 2, b[i].y + b[i].h / 2);
        return n;
    }
    if (state == AppState::WATCH_ALERT) {
        add(w / 2, h / 3);              // anywhere dismisses
        if (!Security::locked()) add(w / 2, h - 14);             // REMOVE FROM WATCH LIST
        return n;
    }
#if defined(SENSE_CYD_APP)
    if (state == AppState::SENSING) {
        // One stop, the banner: a press there re-calibrates (or, with no
        // network saved, opens WIFI NETWORKS). HOME leaves, as from anywhere,
        // and hands the radio back to the detector.
#if SENSE_RICH
        // The page dots and the three buttons (touch boards: the T-Deck).
        int16_t xs[4], ys[4];
        const uint8_t k = uiSensingStops(w, h, xs, ys, 4);
        for (uint8_t i = 0; i < k; i++) add(xs[i], ys[i]);
        return n;
#else
        int16_t bx, by;
        uiSensingBannerStop(w, h, bx, by);
        add(bx, by);
        return n;
#endif
    }
#endif
#if !defined(SQW_STEPPING_STONE)
    if (state == AppState::SIGNAL) {
        // NEWSROOM: nothing to point at on the picture (the keys are the TV's
        // own buttons there: stickPoll); the remote's keys, lit whole, while
        // it is up, and a game's choices while it asks.
        int16_t xs[STICK_STOPS_MAX], ys[STICK_STOPS_MAX], ws[STICK_STOPS_MAX], hs[STICK_STOPS_MAX];
        const uint8_t k = uiSignalRemoteKeys(xs, ys, ws, hs, cap < STICK_STOPS_MAX ? cap : STICK_STOPS_MAX);
        for (uint8_t i = 0; i < k; i++) { s_stickRect[n] = { xs[i], ys[i], ws[i], hs[i] }; add(xs[i] + ws[i] / 2, ys[i] + hs[i] / 2); }
        s_stickRectOn = n > 0;
        return n;
    }
#endif
    add(w / 2, h - 12);                 // BACK, pinned to the bottom edge
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) add(w * (2 * c + 1) / 8, h * (2 * r + 1) / 6);
    return n;
}
// The sweep is a few hundred hit tests, so it is not run twice a frame: the
// answer is kept for a moment, and thrown away when the screen or a key moves.
static StickPt  s_stickPts[STICK_STOPS_MAX];
static uint8_t  s_stickPtsN = 0;
static uint32_t s_stickPtsAt = 0;
static AppState s_stickPtsState = AppState::BOOT;
static uint8_t stickStops(StickPt* out, bool fresh = false) {
    const uint32_t now = millis();
    if (fresh || !s_stickPtsAt || state != s_stickPtsState || now - s_stickPtsAt > 200) {
        s_stickPtsN = stickStopsBuild(s_stickPts, STICK_STOPS_MAX);
        s_stickPtsAt = now ? now : 1;
        s_stickPtsState = state;
    }
    memcpy(out, s_stickPts, sizeof(StickPt) * s_stickPtsN);
    return s_stickPtsN;
}

// The stop a key with a way to it lands on (SmallKeys::dir: 1 up, 2 down,
// 3 left, 4 right): the nearest one that way, scored as the distance ahead
// plus twice the distance off to the side, so the box straight above beats a
// nearer one off to one side. Ones in a 60-degree-ish cone go first; only if
// there are none does anything at all that way count, so no stop is left
// out of reach. -1 when nothing is that way (the cursor stays put).
static int stickDirStop(const StickPt* pts, uint8_t n, uint8_t from, uint8_t dir) {
    if (from >= n || !dir) return -1;
    const StickPt& c = pts[from];
    int best = -1, bestWide = -1;
    int32_t score = INT32_MAX, scoreWide = INT32_MAX;
    for (uint8_t i = 0; i < n; i++) {
        if (i == from) continue;
        const int dx = pts[i].x - c.x, dy = pts[i].y - c.y;
        const int ahead = dir == 1 ? -dy : dir == 2 ? dy : dir == 3 ? -dx : dx;
        const int side  = abs(dir <= 2 ? dx : dy);
        if (ahead < 8) continue;   // a row a few px off is not "that way"
        const int32_t s = ahead + 2 * side;
        if (side <= ahead * 2) { if (s < score) { score = s; best = i; } }
        else if (s < scoreWide) { scoreWide = s; bestWide = i; }
    }
    return best >= 0 ? best : bestWide;
}

static bool stickBackPoint(StickPt& at);   // below, after the scan picker's flag
static bool screenIsDimmed();               // below, with the backlight

// ---- lists that scroll under the cursor -------------------------------------
// The rows on screen are the stops. A step off the last row scrolls the list
// one item and keeps the cursor on the bottom row; a step off the first row
// does the same upwards. At the true end the cursor goes on to BACK (or LOG's
// bar), and a step past that jumps to the other end of the list: the whole
// list loops. Whether the list moved is only known after it redraws, so a
// step is left pending and settled a few frames later.
static int8_t   s_listPend = 0;          // +1/-1 a step, +2 jump to the top, -2 to the bottom
static int      s_listPendId = -1;       // the edge row's id before the step
static int16_t  s_listPendY = 0;         // ...and where it was
static uint32_t s_listPendAt = 0;       // when the scroll was asked for
static uint8_t  s_listPendTries = 0;
static bool     s_listPendDir = false;   // asked for by a key with a way to it: see stickListSettle
static const uint32_t LIST_SETTLE_MS = 150;   // several redraws: the hit tests read the last draw
#if SQW_TRACKBALL
static bool stickListBusy() { return s_listPend != 0; }
#endif

static bool stickListScroll(int delta) {
    switch (state) {
        case AppState::SETTINGS:         uiSettingsScroll(delta);  return true;
        case AppState::POWER_SAVER:      uiPowerScroll(delta);     return true;
        case AppState::SECURITY:         uiSecurityScroll(delta);  return true;
        case AppState::DETECTION_FILTER: uiDetFilterScroll(delta); return true;
        case AppState::LOG:              uiLogScroll(delta);       return true;
        case AppState::RAWSCAN:          uiRawScanScroll(delta);   return true;
        case AppState::IGNORE_LIST:      uiIgnoreListScroll(delta); return true;
#if SQUACH_MESH
        case AppState::MESH_MENU:        uiMeshMenuScroll(delta);  return true;
#endif
        default: return false;
    }
}

// Starts a list step if this press is one. False if it is an ordinary move.
// `dir`: a key with a way to it (up or down). It still scrolls off the top
// and bottom rows, but never jumps round the ends: from BACK, up is just the
// row above it.
static bool stickListStep(bool down, const StickPt* pts, uint8_t n, bool dir = false) {
    const uint8_t rows = s_stickRowsN;
    if (!stickIsList() || !rows || rows > n) return false;
    const uint8_t s = s_stickStop;
    int8_t pend = 0;
    if (down && s == rows - 1)      pend = 1;    // off the bottom row
    else if (!down && s == 0)       pend = -1;   // off the top row
    else if (dir)                   return false;
    else if (down && s == n - 1)    pend = 2;    // past the last stop: to the top
    else if (!down && s == rows)    pend = -2;   // back from BACK: to the bottom
    if (!pend) return false;
    s_listPendDir = dir;
    // The edge row as it is now: the hit tests follow the scroll at once,
    // so this has to be read before the list is moved.
    const StickPt& e = pts[pend > 0 ? rows - 1 : 0];
    s_listPendId = stickListId(e.x, e.y);
    s_listPendY = e.y;
    if (!stickListScroll(pend == 1 ? 1 : pend == -1 ? -1 : pend == 2 ? -10000 : 10000)) return false;
    s_listPend = pend;
    s_listPendAt = millis();
    s_listPendTries = 0;
    s_stickPtsAt = 0;
    return true;
}

// After the redraw: where the cursor lands. True once it has.
static bool stickListSettle(StickPt* pts, uint8_t& n) {
    if (!stickIsList()) { s_listPend = 0; return false; }
    if (millis() - s_listPendAt < LIST_SETTLE_MS) return false;
    n = stickStops(pts, true);
    const uint8_t rows = s_stickRowsN;
    if (!n) { s_listPend = 0; return false; }
    if (s_listPend == 2)  { s_stickStop = 0; s_listPend = 0; return true; }
    if (s_listPend == -2) { s_stickStop = rows ? rows - 1 : 0; s_listPend = 0; return true; }
    const bool down = s_listPend > 0;
    bool moved = true;
    for (uint8_t i = 0; i < rows; i++)
        if (stickListId(pts[i].x, pts[i].y) == s_listPendId) { moved = pts[i].y != s_listPendY; break; }
    if (moved && rows) {
        const uint8_t edge = down ? rows - 1 : 0;
        // Only a heading came into view: the same row is still at the edge.
        // One more item, up to a few times.
        if (stickListId(pts[edge].x, pts[edge].y) == s_listPendId && s_listPendTries < 4) {
            s_listPendY = pts[edge].y;
            stickListScroll(down ? 1 : -1);
            s_listPendAt = millis();
            s_listPendTries++;
            s_stickPtsAt = 0;
            return false;
        }
        s_stickStop = edge;
    } else if (s_listPendDir && rows) {
        // Already at its end, and the key has a way: whatever is that way
        // from the edge row (LOG's bar or BACK below; a button above), or
        // stay on the row.
        const uint8_t edge = down ? rows - 1 : 0;
        const int to = stickDirStop(pts, n, edge, down ? 2 : 1);
        s_stickStop = to >= 0 ? (uint8_t)to : edge;
    } else {
        // The list was already at its end: on to BACK, or round to it.
        s_stickStop = down ? (rows < n ? rows : 0) : (uint8_t)(n - 1);
    }
    s_listPend = 0;
    return true;
}
// The highlight is always up on every screen but the main one, which is
// Squachy's stage: there it shows after a key and fades after STICK_SHOW_MS.
static bool stickCursorShown(uint32_t now) {
#if SQW_TOUCH_CURSOR
    // A touch board: the highlight only while the trackball is in use.
    return s_stickShownAt && now - s_stickShownAt < TDECK_CURSOR_MS;
#endif
    // A scan with nothing found yet has nothing worth lighting up: no
    // highlight until a row arrives, unless a key was just pressed.
    if ((state == AppState::RAWSCAN || state == AppState::WIFI_ADD) && !s_stickHasRows)
        return s_stickShownAt && now - s_stickShownAt < STICK_SHOW_MS;
    if (state != AppState::CLEAR) return true;
    return s_stickShownAt && now - s_stickShownAt < STICK_SHOW_MS;
}
static TouchPoint stickPoll() {
    TouchPoint tp = { false, 0, 0 };
    const uint32_t now = millis();
    const int w = tft.width(), h = tft.height();
    // A scripted drag: down in the middle, then a row's worth a frame, then
    // up. Three steps is three rows, which is a page less one on this screen.
    if (s_stickDrag) {
        if (s_stickDragStep > 3) { s_stickDrag = 0; s_stickPtsAt = 0; return tp; }
        tp.valid = true;
        tp.x = w / 2;
        tp.y = h / 2 - s_stickDrag * 12 * s_stickDragStep;
        s_stickDragStep++;
        return tp;
    }
    // A new screen starts with its first stop and no "key just pressed": the
    // key that opened it does not count, so a scan opening on nothing found
    // shows no highlight.
    if (state != s_stickStopState) {
        s_stickStopState = state; s_stickStop = 0; s_listPend = 0;
#if SQW_TOUCH_CURSOR
        // The ball that opened this screen goes on through it: the
        // highlight stays up, on the first stop.
        if (s_stickShownAt) s_stickShownAt = now ? now : 1;
#else
        s_stickShownAt = 0;
#endif
    }
    StickPt pts[STICK_STOPS_MAX];
    uint8_t n = stickStops(pts);
    if (s_stickStop >= n) s_stickStop = 0;
#if SQW_DEVTOOLS
    SmallKeys keys = smallKeysRead();
    devKeysMerge(keys);
#else
    const SmallKeys keys = smallKeysRead();
#endif
#if defined(CARDPUTER_ADV) || defined(CORES3)
    // The keyboard: a character goes to the text screen that is up, a letter
    // anywhere else is a hotkey, done by loop() where the screens are.
    if (keys.ch) {
        lastTouch = now;
        if (state == AppState::WIFI_PASS) uiWifiPassKey(keys.ch, now);
        else                              uiPhoneKey(keys.ch);
    }
#endif
#if defined(CARDPUTER_ADV)
    // A letter on a button of this screen presses it (E and B are always
    // the EXT screen and the background). Two buttons with one letter: the
    // key steps between them and ENTER presses. No button: a global hotkey.
#if SQW_DEVTOOLS
    if (s_devHots) {
        s_devHots = false;
        const Theme::HotButton* hb = nullptr;
        const uint8_t hn = Theme::hotButtons(&hb);
        Serial.printf("[hots] screen %u, %u stops:", (unsigned)state, (unsigned)n);
        for (uint8_t i = 0; i < n; i++) {
            const Theme::HotButton* best = nullptr;
            for (uint8_t j = 0; j < hn; j++) {
                const Theme::HotButton& b = hb[j];
                if (pts[i].x < b.x || pts[i].x >= b.x + b.w || pts[i].y < b.y || pts[i].y >= b.y + b.h) continue;
                if (!best || b.seq > best->seq) best = &b;
            }
            Serial.printf(" %u@%d,%d=%c", (unsigned)i + 1, (int)pts[i].x, (int)pts[i].y, best && best->c ? best->c : '-');
        }
        Serial.println();
    }
#endif
    // In the open SCAN picker B is BLE, not the background. So it is on
    // SERIOUS MODE's scan, whose BLE button sits right of BACK.
    const bool rawB    = keys.hot == 'b' && state == AppState::RAWSCAN && Settings::serious();
    // LOG's CLR wipes the log with no confirm: never one stray key away.
    if (keys.hot == 'c' && state == AppState::LOG) return tp;
    const bool pickerB = (keys.hot == 'b' && state == AppState::CLEAR && s_scanPickerOpen) || rawB;
    if (keys.hot && keys.hot != 'e' && (keys.hot != 'b' || pickerB) && n && !s_stickHoldUntil && !s_stickDrag &&
        state != AppState::BOOT && state != AppState::LOCKED) {
        const Theme::HotButton* hb = nullptr;
        const uint8_t hn = Theme::hotButtons(&hb);
        uint8_t hit[STICK_STOPS_MAX]; uint8_t hits = 0;
        for (uint8_t i = 0; i < n; i++) {
            if (pts[i].kind == 1 || pts[i].kind == 2) continue;
            const Theme::HotButton* best = nullptr;
            for (uint8_t j = 0; j < hn; j++) {
                const Theme::HotButton& b = hb[j];
                if (pts[i].x < b.x || pts[i].x >= b.x + b.w || pts[i].y < b.y || pts[i].y >= b.y + b.h) continue;
                if (!best || b.seq > best->seq) best = &b;
            }
            if (best && best->c == keys.hot) hit[hits++] = i;
        }
        if (rawB) {
            // BACK and BLE both start with B: BLE is the right one. On the
            // BLE scan the button says WIFI, and B does nothing at all.
            uint8_t r = 0;
            for (uint8_t k = 1; k < hits; k++) if (pts[hit[k]].x > pts[hit[r]].x) r = k;
            if (hits < 2) return tp;
            hit[0] = hit[r]; hits = 1;
        }
        else if (hits && pickerB) hits = 1;   // BLE, the first; never its BACK
        if (hits) {
            // Not lastTouch: the screens debounce the tap against it.
            s_stickShownAt = now ? now : 1;
            uint8_t pick = hit[0];
            for (uint8_t k = 0; k < hits; k++) if (hit[k] == s_stickStop) { pick = hit[(k + 1) % hits]; break; }
            s_stickStop = pick;
            if (hits > 1) {
                lastTouch = now;
                Serial.printf("[keys] hotkey %c: stop %u, one of %u\n", keys.hot, (unsigned)pick + 1, (unsigned)hits);
                return tp;
            }
            const StickPt at = pts[pick];
            Serial.printf("[keys] hotkey %c presses stop %u at %d,%d (screen %u)\n", keys.hot, (unsigned)pick + 1, (int)at.x, (int)at.y, (unsigned)state);
            s_stickHoldPt = at;
            s_stickHoldUntil = now + 120;
            tp.valid = true; tp.x = at.x; tp.y = at.y;
            return tp;
        }
    }
    if (keys.hot) s_cardHot = keys.hot;
#endif
#if !defined(SQW_STEPPING_STONE)
    // NEWSROOM: the keys are the TV's own buttons. With the remote down, a
    // press brings it up (and only that: the press that opened it is not also
    // a press on its first key), a roll right or the right arrow skips to the
    // next segment, and BACK or HOME leaves the show; nothing is drawn over
    // the picture. With it up its keys are the stops, and BACK puts it down.
    // A Cardputer had none of this until v1.56.0: once in the show, no key
    // got it out, and a restart came back to it.
    if (state == AppState::SIGNAL) {
        static bool swallow = false, wasUp = false;
        if (swallow) {
            if (keys.press || keys.select) { s_stickKey1Was = keys.press; return tp; }
            swallow = false;
        }
        if (screenIsDimmed() && (keys.press || keys.select || keys.next || keys.prev || keys.back)) {   // in the dark a key only wakes it
            swallow = keys.press || keys.select;
            s_stickKey1Was = keys.press;
            lastTouch = now;
            return tp;
        }
        const bool up = uiSignalRemoteUp();
        if (up != wasUp) { wasUp = up; n = stickStops(pts, true); s_stickStop = 0; }   // not the other one's stops
        if (keys.back && up) {
            uiSignalRemoteBack();
            s_stickPtsAt = 0; s_stickStop = 0;
            lastTouch = now;
            Serial.println("[keys] newsroom: remote back");
            return tp;
        }
        if (keys.back || keys.home) {
            s_stickHome = true;
            lastTouch = now;
            Serial.println("[keys] newsroom: leaving");
            return tp;
        }
        if (!up && !s_stickHoldUntil) {
#if defined(CARDPUTER_ADV)
            StickPt at = { 0, 0, 0 };
            int kx, ky;
#if SQUACH_MESH
            if (s_cardHot == 'r') { s_cardHot = 0; uiSignalMailKey(now); s_stickStop = 0; s_stickPtsAt = 0; lastTouch = now; Serial.println("[keys] newsroom: mail"); return tp; }   // answer the squad
#endif
            if (s_cardHot && uiSignalKeyAt(s_cardHot, kx, ky)) {
                Serial.printf("[keys] newsroom: %c at %d,%d\n", s_cardHot, kx, ky);
                s_cardHot = 0;
                at.x = (int16_t)kx; at.y = (int16_t)ky;
                s_stickHoldPt = at;
                s_stickHoldUntil = now + 120;
                tp.valid = true; tp.x = at.x; tp.y = at.y;
                return tp;
            }
#endif
            if (keys.press && uiSignalWantsHold()) {   // a game's hold to hide: the key is the finger
                s_stickKey1Was = true;
                tp.valid = true; tp.x = w / 2; tp.y = h / 2;
                return tp;
            }
#if defined(STICKS3)
            // Its two buttons: a click of the front one is the remote. Held,
            // it takes what the picture is offering -- the snooze, the
            // guest's card, CALL -- and with nothing on offer it skips on.
            if (!n && keys.select) {
                int kx, ky;
                for (const char* c = "yic"; *c; c++) {
                    if (!uiSignalKeyAt(*c, kx, ky)) continue;
                    Serial.printf("[keys] newsroom: %c at %d,%d\n", *c, kx, ky);
                    s_stickHoldPt = { (int16_t)kx, (int16_t)ky, 0 };
                    s_stickHoldUntil = now + 120;
                    tp.valid = true; tp.x = kx; tp.y = ky;
                    return tp;
                }
            }
#endif
            if (!n) {
#if defined(STICKS3)
                const bool skip = keys.select, open = keys.next;
#elif SQW_TRACKBALL
                const bool skip = keys.dir == 4;
#else
                const bool skip = keys.next;
#endif
#if !defined(STICKS3)
                const bool open = keys.select || (keys.press && !s_stickKey1Was);
#endif
                if (open) {
                    uiSignalOpenRemote(now);
                    swallow = true;
                    s_stickStop = 0; s_stickPtsAt = 0; s_stickShownAt = now ? now : 1;
                    lastTouch = now;
                    Serial.println("[keys] newsroom: the remote");
                } else if (skip) {
                    uiSignalSkip(now);
                    lastTouch = now;
                    Serial.println("[keys] newsroom: next");
                }
                s_stickKey1Was = keys.press;
                return tp;
            }
        }
    }
#endif
#if defined(STICKS3) && SQUACH_MESH
    // Naming him: the front button steps a letter on, the side one a letter
    // back, and the front one held uses it. Held, the side one still goes home.
    if (state == AppState::PHONE && !keys.home) {
        if (keys.next || keys.back || keys.select) {
            const bool wake = screenIsDimmed();
            lastTouch = now;
            if (!wake) {
                if (keys.select) uiPhoneWheelTake();
                else             uiPhoneWheel(keys.next ? 1 : -1);
            }
        }
        return tp;
    }
#endif
    const bool k1 = keys.press;
    if (keys.home) {
        s_stickHome = true;
        Serial.println("[keys] home");
    }
    // CHARGE MODE wakes on a tap: on these boards, any key is that tap.
    if (chargeModeOn() && (keys.next || keys.prev || keys.select || keys.back || keys.press)) {
        s_stickHoldPt = { (int16_t)(w / 2), (int16_t)(h / 2), 0 };
        s_stickHoldUntil = now + 120;
        tp.valid = true; tp.x = w / 2; tp.y = h / 2;
        return tp;
    }
    // A card that closes on a tap anywhere: SELECT is that tap. Before the
    // wake below, which sets lastTouch: the card debounces against it and
    // would throw its own tap away.
    if (!n && keys.select && state == AppState::OUTFIT_UNLOCK && !s_stickHoldUntil) {
        s_stickHoldPt = { (int16_t)(w / 2), (int16_t)(h / 2), 0 };
        s_stickHoldUntil = now + 120;
        tp.valid = true; tp.x = w / 2; tp.y = h / 2;
        return tp;
    }
    // A screen with nothing to point at (FOB MODE) still wakes on a key.
    if (!n && (keys.next || keys.prev || keys.select)) lastTouch = now;
    // A list step waiting on the redraw: see stickListStep().
    if (s_listPend && stickListSettle(pts, n)) {
        Serial.printf("[keys] stop %u of %u at %d,%d (screen %u)\n", (unsigned)s_stickStop + 1, (unsigned)n,
                      (int)pts[s_stickStop].x, (int)pts[s_stickStop].y, (unsigned)state);
    }
    if ((keys.next || keys.prev) && n && !s_listPend) {
        // A hidden cursor (only ever on the main screen) just reappears.
        // Everywhere else every press moves.
        if (!stickCursorShown(now)) {
        } else if (keys.dir) {
            // The way the ball or stick went: the stop that way on the screen.
            const bool vert = keys.dir <= 2;
            if (!(vert && stickListStep(keys.dir == 2, pts, n, true))) {
                const int to = stickDirStop(pts, n, s_stickStop, keys.dir);
                if (to >= 0) s_stickStop = (uint8_t)to;
            }
        } else if (!stickListStep(keys.next, pts, n)) {
            s_stickStop = (uint8_t)((s_stickStop + (keys.next ? 1 : n - 1)) % n);
        }
        s_stickShownAt = now ? now : 1;
        lastTouch = now;
        if (!s_listPend)
            Serial.printf("[keys] stop %u of %u at %d,%d (screen %u)\n", (unsigned)s_stickStop + 1, (unsigned)n,
                          (int)pts[s_stickStop].x, (int)pts[s_stickStop].y, (unsigned)state);
    }
    // BACK: a tap on the screen's own way back. A screen with none goes home.
    if (keys.back && !s_stickHoldUntil && !s_stickDrag) {
        // Not lastTouch: the screens debounce a tap against it, and this IS
        // the tap. It sets lastTouch itself when the screen takes it.
        StickPt at = { 0, 0, 0 };
        if (stickBackPoint(at)) {
            s_stickHoldPt = at;
            s_stickHoldUntil = now + 120;
            Serial.printf("[keys] back at %d,%d (screen %u)\n", (int)at.x, (int)at.y, (unsigned)state);
            tp.valid = true; tp.x = at.x; tp.y = at.y;
            return tp;
        }
        s_stickHome = true;
        Serial.println("[keys] back: no way back here, going home");
    }
    // SELECT: a tap at the cursor (a hold on a long-press stop, a scroll on an
    // arrow). With the cursor hidden it only shows where it is.
    if (keys.select && n && !s_stickHoldUntil && !s_stickDrag) {
        if (!stickCursorShown(now)) {
            s_stickShownAt = now ? now : 1;
#if SQW_TOUCH_CURSOR
            lastTouch = now;   // the ball pressed to find the cursor also wakes a dimmed screen
#endif
        } else {
            const StickPt at = pts[s_stickStop];
            s_stickShownAt = now ? now : 1;
            Serial.printf("[keys] select %u at %d,%d (screen %u)\n", (unsigned)s_stickStop + 1, (int)at.x, (int)at.y, (unsigned)state);
            if (at.kind == 1 || at.kind == 2) {
#if SQUACH_MESH
                if (state == AppState::MESH_MENU) { uiMeshMenuScroll(at.kind == 1 ? 3 : -3); s_stickPtsAt = 0; return tp; }
#endif
                s_stickDrag = at.kind == 1 ? 1 : -1;
                s_stickDragStep = 0;
                return tp;
            }
            s_stickHoldPt = at;
            s_stickHoldUntil = now + 120;
            tp.valid = true; tp.x = at.x; tp.y = at.y;
            return tp;
        }
    }
    if (s_stickHoldUntil) {
        if ((int32_t)(now - s_stickHoldUntil) < 0) {
            tp.valid = true; tp.x = s_stickHoldPt.x; tp.y = s_stickHoldPt.y;
            s_stickKey1Was = k1;
            return tp;
        }
        s_stickHoldUntil = 0;
        s_stickPtsAt = 0;
    }
    if (k1 && (pts[s_stickStop].kind == 1 || pts[s_stickStop].kind == 2)) {
        if (!s_stickKey1Was) {
            lastTouch = now;
#if SQUACH_MESH
            // This one has no drag of its own to script: it never scrolled
            // before there was a screen too short for it.
            if (state == AppState::MESH_MENU) { uiMeshMenuScroll(pts[s_stickStop].kind == 1 ? 3 : -3); s_stickPtsAt = 0; }
            else
#endif
            {
                s_stickDrag = pts[s_stickStop].kind == 1 ? 1 : -1;
                s_stickDragStep = 0;
            }
        }
    } else if (k1) {
        tp.valid = true;
        tp.x = pts[s_stickStop].x;
        tp.y = pts[s_stickStop].y;
    }
    if (k1) s_stickShownAt = now ? now : 1;
    s_stickKey1Was = k1;
    return tp;
}
#if SQW_TOUCH_CURSOR
// The T-Deck's two pointers. A finger on the glass wins, puts the highlight
// out and throws away what the ball was doing. Off the glass, the ball's
// cursor runs, but only while there is something for it to do: the stops'
// hit-test sweep is not worth a frame's time while nobody is rolling.
static TouchPoint tdeckBallPoll() {
    const uint32_t now = millis();
    if (!tdeckBallPending() && !s_stickHoldUntil && !s_stickDrag && !s_listPend && !stickCursorShown(now))
        return TouchPoint{ false, 0, 0 };
    return stickPoll();
}
static void tdeckBallTouched() {
    s_stickShownAt = 0;
    s_stickHoldUntil = 0;
    s_stickDrag = 0;
    s_listPend = 0;
    tdeckBallForget();
}
#endif

#if defined(SQW_SMALL)
// What the buttons do, along the bottom of the first few pages ever opened:
// gone after three seconds, or at the first press.
static void stickHint(TFT_eSPI& t, uint32_t now) {
    static AppState was = AppState::BOOT;
    static uint32_t at = 0, press = 0;   // when it came up, and the press that opened the page
    if (state != was) {
        const AppState from = was;
        was = state; at = 0;
        const bool page = stickIsList() || stickIsSweep() || stickIsRectScreen() || state == AppState::DEX || state == AppState::DIAGNOSTICS;
        // Never over a question's own buttons.
        const bool asks = state == AppState::MESH_WARN || state == AppState::NUDGE;
        if (page && !asks && from != AppState::BOOT && Settings::buttonHint()) at = now ? now : 1;
    }
    if (at && now - at < 150) press = s_stickShownAt;
    if (!at || now - at > 3000 || s_stickShownAt != press) { at = 0; return; }
    const int w = t.width(), h = t.height();
#if defined(STICKS3)
    const char* say = "FRONT: next, hold: open   SIDE: back";
#else
    const char* say = "ARROWS: move  ENTER: open  ESC: back";
#endif
    t.fillRect(0, h - 13, w, 13, Theme::BG);
    t.drawFastHLine(0, h - 13, w, Theme::AMBER);
    t.setTextFont(1); t.setTextSize(1);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor((w - t.textWidth(say)) / 2, h - 10);
    t.print(say);
}
#endif

// The cursor: amber brackets round the stop, or an arrow on the two that
// scroll, drawn last, over the frame.
// ---- the focus highlight ---------------------------------------------------
// The whole button under the cursor lights up: a purple > cyan > pink
// gradient sliding through its background, its text and edges knocked to
// black on top, a border flashing white and pink, and a stutter every few
// frames. Squachware's own palette (docs/SQUACHWARE-AESTHETIC.md), turned up.
//
// What counts as "the button" is asked of the screen itself: whatever its own
// hit test names at the cursor, grown outwards until the answer changes.

// What is at (x,y) on this screen, as an id: the same id across one button,
// a different one on the next, -1 where nothing answers. Only hit tests that
// answer without acting.
static int stickRegionId(int x, int y) {
    const int w = tft.width(), h = tft.height();
    // HUNT is not one: its BACK and STOP are a centred pair of their own.
    const bool barScreen = state == AppState::CLEAR || state == AppState::DIAGNOSTICS;
    if (state == AppState::CLEAR) {
        int barN;
        const Theme::StripGeom bar = Theme::computeHomeBar(w, h, barN);
        for (int b = 0; b < barN; b++)
            if (x >= bar.x[b] && x < bar.x[b] + bar.w[b] && y >= bar.y && y < bar.y + bar.h) return 9100 + b;
    } else if (barScreen) {
        const Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
        for (int b = 0; b < 3; b++)
            if (x >= bar.x[b] && x < bar.x[b] + bar.w[b] && y >= bar.y && y < bar.y + bar.h) return 9100 + b;
    }
    if (stickIsSweep()) return stickSweepId(x, y);
    if (stickIsList()) {
        const int id = stickListId(x, y);
        if (id >= 0) return id;
        if (state == AppState::RAWSCAN || state == AppState::LOG) {
            const uint8_t bn = barStripN();
            const Theme::StripGeom bar = Theme::computeStrip(w, h, bn);
            for (int b = 0; b < bn; b++)
                if (x >= bar.x[b] && x < bar.x[b] + bar.w[b] && y >= bar.y && y < bar.y + bar.h) return 9200 + b;
            return -1;
        }
        if (uiSettingsTapPinnedBack(*canvas, x, y, w, h)) return 9000;
        return -1;
    }
    switch (state) {
        case AppState::CLEAR: {
            if (s_scanPickerOpen) return -1;
            DetectionType col;
            if (uiClearCounterHit(x, y, col)) return 9500 + (int)col;
            if (uiClearBubbleHit(x, y))      return 9600;
            if (uiClearSquadHit(x, y))       return 9601;
            if (uiClearWatchPillHit(x, y))   return 9602;
            return -1;
        }
        case AppState::ALERT: {
            if (s_infoPending) return -1;
            const int chipHit = uiAlertHitSnoozeChip(x, y, w, h);
            if (chipHit >= 0)                   return 9407 + chipHit;
            if (uiAlertHitSnooze(x, y, w, h))   return 9400;
            if (uiAlertHitHunt(x, y, w, h))     return 9401;
            if (uiAlertHitMoreInfo(x, y, w, h)) return 9402;
            if (uiAlertHitRing(x, y, w, h))     return 9404;
            if (uiAlertHitSayHi(x, y, w, h))    return 9404;   // the same slot, on another card
            if (uiAlertHitIgnore(x, y, w, h))   return 9403;
            if (uiAlertHitWatch(x, y, w, h))    return 9405;
            if (uiAlertHitQueue(x, y, w, h))    return 9406;
            return -1;
        }
        case AppState::HUNT:
        {
            const HuntAct a = uiHuntHit(x, y, w, h);
            return a == HuntAct::NONE ? -1 : 9700 + (int)a;
        }
        case AppState::DESK:
            if (uiDeskHitBack(x, y, w, h))     return 9300;
            if (uiDeskHitTimer(x, y, w, h))    return 9301;
            if (uiDeskHitSettings(x, y, w, h)) return 9302;
            return -1;
        default: return -1;
    }
}

// RGB332 from 8-bit channels: the frame sprite's own pixel format.
static inline uint8_t rgb332(uint8_t r, uint8_t g, uint8_t b) {
    return (uint8_t)((r & 0xE0) | ((g & 0xE0) >> 3) | (b >> 6));
}

static void stickDrawCursor(TFT_eSPI& t, uint32_t now) {
    if (!stickCursorShown(now)) return;
    StickPt pts[STICK_STOPS_MAX];
    const uint8_t n = stickStops(pts);
    if (s_stickStop >= n) return;
    const StickPt p = pts[s_stickStop];
    const int w = tft.width(), h = tft.height();
    // What the row under the cursor does, at the end of the screen it is not in.
    if (state == AppState::SETTINGS && p.kind == 0 && uiSettingsConfirmRow() == SettingsRow::NONE)
        uiSettingsCursorHelp(t, uiSettingsHitTest(*canvas, p.x, p.y, w, h), p.y, now);

    // The button's rectangle: grown from the cursor while the id holds.
    int x0, x1, y0, y1;
    bool region = false;
    const int id = (p.kind == 1 || p.kind == 2 || s_stickRectOn) ? -1 : stickRegionId(p.x, p.y);
    if (s_stickRectOn) {
        const StickRect& r = s_stickRect[s_stickStop];
        x0 = r.x; y0 = r.y; x1 = r.x + r.w - 1; y1 = r.y + r.h - 1;
        region = r.w >= 6 && r.h >= 6;
    } else if (id >= 0) {
        x0 = x1 = p.x; y0 = y1 = p.y;
        while (x0 > 0     && stickRegionId(x0 - 1, p.y) == id) x0--;
        while (x1 < w - 1 && stickRegionId(x1 + 1, p.y) == id) x1++;
        while (y0 > 0     && stickRegionId(p.x, y0 - 1) == id) y0--;
        while (y1 < h - 1 && stickRegionId(p.x, y1 + 1) == id) y1++;
        region = (x1 - x0) >= 6 && (y1 - y0) >= 6;
    }
    if (!region) {
        // No button to ask about (Squachy, a tile, an icon, a scroll arrow):
        // a box round the point, frame only, the thing inside left alone.
        const int rx = (p.kind == 1 || p.kind == 2) ? 9 : 14, ry = (p.kind == 1 || p.kind == 2) ? 8 : 11;
        x0 = p.x - rx; x1 = p.x + rx; y0 = p.y - ry; y1 = p.y + ry;
    }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w - 1) x1 = w - 1;
    if (y1 > h - 1) y1 = h - 1;

    // The gradient, built once: purple > cyan > pink > purple, 24 steps.
    static uint8_t grad[24];
    static bool gradOk = false;
    if (!gradOk) {
        static const uint8_t K[4][3] = { { 0xB4, 0x00, 0xFF }, { 0x00, 0xFF, 0xF5 }, { 0xFF, 0x2E, 0xC8 }, { 0xB4, 0x00, 0xFF } };
        for (int i = 0; i < 24; i++) {
            const int seg = i / 8, f = i % 8;
            uint8_t c[3];
            for (int k = 0; k < 3; k++) c[k] = (uint8_t)(K[seg][k] + (K[seg + 1][k] - K[seg][k]) * f / 8);
            grad[i] = rgb332(c[0], c[1], c[2]);
        }
        gradOk = true;
    }

    // The flicker: a new beat every 70 ms. Most beats slide the gradient,
    // about one in six flashes it white-hot, one in seven runs it backwards.
    const uint32_t beat = now / 70;
    const uint32_t mix = beat * 2654435761u;
    const bool flash = (mix >> 26) % 6 == 0;
    const bool back = (mix >> 24) % 7 == 0;
    const int slide = (int)((now / 35) % 24);

    uint8_t* buf = (frame.getColorDepth() == 8) ? frame.buf() : nullptr;
    const int bw = frame.bufW();
    if (region && buf && &t == (TFT_eSPI*)&frame) {
        const int rw = x1 - x0 + 1;
        // The button's own face is its most common colour, dark or light:
        // everything else in it is text or edge. Brightness alone took the
        // Win95 buttons' grey face for ink and blacked them out whole.
        uint8_t face = 0;
        {
            static uint16_t hist[256];
            memset(hist, 0, sizeof hist);
            for (int y = y0; y <= y1; y++) {
                const uint8_t* row = buf + y * bw;
                for (int x = x0; x <= x1; x++) hist[row[x]]++;
            }
            for (int c = 1; c < 256; c++) if (hist[c] > hist[face]) face = (uint8_t)c;
        }
        for (int y = y0; y <= y1; y++) {
            uint8_t* row = buf + y * bw;
            for (int x = x0; x <= x1; x++) {
                const uint8_t v = row[x];
                const bool ink = v != face;
                if (ink) { row[x] = 0x00; continue; }
                if (flash) { row[x] = 0xFF; continue; }
                int gi = (x - x0) * 24 / rw + (back ? -slide : slide) + (y - y0) / 3;
                gi %= 24; if (gi < 0) gi += 24;
                row[x] = grad[gi];
            }
        }
    }
    // The border: a cyan/purple ring, then 2 px white and pink by turns,
    // all INSIDE the button. A screen repaints its own buttons and often
    // nothing around them, so a ring drawn outside stayed behind as a ghost.
    const uint16_t edge = (beat & 1) ? TFT_WHITE : Theme::PINK;
    t.drawRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1, (beat % 3 == 0) ? Theme::CYAN : Theme::PURPLE);
    if (x1 - x0 > 6 && y1 - y0 > 6) {
        t.drawRect(x0 + 1, y0 + 1, x1 - x0 - 1, y1 - y0 - 1, edge);
        t.drawRect(x0 + 2, y0 + 2, x1 - x0 - 3, y1 - y0 - 3, edge);
    }
    if (p.kind == 1 || p.kind == 2) {
        // The scroll arrow, drawn bold over its box.
        const bool down = p.kind == 1;
        t.fillRect(x0 + 2, y0 + 2, x1 - x0 - 3, y1 - y0 - 3, (beat & 2) ? Theme::CYAN : Theme::PINK);
        for (int i = 0; i < 7; i++) {
            const int half = down ? 6 - i : i;
            t.drawFastHLine(p.x - half, p.y - 3 + i, 2 * half + 1, TFT_BLACK);
        }
    }
}
#endif

// Raw touch -> screen, the same way on every board: the Fit gives a point
// in the panel's native (rotation 0) frame, and the rotation step turns it
// into this rotation's coordinates. No board has its own maths any more.
static TouchPoint pollTouch() {
#if defined(SQW_SMALL)
    return stickPoll();
#endif
    TouchPoint tp = { false, 0, 0 };
    int16_t a, b;
#if defined(CORES3)
    bool gotTouch = wakeTouchPending;
    if (gotTouch) {
        a = wakeTouchA; b = wakeTouchB;
        wakeTouchPending = false;
    } else gotTouch = sampleTouchRaw(a, b);
#else
    const bool gotTouch = sampleTouchRaw(a, b);
#endif
#if SQW_TOUCH_CURSOR
    s_tpFromBall = !gotTouch;
    if (!gotTouch) return tdeckBallPoll();   // the trackball's cursor, off the glass
    tdeckBallTouched();
#elif defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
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
    TouchFit::toScreen(s_touchFit, a, b, screenRotation, sx, sy);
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
#if defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
    if (sane) { s_held = tp; s_heldMs = millis(); }
#endif
    return tp;
}

// ---- Raw readers ----
static bool rawReadCap(int16_t& a, int16_t& b) {
    uint16_t nx, ny;
    if (!CapTouch::read(nx, ny)) return false;
    a = (int16_t)nx;
    b = (int16_t)ny;
    return true;
}

static bool rawReadResistive(int16_t& a, int16_t& b) {
#if defined(ZLX_ESP32_2)
    // XPT2046 PENIRQ is active LOW.
    // These control bytes leave PD1=0 and PD0=0, keeping PENIRQ enabled.
    if (digitalRead(TOUCH_IRQ) != LOW) return false;
    
    uint16_t z1 = zlxSoftSpiXfer16(0xB0);
    if (z1 < 80 || z1 > 4000) return false;
    
    delayMicroseconds(200);
    
    uint16_t x1 = zlxSoftSpiXfer16(0xD0);
    uint16_t y1 = zlxSoftSpiXfer16(0x90);
    
    uint16_t x2 = zlxSoftSpiXfer16(0xD0);
    uint16_t y2 = zlxSoftSpiXfer16(0x90);
	
    if (abs((int)x1 - (int)x2) > 150 || abs((int)y1 - (int)y2) > 150) return false;
    a = (int16_t)((x1 + x2) / 2);
    b = (int16_t)((y1 + y2) / 2);
    return true;
#elif defined(TOUCH_SHARES_DISPLAY_BUS) || defined(CYD35R)
    // None of these boards' `touch` (XPT2046_Touchscreen) object is ever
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

#if defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
// AWOK and the 3.5" used TFT_eSPI's getTouch(), whose filtering is part of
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
#if defined(CORES3)
    return usingCapTouch && tft.readTouch(a, b);
#elif defined(SQW_SMALL)
    (void)a; (void)b;
    return false;   // no touch panel at all: the buttons drive it
#elif defined(WT32SC01)
    // WT32-SC01: FT6336 on I2C (SDA 18 / SCL 19, 0x38), panel pixels in the
    // native portrait frame, like the GT911 path.
    uint16_t x, y;
    if (!CapTouch::read(x, y)) return false;
    a = (int16_t)x; b = (int16_t)y;
    return true;
#elif defined(CROWPANEL7) || defined(CYD32C) || defined(CYD35C) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
    // The GT911 already reports panel pixels; TouchFit divides by the scale,
    // so nothing else differs.
    uint16_t x, y;
    if (!Gt911::read(x, y)) return false;
    a = (int16_t)x; b = (int16_t)y;
    return true;
#elif defined(WS_C5_35)
    // FT6336 on I2C, panel pixels in the native portrait frame (like the GT911
    // path) -- the per-read C5 bus fix lives inside WsTouch::read(). The C5's
    // FT6336 intermittently drops a read (returns no points) even with a finger
    // held down, which made a grab/drag keep "letting go" and re-latching. Hold
    // the last good contact for a short grace window so a single missed read
    // does not read as a finger lift -- a genuine release (no read for longer)
    // still falls through to "up".
    {
        static int16_t  s_lastA = 0, s_lastB = 0;
        static uint32_t s_lastOk = 0;
        uint16_t x, y;
        if (WsTouch::read(x, y)) {
            s_lastA = (int16_t)x; s_lastB = (int16_t)y; s_lastOk = millis();
            a = s_lastA; b = s_lastB;
            return true;
        }
        if (s_lastOk && (uint32_t)(millis() - s_lastOk) < 90) {   // bridge a dropout
            a = s_lastA; b = s_lastB;
            return true;
        }
        return false;
    }
#elif defined(FREENOVE_S3_35)
    uint16_t x, y;
    if (!St77922Touch::read(x, y)) return false;
    a = (int16_t)x; b = (int16_t)y;
    return true;
#elif defined(WS_S3_AMOLED175)
    uint16_t x, y;
    if (!Cst9217::read(x, y)) return false;
    a = (int16_t)x; b = (int16_t)y;
    return true;
#elif defined(TAB5)
    int16_t x, y;
    if (!Tab5Touch::read(x, y)) return false;
    a = x; b = y;
    return true;
#elif defined(WAVESHARE_C5)
    uint16_t x, y;
    if (!Cst3530::read(x, y)) return false;
    a = (int16_t)x; b = (int16_t)y;
    return true;
#else
    if (usingCapTouch) return rawReadCap(a, b);
#if defined(FREENOVE_S3)
    // The Freenove 2.8" (and the LCDwiki ES3x28P) has only the FT6336: with it
    // silent (FNK0104A, ES3N28P) there is no resistive XPT2046 to fall back on,
    // and its SPI was never started. Nothing touched.
    return false;
#elif defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
    return rawReadFiltered(a, b);
#else
    return rawReadResistive(a, b);
#endif
#endif
}

#if defined(SENSE_CYD_APP)
// HUMAN SENSING's SLEEP: the backlight off while sensing runs on (VITALS by
// the bed all night); the next tap or key only wakes it.
static bool s_senseDark = false;
static void applyBrightness();
static void senseWake()  { if (!s_senseDark) return; s_senseDark = false; applyBrightness(); Serial.println("[sense] screen on"); }
static void senseSleep() { if (s_senseDark) return; s_senseDark = true; applyBrightness(); Serial.println("[sense] SLEEP: screen off, sensing runs on"); }
#endif

#if defined(NMTECH28)
// ---- NMTech 2.8: the expander, the panel's reset and tuning, the battery --
// The ST7789's chip select is tied low, so the panel cannot resynchronise on
// CS: a single stray clock edge (an ESP reset mid-byte, the SPI pins coming
// up, the clock's idle level changing to mode 3's, the DMA engine and the
// library trading the bus) shifts every bit after it for good, and the screen
// stays black whatever is sent. Found on the bench 2026-10-20: every init
// without a hardware reset first did nothing at all. The reset line is P1 of the TCA9554 at 0x20; P7 of
// the same expander is the speaker amplifier's enable (the stock firmware's
// "PA_CTRL (TCA9554 IO7)"). Those two are its only outputs.
static const int NMTECH_I2C_SDA = 8, NMTECH_I2C_SCL = 7;
static const uint8_t NMTECH_EXPANDER = 0x20;
static const uint8_t NMTECH_EXP_LCD_RST = 0x02, NMTECH_EXP_AMP = 0x80;
static uint8_t s_nmtechExpOut = NMTECH_EXP_LCD_RST;
static void nmtechExpanderWrite(uint8_t reg, uint8_t v) {
    Wire.beginTransmission(NMTECH_EXPANDER);
    Wire.write(reg);
    Wire.write(v);
    Wire.endTransmission();
}
// One output bit of the expander, the others left as they are. sound.cpp's
// amplifier enable comes through here, so the panel's reset is never touched
// by it.
void nmtechExpanderSet(uint8_t mask, bool high) {
    s_nmtechExpOut = high ? (s_nmtechExpOut | mask) : (s_nmtechExpOut & ~mask);
    nmtechExpanderWrite(1, s_nmtechExpOut);
}
static void nmtechPanelReset() {
    Wire.begin(NMTECH_I2C_SDA, NMTECH_I2C_SCL, 400000);
    nmtechExpanderWrite(3, (uint8_t)~(NMTECH_EXP_LCD_RST | NMTECH_EXP_AMP));   // those two outputs, the rest inputs
    nmtechExpanderSet(NMTECH_EXP_LCD_RST, false);   // reset held
    delay(100);
    nmtechExpanderSet(NMTECH_EXP_LCD_RST, true);    // released
    delay(100);
}
// The stock firmware's porch, gate, VCOM, power and gamma settings (its init
// table, read out of the flash). TFT_eSPI's own ST7789 init gets a picture;
// these are what this panel was tuned with.
static void nmtechPanelTune() {
    struct Reg { uint8_t cmd; uint8_t n; uint8_t d[14]; };
    static const Reg regs[] = {
        {0xB2, 5,  {0x0C, 0x0C, 0x00, 0x33, 0x33}},
        {0xB7, 1,  {0x35}},
        {0xBB, 1,  {0x28}},
        {0xC0, 1,  {0x0C}},
        {0xC2, 2,  {0x01, 0xFF}},
        {0xC3, 1,  {0x10}},
        {0xC4, 1,  {0x20}},
        {0xC6, 1,  {0x0F}},
        {0xD0, 2,  {0xA4, 0xA1}},
        {0xE0, 14, {0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x32, 0x44, 0x42, 0x06, 0x0E, 0x12, 0x14, 0x17}},
        {0xE1, 14, {0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x31, 0x54, 0x47, 0x0E, 0x1C, 0x17, 0x1B, 0x1E}},
    };
    for (const Reg& r : regs) {
        tft.writecommand(r.cmd);
        for (uint8_t i = 0; i < r.n; i++) tft.writedata(r.d[i]);
    }
}
// The first init parks the clock at mode 3's idle level, the reset clears
// whatever bit offset the panel was left at, and the second init is the one
// it actually hears. DMA is set up between the two, before the reset, so a
// stray edge it causes is wiped by it (frame_push.cpp's own initDMA() then
// finds it done). It works on SPI3 only: see nmtech28_user_setup.h.
static void axpBegin();
static void nmtechPanelBegin() {
    // The PMU first: its setup moves rail voltages, and a step on a rail is
    // as good as a stray clock edge to this panel -- run after the panel was
    // up, the screen went black (2026-10-21). Before the reset, it cannot.
    Wire.begin(NMTECH_I2C_SDA, NMTECH_I2C_SCL, 400000);
    axpBegin();
    delay(50);
    tft.init();          // the bus, once: later init() calls only resend the panel's commands
    tft.initDMA(false);  // DMA now, before the reset: setting it up can cost the panel a bit
    nmtechPanelReset();
    tft.init();
    nmtechPanelTune();
}

// The battery, through the AXP2101 at 0x34 on the same bus (the stock
// firmware's PMU page reads these registers): 0x00 bit 5 USB power present,
// bit 3 a cell on the connector; 0x01 bits 6:5 the current's direction, 01
// charging; 0x34/0x35 the cell in mV (14 bits); 0xA4 the chip's own fuel
// gauge percent. The ADC's battery channel and the gauge are switched on in
// axpBegin(), as the stock firmware does.
static const uint8_t AXP_ADDR = 0x34;
static bool s_axpOk = false;
static bool axpRead(uint8_t reg, uint8_t& v) {
    Wire.beginTransmission(AXP_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(AXP_ADDR, (uint8_t)1) != 1) return false;
    v = (uint8_t)Wire.read();
    return true;
}
static void axpWrite(uint8_t reg, uint8_t v) {
    Wire.beginTransmission(AXP_ADDR);
    Wire.write(reg);
    Wire.write(v);
    Wire.endTransmission();
}
static void axpBegin() {
    uint8_t id = 0, v = 0;
    s_axpOk = axpRead(0x03, id) && (id == 0x4A || id == 0x47);
    if (s_axpOk) {
        if (axpRead(0x30, v)) axpWrite(0x30, v | 0x01);   // ADC: battery voltage
        if (axpRead(0x18, v)) axpWrite(0x18, v | 0x08);   // the fuel gauge
        // The stock factory test's PMU setup, register for register (each a
        // read-modify-write of the masked bits): the charger and input
        // limits, every DC-DC and LDO voltage, and every rail on -- DCDC2-5
        // and DLDO2 included, which the board comes up without. Its speaker
        // test runs after this one, and the speaker is silent without it
        // (2026-10-20: the codec, I2S and amplifier enable all matched the
        // stock firmware's, and nothing played until these were in).
        static const uint8_t seq[][3] = {
            {0x16, 0x07, 0x04}, {0x14, 0x70, 0x00}, {0x28, 0xFF, 0xFF}, {0x29, 0xFF, 0xFF},
            {0x63, 0x0F, 0x08}, {0x23, 0xFF, 0x00}, {0x15, 0x0F, 0x00}, {0x96, 0x1F, 0x0A},
            {0x83, 0x7F, 0x32}, {0x84, 0x7F, 0x69}, {0x85, 0x7F, 0x32}, {0x86, 0x1F, 0x13},
            {0x92, 0x1F, 0x1C}, {0x93, 0x1F, 0x1C}, {0x94, 0x1F, 0x1C}, {0x95, 0x1F, 0x1C},
            {0x97, 0x1F, 0x17}, {0x98, 0x1F, 0x0A}, {0x99, 0x1F, 0x1C}, {0x9A, 0x1F, 0x1C},
            {0x80, 0x1E, 0x1E}, {0x90, 0xFF, 0xFF}, {0x91, 0x01, 0x01},
        };
        for (const auto& r : seq)
            if (axpRead(r[0], v)) axpWrite(r[0], (uint8_t)((v & ~r[1]) | (r[1] & r[2])));
    }
    Serial.printf("[batt] AXP2101 %s (chip id 0x%02X)\n", s_axpOk ? "answered" : "DID NOT ANSWER", (unsigned)id);
}
// One reading every two seconds, shared by the lamp and the SYSTEM row.
struct AxpReading { bool ok; bool cell; uint16_t mv; uint8_t pct; bool charging; bool usb; };
static AxpReading axpNow() {
    static uint32_t at = 0;
    static AxpReading r = { false, false, 0, 0, false, false };
    const uint32_t now = millis();
    if (s_axpOk && (!at || now - at >= 2000)) {
        at = now ? now : 1;
        uint8_t st1 = 0, st2 = 0, vh = 0, vl = 0, pct = 0;
        r.ok = axpRead(0x00, st1) && axpRead(0x01, st2) && axpRead(0x34, vh) && axpRead(0x35, vl) && axpRead(0xA4, pct);
        if (r.ok) {
            r.usb      = (st1 & 0x20) != 0;
            r.cell     = (st1 & 0x08) != 0;
            r.mv       = (uint16_t)(((vh & 0x3F) << 8) | vl);
            r.pct      = pct > 100 ? 100 : pct;
            r.charging = ((st2 >> 5) & 0x03) == 0x01;
        }
    }
    return r;
}
// The SYSTEM page's BATTERY row: "81% 4.12V", with "+" while it charges.
void boardBatteryLine(char* out, size_t n) {
    const AxpReading a = axpNow();
    if (!s_axpOk || !a.ok) { snprintf(out, n, "NO PMU"); return; }
    if (!a.cell)           { snprintf(out, n, "NONE"); return; }
    snprintf(out, n, "%u%% %u.%02uV%s", (unsigned)a.pct, (unsigned)(a.mv / 1000), (unsigned)(a.mv % 1000 / 10),
             a.charging ? "+" : "");
}
// The home screen's lava lamp (uiClearSetBatterySource), and the speaker's
// cable sounds and low-battery sigh, as on the Freenove (not in the first
// minute, once per dip under 10%).
static bool boardBatteryState(uint8_t& pct, bool& charging) {
    const AxpReading a = axpNow();
    if (!s_axpOk || !a.ok || !a.cell) return false;
    static bool seen = false, wasUsb = false, lowSaid = false;
    const uint32_t now = millis();
    if (seen && now > 60000 && a.usb != wasUsb) Sound::play(a.usb ? Sound::Id::PLUG_IN : Sound::Id::UNPLUG);
    if (!a.usb && a.pct < 10 && !lowSaid && now > 60000) { lowSaid = true; Sound::play(Sound::Id::LOW_BATTERY); }
    else if (a.pct >= 15 || a.usb) lowSaid = false;
    seen = true; wasUsb = a.usb;
    pct = a.pct; charging = a.charging || a.usb;
    return true;
}
// BATT on the console: what the PMU says right now.
static void boardBatteryPrintLog() {
    const AxpReading a = axpNow();
    Serial.printf("[batt] AXP2101 %s: cell %s, %u mV, %u%%, %s, USB %s\n", s_axpOk && a.ok ? "ok" : "unreadable",
                  a.cell ? "present" : "absent", (unsigned)a.mv, (unsigned)a.pct,
                  a.charging ? "charging" : "not charging", a.usb ? "in" : "out");
}
#endif

#if defined(TDECK_PLUS)
// ---- T-Deck Plus: power rail, bus tidying, and the stepped backlight ------
// GPIO10 is the board's power enable: on battery nothing past the S3 has
// power until it is HIGH (on USB it happens to be fed anyway). The SD slot
// and the SX1262 share the display's SPI bus, so their chip selects are
// parked HIGH before TFT_eSPI's first byte, and MISO gets a pull-up so an
// idle bus reads quiet. From LilyGo's UnitTest sketch.
static const int TDECK_POWERON = 10, TDECK_SD_CS = 39, TDECK_LORA_CS = 9, TDECK_MISO = 38;
static void tdeckPowerUp() {
    pinMode(TDECK_POWERON, OUTPUT); digitalWrite(TDECK_POWERON, HIGH);
    pinMode(TDECK_SD_CS, OUTPUT);   digitalWrite(TDECK_SD_CS, HIGH);
    pinMode(TDECK_LORA_CS, OUTPUT); digitalWrite(TDECK_LORA_CS, HIGH);
    pinMode(TFT_CS, OUTPUT);        digitalWrite(TFT_CS, HIGH);
    pinMode(TDECK_MISO, INPUT_PULLUP);
    delay(50);   // the rail, the panel and the touch chip come up
}
// The backlight is not a PWM pin. GPIO42 drives a 16-step LED driver that
// counts pulses: a rising edge from off is full brightness, each short
// low-high pulse after that steps it down one level, and holding it low
// turns it off. A 5 kHz PWM on it would step through all sixteen levels three
// hundred times a second. So the firmware's 0..255 duty becomes 0..16 steps,
// sent the way LilyGo's setBrightness() sends them.
//
// Every change starts from OFF: the pin held low for 3 ms, then the rising
// edge that means full, then 16 - want short pulses down. Absolute, not
// relative, so the chip's real state never drifts from the firmware's idea
// of it. And the pulses sit inside a critical section: a pulse is a low of
// well under a microsecond, and a task switch between the LOW and the HIGH
// (the frame push, the LoRa task) held the pin low for milliseconds, which
// the chip reads as OFF -- the T-Deck went black with the firmware running
// (2026-10-12). The flash of full brightness before the steps is too short
// to see.
static void tdeckBacklight(uint8_t duty) {
#if defined(SQUACHSIM)
    ledcWrite(0, duty);   // the emulator's backlight readout (sw_backlight)
#endif
    static int level = -1;               // what was last asked for; -1 = never
    const int want = duty == 0 ? 0 : 1 + (int)(((uint32_t)duty * 15 + 127) / 255);
    if (want == level) return;
    level = want;
    digitalWrite(BL_PIN_S3, LOW);
    delay(3);                             // long enough low: off, whatever it was doing
    if (want == 0) return;
    portDISABLE_INTERRUPTS();
    digitalWrite(BL_PIN_S3, HIGH);        // on, at full
    delayMicroseconds(30);
    for (int i = 0; i < 16 - want; i++) {
        digitalWrite(BL_PIN_S3, LOW);
        delayMicroseconds(1);
        digitalWrite(BL_PIN_S3, HIGH);
        delayMicroseconds(1);
    }
    portENABLE_INTERRUPTS();
}
// The keyboard: LilyGo's helper chip (an ESP32-C3 running their firmware) on
// the touch chip's I2C bus at 0x55. Asked, it answers one byte: the character
// of the key pressed since last time, 0x0D for enter, 0x08 for backspace,
// 0x00 for nothing. Shift and the symbol key are applied inside it, and alt+B
// toggles its own backlight without telling us. Polled every 25 ms: it holds
// one key, and the loop comes round faster than fingers do. The key goes to
// whichever text screen is up; anywhere else it is dropped.
static const uint8_t TDECK_KBD = 0x55;
#if SQUACH_LORA
static void enterLoraChat();
static void enterLoraHome();
#endif
static void enterClear();
static void enterSettings();
static void tdeckKey(char c, uint32_t now);
// KEYBOARD LIGHT: the helper chip takes a brightness (command 0x01, LilyGo's
// Keyboard_T_Deck_Master.ino). Only ever sent on a change, so with the setting
// off nothing is, and ALT+B is the keyboard's own business as before.
static void tdeckKeyLight(bool on) {
    static bool lit = false;
    if (on == lit) return;
    Wire.beginTransmission(TDECK_KBD);
    Wire.write(0x01);
    Wire.write(on ? 127 : 0);                    // 127 is what ALT+B gives
    if (Wire.endTransmission() == 0) lit = on;
}
static void tdeckKeysTick(uint32_t now) {
    static uint32_t at = 0;
    if (now - at < 25) return;
    at = now;
    Wire.beginTransmission(TDECK_KBD);
    if (Wire.endTransmission() != 0) return;
#if defined(SQUACHSIM)
    tdeckKeyLight(Settings::keyLight() && !s_screenDimmed);      // the web version has no CHARGE MODE
#else
    tdeckKeyLight(Settings::keyLight() && !s_screenDimmed && !chargeModeOn());
#endif
    if (Wire.requestFrom((int)TDECK_KBD, 1) != 1) return;
    const uint8_t k = (uint8_t)Wire.read();
    if (k == 0 || k == 0x0C) return;             // nothing, or alt+C (its own)
    // SHIFT+$ comes back from the helper chip as 0x04, which no screen has any
    // use for: it types the "=" the LoRa channel keys end in. (SYM+$ cannot be
    // used: the chip answers 0x00 for it, the same byte as "no key".) Any other
    // byte no screen can use is logged, so a dead key can be looked up.
    // From PR #103 by shadowlab.
    char c = k == 0x0D ? '\n' : k == 0x08 ? '\b' : (char)k;
    if (k == 0x04) c = '=';
    else if (k >= 0x7F || (k < 0x20 && k != 0x0D && k != 0x08)) Serial.printf("[kbd] key 0x%02X has no mapping\n", (unsigned)k);
    tdeckKey(c, now);
}
#if defined(SQUACHSIM)
// The browser emulator's keyboard (sw_key in sim/main_wasm.cpp): the byte the
// helper chip would have answered, already turned into a character.
void simKeyPress(char c) { tdeckKey(c, millis()); }
#endif
// One key from the keyboard, to whichever text screen is up.
static void tdeckKey(char c, uint32_t now) {
    if (state == AppState::WIFI_PASS) uiWifiPassKey(c, now);
#if SQUACH_MESH
    else if (state == AppState::PHONE) uiPhoneKey(c);
#endif
#if SQUACH_LORA
    else if (state == AppState::LORA_CHAT) uiLoraChatKey(c, now);
    else if (state == AppState::LORA_HOME) uiLoraChatKey(c, now);   // the same typing as in the chats
    else if (state == AppState::LORA_SETTINGS) uiLoraSettingsKey(c, now);
    // Enter on the home screen opens the LORA page, when the radio is on: the
    // keyboard is the reason to own a T-Deck (asked for 2026-10-15).
    else if (state == AppState::CLEAR && c == '\n' && Settings::loraListen() != 0) enterLoraHome();
#endif
#if SQUACH_MESH
    // P on the main screen, once the unlock-everything hold has been done.
    else if (state == AppState::CLEAR && (c == 'p' || c == 'P')) diceSceneKey();
#endif
#if defined(SENSE_CYD_APP)
    // HUMAN SENSING's three buttons from the keyboard: Backspace is BACK, R
    // re-calibrates, S is SLEEP (any key wakes). O still goes straight back
    // to the detector. The screen's own buttons still work by touch.
    else if (state == AppState::SENSING && s_senseDark) senseWake();
    else if (state == AppState::SENSING) {
#if SENSE_RICH
        if (uiSensingKey(c, now)) {}   // , . pages; ENTER/L on SNEAK; N on VITALS
        else
#endif
        if (c == '\b') enterSettings();
        else if (c == 'r' || c == 'R') {
            senseCydCommand("cal");
            Theme::showToast("RECALIBRATING", "Keep the room still for 15 s", Theme::AMBER);
        } else if (c == 's' || c == 'S') {
            senseSleep();
        } else if (c == 'o' || c == 'O') {
            Theme::showToast("SENSING OFF", "Detector back on", Theme::CYAN);
            enterClear();
        }
    }
#endif
#if SQW_TRACKBALL
    // Anywhere else Backspace is BACK, as the trackball's cursor would press it.
    else if (c == '\b') s_tdeckBackKey = true;
#endif
}
#endif

static bool screenDark();   // nothing to see at all; see restWait()
static bool screenIsDimmed() { return s_screenDimmed; }
// The BOOT button (GPIO0) on the plain-ESP32 CYDs: a short press turns the
// screen off or on, a long one starts CHARGE MODE. The S3 boards and the
// CrowPanel are left out until somebody has pressed theirs -- except the two
// Freenoves, whose one button is GPIO0 like a CYD's (held, it is POWER OFF:
// SQW_BOOT_POWEROFF). The 3.5" is FREENOVE_S3_35 and NOT also FREENOVE_S3:
// both are named here, and for a week of December 2026 they were not. Not the
// ES3N28P, which steers its cursor with it.
// Not the Waveshare C5: its BOOT is GPIO28, and GPIO0 is the I2C bus's SDA --
// every byte of touch traffic would read as a press.
// SQUACHSIM_BOOT is the browser emulator's drawn BOOT button (simBootPress
// below); no board defines it.
#if (defined(ESP32) && (!defined(SQW_S3) || (defined(FREENOVE_S3) && !defined(ES3N28P)) || defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO)) && !defined(CROWPANEL7) && !defined(TAB5) && !defined(WAVESHARE_C5) && !defined(ZLX_ESP32_2)) || defined(SQUACHSIM_BOOT) || defined(WS_S3_AMOLED175) || defined(M5TOUGH)
#define SQW_BOOT_BTN 1
#else
#define SQW_BOOT_BTN 0
#endif
// A board that powers off by holding BOOT has to be looking at BOOT.
#if SQW_BOOT_POWEROFF && !SQW_BOOT_BTN && !defined(TDECK_PLUS)
#error "this board can power off with BOOT, but SQW_BOOT_BTN leaves it out"
#endif
#if SQW_BOOT_BTN
#if defined(WS_C5_35)
static constexpr uint8_t BOOT_BUTTON_PIN = 28;
#else
static constexpr uint8_t BOOT_BUTTON_PIN = 0;
#endif
#endif
// POCKET MODE: the boards with a button for it. The T-Deck uses its
// trackball, held 2 s (tdeckPocketBall).
#if defined(TWATCH_S3) || SQW_BOOT_BTN || defined(TDECK_PLUS) || defined(MEOWKIT)   // the MeowKit: its power button's short press
#define SQW_POCKET 1
#else
#define SQW_POCKET 0
#endif
#if defined(TWATCH_S3)
// A watch goes dark, not dim. When the screen timeout lands, the backlight
// goes off and the ST7789 is put to sleep (DISPOFF, SLPIN: about a milliamp
// instead of tens), and pushFrame() stops sending frames it would not show.
// A tap or the crown wakes it: SLPOUT needs 120 ms before DISPON, which is
// the one delay a person can feel here, and it is once per wake.
static bool s_panelAsleep = false;
// On the cable, read every two seconds in twatchRadioTick(). The screen
// stays lit while it is true: a watch on its charger is a desk clock.
static bool     s_onUsb = true;
static bool s_radiosResting = false;   // the duty cycle's state; see twatchRadioTick()
#endif
#if SQW_POCKET
// POCKET MODE. A crown press (or the CYDs' BOOT button) with the screen on
// turns it off at once, cable or not, and only another press turns it back
// on: a touch does not, so a board in a pocket or a bag cannot be woken by
// whatever it is rubbing against. Alerts still borrow the screen while they
// are up (see the power saver in loop()), then it goes dark again.
static bool     s_crownDark   = false;
// When the button was pressed: an alert already on screen then is one the
// press was meant to put out, so only alerts after it light the screen.
static uint32_t s_crownPressAt = 0;
// The first time ever, the screen stays on a moment to say how to get out.
static uint32_t s_pocketNoteUntil = 0;
static const uint32_t POCKET_NOTE_MS = 4000;
#if defined(TWATCH_S3)
static const char* const POCKET_HOW = "Press the crown to wake";
#elif defined(WIO_TRACKER_L2_PRO)
static const char* const POCKET_HOW = "Press WAKE or BOOT to wake";
#elif defined(TDECK_PLUS)
static const char* const POCKET_HOW = "Press the trackball to wake";
#elif defined(MEOWKIT)
static const char* const POCKET_HOW = "Press the power button to wake";
#else
static const char* const POCKET_HOW = "Press BOOT again to wake";
#endif

// Every short press of the button: in or out of pocket mode, or just a wake
// when it was the screen timeout that dimmed the screen.
static void pocketPress(uint32_t now) {
    if (s_crownDark) {
        s_crownDark = false;
        s_pocketNoteUntil = 0;
        lastTouch = now;
        Serial.println("[pocket] off");
    } else if (s_screenDimmed) {
        lastTouch = now;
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
#if defined(TDECK_PLUS)
// The T-Deck has no free button (its BOOT is the trackball's press), so the
// ball held 2 s is the press that turns the screen off, and while it is off
// any press of the ball turns it back on. A press that did either is spent:
// the UI never sees it, nor anything until the ball comes back up. The press
// that starts a hold is still a normal press at first -- on the main screen,
// where the cursor is usually hidden, that only shows the cursor.
static const uint32_t TB_POCKET_HOLD_MS = 2000;
static bool s_tbPocketSpent = false;
static bool tdeckPocketBall(bool pressed, uint32_t pressAt, uint32_t now) {
    if (!pressed) {
        const bool spent = s_tbPocketSpent;
        s_tbPocketSpent = false;
        return spent || s_crownDark;
    }
    if (s_tbPocketSpent) return true;
    if (s_crownDark || now - pressAt >= TB_POCKET_HOLD_MS) {
        s_tbPocketSpent = true;
        pocketPress(now);
        return true;
    }
    return false;
}
#endif
#if defined(SQUACHSIM_BOOT)
// The browser emulator's BOOT button (sw_boot in sim/main_wasm.cpp): the
// short press bootButtonTick() hands over on a board. That code reads GPIO0,
// which the emulator has not got.
void simBootPress() { pocketPress(millis()); }
#endif
#endif

static void applyCpuClock();
static bool s_policeLit = false;   // a police card is up, by day: full brightness
#if defined(WS_S3_AMOLED175)
// No backlight pin: an AMOLED dims by emitting less, and the panel takes the
// level as a command (0x51), so it goes through the bus like a frame does.
static void amoledBacklight(uint8_t duty) {
    FramePush::busLock();
    Co5300::brightness(duty);
    FramePush::busUnlock();
}
#endif
static void applyBrightness() {
    uint8_t duty = s_screenDimmed ? Settings::dimLevel() : s_policeLit ? 255 : Settings::brightness();
#if defined(SENSE_CYD_APP)
    if (s_senseDark) duty = 0;
#endif
#if defined(TWATCH_S3)
    if (s_screenDimmed) {
        if (!s_panelAsleep) {
            ledcWrite(BL_CH_ORIG, 0);
            tft.writecommand(0x28);   // DISPOFF
            tft.writecommand(0x10);   // SLPIN
            s_panelAsleep = true;
            Serial.println("[panel] asleep");
            applyCpuClock();   // SLEEP CPU
        }
        return;
    }
    if (s_panelAsleep) {
        tft.writecommand(0x11);   // SLPOUT
        delay(120);
        tft.writecommand(0x29);   // DISPON
        s_panelAsleep = false;
        FramePush::invalidate();
        Serial.println("[panel] awake");
        applyCpuClock();   // back to CPU CLOCK
    }
#endif
#if defined(CROWPANEL7)
    // No backlight GPIO on this board: an STC8H1K28 helper MCU owns it and
    // takes a bare I2C command byte on an inverted scale. CrowBL::set()
    // keeps the firmware's own 0..255-with-255-brightest convention.
    CrowBL::set(duty);
#elif defined(CORES3)
    tft.brightness(duty);
#elif defined(WS_S3_AMOLED175)
    if (s_crownDark && s_screenDimmed) duty = 0;   // POCKET MODE: the button turns it OFF, whatever DIM LEVEL says
    amoledBacklight(duty);
#elif defined(TAB5)
    // M5GFX's brightness: the backlight is a PWM pin it owns.
    Tab5Panel::backlight(duty);
#elif defined(WAVESHARE_C5)
    // No backlight GPIO: the CH32 helper's PWM, over I2C.
    WsC5::setBacklight(duty);
#elif defined(WS_C5_35)
    // The backlight is the 0x24 I/O expander's PWM register (EXIO5, reg 0x05),
    // 0..255 with 255 brightest -- same convention as the slider. No GPIO LEDC.
    if (s_crownDark && s_screenDimmed) duty = 0;
    WsExio::backlight(duty);
#elif defined(NM_CYD_C5) || defined(ZLX_ESP32_2)
    // One backlight, and a pin-based call. Arduino core 3 dropped the LEDC
    // channel API entirely: ledcWrite takes the PIN now, and the channel is
    // allocated inside ledcAttach. Writing BL_CH_ORIG/CAP/AWOK here would be
    // writing to GPIO 0, 1 and 2 -- and on this board GPIO1 is the touch chip
    // select. Three shots in the foot from what looks like dead code.
    ledcWrite(TFT_BL, duty);
#elif defined(WIO_TRACKER_L2_PRO)
    WioL2::backlight(s_crownDark && s_screenDimmed ? 0 : duty);
#elif defined(TDECK_PLUS)
    if (s_crownDark && s_screenDimmed) duty = 0;   // POCKET MODE is OFF, whatever DIM LEVEL says
    tdeckBacklight(duty);   // a stepped driver chip, not a PWM pin
#elif defined(M5TOUGH)
    M5Tough::backlight(duty);   // a voltage on the power chip, not a PWM pin
#else
#if SQW_BOOT_BTN || defined(MEOWKIT)
    if (s_crownDark && s_screenDimmed) duty = 0;   // the button turns it OFF, whatever DIM LEVEL says
#endif
    ledcWrite(BL_CH_ORIG, duty);
    ledcWrite(BL_CH_CAP,  duty);
    ledcWrite(BL_CH_AWOK, duty);
#endif
}

// 240, 160 or 80 MHz. Never lower: the radio needs an 80 MHz APB clock, and
// the display's SPI divisor and the console's baud divisor are both derived
// from it, so going under would take out scanning, the panel and the serial
// console in one move. Only called when the value actually changes --
// setCpuFrequencyMhz() reconfigures peripherals, so calling it every frame
// would be both wasteful and a good way to find a driver's re-entrancy bug.
static uint16_t s_cpuMhzApplied = 240;
// TERMINAL MODE at rest (see terminalRestBudgetUs): 80 MHz. Not on the Tab5
// (a P4: other clocks) or the CrowPanel 7 (its RGB panel is fed by the CPU).
static bool s_termRest = false;
static void applyCpuClock() {
    uint16_t want = Settings::cpuMhz();
#if !defined(TAB5) && !defined(CROWPANEL7)
    if (s_termRest && want > 80) want = 80;
#endif
#if defined(TWATCH_S3)
    // Asleep, the watch only listens and waits for a tap: SLEEP CPU, which
    // never goes above the screen-on clock. About 25 mA at 80 instead of 240.
    if (s_panelAsleep) { const uint16_t idle = Settings::idleCpuMhz(); if (idle < want) want = idle; }
#endif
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
//   - 2.8" boards and the Phantom: their old min/max calibration if one is
//     saved, else the compiled-in ranges. The old pollTouch() maths was
//     exactly fromRanges() plus rotation; test/touchfit_test.cpp checks it.
//   - AWOK and 3.5": their old TFT_eSPI blob, converted.
static void initTouchFit() {
    const bool portrait = (screenRotation & 1) == 0;
    const int w0 = portrait ? tft.width() : tft.height();
    const int h0 = portrait ? tft.height() : tft.width();

    TouchFit::Fit saved;
    if (TouchCal::loadFit(saved) && saved.w0 == w0 && saved.h0 == h0) {
        s_touchFit = saved;
        s_calSource = CalSource::SAVED;
        Serial.println("Loaded saved touch calibration.");
        return;
    }

    s_calSource = CalSource::BUILT_IN;
#if defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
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
// PRIVACY MODE's view of a name. The real one stays in s_confirmName.
static const char* privName(const char* in)  { static char b[40]; return Privacy::name(in, b, sizeof b); }
static bool s_alertLastFree = false;
static bool s_alertSpam     = false;   // this alert is a spam flood's one announcement
#if defined(CROWPANEL7)
// The chirp's length. A pass on this board is 34-59 ms and the OFF goes out
// on the first pass at or after this, so the real sound runs 80-140 ms:
// a chirp, not an alarm. The probe's bench chirp is 120.
static const uint16_t BUZZ_CHIRP_MS = 80;
#endif

// The sighting a screen should announce now, or null: one the engine has
// pointed latest() at since a screen last asked (latestSeq() moved), and only
// while it is fresh. Asking consumes it, so each catch is announced once.
//
// This replaced "firstSeen within 200 ms of this pass", which dropped any
// catch the loop did not look at quickly enough: at 5 fps (POWER SAVER) a pass
// is 200 ms, and one slow pass (an SD append, a flash erase) was enough. The
// catch stayed in the LOG and the counters, with no card, no sound and no
// heads-up. A catch made while a screen that does not announce was up
// (SETTINGS, LOG) is still let go: by the time the main screen is back it is
// older than ALERT_FRESH_MS, as it was before.
static const uint32_t ALERT_FRESH_MS = 2000;
static uint32_t s_alertSeqSeen = 0;
// The serious ones (must_hear.h) are not on that clock: police gear, the
// owner's own patterns. They are owed a card from the moment they are heard,
// through boot, menus, the walkthrough and the crowd rules, and come out of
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
#if defined(TWATCH_S3)
static bool twatchStill();
#endif
// BUSY HERE: after a run of cards in a crowded place, the home screen gets a
// breather before the next automatic card. A new device every six seconds
// used to keep the card up for good: each catch joined the line behind the
// card on screen, so the line never emptied. Catches in the breather (and
// any the line had no room for) are in the LOG; a toast counts them when it
// ends. Set by leaveAlert() only when the run that ended was busy, so a
// quiet street never sees it.
static const uint32_t ALERT_BREATHER_MS = 15000;
static uint32_t s_breatherUntil = 0;   // 0 = none
static uint32_t s_signalLightUntil = 0;   // NEWSROOM: the status light's flash for a serious catch
static uint16_t s_alertHeld     = 0;   // caught, gated in, never shown as a card
static bool alertBreathing(uint32_t now) {
    return s_breatherUntil && (int32_t)(s_breatherUntil - now) > 0;
}
// A catch that passed every gate but gets no card of its own: counted for the
// toast, and the squad still hears about the serious ones -- held is not the
// same as not worth saying.
static void holdCatch(const Detection& d) {
    s_alertHeld++;
#if SQUACH_MESH
    if (&d == engine.latest() && engine.latestIsNew())
        MeshTalk::noteCatch((uint8_t)d.type, d.rssi, d.mac, millis());
#else
    (void)d;
#endif
}
static bool alertMayInterrupt(const Detection& d) {
#if SQW_DEVTOOLS
    if (g_devQuiet) return false;   // QUIET on the console: no alert takes the screen
#endif
    const bool exempt = engine.isWatched(d.mac, true) || engine.isWatched(d.mac, false);
    // A serious catch skips the breather, and the most serious the flood rule;
    // not AUTO SNOOZE:
    // that one is the owner's. This is its card, so the debt is paid here.
    const bool must  = MustHear::is(d);
    const bool isNew = d.owed == MustHear::FRESH || (&d == engine.latest() && engine.latestIsNew());
    if (d.owed) engine.owedSet(d.mac, d.type, MustHear::PAID);
    (void)isNew;
#if defined(TWATCH_S3)
    // TAGS + RINGS: logged, never announced. A day's wear was 50 screen
    // wakes an hour on the drive home, 52 of 83 sightings AirTags from 42
    // different passing cars, and 126 of 256 at work from twelve Rings.
    if (!exempt && Settings::quietTrackers()) {
        switch (d.type) {
            case DetectionType::AIRTAG: case DetectionType::TILE: case DetectionType::SAMSUNG_TAG:
            case DetectionType::GOOGLE_TAG: case DetectionType::RING:
                return false;
            default: break;
        }
    }
#endif
    // The breather: held before AUTO SNOOZE counts it, so a device that was
    // never shown does not spend one of its cards -- and before a flood's one
    // announcement, which is then still there to be made when it ends.
    if (!exempt && !must && alertBreathing(millis())) { holdCatch(d); return false; }
    // A flood of fake tags of this type: one alert says so, and the rest are
    // logged without interrupting until it has been quiet five minutes. See
    // spam_watch.h. A device you asked to WATCH still always gets through.
    s_alertSpam = false;
    if (!exempt && !MustHear::skipsFlood(d) && d.channel == 0 && engine.spam().active((uint8_t)d.type, millis())) {
        if (!engine.spam().takeAnnounce((uint8_t)d.type)) return false;
        s_alertSpam     = true;
        s_alertLastFree = false;
        Serial.printf("[spam] %s flood announced: %u fakes so far\n", detectionTypeName(d.type),
                      (unsigned)engine.spam().fakes((uint8_t)d.type));
        return true;
    }
#if defined(TWATCH_S3)
    const bool still = twatchStill();
#else
    const bool still = false;
#endif
    const DetectionEngine::AlertGate g = engine.alertGate(d.mac, Settings::autoQuietAfter(), exempt, still);
#if defined(TWATCH_S3)
    if (g == DetectionEngine::AlertGate::HOLD)
        Serial.printf("[snooze] %02x:%02x held, watch %s\n", d.mac[4], d.mac[5], still ? "still" : "moving");
#endif
    switch (g) {
        case DetectionEngine::AlertGate::HOLD:       return false;
        case DetectionEngine::AlertGate::ALLOW_LAST: s_alertLastFree = true;  break;
        default:                                     s_alertLastFree = false; break;
    }
#if defined(CROWPANEL7)
    // The chirp, on the board that has something to chirp with. HERE and not
    // in enterAlert(): this is the one gate every AUTOMATIC announcement
    // passes -- the main screen, the desk's small card, the lock screen, the
    // update window -- and none of the manual ones (NEARBY's hold, a tap on
    // the desk card), which open a card for something already on the glass.
    // Everything upstream of this line is the board's own idea of
    // alert-worthy: fresh (freshCatch()), past ALERT FILTER,
    // not ignored or snoozed, and now past AUTO SNOOZE. The buzzer adds four
    // of its own: it is switched on; the row is one the log never held (a
    // device coming back is news to the screen, not to the room); the saver
    // has not dimmed the screen -- read now, because the alert un-dims it
    // later in this same pass; and it is not the hour the card calls AT
    // NIGHT. Never at boot (no automatic alert runs before loop()) and never
    // through a wipe (performWipe() silences it first).
    if (Settings::buzzerOn() && (isNew || PoliceCard::is(d)) &&
        !s_screenDimmed && !Clock::night())
        CrowBuzzer::chirp(BUZZ_CHIRP_MS);
#endif
#if SQW_SPEAKER
    // The speaker's version of the same chirp, under the same four rules, and
    // HOW OFTEN's: a drive past a hundred trackers is not a hundred sounds.
    if (isNew || PoliceCard::is(d))
        Sound::newDevice((uint8_t)d.type, MustHear::is(d));
#endif
#if SQUACH_MESH
    // And the squad, for the serious kinds: the same gate, so what this board
    // would not announce to its own owner it does not announce to theirs.
    if (isNew)
        MeshTalk::noteCatch((uint8_t)d.type, d.rssi, d.mac, millis());
#endif
    return true;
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
// The compiled-in ranges are a 2.8" board's. Anywhere else -- the digitisers
// on the display's own bus -- they put taps nowhere near the finger, so a
// board with nothing better has no SKIP to offer.
#if defined(WS_S3_35)
static const bool DEFAULT_TOUCH_USABLE = true;   // the identity map is the panel's own pixels
#elif (defined(TOUCH_SHARES_DISPLAY_BUS) || defined(CYD35R) || defined(SQW_S3)) && !defined(MEOWKIT) && !defined(WS_S3_AMOLED175)   // the MeowKit's touch is the panel's pixels, the 1.75C's the canvas's
static const bool DEFAULT_TOUCH_USABLE = false;
#else
static const bool DEFAULT_TOUCH_USABLE = true;
#endif

static bool s_calRanThisBoot = false;   // for the RADIO report on the watch
static void runTouchCalibration() {
    // The calibration draws straight at the panel. On the boards whose frames
    // go out from a task of their own, the last one may still be on the wire:
    // drawing over it scrambled the panel's commands and left it white (the
    // Marauder V8, from Settings, 2026-10-12). First boot never saw it -- the
    // task does not exist yet. A no-op everywhere else.
    FramePush::asyncWait();
    s_calRanThisBoot = true;
    TouchFit::Fit fit;
#if defined(TWATCH_S3)
    TouchCal::setDensityScale(1.6f);   // 240 px across 27 mm, against the 2.8" board's 5.6 px/mm
#elif defined(WS_S3_AMOLED175)
    TouchCal::setDensityScale(1.9f);   // 240 logical px across the 320 px square, about 30 mm of the 44 mm disc: near the watch's
#endif
    const bool canSkip = s_calSource != CalSource::BUILT_IN || DEFAULT_TOUCH_USABLE;
    const TouchCal::Outcome r =
        TouchCal::runInteractive(tft, readTouchRaw, screenRotation,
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
    // still 0 from boot, so with the power saver on, a calibration longer
    // than the screen timeout came back to a screen already dimmed.
    lastTouch = millis();
}

#if defined(TAB5)
// ---- Tab5 SCREEN CHECK -------------------------------------------------------
// A user's Tab5 (2026-11-28) showed our picture upside down where M5Stack's
// own firmware is upright, and its taps did nothing useful; ours, an ST7123
// unit, is upright and lines up. M5Stack ships three panels and touch chips
// in the Tab5, and we only have the one, so this asks the unit itself:
//   1. TAP THE BOX. A tap inside it means the touch already lines up; one
//      anywhere else runs the five-target touch calibration, which fits any
//      mapping the chip has, swapped or mirrored axes included.
//   2. Is this text the right way up? NO turns the picture and the touch
//      half a turn together (Tab5Panel::setFlip), and asks again.
// Runs once on first boot (Settings::tab5Checked()) and from SETTINGS >
// SCREEN CHECK. The bottom line shows what M5GFX found and, after a tap, the
// reading: one photo of it says which unit this is and what its touch reads.
static void t5Text(const char* s, int y, uint8_t size, uint16_t col) {
    tft.setTextFont(1);
    tft.setTextSize(size);
    // No background colour: TFT_eSPI draws size-1 text with one through its
    // bus macros, which skip Tab5TFT; without one it goes through drawPixel.
    tft.setTextColor(col);
    tft.setCursor((tft.width() - tft.textWidth(s)) / 2, y);
    tft.print(s);
}

static void t5Button(int x, int y, int w, int h, const char* label, uint16_t col) {
    tft.drawRoundRect(x, y, w, h, 10, col);
    tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 9, col);
    tft.drawRoundRect(x + 2, y + 2, w - 4, h - 4, 8, col);
    tft.setTextFont(1);
    tft.setTextSize(3);
    tft.setTextColor(col);
    tft.setCursor(x + (w - tft.textWidth(label)) / 2, y + (h - 24) / 2);
    tft.print(label);
}

static void t5Info(const char* reading) {
    char line[80];
    snprintf(line, sizeof line, "SCREEN %s  TOUCH %s  CHIP %s%s",
             Tab5Panel::panelName(), Tab5Panel::touchName(), Tab5Panel::chipRev(),
             Tab5Panel::flipped() ? "  FLIPPED" : "");
    tft.fillRect(0, tft.height() - 34, tft.width(), 34, Theme::BG);
    t5Text(line, tft.height() - 14, 1, Theme::CYAN);
    if (reading && *reading) t5Text(reading, tft.height() - 30, 1, Theme::WHITE);
}

// Waits for a tap and where it landed on the screen, through the touch
// mapping in use. False after timeoutMs with nothing.
static bool t5WaitTap(uint32_t timeoutMs, float& sx, float& sy, int16_t& ra, int16_t& rb) {
    int16_t a, b;
    uint32_t t0 = millis();
    while (readTouchRaw(a, b) && millis() - t0 < 3000) delay(10);   // the last finger off first
    t0 = millis();
    while (!readTouchRaw(a, b)) {
        if (millis() - t0 > timeoutMs) return false;
        delay(10);
    }
    delay(60);   // a moment in, where a capacitive reading has settled
    int16_t a2, b2;
    if (readTouchRaw(a2, b2)) { a = a2; b = b2; }
    ra = a; rb = b;
    TouchFit::toScreen(s_touchFit, a, b, screenRotation, sx, sy);
    t0 = millis();
    while (readTouchRaw(a2, b2) && millis() - t0 < 3000) delay(10);
    return true;
}

static void t5Mark(float sx, float sy, uint16_t col) {
    const int x = (int)sx, y = (int)sy;
    if (x < 0 || y < 0 || x >= tft.width() || y >= tft.height()) return;
    tft.drawLine(x - 10, y - 10, x + 10, y + 10, col);
    tft.drawLine(x - 10, y + 10, x + 10, y - 10, col);
    tft.drawCircle(x, y, 12, col);
}

// The Tab5's two escape hatches (hold the screen at boot, hold the bottom
// middle on the home screen) start over from scratch: touch calibration
// gone, picture back the way it was built, and the SCREEN CHECK asks
// everything again. A wrong answer to "right way up?" is then never stuck.
static void tab5ForgetScreen() {
    TouchCal::reset();
    Settings::resetTab5Check();
    Tab5Panel::setFlip(false);
    Tab5Blit::invalidate();
    initTouchFit();
    Serial.println("[tab5] screen reset: calibration, flip and check forgotten");
}

static void runTab5ScreenCheck(bool fromSettings) {
    const int w = tft.width();
    char reading[64] = "";
    auto done = [&]() {
        tft.fillScreen(Theme::BG);
        Tab5Blit::invalidate();
        FramePush::invalidate();
        lastTouch = millis();
    };
    Serial.printf("[tab5] SCREEN CHECK (%s): screen %s, touch %s, chip %s, %s\n",
                  fromSettings ? "settings" : "first boot", Tab5Panel::panelName(),
                  Tab5Panel::touchName(), Tab5Panel::chipRev(), Tab5Panel::flipped() ? "flipped" : "not flipped");

    // 1. Does a tap land where it is aimed?
    bool touchOk = false;
    for (int round = 0; round < 3 && !touchOk; round++) {
        tft.fillScreen(Theme::BG);
        t5Text("SCREEN CHECK", 20, 3, Theme::CYAN);
        t5Text(round ? "Once more: tap the box." : "Tap inside the box.", 56, 2, Theme::WHITE);
        const int bx = 70, by = 110, bw = 190, bh = 120;
        t5Button(bx, by, bw, bh, "TAP HERE", Theme::GREEN);
        t5Text("No tap for 30 s: carries on", 250, 1, Theme::WHITE);
        t5Info(reading);
        float sx, sy; int16_t ra, rb;
        if (!t5WaitTap(30000, sx, sy, ra, rb)) {
            Serial.println("[tab5] screen check: no tap in 30 s, asking again next boot");
            done();
            return;
        }
        touchOk = sx >= bx - 30 && sx < bx + bw + 30 && sy >= by - 30 && sy < by + bh + 30;
        snprintf(reading, sizeof reading, "TAP READ %d,%d  LANDED %d,%d  %s",
                 (int)ra, (int)rb, (int)sx, (int)sy, touchOk ? "OK" : "OFF");
        Serial.printf("[tab5] screen check tap: raw %d,%d -> screen %.0f,%.0f (%s)\n",
                      (int)ra, (int)rb, sx, sy, touchOk ? "in the box" : "missed");
        t5Mark(sx, sy, touchOk ? Theme::GREEN : Theme::AMBER);
        t5Info(reading);
        delay(1200);
        if (!touchOk && round < 2) {
            tft.fillScreen(Theme::BG);
            t5Text("TOUCH IS OFF", 110, 3, Theme::AMBER);
            t5Text("Next: tap each target as it shows.", 160, 2, Theme::WHITE);
            t5Info(reading);
            delay(2500);
            runTouchCalibration();
        }
    }
    if (!touchOk) {
        tft.fillScreen(Theme::BG);
        t5Text("TOUCH STILL OFF", 110, 3, Theme::AMBER);
        t5Text("A photo of this screen helps.", 160, 2, Theme::WHITE);
        t5Info(reading);
        Serial.println("[tab5] screen check: touch still off, asking again next boot");
        delay(8000);
        done();
        return;
    }

    // 2. Which way up is the picture?
    for (int q = 0; q < 6; q++) {
        tft.fillScreen(Theme::BG);
        t5Text("SCREEN CHECK", 20, 3, Theme::CYAN);
        t5Text(q ? "And now? Right way up?" : "Is this text the right way up?", 70, 2, Theme::WHITE);
        const int yb = 140, hb = 90, wb = 250;
        t5Button(40, yb, wb, hb, "YES", Theme::GREEN);
        t5Button(w - 40 - wb, yb, wb, hb, "NO, FLIP", Theme::AMBER);
        t5Info(reading);
        float sx, sy; int16_t ra, rb;
        if (!t5WaitTap(30000, sx, sy, ra, rb)) {
            Serial.println("[tab5] screen check: no answer, asking again next boot");
            done();
            return;
        }
        if (sy < yb - 20 || sy > yb + hb + 20) continue;   // between the buttons: ask again
        if (sx < w / 2) {
            Settings::markTab5Checked();
            Serial.printf("[tab5] screen check done: %s\n", Tab5Panel::flipped() ? "flipped" : "as built");
            tft.fillScreen(Theme::BG);
            t5Text("SCREEN SET", 130, 3, Theme::GREEN);
            t5Text("SETTINGS > SCREEN CHECK runs this again.", 180, 1, Theme::WHITE);
            delay(1500);
            done();
            return;
        }
        const bool flip = !Tab5Panel::flipped();
        Tab5Panel::setFlip(flip);
        Settings::setTab5Flip(flip);
        Tab5Blit::invalidate();
        Serial.printf("[tab5] screen check: picture %s\n", flip ? "flipped" : "back as built");
    }
    done();
}
#endif

#if defined(BOOT_SIGNAL)
// The boot intro ("Cold Open", updater_screen.cpp) plays instead of the waving
// splash. The whole 6.9 s when the board is switched on or runs a new version
// for the first time, the 3 s cut when it restarts itself; never after a
// crash, where the old splash holds the crash card. It borrows the frame
// buffer, so nothing pushes that buffer while it plays.
static bool s_bootIntro = false;
static bool s_introFull = false;   // what startBootIntro last chose, for the emulator's refit
static bool s_introDirect = false;      // borrowing the frame and pushing straight out
static uint32_t s_bootDrawn = 0;
#if defined(TAB5) || defined(CROWPANEL7) || defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO)
#define INTRO_FRAME_ONLY 1   // the panel is not on TFT_eSPI's bus: into the frame, or not at all
#endif
// PSRAM scratch for drawing into the frame: two strips and the bake. Not on
// the 3.5in, whose frame is half the screen.
// The buffer the frame draws into right now. Not frame.getPointer(): TFT_eSprite
// returns the first buffer it allocated, and the async boards (T-Deck, the S3s,
// the C5s) swap buffers after every push, so half the frames were drawn where
// the panel never looked and the opening static kept showing through.
static uint8_t* frameNow() {
    uint8_t* p = frame.buf();
    return p ? p : (uint8_t*)frame.getPointer();
}
static uint8_t* s_introMem = nullptr;
static uint8_t* introMem(size_t& len) {
    len = (size_t)frame.width() * frame.height() + (size_t)frame.width() * 64;
#if defined(CYD35) || !defined(BOARD_HAS_PSRAM) && !defined(CONFIG_SPIRAM)
    return nullptr;
#else
    if (!s_introMem && psramFound()) s_introMem = (uint8_t*)heap_caps_malloc(len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return s_introMem;
#endif
}
static void introMemFree() { free(s_introMem); s_introMem = nullptr; }
// The show's Max Headroom interruption, when it is the painted Squachy: the
// intro's short cut, played inside SIGNAL, then on with the show.
static bool s_showIntro = false;
static uint32_t s_showIntroAt = 0;
volatile uint8_t g_consoleIntro = 0;   // INTRO / INTRO SHORT on the console: replay it (1 full, 2 short)
static void startBootIntro(int force = 0) {
    if ((crashCardWanted() && !force) || !frameBufferOk || !frame.getPointer()) return;
#ifdef FIRMWARE_VERSION
    const char* ver = FIRMWARE_VERSION;
#else
    const char* ver = "dev";
#endif
    bool full = esp_reset_reason() == ESP_RST_POWERON;
    {   // the first boot of a new version gets the whole show too
        Preferences p;
        if (p.begin("bootintro", false)) {
            char last[24] = "";
            p.getString("ver", last, sizeof last);
            if (strcmp(last, ver) != 0) { full = true; p.putString("ver", ver); }
            p.end();
        }
    }
#if !defined(ESP32)
    if (!force && g_consoleIntro) { force = g_consoleIntro; g_consoleIntro = 0; }   // the emulator: sw_intro before sw_setup picks the cut
#endif
    if (force) full = force == 1;
    s_introFull = full;
    FramePush::asyncWait();
    // Two ways to draw it. With PSRAM (and on every board whose panel is not
    // on TFT_eSPI's own bus: the 7in, the Tab5, the QSPI panels) it draws into
    // the frame from a PSRAM scratch and the loop's usual push sends it.
    // Otherwise it borrows the frame as its scratch and pushes straight out.
    size_t len = 0;
    uint8_t* mem = introMem(len);
    if (mem) {
        UpdScreen::setFrameTarget(frameNow(), frame.width(), frame.height());
        s_bootIntro = UpdScreen::beginBoot(tft, mem, len, full, ver);
        s_introDirect = false;
        transitionStart = millis() - TRANSITION_MS;   // no glitch wipe over the intro
    } else {
#if defined(INTRO_FRAME_ONLY)
        s_bootIntro = false;
#else
        UpdScreen::setFrameTarget(nullptr, 0, 0);
        s_bootIntro = UpdScreen::beginBoot(tft, (uint8_t*)frame.getPointer(), (size_t)frame.width() * frame.height(), full, ver);
        s_introDirect = true;
#endif
    }
    if (!s_bootIntro) introMemFree();
    s_bootDrawn = 0;
    Serial.printf("[boot] intro: %s%s\n", s_bootIntro ? (full ? "full" : "short") : "could not start", s_bootIntro ? (s_introDirect ? ", direct" : ", into the frame") : "");
}
static void endBootIntro() {
    UpdScreen::endBoot();
    UpdScreen::setFrameTarget(nullptr, 0, 0);
    introMemFree();
    FramePush::invalidate();   // the panel no longer shows what the buffer last held
    s_bootIntro = false;
}
static void showIntroEnd(uint32_t now, bool onWithShow) {
    if (!s_showIntro) return;
    endBootIntro();
    UpdScreen::setShowCut(false);
    s_showIntro = false;
    Serial.printf("[signal] headroom: painted Squachy off after %lu ms\n", (unsigned long)(now - s_showIntroAt));
    if (onWithShow) uiSignalSkip(now);
}
// Whether this board can play the cut inside the show (else he sits out).
static bool showIntroOk() {
#if defined(INTRO_FRAME_ONLY)
    return psramFound();
#else
    return true;
#endif
}
// The browser emulator boots every board at 320x240 and only then resizes
// the panel (sw_resize); the intro lays itself out once, at its start, so a
// 3.5in played a 320x240 intro in its top-left corner. Start it again at the
// new size, the same full or short cut. A board never resizes its panel.
void simRefitIntro() {
    if (!s_bootIntro) return;
    const bool full = s_introFull;
    endBootIntro();
    startBootIntro(full ? 1 : 2);
}

// The broadcast while SquachWatch downloads its own update (WiFi), on the
// boards that do that themselves: everything but the updater-layout classic
// boards, whose updater draws it. Into the frame, so PSRAM only; the plain
// update screen otherwise, and for picking a network, failures and BLE.
static bool s_updCast = false;
static uint32_t s_updCastStart = 0, s_updCastDrawn = 0;
static void updCastEnd() {
    if (!s_updCast) return;
    UpdScreen::endInApp();
    UpdScreen::setFrameTarget(nullptr, 0, 0);
    introMemFree();
    FramePush::invalidate();
    s_updCast = false;
}
static bool updCastTick(uint32_t now) {
    using S = OtaWifi::State;
    const S st = OtaWifi::state();
    if (!(st == S::DOWNLOADING || st == S::VERIFYING || st == S::DONE) || !frameBufferOk || !frame.getPointer()) { updCastEnd(); return false; }
    if (!s_updCast) {
        size_t len = 0;
        uint8_t* mem = introMem(len);
        if (!mem) return false;
#ifdef FIRMWARE_VERSION
        const char* from = FIRMWARE_VERSION;
#else
        const char* from = "this version";
#endif
        UpdScreen::setFrameTarget(frameNow(), frame.width(), frame.height());
        if (!UpdScreen::beginInApp(tft, mem, len, from, OtaWifi::latestVersion())) {
            UpdScreen::setFrameTarget(nullptr, 0, 0);
            introMemFree();
            return false;
        }
        s_updCast = true;
        s_updCastStart = now;
        s_updCastDrawn = 0;
        Serial.println("[upd] the broadcast, in SquachWatch");
    }
    UpdScreen::set(st == S::DOWNLOADING ? UpdScreen::Moment::DOWN : st == S::VERIFYING ? UpdScreen::Moment::CHECK : UpdScreen::Moment::DONE);
    UpdScreen::progress(OtaWifi::bytesReceived(), OtaWifi::bytesExpected());
    {   // every pass, like the intro: the loop pushes (and swaps) every pass
        s_updCastDrawn = now;
        UpdScreen::setFrameTarget(frameNow(), frame.width(), frame.height());   // the current buffer (async boards swap)
        UpdScreen::drawInApp(now - s_updCastStart);
    }
    return true;
}
#endif
#if !defined(BOOT_SIGNAL)
void simRefitIntro() {}   // no intro on this build: nothing to refit
#endif

static void enterBoot() {
    state = AppState::BOOT;
    bootStart = millis();
    transitionStart = bootStart;
    uiBootInit(*canvas);
#if defined(BOOT_SIGNAL)
    startBootIntro();
#endif
#if defined(CYD35)
    clearSharedFrameBuffer();
#endif
}

// True while CLEAR's SCAN button has swapped the bottom bar to the
// [BLE][WIFI][BACK] picker (see the CLEAR case's touch handling in
// loop()). Reset on every enterClear() so returning here from
// anywhere else never leaves a stale picker showing.
// The column of the counter tile a tap just landed on.
static DetectionType s_tileColumn = DetectionType::UNKNOWN;

#if SQW_KEYCURSOR
// Where BACK taps on this screen: its own BACK / CANCEL / UP, found with the
// screen's own hit test where that test only answers and never acts, and at
// a fixed point where the screen closes on a tap anywhere. False when the
// screen has no way back of its own; the caller goes home instead.
static bool stickBackPoint(StickPt& at) {
    const int w = tft.width(), h = tft.height();
    auto put = [&](int x, int y) { at = { (int16_t)x, (int16_t)y, 0 }; return true; };
#define sweep(fn) stickSweep(fn, at)
    if (s_infoPending && state == AppState::ALERT) {
        int bx, by;
        if (InfoCard::fresh(millis()) && InfoCard::buttonCenter(0, bx, by)) return put(bx, by);   // the card's BACK
        return put(w / 2, h - 17);   // GOT IT
    }
    switch (state) {
        case AppState::CLEAR:
            if (s_scanPickerOpen) return put(w * 5 / 6 - 4, h - 16);   // the picker's BACK, in DESK's place
#if defined(CARDPUTER_ADV)
            // Home has nowhere to go back to: ESC opens the menu instead.
            if (!s_fob) return put(13, 11);
#endif
            return false;
        case AppState::SETTINGS:
            if (uiSettingsConfirmRow() != SettingsRow::NONE)
                return sweep([&](int x, int y) { return uiSettingsConfirmButtonAt(x, y, w, h) == SettingsConfirmTap::CANCEL; });
            return sweep([&](int x, int y) { return uiSettingsTapPinnedBack(*canvas, x, y, w, h); });
        case AppState::SECURITY:
        case AppState::DETECTION_FILTER:
            if (state == AppState::SECURITY ? uiSecurityAsking() != SecurityRow::NONE : uiDetFilterAsking())
                return sweep([&](int x, int y) { return Ask::hit(x, y, true) == Ask::Tap::NO; });
            // fall through
        case AppState::POWER_SAVER:
#if SQW_GRID
        case AppState::STATUS_LIGHT:
        case AppState::MESH_MENU:
            return sweep([&](int x, int y) { return uiCardsHit(x, y) == UI_CARDS_BACK; });
#else
        case AppState::MESH_MENU:
            return put(w / 2, h - Theme::pinnedBackH(w) / 2);
#endif
        case AppState::IGNORE_LIST: return sweep([&](int x, int y) { return uiIgnoreListHit(*canvas, x, y, nullptr) == IgnoreHit::BACK; });
        case AppState::OUTFIT_UNLOCK:
            return put(w / 2, h / 2);                                  // the card closes on a tap anywhere
        case AppState::CRYPTID_GUIDE: return sweep([&](int x, int y) { return uiCryptidGuideHit(*canvas, x, y) == CryptidHit::BACK; });
        case AppState::DESK:        return sweep([&](int x, int y) { return uiDeskHitBack(x, y, w, h); });
        case AppState::HUNT:        return sweep([&](int x, int y) { return uiHuntHitBack(x, y, w, h); });
        case AppState::DIAGNOSTICS: return sweep([&](int x, int y) { return uiDiagnosticsHitBack(x, y, w, h); });
        case AppState::RAWSCAN:
        case AppState::LOG: {
            const Theme::StripGeom bar = Theme::computeStrip(w, h, barStripN());   // the first is BACK
            return put(bar.x[0] + bar.w[0] / 2, bar.y + bar.h / 2);
        }
        case AppState::ALERT:       return put(w / 3, h / 2);   // the plate: a tap anywhere dismisses
        case AppState::WATCH_ALERT: return put(w / 2, h / 3);
        case AppState::BUSY_LIST:   return sweep([&](int x, int y) { return uiBusyHit(x, y, w, h) == 1; });
        case AppState::SAY_HI:      return sweep([&](int x, int y) { return uiSayHiHit(x, y, w, h) == SayHiHit::BACK; });
#if SQW_BATTERY
        case AppState::BATTERY_PAGE: return sweep([&](int x, int y) { return uiBatteryHit(x, y, w, h) == 1; });
#endif
        case AppState::OUTFIT:      return sweep([&](int x, int y) { return uiOutfitHit(*canvas, x, y) == OUTFIT_BACK; });
        case AppState::DIARY:       return put(w / 2, h / 2);   // anywhere
        case AppState::RECAP:       return sweep([&](int x, int y) { DetectionType k; return uiRecapHit(*canvas, x, y, k) == RecapHit::BACK; });
        // Screens whose BACK is only found by a test that answers without
        // acting. The choice on a question screen is the safe one.
#if SQW_LOG_SHARE
        case AppState::LOG_SHARE:
            return sweep([&](int x, int y) { return uiLogShareHit(*canvas, x, y) == LogShareHit::STOP; });
#endif
        case AppState::WIFI_NETS:
            return sweep([&](int x, int y) { return uiWifiNetsHit(*canvas, x, y, nullptr) == WifiNetsHit::BACK; });
        case AppState::WIFI_ADD:
            return sweep([&](int x, int y) { return uiWifiAddHit(*canvas, x, y, engine, nullptr) == WifiAddHit::BACK; });
        case AppState::WATCH_LIST:
            return sweep([&](int x, int y) {
                const WatchListHit r = uiWatchListHit(*canvas, x, y, nullptr);
                return r == WatchListHit::BACK || r == WatchListHit::DONE;
            });
        case AppState::MY_ALERTS:
            return sweep([&](int x, int y) { return uiMyAlertsHit(*canvas, x, y, nullptr) == MyAlertsHit::BACK; });
        case AppState::UPDATE:
            return sweep([&](int x, int y) {
                const UpdateHit h = uiUpdateHitTest(*canvas, x, y, nullptr);
                return h == UpdateHit::BACK || h == UpdateHit::QR_CLOSE || h == UpdateHit::SWITCH_CANCEL;   // BACK on the QR panel closes it
            });
        case AppState::SQUAD_UPDATE:
            return sweep([&](int x, int y) { return uiSquadUpdateHit(*canvas, x, y) == SquadUpdateHit::BACK; });
        case AppState::INVITE:
            if (sweep([&](int x, int y) { return uiInviteHit(*canvas, x, y) == InviteHit::BACK; })) return true;
            return sweep([&](int x, int y) { return uiInviteHit(*canvas, x, y) == InviteHit::CANCEL; });
        case AppState::BEACON_WARN:
            return sweep([&](int x, int y) { return uiBeaconWarnHitTest(*canvas, x, y) == BeaconWarnHit::KEEP_OFF; });
        case AppState::NUDGE:
            return sweep([&](int x, int y) { return uiNudgeHit(*canvas, x, y) == NudgeHit::SKIP; });
        case AppState::COLOR_CHECK:
            return sweep([&](int x, int y) { return uiColorCheckHitTest(x, y, w, h) == ColorCheckTap::DONE; });
#if defined(WIO_TRACKER_L2_PRO)
        case AppState::LORA_TEXT:
#endif
        case AppState::WIFI_PASS: {
            int16_t x, y, bw, bh;
            if (!uiWifiPassBackRect(x, y, bw, bh)) return false;
            return put(x + bw / 2, y + bh / 2);
        }
        case AppState::PIN_ENTRY:
#if SQUACH_MESH
        case AppState::PHONE:
#endif
        {
            int16_t x, y, bw, bh;
            if (!uiPhoneBackRect(x, y, bw, bh)) return false;
            return put(x + bw / 2, y + bh / 2);
        }
        case AppState::LOCKED: return false;   // no way back but the PIN; HOME will not leave it either
        case AppState::BINGO: {
            int16_t x, y, bw, bh;
            if (!uiBingoBackRect(*canvas, x, y, bw, bh)) return false;
            return put(x + bw / 2, y + bh / 2);
        }
#if SQUACH_MESH
        case AppState::MESH_COMPOSE: {
            int16_t x, y, bw, bh;
            if (!uiMeshComposeBackRect(x, y, bw, bh)) return false;
            return put(x + bw / 2, y + bh / 2);
        }
        case AppState::SQUAD: {
            int16_t x, y, bw, bh;
            if (!uiSquadBackRect(x, y, bw, bh)) return false;
            return put(x + bw / 2, y + bh / 2);
        }
        case AppState::MESH_PHRASE: {
            int16_t x, y, bw, bh;
            if (!uiMeshPhraseBackRect(x, y, bw, bh)) return false;
            return put(x + bw / 2, y + bh / 2);
        }
#endif
        // Everything else has no BACK that can be found without pressing
        // something. Never guess a spot to tap: a guessed point once landed on
        // a confirm button. HOME instead, which every screen already allows.
        default:                    return false;
    }
#undef sweep
}
#endif

static void enterLocked();
// The frame buffer lent to a WiFi download, and taken back; defined with the update code below.
static void lendFrameToDownload();
static void restoreFrameBuffer();
static bool beginWifiUpdate();
// Every way home goes through here, which makes it the one place the lock has
// to be honoured: while locked, "home" is the lock screen.
// An ALERT opened from the desk's small card goes back to the desk when it
// is dismissed, not to CLEAR. Set in enterAlert(), spent here.
static bool s_backToDesk = false;
static bool s_backToSignal = false;   // a card opened from SIGNAL MODE goes back to the show
static bool s_settingsFromSignal = false;   // Settings opened from the show's remote (MENU): BACK is the show
static bool s_logFromSignal = false;  // the LOG opened from the show's IN RANGE: its BACK is the show
static bool s_mailFromSignal = false; // typing a message, or answering an invite, from the show: the same
static void enterSignal();
volatile bool g_consoleSignal = false;   // SIGNAL on the console: into the show, as MODE would
static void enterDesk();
#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
// The same for an ALERT that popped over the LORA page, its settings or the
// chats (ON-SCREEN DETECTIONS): dismissed, it goes back to that page. Set in
// enterAlert(), spent in enterClear(), and cleared whenever one of those
// pages is entered, so a stale one can never bounce a later BACK.
static AppState s_backToLora = AppState::CLEAR;
static void enterLoraChat();
static void resumeLoraChat();
static void enterLoraHome();
static void enterLoraSettings(bool fresh);
static bool onLoraPage() {
#if defined(WIO_TRACKER_L2_PRO)
    if (state == AppState::LORA_TEXT) return true;
#endif
    return state == AppState::LORA_HOME || state == AppState::LORA_SETTINGS || state == AppState::LORA_CHAT;
}
#endif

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
    else if (s_cardReturn == AppState::WATCH_ALERT) snprintf(b, sizeof b, "NEXT: %s", engine.watchLabel());
    uiAlertSetChip(b);
}

// The screens that run the raw scan, which switches detection off while it
// runs. Leaving one by anything but its own BACK -- the lock icon, the gear,
// an auto-lock -- has to stop it, or detection stays off until a restart.
// A card opened from SCAN's list counts: the scan is still on behind it.
static bool onRawScanScreen() {
    return state == AppState::RAWSCAN || state == AppState::WIFI_ADD
        || (state == AppState::ALERT && (s_cardFromRawScan || s_cardReturn == AppState::RAWSCAN))
#if SQUACH_MESH
        || state == AppState::SQUAD_UPDATE
#endif
        ;
}
static void enterClear() {
    s_logClearArmedAt = 0;          // a CLR armed on LOG does not outlive it
    if (s_logFromSignal) { s_logFromSignal = false; s_backToSignal = true; }   // out of the LOG the show opened: back to the show
    if (s_settingsFromSignal) { s_settingsFromSignal = false; s_backToSignal = true; }   // out of Settings the remote opened: the same
    if (s_mailFromSignal) { s_mailFromSignal = false; s_backToSignal = true; }   // sent, or put away: the same
    if (!s_backToSignal) Settings::signalActive(false);   // the main screen is the screen now, unless a card is on its way back to the show
    uiLogArmClear(false);
#if SENSE_ARENA
    senseArenaLeave();
#endif
    s_fob = false;
    uiClearSetFob(false);
    if (Security::locked()) { enterLocked(); return; }
    restoreFrameBuffer();   // lent to a download that did not end in a restart
    if (s_backToDesk) { s_backToDesk = false; enterDesk(); return; }
    if (s_backToSignal) { s_backToSignal = false; enterSignal(); return; }
#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
    if (s_backToLora != AppState::CLEAR) {
        const AppState to = s_backToLora;
        s_backToLora = AppState::CLEAR;
#if defined(WIO_TRACKER_L2_PRO)
        if (to == AppState::LORA_TEXT) { state = to; uiWifiPassRedrawAll(); return; }
#endif
        if (to == AppState::LORA_HOME)          { enterLoraHome(); return; }
        if (to == AppState::LORA_SETTINGS)      { enterLoraSettings(false); return; }
        if (to == AppState::LORA_CHAT)          { resumeLoraChat(); return; }   // where the scroll was
    }
#endif
    Settings::deskActive(false);
    Theme::releaseClockBackdrop();   // the clock fire's heat, if the desk had one
    state = AppState::CLEAR;
    transitionStart = millis();
    s_scanPickerOpen = false;
    uiClearInit(*canvas);
#if defined(CYD35)
    clearSharedFrameBuffer();
#endif
#if !defined(SQW_STEPPING_STONE)
    // Never opened NEWSROOM: he mentions it, once. A board that watched it
    // before this existed has an episode behind it, or a remote lesson.
    if (Squachy::newsTipWanted()) {
        ShowMem::begin();
        if (ShowMem::episode() > 1 || ShowMem::remoteLessons()) Squachy::newsTipDone();
        else Squachy::armNewsTip();
    }
#endif
}

static uint32_t outfitUnlockStart = 0;

static void enterOutfitUnlock(uint8_t idx) {
    state = AppState::OUTFIT_UNLOCK;
    outfitUnlockStart = millis();
    transitionStart = outfitUnlockStart;
    uiOutfitUnlockInit(*canvas, idx);
}

// The companion's card. Same screen state and the same dismiss path -- it is
// the same card in a different mode, so there is nothing here for the rest
// of the loop to learn.
static void enterPetUnlock() {
    state = AppState::OUTFIT_UNLOCK;
    outfitUnlockStart = millis();
    transitionStart = outfitUnlockStart;
    uiPetUnlockInit(*canvas);
}

// Pops the celebration if Squachy has earned anything that has not been
// shown yet. Polled from CLEAR rather than pushed from the unlock sites:
// an outfit can be earned mid-ALERT (the detection that crossed the
// threshold is the one being alerted about) or from the werewolf summon
// on the FIRE background, and CLEAR is the one screen both of those
// paths land back on. Returns true if the screen changed.
static bool maybeEnterOutfitUnlock() {
    if (Settings::serious()) return false;      // earned all the same; the card waits
    uint8_t idx;
    if (Squachy::consumeOutfitUnlock(idx)) { enterOutfitUnlock(idx); return true; }
    // The pet after the outfits, not before: catching the lil guy can only
    // earn the companion, but a detection that crosses a threshold at the
    // same moment would have its costume pushed behind a card it has nothing
    // to do with. Whichever is left is picked up on the next poll.
    if (Squachy::consumePetUnlockCard()) { enterPetUnlock(); return true; }
    return false;
}

// The alert card takes no touch until the finger that opened it has lifted.
// Opened by a press-and-hold on NEARBY, the card appeared under a finger that
// was still down, and the first frame read that as a tap and closed it.
static bool s_alertArmed = true;

// Squachy's line for a first-of-its-kind catch, said once he is back on the
// main screen: his bubble lives there, not on the card.
static char s_firstLine[88] = "";

// Every catch Squachy hears about goes through here, so the things the
// engine's numbers do not carry -- the device's neighbour-name, whether the
// type is his nemesis, whether it came closer than ever -- reach him too.
static void squachyCatch(DetectionType type, const uint8_t* mac, uint32_t hits, int8_t rssi, Confidence conf) {
    Squachy::catchContext(Regulars::nameFor(mac), Regulars::takeNewRegular(mac),
                          Dex::nemesis(engine) == type, Dex::takeNewClosest(type));
    Squachy::trigger(Squachy::Event::DETECTION, type, engine.lifetimeTotal(), hits, rssi, conf);
    Pet::noteCatch((uint8_t)type);
}

#if defined(TWATCH_S3)
enum class Buzz : uint8_t { ALERT, WATCH, SAMPLE, MESSAGE, TICK };
static void twatchBuzz(Buzz kind);
#endif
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
static uint32_t s_snoozeTapAt = 0;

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
// no timeout, back to LOG when it closes, and Squachy does not hear about it
// as a catch. Every enterAlert() clears it; openCardFromLog() sets it after.
static bool s_alertByHand = false;
static bool s_alertFromStrip = false;   // opened again from the police strip: not another catch
// Police gear is to be impossible to miss: its card stays longer, the screen
// goes to full brightness for it (not at night, in a dark car), and the sound
// comes again while it is up.
static uint8_t s_policeRang = 0;
static uint32_t alertStaysMs() {
    if (uiAlertPolice()) return Settings::readingMs(s_alertFromQueue ? ALERT_AUTO_DISMISS_MS : PoliceCard::STAYS_MS);
    return Settings::readingMs(s_alertFromQueue ? ALERT_QUEUED_DISMISS_MS : ALERT_AUTO_DISMISS_MS);
}
// The sound of a police card again, ten and twenty seconds in, unless somebody
// has closed it. Never one of a line of them, and by the same rules the first
// one kept (night, volume, SILENT).
static void policeAgain(uint32_t up) {
    const uint8_t n = up / PoliceCard::AGAIN_MS;
    if (n <= s_policeRang || n > 2 || s_alertFromQueue || s_alertFromStrip) return;
    s_policeRang = n;
#if defined(CROWPANEL7)
    if (Settings::buzzerOn() && !Clock::night()) CrowBuzzer::chirp(BUZZ_CHIRP_MS);
#endif
#if SQW_SPEAKER
    Sound::newDevice((uint8_t)lastAlertType, true);
#endif
#if defined(TWATCH_S3)
    twatchBuzz(Buzz::ALERT);
#endif
}
// That card was opened from a TERMINAL MODE row: closed, it goes back to the
// terminal, not to LOG. Every enterAlert() clears it too.
static bool s_cardFromTerminal = false;
// Where the black box last had it, for a card opened from LOG: the old LOG
// panel's SEEN AT line, now at the top of the card's INFO page. Empty when
// it was never logged with a position.
static char s_alertSeenAt[40] = "";

static void dropQueue();   // below, with the line behind a card
static void enterAlert(const Detection& d) {
    Squachy::newsTipLater();
    AlleyMode::notifyDetection(millis());
    s_alertByHand = false;
    s_alertFromQueue = false;
    s_alertFromStrip = false;
    s_policeRang = 0;
    PoliceCard::note(d, millis());   // the strip, once this card is closed
    s_cardFromTerminal = false;
    s_cardFromRawScan = false;
    const bool fresh = state != AppState::ALERT;
    if (fresh) {   // a fresh card starts with nothing behind it
        dropQueue();
        s_cardReturn = AppState::CLEAR;
        s_runBusy = s_runEndAt && (millis() - s_runEndAt) < ALERT_RUN_GAP_MS;
    }
    s_snoozeStep = 0;
    const bool overWatch = state == AppState::WATCH_ALERT;   // which keeps its own way back
    s_backToDesk = (state == AppState::DESK) || (state == AppState::CLEAR && s_fob) || (overWatch && s_backToDesk);
    s_backToSignal = (state == AppState::SIGNAL) || (overWatch && s_backToSignal);
#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
    s_backToLora = onLoraPage() ? state : AppState::CLEAR;
#endif
    state = AppState::ALERT;
#if defined(TWATCH_S3)
    twatchBuzz(Buzz::ALERT);
#endif
    // FIRST. uiAlertInit() clears the card's banner flags, and it used to run
    // at the END of this function -- after the two uiAlertSet* calls below --
    // so it wiped them both every time. FIRST OF ITS KIND and AT NIGHT have
    // therefore never once appeared on an alert card. The spoken line still
    // worked, which is presumably why nobody noticed the banner was missing.
    s_infoPending = false;
    uiAlertInit(*canvas, d);
    engine.surerSaid(d.mac, d.type);   // this card says NOW SURE, once
    {   // Squachy brings it the first time; the next in a line just follows on
        const bool first = engine.firstCard(d.mac, d.type, Trail::following(d));
        uiAlertSetArrive(first && fresh && !Regulars::nameFor(d.mac));
    }
#if defined(CYD_GPS)
    // Only for a live catch with a fresh fix: a card opened later from
    // NEARBY shows no place, because the board may have moved since.
    {
        const uint32_t nowMs = millis();
        if (gpsHere() && Gnss::fresh(nowMs) && !d.restored && nowMs - d.lastSeen <= Gnss::FRESH_MS)
            uiAlertSetPlace(true, Gnss::fix().lat7, Gnss::fix().lon7, Gnss::faked());
    }
#endif
    // The lifetime count for the type includes this one, so one means first.
    {
        const bool first = engine.lifetimeTypeCount(d.type) == 1;
        uiAlertSetFirst(first);
        // The hour, from the real clock: a tracker at two in the morning
        // is a different thing from one at lunch, and the card says so.
        const bool night = Clock::night();
        uiAlertSetNight(night);
        uiAlertSetLastFree(s_alertLastFree);
        // Spent here: a card opened by hand (NEARBY) must not inherit a
        // flood's banner from the last automatic one.
        uiAlertSetSpam(s_alertSpam, engine.spam().fakes((uint8_t)d.type));
        s_alertSpam = false;
        if (night && !first) {
            static const char* const NIGHT_LINES[] = {
                "%s, at this hour. That's not nothing.", "%s. At night. I don't love it.",
                "%s, past midnight. Noted.",   "%s, while the street's asleep. Hm.",
            };
            snprintf(s_firstLine, sizeof s_firstLine, NIGHT_LINES[random(0, 4)],
                     Plain::name(d.type, d.vendor));
        }
        if (first) {
            static const char* const FIRST_LINES[] = {
                "%s! Never had one of those.", "First %s ever. Mark the date.",
                "New one for the book: %s.",     "%s. So that's what they look like.",
            };
            snprintf(s_firstLine, sizeof s_firstLine, FIRST_LINES[random(0, 4)],
                     Plain::name(d.type, d.vendor));
        }
        // An attack says what is going on, first or fiftieth: the card was over
        // him when he said it.
        if (const char* al = Squachy::attackLine(d.type)) snprintf(s_firstLine, sizeof s_firstLine, "%s", al);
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
        case AppState::LOG:         case AppState::SETTINGS:         case AppState::DIARY:
        case AppState::DIAGNOSTICS: case AppState::DETECTION_FILTER: case AppState::IGNORE_LIST:
        case AppState::WATCH_LIST:  case AppState::BATTERY_PAGE:
        case AppState::POWER_SAVER: case AppState::MESH_MENU:        case AppState::SECURITY:
        case AppState::SQUAD:       case AppState::STATUS_LIGHT:     case AppState::WIFI_NETS:
        case AppState::BINGO:       case AppState::DEX:              case AppState::CRYPTID_GUIDE:
        case AppState::SAY_HI:      case AppState::RECAP:            case AppState::GUIDE:
            return true;
        default:
            return false;
    }
}
// Leaving the card by any route that acknowledges it: Squachy hears about
// it, and the next waiting catch takes the screen, or the main screen does.
static void enterLog(bool back = false);   // further down; a card opened from LOG goes back to it
// DAILY RECAP (daily_recap.h): its page, at the hour picked, on the home
// screen, the desk or in the NEWSROOM only -- never over a menu, another card,
// a film or a game, nor under a finger.
static bool s_recapDiary = false, s_logFromRecap = false;   // where its BACK goes, and the LOG's
static void enterRecap(uint32_t now, bool fromDiary) {
    state = AppState::RECAP;
    transitionStart = now;
    s_recapDiary = fromDiary;
    uiRecapInit(*canvas, engine, now);
}
static void recapLoop(uint32_t now) {
    static uint32_t lastLook = 0;
    if (now - lastLook < 4000) return;
    lastLook = now;
    if (state != AppState::CLEAR && state != AppState::DESK && state != AppState::SIGNAL) return;
    if (Security::locked() || Squachy::isHeld() || now - lastTouch < 5000) return;
#if !defined(SQW_STEPPING_STONE)
    if (state == AppState::SIGNAL && uiSignalFilmOn()) return;
#endif
    if (DailyRecap::due()) enterRecap(now, false);
}
static void backToRawScan();   // ...and one opened from SCAN's list, to that
static void enterHunt();
static void enterWatchAlert();
static void enterSettings();
// A card shown over something else: that, again. False for the usual way home.
static bool cardReturn() {
    const AppState back = s_cardReturn;
    s_cardReturn = AppState::CLEAR;
    if (back == AppState::RAWSCAN) { backToRawScan(); return true; }
    if (back == AppState::LOG) { enterLog(true); return true; }
#if SQW_GUIDE
    if (back == AppState::GUIDE) { state = AppState::GUIDE; transitionStart = millis() - TRANSITION_MS; Guide::redraw(); return true; }   // the page it was on
#endif
    if (back == AppState::SAY_HI) { state = AppState::SAY_HI; transitionStart = millis(); return true; }
    if (back == AppState::SETTINGS) { s_settingsTrip = true; enterSettings(); return true; }
    if (back == AppState::HUNT && engine.huntKind() != DetectionEngine::WatchKind::NONE) { enterHunt(); return true; }
    if (back == AppState::WATCH_ALERT && engine.watchFocus() >= 0) { enterWatchAlert(); return true; }
    return false;
}
static void enterAlertOver(const Detection& d, AppState back) {
    const Detection copy = d;
    uiAlertSetRedacted(false);
    enterAlert(copy);
    s_cardReturn = back;
    cardChip();
}
static void leaveAlert() {
    // A card opened from LOG goes back to LOG, and is not a catch to tell
    // Squachy about -- he heard about this device when it was caught.
    if (s_alertByHand) {
        s_alertByHand = false;
        if (s_cardFromRawScan) { s_cardFromRawScan = false; backToRawScan(); return; }
        const bool toTerminal = s_cardFromTerminal;
        s_cardFromTerminal = false;
        if (!nextQueued()) { if (toTerminal) enterClear(); else enterLog(true); }
        return;
    }
    if (!s_alertFromStrip) squachyCatch(lastAlertType, s_alertMac, lastAlertHits, lastAlertRssi, lastAlertConf);
    const bool story = uiAlertPolice() && !s_alertFromStrip;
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
#if !defined(SQW_STEPPING_STONE)
    if (story && state == AppState::SIGNAL)   // back in NEWSROOM: now it is the top story
        for (uint8_t i = 0; i < engine.logCount(); i++) {
            const Detection* d = engine.logAt(i);
            if (d && d->type == lastAlertType && !memcmp(d->mac, s_alertMac, 6)) { uiSignalBreaking(*d, millis()); break; }
        }
#endif
    alertHeldToast();
}

// A LOG row, tapped or held: that device's full card -- the trail, its owner state,
// the ladder, the facts -- rather than the old WATCH / HUNT / INFO panel, in
// whichever skin is picked. A copy, because the log keeps being written.
static void openCardFromLog(const Detection& d) {
    const Detection copy = d;
    enterAlert(copy);
    s_firstLine[0] = '\0';     // FIRST EVER and AT NIGHT are for a catch, not a look
    s_alertByHand = true;
    uiAlertSetByHand(true);
    // "SEEN AT 41.43910,-123.69580": five decimals, as the LOG panel wrote it.
    s_alertSeenAt[0] = 0;
    int32_t la = 0, lo = 0;
    if (BlackBox::lastPosition(d.mac, (uint8_t)d.type, la, lo)) {
        const long a = (long)la, o = (long)lo;
        snprintf(s_alertSeenAt, sizeof s_alertSeenAt, "SEEN AT %s%ld.%05ld,%s%ld.%05ld.",
                 a < 0 ? "-" : "", labs(a) / 10000000L, (labs(a) % 10000000L) / 100L,
                 o < 0 ? "-" : "", labs(o) / 10000000L, (labs(o) % 10000000L) / 100L);
    }
}

// The MORE INFO card (info_card.h) for the device INFO is about: its lines,
// its colours, and what this board has seen of it. Fed every frame the page
// is up; the panel draws it while it is fresh.
static void feedInfoCard(const char* body, uint32_t now) {
    InfoCard::Card c{};
    const char* nm = privName(s_confirmName);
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

static void enterWatchAlert() {
    Squachy::newsTipLater();
    state = AppState::WATCH_ALERT;
#if defined(TWATCH_S3)
    twatchBuzz(Buzz::WATCH);
#endif
    Sound::play(Sound::Id::WATCH_HIT);   // the one sound that ignores the night
    watchAlertStart = millis();
    transitionStart = watchAlertStart;
    uiWatchAlertInit(*canvas);
    {
        // Its own card would say the same thing twice.
        const int i = engine.watchFocus();
        if (i >= 0) engine.owedSet(WatchList::mac((uint8_t)i), WatchList::type((uint8_t)i), MustHear::PAID);
        uiWatchAlertSetEvent(s_watchEv, i >= 0 ? WatchList::away((uint8_t)i) : 0, Security::locked());
    }
#if defined(CYD35)
    clearSharedFrameBuffer();
#endif
}

// The gold row on a screen with its own layout, where the title row is.
static void pausedTitle(TFT_eSPI& t, const char* until) {
    if (Theme::compact()) return;
    const int x = Theme::TITLE_ICON_W + 4;
    Notice::pausedRow(t, x, 2, Theme::titleBarRightIconsX(t.width()) - 4 - x, until);
}

// WHILE YOU WERE BUSY: a minute or more in a menu, on a hunt or with the
// radio lent out, and what turned up meanwhile. The serious ones still here
// keep their own card, which comes as soon as this is closed.
static const uint32_t AWAY_MS = 60000;
static uint32_t s_listenAt = 0;      // the main screen was tapped to ask: when
static uint32_t s_awaySince = 0;     // 0 = on a screen that announces
static bool announces(AppState s) {
    switch (s) {
        case AppState::CLEAR: case AppState::DESK: case AppState::SIGNAL: case AppState::ALERT:
        case AppState::WATCH_ALERT: case AppState::LOCKED: case AppState::BOOT: case AppState::BUSY_LIST:
        case AppState::SYS_PROPS: return true;
        default: return false;
    }
}
static void awayTick(uint32_t now) {
    if (!announces(state)) { if (!s_awaySince) s_awaySince = now ? now : 1; return; }
    const uint32_t since = s_awaySince;
    s_awaySince = 0;
    if (!since || state != AppState::CLEAR || now - since < AWAY_MS || Security::locked() || s_fob) return;
    if (uiBusyCollect(engine, since, now) < 2) return;
    state = AppState::BUSY_LIST;
    transitionStart = now;
}

// On the desk and in NEWSROOM a watched device gets a panel, not the screen.
static void agoWords(char* out, size_t n, uint32_t secs) {
    const uint32_t v = secs < 5400 ? (secs + 30) / 60 : secs < 129600 ? (secs + 1800) / 3600 : (secs + 43200) / 86400;
    const char* u = secs < 5400 ? "minute" : secs < 129600 ? "hour" : "day";
    snprintf(out, n, "%lu %s%s", (unsigned long)(v ? v : 1), u, v > 1 ? "s" : "");
}
static void watchPanel() {
    const int i = engine.watchFocus();
    if (i < 0) return;
    char pv[40], nm[20], head[32], line[72], ago[20];
    snprintf(nm, sizeof nm, "%s", Privacy::name(WatchList::name((uint8_t)i), pv, sizeof pv));
    for (char* p = nm; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    const size_t l = strlen(nm);
    const bool many = l > 2 && nm[l - 1] == 'S' && nm[l - 2] != 'S' && nm[l - 2] != '\'';   // MY KEYS ARE, THE BUS IS... near enough
    const uint32_t gone = WatchList::away((uint8_t)i);
    if (s_watchEv == WatchList::Event::LEFT) {
        snprintf(head, sizeof head, "%s LEFT", nm);
        snprintf(line, sizeof line, "Not heard for two minutes.");
    } else if (s_watchEv == WatchList::Event::CLOSER) {
        snprintf(head, sizeof head, "%s MOVED CLOSER", nm);
        snprintf(line, sizeof line, "The signal just got a lot stronger.");
    } else {
        const bool first = WatchList::first((uint8_t)i);
        snprintf(head, sizeof head, "%s %s %s", nm, many ? "ARE" : "IS", first ? "HERE" : "BACK");
        if (gone) { agoWords(ago, sizeof ago, gone); snprintf(line, sizeof line, "Last seen %s ago.", ago); }
        else      snprintf(line, sizeof line, first ? "The first time I have heard it." : "Heard again just now.");
    }
    engine.owedSet(WatchList::mac((uint8_t)i), WatchList::type((uint8_t)i), MustHear::PAID);
    Notice::show(Notice::Kind::WATCH, WatchList::type((uint8_t)i), head, line, "HUNT IT", Theme::GREEN, 30000);
    Sound::play(Sound::Id::WATCH_HIT);
#if defined(TWATCH_S3)
    twatchBuzz(Buzz::WATCH);
#endif
}
static void huntWatched(int i) {
    if (i < 0) return;
    // A phone changes its address: with its kind known, the hunt can follow it.
    const uint8_t* mac = WatchList::mac((uint8_t)i);
    if (WatchList::ble((uint8_t)i)) engine.huntBle(mac, WatchList::name((uint8_t)i), engine.rawBleKindFor(mac));
    else                            engine.huntWifi(mac, WatchList::name((uint8_t)i));
    enterHunt();
}
// A tap on that panel. True when the tap was its; HUNT IT leaves the screen.
static bool noticeTap(int x, int y, uint32_t now) {
    const int h = Notice::hit(x, y, now);
    if (!h) return false;
    Notice::clear();
    if (h == 2) huntWatched(engine.watchFocus());
    return true;
}

// back: from a card opened on one of its rows, so the list is where it was.
static void enterLog(bool back) {
    state = AppState::LOG;
    transitionStart = millis();
    s_logClearArmedAt = 0;          // a SURE? left armed elsewhere must not clear on one tap
    uiLogArmClear(false);
    s_infoPending    = false;
    if (!back) s_logFromRecap = false;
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
    if (Settings::serious()) s_scanPickerOpen = true;      // which radio
    else                     enterRawScan(true);           // both, one after the other
}

static void enterSettings() {
#if SENSE_ARENA
    senseArenaLeave();
#endif
#if defined(SQW_SMALL)
    if (state == AppState::CLEAR) Squachy::noteSettingsOpened();   // C1iPPY's unlock on these boards
#endif
    restoreFrameBuffer();   // lent to a download that did not end in a restart
    Settings::deskActive(false);
    Theme::releaseClockBackdrop();
    state = AppState::SETTINGS;
    transitionStart = millis();
    // Which mode it was opened from: the list leaves out what that mode has no
    // use for (SHOW ALL, at the end of it, brings the rest back).
    uiSettingsFrom(s_settingsFromSignal ? SettingsFrom::NEWSROOM : s_backToDesk ? SettingsFrom::DESK : SettingsFrom::HOME);
    if (s_settingsTrip) uiSettingsResume(*canvas);
    else                uiSettingsInit(*canvas);
    s_settingsTrip = false;
}

static void enterDesk() {
    s_settingsFromSignal = false;    // a trip out of the show's Settings that ended here
    s_mailFromSignal = false;
    Settings::signalActive(false);   // the desk is the screen now, not the show
#if defined(STICKS3)
    // FOB MODE takes desk mode's place on the StickS3: the main screen with
    // nothing on it but Squachy, the counters and the alerts. It keeps desk
    // mode's memory, so HOME, an alert's dismissal and a reboot come back to
    // it, and leaving it (BACK or HOME) forgets it.
    s_backToDesk = false;
    enterClear();
    if (state != AppState::CLEAR) return;      // the lock screen came first
    s_fob = true;
    uiClearSetFob(true);
    Settings::deskActive(true);
    return;
#endif
    Settings::deskActive(true);
    state = AppState::DESK;
    transitionStart = millis();
    uiDeskInit(*canvas);
}

#if SQW_GRID
// MODE: every mode on one page, with a picture each (ui_settings_grid.inc).
// BACK is the screen it was opened from, as it is for Settings.
static GridMode s_modesFrom = GridMode::NONE;
#if SQW_GUIDE
static void goHome();
static void enterGuide() {
    if (!Guide::open(millis())) { Theme::showToast("NO FIELD GUIDE", "It lives on the SD card", Theme::AMBER); goHome(); return; }
    state = AppState::GUIDE;
    transitionStart = millis() - TRANSITION_MS;      // no glitch: it draws only what changes, and that would stay
}
#endif
static void enterModes(GridMode from) {
#if SQW_GUIDE
    Guide::look();                                   // is there one on the card that is in just now
#endif
    s_modesFrom = from;
    s_settingsTrip = false;
    enterSettings();
    uiSettingsGridModes(from);
}
static void enterSignal();
static bool s_seriousTour = false;   // SERIOUS_ASK is showing its second page: where everything is
static void goMode(GridMode m, uint32_t now) {
#if SQW_GUIDE
    if (m == GridMode::GUIDE) { enterGuide(); return; }
#endif
    s_settingsFromSignal = false; s_backToDesk = false; s_backToSignal = false;
    // SQUACHY picked from her alley: the plain home screen, without her.
    if (m == GridMode::HOME && s_modesFrom == GridMode::HOME) Settings::leaveAlley();
#if SQW_SERIOUS
    const bool want = m == GridMode::SERIOUS || (Settings::serious() && m != GridMode::HOME);
    if (Settings::serious() != want) { Settings::setSerious(want); FramePush::relook(); FramePush::invalidate(); }
    if (want) {
        Settings::signalActive(false);
        if (m == GridMode::DESK) { enterDesk(); return; }
        Settings::setSeriousLog(m == GridMode::TERM);
        enterClear();
        if (!Settings::seriousToured() && state == AppState::CLEAR) { s_seriousTour = true; state = AppState::SERIOUS_ASK; transitionStart = millis(); lastTouch = now; }
        return;
    }
#endif
    if (Settings::boringMode() != (m == GridMode::TERM)) Settings::toggleBoringMode();
    if (m == GridMode::DESK) { enterDesk(); return; }
    if (m == GridMode::NEWS) { enterSignal(); return; }
    Settings::signalActive(false);
    enterClear();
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
#endif
// BACK along the bottom of a page behind Settings.
static bool pageBackHit(int x, int y) {
#if SQW_GRID
    return uiCardsHit(x, y) == UI_CARDS_BACK;
#else
    return Theme::pinnedBackHit(x, y, tft.width(), tft.height());
#endif
}
// Which way a - / + row was tapped.
static int stepSide(int x) {
#if SQW_GRID
    return uiCardsSide(x);
#else
    return x < tft.width() / 2 ? -1 : 1;
#endif
}
// Which page of Settings is up, for the slide and for whose finger it is.
static uint8_t settingsPlace() {
#if SQW_GRID
    return uiSettingsGridPlace();
#else
    return (uint8_t)uiSettingsCurrentPage();
#endif
}

// MODE from the show: the menu of modes; on the boards without it, the step
// after the show is TERMINAL MODE, on the main screen.
static void showToTerminal() {
#if SQW_GRID
    s_settingsFromSignal = true;
    enterModes(GridMode::NEWS);
#else
    Settings::signalActive(false);
    if (!Settings::boringMode()) Settings::toggleBoringMode();
    enterClear();
    Theme::showToast("TERMINAL MODE", "MODE again for desk", Theme::GREEN);
#endif
}

// SIGNAL MODE: the broadcast as a home screen (ui_signal.h). The second stop
// on MODE, after the main screen and before TERMINAL MODE.
static void enterSignal() {
    if (Settings::serious()) { Settings::signalActive(false); enterClear(); return; }   // no show in SERIOUS MODE
    s_backToSignal = false;
    s_logFromSignal = false;
    s_mailFromSignal = false;
#if defined(SQW_STEPPING_STONE)
    // The old two-slot build has no show (extra_script.py): MODE goes
    // straight back to the main screen, and a remembered show is forgotten.
    Settings::signalActive(false);
    enterClear();
    return;
#endif
    Settings::deskActive(false);
    Settings::signalActive(true);
    Squachy::newsTipDone();   // found it: no need to be told
    s_settingsFromSignal = false;
    Theme::releaseClockBackdrop();
    state = AppState::SIGNAL;
    transitionStart = millis();
#if !defined(SQW_STEPPING_STONE)
    uiSignalInit(*canvas);
#if defined(BOOT_SIGNAL)
    uiSignalSetIntroOk(showIntroOk());
#endif
#endif
}
#if defined(SQW_AD_LAB) || !defined(ESP32)
void simEnterSignal() { enterSignal(); }   // the Ad Lab in the browser emulator
#endif

#if defined(SENSE_CYD_APP)
// HUMAN SENSING: the CYD's own radio, borrowed from the detector while this
// screen is up (the sensing tick in loop(), include/sense_cyd.h).
static void enterSensing() {
    Theme::releaseBackgroundBuffers();   // sensing takes ~8.5 KB of its own
    state = AppState::SENSING;
    transitionStart = millis();
    uiSensingInit(*canvas);
}
#endif

static void enterDiagnostics() {
    state = AppState::DIAGNOSTICS;
    transitionStart = millis();
    OtaCore::refreshOther();    // reads flash: once on the way in, not per frame
    uiDiagnosticsInit(*canvas);
}

static void goHome();
static uint32_t s_settingsSay = 0;         // a message SETTINGS draws itself, until then
static void settingsSay(const char* head, const char* sub, uint32_t ms) {
    Theme::showToast(head, sub, Theme::CYAN, ms);
    s_settingsSay = millis() + ms;
}
// UPDATE NOW in the setup window was a yes: the page it leads to does not ask
// again. Forgotten if that update is canceled or fails.
static bool s_updateYes = false;
static void enterUpdate() {
    s_updateYes = false;
    if (OtaCore::underLauncher()) {        // the other slots are not ours to write (ota_core.h)
        settingsSay("USE LAUNCHER", "Restart and tap mid-screen", 6000);
        if (state != AppState::SETTINGS) goHome();
        return;
    }
    Theme::releaseClockBackdrop();   // the download wants every byte
    Theme::releaseBackgroundBuffers();
    state = AppState::UPDATE;
    transitionStart = millis();
    uiUpdateInit(*canvas);
}

#if SQUACH_MESH
// ---- the squad update -----------------------------------------------------
// A nudge heard on the mesh waits here until the main screen is showing,
// then becomes the countdown. Three minutes and it is forgotten: a nudge
// from a while ago is not something to act on when a menu finally closes.
static MeshTalk::NudgeIn s_nudge = {};
static bool              s_nudgePending = false;
static const uint32_t    NUDGE_HOLD_MS  = 180000;
static const uint16_t    NUDGE_COUNT_S  = 30;

// The update a nudge started, driven from the UPDATE state's tick in place
// of the taps the manual flow takes. The shared network is used once and
// wiped the moment it has been handed to the radio.
static struct {
    bool     active = false, connected = false, installed = false, haveCreds = false;
    uint32_t failAt = 0;
    char     ssid[MeshMsg::WIFI_SSID_MAX + 1] = "";
    char     pass[MeshMsg::WIFI_PASS_MAX + 1] = "";
} s_auto;

static void enterNudge() {
    state = AppState::NUDGE;
    transitionStart = millis();
    lastTouch = transitionStart;     // undims a sleeping screen, like an alert
    if (s_screenDimmed) { s_screenDimmed = false; applyBrightness(); }
    uiNudgeInit(*canvas, s_nudge.from, s_nudge.ver, NUDGE_COUNT_S, transitionStart);
}

static void enterBingo() {
    state = AppState::BINGO;
    transitionStart = millis();
    uiBingoInit(*canvas);
}

static void enterDex() {
    state = AppState::DEX;
    transitionStart = millis();
    uiDexInit(*canvas);
}

static void enterSquadUpdate() {
    state = AppState::SQUAD_UPDATE;
    transitionStart = millis();
    // The scan behind SHARE WIFI: which saved network is in this room. Mesh
    // keeps its radio through a WiFi scan (only an update takes that), so
    // the nudge can still go out while this is running.
    engine.startRawWifiScan();
    uiSquadUpdateInit(*canvas);
}

static void enterInvite() {
    state = AppState::INVITE;
    transitionStart = millis();
    lastTouch = transitionStart;
    if (s_screenDimmed) { s_screenDimmed = false; applyBrightness(); }
    uiInviteInit(*canvas);
}

// INVERT and ROT on the console -- see clock.cpp. Consumed in loop().
volatile bool g_consoleInvert = false;
volatile bool g_consoleAdc = false;     // ADC: the spare analog inputs, for finding a battery sense line
volatile bool g_consoleXyzzy = false;   // XYZZY: the TERMINAL background types the magic word now
volatile bool g_consoleClippy = false;    // CLIPPY: unlock C1iPPY, for the bench
volatile bool g_consoleToaster = false;   // TOASTER: unlock T0@$TY, for the bench
volatile bool g_consoleRing    = false;   // RING: ring the tracker heard most recently, for the bench
volatile bool g_consoleBall    = false;   // BALL: unlock the ball and chain as a pet, for the bench
volatile bool g_consoleMeaty = false;   // MEATY: unlock him, for the bench
volatile bool g_consoleAlley = false;   // ALLEY: earn ALLEY CAT and choose her, for the bench
volatile bool g_consolePet     = false;   // PET: the next earned pet, as the Settings row would
volatile bool g_consoleJail = false;      // JAIL: the arrest, for the bench
volatile bool g_consoleFree = false;      // FREE: time served, now
volatile uint8_t g_consoleHello = 0;      // 1 HELLO, 2 CRASH
volatile uint8_t g_consoleHeadsUp = 0;   // HEADSUP n: tell the squad about a made-up catch of type n, for the bench
volatile bool g_consoleLegend = false;  // LEGEND: wear the Legend look (and its aura) until the next boot, or take it off
volatile bool g_consoleOutfitSet = false;  // OUTFIT n: wear costume n until the next boot, for timing it; -1 takes it off
volatile int8_t g_consoleOutfit = -1;
volatile bool g_consoleAura = false;  // AURA: the APPEARANCE page's AURA row, LIT or OUT, from the console
volatile bool g_consoleStar = false;  // SQUACHY 3D: that page's SQUACHY row, drawn or 3D
volatile bool g_consolePins = false;    // PINS: digital levels, for finding a button
volatile bool g_consoleI2c = false;     // I2C: a scan of the touch bus
volatile bool g_consoleRotate = false;
// A rotation the board's own motion sensor asked for (nmtechAutoRotate()),
// taken by the rotate button's handler in loop(); -1 for none.
static int8_t s_autoRotateTo = -1;
#if defined(NMTECH28)
// Auto-rotate: the screen follows the way the board is held. Gravity from
// the QMI8658 (Shake::gravity()) on its own axes; for each rotation, the
// chip axis that points down when that rotation's picture is upright
// (1 = +x, 2 = +y, -1 = -x, -2 = -y). Measured on the bench (2026-12-12):
// landscape with the USB-C on the left, rotation 1, is -x; each quarter turn
// clockwise from there gave +y, +x, -y. Flat, gravity is -z.
static const int8_t NMTECH_DOWN_AXIS[4] = { 2, -1, -2, 1 };
// Held at least this far from flat (|z| under it, in mg; 700 is about 45
// degrees), the axis pointing down by this much and clearly more than the
// other, for this long, before it turns. Flat on a table it keeps the way
// it was.
static const int16_t  AUTOROT_FLAT_MG   = 700;
static const int16_t  AUTOROT_DOWN_MG   = 600;
static const uint32_t AUTOROT_STEADY_MS = 600;
static void nmtechAutoRotate(uint32_t now, bool touching) {
    static int8_t   cand = -1;
    static uint32_t candSince = 0;
    int16_t x, y, z;
    if (!Shake::gravity(x, y, z)) return;
    const int16_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, az = z < 0 ? -z : z;
    int8_t down = 0;
    if (az < AUTOROT_FLAT_MG) {
        if (ax >= AUTOROT_DOWN_MG && ax > ay + ay / 2) down = x > 0 ? 1 : -1;
        else if (ay >= AUTOROT_DOWN_MG && ay > ax + ax / 2) down = y > 0 ? 2 : -2;
    }
    int8_t want = -1;
    for (int8_t r = 0; r < 4; r++) if (down && NMTECH_DOWN_AXIS[r] == down) want = r;
    if (want != cand) { cand = want; candSince = now; return; }
    if (want < 0 || want == (int8_t)screenRotation || now - candSince < AUTOROT_STEADY_MS) return;
    // Only where the rotate button works, and never mid-touch or mid-carry.
    const bool rotatable = state == AppState::CLEAR || state == AppState::LOG ||
                           state == AppState::SETTINGS || state == AppState::OUTFIT ||
                           state == AppState::RAWSCAN || state == AppState::DETECTION_FILTER ||
                           state == AppState::IGNORE_LIST || state == AppState::DESK ||
                           state == AppState::CRYPTID_GUIDE;
    if (!rotatable || touching || s_screenDimmed || Settings::rotationLocked() || Squachy::isHeld()) return;
    s_autoRotateTo = want;
    candSince = now;   // once per steady spell
}
#endif
volatile bool g_consoleWatchTest = false; // WATCHTEST: watch the newest Bluetooth device, fire its alert
volatile bool g_consoleRadioTest = false; // RADIO TEST: cycle even on the cable with the screen on (bench)
volatile int8_t g_consoleSound = -1;      // SOUND n: play sound n on the speaker; 20/21 flip the amp pin (Freenove S3)
volatile int8_t g_consoleLoraSet = -1;   // LORASET [DET|HOME]: LORA SETTINGS from the bench (the T-Deck)
volatile bool g_consoleScreen  = false;   // SCREEN: say why the screen is dark, and light it (the BOOT-button boards)
volatile bool g_consoleBatt    = false;   // BATT: one reading, now
volatile bool g_consoleBattLog = false;   // BATTLOG: every sample kept, newest first
volatile bool g_consoleHeal = false;  // RADIO HEAL: take the self-heal path now, as if deaf (watch)
volatile bool g_consoleXtal = false;   // XTAL: CLOCK CHECK from the console (watch)
volatile bool g_consoleMotion = false; // MOTION: the motion sensor's reading and verdict (watch)
volatile bool g_consoleBuzz = false;  // BUZZ: play the alert pattern now and report the driver (watch)
volatile bool g_consoleRtc = false;   // RTC: read the clock chip (watch)
volatile bool g_consolePmu = false;   // PMU: dump the power chip's registers (watch)
volatile uint8_t g_consoleGps = 0;    // GPS, WARDRIVE and WIGLE commands: the S3 Plus's GNSS (watch)
volatile int32_t g_consoleFakeLat7 = 0, g_consoleFakeLon7 = 0;   // GPS FAKE lat lon

#ifdef BENCH_TOOLS
// UPDATE NOW and UPDATE STOP on the console, for the bench: the unattended
// version of the update the squad nudge does, and of the CANCEL button.
// Bench builds only.
volatile bool g_benchUpdateNow  = false;
volatile bool g_benchUpdateStop = false;
#endif

// Why OtaWifi::begin() said no. It refuses while the board is locked, and
// also while a cancelled attempt's task is still unwinding the request it was
// waiting on -- a second or two, and nothing the owner did wrong.
static const char* updateRefusedWhy() {
    return Security::locked() ? "Unlock the board first" : "Try again in a moment";
}

static void startNudgedUpdate() {
    s_auto = {};
    if (!OtaWifi::hasSaved())
        s_auto.haveCreds = MeshTalk::takeNudgeWifi(s_nudge, s_auto.ssid, s_auto.pass);
    if (!OtaWifi::hasSaved() && !s_auto.haveCreds) {
        Theme::showToast("NO WIFI TO USE", "Do one WiFi update by hand first", Theme::AMBER);
        enterClear();
        return;
    }
    enterUpdate();
    if (!beginWifiUpdate()) {
        memset(s_auto.pass, 0, sizeof s_auto.pass);
        Theme::showToast("CAN'T START UPDATE", nullptr, Theme::AMBER);
        enterClear();
        return;
    }
    s_auto.active = true;
    Serial.printf("[nudge] updating on %s's word, network %s\n", s_nudge.from,
                  OtaWifi::hasSaved() ? "saved" : "shared");
}

#if SQW_MOVE
// The stepping stone (the old classic layout, ota_move.h): the first time it
// confirms after an install, the update screen opens on its own at MOVE +
// UPDATE, so a board moves to the roomier layout in the same sitting instead
// of on the next visit. The owner still taps MOVE + UPDATE (the warning).
// No saved WiFi, no updater on the site, or no WiFi at all: back to work.
static struct { bool active = false, connected = false; uint32_t failAt = 0; } s_moveOffer;
static void moveOfferStart() {
    if (!OtaMove::can() || !OtaWifi::hasSaved() || Security::locked() || state == AppState::UPDATE) return;
    enterUpdate();
    if (!beginWifiUpdate()) { enterClear(); return; }
    s_moveOffer = {};
    s_moveOffer.active = true;
    Serial.println("[move] the stepping stone is in: opening MOVE + UPDATE");
}
static void moveOfferTick(uint32_t now) {
    if (!s_moveOffer.active) return;
    const OtaWifi::State ws = OtaWifi::state();
    if (ws == OtaWifi::State::PICK && !s_moveOffer.connected) {
        s_moveOffer.connected = true;
        OtaWifi::connectSaved();
    } else if (ws == OtaWifi::State::READY) {
        s_moveOffer.active = false;   // READY with the move: the screen stays up for the tap
        if (!OtaWifi::moving()) { Serial.println("[move] the site has no updater: back to work"); if (!OtaWifi::end()) { engine.stopUpdateRadio(); enterClear(); } }
    } else if (ws == OtaWifi::State::FAILED) {
        if (!s_moveOffer.failAt) s_moveOffer.failAt = now;
        else if (now - s_moveOffer.failAt > 60000) {
            s_moveOffer.active = false;
            if (!OtaWifi::end()) { engine.stopUpdateRadio(); enterClear(); }
            else uiUpdateInit(*canvas);
        }
    } else if (ws == OtaWifi::State::OFF && !OtaCore::restartPending()) {
        s_moveOffer.active = false;   // somebody tapped CANCEL
    }
}
#endif

// The taps the manual flow would make, made by the tick instead.
static void autoUpdateTick(uint32_t now) {
    if (!s_auto.active) return;
    const OtaWifi::State ws = OtaWifi::state();
    if (ws == OtaWifi::State::PICK && !s_auto.connected) {
        s_auto.connected = true;
        if (OtaWifi::hasSaved()) OtaWifi::connectSaved();
        else                     OtaWifi::connect(s_auto.ssid, s_auto.pass, false);
        memset(s_auto.pass, 0, sizeof s_auto.pass);
    } else if (ws == OtaWifi::State::READY && !s_auto.installed) {
        s_auto.installed = true;
        if (OtaWifi::upToDate()) {
            // The nudge said newer; the site disagrees. Nothing to do, and
            // Bluetooth is already gone, so this restarts the board.
            s_auto.active = false;
            if (!OtaWifi::end()) { engine.stopUpdateRadio(); enterClear(); }
        } else if (OtaWifi::moving() && strcmp(s_nudge.from, "the bench") != 0) {
            // This update also moves the board to the roomier layout
            // (ota_move.h). That has one moment where a power cut costs a USB
            // reinstall, so a person reads the warning and taps it: the READY
            // screen stays up with MOVE + UPDATE instead of installing itself.
            s_auto.active = false;
        } else {
            MeshTalk::markNudged();
            lendFrameToDownload();
            OtaWifi::install();
        }
    } else if (ws == OtaWifi::State::FAILED) {
        // On screen for a minute, then back to work on the old version.
        if (!s_auto.failAt) s_auto.failAt = now;
        else if (now - s_auto.failAt > 60000) {
            s_auto.active = false;
            if (!OtaWifi::end()) { engine.stopUpdateRadio(); enterClear(); }
            else uiUpdateInit(*canvas);
        }
    } else if (ws == OtaWifi::State::OFF && !OtaCore::restartPending()) {
        s_auto.active = false;      // somebody tapped CANCEL
    }
}
#endif

// The frame buffer, handed back: 77 KB at 320x240, the biggest single
// allocation on the heap. The duress wipe does it because the board is
// about to restart and the copying the wipe does ran the heap dry without
// it. Afterwards the screens draw straight to the panel, the fallback a
// failed rotate already uses.
static void releaseFrameBuffer(const char* who) {
#if !defined(CYD35)
    if (!frameBufferOk) return;
    FramePush::asyncWait();                   // the push task may still be reading it
    frame.deleteSprite();
    frameBufferOk = false;
    canvas = &tft;
    tft.fillScreen(Theme::BG);
    Serial.printf("[%s] frame buffer released: largest block %lu\n", who,
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
#else
    (void)who;
#endif
}

// A WiFi download lends it out too. The buffer went back to being kept
// through updates in v1.12.0, once plain HTTP had done away with the one
// 17 KB block TLS wanted -- but it is not one block the download needs, it
// is room: the WiFi driver and the TCP stack take every packet out of the
// heap, and by v1.19.0 the board had 18 KB free and a 6 KB largest block
// the moment the download began. The first 16-30 KB arrived, then nothing
// could be received, and the connection closed. So the buffer is lent from
// INSTALL until the board is back on an ordinary screen; the update screen
// already knows how to draw without it. A successful update restarts; a
// failed or cancelled one gets the buffer back on its way out, or, if the
// heap will not give a 77 KB block again, draws unbuffered until a restart
// (the same fallback a failed rotate takes).
static bool s_frameLent = false;
static void lendFrameToDownload() {
    if (!frameBufferOk) return;
#if defined(ESP32)
    // Not on a board with PSRAM. There the internal heap has 80-110 KB to
    // spare during a download, and the frame is often in PSRAM anyway, so
    // lending it frees nothing the download wants. Worse, the QSPI/RGB
    // panels (the Freenove 3.5in above all) cannot be drawn straight to
    // through TFT_eSPI: the update screen came out as noise (#136).
    if (psramFound()) return;
#endif
    releaseFrameBuffer("ota");
    s_frameLent = true;
}
static void restoreFrameBuffer() {
    if (!s_frameLent) return;
    s_frameLent = false;
#if !defined(CYD35)
    if (frameBufferOk) return;
    frame.setColorDepth(8);
#if SQW_FRAME_FORCE_INTERNAL
    heap_caps_malloc_extmem_enable(1u << 20);   // back into internal RAM, see setup()
#endif
    bool back = frame.createSprite(tft.width(), tft.height());
#if defined(ESP32)
    if (!back) back = frame.createStretched(tft.width(), tft.height());
#endif
#if SQW_FRAME_FORCE_INTERNAL
    heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
#endif
    if (back) {
        frame.setTextSize(1);
        frameBufferOk = true;
        canvas = &frame;
        Serial.println("[ota] frame buffer back");
    } else {
        Serial.printf("[ota] no frame buffer (largest %lu): unbuffered until restart\n",
                      (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
#endif
}

// The console's FAST film copy (THEATER PUT, art_packs.cpp) borrows the
// frame the same way: on a plain CYD it is the only room for a receive
// buffer bigger than 256 bytes.
void consoleLendFrame() { lendFrameToDownload(); }
bool consoleRestoreFrame() { restoreFrameBuffer(); return frameBufferOk; }

// Every WiFi update starts here. The buffer is lent from the start now, not
// at INSTALL: on the soak board with ALLEY CAT out (2026-12-05) the join
// itself ran the heap down to 15.7 KB free and a 2.3 KB largest block, the
// access point's handshake starved (drop reasons 200 then 202) and the
// screen blamed the password. The art packs come down before INSTALL too,
// and want the same room the firmware does.
static bool beginWifiUpdate() {
    lendFrameToDownload();
    engine.startUpdateRadio();
    engine.wifiRoom(true);
    if (OtaWifi::begin()) return true;
    engine.stopUpdateRadio();
    restoreFrameBuffer();
    return false;
}

static void enterWifiPass(const char* ssid) {
    state = AppState::WIFI_PASS;
    transitionStart = millis();
    uiWifiPassInit(*canvas, ssid);
}

// WIFI NETWORKS, and the scan it adds from. The password keyboard is the
// update flow's; this flag says whose turn it is when it comes back.
static bool s_passForNets = false;
// The screen this board lives on: the desk for a board on a desk, the main
// screen for every other one. Where anything that took the screen over goes
// when it is done -- the update window, and BINGO's OK.
static void goHome() {
    if (Settings::signalWanted())    enterSignal();
    else if (Settings::deskWanted()) enterDesk();
    else                             enterClear();
}

// The corner buttons (gear, rotate, padlock) take a 55x50 box round a 28x20
// glyph, and they are checked before any screen sees the touch -- so the
// Settings scroll bar's up arrow rotated the screen, the first Settings row
// left Settings, and the outer counter tiles on the home screen opened
// Settings or spun the panel. On the glyph itself (and a few px round it)
// the button always wins; off it, a touch on something the screen drew is
// that thing's. On a screen other than home and the desk, the box stops at
// the title band, where every list starts.
// Tap twice to remove. The first tap on a REMOVE says what a second tap will
// do; a second on the same thing within ARM_TWICE_MS does it. Anything else in
// between starts over. MY ALERTS' REMOVE sat beside BACK and moved the
// selection to the next entry, so a few quick taps emptied the list.
static const uint32_t ARM_TWICE_MS = 3000;
static bool armTwice(uint32_t key, uint32_t now, const char* head) {
    static uint32_t armedKey = 0, armedAt = 0;
    if (armedAt && key == armedKey && now - armedAt < ARM_TWICE_MS) {
        armedAt = 0;
        return true;
    }
    armedKey = key;
    armedAt = now ? now : 1;
    Theme::showToast(head, "Tap again to remove it", Theme::AMBER, ARM_TWICE_MS);
    return false;
}

// ---- UNDO for the three removals ------------------------------------------------------
// A saved WiFi network, a MY ALERT or an ignored device goes at once, and the
// UNDO strip (Theme::showUndo) holds what it was for six seconds. This is the
// strip's button: it puts the thing back through the same call that added it.
enum class UndoKind : uint8_t { NONE, WIFI, ALERT, IGNORE, WATCH };
static UndoKind      s_undoKind = UndoKind::NONE;
static char          s_undoA[65] = {0}, s_undoB[65] = {0};   // ssid + password, or pattern + label
static uint8_t       s_undoMac[6] = {0};
static DetectionType s_undoType = DetectionType::UNKNOWN;
static void undoRemoval() {
    switch (s_undoKind) {
        case UndoKind::WIFI:
            if (OtaWifi::saveNetwork(s_undoA, s_undoB)) {
                uiWifiNetsSelect(OtaWifi::savedCount() - 1);
                Theme::showToast("PUT BACK", s_undoA, Theme::CYAN);
            } else Theme::showToast("COULD NOT PUT IT BACK", "The list is full", Theme::AMBER);
            break;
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
#if SQW_GRID
    return state == AppState::SETTINGS || state == AppState::POWER_SAVER || state == AppState::SECURITY ||
           state == AppState::DETECTION_FILTER || state == AppState::STATUS_LIGHT || state == AppState::MESH_MENU;
#else
    return false;
#endif
}
static bool cornerClaimed(int x, int y) {
    const int w = tft.width();
#if SQW_GRID
    if (cardsUp() && state != AppState::SETTINGS) return true;            // a title strip, with no corner buttons on it
#endif
    if (state == AppState::DIAGNOSTICS) return true;
    const int glyphH = Theme::TITLE_ICON_BAND_H + 4;
    if (y < glyphH && (x < Theme::TITLE_ICON_W + 4 || x >= Theme::titleBarRightIconsX(w) - 4)) return false;
    if (cardsUp() && y >= Theme::TITLE_ICON_BAND_H + 2) return true;      // the first row of buttons starts there
    if (state == AppState::SETTINGS && uiSettingsBarPart(tft, x, y, w, tft.height())) return true;
    if (state == AppState::CLEAR) {
        DetectionType col;
        if (uiClearCounterHit(x, y, col)) return true;
    }
    if (state != AppState::CLEAR && state != AppState::DESK && y >= Theme::TITLE_ICON_BAND_H + 10) return true;
    return false;
}
static void enterSysProps() {
    state = AppState::SYS_PROPS;
    transitionStart = millis();
    uiSysPropsInit(*canvas);
}

static void enterWifiNets() {
    state = AppState::WIFI_NETS;
    transitionStart = millis();
    uiWifiNetsInit(*canvas);
}
#if SQW_LOG_SHARE
// SHARE LOGS, from the WIFI page. Detection is paused first, as for an update,
// and a board short of memory lends its frame the same way; loop() puts both
// back whenever the share ends, by STOP, a timeout or the lock.
static bool s_logShareOn = false;
static void enterLogShare() {
    lendFrameToDownload();
    engine.startUpdateRadio();
    if (!LogShare::begin(millis())) {
        engine.stopUpdateRadio();
        restoreFrameBuffer();
        Theme::showToast("CAN'T SHARE", LogShare::whyNot(), Theme::AMBER);
        return;
    }
    s_logShareOn = true;
    state = AppState::LOG_SHARE;
    transitionStart = millis();
    uiLogShareInit(*canvas);
}
#endif
// MY ALERTS, and the two trips to the keyboard it makes: the pattern, then
// its label (or a new label for one already saved). The keyboard is the
// WiFi password one in its plain-text mode; this says what it is typing for.
enum class AlertTyping : uint8_t { NONE, PATTERN, LABEL_NEW, RELABEL, WATCH_NAME, SAY_HI, WATCH_MAC, WATCH_NEW };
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
    if (state != AppState::WIFI_PASS) s_watchFromHome = state == AppState::CLEAR;
    state = AppState::WATCH_LIST;
    transitionStart = millis();
    uiWatchListInit(*canvas);
}
static void enterAlertKeyboard(AlertTyping what, const char* prompt, const char* subject, const char* initial,
                               uint8_t maxLen, bool allowEmpty) {
    s_alertTyping = what;
    state = AppState::WIFI_PASS;
    transitionStart = millis();
    uiWifiPassInitText(*canvas, prompt, subject, initial, maxLen, allowEmpty, false,
                       what != AlertTyping::PATTERN && what != AlertTyping::WATCH_MAC);
}
// SAY HI, from a Pwnagotchi's card: the page, and where BACK goes from it.
static AppState s_hiBack = AppState::CLEAR;
static void enterSayHi() {
    s_hiBack = s_alertByHand ? (s_cardFromTerminal ? AppState::CLEAR : AppState::LOG) : s_cardReturn;
    if (s_cardFromRawScan || s_cardReturn == AppState::RAWSCAN) {   // a scan has the radio: this ends it, as HUNT does
        engine.stopRawScan();
        s_hiBack = AppState::CLEAR;
    }
    if (!s_alertByHand && !s_alertFromStrip) squachyCatch(lastAlertType, s_alertMac, lastAlertHits, lastAlertRssi, lastAlertConf);
    s_alertByHand = s_cardFromRawScan = s_cardFromTerminal = false;
    s_cardReturn = AppState::CLEAR;
    SayHi::target(s_alertMac, privName(s_alertName));
    uiSayHiOpen();
    state = AppState::SAY_HI;
    transitionStart = millis();
}
static void leaveSayHi() {
    SayHi::stop();
    if (nextQueued()) return;
    s_cardReturn = s_hiBack;
    if (!cardReturn()) enterClear();
}
static void sayHiNow(const char* text) {
    if (SayHi::start(text, millis())) Serial.println("[sayhi] sending");
}
// The keyboard came back from one of MY ALERTS' trips with OK or BACK.
static void myAlertsTyped(WifiPassResult r) {
    const AlertTyping what = s_alertTyping;
    s_alertTyping = AlertTyping::NONE;
    char text[MyAlerts::PAT_MAX + 1];
    snprintf(text, sizeof text, "%s", uiWifiPassText());
    uiWifiPassClear();
    if (what == AlertTyping::SAY_HI) {
        state = AppState::SAY_HI;
        transitionStart = millis();
        if (r == WifiPassResult::OK) sayHiNow(text);
        return;
    }
    if (what == AlertTyping::WATCH_NAME) {
        // By address: a tag can move up the list, or off it, while its name is typed.
        const int i = WatchList::find(s_watchNameMac, s_watchNameBle);
        if (r == WifiPassResult::OK && i >= 0) {
            WatchList::rename((uint8_t)i, text);
            Theme::showToast("NAMED", text, Theme::CYAN);
        }
        enterWatchList();
        return;
    }
    // ADD on the WATCH LIST: an address, then a name for it.
    if (what == AlertTyping::WATCH_MAC) {
        if (r != WifiPassResult::OK) { enterWatchList(); return; }
        if (!WatchList::parseMac(text, s_watchNameMac)) {
            Theme::showToast("NOT AN ADDRESS", "Twelve of 0-9 and A-F", Theme::AMBER);
            enterAlertKeyboard(AlertTyping::WATCH_MAC, "ADDRESS, COLONS OPTIONAL", "LIKE A4C138112233", text, 17, false);
            return;
        }
        enterAlertKeyboard(AlertTyping::WATCH_NEW, "NAME FOR", text, "", WatchList::LABEL_MAX, true);
        return;
    }
    if (what == AlertTyping::WATCH_NEW) {
        if (r == WifiPassResult::OK) {
            char last[16];
            snprintf(last, sizeof last, "Device %02X:%02X", s_watchNameMac[4], s_watchNameMac[5]);
            const int i = WatchList::addTyped(s_watchNameMac, text[0] ? text : last);
            if (i >= 0 && text[0]) WatchList::rename((uint8_t)i, text);
            if (i >= 0) Theme::showToast("WATCHING", "You will hear when it turns up", Theme::CYAN);
            else        Theme::showToast("LIST FULL", "Remove one first", Theme::AMBER);
        } else Theme::showToast("NOT ADDED", nullptr, Theme::AMBER);
        enterWatchList();
        return;
    }
    if (r == WifiPassResult::BACK) {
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

static void enterWifiAdd() {
#if SENSE_ARENA
    senseArenaLeave();
#endif
    state = AppState::WIFI_ADD;
    transitionStart = millis();
    engine.startRawWifiScan();
    uiWifiAddInit(*canvas);
}

// HUNT and the message screen can be opened from SQUAD; BACK goes back there.
static bool s_huntFromSquad = false;
static bool s_composeFromSquad = false;
static void enterHunt() {
    s_huntFromSquad = state == AppState::SQUAD;
    state = AppState::HUNT;
    transitionStart = millis();
    uiHuntInit(*canvas);
}

// true when reached via the first-boot flow (DONE -> CLEAR, straight
// into the normal onboarding overlay if this is also a first boot),
// false when reached later via Settings' "CHECK COLORS" row
// (DONE -> back to SETTINGS, matching OUTFIT's same back-to-where-you-
// came-from feel).
static bool s_colorCheckFromSettings = false;

static void enterColorCheck(bool fromSettings) {
    state = AppState::COLOR_CHECK;
    transitionStart = millis();
    s_colorCheckFromSettings = fromSettings;
    uiColorCheckInit(*canvas);
}

static void enterDiary() {
    state = AppState::DIARY;
    transitionStart = millis();
    uiDiaryInit(*canvas);
}

static void enterOutfit() {
    state = AppState::OUTFIT;
    transitionStart = millis();
    uiOutfitInit(*canvas);
}

static void enterIgnoreList() {
    state = AppState::IGNORE_LIST;
    transitionStart = millis();
    uiIgnoreListInit(*canvas);
}

#if SQUACH_MESH
static void enterMeshPhrase() {
    state = AppState::MESH_PHRASE;
    transitionStart = millis();
    uiMeshPhraseInit(*canvas);
}

static void enterMeshCompose() {
    // The keyboard coming back is not a new opening: keep where it came from.
    if (state != AppState::PHONE) s_composeFromSquad = state == AppState::SQUAD;
    state = AppState::MESH_COMPOSE;
    transitionStart = millis();
    uiMeshComposeInit(*canvas);
}

// `back`: from a chat or a hunt started there: the same list, and the same one.
static void enterSquad(bool roster = false, bool back = false) {
    state = AppState::SQUAD;
    transitionStart = millis();
    uiSquadInit(*canvas, back ? uiSquadRosterMode() : roster, back);
}

static void enterMeshWarn() {
    state = AppState::MESH_WARN;
    transitionStart = millis();
    uiMeshWarnInit(*canvas);
}

static void enterMeshMenu() {
    state = AppState::MESH_MENU;
    transitionStart = millis();
    uiMeshMenuInit(*canvas);
}

static void enterPhone() {
    state = AppState::PHONE;
    transitionStart = millis();
    uiPhoneInit(*canvas);
}

// The same payphone, typing a SquachMesh message instead of a name.
static void enterPhoneMessage(const char* text) {
    state = AppState::PHONE;
    transitionStart = millis();
    uiPhoneInitMessage(*canvas, text);
}
#endif

static void enterDetFilter(bool keepScroll = false) {
    state = AppState::DETECTION_FILTER;
    transitionStart = millis();
    uiDetFilterInit(*canvas, keepScroll);
}

#if SQW_SERIOUS
#if !SQW_GRID
static bool s_seriousTour = false;   // SERIOUS_ASK is showing its second page: where everything is
#endif
#endif
static void enterBeaconWarn() {
    state = AppState::BEACON_WARN;
    transitionStart = millis();
    uiBeaconWarnInit(*canvas);
}

// ---- the PIN lock ------------------------------------------------------------
// SECURITY is the menu; PIN_ENTRY is the payphone asking for a PIN on its
// behalf, with BACK; LOCKED is the payphone as the lock screen, without.
enum class PinFlow : uint8_t { SET_NEW, SET_AGAIN, OFF_VERIFY, CHANGE_CUR, CHANGE_NEW, CHANGE_AGAIN,
                               DURESS_CUR, DURESS_NEW, DURESS_AGAIN, DURESS_OFF };
static PinFlow s_pinFlow = PinFlow::SET_NEW;
static char    s_pinFirst[9]  = "";   // the first entry of a confirm-by-repeating pair
static char    s_pinPromptBuf[28] = "";

static void enterSecurity() {
    state = AppState::SECURITY;
    transitionStart = millis();
    uiSecurityInit(*canvas);
}

static const char* pinFlowPrompt(PinFlow f) {
    switch (f) {
        case PinFlow::SET_NEW:
            snprintf(s_pinPromptBuf, sizeof s_pinPromptBuf, "NEW %u-DIGIT PIN", (unsigned)Security::pinLength());
            return s_pinPromptBuf;
        case PinFlow::SET_AGAIN:
        case PinFlow::CHANGE_AGAIN:
        case PinFlow::DURESS_AGAIN: return "AGAIN TO CONFIRM";
        case PinFlow::CHANGE_NEW:   return "NEW PIN";
        case PinFlow::DURESS_NEW:   return "DURESS PIN";
        default:                    return "CURRENT PIN";
    }
}

static void startPinFlow(PinFlow f, const char* prompt = nullptr) {
    s_pinFlow = f;
    state = AppState::PIN_ENTRY;
    transitionStart = millis();
    uiPhoneInitPin(*canvas, Security::pinLength(), prompt ? prompt : pinFlowPrompt(f), true);
}

// Where the lock found the user, so the right PIN puts them back there rather
// than on the home screen: Settings (the page they were on), or the LOG.
static AppState s_lockedFrom = AppState::CLEAR;
static bool     s_lockedInSettingsTrip = false;
static void enterLocked() {
#if SENSE_ARENA
    senseArenaLeave();
#endif
    // An alert shown over the lock screen comes back here when it closes;
    // that is not where the user was.
    if (state != AppState::LOCKED && state != AppState::ALERT && state != AppState::WATCH_ALERT) {
        s_lockedFrom = state;
        s_lockedInSettingsTrip = s_settingsTrip;
    }
    Settings::deskActive(false);
    state = AppState::LOCKED;
    transitionStart = millis();
    s_scanPickerOpen = false;
    uiPhoneInitPin(*canvas, Security::pinLength(), "LOCKED", false);
    uiPhonePinAllowForgot(true);
}

#if HAVE_NVS_ERASE
// The NVS erase that actually erases. Deleting a key only marks its entry
// erased -- the bytes sit in flash until that page is reused, and a USB cable
// can read them -- so the secrets are removed by erasing the WHOLE store and
// writing everything worth keeping back. Everything is kept except the two
// namespaces that hold secrets: the message phrase and key, and the ignore
// list. Settings, calibration, outfits, stats, the PIN itself: all restored.
struct KeptEntry {
    std::string ns, key;
    nvs_type_t  type;
    uint64_t    num;
    std::vector<uint8_t> bytes;
};

// The walk itself, either side of the IDF 4 -> IDF 5 change: nvs_walk.h.
static bool secretNamespace(const char* ns) {
    // "otawifi" is the saved WiFi password for firmware updates. "loradm" is
    // the LoRa DM private keys and the keys and names of the nodes talked
    // to, "loranames" the names heard on LoRa, and "regulars" the addresses
    // seen on several days: who this board has been near, which is what a
    // duress wipe is for.
    // "myalerts" is the WiFi names the owner asked to be warned about, which
    // says what they are watching for.
    // "nvs.net80211" is the WiFi library's own copy of the last network it
    // joined, password and all, which it writes without being asked; "sqwupd"
    // is an update's, on its way to the updater.
    return !strcmp(ns, "meshtalk") || !strcmp(ns, "ignore") || !strcmp(ns, "otawifi") ||
           !strcmp(ns, "nvs.net80211") || !strcmp(ns, "sqwupd") ||
           !strcmp(ns, "loradm") || !strcmp(ns, "loranames") || !strcmp(ns, "regulars") ||
           !strcmp(ns, "myalerts") ||
           // What they keep an eye on, and where NEWSROOM and SPECTRUM were left.
           !strcmp(ns, "watch") || !strcmp(ns, "htpshow") || !strcmp(ns, "sqspec");
}

static void physicalNvsWipe() {
    std::vector<KeptEntry> kept;
    // Grown once, up front. Grown by doubling as entries arrived, the last
    // step asked for more than the heap had left and the board panicked
    // between the erase and the restart -- with the secrets already gone,
    // which is the one part that mattered, but as a crash, not a quiet reboot.
    kept.reserve(128);
    Serial.printf("[wipe] keeping settings: heap %lu\n", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    nvs_iterator_t it = sqwNvsEntryFind(NVS_DEFAULT_PART_NAME, NULL, NVS_TYPE_ANY);
    while (it) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        nvs_handle_t h;
        if (!secretNamespace(info.namespace_name) &&
            !(!strcmp(info.namespace_name, "squachy") && !strcmp(info.key, "treat")) &&   // the days the owner was here
            nvs_open(info.namespace_name, NVS_READONLY, &h) == ESP_OK) {
            KeptEntry e;
            e.ns = info.namespace_name; e.key = info.key; e.type = info.type; e.num = 0;
            bool ok = true;
            switch (info.type) {
                case NVS_TYPE_U8:  { uint8_t  v; ok = nvs_get_u8 (h, info.key, &v) == ESP_OK; e.num = v; break; }
                case NVS_TYPE_I8:  { int8_t   v; ok = nvs_get_i8 (h, info.key, &v) == ESP_OK; e.num = (uint64_t)(int64_t)v; break; }
                case NVS_TYPE_U16: { uint16_t v; ok = nvs_get_u16(h, info.key, &v) == ESP_OK; e.num = v; break; }
                case NVS_TYPE_I16: { int16_t  v; ok = nvs_get_i16(h, info.key, &v) == ESP_OK; e.num = (uint64_t)(int64_t)v; break; }
                case NVS_TYPE_U32: { uint32_t v; ok = nvs_get_u32(h, info.key, &v) == ESP_OK; e.num = v; break; }
                case NVS_TYPE_I32: { int32_t  v; ok = nvs_get_i32(h, info.key, &v) == ESP_OK; e.num = (uint64_t)(int64_t)v; break; }
                case NVS_TYPE_U64: { uint64_t v; ok = nvs_get_u64(h, info.key, &v) == ESP_OK; e.num = v; break; }
                case NVS_TYPE_I64: { int64_t  v; ok = nvs_get_i64(h, info.key, &v) == ESP_OK; e.num = (uint64_t)v; break; }
                case NVS_TYPE_STR: {
                    size_t n = 0;
                    ok = nvs_get_str(h, info.key, nullptr, &n) == ESP_OK;
                    if (ok) { e.bytes.resize(n); ok = nvs_get_str(h, info.key, (char*)e.bytes.data(), &n) == ESP_OK; }
                    break;
                }
                case NVS_TYPE_BLOB: {
                    size_t n = 0;
                    ok = nvs_get_blob(h, info.key, nullptr, &n) == ESP_OK;
                    if (ok) { e.bytes.resize(n); ok = nvs_get_blob(h, info.key, e.bytes.data(), &n) == ESP_OK; }
                    break;
                }
                default: ok = false; break;
            }
            nvs_close(h);
            if (ok) kept.push_back(std::move(e));
        }
        it = sqwNvsEntryNext(it);
    }
    nvs_release_iterator(it);
    Serial.printf("[wipe] %u entries kept, heap %lu; erasing\n", (unsigned)kept.size(), (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    serialFlush();

    nvs_flash_erase();       // de-initialises, then erases every page
    nvs_flash_init();

    for (const KeptEntry& e : kept) {
        nvs_handle_t h;
        if (nvs_open(e.ns.c_str(), NVS_READWRITE, &h) != ESP_OK) continue;
        const char* k = e.key.c_str();
        switch (e.type) {
            case NVS_TYPE_U8:   nvs_set_u8 (h, k, (uint8_t)e.num);  break;
            case NVS_TYPE_I8:   nvs_set_i8 (h, k, (int8_t)e.num);   break;
            case NVS_TYPE_U16:  nvs_set_u16(h, k, (uint16_t)e.num); break;
            case NVS_TYPE_I16:  nvs_set_i16(h, k, (int16_t)e.num);  break;
            case NVS_TYPE_U32:  nvs_set_u32(h, k, (uint32_t)e.num); break;
            case NVS_TYPE_I32:  nvs_set_i32(h, k, (int32_t)e.num);  break;
            case NVS_TYPE_U64:  nvs_set_u64(h, k, e.num);           break;
            case NVS_TYPE_I64:  nvs_set_i64(h, k, (int64_t)e.num);  break;
            case NVS_TYPE_STR:  nvs_set_str(h, k, (const char*)e.bytes.data()); break;
            case NVS_TYPE_BLOB: nvs_set_blob(h, k, e.bytes.data(), e.bytes.size()); break;
            default: break;
        }
        nvs_commit(h);
        nvs_close(h);
    }
}
#endif

// The wipe: the secrets in NVS, the SD log, and -- on the device -- a real
// erase of the store and a restart, which also takes the RAM log, the inbox
// and every open handle to the old store with it. `after` is how the board
// comes back; see takeWipeBoot().
static void performWipe(WipeBoot after) {
    // Dark first. A duress restart has to look like any other restart, and
    // the light is the one thing visible from the back of the board.
    StatusLight::off();
#if defined(CROWPANEL7)
    // And silent: a chirp mid-wipe would be the one sound this restart makes.
    CrowBuzzer::quiet();
#endif
    Sound::quiet();
    Security::wipeSecrets();
    engine.sd().wipe();
    BlackBox::wipe();        // the log and the crash history kept in flash
#if defined(TWATCH_S3) || defined(WD_FLASH)
    Wardrive::clear();       // where the watch has been, and everything it heard there
#elif defined(CYD_GPS)
    Wardrive::sdWipe();      // the WiGLE file is a record of everywhere the board has been
#endif
#if SQW_WIGLE_UPLOAD
    WigleUp::wipe();         // the WiGLE key is the owner's account
#endif
    Encounters::wipe();      // the FIELD JOURNAL
    Lora::wipeSavedChats();  // the T-Deck's LoRa chats kept in flash: who said what
    Lora::wipeBook();        // and its address book: names, DM keys, MeshCore contacts
#if HAVE_NVS_ERASE
    // The frame buffer is 77 KB the wipe can have: the board restarts in a
    // moment and the screen is meant to go quiet anyway. Without it the copy
    // of the kept settings ran the heap dry.
    releaseFrameBuffer("wipe");
    physicalNvsWipe();
    Serial.println("[wipe] done, restarting");
    serialFlush();
    g_wipeBoot = WIPEBOOT_MAGIC | (uint8_t)after;
    delay(20);
    esp_restart();
#else
#if SQUACH_MESH
    MeshTalk::forget();
#endif
    engine.clearLog();
    engine.clearWatch();
    engine.clearHunt();
    if (after == WipeBoot::LOCKED) Security::lock();
    enterClear();
#endif
}

#if SQW_SD_SAVE
static void loadSaveAndRestart();     // next to PANEL, below
static bool s_askRoom = false;        // SAVE_ASK is asking about a full settings store, not a save
#endif

#if SQW_BATTERY
static void enterBattery() {
    state = AppState::BATTERY_PAGE;
    transitionStart = millis();
    uiBatterySetUse(BattLog::use(Settings::brightness(), Theme::large(), Settings::cpuMhz(), false, Sound::present()));
}
#endif
static void enterPower() {
    state = AppState::POWER_SAVER;
    transitionStart = millis();
    uiPowerInit(*canvas);
}

#if SQUACH_LORA
static void enterLoraChat() {
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
    s_backToLora = AppState::CLEAR;
#endif
    state = AppState::LORA_CHAT;
    transitionStart = millis();
    uiLoraChatInit(*canvas);
}
// Back to the chats from an alert: the tab and the scroll as they were, not
// the top of the newest.
static void resumeLoraChat() {
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
    s_backToLora = AppState::CLEAR;
#endif
    state = AppState::LORA_CHAT;
    transitionStart = millis();
    uiLoraChatResume(*canvas);
}
static void enterLoraHome() {
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
    s_backToLora = AppState::CLEAR;
    state = AppState::LORA_HOME;
    transitionStart = millis();
    uiLoraHomeInit(*canvas);
#else
    enterLoraChat();   // the watches have no room for the landing page
#endif
}
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
static AppState s_loraSetFrom = AppState::LORA_HOME;   // where BACK goes
static void enterLoraSettings(bool fresh) {
    if (fresh) s_loraSetFrom = AppState::LORA_HOME;
    s_backToLora = AppState::CLEAR;
    state = AppState::LORA_SETTINGS;
    transitionStart = millis();
    uiLoraSettingsInit(*canvas, fresh);
}

// LORA SETTINGS straight at the page a button needs, and back to the button.
static void openLoraSettingsAt(LoraSetDoor d) {
    const AppState from = state;
    enterLoraSettings(true);
    s_loraSetFrom = from;
    uiLoraSettingsOpenAt(d, millis());
}
// The channel button: the next one, or where to get another.
static void loraChannelPressed(uint32_t now) {
    if (!uiLoraChatStepChannel(now)) openLoraSettingsAt(uiLoraChatTab() == 1 ? LoraSetDoor::OPEN_MESHCORE : LoraSetDoor::CHANNELS);
}
static void leaveLoraSettings() {
    if (s_loraSetFrom == AppState::LORA_CHAT) enterLoraChat();
    else enterLoraHome();
}

#if defined(WIO_TRACKER_L2_PRO)
static AppState s_loraTextFrom;
static void openLoraText() {
    s_loraTextFrom = state;
    if (state == AppState::LORA_SETTINGS) uiLoraSettingsEditText(*canvas);
    else uiLoraChatEditText(*canvas);
    state = AppState::LORA_TEXT;
}

static void finishLoraText(bool save, uint32_t now) {
    state = s_loraTextFrom;
    if (state == AppState::LORA_SETTINGS) uiLoraSettingsFinishText(save, now);
    else uiLoraChatFinishText(save, now);
    uiWifiPassClear();
    if (state == AppState::LORA_SETTINGS && uiLoraSettingsEditing()) openLoraText();
    else if (state == AppState::LORA_CHAT) uiLoraChatInit(*canvas);
}
#endif
// SEND, on the LORA page and in the chats: ENTER where there are keys, the
// keyboard where there are none. With sending off, the page that turns it on.
static void loraSendPressed(uint32_t now) {
    if (!Settings::loraTxDbm()) { openLoraSettingsAt(LoraSetDoor::SENDING); return; }
#if defined(WIO_TRACKER_L2_PRO)
    (void)now;
    openLoraText();
#else
    uiLoraChatKey('\n', now);
#endif
}

// SQUACHWATCH DETECTIONS on LORA SETTINGS: OFF ON LORA PAGE rests WiFi and
// Bluetooth scanning while a LoRa page is up and wakes them on the way out;
// OFF rests them everywhere, from boot, until switched back. The rest is the
// T-Watch's (DetectionEngine::restRadios), which only ever starts from a
// radio nobody else owns: an update, a WiFi download or a raw scan keeps it,
// and this waits for it to finish. Only the rest this started is woken here.
static bool s_loraRested = false;
static void loraRadioTick(uint32_t now) {
    static uint32_t triedAt = 0;
    const uint8_t mode = Settings::loraDetect();
    bool want = mode == 2 || (mode == 1 && onLoraPage());
    if (state == AppState::UPDATE || OtaWifi::state() != OtaWifi::State::OFF || logShareActive() || onRawScanScreen()) want = false;
    if (want) {
        if (engine.radiosResting()) return;
        if (now - triedAt < 1000) return;                  // a refusal tries again in a second
        triedAt = now;
        if (engine.restRadios(true)) {
            s_loraRested = true;
            Serial.printf("[radio] resting for LoRa: %s\n", mode == 2 ? "detections OFF" : "on a LoRa page");
        }
    } else if (s_loraRested) {
        s_loraRested = false;
        if (engine.radiosResting()) { engine.wakeRadios(); Serial.println("[radio] awake: detections back on"); }
    }
}

// ON-SCREEN DETECTIONS: a new catch may pop the ALERT card over the LoRa
// pages, through the same gate the main screen uses (ALERT FILTER, the
// IGNORE list, AUTO SNOOZE, the spam watch, and the sound that goes with
// them). Off, it is still caught, logged and counted, and nothing is heard.
static bool loraPageAlertTick(uint32_t now) {
    if (!Settings::loraAlerts() || uiLoraSettingsEditing()) return false;
    if (Squachy::onboardingActive() && !Squachy::newsTipActive()) return false;
    const Detection* latest = freshCatch(now);
    if (latest &&
        latest->conf >= Settings::minConfidence() && !IgnoreList::silenced(latest->mac) &&
        alertMayInterrupt(*latest)) {
        uiAlertSetRedacted(false);
        enterAlert(*latest);
        return true;
    }
    return false;
}
#endif
#endif

static void enterLight() {
    state = AppState::STATUS_LIGHT;
    transitionStart = millis();
    uiLightInit(*canvas);
}

#if defined(TWATCH_S3)
// The T-Watch S3's AXP2101 gates the screen backlight (ALDO2), the touch
// chip (ALDO3), the RTC's supply (ALDO1), the radio (ALDO4) and the haptic
// driver (BLDO2). Nothing on the display or touch bus answers until these
// are on, so this runs first thing in setup(). Rails and volts are LilyGo's
// own from LilyGoLib.cpp; the charger is left at the chip's defaults.
static XPowersAXP2101 s_pmu;
static bool           s_pmuOk = false;
static void twatchPowerUp() {
    Wire1.begin(10, 11);
    s_pmuOk = s_pmu.begin(Wire1, AXP2101_SLAVE_ADDRESS, 10, 11);
    if (!s_pmuOk) { Serial.println("[pmu] AXP2101 did not answer -- screen may stay dark"); return; }
    // The chip's own rail, set rather than assumed: a full power-off (a dead
    // battery) puts the PMU back to its register defaults. It read 3300
    // either way on 2026-09-23; the deaf radios that morning were not this.
    s_pmu.enableVbusVoltageMeasure();
    s_pmu.enableSystemVoltageMeasure();
    s_pmu.enableBattVoltageMeasure();
    Serial.printf("[pmu] DC1 %u mV (%s), ALDO4 %u mV, VBUS %u mV, SYS %u mV, VBUS limit code %u, charge code %u\n",
                  (unsigned)s_pmu.getDC1Voltage(), s_pmu.isEnableDC1() ? "on" : "off",
                  (unsigned)s_pmu.getALDO4Voltage(), (unsigned)s_pmu.getVbusVoltage(),
                  (unsigned)s_pmu.getSystemVoltage(), (unsigned)s_pmu.getVbusCurrentLimit(),
                  (unsigned)s_pmu.getChargerConstantCurr());
    s_pmu.setDC1Voltage(3300);
    // The USB input limit and the charge current. After a full power-off the
    // PMU is back to its register defaults, and with the cell flat the
    // system rail is whatever the USB path is allowed to pass: not enough
    // for a radio burst. 500 mA from USB, 200 mA into the cell (LilyGo's
    // own example uses 1500 and 200).
    s_pmu.setVbusCurrentLimit(XPOWERS_AXP2101_VBUS_CUR_LIM_500MA);
    s_pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_200MA);
    s_pmu.setSysPowerDownVoltage(2600);
    s_pmu.setALDO1Voltage(3300); s_pmu.enableALDO1();   // RTC
    s_pmu.setALDO2Voltage(3300); s_pmu.enableALDO2();   // backlight supply
    s_pmu.setALDO3Voltage(3300); s_pmu.enableALDO3();   // touch
    s_pmu.setALDO4Voltage(3300); s_pmu.enableALDO4();   // radio
    s_pmu.setBLDO2Voltage(3300); s_pmu.enableBLDO2();   // DRV2605 haptics

    s_pmu.disableDC2(); s_pmu.disableDC4(); s_pmu.disableDC5();
    s_pmu.disableDLDO2();
    // The crown is the PMU's power key. A short press is read as an IRQ flag
    // from the loop (see twatchCrownTick); a long press powers the watch off
    // in the chip itself, which is what a watch's crown should do.
    s_pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    s_pmu.clearIrqStatus();
    s_pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);
    // The clock chip's backup cell. LilyGo's own setup charges it; ours did
    // not, so the chip would lose the time the first time the battery ran
    // flat.
    s_pmu.setButtonBatteryChargeVoltage(3300);
    s_pmu.enableButtonBatteryCharge();
    delay(20);
    Serial.printf("[pmu] AXP2101 up: battery %d%%, %s\n", s_pmu.getBatteryPercent(),
                  s_pmu.isVbusIn() ? "on USB" : "on battery");
}
#endif

#if defined(STICKS3)
// The StickS3's M5PM1 power chip, on I2C SDA 47 / SCL 48 at 0x6E. Its GPIO2
// switches the rail the panel runs from ("L3B"), and it is off until asked
// for -- the same writes M5GFX makes before it touches the screen.
static bool pm1Bit(uint8_t reg, uint8_t mask, bool on) {
    Wire.beginTransmission(0x6E);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x6E, 1) != 1) return false;
    uint8_t v = Wire.read();
    v = on ? (uint8_t)(v | mask) : (uint8_t)(v & ~mask);
    Wire.beginTransmission(0x6E);
    Wire.write(reg); Wire.write(v);
    return Wire.endTransmission() == 0;
}
static void sticksPowerUp() {
    Wire.begin(47, 48, 100000);
    bool ok = pm1Bit(0x16, 1 << 2, false);    // GPIO2: plain GPIO
    ok = pm1Bit(0x10, 1 << 2, true)  && ok;   // an output
    ok = pm1Bit(0x13, 1 << 2, false) && ok;   // push-pull
    ok = pm1Bit(0x11, 1 << 2, true)  && ok;   // high: panel rail on
    // GPIO3 enables the speaker's amplifier. Left as it powers up, the amp
    // runs with nothing playing and hisses the board's own noise out of the
    // speaker; M5's library drives it low at boot, and so does this.
    ok = pm1Bit(0x16, 1 << 3, false) && ok;   // GPIO3: plain GPIO
    ok = pm1Bit(0x10, 1 << 3, true)  && ok;   // an output
    ok = pm1Bit(0x13, 1 << 3, false) && ok;   // push-pull
    ok = pm1Bit(0x11, 1 << 3, false) && ok;   // low: amplifier off
    // No I2C idle sleep: the chip stays powered through a shutdown, and one
    // left asleep stops answering.
    Wire.beginTransmission(0x6E);
    Wire.write(0x09); Wire.write(0x00);
    ok = Wire.endTransmission() == 0 && ok;
    delay(100);
    Serial.printf("[pmu] M5PM1 %s: panel rail on, speaker amp off\n", ok ? "answered" : "DID NOT ANSWER");
}
#endif

#if defined(WS_S3_35)
#include "ws_s3_35.h"   // power chip, expander, RTC: all in src/ws_s3_35.cpp
#endif
#if defined(CORES3)
void boardBatteryLine(char* out, size_t n) {
    uint8_t pct;
    bool charging;
    if (CoreS3::battery(pct, charging)) snprintf(out, n, "%u%%%s", pct, charging ? " charging" : "");
    else snprintf(out, n, "unavailable");
}
#elif defined(MEOWKIT)
// The SYSTEM page's BATTERY row, from the AXP173 (meowkit_board.cpp).
void boardBatteryLine(char* out, size_t n) { MeowKit::batteryLine(out, n); }
#endif
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(E32R28T) || defined(CYD40) || defined(ZLX_ESP32_2) || defined(WAVESHARE_C5) || (defined(CARDPUTER_ADV) && !defined(SQUACHSIM))   // SQUACHSIM: the Zero borrows the ADV's flag, not its cell
// The Freenove S3's battery: a 1-cell LiPo on its JST, a TP4054 charging it
// from USB, and a 200K/200K divider from the cell to GPIO9 (ADC1, so WiFi does
// not take it away) -- GPIO8 on the 3.5", per Freenove's battery sketch. The
// T-Deck Plus is the same shape: its 2000 mAh cell through a 1:2 divider on
// GPIO4 (LilyGo's BOARD_BAT_ADC), and a charger whose LED is the only status.
// The Cardputer ADV too: GPIO10, 1:2 (M5Unified's own pin and ratio for it).
#if defined(WS_S3_35)
#define BOARD_BAT_ADC 0   // no divider: the AXP2101 reads the cell
#elif defined(FREENOVE_S3_35)
#define BOARD_BAT_ADC 8
#elif defined(TDECK_PLUS)
#define BOARD_BAT_ADC 4
#elif defined(CARDPUTER_ADV)
#define BOARD_BAT_ADC 10
#elif defined(E32R28T) || defined(CYD40)   // the 4.0in's divider is on GPIO34 too (LCDWiki E32R40T spec)
#define BOARD_BAT_ADC 34
#elif defined(ZLX_ESP32_2)
#define BOARD_BAT_ADC 1
#else
#define BOARD_BAT_ADC 9
#endif
// No fuel gauge, and the charger's CHRG line goes to an LED rather than a
// GPIO -- so a voltage and an estimate from it, and "charging" only as a guess
// from the voltage jumping (see boardBatteryState). On the cable the cell
// reads the charger's ~4.2 V, which is the honest reading.
static uint16_t boardBatteryMv() {
#if defined(WIO_TRACKER_L2_PRO)
    return WioL2::batteryMv();
#elif defined(WS_S3_35)
    return Ws35::batteryMv();
#elif defined(WAVESHARE_C5)
    // The Waveshare C5 2.8": the cell read through the CH32 helper's ADC, a
    // third of VBAT (WsC5::batteryMv). Everything below -- the lava lamp, the
    // cable sounds, BATT -- is the Freenove's, unchanged.
    uint32_t sum = 0;
    for (int i = 0; i < 4; i++) sum += WsC5::batteryMv();
    return (uint16_t)(sum / 4);
#else
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(BOARD_BAT_ADC);
    return (uint16_t)(sum / 8 * 2);   // the divider halves it
#endif
}
static uint8_t boardBatteryPct(uint16_t mv) { return BattLog::cellPct(mv); }
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(CYD40)
// An empty socket reads 4.16 V here (cell_guess.h). The look at it takes an
// eighth of a second, so it has a task of its own, gone when it is done. The
// 4.0" CYD has the same charger, and no room to waste: without 2.5 KB for the
// task the pin is believed.
#define CELL_LOOK 1
static CellGuess         s_cell;
static uint16_t          s_cellV[CellGuess::N];
static volatile uint8_t  s_cellLook = 0;      // 1 looking, 2 done
static void cellLookTask(void*) {
    TickType_t t = xTaskGetTickCount();
    for (uint8_t i = 0; i < CellGuess::N; i++) {
        uint32_t sum = 0;
        for (int k = 0; k < 4; k++) sum += analogReadMilliVolts(BOARD_BAT_ADC);
        s_cellV[i] = (uint16_t)(sum / 2);
        vTaskDelayUntil(&t, pdMS_TO_TICKS(2));
    }
    s_cellLook = 2;
    vTaskDelete(nullptr);
}
// What was proven before the last restart.
static void cellRecall() {
    static bool did = false;
    if (did) return;
    did = true;
    Preferences p;
    if (p.begin("sqwboard", true)) { if (p.getBool("cell", false)) s_cell.is = CellGuess::CELL; p.end(); }
}
static bool boardHasCell(uint32_t now, uint16_t mv) {
    cellRecall();
    const CellGuess::Is was = s_cell.is;
    if (s_cellLook == 2) {
        const uint8_t beat = CellGuess::beat(s_cellV, CellGuess::N);
        s_cell.heard(now, beat);
        s_cellLook = 0;
    }
    if (!s_cellLook && s_cell.sample(now, mv)) {
        s_cellLook = 1;
        if (xTaskCreatePinnedToCore(cellLookTask, "cell", 2560, nullptr, 2, nullptr, 0) != pdPASS) { s_cellLook = 0; s_cell.heard(now, CellGuess::MOVES); }
    }
    if (s_cell.is != was) {
        const bool cell = s_cell.is == CellGuess::CELL;
        Serial.printf("[batt] %s\n", cell ? "a battery: no charger holds the pin that low" : "no battery: only the charger is on that pin");
        if (cell || was == CellGuess::CELL) { Preferences p; if (p.begin("sqwboard", false)) { if (cell) p.putBool("cell", true); else p.remove("cell"); p.end(); } }
    }
    return s_cell.is == CellGuess::CELL;
}
#else
#define CELL_LOOK 0
static bool boardHasCell(uint32_t, uint16_t mv) { return mv >= 2500; }
#endif
// The SYSTEM page's BATTERY row: "81% 4.12V". Under 2.5 V there is no cell on
// the connector at all (the divider just floats), and it says so.
void boardBatteryLine(char* out, size_t n) {
    static uint32_t at = 0;
    static char     line[16] = "";
    const uint32_t now = millis();
    if (!line[0] || now - at >= 2000) {   // eight ADC reads, not eight per frame
        at = now;
        const uint16_t mv = boardBatteryMv();
#if CELL_LOOK
        cellRecall();
        const bool none = mv < 2500 || s_cell.is != CellGuess::CELL;
#else
        const bool none = mv < 2500;
#endif
#if CELL_LOOK
        if (none && mv >= 2500 && s_cell.is == CellGuess::ASKING) snprintf(line, sizeof line, "NONE SEEN");
        else
#endif
        if (none) snprintf(line, sizeof line, "NONE");
        else snprintf(line, sizeof line, "%u%% %u.%02uV", (unsigned)boardBatteryPct(mv),
                      (unsigned)(mv / 1000), (unsigned)(mv % 1000 / 10));
    }
    snprintf(out, n, "%s", line);
}

// The home screen's lava lamp (uiClearSetBatterySource). Read every two
// seconds. With no CHRG pin, "on the cable" is inferred: plugging in lifts the
// cell's voltage at once by the charge current through its own resistance,
// and unplugging drops it again. The rules are in cable_guess.h.
struct LampSample { uint32_t sec; uint16_t mv; uint8_t pct; bool chg; };
static const uint8_t LAMP_LOG_N = 90;
static LampSample s_lampLog[LAMP_LOG_N];
static uint8_t    s_lampLogAt = 0, s_lampLogN = 0;
// What we are asking of the cell. When one of these changes the voltage moves
// with it, and nobody has touched the cable.
static uint16_t boardLoadKey() {
    uint16_t k = (uint16_t)(Settings::brightness() | (s_screenDimmed ? 0x100 : 0) | (engine.radiosResting() ? 0x400 : 0) | (chargeModeOn() ? 0x800 : 0));
#if SQW_POCKET
    if (s_crownDark) k |= 0x200;
#endif
    return k;
}
static bool boardBatteryState(uint8_t& pct, bool& charging) {
    static uint32_t at = 0;
    static bool     has = false, chg = false;
    static uint8_t  p = 0;
    static CableGuess guess;
    const uint32_t now = millis();
    if (!at || now - at >= 2000) {
        at = now ? now : 1;
        const uint16_t mv = boardBatteryMv();
        has = boardHasCell(now, mv);
        if (has) {
            p = boardBatteryPct(mv);
#if defined(WS_S3_35)
            { const int gp = Ws35::batteryPercent(); if (gp >= 0 && gp <= 100) p = (uint8_t)gp; }   // the chip's own gauge
#endif
            const bool wasChg = chg;
#if defined(TDECK_PLUS) && !defined(SQUACHSIM)
            // A computer on the other end sends the USB a frame every millisecond.
            static uint32_t frame = 0;
            const uint32_t f = USB_SERIAL_JTAG.fram_num.sof_frame_index;
            const bool host = f != frame;
            frame = f;
#else
            const bool host = false;
#endif
            guess.sample(now, mv, boardLoadKey(), host);
            chg = guess.cable;
#if defined(WS_S3_35)
            chg = Ws35::charging();   // read, not guessed
#endif
            // The speaker's two cable sounds and its low-battery sigh. Not in
            // the first minute: the history is still filling and a board
            // booted on the cable would otherwise "see" it plugged in. The
            // sigh plays once per dip under 10% and re-arms above 15%.
            static bool lowSaid = false;
            if (now > 60000 && chg != wasChg) Sound::play(chg ? Sound::Id::PLUG_IN : Sound::Id::UNPLUG);
            if (!chg && p < 10 && !lowSaid && now > 60000) { lowSaid = true; Sound::play(Sound::Id::LOW_BATTERY); }
            else if (p >= 15 || chg) lowSaid = false;
        } else { guess = CableGuess(); chg = false; }
        s_lampLog[s_lampLogAt] = { now / 1000, mv, (uint8_t)(has ? p : 255), chg };
        s_lampLogAt = (uint8_t)((s_lampLogAt + 1) % LAMP_LOG_N);
        if (s_lampLogN < LAMP_LOG_N) s_lampLogN++;
    }
    pct = p; charging = chg;
    return has;
}

// BATT on the console: the last three minutes of what the lamp was told,
// oldest first. The cable IS the console, so plug back in and ask -- the
// board keeps running on its cell in between, and keeps the log.
static void boardBatteryPrintLog() {
    Serial.printf("[batt] lamp log, %u samples two seconds apart, oldest first: up(s) mV %% cable\n", (unsigned)s_lampLogN);
    for (uint8_t i = 0; i < s_lampLogN; i++) {
        const LampSample& r = s_lampLog[(s_lampLogAt + LAMP_LOG_N - s_lampLogN + i) % LAMP_LOG_N];
        Serial.printf("[batt] %lu %u %u %s\n", (unsigned long)r.sec, (unsigned)r.mv, (unsigned)r.pct, r.chg ? "CABLE" : "-");
    }
}
#endif

#if defined(E32R28T)
static bool e32r28tBattery(uint8_t& pct, bool& charging) {
    uint32_t sumMv = 0;
    for (int i = 0; i < 8; ++i)
        sumMv += analogReadMilliVolts(BOARD_BAT_ADC);

    const uint16_t batteryMv = (uint16_t)((sumMv / 8) * 2);

    pct = boardBatteryPct(batteryMv);
    charging = false;  // GPIO34 reports voltage, not charger status
    return true;
}
#endif

#if defined(TAB5) && !defined(CROWPANEL_P4)
// The Tab5's battery (tab5_battery.h): read every two seconds, shared by the
// home screen's lamp, the BATTERY page and the SYSTEM row.
#define TAB5_BATTERY 1
static uint16_t s_tabMv = 0;
static int16_t  s_tabMa = 0;
static const Tab5Battery::State& tabBatteryNow() {
    static Tab5Battery::State s;
    static uint32_t at = 0;
    const uint32_t now = millis();
    if (!at || now - at >= 2000) {
        at = now ? now : 1;
        if (Tab5Panel::readPower(s_tabMv, s_tabMa)) Tab5Battery::note(s, s_tabMv, s_tabMa);
    }
    return s;
}
// "81% 7.92V", with "+" on the cable.
void boardBatteryLine(char* out, size_t n) {
    const Tab5Battery::State& s = tabBatteryNow();
    if (!s.any) { snprintf(out, n, "NONE"); return; }
    snprintf(out, n, "%u%% %u.%02uV%s", (unsigned)s.pct, (unsigned)(s_tabMv / 1000), (unsigned)(s_tabMv % 1000 / 10), s.cable ? "+" : "");
}
static bool boardBatteryState(uint8_t& pct, bool& charging) {
    const Tab5Battery::State& s = tabBatteryNow();
    pct = s.pct; charging = s.cable;
    return s.any;
}
static void boardBatteryPrintLog() {
    char b[20]; boardBatteryLine(b, sizeof b);
    Serial.printf("[batt] %s  %d mA (+ is charging)\n", b, (int)s_tabMa);
}
#endif

#if defined(MARAUDER_V8)
// The Marauder V8's battery: a MAX17048 fuel gauge at 0x36 on SDA 5 / SCL 4
// (Marauder's configs.h; its boot log says "Detected MAX17048"). Unlike the
// Freenove's divider it knows the charge itself -- SOC, its own model of the
// cell, not a voltage table -- and which way the charge is going (CRATE), so
// "on the cable" is read, not guessed.
static const uint8_t GAUGE_ADDR = 0x36;
static bool s_gaugeOk = false;
static bool gaugeRead16(uint8_t reg, uint16_t& v) {
    Wire.beginTransmission(GAUGE_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(GAUGE_ADDR, (uint8_t)2) != 2) return false;
    v = (uint16_t)(Wire.read() << 8);
    v |= (uint16_t)Wire.read();
    return true;
}
static void gaugeBegin() {
    Wire.begin(5, 4, 400000);
    uint16_t ver = 0;
    s_gaugeOk = gaugeRead16(0x08, ver);
    Serial.printf("[batt] MAX17048 %s (version 0x%04X)\n", s_gaugeOk ? "answered" : "DID NOT ANSWER", (unsigned)ver);
}
// One reading every two seconds, shared by the lamp and the SYSTEM row.
struct GaugeReading { bool ok; uint16_t mv; uint8_t pct; bool charging; };
static GaugeReading gaugeNow() {
    static uint32_t at = 0;
    static GaugeReading r = { false, 0, 0, false };
    const uint32_t now = millis();
    if (s_gaugeOk && (!at || now - at >= 2000)) {
        at = now ? now : 1;
        uint16_t vcell = 0, soc = 0, crate = 0;
        r.ok = gaugeRead16(0x02, vcell) && gaugeRead16(0x04, soc);
        if (r.ok) {
            r.mv  = (uint16_t)((uint32_t)vcell * 78125u / 1000000u);   // 78.125 uV a step
            r.pct = (uint8_t)min<uint16_t>(soc >> 8, 100);             // whole percent in the high byte
            // CRATE: signed, 0.208 %/hour a step. Charging when the charge
            // climbs faster than about 1 %/hour, so the gauge's own jitter
            // at rest is not read as a cable.
            r.charging = gaugeRead16(0x16, crate) && (int16_t)crate > 5;
        }
    }
    return r;
}
// The SYSTEM page's BATTERY row: "81% 4.12V", with "+" while it charges.
void boardBatteryLine(char* out, size_t n) {
    const GaugeReading g = gaugeNow();
    if (!s_gaugeOk || !g.ok) { snprintf(out, n, "NO GAUGE"); return; }
    if (g.mv < 2500)         { snprintf(out, n, "NONE"); return; }
    snprintf(out, n, "%u%% %u.%02uV%s", (unsigned)g.pct, (unsigned)(g.mv / 1000), (unsigned)(g.mv % 1000 / 10),
             g.charging ? "+" : "");
}
// The home screen's lava lamp (uiClearSetBatterySource).
static bool boardBatteryState(uint8_t& pct, bool& charging) {
    const GaugeReading g = gaugeNow();
    if (!s_gaugeOk || !g.ok || g.mv < 2500) return false;
    pct = g.pct; charging = g.charging;
    return true;
}
#endif

#if defined(WS_C5_35) || defined(WS_S3_AMOLED175)
// The Waveshare C5 3.5" reads its cell through the AXP2101 on the shared touch
// bus (SDA 27 / SCL 26) -- the same chip the T-Watch uses, on its own bus.
static XPowersAXP2101 s_c5pmu;
static bool           s_c5pmuOk = false;
static void initC5Pmu() {
#if defined(WS_S3_AMOLED175)
    // The 1.75C has the same chip on its touch bus (SDA 15 / SCL 14). Read-only:
    // no rail is changed, the panel runs on the chip's defaults.
    s_c5pmuOk = s_c5pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, 15, 14);
#else
    s_c5pmuOk = s_c5pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, 27, 26);
#endif
    if (!s_c5pmuOk) { Serial.println("[pmu] AXP2101 did not answer; no battery readout"); return; }
    Wire.setClock(400000);                // begin() may have reset it
    s_c5pmu.enableBattVoltageMeasure();
    Serial.printf("[pmu] AXP2101 up: %s, battery %s\n", s_c5pmu.isVbusIn() ? "on USB" : "on battery",
                  s_c5pmu.isBatteryConnect() ? "connected" : "not connected");
}
// The SYSTEM page's BATTERY row: "81% 4.12V", "CHG 81%" on the cable, or "NONE".
void boardBatteryLine(char* out, size_t n) {
    if (!s_c5pmuOk)                  { snprintf(out, n, "?");    return; }
    if (!s_c5pmu.isBatteryConnect()) { snprintf(out, n, "NONE"); return; }
    static uint32_t at = 0;
    static char     line[16] = "";
    const uint32_t now = millis();
    if (!line[0] || now - at >= 2000) {   // two I2C reads, not one per frame
        at = now;
        const int pct = s_c5pmu.getBatteryPercent();
        if (s_c5pmu.isCharging()) snprintf(line, sizeof line, "CHG %d%%", pct);
        else snprintf(line, sizeof line, "%d%% %u.%02uV", pct, (unsigned)(s_c5pmu.getBattVoltage() / 1000),
                      (unsigned)(s_c5pmu.getBattVoltage() % 1000 / 10));
    }
    snprintf(out, n, "%s", line);
}
// The home screen's lava lamp (uiClearSetBatterySource).
static bool boardBatteryState(uint8_t& pct, bool& charging) {
    if (!s_c5pmuOk || !s_c5pmu.isBatteryConnect()) return false;
    static uint32_t at = 0;
    static int      p = -1;
    static bool     chg = false;
    const uint32_t now = millis();
    if (!at || now - at >= 2000) {        // three I2C reads, every two seconds
        at = now ? now : 1;
        p = s_c5pmu.getBatteryPercent();
        chg = s_c5pmu.isCharging() || s_c5pmu.isVbusIn();
    }
    if (p < 0) return false;
    pct = (uint8_t)(p > 100 ? 100 : p);
    charging = chg;
    return true;
}
#endif

#if defined(TWATCH_S3)
// One battery sample into the black box. See BattRecord for what it holds
// and why. Printed too, so a bench run shows the same line the ring keeps.
// ---- the haptic motor: a DRV2605 on the power chip's bus ------------------
// Driven by register, no library: out of standby, the ERM effect library,
// internal trigger, then a sequence of effect numbers and waits and GO.
// Effect 1 is a strong click, 47 a full buzz; a byte with the top bit set is
// a wait of that many tens of milliseconds.
static const uint8_t DRV_ADDR = 0x5A;
static bool s_drvOk = false;
static uint32_t s_drvAwakeAt = 0;   // when the last buzz woke it; 0 = in standby

static bool drvWrite(uint8_t reg, uint8_t v) {
    Wire1.beginTransmission(DRV_ADDR);
    Wire1.write(reg);
    Wire1.write(v);
    return Wire1.endTransmission() == 0;
}
static uint8_t drvRead(uint8_t reg) {
    Wire1.beginTransmission(DRV_ADDR);
    Wire1.write(reg);
    if (Wire1.endTransmission(false) != 0) return 0;
    if (Wire1.requestFrom(DRV_ADDR, (uint8_t)1) != 1) return 0;
    return Wire1.read();
}

// BUZZ STRENGTH. Library 1 is the driver's table for a 1.3 V motor and was
// what this shipped with; the watch's motor is a 3 V ERM, so library 2 drives
// it as hard as it is rated for, and MAX lifts the overdrive clamp from the
// default 3.1 V to about 3.6 V -- only ever for the fraction of a second an
// effect lasts. Called at init and whenever the row is tapped; the chip is
// out of standby on both paths, which the register writes need.
static void twatchHapticApply() {
    const uint8_t lvl = Settings::buzzStrength();
    drvWrite(0x03, lvl == 0 ? 0x01 : 0x02);  // LIBRARY
    drvWrite(0x17, lvl == 2 ? 0xA5 : 0x8C);  // OD_CLAMP: 5.6 V * n / 255
}

static void twatchHapticBegin() {
    if (!s_pmuOk) return;
    s_drvOk = drvWrite(0x01, 0x00);          // MODE: out of standby, internal trigger
    if (!s_drvOk) { Serial.println("[buzz] DRV2605 did not answer"); return; }
    drvWrite(0x02, 0x00);                    // no real-time input
    twatchHapticApply();                     // library and drive clamp from BUZZ STRENGTH
    drvWrite(0x1A, drvRead(0x1A) & 0x7F);    // FEEDBACK: ERM, not LRA
    drvWrite(0x1D, drvRead(0x1D) | 0x20);    // CONTROL3: ERM open loop
    drvWrite(0x01, 0x40);                    // STANDBY until a buzz: a few uA instead of ~0.5 mA
    Serial.println("[buzz] DRV2605 ready");
}

static void twatchBuzz(Buzz kind) {
    if (!s_drvOk) return;
    if (kind == Buzz::TICK) {                // HUNT closing in: one click, several times a second at the end
        drvWrite(0x01, 0x00);
        s_drvAwakeAt = millis();
        drvWrite(0x04, 1); drvWrite(0x05, 0);
        drvWrite(0x0C, 0x01);
        return;
    }
    if (kind != Buzz::SAMPLE && !Settings::buzz()) { Serial.println("[buzz] alert, but BUZZ is off"); return; }
    // A room of Ring cameras alerts every few seconds. One buzz in ten
    // seconds for those; a device you asked to WATCH always gets through.
    static uint32_t lastAt = 0;
    const uint32_t now = millis();
    if (kind == Buzz::ALERT && lastAt && now - lastAt < 10000) return;
    lastAt = now;
    uint8_t seq[8] = { 0 };
    // Effects from the driver's library: 1 strong click, 14 strong buzz,
    // 15 a 750 ms alert, 16 a 1000 ms alert, 47 buzz. A byte with the top bit
    // set is a wait of that many tens of milliseconds.
    const uint8_t lvl = Settings::buzzStrength();
    if (kind == Buzz::WATCH) {               // three long buzzes
        const uint8_t e = lvl == 2 ? 16 : 47;
        seq[0] = e; seq[1] = 0x80 | 12; seq[2] = e; seq[3] = 0x80 | 12; seq[4] = e;
    } else if (kind == Buzz::MESSAGE) {      // one click: a message, not an alert
        seq[0] = lvl == 0 ? 1 : 14;
    } else {                                 // a double click, or a double buzz
        const uint8_t e = lvl == 0 ? 1 : lvl == 1 ? 14 : 15;
        seq[0] = e; seq[1] = 0x80 | 10; seq[2] = e;
    }
    drvWrite(0x01, 0x00);                    // out of standby for this one
    s_drvAwakeAt = millis();
    for (uint8_t i = 0; i < 8; i++) drvWrite(0x04 + i, seq[i]);
    const bool go = drvWrite(0x0C, 0x01);    // GO
    Serial.printf("[buzz] %s%s\n", kind == Buzz::WATCH ? "watch alert" : kind == Buzz::ALERT ? "alert" : kind == Buzz::MESSAGE ? "lora message" : "sample",
                  go ? "" : " -- the motor driver did not answer");
}

// ---- the motion sensor: a BMA423 on the same bus --------------------------
// Used for one thing so far: whether the watch is sitting still, which is
// what tells a nightstand from a wrist. Raw readings only -- the step counter
// and tilt features need a program loaded into the chip, and "has it moved"
// does not. Twice a second, one six-byte read.
static const uint8_t BMA_ADDR = 0x19;
static bool     s_bmaOk = false;
static uint64_t s_moveBits[2] = { 0, 0 };   // one bit a second, the last 128 s; bit 0 is now
static uint32_t s_moveSec = 0;              // the second bit 0 stands for
static int16_t  s_acc[3];
static bool     s_accHave = false;
// A reading this far from the last one is movement. +-4 g at twelve bits is
// 512 a g, so about 0.06 g: well above the chip's noise, well below a wrist.
static const int16_t  MOVE_LSB = 30;
// Still is fewer than this many seconds with movement in the last two
// minutes. A sleeper turning over is a few; a walk is most of them.
static const uint8_t  MOVE_SECS = 10;

static bool bmaWrite(uint8_t reg, uint8_t v) {
    Wire1.beginTransmission(BMA_ADDR);
    Wire1.write(reg);
    Wire1.write(v);
    const bool ok = Wire1.endTransmission() == 0;
    delay(1);   // in its power-save mode the chip wants a gap between writes
    return ok;
}
static bool bmaRead(uint8_t reg, uint8_t* buf, uint8_t n) {
    Wire1.beginTransmission(BMA_ADDR);
    Wire1.write(reg);
    if (Wire1.endTransmission(false) != 0) return false;
    if (Wire1.requestFrom(BMA_ADDR, n) != n) return false;
    for (uint8_t i = 0; i < n; i++) buf[i] = Wire1.read();
    return true;
}

static void twatchMotionBegin() {
    if (!s_pmuOk) return;
    uint8_t id = 0;
    if (!bmaRead(0x00, &id, 1) || id != 0x13) { Serial.printf("[motion] BMA423 did not answer (id %02X)\n", id); return; }
    bmaWrite(0x7C, 0x00);    // PWR_CONF: power save off while it is set up
    bmaWrite(0x40, 0x15);    // ACC_CONF: averaging mode, 2 samples, 12.5 Hz
    bmaWrite(0x41, 0x01);    // ACC_RANGE: +-4 g
    bmaWrite(0x7D, 0x04);    // PWR_CTRL: accelerometer on
    bmaWrite(0x7C, 0x03);    // PWR_CONF: power save back on, a few uA
    s_bmaOk = true;
    Serial.println("[motion] BMA423 ready");
}

static uint8_t movedSecs() {
    return (uint8_t)(__builtin_popcountll(s_moveBits[0]) + __builtin_popcountll(s_moveBits[1]));
}

// No sensor, no verdict: without one the watch counts as moving, which is
// how AUTO SNOOZE has always behaved.
static bool twatchStill() { return s_bmaOk && s_accHave && movedSecs() < MOVE_SECS; }

static void twatchMotionTick(uint32_t now) {
    if (!s_bmaOk) return;
    static uint32_t last = 0;
    if (now - last < 500) return;
    last = now;
    uint8_t b[6];
    if (!bmaRead(0x12, b, 6)) return;
    bool moved = false;
    for (uint8_t k = 0; k < 3; k++) {
        const int16_t a = (int16_t)((uint16_t)b[2 * k + 1] << 8 | b[2 * k]) >> 4;
        if (s_accHave && abs(a - s_acc[k]) > MOVE_LSB) moved = true;
        s_acc[k] = a;
    }
    const bool wasStill = twatchStill();
    // Slide the history along to this second.
    const uint32_t sec = now / 1000, n = sec - s_moveSec;
    s_moveSec = sec;
    if (n >= 128)      { s_moveBits[0] = s_moveBits[1] = 0; }
    else if (n >= 64)  { s_moveBits[1] = s_moveBits[0] << (n - 64); s_moveBits[0] = 0; }
    else if (n)        { s_moveBits[1] = (s_moveBits[1] << n) | (s_moveBits[0] >> (64 - n)); s_moveBits[0] <<= n; }
    if (moved) s_moveBits[0] |= 1;
    if (!s_accHave) { s_accHave = true; return; }
    const bool isStill = twatchStill();
    if (isStill != wasStill) Serial.printf("[motion] %s\n", isStill ? "still" : "moving");
}

// ---- the clock chip: a PCF8563 on the same bus, with a backup cell ---------
// Kept in UTC. Read once at boot, after Clock::begin(); written whenever the
// clock learns the real time from anywhere, through Clock::onSet().
static const uint8_t RTC_ADDR = 0x51;
// Our mark in the chip's minute-alarm register, with its disabled bit set
// (and alarm interrupts off in control 2), so nothing acts on it. A chip without it holds somebody else's time:
// the factory firmware leaves China time in it, eight hours off UTC, and
// believing that moved the clock by eight hours.
static const uint8_t RTC_MARK = 0xC2;   // alarm disabled, minute 42
static bool s_rtcLoading = false;   // our own set at boot: nothing to write back

static uint8_t bcd2bin(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0F)); }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

// Days since 1970-01-01 for a civil date, and back (Howard Hinnant's).
static int32_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}
static void civilFromDays(int32_t z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = (int)yoe + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y += (m <= 2);
}

static void rtcWrite(uint32_t epoch) {
    if (s_rtcLoading || !s_pmuOk) return;
    int y; unsigned mo, d;
    civilFromDays((int32_t)(epoch / 86400u), y, mo, d);
    const uint32_t sod = epoch % 86400u;
    Wire1.beginTransmission(RTC_ADDR);
    Wire1.write(0x00);
    Wire1.write(0x00);                                   // control 1: running
    Wire1.write(0x00);                                   // control 2: no alarms
    Wire1.write(bin2bcd((uint8_t)(sod % 60)));           // seconds, VL cleared
    Wire1.write(bin2bcd((uint8_t)(sod / 60 % 60)));
    Wire1.write(bin2bcd((uint8_t)(sod / 3600)));
    Wire1.write(bin2bcd((uint8_t)d));
    Wire1.write((uint8_t)((epoch / 86400u + 4) % 7));    // 1970-01-01 was a Thursday
    Wire1.write(bin2bcd((uint8_t)mo));
    Wire1.write(bin2bcd((uint8_t)(y % 100)));
    bool ok = Wire1.endTransmission() == 0;
    Wire1.beginTransmission(RTC_ADDR);
    Wire1.write(0x09);
    Wire1.write(RTC_MARK);                               // minute alarm: off, and our mark
    ok = (Wire1.endTransmission() == 0) && ok;
    Serial.printf("[rtc] clock chip %s %04d-%02u-%02u %02lu:%02lu UTC\n", ok ? "set to" : "FAILED at",
                  y, mo, d, (unsigned long)(sod / 3600), (unsigned long)(sod / 60 % 60));
}

// 0 when the chip is missing, has lost the time (its VL flag), or holds
// something no build could believe.
static uint32_t rtcRead(bool* lost = nullptr, bool* foreign = nullptr) {
    if (lost) *lost = false;
    if (foreign) *foreign = false;
    if (!s_pmuOk) return 0;
    Wire1.beginTransmission(RTC_ADDR);
    Wire1.write(0x09);
    if (Wire1.endTransmission(false) != 0 || Wire1.requestFrom(RTC_ADDR, (uint8_t)1) != 1) return 0;
    if (Wire1.read() != RTC_MARK) { if (foreign) *foreign = true; return 0; }
    Wire1.beginTransmission(RTC_ADDR);
    Wire1.write(0x02);
    if (Wire1.endTransmission(false) != 0) return 0;
    if (Wire1.requestFrom(RTC_ADDR, (uint8_t)7) != 7) return 0;
    uint8_t r[7];
    for (uint8_t i = 0; i < 7; i++) r[i] = Wire1.read();
    if (r[0] & 0x80) { if (lost) *lost = true; return 0; }   // VL: the backup ran out
    const int y = 2000 + bcd2bin(r[6]);
    const unsigned mo = bcd2bin(r[5] & 0x1F), d = bcd2bin(r[3] & 0x3F);
    if (mo < 1 || mo > 12 || d < 1 || d > 31) return 0;
    const uint32_t days = (uint32_t)daysFromCivil(y, mo, d);
    return days * 86400u + bcd2bin(r[2] & 0x3F) * 3600u + bcd2bin(r[1] & 0x7F) * 60u + bcd2bin(r[0] & 0x7F);
}

// At boot: the chip's time, when it has one worth believing, sets the clock
// as a real answer -- trusted, not the ten-minute note's guess.
static void twatchRtcBegin() {
    bool lost = false, foreign = false;
    const uint32_t t = rtcRead(&lost, &foreign);
    if (t) {
        s_rtcLoading = true;
        const bool ok = Clock::setEpoch(t) && Clock::isSet();
        s_rtcLoading = false;
        Serial.printf("[rtc] clock chip says %lu: %s\n", (unsigned long)t, ok ? "clock set from it" : "not believable");
    } else {
        Serial.printf("[rtc] clock chip has no time (%s)\n", lost ? "backup ran out" : foreign ? "not set by SquachWatch" : "not answering");
    }
    Clock::onSet(rtcWrite);
    // A clock that already knew the time (kept by the ESP32 across a soft
    // reset) goes to a chip that did not.
    if (!t && Clock::trusted()) rtcWrite(Clock::nowEpoch());
}

// The WATCH page's BATTERY row: "81% 4.12V", or "CHG 81%" on the cable.
void twatchBatteryLine(char* out, size_t n) {
    if (!s_pmuOk) { snprintf(out, n, "?"); return; }
    static uint32_t at = 0;
    static char     line[16] = "";
    const uint32_t now = millis();
    if (!line[0] || now - at >= 2000) {   // two I2C reads, not one per frame
        at = now;
        const int pct = s_pmu.getBatteryPercent();
        if (s_pmu.isCharging()) snprintf(line, sizeof line, "CHG %d%%", pct);
        else snprintf(line, sizeof line, "%d%% %u.%02uV", pct, (unsigned)(s_pmu.getBattVoltage() / 1000),
                      (unsigned)(s_pmu.getBattVoltage() % 1000 / 10));
    }
    snprintf(out, n, "%s", line);
}

// The home screen's lava lamp (uiClearSetBatterySource): the power chip's own
// percent, and the cable counted as charging -- full on the cable still bubbles.
static bool twatchBatteryState(uint8_t& pct, bool& charging) {
    if (!s_pmuOk || !s_pmu.isBatteryConnect()) return false;
    static uint32_t at = 0;
    static int      p = -1;
    static bool     chg = false;
    const uint32_t now = millis();
    if (!at || now - at >= 2000) {   // three I2C reads, every two seconds
        at = now ? now : 1;
        p = s_pmu.getBatteryPercent();
        chg = s_pmu.isCharging() || s_pmu.isVbusIn();
    }
    if (p < 0) return false;
    pct = (uint8_t)(p > 100 ? 100 : p);
    charging = chg;
    return true;
}

// The chip's own temperature sensor, read at most every two seconds: the
// settings row asks every frame, and each read starts and stops the sensor.
int twatchChipC() {
    static uint32_t at = 0;
    static int c = 0;
    const uint32_t now = millis();
    if (!at || now - at >= 2000) { at = now ? now : 1; c = (int)lroundf(temperatureRead()); }
    return c;
}

// CLOCK CHECK: the ESP32's 40 MHz crystal against the clock chip's own
// 32 kHz one. Both radios tune off the ESP32's crystal, and so does micros();
// a crystal that started up off-frequency would leave the CPU, the screen and
// USB working and both radios deaf -- and only a power cut would restart it,
// which is exactly how the deaf spells behave (2026-09-24). The clock chip's
// seconds tick is the yardstick: catch one tick, count XTAL_SECS of them,
// catch the last, and compare with micros(). Catching a tick means polling
// the chip for up to a second, so the screen stalls twice, briefly.
// Healthy is within about +-30 ppm (both crystals together); the radios need
// the ESP32's within about +-25 ppm of true.
static const uint32_t XTAL_SECS = 60;
static uint8_t  s_xtalState = 0;          // 0 never run, 1 counting, 2 done, 3 failed
static uint32_t s_xtalT0 = 0, s_xtalStartMs = 0;
static uint8_t  s_xtalSec0 = 0;
static int32_t  s_xtalPpm = 0;
static int      s_xtalChipC = 0;
// Polls the clock chip's seconds until they change; the micros() of the
// change and the new second. False if the chip did not answer or never ticked.
static bool rtcTick(uint32_t& atUs, uint8_t& sec) {
    auto readSec = [](uint8_t& s) -> bool {
        Wire1.beginTransmission(RTC_ADDR);
        Wire1.write(0x02);
        if (Wire1.endTransmission(false) != 0) return false;
        if (Wire1.requestFrom(RTC_ADDR, (uint8_t)1) != 1) return false;
        s = bcd2bin(Wire1.read() & 0x7F);
        return true;
    };
    uint8_t first;
    if (!readSec(first)) return false;
    const uint32_t t0 = millis();
    while (millis() - t0 < 1500) {
        uint8_t s;
        if (!readSec(s)) return false;
        if (s != first) { atUs = micros(); sec = s; return true; }
    }
    return false;
}
static void twatchXtalStart() {
    if (s_xtalState == 1) return;
    if (!s_pmuOk || !rtcTick(s_xtalT0, s_xtalSec0)) {
        s_xtalState = 3;
        Serial.println("[xtal] the clock chip did not tick; no check");
        return;
    }
    s_xtalState = 1;
    s_xtalStartMs = millis();
    Serial.printf("[xtal] counting %lu clock-chip seconds against micros()...\n", (unsigned long)XTAL_SECS);
}
static void twatchXtalTick(uint32_t now) {
    if (s_xtalState != 1 || now - s_xtalStartMs < (XTAL_SECS - 1) * 1000u) return;
    uint32_t t1; uint8_t s1;
    if (!rtcTick(t1, s1)) { s_xtalState = 3; Serial.println("[xtal] lost the clock chip's tick"); return; }
    const uint32_t us = t1 - s_xtalT0;
    const uint32_t n  = (us + 500000u) / 1000000u;   // whole seconds the chip counted
    if (!n || (s_xtalSec0 + n) % 60 != s1) { s_xtalState = 3; Serial.println("[xtal] the seconds did not add up"); return; }
    s_xtalPpm   = (int32_t)(((int64_t)us - (int64_t)n * 1000000) * 1000000 / ((int64_t)n * 1000000));
    s_xtalChipC = twatchChipC();
    s_xtalState = 2;
    Serial.printf("[xtal] %lu s by the clock chip took %lu us by the ESP32: %+ld ppm (chip %d C; radios heard %lu adverts, %lu frames since boot)\n",
                  (unsigned long)n, (unsigned long)us, (long)s_xtalPpm, s_xtalChipC,
                  (unsigned long)advertsSeen(), (unsigned long)wifiFramesSeen());
}

// DC1 -- the ESP32 and its radio -- in the chip's automatic PWM/PFM. The
// STEADY POWER row that forced PWM was a test for the deaf radios, which
// were never the supply's fault (the slim WiFi re-init, fixed in v1.21.0);
// set at boot so a watch that saved STEADY ON goes back to automatic.
// The charge current. 200 mA suits the plain T-Watch S3's small cell; the
// S3 Plus has about twice the cell and took 3 h 18 min from empty to 94% at
// 200 mA while running (2026-09-29). 400 mA on a watch known to be a Plus.
static void twatchApplyCharge() {
    if (!s_pmuOk) return;
    s_pmu.setChargerConstantCurr(Settings::watchPlus() ? XPOWERS_AXP2101_CHG_CUR_400MA : XPOWERS_AXP2101_CHG_CUR_200MA);
    Serial.printf("[pmu] charge %s\n", Settings::watchPlus() ? "400 mA (S3 Plus)" : "200 mA");
}

static void twatchApplySteady() {
    if (!s_pmuOk) return;
    s_pmu.settDC1WorkModeToPwm(0);
}

static void twatchBatterySample(uint8_t why) {
    if (!s_pmuOk) return;
    BlackBox::BattRecord r;
    memset(&r, 0, sizeof r);
    r.mv       = s_pmu.getBattVoltage();
    r.pct      = (uint8_t)s_pmu.getBatteryPercent();
    r.why      = why;
    r.epoch    = Clock::trusted() ? Clock::nowEpoch() : 0;
    r.upSec    = millis() / 1000u;
    r.cpuMhz10 = (uint8_t)(getCpuFrequencyMhz() / 10);
    if (s_pmu.isVbusIn())   r.flags |= BlackBox::BATT_USB;
    if (s_pmu.isCharging()) r.flags |= BlackBox::BATT_CHARGING;
    if (!s_panelAsleep)     r.flags |= BlackBox::BATT_SCREEN_ON;
    if (!s_radiosResting)   r.flags |= BlackBox::BATT_RADIOS_ON;
    r.chipC   = (int8_t)twatchChipC();
    r.steady  = 0;
    r.adverts = advertsSeen();
    r.frames  = wifiFramesSeen();
    BlackBox::noteBattery(r);
    static const char* const WHY[] = { "timer", "boot", "usb", "screen", "radio reset", "self-heal" };
    Serial.printf("[batt] %u mV  %u%%  %s%s  screen %s  cpu %u MHz  up %lu s  chip %d C  heard %lu/%lu  (%s)\n",
                  (unsigned)r.mv, (unsigned)r.pct, (r.flags & BlackBox::BATT_USB) ? "on USB" : "on battery",
                  (r.flags & BlackBox::BATT_CHARGING) ? ", charging" : "", s_panelAsleep ? "off" : "on",
                  (unsigned)getCpuFrequencyMhz(), (unsigned long)r.upSec, (int)r.chipC,
                  (unsigned long)r.adverts, (unsigned long)r.frames, WHY[why < 6 ? why : 0]);
}

// Every ten minutes, at boot, and whenever the cable or the screen changes
// state: the points where the slope of the curve changes.
static void twatchBatteryTick(uint32_t now) {
    if (!s_pmuOk) return;
    static uint32_t lastAt = 0;
    static bool first = true, wasUsb = false, wasAsleep = false;
    if (first) {
        first = false; lastAt = now;
        wasUsb = s_pmu.isVbusIn(); wasAsleep = s_panelAsleep;
        twatchBatterySample(BlackBox::BATT_WHY_BOOT);
        return;
    }
    if (wasAsleep != s_panelAsleep) {
        wasAsleep = s_panelAsleep; lastAt = now;
        twatchBatterySample(BlackBox::BATT_WHY_SCREEN);
        return;
    }
    if (now - lastAt < 600000u) return;
    lastAt = now;
    const bool usb = s_pmu.isVbusIn();   // one I2C read, ten minutes apart
    if (usb != wasUsb) { wasUsb = usb; twatchBatterySample(BlackBox::BATT_WHY_USB); return; }
    twatchBatterySample(BlackBox::BATT_WHY_TIMER);
}

// The radio duty cycle. The radios are on the cable, on with the screen
// (someone is looking), on through an alert, and on whenever anything else
// has the radio (an update, a raw scan). Otherwise they run for the on part
// of the cycle and rest for the rest of it. What "rest" means is the
// engine's business: see DetectionEngine::restRadios().
static void twatchRadioTick(uint32_t now) {
    static uint32_t phaseAt = 0, usbAt = 0;
    static bool     usb = true;
    // A rest cut short by a Bluetooth arrival is paid back on the next one,
    // so the WiFi on-time is the same as the plain cycle: the window just
    // lands when something turned up instead of on the clock.
    static uint32_t owedMs = 0, arrivalsAt = 0;
    bleArrivalsRoll(now);
    if (now - usbAt >= 2000) { usbAt = now; usb = s_pmuOk && s_pmu.isVbusIn(); s_onUsb = usb; }
    // BLE LISTEN, on battery; the cable pays for the full 75 either way.
    setScanWindowBase(usb ? 75 : Settings::bleListen());
    // RADIO TEST on the console forces BLE+5/30 whatever the settings say.
    const uint8_t duty = g_consoleRadioTest ? 3 : Settings::radioDuty();
    // Only a device you asked to WATCH holds the radios awake. Every alert
    // did, and a room with a Ring camera and a Flipper in it alerts every
    // few seconds, so WiFi never got a rest at home.
    // And a HUNT somebody is walking with.
    const bool alerting = (state == AppState::WATCH_ALERT) || (state == AppState::HUNT && uiHuntHolds(now, engine));
    const bool wantOn = duty == 0 || (!g_consoleRadioTest && (usb || !s_panelAsleep)) || alerting ||
                        state == AppState::UPDATE || OtaWifi::state() != OtaWifi::State::OFF || logShareActive();
    uint32_t onMs = 5000, offMs = 25000;
    if (duty == 2) { onMs = 10000; offMs = 50000; }
    if (wantOn) {
        static uint32_t saidAt = 0;
        if (g_consoleRadioTest && now - saidAt >= 10000) {
            saidAt = now;
            Serial.printf("[radio] held awake: duty %u, alerting %d, app state %u, update state %u\n",
                          (unsigned)duty, (int)alerting, (unsigned)state, (unsigned)OtaWifi::state());
        }
        if (s_radiosResting) { engine.wakeRadios(); s_radiosResting = false; Serial.println("[radio] awake"); }
        phaseAt = now;
        return;
    }
    if (!s_radiosResting) {
        if (now - phaseAt < onMs) return;
        if (engine.restRadios(duty != 3)) {
            s_radiosResting = true;
            arrivalsAt = bleArrivals();
            Serial.printf("[radio] resting: %s\n", duty == 3 ? (owedMs ? "WiFi off, BLE on, paying back an early window" : "WiFi off, BLE on") : "WiFi and BLE off");
        }
        phaseAt = now;   // either way: a refused rest tries again after another on-window
    } else {
        const uint32_t rested = now - phaseAt;
        // Only with Bluetooth listening, only once a rest has settled, and
        // not on a rest that is paying back the last early one.
        const bool arrival = duty == 3 && !owedMs && rested >= 3000 && rested < offMs &&
                             bleArrivals() != arrivalsAt;
        if (arrival || rested >= offMs + owedMs) {
            owedMs = arrival ? offMs - rested : 0;
            engine.wakeRadios(); s_radiosResting = false; phaseAt = now;
            if (arrival) Serial.printf("[radio] awake early: a new Bluetooth device, %lu s into the rest\n", (unsigned long)(rested / 1000));
            else         Serial.println("[radio] awake (timed)");
        }
    }
}

// The radio self-heal. The watch's radios have gone deaf more than once --
// started, configured, hearing nothing -- sometimes both, sometimes only
// Bluetooth (2026-09-24 at work: WiFi came back by itself, Bluetooth only
// after the crown switched the watch off and on). Bluetooth is the tell: it
// listens nearly all the time, and there is hardly a place with no adverts in
// it. So: two minutes of Bluetooth listening without one advert, at any point
// in the day and not just after boot, and the watch restarts itself.
//
// Never the software kind (ESP.restart): parts of the chip, the radio's
// analog side among them, stay powered through that, and every cure seen so
// far was deeper -- the cable reset of an esptool MAC check (a whole-chip
// reset) and the crown's off-and-on. Firmware cannot reach either. The PMU's
// own "restart the SoC" (reg 0x10 bit 1) was tried first and HUNG the watch
// on the wrist until a crown hard-off (2026-09-24), so it is out. What is
// left is a second of deep sleep: the radio, the CPU and the digital core are
// powered down, and the chip's RTC timer, which needs nothing from the PMU,
// wakes it into a full boot. At most HEAL_MAX in a row: the count clears the
// moment an advert arrives, so a field with no radios in it costs two
// restarts and then waits, rather than looping.
static const uint8_t  HEAL_MAX       = 2;
static const uint32_t HEAL_DEAF_MS   = 120000;   // of Bluetooth listening, not of clock
// Power the chip down for a second and let its own timer bring it back into
// a full boot, leaving `count` in RTC memory (which deep sleep keeps) for the
// next boot to read. The black box gets a battery line first, with why, so a
// morning read-out shows every one of these.
static void twatchPowerCycle(uint8_t count, uint8_t why) {
    twatchBatterySample(why);
    Serial.println("[heal] a second of deep sleep, then a full boot");
    serialFlush();
    g_healWord = HEAL_MAGIC | (uint32_t)count;
    engine.restRadios(true);   // WiFi stopped and Bluetooth's scan asked to stop, as a rest does
    delay(100);
    esp_sleep_enable_timer_wakeup(1000000ULL);
    esp_deep_sleep_start();
}

static bool bleShouldHear() {
    // Resting with Bluetooth off (the 5/30 and 10/60 duties), a raw scan, an
    // update: none of those are the radio's fault.
    if (s_radiosResting && Settings::radioDuty() != 3) return false;
    if (onRawScanScreen() || state == AppState::UPDATE || OtaWifi::state() != OtaWifi::State::OFF || logShareActive()) return false;
    return true;
}
static void twatchRadioHealTick(uint32_t now) {
    static bool     said = false, gaveUp = false;
    static uint32_t lastAdv = 0, lastAt = 0, deafMs = 0;
    if (!said) {
        said = true;
        lastAt = now; lastAdv = advertsSeen();
        if (s_healCount) Serial.printf("[heal] this boot is self-heal restart %u of %u\n", (unsigned)s_healCount, (unsigned)HEAL_MAX);
    }
    const bool forced = g_consoleHeal;
    g_consoleHeal = false;
    if (!forced) {
        if (now - lastAt < 1000) return;
        const uint32_t adv = advertsSeen();
        if (adv != lastAdv) {
            lastAdv = adv; deafMs = 0; gaveUp = false;
            if (s_healCount) {
                Serial.printf("[heal] hearing again after %u self-heal restart(s)\n", (unsigned)s_healCount);
                s_healCount = 0;   // the next deaf spell starts from one
            }
        } else if (bleShouldHear()) {
            deafMs += now - lastAt;
        }
        lastAt = now;
        if (deafMs < HEAL_DEAF_MS) return;
        deafMs = 0;
    }
    if (s_healCount >= HEAL_MAX) {
        if (!gaveUp) Serial.printf("[heal] still deaf after %u restarts; waiting until it hears something\n", (unsigned)s_healCount);
        gaveUp = true;
        return;
    }
    const uint8_t next = (uint8_t)(s_healCount + 1);
    Serial.printf("[heal] Bluetooth deaf: no adverts in %lu s of listening (%lu WiFi frames since boot)%s; restarting (%u of %u)\n",
                  (unsigned long)(HEAL_DEAF_MS / 1000), (unsigned long)wifiFramesSeen(), forced ? " (bench test)" : "",
                  (unsigned)next, (unsigned)HEAL_MAX);
    twatchPowerCycle(next, BlackBox::BATT_WHY_HEAL);
}

// Polled ten times a second: one I2C read of the PMU's interrupt flags. A
// short press of the crown counts as a touch, which is what wakes the screen
// and holds off the timeout; nothing else is bound to it yet.
static void twatchCrownTick(uint32_t now) {
    static uint32_t at = 0;
    if (!s_pmuOk || now - at < 100) return;
    at = now;
    // The haptic driver back to standby once the longest pattern (three
    // buzzes, about 1.5 s) is surely over.
    if (s_drvAwakeAt && now - s_drvAwakeAt > 3000) { s_drvAwakeAt = 0; drvWrite(0x01, 0x40); }
    s_pmu.getIrqStatus();
    if (s_pmu.isPekeyShortPressIrq()) pocketPress(now);
    s_pmu.clearIrqStatus();
}
#endif

#if defined(WAVESHARE_C5)   // not the 3.5" C5: a repeated-start read wedges its bus (sound.cpp, rd())
// ---- the clock chip: the Waveshare C5's PCF85063A on the main I2C bus (Wire,
// 0/1 @400k on the 2.8"), kept by the rechargeable coin cell on the SH1.0
// header (the board trickle-charges it; nothing to do here). Time is at
// registers 0x04..0x0A, the oscillator-stop (OS) flag is bit 7 of the seconds,
// and register 0x03 is a free RAM byte we stamp so a time we set reads back as
// ours, not a blank or a factory chip. ws-prefixed helpers, self-contained.
static uint8_t wsBcd2bin(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0F)); }
static uint8_t wsBin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static int32_t wsDaysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}
static void wsCivilFromDays(int32_t z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = (int)yoe + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y += (m <= 2);
}
static const uint8_t WSRTC_ADDR = 0x51;
static const uint8_t WSRTC_MARK = 0x53;      // our stamp in the RAM byte at 0x03
static bool s_wsRtcLoading = false;

static void wsRtcWrite(uint32_t epoch) {
    if (s_wsRtcLoading) return;
    int y; unsigned mo, d;
    wsCivilFromDays((int32_t)(epoch / 86400u), y, mo, d);
    const uint32_t sod = epoch % 86400u;
    Wire.beginTransmission(WSRTC_ADDR);
    Wire.write(0x00);                                    // one block, from Control_1
    Wire.write(0x00);                                    // 0x00 Control_1: run (STOP=0)
    Wire.write(0x00);                                    // 0x01 Control_2
    Wire.write(0x00);                                    // 0x02 Offset: none
    Wire.write(WSRTC_MARK);                              // 0x03 RAM byte: our mark
    Wire.write(wsBin2bcd((uint8_t)(sod % 60)));          // 0x04 seconds (OS cleared)
    Wire.write(wsBin2bcd((uint8_t)(sod / 60 % 60)));     // 0x05 minutes
    Wire.write(wsBin2bcd((uint8_t)(sod / 3600)));        // 0x06 hours (24h)
    Wire.write(wsBin2bcd((uint8_t)d));                   // 0x07 days
    Wire.write((uint8_t)((epoch / 86400u + 4) % 7));     // 0x08 weekday, 1970-01-01 = Thu
    Wire.write(wsBin2bcd((uint8_t)mo));                  // 0x09 months
    Wire.write(wsBin2bcd((uint8_t)(y % 100)));           // 0x0A years
    const bool ok = Wire.endTransmission() == 0;
    Serial.printf("[rtc] clock chip %s %04d-%02u-%02u %02lu:%02lu UTC\n", ok ? "set to" : "FAILED at",
                  y, mo, d, (unsigned long)(sod / 3600), (unsigned long)(sod / 60 % 60));
}

// 0 when the chip is missing, lost the time (its OS flag), was not set by us
// (the RAM mark), or holds something no build could believe.
static uint32_t wsRtcRead(bool* lost = nullptr, bool* foreign = nullptr) {
    if (lost) *lost = false;
    if (foreign) *foreign = false;
    Wire.beginTransmission(WSRTC_ADDR);
    Wire.write(0x03);                                    // the RAM mark, then the time
    if (Wire.endTransmission(false) != 0) return 0;
    if (Wire.requestFrom(WSRTC_ADDR, (uint8_t)8) != 8) return 0;
    uint8_t r[8];
    for (uint8_t i = 0; i < 8; i++) r[i] = Wire.read();
    if (r[0] != WSRTC_MARK) { if (foreign) *foreign = true; return 0; }   // RAM byte: ours?
    if (r[1] & 0x80) { if (lost) *lost = true; return 0; }                // OS: the backup ran out
    const int y = 2000 + wsBcd2bin(r[7]);
    const unsigned mo = wsBcd2bin(r[6] & 0x1F), d = wsBcd2bin(r[4] & 0x3F);
    if (mo < 1 || mo > 12 || d < 1 || d > 31) return 0;
    const uint32_t days = (uint32_t)wsDaysFromCivil(y, mo, d);
    return days * 86400u + wsBcd2bin(r[3] & 0x3F) * 3600u + wsBcd2bin(r[2] & 0x7F) * 60u + wsBcd2bin(r[1] & 0x7F);
}

// At boot: the chip's time, when it has one worth believing, sets the clock as
// a real answer -- trusted, not the note's guess. Then every accepted setEpoch
// (a GPS fix) writes it back, so the coin cell keeps it across power-offs.
static void wsRtcBegin() {
    bool lost = false, foreign = false;
    const uint32_t t = wsRtcRead(&lost, &foreign);
    if (t) {
        s_wsRtcLoading = true;
        const bool ok = Clock::setEpoch(t) && Clock::isSet();
        s_wsRtcLoading = false;
        Serial.printf("[rtc] clock chip says %lu: %s\n", (unsigned long)t, ok ? "clock set from it" : "not believable");
    } else {
        Serial.printf("[rtc] clock chip has no time (%s)\n", lost ? "backup ran out" : foreign ? "not set by SquachWatch" : "not answering");
    }
    Clock::onSet(wsRtcWrite);
    // A clock the ESP32 already kept across a soft reset goes to a chip that lost it.
    if (!t && Clock::trusted()) wsRtcWrite(Clock::nowEpoch());
}
#endif  // WAVESHARE_C5

// Runtime UART speed -- set per-board in platformio.ini (-DSERIAL_BAUD=...)
// for hardware confirmed to hold a faster rate cleanly; boards without
// an explicit override fall back to this conservative default rather
// than inheriting cyd's verified-fast rate on unverified hardware.
#ifndef SERIAL_BAUD
#define SERIAL_BAUD 921600
#endif

// The serial greeting: serial_hello.h draws it. FIRMWARE_VERSION is stamped
// from the git tag at build time by extra_script.py, never typed in.
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif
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
static void printHello(bool color) {
    bool serious = false;
#if SQW_SERIOUS
    // Read here, not from Settings: at a start they are not loaded yet.
    { Preferences p; if (p.begin("settings", true)) { serious = p.getBool("serious", false); p.end(); } }
#endif
    const SerialHello::Info in = { SQW_ENV, FIRMWARE_VERSION, startedHow(), startedBadly() && g_lastCrash.haveDump, serious };
    SerialHello::print(serialSay, in, color);
}
static void printBootBanner() {
    printHello(false);
    // In the log whoever is recording it, not only for somebody typing CRASH.
    if (startedBadly()) printCrashFacts();
}
// CRASH: what to copy into a report, and where the whole of it is. The lines
// are enough for most; the file holds pieces of memory, so it says so.
static void printCrashHelp() {
    if (!g_lastCrash.haveDump) { serialSay("No crash to report. The last start was a clean one."); return; }
    serialSay("Copy these lines into a report at");
    serialSay("https://github.com/skizzophrenic/SquachWatch-CYD/issues");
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
#if defined(TWATCH_S3)
static void wardriveBegin();
#endif
#if SQW_BOOT_POWEROFF
// ---- the power diary ----------------------------------------------------------
// The last sixteen power events, kept in NVS so they survive deep sleep and a
// flat battery: every boot (with what woke it and where BOOT was), the boot
// living to the main loop and to five and thirty seconds, a POWER OFF being
// asked for, and the moment the board actually slept. A board that "wakes by
// itself and dies a second later" (2026-10-11) leaves its story here.
// POWERLOG on the console prints it, oldest first.
//
// A boot that BOOT woke from POWER OFF also notes each step of setup() it
// gets past (bootStage()), because that is the boot that dies: on 2026-10-12
// one woke, got past the black box and was never heard from again -- the
// screen dimmed for the radios and stayed that way, and BOOT could not wake a
// chip that was not asleep. That boot also has a minder: 30 s without
// reaching the end of setup() and it notes where it stuck and restarts.
enum : uint8_t { PD_BOOT = 1, PD_LOOP, PD_ALIVE5, PD_ALIVE30, PD_OFF_ASKED, PD_SLEEPING, PD_STAGE, PD_STUCK };
struct __attribute__((packed)) PowerEvt { uint16_t seq; uint8_t ev; uint8_t boot0; uint32_t ms; uint16_t a, b; };
static const uint8_t PD_N = 24;
static PowerEvt s_pd[PD_N];
static uint8_t  s_pdAt = 0;
static uint16_t s_pdSeq = 0;
static bool     s_pdLoaded = false;
static void powerDiaryLoad() {
    if (s_pdLoaded) return;
    s_pdLoaded = true;
    Preferences p;
    if (!p.begin("pwrdiary", true)) return;
    if (p.getBytesLength("ev") == sizeof s_pd) p.getBytes("ev", s_pd, sizeof s_pd);
    s_pdAt  = p.getUChar("at", 0) % PD_N;
    s_pdSeq = p.getUShort("seq", 0);
    p.end();
}
static void powerDiaryNote(uint8_t ev, uint16_t a = 0, uint16_t b = 0) {
    powerDiaryLoad();
    s_pd[s_pdAt] = { s_pdSeq, ev, (uint8_t)digitalRead(0), millis(), a, b };
    s_pdAt = (uint8_t)((s_pdAt + 1) % PD_N);
    Preferences p;
    if (!p.begin("pwrdiary", false)) return;
    p.putBytes("ev", s_pd, sizeof s_pd);
    p.putUChar("at", s_pdAt);
    p.end();
}
// First thing in setup(): a new boot number, then the boot itself -- the
// reset reason in `a`, the wake cause in `b`.
static const char* const PD_STAGES[] = { "?", "screen", "touch + sound", "black box", "WiFi starting", "WiFi up",
                                          "Bluetooth init", "Bluetooth scan", "SD card", "mesh", "setup done",
                                          "WiFi mode set", "WiFi re-init", "WiFi started", "WiFi sniffer on" };
static const uint8_t PD_STAGE_N = sizeof PD_STAGES / sizeof PD_STAGES[0];
static volatile uint8_t  s_bootStage = 0;
static volatile uint32_t s_stageAt   = 0;
static volatile bool     s_setupDone = false;
static bool              s_wakeBoot  = false;
void bootStage(uint8_t s) {
    s_bootStage = s;
    s_stageAt   = millis();
    if (s == 10) s_setupDone = true;
    if (s_wakeBoot) powerDiaryNote(PD_STAGE, s);
}
// Watches for a step of setup() that never ends. Every step takes well under
// a second on a good boot; the one after "touch + sound" can hold the update
// check (9 s and a WiFi join), so it gets longer.
static void wakeMinderTask(void*) {
    while (!s_setupDone) {
        vTaskDelay(pdMS_TO_TICKS(250));
        const uint32_t limit = s_bootStage == 2 ? 25000 : 6000;
        if (!s_setupDone && millis() - s_stageAt > limit) {
            powerDiaryNote(PD_STUCK, s_bootStage);
            esp_restart();
        }
    }
    vTaskDelete(NULL);
}
static void powerDiaryBoot() {
    powerDiaryLoad();
    s_pdSeq++;
    Preferences p;
    if (p.begin("pwrdiary", false)) { p.putUShort("seq", s_pdSeq); p.end(); }
    powerDiaryNote(PD_BOOT, (uint16_t)g_resetReason,
                   (uint16_t)(s_wokeFromOff ? s_offWakeCause : esp_sleep_get_wakeup_cause()));
    s_wakeBoot = g_resetReason == ESP_RST_DEEPSLEEP;
    s_stageAt  = millis();
    // On core 0, away from setup(): whatever setup() is stuck in, this still runs.
    if (s_wakeBoot) xTaskCreatePinnedToCore(wakeMinderTask, "wakeminder", 4096, nullptr, 1, nullptr, 0);
}
static void powerDiaryTick(uint32_t now) {
    static uint8_t said = 0;
    if (said == 0) { said = 1; powerDiaryNote(PD_LOOP); }
    if (said == 1 && now > 5000)  { said = 2; powerDiaryNote(PD_ALIVE5); }
    if (said == 2 && now > 30000) { said = 3; powerDiaryNote(PD_ALIVE30); }
}
static void powerDiaryPrint() {
    powerDiaryLoad();
    static const char* const EV[] = { "?", "BOOT", "LOOP", "ALIVE 5s", "ALIVE 30s", "OFF ASKED", "SLEEPING", "PAST", "STUCK" };
    Serial.println("[powerlog] oldest first: boot#, event, ms since boot, BOOT pin (0 = pressed), detail");
    for (uint8_t i = 0; i < PD_N; i++) {
        const PowerEvt& e = s_pd[(s_pdAt + i) % PD_N];
        if (!e.ev) continue;
        char d[48] = "";
        if (e.ev == PD_BOOT) snprintf(d, sizeof d, "reset %u, wake cause %u%s", e.a, e.b, e.b == 2 ? " (BOOT pin)" : "");
        else if (e.ev == PD_OFF_ASKED) snprintf(d, sizeof d, "%s", e.a ? "console" : "button");
        else if (e.ev == PD_SLEEPING) snprintf(d, sizeof d, "waited %u ms for release", e.a);
        else if (e.ev == PD_STAGE || e.ev == PD_STUCK)
            snprintf(d, sizeof d, "%s%s", e.ev == PD_STUCK ? "after " : "", PD_STAGES[e.a < PD_STAGE_N ? e.a : 0]);
        Serial.printf("[powerlog] #%u %-9s %7lu ms  pin %u  %s\n", e.seq, EV[e.ev < 9 ? e.ev : 0], (unsigned long)e.ms, e.boot0, d);
    }
}
volatile bool g_consolePowerLog = false;
#endif

// ---- text straight at the panel ----------------------------------------------
// Three screens write at the panel rather than into the frame: the update
// check at boot, the calibration-reset prompt and the charge screen. On the
// Freenove 3.5" the panel is not TFT_eSPI's to write -- its text lands on the
// QSPI bus as a green hash (seen on the board 2026-10-11) -- so there they
// draw into the frame and push it, once the frame exists. Everywhere else
// PANEL is the panel and panelShow() is nothing, which is what they did.
static inline void pushFrame(int x, int y);
#if SQW_PUSH_QSPI
#define PANEL ((TFT_eSPI&)frame)
static bool panelTextOk() { return frameBufferOk && frame.created(); }
// Pushed the plain, waiting way rather than handed to the push task: these
// screens are drawn once and then nothing draws for a while, and the task's
// route swaps the frame out from under the caller for the NEXT frame, which
// here never comes. Every row, too (invalidate): the panel is about to show
// something nothing drew its way to.
static void panelShow() {
    if (!panelTextOk()) return;
    FramePush::asyncWait();
    FramePush::invalidate();
    FramePush::newFrame();
    const bool ok = FramePush::push(tft, frame.buf(), frame.bufW(), frame.bufH(), 0, 0);
    if (!ok) pushFrame(0, 0);
    Serial.printf("[panel] text screen: push %s, %ld rows of %ux%u (panel %dx%d rot %u, cpu %u MHz)\n",
                  ok ? "ok" : "DECLINED", (long)FramePush::lastRows(), (unsigned)frame.bufW(), (unsigned)frame.bufH(),
                  tft.width(), tft.height(), (unsigned)tft.getRotation(), (unsigned)getCpuFrequencyMhz());
}
#else
#define PANEL tft
static bool panelTextOk() { return true; }
static void panelShow()   {}
#endif

#if SQW_SD_SAVE
// Work on the store, and a restart to read what is in it now. Said on the
// panel itself: it takes a second or two, and the buffer is not drawn meanwhile.
static void storeWorkAndRestart(const char* m, bool (*work)()) {
    if (panelTextOk()) {
        PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
        PANEL.setTextFont(1);
        PANEL.setTextSize(1);
        PANEL.setTextColor(Theme::CYAN, Theme::BG);
        PANEL.setCursor((tft.width() - PANEL.textWidth(m)) / 2, tft.height() / 2 - 4);
        PANEL.print(m);
        panelShow();
    }
#if defined(ARDUINO_ARCH_ESP32)
    const bool ok = work();
    Serial.printf("[save] %s, restarting\n", ok ? "done" : "NOT done");
    delay(ok ? 600 : 1500);
    esp_restart();
#else
    work();
#endif
}
static void loadSaveAndRestart() { storeWorkAndRestart("PUTTING IT ALL BACK...", SdSave::load); }
static void makeRoomAndRestart() { storeWorkAndRestart("MAKING ROOM...", [] { return StoreRoom::clearOthers() > 0; }); }
#endif

#if defined(TAB5)
// ---- Tab5: the one-time radio update ---------------------------------------
// A Tab5 from the box runs M5Stack's firmware on its C6 radio chip, which
// links but cannot sniff. When the link came up and the hello did not answer,
// this asks once per boot: UPDATE RADIO writes our C6 image (carried inside
// this firmware) and restarts; LATER boots on with the radio off. Two writes
// that never brought a hello and it stops offering: the C6 has no way back
// from a bad image short of soldered wires, so it is never written blind or
// in a loop.
static void tab5RadioScreen(const char* head, const char* l1, const char* l2, const char* l3,
                            const char* bLeft, const char* bRight, int pct) {
    TFT_eSPI& t = *canvas;
    const int w = t.width(), h = t.height();
    t.fillScreen(Theme::BG);
    t.setTextFont(1);
    t.setTextSize(4);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor((w - t.textWidth(head)) / 2, h / 6);
    t.print(head);
    t.setTextSize(2);
    t.setTextColor(Theme::WHITE, Theme::BG);
    int y = h / 6 + 70;
    for (const char* l : { l1, l2, l3 }) {
        if (l && *l) { t.setCursor((w - t.textWidth(l)) / 2, y); t.print(l); }
        y += 34;
    }
    if (pct >= 0) {
        const int bw = w * 2 / 3, bx = (w - bw) / 2, by = y + 20;
        t.drawRect(bx, by, bw, 28, Theme::CYAN);
        t.fillRect(bx + 3, by + 3, (bw - 6) * pct / 100, 22, Theme::CYAN);
    }
    const int bh = 70, by = h - bh - 30, bw = w / 3;
    if (bLeft)  Theme::drawButton(t, w / 2 - bw - 20, by, bw, bh, bLeft, false, 2);
    if (bRight) Theme::drawButton(t, w / 2 + 20, by, bw, bh, bRight, false, 2);
    if (canvas != &tft) pushFrame(0, 0);
}

// Which of the two buttons tab5RadioScreen drew a tap landed on: -1 none,
// 0 left, 1 right. Waits for a whole tap (down, then up), or, given a time,
// until that has gone by with nobody there.
static int tab5RadioWaitTap(uint32_t forMs = 0) {
    const uint32_t from = millis();
    const int w = tft.width(), h = tft.height(), bh = 70, by = h - bh - 30, bw = w / 3;
    bool down = false; int x = 0, y = 0;
    for (;;) {
        if (forMs && !down && millis() - from > forMs) return -1;
        TouchPoint tp = pollTouch();
        if (tp.valid) { down = true; x = tp.x; y = tp.y; }
        else if (down) {
            down = false;
            if (y >= by && y < by + bh) {
                if (x >= w / 2 - bw - 20 && x < w / 2 - 20) return 0;
                if (x >= w / 2 + 20 && x < w / 2 + 20 + bw) return 1;
            }
        }
        delay(20);
    }
}

static uint32_t s_radioPctAt = 0;
static void tab5RadioProgress(uint32_t done, uint32_t total) {
    // A frame every few hundred milliseconds is plenty, and keeps the push
    // from slowing the write.
    const uint32_t now = millis();
    if (done < total && now - s_radioPctAt < 300) return;
    s_radioPctAt = now;
    char l[40];
    snprintf(l, sizeof l, "%lu of %lu KB", (unsigned long)(done / 1024), (unsigned long)(total / 1024));
    tab5RadioScreen("UPDATING RADIO", "Writing the radio's firmware.", "Keep the " TAB5_NAME " plugged in.", l,
                    nullptr, nullptr, (int)(done * 100 / total));
}

static void tab5RadioUpdatePrompt(const char* wants = nullptr) {   // the screen that needs it, or nullptr at boot
    // At boot, a radio that works but runs an older image than this firmware
    // carries: offered, never insisted on, and it does not hold up a unit
    // nobody is standing at.
    const bool newer = !wants && Tab5Radio::offerCurrentUpdate();
    if (!Tab5Radio::needsUpdate()) return;
    if (Tab5Radio::updateTries() >= 2) {
        Serial.println("[c6] radio update tried twice without a hello; not offering again (" TAB5_DOCS ")");
        tab5RadioScreen("RADIO UPDATE", "The radio update did not take, twice.", "SquachWatch runs without WiFi and",
                        "Bluetooth. See " TAB5_DOCS " for help.", nullptr, "OK", -1);
        tab5RadioWaitTap();
        return;
    }
    char needs[48];
    if (wants) snprintf(needs, sizeof needs, "%s needs newer firmware on", wants);
    if (wants)
        tab5RadioScreen("RADIO UPDATE", needs, "this " TAB5_NAME "'s radio. One update, about a",
                        "minute, then the " TAB5_NAME " restarts.", "LATER", "UPDATE", -1);
    else if (newer)
        tab5RadioScreen("RADIO UPDATE", "A fix for this " TAB5_NAME "'s radio: a broken", "WiFi signal nearby could crash it. About a",
                        "minute, then the " TAB5_NAME " restarts.", "LATER", "UPDATE", -1);
    else
        tab5RadioScreen("RADIO UPDATE", "This " TAB5_NAME "'s radio still runs its", "factory firmware. One update, about a",
                        "minute, and it hears WiFi and Bluetooth.", "LATER", "UPDATE", -1);
    const int tap = tab5RadioWaitTap(newer ? 30000 : 0);
    if (newer && tap != 1) {
        Tab5Radio::laterCurrentUpdate(tap == 0);     // nobody there: ask again next start
        Serial.println(tap == 0 ? "[c6] newer radio image: LATER" : "[c6] newer radio image: nobody answered");
        return;
    }
    if (tap != 1) {
        Serial.println(wants ? "[c6] radio update for a screen: LATER" : "[c6] radio update: LATER; booting with the radio off");
        return;
    }
    char why[64] = "";
    s_radioPctAt = 0;
    tab5RadioProgress(0, Tab5Radio::imageSize());
    if (Tab5Radio::update(tab5RadioProgress, why, sizeof why)) {
        tab5RadioScreen("RADIO UPDATED", "Restarting to use it.", "", "", nullptr, nullptr, 100);
        delay(1500);
        ESP.restart();
    }
    tab5RadioScreen("RADIO UPDATE", "It did not work:", why, "Nothing changed. Try again next boot.", nullptr, "OK", -1);
    tab5RadioWaitTap();
}
#endif

#if SQW_PUSH_BEAM
// Which line the panel is refreshing, along its long side, then a few that are
// not seen. (Measured on the 3.5", 2026-12-29: 484 lines, 17.15 ms, and 36 us to
// ask at 16 MHz. At 6 MHz the answer comes back wrong. The day after, 324 lines:
// the 2.8" Freenove S3 11.82 ms, the Marauder V8 8.76.)
static int panelLine() {
    SPIClass& bus = tft.getSPIinstance();
    bus.beginTransaction(SPISettings(16000000, MSBFIRST, SPI_MODE0));
    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, LOW);  bus.transfer(0x45);
    digitalWrite(TFT_DC, HIGH);
    uint32_t v = 0; for (int i = 0; i < 3; i++) v = v << 8 | bus.transfer(0);
    digitalWrite(TFT_CS, HIGH);
    bus.endTransaction();
    return (int)(v >> 7 & 511);
}
#endif
#if SQW_SPECTRUM
// SPECTRUM's picture, a strip of rows at a time, straight to the glass.
#if defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO) || defined(WS_S3_AMOLED175)
#define SPEC_QSPI 1        // four-lane panels, sent to by their own drivers
#else
#define SPEC_QSPI 0
#endif
#if defined(WS_S3_AMOLED175)
// The round one: a 240 x 240 picture shown at 4/3, in whole steps of ROW_ALIGN
// dots each way (ws_s3_amoled175_board.h). A strip starts and ends anywhere, so
// the picture is kept, and what a strip touches goes out from that.
static uint16_t* s_specDma = nullptr;
static uint16_t* s_specAll = nullptr;
static void spectrumStrip(int x, int y, int w, int n, uint16_t* px) {
    using namespace WsAmoled;
    if (!s_specAll) s_specAll = (uint16_t*)heap_caps_calloc(LOGICAL * LOGICAL, 2, MALLOC_CAP_SPIRAM);
    if (!s_specDma || !s_specAll || x < 0 || y < 0 || x + w > LOGICAL || y + n > LOGICAL) return;
    for (int j = 0; j < n; j++) memcpy(s_specAll + (y + j) * LOGICAL + x, px + j * w, w * 2);
    auto up = [](int v) { v = (v + ROW_ALIGN - 1) / ROW_ALIGN * ROW_ALIGN; return v < LOGICAL ? v : LOGICAL; };
    const int x0 = logicalToPhys(x / ROW_ALIGN * ROW_ALIGN), x1 = logicalToPhys(up(x + w)) - 1;
    const int y0 = logicalToPhys(y / ROW_ALIGN * ROW_ALIGN), y1 = logicalToPhys(up(y + n)) - 1;
    const int across = x1 - x0 + 1;
    Co5300::wait();
    Co5300::setWindow(x0, y0, x1, y1);
    for (int top = y0; top <= y1; top += 16) {
        const int rows = y1 - top + 1 < 16 ? y1 - top + 1 : 16;
        uint16_t* d = s_specDma;
        for (int r = top; r < top + rows; r++) {
            const uint16_t* s = s_specAll + (r - ORIGIN) * DEN / NUM * LOGICAL;
            for (int c = x0; c <= x1; c++) *d++ = s[(c - ORIGIN) * DEN / NUM];
        }
        Co5300::queuePixels(s_specDma, (size_t)rows * across, top == y0);
        Co5300::wait();
    }
}
#elif SPEC_QSPI
static uint16_t* s_specDma = nullptr;
static void spectrumStrip(int x, int y, int w, int n, uint16_t* px) {
    const size_t all = (size_t)w * n;
    if (!s_specDma || all > 480 * 22) return;
    // The panel is always addressed upright: turned here, as FramePush does.
    const uint8_t rot = tft.getRotation() & 3;
    int32_t x0, y0, pw, ph;
    QspiTFT::toPanel(rot, x, y, w, n, x0, y0, pw, ph);
    QspiPanel::wait();
    uint16_t* d = s_specDma;
    if (rot == 0)      memcpy(d, px, all * 2);
    else if (rot == 2) for (size_t i = 0; i < all; i++) d[i] = px[all - 1 - i];
    else for (int r = 0; r < w; r++) {
        const uint16_t* s = rot == 1 ? px + (size_t)(n - 1) * w + r : px + (w - 1 - r);
        const int step = rot == 1 ? -w : w;
        for (int c = 0; c < n; c++, s += step) *d++ = *s;
    }
    QspiPanel::setWindow(x0, y0, x0 + pw - 1, y0 + ph - 1);
    QspiPanel::queuePixels(s_specDma, all, true);
}
#elif defined(TAB5)
static void spectrumStrip(int, int y, int w, int n, uint16_t* px) { Tab5Blit::strip565(y, w, n, px); }
#else
#if defined(FREENOVE_S3)
// One strip goes out by itself while the next is drawn. At 40 MHz the wire is a
// third of the frame, and the plain push stands and watches it.
static uint16_t* s_specDma = nullptr;
static const size_t SPEC_DMA_PX = 480 * 22;
#endif
#if defined(CYD35)
// The panel's port fetches a strip by itself while the next one is painted:
// waiting for it was 23 ms of a 60 ms frame. By the chip's own registers, as the
// library's way (initDMA()) wants 3 KB, and there are not 3 KB to be had.
#include <rom/lldesc.h>
#include <soc/dport_reg.h>
#include <soc/spi_reg.h>
static bool s_specGoing = false;
constexpr int SPEC_REFRESH = 17150;           // one refresh of the panel, us
// How the part of a page that is being sent keeps clear of the refresh, and how
// each part did: `early` and `late` say where the refresh has to be at its start.
static struct { int16_t early[8], late[8]; int8_t part; int at, earlyNow, lateNow; uint32_t began, parts, torn; } s_beam = { {}, {}, -1, 0, 0, 0, 0, 0, 0 };
static void spectrumWait() { while (READ_PERI_REG(SPI_CMD_REG(SPI_PORT)) & SPI_USR) {} }
static void spectrumFlush() {                 // before anything else uses the bus: the touch chip is on it too
    if (!s_specGoing) return;
    spectrumWait();
    WRITE_PERI_REG(SPI_DMA_OUT_LINK_REG(SPI_PORT), 0);
    tft.endWrite();
    s_specGoing = false;
}
static void spectrumStrip(int x, int y, int w, int n, uint16_t* px) {
    static lldesc_t list[6];
    const uint32_t PARTS = SPI_OUT_RST | SPI_IN_RST | SPI_AHBM_RST | SPI_AHBM_FIFO_RST;
    if (!s_specGoing) {
        DPORT_SET_PERI_REG_MASK(DPORT_PERIP_CLK_EN_REG, DPORT_SPI_DMA_CLK_EN);
        DPORT_CLEAR_PERI_REG_MASK(DPORT_PERIP_RST_EN_REG, DPORT_SPI_DMA_RST);
        DPORT_SET_PERI_REG_BITS(DPORT_SPI_DMA_CHAN_SEL_REG, 3, 2, (SPI_PORT - 1) * 2);
        tft.startWrite();
        s_specGoing = true;
    }
    spectrumWait();
    WRITE_PERI_REG(SPI_DMA_OUT_LINK_REG(SPI_PORT), 0);
    if (s_beam.part >= 0) {
        const bool lie = tft.width() > tft.height(); int a = lie ? x : y, e = a + (lie ? w : n);
        if (tft.getRotation() >= 2) { const int was = a; a = 480 - e; e = 480 - was; }
        const int now = (int)(micros() - s_beam.began), gone = now + w * n * 16 / (SPI_FREQUENCY / 1000000) + 40;
        const int late = gone - a * SPEC_REFRESH / 484, early = e * SPEC_REFRESH / 484 - now;
        if (late > s_beam.lateNow) s_beam.lateNow = late;
        if (early > s_beam.earlyNow) s_beam.earlyNow = early;
    }
    tft.setAddrWindow(x, y, w, n);
    int left = w * n * 2, k = 0; uint8_t* p = (uint8_t*)px;
    for (; left > 0 && k < 6; k++) {
        lldesc_t& d = list[k]; const int m = left > 4092 ? 4092 : left;
        d.size = d.length = m; d.offset = 0; d.sosf = 0; d.eof = left <= m; d.owner = 1; d.buf = p; d.qe.stqe_next = left <= m ? nullptr : &list[k + 1];
        p += m; left -= m;
    }
    spectrumWait();
    SET_PERI_REG_MASK(SPI_DMA_CONF_REG(SPI_PORT), PARTS);
    CLEAR_PERI_REG_MASK(SPI_DMA_CONF_REG(SPI_PORT), PARTS);
    SET_PERI_REG_MASK(SPI_DMA_CONF_REG(SPI_PORT), SPI_OUT_DATA_BURST_EN | SPI_OUTDSCR_BURST_EN);
    WRITE_PERI_REG(SPI_DMA_OUT_LINK_REG(SPI_PORT), ((uint32_t)list & SPI_OUTLINK_ADDR) | SPI_OUTLINK_START);
    WRITE_PERI_REG(SPI_MOSI_DLEN_REG(SPI_PORT), (uint32_t)w * n * 16 - 1);
    // Not before the first of it is here (bit 30: its 64 bytes are full). The wire
    // does not wait, and what comes late lands a few dots to the side: one dot in
    // three was in the wrong place, 2026-12-29, read back from the panel.
    for (int i = 0; i < 400 && !(READ_PERI_REG(SPI_DMA_RSTATUS_REG(SPI_PORT)) & 1u << 30); i++) {}
    SET_PERI_REG_MASK(SPI_CMD_REG(SPI_PORT), SPI_USR);
}
// Each part of a page is begun where the refresh that is running stays ahead of
// it to the end and the next one does not catch up: then none of them ever shows
// half of one frame and half of another. How each part gets on is noted as it is
// sent (spectrumStrip()), so where that is comes from the last few times.
static int beamAt() { return panelLine() * SPEC_REFRESH / 484; }
static int beamUntil(int p) {
    spectrumFlush();
    int from = s_beam.early[p] + 400, to = SPEC_REFRESH - s_beam.late[p] - 400; if (from < 0) from = 0;
    if (to < from) return 0;                             // too much for two refreshes: nothing to wait for
    const int at = beamAt();
    return at < from ? from - at : at > to ? SPEC_REFRESH - at + from : 0;
}
static bool beamStart(int p) {
    const int wait = beamUntil(p); const uint32_t t0 = micros();
    if (wait > 2000) delay(wait / 1000 - 1);
    while ((int)(micros() - t0) < wait) {}
    s_beam.at = beamAt(); s_beam.began = micros(); s_beam.part = (int8_t)p; s_beam.lateNow = s_beam.earlyNow = -SPEC_REFRESH;
    return tft.getRotation() >= 2;                       // upside down, the refresh runs from the far end
}
static void beamStop() {
    spectrumFlush();
    auto learn = [](int16_t& was, int now) { was = (int16_t)(now > was ? now : was + (now - was) / 32); };     // up at once, down slowly
    if (s_beam.lateNow > -SPEC_REFRESH) {                // (nothing had changed: nothing to learn)
        s_beam.parts++; if (s_beam.at < s_beam.earlyNow || s_beam.at > SPEC_REFRESH - s_beam.lateNow) s_beam.torn++;
        learn(s_beam.late[s_beam.part], s_beam.lateNow); learn(s_beam.early[s_beam.part], s_beam.earlyNow);
    }
    s_beam.part = -1;
}
static const SpectrumBeam SPEC_BEAM = { beamUntil, beamStart, beamStop };
static const SpectrumBeam* const spectrumBeam = &SPEC_BEAM;
#else
static void spectrumFlush() {
#if defined(NM_CYD_C5)
    FramePush::stripWait(tft);
#endif
}
static constexpr const SpectrumBeam* spectrumBeam = nullptr;
#if defined(CORES3)
// M5Stack's library has the panel, and TFT_eSPI's own bus goes nowhere.
static void spectrumStrip(int x, int y, int w, int n, uint16_t* px) { tft.pushStrip(x, y, w, n, px); }
#else
static void spectrumStrip(int x, int y, int w, int n, uint16_t* px) {
#if defined(FREENOVE_S3)
    if (s_specDma && (size_t)w * n <= SPEC_DMA_PX) {
        tft.dmaWait();
        memcpy(s_specDma, px, (size_t)w * n * 2);
        tft.setAddrWindow(x, y, w, n);
        tft.pushPixelsDMA(s_specDma, (uint32_t)w * n);
        return;
    }
#endif
#if defined(NM_CYD_C5)
    if (FramePush::stripSend(tft, x, y, w, n, px)) return;
#endif
    const bool sw = tft.getSwapBytes();
    tft.setSwapBytes(false);                 // they come in wire order
    tft.startWrite();
    tft.setAddrWindow(x, y, w, n);
    tft.pushPixels(px, (uint32_t)w * n);
    tft.endWrite();
    tft.setSwapBytes(sw);
}
#endif
#endif
#endif
// The same strips down the console: SHOT, for a screen with no frame to read.
static void spectrumShot(int, int y, int w, int n, uint16_t* px) {
    static const char HX[] = "0123456789abcdef";
    char b[65];
    for (int j = 0; j < n; j++) {
        Serial.printf("#R%d:", y + j);
        for (int x = 0; x < w;) {
            int k = 0;
            for (; k < 64 && x < w; x++) { const uint16_t v = px[j * w + x]; b[k++] = HX[v >> 4 & 15]; b[k++] = HX[v & 15]; b[k++] = HX[v >> 12]; b[k++] = HX[v >> 8 & 15]; }
            Serial.write((const uint8_t*)b, k);
        }
        Serial.println();
    }
}

#if defined(CONFIG_IDF_TARGET_ESP32) || defined(CONFIG_IDF_TARGET_ESP32S3)
// The other core listens to the next sweep while this one draws the last. A
// CYD has no 3 KB in one piece for a task of its own here, so it is a job for
// the timer task: that one has 4 KB, core 0, and nothing else to do.
static esp_timer_handle_t s_specEar = nullptr;
static TaskHandle_t s_specEye = nullptr;
static bool s_specOut = false;             // a sweep is under way over there
static void spectrumEar(void*) { SpectrumEngine::listen(); xTaskNotifyGive(s_specEye); }
static bool spectrumEarGo() {
    if (!s_specEye) {
        s_specEye = xTaskGetCurrentTaskHandle();
        esp_timer_create_args_t a = {};
        a.callback = spectrumEar; a.name = "ear";
        if (esp_timer_create(&a, &s_specEar) != ESP_OK) s_specEar = nullptr;
    }
    return s_specOut = s_specEar && esp_timer_start_once(s_specEar, 1) == ESP_OK;
}
static bool spectrumEarDone() {
    if (!s_specOut || !ulTaskNotifyTake(pdTRUE, 0)) return false;
    s_specOut = false;
    return true;
}
// Never restart in the middle of a capture: the radio has a bank of the chip's
// memory then, and a restart does not take it back.
static void spectrumHush() {
#if defined(FREENOVE_S3)
    if (s_specDma) { tft.dmaWait(); tft.endWrite(); free(s_specDma); s_specDma = nullptr; }
#endif
    if (s_specOut) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(500));
}
#else
static constexpr bool s_specOut = false;
static bool spectrumEarGo() { return false; }
static bool spectrumEarDone() { return false; }
static void spectrumHush() {}
#endif
// A sweep every 80 ms, however fast the drawing is: what tells a camera from a
// router counts sweeps, and so does everything that moves. True when there is
// a new one.
static bool spectrumListen() {
    static uint32_t due = 0;
    const uint32_t now = millis();
    bool got = spectrumEarDone();
    if (!s_specOut && (int32_t)(now - due) >= 0) {
        due = now - due > 80 ? now + 80 : due + 80;
        if (got) { SpectrumEngine::take(now); spectrumEarGo(); return true; }
        if (!spectrumEarGo()) { SpectrumEngine::listen(); got = true; }
    }
    if (got) SpectrumEngine::take(now);
    return got;
}

// The whole of a SPECTRUM boot: listen, draw, until BACK.
[[noreturn]] static void spectrumRun() {
    const int w = tft.width(), h = tft.height();
    SpectrumModel::reset();
    SpectrumSigs::reset();
#if SPEC_QSPI
    s_specDma = (uint16_t*)heap_caps_malloc(480 * 22 * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_specDma) Serial.println("[spectrum] no memory for the panel's buffer");
#elif defined(FREENOVE_S3)
    if (tft.initDMA(false) || tft.DMA_Enabled) s_specDma = (uint16_t*)heap_caps_malloc(SPEC_DMA_PX * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (s_specDma) { tft.setSwapBytes(false); tft.startWrite(); }
#endif
#if defined(TAB5)
    // The C6 takes a few seconds to come up, and the link with it.
    tab5RadioScreen("SPECTRUM", "Tuning in...", "", "", nullptr, nullptr, -1);
#endif
    if (!uiSpectrumInit(&tft, w, h)) Serial.println("[spectrum] no memory for the picture");
    const bool up = SpectrumEngine::begin();
    Serial.printf("[spectrum] %s; heap %u/%u\n", up ? "listening" : SdrRadio::lastError(),
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    if (!up) spectrumRestart(false);
    // Read twice a pass, or a quick tap falls between two of them; and a
    // finger is only gone after two empty looks, which a resistive panel's
    // dropouts in the middle of a drag are not.
    int tx = 0, ty = 0, gone = 2;
    auto hands = [&]() {
        const TouchPoint tp = pollTouch();
        if (tp.valid) { tx = tp.x; ty = tp.y; gone = 0; } else if (gone < 2) gone++;
        if (uiSpectrumTouch(gone < 2, tx, ty, millis())) { spectrumHush(); spectrumRestart(false); }
    };
    uint32_t shown = 0, said = millis();
    for (;;) {
        if (spectrumListen()) {
            SpectrumSigs::endSweep(millis());
            uiSpectrumPushRow(millis());
        }
        hands();
        const uint32_t t0 = micros();
#if defined(TAB5)
        uiSpectrumDraw(spectrumStrip, millis(), true);      // strip565() finds what changed by itself, and has to see it all
#else
#if !SPEC_QSPI
        uiSpectrumDraw(spectrumStrip, millis(), false, spectrumBeam);
        spectrumFlush();
#else
        uiSpectrumDraw(spectrumStrip, millis());
#endif
#endif
        const uint32_t t1 = micros();
        shown++;
        hands();
        if (millis() - said >= 5000) {
            char a[40], b[48];
            SpectrumModel::headline(a, sizeof a, b, sizeof b);
            Serial.printf("[spectrum] %.1f fps sweep %u us tune %u draw %u floor %.1f lost %u heap %u/%u | %s | %s |",
                          shown * 1000.0f / (millis() - said), (unsigned)SpectrumEngine::sweepUs, (unsigned)SpectrumEngine::tuneUs,
                          (unsigned)(t1 - t0), SpectrumEngine::floorDb, (unsigned)SpectrumEngine::lost,
                          (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(), a, b);
#if defined(CYD35)
            Serial.printf(" TORN %u of %u |", (unsigned)s_beam.torn, (unsigned)s_beam.parts); s_beam.torn = s_beam.parts = 0;
#endif
            for (int i = 0; i < SpectrumSigs::count(); i++) {
                const auto& q = SpectrumSigs::at(i);
                SpectrumSigs::name(q, b, sizeof b);
                Serial.printf(" %s %u%%", b, q.sure);
            }
            Serial.println();
            said = millis(); shown = 0;
        }
        while (Serial.available()) {
            const int k = Serial.read();
            if (k == 'B') { spectrumHush(); spectrumRestart(false); }     // BACK, from the console
            if (k == 'S') {
#if defined(SQW_S3) || defined(TAB5)
                Serial.setTxTimeoutMs(250);            // see consoleFrameShot()
#endif
                Serial.printf("#SHOT %d %d rgb565\n", w, h);
                uiSpectrumDraw(spectrumShot, millis(), true);
                Serial.println("#SHOT END");
#if defined(SQW_S3) || defined(TAB5)
                Serial.setTxTimeoutMs(0);
#endif
            } else uiSpectrumKey((char)k);
        }
        delay(1);
    }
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
#if defined(CROWPANEL7) || defined(CYD32C) || defined(CYD35C) || defined(SQW_SMALL) || defined(FREENOVE_S3_35) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(TAB5) || defined(WAVESHARE_C5) || defined(WS_C5_35) || defined(FREENOVE_S3) || defined(CORES3) || defined(WS_S3_AMOLED175)
        // The GT911 (and the ST77922's touch, and the Waveshare C5's FT6336)
        // is neither of the two below; the two-way dispatch polled a
        // capacitive controller that is not on this bus, a hundred bus errors
        // a boot. For WS_C5_35 that was the boot Error-259 flood: rawReadCap()
        // hits the generic CapTouch (addr 0x15, never begun, no C5 per-read
        // fix); readTouchRaw() routes to WsTouch with it. The Freenove 2.8"
        // with no FT6336 (FNK0104A, ES3N28P) has no XPT2046 either:
        // readTouchRaw() says nothing touched.
        return readTouchRaw(a, b);
#else
        return usingCapTouch ? rawReadCap(a, b) : rawReadResistive(a, b);
#endif
    };
    for (const uint32_t t0 = millis(); millis() - t0 < 800; delay(10)) if (!down()) return;
#if defined(TAB5)
    tab5ForgetScreen();   // the SCREEN CHECK then runs again
#else
    TouchCal::reset();
#endif
#if defined(TOUCH_ON_DISPLAY_BUS) || defined(CYD35R)
    // TouchCal::reset() clears the Fit and the 2.8"-style calibration; these
    // boards' old TFT_eSPI blobs live in a namespace of their own, and SKIP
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
#if defined(ARDUINO_ARCH_ESP32) && !defined(CROWPANEL7) && (!defined(TAB5) || !defined(CROWPANEL_P4))
    g_frameSprite = &frame;   // the Tab5 too, for ALLEY CAT's alley, which is drawn straight into this buffer
#endif
#if SQW_BOOT_POWEROFF
    // POWER OFF's wake: straight into a restart (see WAKERESTART_MAGIC).
    // Before the breadcrumb is read, so it is still there for the boot after.
    if (esp_reset_reason() == ESP_RST_DEEPSLEEP) {
        g_wakeRestart = WAKERESTART_MAGIC | (uint8_t)esp_sleep_get_wakeup_cause();
        esp_restart();
    }
#endif
    // Before anything else can allocate: the breadcrumb has to be read out
    // while it is still the previous life's, not this one's.
    crashReportInit();
#if SQW_SPECTRUM
    takeSpecBoot();   // the capture bank, before anything else can land on it
#endif
    Serial.begin(SERIAL_BAUD);
#if SQW_BOOT_POWEROFF
    // POWER OFF left BOOT's pad on the RTC side for its wake, and a pad on
    // the RTC side reads nothing on the ordinary GPIO path. Hand it back
    // before anything reads the button.
    rtc_gpio_deinit(GPIO_NUM_0);
#endif
#if SQW_BOOT_BTN
    pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);   // BOOT: see bootButtonTick()
#endif
#if SQW_BOOT_POWEROFF
    powerDiaryBoot();
#endif
#if defined(SQW_S3) || (defined(TAB5) && !defined(CROWPANEL_P4)) || defined(WAVESHARE_C5)
    // Native USB: with nothing reading the port, every print would otherwise
    // wait its full timeout for a host, and after the chatty first-boot
    // calibration the loop crawled so slowly the screen looked frozen black.
    // Drop the bytes instead when nobody is listening. (The Tab5 showed the
    // same thing on 2026-10-19: laggy and freezing only while on the cable.)
    Serial.setTxTimeoutMs(0);
    delay(200);   // the port is the chip's own: give the computer a moment to find it
#endif
    Serial.println();
#if defined(MEOWKIT)
    // Before anything opens NVS: the maker's leftovers out, once.
    MeowKit::firstInstallClean();
#endif
    printBootBanner();
    FastMem::begin();   // the program chip at 80 MHz, on a board that has passed its own test (fastmem.h)
#if defined(TWATCH_S3)
    twatchPowerUp();
    uiClearSetBatterySource(twatchBatteryState);
#endif
#if defined(E32R28T)
    Sound::begin();   // Park the active-low amplifier before the status light starts.
    uiClearSetBatterySource(e32r28tBattery);
#endif
#if defined(WS_S3_35)
    Ws35::powerUp();   // before tft.init(): the panel's reset is on the expander
#endif
#if defined(M5TOUGH)
    M5Tough::powerUp();   // before tft.init(): the panel is on a rail of the power chip
    uiClearSetBatterySource(M5Tough::batteryState);
#endif
#if defined(STICKS3)
    sticksPowerUp();
#endif
#if defined(TDECK_PLUS)
    tdeckPowerUp();
#endif
#if defined(MEOWKIT)
    // The rails, then the expander that holds the panel's reset and chip
    // select: nothing on the SPI bus answers until this has run.
    if (!MeowKit::begin()) Serial.println("[meowkit] board bring-up FAILED: expect no picture");
    MeowKit::scanBus();
#endif
#if defined(CYD35) || defined(NM_CYD_C5) || defined(ZLX_ESP32_2)
    // On the NM-CYD-C5 this answers a specific open question rather than a
    // general one. Its bootloader prints
    //   E MSPI Timing: Failed to allocate dummy cacheline for PSRAM memory barrier!
    // on every boot. That is arduino-esp32 issue #12587, open since 2026-05-12
    // and not caused by anything here, and the reporter says PSRAM works
    // anyway -- so this line is how THIS board says whether it does, rather
    // than the project taking a stranger's word for it. Nothing in the
    // firmware asks for PSRAM on a CYD, so the answer is informational
    // either way.
    //
    // One-time diagnostic: is PSRAM actually present on this unit? The
    // "no PSRAM" conclusion driving the no-full-framebuffer tradeoff
    // (see `frame`'s declaration up top) was from an earlier pass --
    // worth confirming directly before deciding whether a PSRAM-backed
    // full double buffer is even on the table.
	//
    // The original CYD/CYD35 paths do not request PSRAM, so for those
    // boards the answer is informational.
    //
    // ZLX-ESP32-2 is different: its ESP32-C5-WROOM-1U-N8R8 module has
    // 8 MB PSRAM, and the asynchronous frame path also allocates its
    // second framebuffer there.
    Serial.printf("PSRAM found: %s (%u bytes)\n", psramFound() ? "yes" : "no", (unsigned)ESP.getPsramSize());
#endif

    // Backlight: the original board uses GPIO21 for this, the
    // JC2432W328C uses GPIO27 (confirmed by sweeping candidate pins on
    // a physical unit). Driving both HIGH is harmless either way —
    // each is simply an unused GPIO on the "other" board — and means
    // the screen lights up before we've even figured out which board
    // this is.
    //
    // GPIO21 exception on AWOK: it's TOUCH_CS there, not a spare. A
    // brief digitalWrite HIGH pre-init just holds CS deasserted and
    // would be harmless on its own, but the LEDC attach further down
    // would fight TFT_eSPI's control of the pin, so pin 21 is skipped
    // off entirely on AWOK for consistency with that.
// Not on AWOK (TOUCH_CS there) and not on either RL Phantom, where GPIO21 is
// the capacitive controller's INTERRUPT line. Driving it high at boot is the
// same mistake as the LEDC attach further down, just earlier.
// ... and not on the CrowPanel 7, where GPIO21 is the panel's BLUE-0 data
// line. Driving it high before the panel driver claims it is a stripe down the
// picture at best.
#if !defined(AWOK) && !defined(RLPHANTOM) && (!defined(RLPHANTOM_R) || defined(SHARED_TOUCH_28)) && !defined(SQW_S3) && !defined(CROWPANEL7) && !defined(CYD32C) && !defined(CYD35C) && !defined(TAB5) && !defined(WAVESHARE_C5) && !defined(WS_C5_35) && !defined(ZLX_ESP32_2) && !defined(CYD40)
    pinMode(21, OUTPUT); digitalWrite(21, HIGH);
#endif
#if defined(CORES3)
    // M5GFX brings up the AXP2101 backlight rail with the LCD.
#elif defined(WIO_TRACKER_L2_PRO)
    // Panel power and backlight are on I2C. WioL2::begin() sequences both.
#elif defined(M5TOUGH)
    // Nothing: LDO3 on the power chip lights the panel (M5Tough::backlight).
#elif defined(WS_S3_AMOLED175)
    // No backlight pin at all: GPIO45 is not one here (the panel's brightness is
    // a command, amoledBacklight()), and driving it high would be a stray output.
#elif defined(SQW_S3)
    // GPIO27 and GPIO32 are the S3's PSRAM lines: touching either hangs the
    // chip until the watchdog reboots it. Both S3 boards' backlight is GPIO45.
    pinMode(BL_PIN_S3, OUTPUT); digitalWrite(BL_PIN_S3, HIGH);
#elif defined(CROWPANEL7)
    // Nothing at all. This board's backlight is not a GPIO -- it is an I2C
    // command to the helper MCU, sent once Wire is up. GPIO27/32 are the same
    // OPI PSRAM lines the watch avoids, and every other candidate here is an
    // RGB data line.
#elif defined(TAB5)
    // Nothing: M5GFX owns the backlight pin, and 21/27/32 are somebody else's
    // on a P4.
#elif defined(WAVESHARE_C5)
    // No backlight pin and no reset pin: both are the CH32 helper's, on I2C.
    // It has to release the panel from reset before tft.init() talks to it
    // (TFT_RST is -1). The backlight stays dark until applyBrightness().
    WsC5::begin();
#elif defined(NM_CYD_C5) && !defined(WS_C5_35)
    // One backlight, TFT_BL (GPIO25), and ONLY that pin. Confirmed on the
    // board: the branch below drives 27 and 32, and on a C5 that is
    //   GPIO27 -- the WS2812 status light. Held HIGH here it is a stuck data
    //           line, and StatusLight::begin() then talks to it over RMT.
    //   GPIO32 -- does not exist. The C5's GPIO range stops well below it, and
    //           the Arduino layer says so, loudly and three times:
    //             __pinMode(): Invalid IO 32 selected
    //             perimanGetPinBus(): Invalid pin: 32
    //             __digitalWrite(): IO 32 is not set as GPIO
    // Harmless in the sense that nothing crashes, and worth removing anyway:
    // three errors in the first 300 ms of every boot is noise that hides the
    // next real one.
    pinMode(TFT_BL, OUTPUT); digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
#elif defined(ZLX_ESP32_2)
    // Detach the internal USB Serial/JTAG PHY from GPIO13 (USB_DM / TFT_BL)
    // and GPIO14 (USB_DP / TFT_DC) so they operate safely as standard GPIOs
    // (the console uses an external CH340 on UART0 GPIO11/GPIO12).
    // ZLX-ESP32-2 is intentionally excluded from the early GPIO21/GPIO27
    // backlight shortcut: its backlight is GPIO13 and is initialized below,
    // after USB Serial/JTAG releases GPIO13 and GPIO14.
    CLEAR_PERI_REG_MASK(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_DP_PULLDOWN | USB_SERIAL_JTAG_DM_PULLDOWN | USB_SERIAL_JTAG_DP_PULLUP | USB_SERIAL_JTAG_DM_PULLUP);
    CLEAR_PERI_REG_MASK(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE);
    pinMode(TFT_BL, OUTPUT); digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
#elif defined(WS_C5_35)
    // No backlight GPIO: the 0x24 I/O expander owns panel power, the LCD reset
    // and the backlight. Bring it up ONCE here, before tft.init() -- it powers
    // the rail and releases the ST7796 reset, both of which the panel needs
    // before init. WsExio::begin() is idempotent (the touch init calls it too).
    WsExio::begin();
#else
#if defined(WT32SC01)
    pinMode(23, OUTPUT); digitalWrite(23, HIGH);   // the WT32-SC01's backlight
#endif
    pinMode(27, OUTPUT); digitalWrite(27, HIGH);
#if !defined(FREENOVE32) && !defined(CROWPANEL28) && !defined(CYD32C) && !defined(CYD35)   // not a spare pin on the Freenove, the 2432S032C's touch SCL, and on the 3.5" LCDWiki's I2C plug, where a GPS may be; they light 27 alone
    pinMode(32, OUTPUT); digitalWrite(32, HIGH);  // AWOK's real BL pin; unused GPIO on the other two boards
#endif
#endif

#if defined(CYD40)
    BoardAudio::begin();
#endif
#if defined(NMTECH28)
    nmtechPanelBegin();   // init, reset, init again: see its comment
#else
    tft.init();
#endif
#if defined(MEOWKIT)
    // The bus is up now: select the panel and set it up again, so a clean
    // init is the first thing it hears (see MeowKit::panelSelect()).
    MeowKit::panelSelect();
    tft.init();
#endif
#if SQW_BOOT_POWEROFF
    bootStage(1);
#endif

#if defined(CROWPANEL7_PANELTEST)
    // Bring-up only: prove the panel before anything else can be blamed for
    // it. Colour bars in a known order (so a red/blue swap in the pin map is
    // visible rather than merely wrong), a one-pixel grid (so a pixel clock
    // that is running away shows as a moving moire instead of "looks fine"),
    // and the measured frame period -- quiet, then with a flash write every
    // 20 ms in alternate three-second phases, which is what flash costs the
    // picture in numbers.
    crowPanelTest();
#endif

    // Load persisted settings before the first real pixel is drawn, so
    // boot itself already reflects the saved theme/invert choice
    // instead of flashing the defaults for a moment first. Moved ahead
    // of tft.setRotation() below so that call can already use the
    // saved rotation instead of always starting from the board default.
#if SQW_SD_SAVE
    SdSave::early(engine.sd());   // an empty board with a save on its card: the touch setup back first
#endif
    Settings::load();
    Clock::begin();   // after Settings: the zone is applied there, the history here
#if defined(CYD_GPS)
    cydGpsStart();
#endif
#if defined(WS_S3_35)
    Ws35::rtcBegin();        // after Clock::begin(): a real time beats the note's guess
#elif defined(WAVESHARE_C5)
    wsRtcBegin();          // after Clock::begin(): the PCF85063, kept by the coin cell
#endif
#if defined(TWATCH_S3)
    twatchRtcBegin();      // after Clock::begin(): a real time beats the note's guess
    twatchHapticBegin();
    twatchMotionBegin();
    twatchApplySteady();   // after Settings::load()
    twatchApplyCharge();
#endif
    Security::begin();
    // Which version lives in this slot, and whether this boot is a fresh
    // update on probation or the aftermath of one that was rolled back.
    OtaCore::boot();
#if !defined(AWOK) && !defined(SQW_SMALL) && !defined(SQW_FIXED_LANDSCAPE)   // the StickS3 is landscape only, by its owner's choice
    // AWOK has no rotate button and stays fixed at its one physical
    // orientation (see screenRotation's own comment above) -- only
    // boards that can actually rotate restore a saved orientation.
    screenRotation = Settings::rotation();
#elif defined(SQW_FIXED_LANDSCAPE)
    // The Tab5 and the CrowPanel 7: always 0, whatever was saved (see
    // SQW_FIXED_LANDSCAPE). At 0 the touch fit is a plain divide by the
    // panel scale; at 1 it turned already-landscape readings again.
    // The Wio's panel is portrait as wired, so its landscape is 1.
#if defined(WIO_TRACKER_L2_PRO)
    screenRotation = 1;
#else
    screenRotation = 0;
#endif
#endif
    // Landscape (320 wide × 240 tall) — the CYD's natural orientation
    // with the ST7789 driver. The 0xC2 unlock that was here was for
    // ST7796U and will lock up an ST7789 panel; do not re-add it unless
    // we confirm the panel is actually ST7796.
    tft.setRotation(screenRotation);
#if defined(TAB5)
    // Half a turn round if the SCREEN CHECK said so, before the first frame.
    Tab5Panel::setFlip(Settings::tab5Flip());
#endif
    {
        // The short side decides it, so it holds in every rotation.
        const int sw = tft.width(), sh = tft.height();
        Theme::setLarge((sw < sh ? sw : sh) >= 320);
    }
#if defined(SQW_SMALL)
    Theme::setRotateIconVisible(false);
    Theme::setCompact(true);
#if defined(STICKS3)
    pinMode(STICK_KEY1, INPUT_PULLUP);
    pinMode(STICK_KEY2, INPUT_PULLUP);
#endif
    // Its colours were looked at on the bench, and the check's own buttons
    // sit below the bottom of a 135-row screen.
    if (!Settings::colorChecked()) Settings::markColorChecked();
#endif
#if defined(AWOK) || defined(SQW_FIXED_LANDSCAPE)
    // No rotate button on this board (see the rotate handler in
    // loop(), not even compiled in on AWOK) -- hide the icon too so
    // there's nothing dead-looking left in the title bar.
    Theme::setRotateIconVisible(false);
#endif
    // See PANEL_NEEDS_INVERSION's definition up top for why this XORs
    // against a per-board baseline instead of calling invertDisplay()
    // with Settings::inverted() directly.
    tft.invertDisplay(PANEL_NEEDS_INVERSION != Settings::inverted());
    applyColorOrder();
    tft.fillScreen(Theme::BG);

    // Hand the digitalWrite(HIGH) backlight pins above off to LEDC PWM
    // so the settings-menu brightness slider can dim them — same
    // "drive both boards' pin, only one is really wired" reasoning as
    // the digitalWrite call, just with a duty cycle instead of a flat
    // HIGH. BL_CH_ORIG/GPIO21 is skipped on AWOK because it's TOUCH_CS
    // there (same reasoning as the digitalWrite skip above) — attaching
    // LEDC to it would fight TFT_eSPI's control of the pin.
// GPIO21 is the backlight on the 2.8" boards and NOT on two others: it is
// TOUCH_CS on AWOK, and the capacitive controller's INTERRUPT line on the RL
// Phantom. Driving a 5 kHz PWM onto either is the kind of fault that looks
// like dead touch, which is exactly how it presented on the Phantom.
#if defined(CROWPANEL7)
    // No LEDC at all: the backlight is an I2C command byte. Claiming channels
    // here would only take them away from something that has a pin.
#elif defined(TAB5) || defined(CORES3)
    // No LEDC here either: M5GFX set the backlight's PWM up with the panel.
#elif defined(WIO_TRACKER_L2_PRO)
    // The LP5814 controls the backlight.
#elif defined(WS_S3_AMOLED175)
    // No LEDC: the backlight is the panel's own brightness command.
#elif defined(TDECK_PLUS)
    // No LEDC: GPIO42 is a pulse-counting 16-step driver, and a PWM on it
    // would walk the brightness round and round. tdeckBacklight() steps it.
#elif defined(SQW_S3)
    // One backlight, GPIO45, on the first channel. The CYD pins below are
    // flash/PSRAM lines and the power chip's interrupt on an S3.
#if defined(MEOWKIT)
    // Active low: the same channel, with the pin's output inverted.
    MeowKit::backlightAttach(BL_CH_ORIG);
#else
#if defined(STICKS3)
    // 256 Hz, as M5's own library runs it: at 5 kHz the StickS3 whined.
    ledcSetup(BL_CH_ORIG, 256, 8);
#else
    ledcSetup(BL_CH_ORIG, 5000, 8);
#endif
    ledcAttachPin(BL_PIN_S3, BL_CH_ORIG);
#endif
#elif defined(WAVESHARE_C5)
    // No LEDC: the backlight is the CH32 helper's PWM (WsC5::setBacklight).
#elif (defined(NM_CYD_C5) || defined(ZLX_ESP32_2)) && !defined(WS_C5_35)
    // Use TFT_BL from the active board's TFT_eSPI setup:
    // NM-CYD-C5: GPIO25.
    // ZLX-ESP32-2: GPIO13.
    // The generic CYD backlight pins below are wrong here:
    // GPIO27 is used by the NM-CYD-C5 WS2812 LED and the ZLX SD-card CS.
    // GPIO32 is not a usable GPIO on these C5 boards.
    // Keep this dedicated C5 branch rather than adding exclusions below.
    ledcAttach(TFT_BL, 5000, 8);
#elif defined(WS_C5_35)
    // No LEDC: the backlight is the 0x24 expander's PWM register, set by
    // WsExio::backlight() from applyBrightness(). Same shape as CrowPanel 7.
    // The expander left it off, and the panel memory now holds the first
    // fill, but the glass lags behind it by about 0.1 s (seen on 240 fps
    // video on this board). Wait that out so applyBrightness() below lights a
    // settled screen, not the tail of the old contents.
    delay(150);
#else
#if !defined(AWOK) && !defined(RLPHANTOM) && (!defined(RLPHANTOM_R) || defined(SHARED_TOUCH_28)) && !defined(CYD32C) && !defined(CYD35C) && !defined(CYD40)   // the 4.0in keeps GPIO21 off, as at boot
    ledcSetup(BL_CH_ORIG, 5000, 8);
    ledcAttachPin(BL_PIN_ORIG, BL_CH_ORIG);
#endif
    ledcSetup(BL_CH_CAP, 5000, 8);
    ledcAttachPin(BL_PIN_CAP, BL_CH_CAP);
#if !defined(FREENOVE32) && !defined(CROWPANEL28) && !defined(CYD32C) && !defined(CYD35)   // see the pinMode(32) above; a channel with no pin is harmless to write
    ledcSetup(BL_CH_AWOK, 5000, 8);
    ledcAttachPin(BL_PIN_AWOK, BL_CH_AWOK);
#endif
#endif
    applyBrightness();
    // A saved core clock has to be restored here too, or the setting silently
    // reverts to 240 MHz on every reboot and looks like it never took.
    applyCpuClock();
    // The light on the back, and its half-second sweep during the splash.
    StatusLight::begin();
    StatusLight::boot(millis());

    // The boot check: a few seconds on the saved WiFi asking the site whether
    // there is a newer release, and only ever HERE, before Bluetooth exists.
    // Joining WiFi on a running board means giving Bluetooth up until the
    // next restart, so on a running board the same question is a whole mode
    // (UPDATE OVER WIFI). And before the frame buffer, too: the TLS
    // handshake wants about 40 KB in one piece, and with the buffer in place
    // the largest block is 35 KB -- measured, the first try returned -1.
    // Tells, never installs. Skipped with no saved network, with the board
    // locked, or with UPDATE CHECK off.
    bool bootCheckRan = false;
#if SQW_SPECTRUM
    if (s_specBoot) {
        // No update check: this boot has no memory and no time for one.
    } else
#endif
    if (takeBootCheckSkip()) {
        Serial.println("[ota] boot check skipped: no frame buffer last time");
#if defined(SQW_BENCH_BOOTCHECK)
    // Bench: the boot check runs whatever UPDATE CHECK says (the refresh test).
    } else if (!Security::locked() && OtaCore::available() && OtaWifi::hasSaved()) {
#else
    } else if ((Settings::updateCheck() || Settings::newsFeed()) && !Security::locked() && OtaCore::online() && OtaWifi::hasSaved()) {
#endif
        bootCheckRan = true;
        // The backlight down first, for the same reason it goes down at the
        // radio start below: WiFi's RF calibration plus a full backlight is
        // more than a weak USB port holds, and the first run of this check
        // browned the Phantom out into a second boot.
#if defined(CROWPANEL7)
        CrowBL::set(24);
#elif defined(CORES3)
        tft.brightness(24);
#elif defined(WS_S3_AMOLED175)
        amoledBacklight(24);
#elif defined(TAB5)
        Tab5Panel::backlight(24);
#elif defined(WIO_TRACKER_L2_PRO)
        WioL2::backlight(24);
#elif defined(M5TOUGH)
    // No LEDC: backlight is LDO3 on the AXP192.
#elif defined(TDECK_PLUS)
        tdeckBacklight(24);
#elif defined(M5TOUGH)
        M5Tough::backlight(24);
#elif defined(WAVESHARE_C5)
        WsC5::setBacklight(24);
#elif defined(ZLX_ESP32_2)
        ledcWrite(TFT_BL, 24);
#else
        ledcWrite(BL_CH_ORIG, 24);
        ledcWrite(BL_CH_CAP,  24);
        ledcWrite(BL_CH_AWOK, 24);
#endif
        // The frame does not exist yet on the 3.5", so that board checks
        // without the message rather than with a garbled one.
        if (panelTextOk()) {
            PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
            PANEL.setTextSize(1);
            PANEL.setTextWrap(false);
            PANEL.setTextColor(Theme::CYAN, Theme::BG);
            const char* m = Settings::updateCheck() ? "CHECKING FOR UPDATES..." : "TUNING IN THE NEWS...";
            PANEL.setCursor((tft.width() - PANEL.textWidth(m)) / 2, tft.height() / 2 - 4);
            PANEL.print(m);
            panelShow();
        }
        // A refresh of the updater (once, after a release whose close-ups
        // it lacks) says so on the same screen.
        OtaWifi::setNoteHook([](const char* m) {
            if (!panelTextOk()) return;
            PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
            PANEL.setTextSize(1);
            PANEL.setTextWrap(false);
            PANEL.setTextColor(Theme::CYAN, Theme::BG);
            PANEL.setCursor((tft.width() - PANEL.textWidth(m)) / 2, tft.height() / 2 - 4);
            PANEL.print(m);
            const char* sub = "KEEP IT PLUGGED IN IF YOU CAN";
            PANEL.setTextColor(Theme::VAPOR_PURPLE, Theme::BG);
            PANEL.setCursor((tft.width() - PANEL.textWidth(sub)) / 2, tft.height() / 2 + 10);
            PANEL.print(sub);
            panelShow();
        });
#if defined(SQW_BENCH_BOOTCHECK)
        OtaWifi::setBootWants(true, Settings::newsFeed());
#else
        OtaWifi::setBootWants(Settings::updateCheck(), Settings::newsFeed());
#endif
        OtaWifi::bootCheck(9000);
        OtaWifi::setNoteHook(nullptr);
        if (panelTextOk()) { PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG); panelShow(); }
    }


#if defined(CYD35)
    // No FULL-screen double buffer on this board — confirmed on real
    // hardware that the 320x480 panel's ~150KB sprite need exceeds the
    // largest contiguous free heap block (~110KB, no PSRAM). `canvas`
    // aliases `tft` directly for this build (see its declaration up
    // top) and is what most screens draw into, unbuffered.
    //
    // The CLEAR screen is the exception: it's the most visibly animated
    // (Squachy + a background effect), so it gets a real half-height
    // sprite (~76KB at 8-bit, comfortably fits) and renders in two
    // bands via setViewport() -- see the AppState::CLEAR case in
    // loop(). `advance` on uiClearTick()/Squachy::tick()/
    // Theme::drawDigitalRain() gates state mutation to the first band
    // only, so calling them twice per logical frame doesn't double
    // animation speed.
    canvas->setTextSize(1);
    frame.setColorDepth(8);
#if SQW_SPECTRUM
    if (s_specBoot) {
        // SPECTRUM draws straight on the glass: see spectrumRun().
    } else
#endif
    if (!frame.createSprite(tft.width(), tft.height() / 2)) {
        Serial.println("ERROR: cyd35 half-height frame buffer allocation failed");
    }
    frame.setTextSize(1);
#else
    // 8-bit (palette) mode: 320x240 needs ~75KB instead of ~150KB at
    // 16-bit — the full 16-bit buffer didn't fit in the available
    // contiguous heap on this board.
    frame.setColorDepth(8);
#if (defined(SQW_S3) && !SQW_PUSH_QSPI && !defined(FREENOVE_S3_40)) || SQW_FRAME_FORCE_INTERNAL
    // 57.6 KB fits in internal RAM with room to spare (75 KB at 320x240), and a sprite in
    // PSRAM pushes slower and cannot go by DMA. Keep it inside. (Not the
    // Freenove 3.5": its 154 KB frame goes to PSRAM on purpose, and the QSPI
    // push converts it through internal bounce buffers.)
    //
    // CrowPanel: not an economy but the fix for a twitching picture -- the
    // panel's DMA reads its framebuffer from PSRAM, and the UI's scattered
    // writes into a PSRAM sprite starve it (see crowpanel7_board.h).
    frame.setAttribute(PSRAM_ENABLE, false);
#endif
#if defined(M5TOUGH)
    {
        const uintptr_t a = (uintptr_t)frame.buf();
        Serial.printf("[tough] PSRAM %s (%u bytes); frame buffer %s; heap %u free, largest block %u\n",
                      psramFound() ? "found" : "NOT found", (unsigned)ESP.getPsramSize(),
                      !a ? "FAILED" : (a >= 0x3F800000u && a < 0x3FC00000u) ? "IN PSRAM" : "internal",
                      (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
#endif

#if SQW_FRAME_FORCE_INTERNAL
    // PSRAM_ENABLE=false only makes TFT_eSPI call plain calloc() -- and on a
    // PSRAM-enabled Arduino core plain calloc() of anything over
    // CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL (4 KB here) is served from PSRAM
    // regardless. Measured: the frame landed at 0x3D8BC308, which is PSRAM.
    // Raise that threshold for this one allocation and put it straight back.
    //
    // NOT the C5, though its frame goes to PSRAM the same way and draws at
    // 8-20 fps for it (bg 15-77 ms, 2026-10-02). Kept internal there, the
    // 75 KB left 38 KB of heap after WiFi and Bluetooth's start-up fell over
    // a null pointer and rebooted the board every five seconds. The frame
    // stays external on the C5 until something else makes room.
    heap_caps_malloc_extmem_enable(1u << 20);
#endif
#if SQW_SPECTRUM
#if defined(TAB5)
    const bool frameWanted = true;          // room for it, and "Tuning in..." is drawn in it
#else
    const bool frameWanted = !s_specBoot;   // drawn straight on the glass: see spectrumRun()
#endif
#else
    const bool frameWanted = true;
#endif
    const bool frameOk = !frameWanted || frame.createSprite(tft.width(), tft.height());
#if SQW_FRAME_FORCE_INTERNAL
    heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
#endif
#if SQW_FRAME_FORCE_INTERNAL || SQW_PUSH_ASYNC
    // Say where it landed: a frame in the wrong memory caused the CrowPanel's twitch.
    //
    // The NM-CYD-C5 measured eight frames per second with its frame
    // in PSRAM. The ZLX shares this C5 frame-buffer path, but its
    // own performance must be measured independently.
    if (frameOk) {
        const void* a = frame.buf();
#if defined(NM_CYD_C5) || defined(TAB5)
        const bool ext = esp_ptr_external_ram(a);
#else
        // The S3's PSRAM window; internal SRAM sits at 0x3FC8xxxx.
        const bool ext = ((uintptr_t)a >= 0x3C000000u && (uintptr_t)a < 0x3E000000u);
#endif
        Serial.printf("[boot] frame %ux%u at %p (%s)\n", (unsigned)frame.bufW(), (unsigned)frame.bufH(), a,
                      ext ? "PSRAM" : "internal");
    }
#endif
#if SQW_PUSH_ASYNC
    // A second frame for the push task to read while the loop draws the
    // next (see pushFrame()). PSRAM, like the first; 75 KB of 8 MB.
    if (frameOk) {
        s_frameB = (uint8_t*)heap_caps_malloc((size_t)frame.bufW() * (size_t)frame.bufH(), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (s_frameB) memcpy(s_frameB, frame.buf(), (size_t)frame.bufW() * (size_t)frame.bufH());
        const bool async = s_frameB && FramePush::asyncBegin(tft);
        Serial.printf("[boot] second frame %s; push task %s\n", s_frameB ? "in PSRAM" : "NOT allocated", async ? "on" : "off");
    }
#endif
    if (!frameOk) {
        Serial.println("ERROR: frame buffer allocation failed (low memory)");
#if HAVE_NVS_ERASE
        if (bootCheckRan) {
            // The check's leftovers took the block. Once more, without it.
            g_bootCheckSkip = CHKSKIP_MAGIC;
            serialFlush();
            delay(20);
            esp_restart();
        }
#else
        (void)bootCheckRan;
#endif
    }
    frame.setTextSize(1);
#endif

    // Builds a 512-byte lookup table and nothing else; it touches no bus
    // and can go anywhere after the display is up.
    FramePush::begin();
#if SQW_PUSH_BEAM
    FramePush::beamBegin(panelLine);
#endif
#if SQW_LOOK_TABLE && !SQW_FRAME_PUSH
    FramePush::relook();      // the panel came up before the settings did
#endif

#if defined(CYD35R)
    // The standalone XPT2046_Touchscreen library (own SPIClass, own
    // IRQ pin) produced constant garbage reads and a free-running IRQ
    // here -- not a wrong-pin problem, a second SPI master fighting
    // TFT_eSPI for the same physical bus. Same wiring shape as AWOK
    // (touch shares the display's own SPI bus, no dedicated
    // peripheral), so this uses the same fix: drive touch entirely
    // through TFT_eSPI's own calibrateTouch()/setTouch()/getTouch()
    // path instead, which shares the bus properly. No I2C cap-touch
    // chip on this board either, so no probe -- no touch.begin(), no
    // touchSPI. All subsequent touch reads go through pollTouch()'s
    // CYD35 branch (tft.getTouch()).
    usingCapTouch = false;
    Serial.println("cyd35 build -- XPT2046 on shared VSPI bus via TFT_eSPI.");
#elif defined(WS_C5_35)
    // FT6336 on I2C (27/26, 0x38). WsTouch::begin() brings the 0x24 expander up
    // first (idempotent) for the touch reset, then sets sensitivity. Reports
    // panel pixels, so the five-target calibration maps them like the GT911.
    usingCapTouch = WsTouch::begin();
    Serial.println(usingCapTouch ? "Waveshare C5 3.5 -- FT6336 capacitive touch answered."
                                 : "Waveshare C5 3.5 -- FT6336 did not answer; no touch.");
    Sound::begin();                       // ES8311 is on the touch bus, now up
    initC5Pmu();                          // AXP2101 battery readout on the shared bus
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s\n", b); }
    uiClearSetBatterySource(boardBatteryState);
#elif defined(TOUCH_RAW_SHARED_BUS)
    // RL Phantom, resistive variant. The chip sits on the display's own bus
    // (TOUCH_CS=33, armed by TFT_eSPI once rlphantom_r_user_setup.h is in
    // scope), so there is no probe, no touch.begin() and no touchSPI -- but
    // unlike AWOK the raw values come back to us and pollTouch() does its own
    // rotation maths on them, so touch follows the screen round.
    usingCapTouch = false;
    Serial.println("RL Phantom (resistive) -- XPT2046 on shared bus, raw reads + rotation maths.");
#if defined(SQW_PDM_SPEAKER)
    Sound::begin();                       // the NM-CYD-C5: one bare pin into the amp
#endif
#elif defined(CROWPANEL7)
    // The GT911, on the same I2C bus as the backlight helper -- which is why
    // there is no Wire.end() anywhere on this path. It will not answer until
    // the helper has been told to wake it and its INT line pulsed low, so
    // Gt911::begin() does that dance before it gives up.
    usingCapTouch = Gt911::begin();
    Serial.println(usingCapTouch ? "CrowPanel 7 -- GT911 capacitive touch answered."
                                 : "CrowPanel 7 -- GT911 did not answer; no touch.");
    // Here and not with StatusLight::begin(): this is the first point the
    // I2C bus is up and the helper has been spoken to. Sends OFF only, for a
    // buzzer a crash may have left sounding -- the helper keeps its state
    // across our reset. Not a boot beep.
    CrowBuzzer::begin();
#elif defined(TAB5)
    // The ST7123's own touch, through M5GFX, which brought it up with the
    // panel in tft.init().
    usingCapTouch = Tab5Panel::up() && Tab5Panel::hasTouch();
#if defined(CROWPANEL_P4)
    Serial.println(usingCapTouch ? "CrowPanel P4 -- GT911 touch."
                                 : "CrowPanel P4 -- no touch controller; no touch.");
#else
    Serial.println(usingCapTouch ? "Tab5 -- ST7123 touch through M5GFX."
                                 : "Tab5 -- no touch controller; no touch.");
    Sound::begin();                       // the ES8388, on the bus the panel brought up
#endif
    // Spelled out, because a brownout here looked like a lock-up on the
    // console until the reset reason was read (2026-10-19).
    Serial.printf("[power] boot: %s (esp_reset_reason %d)\n", resetReasonName(), (int)esp_reset_reason());
#elif defined(WT32SC01)
    // The WT32-SC01's FT6336 (I2C 0x38, SDA 18 / SCL 19). No reset pin driven.
    CapTouch::begin(18, 19, -1, 0x38, 400000);
    usingCapTouch = CapTouch::probe();
    Serial.println(usingCapTouch ? "WT32-SC01 -- FT6336 capacitive touch answered."
                                 : "WT32-SC01 -- FT6336 did not answer; no touch.");
#elif defined(CYD32C) || defined(CYD35C)
    // The GT911, on the CYD's capacitive I2C pins. Raw panel pixels in the
    // panel's own portrait frame, so the five-target calibration maps them
    // onto the screen like any other capacitive CYD.
    usingCapTouch = Gt911::begin();
    Serial.println(usingCapTouch ? "GT911 capacitive touch answered."
                                 : "GT911 did not answer; no touch.");
#elif defined(MEOWKIT)
    // The MeowKit's FT6336, on the shared I2C bus (SDA 1 / SCL 2) at 0x38.
    // Its reset is the expander's IO6, already released by MeowKit::begin(),
    // so CapTouch gets no reset pin. 100 kHz: the bus is shared with the
    // power chip, the expander and the codec, and that is the maker's rate.
    CapTouch::begin(MeowKit::PIN_SDA, MeowKit::PIN_SCL, -1, 0x38, 100000);
    usingCapTouch = CapTouch::probe();
    Serial.println(usingCapTouch ? "MeowKit -- FT6336 capacitive touch answered."
                                 : "MeowKit -- FT6336 did not answer; no touch.");
    { char b[20]; MeowKit::batteryLine(b, sizeof b); Serial.printf("[batt] %s (AXP173)\n", b); }
    uiClearSetBatterySource(MeowKit::battery);
    Sound::begin();                       // the ES8311, on the same bus
#if SQW_TRACKBALL
    tdeckBallBegin();                     // the joystick and A/B: a cursor beside the touch panel
#endif
#elif defined(M5TOUGH)
    CapTouch::begin(21, 22, -1, 0x2E);
    usingCapTouch = CapTouch::probe();
    Serial.println(usingCapTouch ? "M5Stack Tough -- CHSC6540 capacitive touch answered."
                                 : "M5Stack Tough -- CHSC6540 did not answer; no touch.");
    { uint8_t pc = 0; bool ch = false; const bool ok = M5Tough::batteryState(pc, ch);
      Serial.printf("[batt] %s %u%% %d mV%s\n", ok ? "cell" : "no cell", (unsigned)pc, M5Tough::batteryMv(), ch ? " (on the cable)" : ""); }
#elif defined(WIO_TRACKER_L2_PRO)
    usingCapTouch = Gt911::begin();
    uiClearSetBatterySource(boardBatteryState);
    Sound::begin();
#elif defined(TDECK_PLUS)
    // The T-Deck's GT911, on I2C SDA 18 / SCL 8 (the keyboard's bus too), INT
    // on 16, no reset line. Raw panel pixels in the panel's own frame, so the
    // five-target calibration maps them like the capacitive CYDs'.
    usingCapTouch = Gt911::begin();
    Serial.println(usingCapTouch ? "T-Deck Plus -- GT911 capacitive touch answered."
                                 : "T-Deck Plus -- GT911 did not answer; no touch.");
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s (raw GPIO%d %u mV)\n", b, BOARD_BAT_ADC, (unsigned)analogReadMilliVolts(BOARD_BAT_ADC)); }
    uiClearSetBatterySource(boardBatteryState);
    Sound::begin();                       // the I2S amp; no codec to find
#if SQW_TRACKBALL
    tdeckBallBegin();                     // the trackball: a cursor beside the touch panel
#endif
#elif defined(TWATCH_S3)
    // The T-Watch's FT6336, on I2C SDA 39 / SCL 40 at 0x38. No reset line;
    // the AXP2101 powers it (ALDO3) in twatchPowerUp(), before this runs.
    // 400 kHz: the touch is alone on this bus (the PMU is on Wire1), and the
    // FT6336 is a fast-mode part. At the 100 kHz default the read every frame
    // cost ~0.8 ms; at 400 about a quarter of that.
    CapTouch::begin(39, 40, -1, 0x38, 400000);
    usingCapTouch = CapTouch::probe();
    Serial.println(usingCapTouch ? "T-Watch S3 -- FT6336 capacitive touch answered."
                                 : "T-Watch S3 -- FT6336 did not answer; no touch.");
#elif defined(SQW_SMALL)
    usingCapTouch = false;
#if defined(CARDPUTER_ADV)
    Serial.printf("Cardputer ADV -- no touch panel; keyboard %s.\n", cardKeysBegin() ? "answered" : "DID NOT ANSWER");
    Sound::begin();   // the ES8311 is on the keyboard's bus
#if !defined(SQUACHSIM)
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s (raw GPIO%d %u mV)\n", b, BOARD_BAT_ADC, (unsigned)analogReadMilliVolts(BOARD_BAT_ADC)); }
    uiClearSetBatterySource(boardBatteryState);
#endif
#else
    Serial.println("StickS3 -- no touch panel; buttons on GPIO11 and GPIO12.");
#endif
    Shake::begin();   // the BMI270 shares the bus the board just brought up
#if defined(STICKS3)
    Sound::begin();   // the ES8311 is on that bus too; the amp is the M5PM1's GPIO3
#endif
#elif defined(FREENOVE_S3_35)
    // The Freenove S3 3.5"'s touch is in the ST77922 itself, on I2C SDA 38 /
    // SCL 39 at 0x55, reset on GPIO48, interrupt on GPIO47 (unused: polled).
    // The ES8311 codec shares the bus at 0x18.
    St77922Touch::begin(38, 39, 48, 47);
    // That pulsed the chip's reset, which may be the display's too on a
    // TDDI part: set the panel up again as a precaution, put its inversion
    // back, and forget what it was showing.
    FramePush::busLock();
    St77922::reinit();
    FramePush::busUnlock();
    tft.invertDisplay(PANEL_NEEDS_INVERSION != Settings::inverted());
    FramePush::invalidate();
    usingCapTouch = St77922Touch::probe();
    Serial.println(usingCapTouch ? "Freenove S3 3.5 -- ST77922 touch answered."
                                 : "Freenove S3 3.5 -- ST77922 touch did not answer; no touch.");
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s (raw GPIO%d %u mV)\n", b, BOARD_BAT_ADC, (unsigned)analogReadMilliVolts(BOARD_BAT_ADC)); }
    uiClearSetBatterySource(boardBatteryState);
    Sound::begin();                       // the codec is on the touch bus, now up
    Serial.printf("[power] boot: %s, wake cause %d\n", resetReasonName(), (int)(s_wokeFromOff ? s_offWakeCause : esp_sleep_get_wakeup_cause()));
#elif defined(WS_S3_35)
    // The Waveshare 3.5"'s FT6336 on the shared I2C bus (SDA 8 / SCL 7, 0x38).
    // Its reset is the LCD's (EXIO1), already pulsed by Ws35::powerUp(); no INT
    // pin, so it is polled. The chip needs a moment after that reset.
    CapTouch::begin(8, 7, -1, 0x38, 400000);
    for (int i = 0; i < 20 && !(usingCapTouch = CapTouch::probe()); i++) delay(25);
    if (usingCapTouch) CapTouch::ft6336Normal();   // factory firmware may have left gesture mode on
    Serial.println(usingCapTouch ? "Waveshare S3 3.5 -- FT6336 capacitive touch answered."
                                 : "Waveshare S3 3.5 -- FT6336 did not answer; no touch.");
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s\n", b); }
    uiClearSetBatterySource(boardBatteryState);
    Sound::begin();                       // the codec is on this bus, now up
#elif defined(NMTECH28)
    // The NMTech 2.8's FT6336U (chip ID 0x64), on I2C SDA 8 / SCL 7 at 0x38,
    // the bus nmtechPanelReset() already brought up. No reset line of its own.
    CapTouch::begin(NMTECH_I2C_SDA, NMTECH_I2C_SCL, -1, 0x38);
    usingCapTouch = CapTouch::probe();
    Serial.println(usingCapTouch ? "NMTech 2.8 -- FT6336 capacitive touch answered."
                                 : "NMTech 2.8 -- FT6336 did not answer; no touch.");
    boardBatteryPrintLog();
    uiClearSetBatterySource(boardBatteryState);
    Sound::begin();                       // the ES8311 is on the touch bus, now up
    Shake::begin();                       // the QMI8658 too: shake to wake, and the way up
#elif defined(CORES3)
    CoreS3::beginCardKB();
    usingCapTouch = tft.hasTouch();
    uiClearSetBatterySource(CoreS3::battery);
    Sound::begin();
#elif defined(WS_S3_AMOLED175)
    // The CST9217, on I2C SDA 15 / SCL 14 at 0x5A, reset on GPIO40, interrupt on
    // GPIO11 (unused: polled). The AXP2101 shares the bus. Reports the app's
    // canvas pixels, so the built-in fit is the identity and no calibration runs.
    Cst9217::begin(15, 14, 40, 11);
    usingCapTouch = Cst9217::probe();
    Serial.println(usingCapTouch ? "Waveshare 1.75C -- CST9217 touch answered."
                                 : "Waveshare 1.75C -- CST9217 touch did not answer; no touch.");
    initC5Pmu();                          // AXP2101 battery readout on the shared bus
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s\n", b); }
    uiClearSetBatterySource(boardBatteryState);
#elif defined(FREENOVE_S3)
    // The Freenove S3 2.8"'s FT6336, on I2C SDA 16 / SCL 15 at 0x38, reset on
    // GPIO18 (active low). The ES8311 codec shares the bus at 0x18. FNK0104A
    // is the same board with no touch panel: nothing answers, and the screen
    // runs without touch rather than on a guessed fallback.
    CapTouch::begin(16, 15, 18, 0x38);
    usingCapTouch = CapTouch::probe();
    Serial.println(usingCapTouch ? "Freenove S3 -- FT6336 capacitive touch answered."
                                 : "Freenove S3 -- FT6336 did not answer; no touch (FNK0104A / ES3N28P?).");
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s (raw GPIO%d %u mV)\n", b, BOARD_BAT_ADC, (unsigned)analogReadMilliVolts(BOARD_BAT_ADC)); }
    uiClearSetBatterySource(boardBatteryState);
    Sound::begin();                       // the codec is on the touch bus, now up
#if SQW_TRACKBALL
    tdeckBallBegin();                     // ES3N28P: BOOT drives the key cursor
#endif
#elif defined(WAVESHARE_C5)
    // The CST3530, on the helper chip's I2C bus (already up from
    // WsC5::begin()), reset through the helper's EXIO0. Units are the panel's
    // own portrait frame, mapped by the five-target calibration like the
    // other capacitive boards. Capacitive whatever the probe says: the chip
    // sleeps until touched, so the probe usually fails on a working board,
    // and usingCapTouch picks the calibration's spread floor.
    Cst3530::begin();
    usingCapTouch = true;
    Serial.println("Waveshare C5 -- CST3530 capacitive touch.");
    Sound::begin();                       // the ES8311 is on the same I2C bus, now up
    { char b[16]; boardBatteryLine(b, sizeof b);
      Serial.printf("[batt] %s (helper ADC raw %u)\n", b, (unsigned)WsC5::batteryRaw()); }
    uiClearSetBatterySource(boardBatteryState);
#elif defined(ZLX_ESP32_2)
    usingCapTouch = false;
    pinMode(TOUCH_CS, OUTPUT);   digitalWrite(TOUCH_CS, HIGH);
    pinMode(TOUCH_SCK, OUTPUT);  digitalWrite(TOUCH_SCK, LOW);
    pinMode(TOUCH_MOSI, OUTPUT); digitalWrite(TOUCH_MOSI, LOW);
    pinMode(TOUCH_MISO, INPUT);
    pinMode(TOUCH_IRQ, INPUT_PULLUP);
    // Put the XPT2046 into power-down-between-conversions mode
    // with its PENIRQ output enabled.
	(void)zlxSoftSpiXfer16(0x90);
    Serial.println("ZLX-ESP32-2 -- XPT2046 resistive touch on software SPI.");
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s (raw GPIO%d %u mV)\n", b, BOARD_BAT_ADC, (unsigned)analogReadMilliVolts(BOARD_BAT_ADC)); }
    uiClearSetBatterySource(boardBatteryState);
    Sound::begin();
#elif defined(TOUCH_ON_DISPLAY_BUS)
    // AWOK's XPT2046 sits on the display's own shared VSPI bus (TOUCH_CS=21,
    // already armed by TFT_eSPI itself once awok_user_setup.h's #define
    // is in scope) and is driven entirely through TFT_eSPI's own touch
    // path -- no I2C cap-touch probe (this board has no cap-touch chip
    // at all), no touch.begin(), no touchSPI. All subsequent touch
    // reads go through pollTouch()'s AWOK branch (tft.getTouch()).
    usingCapTouch = false;
    Serial.println("AWOK build -- XPT2046 on shared VSPI bus via TFT_eSPI.");
#else
    // Touch: probe for the capacitive controller first (I2C 0x15 on
    // SDA=33/SCL=32, reset on GPIO25 — the JC2432W328C). If it doesn't
    // answer, release the I2C bus and fall back to the resistive
    // XPT2046 on its own dedicated SPI bus (the original board) — a
    // genuinely separate HSPI peripheral on pins that don't overlap
    // the display's VSPI pins at all, so there's no GPIO-matrix
    // conflict either way.
    CapTouch::begin(CAP_SDA, CAP_SCL, CAP_RST);
    usingCapTouch = CapTouch::probe();
    if (usingCapTouch) {
        Serial.println("Capacitive touch (CST816/820) detected -- JC2432W328C-style board.");
    } else {
        Wire.end();
        Serial.println("No capacitive touch found -- assuming resistive XPT2046.");
        touchSPI.begin(TOUCH_SCK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
        touch.begin(touchSPI);
        touch.setRotation(0);
    }
#endif
#if SQW_BOOT_POWEROFF
    bootStage(2);
#endif

#if defined(TAB5_BATTERY)
    boardBatteryPrintLog();
    uiClearSetBatterySource(boardBatteryState);
#endif
#if defined(CYD40)
    { char b[16]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s (raw GPIO%d %u mV)\n", b, BOARD_BAT_ADC, (unsigned)analogReadMilliVolts(BOARD_BAT_ADC)); }
    uiClearSetBatterySource(boardBatteryState);
#endif
#if defined(MARAUDER_V8)
    gaugeBegin();
    { char b[20]; boardBatteryLine(b, sizeof b); Serial.printf("[batt] %s\n", b); }
    uiClearSetBatterySource(boardBatteryState);
#endif
#if SQW_SPECTRUM
    if (s_specBoot) { initTouchFit(); spectrumRun(); }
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
#if defined(TWATCH_S3)
    // The watch keeps the old 1.2 seconds: its radio has come up deaf after a
    // quick start before (see the note at the radios below).
    for (const uint32_t t0 = millis(); millis() - t0 < 1200; delay(10)) bootHoldCheck();
#else
    bootHoldCheck();
#endif

    // Touch calibration. Every board gets the five-target calibration once:
    // at first boot, and once more after updating from a firmware that used
    // the old corner calibrations, which were wrong in portrait on the 2.8"
    // and sat under the lip of a case on AWOK. A board with a mapping worth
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
#if defined(ESP32) && !defined(CROWPANEL7) && !defined(SQW_SMALL) && !SQW_PUSH_QSPI && !defined(TAB5) && !defined(CORES3) && !defined(MEOWKIT)   // nothing to calibrate on a stick with no touch
#if defined(ES3N28P)
    // No touch panel answered: five targets nobody can tap, timing out on
    // every boot. A touch panel that did answer still gets them.
    if (s_calSource != CalSource::SAVED && !usingCapTouch) {
        Serial.println("Touch: none answered -- no calibration; BOOT drives the cursor.");
    } else
#endif
    if (s_calSource != CalSource::SAVED) {
        Serial.println("Touch: no five-target calibration yet -- running it now.");
        runTouchCalibration();
    }
#endif
#if defined(CROWPANEL7) || defined(FREENOVE_S3_35) || defined(WS_S3_AMOLED175) || defined(TAB5) || defined(MEOWKIT)
    // Never on first boot here. The GT911 (and the ST77922's own touch, and
    // the MeowKit's FT6336)
    // reports panel pixels, so the compiled-in fit is already the identity
    // and there is nothing to calibrate -- making someone tap five targets
    // would only replace an exact mapping with a hand-aimed one. SETTINGS
    // can still run it.
    Serial.println("Touch: the panel reports pixels; no calibration needed.");
#endif
#if defined(TAB5) && !defined(CROWPANEL_P4)
    if (!Settings::tab5Checked()) runTab5ScreenCheck(false);
#endif

    // Seed the PRNG so the digital rain starts in a fresh-looking state
    // on every boot.
#if defined(SQW_S3) || defined(CROWPANEL7) || defined(NM_CYD_C5) || defined(TAB5) || defined(ZLX_ESP32_2) || defined(CYD40) || defined(E32R28T)
    // (On the 4.0" CYD and the E32R28T it is the battery, which hardly moves.)
    // GPIO34 is not an ADC pin on an S3 (it is an octal PSRAM line on these
    // boards, the CrowPanel's N16R8 module included): analogRead() refuses
    // it and the seed was a constant. The hardware RNG instead -- before WiFi
    // starts it is running on the bootloader's entropy rather than radio
    // noise, still no constant.
    //
    // The NM-CYD-C5 is the same fault with less ambiguity: GPIO34 does not
    // exist on a C5 at all, and the board says so twice on every boot --
    //   E adc_common: adc_io_to_channel(29): invalid gpio number
    //   __analogRead(): Pin 34 is not ADC pin!
    // -- after which the seed is 0 and the digital rain opens on the same
    // frame every time. Confirmed on hardware, not inferred.
    //
    // The ZLX-ESP32-2 share the ESP32-C5 limitation:
    // GPIO34 does not exist on this chip and is not an ADC input.
    // Using analogRead() there would produce an invalid reading, so
    // use the hardware RNG instead.
    randomSeed(esp_random());
#else
    // Analog read on a floating pin is plenty.
    randomSeed(analogRead(34));
#endif

    // The backlight goes down while the radios come up, and back to your
    // setting once they are running.
    //
    // WiFi calibrates its RF front end when it starts and Bluetooth does the
    // same a moment later, and together they are the largest current the
    // board ever draws. On top of a full-brightness backlight that was more
    // than a weak USB port could hold: the JC2432W328C capacitive board
    // browned out at exactly this point on every boot -- three seconds a
    // cycle, forever -- off any supply short of a powered hub. The backlight
    // is the one large load that nobody misses for a second at boot.
#if defined(CROWPANEL7)
    CrowBL::set(24);
#elif defined(CORES3)
    tft.brightness(24);
#elif defined(WS_S3_AMOLED175)
    amoledBacklight(24);
#elif defined(TAB5)
    Tab5Panel::backlight(24);
#elif defined(WIO_TRACKER_L2_PRO)
    WioL2::backlight(24);
#elif defined(TDECK_PLUS)
    tdeckBacklight(24);
#elif defined(M5TOUGH)
    M5Tough::backlight(24);
#elif defined(WAVESHARE_C5)
    WsC5::setBacklight(24);
#elif defined(ZLX_ESP32_2)
    ledcWrite(TFT_BL, 24);
#else
    ledcWrite(BL_CH_ORIG, 24);
    ledcWrite(BL_CH_CAP,  24);
    ledcWrite(BL_CH_AWOK, 24);
#endif

    // The black box, before the radios: this boot's record -- with the crash
    // in it when there was one -- then the log as the last boot left it, so
    // nothing live has landed in the log yet. After the boot check, so the
    // record has the time when there is a network to ask.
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
#if SQW_BOOT_POWEROFF
    bootStage(3);
#endif

#if defined(TWATCH_S3)
    // The wardrive log, and its GPS if wardriving was left on.
    wardriveBegin();
#endif
    Encounters::begin();
    bootHoldCheck();
#if SQW_WIGLE_UPLOAD
    // The upload pauses the radios the way a WiFi update does.
    WigleUp::begin();
    WigleUp::setRadioHooks([] { engine.startUpdateRadio(); }, [] { engine.stopUpdateRadio(); });
#endif

#if defined(TWATCH_S3)
    // What the watch is like at the moment the radios start. A boot that
    // ran the touch calibration first hears the room; a plain boot comes up
    // deaf. Logged so the two kinds of boot can be compared line by line.
    {
        nvs_stats_t st = {};
        nvs_get_stats(NULL, &st);
        snprintf(g_bootRadioLine, sizeof g_bootRadioLine,
                 "radios started at %lu ms; chip %.1f C; heap %lu; nvs used %u free %u; calibration %s; self-heal restart %u",
                 (unsigned long)millis(), temperatureRead(), (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                 (unsigned)st.used_entries, (unsigned)st.free_entries,
                 s_calRanThisBoot ? "RAN this boot" : "skipped", (unsigned)s_healCount);
        Serial.printf("[boot] %s\n", g_bootRadioLine);
    }
#endif
#if defined(SENSE_CYD_APP) && SENSE_NO_BLE
    if (Settings::sensing() && senseNeedsNoBle()) {
        s_senseNoBleBoot = true;
        DetectionEngine::skipBleThisBoot();
    }
#endif
    engine.init();
    bootHoldCheck();
#if defined(TAB5)
    tab5RadioUpdatePrompt();   // only when the C6 linked but has no sniff extension
#endif
#if SQUACH_LORA
    // The LoRa radio, after WiFi and Bluetooth: its own task and its own bus.
    // Receive only. Console LORA for what it hears.
    Lora::begin();
#endif
#if defined(CROWPANEL7_PERIPH_PROBE)
    crowPeriphProbe();
#endif
    // After the engine: the card leans on the lifetime counts to pick which
    // type sits out, and those are read in init().
    Bingo::begin(engine);
    Dex::begin();
    Regulars::begin();
    WatchList::begin();   // before the radios: they feed it
    // The trail: where the board has been, with the saved networks naming HOME.
    Places::begin();
    Places::setHomeCheck([](const char* ssid) { return OtaWifi::savedIndexOf(ssid) >= 0; });
    MyAlerts::begin();
    DailyRecap::begin();
    Squachy::setIdleProvider([]() { return Notices::idleLine(engine); });
    Squachy::setNearProvider([](int8_t& rssi) -> const char* {
        const Detection* best = nullptr;
        for (uint8_t i = 0; i < engine.logCount(); i++) {
            const Detection* d = engine.logAt(i);
            if (d && d->active && !d->restored && !IgnoreList::contains(d->mac) && (!best || d->rssi > best->rssi)) best = d;
        }
        if (!best) return nullptr;
        rssi = best->rssi;
        return Plain::name(best->type, best->vendor);
    });
#if SQUACH_MESH
    // After the radio is up and before anything can ask whether messages are
    // ready: this is where the crypto self-test runs, on the real cipher,
    // against a frame built by an independent implementation.
    MeshTalk::begin();
#endif
#if SQW_BOOT_POWEROFF
    bootStage(9);
#endif
    bootHoldCheck();
    PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);   // the last chance is over: its words go
    panelShow();
    applyBrightness();
    // After a wipe the board comes back the way the wipe asked: straight to the
    // main screen, unlocked, with no splash and no boot quip, after a duress
    // PIN -- so it reads as an unlock and not a restart -- or locked after the
    // tenth wrong guess.
    const WipeBoot wb = takeWipeBoot();
    if (wb == WipeBoot::UNLOCKED) {
        Security::forceUnlock();
        enterClear();
    } else {
        if (wb == WipeBoot::LOCKED) Security::lock();
        Squachy::trigger(Squachy::Event::BOOTED, DetectionType::UNKNOWN, engine.lifetimeTotal());
        enterBoot();
    }
#if SQW_BOOT_POWEROFF
    bootStage(10);
#endif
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
    ResizableSprite& f = frame;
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

#if SQW_DEVTOOLS
// SHOT: the frame as it is about to go out, cursor and all, as hex rows of
// the 8-bit (RGB332) sprite. tools/shot.py turns it into a PNG.
static void devShotDump(const uint8_t* p, int w, int h, uint8_t depth) {
    if (!p || depth != 8) { Serial.println("[shot] no 8-bit frame"); return; }
    static const char HEX_[] = "0123456789abcdef";
    // Each row is "R<y>:<hex>" so a log line from another task landing in the
    // middle costs nothing. The USB CDC drops what does not fit, so every
    // write is retried until it has all gone.
    char* row = (char*)malloc(2 * w + 12);
    if (!row) { Serial.println("[shot] no memory"); return; }
    Serial.printf("\n[shot] BEGIN %d %d %u\n", w, h, (unsigned)state);
    for (int y = 0; y < h; y++) {
        int n = snprintf(row, 12, "R%d:", y);
        for (int x = 0; x < w; x++) {
            const uint8_t v = p[y * w + x];
            row[n++] = HEX_[v >> 4]; row[n++] = HEX_[v & 15];
        }
        row[n++] = '\n';
        const uint8_t* q = (const uint8_t*)row;
        const uint32_t give = millis() + 500;
        while (n > 0 && (int32_t)(millis() - give) < 0) {
            const size_t sent = Serial.write(q, (size_t)n);
            q += sent; n -= (int)sent;
            if (!sent) delay(1);
        }
    }
    Serial.println("[shot] END");
    free(row);
}
static void devShotDump() { devShotDump(frame.buf(), frame.bufW(), frame.bufH(), frame.getColorDepth()); }
#if defined(CARDPUTER_ADV)
static void devShotDump(TFT_eSprite& f) {
    devShotDump((const uint8_t*)f.getPointer(), f.width(), f.height(), f.getColorDepth());
}
#endif
#endif
#if SENSE_ARENA
// Rows of the frame pushFrame sends: 0 is all of them. drawTwoBand sets it to
// half while sensing has the bottom half of the buffer.
static int32_t s_pushRows = 0;
#endif
static inline void pushFrame(int x, int y) {
#if SQW_DEVTOOLS
    if (g_devShot) { g_devShot = false; devShotDump(); }
#endif
#if defined(TWATCH_S3)
    if (s_panelAsleep) return;   // nothing to show it to; see applyBrightness()
#else
    // A backlight at 0 (POCKET MODE on the BOOT-button boards, or DIM LEVEL
    // 0 once the screen timeout lands) shows nothing: the 15-30 ms push of a
    // frame nobody can see is battery and loop time the radios could have.
    // The panel keeps the last frame it was sent, so the first push after
    // the light comes back is a full one (the row record is stale by then).
    {
        static bool skipped = false;
        if (screenDark()) { skipped = true; return; }
        if (skipped) { skipped = false; FramePush::invalidate(); }
    }
#endif
#if defined(CARDPUTER_ADV)
    // With the EXT panel taking a push of its own, the built-in screen is
    // only sent when it has changed: a menu sits still, and 17 ms a frame
    // spent re-sending it is the big screen's frame rate.
    if (s_extOn && frame.getColorDepth() == 8) {
        static uint32_t last = 0;
        const uint32_t* p = (const uint32_t*)frame.buf();
        const size_t n = (size_t)frame.bufW() * (size_t)frame.bufH() / 4;
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
        if (h == last) return;
        // A list's dimmed backdrop still drifts, which is not worth a push a
        // frame: four a second while nobody is pressing anything, every
        // frame for a moment after a key.
        static uint8_t idle = 0;
        if (millis() - lastTouch > 1500 && (++idle & 3)) return;
        last = h;
    }
#endif
    uint32_t t0 = micros();
    // The overlapped push converts the next 64 bytes while the previous 64
    // are on the wire, instead of spinning -- see frame_push.h. It declines
    // rather than half-draws, and the ordinary push is what it declines to;
    // both leave the frame fully on the panel before the clock below stops,
    // so DIAGNOSTICS and the [frame] line measure the same thing either way.
    // The buffer and its REAL size: with a viewport set the sprite reports the
    // viewport's size, not the buffer's, and cyd35 pushes through one.
#if defined(CROWPANEL7)
    // No wire to overlap and no pushSprite fallback: the framebuffer is
    // memory, and CrowBlit writes the changed rows straight into it, doing
    // the 8->16 bit conversion on the way. It declines only if the panel
    // never came up, in which case there is nowhere to put the frame at all.
    CrowBlit::push(frame.buf(), frame.bufW(), frame.bufH(), x, y);
#elif defined(CORES3)
    tft.pushFrame(frame.buf(), frame.bufW(), frame.bufH(), x, y);
#elif defined(TAB5)
    // Same shape: the framebuffer is memory and Tab5Blit writes the changed
    // columns into it, turned landscape and doubled on the way.
    Tab5Blit::push(frame.buf(), frame.bufW(), frame.bufH(), x, y);
#else
#if SQW_PUSH_ASYNC
    // The push task takes this frame and the loop draws the next into the
    // other buffer, which holds the frame before last. Nothing is copied
    // across: copying the 75 KB through PSRAM cost 13 ms a frame (measured),
    // more than the wait it was meant to save, and every screen draws its
    // whole picture every frame (checked by eye on every screen; FramePush
    // has a counter behind SQW_C5_FLIP_DIAG for the day one does not). The
    // wait inside asyncSubmit() is what "push" measures now.
    if (s_frameB && frame.getColorDepth() == 8 && FramePush::asyncOn()) {
        // Between the last push finishing and this one starting the bus is
        // free: the one place touch can be read without waiting on a frame.
        FramePush::asyncWait();
#if defined(NM_CYD_C5) && !defined(WS_C5_35) && !defined(ZLX_ESP32_2)
        FramePush::busLock();
        s_tsDown  = readTouchRaw(s_tsA, s_tsB);
        s_tsValid = true;
        FramePush::busUnlock();
#endif
        if (FramePush::asyncSubmit(frame.buf(), frame.bufW(), frame.bufH(), x, y)) {
            s_frameB = frame.swapBuf(s_frameB);
            // The first frame of a new screen is copied into the buffer the
            // next one is drawn in. Most screens clear the whole panel once,
            // in their Init, and then repaint only their body each frame --
            // so the clear reached one buffer and the other still held the
            // screen before, and the strips the body never touches flipped
            // between the two every frame (DIAGNOSTICS' button bar, found on
            // the board 2026-10-03). Once per screen change: the copy is the
            // 13 ms that was too dear every frame.
            if ((int)state != s_pushedState || s_frameKeep) {
                s_pushedState = (int)state; s_frameKeep = false;
                memcpy(frame.buf(), s_frameB, (size_t)frame.bufW() * (size_t)frame.bufH());
            }
            s_pushAccumUs += micros() - t0;
            return;
        }
    }
    FramePush::asyncWait();                   // the ordinary push below needs the panel free
#endif
#if SENSE_ARENA
    if (s_pushRows) {
        if (!FramePush::push(tft, frame.buf(), frame.bufW(), s_pushRows, x, y)) {
            frame.pushSprite(x, y, 0, 0, frame.bufW(), s_pushRows);
            FramePush::invalidate();
        }
        s_pushAccumUs += micros() - t0;
        return;
    }
#endif
    if (frame.getColorDepth() != 8 ||
        !FramePush::push(tft, frame.buf(), frame.bufW(), frame.bufH(), x, y)) {
#if defined(WIO_TRACKER_L2_PRO)
        WioL2::pushFallback(frame.buf(), frame.bufW(), frame.bufH());
#else
        frame.pushSprite(x, y);
#endif
        FramePush::invalidate();   // the panel now holds something push() did not record
    }
#endif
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
#if SENSE_ARENA
    // HUMAN SENSING has the bottom half of the buffer (sense_arena.h): the
    // screen is drawn the 3.5" way, twice through the top half, and each band
    // is pushed as it is finished. loop()'s own push is skipped meanwhile.
    if (s_senseArenaOn) {
        const int w = frame.bufW(), halfH = frame.bufH() / 2;
        // Laid out full size, clipped to the top half (fast_sprite.h).
        DrawBand::set(0, halfH);
        frame.setViewportCapped(0, 0, w, frame.bufH());
        frame.fillRect(0, 0, w, frame.bufH(), Theme::BG);
        draw((TFT_eSPI&)frame, true);
        s_pushRows = halfH;
        pushFrame(0, 0);
        DrawBand::set(halfH, frame.bufH());
        frame.setViewportCapped(0, -halfH, w, frame.bufH());
        frame.fillRect(0, 0, w, frame.bufH(), Theme::BG);
        draw((TFT_eSPI&)frame, false);
        pushFrame(0, halfH);
        s_pushRows = 0;
        DrawBand::all();
        frame.setViewportCapped(0, 0, w, frame.bufH());   // back to the top half only
        return;
    }
#endif
    draw(*canvas, true);
}

#if defined(SENSE_CYD_APP) && SENSE_ARENA
// PACK or THEATER on the console, and the card is (or is about to be) let go
// for HUMAN SENSING: leave it. The loop mounts the card again within seconds.
bool consoleCardAway() {
    if (psramFound()) return false;   // the card stays in there
    if (state == AppState::SENSING) { g_senseConsole = 2; return true; }
    return engine.sd().released();
}
#endif

#if defined(SENSE_CYD_APP)
// SENSE SHOT on the console: the last frame as it sits in the 8-bit sprite
// (RGB332), one "#R<row>:" line of hex per row, so a bench script can turn
// it into a PNG and the screen can be checked without a camera.
void consoleFrameShot() {
    if (!frameBufferOk || frame.getColorDepth() != 8 || !frame.getPointer()) { Serial.println("[sense] shot: no 8-bit frame"); return; }
    const uint8_t* px = frame.buf() ? frame.buf() : (const uint8_t*)frame.getPointer();   // the emulator has no buf()
#if SQW_PUSH_ASYNC
    // The boards that push in the background swap two buffers, and the console
    // is read before the next frame is drawn: what the panel shows is in the
    // other one. (getPointer() was the older picture every second time.)
    if (s_frameB && FramePush::asyncOn()) px = s_frameB;
#endif
    const int w = frame.width(), h = frame.height();
#if defined(SQW_S3) || (defined(TAB5) && !defined(CROWPANEL_P4)) || defined(WAVESHARE_C5)
    // Native USB drops what the host has not read yet (setup()); a shot is
    // only ever asked for by a host that is reading, so it may wait for it.
    Serial.setTxTimeoutMs(250);
#endif
    Serial.printf("#SHOT %d %d rgb332\n", w, h);
    static const char HX[] = "0123456789abcdef";
    // From the heap for the length of the shot: a bench command has no
    // business holding a kilobyte of fixed RAM on every board for good.
    const int cap = 8 + 2 * w + 2;
    char* line = (char*)malloc(cap);
    if (!line) { Serial.println("[sense] shot: no memory"); return; }
    for (int y = 0; y < h; y++) {
        int n = snprintf(line, cap, "#R%03d:", y);
        for (int x = 0; x < w && n < cap - 3; x++) { const uint8_t v = px[y * w + x]; line[n++] = HX[v >> 4]; line[n++] = HX[v & 15]; }
        line[n] = 0;
        Serial.println(line);
        serialFlush();   // a row at a time: at 2 Mbaud whole rows went missing on the PC
    }
    free(line);
    Serial.println("#SHOT END");
#if defined(SQW_S3) || (defined(TAB5) && !defined(CROWPANEL_P4)) || defined(WAVESHARE_C5)
    serialFlush();
    Serial.setTxTimeoutMs(0);
#endif
}
#endif

static inline uint32_t emaUpdate(uint32_t avg, uint32_t sample) {
    return avg ? avg + ((int32_t)sample - (int32_t)avg) / 8 : sample;
}

// The frame time of the last screen worth timing, for DIAGNOSTICS: the whole
// frame (drawing, push and everything else in the loop), not the backdrop
// alone, and not the menu the reading is taken from. Its own average, begun
// afresh on each such screen once its entry glitch is over, so none of the
// screen before it is mixed in.
static const char* timedScreenName(AppState s) {
    switch (s) {
        case AppState::CLEAR:       return "MAIN";
        case AppState::LOG:         return "LOG";
        case AppState::DESK:        return "DESK";
        case AppState::RAWSCAN:     return "SCAN";
        case AppState::HUNT:        return "HUNT";
        case AppState::ALERT:       return "ALERT";
        case AppState::WATCH_ALERT: return "WATCH";
        case AppState::SENSING:     return "SENSING";
        case AppState::GUIDE:       return "GUIDE";
        default:                    return nullptr;
    }
}
static const char* s_lastScreenName = nullptr;
static uint32_t    s_lastScreenUs   = 0;
static uint32_t    s_lastScreenAt   = 0;     // transitionStart of the screen being timed

#if defined(TWATCH_S3)
// ---- GPS and wardriving (the T-Watch S3 Plus) --------------------------------
// The S3 Plus carries a u-blox MIA-M10Q (an LS550G on some batches). Its
// sentences go to Gnss (gnss.h); a fix stamps what Wardrive (wardrive.h)
// writes. The plain S3 has no GNSS: the probe finds nothing, says so once,
// and powers the rails back down.
//
// The board variant (arduino-esp32 variants/lilygo_twatch_s3) has the ESP32
// receiving on GPIO41 and sending on 42; LilyGo's docs table names the same
// pins from the module's side, which reads the other way round. Power: BLDO1
// on revisions with BOOT/RST buttons, DC3 on earlier ones, and the LS550G
// version also wants DC4 at 850 mV (LilyGoLib docs/hardware).
//
// Console: GPS / GPS OFF / GPS STATUS; GPS FAKE lat lon (a bench fix, rows
// marked and left out of an export); WARDRIVE ON / OFF; WIGLE (the file, over
// USB), WIGLE ALL (bench rows too), WIGLE CLEAR.
static bool     s_gpsOn = false, s_gpsFound = false;
static uint8_t  s_gpsTry = 0;           // index into GPS_BAUDS, then the DC4 retry
static uint32_t s_gpsTryAt = 0, s_gpsSumAt = 0, s_gpsGoodAt = 0;
// Resting: indoors the GPS searches flat out all day and never fixes (3.7 h
// at work on 2026-09-29). After SEARCH_FIRST_MS with no fix it is powered
// down for REST_MS, then gets RETRY_MS to find the sky before resting again;
// a fix resets it to the long first search.
static const uint32_t GPS_SEARCH_FIRST_MS = 10u * 60u * 1000u;
static const uint32_t GPS_RETRY_MS        = 2u * 60u * 1000u;
static const uint32_t GPS_REST_MS         = 5u * 60u * 1000u;
static bool     s_gpsResting = false, s_gpsRetried = false;
static uint32_t s_gpsSearchFrom = 0, s_gpsRestUntil = 0, s_gpsLastFixAt = 0;
static const uint32_t GPS_BAUDS[] = { 38400, 9600, 115200 };
// The best since switched on, for a watch that was off the cable while it
// happened: GPS STATUS asks.
static uint32_t s_gpsOnAt = 0, s_gpsFirstFixMs = 0;
static uint8_t  s_gpsBestView = 0, s_gpsBestHeard = 0, s_gpsBestUsed = 0;
static bool     s_gpsSummaries = false;  // the 5 s lines, only when asked for on the console
extern volatile uint8_t g_consoleGps;    // 1 on, 2 off, 3 status, 4 fake, 5..7 wardrive/wigle
extern volatile int32_t g_consoleFakeLat7, g_consoleFakeLon7;

static void gpsPower(bool on, bool dc4) {
    if (on) {
        s_pmu.setBLDO1Voltage(3300); s_pmu.enableBLDO1();
        s_pmu.setDC3Voltage(3300);   s_pmu.enableDC3();
        if (dc4) { s_pmu.setDC4Voltage(850); s_pmu.enableDC4(); }
    } else {
        s_pmu.disableBLDO1(); s_pmu.disableDC3(); s_pmu.disableDC4();
    }
}

static void gpsOpen(uint32_t baud) {
    Serial1.end();
    Serial1.begin(baud, SERIAL_8N1, 41, 42);   // our RX 41, TX 42
    s_gpsTryAt = millis();
    s_gpsGoodAt = Gnss::good();
}

static void gpsStart(bool summaries) {
    if (!s_pmuOk) return;
    s_gpsOn = true; s_gpsFound = false; s_gpsTry = 0;
    s_gpsSummaries = summaries;
    s_gpsOnAt = millis(); s_gpsFirstFixMs = 0;
    s_gpsResting = false; s_gpsRetried = false; s_gpsSearchFrom = millis(); s_gpsLastFixAt = 0;
    s_gpsBestView = s_gpsBestHeard = s_gpsBestUsed = 0;
    Gnss::reset();
    gpsPower(true, false);
    delay(50);
    gpsOpen(GPS_BAUDS[0]);
    s_gpsSumAt = millis();
}

static void gpsStop() {
    s_gpsOn = false;
    s_gpsResting = false;
    Serial1.end();
    gpsPower(false, false);
}

#endif  // TWATCH_S3, for a moment: the LoRa pill is the T-Deck's too
#if SQUACH_LORA && (defined(TWATCH_S3) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
// New LoRa chat messages: a pink pill at the top of the main screen, under
// the GPS counter when that is showing, and only while there is something
// unread. A tap opens LORA CHATS. Drawn with the GPS counter, under the
// speech bubbles.
static int16_t s_loraBadgeX = -1, s_loraBadgeY = 0, s_loraBadgeW = 0, s_loraBadgeH = 0;
void twatchLoraBadge(TFT_eSPI& t) {
    s_loraBadgeX = -1;
    const uint16_t u = uiLoraChatUnread();
#if SQW_LORA_BUTTON
    // Not a pill there but a button of its own beside LOG, up for as long as
    // the radio is on: the pill was too small to hit and pushed the counters
    // down into Squachy's hair (2026-12-30).
    (void)t;
    Theme::setLoraButton(Settings::loraListen() == 0 ? -1 : (int)u);
#else
    if (Settings::loraListen() == 0 || !u) return;
    char txt[20];
    snprintf(txt, sizeof txt, "LORA %u NEW", (unsigned)u);
    t.setTextSize(Theme::uiTextSize(t, 1));
    const int w = t.textWidth(txt) + 10, h = t.fontHeight() + 6;
    const int x = (t.width() - w) / 2;
    const int y = s_gpsOn ? 4 + h + 3 : 4;   // under the watch's GPS counter
    t.fillRoundRect(x, y, w, h, 4, Theme::BG);
    t.drawRoundRect(x, y, w, h, 4, Theme::PINK);
    t.setTextColor(Theme::PINK, Theme::BG);
    t.setCursor(x + 5, y + 3);
    t.print(txt);
    s_loraBadgeX = (int16_t)x; s_loraBadgeY = (int16_t)y; s_loraBadgeW = (int16_t)w; s_loraBadgeH = (int16_t)h;
#endif
}
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
// The T-Deck has a speaker and no buzzer: the squad's ding-dong for a new
// LoRa chat message, under the same rules as the watch's buzz below (not
// with the chats open, once in thirty seconds at most; play() applies the
// SOUND setting, night and the dimmed screen).
static void tdeckLoraSoundTick(uint32_t now) {
    static uint32_t lastCheck = 0, lastDing = 0;
    static uint16_t lastUnread = 0;
    if (now - lastCheck < 1000) return;
    lastCheck = now;
    const uint16_t u = uiLoraChatUnread();
    // MESSAGE SOUND (LORA SETTINGS) off: the pill and the badge still count.
    if (u > lastUnread && Settings::loraMsgSound() && state != AppState::LORA_CHAT && state != AppState::LORA_HOME &&
        (!lastDing || now - lastDing > 30000)) {
        lastDing = now;
        Sound::play(Sound::Id::MESSAGE);
    }
    lastUnread = u;
}
#endif
// A finger's worth of slack around it: the pill is small on a watch.
static bool twatchLoraBadgeHit(int x, int y) {
    return s_loraBadgeX >= 0 && x >= s_loraBadgeX - 8 && x < s_loraBadgeX + s_loraBadgeW + 8 &&
           y >= s_loraBadgeY - 6 && y < s_loraBadgeY + s_loraBadgeH + 8;
}
#if defined(TWATCH_S3)
// One soft buzz for a new message, not while the chats are open, and not
// more than once in thirty seconds however busy the channel is.
static void twatchLoraBuzzTick(uint32_t now) {
    static uint32_t lastCheck = 0, lastBuzz = 0;
    static uint16_t lastUnread = 0;
    if (now - lastCheck < 1000) return;
    lastCheck = now;
    const uint16_t u = uiLoraChatUnread();
    if (u > lastUnread && Settings::loraMsgSound() && state != AppState::LORA_CHAT && (!lastBuzz || now - lastBuzz > 30000)) {
        lastBuzz = now;
        twatchBuzz(Buzz::MESSAGE);
    }
    lastUnread = u;
}
#endif  // TWATCH_S3
#endif  // SQUACH_LORA on the watch or the T-Deck
#if defined(TWATCH_S3)   // and the watch's section carries on

// While the GPS is on, a small counter at the top of the main screen: how
// many satellites it hears, how many it uses, FIX once it has one -- and,
// wardriving, how many rows are kept. Read without a cable, on a windowsill.
// Drawn by uiClearTick() straight after the background, like the corner
// clock, so Squachy's speech bubbles go over it rather than under it.
void twatchGpsBadge(TFT_eSPI& t) {
    if (!s_gpsOn) return;
    const Gnss::Sky k = Gnss::sky();
    const Gnss::Fix& f = Gnss::fix();
    const bool fix = Gnss::fresh(millis());
    char txt[40];
    if (s_gpsResting)                  snprintf(txt, sizeof txt, "GPS RESTING");
    else if (!s_gpsFound)              snprintf(txt, sizeof txt, "GPS STARTING");
    else if (fix && Wardrive::enabled()) snprintf(txt, sizeof txt, "GPS FIX %u  %lu ROWS", f.used, (unsigned long)Wardrive::count());
    else if (fix)                      snprintf(txt, sizeof txt, "GPS FIX  %u SATS", f.used);
    else                               snprintf(txt, sizeof txt, "GPS %u HEARD  %u USED", k.heard, f.used);
    t.setTextSize(Theme::uiTextSize(t, 1));
    const int w = t.textWidth(txt) + 10, h = t.fontHeight() + 6;
    const int x = (t.width() - w) / 2, y = 4;
    const uint16_t col = fix ? Theme::GREEN : Theme::CYAN;
    t.fillRoundRect(x, y, w, h, 4, Theme::BG);
    t.drawRoundRect(x, y, w, h, 4, col);
    t.setTextColor(col, Theme::BG);
    t.setCursor(x + 5, y + 3);
    t.print(txt);
}

#endif  // TWATCH_S3
#if defined(TWATCH_S3) || defined(WD_FLASH)   // the flash store's export
// The WiGLE file over USB, between two marker lines tools/wigle_dump.py looks
// for. The native USB console drops what does not fit its buffer (see the
// setTxTimeoutMs(0) in setup), and the first export lost the end of the
// column line that way. So this writes only as much as the buffer has room
// for, and waits for the host to take the rest; a host that stops reading
// for two seconds ends the export rather than hanging the watch.
static bool usbWriteAll(const char* p, size_t n) {
    uint32_t waitFrom = millis();
    while (n) {
        const int room = Serial.availableForWrite();
        if (room <= 0) {
            if (millis() - waitFrom > 2000) return false;
            delay(1);
            continue;
        }
        const size_t k = (size_t)room < n ? (size_t)room : n;
        const size_t w = Serial.write((const uint8_t*)p, k);
        p += w; n -= w;
        if (w) waitFrom = millis();
    }
    return true;
}

static void wigleExport(bool includeFake) {
    char buf[512];   // the two header lines run past 330 with a long version string
    struct Ctx { bool fake, ok; uint32_t rows, skipped; char* buf; } c = { includeFake, true, 0, 0, buf };
    usbWriteAll("=== WIGLE BEGIN ===\n", 20);
    const size_t h = Wardrive::fileHeader(buf, sizeof buf);
    c.ok = usbWriteAll(buf, h);
    if (c.ok) Wardrive::forEach([](const Wardrive::Record& r, void* p) {
        Ctx& c = *(Ctx*)p;
        if ((r.flags & Wardrive::F_FAKE) && !c.fake) { c.skipped++; return true; }
        const size_t n = Wardrive::csvRow(r, c.buf, 320);
        if (n && !usbWriteAll(c.buf, n)) { c.ok = false; return false; }
        if (n) c.rows++;
        return true;
    }, &c);
    const int n = snprintf(buf, sizeof buf, "=== WIGLE END %lu rows (%lu bench rows left out)%s ===\n",
                           (unsigned long)c.rows, (unsigned long)c.skipped, c.ok ? "" : " INCOMPLETE");
    usbWriteAll(buf, (size_t)n);
}
#endif  // TWATCH_S3 || WD_FLASH
#if defined(TWATCH_S3)

static void gpsTick() {
    const uint8_t cmd = g_consoleGps;
    if (cmd) g_consoleGps = 0;
    if (cmd == 1) { gpsStart(true); Serial.println("[gps] on"); }
    else if (cmd == 2) { gpsStop(); Serial.println("[gps] off"); }
    else if (cmd == 3) {
        const Gnss::Fix& f = Gnss::fix();
        Serial.printf("[gps] status: %s; on %lu s; most in view %u, heard %u, used %u; ",
                      s_gpsOn ? "on" : "off", s_gpsOn ? (unsigned long)((millis() - s_gpsOnAt) / 1000) : 0ul,
                      s_gpsBestView, s_gpsBestHeard, s_gpsBestUsed);
        if (s_gpsFirstFixMs) Serial.printf("FIRST FIX after %lu s%s, now %s at %ld,%ld\n",
                                           (unsigned long)(s_gpsFirstFixMs / 1000), Gnss::faked() ? " (fake)" : "",
                                           Gnss::fresh(millis()) ? "fixed" : "lost", (long)f.lat7, (long)f.lon7);
        else Serial.println("never had a fix");
        Serial.printf("[wardrive] %s; %lu rows kept of %lu; this boot %lu written, %lu skipped as repeats, %lu dropped\n",
                      Wardrive::enabled() ? "ON" : "off", (unsigned long)Wardrive::count(), (unsigned long)Wardrive::capacity(),
                      (unsigned long)Wardrive::written(), (unsigned long)Wardrive::skipped(), (unsigned long)Wardrive::dropped());
    }
    else if (cmd == 4) {
        const uint32_t e = Clock::isSet() ? Clock::nowEpoch() : 0;
        Gnss::fake(g_consoleFakeLat7, g_consoleFakeLon7, e, millis());
        if (!s_gpsFirstFixMs) s_gpsFirstFixMs = millis() - s_gpsOnAt + 1;
        Serial.printf("[gps] BENCH FIX at %ld,%ld%s -- rows written now are marked and left out of WIGLE\n",
                      (long)g_consoleFakeLat7, (long)g_consoleFakeLon7, e ? "" : "; the clock is not set, so no rows until it is");
    }
    else if (cmd == 5) { Wardrive::setEnabled(true);  if (!s_gpsOn) gpsStart(false); Serial.println("[wardrive] ON"); }
    else if (cmd == 6) { Wardrive::setEnabled(false); gpsStop(); Serial.println("[wardrive] off"); }
    else if (cmd == 7) wigleExport(false);
    else if (cmd == 8) wigleExport(true);
    else if (cmd == 9) {
        Wardrive::clear();
#if SQW_WIGLE_UPLOAD
        WigleUp::forgetProgress();
#endif
        Serial.println("[wardrive] cleared");
    }

    // A bench fix is held until a real one replaces it; refreshed here so it
    // does not go stale while the console test runs.
    if (Gnss::faked()) Gnss::fake(Gnss::fix().lat7, Gnss::fix().lon7, Clock::isSet() ? Clock::nowEpoch() : 0, millis());

    if (!s_gpsOn) { Wardrive::tick(millis()); return; }
    if (s_gpsResting) {
        if ((int32_t)(millis() - s_gpsRestUntil) < 0) { Wardrive::tick(millis()); return; }
        // Back on, on the rails and baud that worked, for a short look.
        s_gpsResting = false; s_gpsRetried = true; s_gpsSearchFrom = millis();
        gpsPower(true, s_gpsTry >= 3);
        delay(50);
        gpsOpen(GPS_BAUDS[s_gpsTry % 3]);
        Serial.println("[gps] awake again: looking for the sky");
    }
    while (Serial1.available()) Gnss::feed((char)Serial1.read(), millis());
    const uint32_t now = millis();
    if (Gnss::fresh(now) && !Gnss::faked()) { s_gpsLastFixAt = now; s_gpsRetried = false; }
    if (s_gpsFound && !Gnss::fresh(now)) {
        const uint32_t from = (int32_t)(s_gpsLastFixAt - s_gpsSearchFrom) > 0 ? s_gpsLastFixAt : s_gpsSearchFrom;
        if (now - from > (s_gpsRetried ? GPS_RETRY_MS : GPS_SEARCH_FIRST_MS)) {
            Serial1.end();
            gpsPower(false, false);
            s_gpsResting = true;
            s_gpsRestUntil = now + GPS_REST_MS;
            Serial.printf("[gps] no fix for %lu s: resting %lu s\n", (unsigned long)((now - from) / 1000),
                          (unsigned long)(GPS_REST_MS / 1000));
            Wardrive::tick(now);
            return;
        }
    }
    if (!s_gpsFound) {
        if (Gnss::good() - s_gpsGoodAt >= 3) {
            s_gpsFound = true;
            Serial.printf("[gps] a GNSS is talking at %lu baud\n", (unsigned long)GPS_BAUDS[s_gpsTry % 3]);
            // A GPS answered: this is an S3 Plus, and its bigger cell can
            // take the faster charge from now on.
            if (!Settings::watchPlus()) { Settings::setWatchPlus(); twatchApplyCharge(); }
        } else if (now - s_gpsTryAt > 2500) {
            // Three bauds with BLDO1 and DC3, then the same three with DC4 too.
            s_gpsTry++;
            if (s_gpsTry == 3) { gpsPower(true, true); delay(50); }
            if (s_gpsTry >= 6) {
                Serial.println("[gps] no GNSS answered: not an S3 Plus, or its GPS is not powered this way");
                gpsStop();
                // WARDRIVE on a watch with no GPS: say so and switch it off,
                // rather than leave a row reading GPS STARTING forever.
                if (Wardrive::enabled()) {
                    Wardrive::setEnabled(false);
                    Theme::showToast("NO GPS ON THIS WATCH", "Wardriving needs the S3 Plus", Theme::AMBER);
                }
                return;
            }
            gpsOpen(GPS_BAUDS[s_gpsTry % 3]);
        }
    }
    const Gnss::Sky k = Gnss::sky();
    const Gnss::Fix& f = Gnss::fix();
    if (k.view > s_gpsBestView) s_gpsBestView = k.view;
    if (k.heard > s_gpsBestHeard) s_gpsBestHeard = k.heard;
    if (f.used > s_gpsBestUsed) s_gpsBestUsed = f.used;
    if (f.valid && !Gnss::faked() && !s_gpsFirstFixMs) {
        s_gpsFirstFixMs = now - s_gpsOnAt;
        Serial.printf("[gps] FIRST FIX after %lu s, %u satellites\n", (unsigned long)(s_gpsFirstFixMs / 1000), f.used);
    }
    // Satellite time is the best clock this watch will ever be offered.
    if (f.valid && !Gnss::faked() && Gnss::utcEpoch() && !Clock::trusted()) {
        if (Clock::setEpoch(Gnss::utcEpoch())) Serial.println("[clock] set from GPS");
    }
    Wardrive::tick(now);
    if (s_gpsSummaries && s_gpsFound && now - s_gpsSumAt > 5000) {
        s_gpsSumAt = now;
        Serial.printf("[gps] %s; %u used; in view %u, heard %u\n",
                      Gnss::fresh(now) ? "FIX" : "no fix yet", f.used, k.view, k.heard);
    }
}

// For the WARDRIVE row: 0 off, 1 looking for the module, 2 no fix, 3 fix,
// 4 resting between looks.
uint8_t twatchGpsState() {
    if (!s_gpsOn) return 0;
    if (s_gpsResting) return 4;
    if (!s_gpsFound) return 1;
    return Gnss::fresh(millis()) ? 3 : 2;
}

// At boot: the store, and the GPS back on if wardriving was left on.
static void wardriveBegin() {
    Wardrive::begin();
    if (Wardrive::enabled()) gpsStart(false);
}
#endif

#if defined(CYD_GPS)
// ---- GPS on the CYD (cyd-gps builds) ------------------------------------------
// An ATGM336H with its TX on GPIO35 (P3), at 9600 baud. Its sentences go to
// Gnss (gnss.h); a fresh fix puts a position on each SD row and on the alert
// card, and its time sets a clock that has no network time this boot.
// No power control (the CYD has none) and no baud search.
//
// Not behind CYD: the emulator's squachsim-live compiles this file with no
// board macro, and its Serial2 replays the NMEA file named by SQUACHSIM_NMEA.
//
// Console: GPS STATUS; GPS FAKE lat lon (a bench fix, marked FAKE on the
// screens and the SD rows, and never used for the clock); GPS OFF ends it.
// Where the GPS module connects, per board:
// CYD: GPIO35 at 9600 baud, using Serial2 by default.
// Marauder V8: GPIO14 at 115200 baud.
// ZLX-ESP32-2: GPS TX to ESP RX on GPIO0, using Serial1 at 9600 baud.
// The ZLX pins and UART are supplied by its PlatformIO build flags.
// NM-CYD-C5 does not enable CYD_GPS in its own build configuration.
#ifndef CYD_GPS_RX
#define CYD_GPS_RX 35
#endif
#ifndef CYD_GPS_BAUD
#define CYD_GPS_BAUD 9600
#endif
#ifndef CYD_GPS_SERIAL
#define CYD_GPS_SERIAL Serial2
#endif
static bool     s_cydGpsClockSet = false;   // set from GPS once this boot
// Raw bytes off the wire, before the parser: tells "nothing on the pin" apart
// from "something there the parser does not take" (GPS STATUS prints both).
#if !defined(CYD_GPS_AUTO)
static uint32_t s_cydGpsBytes = 0;
static char     s_cydGpsRaw[48] = {};
static uint32_t s_cydGpsRawAt = 0;
#endif
static uint32_t s_cydGpsFirstFixMs = 0;     // millis() of the first real fix, 0 until then

// The module's baud is a guess until a sentence arrives. The CYD's ATGM336H
// talks at 9600; the T-Deck Plus's u-blox MIA-M10Q at 38400 out of the box,
// which is why its GPS sat silent for a two-hour walk on 2026-10-15 (0
// sentences, not 0 fixes). So: the board's default first, and if nothing
// parses in twenty seconds, the other one, back and forth until one does.
static uint32_t s_cydGpsBaud = CYD_GPS_BAUD;
static uint32_t s_cydGpsBaudAt = 0;
#if defined(CYD_GPS_RX_SEARCH)
// A board whose GPS can be wired to more than one pin (the Waveshare C5: the
// UART header's RXD, or IO3 on the 12-pin cable), and a module whose
// speed is a guess too. Every pin at every speed, a few seconds each, until a
// sentence parses -- a GOOD one, since noise at the wrong speed can pass for
// a bad sentence. The list is the build's: -DCYD_GPS_RX_SEARCH={3,12}.
static const int8_t   kGpsPins[]  = CYD_GPS_RX_SEARCH;
static const uint32_t kGpsBauds[] = { CYD_GPS_BAUD, 9600, 38400 };
static uint8_t        s_cydGpsTry = 0;
static int8_t         s_cydGpsPin = kGpsPins[0];
#else
static int8_t         s_cydGpsPin = CYD_GPS_RX;
#endif
#if defined(CYD_GPS_AUTO)
// The plain CYD builds: a module may be on P3 or may not (gps_find.h says how
// it is told). The port is open only while listening for one and once one has
// been heard; its memory is the heap's again otherwise.
static GpsFind s_gpsFind;
#if defined(CYD35) && !defined(CYD35C) && !defined(CYD40)
static const uint8_t kGpsWatch[] = { CYD_GPS_RX, 25, 32 };   // and the I2C plug of the 3.5" LCDWiki board
#else
static const uint8_t kGpsWatch[] = { CYD_GPS_RX };
#endif
static_assert(sizeof kGpsWatch <= GpsFind::PINS, "more pins than GpsFind watches");
// Pulled down where the chip can, so an empty pin rests low (35 cannot be).
static void gpsPinsQuiet() { for (uint8_t p : kGpsWatch) pinMode(p, p < 34 ? INPUT_PULLDOWN : INPUT); }
static uint8_t gpsPinsHigh() {
    uint8_t m = 0;
    for (uint8_t i = 0; i < sizeof kGpsWatch; i++) if (digitalRead(kGpsWatch[i])) m |= (uint8_t)(1u << i);
    return m;
}
bool gpsHere() { return s_gpsFind.at == GpsFind::At::HERE || Gnss::faked(); }
static void gpsPort(uint32_t baud) {          // 0 closes it
    GpsPort::close();
    gpsPinsQuiet();
    if (!baud) return;
    s_cydGpsBaud = baud;
    s_cydGpsPin = (int8_t)kGpsWatch[s_gpsFind.pin];
    // Half a kilobyte is most of a second's sentences at any speed, and it is
    // held for as long as there is a module. What overruns it in a long wait
    // fails its checksum, and the next second says it all again.
    GpsPort::open(baud, s_cydGpsPin, baud > 38400 ? 1024 : 512);
}
static void cydGpsStart() {
    Gnss::reset();
    gpsPinsQuiet();
    Wardrive::sdBegin();
}
#else
static void cydGpsStart() {
    Gnss::reset();
    // TX -1: the module's RX is not wired. The core fills in its default
    // pins only when both are negative, so TX stays unassigned here; the
    // default TX2 is GPIO17, the status light.
#if !defined(CYD_GPS_I2C) && !defined(CONFIG_IDF_TARGET_ESP32)
    // (The classic CYD GPS builds run at 9600 baud, where 256 bytes is a
    // quarter second, and their RAM is tight: they keep the default.)
    // 115200 baud is about 11 KB a second at most; the default 256-byte
    // buffer is 22 ms of that and overflows in one slow frame, and the lost
    // bytes break sentences. Every UART build, not only the Cardputer: the
    // Freenove and the Marauder talk at 115200 too.
    CYD_GPS_SERIAL.setRxBufferSize(2048);
#endif
#if defined(CYD_GPS_I2C)
    WsGps::begin();   // no UART: the LC76G on the touch bus, read from cydGpsTick()
#else
    CYD_GPS_SERIAL.begin(s_cydGpsBaud, SERIAL_8N1, s_cydGpsPin, -1);
#endif
    s_cydGpsBaudAt = millis();
#if defined(WD_FLASH)
    Wardrive::begin();     // the log in the top of the flash: scanned once, here
#else
    Wardrive::sdBegin();
#endif
}
#endif  // CYD_GPS_AUTO
static void cydGpsBaudTick(uint32_t now) {
#if defined(CYD_GPS_I2C)
    (void)now;   // no pin or speed to search on I2C
#elif defined(CYD_GPS_AUTO)
    if (s_gpsFind.at == GpsFind::At::HERE) return;
    // The port asks for 1 KB at the most, and not when that would be felt.
    // Once it has it, what is left is not held against it.
    bool room = GpsPort::isOpen() ||
                (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= 2560 &&
                 heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= 5120);
#if defined(SENSE_CYD_APP)
    room = room && !senseCydRunning();
#endif
    switch (s_gpsFind.step(now, Gnss::good(), gpsPinsHigh(), room)) {
        case GpsFind::Do::NOTHING: break;
        case GpsFind::Do::OPEN:    gpsPort(s_gpsFind.baud()); break;
        case GpsFind::Do::CLOSE:
            gpsPort(0);
            Serial.printf("[gps] no module on GPIO%d\n", (int)s_cydGpsPin);
            break;
        case GpsFind::Do::FOUND: {
            Serial.printf("[gps] a module on GPIO%d at %lu baud\n", (int)s_cydGpsPin, (unsigned long)s_cydGpsBaud);
            // Said on the screen the first time this board ever meets one.
            Preferences p;
            if (p.begin("wardrive", false)) {
                if (!p.getBool("gps", false)) {
                    p.putBool("gps", true);
                    Theme::showToast("GPS FOUND", "WARDRIVE is in Settings, TOOLS", Theme::GREEN, 6000);
                }
                p.end();
            }
            break;
        }
    }
#elif defined(CYD_GPS_RX_SEARCH)
    if (Gnss::good() || now - s_cydGpsBaudAt < 6000) return;
    const uint8_t pins = sizeof kGpsPins / sizeof kGpsPins[0];
    const uint8_t bauds = sizeof kGpsBauds / sizeof kGpsBauds[0];
    s_cydGpsTry = (uint8_t)((s_cydGpsTry + 1) % (pins * bauds));
    s_cydGpsPin  = kGpsPins[s_cydGpsTry % pins];
    s_cydGpsBaud = kGpsBauds[s_cydGpsTry / pins];
    s_cydGpsBaudAt = now;
    CYD_GPS_SERIAL.end();
    CYD_GPS_SERIAL.begin(s_cydGpsBaud, SERIAL_8N1, s_cydGpsPin, -1);
    Serial.printf("[gps] nothing heard: trying GPIO%d at %lu baud\n", (int)s_cydGpsPin, (unsigned long)s_cydGpsBaud);
#else
    if (Gnss::good() + Gnss::bad() || now - s_cydGpsBaudAt < 20000) return;
#if defined(CARDPUTER_ADV)
    // M5's Unit GPS v1.1 talks at 115200, the older one at 9600: all three.
    s_cydGpsBaud = (s_cydGpsBaud == 115200) ? 9600 : (s_cydGpsBaud == 9600) ? 38400 : 115200;
#else
    s_cydGpsBaud = (s_cydGpsBaud == 9600) ? 38400 : 9600;
#endif
    s_cydGpsBaudAt = now;
    CYD_GPS_SERIAL.updateBaudRate(s_cydGpsBaud);
    Serial.printf("[gps] nothing heard: trying %lu baud\n", (unsigned long)s_cydGpsBaud);
#endif
}

static const char* cydWardriveStateName(Wardrive::SdState st) {
    switch (st) {
        case Wardrive::SdState::OFF:             return "off";
        case Wardrive::SdState::NO_CARD:         return "NO CARD";
        case Wardrive::SdState::LOW_MEMORY:      return "LOW MEMORY";
        case Wardrive::SdState::WAITING_FOR_FIX: return "WAITING FOR FIX";
        case Wardrive::SdState::LOGGING:         return "ON";
    }
    return "?";
}

#if defined(CARDPUTER_ADV)
// While wardrive is on: one line a minute in /gps-status.log of whatever the
// GPS is saying, so a run that never got a fix can be read afterwards.
static uint32_t s_gpsLogAt = 0, s_gpsLogGood = 0, s_gpsLogBad = 0, s_gpsLogBytes = 0, s_gpsLogDropped = 0;
static bool     s_gpsLogWasOn = false;
// Until the clock is trusted a line starts with a placeholder exactly as
// wide as a date; when the time arrives, this boot's lines are rewritten in
// place from their uptime.
static const char GPSLOG_WAIT[] = "waiting for GPS time";   // 20, as "2026-11-05 00:01 UTC"
static int32_t  s_gpsLogBootOff = -1;   // where this boot's lines start in the file
static bool     s_gpsLogFixed = false;  // this boot's placeholders are filled in
static void gpsLogStamp(char* out, uint32_t epoch) {
    time_t t = (time_t)epoch;
    struct tm tmv;
    gmtime_r(&t, &tmv);
    strftime(out, 21, "%Y-%m-%d %H:%M UTC", &tmv);
}
static void cydGpsLogBackfill(uint32_t nowMs) {
#if SQW_DEVTOOLS
    if (g_devGpsLogRearm) { g_devGpsLogRearm = false; s_gpsLogFixed = false; }
#endif
    if (s_gpsLogFixed || !Clock::trusted() || s_gpsLogBootOff < 0) return;
    if (!engine.sd().ready()) return;
    s_gpsLogFixed = true;
    const uint32_t nowEpoch = Clock::nowEpoch(), upNow = nowMs / 1000;
    FramePush::busLock();
    File fl = SD.open("/gps-status.log", "r+");
    int fixed = 0;
    if (fl) {
        uint32_t pos = (uint32_t)s_gpsLogBootOff;
        char head[40];
        while (pos < fl.size()) {
            fl.seek(pos);
            const int got = fl.read((uint8_t*)head, sizeof head - 1);
            if (got <= 0) break;
            head[got] = 0;
            if (got > 30 && !memcmp(head, GPSLOG_WAIT, 20) && !memcmp(head + 20, "  up ", 5)) {
                unsigned h = 0, m = 0, sec = 0;
                unsigned hms[3]; if (ScanNum::uints(head + 25, hms, 3, ':') && ((h = hms[0]), (m = hms[1]), (sec = hms[2]), true)) {
                    const uint32_t u = h * 3600u + m * 60u + sec;
                    char stamp[21];
                    gpsLogStamp(stamp, nowEpoch - (upNow > u ? upNow - u : 0));
                    fl.seek(pos);
                    fl.write((const uint8_t*)stamp, 20);
                    fixed++;
                }
            }
            // On to the next line.
            fl.seek(pos);
            int c;
            while ((c = fl.read()) >= 0 && c != '\n') pos++;
            pos++;
        }
        fl.close();
    }
    FramePush::busUnlock();
    Serial.printf("[gpslog] clock set: %d earlier lines given the time\n", fixed);
}
static void cydGpsLogLine(uint32_t now, const char* note) {
    char when[24];
    if (Clock::trusted()) gpsLogStamp(when, Clock::nowEpoch());
    else                  snprintf(when, sizeof when, "%s", GPSLOG_WAIT);
    const uint32_t up = now / 1000;
    char line[320];
    int k = snprintf(line, sizeof line, "%s  up %lu:%02lu:%02lu  ", when,
                     (unsigned long)(up / 3600), (unsigned long)(up / 60 % 60), (unsigned long)(up % 60));
    if (note) {
        snprintf(line + k, sizeof line - k, "%s", note);
    } else {
        char st[24];
        Gnss::status(now, st, sizeof st);
        const Gnss::Sky sky = Gnss::sky();
        const Gnss::Fix& f = Gnss::fix();
        uint32_t txtAt = 0;
        const char* txt = Gnss::text(&txtAt);
        const bool txtNew = txtAt && now - txtAt < 60000;
        k += snprintf(line + k, sizeof line - k,
                      "%s | last min %lu bytes, %lu ok, %lu bad at %lu baud | sats view %u heard %u used %u",
                      st, (unsigned long)(Gnss::bytes() - s_gpsLogBytes),
                      (unsigned long)(Gnss::good() - s_gpsLogGood), (unsigned long)(Gnss::bad() - s_gpsLogBad),
                      (unsigned long)s_cydGpsBaud, sky.view, sky.heard, f.used);
        if (k < (int)sizeof line && Gnss::fresh(now) && !Gnss::faked()) {
            char la[16], lo[16];
            SdRow::degreesText(la, sizeof la, f.lat7, 7);
            SdRow::degreesText(lo, sizeof lo, f.lon7, 7);
            k += snprintf(line + k, sizeof line - k, " | at %s,%s about %u m", la, lo, f.accM);
        }
        if (k < (int)sizeof line && txtNew && *txt)
            k += snprintf(line + k, sizeof line - k, " | module says %s", txt);
        if (k < (int)sizeof line)
            k += snprintf(line + k, sizeof line - k, " | wardrive %s, %lu rows, %lu lost last min",
                          cydWardriveStateName(Wardrive::sdState(now)), (unsigned long)Wardrive::written(),
                          (unsigned long)(Wardrive::dropped() - s_gpsLogDropped));
        if (k < (int)sizeof line)
            snprintf(line + k, sizeof line - k, " | heap %lu free, %lu block",
                     (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
    s_gpsLogGood = Gnss::good(); s_gpsLogBad = Gnss::bad(); s_gpsLogBytes = Gnss::bytes();
    s_gpsLogDropped = Wardrive::dropped();
    Serial.printf("[gpslog] %s\n", line);
    if (!engine.sd().ready()) return;
    FramePush::busLock();
    File fl = SD.open("/gps-status.log", FILE_APPEND);
    if (fl) {
        if (s_gpsLogBootOff < 0) s_gpsLogBootOff = (int32_t)fl.size();
        fl.println(line);
        fl.close();
    }
    FramePush::busUnlock();
}
// WARDRIVE SOUND: two rising beeps when a fix arrives, a falling slide when
// it has been gone ten seconds, and a soft tick, at most every 1.5 s, while
// new rows are being written. Its own switch, but SOUND on OFF means off.
static void cydWardriveSoundTick(uint32_t now) {
    static bool     had = false;
    static uint32_t lostAt = 0, tickAt = 0, rowsWas = 0;
    const uint32_t rows = Wardrive::written();
    if (!Wardrive::enabled() || !Wardrive::soundOn() || !Settings::soundMode()) { had = false; lostAt = 0; rowsWas = rows; return; }
    const bool fix = Gnss::fresh(now) && !Gnss::faked();
    if (fix) {
        lostAt = 0;
        if (!had) { had = true; Sound::play(Sound::Id::WD_FIX, true); }
    } else if (had) {
        if (!lostAt) lostAt = now ? now : 1;
        else if (now - lostAt >= 10000) { had = false; lostAt = 0; Sound::play(Sound::Id::WD_LOST, true); }
    }
    // The tick is one of ALL's sounds: every second and a half is a lot to ask of ALERTS.
    if (rows != rowsWas && now - tickAt >= 1500) { tickAt = now; rowsWas = rows; if (Settings::soundMode() == 2) Sound::play(Sound::Id::WD_TICK, true); }
}
static void cydGpsLogTick(uint32_t now) {
    cydGpsLogBackfill(now);
    const bool on = Wardrive::enabled();
    if (on != s_gpsLogWasOn) {
        s_gpsLogWasOn = on;
        cydGpsLogLine(now, on ? "WARDRIVE ON" : "WARDRIVE OFF");
        s_gpsLogAt = now;
        return;
    }
    if (on && now - s_gpsLogAt >= 60000) { s_gpsLogAt = now; cydGpsLogLine(now, nullptr); }
}
#endif

static void cydGpsTick(uint32_t now) {
    const uint8_t cmd = g_consoleGps;
    if (cmd) g_consoleGps = 0;
    if (cmd == 2) { Gnss::reset(); Serial.println("[gps] reset: any bench fix is gone"); }
    else if (cmd == 3) {
        const Gnss::Sky k = Gnss::sky();
        const Gnss::Fix& f = Gnss::fix();
#if defined(CYD_GPS_AUTO)
        static const char* const AT[] = { "no module heard, watching", "listening for a module now", "a module is here" };
        Serial.printf("[gps] %s:", AT[(uint8_t)s_gpsFind.at]);
        for (uint8_t p : kGpsWatch) Serial.printf(" GPIO%d %s", (int)p, digitalRead(p) ? "high" : "low");
        Serial.printf("\n[gps] %lu baud; %lu good, %lu bad; in view %u, heard %u, used %u; %s; it says \"%s\"\n", (unsigned long)s_cydGpsBaud,
                      (unsigned long)Gnss::good(), (unsigned long)Gnss::bad(), k.view, k.heard, f.used,
                      Gnss::faked() ? "bench fix" : Gnss::fresh(now) ? "fixed" : "no fix", Gnss::text(nullptr));
#else   // the whole story, on the boards with the room for it
#if defined(CYD_GPS_I2C)
        Serial.printf("[gps] status: I2C 0x50, %lu reads, %lu with no answer; sentences %lu good, %lu bad; in view %u, heard %u, used %u; ",
                      (unsigned long)WsGps::cycles(), (unsigned long)WsGps::fails(),
#else
        Serial.printf("[gps] status: GPIO%d at %lu baud; sentences %lu good, %lu bad; in view %u, heard %u, used %u; ",
                      (int)s_cydGpsPin, (unsigned long)s_cydGpsBaud,
#endif
                      (unsigned long)Gnss::good(), (unsigned long)Gnss::bad(), k.view, k.heard, f.used);
        {
            char raw[sizeof s_cydGpsRaw + 1];
            const uint32_t n = s_cydGpsRawAt < sizeof s_cydGpsRaw ? s_cydGpsRawAt : sizeof s_cydGpsRaw;
            for (uint32_t i = 0; i < n; i++) {
                const char c = s_cydGpsRaw[(s_cydGpsRawAt - n + i) % sizeof s_cydGpsRaw];
                raw[i] = (c >= 32 && c < 127) ? c : '.';
            }
            raw[n] = ' ';
            Serial.printf("raw bytes %lu, last \"%s\"; ", (unsigned long)s_cydGpsBytes, raw);
        }
        if (s_cydGpsFirstFixMs) Serial.printf("first fix %lu s after boot; ", (unsigned long)(s_cydGpsFirstFixMs / 1000));
        else                    Serial.print(Gnss::faked() ? "no real fix yet; " : "no fix yet; ");
        if (f.valid) {
            char la[16], lo[16];
            SdRow::degreesText(la, sizeof la, f.lat7, 7);
            SdRow::degreesText(lo, sizeof lo, f.lon7, 7);
            Serial.printf("%s at %s,%s\n",
                          Gnss::faked() ? "bench fix" : Gnss::fresh(now) ? "fixed" : "lost", la, lo);
        } else {
            Serial.println("no position");
        }
#endif  // CYD_GPS_AUTO
#if defined(WD_FLASH)
        Serial.printf("[wardrive] %s; %lu rows kept of %lu in flash; this boot %lu written, %lu skipped as repeats, %lu dropped\n",
                      cydWardriveStateName(Wardrive::sdState(now)),
                      (unsigned long)Wardrive::count(), (unsigned long)Wardrive::capacity(),
                      (unsigned long)Wardrive::written(), (unsigned long)Wardrive::skipped(),
                      (unsigned long)Wardrive::dropped());
#else
        const char* fn = Wardrive::sdFileName();
        Serial.printf("[wardrive] %s; file %s; written %lu, skipped %lu as repeats, dropped %lu\n",
                      cydWardriveStateName(Wardrive::sdState(now)), *fn ? fn : "none yet",
                      (unsigned long)Wardrive::written(), (unsigned long)Wardrive::skipped(),
                      (unsigned long)Wardrive::dropped());
#endif
    }
    else if (cmd == 4) {
        Gnss::fake(g_consoleFakeLat7, g_consoleFakeLon7, Clock::isSet() ? Clock::nowEpoch() : 0, now);
#if defined(CYD_GPS_AUTO)
        Serial.println("[gps] BENCH FIX: rows say FAKE");
#else
        char la[16], lo[16];
        SdRow::degreesText(la, sizeof la, g_consoleFakeLat7, 7);
        SdRow::degreesText(lo, sizeof lo, g_consoleFakeLon7, 7);
#if defined(WD_FLASH)
        Serial.printf("[gps] BENCH FIX at %s,%s: rows written now carry FAKE and stay out of WIGLE; the clock is left alone\n",
                      la, lo);
#else
        Serial.printf("[gps] BENCH FIX at %s,%s: SD rows written now carry FAKE, and the clock is left alone\n",
                      la, lo);
#endif
#endif  // CYD_GPS_AUTO
    }
    else if (cmd == 5) {
        Wardrive::setEnabled(true);
#if defined(WD_FLASH)
        Serial.println("[wardrive] ON: rows go to the board's flash once the GPS has a real fix");
#else
        Serial.println("[wardrive] ON: rows go to the SD card once the GPS has a real fix");
#endif
    }
    else if (cmd == 6) { Wardrive::setEnabled(false); Serial.println("[wardrive] off"); }
#if defined(WD_FLASH)
    else if (cmd == 7) wigleExport(false);
    else if (cmd == 8) wigleExport(true);
    else if (cmd == 9) {
        Wardrive::clear();
#if SQW_WIGLE_UPLOAD
        WigleUp::forgetProgress();
#endif
        Serial.println("[wardrive] cleared");
    }
#else
    else if (cmd >= 7 && cmd <= 9) {
        const char* fn = Wardrive::sdFileName();
        Serial.printf("[wardrive] the WiGLE file is on the SD card: %s\n", *fn ? fn : "none yet");
    }
#endif
    else if (cmd == 10) { Gnss::echo(now + 4000); Serial.println("[gps] raw lines for 4 s:"); }
    else if (cmd) Serial.println("[gps] not on this board");

    // A bench fix is held until a real one replaces it; refreshed here so it
    // does not go stale while the console test runs.
    if (Gnss::faked()) Gnss::fake(Gnss::fix().lat7, Gnss::fix().lon7, Clock::isSet() ? Clock::nowEpoch() : 0, now);

#if defined(CYD_GPS_I2C)
    WsGps::tick([](char c, uint32_t at) {
        s_cydGpsBytes++;
        s_cydGpsRaw[s_cydGpsRawAt++ % sizeof s_cydGpsRaw] = c;
        Gnss::feed(c, at);
    }, now);
#else
#if defined(CYD_GPS_AUTO)
    for (int c; (c = GpsPort::read()) >= 0; ) Gnss::feed((char)c, now);
#else
    while (CYD_GPS_SERIAL.available()) {
        const char c = (char)CYD_GPS_SERIAL.read();
        s_cydGpsBytes++;
        s_cydGpsRaw[s_cydGpsRawAt++ % sizeof s_cydGpsRaw] = c;
        Gnss::feed(c, now);
    }
#endif
#endif
    cydGpsBaudTick(now);
#if defined(CYD_GPS_AUTO)
    // No GPS, no wardriving: not the memory for it either, whatever the
    // switch was left at. Once there has been one, it is ticked for good, so
    // the buffers are always given back.
    static bool s_had = false;
    s_had = s_had || gpsHere();
    if (!s_had) return;
#endif
#if defined(WD_FLASH)
    Wardrive::tick(now);
#else
    Wardrive::sdTick(now, engine.sd().ready());
#endif
#if defined(CARDPUTER_ADV)
    if (now > 10000) cydGpsLogTick(now);
    cydWardriveSoundTick(now);
#endif

    const Gnss::Fix& f = Gnss::fix();
    if (f.valid && !Gnss::faked() && !s_cydGpsFirstFixMs) {
        s_cydGpsFirstFixMs = now ? now : 1;
        Serial.printf("[gps] FIRST FIX after %lu s, %u satellites\n", (unsigned long)(now / 1000), f.used);
    }
    // Network time stays the preferred source: a synced clock is never
    // overwritten, and a later NTP sync replaces this one. Once a boot, then
    // again only if something left the clock untrusted.
    if (Gnss::fresh(now) && !Gnss::faked() && Gnss::utcEpoch() && !Clock::synced() &&
        (!s_cydGpsClockSet || !Clock::trusted())) {
        if (Clock::setEpoch(Gnss::utcEpoch())) {
            s_cydGpsClockSet = true;
            Serial.println("[clock] set from GPS");
        }
    }
}
#endif

// The runtime log: this boot's minutes, noted every ten minutes. On a board
// that cannot read its battery, the last note before it died is how long
// the charge lasted. RUNTIME on the console lists the last eight boots.
extern volatile bool g_consoleRuntime;   // clock.cpp: RUNTIME
static void runtimeTick(uint32_t now) {
    static uint32_t lastAt = 0;
    static bool first = true;
    if (first || now - lastAt >= 600000UL) {
        first = false;
        lastAt = now;
        Settings::noteRunMinutes(BlackBox::bootNumber(), (uint16_t)(now / 60000UL));
    }
    if (g_consoleRuntime) {
        g_consoleRuntime = false;
        uint16_t b[8], m[8];
        const uint8_t n = Settings::runHistory(b, m, 8);
        Serial.printf("[runtime] this boot %u, up %lu min; newest first:\n", (unsigned)BlackBox::bootNumber(), (unsigned long)(now / 60000UL));
        for (uint8_t i = 0; i < n; i++)
            Serial.printf("[runtime] boot %u ran %uh %02um%s\n", (unsigned)b[i], (unsigned)(m[i] / 60), (unsigned)(m[i] % 60),
                          i == 0 ? " so far (this one)" : "");
    }
}

#if defined(ESP32) && !defined(TWATCH_S3)
// CHARGE MODE: the board keeps running while it charges -- there is no off
// switch that leaves the charger on -- and a running board takes most of
// what a small charger gives (about 200 mA of it). This stops the WiFi and
// Bluetooth radios, the status light and the backlight and drops the CPU to
// 80 MHz, so the charger's current goes into the cell. The screen shows how
// long it has been charging for fifteen seconds; a tap on the dark screen
// shows it again for five, and a tap while it shows wakes the board. Boards
// that can read their cell say when it is full (FullGuess, cable_guess.h).
static bool     s_chargeMode = false, s_chargeWasDown = false;
static bool chargeModeOn() { return s_chargeMode; }
// Asked for from the Settings row (or CHARGE on the console) and entered at
// the top of the NEXT loop: entered in the middle of a pass, the rest of
// that pass went on drawing the Settings screen over the charge screen.
volatile bool   g_consoleCharge = false;
static bool     s_chargeWanted = false;
static uint32_t s_chargeAt = 0, s_chargeLitAt = 0, s_chargeLitUntil = 0, s_chargeDrawnAt = 0;

static void chargeBacklight(uint8_t duty) {
#if defined(WIO_TRACKER_L2_PRO)
    WioL2::backlight(duty);
#elif defined(M5TOUGH)
    M5Tough::backlight(duty);
#elif defined(CROWPANEL7)
    CrowBL::set(duty);
#elif defined(CORES3)
    tft.brightness(duty);
#elif defined(WS_S3_AMOLED175)
    amoledBacklight(duty);
#elif defined(TAB5)
    Tab5Panel::backlight(duty);
#elif defined(WAVESHARE_C5)
    WsC5::setBacklight(duty);
#elif defined(TDECK_PLUS)
    // The pulse-counting driver, not a PWM channel: the ledcWrite()s below
    // reached nothing here, so CHARGE MODE never dimmed or darkened a T-Deck.
    tdeckBacklight(duty);
#elif defined(ZLX_ESP32_2)
    ledcWrite(TFT_BL, duty);
#else
    ledcWrite(BL_CH_ORIG, duty);
    ledcWrite(BL_CH_CAP,  duty);
    ledcWrite(BL_CH_AWOK, duty);
#endif
}

// The boards that read their cell through a divider (BOARD_BAT_ADC) show its
// voltage under the time, refreshed every second while the screen is lit, so
// the charge can be watched climbing and "full" seen rather than guessed.
// Only the voltage: it is the one thing measured, and on the cable the charge
// current lifts it, so a percentage read off it would run high.
#if defined(BOARD_BAT_ADC)
#define CHARGE_VOLTS 1
#else
#define CHARGE_VOLTS 0
#endif

#if CHARGE_VOLTS
// Just the battery row, so the lit screen can refresh it without clearing
// and redrawing the rest: TERMINAL MODE's four-segment cell at twice the size,
// then the voltage. The segments come from the voltage table, so on the cable
// they read a little high like everything else here; the voltage beside them
// is the measured number. Red under 20%. No charging animation: with no
// charger line, "charging" would be a guess.
static uint32_t  s_chargeVoltsAt = 0;
static FullGuess s_chargeFull;
// A minute's readings averaged, then asked: is it full? Lights the screen for
// a moment when it is, so a board across the room can be seen to be done.
static bool chargeFullTick(uint32_t now) {
    static uint32_t at = 0, sum = 0, began = 0;
    static uint8_t  n = 0;
    if (began != s_chargeAt) { began = s_chargeAt; at = now; sum = 0; n = 0; s_chargeFull.begin(now); }
    if (now - at < 2000) return false;
    at = now; sum += boardBatteryMv();
    if (++n < 30) return false;
    const bool was = s_chargeFull.full;
    s_chargeFull.sample(now, (uint16_t)(sum / n)); sum = 0; n = 0;
    if (!was && s_chargeFull.full) Serial.println("[charge] full");
    return !was && s_chargeFull.full;
}
static void chargeDrawVolts(uint32_t now, int w, int h) {
    s_chargeVoltsAt = now;
    const uint16_t mv = boardBatteryMv();
#if defined(SQW_SMALL)
    h += 14;                                  // under the small screen's two lines, not across the second
#endif
    PANEL.fillRect(0, h / 2 - 10, w, 20, TFT_BLACK);
    PANEL.setTextSize(2);
    if (mv < 2500) {
        PANEL.setTextDatum(MC_DATUM);
        PANEL.setTextColor(Theme::GREEN, TFT_BLACK);
        PANEL.drawString("Battery: none", w / 2, h / 2);
        PANEL.setTextDatum(TL_DATUM);
        return;
    }
    const uint8_t pct = boardBatteryPct(mv);
    const uint16_t c = pct < 20 ? Theme::RED : Theme::GREEN;
    char v[8];
    snprintf(v, sizeof v, "%u.%02uV", (unsigned)(mv / 1000), (unsigned)(mv % 1000 / 10));
    const int cw = 38, ch = 14, nub = 2, gap = 8;
    const int x = (w - (cw + nub + gap + (int)strlen(v) * 12)) / 2, y = h / 2 - ch / 2;
    PANEL.drawRect(x, y, cw, ch, c);                       // the cell, two pixels thick
    PANEL.drawRect(x + 1, y + 1, cw - 2, ch - 2, c);
    PANEL.fillRect(x + cw, y + 4, nub, 6, c);              // its nub
    const int lit = (pct + 24) / 25;                       // 1..4 for anything above 0
    for (int k = 0; k < 4; k++)
        PANEL.fillRect(x + 4 + k * 8, y + 4, 6, 6, k < lit ? c : Theme::blend(TFT_BLACK, TFT_WHITE, 60));
    PANEL.setTextDatum(ML_DATUM);
    PANEL.setTextColor(c, TFT_BLACK);
    PANEL.drawString(v, x + cw + nub + gap, h / 2);
    PANEL.setTextDatum(TL_DATUM);
}
#endif

static void chargeDraw(uint32_t now) {
    s_chargeDrawnAt = now;
#if !defined(FREENOVE_S3_35) && !defined(WS_S3_AMOLED175)
    FramePush::busLock();                     // straight to the panel: not while a push is in flight
#endif
    const int w = tft.width(), h = tft.height();
    PANEL.fillRect(0, 0, tft.width(), tft.height(), TFT_BLACK);
    const uint32_t mins = (now - s_chargeAt) / 60000UL;
    char line[32];
    PANEL.setTextDatum(MC_DATUM);
#if defined(SQW_SMALL)
    // 135 rows: the layout below ran a line 330 px wide across a 240 px
    // screen and put its prompt on the bottom edge.
    PANEL.setTextColor(Theme::CYAN, TFT_BLACK);
    PANEL.setTextSize(2);
    PANEL.drawString("CHARGE MODE", w / 2, 16);
    PANEL.setTextColor(TFT_WHITE, TFT_BLACK);
#if CHARGE_VOLTS
    const bool full = s_chargeFull.full;
    const uint32_t took = full ? (s_chargeFull.fullAt - s_chargeAt) / 60000UL : mins;
    if (full) PANEL.setTextColor(Theme::GREEN, TFT_BLACK);
    snprintf(line, sizeof line, "%s %luh %02lum", full ? "FULL in" : "Charging", (unsigned long)(took / 60), (unsigned long)(took % 60));
#else
    snprintf(line, sizeof line, "Charging %luh %02lum", (unsigned long)(mins / 60), (unsigned long)(mins % 60));
#endif
    PANEL.drawString(line, w / 2, 44);
    PANEL.setTextSize(1);
    PANEL.setTextColor(Theme::blend(TFT_BLACK, TFT_WHITE, 170), TFT_BLACK);
#if CHARGE_VOLTS
    PANEL.drawString(full ? "You can unplug it now." : "It will say FULL when it is done.", w / 2, 94);
#else
    PANEL.drawString("Radios off so it fills faster.", w / 2, 72);
    PANEL.drawString("About 4-6 hours from empty.", w / 2, 86);
#endif
    PANEL.setTextColor(Theme::GREEN, TFT_BLACK);
    PANEL.setTextSize(2);
    PANEL.drawString("PRESS TO WAKE UP", w / 2, 114);
#else
#if CHARGE_VOLTS
    const int up = 14, down = 14;             // room for the battery row between
#else
    const int up = 0, down = 0;
#endif
    PANEL.setTextColor(Theme::CYAN, TFT_BLACK);
    PANEL.setTextSize(3);
    PANEL.drawString("CHARGE MODE", w / 2, h / 2 - 50 - up);
    PANEL.setTextColor(TFT_WHITE, TFT_BLACK);
    PANEL.setTextSize(2);
#if CHARGE_VOLTS
    const bool full = s_chargeFull.full;
    if (full) PANEL.setTextColor(Theme::GREEN, TFT_BLACK);
    const uint32_t took = full ? (s_chargeFull.fullAt - s_chargeAt) / 60000UL : mins;
    snprintf(line, sizeof line, "%s %luh %02lum", full ? "FULL in" : "Charging", (unsigned long)(took / 60), (unsigned long)(took % 60));
#else
    snprintf(line, sizeof line, "Charging %luh %02lum", (unsigned long)(mins / 60), (unsigned long)(mins % 60));
#endif
    PANEL.drawString(line, w / 2, h / 2 - 10 - up);
    PANEL.setTextSize(1);
    PANEL.setTextColor(Theme::blend(TFT_BLACK, TFT_WHITE, 170), TFT_BLACK);
    // Two lines, not one: at size 1 the sentence was 324 px, wider than a
    // portrait 240 px screen (and a landscape 320), and lost "Radios" and
    // "faster." off its ends.
    PANEL.drawString("Radios and screen are off", w / 2, h / 2 + 20 + down);
    PANEL.drawString("so the battery fills faster.", w / 2, h / 2 + 32 + down);
#if CHARGE_VOLTS
    PANEL.drawString(full ? "You can unplug it now." : "It will say FULL when it is done.", w / 2, h / 2 + 46 + down);
#else
    PANEL.drawString("About 4-6 hours from empty.", w / 2, h / 2 + 46 + down);
#endif
    PANEL.setTextColor(Theme::GREEN, TFT_BLACK);
    PANEL.setTextSize(2);
    PANEL.drawString("TAP TO WAKE UP", w / 2, h / 2 + 72 + down);
#endif
    PANEL.setTextDatum(TL_DATUM);
#if CHARGE_VOLTS
    chargeDrawVolts(now, w, h);
#endif
#if !defined(FREENOVE_S3_35) && !defined(WS_S3_AMOLED175)
    FramePush::busUnlock();
#endif
    panelShow();
}

static void enterChargeMode() {
    const uint32_t now = millis();
    s_chargeMode = true;
    s_chargeAt = now;
    s_chargeLitAt = now;
    s_chargeLitUntil = now + 15000;
    s_chargeWasDown = true;   // the tap that chose the row is not the first tap here
    engine.restRadios(true);
    StatusLight::off();
#if !defined(ZLX_ESP32_2)
    setCpuFrequencyMhz(80);
    s_cpuMhzApplied = 80;
#endif
    chargeBacklight(Settings::brightness() / 2);
    chargeDraw(now);
    Serial.println("[charge] CHARGE MODE on");
}

static void exitChargeMode() {
    const uint32_t mins = (millis() - s_chargeAt) / 60000UL;
    s_chargeMode = false;
#if SQW_BOOT_BTN
    s_crownDark = false;
#endif
    engine.wakeRadios();
#if !defined(ZLX_ESP32_2)
    applyCpuClock();
#endif
    applyBrightness();
    lastTouch = millis();
    FramePush::invalidate();
    enterClear();
    Serial.printf("[charge] CHARGE MODE off after %lu min\n", (unsigned long)mins);
}

static void chargeModeTick(uint32_t now) {
    const TouchPoint tp = pollTouch();
    const bool down = tp.valid;
    const bool lit = (int32_t)(s_chargeLitUntil - now) > 0;
    // A touch panel can drop out for a poll or two in the middle of one tap;
    // a new tap only counts once the finger has been off for 150 ms, so one
    // tap never reads as two and wakes the board by accident.
    static uint32_t upAt = 0;
    if (down != s_chargeWasDown) Serial.printf("[charge] touch %s at %d,%d (lit %d)\n", down ? "down" : "up", tp.x, tp.y, (int)lit);
    if (!down && s_chargeWasDown) upAt = now;
    if (down && !s_chargeWasDown && now - upAt > 150) {
        if (lit && now - s_chargeLitAt > 800) { s_chargeWasDown = true; exitChargeMode(); return; }
        // A tap on the dark screen: the charging time, for five seconds.
        s_chargeLitAt = now;
        s_chargeLitUntil = now + 5000;
        chargeBacklight(Settings::brightness() / 2);
        chargeDraw(now);
    }
    s_chargeWasDown = down;
    // Asked again, not reused: a tap above has just lit the screen, and the
    // answer from the top of this tick put it straight back out.
#if CHARGE_VOLTS
    if (chargeFullTick(now)) {
        s_chargeLitAt = now; s_chargeLitUntil = now + 15000;
        chargeBacklight(Settings::brightness() / 2);
        chargeDraw(now);
    }
#endif
    const bool litNow = s_chargeLitUntil && (int32_t)(s_chargeLitUntil - now) > 0;
    if (litNow && now - s_chargeDrawnAt > 30000) chargeDraw(now);
#if CHARGE_VOLTS
    else if (litNow && now - s_chargeVoltsAt >= 1000) {
#if !defined(FREENOVE_S3_35)
        FramePush::busLock();
#endif
        chargeDrawVolts(now, tft.width(), tft.height());
#if !defined(FREENOVE_S3_35)
        FramePush::busUnlock();
#endif
        panelShow();
    }
#endif
    if (!litNow && s_chargeLitUntil) { chargeBacklight(0); s_chargeLitUntil = 0; Serial.println("[charge] screen dark"); }
    // No light sleep here. It was tried (2026-09-29) and the chip sometimes
    // never woke from it -- the RTC watchdog reset the board after 5 h one
    // time and 20 min the next (black box: WDT, boots 50 and 51). Light
    // sleep with the Bluetooth controller still powered is not dependable
    // on this chip, and the saving was about 25 mA. An idle wait instead.
    delay(40);
}

#if SQW_BOOT_POWEROFF
// ---- POWER OFF, on the boards with a battery ---------------------------------
// The two Freenove S3 boards have a cell on a connector and no power switch,
// so BOOT held for three seconds is the switch: a note on the screen at 1.2 s
// ("keep holding"), then the panel asleep, the backlight, the light, the
// speaker and every radio off, and the chip in deep sleep with only BOOT able
// to wake it. Waking is a fresh boot. "Off" still draws what the charger, the
// LDO and the battery divider draw on their own; small, and not measured yet.
// CHARGE MODE, which the long press starts on the other CYDs, stays on the
// Settings row and the console here. POWER OFF on the console does this too.
volatile bool g_consolePowerOff = false;
// NAPTEST: the same POWER OFF, plus a timer that wakes it 3 s later -- the
// wake path, repeatable from the console without a finger on BOOT.
volatile bool g_consoleNapTest = false;
// The globals above stay on SQW_SPEAKER: clock.cpp's console "POWER OFF"/"NAPTEST"
// commands set them on every speaker board. The deep-sleep itself (ext0, absent
// on the C5) is SQW_BOOT_POWEROFF, so on WS_C5_35 the globals simply go unused.
#if SQW_BOOT_POWEROFF
static uint32_t s_offHeldAt = 0;      // when the long press began, 0 = not held
static void cbdPowerOff() {
    powerDiaryNote(PD_OFF_ASKED, (uint16_t)(g_consolePowerOff ? 1 : 0));
    // The screen first, so the board visibly goes off the instant the hold
    // lands. No serial flush: the native USB flush waits for a host that may
    // never read (the board sat frozen with the picture up, 2026-10-11).
    chargeBacklight(0);
    Sound::quiet();
    StatusLight::off();
    Serial.println("[power] OFF: deep sleep, BOOT wakes it");
    FramePush::asyncWait();
    FramePush::busLock();
#if defined(WIO_TRACKER_L2_PRO)
    WioL2::sleep();
#elif defined(FREENOVE_S3_35)
    St77922::writeReg(0x28, nullptr, 0);   // DISPOFF
    St77922::writeReg(0x10, nullptr, 0);   // SLPIN
#else
    tft.writecommand(0x28);
    tft.writecommand(0x10);
#endif
    // The radios down properly, as the T-Watch does before its heal sleep.
    // Not the cure for the wake that hung starting WiFi (that is the restart
    // at the top of setup(), WAKERESTART_MAGIC), but nothing is gained by
    // sleeping with them mid-flight.
    if (!engine.restRadios(true)) { esp_wifi_set_promiscuous(false); esp_wifi_stop(); }
    delay(120);
    // The wake is BOOT going LOW, and BOOT is LOW right now: the hold that
    // asked for this. Sleeping with it still down woke the board at once,
    // a reboot straight into the calibration prompt (2026-10-11). Wait for
    // the release, with the screen already dark, then sleep; ten seconds at
    // the most, in case the button is stuck.
    const uint32_t waitAt = millis();
    for (uint32_t t0 = millis(); digitalRead(0) == LOW && millis() - t0 < 10000; ) delay(10);
    delay(50);
    powerDiaryNote(PD_SLEEPING, (uint16_t)min<uint32_t>(millis() - waitAt, 65535));
    // BOOT's pull-up is the chip's own, and the ordinary GPIO pull-ups are
    // off in deep sleep: the pin floated, drifted low, and woke the board by
    // itself two seconds after it slept (the console log, 2026-10-11). The
    // RTC side of the pad has a pull-up of its own that does stay on, as
    // long as the RTC peripherals are left powered.
    if (g_consoleNapTest) esp_sleep_enable_timer_wakeup(3000000ULL);
    rtc_gpio_pullup_en(GPIO_NUM_0);
    rtc_gpio_pulldown_dis(GPIO_NUM_0);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    Serial.printf("[power] BOOT released; sleeping (ext0 %s)\n",
                  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0) == ESP_OK ? "armed" : "REFUSED");
    esp_deep_sleep_start();
}
#endif  // SQW_BOOT_POWEROFF
#endif  // SQW_SPEAKER

#if SQW_BOOT_BTN
// BOOT, polled every pass (and every 40 ms in charge mode). Released before
// 1.2 s it is a short press: the screen off, or back on. Held past 1.2 s it
// starts CHARGE MODE, without waiting for the release -- or, on a board with
// a battery, says to keep holding, and at 3 s powers off. In charge mode
// either wakes the board. 30 ms of contact before anything counts.
static void bootButtonTick(uint32_t now) {
    static bool was = false, longDone = false, armed = false;
    static uint32_t downAt = 0;
    const bool down = digitalRead(BOOT_BUTTON_PIN) == LOW;
    // A press that was already down when the firmware started -- the one
    // that woke the board from POWER OFF, still held through the boot -- is
    // not a press. Counted, it was a short press that put the screen into
    // POCKET MODE the moment it came on, or a hold that powered the board
    // straight back off (seen 2026-10-11). Nothing counts until the first
    // release.
    if (!down) armed = true;
    if (!armed) { was = down; return; }
    if (down && !was) { downAt = now; longDone = false; }
    if (down && !longDone && now - downAt >= 1200) {
        longDone = true;
        Serial.println("[button] long press");
#if SQW_BOOT_POWEROFF
        if (s_chargeMode) exitChargeMode();
        else { s_offHeldAt = now ? now : 1; Theme::showToast("POWER OFF", "KEEP HOLDING BOOT", Theme::AMBER, 2200); }
#else
        // WS_C5_35 lands here too: no software power-off, so a long press starts
        // CHARGE MODE like the other CYDs (it has a hardware PWR button).
        if (s_chargeMode) exitChargeMode(); else s_chargeWanted = true;
#endif
    }
#if SQW_BOOT_POWEROFF
    if (s_offHeldAt && down && now - downAt >= 3000) cbdPowerOff();
    if (!down) s_offHeldAt = 0;
#endif
    if (!down && was && !longDone && now - downAt >= 30) {
        Serial.println("[button] short press");
        if (s_chargeMode) exitChargeMode();
        else pocketPress(now);
    }
    was = down;
}
#endif
#endif

// ---- TERMINAL MODE at rest ---------------------------------------------------
// TERMINAL MODE is text and numbers: once nobody has touched it for a few
// seconds it redraws four times a second, and twice after half a minute, with
// the CPU at 80 MHz. The radios lose nothing: the loop's radio work runs every
// 20 ms through the wait (terminalRestWait), as it does at full speed. A
// touch, a key, the ball or a new catch ends the rest at once.
static const uint32_t TERM_REST_AFTER_MS = 3000;
static const uint32_t TERM_SLOWER_AFTER_MS = 30000;
static uint32_t       s_termWokeAt = 0;   // an input ended the last rest

// Nothing to see: the light behind the screen is at nothing.
static bool screenDark() {
#if SENSE_RICH || defined(SENSE_CYD_APP) || defined(SQW_SENSE)
    if (state == AppState::SENSING && s_senseDark) return true;
#endif
#if SQW_POCKET
    if (s_crownDark && s_screenDimmed) return true;
#endif
    return s_screenDimmed && Settings::dimLevel() == 0;
}

static void terminalRestSet(bool on) {
    if (on == s_termRest) return;
    s_termRest = on;
    applyCpuClock();
    Serial.printf("[term] %s (CPU %u MHz)\n", on ? "resting" : "awake", (unsigned)s_cpuMhzApplied);
}

// The frame budget at rest, in microseconds; 0 while nothing rests.
//
// A dark screen (POCKET MODE, DIM LEVEL 0, SENSING's SLEEP): ten passes a
// second, enough to raise a card and work the clocks, and the slow CPU clock
// unless the radio's own work needs the fast one. Lit, a page that only lists
// things redraws twenty times a second from two seconds after the last touch.
static const uint32_t STILL_REST_AFTER_MS = 2000;
static uint32_t terminalRestBudgetUs(uint32_t now, uint32_t idleMs) {
#if defined(SQUACHSIM)
    (void)now; (void)idleMs;
    return 0;   // the emulator draws in the browser's own frames
#else
    if (screenDark()) {
        const bool busy = state == AppState::SENSING || state == AppState::UPDATE ||
                          state == AppState::SIGNAL || state == AppState::BOOT;
        terminalRestSet(!busy);
        return 100000UL;
    }
    if (readingScreen() && idleMs > STILL_REST_AFTER_MS) { terminalRestSet(false); return 50000UL; }
    const bool rest = state == AppState::CLEAR && Settings::boringMode() &&
                      idleMs > TERM_REST_AFTER_MS &&
                      (int32_t)(now - transitionStart) > (int32_t)TERM_REST_AFTER_MS &&   // a screen opened this pass is newer than now
                      now - s_termWokeAt > 1000 &&
                      !Theme::toastUp(now);
    terminalRestSet(rest);
    if (!rest) return 0;
    return idleMs > TERM_SLOWER_AFTER_MS ? 500000UL : 250000UL;
#endif
}

// The wait of everything that rests: the power saver between pictures, a dark
// screen, a still one, TERMINAL MODE. The radio work runs every 20 ms through
// it, and a catch, a finger, a key or the BOOT button ends it. As a plain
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
#if !defined(SQW_SMALL)
        if (touchDuringWait()) input = true;
#endif
#if SQW_TOUCH_CURSOR
        if (tdeckBallPending()) input = true;
#endif
#if defined(STICKS3)
        if (digitalRead(STICK_KEY1) == LOW || digitalRead(STICK_KEY2) == LOW) input = true;
#endif
#if defined(CARDPUTER_ADV)
        if (s_cardKeysOk) { const int cnt = cardRead(0x03); if (cnt > 0 && (cnt & 0x0F)) input = true; }
#endif
#if defined(ESP32) && SQW_BOOT_BTN
        if (digitalRead(BOOT_BUTTON_PIN) == LOW) input = true;
#endif
        if (input) break;
    }
    // A finger, a key or the ball: full speed for it, and no rest again for a
    // second even if the loop never counts it as a touch (a light brush), so
    // the clock is not switched every frame.
    s_termWokeAt = millis();
    terminalRestSet(false);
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

// HUNT's tick: a click from the speaker, or on the watch from the motor, that
// quickens as the signal climbs. Off on every other screen.
static void huntTickRun(uint32_t now) {
    uint16_t every = 0, hz = 0;
    const bool on = state == AppState::HUNT && Settings::huntTick() && uiHuntTickRate(now, engine, every, hz);
#if defined(TWATCH_S3)
    static uint32_t last = 0;
    if (every < 250) every = 250;               // the motor needs the time to stop between two
    if (on && now - last >= every) { last = now; twatchBuzz(Buzz::TICK); uiHuntBeat(now); }
#else
    Sound::ticking(on ? every : 0, hz);
    static uint8_t heard = 0;
    if (Sound::tickCount() != heard) { heard = Sound::tickCount(); if (on) uiHuntBeat(now); }
#endif
}

void loop() {
#if !defined(SQW_STEPPING_STONE)
    if (state != AppState::SIGNAL) uiSignalRelease();   // its ~9 KB back for the rest (the SD card)
#endif
    // Cheap and unconditional: available() is a register read, and this
    // is the only way in for the one serial command the firmware takes.
    Clock::pollSerial();
    runtimeTick(millis());
    recapLoop(millis());
    if (state != AppState::DESK && state != AppState::BOOT) {
        const uint8_t t = uiDeskTimerTick(millis(), false);
        if (t) Theme::showToast(t == 1 ? "FOCUS DONE" : "BREAK OVER", t == 1 ? "Five minutes off" : "Back to it", Theme::GREEN, 5000);
    }
#if SQW_BATTERY
    uiBatteryNote(millis());
#endif
#if SQW_SD_SAVE
    if (state != AppState::SAVE_ASK && uiSettingsConfirmRow() != SettingsRow::SD_LOAD) SdSave::done();   // the question went away unanswered
    { static AppState was = AppState::BOOT; if (was == AppState::SETTINGS && state != was) SdSave::soon(); was = state; }
    SdSave::tick(millis(), state != AppState::BOOT && state != AppState::UPDATE && state != AppState::WIFI_ADD && state != AppState::SAVE_ASK);
#endif
    Encounters::runTick(millis());      // running time towards the next free roll
    if (state != AppState::SIGNAL) Pet::cameoFree();   // the show's spokespet layer, 4 KB, only while the show is up
#if defined(ESP32) && !defined(TWATCH_S3)
#if SQW_BOOT_BTN
    bootButtonTick(millis());
#endif
#if defined(WIO_TRACKER_L2_PRO)
    if (WioL2::wakePressed(millis())) {
        if (chargeModeOn()) exitChargeMode();
        else pocketPress(millis());
    }
#endif
#if defined(TDECK_PLUS)
    tdeckKeysTick(millis());
#endif
#if defined(MEOWKIT)
    // The power button: a short press is POCKET MODE (the AXP173 turns the
    // board off by itself on a long one).
    if (MeowKit::powerButtonPressed(millis())) pocketPress(millis());
#endif
    if (g_consoleCharge) { g_consoleCharge = false; if (s_chargeMode) exitChargeMode(); else s_chargeWanted = true; }
#if SQW_BOOT_POWEROFF
    if (g_consolePowerOff) { cbdPowerOff(); }
    powerDiaryTick(millis());
    if (g_consolePowerLog) { g_consolePowerLog = false; powerDiaryPrint(); }
#endif
#if SQW_BOOT_BTN
    // SCREEN on the console: says whether the screen is dark or dimmed and
    // why, and lights it -- for a board on the bench that went dark and
    // nobody is sure which switch did it.
    if (g_consoleScreen) {
        g_consoleScreen = false;
        Serial.printf("[screen] pocket dark %d, dimmed %d, charge mode %d -> lit\n", (int)s_crownDark, (int)s_screenDimmed, (int)s_chargeMode);
        s_crownDark = false;
        if (s_screenDimmed) { s_screenDimmed = false; applyBrightness(); }
        lastTouch = millis();
    }
#endif
    if (s_chargeWanted && !s_chargeMode) { s_chargeWanted = false; enterChargeMode(); }
    if (s_chargeMode) { chargeModeTick(millis()); return; }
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
    // SCAN's results and the watch alert wait behind the card, and come back
    // when it closes.
    {
        const bool over = state == AppState::RAWSCAN ? !engine.detectionPaused() : state == AppState::WATCH_ALERT;
        const Detection* owed = engine.owedAlert();   // police gear waits only for the finger to be gone
        if (owed && (over || readingScreen()) && !Security::locked() &&
            !(state == AppState::SAY_HI && SayHi::sending(now) && !PoliceCard::is(*owed)) &&   // a minute at most, and all but police gear can wait it out
            (int32_t)(now - lastTouch) > (int32_t)(over || PoliceCard::is(*owed) ? 2500 : OWED_IDLE_MS)) {
            const Detection* d = freshCatch(now);
            if (d && d->owed && alertMayInterrupt(*d)) { enterAlertOver(*d, over || state == AppState::LOG || state == AppState::SETTINGS || state == AppState::SAY_HI || state == AppState::GUIDE ? state : AppState::CLEAR);
                now = millis(); }   // its timer started just now, after this pass read the clock: older than that, the card closed after one frame
        }
    }
    // Nothing is said with the page that says so off the screen, however it went.
    if (state != AppState::SAY_HI) SayHi::stop();
#if SQW_GUIDE
    if (state != AppState::GUIDE && s_cardReturn != AppState::GUIDE) Guide::close();      // 2 KB back
#endif
    // A list of networks to add from: the sweep ends, the radio goes back to
    // work, the list stays.
    if (state == AppState::WIFI_ADD || state == AppState::SQUAD_UPDATE) engine.finishRawScan();
    awayTick(now);
    // The breather's end: the toast for whatever it held, on the main screen
    // only (a card or a menu opened meanwhile leaves it for later).
    if (s_breatherUntil && !alertBreathing(now) && state == AppState::CLEAR) {
        s_breatherUntil = 0;
        alertHeldToast();
    }
#if defined(TWATCH_S3)
    twatchCrownTick(now);
    twatchMotionTick(now);
    twatchXtalTick(now);
    if (g_consoleXtal) { g_consoleXtal = false; twatchXtalStart(); }
    twatchRadioTick(now);
    twatchRadioHealTick(now);
    twatchBatteryTick(now);
    if (g_consoleBatt) { g_consoleBatt = false; twatchBatterySample(BlackBox::BATT_WHY_TIMER); }
    if (g_consoleBattLog) {
        g_consoleBattLog = false;
        Serial.println("[battlog] newest first: boot  up(s)  epoch  mV  %  flags(usb/chg/scr/radio)  cpu  why  chipC  steady  adverts  frames");
        BlackBox::forEachBattery([](const BlackBox::BattRecord& r, void*) {
            Serial.printf("[battlog] %u  %lu  %lu  %u  %u  %c%c%c%c  %u  %u\n", (unsigned)r.boot,
                          (unsigned long)r.upSec, (unsigned long)r.epoch, (unsigned)r.mv, (unsigned)r.pct,
                          (r.flags & BlackBox::BATT_USB) ? 'U' : '-', (r.flags & BlackBox::BATT_CHARGING) ? 'C' : '-',
                          (r.flags & BlackBox::BATT_SCREEN_ON) ? 'S' : '-', (r.flags & BlackBox::BATT_RADIOS_ON) ? 'R' : '-',
                          (unsigned)r.cpuMhz10 * 10, (unsigned)r.why);
            Serial.printf("[battlog]    %d C  %u  %lu  %lu\n", (int)r.chipC, (unsigned)r.steady,
                          (unsigned long)r.adverts, (unsigned long)r.frames);
            return true;
        }, nullptr);
    }
#endif
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO) || defined(ZLX_ESP32_2) || defined(NMTECH28) || defined(TAB5_BATTERY) || defined(WAVESHARE_C5)
    if (g_consoleBatt) { g_consoleBatt = false; boardBatteryPrintLog(); }
#endif
#if SQW_SPEAKER
    // The speaker's housekeeping: hushed while the saver has the screen
    // dimmed; a chime for a squad message that just landed (once per
    // message, by its arrival time); and the console's SOUND commands.
    Sound::hush(s_screenDimmed);
#if SQUACH_MESH
    {
        static uint32_t lastMsgAt = 0;
        const MeshTalk::Message& ib = MeshTalk::inbox();
        if (ib.have && ib.at != lastMsgAt) {
            if (lastMsgAt) Sound::play(Sound::Id::MESSAGE);   // not the one restored at boot
            lastMsgAt = ib.at ? ib.at : 1;
        }
    }
#endif
    if (g_consoleSound >= 0) {
        const int8_t c = g_consoleSound; g_consoleSound = -1;
        if (c == 20)      { Sound::ampLow(false); Serial.println("[sound] amp enable is now HIGH = on"); }
        else if (c == 21) { Sound::ampLow(true);  Serial.println("[sound] amp enable is now LOW = on"); }
        else if (c >= 64) { Serial.printf("[sound] alert %d as it is set\n", c - 64); Sound::sampleEvent((uint8_t)(c - 64)); }
        else if (c < (int8_t)Sound::Id::COUNT) { Serial.printf("[sound] play %d\n", c); Sound::play((Sound::Id)c, true); }
    }
#endif
    Clock::tick(now);   // the note to self, when it is due
#if SQUACH_MESH && defined(BENCH_TOOLS)
    if (g_benchUpdateNow && (state == AppState::CLEAR || state == AppState::DESK || state == AppState::SIGNAL)) {
        // Waits for the main screen rather than barging in from wherever the
        // board happens to be -- the same place a person would start from.
        g_benchUpdateNow = false;
        memset(&s_nudge, 0, sizeof s_nudge);
        strncpy(s_nudge.from, "the bench", sizeof s_nudge.from - 1);
        startNudgedUpdate();
    }
    if (g_benchUpdateStop) {
        g_benchUpdateStop = false;
        s_auto.active = false;
        if (OtaWifi::state() != OtaWifi::State::OFF) {
            if (!OtaWifi::end()) { engine.stopUpdateRadio(); enterClear(); }
        }
    }
#endif
    // The bingo card: marks the radio task handed over, the week turning
    // over, and the one flash write that follows a batch of marks.
#if defined(ARDUINO_ARCH_ESP32) && defined(PRIM_BENCH)
    if (g_benchPrimNow) { g_benchPrimNow = false; runPrimBench(); }
#endif
    Bingo::tick(now);
    Dex::tick(now);
    Regulars::tick(now);
    {
        DetectionType bt = DetectionType::UNKNOWN;
        char sub[40];
        switch (Bingo::takeEvent(bt)) {
            case Bingo::Event::MARKED:
                snprintf(sub, sizeof sub, "%s  (%u of 16)", Plain::shortName(bt),
                         (unsigned)Bingo::markedCount());
                Theme::showToast("SQUARE MARKED", sub, Theme::GREEN, 2200);
                break;
            case Bingo::Event::LINE:
                snprintf(sub, sizeof sub, "%u line%s called", (unsigned)Bingo::linesCalled(),
                         Bingo::linesCalled() == 1 ? "" : "s");
                if (!Settings::serious()) Theme::showToast("BINGO!", sub, Theme::AMBER, 3000);
                break;
            case Bingo::Event::FULL:
                Theme::showToast("FULL CARD", "Sixteen for sixteen", Theme::AMBER, 4000);
                break;
            case Bingo::Event::NEW_CARD:
                if (!Settings::serious()) Theme::showToast("NEW BINGO CARD", "A fresh sixteen", Theme::CYAN, 2500);
                break;
            default: break;
        }
    }

    TouchPoint tp = pollTouch();
#if defined(NMTECH28)
    // The QMI8658. A shake or a wiggle wakes a dimmed screen, and a shake on
    // the main screen tosses Squachy, as on the StickS3. No TAP here: on a
    // touch screen every tap on the glass is a knock on the case too.
    {
        Shake::Event ev = Shake::poll(now);
#if SQW_DEVTOOLS
        if (g_devImu) { ev = g_devImu == 1 ? Shake::Event::TAP : Shake::Event::SHAKE; g_devImu = 0; }
#endif
        if (ev == Shake::Event::WIGGLE || ev == Shake::Event::SHAKE) {
            if (s_screenDimmed) { Serial.println("[imu] wake"); lastTouch = now; }
            else if (ev == Shake::Event::SHAKE && state == AppState::CLEAR && !Settings::boringMode()) {
                Squachy::toss(random(0, 2) ? 1 : -1);
                Serial.println("[imu] toss");
                lastTouch = now;
            }
        }
        nmtechAutoRotate(now, tp.valid);
    }
#endif
#if defined(CORES3)
    now = millis();   // cursor/typing activity timestamps are taken during the poll
#endif
#if defined(SQW_SMALL)
    // The case is the finger. A SHAKE wakes a dimmed screen (lastTouch is the
    // saver's clock) and is the only thing short of a button that does, so a
    // bump in a pocket does not light it. A TAP on the case, awake on the main
    // screen, pokes Squachy as a tap on him does on the touch boards.
    {
        Shake::Event ev = Shake::poll(now);
#if SQW_DEVTOOLS
        if (g_devImu) { ev = g_devImu == 1 ? Shake::Event::TAP : Shake::Event::SHAKE; g_devImu = 0; }
#endif
        if (ev == Shake::Event::WIGGLE) {
            if (s_screenDimmed) { Serial.println("[imu] wake (wiggle)"); lastTouch = now; }
        } else if (ev == Shake::Event::SHAKE) {
            if (s_screenDimmed) Serial.println("[imu] wake");
            else if (state == AppState::CLEAR && !Settings::boringMode()) {
                // Awake: shaking the fob shakes him loose. Wheee.
                Squachy::toss(random(0, 2) ? 1 : -1);
                Serial.println("[imu] toss");
            }
            lastTouch = now;
        } else if (ev == Shake::Event::TAP && !s_screenDimmed) {
            lastTouch = now;
            if (state == AppState::CLEAR && !Settings::boringMode()) {
                Squachy::trigger(Squachy::Event::PETTED);
                Serial.println("[imu] poke");
            }
        }
    }
#if defined(CARDPUTER_ADV)
    // Hotkeys (hotkey-table.txt): S scan, L log, D desk, E the EXT screen,
    // B the background.
    // Never on the boot or lock screens; never while typing (those letters
    // are typed instead, see keyboardTyping()).
    if (s_cardHot) {
        const char c = s_cardHot;
        s_cardHot = 0;
        if (state != AppState::BOOT && state != AppState::LOCKED) {
            lastTouch = now;
            // S, L and D only from the home screen: elsewhere those letters
            // belong to the screen's own buttons.
            const bool home = state == AppState::CLEAR || state == AppState::DESK;
            if (!home && (c == 'l' || c == 'd' || c == 's')) {}
            else if (c == 'l') { Serial.println("[keys] hotkey LOG");  enterLog(); }
            else if (c == 'd') { Serial.println("[keys] hotkey DESK"); enterDesk(); }
            else if (c == 's' && state == AppState::CLEAR && s_scanPickerOpen) {
                Serial.println("[keys] hotkey SCAN closed");
                s_scanPickerOpen = false;
            }
            else if (c == 's') { Serial.println("[keys] hotkey SCAN"); if (state != AppState::CLEAR) enterClear(); pressScan(); }
            // The show's titles have no MODE chip to press yet (stickPoll does the rest).
            else if (c == 'm' && state == AppState::SIGNAL) { Serial.println("[keys] hotkey MODE"); showToTerminal(); }
            else if (c == 'b') {
                if (Settings::backgroundLocked()) Theme::showToast("BACKGROUND LOCKED", "LOCK BACKGROUND is ON", Theme::CYAN);
                else {
                    Settings::cycleBackground();
                    Serial.printf("[keys] hotkey BACKGROUND %s\n", Settings::backgroundName(Settings::background()));
                    if (state != AppState::CLEAR) Theme::showToast("BACKGROUND", Settings::backgroundName(Settings::background()), Theme::CYAN);
                }
            }
#if SQUACH_MESH
            else if (c == 'p' && state == AppState::CLEAR) diceSceneKey();
#endif
            else if (c == 'e') {
                Serial.println("[keys] hotkey EXT");
                Settings::toggleExtScreen();
                Theme::showToast(Settings::extScreen() ? "EXT SCREEN ON" : "EXT SCREEN OFF",
                                 Settings::extScreen() ? "Squachy is on the big one" : nullptr, Theme::CYAN);
            }
        }
    }
#endif
#endif
#if SQW_KEYCURSOR
    // HOME from the keys: the StickS3's SIDE held, the Cardputer's ESC held,
    // or BACK (the T-Deck's Backspace) on a screen with no way back.
    if (s_stickHome) {
        s_stickHome = false;
        // HOME is the main screen. With desk mode on, home is the desk, so
        // HOME from the desk itself goes on to the main screen. Never out of
        // the lock screen: that would walk past the PIN.
        if (state == AppState::LOCKED || state == AppState::BOOT) {}
        // The show the same: goHome() from it only started it over.
        else if (state == AppState::DESK || state == AppState::SIGNAL || (state == AppState::CLEAR && s_fob)) enterClear();
        else if (state != AppState::CLEAR) goHome();
    }
#endif
    // True only on the exact frame a touch begins/ends -- unlike
    // TOUCH_DEBOUNCE_MS below (a cooldown timer that still re-fires on a
    // long-held finger once the cooldown elapses), these compare this
    // frame's tp.valid against last frame's, so they each fire exactly
    // once per physical press no matter how long it's held.
    bool touchJustDown = tp.valid && !prevTouchValid;
    bool touchJustUp    = !tp.valid && prevTouchValid;

    // The tap that wakes a dimmed screen only wakes it. Without this, feeling
    // for the device in the dark cycles a background or opens a menu on the
    // way, because every screen's own handlers see that first touch as a real
    // press. Swallowed for the whole gesture, not just the frame it lands on,
    // so a wake tap that turns into a drag cannot scroll a list either.
    //
    // lastTouch is still updated here, because that is what actually undims
    // on the next frame -- the touch is being consumed, not ignored. In
    // POCKET MODE it undims nothing: only the button does.
    static bool s_swallowTouch = false;
    if (s_screenDimmed && touchJustDown) {
        s_swallowTouch = true;
        lastTouch = now;
    }
    // One press, one action. Many handlers fire while the finger is down and
    // again every TOUCH_DEBOUNCE_MS it stays there, so a slow press on the
    // gear opened Settings, closed it and opened it again; SCAN opened its
    // picker and the same finger then started a Bluetooth scan. Whatever
    // changes the screen -- the state, the Settings page, the SCAN picker,
    // the rotation -- the finger that did it is spent until it lifts.
    {
        const uint32_t sig = ((uint32_t)state << 16)
                           | ((uint32_t)(state == AppState::SETTINGS ? settingsPlace() : 0xFF) << 8)
                           | ((uint32_t)s_scanPickerOpen << 4)
                           | (uint32_t)(tft.getRotation() & 0x0F);
        static uint32_t s_screenSig = sig;
        // Where a trip out of Settings stands: leaving it for one of its
        // screens starts one, reaching home (or the lock) ends it.
        static AppState s_prevState = state;
        if (state != s_prevState) {
            if (s_prevState == AppState::SETTINGS) s_settingsTrip = true;
            if (state == AppState::CLEAR || state == AppState::DESK || state == AppState::LOCKED) s_settingsTrip = false;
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
    // The police strip along the top of the home screens: a tap opens its card
    // again. Before anything under it hears the touch.
    if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS && !s_scanPickerOpen && !Security::locked() &&
        (state == AppState::CLEAR || state == AppState::DESK || state == AppState::SIGNAL)) {
        DetectionType ty = DetectionType::UNKNOWN;
        if (const uint8_t* mac = PoliceCard::stripHit(tp.x, tp.y, ty)) {
            for (uint8_t i = 0; i < engine.logCount(); i++) {
                const Detection* e = engine.logAt(i);
                if (!e || e->type != ty || memcmp(e->mac, mac, 6)) continue;
                const Detection copy = *e;
                lastTouch = now;
                uiAlertSetRedacted(false);
                enterAlert(copy);
                s_firstLine[0] = '\0';
                s_alertFromStrip = true;
                s_swallowTouch = true;
                tp.valid = touchJustDown = touchJustUp = false;
                break;
            }
        }
    }
    // ALLEY CAT (her MeowKit code, src/alley/): she holds still under a menu,
    // and a touch on her, her box or a spot in her alley is hers for the whole
    // gesture -- picked up, thrown, booped, petted -- before anything else
    // sees it. A card over the scene (time zone, December) keeps its taps.
    {
        const bool alleyScene = state == AppState::CLEAR && !s_scanPickerOpen;
        AlleyMode::page(alleyScene, now);
        bool covered = false;
        if (tp.valid && alleyScene) {
            if (uiZoneCardWanted())
                covered = uiZoneCardHit(tp.x, tp.y, tft.width(), tft.height()) != ZoneHit::NONE;
            else if (December::cardWanted(now))
                covered = December::cardHit(tp.x, tp.y, tft.width(), tft.height()) != December::CardHit::NONE;
        }
        if (!s_swallowTouch && alleyScene && AlleyMode::captures(tp.valid, tp.x, tp.y, now, covered)) {
            if (tp.valid) lastTouch = now;
            tp.valid = false;
            touchJustDown = false;
            touchJustUp = prevTouchValid;
        }
    }
    engine.setHuntFocus(state == AppState::HUNT);
    engine.loop();
    PoliceCard::track(engine, now);
    huntTickRun(now);
#if SQW_WIGLE_UPLOAD
    {
        // AUTO UPLOAD goes by itself only on the main screen, a minute after
        // the last touch, with the board on the charger.
        uint8_t pct = 0; bool chg = false;
        const uint32_t t = millis();
        const bool autoOk = state == AppState::CLEAR && t - lastTouch > 60000 &&
                            uiClearBatteryNow(pct, chg) && chg;
        WigleUp::tick(t, autoOk);
    }
#endif
    Settings::tick(millis());
    if (state != AppState::LOG) uiLogLeave();
#if defined(SENSE_CYD_APP)
    // SENSING on the CYD's own radio, and only while its screen is up: one
    // radio, so the detector lets go of it the way it does for a WiFi update
    // and gets it back the moment the screen goes (BACK, OFF, the gear).
    // The network is the saved one the updates use (SETTINGS > WIFI).
    {
        static bool s_senseNoWifi = false;   // SENSE OPEN NOWIFI: this session only
        if (g_senseConsole && !Security::locked()) {   // SENSE OPEN / CLOSE / OPEN NOWIFI (bench)
            const uint8_t c = g_senseConsole; g_senseConsole = 0;
            if ((c == 1 || c == 3) && state != AppState::SENSING) { s_senseNoWifi = c == 3; enterSensing(); }
            else if (c == 2 && state == AppState::SENSING) enterClear();
#if SENSE_RICH
            else if ((c == 4 || c == 5) && state == AppState::SENSING) uiSensingSwipe(c == 4 ? 1 : -1);
#endif
            else if (c == 6 && state == AppState::SENSING) senseSleep();
            else if (c == 7) senseWake();
            else if (c == 8) enterWifiAdd();   // WIFI ADD (bench)
        }
        // Booted straight into SENSING: give the detector's radio 8 s to settle
        // first. Started at once, the first join came up deaf (no CSI, every
        // ping lost) on the bench, 2026-11-09; opened later it never did.
#if defined(TAB5)
        // A Monster C5 on the back connector: looked for once after boot.
        senseTab5Probe(millis());
        // Bench: C6UPDATE on the console (clock.cpp) writes the radio now.
        if (Tab5Radio::g_c6UpdateConsole) {
            Tab5Radio::g_c6UpdateConsole = false;
            Tab5Radio::allowUpdate();
            char why[64] = "";
            s_radioPctAt = 0;
            Serial.printf("[c6] radio update: %lu bytes\n", (unsigned long)Tab5Radio::imageSize());
            if (Tab5Radio::update(tab5RadioProgress, why, sizeof why)) { Serial.println("[c6] written; restarting"); delay(800); ESP.restart(); }
            Serial.printf("[c6] update failed: %s\n", why);
        }
#endif
        const bool want = state == AppState::SENSING && millis() > 8000;
#if SENSE_NO_BLE
        // A boot without Bluetooth that is not (or no longer) in HUMAN
        // SENSING -- one that came up locked, say: Bluetooth back after a minute.
        if (s_senseNoBleBoot && state != AppState::SENSING && !senseCydRunning() && millis() > 60000) {
            Settings::setSensing(false);
            senseRestart("with Bluetooth: not sensing");
        }
#endif
        if (want && !senseCydRunning()) {
#if SENSE_NO_BLE
            // Opening on a boot that has Bluetooth, on a board that needs it
            // gone (#175): remember the screen and restart without it.
            if (!s_senseNoBleBoot && senseNeedsNoBle() && DetectionEngine::bleUp()) {
                Settings::setSensing(true);
                senseRestart("without Bluetooth: HUMAN SENSING needs the heap");
            }
#endif
            // Remembered (NVS), so a board switched off in SENSING boots back
            // into it (the boot screen's exit). Cleared below
            // when the screen is left any way but a power cut.
            if (!Settings::sensing()) Settings::setSensing(true);
            engine.startUpdateRadio();
#if SENSE_ARENA
            if (!s_senseNoBleBoot && !psramFound() && senseArenaUsable()) {
                senseArenaTake();
                engine.sd().release();   // its ~14 KB back for the visit; mounted again after (below)
            }
#endif
            SenseStore::begin();
            char ssid[33] = "", pass[65] = "";
            // Which saved network: there is no scan here (the screen should
            // come up at once), so the one marked USE if it has joined before,
            // else the first that has, else USE. A board carried between two
            // places has both saved, and USE may be the one that is not here.
            const uint8_t nSaved = s_senseNoWifi ? 0 : OtaWifi::savedCount();
            s_senseNoWifi = false;
            if (nSaved) {
                const uint8_t use = OtaWifi::savedUse() < nSaved ? OtaWifi::savedUse() : 0;
                int k = OtaWifi::savedResult(use) == OtaWifi::SavedResult::JOINED ? use : -1;
                for (uint8_t i = 0; i < nSaved && k < 0; i++)
                    if (OtaWifi::savedResult(i) == OtaWifi::SavedResult::JOINED) k = i;
                if (k < 0) k = use;
                strncpy(ssid, OtaWifi::savedSsidAt((uint8_t)k), sizeof ssid - 1);
                OtaWifi::savedPassAt((uint8_t)k, pass, sizeof pass);
            }
#if defined(TAB5)
            // A radio that sniffs but cannot sense (an older C6 image): the
            // update is offered here, where it is wanted, not at every boot.
            // Not with a Monster C5 on the back, which senses instead.
            if (!Tab5Radio::senseCapable() && Tab5Radio::up() && !senseTab5MonsterSeen()) {
                Tab5Radio::offerSenseUpdate();
                tab5RadioUpdatePrompt("HUMAN SENSING");
                FramePush::invalidate();
            }
#endif
            senseCydStart(ssid, pass);
            memset(pass, 0, sizeof pass);
#if SENSE_ARENA
        } else if (!want && (senseCydRunning() || s_senseLeftEarly)) {
            s_senseLeftEarly = false;
#else
        } else if (!want && senseCydRunning()) {
#endif
            if (s_senseDark) senseWake();   // left any other way (a lock, an alert): the screen comes back
            if (Settings::sensing()) Settings::setSensing(false);
            senseCydStop();
            SenseStore::end();
#if SENSE_ARENA
            senseArenaGive();
#endif
#if SENSE_NO_BLE
            // Bluetooth was never started this boot: the detector needs it back.
            if (s_senseNoBleBoot) senseRestart("with Bluetooth");
#endif
            engine.stopUpdateRadio();
#if SENSE_ARENA
            // Looked at once the detector has its buffers back (below).
            if (s_senseArenaVisit) { s_senseArenaVisit = false; s_senseHeapCheckAt = millis() + 5000; }
#endif
            Serial.println("[sense] detector back on");
        }
#if SENSE_ARENA
        // The WiFi join leaves ~1 KB of small lasting allocations (the
        // network library's, there until a restart) wherever the heap had
        // room, and on some visits that is the middle of the one big free
        // block. Measured on the soak board 2026-12-02: 17 KB before a visit,
        // 7-14 KB after, by luck of where they fell; under 8 KB the BLE scan
        // gives up its active mode. Only then is leaving a restart. Five
        // seconds on, so the sniffer and the BLE scan have their buffers back
        // and this is the heap the detector will run on.
        // The SD card, let go for the visit, mounts again first, as at boot:
        // radios, then the card. Measured with it, so a mount that chops the
        // heap counts toward the restart. Not while sensing is open again.
        if (s_senseHeapCheckAt && (int32_t)(millis() - s_senseHeapCheckAt) >= 0 &&
            state != AppState::SENSING && !senseCydRunning()) {
            s_senseHeapCheckAt = 0;
            engine.sd().resume();
            const size_t big = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
            Serial.printf("[sense] largest free block %u after the visit\n", (unsigned)big);
            if (big < 10240 && state != AppState::SENSING && !senseCydRunning())
                senseRestart("to put the heap back in one piece");
        }
#endif
        senseCydTick();
        SenseStore::tick(now);
    }
#endif
#if defined(CYD_GPS)
    cydGpsTick(millis());
#endif
    Lora::tick(now);   // nothing outside a SQUACH_LORA build
#if SQUACH_LORA
    // A LoRaWAN operator's network, heard: one Detection per operator
    // (lora_opalert.h), so the ALERT, the LOG, IGNORE and SNOOZE treat it as
    // they treat an AirTag. Channel 0 files it with the Bluetooth rows -- the
    // namespace WATCH and HUNT keep an address in -- and feeding both of
    // those here is what makes HUNT's gauge move when the operator's next
    // frame lands. That is every few minutes, not every second: a bearing on
    // a network, and a slow one.
    {
        Lora::OpAlert::Hit h;
        while (Lora::takeOperatorHit(h)) {
            Detection d;
            memset(&d, 0, sizeof d);
            memcpy(d.mac, h.mac, 6);
            d.rssi      = h.rssi;
            d.channel   = 0;
            d.type      = DetectionType::LORAWAN;
            d.vendor    = "LoRaWAN";
            snprintf(d.name, sizeof d.name, "%s", h.name);
            // loop()'s own `now`, not millis(): the alert test further down
            // this pass measures the catch's age from it, and a stamp after
            // `now` would put the card off to the next pass.
            d.firstSeen = d.lastSeen = now;
            d.hits      = 1;
            d.conf      = h.exact ? Confidence::HIGH_CONF : Confidence::MED_CONF;
            d.active    = true;
            engine.postLora(d);
            engine.checkWatchBle(d.mac, d.rssi);
            engine.checkHuntBle(d.mac, d.rssi);
        }
    }
#endif
#if SQUACH_LORA && defined(TWATCH_S3)
    twatchLoraBuzzTick(now);
#elif SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
    tdeckLoraSoundTick(now);
    loraRadioTick(now);
    if (g_consoleLoraSet >= 0) {
        const int8_t c = g_consoleLoraSet;
        g_consoleLoraSet = -1;
        if (c == 0)      { enterLoraHome(); enterLoraSettings(true); Serial.println("[lora] LORA SETTINGS open"); }
        else if (c == 1) { Settings::cycleLoraDetect(); Serial.printf("[lora] SQUACHWATCH DETECTIONS %s\n", Settings::loraDetectName()); }
        else if (c == 3) {
            uiLoraSettingsNextPreset();
            const int16_t i = Lora::meshPresetFind(Lora::Proto::MESHTASTIC, Settings::loraMtPreset());
            Serial.printf("[lora] MESHTASTIC PRESET %s\n", i >= 0 ? Lora::profile((uint8_t)i).name : "none");
        }
        else if (c == 4) {
            Settings::cycleLoraLook();
            if (state != AppState::LORA_HOME) enterLoraHome();
            Serial.printf("[lora] LOOK %s\n", Settings::loraLookName());
        }
        else             { enterClear(); Serial.println("[lora] home"); }
    }
#endif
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
    // An update that did not end in a restart: WiFi back to a sniffer's budget, with the frame home first.
    if (engine.wifiRoomy() && !s_frameLent && OtaWifi::idle() && !engine.detectionPaused()) engine.wifiRoom(false);
#if SQW_SERIOUS
    {   // CHECK COLORS asks what this glass makes of red, green and blue: never through NIGHT RED or DAYLIGHT.
        static bool s_plainNow = false;
        const bool plain = state == AppState::COLOR_CHECK;
        if (plain != s_plainNow) { s_plainNow = plain; Serious::plain(plain); FramePush::relook(); FramePush::invalidate(); }
    }
#endif
    // Confirms a probationary image once it has run long enough, and drives a
    // Bluetooth update's flash work -- the BLE callbacks only hand it jobs.
    OtaCore::tick(now);
    FastMem::tick(now);
#if SQW_MOVE
    if (OtaCore::takeJustConfirmed()) moveOfferStart();
#else
    (void)OtaCore::takeJustConfirmed();
#endif
    OtaBle::tick(now);
    OtaWifi::tick(now);
#if SQW_LOG_SHARE
    LogShare::tick(now);
    if (s_logShareOn && !LogShare::active()) {
        s_logShareOn = false;
        engine.stopUpdateRadio();
        restoreFrameBuffer();
        if (state == AppState::LOG_SHARE) {
            if (LogShare::endedByTimeout()) Theme::showToast("SHARING STOPPED", "Timed out", Theme::CYAN);
            enterSettings();
        }
    }
#endif
    Wear::tick();          // an outfit in 3D, unpacked before the next picture of him
    if (state == AppState::CLEAR) {
        const char* sub = nullptr;
        bool good = false;
        if (const char* head = OtaCore::takeBootNote(&sub, &good))
            Theme::showToast(head, sub, good ? Theme::CYAN : Theme::AMBER);
    }
#if SQUACH_MESH
    MeshProbe::tick(now);
    Mesh::tick(now);
    MeshTalk::tick(now);
    {
        char who[13];
        if (MeshTalk::takeRead(who, sizeof who)) {
            static char sub[40];
            snprintf(sub, sizeof sub, "%s opened your message", who);
            Theme::showToast("READ", sub, Theme::GREEN, 3000);   // a solid three seconds: it is the whole reply
            // And from the messenger himself, when he is on screen to say it.
            static char line[32];
            snprintf(line, sizeof line, "%s read it.", who);
            if (state == AppState::CLEAR) Squachy::announce(line);
        }
    }
    {
        MeshTalk::HeadsUpIn hu;
        if (MeshTalk::takeHeadsUp(hu)) {
            // Said nothing about a device this board has on its own list:
            // its owner has had the card already.
            bool mine = false;
            for (uint8_t i = 0; !mine && i < engine.logCount(); i++) {
                const Detection* d = engine.logAt(i);
                mine = d && d->active && memcmp(d->mac + 3, hu.tail, 3) == 0;
            }
            const char* what = Plain::shortName((DetectionType)hu.type);
            if (mine) Serial.printf("[headsup] %s's %s is already on this board\n", hu.from, what);
            else {
                static char sub[40];
                snprintf(sub, sizeof sub, "%s near %s", what, hu.from);
                Theme::showToast("HEADS-UP", sub, Theme::AMBER, 8000);
                Serial.printf("[headsup] shown: %s\n", sub);
                static char line[40];
                snprintf(line, sizeof line, "%s says: %s!", hu.from, what);
                if (state == AppState::CLEAR) Squachy::announce(line);
                Sound::play(Sound::Id::HEADS_UP);
#if defined(TWATCH_S3)
                twatchBuzz(Buzz::MESSAGE);
#endif
            }
        }
    }
    {
        MeshTalk::NudgeIn n;
        if (MeshTalk::takeNudge(n)) {
            uint8_t mine[3] = { 0, 0, 0 };
            MeshMsg::parseVersion(OtaCore::runningVersion(), mine);
            if (!Settings::remoteUpdate())            Serial.println("[nudge] ignored: REMOTE UPDATE is off");
            else if (Security::locked())              Serial.println("[nudge] ignored: locked");
            else if (!MeshMsg::versionNewer(n.ver, mine)) Serial.println("[nudge] ignored: not newer than this build");
            else if (!OtaCore::underLauncher()) { s_nudge = n; s_nudgePending = true; }
        }
        if (s_nudgePending && (int32_t)(now - s_nudge.at) > (int32_t)NUDGE_HOLD_MS) s_nudgePending = false;
        if (s_nudgePending && state == AppState::CLEAR && !Security::locked()) {
            s_nudgePending = false;
            enterNudge();
        }
        MeshTalk::UpdatedIn u;
        if (MeshTalk::takeUpdated(u) && state == AppState::SQUAD_UPDATE) uiSquadUpdateReported(u.from);
        // Somebody offered us their squad. Asked from the main screen only,
        // and never while locked; the offer stays on the air a minute.
        if (MeshTalk::inviteState() == MeshTalk::InviteState::ASKED && state == AppState::CLEAR &&
            !Security::locked()) enterInvite();
    }
    // Beside the radio, not inside the draw: an emote arriving while any other
    // screen is up -- or while boring mode has turned Squachy off -- still has
    // to be taken off the queue and acted on when CLEAR comes back.
    uiClearEmoteTick(now);
#endif

    // The padlock, left of the rotate icon while a PIN is set, on the screens
    // that draw the corner icons. Ahead of the rotate handler, whose oversized
    // target overlaps it, and it takes the whole gesture -- the same swallow a
    // wake tap gets -- so nothing underneath sees the finger.
    if (touchJustDown && Security::enabled() && !Security::locked() &&
        (state == AppState::CLEAR || state == AppState::LOG || state == AppState::SETTINGS ||
         state == AppState::RAWSCAN || state == AppState::DETECTION_FILTER ||
         state == AppState::POWER_SAVER || state == AppState::SECURITY ||
         state == AppState::STATUS_LIGHT ||
         state == AppState::HUNT || state == AppState::DIAGNOSTICS ||
         state == AppState::DESK) &&
        Theme::lockButtonHit(tp.x, tp.y, tft.width()) && !cornerClaimed(tp.x, tp.y)) {
        lastTouch = now;
        if (onRawScanScreen()) engine.stopRawScan();
        Security::lock();
        enterLocked();
        s_swallowTouch = true;
        tp.valid = false;
        touchJustDown = false;
        touchJustUp = false;
    }

    // Rotate button lives in the title bar's top-right corner, shown on
    // the CLEAR, LOG, SETTINGS and OUTFIT screens (drawTitleBar always
    // draws it on the two boards that have one — gating the hit-test
    // to these keeps it inert wherever there's no title bar drawn at
    // all, i.e. BOOT/ALERT). Not built at all on AWOK: confirmed on
    // real hardware that board's case only holds the panel in one
    // orientation (portrait), so rotation was pure unused complexity
    // there — see Theme::setRotateIconVisible(false) in setup(), which
    // also hides the icon itself, not just this handler. When
    // Settings::rotationLocked() is on, the icon is not drawn either (see
    // drawTitleBar) and this handler is skipped — so there is no control
    // on screen that looks live and does nothing.
#if !defined(AWOK)
    // Neither corner button answers a finger that is carrying Squachy: dragged
    // into a corner, he used to open Settings or rotate the screen mid-carry,
    // and the release that would have dropped him never came.
#if defined(TWATCH_S3)
    // Every AXP2101 register, sixteen to a line, so a deaf boot and a
    // hearing boot can be compared register by register.
    if (g_consoleMotion) {
        g_consoleMotion = false;
        Serial.printf("[motion] %s: x %d y %d z %d, moved %u of the last 128 s, %s; snooze after %u\n",
                      s_bmaOk ? "BMA423" : "no sensor", s_acc[0], s_acc[1], s_acc[2], (unsigned)movedSecs(),
                      twatchStill() ? "STILL" : "MOVING", (unsigned)Settings::autoQuietAfter());
    }
    if (g_consoleBuzz) {
        g_consoleBuzz = false;
        Serial.printf("[buzz] test: screen %s, cpu %u MHz, driver status %02X mode %02X lib %02X\n",
                      s_panelAsleep ? "asleep" : "awake", (unsigned)getCpuFrequencyMhz(),
                      drvRead(0x00), drvRead(0x01), drvRead(0x03));
        twatchBuzz(Buzz::SAMPLE);
        const uint8_t go0 = drvRead(0x0C);
        delay(60);
        const uint8_t go1 = drvRead(0x0C);
        delay(400);
        Serial.printf("[buzz] test: GO %u right after, %u at 60 ms, %u at 460 ms; status %02X\n",
                      go0, go1, drvRead(0x0C), drvRead(0x00));
    }
    if (g_consoleRtc) {
        g_consoleRtc = false;
        bool lost = false, foreign = false;
        const uint32_t t = rtcRead(&lost, &foreign);
        Serial.printf("[rtc] chip %lu, system %lu, %s\n", (unsigned long)t, (unsigned long)Clock::nowEpoch(),
                      lost ? "LOST (backup ran out)" : foreign ? "not set by SquachWatch" : t ? (Clock::trusted() ? "clock trusted" : "clock not trusted") : "no time");
    }
    if (g_consolePmu) {
        g_consolePmu = false;
        for (uint8_t base = 0x00; base < 0xA0; base += 16) {
            char line[80];
            int n = snprintf(line, sizeof line, "[pmu] %02X:", base);
            for (uint8_t k = 0; k < 16; k++) {
                Wire1.beginTransmission(0x34);
                Wire1.write((uint8_t)(base + k));
                uint8_t v = 0xEE;
                if (Wire1.endTransmission(false) == 0 && Wire1.requestFrom((uint8_t)0x34, (uint8_t)1) == 1) v = Wire1.read();
                n += snprintf(line + n, sizeof line - n, " %02X", v);
            }
            Serial.println(line);
        }
    }
    gpsTick();
#endif
#if defined(CARDPUTER_ADV) && SQW_DEVTOOLS
    if (s_devSdCat) {
        s_devSdCat = false;
        FramePush::busLock();
        File fl = SD.open(g_devSdPath);
        if (!fl) Serial.printf("[sdcat] cannot open %s\n", g_devSdPath);
        else {
            Serial.printf("[sdcat] %s %lu bytes\n", g_devSdPath, (unsigned long)fl.size());
            uint8_t b[256];
            int got;
            while ((got = fl.read(b, sizeof b)) > 0) { Serial.write(b, got); serialFlush(); }
            fl.close();
            Serial.println("\n[sdcat] end");
        }
        FramePush::busUnlock();
    }
    if (s_devSdLs) {
        s_devSdLs = false;
        FramePush::busLock();
        Serial.printf("[sdls] card %llu MB, used %llu KB\n", SD.cardSize() >> 20, SD.usedBytes() >> 10);
        File dir = SD.open("/");
        int n = 0;
        if (!dir) Serial.println("[sdls] no card mounted");
        for (File f = dir ? dir.openNextFile() : File(); f && n < 80; f = dir.openNextFile(), n++)
            Serial.printf("[sdls] %s%s  %lu bytes\n", f.name(), f.isDirectory() ? "/" : "", (unsigned long)f.size());
        Serial.printf("[sdls] %d entries\n", n);
        FramePush::busUnlock();
    }
    if (s_devSdTry) {
        s_devSdTry = false;
        pinMode(EXT_CS, OUTPUT); digitalWrite(EXT_CS, HIGH);
        pinMode(39, INPUT_PULLUP);
        Serial.printf("[sdtry] G39 idle reads %d\n", digitalRead(39));
        g_cardSpi.begin(EXT_SCK, 39, EXT_MOSI, -1);
        SD.end();
        for (int pass = 0; pass < (s_extOk ? 1 : 2); pass++) {   // never a reset under a live panel
            // pass 1 holds the EXT panel in reset, off the bus entirely
            if (!s_extOk) { pinMode(EXT_RST, OUTPUT); digitalWrite(EXT_RST, pass ? LOW : HIGH); }
            pinMode(12, OUTPUT); digitalWrite(12, HIGH);
            g_cardSpi.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
            for (int i = 0; i < 10; i++) g_cardSpi.transfer(0xFF);
            digitalWrite(12, LOW);
            static const uint8_t CMD0[] = { 0x40, 0, 0, 0, 0, 0x95 };
            for (uint8_t b : CMD0) g_cardSpi.transfer(b);
            char out[64]; int n = 0;
            for (int i = 0; i < 10; i++) n += snprintf(out + n, sizeof out - n, " %02X", g_cardSpi.transfer(0xFF));
            digitalWrite(12, HIGH); g_cardSpi.transfer(0xFF);
            g_cardSpi.endTransaction();
            Serial.printf("[sdtry] raw CMD0%s:%s\n", pass ? " (panel in reset)" : "", out);
        }
        if (!s_extOk) digitalWrite(EXT_RST, HIGH);
        static const uint32_t HZ[] = { 400000, 4000000 };
        for (uint32_t hz : HZ) {
            SD.end();
            const bool ok = SD.begin(12, g_cardSpi, hz, "/sd", 2);
            Serial.printf("[sdtry] %lu Hz: %s", (unsigned long)hz, ok ? "MOUNTED" : "failed");
            if (ok) Serial.printf(", type %u, %llu MB", (unsigned)SD.cardType(), (unsigned long long)(SD.cardSize() >> 20));
            Serial.println();
            if (ok) break;
        }
    }
    if (s_devExtId) {
        s_devExtId = false;
        pinMode(EXT_CS, OUTPUT); digitalWrite(EXT_CS, HIGH);
        pinMode(EXT_DC, OUTPUT); digitalWrite(EXT_DC, HIGH);
        pinMode(12, OUTPUT); digitalWrite(12, HIGH);   // the SD card stays off the bus
        // Never a reset under a panel that is in use: it would lose its
        // setup and sit blank until a power cycle.
        if (!s_extOk) {
            pinMode(EXT_RST, OUTPUT);
            digitalWrite(EXT_RST, LOW); delay(20); digitalWrite(EXT_RST, HIGH); delay(150);
        }
        pinMode(39, INPUT_PULLDOWN);   // a pin nobody drives reads 00, not FF
        g_cardSpi.begin(EXT_SCK, 39, EXT_MOSI, -1);
        static const uint8_t CMDS[] = { 0x04, 0x09, 0x0A, 0xD3, 0xDA, 0xDB, 0xDC };
        for (uint8_t c : CMDS) {
            g_cardSpi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
            digitalWrite(EXT_CS, LOW);
            digitalWrite(EXT_DC, LOW); g_cardSpi.transfer(c); digitalWrite(EXT_DC, HIGH);
            uint8_t r[4];
            for (int i = 0; i < 4; i++) r[i] = g_cardSpi.transfer(0);
            digitalWrite(EXT_CS, HIGH);
            g_cardSpi.endTransaction();
            Serial.printf("[extid] %02X: %02X %02X %02X %02X\n", c, r[0], r[1], r[2], r[3]);
        }
    }
    if (s_devGpsProbe) {
        s_devGpsProbe = false;
        static const int PINS[] = { 1, 2, 13, 15 };
        static const uint32_t BAUDS[] = { 9600, 38400, 115200 };
        for (int p : PINS) for (uint32_t b : BAUDS) {
            Serial2.begin(b, SERIAL_8N1, p, -1);
            const uint32_t t0 = millis();
            int bytes = 0, starts = 0; char prev = 0, sample[40] = {}; int sn = 0;
            while (millis() - t0 < 1300) {
                while (Serial2.available()) {
                    const char c = (char)Serial2.read();
                    bytes++;
                    if (prev == '$' && c == 'G') starts++;
                    if (starts && sn < 39 && c >= ' ' && c <= '~') sample[sn++] = c;
                    prev = c;
                }
                delay(5);
            }
            Serial2.end();
            Serial.printf("[gpsprobe] RX G%d %lu baud: %d bytes, %d sentences %s\n", p, (unsigned long)b, bytes, starts, sample);
        }
    }
#endif
#if defined(CARDPUTER_ADV)
    if (g_consoleExt >= 0) {
        const int8_t c = g_consoleExt;
        g_consoleExt = -1;
        if (c == 2 && s_extOk) {
            static const uint8_t MADS[4] = { 0xA8, 0x68, 0x28, 0xE8 };
            static uint8_t at = 0;
            s_extMad = MADS[++at % 4];
            extMadctl();
            Serial.printf("[ext] MADCTL 0x%02X\n", s_extMad);
        } else if ((c == 1) != Settings::extScreen()) {
            Settings::toggleExtScreen();
        }
        Serial.printf("[ext] %s\n", s_extOn ? "on" : "off");
    }
#endif
    if (g_consoleHello) {
        const uint8_t k = g_consoleHello; g_consoleHello = 0;
        if (k == 1) printHello(true); else printCrashHelp();
    }
#if defined(ESP32)   // hardware only: the emulators build this too
#if SQUACH_MESH
    if (g_consoleHeadsUp) {
        const uint8_t ty = g_consoleHeadsUp;
        g_consoleHeadsUp = 0;
        // A new made-up address each time, or the ten-minute rule eats the second.
        static uint8_t n = 0;
        const uint8_t mac[6] = { 0x02, 0x00, 0x00, 0xBE, 0xEF, n++ };
        MeshTalk::noteCatch(ty, -55, mac, millis());
        Serial.printf("[headsup] bench: type %u (%s) -- messages %s, transmit %s, heads-up %s\n", (unsigned)ty,
                      MeshTalk::headsUpType(ty) ? "travels" : "does not travel",
                      MeshTalk::ready() ? "ready" : "NOT READY", Settings::meshTransmit() ? "on" : "OFF",
                      Settings::meshHeadsUp() ? "on" : "OFF");
    }
#endif
    if (g_consoleClippy) {
        g_consoleClippy = false;
        Squachy::unlockClippy("It looks like you're having trouble typing.");
        Serial.println("[pet] C1iPPY unlocked and put on");
    }
    if (g_consoleJail) {
        g_consoleJail = false;
        Pet::arrest(millis());
        Serial.println("[jail] arrested: ten minutes");
    }
    if (g_consoleFree) {
        g_consoleFree = false;
        Squachy::jailFree();
        Serial.println("[jail] time served");
    }
    if (g_consoleBall) { g_consoleBall = false; Squachy::unlockBall(); Serial.println("[pet] ball and chain unlocked"); }
    if (g_consolePet)  { g_consolePet = false; Squachy::cyclePet(); Serial.printf("[pet] now %s\n", Squachy::petName()); }
    if (g_consoleAlley) { g_consoleAlley = false; Squachy::chooseAlleyCat(); Serial.printf("[pet] now %s\n", Squachy::petName()); }
    if (g_consoleMeaty) {
        g_consoleMeaty = false;
        const bool had = Squachy::meatyUnlocked();
        Squachy::unlockMeaty("Who's there? Oh. It's you. I'm comin' out.");
        Serial.println(had ? "[pet] M3@ty was already here (PET to choose him)" : "[pet] M3@ty unlocked");
    }
    if (g_consoleToaster) {
        g_consoleToaster = false;
        Squachy::unlockToaster("Reporting for duty. I'm not scared.");
        Serial.println("[pet] T0@$TY unlocked and put on");
    }
    if (g_consoleLegend) {
        g_consoleLegend = false;
        Squachy::previewLegend(!Squachy::legendPreview());
        Serial.printf("[legend] preview %s\n", Squachy::legendPreview() ? "ON" : "off");
    }
#if SQW_STAR
    if (g_consoleStar) {
        g_consoleStar = false;
        Settings::toggleStarLook();
        Serial.printf("[squachy] %s\n", Settings::starLook() ? "3D" : "drawn");
    }
#endif
    if (g_consoleAura) {
        g_consoleAura = false;
        Settings::toggleAura();
        Serial.printf("[aura] %s\n", Settings::auraShown() ? "LIT" : "OUT");
    }
    if (g_consoleOutfitSet) {
        g_consoleOutfitSet = false;
        Squachy::wearForBench(g_consoleOutfit);
        Serial.printf("[outfit] bench %d until the next boot\n", (int)g_consoleOutfit);
    }
#if defined(BOOT_SIGNAL)
    if (g_consoleIntro) {   // replay the boot intro, then on to the home screen as after a boot
        const int f = g_consoleIntro; g_consoleIntro = 0;
        if (state == AppState::CLEAR || state == AppState::DESK) {
            state = AppState::BOOT; bootStart = millis(); transitionStart = bootStart;
            startBootIntro(f);
            if (!s_bootIntro) enterClear();
        }
    }
#endif
    if (g_consoleSignal) {   // SIGNAL: the show, from any home screen
        g_consoleSignal = false;
        if (state == AppState::CLEAR || state == AppState::DESK || state == AppState::SIGNAL) {
            if (Settings::boringMode()) Settings::toggleBoringMode();
            enterSignal();
        }
    }
    if (g_consoleXyzzy) {
        g_consoleXyzzy = false;
        Theme::summonXyzzy();
        Serial.println("[xyzzy] typed");
    }
#if !defined(SQW_S3) && !defined(CROWPANEL7) && !defined(TAB5)   // the CYDs' spare pins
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
#if !defined(E32R28T) && !defined(M5TOUGH) && !defined(WT32SC01)   // 22 is no spare there: a red LED, the I2C clock, the panel's reset
        static bool once = false;
        if (!once) { once = true; pinMode(22, INPUT_PULLUP); }
#endif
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
#endif  // the CYDs' spare pins
#endif
#if SQW_RING
    {
        uint8_t fm[6];
        if (!TagRing::busy() && TagRing::takeFound(fm) && !TagRing::start(engine, fm))
            Serial.println("[ring] busy");
    }
    if (g_consoleRing) {
        g_consoleRing = false;
        uint8_t mac[6];
        if (!TagRing::latest(mac))              Serial.println("[ring] no tracker heard since boot");
        else if (!TagRing::start(engine, mac))  Serial.println("[ring] busy");
        else Serial.printf("[ring] ringing %02X:%02X:%02X:%02X:%02X:%02X\n",
                           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
    {
        // A ring has finished: the radio is back, the button comes up, and
        // the answer is a toast on whatever screen is showing.
        const TagRing::Result r = TagRing::poll(engine);
        if (r != TagRing::Result::NONE) {
            uiAlertSetRinging(false);
            Theme::showToast(TagRing::title(r), TagRing::detail(r),
                             r == TagRing::Result::RANG ? Theme::GREEN : Theme::AMBER);
        }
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
    // this as its first hit, so the LOCKED ON screen comes up at the next
    // home-screen tick and then fills in from its real signal. Live Bluetooth
    // first, then live WiFi, then anything the black box brought back. It is a
    // real watch: REMOVE FROM WATCH LIST ends it.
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
#if defined(SQW_SMALL) || defined(SQW_FIXED_LANDSCAPE)
    g_consoleRotate = false;
    if (false && (tp.valid && !Settings::rotationLocked() && !Squachy::isHeld() &&
#else
    if (g_consoleRotate || s_autoRotateTo >= 0 || (tp.valid && !Settings::rotationLocked() && !Squachy::isHeld() &&
#endif
        (state == AppState::CLEAR || state == AppState::LOG ||
                      state == AppState::SETTINGS ||
                      state == AppState::RAWSCAN || state == AppState::DETECTION_FILTER ||
                      state == AppState::DESK) &&
        Theme::rotateButtonHit(tp.x, tp.y, tft.width()) && !cornerClaimed(tp.x, tp.y) &&
        (now - lastTouch) > TOUCH_DEBOUNCE_MS)) {
        if (g_consoleRotate) { g_consoleRotate = false; Serial.printf("[console] rotation -> %u\n", (unsigned)((screenRotation + 1) % 4)); }
        lastTouch = now;
        Squachy::trigger(Squachy::Event::ROTATED);
        if (s_autoRotateTo >= 0) {
            Serial.printf("[imu] rotation -> %d (the way it is held)\n", (int)s_autoRotateTo);
            screenRotation = (uint8_t)s_autoRotateTo;
            s_autoRotateTo = -1;
        } else {
            screenRotation = (screenRotation + 1) % 4;
        }
        Settings::saveRotation(screenRotation);
        FramePush::asyncWait();
        FramePush::busLock();
        tft.setRotation(screenRotation);
        FramePush::busUnlock();
        FramePush::invalidate();   // the panel was re-initialised; send every row next
        // The MX/MY/MV bits applyColorOrder() writes are rotation-
        // dependent, so it has to be reissued alongside every
        // setRotation() call, not just at boot.
        applyColorOrder();
        // Landscape and portrait need differently-*shaped* buffers, but
        // not differently-*sized* ones -- a rectangular panel has the
        // same total pixel count either way (320x240 and 240x320 are
        // both 76800 px), so the buffer allocated once at boot already
        // fits every orientation. resizeInPlace() (see ResizableSprite
        // above) just re-points the sprite's own width/height/stride
        // bookkeeping at the new shape; it never frees or reallocates.
        //
        // This replaces an earlier delete+recreate-every-rotate
        // approach that looked safe (retried 3x with delays between
        // attempts) but confirmed-failed on real hardware despite 123KB
        // of TOTAL free heap -- the largest contiguous block was only
        // 73.7KB against a 76.8KB need, pure fragmentation from
        // WiFi/BLE churn, not a shortage retries could out-wait (delay()
        // doesn't make the ESP32 heap allocator compact anything). Since
        // resizeInPlace() never frees the buffer, that failure mode is
        // now structurally impossible after the first successful boot
        // allocation -- there's no more free/realloc cycle left to lose
        // the fragmentation gamble against.
        if (frame.created()) {
#if defined(CYD35)
            frame.resizeInPlace(tft.width(), tft.height() / 2);
#else
            frame.resizeInPlace(tft.width(), tft.height());
#endif
        } else if (frameBufferOk) {
            // Never got its one-time boot-time allocation in the first
            // place (see setup()) -- same permanent fallback a failed
            // rotate used to trigger, since there's no buffer to resize.
            Serial.println("[rotate] no frame buffer: unbuffered");
            frameBufferOk = false;
#if !defined(CYD35)
            canvas = &tft;
#endif
        }
        transitionStart = now;
    }
#endif  // !AWOK

    // Settings button lives in the title bar's top-left corner, shown
    // on the same screens as the rotate button. Tapping it while
    // already on the SETTINGS screen backs out to CLEAR instead of
    // re-entering itself, the same toggle-off feel as the LOG button. From
    // DETECTION_FILTER (only reachable from SETTINGS' own rows) it backs out
    // to SETTINGS instead, matching where it was entered from: its own taps
    // are all claimed by row toggles.
    if (tp.valid && !Squachy::isHeld() &&
        (state == AppState::CLEAR || state == AppState::LOG ||
                      state == AppState::SETTINGS ||
                      state == AppState::RAWSCAN || state == AppState::DETECTION_FILTER ||
                      state == AppState::POWER_SAVER ||
                      state == AppState::SECURITY || state == AppState::STATUS_LIGHT ||
                      state == AppState::DESK || state == AppState::SENSING) &&
        Theme::settingsButtonHit(tp.x, tp.y) && !cornerClaimed(tp.x, tp.y) &&
        // ...but not where the watch/hunt pill is sitting. The gear's tap box
        // is 55x50, much larger than its 28px glyph, so it reaches into the
        // title bar's middle where the pill lives. The pill is only ever drawn
        // while a target is set, so this gives up nothing the rest of the time.
        !(state == AppState::CLEAR && uiClearWatchPillHit(tp.x, tp.y)) &&
        // ...nor on TERMINAL MODE's windows, whose TIME heading sits inside
        // that box: off the glyph itself (and a few px round it), a touch on
        // a window is the window's.
        !(state == AppState::CLEAR && Settings::boringMode() && uiTerminalWindowAt(tp.x, tp.y) &&
          (tp.x >= Theme::TITLE_ICON_W + 4 || tp.y >= Theme::TITLE_ICON_BAND_H + 4)) &&
        (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
        lastTouch = now;
        if (state == AppState::STATUS_LIGHT) {
            // Back to the APPEARANCE page it was opened from, not the top.
            enterSettings();
            uiSettingsOpenAppearance(true);
        }
        else if (state == AppState::DETECTION_FILTER || state == AppState::POWER_SAVER ||
            state == AppState::SECURITY || state == AppState::SENSING) enterSettings();
        else if (state == AppState::SETTINGS) {
            // The gear on a sub-page goes back up a level, the way it does
            // from every other screen Settings opens.
#if SQW_GRID
            if (uiSettingsGridBack()) enterClear();
#else
            if (uiSettingsCurrentPage() != SettingsPage::MAIN) uiSettingsOpenPage(uiSettingsParentPage());
            else                                               enterClear();
#endif
        }
        else {
            // Leaving RAWSCAN via the settings icon, same as BACK does
            // -- otherwise the raw scan (and the continuous detection
            // scan it's pausing) would just sit there indefinitely
            // while the user is off in Settings.
            if (onRawScanScreen()) engine.stopRawScan();
            // From the desk, Settings' BACK comes back to the desk, the way
            // the alert card's does. The gear drew on the desk from the day
            // desk mode shipped and this is the first time it did anything.
            if (state == AppState::DESK) s_backToDesk = true;
            // The main list, as from every other screen. The desk's own page
            // is the gear at the bottom left of the desk.
            enterSettings();
        }
    }

    // Long-press the middle of the title bar (between the settings and
    // BOTTOM centre now, not the title bar -- the bar is gone. A 1.5 second
    // hold on the middle of the button bar on CLEAR recalibrates touch. (Not on
    // LOG, where holding the button there turns page after page.)
    //
    // It lands on the LOG button, which is deliberate rather than awkward:
    // the DESK button beside it already carries a four second hold for the
    // outfit unlock, so this follows a gesture the same bar already has
    // instead of inventing one. LOG had no hold of its own.
    //
    // Still no confirmation panel. This is the way back when touch is
    // already too far out to hit a button, which is exactly when a CONFIRM
    // button would be the thing standing between you and a working screen.
    //
    // Honest trade against what it replaces: the old target was a 220x20
    // strip and this is a 96x20 button, so the escape hatch is less than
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
            // Swallow the rest of this gesture, or the finger coming off the
            // LOG button opens the log the moment calibration finishes. Same
            // whole-gesture swallow the dim-wake tap uses above.
            s_swallowTouch = true;
#if defined(TAB5)
            tab5ForgetScreen();
            runTab5ScreenCheck(true);
#else
            runTouchCalibration();
#endif
            enterClear();
        }
    } else {
        calHoldStart = 0;
    }

    FrameProf::lap(FrameProf::PRE);
#if defined(CARDPUTER_ADV)
    // The main scene on the EXT panel, whatever the built-in screen is
    // showing. This call is the one that advances him; the built-in screen's
    // own copy, when it is on the main screen too, is the same frame again.
    // On by the setting. One try at the panel's frame: a board that cannot
    // find 77 KB for it says so once and carries on with the one screen.
    {
        static bool tried = false;
        if (Settings::extScreen() && !s_extOk && !tried) { tried = true; extBegin(); }
        s_extOn = Settings::extScreen() && s_extOk;
        Theme::setStillBackdrop(s_extOn);
    }
    // POWER SAVER dims only the built-in screen. The XL mod's backlight is on
    // 5 V, so the big panel cannot go dark: it gets one black frame and no
    // more drawing or pushing until the screen wakes.
    const bool extRest = s_extOn && s_screenDimmed;
    {
        static bool rested = false;
        if (extRest && !rested) { frameExt.fillRect(0, 0, frameExt.width(), frameExt.height(), TFT_BLACK); extPush(); }
        rested = extRest;
    }
    const bool extHome  = s_extOn && state != AppState::BOOT;   // the built-in screen is the still home
    const bool extFrame = extHome && !extRest;
    // With him on the big screen the built-in one keeps the main screen's
    // tiles, menu and buttons but no scene (two moving pictures is more than
    // this chip pushes): the counts and the hotkeys instead, see
    // uiClearInfoOnly(). It was the settings list, which left no way home.
    if (extFrame) {
        uiClearTick(frameExt, now, engine, true, false);
        static bool odd = false;
        odd = !odd;
        if (odd) extPush();             // 46 ms a push: every other frame
#if SQW_DEVTOOLS
        if (g_devShotExt) { g_devShotExt = false; devShotDump(frameExt); }
#endif
    }
    // Switched off: one last picture, so the panel does not sit frozen on
    // whatever frame it had. Squachy, and how to bring him back.
    {
        static bool was = false;
        bool card = was && !s_extOn && s_extOk;
#if SQW_DEVTOOLS
        if (!s_extOn && s_extOk && g_devShotExt) card = true;
#endif
        was = s_extOn;
        if (card) {
            frameExt.fillRect(0, 0, frameExt.width(), frameExt.height(), Theme::BG);
            Squachy::drawWaving(frameExt, 160, 158, now, 2.0f, nullptr, false, 0, false);
            frameExt.setTextFont(1); frameExt.setTextWrap(false);
            frameExt.setTextSize(2);
            frameExt.setTextColor(Theme::AMBER, Theme::BG);
            const char* a = "EXT SCREEN OFF";
            frameExt.setCursor((320 - frameExt.textWidth(a)) / 2, 180); frameExt.print(a);
            frameExt.setTextColor(Theme::CYAN, Theme::BG);
            const char* b = "On home, press E";
            frameExt.setCursor((320 - frameExt.textWidth(b)) / 2, 204); frameExt.print(b);
            frameExt.setTextSize(1);
            frameExt.setTextColor(Theme::WHITE, Theme::BG);
            const char* c = "to bring Squachy back";
            frameExt.setCursor((320 - frameExt.textWidth(c)) / 2, 224); frameExt.print(c);
            extPush();
#if SQW_DEVTOOLS
            if (g_devShotExt) { g_devShotExt = false; devShotDump(frameExt); }
#endif
        }
    }
#endif
#if defined(BOOT_SIGNAL)
    if (s_showIntro && state != AppState::SIGNAL) showIntroEnd(now, false);   // left the show some other way
#endif
    Theme::pageEngine(frameBufferOk ? &engine : nullptr);     // what the pages' backdrop is drawn from
    const AppState drawnState = state;
    const uint32_t drawnAt    = transitionStart;
    switch (state) {
        case AppState::BOOT: {
            bool introOver = false;
#if defined(BOOT_SIGNAL)
            if (s_bootIntro) {
                static uint16_t frames = 0;
                // Into the frame, it draws on every pass: the loop pushes the
                // frame on every pass, and the async boards swap buffers each
                // time, so a pass without a draw shows the buffer before last.
                if (!s_introDirect || now - s_bootDrawn >= 33) {   // direct: up to ~30 frames a second
                    s_bootDrawn = now;
                    // `now` was read at the top of the loop; the replay can start after it
                    const uint32_t el = (int32_t)(now - bootStart) < 0 ? 0 : now - bootStart;
                    // The frame swaps buffers after every push on the async
                    // boards (T-Deck, C5s): draw into the current one.
                    if (!s_introDirect) UpdScreen::setFrameTarget(frameNow(), frame.width(), frame.height());
                    if (!UpdScreen::drawBoot(el)) introOver = true; else frames++;
                }
                bool tapped = false;
                if (touchJustDown && now - bootStart > 300) { introOver = tapped = true; lastTouch = now; }   // a tap skips it
                if (!introOver) break;
                Serial.printf("[boot] intro over at %lu ms, %u frames%s\n", (unsigned long)(now - bootStart), (unsigned)frames, tapped ? " (tapped)" : "");
                frames = 0;
                endBootIntro();
            } else
#endif
            {
#if defined(CYD35)
            if (frameBufferOk) {
                // Same two-pass half-height `frame` trick CLEAR uses --
                // reuses that same already-allocated sprite (see its
                // setup() comment) rather than needing a second
                // allocation, since BOOT/CLEAR/ALERT are never on
                // screen at the same time. uiBootTick() has no internal
                // per-call state to double-advance, so no advance flag
                // needed here unlike uiClearTick().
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
            }
            bool leave = introOver || uiBootDone(bootStart, crashCardWanted() ? 9000 : 3000);
            if (leave) {
                // First-ever boot only -- goes straight into the normal
                // onboarding overlay once this screen's own DONE button
                // reaches enterClear(), same as it always did before
                // this existed.
#if SQW_SD_SAVE
                // A store with no room comes first: nothing brought back would stay.
                if (!Security::locked() && ((s_askRoom = StoreRoom::wantAsk()) || SdSave::wantAsk())) {
                    state = AppState::SAVE_ASK; transitionStart = millis(); lastTouch = now;
                }
                else
#endif
                if (!Settings::colorChecked())    enterColorCheck(false);
                // Something newer is out: the window says so before the
                // board gets on with its day. Not over the first-boot
                // walkthrough, which has a screen of its own to finish.
                else if (!Security::locked() && OtaCore::popUpDue()) enterSysProps();
#if defined(SENSE_CYD_APP)
                // Switched off with HUMAN SENSING up: straight back to it.
                else if (Settings::sensing() && !Security::locked()) enterSensing();
#endif
                else if (Settings::signalWanted()) enterSignal();   // switched off on the show: back to it
                else if (Settings::deskWanted())  enterDesk();   // switched off on the desk: back to it
                else                              enterClear();
            }
            break;
        }
#if SQW_SD_SAVE
        case AppState::SAVE_ASK: {
            // An empty board, and a save on its card. Nothing is written over
            // until this is answered (sd_save.h).
            const Ask::Q& q = s_askRoom ? StoreRoom::question() : SdSave::question(false);
            drawTwoBand([&](TFT_eSPI& t, bool) { t.fillRect(0, 0, t.width(), t.height(), Theme::BG); Ask::draw(t, q); });
            const Ask::Tap a = touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS ? Ask::hit(tp.x, tp.y, true) : Ask::Tap::NONE;
            // Nobody there: a board that starts by itself in a car has to get on
            // with its job. Nothing is saved over, and the next start asks again.
            const bool alone = a == Ask::Tap::NONE && now - transitionStart > 90000;
            if (a == Ask::Tap::NONE && !alone) break;
            lastTouch = now;
            if (s_askRoom) {
                if (a == Ask::Tap::YES) makeRoomAndRestart();
                s_askRoom = false;
                transitionStart = millis();
                if (SdSave::wantAsk()) break;              // that question is still to come
            } else
            if (a == Ask::Tap::NO) loadSaveAndRestart();   // the lit one, BRING IT BACK
            if (alone) SdSave::done(); else SdSave::decline();
            if (!Settings::colorChecked()) enterColorCheck(false);
            else                           enterClear();
            break;
        }
#endif
#if SQW_GUIDE
        case AppState::GUIDE: {
            if (tp.valid) lastTouch = now;
            if (Guide::touch(tp.valid, tp.x, tp.y, now)) {
                const bool gone = !Guide::here();
                Guide::close();
                if (gone) Theme::showToast("FIELD GUIDE", "The SD card stopped answering", Theme::AMBER);
                goHome();
                break;
            }
#if SQW_PUSH_ASYNC
            s_frameKeep = Guide::tick(*canvas, now);         // it draws only what changes: the other frame needs that too
#else
            Guide::tick(*canvas, now);
#endif
            break;
        }
#endif
        case AppState::BINGO: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiBingoTick(t, now, engine, advance); });
            if (touchJustDown) {
                lastTouch = now;
                // OK goes back where the card was opened from: the Settings
                // list it sits on (as left), or home from anywhere else.
                if (uiBingoHitTest(*canvas, tp.x, tp.y, tft.width(), tft.height()) == BingoTap::BACK) {
                    if (s_settingsTrip) enterSettings();
                    else                goHome();
                }
            }
            break;
        }
        case AppState::CRYPTID_GUIDE: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiCryptidGuideDraw(t, now); });
            if (touchJustDown && now - lastTouch > TOUCH_DEBOUNCE_MS) {
                lastTouch = now;
                switch (uiCryptidGuideHit(*canvas, tp.x, tp.y)) {
                    case CryptidHit::BACK:  enterSettings(); break;
                    case CryptidHit::EQUIP: Squachy::equipMothman(); goHome(); break;
                    default: break;
                }
            }
            break;
        }
        case AppState::DEX: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiDexTick(t, now, engine, advance); });
            if (touchJustDown) {
                lastTouch = now;
                if (uiDexHitTest(*canvas, tp.x, tp.y, tft.width(), tft.height()) == DexTap::BACK) {
                    if (s_settingsTrip) enterSettings();   // as BINGO: back where it was opened
                    else                goHome();
                }
            }
            break;
        }
        case AppState::SYS_PROPS: {
            // A detection still takes the screen. The window can open on a
            // board nobody is watching -- a squad member's hello brings the
            // news -- so without this it held every alert back until somebody
            // happened to tap it.
            {
                const Detection* latest = freshCatch(now);
                if (latest &&
                    latest->conf >= Settings::minConfidence() && !IgnoreList::silenced(latest->mac) &&
                    alertMayInterrupt(*latest)) {
                    uiAlertSetRedacted(false);
                    enterAlert(*latest);
                    s_backToDesk = Settings::deskWanted();   // dismissed, back where the window was over
                    break;
                }
                if (takeWatch()) { enterWatchAlert(); break; }
            }
            // Nobody there: back to work, and it asks again at the next start.
            if ((int32_t)(now - transitionStart) > 60000) { goHome(); break; }
            drawTwoBand([&](TFT_eSPI& t, bool) { uiSysPropsTick(t, now); });
            if (touchJustDown) {
                switch (uiSysPropsTouch(*canvas, tp.x, tp.y)) {
                    case SysPropsHit::UPDATE_NOW:
                        // The same start the UPDATE screen's own WiFi button
                        // makes: the radio changes hands and the update screen
                        // carries it from there.
                        enterUpdate();
                        if (!beginWifiUpdate()) {
                            Theme::showToast("CAN'T START UPDATE", updateRefusedWhy(), Theme::AMBER);
                        } else s_updateYes = true;
                        break;
                    case SysPropsHit::CLOSE: OtaCore::popUpLater(); goHome(); break;
                    case SysPropsHit::NONE:  transitionStart = now; break;      // somebody is there
                }
                lastTouch = now;
            }
            break;
        }
        case AppState::CLEAR: {
            // A newer release heard of AFTER the intro: the window, now. The
            // intro only opens it for news that is already known when the
            // intro ends, and on a board whose boot check could not reach the
            // site the news comes later, in a squad member's hello -- which on
            // the bench landed a few seconds either side of that moment, so
            // the window came up on one boot and not the next. Once per
            // version: popUpDue() answers once, and a newer version
            // arms it again. Not over a visit's banter any more either: being
            // painted over by it is why this is a window at all.
            if (now - transitionStart > 1500 && OtaCore::popUpDue()) {
                enterSysProps();
                break;
            }
            if (now - transitionStart > 7000 && !Squachy::visiting()) {
                // Once a day, a hello with the date in it; on the days that
                // count, how long it has been.
                const char* dl = Squachy::takeDayLine();
                if (dl) Squachy::announce(dl);
            }
            // And the first-of-its-kind line, straight after the card.
            if (s_firstLine[0] && now - transitionStart > 1200) {
                Squachy::announce(s_firstLine);
                s_firstLine[0] = '\0';
            }
            // Checked before drawing so the celebration takes over on the
            // same frame it becomes due, rather than after one frame of
            // CLEAR flashing up behind it.
            if (maybeEnterOutfitUnlock()) break;
#if defined(CYD35)
            if (frameBufferOk) {
                // Two passes through the half-height `frame` sprite
                // instead of one direct-to-tft pass -- see the setup()
                // comment by its creation. advance=true only on the
                // first pass so Squachy/digital-rain state advances once
                // per logical frame even though this draws twice.
                int halfH = tft.height() / 2;
                uint32_t tBand = micros();
                // The rows each pass can actually paint. Drawing that lands
                // entirely outside them is declined a block at a time rather
                // than clipped a pixel at a time -- see draw_band.h.
                DrawBand::set(0, halfH);
                frame.setViewport(0, 0, tft.width(), tft.height(), true);
                uiClearTick(frame, now, engine, true, s_scanPickerOpen);
                s_bandUs[0] = micros() - tBand;
                pushFrame(0, 0);
                tBand = micros();
                DrawBand::set(halfH, tft.height());
                frame.setViewport(0, -halfH, tft.width(), tft.height(), true);
                uiClearTick(frame, now, engine, false, s_scanPickerOpen);
                s_bandUs[1] = micros() - tBand;
                pushFrame(0, halfH);
                DrawBand::all();
                frame.resetViewport();
            } else {
                // Fallback if a post-boot rotate ever failed to
                // reallocate `frame` (see loop()) -- same direct-to-tft
                // path this board already uses for every other screen.
                uiClearTick(tft, now, engine, true, s_scanPickerOpen);
            }
#elif defined(CARDPUTER_ADV)
            uiClearInfoOnly(extHome);
            uiClearTick(*canvas, now, engine, !extHome, s_scanPickerOpen);
            uiClearInfoOnly(false);
#else
            uiClearTick(*canvas, now, engine, true, s_scanPickerOpen);
#endif
            FrameProf::lap(FrameProf::CHROME);
            // Toasts on the main screen too. They were only drawn on LOG and
            // NEARBY, so SNOOZED and READ, both raised on the way here or while
            // here, went unseen.
            if (s_listenAt && now - s_listenAt < 5000)
                uiListenRow(*canvas, now, wifiHeardAt(), bleHeardAt(), Theme::computeButtonBar(tft.width(), tft.height()).y - 4);
            if (!s_scanPickerOpen) PoliceCard::strip(*canvas, now, false);
            Theme::drawToast(*canvas, now);
            // The clock is set and no zone was ever picked: the card, over
            // everything, until THIS IS RIGHT. A tap on it is the card's; a
            // tap beside it is the main screen's, so he can still be poked.
            if (uiZoneCardWanted()) {
                uiZoneCardDraw(*canvas, now);
                Squachy::newsTipLater();   // one question at a time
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
            } else if (December::cardWanted(now)) {
                // December's first day on: HOLIDAY MODE, KEEP IT or TURN OFF,
                // once a year (december.h). Taps beside it are the screen's.
                December::cardDraw(*canvas, now);
                Squachy::newsTipLater();
                if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                    const December::CardHit dh = December::cardHit(tp.x, tp.y, tft.width(), tft.height());
                    if (dh != December::CardHit::NONE) {
                        lastTouch = now;
                        if (dh != December::CardHit::CARD) December::cardAnswer(dh == December::CardHit::KEEP);
                        break;
                    }
                }
            }
#if CROWD_BENCH
            // The crowd benchmark (a test build): its numbers or its table go
            // over everything, a tap moves it on, and nothing else on this
            // screen -- alerts included -- interrupts it while it runs.
            if (CrowdBench::active()) {
                CrowdBench::drawOver(*canvas, now);
                if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                    lastTouch = now;
                    CrowdBench::tap();
                }
                break;
            }
#endif
            // Check for new detection — gated by the settings-menu
            // confidence filter (LOW_CONF/default = no filtering, every
            // match still interrupts with the ALERT screen).
            // A watched target coming back takes priority over a
            // routine signature-match alert -- it's not filtered by
            // the confidence setting either, since it isn't a
            // signature guess at all, it's the exact thing the user
            // explicitly asked to be told about.
            //
            // Neither one interrupts the first-boot walkthrough: a real
            // detection popping the full-screen ALERT (or watch-alert)
            // mid-explanation would cut Squachy off before he's done
            // introducing everything. The detection itself still gets
            // logged/counted as normal either way (that already
            // happened before this check runs) -- this only decides
            // whether it pops up over the tutorial. watchEvent()
            // is deliberately NOT called in that branch since it's
            // consumed on read; leaving it untouched means it stays
            // pending and still fires for real once onboarding ends.
            // Taken (and so consumed) before the chain: a catch that lands
            // during the walkthrough, or alongside a watch hit, is not held
            // back to pop up a moment later.
            const Detection* latest = freshCatch(now);
#if SQUACH_MESH
            if (MeshTutor::active()) Squachy::newsTipLater();   // one lesson at a time
#endif
            if ((Squachy::onboardingActive() && !Squachy::newsTipActive())
#if SQUACH_MESH
                || MeshTutor::active()     // same courtesy for the messages tutorial
#endif
               ) {
                // deliberately no-op
            } else if (takeWatch()) {
                enterWatchAlert();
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
                    uiAlertSetRedacted(false);
                    enterAlert(*latest);
                }
            }
            // First-boot walkthrough: tapping its bubble advances (or
            // ends) it. Checked before everything else below so it eats
            // the tap on a hit — but it only ever hits its own bubble,
            // never Squachy himself or the button bar, so pet-tap,
            // background-cycling and the buttons all keep working
            // normally throughout the walkthrough, same as any other
            // time on this screen. Both this and the pet-tap check are
            // skipped outright in "boring mode": uiClearTick() never
            // draws him there, so hitTest() would otherwise still be
            // checking against wherever he last stood before the mode
            // was turned on — a tap on empty background shouldn't pet
            // a mascot that isn't there.
            // Summoning the werewolf earns the WOLF PELT costume. Read
            // here rather than inside theme.cpp so the background
            // renderer stays unaware of the outfit system.
            if (Theme::consumeWerewolfSummon()) Squachy::unlockWolfPelt();
            if (Theme::consumeToasterCatch())   Squachy::unlockChromeWing();
            if (Theme::consumeToasterPetCatch()) Squachy::unlockToaster("You came for me? I knew you would. I wasn't scared.");
            if (Theme::consumeIglooKnock())     Squachy::unlockMeaty("Who's there? Oh. It's you. I'm comin' out.");
            if (Theme::consumeEyeCatch())       Squachy::unlockVoidEye();
            if (Theme::consumeLodgeKnock())     Squachy::unlockParka();
            if (Theme::consumeOwlReek())        Squachy::unlockShambler();
            if (Theme::consumeRedGlyph())       Squachy::unlockTh3();
            Theme::setOwlAsks(!Squachy::shamblerUnlocked());   // answered: he moves on
            Theme::setRedGlyph(!Squachy::th3Unlocked());       // and the rain stops sending it
            if (Theme::consumeSharkCatch())     Squachy::unlockShark();
            if (const uint8_t said = Theme::consumeXyzzy()) Squachy::magicWord(said);
    if (Theme::consumePetUnlock())      Squachy::unlockPet();

            bool boring = Settings::boringMode();
            ButtonId barBtn = tp.valid ? Theme::hitTestButtonBar(tp.x, tp.y, tft.width(), tft.height(),
                                                                 s_scanPickerOpen ? Theme::ButtonBarMode::SCAN_PICKER : Theme::ButtonBarMode::MAIN)
                                       : ButtonId::NONE;

            // Left/right 10% slivers of the screen (excluding the button
            // bar row itself, so its own leftmost/rightmost buttons still
            // win there) cycle the background one step. Edge-triggered on
            // touchJustDown rather than the TOUCH_DEBOUNCE_MS cooldown
            // below, so a held finger fires exactly once no matter how
            // long it stays down. This frees up tapping Squachy himself
            // for the gesture classifier instead of also nudging the
            // background, so he can be poked without changing the scene.
            const int edgeZoneW = tft.width() / 10;
            bool inEdgeZone = tp.valid && barBtn == ButtonId::NONE &&
                               (tp.x < edgeZoneW || tp.x >= tft.width() - edgeZoneW);

            // Squachy gesture state, tracked across frames from the
            // moment a touch lands on him until it releases. A quick tap
            // (released before SQ_HOLD_MS with negligible movement) reads
            // as PETTED -- the only one of the three that counts toward
            // the persisted pet-count/milestones. A stationary press held
            // past SQ_HOLD_MS reads as HELD. Movement past SQ_MOVE_PX
            // reads as PETTING (a drag/stroke) and keeps firing, throttled
            // internally by squachy.cpp, for as long as the stroke
            // continues.
            static bool     sqActive = false;
            static bool     sqHeld = false;
            static bool     sqPetting = false;
            static uint32_t sqStartMs = 0;
            static int      sqStartX = 0, sqStartY = 0;
            static int32_t  sqLastDx = 0;   // the stroke's reach so far, for the flick
            constexpr uint32_t SQ_HOLD_MS = 600;
            constexpr int32_t  SQ_MOVE_PX = 12;
            constexpr int32_t  SQ_MOVE_PX_SQ = SQ_MOVE_PX * SQ_MOVE_PX;

            // Hidden outfit-unlock gesture: hold the third button -- DESK
            // now, CLR when this was written -- (not tap it) for
            // CLR_UNLOCK_HOLD_MS. Same tracked-across-frames shape as
            // Squachy's own HELD/PETTED just below -- a touch that
            // starts on CLR is armed for that touch's whole lifetime,
            // so it can't also fire the normal "clear log" tap action
            // once the hold succeeds; released early, it still clears
            // the log exactly like a normal tap always has (see
            // touchJustUp below).
            static bool     clrHoldActive = false;
            static bool     barAim = false;               // a finger on SCAN or LOG (or the scan picker's three)
            static ButtonId barAimAt = ButtonId::NONE;
            static uint32_t barAimFrom = 0;
            static bool     clrHoldFired  = false;
            static uint32_t clrHoldStart  = 0;
            constexpr uint32_t CLR_UNLOCK_HOLD_MS = 4000;

            // CLASSIC only: long-press NEARBY to open the closest live
            // device. The headline sits on top of Squachy, so the same touch
            // is also tracked as a possible pet -- a quick tap still pets
            // him, a stroke still strokes him, and only a still press held
            // past the threshold becomes this instead.
            static bool     nbActive = false;
            static uint32_t nbStart  = 0;
            constexpr uint32_t NEARBY_HOLD_MS = 600;


            // Decide up front whether a brand-new touch lands on Squachy
            // -- this only updates gesture-tracking state, it doesn't by
            // itself claim the touch, so a miss still falls through to
            // the button-bar branch below instead of being swallowed.
            // (A touch that DOES land on him, or continues an already-
            // active gesture, still takes priority over the button bar
            // in the branch below -- Squachy is drawn well clear of the
            // button row, so the two never really compete in practice.)
            // A touch on C1iPPY is his, not Squachy's or the background's:
            // the whole gesture, from the press to the let-go, which is a
            // poke, a drop or a throw depending on what the finger did.
            // TERMINAL MODE: a touch that starts on one of its windows is
            // theirs, from the press to the let-go -- a drag scrolls the log,
            // a tap picks a row. The title bar and the buttons are outside
            // every window, so they work as they always have.
            if (boring && !s_scanPickerOpen && uiTerminalTouch(tp.x, tp.y, tp.valid, touchJustDown, now)) {
                lastTouch = now;
                // Its picked row asked for the device: its alert card, the
                // same one holding a LOG row opens, and back here when it
                // closes (asked for 2026-11-22; it used to be LOG's old
                // WATCH / HUNT panel).
                uint8_t want[6];
                if (uiTerminalTakeOpen(want)) {
                    for (uint8_t i = 0; i < engine.logCount(); i++) {
                        const Detection* d = engine.logAt(i);
                        if (!d || memcmp(d->mac, want, 6)) continue;
                        openCardFromLog(*d);
                        s_cardFromTerminal = true;
                        break;
                    }
                }
                break;
            }
            // The red eyes in the FIREFLIES treeline, and Mothman himself once
            // he is out: a tap on either is theirs. The chirp is the GPS-fix
            // pair of notes -- the same two pitches, and no new recipe to carry.
            if (state == AppState::CLEAR && touchJustDown && !boring && !s_scanPickerOpen &&
                now - lastTouch > TOUCH_DEBOUNCE_MS) {
                if (Theme::mothmanEyesTap(tp.x, tp.y, now)) {
                    Squachy::unlockMothman();
                    Sound::play(Sound::Id::WD_FIX);
                    lastTouch = now;
                    break;
                }
                if (Pet::mothmanTap(tp.x, tp.y, now) || Pet::vaporTap(tp.x, tp.y, now)) {
                    lastTouch = now;
                    break;
                }
            }
            static bool clipActive = false;
            // On the small boards neither he nor Squachy takes a tap: the
            // cursor never points at them (a knock on the case pokes them),
            // and their boxes reach down over the buttons on a 135-row
            // screen, where they took presses meant for DESK and SCAN.
#if defined(SQW_SMALL)
            if (false) {
#else
            if (touchJustDown && !boring && Pet::clippyHit(tp.x, tp.y)) {
#endif
                clipActive = true;
                Pet::clippyGrab(tp.x, tp.y, now);
                lastTouch = now;
                break;
            }
            if (clipActive) {
                if (tp.valid) Pet::clippyDrag(tp.x, tp.y, now);
                else { Pet::clippyRelease(now); clipActive = false; }
                lastTouch = now;
                break;
            }
            if (touchJustDown) {
#if defined(SQW_SMALL)
                sqActive = false;
#else
                sqActive = !boring && Squachy::hitTest(tp.x, tp.y);
#endif
                sqHeld = false;
                sqPetting = false;
                sqStartMs = now;
                sqStartX = tp.x;
                sqStartY = tp.y;
                sqLastDx = 0;
                barAim        = false;
                barAimFrom    = now;
                clrHoldActive = !s_scanPickerOpen && barBtn == ButtonId::CLR;
                clrHoldFired  = false;
                clrHoldStart  = now;
                nbActive = !s_scanPickerOpen && uiClearNearbyHit(tp.x, tp.y);
                nbStart  = now;
            }

            // Any tap at all ends the parade, and is consumed doing it --
            // checked ahead of everything else so a tap cannot both stop
            // the show and cycle a background or pet him on the way out.
            if (Squachy::showOffActive() && tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                Squachy::stopShowOff();
                lastTouch = now;
                sqActive  = false;
#if SQUACH_MESH
            } else if (MeshTutor::active() && tp.valid) {
                // The messages tutorial owns the screen while it runs: every
                // touch goes to it, so nobody pets Squachy, cycles the scene
                // or clears the log halfway through a sentence. The whole
                // gesture is claimed, and the CLR long-press disarmed with it.
                sqActive      = false;
                clrHoldActive = false;
                if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                    lastTouch = now;
                    if (MeshTutor::cardTap(tp.x, tp.y) == MeshTutor::Tap::SKIP) {
                        MeshTutor::stop();
                    } else if (MeshTutor::step() == MeshTutor::Step::TAP_ICON) {
                        // Only the bubble moves this step on: it is the one
                        // thing the step is teaching.
                        if (uiClearBubbleHit(tp.x, tp.y)) { MeshTutor::next(); enterMeshCompose(); }
                    } else if (MeshTutor::waitsForTap()) {
                        MeshTutor::next();
                    }
                }
#endif
            } else if (!boring && Squachy::onboardingActive() && tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                Squachy::onboardingTapAdvance(tp.x, tp.y)) {
                lastTouch = now;
#if SQUACH_MESH
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                       uiClearBubbleHit(tp.x, tp.y)) {
                // The message bubble. Ahead of the background and the edge
                // zones: it can sit over the right-hand one, and a tap on it
                // must never cycle the scene on the way to the message.
                lastTouch = now;
                sqActive  = false;
                enterMeshCompose();
#if SQUACH_LORA && (defined(TWATCH_S3) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                       twatchLoraBadgeHit(tp.x, tp.y)) {
                // The LORA pill: the landing page on the T-Deck, the chats on a watch.
                lastTouch = now;
                sqActive  = false;
                enterLoraHome();
#endif
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                       uiClearWatchPillHit(tp.x, tp.y)) {
                // The watch/hunt pill. With a watch set it opens the alert
                // screen, which names the target and carries REMOVE FROM WATCH
                // LIST -- the same screen a real sighting would have opened,
                // just asked for rather than waited for. With only a hunt it
                // opens HUNT MODE, whose STOP HUNT is the way out: the alert
                // screen knows nothing about hunts, and its REMOVE cleared the
                // watch and left the hunt running (2026-10-05).
                lastTouch = now;
                sqActive  = false;
                if (!engine.watching() &&
                    engine.huntKind()  != DetectionEngine::WatchKind::NONE) enterHunt();
                else                                                         enterWatchList();
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                       uiClearSquadHit(tp.x, tp.y)) {
                // The squad badge, ahead of the scene gestures for the same
                // reason as the bubble above.
                lastTouch = now;
                sqActive  = false;
                enterSquad();
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                       uiClearCrowdTap(tp.x, tp.y, now)) {
                // Asking one of the crowd who he is. Below the bubble and the
                // badge, which sit over the crowd and mean something more
                // specific; above the edge zones, so asking a stranger his
                // name cannot also change the background out from under him.
                lastTouch = now;
                sqActive  = false;
#endif
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS && !s_scanPickerOpen &&
                       uiClearCounterHit(tp.x, tp.y, s_tileColumn)) {
                // A counter tile: the closest device of that kind, by signal.
                // One you have not silenced if there is one, since that is the
                // one the tile is lit for.
                lastTouch = now;
                sqActive  = false;
                const Detection* best = nullptr;
                bool bestQuiet = true;
                for (uint8_t i = 0; i < engine.logCount(); i++) {
                    const Detection* d = engine.logAt(i);
                    if (!d || !d->active || !uiClearColumnHolds(s_tileColumn, d->type)) continue;
                    const bool quiet = IgnoreList::silenced(d->mac);
                    if (!best || (bestQuiet && !quiet) || (quiet == bestQuiet && d->rssi > best->rssi)) {
                        best = d; bestQuiet = quiet;
                    }
                }
                if (best) {
                    uiAlertSetRedacted(false);
                    enterAlert(*best);
                } else {
                    Theme::showToast("GONE", "It just left", Theme::CYAN);
                }
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                       uiClearEncounterTap(tp.x, tp.y, now)) {
                // A random encounter took it: the Lost Signal, the Elder's
                // photo, the free roll's die. Not also a pat for Squachy, who
                // may be standing over the die.
                lastTouch = now;
                sqActive  = false;
            } else if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                       Theme::backgroundTap(tp.x, tp.y, now)) {
                // Something tappable in the background itself claimed
                // this touch -- currently only the moon on the FIRE
                // scene. Checked BEFORE the edge zone below on purpose:
                // the moon sits high on the right, and while it has been
                // moved clear of the background-cycling sliver, ordering
                // it first means the egg cannot be broken by a later
                // change to either one.
                lastTouch = now;
            } else if (touchJustDown && inEdgeZone && !Settings::backgroundLocked() &&
                       (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                // The debounce check above matters more here than it
                // looks -- the title-bar SETTINGS icon lives in this
                // same left-edge zone, and tapping it to leave Settings
                // calls enterClear() earlier in this same loop()
                // iteration, before this switch runs. Without this
                // guard, the exact touch that just closed Settings fell
                // straight through into CLEAR's edge-zone gesture on
                // the very same frame and cycled the background right
                // as the screen appeared.
                lastTouch = now;
                if (AlleyMode::edgeTap(now)) {}   // ALLEY CAT: asked first, left on the second tap
                else if (tp.x < edgeZoneW) Settings::cyclePrevBackground();
                else                  Settings::cycleBackground();
            } else if (tp.valid && nbActive) {
                const int32_t dx = tp.x - sqStartX, dy = tp.y - sqStartY;
                // A much wider allowance than Squachy's pet stroke: a thumb
                // held still on a resistive panel wanders several pixels a
                // frame, and at the pet threshold every hold on a real board
                // was cancelled as a stroke and handed to him instead.
                constexpr int32_t NB_MOVE_PX_SQ = 24 * 24;
                if ((dx * dx + dy * dy) > NB_MOVE_PX_SQ) {
                    // A real stroke, not a press: Squachy gets it from here on.
                    nbActive = false;
                } else if ((now - nbStart) >= NEARBY_HOLD_MS) {
                    nbActive = false;
                    sqActive = false;
                    lastTouch = now;
                    // Closest means strongest signal, among devices that are
                    // live right now. RSSI is a guess at distance, not a
                    // measurement, which is why the card still shows the dBm.
                    const Detection* best = nullptr;
                    for (uint8_t i = 0; i < engine.logCount(); i++) {
                        const Detection* d = engine.logAt(i);
                        if (d && d->active && (!best || d->rssi > best->rssi)) best = d;
                    }
                    if (best) {
                        uiAlertSetRedacted(false);
                        enterAlert(*best);
                    } else {
                        Theme::showToast("NOTHING NEARBY", "It just left", Theme::CYAN);
                    }
                }
            } else if (!boring && tp.valid && sqActive) {
                int32_t dx = tp.x - sqStartX;
                int32_t dy = tp.y - sqStartY;
                // Moving BEFORE the hold threshold is a stroke; moving
                // after it is a carry. Latching sqPetting only while
                // !sqHeld is what keeps the two gestures apart -- without
                // that guard the first drag after a successful hold fell
                // straight back into petting, and he could never be
                // picked up at all.
                if (!sqHeld && (dx * dx + dy * dy) > SQ_MOVE_PX_SQ) sqPetting = true;
                sqLastDx = dx;
                if (sqHeld) {
                    Squachy::grabTo(tp.x, tp.y);
                } else if (sqPetting) {
                    Squachy::trigger(Squachy::Event::PETTING);
                } else if ((now - sqStartMs) >= SQ_HOLD_MS) {
                    sqHeld = true;
                    Squachy::trigger(Squachy::Event::HELD);
                }
            } else if (tp.valid && clrHoldActive) {
                if (!clrHoldFired && (now - clrHoldStart) >= CLR_UNLOCK_HOLD_MS) {
                    clrHoldFired = true;
                    Squachy::unlockAllOutfits();
                }
            } else if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                lastTouch = now;
                if (s_scanPickerOpen) {
                    // The bar's slots are relabeled [BLE][WIFI][BACK]
                    // right now (see the scanMenu arg on uiClearTick()
                    // above) -- same ButtonId::SCAN/LOG/CLR positions,
                    // different meaning while this is open.
                    barAim = barBtn != ButtonId::NONE;
                } else if (barBtn != ButtonId::NONE) barAim = true;
                else if (boring && tp.y >= 20 && !Settings::backgroundLocked()) {
                    // No Squachy to tap for this in boring mode — any tap
                    // on the main content area (below the title bar, not
                    // a real button, and not already claimed by an edge
                    // zone above) cycles the background instead, so it's
                    // still reachable without him.
                    Settings::cycleBackground();
                } else if (touchJustDown && barBtn == ButtonId::NONE && tp.y >= 20) {
                    s_listenAt = now ? now : 1;       // an empty bit of the scene: is it working?
                    Squachy::announce(random(0, 2) ? "Both ears on. Nothing gets past." : "Yep. Still listening. Both ears.");
                }
            }

            // Finalize the Squachy gesture on the exact frame the touch
            // releases, wherever the finger happens to end up (it can
            // slide off him mid-stroke and still release cleanly).
            if (touchJustUp && sqActive) {
                if (sqHeld) {
#if defined(SQW_SMALL)
                    // No finger to throw him with: a hold, let go, tosses him.
                    Squachy::toss(random(0, 2) ? 1 : -1);
#else
                    Squachy::release();     // drop him, or throw him if the finger was moving
#endif
                } else if (!sqPetting) {
                    Squachy::noteTapAt(sqStartX, sqStartY);
                    Squachy::trigger(Squachy::Event::PETTED);
                } else if ((now - sqStartMs) < 320 && (sqLastDx > 48 || sqLastDx < -48)) {
                    // A stroke that covered fifty pixels in under a third of a
                    // second is a flick, not a pet.
                    Squachy::flick(sqLastDx > 0 ? 1 : -1);
                }
                sqActive = false;
            }
            // Released before the hold threshold -- a normal tap on DESK.
            // Clearing the log moved to the LOG screen's own CLR, where the
            // thing being cleared is in front of you.
            // SCAN and LOG go when the finger lifts, as MODE always has: the one
            // under it is lit until then, and sliding off it changes your mind.
            if (barAim && tp.valid) { barAimAt = barBtn; lastTouch = now; }
            else if (barAim) {
                barAim = false;
                if (!touchJustUp || barAimFrom < transitionStart) barAimAt = ButtonId::NONE;
                if (s_scanPickerOpen) {
                    if (barAimAt != ButtonId::NONE) s_scanPickerOpen = false;
                    if (barAimAt == ButtonId::SCAN || barAimAt == ButtonId::LOG) enterRawScan(barAimAt == ButtonId::SCAN);
                } else if (barAimAt == ButtonId::LOG) { Squachy::trigger(Squachy::Event::LOG_OPENED); enterLog(); }
                else if (barAimAt == ButtonId::SCAN)  pressScan();
#if SQW_LORA_BUTTON
                else if (barAimAt == ButtonId::LORA)  { sqActive = false; enterLoraHome(); }
#endif
            }
            if (touchJustUp && clrHoldActive) {
                clrHoldActive = false;
                // Only a press that started on THIS screen. One that began
                // before an alert or the update window took over, and lifts
                // after it handed back, is not a tap on DESK.
                if (!clrHoldFired && clrHoldStart >= transitionStart) {
#if defined(STICKS3)
                    enterDesk();                       // FOB MODE: the StickS3 has no desk
#elif SQW_GRID
                    enterModes(Settings::serious() ? (Settings::seriousLog() ? GridMode::TERM : GridMode::SERIOUS)
                                                   : Settings::boringMode() ? GridMode::TERM : GridMode::HOME);
#else
                    // MODE: normal -> NEWSROOM -> TERMINAL MODE -> desk -> normal.
                    // The show's MODE chip takes the second step; the desk's
                    // own MODE button takes the last.
                    if (Settings::serious()) {              // SERIOUS MODE: summary -> live log -> desk -> summary
#if SQW_SERIOUS
                        const bool toDesk = Settings::seriousLog();
                        Settings::setSeriousLog(!toDesk);
                        if (toDesk) enterDesk();
#endif
                    }
                    else if (Settings::boringMode()) {
                        Settings::toggleBoringMode();
                        enterDesk();
                        if (state == AppState::DESK)
                            Theme::showToast("DESK MODE", Settings::serious() ? "MODE goes back" : "MODE again for Squachy", Theme::AMBER);
                    } else {
#if defined(SQW_STEPPING_STONE)
                        // No show on the old two-slot build: straight on to TERMINAL MODE.
                        Settings::toggleBoringMode();
                        Theme::showToast("TERMINAL MODE", "MODE again for desk", Theme::GREEN);
#else
                        enterSignal();
                        if (state == AppState::SIGNAL)
#if defined(CARDPUTER_ADV)
                            Theme::showToast("NEWSROOM", "ENTER: remote   ESC: leave", Theme::PINK);
#else
                            Theme::showToast("NEWSROOM", "MODE again for terminal", Theme::PINK);
#endif
#endif
                    }
#endif
                }
            }
            break;
        }
        case AppState::ALERT: {
            const char* alertInfoText = s_infoShowingPrimer ? DetectionInfo::rssiConfidencePrimer()
                                                              : DetectionInfo::explainFor(s_confirmType, s_confirmVendor, privName(s_confirmName), engine, s_confirmMac);
            // A card opened from LOG leads its INFO page with where it was seen.
            // Every one ends with the numbers the card itself puts into words.
            if (s_infoPending && !s_infoShowingPrimer) {
                // The remote's film list and this page are never up together:
                // they share a kilobyte. The text is made again every frame.
                size_t infoCap = 0; char* const infoFull = Theater::scratch(&infoCap);
                char mac[24]; Privacy::mac(mac, sizeof mac, s_alertMac);
                int rssi = lastAlertRssi; unsigned ch = 0;
                for (uint8_t i = 0; i < engine.logCount(); i++) {
                    const Detection* d = engine.logAt(i);
                    if (d && d->type == s_confirmType && !memcmp(d->mac, s_alertMac, 6)) { rssi = d->rssi; ch = d->channel; break; }
                }
                char tail[72];
                int n = snprintf(tail, sizeof tail, " THE NUMBERS: %s, %d dBm", mac, rssi);
                if (ch) snprintf(tail + n, sizeof tail - n, ", channel %u.", ch); else snprintf(tail + n, sizeof tail - n, ".");
                const bool where = s_alertByHand && s_alertSeenAt[0];
                snprintf(infoFull, infoCap, "%s%s%.*s%s", where ? s_alertSeenAt : "", where ? " " : "",
                         (int)(infoCap - sizeof tail - 80), alertInfoText, tail);
                alertInfoText = infoFull;
            }
            // No heading during the primer page -- it's about RSSI/
            // confidence in general, not any one detection type.
            const char* alertInfoTypeName = s_infoShowingPrimer ? nullptr
                                          : DetectionInfo::titleFor(s_confirmType, s_confirmVendor, privName(s_confirmName));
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
#if !defined(SQUACHSIM)
            // The skins' glass reads the 8-bit frame back; only when this frame
            // is the whole screen (the emulator reads pixels instead). buf(),
            // NOT getPointer(): the library's getPointer() returns the buffer
            // the sprite was first given, and the boards that push in the
            // background swap buffers every frame -- the glass, the dithered
            // desks and Aqua's shadow landed in the one already on its way to
            // the panel, every other frame, and flashed (T-Deck, 2026-11-21).
            uiAlertSetFrame((canvas == &frame && frame.created() && frame.getColorDepth() == 8 &&
                             frame.width() == tft.width() && frame.height() == tft.height())
                            ? frame.buf() : nullptr, frame.width(), frame.height());
#endif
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
            if (const Detection* f = freshCatch(now)) {
                if (f->conf >= Settings::minConfidence() && !IgnoreList::silenced(f->mac)) {
                    const bool watched = engine.isWatched(f->mac, true) || engine.isWatched(f->mac, false);
                    const bool must = MustHear::is(*f);
                    if (must && queuePlace(MustHear::rank(*f)) < 0) {
                        // Four of its kind are waiting already: still owed, so
                        // it is asked about again when one of them has had its card.
                    } else if (s_alertFromQueue && !watched && !must) {
                        holdCatch(*f);
                        s_runBusy = true;
                    } else if (alertMayInterrupt(*f)) {
                        if (!queueCatch(*f)) holdCatch(*f);
                        s_runBusy = true;
                    }
                }
            }

            // Locked: an alert is for looking at, not acting on. MORE INFO,
            // IGNORE and HUNT would all change the device without the PIN, so
            // any tap -- or the timeout -- goes back to the lock screen.
            if (Security::locked()) {
                if ((tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) ||
                    (now - alertStart) > alertStaysMs()) {
                    lastTouch = now;
                    enterClear();       // the lock screen, while locked
                }
                break;
            }
            // ALERT CARD's style browser: a made-up card, so no button does
            // anything to anyone. The arrows step through the styles (kept as
            // they go, the way OUTFIT keeps an outfit); a tap anywhere else
            // goes back to the page -- unless real catches queued meanwhile.
            // No timeout: it is a picker, not an alert.
            if (uiAlertPreviewing()) {
                if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                    lastTouch = now;
                    if (uiAlertPreviewArrow(tp.x, tp.y, tft.width(), tft.height())) alertStart = now;
                    else if (!nextQueued()) { enterSettings(); uiSettingsOpenPage(SettingsPage::ALERT_CARD); }
                }
                break;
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
#if SQW_RING
                } else if (uiAlertHitRing(tp.x, tp.y, tft.width(), tft.height())) {
                    // The card stays up while the tracker is asked to beep,
                    // and its timer starts again so it does not close
                    // mid-ring. The answer arrives as a toast (see loop()).
                    alertStart = now;
                    if (TagRing::busy()) {
                        Theme::showToast("RINGING...", "Still asking it", Theme::AMBER);
                    } else if (TagRing::start(engine, s_alertMac)) {
                        uiAlertSetRinging(true);
                        Theme::showToast("RINGING...", "Asking it to beep", Theme::AMBER);
                        Serial.println("[ring] from the alert");
                    } else {
                        Theme::showToast("CAN'T RING", "Bluetooth is busy", Theme::RED);
                    }
#endif
                } else if (uiAlertHitSayHi(tp.x, tp.y, tft.width(), tft.height())) {
                    enterSayHi();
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
                    // The skipped catches are all in the LOG; the pet still
                    // counts them.
                    for (uint8_t i = 0; i < s_queueN; i++) Pet::noteCatch((uint8_t)s_queue[i].type);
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
                    if (!s_alertByHand && !s_alertFromStrip) squachyCatch(lastAlertType, s_alertMac, lastAlertHits, lastAlertRssi, lastAlertConf);
                    s_alertByHand = false;
                    dropQueue();
                    enterHunt();
                } else {
                    leaveAlert();
                }
            } else if ((int32_t)(now - alertStart) > (int32_t)alertStaysMs() &&
                       !s_alertByHand) {
                leaveAlert();   // a card opened from LOG stays until it is closed
            }
            break;
        }
        case AppState::OUTFIT_UNLOCK: {
#if defined(CYD35)
            if (frameBufferOk) {
                // Same two-pass half-height `frame` trick the other
                // full-screen states use. This one draws Squachy, so
                // `advance` would matter -- except uiOutfitUnlockTick()
                // drives him through drawWaving(), which is a pure
                // function of `now` with no state to double-advance.
                int halfH = tft.height() / 2;
                frame.setViewport(0, 0, tft.width(), tft.height(), true);
                uiOutfitUnlockTick(frame, now, engine);
                pushFrame(0, 0);
                frame.setViewport(0, -halfH, tft.width(), tft.height(), true);
                uiOutfitUnlockTick(frame, now, engine);
                pushFrame(0, halfH);
                frame.resetViewport();
            } else {
                uiOutfitUnlockTick(tft, now, engine);
            }
#else
            uiOutfitUnlockTick(*canvas, now, engine);
#endif
            const bool timedOut = (now - outfitUnlockStart) > OUTFIT_UNLOCK_AUTO_MS;
            const bool tapped   = tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS &&
                                  uiOutfitUnlockDismissable(now);
            if (tapped || timedOut) {
                if (tapped) {
                    lastTouch = now;
                    // A tap means "got it" for all of them. With several
                    // earned at once (a stretch in SIGNAL MODE, which shows
                    // no cards, can bank a few) each tap used to open the
                    // next card on a fresh timer, which read as the card
                    // refusing to go. They are all still unlocked and in
                    // OUTFITS; the toast says how many more there were.
                    uint8_t idx, more = 0;
                    while (Squachy::consumeOutfitUnlock(idx)) more++;
                    if (Squachy::consumePetUnlockCard()) more++;
                    enterClear();
                    if (more) { char m[32]; snprintf(m, sizeof m, "+%u MORE UNLOCKED", (unsigned)more); Theme::showToast(m, "SEE OUTFITS", Theme::AMBER, 2500); }
                    break;
                }
                // Timed out: straight into the next one if two were earned at
                // once, rather than bouncing through CLEAR between them.
                if (!maybeEnterOutfitUnlock()) enterClear();
            }
            break;
        }
#if SQW_BATTERY
        case AppState::BATTERY_PAGE: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiBatteryTick(t, now); });
            if (!touchJustDown) break;
            const int hit = uiBatteryHit(tp.x, tp.y, tft.width(), tft.height());
            if (hit) lastTouch = now;
            if (hit == 1) enterSettings();
            else if (hit == 2) enterPower();
            break;
        }
#endif
        case AppState::SAY_HI: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiSayHiTick(t, now); });
            if (!touchJustDown || now - lastTouch <= TOUCH_DEBOUNCE_MS || now - transitionStart < 300) break;
            const SayHiHit hit = uiSayHiHit(tp.x, tp.y, tft.width(), tft.height());
            if (hit == SayHiHit::NONE) break;
            lastTouch = now;
            if (hit == SayHiHit::BACK)      leaveSayHi();
            else if (hit == SayHiHit::TYPE) enterAlertKeyboard(AlertTyping::SAY_HI, "SAY HI TO", SayHi::who(), SayHi::text(), SayHi::TEXT_MAX, false);
            else if (hit >= SayHiHit::LINE) sayHiNow(SayHi::line((uint8_t)((int)hit - (int)SayHiHit::LINE)));
            else                            uiSayHiTook(hit);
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
        case AppState::WATCH_ALERT: {
#if defined(CYD35)
            if (frameBufferOk) {
                // Same two-pass half-height `frame` trick CLEAR/BOOT/
                // ALERT use -- unlike plain uiAlertTick(), this one
                // does draw Squachy, so advance has to gate his state
                // mutation to exactly one of the two passes, same as
                // uiClearTick()/uiBootTick().
                int halfH = tft.height() / 2;
                frame.setViewport(0, 0, tft.width(), tft.height(), true);
                uiWatchAlertTick(frame, now, engine, true);
                pushFrame(0, 0);
                frame.setViewport(0, -halfH, tft.width(), tft.height(), true);
                uiWatchAlertTick(frame, now, engine, false);
                pushFrame(0, halfH);
                frame.resetViewport();
            } else {
                uiWatchAlertTick(tft, now, engine, true);
            }
#else
            uiWatchAlertTick(*canvas, now, engine, true);
#endif
            if (tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                lastTouch = now;
                // The button ends the watch; anywhere else just dismisses the
                // alert and leaves it running. Both land back on CLEAR.
                const bool remove = !Security::locked() && uiWatchAlertHitRemove(*canvas, tp.x, tp.y);
                const int focus = engine.watchFocus();
                if (remove && focus >= 0) {
                    WatchList::removeAt((uint8_t)focus);
                    Theme::showToast("UNWATCHED", nullptr, Theme::CYAN);
                }
                // Which of the two a tap was, and where it landed: a REMOVE
                // that reads as a plain close leaves the watch running, and
                // from the wrist the two look the same until it pops up again.
                Serial.printf("[watch] tap at %d,%d: %s\n", (int)tp.x, (int)tp.y,
                              remove ? "REMOVE, no longer watching" : "closed, still watching");
                enterClear();
            }
            // No timeout: the thing you asked to be told about is here, and
            // the alert stays until you have seen it and tapped. Something
            // serious still goes in front of it (see loop()), and a locked
            // board goes back to its lock screen by itself.
            else if (Security::locked() && now - watchAlertStart > 20000) enterClear();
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
                case LogTap::BACK: if (s_logFromRecap) enterRecap(now, s_recapDiary); else enterClear(); break;
                // CLR asks first. It sits where MODE sits on the home
                // screen, so a home-screen habit wiped the whole log in
                // one tap. First tap arms it (SURE?), a second within
                // LOG_CLEAR_ARM_MS clears.
                case LogTap::CLEAR:
                    if (s_logClearArmedAt) {
                        s_logClearArmedAt = 0;
                        engine.clearLog();
                        BlackBox::markCleared();   // or a restart brings it all back
                        PoliceCard::forget();      // cleared is not the same as gone
                        Theme::showToast("LOG CLEARED", "starting fresh", Theme::GREEN);
                        Squachy::trigger(Squachy::Event::LOG_CLEARED);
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
            const bool ser = Settings::serious();
            if (!s_rawScanOver) {
                s_scanBackAt = 0;
                const bool half = s_rawScanIsBle ? engine.rawBleScanDone() : engine.rawWifiScanDone();
                if (half && s_rawScanIsBle && !ser) {
                    s_rawScanIsBle = false;                // Bluetooth's turn is over: WiFi's
                    s_rawScanAt = now;
                    engine.startRawWifiScan();
                } else if (half || now - s_rawScanAt > 15000) {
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
            uiRawScanSetFoot(ser && (!done || backOn) ? Notice::stripH() + 2 : 0);
            const uint32_t leftMs = engine.rawScanLeftMs() + (s_rawScanIsBle && !ser ? 2500 : 0);
            drawTwoBand([&](TFT_eSPI& t, bool advance) {
                uiRawScanTick(t, now, engine, s_rawScanIsBle, done, leftMs, backOn, advance);
                const int nb = Theme::computeButtonBar(t.width(), t.height()).y - 4;
                if (!ser)        {}                        // its own footer says so
                else if (!done)  Notice::paused(t, nb, leftMs, s_rawScanIsBle ? 8000 : 2500);
                else if (backOn) Notice::strip(t, nb, "LISTENING AGAIN", "Sweep done. Alerts are back on.", Theme::GREEN);
                Theme::drawToast(t, now);
            });

            if (tp.valid) lastTouch = now;
            Detection d{};
            switch (uiRawScanTouch(engine, s_rawScanIsBle, tft.width(), tft.height(), tp.x, tp.y, tp.valid, touchJustDown, touchJustUp, now, d)) {
                case ScanTap::BACK:   engine.stopRawScan(); enterClear(); break;
                case ScanTap::SWITCH: enterRawScan(!s_rawScanIsBle); break;
                case ScanTap::AGAIN:  enterRawScan(true); break;
                // Its alert card, the one LOG and the terminal open: WATCH,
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
            static int  lastY = -1;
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
            // The scroll bar (ui_settings.h): the part the touch went down
            // on, where on the thumb it took hold, and when an arrow last
            // stepped, for the repeat while it is held.
            static uint8_t  barPart = 0;
            static int      barGrab = 0;
            static uint32_t barStepAt = 0;
            if (uiSettingsConfirmRow() != SettingsRow::NONE) {
                // Where the finger went DOWN, not where it came up: tp is not
                // reliable on the release edge, which is why the row hit test
                // below keeps its own start coordinates too.
                if (touchJustDown) { confirmDownX = tp.x; confirmDownY = tp.y; }
                if (touchJustUp) {
                    lastTouch = now;
                    const SettingsRow pending = uiSettingsConfirmRow();
                    const SettingsConfirmTap ct =
                        uiSettingsHitConfirm(confirmDownX, confirmDownY, tft.width(), tft.height());
                    if (ct == SettingsConfirmTap::CONFIRM) {
                        uiSettingsSetConfirm(SettingsRow::NONE);
                        if (pending == SettingsRow::CALIBRATE) {
#if defined(TAB5)
                            runTab5ScreenCheck(true);
#else
                            runTouchCalibration();
#endif
                            s_settingsTrip = true;   // back on the page CALIBRATE is on
                            enterSettings();
                        } else if (pending == SettingsRow::RESET_STATS) {
                            engine.resetLifetime();
                            Dex::reset();
                            Regulars::reset();
                            Theme::showToast("COUNTS AT ZERO", "Settings and the LOG are as they were", Theme::CYAN);
#if SQW_SD_SAVE
                        } else if (pending == SettingsRow::SD_LOAD) {
                            loadSaveAndRestart();
#endif
                        } else if (pending == SettingsRow::REPLAY_INTRO) {
                            Squachy::replayIntro();
                            enterClear();
                        } else if (pending == SettingsRow::RESTORE_DEFAULTS) {
                            uiSettingsRestoreDefaults();
                            // What lives outside Settings: the backlight, the
                            // radio's bands, and how the push colours a frame.
                            // The panel's colours stay as CHECK COLORS left them.
                            applyBrightness();
#if SQW_WIFI_5G
                            setWifi5Enabled(Settings::wifi5());
#endif
                            FramePush::relook(); FramePush::invalidate();
                            Theme::showToast("AS NEW", "Squad, WiFi, alerts and log kept", Theme::CYAN);
                        }
#if defined(ESP32) && !defined(TWATCH_S3)
                        else if (pending == SettingsRow::CHARGE_MODE) s_chargeWanted = true;
#endif
#if defined(SENSE_CYD_APP)
                        else if (pending == SettingsRow::SENSING) enterSensing();
#endif
#if SQW_SPECTRUM
                        else if (pending == SettingsRow::SPECTRUM) {
#if defined(TAB5)
                            // An older radio image cannot capture: offer the new one here, where it is wanted.
                            if (!Tab5Radio::specCapable()) {
                                Tab5Radio::offerSpecUpdate();
                                if (Tab5Radio::needsUpdate()) tab5RadioUpdatePrompt("SPECTRUM");
                                else Theme::showToast("SPECTRUM", "The radio is not running", Theme::AMBER);
                                FramePush::invalidate();
                                gestureActive = false;
                                break;
                            }
#endif
                            PANEL.fillRect(0, 0, tft.width(), tft.height(), Theme::BG);
                            PANEL.setTextFont(1);
                            PANEL.setTextSize(1);
                            PANEL.setTextColor(Theme::CYAN, Theme::BG);
                            PANEL.setCursor((tft.width() - PANEL.textWidth("TUNING IN...")) / 2, tft.height() / 2 - 4);
                            PANEL.print("TUNING IN...");
                            panelShow();
                            spectrumRestart(true);
                        }
#endif
#if SQW_WIGLE_UPLOAD
                        else if (pending == SettingsRow::WD_UPLOAD) {
                            if (WigleUp::start()) Theme::showToast("UPLOAD TO WIGLE", "Joining the saved WiFi", Theme::CYAN);
                            else Theme::showToast("UPLOAD TO WIGLE", WigleUp::failText(), Theme::AMBER);
                        }
#endif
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
#if SQW_GRID
            // Buttons, a page at a time: what the tap was is the page's to say.
            SettingsRow gridRow = SettingsRow::NONE;
            {
                if (!cardPress(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
                bool out = false;
                gridRow = uiSettingsGridTap(*canvas, gestureStartX, gestureStartY, out);
                if (out) { enterClear(); gestureActive = false; break; }
                const GridMode m = uiSettingsGridModeTaken();
                if (m != GridMode::NONE) { goMode(m, now); gestureActive = false; break; }
                const SettingsRow chose = uiSettingsGridChose();
#if SQW_SOUND_ROWS
                // A sound setting is heard as it is picked.
                if (chose == SettingsRow::SOUND_SET || (chose == SettingsRow::SOUND_MODE && Settings::soundMode() == 1)) Sound::sampleEvent(SoundKit::EV_TRACKER);
                else if (chose == SettingsRow::SOUND_MODE && Settings::soundMode() == 2) Sound::sampleEvent(SoundKit::EV_MSG);
#else
                (void)chose;
#endif
                if (gridRow == SettingsRow::NONE) { gestureActive = false; break; }
            }
#else
            if (touchJustDown) {
                gestureActive = true;
                gestureMoved  = false;
                gestureStartX = tp.x;
                gestureStartY = tp.y;
                lastY = tp.y;
                gestureDownMs = now;
                // On the bar: an arrow steps at once, the track brings the
                // thumb to the finger. Nothing on the bar is a row tap.
                barPart = uiSettingsBarPart(*canvas, tp.x, tp.y, tft.width(), tft.height());
                if (barPart == 1 || barPart == 2) {
                    uiSettingsScroll(barPart == 1 ? -1 : 1);
                    barStepAt = now;
                } else if (barPart == 3) {
                    barGrab = uiSettingsBarGrab(*canvas, tp.y, tft.width(), tft.height());
                    uiSettingsBarDrag(*canvas, tp.y, barGrab, tft.width(), tft.height());
                }
                uiSettingsBarHeld(barPart);
            }
            if (tp.valid && gestureActive && barPart) {
                lastTouch = now;
                if (barPart == 3) {
                    uiSettingsBarDrag(*canvas, tp.y, barGrab, tft.width(), tft.height());
                } else if (now - gestureDownMs > 400 && now - barStepAt >= 110) {
                    // Held: a row every 110 ms after the first 400.
                    uiSettingsScroll(barPart == 1 ? -1 : 1);
                    barStepAt = now;
                }
            } else if (tp.valid && gestureActive) {
                int dy = tp.y - lastY;
                if (abs(dy) > 10) {
                    gestureMoved = true;
                    uiSettingsScroll(dy > 0 ? -1 : 1);
                    lastY = tp.y;
                }
                // The row under a resting finger tints; a drag is not a press.
                if (gestureMoved) { uiSettingsRelease(now); uiSettingsPeek(SettingsRow::NONE, 0); }
                else {
                    uiSettingsPress(gestureStartY);
                    // Past a tap's length it is not going to do anything, so
                    // it says what the row does until it lifts or scrolls.
                    if (now - gestureDownMs > TAP_MAX_MS && !uiSettingsPeeking())
                        uiSettingsPeek(uiSettingsHitTest(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height()), gestureStartY);
                }
            }
            if (!tp.valid) { uiSettingsRelease(now); uiSettingsPeek(SettingsRow::NONE, 0); }
            if (touchJustUp && barPart) {
                barPart = 0;
                uiSettingsBarHeld(0);
                gestureActive = false;
                break;
            }
#endif
            if (touchJustUp && gestureActive) {
                if (!gestureMoved && now - gestureDownMs > TAP_MAX_MS) {
                    gestureActive = false;
                    break;
                }
                if (!gestureMoved) {
                    lastTouch = now;
#if SQW_GRID
                    const SettingsRow row = gridRow;
#else
                    // The pinned strip along the bottom: up a level from a
                    // sub-page, out of Settings from the main list. Reachable
                    // from anywhere in the list, which is the point of it.
                    // OK on the DESK MODE page: out, to the desk if that is
                    // where Settings was opened from (enterClear() honours
                    // that), otherwise the main screen.
                    if (uiSettingsTapPinnedOk(gestureStartX, gestureStartY, tft.width(), tft.height())) {
                        enterClear();
                        gestureActive = false;
                        break;
                    }
                    if (uiSettingsTapPinnedBack(*canvas, gestureStartX, gestureStartY,
                                                 tft.width(), tft.height())) {
                        if (uiSettingsCurrentPage() != SettingsPage::MAIN)
                            uiSettingsOpenPage(uiSettingsParentPage());
                        else
                            enterClear();
                        gestureActive = false;
                        break;
                    }
                    SettingsRow row = uiSettingsHitTest(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height());
                    // A tap on a group's strip folds its card, or opens it, or
                    // (on the chip) resets it. Folding was here once before and
                    // went, because a plain heading gave no sign it would
                    // move; the strip now wears an arrow that says which way,
                    // and the first fold says what happened.
                    if (row == SettingsRow::NONE) {
                        if (uiSettingsHeaderTap(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height()))
                            lastTouch = now;
                        gestureActive = false;
                        break;
                    }
#endif
                    uiSettingsNoteChanged(row, now);
                    // Switched off by a mode: say so, rather than doing nothing
                    // and reading as a broken row.
                    if (uiSettingsRowIsOff(row)) {
                        Theme::showToast("TERMINAL MODE IS ON", nullptr, Theme::CYAN);
                        gestureActive = false;
                        break;
                    }
#if SQW_SOUND_ROWS
                    // PICK EACH SOUND: a tap picks the next one and plays it.
                    if (row >= SettingsRow::SOUND_EV0 && row <= SettingsRow::SOUND_EV_LAST) {
                        const uint8_t ev = (uint8_t)((uint8_t)row - (uint8_t)SettingsRow::SOUND_EV0);
                        Settings::cycleSoundPick(ev);
                        Sound::sampleEvent(ev);
                        gestureActive = false;
                        break;
                    }
#endif
                    switch (row) {
                        case SettingsRow::SYSTEM:
                            uiSettingsOpenPage(SettingsPage::SYSTEM);
                            break;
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
                        case SettingsRow::BIG_BUTTONS: Settings::toggleBigButtons(); break;
                        case SettingsRow::BUTTON_LOOK: Settings::cycleButtonLook(); break;
                        case SettingsRow::THEME:      Settings::cyclePalette(); break;
                        case SettingsRow::BACKGROUND: Settings::cycleBackground(); break;
                        case SettingsRow::BACKGROUND_LOCK: Settings::toggleBackgroundLocked(); break;
                        case SettingsRow::UPDATE_CHECK:    Settings::toggleUpdateCheck();     break;
                        case SettingsRow::NEWS_FEED:       Settings::toggleNewsFeed();        break;
#if SQW_SD_SAVE
                        case SettingsRow::SD_SAVE:         Settings::toggleSdSave();          break;
                        case SettingsRow::SD_LOAD:
                            if (SdSave::look()) uiSettingsSetConfirm(row);
                            else settingsSay("NO OTHER SAVE", "The card has what the board has", 3000);
                            break;
#endif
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
                        case SettingsRow::ROTATION_LOCK: Settings::toggleRotationLock(); break;
                        case SettingsRow::BRIGHTNESS: {
                            // Only the row's - and + buttons move it; a tap on
                            // the label or the number does nothing.
                            const int d = uiSettingsStepHit(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height());
                            if (d) { Settings::adjustBrightness((int8_t)(d * 16)); applyBrightness(); }
                            break;
                        }
                        case SettingsRow::CONFIDENCE: Settings::cycleMinConfidence(); break;
                        case SettingsRow::AUTO_QUIET:  Settings::cycleAutoQuiet(); break;
#if defined(CROWPANEL7)
                        case SettingsRow::BUZZER:
                            // Switching it ON plays the chirp once, the job the
                            // light's TEST row does: the owner hears what they
                            // signed up for before a camera does. OFF is silent.
                            Settings::toggleBuzzer();
                            if (Settings::buzzerOn()) CrowBuzzer::chirp(BUZZ_CHIRP_MS);
                            break;
#endif
#if SQW_SOUND_ROWS
                        case SettingsRow::SOUND:      uiSettingsOpenPage(SettingsPage::SOUND); break;
                        case SettingsRow::SOUND_EACH: uiSettingsOpenPage(SettingsPage::SOUND_EACH); break;
                        case SettingsRow::SOUND_MODE:
                            // Each level plays something it unlocks: ALERTS a
                            // tracker, ALL the message chime. OFF is silent, so
                            // the tap never sounds like a test that passed while
                            // sound is actually off.
                            Settings::cycleSoundMode();
                            if (Settings::soundMode() == 1) Sound::sampleEvent(SoundKit::EV_TRACKER);
                            else if (Settings::soundMode() == 2) Sound::sampleEvent(SoundKit::EV_MSG);
                            break;
                        case SettingsRow::SOUND_SET:
                            Settings::cycleSoundSet();
                            Sound::sampleEvent(SoundKit::EV_TRACKER);
                            break;
                        case SettingsRow::SOUND_OFTEN:
                            Settings::cycleSoundOften();
                            Theme::showToast(Settings::soundOftenName(),
                                             Settings::soundOften() == SoundKit::CALM ? "Each kind once, then it rests"
                                             : Settings::soundOften() == SoundKit::RARE ? "Only the serious ones" : "Every new device",
                                             Theme::CYAN);
                            break;
                        case SettingsRow::SHOW_SOUND:   ShowMem::setSound(!ShowMem::sound()); break;
                        case SettingsRow::SHOW_BUMPERS: Settings::toggleBumperSound(); break;
                        case SettingsRow::SHOW_VOLUME: {
                            const int d = uiSettingsStepHit(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height());
                            if (d) Settings::adjustShowVolume((int8_t)(d * 5));
                            break;
                        }
                        case SettingsRow::SOUND_VOLUME: {
#if defined(E32R28T)
                            const int step = 25;   // DAC cosine generator: four audible levels.
#else
                            const int step = 5;
#endif
                            const int d = uiSettingsStepHit(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height());
                            if (d) { Settings::adjustSoundVolume((int8_t)(d * step)); Sound::sampleEvent(SoundKit::EV_TRACKER); }
                            break;
                        }
#endif
#if SQW_WIFI_5G
                        case SettingsRow::WIFI_BANDS:
                            Settings::setWifi5(!Settings::wifi5());
                            setWifi5Enabled(Settings::wifi5());   // from the next sweep
                            break;
#endif
                        case SettingsRow::DETECTION_FILTER: enterDetFilter(); break;
                        case SettingsRow::POWER_SAVER: enterPower(); break;
#if defined(SENSE_CYD_APP)
                        case SettingsRow::SENSING: uiSettingsSetConfirm(row); break;    // says detection stops, first
#endif
#if SQW_SPECTRUM
                        case SettingsRow::SPECTRUM: uiSettingsSetConfirm(row); break;   // says detection stops, first
#endif
                        case SettingsRow::EXT_SCREEN:
                            Settings::toggleExtScreen();
                            Theme::showToast(Settings::extScreen() ? "EXT SCREEN ON" : "EXT SCREEN OFF",
                                             Settings::extScreen() ? "Squachy is on the big one" : nullptr, Theme::CYAN);
                            break;
                        case SettingsRow::PRIVACY:
                            Settings::togglePrivacyMode();
                            Theme::showToast(Settings::privacyMode() ? "PRIVACY MODE ON" : "PRIVACY MODE OFF",
                                             Settings::privacyMode() ? "Addresses and names are hidden" : nullptr, Theme::CYAN);
                            break;
#if defined(ESP32) && !defined(TWATCH_S3)
                        case SettingsRow::CHARGE_MODE: uiSettingsSetConfirm(row); break;   // asks first
                        case SettingsRow::LAST_RUN: break;   // a reading, not a switch
#if SQW_BATTERY
                        case SettingsRow::BOARD_BATTERY: enterBattery(); break;
#endif
#endif
#if defined(TWATCH_S3)
                        case SettingsRow::WATCH_RADIO: Settings::cycleRadioDuty(); break;
                        case SettingsRow::WATCH_LISTEN: Settings::cycleBleListen(); break;
                        case SettingsRow::WATCH_IDLE_CPU: Settings::cycleIdleCpu(); applyCpuClock(); break;
                        case SettingsRow::WATCH_BATTERY: enterBattery(); break;
                        case SettingsRow::WATCH_TEMP: break;   // a reading, not a switch
                        case SettingsRow::WATCH_SETTINGS: uiSettingsOpenPage(SettingsPage::WATCH); break;
                        case SettingsRow::WATCH_QUIET_TAGS:
                            Settings::toggleQuietTrackers();
                            Theme::showToast("TAGS + RINGS", Settings::quietTrackers() ? "Logged, no wake or buzz" : "Alert like the rest",
                                             Theme::CYAN);
                            break;
                        case SettingsRow::WATCH_WARDRIVE:
                            // Through the console's own path, so the row and
                            // WARDRIVE ON/OFF can never disagree about what
                            // switching it does (the GPS goes with it).
                            g_consoleGps = Wardrive::enabled() ? 6 : 5;
                            Theme::showToast(Wardrive::enabled() ? "WARDRIVE OFF" : "WARDRIVE ON",
                                             Wardrive::enabled() ? nullptr : "Logging once the GPS has a fix",
                                             Theme::CYAN);
                            break;
                        case SettingsRow::WATCH_BUZZ:
                            // OFF, HIGH, MED, LOW. Each level plays the alert
                            // pattern once, so the choice is made by feel; OFF
                            // stays silent, so the tap never feels like a test
                            // that passed while alerts are actually off.
                            Settings::cycleBuzz();
                            if (Settings::buzz()) {
                                drvWrite(0x01, 0x00);
                                twatchHapticApply();
                                twatchBuzz(Buzz::SAMPLE);
                            }
                            Serial.printf("[buzz] %s\n", Settings::buzzModeName());
                            break;
#endif
                        // The LoRa rows, the watch's and the T-Deck's: outside the
                        // watch-only block above, where the T-Deck's taps went nowhere (2026-10-13).
#if SQUACH_LORA
                        case SettingsRow::WATCH_LORA:
                            Settings::cycleLoraListen();
                            Lora::applyListen(Settings::loraListen());
                            Theme::showToast("LORA", Settings::loraListenName(), Theme::CYAN);
                            break;
                        case SettingsRow::WATCH_LORA_CHATS: enterLoraChat(); break;
                        case SettingsRow::LORA_TX:
                            Settings::cycleLoraTx();
                            Theme::showToast("LORA TX", Settings::loraTxName(), Theme::CYAN);
                            break;
#endif
#if defined(CYD_GPS)
                        case SettingsRow::WATCH_WARDRIVE:
                            // Through the console's path, as on the watch.
                            g_consoleGps = Wardrive::enabled() ? 6 : 5;
                            Theme::showToast(Wardrive::enabled() ? "WARDRIVE OFF" : "WARDRIVE ON",
                                             Wardrive::enabled() ? nullptr
#if !defined(WD_FLASH)   // the T-Deck and the Wio keep it in flash
                                                 : !engine.sd().ready() ? "Needs an SD card"
#endif
                                                 : "Logging once the GPS has a fix",
                                             Theme::CYAN);
                            break;
#if defined(CARDPUTER_ADV)
                        case SettingsRow::WARDRIVE_SOUND:
                            Wardrive::toggleSound();
                            if (Wardrive::soundOn()) Sound::play(Sound::Id::WD_FIX, true);
                            Theme::showToast(Wardrive::soundOn() ? "WARDRIVE SOUND ON" : "WARDRIVE SOUND OFF",
                                             Wardrive::soundOn() ? "Beeps on fix and loss, ticks for new rows" : nullptr,
                                             Theme::CYAN);
                            break;
#endif
#endif
#if SQUACH_MESH
                        case SettingsRow::JOURNAL: uiSettingsOpenPage(SettingsPage::JOURNAL); break;
                        case SettingsRow::ENCOUNTERS:
                            Encounters::cycleLevel();
                            Theme::showToast("ENCOUNTERS", Encounters::level() == 0 ? "No more visitors" :
                                             Encounters::level() == 1 ? "About one every 1 3/4 h on screen" :
                                             Encounters::level() == 2 ? "About one an hour and a quarter" : "About one every 50 min",
                                             Theme::AMBER);
                            break;
                        case SettingsRow::FREE_ROLL:
                            // Back to the main screen, where it is thrown.
                            if (Settings::boringMode()) Theme::showToast("FREE ROLL", "Not in TERMINAL MODE", Theme::AMBER);
                            else if (uiClearFreeRoll()) enterClear();
                            else                        freeRollToast();
                            break;
                        case SettingsRow::JOURNAL_0: case SettingsRow::JOURNAL_1: case SettingsRow::JOURNAL_2:
                        case SettingsRow::JOURNAL_3: case SettingsRow::JOURNAL_4: case SettingsRow::JOURNAL_5:
                        case SettingsRow::JOURNAL_6: case SettingsRow::JOURNAL_7: case SettingsRow::JOURNAL_8:
                        case SettingsRow::JOURNAL_9: break;
#endif
#if defined(CYD_GPS) || defined(TWATCH_S3)
                        // The WARDRIVE page.
                        case SettingsRow::WARDRIVE_PAGE: uiSettingsOpenPage(SettingsPage::WARDRIVE); break;
                        case SettingsRow::WD_GPS: case SettingsRow::WD_COUNT: case SettingsRow::WD_KEPT: break;   // readings
#if SQW_WIGLE_UPLOAD
                        case SettingsRow::WD_UPLOAD:
                            // Stopping is instant; starting asks first.
                            if (WigleUp::busy()) { WigleUp::cancel(); Theme::showToast("UPLOAD", "Stopping", Theme::AMBER); }
                            else uiSettingsSetConfirm(row);
                            break;
                        case SettingsRow::WD_AUTO:
                            WigleUp::toggleAuto();
                            Theme::showToast("AUTO UPLOAD", WigleUp::autoOn() ? "On the charger, over a saved WiFi" : "Off", Theme::CYAN);
                            break;
                        case SettingsRow::WD_KEY:
                            Theme::showToast("WIGLE KEY", WigleUp::hasKey() ? "Change it at squachwatch.com" : "Set it at squachwatch.com, over USB",
                                             Theme::CYAN);
                            break;
                        case SettingsRow::WD_LAST: break;
#else
                        case SettingsRow::WD_WEB:
#if defined(CYD_GPS) && !defined(WD_FLASH)
                            Theme::showToast("UPLOAD TO WIGLE", "Put the card in a computer", Theme::CYAN);
#else
                            Theme::showToast("UPLOAD TO WIGLE", "Plug in at squachwatch.com", Theme::CYAN);
#endif
                            break;
#endif
#endif
                        case SettingsRow::STATUS_LIGHT: enterLight(); break;
                        case SettingsRow::SECURITY:    enterSecurity(); break;
                        case SettingsRow::IGNORED_DEVICES:  enterIgnoreList(); break;
                        case SettingsRow::MY_ALERTS:        enterMyAlerts(); break;
                        case SettingsRow::DAILY_RECAP:      DailyRecap::cycleHour(); break;
#if SQUACH_MESH
                        case SettingsRow::SQUACHMESH:
                            // Asked once. After that the row opens the menu
                            // directly -- re-consenting on every visit trains
                            // people to dismiss the thing without reading it,
                            // which is worse than not asking.
                            // (The button boards read it a page at a time.)
                            if (Settings::meshConsent()) enterMeshMenu();
                            else                        enterMeshWarn();
                            break;
#endif
                        // These ask first -- see the confirm panel over in
                        // ui_settings. A row earns one when tapping it a
                        // second time does not put things back: calibration
                        // overwrites the calibration you are using, reset
                        // zeroes a count that most of the outfits are gated
                        // on, and the intro takes the screen over.
                        case SettingsRow::CALIBRATE:
                        case SettingsRow::RESET_STATS:
                        case SettingsRow::RESTORE_DEFAULTS:
                        case SettingsRow::REPLAY_INTRO:
                            uiSettingsSetConfirm(row);
                            break;
#if SQW_SERIOUS
                        case SettingsRow::SERIOUS:
                        case SettingsRow::SERIOUS_LOOK:
                            if (row == SettingsRow::SERIOUS) Settings::setSerious(!Settings::serious()); else Settings::stepSeriousLook();
                            FramePush::relook(); FramePush::invalidate();
                            if (row == SettingsRow::SERIOUS && Settings::serious() && !Settings::seriousToured()) {
                                s_seriousTour = true; state = AppState::SERIOUS_ASK; transitionStart = millis(); lastTouch = now;
                            }
                            break;
#endif
#if SQW_SERIOUS
                        case SettingsRow::SERIOUS_HOME: Settings::setSeriousLog(!Settings::seriousLog()); break;
#endif
                        case SettingsRow::SHOW_ALL: uiSettingsToggleShowAll(); break;
                        case SettingsRow::BORING_MODE:
                            // No panel either way. It had one on the way in
                            // when this was BORING MODE, a blank screen worth
                            // stopping for; TERMINAL MODE is a dashboard people
                            // pick on purpose, its row stays where it was, and
                            // the same tap puts Squachy back.
                            Settings::toggleBoringMode();
                            break;
#if defined(STICKS3)
                        case SettingsRow::NEWSROOM:
                            enterSignal();
                            if (state == AppState::SIGNAL)
                                Theme::showToast("NEWSROOM", "FRONT: remote   SIDE: leave", Theme::PINK);
                            break;
#endif
                        case SettingsRow::CHECK_COLORS: enterColorCheck(true); break;
                        case SettingsRow::DIAGNOSTICS:  enterDiagnostics(); break;
                        case SettingsRow::WIFI_NETWORKS: enterWifiNets(); break;
#if SQW_LOG_SHARE
                        case SettingsRow::SHARE_LOGS:   enterLogShare(); break;
#endif
                        case SettingsRow::DESK_MODE:    uiSettingsOpenPage(SettingsPage::DESK); break;
                        case SettingsRow::DESK_OPEN:
                            // Settings' BACK from the desk comes back to it;
                            // having just been sent there, that is not a
                            // detour anybody wants on the way out.
                            s_backToDesk = false;
                            enterDesk();
                            break;
                        case SettingsRow::DESK_BACKGROUND:
                            if (gestureStartX < tft.width() / 2) Settings::cyclePrevDeskBackground();
                            else                                 Settings::cycleDeskBackground();
                            break;
                        case SettingsRow::CLOCK_FONT:     Settings::cycleClockFont();     break;
                        case SettingsRow::CLOCK_SIZE:     Settings::cycleClockSize();     break;
                        case SettingsRow::CLOCK_BACKDROP: Settings::cycleClockBackdrop(); break;
                        case SettingsRow::CLOCK_FORMAT:  Settings::toggleClock24Hour();   break;
                        case SettingsRow::DESK_ALERT:    Settings::cycleDeskAlert();      break;
#if SQUACH_MESH
                        case SettingsRow::DESK_SQUAD:   Settings::toggleDeskSquad();     break;
                        case SettingsRow::DESK_CROWD:   Settings::cycleDeskCrowd();      break;
                        case SettingsRow::DESK_VISIT:   Settings::toggleDeskFullVisit(); break;
#endif
                        case SettingsRow::UPDATE_FIRMWARE: enterUpdate(); break;
                        case SettingsRow::SHOW_OFF:
                            Squachy::startShowOff();
                            enterClear();
                            break;
                        case SettingsRow::SHADES_COLOR: Squachy::cycleShadesColor(); break;
                        case SettingsRow::SQUACHY_SIZE: Settings::cycleSquachySize(); break;
                        case SettingsRow::OUTFIT:
                        case SettingsRow::PET:
                            if (Squachy::jailed()) {
                                const uint32_t left = (Squachy::jailLeftMs() + 999) / 1000;
                                char b[24];
                                snprintf(b, sizeof(b), "%u:%02u left. Behave.", (unsigned)(left / 60), (unsigned)(left % 60));
                                Theme::showToast("SERVING TIME", b, Theme::AMBER, 2500);
                            } else if (row == SettingsRow::OUTFIT) enterOutfit();
                            else Squachy::cyclePet();
                            break;
                        case SettingsRow::BANTER:       Settings::cycleBanter(); break;
                        case SettingsRow::TEXT_SPEED:   Settings::cycleTextSpeed(); break;
                        case SettingsRow::VIEW_DIARY:   enterDiary(); break;
                        case SettingsRow::BINGO:        enterBingo(); break;
                        case SettingsRow::DEX:          enterDex(); break;
                        case SettingsRow::CRYPTID_GUIDE:
                            state = AppState::CRYPTID_GUIDE;
                            transitionStart = now;
                            lastTouch = now;
                            break;
                        case SettingsRow::APPEARANCE:  uiSettingsOpenAppearance(true); break;
                        case SettingsRow::AURA:        Settings::toggleAura(); break;
                        case SettingsRow::STAR_LOOK:   Settings::toggleStarLook(); break;
                        case SettingsRow::DET_STYLE:   Settings::cycleDetStyle(); break;
                        case SettingsRow::LAVA_LAMP:   Settings::toggleLavaLamp(); break;
                        case SettingsRow::KEY_LIGHT:   Settings::toggleKeyLight(); break;
                        case SettingsRow::SEASONAL:    Settings::toggleSeasonal(); break;
                        // FONTS: the page, then a slider per kind of text. The
                        // rows and the preview box redraw at the new size
                        // straight away.
                        case SettingsRow::FONTS:        uiSettingsOpenPage(SettingsPage::FONTS); break;
                        // ALERT CARD: its page. STYLE opens a live card to step
                        // through the styles with the arrows.
                        case SettingsRow::ALERT_CARD:   uiSettingsOpenPage(SettingsPage::ALERT_CARD); break;
                        case SettingsRow::ALERT_STYLE: {
                            Detection sample;
                            uiAlertMakeSample(sample);
                            enterAlert(sample);
                            uiAlertSetPreview(true);
                            break;
                        }
                        case SettingsRow::ALERT_MOTION: Settings::toggleAlertAnimate(); break;
                        case SettingsRow::ALERT_DESK:   Settings::toggleAlertSunset(); break;
                        case SettingsRow::FONT_MENUS:
                        case SettingsRow::FONT_TEXT:
                        case SettingsRow::FONT_BUTTONS:
                        case SettingsRow::FONT_BUBBLES:
                        case SettingsRow::FONT_XP:
                        case SettingsRow::FONT_PETS:
                        case SettingsRow::FONT_TERMINAL:
                            uiSettingsFontTap(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height());
                            break;
                        // From a sub-page, up a level; from the main list, out.
                        case SettingsRow::BACK:
                            if (uiSettingsCurrentPage() != SettingsPage::MAIN) uiSettingsOpenPage(uiSettingsParentPage());
                            else                                               enterClear();
                            break;
                        default: break;
                    }
                }
                gestureActive = false;
            }
            break;
        }
#if SQUACH_MESH
        case AppState::MESH_PHRASE: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiMeshPhraseTick(t, now, engine, advance); });
            if (touchJustDown) { lastTouch = now; uiMeshPhraseTouch(tp.x, tp.y); }
            if (uiMeshPhraseDone()) enterMeshMenu();
            break;
        }
        case AppState::MESH_COMPOSE: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiMeshComposeTick(t, now, engine, advance); });
            // Sent or not, back to the main screen -- that is where the
            // bubble's dots show it going out.
            if (touchJustDown) {
                lastTouch = now;
                const ComposeHit hit = uiMeshComposeTouch(tp.x, tp.y, now);
                // TYPE -- or EDIT on a typed message -- opens the keyboard,
                // carrying whatever is typed so far.
                if (hit == ComposeHit::TYPE) { enterPhoneMessage(uiMeshComposeTyped()); break; }
                // "?" replays the tutorial, which runs on the main screen.
#if !defined(SQW_SMALL)   // no walkthrough on the StickS3
                if (hit == ComposeHit::HELP) { s_mailFromSignal = false; MeshTutor::start(); }
#endif
                // BACK without sending returns to SQUAD when that opened it.
                if (hit == ComposeHit::BACK && s_composeFromSquad) { enterSquad(false, true); break; }
                if (hit != ComposeHit::NONE) enterClear();
            }
            break;
        }
        case AppState::MESH_WARN: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiMeshWarnTick(t, now, engine, advance); });
            if (touchJustDown) {
                lastTouch = now;
                switch (uiMeshWarnHitTest(*canvas, tp.x, tp.y)) {
                    case MeshWarnHit::YES:
#if SQW_KEYCURSOR
                        // Back to NO each time a page turns, so the press that
                        // turned the last one is never also the yes.
                        if (uiMeshWarnNext(*canvas)) { s_stickStop = 0; s_stickPtsAt = 0; break; }
#endif
                        Settings::setMeshConsent(true);
                        enterMeshMenu();
                        break;
                    // Nothing is stored on NO. Declining is not a decision
                    // worth remembering -- it just means not now.
                    case MeshWarnHit::NO: enterSettings(); break;
                    default: break;
                }
            }
            break;
        }
        case AppState::MESH_MENU: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiMeshMenuTick(t, now, engine, advance); });
            int mx = tp.x, my = tp.y;
#if SQW_GRID
            static bool active = false, moved = false;
            static uint32_t at = 0;
            if (!cardPageTap(tp, touchJustDown, touchJustUp, now, active, moved, mx, my, at)) break;
            active = false;
#else
            if (!touchJustDown) break;
#endif
            if (pageBackHit(mx, my)) {
                lastTouch = now;
                enterSettings();
                break;
            }
            {
                switch (uiMeshMenuHitTest(*canvas, mx, my,
                                          canvas->width(), canvas->height())) {
                    case MeshMenuRow::DETECT:   Settings::cycleMeshDetect();   break;
                    case MeshMenuRow::TRANSMIT: Settings::cycleMeshTransmit(); break;
                    case MeshMenuRow::MESSAGES:
                        Settings::toggleMessages();
                        // The first time they go on, the tutorial runs. It is
                        // marked seen as it STARTS, so skipping it counts; the
                        // "?" on the message screen replays it. Not in boring
                        // mode, which has no Squachy to visit.
#if defined(SQW_SMALL)
                        // Nor the walkthrough: its cards and arrows are laid
                        // out for a screen with room for them.
                        if (!Settings::meshTutorSeen()) Settings::setMeshTutorSeen();
#else
                        if (Settings::messagesOn() && !Settings::meshTutorSeen() &&
                            !Settings::boringMode()) {
                            Settings::setMeshTutorSeen();
                            MeshTutor::start();
                            enterClear();
                        }
#endif
                        break;
                    case MeshMenuRow::HEADSUP:  Settings::toggleMeshHeadsUp(); break;
                    case MeshMenuRow::CROWD:    Settings::cycleMeshCrowd();    break;
                    case MeshMenuRow::SQUAD:    enterSquad(true);              break;
                    case MeshMenuRow::PHRASE:   enterMeshPhrase();             break;
                    case MeshMenuRow::NAME:     enterPhone();                  break;
                    case MeshMenuRow::BACK:     enterSettings();               break;
                    default: break;
                }
            }
            break;
        }
        case AppState::UPDATE: {
            // An update in progress owns the screen. Dimming, auto-lock and
            // the idle frame cap all run off lastTouch, so holding it at now
            // keeps all three away until it is over.
            if (OtaBle::state() != OtaBle::State::OFF || OtaWifi::state() != OtaWifi::State::OFF ||
                OtaCore::restartPending()) lastTouch = now;
            // Already said yes, in the setup window. The one-time move to the
            // roomier layout still asks: it has a warning worth reading.
            if (s_updateYes) switch (OtaWifi::state()) {
                case OtaWifi::State::READY:
                    s_updateYes = false;
                    if (!OtaWifi::moving() && !OtaWifi::upToDate()) { lendFrameToDownload(); OtaWifi::install(); }
                    break;
                case OtaWifi::State::OFF: case OtaWifi::State::FAILED: s_updateYes = false; break;
                default: break;
            }
            {
                // Without the frame buffer every draw lands on the panel as it
                // happens, so a full redraw each frame would flicker. Redraw
                // only when something on the screen would actually change.
                // A full repaint only when the screen changes to something
                // else; while a download runs, just the bar and its numbers,
                // painted over what is already there, four times a second.
                //
                // frameBufferOk was standing in for "the drawing is buffered",
                // and on the 3.5" those are not the same thing: the buffer
                // exists but every screen except the main one drew straight at
                // the panel, so this screen took the full-repaint branch and
                // repainted the glass itself, whole, every frame. That is the
                // flicker and the diagonal tear -- the panel was scanning out
                // rows while they were still being drawn. Through the bands it
                // is buffered like everything else, and a screen that is not
                // changing sends no rows at all.
#if defined(BOOT_SIGNAL)
                if (updCastTick(now)) {
                    // the broadcast is in the frame; the loop's push sends it
                } else
#endif
                if (frameBufferOk) {
                    drawTwoBand([&](TFT_eSPI& t, bool) { uiUpdateTick(t, now); });
                } else {
                    static uint32_t lastKey = 0xFFFFFFFFUL, lastLive = 0;
                    const uint32_t key = ((uint32_t)OtaWifi::state() << 24) | ((uint32_t)OtaBle::state() << 20) |
                                         ((uint32_t)OtaWifi::netCount() << 1) | (OtaWifi::bytesExpected() ? 0x10000u : 0u) |
                                         (OtaWifi::canTryAgain() ? 2u : 0u) | (OtaCore::restartPending() ? 1u : 0u) |
                                         ((uint32_t)uiUpdatePanels() << 12);
                    if (key != lastKey) {
                        uiUpdateTick(*canvas, now, true);
                        lastKey  = key;
                        lastLive = now;
                    } else if (now - lastLive >= 250) {
                        uiUpdateTick(*canvas, now, false);
                        lastLive = now;
                    }
                }
            }
#if SQUACH_MESH
            autoUpdateTick(now);
#endif
#if SQW_MOVE
            moveOfferTick(now);
#endif
            // touchJustDown, not the debounce timer: lastTouch is pinned above.
            // Not over the broadcast: its screen has no buttons to hit.
            if (touchJustDown
#if defined(BOOT_SIGNAL)
                && !s_updCast
#endif
                ) {
                int netIndex = -1;
                switch (uiUpdateHitTest(*canvas, tp.x, tp.y, &netIndex)) {
                    case UpdateHit::WIFI_START:
                        if (!beginWifiUpdate()) {
                            Theme::showToast("CAN'T START UPDATE", updateRefusedWhy(), Theme::AMBER);
                        }
                        break;
                    case UpdateHit::NETWORK: {
                        const OtaWifi::Net* n = OtaWifi::net((uint8_t)netIndex);
                        if (!n) break;
                        const int8_t k = OtaWifi::savedIndexOf(n->ssid);
                        if (k >= 0) {
                            OtaWifi::connectSavedAt((uint8_t)k);
                        } else if (n->open) {
                            OtaWifi::connect(n->ssid, "", true);
                        } else {
                            enterWifiPass(n->ssid);
                        }
                        break;
                    }
                    case UpdateHit::RESCAN:    OtaWifi::rescan();   break;
                    case UpdateHit::MORE:      uiUpdateMore(*canvas); break;
                    case UpdateHit::INSTALL:   lendFrameToDownload(); OtaWifi::install(); break;
                    case UpdateHit::TRY_AGAIN: OtaWifi::tryAgain(); break;
                    case UpdateHit::BT_START:
                        // The radio first: NimBLE will not register the update
                        // service while a scan is still running.
                        engine.startUpdateRadio();
                        if (!OtaBle::begin()) {
                            engine.stopUpdateRadio();
                            Theme::showToast("CAN'T START UPDATE", "Leave and try again", Theme::AMBER);
                        }
                        break;
                    case UpdateHit::SWITCH:        uiUpdateAskSwitch(true);  break;
                    case UpdateHit::SWITCH_CANCEL: uiUpdateAskSwitch(false); break;
                    case UpdateHit::QR_SHOW:       uiUpdateShowQr(true);     break;
                    case UpdateHit::QR_CLOSE:      uiUpdateShowQr(false);    break;
                    case UpdateHit::SWITCH_CONFIRM:
                        uiUpdateAskSwitch(false);
                        if (OtaCore::switchToOther() != OtaCore::Fail::NONE)
                            Theme::showToast("CAN'T SWITCH", "That version won't start", Theme::AMBER);
                        break;
                    case UpdateHit::CANCEL:
                    case UpdateHit::OK:
                        if (OtaWifi::state() != OtaWifi::State::OFF) {
                            // end() answers false now: nothing was handed
                            // back, so detection just starts again. It kept
                            // the true-means-restart answer from when an
                            // update cost the board its Bluetooth.
                            if (!OtaWifi::end()) engine.stopUpdateRadio();
                        } else {
                            OtaBle::end();
                            engine.stopUpdateRadio();
                        }
                        uiUpdateInit(*canvas);
                        break;
                    case UpdateHit::BACK:
                        // Back where it was opened from: Settings (the SYSTEM
                        // page, as left) when it came from there, home when
                        // the update nudge or the system window opened it.
                        if (s_settingsTrip) enterSettings();
                        else                goHome();
                        break;
#if SQUACH_MESH
                    case UpdateHit::SQUAD_START: enterSquadUpdate(); break;
#endif
                    default: break;
                }
            }
            break;
        }
#if defined(WIO_TRACKER_L2_PRO)
        case AppState::LORA_TEXT:
#endif
        case AppState::WIFI_PASS: {
            // Still inside update mode, with detection paused: the same pin on
            // lastTouch keeps auto-lock from taking the screen mid-password.
            lastTouch = now;
            // The board redraws only what changed, so it is the same with the
            // frame buffer and without it (given up for a download).
            drawTwoBand([&](TFT_eSPI& t, bool) {
#if defined(CYD35)
                // This screen repaints only what changed, which needs a
                // buffer that still holds the rest. The 3.5" has half a
                // buffer shared by two bands, so there it draws everything,
                // every band: the keyboard's top half was being pushed to
                // the bottom half as well (issue #25).
                if (frameBufferOk) uiWifiPassRedrawAll();
#elif SQW_PUSH_ASYNC
                // Two frames taking turns (see pushFrame()): a key redrawn in
                // one is still the old key in the other, and SHIFT flipped
                // the board between capitals and lower case every frame
                // (issue #52, the C5, adding a network from WIFI NETWORKS --
                // update mode has given the frames up, so it never showed
                // there). Everything, every frame, while the frames exist.
                if (frameBufferOk) uiWifiPassRedrawAll();
#endif
                uiWifiPassTick(t, now);
            });
            if (touchJustDown)    uiWifiPassTouch(tp.x, tp.y, now, WifiPassTouch::DOWN);
            else if (tp.valid)    uiWifiPassTouch(tp.x, tp.y, now, WifiPassTouch::MOVE);
            else if (touchJustUp) uiWifiPassTouch(tp.x, tp.y, now, WifiPassTouch::UP);
            const WifiPassResult r = uiWifiPassResult();
#if defined(WIO_TRACKER_L2_PRO)
            if (state == AppState::LORA_TEXT) {
                if (r != WifiPassResult::NONE) finishLoraText(r == WifiPassResult::OK, now);
                break;
            }
#endif
            if (s_alertTyping != AlertTyping::NONE) {
                if (r != WifiPassResult::NONE) myAlertsTyped(r);
            } else if (r == WifiPassResult::OK && s_passForNets) {
                s_passForNets = false;
                const bool ok = OtaWifi::saveNetwork(uiWifiPassSsid(), uiWifiPassText());
                uiWifiPassClear();
                Theme::showToast(ok ? "SAVED" : "LIST FULL", ok ? "Checked at the next boot" : "Remove one first",
                                 ok ? Theme::CYAN : Theme::AMBER);
                enterWifiNets();
            } else if (r == WifiPassResult::BACK && s_passForNets) {
                s_passForNets = false;
                uiWifiPassClear();
                enterWifiNets();
            } else if (r == WifiPassResult::OK) {
                OtaWifi::connect(uiWifiPassSsid(), uiWifiPassText(), true);
                uiWifiPassClear();
                enterUpdate();
            } else if (r == WifiPassResult::BACK) {
                uiWifiPassClear();
                enterUpdate();
            }
            break;
        }
        case AppState::RECAP: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiRecapTick(t, now); Theme::drawToast(t, now); });
            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                DetectionType k = DetectionType::UNKNOWN;
                const RecapHit h = uiRecapHit(*canvas, tp.x, tp.y, k);
                if (h != RecapHit::NONE) lastTouch = now;
                if (h == RecapHit::BACK) { if (s_recapDiary) enterDiary(); else enterClear(); }
                else if (h == RecapHit::MORE) uiRecapMore();
                else if (h == RecapHit::KIND || h == RecapHit::LOG) {
                    enterLog();
                    if (h == RecapHit::KIND) uiLogSetType(k);
                    s_logFromRecap = true;
                }
            }
            break;
        }
#if SQW_LOG_SHARE
        case AppState::LOG_SHARE: {
            // Sharing owns the screen, as an update does: no dimming and no
            // auto-lock under it. Its own timers stop it (log_share.h).
            lastTouch = now;
            if (frameBufferOk) {
                drawTwoBand([&](TFT_eSPI& t, bool) { uiLogShareTick(t, now); });
            } else {
                // Straight to the panel: only when something on it changes,
                // once a second at most, or it would flicker.
                static uint32_t lastKey = 0xFFFFFFFFUL;
                const uint32_t key = ((uint32_t)LogShare::state() << 28) |
                                     ((uint32_t)(LogShare::requests() & 0xFFF) << 16) |
                                     (LogShare::secondsLeft(now) & 0xFFFF) |
                                     (LogShare::state() == LogShare::State::JOINING ? (now / 400) % 4 : 0);
                if (key != lastKey) { uiLogShareTick(*canvas, now); lastKey = key; }
            }
            if (touchJustDown && uiLogShareHit(*canvas, tp.x, tp.y) == LogShareHit::STOP)
                LogShare::end();   // loop() resumes detection and leaves, next pass
            break;
        }
#endif
        case AppState::WIFI_NETS: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiWifiNetsTick(t, now); Theme::drawUndo(t, now); });
            // The UNDO strip, while it is up, has the bottom of the screen.
            if (touchJustDown && Theme::undoUp(now) &&
                Theme::undoTap(tp.x, tp.y, tft.width(), tft.height(), now)) { lastTouch = now; break; }
            if (listTap(tp.valid, touchJustDown, touchJustUp, tp.x, tp.y, uiWifiNetsScroll)) {
                int row = -1;
                switch (uiWifiNetsHit(*canvas, s_listTapX, s_listTapY, &row)) {
                    case WifiNetsHit::ROW: uiWifiNetsSelect(row); break;
                    case WifiNetsHit::USE: {
                        const int s = uiWifiNetsSelected();
                        if (s >= 0 && s < OtaWifi::savedCount()) {
                            OtaWifi::useSaved((uint8_t)s);
                            Theme::showToast("TRIED FIRST", OtaWifi::savedSsidAt((uint8_t)s), Theme::CYAN);
                        }
                        break;
                    }
                    case WifiNetsHit::REMOVE: {
                        // Gone at once, with six seconds to take it back on the
                        // UNDO strip -- in place of the second tap to be sure.
                        const int s = uiWifiNetsSelected();
                        if (s >= 0 && s < OtaWifi::savedCount()) {
                            strncpy(s_undoA, OtaWifi::savedSsidAt((uint8_t)s), sizeof s_undoA - 1);
                            s_undoA[sizeof s_undoA - 1] = 0;
                            if (!OtaWifi::savedPassAt((uint8_t)s, s_undoB, sizeof s_undoB)) s_undoB[0] = 0;
                            s_undoKind = UndoKind::WIFI;
                            OtaWifi::removeSaved((uint8_t)s);
                            uiWifiNetsSelect(OtaWifi::savedCount() ? (int)OtaWifi::savedUse() : -1);
                            Theme::showUndo("NETWORK REMOVED", undoRemoval);
                        }
                        break;
                    }
                    case WifiNetsHit::ADD:
                        if (OtaWifi::savedCount() >= OtaWifi::SAVED_MAX)
                            Theme::showToast("LIST FULL", "Remove one first", Theme::AMBER);
                        else
                            enterWifiAdd();
                        break;
                    case WifiNetsHit::MORE: uiWifiNetsMore(*canvas); break;
                    case WifiNetsHit::BACK: enterSettings(); break;
                    default: break;
                }
            }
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
                case WatchListHit::ADD:
                    enterAlertKeyboard(AlertTyping::WATCH_MAC, "ADDRESS, COLONS OPTIONAL", "LIKE A4C138112233", "", 17, false);
                    break;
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
        case AppState::WIFI_ADD: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiWifiAddTick(t, now, engine); });
            if (listTap(tp.valid, touchJustDown, touchJustUp, tp.x, tp.y, uiWifiAddScroll)) {
                int row = -1;
                switch (uiWifiAddHit(*canvas, s_listTapX, s_listTapY, engine, &row)) {
                    case WifiAddHit::ROW: {
                        char ssid[33];
                        snprintf(ssid, sizeof ssid, "%s", engine.rawWifiSsid((uint8_t)row));
                        const bool open = engine.rawWifiOpen((uint8_t)row);
                        engine.stopRawScan();
                        if (!ssid[0]) {
                            Theme::showToast("HIDDEN NETWORK", "No name to save", Theme::AMBER);
                            enterWifiNets();
                        } else if (open) {
                            const bool ok = OtaWifi::saveNetwork(ssid, "");
                            Theme::showToast(ok ? "SAVED" : "LIST FULL", ok ? "Open network" : "Remove one first",
                                             ok ? Theme::CYAN : Theme::AMBER);
                            enterWifiNets();
                        } else {
                            s_passForNets = true;
                            enterWifiPass(ssid);
                        }
                        break;
                    }
                    case WifiAddHit::MORE:   uiWifiAddMore(*canvas, engine); break;
                    case WifiAddHit::RESCAN: engine.stopRawScan(); engine.startRawWifiScan(); break;
                    case WifiAddHit::BACK:   engine.stopRawScan(); enterWifiNets(); break;
                    default: break;
                }
            }
            break;
        }
        case AppState::NUDGE: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiNudgeTick(t, now, engine); });
            lastTouch = now;     // no dimming, no auto-lock, mid-count
            NudgeHit hit = NudgeHit::NONE;
            if (touchJustDown) hit = uiNudgeHit(*canvas, tp.x, tp.y);
            if (hit == NudgeHit::SKIP) { Serial.println("[nudge] skipped"); enterClear(); break; }
            if (hit == NudgeHit::NOW || uiNudgeSecondsLeft(now) <= 0) startNudgedUpdate();
            break;
        }
        case AppState::SQUAD_UPDATE: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiSquadUpdateTick(t, now, engine); });
            if (touchJustDown) {
                switch (uiSquadUpdateHit(*canvas, tp.x, tp.y)) {
                    case SquadUpdateHit::SHARE: uiSquadUpdateToggleShare(); break;
                    case SquadUpdateHit::SEND: {
                        uint8_t ver[3] = { 0, 0, 0 };
                        MeshMsg::parseVersion(OtaCore::runningVersion(), ver);
                        char ssid[33] = "", pass[65] = "";
                        const int8_t share = uiSquadUpdateShareIndex();
                        if (uiSquadUpdateShareWifi() && share >= 0) {
                            snprintf(ssid, sizeof ssid, "%s", OtaWifi::savedSsidAt((uint8_t)share));
                            OtaWifi::savedPassAt((uint8_t)share, pass, sizeof pass);
                        }
                        const MeshTalk::Send r = MeshTalk::sendNudge(ver, ssid[0] ? ssid : nullptr, pass, now);
                        memset(pass, 0, sizeof pass);
                        uiSquadUpdateSent(r == MeshTalk::Send::OK, now);
                        if (r == MeshTalk::Send::NOT_READY)    Theme::showToast("CAN'T SEND", "Messages need a phrase first", Theme::AMBER);
                        else if (r == MeshTalk::Send::TRANSMIT_OFF) Theme::showToast("CAN'T SEND", "Turn TRANSMIT on in SquachMesh", Theme::AMBER);
                        else if (r != MeshTalk::Send::OK)      Theme::showToast("CAN'T SEND", "WiFi password too long to share", Theme::AMBER);
                        break;
                    }
                    case SquadUpdateHit::BACK: engine.stopRawScan(); enterUpdate(); break;
                    default: break;
                }
            }
            break;
        }
        case AppState::INVITE: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiInviteTick(t, now, engine); });
            lastTouch = now;
            // A confirmed finish -- YOU'RE IN on one board, ADDED on the
            // other -- shows for a few seconds and then gets out of the
            // way, the same on both sides. Anything unconfirmed or failed
            // waits to be read.
            {
                const MeshTalk::InviteState st = MeshTalk::inviteState();
                const bool happy = st == MeshTalk::InviteState::JOINED ||
                                   (st == MeshTalk::InviteState::DONE && MeshTalk::inviteConfirmed());
                if (happy && now - MeshTalk::inviteSince() > 4000) {
                    MeshTalk::inviteCancel();
                    enterClear();
                    break;
                }
            }
            if (touchJustDown) {
                switch (uiInviteHit(*canvas, tp.x, tp.y)) {
                    case InviteHit::ACCEPT: {
                        const MeshTalk::Send r = MeshTalk::inviteAccept(now);
                        if (r == MeshTalk::Send::TRANSMIT_OFF) {
                            Theme::showToast("CAN'T ANSWER", "Turn TRANSMIT on in SquachMesh", Theme::AMBER);
                            MeshTalk::inviteCancel();
                            enterClear();
                        }
                        break;
                    }
                    case InviteHit::DECLINE: MeshTalk::inviteDecline(); enterClear(); break;
                    case InviteHit::MATCH:   MeshTalk::inviteConfirm(now); break;
                    case InviteHit::NOMATCH: MeshTalk::inviteCancel(); Theme::showToast("INVITE STOPPED", "The digits did not match", Theme::AMBER); enterClear(); break;
                    case InviteHit::CANCEL:  MeshTalk::inviteCancel(); enterClear(); break;
                    case InviteHit::SHOW:    break;     // the screen shows the phrase itself
                    case InviteHit::BACK:
                        // Leaving a finished or failed invite clears it; leaving
                        // SENDING lets the phrase finish its time on the air.
                        if (MeshTalk::inviteState() != MeshTalk::InviteState::SENDING) MeshTalk::inviteCancel();
                        enterClear();
                        break;
                    default: break;
                }
            }
            break;
        }
        case AppState::SQUAD: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiSquadTick(t, now, engine, advance); });
            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                lastTouch = now;
                switch (uiSquadTouch(tp.x, tp.y, now)) {
                    case SquadHit::BACK:    if (uiSquadRosterMode()) enterMeshMenu(); else enterClear(); break;
                    // Back to the main screen to watch the swap happen.
                    case SquadHit::INVITED: enterClear(); break;
                    case SquadHit::REPLY:   enterMeshCompose(); break;
                    case SquadHit::SEND:    enterMeshCompose(); break;
                    // A fox hunt: their board is the target, the HUNT gauge the
                    // receiver. Already hunting them: just go to the gauge.
                    case SquadHit::HUNT: {
                        const uint8_t* mac = uiSquadSelectedMac();
                        if (!mac) break;
                        if (!engine.isHunted(mac, true)) engine.huntBle(mac, uiSquadSelectedName());
                        enterHunt();
                        break;
                    }
                    case SquadHit::ADD: {
                        const uint8_t* mac = uiSquadSelectedMac();
                        if (!mac) break;
                        const MeshTalk::Send r = MeshTalk::inviteStart(mac, uiSquadSelectedName(), now);
                        if (r == MeshTalk::Send::OK)            enterInvite();
                        else if (r == MeshTalk::Send::NOT_READY) Theme::showToast("NO PHRASE TO SHARE", "Set one under SQUACHMESH first", Theme::AMBER);
                        else if (r == MeshTalk::Send::TRANSMIT_OFF) Theme::showToast("CAN'T SEND", "Turn TRANSMIT on in SquachMesh", Theme::AMBER);
                        else                                     Theme::showToast("CAN'T START", "Try again in a moment", Theme::AMBER);
                        break;
                    }
                    default: break;
                }
            }
            break;
        }
        case AppState::PHONE: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiPhoneTick(t, now, engine, advance); });
            // All three edges of a touch, not just the press. The payphone
            // keypad still acts on the press and ignores the rest; the
            // QWERTY board previews on the press, follows the finger, and
            // types on the release -- see ui_phone.h. Both come through here
            // because the choice between them is a setting the screen reads,
            // not a different screen.
            //
            // The wake-tap swallow near the top of loop() clears tp.valid and
            // both edges for the whole gesture, so a touch that only woke the
            // display reaches none of these.
            if (tp.valid) lastTouch = now;
            if (touchJustDown)    uiPhoneTouch(tp.x, tp.y, now, PhoneTouch::DOWN);
            else if (tp.valid)    uiPhoneTouch(tp.x, tp.y, now, PhoneTouch::MOVE);
            else if (touchJustUp) uiPhoneTouch(tp.x, tp.y, now, PhoneTouch::UP);
            // Back to where it was opened from, not to Settings.
            if (uiPhoneDone()) {
                // A message goes back to the message screen to be read over
                // before it is sent; a name goes back to the menu it came from.
                if (uiPhoneMessageMode()) {
                    const char* m = uiPhoneMessage();
                    enterMeshCompose();
                    if (m && m[0]) uiMeshComposeSetTyped(m);
                } else {
                    enterMeshMenu();
                }
            }
            break;
        }
#endif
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
#if SQW_GRID
            if (!cardPageTap(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
#endif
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
        case AppState::SECURITY: {
            drawTwoBand([&](TFT_eSPI& t, bool) {
                uiSecurityTick(t, now, engine);
                Theme::drawToast(t, now);
            });
            // The same drag-to-scroll, act-on-release gesture as POWER SAVER.
            static bool gestureActive = false, gestureMoved = false;
            static int  gestureStartX = 0, gestureStartY = 0, lastY = -1;
            static uint32_t gestureDownMs = 0;
            if (uiSecurityAsking() != SecurityRow::NONE) {
                gestureActive = false;
                const Ask::Tap a = touchJustDown ? Ask::hit(tp.x, tp.y) : Ask::Tap::NONE;
                if (a == Ask::Tap::NONE) break;
                lastTouch = now;
                const SecurityRow r = uiSecurityAsking();
                uiSecurityAsk(SecurityRow::NONE);
                if (a == Ask::Tap::YES) {
                    if (r == SecurityRow::WIPE_ON_FAIL) Security::setWipeOnFail(true);
                    else                                startPinFlow(PinFlow::DURESS_CUR);
                }
                break;
            }
#if SQW_GRID
            if (!cardPageTap(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
#endif
            if (touchJustDown) {
                gestureActive = true; gestureMoved = false;
                gestureStartX = tp.x; gestureStartY = tp.y; lastY = tp.y; gestureDownMs = now;
            }
            if (tp.valid && gestureActive) {
                int dy = tp.y - lastY;
                if (abs(dy) > 10) { gestureMoved = true; uiSecurityScroll(dy > 0 ? -1 : 1); lastY = tp.y; }
            }
            if (touchJustUp && gestureActive) {
                gestureActive = false;
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS && pageBackHit(gestureStartX, gestureStartY)) {
                    lastTouch = now;
                    enterSettings();
                    break;
                }
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS) {
                    lastTouch = now;
                    const bool on = Security::enabled();
                    // Everything below PIN LOCK is inert until a PIN exists,
                    // and PIN LENGTH is inert once one does -- the row draws
                    // dim to match.
                    switch (uiSecurityHitTest(*canvas, gestureStartX, gestureStartY, tft.width(), tft.height())) {
                        case SecurityRow::PIN_LOCK:
                            startPinFlow(on ? PinFlow::OFF_VERIFY : PinFlow::SET_NEW);
                            break;
                        case SecurityRow::PIN_LENGTH:
                            if (!on) {
                                const Security::PinLen n = Security::pinLen();
                                Security::setPinLength(n == Security::PinLen::FOUR ? Security::PinLen::SIX
                                                     : n == Security::PinLen::SIX  ? Security::PinLen::EIGHT
                                                                                   : Security::PinLen::FOUR);
                            }
                            break;
                        case SecurityRow::CHANGE_PIN:   if (on) startPinFlow(PinFlow::CHANGE_CUR); break;
                        case SecurityRow::DURESS_PIN:
                            if (on && Security::hasDuress()) startPinFlow(PinFlow::DURESS_OFF);
                            else if (on) uiSecurityAsk(SecurityRow::DURESS_PIN);
                            break;
                        case SecurityRow::AUTO_LOCK:    if (on) Security::cycleAutoLock(); break;
                        case SecurityRow::LOCK_AT_BOOT: if (on) Security::setLockAtBoot(!Security::lockAtBoot()); break;
                        case SecurityRow::WIPE_ON_FAIL: if (on && Security::wipeOnFail()) Security::setWipeOnFail(false);
                                                        else if (on) uiSecurityAsk(SecurityRow::WIPE_ON_FAIL);
                                                        break;
                        case SecurityRow::LOCK_ALERTS:  if (on) Security::cycleLockAlerts(); break;
                        case SecurityRow::REMOTE_UPDATE: Settings::toggleRemoteUpdate(); break;
                        default: break;
                    }
                }
            }
            break;
        }
        case AppState::PIN_ENTRY: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiPhoneTick(t, now, engine, advance); });
            if (touchJustDown) uiPhoneTouch(tp.x, tp.y, now, PhoneTouch::DOWN);
            if (!uiPhoneDone()) break;
            if (!uiPhonePinReady()) { memset(s_pinFirst, 0, sizeof s_pinFirst); enterSecurity(); break; }   // BACK
            char d[9];
            strncpy(d, uiPhonePinDigits(), sizeof d - 1);
            d[sizeof d - 1] = '\0';
            const bool same = strcmp(d, s_pinFirst) == 0;
            bool done = false;
            switch (s_pinFlow) {
                case PinFlow::SET_NEW:
                case PinFlow::CHANGE_NEW:
                    if (Security::isDuress(d)) { startPinFlow(s_pinFlow, "THAT IS THE DURESS PIN"); break; }
                    memcpy(s_pinFirst, d, sizeof s_pinFirst);
                    startPinFlow(s_pinFlow == PinFlow::SET_NEW ? PinFlow::SET_AGAIN : PinFlow::CHANGE_AGAIN);
                    break;
                case PinFlow::SET_AGAIN:
                case PinFlow::CHANGE_AGAIN: {
                    const bool first = (s_pinFlow == PinFlow::SET_AGAIN);
                    if (!same) { startPinFlow(first ? PinFlow::SET_NEW : PinFlow::CHANGE_NEW, "DIDN'T MATCH - AGAIN"); break; }
                    if (!Security::setPin(s_pinFirst)) { Theme::showToast("PIN NOT SAVED", "No room. Nothing changed.", Theme::RED, 5000); done = true; break; }
                    // Said once, where it is set: what the lock is for, and
                    // what it is not.
                    if (first) Theme::showToast("PIN LOCK ON", "Snoops, not USB cables", Theme::AMBER);
                    else       Theme::showToast("PIN CHANGED", nullptr, Theme::GREEN);
                    done = true;
                    break;
                }
                case PinFlow::OFF_VERIFY:
                    if (!Security::verify(d)) { startPinFlow(PinFlow::OFF_VERIFY, "WRONG - CURRENT PIN"); break; }
                    Security::disable();
                    Theme::showToast("PIN LOCK OFF", nullptr, Theme::AMBER);
                    done = true;
                    break;
                case PinFlow::CHANGE_CUR:
                case PinFlow::DURESS_CUR:
                    if (!Security::verify(d)) { startPinFlow(s_pinFlow, "WRONG - CURRENT PIN"); break; }
                    startPinFlow(s_pinFlow == PinFlow::CHANGE_CUR ? PinFlow::CHANGE_NEW : PinFlow::DURESS_NEW);
                    break;
                case PinFlow::DURESS_NEW:
                    if (Security::verify(d)) { startPinFlow(PinFlow::DURESS_NEW, "MUST DIFFER FROM PIN"); break; }
                    memcpy(s_pinFirst, d, sizeof s_pinFirst);
                    startPinFlow(PinFlow::DURESS_AGAIN);
                    break;
                case PinFlow::DURESS_AGAIN:
                    if (!same) { startPinFlow(PinFlow::DURESS_NEW, "DIDN'T MATCH - AGAIN"); break; }
                    if (Security::setDuress(s_pinFirst)) Theme::showToast("DURESS PIN SET", "Wipes, then unlocks", Theme::RED);
                    else                                 Theme::showToast("NOT SAVED", "No room. No duress PIN set.", Theme::RED, 5000);
                    done = true;
                    break;
                case PinFlow::DURESS_OFF:
                    if (!Security::verify(d)) { startPinFlow(PinFlow::DURESS_OFF, "WRONG - CURRENT PIN"); break; }
                    Security::clearDuress();
                    Theme::showToast("DURESS PIN OFF", nullptr, Theme::AMBER);
                    done = true;
                    break;
            }
            memset(d, 0, sizeof d);
            if (done) { memset(s_pinFirst, 0, sizeof s_pinFirst); enterSecurity(); }
            break;
        }
        case AppState::LOCKED: {
            // Detection runs on underneath, and ALERTS WHEN LOCKED decides how
            // much of a new one reaches the glass. The same test CLEAR makes.
            {
                const Security::LockAlerts la = Security::lockAlerts();
                const Detection* latest = freshCatch(now);
                if (la != Security::LockAlerts::NONE && latest &&
                    latest->conf >= Settings::minConfidence() && !IgnoreList::silenced(latest->mac) &&
                    alertMayInterrupt(*latest)) {
                    uiAlertSetRedacted(la == Security::LockAlerts::TYPE_ONLY);
                    enterAlert(*latest);
                    break;
                }
                if (la == Security::LockAlerts::FULL && takeWatch()) { enterWatchAlert(); break; }
            }
            const uint32_t wait = Security::lockoutRemainingMs(now);
            static char waitMsg[24];
            if (wait) {
                snprintf(waitMsg, sizeof waitMsg, "WAIT %lu s", (unsigned long)((wait + 999) / 1000));
                uiPhonePinWait(waitMsg);
            } else {
                uiPhonePinWait(nullptr);
            }
#if SQUACH_MESH
            uiPhonePinPrompt(MeshTalk::inbox().unread ? "LOCKED - NEW MESSAGE" : "LOCKED");
#endif
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiPhoneTick(t, now, engine, advance); });
            if (touchJustDown) uiPhoneTouch(tp.x, tp.y, now, PhoneTouch::DOWN);
            if (uiPhonePinForgot()) {
                // A forgotten PIN: every secret goes, and the PIN with it, and
                // the board comes back unlocked. Settings and outfits stay.
                Security::disable();
                performWipe(WipeBoot::UNLOCKED);
                break;
            }
            if (uiPhoneDone() && uiPhonePinReady()) {
                switch (Security::check(uiPhonePinDigits(), now)) {
                    case Security::Check::OK:
                        uiAlertSetRedacted(false);
                        // Back where the lock came down.
                        if (s_lockedFrom == AppState::SETTINGS || s_lockedInSettingsTrip) {
                            s_settingsTrip = true;   // same page, same place
                            enterSettings();
                        } else if (s_lockedFrom == AppState::LOG) {
                            enterLog();
                        } else if (s_lockedFrom == AppState::DESK) {
                            enterDesk();
                        } else if (s_lockedFrom == AppState::SIGNAL) {
                            enterSignal();
                        } else {
                            enterClear();
                        }
                        break;
                    case Security::Check::DURESS: performWipe(WipeBoot::UNLOCKED); break;
                    case Security::Check::WIPED:  performWipe(WipeBoot::LOCKED);   break;
                    default:                      uiPhonePinReject();              break;
                }
            }
            break;
        }
        case AppState::POWER_SAVER: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiPowerTick(t, now, engine); });
            // Same drag-to-scroll, commit-on-release gesture the Settings and
            // type-filter lists use, and for the same reason: committing on
            // press turns a swipe that happens to start on a row into a
            // toggle before the drag is ever recognised as a scroll.
            static bool gestureActive = false;
            static bool gestureMoved  = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            static int  lastY = -1;
            static uint32_t gestureDownMs = 0;
#if SQW_GRID
            if (!cardPageTap(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
#endif
            if (touchJustDown) {
                gestureActive = true; gestureMoved = false;
                gestureStartX = tp.x; gestureStartY = tp.y; lastY = tp.y; gestureDownMs = now;
            }
            if (tp.valid && gestureActive) {
                int dy = tp.y - lastY;
                if (abs(dy) > 10) {
                    gestureMoved = true;
                    uiPowerScroll(dy > 0 ? -1 : 1);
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
                    PowerRow hit = uiPowerHitTest(*canvas, gestureStartX, gestureStartY,
                                                  tft.width(), tft.height());
                    switch (hit) {
                        case PowerRow::ENABLED:
                            Settings::togglePowerSaver();
                            // Turning it off has to undo whatever it was
                            // doing, immediately and on this frame -- leaving
                            // a dimmed screen behind after switching the
                            // feature off would read as a bug.
                            applyCpuClock();
                            if (s_screenDimmed) { s_screenDimmed = false; applyBrightness(); }
                            break;
                        case PowerRow::SCREEN_TIMEOUT: Settings::cycleScreenTimeout(); break;
                        case PowerRow::DIM_LEVEL:
                            // Left half darker, right half brighter, the same
                            // split the BRIGHTNESS row uses.
                            Settings::adjustDimLevel(stepSide(gestureStartX) * 8);
                            if (s_screenDimmed) applyBrightness();   // show it live
                            break;
                        case PowerRow::IDLE_FPS:      Settings::cycleIdleFps(); break;
                        case PowerRow::IDLE_AFTER:    Settings::cycleIdleAfter(); break;
                        case PowerRow::CPU_CLOCK:
                            Settings::cycleCpuMhz();
                            applyCpuClock();
                            break;
                        case PowerRow::WAKE_ON_ALERT: Settings::toggleWakeOnAlert(); break;
#if defined(TWATCH_S3)
                        case PowerRow::RADIO_DUTY:    Settings::cycleRadioDuty(); break;
#endif
#if defined(TWATCH_S3)
#endif
                        default: break;
                    }
                }
                gestureActive = false;
            }
            break;
        }
#if SQUACH_LORA
        case AppState::LORA_CHAT: {
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
            if (loraPageAlertTick(now)) break;   // ON-SCREEN DETECTIONS
#endif
            drawTwoBand([&](TFT_eSPI& t, bool) { uiLoraChatTick(t, now); });
            static bool gestureActive = false;
            static bool gestureMoved  = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            static int  lastY = -1;
            static uint32_t gestureDownMs = 0;
            if (touchJustDown) {
                gestureActive = true; gestureMoved = false;
                gestureStartX = tp.x; gestureStartY = tp.y; lastY = tp.y; gestureDownMs = now;
            }
            if (tp.valid && gestureActive) {
                const int dy = tp.y - lastY;
                if (abs(dy) > 24) {
                    gestureMoved = true;
                    uiLoraChatScroll(dy > 0 ? -1 : 1);   // the page follows the finger
                    lastY = tp.y;
                }
            }
            if (touchJustUp && gestureActive) {
                gestureActive = false;
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS) {
                    lastTouch = now;
                    // Not back to the settings page the chats were opened
                    // from (asked for 2026-10-13): the LORA page on the
                    // T-Deck, which is where the chats open from now; home
                    // on a watch.
                    const LoraChatHit hit = uiLoraChatHit(*canvas, gestureStartX, gestureStartY);
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
                    if (hit == LoraChatHit::BACK) { if (!uiLoraChatBack()) enterLoraHome(); break; }
#else
                    if (Theme::pinnedBackHit(gestureStartX, gestureStartY, tft.width(), tft.height())) { enterClear(); break; }
#endif
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
                    if (hit == LoraChatHit::COMPOSE) { loraSendPressed(now); break; }
                    if (hit == LoraChatHit::CHANNEL) { loraChannelPressed(now); break; }
#endif
                    if (hit == LoraChatHit::TAB_MESHTASTIC) uiLoraChatSelect(0);
                    else if (hit == LoraChatHit::TAB_MESHCORE) uiLoraChatSelect(1);
                    else if (hit == LoraChatHit::TAB_DMS) uiLoraChatSelect(2);
                    else uiLoraChatTap(gestureStartX, gestureStartY, now);
                }
            }
            break;
        }
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
        case AppState::LORA_HOME: {
            if (loraPageAlertTick(now)) break;   // ON-SCREEN DETECTIONS
            drawTwoBand([&](TFT_eSPI& t, bool) { uiLoraHomeTick(t, now); });
            static bool gestureActive = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            static uint32_t gestureDownMs = 0;
            if (touchJustDown) { gestureActive = true; gestureStartX = tp.x; gestureStartY = tp.y; gestureDownMs = now; }
            if (touchJustUp && gestureActive) {
                gestureActive = false;
                if (now - gestureDownMs <= TAP_MAX_MS) {
                    lastTouch = now;
                    switch (uiLoraHomeHit(*canvas, gestureStartX, gestureStartY)) {
                        case LoraHomeHit::BACK:            enterClear(); break;
                        case LoraHomeHit::SETTINGS:        enterLoraSettings(true); break;
                        case LoraHomeHit::CHANNEL:         loraChannelPressed(now); break;
                        case LoraHomeHit::COMPOSE:         loraSendPressed(now); break;
                        case LoraHomeHit::TAB_MESHTASTIC:  uiLoraHomeSetTab(0); break;
                        case LoraHomeHit::TAB_MESHCORE:    uiLoraHomeSetTab(1); break;
                        case LoraHomeHit::TAB_DMS:         uiLoraHomeSetTab(2); break;
                        case LoraHomeHit::RADAR_DOT:       uiLoraChatOpenDm(uiLoraHomeTappedPeer(), uiLoraHomeTappedProto()); enterLoraChat(); break;
                        // A line: the chats. In PRIVATE, the conversation it is.
                        case LoraHomeHit::CHAT:
                            if (uiLoraChatTab() == 2) uiLoraChatTap(gestureStartX, gestureStartY, now);
                            enterLoraChat();
                            break;
                        default: break;
                    }
                }
            }
            break;
        }
        case AppState::LORA_SETTINGS: {
            if (loraPageAlertTick(now)) break;   // ON-SCREEN DETECTIONS
            const bool resting = engine.radiosResting();
            drawTwoBand([&](TFT_eSPI& t, bool) { uiLoraSettingsTick(t, now, resting); });
            // A drag scrolls the list by the finger's own pixels; a still,
            // short touch is a tap.
            static bool gestureActive = false;
            static bool gestureMoved  = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            static int  lastY = -1;
            static uint32_t gestureDownMs = 0;
            if (touchJustDown) {
                gestureActive = true; gestureMoved = false;
                gestureStartX = tp.x; gestureStartY = tp.y; lastY = tp.y; gestureDownMs = now;
            }
            if (tp.valid && gestureActive) {
                const int dy = tp.y - lastY;
                if (gestureMoved ? dy != 0 : abs(tp.y - gestureStartY) > 8) {
                    gestureMoved = true;
                    uiLoraSettingsScrollBy(-dy);     // finger up: the list follows it up
                    lastY = tp.y;
                }
            }
            if (touchJustUp && gestureActive) {
                gestureActive = false;
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS) {
                    lastTouch = now;
                    if (uiLoraSettingsTap(gestureStartX, gestureStartY, now) == LoraSetHit::BACK) leaveLoraSettings();
#if defined(WIO_TRACKER_L2_PRO)
                    else if (uiLoraSettingsEditing()) openLoraText();
#endif
                }
            }
            break;
        }
#endif
#endif
        case AppState::STATUS_LIGHT: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiLightTick(t, now, engine); });
            static bool gestureActive = false;
            static bool gestureMoved  = false;
            static int  gestureStartX = 0, gestureStartY = 0;
            static int  lastY = -1;
            static uint32_t gestureDownMs = 0;
#if SQW_GRID
            if (!cardPageTap(tp, touchJustDown, touchJustUp, now, gestureActive, gestureMoved, gestureStartX, gestureStartY, gestureDownMs)) break;
#endif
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
                    uiSettingsOpenAppearance(true);
                    break;
                }
                if (!gestureMoved && now - gestureDownMs <= TAP_MAX_MS) {
                    lastTouch = now;
                    LightRow hit = uiLightHitTest(*canvas, gestureStartX, gestureStartY,
                                                  tft.width(), tft.height());
                    switch (hit) {
                        case LightRow::ENABLED:    Settings::toggleLight(); break;
                        case LightRow::ALERTS:     Settings::toggleLightAlerts(); break;
                        case LightRow::MESSAGES:   Settings::toggleLightMessages(); break;
                        case LightRow::IDLE:       Settings::cycleLightIdle(); break;
                        case LightRow::IDLE_COLOR: Settings::cycleLightColor(); break;
                        case LightRow::BRIGHTNESS: Settings::cycleLightBrightness(); break;
                        case LightRow::TEST:       StatusLight::test(now); break;
                        default: break;
                    }
                }
                gestureActive = false;
            }
            break;
        }
        case AppState::DESK: {
            Settings::deskActive(true);
            // The same late news as on the main screen (see CLEAR). An alert
            // already takes the desk over a focus block, so this may too, and
            // LATER comes back here: deskActive stays set through the window.
            if (now - transitionStart > 1500 && OtaCore::popUpDue()) {
                enterSysProps();
                break;
            }
            // The same test CLEAR makes. The answer is DESK ALERT's: a small
            // card beside the clock (the default) or a big one, with Squachy's
            // reaction, or the full ALERT screen.
            if (takeWatch()) {
                if (Settings::deskAlertFull()) { enterWatchAlert(); s_backToDesk = true; break; }
                watchPanel();
            }
            {
                const Detection* latest = freshCatch(now);
                // One serious card at a time: the next keeps its place in the
                // line, and the card says it is there.
                const bool full  = Settings::deskAlertFull() || (latest && PoliceCard::is(*latest));   // police gear takes the whole screen
                const bool waits = latest && latest->owed && !full && uiDeskAlertSerious(now);
                uiDeskSetWaiting(waits ? engine.owedCount() : 0, waits ? latest->type : DetectionType::UNKNOWN);
                if (latest && !waits &&
                    latest->conf >= Settings::minConfidence() && !IgnoreList::silenced(latest->mac) &&
                    alertMayInterrupt(*latest)) {
                    lastAlertType = latest->type;
                    if (full) {
                        // DESK ALERT = FULL SCREEN: straight to the ALERT screen, as CLEAR
                        // does. Squachy hears about the catch when that screen closes, as
                        // on CLEAR: telling him here too counted every catch twice.
                        uiAlertSetRedacted(false);
                        enterAlert(*latest);
                        break;
                    }
                    squachyCatch(latest->type, latest->mac, latest->hits, latest->rssi, latest->conf);
                    uiDeskAlert(*latest, now);
                    PoliceCard::note(*latest, now);
                }
            }
            // The toast goes inside: anything drawn after the bands are
            // pushed would land straight on the panel again, over the top of
            // what was just sent, and flicker on its own.
            drawTwoBand([&](TFT_eSPI& t, bool advance) {
                uiDeskTick(t, now, engine, advance);
                PoliceCard::strip(t, now, false);
                Notice::draw(t, now, Theme::computeButtonBar(t.width(), t.height()).y - 4);
                Theme::drawToast(t, now);
            });
            // A fresh press only. A finger still down from the screen before
            // -- LATER on the update window opens the desk under it -- used to
            // land on BACK or the timer the moment the debounce ran out.
            if (touchJustDown && tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                // The same edge slivers CLEAR uses, below the title bar and
                // above the buttons: left edge back, right edge forward.
                const int ez = tft.width() / 10;
                const bool edge = (tp.x < ez || tp.x >= tft.width() - ez) && tp.y >= 16 &&
                                  tp.y < Theme::computeButtonBar(tft.width(), tft.height()).y;
                // The alert card first: the BIG CARD covers the squad message
                // box, and a tap on it meant for the alert would otherwise only
                // mark the message read.
                if (noticeTap(tp.x, tp.y, now)) {
                    lastTouch = now;
                } else if (uiDeskHitNext(tp.x, tp.y, now)) {
                    lastTouch = now;                  // the one that waits, now
                    uiDeskAlertDone();
                } else if (uiDeskHitAlert(tp.x, tp.y, now)) {
                    lastTouch = now;
                    uiAlertSetRedacted(false);
                    enterAlert(*uiDeskAlertDetection());
                } else if (uiDeskHitMessage(tp.x, tp.y)) {
                    lastTouch = now;
                } else if (uiDeskHitBack(tp.x, tp.y, tft.width(), tft.height())) {
                    // MODE: the menu of modes; without one, the step after the
                    // desk is the main screen, Squachy and all (not the
                    // settings it may have come through).
                    lastTouch = now;
#if SQW_GRID
                    s_backToDesk = true;
                    enterModes(GridMode::DESK);
#else
                    if (!Settings::serious() && Settings::boringMode()) Settings::toggleBoringMode();
                    s_backToDesk = false;
                    enterClear();
                    if (!Settings::serious()) Theme::showToast("NORMAL MODE", "Squachy's back", Theme::CYAN);
#endif
                } else if (uiDeskHitSettings(tp.x, tp.y, tft.width(), tft.height())) {
                    // The desk's own page in Settings, and back to the desk on
                    // the way out. (The title bar's icon opens the main list.)
                    lastTouch = now;
                    s_backToDesk = true;
                    enterSettings();
                    uiSettingsOpenPage(SettingsPage::DESK);
                } else if (uiDeskHitTimer(tp.x, tp.y, tft.width(), tft.height())) {
                    lastTouch = now;
                    uiDeskTapTimer(now);
                } else if (touchJustDown && uiDeskHitClockEdge(tp.x, tp.y) != 0) {
                    // The clock's own background turns over the same way the
                    // scene's does: right fifth forward, left fifth back.
                    lastTouch = now;
                    if (uiDeskHitClockEdge(tp.x, tp.y) > 0) Settings::cycleClockBackdrop();
                    else                                    Settings::cyclePrevClockBackdrop();
                    Theme::showToast(Settings::clockBackdropName(), "CLOCK BG", Theme::CYAN);
                } else if (edge && touchJustDown && !Settings::backgroundLocked()) {
                    lastTouch = now;
                    if (tp.x < ez) Settings::cyclePrevDeskBackground();
                    else           Settings::cycleDeskBackground();
                    Theme::showToast(Settings::backgroundName(Settings::background()), "DESK BACKGROUND", Theme::CYAN);
                }
            }
            break;
        }
#if !defined(SQW_STEPPING_STONE)
        case AppState::SIGNAL: {
            // SIGNAL MODE: the broadcast (ui_signal.h). A fresh catch cuts in
            // as BREAKING, or takes the screen outright when DESK ALERT is
            // FULL SCREEN, as the desk does.
            if (now - transitionStart > 1500 && OtaCore::popUpDue()) {
#if defined(BOOT_SIGNAL)
                showIntroEnd(now, true);
#endif
                enterSysProps();
                break;
            }
            if (takeWatch()) {
                if (Settings::deskAlertFull()) { enterWatchAlert(); s_backToSignal = true; break; }
                watchPanel();
            }
            {
                const Detection* latest = freshCatch(now);
                const bool must = latest && MustHear::is(*latest);
                const bool cops = latest && PoliceCard::is(*latest) && !uiSignalMovieHolds(*latest);   // the whole screen, now
                if (latest && (cops || !(must && !uiSignalCanBreak())) &&   // one is on the air: still owed, next
                    latest->conf >= Settings::minConfidence() && !IgnoreList::silenced(latest->mac) &&
                    alertMayInterrupt(*latest)) {
                    lastAlertType = latest->type;
                    if (must) {
                        if (Settings::wakeOnAlert()) lastTouch = now;   // a dimmed show is nobody's news
                        s_signalLightUntil = now + ALERT_AUTO_DISMISS_MS;
                        if (uiSignalMovieHolds(*latest))   // a film off the card: over the picture, and the news after it
                            Theme::showToast(Plain::shortName(*latest), "Nearby now. It's in the LOG.", Theme::colorFor(latest->type));
                    }
                    // FULL SCREEN alerts still wait for the credits on movie night,
                    // unless it's a tag following you (the show queues the rest).
#if defined(BOOT_SIGNAL)
                    showIntroEnd(now, true);   // a catch: the interruption gives way
#endif
                    if (cops || (Settings::deskAlertFull() && !uiSignalMovieHolds(*latest))) {
                        uiAlertSetRedacted(false);
                        enterAlert(*latest);
                        break;
                    }
                    squachyCatch(latest->type, latest->mac, latest->hits, latest->rssi, latest->conf);
                    uiSignalBreaking(*latest, now);
                    PoliceCard::note(*latest, now);
                }
            }
#if defined(BOOT_SIGNAL)
            // The interruption, when it is the painted Squachy: the intro's
            // short cut has the screen, then on with the show. A tap skips it.
            if (!s_showIntro && uiSignalTakeIntro()) {
                UpdScreen::setShowCut(true);
                startBootIntro(2);
                if (s_bootIntro) { s_showIntro = true; s_showIntroAt = now; }
                else { UpdScreen::setShowCut(false); uiSignalSkip(now); }
            }
            if (s_showIntro) {
                bool over = false;
                if (!s_introDirect || now - s_bootDrawn >= 33) {
                    s_bootDrawn = now;
                    if (!s_introDirect) UpdScreen::setFrameTarget(frameNow(), frame.width(), frame.height());
                    if (!UpdScreen::drawBoot((int32_t)(now - s_showIntroAt) < 0 ? 0 : now - s_showIntroAt)) over = true;
                }
                if (touchJustDown && now - s_showIntroAt > 300) { over = true; lastTouch = now; }
                if (!over) break;
                showIntroEnd(now, true);
            }
#endif
            // The tape look works on the pixels: hand it the frame's buffer
            // when the frame is one full-screen 8-bit buffer.
#if defined(CYD35)
            uiSignalSetBuffer(nullptr, 0, 0);
#else
            {
                uint8_t* fb = frameBufferOk && canvas == &frame && frame.created() && frame.getColorDepth() == 8 ? frame.buf() : nullptr;
                const bool tapeOk = fb && frame.bufW() == tft.width() && frame.bufH() == tft.height();
                if (tapeOk) uiSignalSetBuffer(fb, tft.width(), tft.height());
                else uiSignalSetBuffer(nullptr, 0, 0);
                static uint32_t s_tapeSaid = 0;
                if (s_tapeSaid != transitionStart) {
                    s_tapeSaid = transitionStart;
                    Serial.printf("[signal] tape %s (frame %dx%d %d-bit, screen %dx%d)\n", tapeOk ? "on" : "OFF",
                                  frame.created() ? frame.bufW() : 0, frame.created() ? frame.bufH() : 0, (int)frame.getColorDepth(), tft.width(), tft.height());
                }
            }
#endif
            drawTwoBand([&](TFT_eSPI& t, bool advance) {
                uiSignalTick(t, now, engine, advance);
                PoliceCard::strip(t, now, true);
                Notice::draw(t, now, Theme::computeButtonBar(t.width(), t.height()).y - 4);
                Theme::drawToast(t, now);
            });
#if SQUACH_MESH
            // The mail card's TYPE, and an invite tapped on the news bar. Both
            // come back to the show (enterClear).
            if (uiSignalTakeType())   { lastTouch = now; s_composeFromSquad = false; s_mailFromSignal = true; enterPhoneMessage(""); break; }
            if (uiSignalTakeInvite() && MeshTalk::inviteState() == MeshTalk::InviteState::ASKED && !Security::locked()) {
                lastTouch = now; s_mailFromSignal = true; enterInvite(); break;
            }
#endif
            if (uiSignalSleepDue()) {
                // The sleep timer ran out and the show signed off.
                Settings::signalActive(false);
                enterClear();
                Theme::showToast("GOOD NIGHT", "1337 signing off", Theme::CYAN);
                break;
            }
            {   // Held anywhere for 1.5 s: out of the show, whatever is on it. The
                // sure way back to the main screen, wherever MODE happens to be.
                static uint32_t holdAt = 0; static bool held = false;
#if SQW_TRACKBALL
                const bool ballHold = s_tpFromBall;   // the ball held is POCKET MODE, not a way out
#else
                const bool ballHold = false;
#endif
                uiSignalTouch(tp.valid && !ballHold);
                if (!tp.valid || ballHold || uiSignalWantsHold()) { holdAt = 0; held = false; }   // a game's hold to hide isn't a way out
                else if (touchJustDown) { holdAt = now ? now : 1; held = false; }
                else if (holdAt && !held && now - holdAt >= 1500) {
                    held = true; lastTouch = now;
                    Settings::signalActive(false);
                    enterClear();
                    Theme::showToast("NORMAL MODE", "Held to leave the show", Theme::CYAN);
                    break;
                }
            }
            if (touchJustDown && tp.valid && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                if (noticeTap(tp.x, tp.y, now)) {
                    lastTouch = now;
                } else if (uiSignalTap(tp.x, tp.y, now)) {
                    // The remote, the call-in line, or YAH, I KNOW.
                    lastTouch = now;
                    if (uiSignalTakeMenu()) { s_settingsFromSignal = true; enterSettings(); break; }   // the remote's MENU
                    if (uiSignalTakeMode()) {   // the remote's MODE: the same step as the bottom bar's MODE chip
                        showToTerminal();
                        break;
                    }
                    uint8_t km[6];
                    if (uiSignalTakeSnooze(km)) {
                        if (IgnoreList::snooze(km, IgnoreList::SnoozeDuration::HOUR_1)) Theme::showToast("SNOOZED", "This one, for an hour", Theme::AMBER);
                        else Theme::showToast("NOT SNOOZED", "The snooze list is full", Theme::RED);
                    }
                } else if (uiSignalHitRange(tp.x, tp.y)) {
                    // IN RANGE: the log of what's here. Its BACK is the show.
                    lastTouch = now;
                    s_logFromSignal = true;
                    enterLog();
                } else if (uiSignalHitMode(tp.x, tp.y, tft.width(), tft.height())) {
                    // MODE: the step after the show is TERMINAL MODE, on the main screen.
                    lastTouch = now;
                    showToTerminal();
                } else if (uiSignalHitMonitor(tp.x, tp.y)) {
                    // The guest's real card. The show keeps a copy of the
                    // guest; the row is found again by its MAC.
                    lastTouch = now;
                    const uint8_t* mac = uiSignalStoryMac();
                    const Detection* d = nullptr;
                    for (uint8_t i = 0; mac && i < engine.logCount(); i++) {
                        const Detection* e = engine.logAt(i);
                        if (e && !memcmp(e->mac, mac, 6)) { d = e; break; }
                    }
                    if (d) { uiAlertSetRedacted(false); enterAlert(*d); }
                } else {
                    // Anywhere else: the remote comes up. Its NEXT skips.
                    lastTouch = now;
                    uiSignalOpenRemote(now);
                }
            }
            break;
        }
#endif
        case AppState::DIAGNOSTICS: {
            DiagnosticsInfo info;
            {
                int16_t a = 0, b = 0;
                info.hasRaw = true;
                info.rawTouching = sampleTouchRaw(a, b);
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
#if defined(CROWPANEL7)
            info.boardName = "CrowPanel 7";
#elif defined(CORES3)
            info.boardName = "M5Stack CoreS3";
#elif defined(TAB5)
            info.boardName = TAB5_NAME " LAB";
#elif defined(TOUCH_ON_DISPLAY_BUS)
            info.boardName = "AWOK";
#elif defined(STICKS3)
            info.boardName = "StickS3 LAB";
#elif defined(CARDPUTER_ADV)
            info.boardName = "Cardputer ADV LAB";
#elif defined(WIO_TRACKER_L2_PRO)
            info.boardName = "Wio Tracker L2 Pro";
#elif defined(TDECK_PLUS)
            info.boardName = "tdeck-plus LAB";
#elif defined(MEOWKIT)
            info.boardName = "meowkit LAB";
#elif defined(WS_S3_35)
#if defined(WS_S3_35B)
            info.boardName = "waveshare-s3-35b";
#else
            info.boardName = "waveshare-s3-35";
#endif
#elif defined(NMTECH28)
            info.boardName = "nmtech28 LAB";
#elif defined(WS_S3_AMOLED175)
            info.boardName = "ws-s3-amoled175 BETA";
#elif defined(FREENOVE_S3_35)
            info.boardName = "freenove-s3-35 BETA";
#elif defined(FREENOVE_S3_40)
            info.boardName = "freenove-s3-40";
#elif defined(WS_C5_35)
            info.boardName = "Waveshare C5 3.5";
#elif defined(ZLX_ESP32_2)
            info.boardName = "ZLX-ESP32-2";
#elif defined(WT32SC01)
            info.boardName = "wt32-sc01";
#elif defined(CYD35C)
            info.boardName = "cyd35c";
#elif defined(CYD40)
            info.boardName = "Hosyond CYD40";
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
            info.bgUs    = Theme::backgroundUs();
            info.lastScreenName = s_lastScreenName;
            info.lastScreenUs   = s_lastScreenUs;
            info.freeHeap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            info.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
#if defined(CYD_GPS)
            {
                const Gnss::Fix& f = Gnss::fix();
                const Gnss::Sky k = Gnss::sky();
                const uint32_t nowMs = millis();
                info.gpsShown = true;
                info.gpsGood = Gnss::good(); info.gpsBad = Gnss::bad();
                info.view = k.view; info.heard = k.heard; info.used = f.used;
                info.accM = f.accM; info.lat7 = f.lat7; info.lon7 = f.lon7;
                info.fixAgeMs = f.atMs ? nowMs - f.atMs : UINT32_MAX;
                info.fresh = Gnss::fresh(nowMs); info.faked = Gnss::faked();
                info.wdOn = Wardrive::enabled();
                info.wdState = (uint8_t)Wardrive::sdState(nowMs);
                info.wdWritten = Wardrive::written(); info.wdSkipped = Wardrive::skipped();
#if defined(WD_FLASH)
                {
                    static char kept[24];
                    snprintf(kept, sizeof kept, "%lu rows in flash", (unsigned long)Wardrive::count());
                    info.wdDropped = Wardrive::dropped(); info.wdFile = kept;
                }
#else
                info.wdDropped = Wardrive::dropped(); info.wdFile = Wardrive::sdFileName();
#endif
            }
#endif
            info.resetReason = resetReasonName();
            info.loopFree    = s_loopHeapFree;
            info.loopLargest = s_loopHeapLargest;
            info.otaSlot  = OtaCore::runningSlot();
            info.otaOther = OtaCore::otherVersion();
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
                    case HuntAct::TICK:  Settings::toggleHuntTick(); break;
                    case HuntAct::TURN:  engine.huntTurn(now); break;
                    case HuntAct::AGAIN: engine.huntAgain(now); uiHuntCardDone(); break;
                    case HuntAct::RING:
#if SQW_RING
                        if (TagRing::busy())                               Theme::showToast("RINGING...", "Still asking it", Theme::AMBER);
                        else if (TagRing::start(engine, engine.huntMac())) Theme::showToast("RINGING...", "Asking it to beep", Theme::AMBER);
                        else                                               Theme::showToast("CAN'T RING", "Bluetooth is busy", Theme::RED);
#endif
                        break;
                    case HuntAct::BACK:
                        if (engine.huntMeter().turning()) { engine.huntTurn(now); break; }
                        if (s_huntFromSquad) enterSquad(false, true); else enterClear();
                        break;
                    case HuntAct::STOP:
                    case HuntAct::DONE:
                        engine.clearHunt();
                        Theme::showToast(act == HuntAct::DONE ? "HUNT DONE" : "HUNT STOPPED", nullptr, Theme::CYAN);
                        if (s_huntFromSquad) enterSquad(false, true); else enterClear();
                        break;
                    default: break;
                }
            }
            break;
        }
#if defined(SENSE_CYD_APP)
        case AppState::SENSING: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiSensingTick(t, now, advance); pausedTitle(t, "WHILE OPEN"); });
            // A tap acts on release, where the finger went down.
            static bool sGesture = false;
            static int  sDownX = 0, sDownY = 0, sLastX = 0, sLastY = 0;
            // Asleep (SLEEP): the touch that wakes it does nothing else.
            if (s_senseDark) { if (touchJustUp) { senseWake(); lastTouch = now; sGesture = false; } break; }
            if (touchJustDown) { sGesture = true; sDownX = sLastX = tp.x; sDownY = sLastY = tp.y; }
            if (tp.valid) { sLastX = tp.x; sLastY = tp.y; }
            if (touchJustUp && sGesture && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                sGesture = false;
#if SENSE_RICH
                // A sideways drag of 60 px or more is a swipe to the next or
                // previous screen; anything else is a tap where it went down.
                const int sdx = sLastX - sDownX, sdy = sLastY - sDownY;
                if (sdx * sdx > 60 * 60 && sdx * sdx > 2 * sdy * sdy) { uiSensingSwipe(sdx < 0 ? 1 : -1); lastTouch = now; break; }
#endif
                const SensingTap tap = uiSensingTap(sDownX, sDownY, tft.width(), tft.height(), now);
                if (tap != SensingTap::NONE) lastTouch = now;
                if (tap == SensingTap::BACK) {
                    enterSettings();
                } else if (tap == SensingTap::RECAL) {
                    senseCydCommand("cal");
                    Theme::showToast("RECALIBRATING", "Keep the room still for 15 s", Theme::AMBER);
                } else if (tap == SensingTap::ADD_WIFI) {
                    // No saved network: straight to the list to add one. Leaving
                    // SENSING hands the radio back, which the add screen's scan needs.
                    enterWifiNets();
                } else if (tap == SensingTap::SLEEP) {
                    // The screen off; sensing runs on. A tap wakes it.
                    senseSleep();
                }
            }
            break;
        }
#endif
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
#if SQW_SERIOUS
                    else if (!Settings::seriousAsked()) { state = AppState::SERIOUS_ASK; transitionStart = millis(); }
#endif
                    else                           enterClear();
                }
            }
            break;
        }
#if SQW_SERIOUS
        case AppState::SERIOUS_ASK: {
            // The question, then (SERIOUS picked, once ever) the one page that
            // says where everything is. Squachy's own walkthrough does that job
            // for everybody else.
            if (s_seriousTour) {
                drawTwoBand([&](TFT_eSPI& t, bool) { Serious::tour(t); });
                if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS && Serious::tourHit(tp.x, tp.y)) {
                    lastTouch = now; s_seriousTour = false;
                    Settings::markSeriousToured();
                    FramePush::invalidate(); enterClear();
                }
                break;
            }
            drawTwoBand([&](TFT_eSPI& t, bool) { Serious::ask(t, now); });
            const int pick = touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS ? Serious::askHit(tp.x, tp.y, tft.width(), tft.height()) : -1;
            if (pick >= 0) { lastTouch = now; Settings::setSerious(pick == 1); FramePush::relook(); FramePush::invalidate(); if (pick == 1 && !Settings::seriousToured()) s_seriousTour = true; else enterClear(); }
            break;
        }
#endif
        case AppState::DIARY: {
            drawTwoBand([&](TFT_eSPI& t, bool) { uiDiaryTick(t, now, engine); });
            // Simple read-only info panel — any tap takes you back,
            // but for the one button that goes on to today.
            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                lastTouch = now;
                if (uiDiaryTodayHit(tp.x, tp.y, tft.width(), tft.height())) enterRecap(now, true);
                else if (s_settingsTrip) enterSettings();   // back to the list it was opened from
                else                goHome();
            }
            break;
        }
        case AppState::OUTFIT: {
            drawTwoBand([&](TFT_eSPI& t, bool advance) { uiOutfitTick(t, now, engine, advance); });
            // A tap on a costume puts it on, kept at once. BACK goes where
            // OUTFITS was opened from.
            if (touchJustDown && (now - lastTouch) > TOUCH_DEBOUNCE_MS) {
                lastTouch = now;
                if (uiOutfitTap(*canvas, tp.x, tp.y)) {
                    if (s_settingsTrip) enterSettings();
                    else                goHome();
                }
            }
            break;
        }
    }

    // Handed over to a screen that has not had its turn to draw. Only the ones
    // that draw whole, at once, on their first pass: the rest may say something
    // and then block, and that something has to go out.
    const bool undrawn = (state != drawnState || transitionStart != drawnAt) &&
                         (state == AppState::CLEAR || state == AppState::ALERT || state == AppState::LOG || state == AppState::HUNT ||
                          state == AppState::RAWSCAN || state == AppState::DESK || state == AppState::SETTINGS);

#if !defined(CYD35)
    // Police gear heard where no card may come up (HUNT, something being
    // typed): the strip goes over it, and the card follows when it is left.
    if (frameBufferOk && !undrawn && canvas == &frame && !engine.detectionPaused() && !Security::locked()) switch (state) {
        case AppState::BOOT: case AppState::COLOR_CHECK: case AppState::PIN_ENTRY: case AppState::LOCKED: case AppState::ALERT:
        case AppState::CLEAR: case AppState::DESK: case AppState::SIGNAL: case AppState::UPDATE: case AppState::SENSING: break;
        default: {
            const Detection* o = engine.owedAlert();
            if (!o || !PoliceCard::is(*o) || ownerSilenced(*o)) break;
            if (state == AppState::HUNT) PoliceCard::sides(*canvas, now); else PoliceCard::over(*canvas, now, *o);
        }
    }
    // Skipped on cyd35: this effect reads back already-drawn pixels to
    // shift them sideways, which is instant/reliable against the sprite
    // in RAM but would mean a live SPI readback from the panel itself
    // with no sprite buffer -- pixel readback (MISO) is a known-flaky
    // path on cheap SPI panels, not worth the risk for a 220ms cosmetic
    // transition effect.
    //
    // A screen that hands over at the end of its turn (a card closing back
    // into TERMINAL MODE's log) has already wiped the frame for the next one,
    // which has not drawn yet. That black picture used to go out, and the log's
    // rest then held it for a quarter of a second. The old picture stays up
    // instead, until the new screen has drawn: next pass, at once.
    //
    // frameBufferOk guards both: if a rotate ever failed to reallocate
    // `frame` (see the rotate handler above), canvas already points
    // straight at tft and every draw this frame already landed on the
    // real screen -- pushing `frame` here would just paint stale data
    // from the sprite we stopped using back over the top of it.
#if SENSE_ARENA
    // Sensing pushes its own two bands (drawTwoBand); half the buffer is not
    // a picture.
    if (frameBufferOk && !undrawn && !s_senseArenaOn
#else
    if (frameBufferOk && !undrawn
#endif
#if defined(BOOT_SIGNAL)
        // the boot intro has the frame buffer on loan and draws itself
        && !(s_bootIntro && s_introDirect)
#endif
        ) {
        // Between two menu pages the new one slides in, from the right going
        // deeper and from the left coming back. Everywhere else, the glitch.
        // Only pages that redraw whole every frame: the slide moves the frame.
        {
            auto page = [](AppState s) {
                return s == AppState::SETTINGS || s == AppState::POWER_SAVER || s == AppState::SECURITY || s == AppState::DETECTION_FILTER ||
                       s == AppState::MY_ALERTS || s == AppState::WIFI_NETS || s == AppState::WIFI_ADD || s == AppState::UPDATE || s == AppState::DIARY
#if SQUACH_MESH
                       || s == AppState::MESH_MENU
#endif
                       ;
            };
            static AppState was = AppState::CLEAR;
            static uint8_t wasPage = 0, wasDepth = 0;
            static uint32_t slideAt = 0;
            static bool back = false;
            const uint8_t pg = settingsPlace();
#if SQW_GRID
            const uint8_t depth = uiSettingsGridDepth();
            const bool up = depth < wasDepth;
#else
            const uint8_t depth = 0;
            const bool up = uiSettingsCurrentPage() == SettingsPage::MAIN || uiSettingsWentUp();
#endif
            if (state != was || (state == AppState::SETTINGS && pg != wasPage)) {
                slideAt = page(state) && page(was) ? now : 0;
                back = state == AppState::SETTINGS && (was != AppState::SETTINGS || up);
                was = state; wasPage = pg; wasDepth = depth;
            }
            if (slideAt && now - slideAt < 170) Theme::drawTransitionSlide(frame, now - slideAt, 170, back);
            else if (!slideAt && now - transitionStart < TRANSITION_MS) Theme::drawTransitionGlitch(frame, now - transitionStart, TRANSITION_MS);
        }
#if SQW_KEYCURSOR
        stickDrawCursor(frame, now);
#endif
#if defined(SQW_SMALL)
        stickHint(frame, now);
#endif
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
        if (now - transitionStart >= TRANSITION_MS) {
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
                          (long)SQW_PUSH_ROWS());
#endif
            const volatile uint32_t* ak = advertKinds();
            Serial.printf("[frame] avg %lu.%lu ms (%lu fps, loop %lu/s)  push %lu.%lu ms (%ld rows)  screen %u  bg %u  heap %lu/%lu  wifi %lu  ble %lu/s  adv %lu  kinds %lu/%lu/%lu/%lu/%lu  det %lu\n",
                          (unsigned long)(s_frameUsAvg / 1000), (unsigned long)((s_frameUsAvg / 100) % 10),
                          (unsigned long)(1000000UL / s_frameUsAvg), (unsigned long)loopsPerS,
                          (unsigned long)(s_pushUsAvg / 1000), (unsigned long)((s_pushUsAvg / 100) % 10), (long)SQW_PUSH_ROWS(),
                          (unsigned)state, (unsigned)Settings::background(), (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                          (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                          (unsigned long)wifiFramesSeen(), (unsigned long)advertRate(), (unsigned long)advertsSeen(),
                          (unsigned long)ak[0], (unsigned long)ak[1], (unsigned long)ak[2], (unsigned long)ak[3], (unsigned long)ak[4],
                          (unsigned long)engine.lifetimeTotal());
        }
    }
#if CROWD_BENCH
    CrowdBench::noteFrame(micros() - frameStartUs, s_pushAccumUs);
#endif

    // ---- power saver ------------------------------------------------------
    // Both timers hang off lastTouch, which every screen already maintains.
    // They are separate settings because they are very different impositions:
    // slowing the animation down is barely noticeable, and blanking the screen
    // is not, so most people will want them on different clocks.
    {
        const uint32_t idleMs = now - lastTouch;

        // An alert has to be visible. A detector that dims itself and then
        // hides the thing it just found is worse than one with no saver at all.
        const bool alerting = (state == AppState::ALERT || state == AppState::WATCH_ALERT);
        const uint16_t timeoutSec = Settings::screenTimeoutSec();
        // Desk mode is a clock; a clock that goes dark is not there.
        bool wantDim = timeoutSec && idleMs > (uint32_t)timeoutSec * 1000UL &&
                       !(Settings::wakeOnAlert() && alerting) && state != AppState::DESK &&
                       !(state == AppState::HUNT && uiHuntHolds(now, engine));   // nobody touches it while walking with it
#if defined(TWATCH_S3)
        // On the cable the watch stays lit; on battery the timeout always runs
        // (see Settings::screenTimeoutSec), unless it is set to NEVER.
        if (s_onUsb) wantDim = false;
#endif
#if SQW_POCKET
        // POCKET MODE, which beats the cable, the desk and a timeout of NEVER.
        // Only the button ends it (pocketPress); a touch never does.
        //
        // Things that need to be seen borrow the screen without ending it:
        // an alert card for as long as it is up on its own (ten seconds; a
        // WATCH card, which waits for a tap, goes dark with the card still
        // on it), a squad member's update offer or invite for its countdown,
        // and the first-time note. Then it is dark again, no Squachy after.
        {
            const uint32_t shownAt = state == AppState::WATCH_ALERT ? watchAlertStart : alertStart;
            const bool alertLit = alerting && Settings::wakeOnAlert() &&
                                  (int32_t)(now - shownAt) < (int32_t)(state == AppState::ALERT ? alertStaysMs() : ALERT_AUTO_DISMISS_MS) &&
                                  (int32_t)(shownAt - s_crownPressAt) > 0;
            const bool askLit  = state == AppState::NUDGE || state == AppState::INVITE;
            const bool noteLit = s_pocketNoteUntil && (int32_t)(s_pocketNoteUntil - now) > 0;
            if (!noteLit) s_pocketNoteUntil = 0;
            if (s_crownDark) wantDim = !alertLit && !askLit && !noteLit;
        }
#endif
        const bool policeUp = state == AppState::ALERT && uiAlertPolice();
        if (policeUp) policeAgain(now - alertStart);
        const bool lit = policeUp && !Clock::night();
        if (wantDim != s_screenDimmed || lit != s_policeLit) {
            s_screenDimmed = wantDim;
            s_policeLit = lit;
            applyBrightness();
#if SQW_POCKET
            if (s_crownDark) Serial.println(wantDim ? "[pocket] screen dark" : "[pocket] screen lit for an alert");
#endif
        }

        // Auto-lock, on the saver's idle clock: after N idle minutes, or the
        // moment the saver dims the screen. Never out of the boot, a PIN being
        // typed, or an alert that is still up.
        if (Security::enabled() && !Security::locked() &&
            state != AppState::BOOT && state != AppState::COLOR_CHECK && state != AppState::PIN_ENTRY &&
            state != AppState::ALERT) {
            const uint32_t lockMs = Security::autoLockIdleMs();
            if ((lockMs && idleMs >= lockMs) || (Security::autoLockOnSleep() && s_screenDimmed)) {
                if (onRawScanScreen()) engine.stopRawScan();
                Security::lock();
                enterLocked();
            }
        }

        // Hold the loop to the chosen rate once idle. delay() hands the core
        // to the RTOS idle task, which parks it in WAITI -- a real saving
        // because the clock gates, though not the same order as a true light
        // sleep, which this firmware cannot take while the radio is scanning.
        //
        // Note which way this points: the slack being given back only exists
        // because the panel push is fast. On the 40 MHz build there is no idle
        // time left to hand over, so the faster SPI clock is what makes this
        // saving possible rather than something to trade against it.
#if defined(TWATCH_S3)
        // Asleep, the loop only needs to hear the radios and feel a tap:
        // ten passes a second is plenty, and the rest of the time is idle.
        if (s_panelAsleep) {
            const uint32_t spentUs = micros() - frameStartUs;
            if (spentUs < 100000UL) restWait((100000UL - spentUs) / 1000UL);
        }
#endif
        const uint8_t fps = Settings::idleFps();
        uint32_t budgetUs = 0;
        if (fps && idleMs > (uint32_t)Settings::idleAfterSec() * 1000UL) budgetUs = 1000000UL / fps;
        // TERMINAL MODE at rest: whichever is slower, its pace or the saver's.
        const uint32_t restUs = terminalRestBudgetUs(now, idleMs);
        if (restUs > budgetUs) budgetUs = restUs;
        if (undrawn) budgetUs = 0;   // the next screen has not been seen yet
        if (budgetUs) {
            const uint32_t spentUs = micros() - frameStartUs;
            if (spentUs < budgetUs) {
                restWait((budgetUs - spentUs) / 1000UL);
            }
        }
    }

    // The light on the back reads the state machine rather than being told
    // about transitions, so there is no exit path it can miss.
    {
        StatusLight::Context lc;
        lc.alert      = (state == AppState::ALERT);
        lc.alertColor = Theme::colorFor(lastAlertType);
        {   // police gear: red and blue, with its card and before it, then now and again while it is around
            const Detection* o = engine.owedAlert();
            lc.police     = (state == AppState::ALERT && uiAlertPolice()) || (o && PoliceCard::is(*o) && !ownerSilenced(*o));
            lc.policeNear = PoliceCard::near();
        }
        // A fox caught on the HUNT gauge flashes the light green, the same
        // three flashes a detection gets in its own colour.
        if (state == AppState::HUNT && uiHuntCaught()) { lc.alert = true; lc.alertColor = Theme::GREEN; }
        if (s_signalLightUntil && (int32_t)(s_signalLightUntil - now) <= 0) s_signalLightUntil = 0;
        if (state == AppState::SIGNAL && s_signalLightUntil) lc.alert = true;   // a serious catch on the show
        if (uiDeskChime(now)) { lc.alert = true; lc.alertColor = Theme::GREEN; }
        if (state == AppState::DESK && uiDeskAlertUp(now)) { lc.alert = true; lc.alertColor = Theme::colorFor(uiDeskAlertDetection()->type); }
#if SQUACH_MESH
        lc.unread     = MeshTalk::inbox().unread;
        lc.visiting   = Squachy::visiting();
#else
        lc.unread     = false;
        lc.visiting   = false;
#endif
        lc.update = 0;
        {
            const OtaBle::State  b = OtaBle::state();
            const OtaWifi::State w = OtaWifi::state();
            if (b == OtaBle::State::DONE || w == OtaWifi::State::DONE) lc.update = 2;
            else if (b == OtaBle::State::FAILED || w == OtaWifi::State::FAILED) lc.update = 3;
            else if (b == OtaBle::State::RECEIVING || b == OtaBle::State::VERIFYING ||
                     w == OtaWifi::State::CONNECTING || w == OtaWifi::State::CHECKING ||
                     w == OtaWifi::State::DOWNLOADING || w == OtaWifi::State::VERIFYING) lc.update = 1;
        }
        lc.quiet        = (state == AppState::LOCKED || state == AppState::PIN_ENTRY);
        lc.screenDimmed = s_screenDimmed;
        lc.screenDark   = s_screenDimmed && Settings::dimLevel() == 0;
        StatusLight::tick(now, lc);
#if defined(CROWPANEL7)
        // Every pass in every state, so the chirp's OFF lands whatever
        // screen the alert opened.
        CrowBuzzer::tick();
#endif
    }
    prevTouchValid = tp.valid;
}
