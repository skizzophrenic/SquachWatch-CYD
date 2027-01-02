// SquachWatch-CYD — SD log implementation
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include "film_sound.h"
#include "sd_log.h"
#include "log_share.h"
#include "sd_save.h"
#include <SPI.h>
#include "outfit_pack.h"
#include "frame_push.h"   // busLock(): the card shares the panel's bus
#if defined(WIO_TRACKER_L2_PRO)
#include "wio_l2.h"
#endif

// sdBusRestore() (sd_log.h): set when the card took the original board's own wire.
static bool s_ownBus = false;
#if defined(SQUACHSIM)
void sdBusRestore() { (void)s_ownBus; }   // the emulator and the Cardputer Zero app: no SPI engine
#else
void sdBusRestore() { if (s_ownBus) spiAttachMISO(SPI.bus(), 19); }
#endif
#include "sd_row.h"
#include "clock.h"
#include "alley_bg.h"
#include "pack_shelf.h"
#include "gps_find.h"
#if defined(CYD_GPS)
#include "gnss.h"
#endif
#include <SD.h>
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(NMTECH28)
// The Freenove S3's slot (and the MeowKit's, the Wio's and the NMTech 2.8's) is wired for SDMMC, not SPI: every card call in this
// file goes through CARD, which is SD_MMC there and SD everywhere else. Both
// are an fs::FS, so open/remove/cardSize read the same either way.
#include <SD_MMC.h>
#define CARD SD_MMC
#else
#define CARD SD
#endif
#if defined(CONFIG_IDF_TARGET_ESP32) && !defined(SQUACHSIM)
#include <diskio_impl.h>
#include <soc/gpio_sig_map.h>
// The original board's card has wires of its own but no SPI engine of its own:
// the screen sends on the same one, and the pin matrix put every byte drawn on
// the card's clock and data wires as well, two to four times as fast as a card
// is made for. It is not chosen then and should not care, and many do not. Some
// hang: a good 32 GB card was gone at the first read after six seconds of
// drawing, held its answer wire down and heard nothing more until the power was
// cut (2.8" ILI9341, 2027-01-01). So the two wires are joined to the engine only
// while the card is spoken to, and rest the whole of the time between. Done
// under the file system, where everything that wants the card comes through.
DSTATUS ff_sd_initialize(uint8_t pdrv);                                             // the SD library's own (sd_diskio.cpp)
DSTATUS ff_sd_status(uint8_t pdrv);
DRESULT ff_sd_read(uint8_t pdrv, uint8_t* buffer, DWORD sector, UINT count);
DRESULT ff_sd_write(uint8_t pdrv, const uint8_t* buffer, DWORD sector, UINT count);
DRESULT ff_sd_ioctl(uint8_t pdrv, uint8_t cmd, void* buff);
static void cardWires(bool on) {
    if (!s_ownBus) return;
    if (on) {
        // The answer wire too: the intro's fast push gives it to the screen's
        // pin (sdBusRestore() in sd_log.h), and with HUMAN SENSING opened during
        // the intro the card did not come back after the visit.
        pinMatrixInAttach(19, VSPIQ_IN_IDX, false);
        pinMatrixOutAttach(18, VSPICLK_OUT_IDX, false, false); pinMatrixOutAttach(23, VSPID_OUT_IDX, false, false);
        return;
    }
    // Eight clocks with the card no longer chosen: only then does it let go of
    // its answer wire. The library leaves them out, and it was the screen's own
    // traffic that happened to give them.
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0)); SPI.transfer(0xFF); SPI.endTransaction();
    digitalWrite(18, LOW); digitalWrite(23, HIGH);
    pinMatrixOutDetach(18, false, false); pinMatrixOutDetach(23, false, false);
}
struct CardWires { CardWires() { cardWires(true); } ~CardWires() { cardWires(false); } };
[[maybe_unused]] static void cardGate(uint8_t drive) {
    static const ff_diskio_impl_t GATED = {
        [](BYTE d) -> DSTATUS { CardWires w; return ff_sd_initialize(d); },
        [](BYTE d) -> DSTATUS { CardWires w; return ff_sd_status(d); },
        [](BYTE d, BYTE* b, uint32_t at, UINT n) -> DRESULT { CardWires w; return ff_sd_read(d, b, at, n); },
        [](BYTE d, const BYTE* b, uint32_t at, UINT n) -> DRESULT { CardWires w; return ff_sd_write(d, b, at, n); },
        [](BYTE d, BYTE c, void* b) -> DRESULT { CardWires w; return ff_sd_ioctl(d, c, b); } };
    if (drive != 0xFF) ff_diskio_register(drive, &GATED);
    cardWires(false);
}
static void cardEnd() { cardWires(true); CARD.end(); cardWires(false); }            // it says goodbye to the card
#else
static void cardEnd() { CARD.end(); }
#endif
#include <stdio.h>
// The Phantoms define CYD (they ARE a CYD) but still need this reference,
// because their touch shares the display's bus and SdLog::begin() has to hand
// SD the display's own SPI instance -- see the comment on that branch below.
// NM_CYD_C5 (and so WS_C5_35) also needs the `tft` reference: its branch below
// hands SD the display's own SPI instance. The NM-CYD-C5 env gets here via its
// -DRLPHANTOM_R, but the Waveshare C5 build does not set that flag, so key the
// reference on NM_CYD_C5 directly rather than relying on RLPHANTOM_R.
#if (!defined(CYD) || defined(RLPHANTOM) || defined(RLPHANTOM_R) || defined(NM_CYD_C5)) && !defined(TAB5)   // the Tab5 has its own slot and no TFT_eSPI to lend it
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>
// The single TFT_eSPI instance main.cpp already owns and has already
// init()'d by the time SdLog::begin() runs (see the comment below for
// why AWOK/cyd35 specifically need this reference).
extern TFT_eSPI tft;
#endif

