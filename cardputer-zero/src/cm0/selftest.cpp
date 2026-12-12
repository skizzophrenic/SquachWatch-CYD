// squachd --selftest: the detection path end to end, headless.
//
// The unit tests (wifi_mon_test, ble_scan_test) stop at the edge of the
// port: bytes in, ESP/NimBLE-shaped callbacks out. This drives the REAL
// firmware behind them -- setup(), the promiscuous callback and
// BleScanCallbacks in detection.cpp, DetectionEngine's queues, signature
// tables and deauth burst logic -- with synthetic radio input, and checks
// what lands in the engine's log. Virtual time; no display, no keyboard.
//
// Radio input goes in through the same test hooks the unit tests use
// (wifiMonTestInject: radiotap parse -> filter -> queue -> pump on this
// thread; bleScanTestParse: an HCI LE Advertising Report into the feed
// queue, delivered by blePump()). No sniffer is started. The BLE scan does
// try hci0 (NimBLEScan::start), so on the device under sudo real adverts
// may also arrive: every check is keyed on this test's own addresses, and
// counts are compared as deltas.
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

#include "state.h"
#include "detection.h"
#include "wifi_mon.h"
#include "ble_scan.h"
#include "NimBLEAdvertisedDevice.h"
#include "NimBLEUUID.h"
#include "NimBLEDevice.h"
#include "NimBLEAdvertising.h"
#include "settings.h"
#include "theme.h"
#include "ui_settings.h"
#include "ota_core.h"
#include "ota_ble.h"
#include "ota_wifi.h"

extern DetectionEngine engine;
extern AppState state;          // the firmware's current screen (main.cpp)
extern void simCardKey(int what, bool down);   // the harness' card keys (main.cpp)

#include "coming_soon.h"
#include <string>
#include "ui_phone.h"
#include "squachy.h"
#include "encounters.h"
#include "ui_clear.h"
uint8_t cm0StickStops(int16_t* xs, int16_t* ys, uint8_t cap, uint8_t* cur);   // patched main.cpp: the stops, and the cursor's
bool cm0ClearDieAt(int16_t& x, int16_t& y);                     // patched ui_clear.cpp
uint32_t cm0TerminalSortAt();                                   // patched ui_clear.cpp

extern TFT_eSPI* canvas;
extern char g_devType[48];                        // main.cpp: the typed-key channel
extern volatile uint8_t g_devTypeAt, g_devTypeN;
void cm0TestEvdevKey(uint16_t code, bool down);   // main_linux.cpp: one device-keyboard event
#include <linux/input-event-codes.h>
#include "sense_serial.h"
#if SQUACH_LORA
#include "lora_home.h"
namespace cm0 { void loraPageOpen(); bool loraPageUp(); }   // main_linux.cpp
#include "ui_lorasettings.h"
extern volatile int8_t g_consoleLoraSet;   // main.cpp: the console's LORASET
#endif

namespace {

int s_checks = 0, s_failures = 0;
void check(bool ok, const char* what) {
    s_checks++;
    if (!ok) s_failures++;
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
}

void (*s_step)() = nullptr;
const uint32_t STEP_MS = 33;

// Run the loop for `ms` of virtual time.
void advance(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += STEP_MS) {
        SimClock::nowMs += STEP_MS;
        s_step();
    }
}

// A log row for this exact (printed-order) address and type, or null.
const Detection* findRow(const uint8_t mac[6], DetectionType t) {
    for (uint8_t i = 0; i < engine.logCount(); i++) {
        const Detection* d = engine.logAt(i);
        if (d && d->type == t && std::memcmp(d->mac, mac, 6) == 0) return d;
    }
    return nullptr;
}

// ------------------------------------------------------------------ Wi-Fi

// Radiotap: Flags | Channel | dBm signal, one presence word (as the unit
// test's header B), no FCS.
void radiotap(std::vector<uint8_t>& b, uint16_t mhz, int8_t rssi) {
    const uint8_t h[] = { 0x00, 0x00, 15, 0x00, 0x2A, 0x00, 0x00, 0x00,
                          0x00,                                   // Flags
                          0x00,                                   // pad
                          (uint8_t)(mhz & 0xFF), (uint8_t)(mhz >> 8), 0xA0, 0x00,
                          (uint8_t)rssi };
    b.assign(h, h + sizeof h);
}

