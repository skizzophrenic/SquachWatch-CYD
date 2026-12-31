// SquachWatch-CYD — the part of a firmware update that does not care how the
// bytes arrive.
//
// Bluetooth (ota_ble.h) and WiFi (ota_wifi.h) are only transports. Both hand
// their bytes to this installer, and everything that makes an update safe
// lives here, once:
//
//   1. The image streams into the spare app slot while the current one keeps
//      running, hashed as it goes.
//   2. The hash must match a signature made with the project's private key (a
//      GitHub Actions secret); the public key is compiled in, see
//      ota_pubkey.h. The signed message includes this board's build name, so a
//      correctly signed image for a DIFFERENT board is refused too -- a wrong
//      display driver is a white screen, and a white screen cannot be
//      navigated to switch back.
//   3. The ESP32's own rollback. A freshly installed image boots on probation
//      and only confirms itself after running for CONFIRM_MS. A crash or a
//      power cut before then and the bootloader returns to the old slot.
//
// Signed message = SHA-256("SQWOTA1\n" + build name + "\n" + image), ECDSA
// P-256, DER. tools/sign_firmware.py makes them.
//
// It also owns the two-slot bookkeeping the UPDATE FIRMWARE screen shows:
// which version is in each slot, and switching to the other one.
#pragma once
#include <stdint.h>
#include <stddef.h>
#if defined(ESP32)
#include <sdkconfig.h>   // CONFIG_IDF_TARGET_ESP32
#endif

namespace OtaCore {

enum class Fail : uint8_t {
    NONE = 0,
    CANCELLED,
    LOST_CONNECTION,
    BAD_CODE,
    TOO_BIG,
    NOT_FIRMWARE,
    WRITE_ERROR,
    BAD_SIGNATURE,
    DAMAGED,
    TIMEOUT,
    LOCKED,
    RADIO_BUSY,
    WIFI_NOT_FOUND,
    WIFI_PASSWORD,
    NO_SITE,
    NOT_SIGNED,
    LOW_MEMORY,
    TOO_OLD,
    // What a WiFi update ran into on the way to squachwatch.com (2026-10-06).
    // NO_SITE above is now only "no connection at all".
    SIGN_IN,        // a hotel/school/guest network's sign-in page answered instead
    NET_BLOCKED,    // the network refused, or answered with something not ours
    SITE_SLOW,      // connected, but no reply in time
    SITE_DOWN,      // the site answered with a server error
    HTTPS_ONLY,     // the site now redirects to https, which this board cannot follow
};

// What to tell a person, in words they can act on.
const char* failWords(Fail f);

// How long a freshly installed or switched-to image must run before it
// confirms itself. Long enough to get past boot, the radios starting and the
// first screens; short enough that nobody gives up waiting.
static const uint32_t CONFIRM_MS = 30000;

// True on builds with a second app slot to install into.
// Installed by bmorcelli's Launcher: it owns the table and the other app slots,
// and the "next" one may hold somebody's other firmware. Nothing here may be
// installed over it, so available() is false and Launcher does the updating.
// What only reads (the update check, the headlines) goes by online().
bool underLauncher();
bool online();
bool available();

// Once in setup(), after NVS is usable. Records which version lives in this
// slot, and works out whether this boot is an update on probation or the
// aftermath of one that was rolled back.
void boot();

// Every loop: confirms a probationary image once it has run for CONFIRM_MS,
// and performs a restart somebody asked for with restartSoon().
void tick(uint32_t now);
// True once, the moment a freshly installed image confirms itself (above).
bool takeJustConfirmed();

// The result of the last update or switch, for a toast -- returned once, then
// cleared. nullptr when there is nothing to say.
const char* takeBootNote(const char** sub, bool* good);

const char* runningSlot();      // "app0" / "app1"
const char* runningVersion();
// A newer release this board has heard of: from the boot check over WiFi, or
// from a squad member's hello over the mesh. `who` is the member's name, or
// empty for the site. Ignored unless newer than what is running. RAM only:
// the boot check runs every boot anyway.
void        noteAvailable(const char* version, const char* who);
const char* availableVersion();   // "" when nothing newer is known
const char* availableFrom();      // the member's name, or ""
// What the site's manifest said about that release: its name, and the few
// lines it wrote for a board's screen. Both empty for a version heard from a
// squad member, whose hello carries a number and nothing else. RAM only, and
// only ever about the version in availableVersion().
void        noteRelease(const char* name, const char* const* lines, uint8_t n);
const char* releaseName();        // "" when none came with it
uint8_t     newsCount();          // 0..NEWS_MAX
const char* newsAt(uint8_t i);
constexpr uint8_t NEWS_MAX = 4;
// True once per newer version heard of: the moment to open the update window.
bool        takeAvailableNotice();
// The same, for the window: not while LATER is resting. LATER keeps it away for
// five starts, or until something newer still comes out.
bool        popUpDue();
void        popUpLater();
const char* buildName();        // the PlatformIO environment, e.g. "cyd-fast"
uint32_t    maxImageSize();

// A 4 MB board on the updater layout has one SquachWatch slot, and no build
// that knows this fits any other: there is never a version to go back to.
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER) && CONFIG_IDF_TARGET_ESP32
#define OTA_ONE_SLOT 1
inline void        refreshOther()  {}
inline const char* otherVersion()  { return nullptr; }
inline Fail        switchToOther() { return Fail::DAMAGED; }
#else
// Refreshes otherVersion(). Reads flash, so call it when a screen opens.
void        refreshOther();
// The version in the other slot, or nullptr when there is nothing there this
// board can safely boot: empty, never finished, rolled back, or built for a
// different board.
const char* otherVersion();