// CYD SD card CS — see docs/PINOUT.md. AWOK: CS=14 on the on-board
// slot, sharing the DISPLAY'S VSPI bus (18/23/19). GPIO5 on this board
// is TFT_RST — reusing the CYD's CS=5 would fight the display. cyd35
// does NOT share its display's bus: the slot is wired to 18/19/23 with CS 5,
// like the original CYD's (Sunton's schematic, and LCDwiki's E32R35T table).
// See the CYD35 branch in begin().
//
// ZLX-ESP32-2:
// SD CS = GPIO27; LCD CS = GPIO10.
// LCD and SD share SCK6, MOSI7 and MISO2.
// Touch uses its independent software-SPI bus.
// This condition must precede NM_CYD_C5 because the ZLX build
// also defines NM_CYD_C5 to reuse common ESP32-C5 code.
//
// NM-CYD-C5: CS=10, on the DISPLAY's bus (SCK 6, MISO 2, MOSI 7), from
// RockBase's connections.md. Not 5 -- GPIO5 on this board is the GPS header's
// UART, and the card simply never answers.
// Waveshare ESP32-C5-Touch-LCD-2.8: CS=23, on the display's bus (SCK 6,
// MISO 8, MOSI 7), per Waveshare's pin table. It takes the NM-CYD-C5's
// shared-bus branch below.
#if defined(CORES3)
    #define SD_CS_PIN 4
#elif defined(AWOK)
    #define SD_CS_PIN 14
#elif defined(WAVESHARE_C5)
    #define SD_CS_PIN 23
#elif defined(WS_C5_35)
    // Waveshare C5 3.5": SD CS 9 on the display's shared bus (SCK 6/MISO 2/MOSI 7).
    #define SD_CS_PIN 9
#elif defined(ZLX_ESP32_2)
    // This condition must precede NM_CYD_C5 because the ZLX build
    // also defines NM_CYD_C5 to reuse common ESP32-C5 code.
    #define SD_CS_PIN 27
#elif defined(NM_CYD_C5)
    #define SD_CS_PIN 10
#elif defined(CARDPUTER_ADV)
    #define SD_CS_PIN 12   // SCK 40, MISO 39, MOSI 14: the EXT screen's bus
    extern SPIClass g_cardSpi;   // main.cpp, the EXT screen's
#elif defined(TDECK_PLUS)
    #define SD_CS_PIN 39   // on the display's bus (40/38/41), per LilyGo's utilities.h
#elif defined(TAB5)
    #define SD_CS_PIN 42   // the Tab5's own SPI-mode slot: SCK 43, MOSI 44, MISO 39 (M5Stack's example; proven on the bench 2026-12-21)
#elif defined(M5TOUGH)
    #define SD_CS_PIN 4    // on the display's bus (23/38/18), per M5GFX's board setup
#else
    #define SD_CS_PIN 5
#endif