// A deauthentication (subtype 12, fc 0xC0) or disassociation (10, 0xA0)
// from `ta`, to broadcast or to a client, reason 7.
int deauth(const uint8_t ta[6], bool bcast, bool disassoc = false) {
    std::vector<uint8_t> b;
    radiotap(b, 2437, -48);
    b.push_back(disassoc ? 0xA0 : 0xC0); b.push_back(0x00);
    b.push_back(0x3A); b.push_back(0x01);                     // duration
    const uint8_t client[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
    for (int i = 0; i < 6; i++) b.push_back(bcast ? 0xFF : client[i]);
    for (int i = 0; i < 6; i++) b.push_back(ta[i]);
    for (int i = 0; i < 6; i++) b.push_back(ta[i]);
    b.push_back(0x10); b.push_back(0x00);                     // sequence
    b.push_back(0x07); b.push_back(0x00);                     // reason
    return cm0::wifiMonTestInject(b.data(), b.size(), 6);
}

void testDeauth() {
    const uint8_t a[6] = {0xDE, 0xAD, 0x00, 0x00, 0x00, 0x01};
    const uint8_t u[6] = {0xDE, 0xAD, 0x00, 0x00, 0x00, 0x02};
    const uint8_t q[6] = {0xDE, 0xAD, 0x00, 0x00, 0x00, 0x03};
    const uint16_t base = engine.countByType(DetectionType::DEAUTH);
    // The engine's 15 s cooldown is global and starts from millis() 0, so
    // nothing can fire in the first 15 s after start (the firmware's own
    // behaviour after a boot). Get past it.
    advance(16000);

    // One isolated deauth is ordinary Wi-Fi: nothing.
    check(deauth(q, true) == 0, "deauth: frame delivered to the firmware as mgmt");
    advance(5000);
    check(!findRow(q, DetectionType::DEAUTH), "deauth: one frame is not a flood");

    // Broadcast: DEAUTH_BCAST (6) within the window fires; 5 does not. The
    // queue holds 8, so a step between frames drains it as loop() would.
    for (int i = 0; i < 5; i++) { deauth(a, true); advance(STEP_MS); }
    check(!findRow(a, DetectionType::DEAUTH), "deauth: 5 broadcast frames stay under the threshold");
    deauth(a, true); advance(STEP_MS * 3);
    const Detection* d = findRow(a, DetectionType::DEAUTH);
    check(d != nullptr, "deauth: 6th broadcast frame in 3 s fires DEAUTH");
    check(d && d->channel == 6 && d->rssi == -48, "deauth: row carries ch 6 / -48 dBm from radiotap");
    check(d && d->hits >= 6, "deauth: hits = frames in the burst");
    check(engine.countByType(DetectionType::DEAUTH) == base + 1, "deauth: counted once");

    // Unicast (band steering looks like this): needs 12. Past the 15 s
    // cooldown first, which is global.
    advance(16000);
    for (int i = 0; i < 11; i++) { deauth(u, false, i & 1); advance(STEP_MS); }
    check(!findRow(u, DetectionType::DEAUTH), "deauth: 11 unicast deauth/disassoc stay under 12");
    deauth(u, false); advance(STEP_MS * 3);
    check(findRow(u, DetectionType::DEAUTH) != nullptr,
          "deauth: 12th unicast frame (disassoc counted alongside) fires");

    // A burst spread over more than the 3 s window never fires.
    advance(16000);
    const uint8_t s[6] = {0xDE, 0xAD, 0x00, 0x00, 0x00, 0x04};
    for (int i = 0; i < 8; i++) { deauth(s, true); advance(4000); }
    check(!findRow(s, DetectionType::DEAUTH), "deauth: 8 broadcast frames 4 s apart do not fire");
}

// -------------------------------------------------------------------- BLE

// An HCI LE Advertising Report event carrying one advert. `addr` is in
// printed order (as a phone shows it); the wire is LSB first.
int bleAdvert(const uint8_t addr[6], uint8_t addrType, uint8_t evtType,
              const std::vector<uint8_t>& ad, int8_t rssi) {
    std::vector<uint8_t> p = { 0x04, 0x3E, 0x00, 0x02, 0x01, evtType, addrType };
    for (int i = 5; i >= 0; i--) p.push_back(addr[i]);
    p.push_back((uint8_t)ad.size());
    p.insert(p.end(), ad.begin(), ad.end());
    p.push_back((uint8_t)rssi);
    p[2] = (uint8_t)(p.size() - 3);
    return cm0::bleScanTestParse(p.data(), p.size());
}

// The NimBLEAdvertisedDevice stub's AD walk, against NimBLE's semantics.
void testAdParse() {
    const uint8_t a[6] = {1, 2, 3, 4, 5, 6};
    {
        // flags, 16-bit list (0xFEED, 0x180F), name, mfg (company 0x02E5).
        const uint8_t ad[] = { 0x02, 0x01, 0x06,
                               0x05, 0x03, 0xED, 0xFE, 0x0F, 0x18,
                               0x05, 0x09, 'L', 'a', 'm', 'p',
                               0x05, 0xFF, 0xE5, 0x02, 0xAB, 0xCD };
        NimBLEAdvertisedDevice dev(ad, sizeof ad, -40, a, 0);
        check(dev.getName() == "Lamp", "ad: name after flags + UUID list");
        check(dev.getServiceUUIDCount() == 2 &&
              dev.getServiceUUID(0).equals(NimBLEUUID((uint16_t)0xFEED)) &&
              dev.getServiceUUID(1).equals(NimBLEUUID((uint16_t)0x180F)),
              "ad: 16-bit UUID list (type 0x03), both entries");
        const std::string md = dev.getManufacturerData();
        check(md.size() == 4 && (uint8_t)md[0] == 0xE5 && (uint8_t)md[1] == 0x02 &&
              (uint8_t)md[3] == 0xCD, "ad: manufacturer data keeps the company ID first");
    }
    {
        // One 31-byte structure (a squad peer's / an AirTag's shape).
        uint8_t ad[31] = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19 };
        for (int i = 6; i < 31; i++) ad[i] = (uint8_t)i;
        NimBLEAdvertisedDevice dev(ad, sizeof ad, -40, a, 3);
        check(dev.getManufacturerDataCount() == 1 && dev.getManufacturerData().size() == 29,
              "ad: a 31-byte single structure is parsed (29 bytes of mfg data)");
    }
    {
        // 128-bit list (type 0x07), little-endian on air; shortened name.
        uint8_t ad[] = { 0x11, 0x07, 0xFB, 0x34, 0x9B, 0x5F, 0x80, 0x00, 0x00, 0x80,
                         0x00, 0x10, 0x00, 0x00, 0x0D, 0x18, 0x00, 0x00,
                         0x03, 0x08, 'H', 'R' };
        NimBLEAdvertisedDevice dev(ad, sizeof ad, -40, a, 0);
        check(dev.getServiceUUIDCount() == 1 &&
              dev.getServiceUUID(0).equals(NimBLEUUID(std::string("0000180d-0000-1000-8000-00805f9b34fb"))),
              "ad: 128-bit UUID (type 0x07) matches its string form");
        check(dev.getName() == "HR", "ad: shortened name used when no complete name");
    }
    {
        // 0x11 is Security Manager OOB flags, not a UUID list; a truncated
        // trailing structure is ignored.
        const uint8_t ad[] = { 0x02, 0x11, 0x01, 0x05, 0x09, 'X' };
        NimBLEAdvertisedDevice dev(ad, sizeof ad, -40, a, 0);
        check(!dev.haveServiceUUID() && !dev.haveName(), "ad: 0x11 not a UUID list; truncated name dropped");
    }
}