// Points the bootloader at the other slot and restarts shortly after. Same
// probation as an update. Fail::DAMAGED if the bootloader would not take it.
Fail switchToOther();
#endif

// The updater layout (partitions_updater.csv): this board has ONE SquachWatch
// slot and a separate small updater program, instead of two equal slots. An
// update is not written by SquachWatch at all: handToUpdater() saves what to
// install and with which network, points the bootloader at the updater and
// restarts, and the updater does the download. False on every other layout.
bool updaterLayout();
Fail handToUpdater(const char* ssid, const char* pass, const char* target);
// The updater's mailbox on its own (handToUpdater() writes it, then points the
// bootloader at the updater). The WiFi move (ota_move.h) writes it before it
// rewrites the storage map, so the updater finds its orders on first boot.
bool writeUpdaterRequest(const char* ssid, const char* pass, const char* target);
// Is this signature over this hash ours? (0 = yes.) For the WiFi move, which
// checks the updater it downloads the same way an update is checked.
int  checkSig(const uint8_t hash[32], const uint8_t* sig, size_t sigLen);
#if defined(SQW_UPDATER)
// The updater itself refuses images older than the SquachWatch that asked
// for the update, not older than its own (unrelated) version number.
void setRunningVersion(const char* v);
#endif

void restartSoon(uint32_t ms);
bool restartPending();

// ---- the installer ---------------------------------------------------------
// One image at a time. begin() erases exactly the sectors the image needs, so
// it takes a few seconds; call it from a task that can afford to wait.
Fail     begin(uint32_t size, const uint8_t* sig, uint8_t sigLen);
// Bytes in order. Safe to call from a different task than begin()/finish().
// False on a flash error; the caller fails the transfer.
bool     write(const uint8_t* data, size_t len);
uint32_t written();
// Checks the signature and the image, then points the bootloader at it. On
// success the caller restarts the board (restartSoon) when it has said so.
Fail     finish();
void     abort();
// Looking before erasing: feed an image's first bytes through the version
// scanner without writing anything. peekFeed() is true once the marker is
// read; peekVerdict() is then TOO_OLD for an image older than the running
// version (or one with no marker at all) and NONE otherwise. The updater
// does this before begin(), so a step backwards leaves app0 as it was.
// Not a security check: finish() reads the signed bytes again.
void     peekReset();
bool     peekFeed(const uint8_t* data, size_t len);
Fail     peekVerdict();
const char* peekVersion();
// Bench builds only: run the version marker scanner over a made-up image and
// say what the installer would do with it. VERTEST <version> on the console.
const char* testVersionDecision(const char* version);
#ifdef BENCH_TOOLS
// Bench builds only: check a real release's signature, and three spoiled
// copies of it, against the compiled-in key. SIGTEST on the console.
const char* testSignature();
#endif

}  // namespace OtaCore