// Room for two open files, not the library's default five. The FAT driver
// reserves a 4 KB sector buffer per file slot up front, so five slots want a
// 25 KB block -- more than is left once both radios are up (largest block
// measured at 18 KB on the RL Phantom). This log has one file open at a time,
// plus a directory handle while it prunes old days (directories are not slots).
// ONE slot on a board without PSRAM (2026-12-21): the whole mount is one block
// of volume 4.2 KB + 4.2 KB a slot + 2 KB of paths, and the second slot was
// 4.2 KB of the CYD's last 7 KB. The card's users take turns for it: this log
// parks the Theater's reel while it appends (Theater::reelPark), the Theater
// closes the reel around its own side reads, and Alley Cat's pack is open only
// inside a frame. A copy onto the card (art_packs.cpp) holds the slot, so a
// detection caught during one is not logged.
#if defined(BOARD_HAS_PSRAM)
static const uint8_t SD_MAX_FILES = SQW_FILM_SOUND ? 3 : 2;   // a film's soundtrack holds one of its own
#else
static const uint8_t SD_MAX_FILES = 1;
#endif
// Weak: a build without theater.cpp still links, and then nothing is parked.
namespace Theater { bool reelPark() __attribute__((weak)); void reelUnpark() __attribute__((weak)); }