void testTrackers() {
    // AirTag, separated from its owner: FindMy (Apple 0x004C, type 0x12,
    // length 0x19), the 30-byte manufacturer-data structure, random
    // static address, non-connectable.
    {
        const uint8_t mac[6] = {0xC4, 0x01, 0x02, 0x03, 0x04, 0x05};
        std::vector<uint8_t> ad = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x10 };
        while (ad.size() < 31) ad.push_back(0xA5);
        check(bleAdvert(mac, 1, 3, ad, -61) == 1, "airtag: report parsed and queued");
        advance(STEP_MS * 10);
        const Detection* d = findRow(mac, DetectionType::AIRTAG);
        check(d != nullptr, "airtag: FindMy advert -> AIRTAG row, address in printed order");
        check(d && d->rssi == -61, "airtag: rssi -61 from the report");
    }
    // Tile: 0xFEED in the complete 16-bit service UUID list (the NimBLE
    // stub's UUID parsing, not just raw bytes).
    {
        const uint8_t mac[6] = {0xE6, 0x11, 0x12, 0x13, 0x14, 0x15};
        const std::vector<uint8_t> ad = { 0x02, 0x01, 0x06, 0x03, 0x03, 0xED, 0xFE };
        check(bleAdvert(mac, 1, 0, ad, -70) == 1, "tile: report queued");
        advance(STEP_MS * 10);
        check(findRow(mac, DetectionType::TILE) != nullptr, "tile: 0xFEED service UUID -> TILE");
    }
    // Samsung SmartTag: 0xFD5A as service data.
    {
        const uint8_t mac[6] = {0xD2, 0x21, 0x22, 0x23, 0x24, 0x25};
        std::vector<uint8_t> ad = { 0x02, 0x01, 0x06, 0x0B, 0x16, 0x5A, 0xFD,
                                    0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80 };
        check(bleAdvert(mac, 1, 3, ad, -55) == 1, "smarttag: report queued");
        advance(STEP_MS * 10);
        check(findRow(mac, DetectionType::SAMSUNG_TAG) != nullptr,
              "smarttag: 0xFD5A service data -> SAMSUNG_TAG");
    }
    // An ordinary advert (flags + a name): no row of any tracker type.
    {
        const uint8_t mac[6] = {0x5A, 0x31, 0x32, 0x33, 0x34, 0x35};
        const std::vector<uint8_t> ad = { 0x02, 0x01, 0x06, 0x05, 0x09, 'L', 'a', 'm', 'p' };
        bleAdvert(mac, 1, 0, ad, -50);
        advance(STEP_MS * 10);
        bool any = false;
        for (DetectionType t : {DetectionType::AIRTAG, DetectionType::TILE,
                                DetectionType::SAMSUNG_TAG, DetectionType::GOOGLE_TAG})
            any = any || findRow(mac, t);
        check(!any, "plain advert: not a tracker");
    }
}

// Squad advertising: transmit on through the firmware's own settings (the
// consent flag + the toggle the menu cycles), then Mesh::radioTick from
// loop() must start the advertiser with a SquachMesh manufacturer field.
// On the device under sudo this really goes on air (check with btmon).
void testSquadTx() {
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    advance(2000);
    check(!adv->isAdvertising(), "squad tx: off by default (no consent, no toggle)");
    Settings::setMeshConsent(true);
    if (!Settings::meshTransmit()) Settings::cycleMeshTransmit();
    check(Settings::meshTransmit(), "squad tx: consent + toggle -> meshTransmit()");
    advance(3000);
    check(adv->isAdvertising(), "squad tx: advertiser started by the loop");
    const std::string& ad = adv->adBytes();
    check(ad.size() >= 4 && ad.size() <= 31 && (uint8_t)ad[0] == ad.size() - 1 &&
          (uint8_t)ad[1] == 0xFF && (uint8_t)ad[2] == 0xFF && (uint8_t)ad[3] == 0xFF,
          "squad tx: one mfg AD structure, company 0xFFFF, fits 31 bytes");
    check(adv->minUnits() == 2400, "squad tx: idle cadence 1500 ms = 2400 units");
    std::printf("[selftest] squad advert (%zu bytes) on air for 5 s\n", ad.size());
    advance(5000);
    Settings::cycleMeshTransmit();
    advance(2000);
    check(!adv->isAdvertising(), "squad tx: toggle off stops the advertiser");
}

// Features this board does not have yet (coming_soon.cpp, ota_cm0.cpp):
// their settings stay OFF when pressed, the loop keeps running with them
// pressed (EXT SCREEN on crashed pushFrame()), and the updater says
// "FEATURE COMING SOON" instead of the emulator's scripted fake install.
void testComingSoon() {
    check(!Settings::extScreen(), "ext screen: off at boot");
    // The row's own sequence (main.cpp, SettingsRow::EXT_SCREEN): the toggle,
    // then its "EXT SCREEN OFF" toast -- which must come out as ours.
    Settings::toggleExtScreen();
    check(!Settings::extScreen(), "ext screen: toggle leaves it off");
    Theme::showToast(Settings::extScreen() ? "EXT SCREEN ON" : "EXT SCREEN OFF", nullptr, Theme::CYAN);
    check(std::strcmp(cm0LastToastHead(), "FEATURE COMING SOON") == 0,
          "ext screen: the row's own toast becomes FEATURE COMING SOON");
    Theme::showToast("PRIVACY MODE ON", nullptr, Theme::CYAN);
    check(std::strcmp(cm0LastToastHead(), "PRIVACY MODE ON") == 0,
          "toasts: every other toast is left alone");
    Settings::toggleUpdateCheck();
    check(std::strcmp(cm0LastToastHead(), "FEATURE COMING SOON") == 0,
          "update check: the toggle shows FEATURE COMING SOON");
    Settings::toggleUpdateCheck();
    check(!Settings::updateCheck(), "update check: off at boot");
    Settings::toggleUpdateCheck();
    check(!Settings::updateCheck(), "update check: toggle leaves it off");
    advance(1000);
    check(!Settings::extScreen(), "ext screen: still off after a second of loop()");

    const char* v = OtaCore::runningVersion();
    std::printf("[selftest] running version: %s\n", v);
    check(v && v[0] == 'v' && std::strcmp(v, "v1.7.1") != 0,
          "updater: the real firmware tag, not the emulator's v1.7.1");
    check(OtaCore::otherVersion() == nullptr, "updater: no other slot to switch to");
    check(!OtaBle::available(), "updater: no Bluetooth update server");
    check(OtaWifi::savedCount() == 0, "updater: no made-up saved networks");
    OtaWifi::begin();
    check(OtaWifi::state() == OtaWifi::State::FAILED &&
          std::strstr(OtaWifi::failureText(), "FEATURE COMING SOON") != nullptr,
          "updater: starting an update says FEATURE COMING SOON");
    check(!OtaWifi::canTryAgain(), "updater: no TRY AGAIN (it would say the same)");
    OtaWifi::end();
}

// ------------------------------------------------------- HUMAN SENSING
// The sense feed (sense_serial.cpp) through the real step()/loop(),
// virtual time, no device: the contract's corpus lines in through
// senseFeedTestInject(), the screen state out through senseScreenState().
void testSense() {
    check(state == AppState::CLEAR, "sense: starts on the home screen");
    check(cm0::senseScreenState(SimClock::nowMs) == cm0::SenseScreenState::NoDevice,
          "sense: no lines yet -> NoDevice (the FEATURE COMING SOON page)");
    check(!cm0::senseFeedPresent(), "sense: no port in --selftest");

    // Corpus $S (all 17 fields): the report is exactly what was injected.
    const char* s1 = "$S,1898597,33,4,72,4,2,-39,87,100,4,2,21,19,22,121,0,1\n";
    cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(s1), std::strlen(s1));
    advance(STEP_MS);   // the tick stamps the heartbeat
    const SenseReport& r = cm0::senseFeedReport();
    check(r.upMs == 1898597 && r.score == 33 && r.state == SENSE_STATE_MOTION &&
          r.rate == 72 && r.chan == 4 && r.band == 2 && r.rssi == -39 &&
          r.rel == 87 && r.cal == 100 && r.targets == 4 && r.mode == SENSE_MODE_STA &&
          r.amp == 21 && r.phase == 19 && r.corr == 22 && r.live == 121 &&
          r.drop == 0 && r.presence,
          "sense: the 17-field $S lands field for field");
    check(cm0::senseFeedFresh(SimClock::nowMs), "sense: fresh right after the line");
    check(cm0::senseScreenState(SimClock::nowMs) == cm0::SenseScreenState::Live,
          "sense: under the freshness window -> Live");

    // Corpus $T: the tag is the low 16 bits of the hex value (truncation is
    // the spec).
    const char* t0 = "$T,0,7CD449,-39,12,79,100,90\n";
    cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(t0), std::strlen(t0));
    advance(STEP_MS);
    SenseTarget tg;
    check(cm0::senseFeedTarget(0, tg) && tg.idx == 0 && tg.tag == 0xD449 &&
          tg.rssi == -39 && tg.rate == 12 && tg.score == 79 && tg.cal == 100 &&
          tg.rel == 90,
          "sense: $T slot 0, tag 0x7CD449 truncated to 0xD449");

    // Silence: Stale past the freshness window, Lost past the stale one.
    advance(2200);
    check(cm0::senseScreenState(SimClock::nowMs) == cm0::SenseScreenState::Stale,
          "sense: 2.2 s without lines = the stale window (last data, dimmed)");
    advance(3500);
    check(cm0::senseScreenState(SimClock::nowMs) == cm0::SenseScreenState::Lost,
          "sense: another 3.5 s -> Lost");

    // A line after the silence: back to Live.
    cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(s1), std::strlen(s1));
    advance(STEP_MS);
    check(cm0::senseScreenState(SimClock::nowMs) == cm0::SenseScreenState::Live,
          "sense: a line after the silence -> Live (recovery)");

    // Concatenated records (a dropped newline): the first half fails and the
    // splitter resyncs to the second '$'.
    const char* cc = "$S,1903439,43,4,66,4,2,-39,87,100,4,2,3$S,1903540,43,4,66,4,2,"
                     "-39,87,100,4,2,32,50,40,290,0,1\n";
    cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(cc), std::strlen(cc));
    advance(STEP_MS);
    check(r.upMs == 1903540 && r.score == 43 && r.live == 290 && r.presence,
          "sense: concatenated record resyncs to the full $S");

    // A '#' note and garbage: accepted by the splitter, no report change.
    const char* note = "# the radio says hi\ngarbage line without a dollar\n";
    cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(note), std::strlen(note));
    advance(STEP_MS);
    check(r.upMs == 1903540, "sense: notes and garbage leave the report untouched");
    check(cm0::senseScreenState(SimClock::nowMs) == cm0::SenseScreenState::Live,
          "sense: a note is a heartbeat (the port is alive)");

    // The page key cycle: enter sets the firmware's SENSING state (inert in
    // this build, no back point); BACK takes it home, the LORA page's way.
    cm0::sensePageEnter();
    check(state == AppState::SENSING, "sense: enter -> firmware state SENSING (41)");
    check(cm0::sensePageUp(), "sense: the page is up");
    simCardKey(3, true);   // BACK
    advance(150);
    check(state == AppState::CLEAR, "sense: BACK -> back on home");
    check(!cm0::sensePageUp(), "sense: the page is down");
}

#if SQUACH_LORA
// The LORA page's compose line (src/cm0/lora_home.cpp). Gap 1 of
// docs/LORA_PARITY.md: on the DMs tab (chip PRIVATE) Enter must refuse, as
// upstream's uiLoraHomeKey does, never fall through to a channel send.
void typeLine(const char* s) { for (; *s; s++) cm0::loraHomeChar(*s, SimClock::nowMs); }
void testLoraCompose() {
    cm0::loraHomeEnter();
    // Control: a network tab with LORA TX off reaches the TX gate.
    typeLine("hello");
    cm0::loraHomeChar('\n', SimClock::nowMs);
    check(std::strcmp(cm0::loraHomeStatus(), "LORA TX IS OFF") == 0,
          "lora compose: channel tab, TX off -> LORA TX IS OFF");
    // The DMs tab: cursor starts on the chat rows; Right steps the tab.
    cm0::loraHomeKey(LmKey::Right, SimClock::nowMs);
    cm0::loraHomeKey(LmKey::Right, SimClock::nowMs);
    cm0::loraHomeChar('\n', SimClock::nowMs);
    check(std::strcmp(cm0::loraHomeStatus(), "PICK A NAME FIRST") == 0,
          "lora compose: DMs tab refuses Enter (no channel broadcast)");
    check(cm0::loraHomeComposing(), "lora compose: the refused text stays in the line");
    cm0::loraHomeLeave();
}