#if SQW_ART_PACK && !defined(AWOK)
// Does the card take a write and give it back? Opening it only proves a read
// or two. Some cards open at 20 MHz and then lose every write (issue #237), and
// nothing ever tried them slower. A full card is not a slow one.
[[maybe_unused]] static bool cardKeeps() {
    static const char P[] = "/sd/sqwtest.tmp";
    uint8_t out[64], in[64];
    for (uint8_t i = 0; i < sizeof out; i++) out[i] = (uint8_t)(i * 37 + millis());
    int fd = ::open(P, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    bool ok = fd >= 0 && ::write(fd, out, sizeof out) == (ssize_t)sizeof out;
    const bool full = !ok && errno == ENOSPC;
    if (fd >= 0 && ::close(fd) != 0) ok = false;
    if (ok) {
        fd = ::open(P, O_RDONLY);
        ok = fd >= 0 && ::read(fd, in, sizeof in) == (ssize_t)sizeof in && !memcmp(in, out, sizeof in);
        if (fd >= 0) ::close(fd);
    }
    ::unlink(P);
    return ok || full;
}
#endif

bool SdLog::begin(bool early) {
    if (_ready) return true;
#if defined(WT32SC01)
    return false;   // SC01: GPIO18/19 are the touch chip's I2C and 23 the backlight; no SD in this port
#endif
#if defined(TWATCH_S3) || (defined(SQW_SMALL) && !defined(CARDPUTER_ADV))   // the Cardputer's slot: see below
    return false;   // no card slot; GPIO19/20 are the S3's USB pins
#endif
#if defined(WS_S3_AMOLED175)
    // Not brought up: the card slot's pins have not been checked against the
    // schematic and could sit on the panel's or the touch's lines. No log.
    return false;
#endif
#if defined(CROWPANEL7)
    // A slot, but not brought up in this port: it shares GPIO 4/5/6 with the
    // I2S amplifier behind a switch on the board (K1), and the tested unit
    // sits on the amplifier. So no log and no wipe of it here.
    return false;
#endif
    // INTERNAL SRAM, not whatever pool happens to have the biggest block in
    // it: what a failed mount runs out of is the driver's own buffers, and
    // those are internal. MALLOC_CAP_8BIT alone also matches PSRAM on the
    // boards that build with -DBOARD_HAS_PSRAM, so on those this line used to
    // print a megabyte-scale number and say nothing at all about the pool the
    // mount was actually short of. See the note at the top of detection.cpp.
    Serial.printf("[sd] mounting: heap %lu, largest block %lu\n", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
#if defined(MEOWKIT)
    // The MeowKit's slot is SDMMC with one data line wired: CLK 47, CMD 48,
    // D0 21 (the maker's pin map). 1-bit only, so no 4-bit try first.
    SD_MMC.setPins(47, 48, 21);
    if (!SD_MMC.begin("/sd", true, false, SDMMC_FREQ_DEFAULT, SD_MAX_FILES)) {
#elif defined(WIO_TRACKER_L2_PRO)
    bool mounted = SD_MMC.setPins(2, 3, 1) && SD_MMC.begin("/sd", true, false, SDMMC_FREQ_DEFAULT, SD_MAX_FILES);
    if (!mounted && WioL2::cardRestart()) {
        SD_MMC.end();
        mounted = SD_MMC.begin("/sd", true, false, SDMMC_FREQ_DEFAULT, SD_MAX_FILES);
        Serial.printf("[sd] a card is in but did not answer; after its power was off for a moment it %s\n", mounted ? "does" : "still does not");
    }
    if (!mounted) {
#elif defined(NMTECH28)
    // SDMMC, one bit wide: CLK 11, CMD 10, D0 9, as the stock firmware's SD
    // test mounts it (SD_MMC.setPins(11, 10, 9), then begin in 1-bit mode).
    SD_MMC.setPins(11, 10, 9);
    if (!SD_MMC.begin("/sd", true, false, SDMMC_FREQ_DEFAULT, SD_MAX_FILES)) {
#elif defined(FREENOVE_S3) || defined(FREENOVE_S3_35)
    // SDMMC on the S3's GPIO matrix. Pins from Freenove's own SDMMC sketch and
    // the schematic: CLK 38, CMD 40, D0 39, D1 41, D2 48, D3 47 on the 2.8",
    // CLK 5, CMD 4, D0 6, D1 7, D2 2, D3 3 on the 3.5", each with a 10K
    // pull-up on the board. 4-bit first; if a card will not start that way,
    // 1-bit (CLK/CMD/D0 only) before giving up, and the log says which.
#if defined(WS_S3_35)
    // The Waveshare 3.5": 1-bit only (CLK 11, CMD 10, D0 9), per its schematic.
    SD_MMC.setPins(11, 10, 9);
#elif defined(FREENOVE_S3_35)
    SD_MMC.setPins(5, 4, 6, 7, 2, 3);
#else
    SD_MMC.setPins(38, 40, 39, 41, 48, 47);
#endif
    bool mounted = SD_MMC.begin("/sd", false, false, SDMMC_FREQ_DEFAULT, SD_MAX_FILES);
    if (!mounted) {
        SD_MMC.end();
#if defined(WS_S3_35)
        SD_MMC.setPins(11, 10, 9);
#elif defined(FREENOVE_S3_35)
        SD_MMC.setPins(5, 4, 6);
#else
        SD_MMC.setPins(38, 40, 39);
#endif
        mounted = SD_MMC.begin("/sd", true, false, SDMMC_FREQ_DEFAULT, SD_MAX_FILES);
        if (mounted) Serial.println("[sd] 4-bit did not start; mounted 1-bit");
    }
    if (!mounted) {
#elif defined(CYD35)
    // (The RL Phantom used to land here too, and its SD card never worked as
    // a result: the card is on 18/19/23, and the display's SPI engine never
    // clocked those pins. Its display now runs on HSPI -- see its user setup
    // -- so it takes the original board's branch below with a bus of its own.)
    // The RL Phantom landed here for the same reason cyd35 does, and it cost a
    // tester an evening: its resistive touch chip sits on the DISPLAY's bus, so
    // the extra pins this attaches corrupt MISO for every touch read afterwards.
    // The symptom is precise and was reported exactly as described below --
    // the 4-corner calibration works (it runs BEFORE engine.init() brings SD up)
    // and touch is dead on the very next screen. Not a bad calibration blob: a
    // corrupted bus underneath a perfectly good one.
    //
    // SD.begin(csPin) defaults its SPIClass& parameter to the Arduino
    // *global* `SPI` object -- a separate, never-begun C++ instance
    // from TFT_eSPI's own internal one, even though both ultimately
    // target the same VSPI hardware. SDFS::begin() (ESP32 core's
    // SD.cpp) unconditionally calls that object's own spi.begin() with
    // NO arguments; for a never-begun SPIClass, SPIClass::begin() falls
    // back to the compiled-in esp32dev board defaults -- SCK=18,
    // MISO=19, MOSI=23 -- regardless of this board's real shared-bus
    // pins (14/13/12 here). Root-caused on real cyd35 hardware: those
    // extra pins get ADDITIONALLY attached to VSPI's signals via the
    // GPIO matrix (spiAttachSCK() etc. are additive, not exclusive),
    // corrupting MISO for every touch read afterward even though the
    // display's write-only path looked completely fine.
    //
    // Passing TFT_eSPI's own already-init()'d SPI instance instead
    // makes SDFS::begin()'s internal spi.begin() call a genuine no-op
    // (SPIClass::begin() returns immediately if already begun -- see
    // its own guard), so nothing extra ever gets attached to the bus.
    //
    // AWOK deliberately does NOT get this treatment despite sharing
    // the same VSPI-bus shape: real hardware regression testing showed
    // its touch stops responding once SD.begin() runs with the shared
    // instance passed in (SD.begin() still attempts real transactions
    // over that peripheral even though `begin()` itself becomes a
    // no-op, and AWOK's touch chip is apparently more sensitive to
    // that than cyd35's) -- so it keeps the plain no-args SD.begin()
    // below, same as before this fix existed.
    //
    // ...and on the 3.5" that was the bug, the same one the RL Phantom had:
    // the slot is not on the display's pins at all. It is wired to 18/19/23
    // with CS 5, and the display's SPI engine (VSPI, routed to 14/13/12)
    // never clocked those, so the card never answered ("Select Failed").
    // So the card gets the other engine, HSPI, routed to its own pins. Nothing
    // is added to VSPI, so the display and the touch on it are untouched.
    // Its own instance, never the global `SPI`: that one is VSPI too.
    // CYD35C lands here too: the same board with I2C touch, the same slot.
    static SPIClass sdSpi(HSPI);
    sdSpi.begin(18, 19, 23, SD_CS_PIN);  // SCK, MISO, MOSI, CS
    if (!SD.begin(SD_CS_PIN, sdSpi, 4000000, "/sd", SD_MAX_FILES)) {
#elif defined(NM_CYD_C5)
    // Same shape as cyd35 above, and for the same reason: the card is on the
    // DISPLAY's SPI bus here (SCK 6, MISO 2, MOSI 7), so it gets TFT_eSPI's
    // already-begun instance and nothing extra is ever attached to the bus.
    //
    // It matters more on this board than the comment above suggests, because
    // -DRLPHANTOM_R sends it to the #else branch otherwise, and that branch
    // runs SPI.begin(18, 19, 23, 5) -- pins chosen for the original CYD's
    // dedicated SD bus. Two separate faults on a C5: those are not this
    // board's SD pins, so the card never answers (observed:
    // "Card Failed! cmd: 0x00" and then "no card, or it did not answer"
    // with a working card inserted); and GPIO23 is this board's TFT_CS, so
    // the additive GPIO-matrix attach the comment above warns about lands on
    // the display's own chip select.
    if (!SD.begin(SD_CS_PIN, tft.getSPIinstance(), 4000000, "/sd", SD_MAX_FILES)) {
#elif defined(M5TOUGH)
    // The M5Stack Tough's slot is on the DISPLAY's bus (SCLK 18, MISO 38, MOSI
    // 23, CS 4): the same shared-bus treatment as the T-Deck and the C5, so
    // TFT_eSPI's own already-begun instance and nothing extra attached.
    if (!SD.begin(SD_CS_PIN, tft.getSPIinstance(), 4000000, "/sd", SD_MAX_FILES)) {
#elif defined(TDECK_PLUS)
    // The T-Deck's slot is on the DISPLAY's bus too (SCK 40, MISO 38, MOSI 41,
    // CS 39), with the SX1262 beside it on CS 9: the same shared-bus treatment
    // as the C5 above, TFT_eSPI's own instance and nothing extra attached.
    if (!SD.begin(SD_CS_PIN, tft.getSPIinstance(), 4000000, "/sd", SD_MAX_FILES)) {
#elif defined(CARDPUTER_ADV)
    // The slot shares SCK 40 and MOSI 14 with the EXT screen (main.cpp), so
    // both use one SPIClass on one host: two hosts on the same pins fight in
    // the GPIO matrix. The EXT panel's CS is parked high first, so a panel
    // that was never switched on does not listen in.
    pinMode(5, OUTPUT); digitalWrite(5, HIGH);
    g_cardSpi.begin(40, 39, 14, -1);
    if (!SD.begin(SD_CS_PIN, g_cardSpi, 4000000, "/sd", SD_MAX_FILES)) {
#elif defined(TAB5)
    // The slot is on pads of its own, nothing else shares them, and SDMMC does not
    // answer there: SPI mode at 25 MHz. Bench: 1.6 MB/s read, plenty for the films.
    SPI.begin(43, 39, 44, SD_CS_PIN);   // SCK, MISO, MOSI, CS
    if (!SD.begin(SD_CS_PIN, SPI, 25000000, "/sd", SD_MAX_FILES)) {
#elif defined(CORES3)
    // CoreS3 variant pins. M5GFX releases LCD D/C (GPIO35) for card MISO.
    SPI.begin(SCK, MISO, MOSI, SD_CS_PIN);
    if (!SD.begin(SD_CS_PIN, SPI, 4000000, "/sd", SD_MAX_FILES)) {
#elif defined(AWOK)
    if (!SD.begin(SD_CS_PIN, SPI, 4000000, "/sd", SD_MAX_FILES)) {
#else
    // Original board only: a genuinely separate, dedicated SD bus (not
    // shared with the display), so it does need its own explicit begin()
    // -- SD.begin()'s internal default-pin fallback happens to match
    // this board's real wiring too, but stay explicit for clarity.
    SPI.begin(18, 19, 23, SD_CS_PIN);  // SCK, MISO, MOSI, CS
    s_ownBus = true;
#if defined(CONFIG_IDF_TARGET_ESP32) && !defined(SQUACHSIM)
    cardWires(true);                   // after HUMAN SENSING too: SPI.begin() does nothing the second time
    uint8_t drive = 0xFF; ff_diskio_get_drive(&drive);   // the one SD.begin() is about to take
#endif
#if SQW_ART_PACK
    // 20 MHz where the card has this bus to itself, for ALLEY CAT: its
    // picture is read off the card every frame, 61,440 bytes, which took
    // 139 ms at 4 MHz and 38 ms at 20 (soak board, 2026-12-05; asking for
    // more than 20 changed nothing). A card that will not start that fast
    // gets the old 4 MHz, and the log says which it got.
    bool mounted = SD.begin(SD_CS_PIN, SPI, 20000000, "/sd", SD_MAX_FILES);
    if (!mounted) {
        SD.end();
        mounted = SD.begin(SD_CS_PIN, SPI, 4000000, "/sd", SD_MAX_FILES);
        if (mounted) Serial.println("[sd] the card would not run at 20 MHz; mounted at 4");
    } else if (!early && !cardKeeps()) {
        SD.end();
        mounted = SD.begin(SD_CS_PIN, SPI, 4000000, "/sd", SD_MAX_FILES);
        if (mounted) Serial.printf("[sd] the card lost a write at 20 MHz; at 4 it %s\n", cardKeeps() ? "keeps them" : "does too: locked?");
    }
#else
    const bool mounted = SD.begin(SD_CS_PIN, SPI, 4000000, "/sd", SD_MAX_FILES);
#endif
#if defined(CONFIG_IDF_TARGET_ESP32) && !defined(SQUACHSIM)
    cardGate(mounted ? drive : 0xFF);
#endif
    if (!mounted) {
#endif
        // Said out loud either way: a board with no card, or a card on the
        // wrong pins, ran exactly like one that was logging, and the only
        // way to tell was to pull the card and look.
        Serial.println("[sd] no card, or it did not answer: nothing will be logged");
        Serial.printf("[sd] after: heap %u, largest block %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        _ready = false;
        if (early) return false;
#if SQW_PACK_SHELF || (defined(TAB5) && !defined(CROWPANEL_P4))
        AlleyBg::cardMounted(); Wear::look();   // no card, but the pack may be in the board's own flash (or its firmware)
#endif
        return false;
    }
    Serial.printf("[sd] card mounted: %llu MB (heap %u, largest %u)\n", (unsigned long long)(CARD.cardSize() >> 20),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    _ready = true;
    if (early) return true;
    openDaily();
    AlleyBg::cardMounted(); Wear::look();   // the art packs (ALLEY CAT, his 3D outfits)
    Serial.printf("[sd] after the pack: heap %u, largest %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return true;
}

void SdLog::openDaily() {
    if (!_ready) return;
    // Named for the local date once the clock is trusted. A guessed clock
    // gets the nodate file, because its date can be days behind.
    _day = Clock::trusted() ? Clock::localDay() : 0;
    SdRow::fileName(_filename, sizeof(_filename), _day);
    // Say what is already on the card for today. Mounting proves the card
    // answers; it does not prove a single row ever reached it, and until this
    // line existed the only way to tell the two apart was to pull the card.
    // On every board now: the 3.5" had a card that mounted and logged nothing,
    // and serial said only "card mounted".
    FramePush::busLock();
    File f = CARD.open(_filename, FILE_READ);
    if (f) { Serial.printf("[sd] %s: %lu bytes already\n", _filename, (unsigned long)f.size()); f.close(); }
    else   { Serial.printf("[sd] %s: new file\n", _filename); }
    FramePush::busUnlock();
}

void SdLog::logEvent(const Detection& d) { logEvents(&d, 1, 0, 1); }

// One row as it goes on the card.
static void rowOf(const Detection& d, char* line, size_t cap) {
#if defined(CYD_GPS)
    // Where the board is now. The queue drains on the loop task within a
    // frame or two of the detection, so this is where it was seen.
    SdRow::line(line, cap, d,
                Clock::trusted() ? Clock::nowEpoch() : 0, millis(),
                gpsHere() ? &Gnss::fix() : nullptr, Gnss::faked(), millis());
#else
    SdRow::line(line, cap, d,
                Clock::trusted() ? Clock::nowEpoch() : 0, millis(),
                nullptr, false, 0);
#endif
}

bool SdLog::logEvents(const Detection* ring, uint8_t cap, uint8_t from, uint8_t n) {
    if (!_ready || !n) return true;
    char line[SdRow::ROW_MAX];
#if defined(SQUACHSIM)
    // The Cardputer Zero app (the one SQUACHSIM build that compiles this
    // file; the emulator swaps it for detection_sim.cpp) has no VFS mount at
    // "/sd": its card is a folder behind radio_stub/SD.h. The ::open() below
    // fails there, and every detection row was dropped without a word. Go
    // through CARD, the shim's FILE_APPEND path sd_test already covers.
    {
        File f = CARD.open(_filename, FILE_APPEND);
        for (uint8_t i = 0; f && i < n; i++) { rowOf(ring[(from + i) % cap], line, sizeof line); f.print(line); }
        if (f) f.close();
        return true;
    }
#endif
    // Straight to the file through the VFS (every board mounts the card at
    // "/sd"), not through CARD.open(): the Arduino File puts a 4 KB stdio
    // buffer on the heap at the first write and frees it at close, so every
    // logged detection needed 4 KB in one piece on a board with ~25 KB of
    // largest block, while WiFi's receive buffers came and went around it.
    // The FAT file slot this uses was set aside at mount (SD_MAX_FILES).
    char path[48];
    snprintf(path, sizeof path, "/sd%s", _filename);
    // The card shares the panel's SPI bus on the boards that have it there;
    // on the C5 the push runs in a task, so the write waits for a frame in
    // flight (a no-op everywhere else).
    const bool parked = Theater::reelPark ? Theater::reelPark() : false;   // the one slot, on a board with one
    FramePush::busLock();
    const int fd = ::open(path, O_WRONLY | O_APPEND | O_CREAT, 0644);
    if (fd < 0) {
        const int why = errno;
        FramePush::busUnlock();
        if (parked) Theater::reelUnpark();
        // The one file slot in use for a moment (a save being written, a
        // movie): the rows wait for the next pass.
        if (why == ENFILE) return false;
        // Once, not once per detection: a card that mounts but cannot be
        // opened for append reads exactly like a card that was logging, and
        // begin()'s own comment two screens up says that is the thing to
        // avoid. A write-protected card, a full one, or a filesystem the
        // driver mounted but cannot write all land here.
        static bool said = false;
        if (!said) {
            said = true;
            Serial.printf("[sd] cannot open %s for append (%d): mounted, but nothing is being logged\n",
                          _filename, why);
        }
        return true;
    }
    // Every row waiting, through the one open.
    for (uint8_t i = 0; i < n; i++) {
        rowOf(ring[(from + i) % cap], line, sizeof line);
        const ssize_t w = ::write(fd, line, strlen(line));
        (void)w;
    }
    ::close(fd);
    FramePush::busUnlock();
    if (parked) Theater::reelUnpark();
    return true;
}

#if SQW_LOG_SHARE || (defined(SQW_GUIDE) && SQW_GUIDE)
fs::FS* SdLog::card() { return CARD.cardType() == CARD_NONE ? nullptr : &CARD; }
#endif

void SdLog::end() {
    if (!_ready) return;
    FramePush::busLock();
    cardEnd();
    FramePush::busUnlock();
    _ready = false;
}

void SdLog::release() {
    if (!_ready) return;
    AlleyBg::cardGone(); Wear::cardGone();
    FramePush::busLock();
    cardEnd();
    FramePush::busUnlock();
    _ready = false;
    _released = true;
    _filename[0] = '\0';
    Serial.printf("[sd] card let go for HUMAN SENSING: largest block now %lu\n",
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
}

bool SdLog::resume() {
    if (!_released) return _ready;
    _released = false;
    FramePush::busLock();
    const bool ok = begin();
    FramePush::busUnlock();
    return ok;
}

void SdLog::wipe() {
    // A wipe while the card is let go (the duress PIN during HUMAN SENSING)
    // mounts it first: the history it must erase is still on the card.
    if (!_ready && _released && !resume())
        Serial.println("[sd] WIPE: no card; its logs are NOT erased");
    if (!_ready) return;
    FramePush::busLock();
    // Walk the root and remove every file this firmware writes. Names are
    // /squachwatch-YYYYMMDD.log, /squachwatch-nodate.log and the saves
    // (sd_save.h); matching on the prefix takes them all, which is the whole
    // point of a wipe. Sixteen at a time, until a walk finds none: it used to
    // stop after the first sixteen, and a card with a month on it kept the rest.
    for (int pass = 0; pass < 64; pass++) {
        File dir = CARD.open("/");
        if (!dir) break;
        // Collect first, then remove: deleting while iterating openNextFile() is
        // not something the FAT driver promises to survive.
        char victims[16][36];
        int  n = 0;
        for (File f = dir.openNextFile(); f && n < 16; f = dir.openNextFile()) {
            const char* nm = f.name();
            // name() is with or without a leading slash depending on core version;
            // match the basename either way.
            const char* base = nm;
            for (const char* p = nm; *p; p++) if (*p == '/') base = p + 1;
            if (!f.isDirectory() && strncmp(base, "squachwatch-", 12) == 0 && strlen(base) < sizeof victims[0] - 1) {
                snprintf(victims[n], sizeof victims[n], "/%s", base);
                n++;
            }
            f.close();
        }
        dir.close();
        int gone = 0;
        for (int i = 0; i < n; i++) {
#if SQW_SD_SAVE
            char full[44];
            snprintf(full, sizeof full, "/sd%s", victims[i]);
            if (!strncmp(victims[i], "/squachwatch-save-", 18)) SdSave::scrub(full);
#endif
            if (CARD.remove(victims[i])) gone++;
        }
        if (!gone) break;      // none left, or a card that will not let go of them
    }
#if defined(CYD_GPS) && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
    // The T-Deck and the Wio wardrove to the card before their log moved to
    // flash (wardrive.cpp, WD_FLASH): those /wigle-*.csv files, and the
    // uploaded ones in /wigle-sent, are a record of where the board has been.
    // The flash log is cleared by the duress wipe's own Wardrive::clear().
    for (const char* dirName : { "/", "/wigle-sent" }) {
        const bool sent = dirName[1] != 0;
        for (int pass = 0; pass < 64; pass++) {
            File d = CARD.open(dirName);
            if (!d) break;
            char gone[16][48];
            int  k = 0;
            for (File f = d.openNextFile(); f && k < 16; f = d.openNextFile()) {
                const char* nm = f.name();
                const char* base = nm;
                for (const char* p = nm; *p; p++) if (*p == '/') base = p + 1;
                const size_t len = strlen(base);
                const bool csv = len > 4 && strcmp(base + len - 4, ".csv") == 0;
                if (!f.isDirectory() && (sent || (strncmp(base, "wigle-", 6) == 0 && csv)) && len < 36) {
                    snprintf(gone[k], sizeof gone[k], "%s/%s", sent ? dirName : "", base);
                    k++;
                }
                f.close();
            }
            d.close();
            for (int i = 0; i < k; i++) CARD.remove(gone[i]);
            if (k < 16) { if (sent) CARD.rmdir(dirName); break; }
        }
    }
#endif
    FramePush::busUnlock();
    _filename[0] = '\0';       // force a fresh openDaily() on the next event
}

void SdLog::tick() {
    if (!_ready) return;
    uint32_t now = millis();
    if (now - _lastFlush > 5000) {
        _lastFlush = now;
        // A new file at local midnight, and the moment the clock is first
        // trusted (nodate to the real date).
        uint32_t day = Clock::trusted() ? Clock::localDay() : 0;
        if (day != _day || _filename[0] == '\0') openDaily();
    }
}