// Gaps 5 and 6: DMs and the channel chip, by keys. ENTER on a Meshtastic line
// opens a DM with its sender; on a DMs row, that conversation; the compose
// line then sends a DM (Lora::sendDm). ENTER on the chip steps the channel.
// No radio here: sendDm returns 0, and a MeshCore DM's failure says
// NOT A CONTACT YET -- only the DM path says that.
void testLoraDms() {
    cm0::loraHomeEnter();
    cm0::loraHomeKey(LmKey::Left, SimClock::nowMs);   // to the MESHTASTIC tab
    cm0::loraHomeKey(LmKey::Left, SimClock::nowMs);
    Lora::Msgs::Msg mt[2] = {};
    std::snprintf(mt[0].sender, sizeof mt[0].sender, "Bob");
    mt[0].senderId = 0x1234abcd; mt[0].proto = Lora::Proto::MESHTASTIC;
    std::snprintf(mt[0].text, sizeof mt[0].text, "anyone out there");
    std::snprintf(mt[1].sender, sizeof mt[1].sender, "YOU");
    mt[1].mine = true; mt[1].proto = Lora::Proto::MESHTASTIC;
    cm0::loraHomeTestRows(0, mt, 2);
    char chip[32];
    cm0::loraHomeChip(chip, sizeof chip);
    check(std::strcmp(chip, "PRIVATE") != 0 && std::strncmp(chip, "TO ", 3) != 0,
          "lora dm: the MESHTASTIC tab's chip is a channel");
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);   // ENTER on Bob's line
    cm0::loraHomeChip(chip, sizeof chip);
    check(std::strncmp(chip, "TO ", 3) == 0, "lora dm: ENTER on a Meshtastic line opens a DM (chip TO ...)");
    typeLine("hi bob");
    cm0::loraHomeChar('\n', SimClock::nowMs);
    check(std::strcmp(cm0::loraHomeStatus(), "LORA TX IS OFF") == 0,
          "lora dm: a picked conversation passes the name gate (TX off stops it)");
    cm0::loraHomeChar('\b', SimClock::nowMs);   // empty the line
    while (cm0::loraHomeComposing()) cm0::loraHomeChar('\b', SimClock::nowMs);

    // A MeshCore conversation in the DMs list, TX on: the DM path answers.
    Lora::Msgs::Msg dm[1] = {};
    std::snprintf(dm[0].sender, sizeof dm[0].sender, "Ann");
    dm[0].peer = 0x00c0ffee; dm[0].proto = Lora::Proto::MESHCORE; dm[0].chan = Lora::Msgs::DM_CHAN;
    cm0::loraHomeTestRows(2, dm, 1);
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);   // ENTER on Ann's row
    Settings::cycleLoraTx();                            // OFF -> 10 dBm
    typeLine("hi ann");
    cm0::loraHomeChar('\n', SimClock::nowMs);
    check(std::strcmp(cm0::loraHomeStatus(), "NOT A CONTACT YET") == 0,
          "lora dm: compose sends a DM to the picked conversation (sendDm path)");
    while (Settings::loraTxDbm()) Settings::cycleLoraTx();   // back to OFF
    while (cm0::loraHomeComposing()) cm0::loraHomeChar('\b', SimClock::nowMs);

    // The chip: a stop of its own; ENTER steps the channel (none to step to).
    cm0::loraHomeKey(LmKey::Left, SimClock::nowMs);    // DMs -> MESHCORE
    cm0::loraHomeKey(LmKey::Left, SimClock::nowMs);    // -> MESHTASTIC
    cm0::loraHomeKey(LmKey::Down, SimClock::nowMs);    // Bob's line -> the YOU line
    cm0::loraHomeKey(LmKey::Down, SimClock::nowMs);    // past the last row: on to the chip
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);
    check(std::strcmp(cm0::loraHomeStatus(), "NO OTHER CHANNEL") == 0,
          "lora chip: ENTER on the chip steps the channel (none to step to)");
    cm0::loraHomeLeave();
}

// Gap 4: LORA SETTINGS, upstream's page, from the menu icon by keys. Gap 8:
// the console's LORASET. Plus SQUACHWATCH DETECTIONS = OFF ON LORA PAGE
// resting the scanners while the page is up (upstream's loraRadioTick).
void testLoraSettings() {
    cm0::loraPageOpen();
    advance(STEP_MS * 2);
    for (int i = 0; i < 4; i++) cm0::loraHomeKey(LmKey::Up, SimClock::nowMs);   // chats -> tabs -> dish -> BACK -> MENU
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);
    check(cm0::loraHomeSettingsOpen(), "lora settings: ENTER on the menu icon opens LORA SETTINGS");
    advance(STEP_MS * 2);   // a frame of it

    const uint8_t listen0 = Settings::loraListen();
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);   // the first row: LISTEN
    check(Settings::loraListen() != listen0, "lora settings: ENTER on LISTEN cycles it (sections skipped)");
    Settings::setLoraListen(listen0);

    for (int i = 0; i < 7; i++) cm0::loraHomeKey(LmKey::Down, SimClock::nowMs);   // -> NAME (past the NAME section; v1.52.0's CUSTOM row is one more)
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);
    check(uiLoraSettingsEditing() && cm0::loraHomeComposing(), "lora settings: ENTER on NAME opens its edit line");
    typeLine("Zed");
    cm0::loraHomeChar('\n', SimClock::nowMs);
    check(std::strcmp(Settings::loraName(), "Zed") == 0 && !uiLoraSettingsEditing(),
          "lora settings: typed NAME + ENTER saves it");
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);   // edit again ...
    typeLine("X");
    check(cm0::loraHomeBack(SimClock::nowMs) && !uiLoraSettingsEditing() && cm0::loraHomeSettingsOpen(),
          "lora settings: BACK cancels an edit and stays on the page");
    check(std::strcmp(Settings::loraName(), "Zed") == 0, "lora settings: a cancelled edit saves nothing");
    Settings::setLoraName("");
    cm0::loraHomeBack(SimClock::nowMs);
    check(!cm0::loraHomeSettingsOpen() && cm0::loraPageUp(), "lora settings: BACK again -> the LORA page");

    // OFF ON LORA PAGE: the scanners rest while a LoRa page is up.
    while (Settings::loraDetect() != 1) Settings::cycleLoraDetect();
    advance(1500);
    const bool rested = engine.radiosResting();
    check(rested, "lora detections: OFF ON LORA PAGE rests the scanners on the page");

    // LORASET DET (1) cycles SQUACHWATCH DETECTIONS; LORASET (0) opens LORA SETTINGS.
    g_consoleLoraSet = 1;
    advance(STEP_MS * 2);
    check(Settings::loraDetect() == 2, "lora console: LORASET DET cycles SQUACHWATCH DETECTIONS");
    while (Settings::loraDetect() != 0) Settings::cycleLoraDetect();   // back to ON
    advance(1500);
    check(!engine.radiosResting(), "lora detections: ON wakes the scanners again");
    g_consoleLoraSet = 0;
    advance(STEP_MS * 2);
    check(cm0::loraPageUp() && cm0::loraHomeSettingsOpen(), "lora console: LORASET opens LORA SETTINGS");
    g_consoleLoraSet = 2;   // LORASET HOME
    advance(500);
    check(!cm0::loraPageUp() && state != AppState::LORA_CHAT, "lora console: LORASET HOME leaves the LoRa pages");
}

// The dish as a cursor stop (a CM0 addition: upstream picks a dot by a tap).
// ENTER does what upstream's tap does: a Meshtastic dot opens a DM, a
// MeshCore one without its key says why not. LEFT/RIGHT step round the dots.
void testLoraDish() {
    Lora::Nodes::Node nodes[3] = {};
    const uint64_t ids[3] = { 0x11111111ull, 0xAABBCCDD00000001ull, 0x22222222ull };
    const Lora::Proto protos[3] = { Lora::Proto::MESHTASTIC, Lora::Proto::MESHCORE, Lora::Proto::MESHTASTIC };
    const char* names[3] = { "Alpha", "Core", "Charlie" };
    for (int i = 0; i < 3; i++) {
        nodes[i].proto = protos[i]; nodes[i].id = ids[i]; nodes[i].lastMs = millis();
        std::snprintf(nodes[i].name, sizeof nodes[i].name, "%s", names[i]);
    }
    auto toDish = []() {
        cm0::loraHomeEnter();
        cm0::loraHomeKey(LmKey::Up, SimClock::nowMs);   // chats -> tabs
        cm0::loraHomeKey(LmKey::Up, SimClock::nowMs);   // tabs -> the dish
    };
    char chip[32];
    cm0::loraHomeTestNodes(nodes, 3);
    toDish();
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);   // the first dot: Alpha (Meshtastic)
    cm0::loraHomeChip(chip, sizeof chip);
    check(std::strstr(chip, "1111") != nullptr, "lora dish: ENTER on the first dot opens its DM (Alpha, !11111111)");
    cm0::loraHomeChar('x', SimClock::nowMs);           // the cursor went to the conversation: typing works
    check(cm0::loraHomeComposing(), "lora dish: after the pick, typing goes to the DM line");
    while (cm0::loraHomeComposing()) cm0::loraHomeChar('\b', SimClock::nowMs);

    toDish();
    cm0::loraHomeKey(LmKey::Right, SimClock::nowMs);   // -> Core (MeshCore, no advert heard)
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);
    check(std::strcmp(cm0::loraHomeStatus(), "NOT A CONTACT YET: NO ADVERT HEARD") == 0,
          "lora dish: a MeshCore dot without its key says why it cannot be messaged");
    cm0::loraHomeChip(chip, sizeof chip);
    check(std::strncmp(chip, "TO ", 3) != 0, "lora dish: ... and opens nothing");

    toDish();
    cm0::loraHomeKey(LmKey::Left, SimClock::nowMs);    // from the first, round to the last: Charlie
    cm0::loraHomeKey(LmKey::Enter, SimClock::nowMs);
    cm0::loraHomeChip(chip, sizeof chip);
    check(std::strstr(chip, "2222") != nullptr, "lora dish: LEFT wraps round the dots (Charlie's DM, !22222222)");
    cm0::loraHomeTestNodes(nullptr, 0);
}

// Gap 7: BACK on the chats page (SETTINGS > SYSTEM > LORA CHATS) goes to
// the LORA page, as on the T-Deck, not home.
void testLoraChatsBack() {
    state = AppState::LORA_CHAT;          // the chats, as the SYSTEM row opens them
    advance(STEP_MS * 3);
    check(state == AppState::LORA_CHAT && !cm0::loraPageUp(), "lora chats: on the chats page");
    simCardKey(3, true);                  // BACK: the firmware taps the screen's way back
    advance(500);
    check(state == AppState::LORA_CHAT && cm0::loraPageUp(), "lora chats: BACK -> the LORA page, not home");
    cm0::loraHomeLeave();
    simCardKey(3, true);
    advance(500);
}

// Gap 2: ON-SCREEN DETECTIONS over the LORA page. A fresh catch pops the
// ALERT card over it (the page comes down so the card shows); dismissed,
// the app goes back to the page, not home -- upstream's s_backToLora.
void testLoraPageAlert() {
    cm0::loraPageOpen();
    advance(STEP_MS * 3);
    check(state == AppState::LORA_CHAT && cm0::loraPageUp(), "lora alert: on the LORA page");
    const uint8_t mac[6] = {0xC4, 0x21, 0x22, 0x23, 0x24, 0x25};   // an AirTag, new to this run
    std::vector<uint8_t> ad = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x10 };
    while (ad.size() < 31) ad.push_back(0xA5);
    bleAdvert(mac, 1, 3, ad, -50);
    advance(STEP_MS * 10);
    check(state == AppState::ALERT, "lora alert: a fresh catch pops the ALERT card over the page");
    check(!cm0::loraPageUp(), "lora alert: the page is down while the card shows");
    simCardKey(3, true);   // BACK: dismiss the card
    advance(500);
    check(state == AppState::LORA_CHAT && cm0::loraPageUp(), "lora alert: dismissed -> back on the LORA page");
    simCardKey(3, true);   // BACK off the page: home, and no bounce back
    advance(500);
    // Home -- where the firmware may push its own screen (this AirTag earns an
    // OUTFIT UNLOCKED): either way not bounced back, and the page is down.
    check(state != AppState::LORA_CHAT && !cm0::loraPageUp(),
          "lora alert: BACK from the page leaves it (no bounce back, page down)");
}
#endif

// The payphone (Squachy's name, from the squad menu's NAME row): typed
// letters reach it through the firmware's g_devType channel and BACK leaves
// without saving. The user lost both once (2026-11-29).
void testPhoneName() {
    state = AppState::PHONE;
    uiPhoneInit(*canvas);
    advance(STEP_MS * 3);
    check(state == AppState::PHONE, "phone: the name board is up");
    const char* name0 = Squachy::customName();
    std::string before = name0 ? name0 : "";
    g_devTypeAt = 0; g_devTypeN = 0;
    for (const char* c = "zq"; *c; c++) g_devType[g_devTypeN++] = *c;
    advance(STEP_MS * 6);
    check(g_devTypeAt == g_devTypeN, "phone: typed keys are read");
    simCardKey(3, true);   // BACK: leaves without saving
    advance(500);
    check(state != AppState::PHONE, "phone: BACK leaves the name board");
    const char* name1 = Squachy::customName();
    check(before == (name1 ? name1 : ""), "phone: BACK does not save the name");
    state = AppState::PHONE;
    uiPhoneInit(*canvas);
    advance(STEP_MS * 3);
    g_devTypeAt = 0; g_devTypeN = 0;
    for (const char* c = "zq\n"; *c; c++) g_devType[g_devTypeN++] = *c;
    advance(STEP_MS * 8);
    name1 = Squachy::customName();
    check(state != AppState::PHONE && name1 && std::string(name1).find("ZQ") != std::string::npos,
          "phone: typed letters + ENTER save the name");
    Squachy::setCustomName(before.empty() ? nullptr : before.c_str());

    // The way the user opens it: ENTER on the squad menu's NAME row. The
    // key-down presses the cursor (held), the board opens, and the key-up
    // arrives on the board. That release must still reach the firmware, or
    // it reads a finger held on the screen and BACK does nothing.
    state = AppState::PHONE;
    uiPhoneInit(*canvas);
    simCardKey(0, true);                   // ENTER's key-down, on the menu row
    advance(STEP_MS * 3);
    cm0TestEvdevKey(KEY_ENTER, false);     // its key-up, now on the board
    advance(STEP_MS * 3);
    simCardKey(3, true);                   // BACK
    advance(500);
    check(state != AppState::PHONE, "phone: BACK works after the ENTER that opened it");
}

// The free roll's die on the main screen (upstream: a tap or the P key) is a
// cursor stop on the CM0, which has no touch: SELECT on it throws it.
void testFreeRollDie() {
    while (state != AppState::CLEAR) { simCardKey(3, true); advance(500); }
    const bool zoneWas = Settings::timeZoneChosen();
    Settings::markTimeZoneChosen();      // the first-boot zone card off: it takes the stops
    // The first-boot walkthrough takes every tap on this screen (a device
    // that has been used is long past it): tap it through.
    for (int i = 0; i < 30 && Squachy::onboardingActive(); i++) {
        simCardKey(0, true); advance(150); simCardKey(0, false); advance(400);
    }
    check(!Squachy::onboardingActive(), "free roll: (the first-boot walkthrough is done)");
    Encounters::setFree(true);
    int16_t dx = 0, dy = 0;
    for (int i = 0; i < 40 && !cm0ClearDieAt(dx, dy); i++) advance(250);
    check(cm0ClearDieAt(dx, dy), "free roll: the die is on the main screen");
    advance(1500);                       // it rolls in from the edge
    cm0ClearDieAt(dx, dy);
    int16_t xs[24], ys[24];
    const uint8_t n = cm0StickStops(xs, ys, 24, nullptr);
    int at = -1;
    for (uint8_t i = 0; i < n; i++) if (abs(xs[i] - dx) <= 8 && abs(ys[i] - dy) <= 8) at = i;
    check(at >= 0, "free roll: the die is a cursor stop");
    // Step the cursor onto it and press: upstream's tap throws it.
    for (int i = 0; i <= at; i++) { simCardKey(1, true); advance(STEP_MS * 3); }
    { uint8_t cur = 0; cm0StickStops(xs, ys, 24, &cur); check(at >= 0 && cur == at, "free roll: NEXT brings the cursor to the die"); }
    advance(600);                        // a person's pause: the screen's tap debounce
    simCardKey(0, true); advance(STEP_MS * 4); simCardKey(0, false);
    advance(STEP_MS * 4);
    check(!Encounters::freeReady() || !cm0ClearDieAt(dx, dy), "free roll: SELECT on the die throws it");
    Encounters::setFree(false);
    if (!zoneWas) Settings::unmarkTimeZoneChosen();
    advance(4000);
}

// TERMINAL MODE: its column headings are cursor stops, and a press taps the
// heading's centre. The TIME heading sits inside the menu icon's oversized
// tap box (55x50) on this 170-row screen, which opened SETTINGS instead of
// sorting (user, 2026-11-29).
void testTerminalTimeHeading() {
    while (state != AppState::CLEAR) { simCardKey(3, true); advance(500); }
    const bool zoneWas = Settings::timeZoneChosen();
    Settings::markTimeZoneChosen();      // the first-boot zone card off: it takes the stops
    if (!Settings::boringMode()) Settings::toggleBoringMode();
    advance(1500);
    int16_t xs[24], ys[24];
    uint8_t cur = 0;
    const uint8_t n = cm0StickStops(xs, ys, 24, &cur);
    // The bar (3) and the menu, then the terminal: TIME is its first heading.
    const int time = 4;
    check(n > time && xs[time] < 55 && ys[time] < 50, "terminal: the TIME heading is inside the menu icon's tap box");
    for (int i = 0; i < 30; i++) {       // NEXT until the cursor is on it (shown or not, wherever it was)
        cm0StickStops(xs, ys, 24, &cur);
        if (cur == time && i > 0) break;
        simCardKey(1, true); advance(STEP_MS * 3);
    }
    check(cur == time, "terminal: NEXT brings the cursor to TIME");
    advance(600);
    const uint32_t sortAt = cm0TerminalSortAt();
    simCardKey(0, true); advance(STEP_MS * 4); simCardKey(0, false);
    advance(STEP_MS * 6);
    check(state == AppState::CLEAR, "terminal: ENTER on TIME does not open SETTINGS");
    check(cm0TerminalSortAt() != sortAt, "terminal: ENTER on TIME sorts by time");
    // The menu icon itself still opens SETTINGS from the terminal.
    for (int i = 0; i < 30; i++) {
        cm0StickStops(xs, ys, 24, &cur);
        if (cur == time - 1) break;
        simCardKey(2, true); advance(STEP_MS * 3);
    }
    advance(600);
    simCardKey(0, true); advance(STEP_MS * 4); simCardKey(0, false);
    advance(STEP_MS * 6);
    check(state == AppState::SETTINGS, "terminal: the menu icon still opens SETTINGS");
    while (state != AppState::CLEAR) { simCardKey(3, true); advance(500); }
    Settings::toggleBoringMode();
    if (!zoneWas) Settings::unmarkTimeZoneChosen();
    advance(500);
}

// SETTINGS from the home screen: NEXT to the menu icon (stop 3), ENTER.
void openSettingsFromHome() {
    while (state != AppState::CLEAR) { simCardKey(3, true); advance(500); }
    const bool zoneWas = Settings::timeZoneChosen();
    Settings::markTimeZoneChosen();      // the first-boot zone card off: it takes the stops
    advance(1500);
    int16_t xs[24], ys[24];
    uint8_t cur = 0;
    for (int i = 0; i < 30; i++) {
        cm0StickStops(xs, ys, 24, &cur);
        if (cur == 3 && i > 0) break;
        simCardKey(1, true); advance(STEP_MS * 3);
    }
    advance(600);
    simCardKey(0, true); advance(STEP_MS * 4); simCardKey(0, false);
    advance(STEP_MS * 6);
    if (!zoneWas) Settings::unmarkTimeZoneChosen();
}

// SETTINGS > APPEARANCE: NEXT from the top reaches every row on the page
// (user, 2026-11-30: THEME and others could not be reached by TAB/arrows).
void testAppearanceReach() {
    openSettingsFromHome();
    check(state == AppState::SETTINGS, "appearance: SETTINGS opens from the home screen");
    uiSettingsOpenPage(SettingsPage::APPEARANCE);
    advance(800);
    const int w = canvas->width(), h = canvas->height();
    std::vector<int> seen;
    int16_t xs[24], ys[24];
    uint8_t cur = 0;
    for (int i = 0; i < 120; i++) {
        const uint8_t n = cm0StickStops(xs, ys, 24, &cur);
        if (cur < n) {
            const SettingsRow r = uiSettingsHitTest(*canvas, xs[cur], ys[cur], w, h);
            if (r != SettingsRow::NONE &&
                std::find(seen.begin(), seen.end(), (int)r) == seen.end()) {
                seen.push_back((int)r);
                std::printf("[selftest] appearance: reached row %d at (%d,%d) stop %u/%u\n",
                            (int)r, xs[cur], ys[cur], (unsigned)cur, (unsigned)n);
            }
        }
        simCardKey(1, true); advance(STEP_MS * 3); simCardKey(1, false); advance(STEP_MS * 3);
    }
    // Every row the page draws here (LAVA LAMP needs a battery source, which
    // --selftest has none of; PET is on the main list on this board).
    const SettingsRow want[] = { SettingsRow::SQUACHY_SIZE, SettingsRow::OUTFIT, SettingsRow::SHADES_COLOR,
                                 SettingsRow::BANTER, SettingsRow::THEME, SettingsRow::BACKGROUND,
                                 SettingsRow::BACKGROUND_LOCK, SettingsRow::DET_STYLE, SettingsRow::SEASONAL,
                                 SettingsRow::BRIGHTNESS, SettingsRow::INVERT, SettingsRow::RGB_SWAP,
                                 SettingsRow::ROTATION_LOCK, SettingsRow::STATUS_LIGHT, SettingsRow::FONTS };
    for (SettingsRow r : want) {
        char msg[64];
        std::snprintf(msg, sizeof msg, "appearance: NEXT reaches row %d", (int)r);
        check(std::find(seen.begin(), seen.end(), (int)r) != seen.end(), msg);
    }
    while (state != AppState::CLEAR) { simCardKey(3, true); advance(500); }
}

// SETTINGS' HUMAN SENSING row (user, 2026-11-30): NEXT reaches it, ENTER
// opens the sense page, the page's BACK returns to SETTINGS. The home
// screen's way in (h) still leaves to home.
void testSensingRow() {
    openSettingsFromHome();
    check(state == AppState::SETTINGS, "sensing row: SETTINGS opens from the home screen");
    advance(800);
    const int w = canvas->width(), h = canvas->height();
    int16_t xs[24], ys[24];
    uint8_t cur = 0;
    bool on = false;
    for (int i = 0; i < 150 && !on; i++) {
        const uint8_t n = cm0StickStops(xs, ys, 24, &cur);
        if (i > 0 && cur < n && uiSettingsHitTest(*canvas, xs[cur], ys[cur], w, h) == SettingsRow::SENSING) on = true;
        else { simCardKey(1, true); advance(STEP_MS * 3); simCardKey(1, false); advance(STEP_MS * 3); }
    }
    check(on, "sensing row: NEXT reaches HUMAN SENSING on SETTINGS");
    advance(600);
    simCardKey(0, true); advance(STEP_MS * 4); simCardKey(0, false);
    advance(STEP_MS * 6);
    check(cm0::sensePageUp() && state == AppState::SENSING, "sensing row: ENTER opens the sense page");
    cm0::sensePageBack();
    advance(STEP_MS * 6);
    check(state == AppState::SETTINGS && !cm0::sensePageUp(), "sensing row: BACK returns to SETTINGS");
    while (state != AppState::CLEAR) { simCardKey(3, true); advance(500); }
    cm0::sensePageEnter();               // the h hotkey's way in
    advance(STEP_MS * 6);
    cm0::sensePageBack();
    advance(STEP_MS * 6);
    check(state == AppState::CLEAR && !cm0::sensePageUp(), "sensing row: from h, BACK still goes home");
}

}   // namespace

// Called after setup() and the boot splash; `step` = one harness step
// (pumps + loop()).
int runSelftest(void (*step)()) {
    s_step = step;
    std::printf("[selftest] detection path, virtual time\n");
    testAdParse();
    testDeauth();
    testTrackers();
    testSquadTx();
    testComingSoon();
    testSense();
    // The HOLIDAY card (Dec 1-26) replaces the home screen's stops with its
    // two buttons; the home-screen tests below want the plain screen, and
    // none of them is about the holiday look.
    Settings::setSeasonal(false);
    testFreeRollDie();
    testTerminalTimeHeading();
    testAppearanceReach();
    testSensingRow();
    testPhoneName();
    Settings::togglePhoneQwerty();
    testPhoneName();
    Settings::togglePhoneQwerty();
#if SQUACH_LORA
    testLoraCompose();
    testLoraDms();
    testLoraDish();
    testLoraSettings();
    testLoraChatsBack();
    testLoraPageAlert();
#endif
    std::printf("\n%d checks, %d failures\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
