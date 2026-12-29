// DSQWatch — DetectionEngine implementation
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "detection.h"
#include "trail.h"
#if defined(ESP_PLATFORM)
#include "rom/ets_sys.h"
#endif
// How many received WiFi packets the driver may hold at once, each up to
// 1.7 KB of heap. A build flag, to measure one limit against another.
#ifndef SQW_WIFI_RX_DYN
// The old two-slot build keeps 16: it downloads updates through this driver.
#if defined(CONFIG_IDF_TARGET_ESP32)
#define SQW_WIFI_RX_DYN 2
#else
#define SQW_WIFI_RX_DYN 16
#endif
#endif
// Who asked for memory that was not there. From the ROM's printf: a caller
// that cannot take no for an answer panics straight after this.
static volatile uint32_t s_allocFails = 0;
#if defined(ESP_PLATFORM)
static void onAllocFail(size_t size, uint32_t caps, const char* fn) {
    if (++s_allocFails > 20) return;
    ets_printf("[heap] NO ROOM for %u bytes (caps %x) in %s, task %s, free %u\n", (unsigned)size, (unsigned)caps, fn ? fn : "?",
               pcTaskGetName(nullptr), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
}
#endif

#include "places.h"
#include "serial_flush.h"
#include "signatures.h"
#include "settings.h"
#include "blackbox.h"
#include "dex.h"
#include "regulars.h"
#include "my_alerts.h"
#include "ignore_list.h"
#include "clock.h"
#define BOOT_STAGE(n) ((void)0)
#include <Arduino.h>

// On the console whenever a tag's owner byte reads differently from the last
// one seen, so a bench can pin the bits against a real tag: next to its
// phone, then away from it for an hour.
static void logOwner(const Detection& det, uint8_t st, uint8_t frame) {
    static uint8_t s_lastMac[6], s_lastSt = 0xFF, s_lastFr = 0;
    if (memcmp(s_lastMac, det.mac, 6) != 0 || s_lastSt != st || s_lastFr != frame) {
        memcpy(s_lastMac, det.mac, 6); s_lastSt = st; s_lastFr = frame;
        Serial.printf("[tag] %02x:%02x %s frame 0x%02x status 0x%02x -> %s\n", det.mac[4], det.mac[5],
                      det.vendor ? det.vendor : "?", frame, st,
                      det.owner == OWNER_WITH ? "WITH OWNER" : det.owner == OWNER_AWAY ? "AWAY" : "NOT SET UP");
    }
}
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_wifi_netif.h>
#include <NimBLEDevice.h>
#include <NimBLEAdvertisedDevice.h>
#include <NimBLEScan.h>
// The host task's own event queue -- see the scan-result flush.
#if defined(CONFIG_NIMBLE_CPP_IDF)
#include "nimble/nimble_port.h"
#else
#include "nimble/porting/nimble/include/nimble/nimble_port.h"
#endif
#include "settings.h"
#include <esp_bt.h>
#include <esp_heap_caps.h>
#include <string.h>
#include <atomic>
#include "ad_fields.h"
#include <SD.h>

// -------- which heap the pressure numbers below are about --------
//
// Every "largest free block" this file reads is a number about INTERNAL
// SRAM, and it has to be asked for that way: MALLOC_CAP_8BIT on its own is
// not a question about internal SRAM at all.
//
// The strings NimBLE hands back, the library's per-device records, the WiFi
// driver's buffers and every FreeRTOS object come out of internal SRAM.
// MALLOC_CAP_INTERNAL alone would also match the IRAM-only region, which is
// internal but 32-bit-access only and can never serve a byte-addressable
// allocation -- that would inflate the number the thresholds were measured
// against.
static const uint32_t HEAP_PRESSURE_CAPS = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

// -------- global engine instance (referenced by callbacks) --------
static DetectionEngine* g_engine = nullptr;

// The sniffer's three switches.
static inline void sniffOn()                   { esp_wifi_set_promiscuous(true); }
static inline void sniffOff()                  { esp_wifi_set_promiscuous(false); }
static inline void setSniffChannel(uint8_t ch) { esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE); }
static inline void rawScanDelete()             { WiFi.scanDelete(); }

// Whether the Bluetooth stack is up. Everything that would post to NimBLE's
// host task checks this first.
static bool s_bleLive = false;
static inline bool bleLive() { return s_bleLive; }
bool DetectionEngine::bleUp() { return s_bleLive; }

// -------- manual raw scanner state (see startRawBleScan/startRawWifiScan) --------
// NONE = normal continuous signature-matched scanning (the default).
// Only one of these is ever active at a time -- see stopRawScan().
// REST is CHARGE MODE: WiFi stopped, BLE scanning stopped or left running
// (g_restBle). Detections that do arrive are handled as usual.
enum class RawScanMode : uint8_t { NONE, BLE, WIFI, REST };
static bool g_restBle = false;   // REST: is the BLE scan resting too?
static RawScanMode g_rawMode        = RawScanMode::NONE;
static uint32_t    g_rawStartMs     = 0;
// The sweep that finished and gave the radio back (finishRawScan): its list
// is still there to read. NONE, BLE or WIFI.
static RawScanMode g_rawKept        = RawScanMode::NONE;
// How long a raw BLE sweep stays open before the UI is told it's
// "done" -- a deliberately longer, focused dwell than the continuous
// scan ever gives any one moment, which is the actual "more thorough"
// part; devices keep updating in _rawBle past this point too (nothing
// stops capturing), it's purely a UI cue for when to stop showing
// "SCANNING..." and reveal the list.
static const uint32_t RAW_BLE_SCAN_MS = 8000;

// -------- helpers --------

static void formatMac(char* dst, size_t dstSize, const uint8_t* mac) {
    snprintf(dst, dstSize, "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

// scan->start(0, ...) starts an indefinite scan (0 = "forever" per
// NimBLEScan::start()'s own implementation); its completion callback
// never fires for a forever-scan, which is why an early version of this
// file never detected anything. Live detection comes from the scan
// callbacks set with setScanCallbacks(): onDiscovered() for every advert
// as it arrives, onResult() once the library considers a device's data
// complete (at once in a passive scan; after the reply or the reply
// timeout in an active one).
static uint32_t s_advertsDropped = 0;   // adverts refused for want of heap; reported with the flush
// Set on the loop task by scanFlushTick from one heap walk a frame, and read
// here on the host task: the walk itself takes the heap lock and a few
// hundred microseconds, and at 130 adverts a second that is not a thing to
// do per advert on the task that also has to receive them.
static volatile bool s_heapLow = false;
static BootHeap s_bootHeap = { 0, 0, 0, 0 };
BootHeap bootHeap()       { return s_bootHeap; }
uint32_t advertsDropped() { return s_advertsDropped; }

static volatile uint32_t s_advRaw = 0;   // every advert the radio handed over, seatbelt or not
// ...and by kind: 0 ADV_IND (connectable, scannable), 1 DIRECT, 2 SCAN_IND
// (scannable only), 3 NONCONN (neither), 4 anything else. Only kinds 0 and 2
// make an active scanner wait for a reply, so only they can pile its list up.
static volatile uint32_t s_advKind[5] = { 0, 0, 0, 0, 0 };
const volatile uint32_t* advertKinds() { return s_advKind; }
static volatile uint32_t s_wifiRaw = 0;  // every frame the sniffer was handed
// Frames heard on each channel since the hop onto it, and how busy each one
// has been lately: frames a second, times 16, smoothed over visits. See
// hopChannel().
static volatile uint16_t s_chanFrames[14];
static uint16_t          s_chanRate[14];
uint32_t wifiFramesSeen() { return s_wifiRaw; }
uint32_t advertsSeen()    { return s_advRaw; }
static uint32_t s_wifiHeardAt = 0, s_bleHeardAt = 0;
uint32_t wifiHeardAt() { return s_wifiHeardAt; }
uint32_t bleHeardAt()  { return s_bleHeardAt; }

// The RADIO console command: what the radios are doing right now, so a boot
// that hears and a boot that does not can be compared side by side. With
// "SCAN" it also runs the driver's own WiFi scan (sniffer paused for it).
char g_bootRadioLine[192] = "";
void radioReport(bool withScan) {
    if (g_bootRadioLine[0]) Serial.printf("[radio] boot: %s\n", g_bootRadioLine);
    wifi_mode_t mode = WIFI_MODE_NULL;
    const esp_err_t me = esp_wifi_get_mode(&mode);
    bool promisc = false;
    esp_wifi_get_promiscuous(&promisc);
    uint8_t ch = 0; wifi_second_chan_t ch2 = WIFI_SECOND_CHAN_NONE;
    esp_wifi_get_channel(&ch, &ch2);
    int8_t txp = 0;
    esp_wifi_get_max_tx_power(&txp);
    wifi_country_t cc = {};
    esp_wifi_get_country(&cc);
    Serial.printf("[radio] wifi: mode %d (err %d), sniffer %s, channel %u, tx max %d, country %.2s %u-%u, frames %lu\n",
                  (int)mode, (int)me, promisc ? "on" : "off", (unsigned)ch, (int)txp, cc.cc,
                  (unsigned)cc.schan, (unsigned)(cc.schan + cc.nchan - 1), (unsigned long)s_wifiRaw);
    if (!bleLive()) {
        Serial.printf("[radio] ble: off this boot, raw mode %d, chip %.1f C, up %lu s\n",
                      (int)g_rawMode, temperatureRead(), (unsigned long)(millis() / 1000));
    } else {
        NimBLEScan* sc = NimBLEDevice::getScan();
        Serial.printf("[radio] ble: init %d, scanning %d, adverts %lu, raw mode %d, chip %.1f C, up %lu s\n",
                      (int)NimBLEDevice::isInitialized(), sc ? (int)sc->isScanning() : -1,
                      (unsigned long)s_advRaw, (int)g_rawMode, temperatureRead(), (unsigned long)(millis() / 1000));
    }
    {
        char line[160];
        int n = snprintf(line, sizeof line, "[radio] channel busyness, frames/s:");
        for (uint8_t c = 1; c <= 13; c++) n += snprintf(line + n, sizeof line - n, " %u:%u", (unsigned)c, (unsigned)(s_chanRate[c] / 16));
        Serial.println(line);
    }
    if (!withScan) return;
    esp_wifi_set_promiscuous(false);
    wifi_scan_config_t cfg = {};
    cfg.show_hidden = true;
    cfg.scan_type = WIFI_SCAN_TYPE_PASSIVE;
    cfg.scan_time.passive = 150;
    const uint32_t t0 = millis();
    const esp_err_t se = esp_wifi_scan_start(&cfg, true);
    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    int8_t best = -127;
    if (n) {
        uint16_t k = n > 20 ? 20 : n;
        wifi_ap_record_t recs[20];
        esp_wifi_scan_get_ap_records(&k, recs);
        for (uint16_t i = 0; i < k; i++) if (recs[i].rssi > best) best = recs[i].rssi;
    } else {
        esp_wifi_clear_ap_list();
    }
    Serial.printf("[radio] driver scan: err %d, %u network(s), strongest %d dBm, %lu ms\n",
                  (int)se, (unsigned)n, n ? (int)best : 0, (unsigned long)(millis() - t0));
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(ch ? ch : 1, WIFI_SECOND_CHAN_NONE);
}
static volatile uint8_t s_windowReq = 0;   // a WINDOW command waiting for the next restart
static bool             s_windowPending = false;
void setScanWindow(uint8_t w) { if (w >= 1 && w <= 100) { s_windowReq = w; s_windowPending = true; } }
// BENCH: INTERVAL N (ms), with the window in the same message; see scanFlushOnHost.
static volatile uint16_t s_intervalReq = 0;
void setScanInterval(uint16_t ms, uint8_t w) {
    if (ms < 20 || ms > 1000 || w < 1 || w > ms) return;
    s_intervalReq = ms; s_windowReq = w; s_windowPending = true;
}
static volatile uint8_t s_scanPin = 0;   // 0 auto, 1 active, 2 passive -- the bench's say
void setScanPin(uint8_t pin) { s_scanPin = pin > 2 ? 0 : pin; }


// The detection log is written from two tasks on two cores: the NimBLE host
// task (postBle) and the loop (the WiFi and deauth queues, expireStale,
// CLEAR LOG). Unlocked, two new rows in the same instant could take the same
// slot -- one catch overwrote the other, a LOG row came out blank, latest()
// pointed at the wrong row and a type counter drifted. Every writer takes
// this; readers (the screens) do not, and a torn read there is one frame of
// one row. Recursive, because the merges call pushLog() with it held.
static SemaphoreHandle_t s_logMx = nullptr;
namespace {
struct LogLock {
    LogLock()  { if (s_logMx) xSemaphoreTakeRecursive(s_logMx, portMAX_DELAY); }
    ~LogLock() { if (s_logMx) xSemaphoreGiveRecursive(s_logMx); }
};
}

// An advert's bytes for the readers that count in one byte. The old kind has
// 62 at most; a Bluetooth 5 one can run on, and its first 255 are what is read.
static uint8_t payLen(const NimBLEAdvertisedDevice* adv) {
    const size_t n = adv->getPayload().size();
    return n > 255 ? 255 : (uint8_t)n;
}

class BleScanCallbacks : public NimBLEScanCallbacks {
    // First sight of every advert, before any reply. The counts live here
    // and not in onResult: in an active scan a device that never answers
    // is not handed to onResult until the wait times out, and the advert
    // rate the passive switch runs on has to see exactly those devices --
    // they are the ones that fill the list. Measured with the fake flood:
    // counted at onResult, 200 unanswering adverts a second read as a
    // quiet room right up to the crash.
    void onDiscovered(const NimBLEAdvertisedDevice* adv) override {
        s_advRaw++;
        // A Bluetooth 5 advert has properties where the old kind has a type: "other".
        const uint8_t t = adv->isLegacyAdvertisement() ? adv->getAdvType() : 0xFF;
        s_advKind[t == BLE_HCI_ADV_TYPE_ADV_IND ? 0 : t == BLE_HCI_ADV_TYPE_ADV_DIRECT_IND_HD ? 1 :
                  t == BLE_HCI_ADV_TYPE_ADV_SCAN_IND ? 2 : t == BLE_HCI_ADV_TYPE_ADV_NONCONN_IND ? 3 : 4]++;
        // Detection at first sight, for the one case the library holds back:
        // an active scan and a scannable advert. The library waits for that
        // device's reply before calling onResult, and a device that never
        // answers but keeps advertising restarts that wait every time, so it
        // would never be reported at all -- and a scan restart deletes it
        // unreported. Everything else (passive, or an advert nobody asks) is
        // handed to onResult at once and is handled there. When a reply or
        // the reply timeout does come, onResult runs the same handling again
        // with whatever the reply added (a name); the log
        // keeps the entry it already has and takes the name from the reply
        // (see postBle).
        if (!scanPassiveNow() && adv->isLegacyAdvertisement() && adv->isScannable()) handle(adv);
    }
    void onResult(const NimBLEAdvertisedDevice* adv) override { handle(adv); }
    void handle(const NimBLEAdvertisedDevice* adv) {
        // The seatbelt. Everything below asks NimBLE for strings, and a
        // string on a heap of scraps throws, and a throw on the host task
        // is the abort a user photographed at 28 seconds up. With nothing
        // to allocate into, the advert is dropped instead: the next flush
        // (see scanFlushTick) is what makes room, not this callback.
        if (s_heapLow) {
            s_advertsDropped++;
            return;
        }
        // 2.x hands back a reference to the device's own address, so the
        // pointer is good for the whole of this call.
        const uint8_t* mac = adv->getAddress().getBase()->val;
        // Printed order from here on (issue #22). NimBLE keeps an address
        // least-significant byte first, so every Bluetooth address this board
        // showed was backwards next to a phone app or Home Assistant. Flipped
        // here.
        // Lists saved before this still match -- see IgnoreList, Regulars and
        // BlackBox::forEachDetection.
        uint8_t printed[6];
        for (int i = 0; i < 6; i++) printed[i] = mac[5 - i];
        mac = printed;
        if (!g_engine) return;
        // Checked regardless of raw-scan mode -- a watched/hunted
        // target still fires even if it's not a known signature and
        // even while the raw-scan screen happens to be open. The two
        // are independent slots (see detection.h), so both are always
        // checked -- either, both, or neither can match a given frame.
        int8_t rssi = (int8_t)adv->getRSSI();
        g_engine->checkWatchBle(mac, rssi);
        g_engine->checkHuntBle(mac, rssi);
        if (g_engine->huntBleKind()) {   // hunting a phone: is this its new ID?
            const std::vector<uint8_t>& hp = adv->getPayload();
            g_engine->checkHuntSwap(mac, rssi, hp.data(), hp.size(), millis());
        }
        // The radio is dedicated to a WiFi sweep or a firmware update right now.
        if (g_rawMode == RawScanMode::WIFI) return;
        if (g_rawMode == RawScanMode::BLE) {
            RawBleResult r;
            memset(&r, 0, sizeof(r));
            memcpy(r.mac, mac, 6);
            r.rssi = adv->getRSSI();
            // Copied out of the advert's own bytes, the way NimBLE's
            // getName() finds it, without the std::string it would allocate.
            const std::vector<uint8_t>& pl = adv->getPayload();
            AdFields::copyName(pl.data(), pl.size(), r.name, sizeof(r.name));
            r.kind = rawBleKindOf(pl.data(), pl.size());
            g_engine->postRawBle(r);
            return;
        }
        Detection det;
        memset(&det, 0, sizeof(det));
        memcpy(det.mac, mac, 6);
        det.rssi   = adv->getRSSI();
        det.channel= 0;
        det.firstSeen = det.lastSeen = millis();
        det.hits   = 1;
        det.active = true;
        // Copied, never borrowed: a pointer into a temporary std::string
        // once read freed memory as a nameless device's name -- and a garbage
        // name that happened to be ten digits was logged as a Flock battery
        // (#22). Read from the advert's bytes now, with no string at all.
        const std::vector<uint8_t>& advPl = adv->getPayload();
        AdFields::copyName(advPl.data(), advPl.size(), det.name, sizeof(det.name));
        // The matched row's own label, for the types that cover several
        // devices -- see where the vendor is written, below.
        const char* label = nullptr;
        // Manufacturer data
        if (adv->haveManufacturerData()) {
            const uint8_t* mfg;
            const size_t mfgLen = AdFields::find(advPl.data(), advPl.size(), 0xFF, 0, &mfg);
            if (mfgLen >= 2) {
                uint16_t mfgId = (uint8_t)mfg[0] | ((uint8_t)mfg[1] << 8);
                det.type = lookupMfgId(mfgId);
                label    = mfgIdName(mfgId);
                // Apple's company ID alone is every Apple device, so it
                // still has to be confirmed as a tag. That check now
                // runs against the RAW advert rather than this parsed
                // field -- see isAirTagPayload().
                if (det.type == DetectionType::AIRTAG) {
                    if (!isAirTagPayload(adv->getPayload().data(),
                                         payLen(adv))) {
                        det.type = DetectionType::UNKNOWN;
                        label    = nullptr;
                        // Apple's company ID is also how an iBeacon announces
                        // itself, so this is where they used to die: not an
                        // AirTag, therefore nothing, therefore dropped. They
                        // are probably the most numerous tracking transmitter
                        // most people walk past in a day.
                        const uint8_t* b = mfg;
                        if (isIBeacon(b, (uint8_t)mfgLen)) {
                            det.type = DetectionType::IBEACON;
                            // Major and minor are BIG endian here, unlike the
                            // company ID two bytes earlier -- Apple's format
                            // is network order inside the block and Bluetooth
                            // order outside it.
                            const unsigned major = (unsigned)((b[20] << 8) | b[21]);
                            const unsigned minor = (unsigned)((b[22] << 8) | b[23]);
                            // Six hex of the proximity UUID plus major.minor.
                            // The UUID is the DEPLOYMENT -- every beacon a
                            // chain owns shares it -- so two sightings with
                            // the same first half are the same operator in two
                            // places, which is the part worth seeing. Six and
                            // not eight so the unit number cannot be truncated
                            // off the end of a 20-byte field.
                            snprintf(det.name, sizeof(det.name), "%02X%02X%02X %u.%u",
                                     b[4], b[5], b[6], major, minor);
                        } else if (isHomePodSiri(b, (uint8_t)mfgLen)) {
                            // A HomePod answering "Hey Siri": a smart speaker
                            // with microphones, and certain (see the rule).
                            det.type = DetectionType::LISTENER;
                            label    = "HomePod";
                        }
                    }
                }
            }
        }
        // Raw-advert fallback. The block above only runs when NimBLE
        // parsed a manufacturer-data field and put Apple's company ID
        // first; the reference implementation this came from does not
        // depend on either, it just scans the bytes. An advert that
        // carries the Find My structure behind another AD structure, or
        // in a scan response, reaches the detector only through here.
        if (det.type == DetectionType::UNKNOWN &&
            isAirTagPayload(adv->getPayload().data(), payLen(adv))) {
            det.type = DetectionType::AIRTAG;
        }
        // A Find My device sends from a random static address: the top two
        // bits of the first printed byte are 11, because they are part of the
        // key. An Apple advert from any other kind of address is something
        // else (#167). A tag not set up yet is left alone: it has no key.
        if (det.type == DetectionType::AIRTAG && (det.mac[0] & 0xC0) != 0xC0 &&
            appleTag(adv->getPayload().data(), payLen(adv)) != AppleTag::NOT_SET_UP) {
            det.type = DetectionType::UNKNOWN;
            label    = nullptr;
        }

        // Remote ID (issue #15). A real drone's advert is its service data and
        // nothing else -- the 25-byte message fills all 31 bytes -- so 0xFFFA
        // never appears in the UUID list the check below reads, and matching
        // only there meant no real drone was ever reported.
        if (det.type == DetectionType::UNKNOWN &&
            RemoteId::present(adv->getPayload().data(), (uint16_t)adv->getPayload().size())) {
            det.type = DetectionType::DRONE;
            label    = uuidName(0xFFFA);
        }

        // Axon's body-cam tag, "BWCDEVICE": the strongest Axon signature there
        // is, and independent of the address, which Axon randomises.
        const uint8_t* raw = adv->getPayload().data();
        const uint8_t rawLen = payLen(adv);
        if (det.type == DetectionType::UNKNOWN && isAxonBwcPayload(raw, rawLen)) {
            det.type = DetectionType::AXON;
            label    = "Axon-BWC";
        }
        // Google's Find Hub trackers (Moto Tag, Chipolo Point, Pebblebee,
        // eufy and the rest): FMDN's own frame types, which an Eddystone shop
        // beacon on the same UUID never sends.
        if (det.type == DetectionType::UNKNOWN && isFmdnPayload(raw, rawLen)) {
            det.type = DetectionType::GOOGLE_TAG;
            label    = "FindHub";
        }
        // A known UUID carried as service data rather than in the UUID list --
        // how most trackers (Tile, the DULT standard) actually advertise.
        if (det.type == DetectionType::UNKNOWN) {
            if (const uint16_t u = serviceDataUuid(raw, rawLen)) {
                det.type = lookupUuid(u);
                label    = uuidName(u);
            }
        }

        if (det.type == DetectionType::UNKNOWN && isNyanBoxPayload(advPl.data(), (uint8_t)advPl.size())) {
            det.type = DetectionType::HACKER;
            label    = "nyanBOX";
        }
        // Service UUIDs
        if (det.type == DetectionType::UNKNOWN && adv->haveServiceUUID()) {
            for (int j = 0; j < adv->getServiceUUIDCount(); j++) {
                NimBLEUUID u = adv->getServiceUUID(j);
                // 16-bit UUID match: avoid touching ble_uuid_t's
                // internals (the struct layout varies between
                // NimBLE-Arduino versions). The equals() method is
                // a stable API and compares the logical 16-bit value.
                if (u.bitSize() == 16) {
                    // The signature table itself, not a hand-kept copy of it
                    // (the copy had already drifted once). 0xFEAA is the one
                    // exception: as a listed UUID it is any Eddystone beacon,
                    // so Find Hub is matched on its frame type above instead.
                    for (uint16_t i = 0; i < kUuidCount; i++) {
                        const uint16_t k = kUuidTable[i].uuid;
                        if (k == 0xFEAA) continue;
                        if (u.equals(NimBLEUUID((uint16_t)k))) {
                            det.type = lookupUuid(k);
                            label    = uuidName(k);
                            break;
                        }
                    }
                    // Raven is the five round services above and nothing in
                    // between. Matching every value from 0x3100 to 0x3500 --
                    // over a thousand numbers nobody has registered, on the
                    // strength of 0x3101/0x3102, which the Raven write-ups
                    // list inside its GPS service rather than in its advert
                    // -- named an NVIDIA Shield a gunshot detector (issue #41).
                    if (det.type != DetectionType::UNKNOWN) break;
                } else if (u.bitSize() == 128) {
                    // The Flock accessory service, from the GATT definition
                    // in a Flock camera's firmware (Flock-You, issue #15).
                    static const NimBLEUUID kFlockGatt("e8ccbb38-9532-46a8-9fe5-1814df172e6f");
                    if (u.equals(kFlockGatt)) {
                        det.type = DetectionType::FLOCK;   // labelled Flock-BLE below, like every Flock advert
                        break;
                    }
                    // HeyCyan camera glasses' service (from MaxIntel Scout
                    // by Ned Walsch, maxintel.org).
                    static const NimBLEUUID kHeyCyan("7905fff0-b5ce-4e99-a40f-4b1e122d00d0");
                    if (u.equals(kHeyCyan)) {
                        det.type = DetectionType::META;
                        label    = "HeyCyan";
                        break;
                    }
                    // The Wardrive Go phone bridge ("GhostESPBridgeSv" in
                    // ASCII): WardriveESP, GhostESP's GhostLink, Piglet and
                    // their forks all advertise it, and so does nothing a
                    // shop sells. The second is what the board sends while a
                    // phone is linked, when it drops its name (issue #202).
                    static const NimBLEUUID kWdBridge("47686f73-7445-5350-4272-696467655376");
                    static const NimBLEUUID kWdLinked("0547686f-7374-4553-5042-726964675354");
                    if (u.equals(kWdBridge) || u.equals(kWdLinked)) {
                        det.type = DetectionType::HACKER;
                        label    = "WardriveESP";
                        break;
                    }
                    // A Biscuit wardriver (CodeHedge) is "Biscuit" with the
                    // service UUID from Espressif's BLE examples -- which
                    // thousands of hobby gadgets copy, so the UUID alone is
                    // nothing. Only the pair is a Biscuit (its wiki's GATT
                    // reference; the firmware is closed).
                    static const NimBLEUUID kEspExample("4fafc201-1fb5-459e-8fcc-c5c9c331914b");
                    if (u.equals(kEspExample) && strcmp(det.name, "Biscuit") == 0) {
                        det.type = DetectionType::HACKER;
                        label    = "Biscuit";
                        break;
                    }
                }
            }
        }
        // Name fallback
        bool matchedByName = false;
        if (det.type == DetectionType::UNKNOWN && det.name[0]) {
            det.type = lookupBtName(det.name);
            label    = nullptr;          // the name itself identifies it
            matchedByName = (det.type != DetectionType::UNKNOWN);
        }
        // Police gear by its maker's own address prefix: Axon's cameras and
        // holsters advertise from 00:25:DF, and one that says nothing else
        // went by unmatched. Only a public address carries a maker's prefix;
        // the first bytes of a random one mean nothing.
        Confidence ouiConf = Confidence::HIGH_CONF;
        bool matchedByOui = false;
        if (det.type == DetectionType::UNKNOWN && adv->getAddress().getType() == BLE_ADDR_PUBLIC) {
            const DetectionType t = lookupOui(det.mac, &ouiConf);
            if (t == DetectionType::AXON || t == DetectionType::RAVEN || t == DetectionType::ALPR) {
                det.type = t;
                label = ouiVendor(det.mac);
                matchedByOui = true;
            }
        }
        if (det.type == DetectionType::UNKNOWN) return;
        // BLE matches on service UUIDs, company IDs and device names --
        // none of those tables has a per-row grade, so the type's own
        // grade stands. Only the OUI table needed splitting.
        det.conf = matchedByOui ? ouiConf : confidenceFor(det.type);
        // ...except HACKER, which is the one type deliberately holding
        // signatures of very different strength. Reaching here on anything
        // but the name means the exact one matched: a Flipper Zero service
        // UUID, which exists on no other product.
        // Arriving on the name alone means somebody's BLE device is called
        // "Flipper", which is a string, not a signature.
        if (det.type == DetectionType::HACKER) {
            det.conf = matchedByName ? Confidence::MED_CONF : Confidence::HIGH_CONF;
        }
        // A HomePod's own Siri block: only a HomePod sends that class.
        if (det.type == DetectionType::LISTENER && label && strcmp(label, "HomePod") == 0) {
            det.conf = Confidence::HIGH_CONF;
        }
        // A bare ten-digit name is how one Penguin firmware names itself, and
        // also something any gadget could be called. Logged, but LOW.
        if (det.type == DetectionType::FLOCK && matchedByName && isBareSerialName(det.name)) {
            det.conf = Confidence::LOW_CONF;
        }
        // A Remote ID advert carries far more than the fact that it exists.
        // Decode it before the entry is posted so the log row can be named
        // after the actual aircraft rather than after a service UUID.
        if (det.type == DetectionType::DRONE) {
            LogLock lock;   // the loop writes the same records for a WiFi drone
            g_engine->mergeRemoteId(mac, adv->getPayload().data(),
                                    (uint16_t)adv->getPayload().size());
            const RemoteId::Info* rid = g_engine->remoteId(mac);
            if (rid && rid->haveBasic && rid->serial[0]) {
                strncpy(det.name, rid->serial, sizeof(det.name) - 1);
                det.name[sizeof(det.name) - 1] = '\0';
            }
        }
        // Set vendor label based on the matched table entry.
        if (det.type == DetectionType::AIRTAG) {
            // With its owner or apart from it: the one fact about a tag that
            // decides whether it is anyone's business. The frame says it: the
            // short "nearby" frame (0x02) only goes out while the owner's
            // phone is close, the full one (0x19) once it is not, and 0x07 is
            // a tag nobody has set up. That one says so by name, which is
            // also what the saved LOG keeps and what finds it its own page.
            uint8_t st = 0, fr = 0;
            const AppleTag tag = appleTag(adv->getPayload().data(), payLen(adv), &fr, &st);
            det.vendor = tag == AppleTag::FIND_MY ? "Find My" : "Apple";
            det.owner  = fr == 0x02 ? OWNER_WITH : fr == 0x19 ? OWNER_AWAY : OWNER_NONE;
            if (tag == AppleTag::NOT_SET_UP) snprintf(det.name, sizeof det.name, "Not set up");
            logOwner(det, st, fr);
        } else if (det.type == DetectionType::DRONE) {
            det.vendor = "DroneID";
        } else if (det.type == DetectionType::META) {
            // Which row matched, because META is four devices: Ray-Ban
            // Meta's own UUID, any Meta radio, Luxottica, Snap Spectacles.
            det.vendor = label ? label : "Meta";
        } else if (det.type == DetectionType::RAVEN) {
            det.vendor = matchedByOui && label ? label : "Raven";
        } else if (det.type == DetectionType::FLOCK) {
            det.vendor = "Flock-BLE";
        } else if (det.type == DetectionType::SAMSUNG_TAG) {
            det.vendor = "Samsung";
        } else if (det.type == DetectionType::GOOGLE_TAG) {
            // Find Hub, DULT or Chipolo: whichever row matched.
            det.vendor = label ? label : "Google";
            // Frame type 0x41 is unwanted-tracking-protection mode, which
            // the owner's phone turns on once the tag has been apart from
            // them for a while; 0x40 is the tag at home with its owner.
            const uint8_t ft = fmdnFrameType(adv->getPayload().data(), payLen(adv));
            if (ft) {
                det.owner = (ft == 0x41) ? OWNER_AWAY : OWNER_WITH;
                logOwner(det, 0, ft);
            }
        } else if (det.type == DetectionType::TILE) {
            det.vendor = "Tile";
        } else if (det.type == DetectionType::AXON) {
            // The tag, a service UUID, the company ID, or a name.
            det.vendor = label ? label : (strcasestr(det.name, "BodyWorn") ? "BodyWorn" : "Axon");
        } else if (det.type == DetectionType::IBEACON) {
            det.vendor = "iBeacon";
        } else if (det.type == DetectionType::HACKER) {
            // Over BLE: a Flipper (its three service UUIDs, or its name), a
            // nyanBOX, a wardriving bridge or a Biscuit (they set the label). The
            // Pineapple and the deauther arrive over WiFi and are labelled in
            // processWiFiQ().
            if (label && strcmp(label, "Flipper") != 0) det.vendor = label;
            else if (strncmp(det.name, "WardriveESP", 11) == 0 || strncmp(det.name, "iosESP", 6) == 0)
                det.vendor = "WardriveESP";
            else if (strncmp(det.name, "nyanBOX-", 8) == 0) det.vendor = "nyanBOX";
            else det.vendor = "Flipper";
            // It tells the other nyanBOXes its level; the row says it too.
            if (!strcmp(det.vendor, "nyanBOX") && det.name[0]) {
                const int lv = nyanBoxLevel(advPl.data(), (uint8_t)advPl.size());
                const size_t n = strlen(det.name);
                if (lv >= 0 && n < 16) snprintf(det.name + n, sizeof(det.name) - n, " LV %d", lv);
            }
        } else if (det.type == DetectionType::LISTENER) {
            // Sonos's company ID (0x05A7) and UUID (FE07) rows carry no label
            // and fell through to "BLE" in the log (#167); the WiFi side's OUI
            // rows already say Sonos. A HomePod's row names itself.
            det.vendor = label ? label : "Sonos";
        } else if (det.type == DetectionType::SKIMMER && label) {
            // The serial-port UUID's row. A skimmer matched on its NAME has
            // no label and stays "BLE": its page is found by the name.
            det.vendor = label;
        } else {
            det.vendor = matchedByOui && label ? label : "BLE";
        }
        g_engine->postBle(det);
    }
};
static BleScanCallbacks g_bleScanCallbacks;

// -------- the WiFi frame parser --------
// One 802.11 frame from the driver's promiscuous callback. `sigLen` is the
// frame's length on air; `avail` is how many bytes of it are actually here.
// Everything the frame is read for is bounded by `avail`.
//
// 802.11 frame header: bytes 0..23 contain frame control, duration,
// addr1 (DA, offset 4), addr2 (SA, offset 10), addr3 (BSSID, offset 16).
static void onWifiFrame(const uint8_t* frame, uint16_t sigLen, uint16_t avail, int8_t rssi, uint8_t channel) {
    s_wifiRaw++;
    if (!g_engine) return;
    {
        const uint8_t ch = channel;
        if (ch >= 1 && ch <= 13 && s_chanFrames[ch] < 0xFFFF) s_chanFrames[ch]++;
    }
    if (sigLen < 24 || avail < 24) return;
    const uint8_t fc0 = frame[0];
    const uint8_t type    = (fc0 & 0x0C) >> 2;
    const uint8_t subtype = (fc0 & 0xF0) >> 4;
    // Management frame probe request: type=0, subtype=4
    if (type == 0 && subtype == 4) {
        // addr2 (transmitter) is at offset 10
        g_engine->postWiFi(frame + 10, rssi, channel);
    } else if (type == 2) {
        // Data frame: addr1 (DA) and addr2 (SA) both interesting
        g_engine->postWiFi(frame + 4,  rssi, channel);
        g_engine->postWiFi(frame + 10, rssi, channel);
    } else if (type == 0 && subtype == 8) {
        // Beacon: fixed params (timestamp+interval+capability) run
        // 12 bytes after the 24-byte header, then the information
        // elements. They end four bytes before the end of the frame (the
        // FCS) -- unless the frame arrived cut short, in which case they
        // end where the bytes do.
        const uint32_t ieEnd = (avail >= sigLen) ? (sigLen > 4u ? sigLen - 4u : 0u) : avail;
        const uint16_t ieLen = (ieEnd > 36u) ? (uint16_t)(ieEnd - 36u) : 0;
        const uint8_t* ies = frame + 36;
        // The SSID is the first element: tag 0x00, 1-byte length, then up
        // to 32 bytes of SSID (unescaped, not null-terminated in the frame).
        char ssid[33] = {0};
        if (ieLen >= 2 && ies[0] == 0x00) {
            uint8_t ssidLen = ies[1];
            if (ssidLen > 32) ssidLen = 32;
            if (2u + ssidLen <= ieLen) {
                memcpy(ssid, ies + 2, ssidLen);
                ssid[ssidLen] = 0;
            }
        }
        // Capability info is the last 2 bytes of the 12-byte fixed
        // parameter block following the 24-byte header, so offset
        // 34. Bit 4 (0x10) is Privacy: set means this BSS requires
        // encryption. That one bit is what separates a mesh node
        // from an evil twin -- see noteApBeacon().
        const bool enc = (avail > 35) && ((frame[34] & 0x10) != 0);
        // A pwnagotchi's beacon is checked before it is treated as an
        // ordinary AP: this is a device announcing itself to its own kind, not
        // an access point offering a network. It goes in under an address made
        // from its identity, with its name where the SSID would have been.
        PwnHeard pwn;
        // A drone's WiFi Remote ID rides in its beacons as a vendor
        // element (issue #15): posted as a drone, named by its serial
        // when the pack carried its Basic ID.
        RemoteId::Info rid;
        if (ieLen && RemoteId::mergeBeacon(ies, ieLen, rid, 0)) {
            g_engine->postDrone(frame + 10, rssi, channel, rid);
        } else if (pwnagotchiRead(frame, (uint32_t)(avail < sigLen ? avail : sigLen), pwn)) {
            g_engine->postWiFi(pwn.mac, rssi, channel, pwn.name, false, true);
        } else {
            g_engine->postWiFi(frame + 16, rssi, channel, ssid, enc);
        }
    } else if (type == 0 && subtype == 13) {
        // An action frame. The one kind read here is a drone's WiFi NAN
        // broadcast, the same pack its beacons would carry.
        const uint32_t end = (avail >= sigLen) ? sigLen - 4u : avail;   // sigLen is 24 or more: checked above
        RemoteId::Info rid;
        if (end > 24u && RemoteId::mergeNan(frame + 24, (uint16_t)(end - 24u), rid, 0))
            g_engine->postDrone(frame + 10, rssi, channel, rid);
    } else if (type == 0 && (subtype == 12 || subtype == 10)) {
        // Deauthentication, and disassociation, which the same tools
        // send: addr2 (transmitter -- the attacker, or a spoofed AP
        // address) at the same offset probe requests use above, and
        // whether addr1 is the broadcast address, which is what a
        // flood is usually aimed at. A single frame here is completely
        // normal WiFi traffic (a phone disconnecting, an AP restarting);
        // postDeauth()/processDeauthQ() is what actually decides
        // whether a BURST of them is happening.
        bool bcast = true;
        for (int i = 4; i < 10; i++) if (frame[i] != 0xFF) { bcast = false; break; }
        g_engine->postDeauth(frame + 10, rssi, channel, bcast);
    }
}


// -------- DetectionEngine --------

void DetectionEngine::saveLifetimeByType() {
    _prefs.putBytes("typetot", _lifetimeByType, sizeof(_lifetimeByType));
}

bool DetectionEngine::init() {
    if (g_engine) return true;
    g_engine = this;
    if (!s_logMx) s_logMx = xSemaphoreCreateRecursiveMutex();

    // The SD card is mounted LAST, after both radios -- see the end of this
    // function. It used to be first, and on a board with a card in the slot
    // the mount took the heap Bluetooth's controller needs a moment later:
    // NimBLEDevice::init() hit ESP_ERR_NO_MEM inside an ESP_ERROR_CHECK,
    // aborted, and the board rebooted every three seconds, forever. That was
    // "the SD boot loop", filed for months as a display-driver problem
    // because the boards it showed on happened to be the ones with cards in.

    // Lifetime detection count survives reboots — Squachy references it
    // for milestone quips. Live _typeCounts above deliberately don't
    // persist (they decay when a detection goes stale), so this is
    // tracked separately.
    _prefs.begin("squachwatch", false);
    _lifetimeTotal = _prefs.getUInt("total", 0);
    // A short read means the key predates this field or the type list has
    // grown since it was written; take what is there and leave the rest at
    // zero rather than discarding counts someone has spent months earning.
    {
        size_t have = _prefs.getBytesLength("typetot");
        if (have > sizeof(_lifetimeByType)) have = sizeof(_lifetimeByType);
        if (have >= sizeof(uint32_t)) _prefs.getBytes("typetot", _lifetimeByType, have);
    }

    // 2. WiFi promiscuous mode for OUI/SSID detection
    //
    // Each radio start is announced -- and flushed, so the line is out before
    // the step that might brown the board out -- because a brownout leaves no
    // crash dump and the reset reason alone does not say which of the two it
    // was. A board that boot-loops prints the last one it reached.
    static const bool SLIM_WIFI = true;    // A/B on the bench: 45 frames/40 s slim, 20/45 s stock
    BOOT_STAGE(4);
#if defined(ESP_PLATFORM)
    heap_caps_register_failed_alloc_callback(onAllocFail);
#endif
    Serial.println("[boot] starting WiFi");
    serialFlush();
    Serial.printf("[boot] heap before WiFi: %lu free, %lu largest\n", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS));
    WiFi.mode(WIFI_STA);
    BOOT_STAGE(11);
    WiFi.disconnect();
    delay(50);
    // The driver again, on a sniffer's budget. The Arduino core starts WiFi
    // sized for a laptop-style connection: four DMA receive buffers, a
    // cache of transmit buffers, packet aggregation both ways. A board that
    // listens and only ever transmits for an update needs the minimum of
    // each, and the difference is heap nothing else can reach. The core's
    // network interface stays; it is re-attached to the new driver so an
    // update over WiFi still gets an address.
    if (SLIM_WIFI) {
        esp_wifi_stop();
        esp_wifi_deinit();
        BOOT_STAGE(12);
        // A tick between the teardown and the rebuild. esp_wifi_deinit()
        // can return before the last of
        // the teardown has run on its task, and an esp_wifi_init() in the
        // same tick races it: the driver comes up with the RECEIVER OFF --
        // scans find no networks and the sniffer no frames, in every
        // configuration, while transmitting works and the BLE receiver next to
        // it hears everything. Ten milliseconds is the
        // margin.
        delay(10);
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        cfg.static_rx_buf_num  = 2;    // the DMA landing zone; 2 is the floor
        cfg.dynamic_rx_buf_num = SQW_WIFI_RX_DYN;
        cfg.static_tx_buf_num  = 0;
        cfg.dynamic_tx_buf_num = 8;
        cfg.tx_buf_type        = 1;
        cfg.cache_tx_buf_num   = 1;    // cannot be zero with dynamic TX
        cfg.ampdu_rx_enable    = 0;
        cfg.ampdu_tx_enable    = 0;
        cfg.amsdu_tx_enable    = 0;
        cfg.csi_enable         = 0;
        cfg.mgmt_sbuf_num      = 6;    // the floor
        cfg.nvs_enable         = 0;
        const esp_err_t rc = esp_wifi_init(&cfg);
        if (rc == ESP_OK) {
            esp_netif_t* sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
            if (sta) esp_netif_attach_wifi_station(sta);
            esp_wifi_set_mode(WIFI_MODE_STA);
            esp_wifi_start();
            BOOT_STAGE(13);
        } else {
            Serial.printf("[boot] slim WiFi init failed (%d), back to the core's\n", (int)rc);
            WiFi.mode(WIFI_OFF);
            WiFi.mode(WIFI_STA);
        }
    }
    Serial.printf("[boot] heap with WiFi started: %lu free, %lu largest\n", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS));
    esp_wifi_set_promiscuous(true);
    BOOT_STAGE(14);
    wifi_promiscuous_filter_t filter;
    filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;
    esp_wifi_set_promiscuous_filter(&filter);
    esp_wifi_set_promiscuous_rx_cb([](void* buf, wifi_promiscuous_pkt_type_t) {
        const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;
        onWifiFrame(pkt->payload, pkt->rx_ctrl.sig_len, pkt->rx_ctrl.sig_len, pkt->rx_ctrl.rssi, pkt->rx_ctrl.channel);
    });


    // 3. NimBLE scan — onResult() fires live per-advertisement via
    // g_bleScanCallbacks (see above), not via a scan-complete callback
    // that would never fire on an indefinite (duration 0) scan.
    // A breath between the two radios' start-up bursts, so the supply is not
    // asked for both at once -- see the backlight note in main.cpp's setup().
    delay(150);
    s_bootHeap.wifiFree    = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    s_bootHeap.wifiLargest = heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS);
    Serial.printf("[boot] heap with WiFi up: %lu free, %lu largest\n",
                  (unsigned long)s_bootHeap.wifiFree, (unsigned long)s_bootHeap.wifiLargest);
    BOOT_STAGE(5);
    Serial.println("[boot] starting Bluetooth");
    serialFlush();
    NimBLEDevice::init("");
    s_bleLive = true;
    BOOT_STAGE(6);
    NimBLEScan* scan = NimBLEDevice::getScan();
    // Passive to start, whatever the room: the first second of an active
    // scan in a crowded building is what killed a user's board. Active
    // comes once the rate of adverts says the room can afford it -- see
    // scanModeTick() below.
    scan->setActiveScan(false);
    scan->setInterval(100);
    // The Bluetooth scan and the WiFi sniffer share one radio, and the scan
    // window is the share. Measured on the bench 2026-09-15, four minutes each
    // at the same spot: window 99 gave 44 WiFi frames and 2641 adverts, 75 gave
    // 866 frames and 2458 adverts, 50 gave 1851 frames and 1485 adverts. At 99
    // the sniffer was deaf -- one frame a second in a house with a router
    // beaconing ten times a second -- and 75 buys it twenty times that for a
    // dip in adverts inside run-to-run noise. 50 costs half the adverts.
    scan->setWindow(75);
    scan->setDuplicateFilter(false);
    // How long an active scan waits for a device's reply before reporting
    // it as it is and letting its record go. The library's default is the
    // longest advertising interval, 10.24 s, and at 200 unanswering devices
    // a second that is two thousand records -- the college-floor crash, and
    // the fake flood reproduces it in seconds. A reply that is coming
    // arrives inside the same advertising event, well under a millisecond,
    // so 200 ms loses none and bounds the list to a few dozen records.
    scan->setScanResponseTimeout(200);
    // wantDuplicates=true: every sighting of a device reaches the
    // callbacks, not just the first, so lastSeen/RSSI keep updating
    // (postBle()/expireStale() rely on that for the still-active log).
    scan->setScanCallbacks(&g_bleScanCallbacks, true);
    // Without this, NimBLE keeps its OWN permanent record of every
    // distinct BLE address it has ever seen since scan start (a
    // separate, unbounded structure from our own bounded 200-entry
    // _log) -- one new NimBLEAdvertisedDevice heap allocation per
    // never-before-seen address, held forever because this scan runs
    // indefinitely (duration 0) and never fires a scan-complete
    // callback to clear it. Confirmed on real hardware: a commute
    // exposes a steady stream of genuinely distinct devices (phones,
    // headsets, cars, AirTags), and that leak crashed the device after
    // enough of them. maxResults=0 is documented in NimBLEScan.cpp as
    // "none (callbacks only)" — it deletes each device immediately
    // after onResult() returns instead of retaining it, which is
    // exactly this project's usage (everything comes through the
    // per-advertisement callback; the retained-results list and the
    // scan-complete callback below are never read).
    scan->setMaxResults(0);
    scan->start(0, false, false);   // forever; not a restart
    BOOT_STAGE(7);
    s_bootHeap.bleFree    = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    s_bootHeap.bleLargest = heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS);
    Serial.printf("[boot] heap with Bluetooth up: %lu free, %lu largest\n",
                  (unsigned long)s_bootHeap.bleFree, (unsigned long)s_bootHeap.bleLargest);

    // 4. BT Classic inquiry for skimmer names (best-effort, every 60 s)
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_ENABLED) {
        // We don't try to *start* the controller here — NimBLE may have
        // taken it over. The v1.0 implementation is BLE-only for skimmers
        // (advertised name match). Documented in docs/DETECTIONS.md.
    }

    // 5. SD card (best-effort), now that the radios have what they need.
    _sd.begin();
    BOOT_STAGE(8);

    return true;
}


// ---- the scan-result flush --------------------------------------------------
// The scan is restarted once a minute. Under the old library this was the
// only thing that ever freed a record for a device that never answered a
// scan request; the 200 ms reply timeout set in init() does that now, and
// detection no longer waits on the reply (see onDiscovered). What the
// restart still does: it clears the duplicate cache and any record the
// timeout has not reached, and it is the moment a mode change or a WINDOW
// command takes effect. It costs the adverts of the stop/start gap, and any
// device still inside its 200 ms wait at that moment is dropped from the
// library's list unreported -- which is why first-sight detection matters.
static const uint32_t SCAN_FLUSH_MS = 60000;
// The minute was sized at a workplace where the list grew 480 bytes a
// minute. A user's board in a denser place -- 129 adverts a second, and a
// screen photo of DIAGNOSTICS to prove it -- ate the heap in 28 seconds and
// aborted in the host task before the first flush ever came round. So the
// heap is watched too: a flush also goes out the moment the largest free
// block falls under this, no more than once every few seconds.
static const uint32_t SCAN_FLUSH_MIN_MS   = 4000;
// Measured on the bench: a healthy 2.8" board has 12 KB in a piece with
// Bluetooth up, and a board under real pressure sat at 5 KB and below, so
// the bar goes between them. At 20 KB it fired every four seconds at rest.
static const uint32_t SCAN_FLUSH_BLOCK_B  = 8192;
// A breath after the radios come up, no more: the same user's board, with
// fifteen seconds here, was dead at two seconds up.
static const uint32_t SCAN_FLUSH_SETTLE_MS = 1000;
// And when flushing is not enough -- the same user's board, on the first
// fix, flushed six times in 28 seconds, 9 KB each, and sat at 14 KB free
// with a 5 KB largest block between them -- the scan goes PASSIVE for a
// while. A passive scan sends no scan requests, so nothing waits on a
// scan response and the list cannot grow at all. What it costs is the
// scan responses themselves: the names some devices only give when asked.
// Two minutes of that, then active again, and again if it comes to it.
static const uint32_t SCAN_PASSIVE_MS     = 120000;
static const uint8_t  SCAN_PRESSED_LIMIT  = 3;       // pressed flushes inside a minute
// And the rate itself decides, before the heap ever has to: an active scan
// keeps a record for every device it has asked and not yet heard back from,
// and at 184 adverts a second (a college IT floor, measured on a user's
// board) those records ate a 14 KB block in under a second. So the scan is
// passive until the room has been quiet for a while, active while it stays
// quiet, and passive again the moment it gets loud. A passive scan misses
// only what a device says when asked: some names.
static const uint32_t SCAN_ACTIVE_BELOW   = 50;      // adverts/s: quiet enough to ask
// Raised from 90 to 300 on 2.x: with the 200 ms reply timeout an active scan
// costs about 3 KB under a 200-a-second flood (measured, the fake flood plus
// a Flipper), so a busy room keeps its names. Passive is
// still the net above this, and heap pressure still forces it regardless.
static const uint32_t SCAN_PASSIVE_ABOVE  = 300;     // adverts/s: too loud to keep asking
// The block an active scan needs to spare before it starts. Measured on the
// bench: a 2.8" board has 12 KB in a piece once Bluetooth is up, and ran
// active scans on that for a year, so the bar sits under it.
static const uint32_t SCAN_ACTIVE_BLOCK_B = 8192;
static const uint32_t SCAN_MODE_SETTLE_MS = 5000;    // listen this long before the first change
static const uint32_t SCAN_MODE_DWELL_MS  = 30000;   // and this long between changes
static volatile bool  s_wantPassive = true;          // the loop task's decision, read on the host task
static uint32_t       s_advRate     = 0;             // adverts/s over the last second
static uint32_t       s_lastFlush   = 0;
static uint32_t       s_pressedAt[SCAN_PRESSED_LIMIT] = { 0, 0, 0 };
static uint8_t        s_pressedIx   = 0;
static volatile uint32_t s_passiveUntil = 0;        // read on the host task
static bool           s_passiveNow  = true;          // what the host task last set: passive from init()
bool scanPassiveNow() { return s_passiveNow; }
static ScanFlushStats s_flush       = { 0, 0, 0 };   // written on the host task
static uint32_t       s_flushLogged = 0;
static struct ble_npl_event s_flushEv;
static bool           s_flushEvReady = false;

ScanFlushStats scanFlushStats() { return s_flush; }

// Runs on the NimBLE host task.
static void scanFlushOnHost(struct ble_npl_event*) {
    NimBLEScan* scan = NimBLEDevice::getScan();
    // Checked again here: a raw scan may have started, or scanning been
    // switched off, between the post and now.
    if ((g_rawMode != RawScanMode::NONE && !(g_rawMode == RawScanMode::REST && !g_restBle)) ||
        !scan || !scan->isScanning()) return;
    // Measured across the stop alone -- start() may allocate, and that is not
    // what this number is for.
    const uint32_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    scan->stop();
    const uint32_t after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    // Active or passive, as the loop task decided; the mode only takes at
    // a start, which is why the decision is carried in here.
    const uint32_t nowMs = millis();
    (void)nowMs;
    if (s_intervalReq) { scan->setInterval(s_intervalReq); s_intervalReq = 0; }
    if (s_windowReq) { scan->setWindow(s_windowReq); s_windowReq = 0; }
    const bool passive = s_wantPassive;
    if (passive != s_passiveNow) { scan->setActiveScan(!passive); s_passiveNow = passive; }
    scan->start(0, false, true);
    const uint32_t freed = (after > before) ? after - before : 0;
    s_flush.lastFreed   = freed;
    s_flush.totalFreed += freed;
    s_flush.count++;
}

// Once a second: the advert rate, and whether the scan should be asking.
// Returns true when the mode changed and the scan wants a restart.
static bool scanModeTick(uint32_t now, uint32_t largest) {
    static uint32_t lastAt = 0, lastRaw = 0, modeSince = 0;
    if (now - lastAt < 1000) return false;
    const uint32_t raw = s_advRaw;
    s_advRate = (raw - lastRaw) * 1000UL / (now - lastAt);
    lastRaw = raw;
    lastAt  = now;
    // An expired deadline is cleared, not left set: 2^31 ms later the signed
    // difference turns positive again and would pin the scan passive for
    // another 24.8 days.
    if (s_passiveUntil && (int32_t)(s_passiveUntil - now) <= 0) s_passiveUntil = 0;
    const bool pressedWindow = s_passiveUntil != 0;
    bool want = s_wantPassive;
    // Heap pressure first: the bench may pin the scan active to watch it
    // suffer, but a board that is out of room goes passive whatever the pin
    // says, since the pin ships in every build and the abort is real. That
    // is the pressed window (three early flushes in a minute) and the same
    // block bar that gates going active in AUTO.
    if (pressedWindow)       want = true;
    else if (s_scanPin == 1) {
        // Pinned active, while there is room: under the bar it goes passive
        // at once, and comes back only after the same dwell AUTO keeps, or
        // a flood that hovers at the bar would restart the scan every second.
        if (largest < SCAN_ACTIVE_BLOCK_B) want = true;
        else if (!s_wantPassive || now - modeSince >= (modeSince ? SCAN_MODE_DWELL_MS : SCAN_MODE_SETTLE_MS)) want = false;
    }
    else if (s_scanPin == 2) want = true;
    else if (!s_wantPassive && s_advRate > SCAN_PASSIVE_ABOVE) want = true;
    else if (s_wantPassive && now - modeSince >= (modeSince ? SCAN_MODE_DWELL_MS : SCAN_MODE_SETTLE_MS) &&
             s_advRate < SCAN_ACTIVE_BELOW && largest >= SCAN_ACTIVE_BLOCK_B) want = false;
    if (want == s_wantPassive) return false;
    s_wantPassive = want;
    modeSince = now;
    Serial.printf("[scan] %s: %lu adverts/s, largest block %lu\n",
                  want ? "passive, the room is loud" : "active, the room is quiet",
                  (unsigned long)s_advRate, (unsigned long)largest);
    return true;
}

uint32_t advertRate() { return s_advRate; }


static void scanFlushTick() {
    // The heap walk below takes the heap lock for a few hundred microseconds;
    // ten times a second is plenty for a seatbelt the adverts outrun anyway
    // only in bursts, and at 25-30 fps it was being done three times as often.
    static uint32_t s_lastTickMs = 0;
    const uint32_t tickNow = millis();
    if (s_lastTickMs && tickNow - s_lastTickMs < 100) return;
    s_lastTickMs = tickNow;
    if (!bleLive()) {
        s_heapLow = heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS) < 1536;
        return;
    }
    // Printed from here rather than the host task, which should never be kept
    // waiting on the UART.
    if (s_flush.count != s_flushLogged) {
        s_flushLogged = s_flush.count;
        Serial.printf("[scan] restart %lu freed %lu B (%lu total), heap %lu, largest %lu, dropped %lu, lowest ever %lu, refused %lu\n",
                      (unsigned long)s_flush.count, (unsigned long)s_flush.lastFreed,
                      (unsigned long)s_flush.totalFreed, (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                      (unsigned long)heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS),
                      (unsigned long)s_advertsDropped,
                      (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)s_allocFails);
    }
    const uint32_t now = millis();
    const uint32_t largest = heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS);
    s_heapLow = largest < 1536;
    bool modeChanged = scanModeTick(now, largest);
    if (s_windowPending) { s_windowPending = false; modeChanged = true; Serial.printf("[scan] window %u from the next restart\n", (unsigned)s_windowReq); }
    // A passive scan holds nothing between flushes, so heap pressure there
    // is somebody else's and a restart would not help.
    const bool pressed = !s_passiveNow && largest < SCAN_FLUSH_BLOCK_B && now > SCAN_FLUSH_SETTLE_MS &&
                         now - s_lastFlush >= SCAN_FLUSH_MIN_MS;
    if (!pressed && !modeChanged && now - s_lastFlush < SCAN_FLUSH_MS) return;
    if (pressed) {
        Serial.printf("[scan] heap pressed: largest block %lu, flushing early\n", (unsigned long)largest);
        // Three pressed flushes inside a minute: flushing is losing, go passive.
        s_pressedAt[s_pressedIx] = now;
        s_pressedIx = (uint8_t)((s_pressedIx + 1) % SCAN_PRESSED_LIMIT);
        bool allRecent = true;
        for (uint8_t i = 0; i < SCAN_PRESSED_LIMIT; i++)
            if (!s_pressedAt[i] || now - s_pressedAt[i] > 60000) allRecent = false;
        if (allRecent && !(s_passiveUntil && (int32_t)(s_passiveUntil - now) > 0)) {
            s_passiveUntil = (now + SCAN_PASSIVE_MS) | 1u;   // never 0, which means unset
            for (uint8_t i = 0; i < SCAN_PRESSED_LIMIT; i++) s_pressedAt[i] = 0;
            Serial.printf("[scan] passive for %lu s: too many devices for the heap here\n",
                          (unsigned long)(SCAN_PASSIVE_MS / 1000));
        }
    }
    s_lastFlush = now;
    NimBLEScan* scan = NimBLEDevice::getScan();
    // Never restart a scan that is not running: that would be switching
    // Bluetooth scanning back on behind whoever turned it off.
    if (!scan || !scan->isScanning()) return;
    if (!s_flushEvReady) {
        ble_npl_event_init(&s_flushEv, scanFlushOnHost, nullptr);
        s_flushEvReady = true;
    }
    // A post while the last one is still queued is ignored by NimBLE's port.
    ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &s_flushEv);
}


// When the radios stopped listening for the detection log (NEARBY, a WiFi
// sweep, an update), so the rows can be given that time back on return.
// Without it, everything still in the room went stale on the first pass
// after a minute away and then "arrived" again: hits +1, a black-box row,
// a fresh ALERT for a tag that never left. A rest (CHARGE MODE)
// is not counted here; that is how the rest is meant to behave.
static uint32_t s_agePausedAt = 0;   // 0 = listening
static void noteAgeingPaused() { if (!s_agePausedAt) s_agePausedAt = millis() | 1u; }

void DetectionEngine::resumeAgeing() {
    if (!s_agePausedAt) return;
    const uint32_t now = millis();
    const uint32_t gap = now - s_agePausedAt;
    s_agePausedAt = 0;
    LogLock lock;
    for (uint8_t i = 0; i < _logCount; i++) {
        Detection& d = _log[(_logHead + LOG_CAP - 1 - i) % LOG_CAP];
        if (!d.active) continue;
        uint32_t seen = d.lastSeen + gap;
        if ((int32_t)(seen - now) > 0) seen = now;   // heard again since: never ahead of now
        d.lastSeen = seen;
    }
}


void DetectionEngine::loop() {
    if (_huntKind != WatchKind::NONE) _hunt.update(millis());
    {
        static uint32_t wf = 0, ad = 0;
        if (s_wifiRaw != wf) { wf = s_wifiRaw; s_wifiHeardAt = millis() | 1u; }
        if (s_advRaw != ad)  { ad = s_advRaw;  s_bleHeardAt  = millis() | 1u; }
    }
    // A tag that changed its address: the owner's word about it follows.
    while (_movedTail != _movedHead) {
        const Moved& m = _moved[_movedTail];
        IgnoreList::follow(m.from, m.to);
        if (WatchList::follow(m.from, m.to) && _watchBle && memcmp(_watchMac, m.from, 6) == 0) memcpy(_watchMac, m.to, 6);
        _movedTail = (uint8_t)((_movedTail + 1) % 4);
    }
    // The watch list's clock stops while part of the radio is elsewhere: a
    // rest, or a hunt sitting on one channel. Nobody left; nobody listened.
    {
        static uint32_t deafAt = 0;
        const uint32_t now = millis();
        const bool deaf = g_rawMode != RawScanMode::NONE || _huntFocus;
        if (deaf) { if (!deafAt) deafAt = now | 1u; }
        else {
            if (deafAt) { WatchList::paused(now - deafAt, now); deafAt = 0; }
            WatchList::tick(now);
        }
    }
    // Resting radios still take the BLE side of the loop when BLE is up;
    // only the WiFi steps below are skipped, since WiFi is stopped.
    if (g_rawMode != RawScanMode::NONE && g_rawMode != RawScanMode::REST) {
        // A raw scan owns the radio right now -- channel hopping here
        // would fight WiFi.scanNetworks()'s own hopping during a WIFI
        // sweep, and the WiFi promiscuous queue is empty anyway (it's
        // disabled for the duration of either raw mode, see
        // startRawBleScan/startRawWifiScan).
        // The seatbelt still has to move: the host task keeps building
        // strings for every advert during NEARBY, and a flag frozen at
        // "fine" is the abort it exists to prevent (frozen at "low", every
        // advert is dropped and NEARBY lists nothing).
        s_heapLow = heap_caps_get_largest_free_block(HEAP_PRESSURE_CAPS) < 1536;   // internal RAM only: see the note at HEAP_PRESSURE_CAPS
        noteAgeingPaused();
        _sd.tick();
        return;
    }
    // Back from NEARBY, a WiFi sweep or an update: the room was not being
    // listened to, so that time does not count against "last seen".
    resumeAgeing();
    // Where the board is, for the trail: the WiFi fingerprint.
    Places::tick(millis());
    // After the raw-scan return above, so a raw scan that owns the radio is
    // never restarted out from under it.
    scanFlushTick();
    if (g_rawMode != RawScanMode::REST) {
        hopChannel();
        processWiFiQ();
        processDeauthQ();
    }
    expireStale();
    // A flood too fast for its fakes to go stale: more new addresses of one
    // type in a minute than a crowd makes. Counted on the host task in
    // pushLog, read here once a minute; a lost increment is one fake fewer.
    {
        static uint32_t at = 0;
        static uint16_t seen[SpamWatch::TYPES];
        const uint32_t now = millis();
        if (now - at >= 60000) {
            at = now;
            for (uint8_t k = 0; k < SpamWatch::TYPES; k++) {
                const uint16_t n = _newBle[k], fresh = (uint16_t)(n - seen[k]);
                seen[k] = n;
                if (_spam.noteBurst(k, fresh, now))
                    Serial.printf("[spam] %s flood: %u new addresses in a minute; one alert, then quiet\n",
                                  detectionTypeName((DetectionType)k), (unsigned)fresh);
            }
        }
    }
    decayChannelActivity();
    saveLifetime(millis());
    drainBlackBox(millis());
    if (_sdQTail != _sdQHead) {
        _sd.logEvent(_sdQ[_sdQTail]);
        _sdQTail = (uint8_t)((_sdQTail + 1) % SD_Q_CAP);
    }
    _sd.tick();
}

void DetectionEngine::decayChannelActivity() {
    uint32_t now = millis();
    for (uint8_t ch = 1; ch <= 13; ch++) {
        if (_channelActivity[ch] > 0 && now - _channelLastMs[ch] > 200) {
            _channelActivity[ch] = (_channelActivity[ch] > 4) ? _channelActivity[ch] - 4 : 0;
            _channelLastMs[ch] = now;
        }
    }
}

void DetectionEngine::hopChannel() {
    // Cycling 1-13 -- without this the promiscuous sniffer stays parked on
    // whatever channel the radio defaulted to and only ever sees traffic on
    // that one channel, missing anything (real hardware included, not just
    // test rigs) transmitting elsewhere in the band.
    //
    // Not an even 300 ms each any more. Most of a building's WiFi sits on
    // two or three channels and the rest are often silent, so the busy ones
    // get more of the sweep and the silent ones a quick look. The sweep
    // still takes about four seconds, and the shortest look still outlasts a router's
    // beacon interval (about 100 ms).
    const uint32_t now = millis();
    if (now - _lastHopMs < _dwellMs) return;
    if (_huntFocus && _huntKind == WatchKind::WIFI) {
        uint8_t ch; uint16_t ms;
        if (_huntTune.next(now, ch, ms)) {
            if (ch <= 13) { _wifiChannel = ch; s_chanFrames[ch] = 0; }
            _lastHopMs = now;
            _dwellMs   = ms;
            setSniffChannel(ch);
            return;
        }
    }
    {
        // How busy the channel being left was: frames a second, times 16.
        // A visit that ran long (the loop was held up, or the radios were
        // resting) says nothing fair, so it is not scored.
        const uint32_t spent = now - _lastHopMs;
        const uint32_t f = s_chanFrames[_wifiChannel];
        s_chanFrames[_wifiChannel] = 0;
        if (spent <= 2u * _dwellMs + 200u) {
            uint32_t rate = f * 16000u / (spent ? spent : 1);
            if (rate > 0xFFFFu) rate = 0xFFFFu;
            s_chanRate[_wifiChannel] = (uint16_t)(((uint32_t)s_chanRate[_wifiChannel] * 3u + rate) / 4u);
        }
    }
    _lastHopMs = now;
    _wifiChannel = (_wifiChannel % 13) + 1;
    s_chanFrames[_wifiChannel] = 0;
    // Shares: 4 for a channel at least a quarter as busy as the busiest,
    // 2 for one with anything on it, 1 for a silent one. Split 3.9 s.
    // Channel 6 never gets the quick look: it is where WiFi NAN lives, and a
    // drone speaks there only every half second.
    uint16_t top = 0;
    for (uint8_t c = 1; c <= 13; c++) if (s_chanRate[c] > top) top = s_chanRate[c];
    uint16_t total = 0, mine = 2;
    for (uint8_t c = 1; c <= 13; c++) {
        const uint16_t r = s_chanRate[c];
        const uint16_t sh = !top ? 2 : (r * 4u >= top ? 4 : (r || c == 6 ? 2 : 1));
        total += sh;
        if (c == _wifiChannel) mine = sh;
    }
    _dwellMs = (uint16_t)(3900u * mine / total);
    if (_dwellMs < 120) _dwellMs = 120;
    setSniffChannel(_wifiChannel);
}


void DetectionEngine::clearLog() {
    LogLock lock;
    _logCount = 0;
    _logHead  = 0;
    _latest   = nullptr;
    for (uint8_t i = 0; i < (uint8_t)DetectionType::COUNT; i++) {
        _typeCounts[i] = 0;
        _outCount[i]   = 0;
    }
    outSeenClear(-1);
}

void DetectionEngine::outSeenClear(int type) {
    for (uint8_t k = 0; k < OUT_SEEN; k++)
        if (type < 0 || _outSeen[k].type == (uint8_t)(type + 1)) _outSeen[k].type = 0;
}

void IRAM_ATTR DetectionEngine::postWiFi(const uint8_t* mac, int8_t rssi, uint8_t channel,
                                         const char* ssid, bool encrypted,
                                         bool pwnagotchi, bool drone) {
    if (!mac) return;
    // Group-addressed (broadcast/multicast) destinations can never be a
    // real device: bit 0 of byte 0 is the I/G bit, and every OUI in
    // kOuiTable is a globally-administered unicast prefix with it
    // clear, so these could only ever fall through lookupOui() as
    // UNKNOWN. Rejected here rather than in processWiFiQ() because the
    // queue only holds 7 entries and is drained once per rendered
    // frame -- a slot spent on ff:ff:ff:ff:ff:ff or 01:00:5e:... is a
    // slot a real beacon can't have.
    //
    // This costs the RF-spectrum background's channel-activity level
    // nothing: the data-frame path that produces these is the same one
    // that also posts addr2 (the transmitter, always unicast) with an
    // identical rssi/channel, so every frame still lands in that
    // running maximum exactly once.
    if (mac[0] & 0x01) return;
    uint8_t next = (_wifiQHead + 1) % WIFI_Q_CAP;
    // Past five of its seven places, only a frame some signature knows (asked
    // only then: a quiet queue costs nothing). See MustHear::queueTakes().
    const uint8_t used = (uint8_t)((_wifiQHead + WIFI_Q_CAP - _wifiQTail) % WIFI_Q_CAP);
    if (!MustHear::queueTakes(used, WIFI_Q_CAP, false) &&
        !(MustHear::queueTakes(used, WIFI_Q_CAP, true) &&
          (pwnagotchi || drone || isWatched(mac, false) || isHunted(mac, false) ||
           lookupOui(mac) != DetectionType::UNKNOWN ||
           (ssid && ssid[0] && (MyAlerts::match(ssid) >= 0 || lookupSsid(ssid) != DetectionType::UNKNOWN))))) return;
    WiFiQEntry& e = (WiFiQEntry&)_wifiQ[_wifiQHead];
    memcpy((void*)e.mac, mac, 6);
    e.rssi    = rssi;
    e.channel = channel;
    if (ssid && ssid[0]) {
        strncpy((char*)e.ssid, ssid, sizeof(e.ssid) - 1);
        e.ssid[sizeof(e.ssid) - 1] = 0;
    } else {
        e.ssid[0] = 0;
    }
    e.encrypted = encrypted;
    e.pwnagotchi = pwnagotchi;
    e.drone      = drone;
    _wifiQHead = next;
}

void IRAM_ATTR DetectionEngine::postDeauth(const uint8_t* mac, int8_t rssi, uint8_t channel, bool bcast) {
    if (!mac) return;
    uint8_t next = (_deauthQHead + 1) % DEAUTH_Q_CAP;
    if (next == _deauthQTail) return;           // queue full, drop
    DeauthQEntry& e = (DeauthQEntry&)_deauthQ[_deauthQHead];
    memcpy((void*)e.mac, mac, 6);
    e.rssi    = rssi;
    e.channel = channel;
    e.bcast   = bcast;
    _deauthQHead = next;
}

void DetectionEngine::processDeauthQ() {
    while (_deauthQTail != _deauthQHead) {
        LogLock lock;
        DeauthQEntry e;
        {
            noInterrupts();
            e = (const DeauthQEntry&)_deauthQ[_deauthQTail];
            _deauthQTail = (_deauthQTail + 1) % DEAUTH_Q_CAP;
            interrupts();
        }

        uint32_t now = millis();
        // Every broadcast frame, whoever sent it, in one shared window.
        if (now - _deauthAllStart > DEAUTH_WINDOW_MS) { _deauthAllStart = now; _deauthAllBcast = 0; }
        if (e.bcast && _deauthAllBcast < 255) _deauthAllBcast++;

        // This sender's rolling window: resets after a gap longer than the
        // window itself, so an isolated frame (normal traffic) never counts
        // toward a burst that happened long before or after it. A sender
        // not seen before takes a slot whose window has run out -- the
        // oldest of those -- and never one still counting: pushing a live
        // count out let a sender rotation keep every count under the bar.
        DeauthSender* s = nullptr;
        for (uint8_t i = 0; i < DEAUTH_SENDERS; i++)
            if (memcmp(_deauthSenders[i].mac, e.mac, 6) == 0) { s = &_deauthSenders[i]; break; }
        if (!s) {
            for (uint8_t i = 0; i < DEAUTH_SENDERS; i++) {
                DeauthSender& c = _deauthSenders[i];
                if (c.winStart && now - c.winStart <= DEAUTH_WINDOW_MS) continue;   // still counting
                if (!s || (int32_t)(c.winStart - s->winStart) < 0) s = &c;
            }
            if (s) {
                memcpy(s->mac, e.mac, 6);
                s->winStart = now; s->count = 0; s->bcastCount = 0;
            }
        }
        if (s && now - s->winStart > DEAUTH_WINDOW_MS) {
            s->winStart = now;
            s->count = 0; s->bcastCount = 0;
        }
        if (s && s->count < 255) s->count++;
        if (s && e.bcast && s->bcastCount < 255) s->bcastCount++;
        const bool oneSender = s && (s->count >= DEAUTH_THRESHOLD || s->bcastCount >= DEAUTH_BCAST);
        const bool anySender = _deauthAllBcast >= DEAUTH_BCAST_ALL;
        const uint8_t burst = oneSender ? s->count : _deauthAllBcast;

        // Window/cooldown bookkeeping above still runs even while
        // disabled, so re-enabling doesn't instantly fire off a stale
        // accumulated count -- only the actual recording is gated. The
        // cooldown starts at the first alert, not at boot: "0 ms ago" kept
        // the first fifteen seconds after a restart deaf.
        if ((oneSender || anySender) &&
            (!_deauthLastFireMs || now - _deauthLastFireMs > DEAUTH_COOLDOWN_MS) &&
            Settings::typeEnabled(DetectionType::DEAUTH)) {
            _deauthLastFireMs = now | 1u;
            Detection d;
            memset(&d, 0, sizeof(d));
            memcpy(d.mac, e.mac, 6);
            d.rssi    = e.rssi;
            d.channel = e.channel;
            d.type    = DetectionType::DEAUTH;
            d.conf    = confidenceFor(DetectionType::DEAUTH);
            d.vendor = "Deauth";
            d.firstSeen = d.lastSeen = now;
            // hits doubles as "how many frames triggered this" here,
            // rather than a repeat-sighting count like every other
            // type uses it for -- there's no single persistent device
            // identity behind a flood the way there is for a tracker
            // or camera.
            d.hits   = burst;
            d.active = true;
            // A second flood from the same source is the same attacker, so
            // it lands on the row the first one made -- it used to push a
            // fresh row per burst, and a noisy neighbour filled the LOG with
            // copies of one MAC. It counts and alerts again, like any device
            // that went quiet and came back.
            for (uint8_t i = 0; i < _logCount; i++) {
                const uint8_t slot = (_logHead + LOG_CAP - 1 - i) % LOG_CAP;
                Detection& row = _log[slot];
                if (row.type != DetectionType::DEAUTH || memcmp(row.mac, e.mac, 6) != 0) continue;
                row.prevRssi  = row.rssi;
                row.rssi      = e.rssi;
                row.channel   = e.channel;
                row.hits      = burst;
                row.lastSeen  = now;
                row.firstSeen = now;
                row.restored  = 0;
                if (!row.active) {
                    row.active = true;
                    _typeCounts[(uint8_t)DetectionType::DEAUTH]++;
                }
                Dex::note(DetectionType::DEAUTH, e.rssi);
                Regulars::note(e.mac, DetectionType::DEAUTH);
                _latest = &row;
                _latestNew = false;      // the row the first flood made
                _latestSeq = _latestSeq + 1;
                queueBlackBox(row, true);
                return;
            }
            pushLog(d);
        }
    }
}

// The TYPE FILTER's verdict on one detection. A voice recorder is a LISTENER
// with a switch of its own, so speakers can stay muted while recorders show.
static bool wanted(DetectionType t, const char* vendor) {
    if (t == DetectionType::LISTENER && isRecorderVendor(vendor)) return Settings::recordersEnabled();
    return Settings::typeEnabled(t);
}

void DetectionEngine::postBle(Detection d) {
    // Disabled types (Settings > DETECTION FILTER) are dropped here,
    // before the dedupe/merge below -- that merge branch re-activates
    // and re-alerts on an already-logged device without ever reaching
    // pushLog(), so gating pushLog() alone would miss it. An entry
    // already in the log for a type disabled after the fact isn't
    // touched or removed; it just stops updating and ages out through
    // the normal expireStale() path like any other device that goes
    // out of range.
    if (!wanted(d.type, d.vendor)) return;
    LogLock lock;
    // Try to dedupe / merge with existing log entry by MAC
    for (uint8_t i = 0; i < _logCount; i++) {
        uint8_t slot = (_logHead + LOG_CAP - 1 - i) % LOG_CAP;
        if (memcmp(_log[slot].mac, d.mac, 6) == 0 &&
            _log[slot].type == d.type) {
            // Real bug, not a no-op: this used to be
            // `_typeCounts[...] = _typeCounts[...]`, which does
            // nothing. If the device had already gone stale (see
            // expireStale — active=false, counter decremented) and
            // is now seen again, it landed right here on every repeat
            // sighting: hits/rssi/lastSeen updated, but active never
            // flipped back on and the counter never re-incremented —
            // so a device that comes and goes (exactly what an AirTag
            // does) would only ever get counted once, on its very
            // first sighting, and then silently stop being detected
            // for good.
            bool reactivating = !_log[slot].active;
            // The reply to an active scan carries what the advert did not:
            // the name, usually. Under 2.x the entry is made at first sight
            // from the advert alone, so the reply's name lands here, on the
            // entry that already exists.
            if (d.name[0]) memcpy(_log[slot].name, d.name, sizeof _log[slot].name);
            if (d.vendor && !_log[slot].vendor) _log[slot].vendor = d.vendor;
            // hits counts distinct sightings (comes-and-goes, gated by
            // expireStale's active flag), not raw advertisement
            // packets -- a BLE beacon like an AirTag advertises every
            // 1-2s, so incrementing on every packet made this climb
            // into the thousands within an hour of it just sitting
            // nearby instead of meaning anything. rssi/lastSeen still
            // update on every packet regardless, since those drive
            // "is it still actually here" freshness, not the count.
            {
                const uint8_t nowAt = (uint8_t)(millis() >> 11);
                if (_log[slot].prevAt != nowAt) {
                    _log[slot].prevRssi = _log[slot].rssi;
                    _log[slot].prevAt   = nowAt;
                }
            }
            _log[slot].rssi = d.rssi;
            _log[slot].lastSeen = millis();
            Trail::noteSighting(_log[slot], d.rssi, millis());
            Trail::noteOwner(_log[slot], d.owner, millis());
            MustHear::noteAlong(_log[slot]);
            Dex::note(d.type, d.rssi);
            Regulars::note(d.mac, d.type);
            const bool surer = MustHear::surer(_log[slot], d.conf);
            if (reactivating) {
                _log[slot].hits++;
                _log[slot].active = true;
                _log[slot].restored = 0;
                _typeCounts[(uint8_t)d.type]++;
                MustHear::owe(_log[slot], false);
            }
            if (reactivating || surer) {
                announce(_log[slot]);              // a fresh sighting of a device we had already
                queueBlackBox(_log[slot], true);
            }
            return;
        }
    }
    // An AirTag near its owner changes its address every fifteen minutes, and
    // each new address used to be logged as another tag: one person's tag made
    // four rows an hour (#167). A new AirTag that turns up just as one with a
    // similar signal went quiet is taken to be that tag under its new address:
    // the old row takes the new address and carries on. Quiet means 2.5 s or
    // more (a tag advertises every 2 s, and the new address takes over at the
    // very next advert) and under 15 s (a scan that missed a few); similar
    // means within 6 dB. A second tag arriving just as the first left, at the
    // same strength, would be folded into the first one's row. Two guards:
    // no fold when two quiet rows could both be it, and the fold is undone
    // if the old address turns up again in the next 30 s (one missed advert
    // is common with WiFi sharing the radio): then the newcomer gets its own
    // row and its own "new tag" alert, a few seconds late rather than never.
    if (d.type == DetectionType::AIRTAG) {
        const uint32_t now = millis();
        if (_foldSlot >= 0 && now - _foldAt < 30000u && memcmp(d.mac, _foldOld, 6) == 0) {
            Detection& r = _log[_foldSlot];
            _foldSlot = -1;
            if (r.type == DetectionType::AIRTAG && memcmp(r.mac, _foldNew.mac, 6) == 0) {
                Serial.printf("[airtag] %02x:%02x:%02x:... heard again: that fold was two tags, unfolded\n",
                              d.mac[0], d.mac[1], d.mac[2]);
                noteMoved(r.mac, d.mac);
                memcpy(r.mac, d.mac, 6);
                r.prevRssi = r.rssi;
                r.rssi     = d.rssi;
                r.lastSeen = now;
                pushLog(_foldNew);
                return;
            }
        }
        int best = -1, near = 0;
        int bestDiff = 7;
        for (uint8_t i = 0; i < _logCount; i++) {
            const uint8_t slot = (_logHead + LOG_CAP - 1 - i) % LOG_CAP;
            const Detection& r = _log[slot];
            if (r.type != DetectionType::AIRTAG || r.restored) continue;
            const uint32_t quiet = now - r.lastSeen;
            if (quiet < 2500 || quiet > 15000) continue;
            const int diff = abs((int)r.rssi - (int)d.rssi);
            if (diff < 7) near++;
            if (diff < bestDiff) { bestDiff = diff; best = slot; }
        }
        if (best >= 0 && near == 1) {
            Detection& r = _log[best];
            memcpy(_foldOld, r.mac, 6);
            _foldNew  = d;
            _foldSlot = (int16_t)best;
            _foldAt   = now;
            Serial.printf("[airtag] new address %02x:%02x:%02x:..., %d dBm: the tag from %lu s ago, folded into its row\n",
                          d.mac[0], d.mac[1], d.mac[2], (int)d.rssi, (unsigned long)((now - r.lastSeen) / 1000));
            noteMoved(r.mac, d.mac);
            memcpy(r.mac, d.mac, 6);
            r.prevRssi = r.rssi;
            r.rssi     = d.rssi;
            r.lastSeen = now;
            Trail::noteSighting(r, d.rssi, now);
            MustHear::noteAlong(r);
            if (!r.active) { r.active = true; _typeCounts[(uint8_t)r.type]++; }
            return;
        }
    }
    pushLog(d);
}


// Nothing calls this today (the Classic inquiry was never switched on), but
// if something does, it gets the same MAC+type merge as BLE rather than a
// new row per sighting.
void DetectionEngine::postBtClassic(Detection d) {
    postBle(d);
}

void DetectionEngine::postRawBle(RawBleResult r) {
    // Looked up by MAC and updated in place -- this is "everything
    // currently visible", not a chronological log, so a device seen
    // again just refreshes its existing row instead of duplicating it.
    for (uint8_t i = 0; i < _rawBleCount; i++) {
        if (memcmp(_rawBle[i].mac, r.mac, 6) == 0) {
            _rawBle[i].prev = _rawBle[i].rssi;   // for the NEARBY list's closer/further arrow
            _rawBle[i].rssi = r.rssi;
            if (r.name[0]) strncpy(_rawBle[i].name, r.name, sizeof(_rawBle[i].name) - 1);
            if (r.kind > _rawBle[i].kind) _rawBle[i].kind = r.kind;   // the best guess yet
            return;
        }
    }
    if (_rawBleCount < RAW_BLE_CAP) {
        r.prev = r.rssi;
        _rawBle[_rawBleCount++] = r;
    }
    // else: full -- ignore further new devices until the next
    // startRawBleScan() resets the list. RAW_BLE_CAP entries is plenty
    // for a single focused sweep and keeps this bounded regardless of
    // how many devices happen to be nearby.
}

void DetectionEngine::startRawBleScan() {
    // A rest (CHARGE MODE) gives way:
    // the radios come back first, or the scan would hear nothing.
    if (g_rawMode == RawScanMode::REST) wakeRadios();
    if (g_rawMode == RawScanMode::WIFI || g_rawKept == RawScanMode::WIFI) rawScanDelete();
    g_rawKept = RawScanMode::NONE;
    _rawBleCount = 0;
    // The continuous NimBLE scan (started once, forever, in init())
    // keeps running -- onResult() just routes into postRawBle() above
    // instead of the signature matcher while g_rawMode == BLE. WiFi's
    // promiscuous capture is switched off so the radio is focused on
    // BLE for the duration, per the "pause the continuous scan and
    // focus on what we're scanning for" design.
    sniffOff();
    g_rawMode = RawScanMode::BLE;
    g_rawStartMs = millis();
}

bool DetectionEngine::rawBleScanDone() const {
    return g_rawKept == RawScanMode::BLE ||
           (g_rawMode == RawScanMode::BLE && (millis() - g_rawStartMs) >= RAW_BLE_SCAN_MS);
}

const RawBleResult* DetectionEngine::rawBleAt(uint8_t idx) const {
    if (idx >= _rawBleCount) return nullptr;
    return &_rawBle[idx];
}

void DetectionEngine::startRawWifiScan() {
    // A rest gives way first: WiFi is stopped outright while resting.
    if (g_rawMode == RawScanMode::REST) wakeRadios();
    // Gate the BLE callback off first (it'd otherwise still be live
    // during the scan) before touching the radio.
    if (g_rawKept == RawScanMode::WIFI) rawScanDelete();
    g_rawKept = RawScanMode::NONE;
    g_rawMode = RawScanMode::WIFI;
    g_rawStartMs = millis();
    esp_wifi_set_promiscuous(false);
    // PASSIVE, like the detection sweep in radioReport() above. The default
    // scanNetworks() is an ACTIVE scan: it TRANSMITS a probe request on every
    // channel, carrying this board's own MAC. A surveillance detector that
    // announces itself on all thirteen channels is the one emission nobody
    // asked for, and the FAQ's "everything that goes out" table never listed
    // it. Passive is also quicker here: 150ms x 13 ~= 2s, against the active
    // default of up to 300ms x 13. Hidden networks are the only thing a probe
    // would have added, and this screen never showed them anyway.
    WiFi.scanNetworks(true /* async */, false /* no hidden */, true /* passive */, 150);
}

bool DetectionEngine::rawWifiScanDone() const {
    return (g_rawMode == RawScanMode::WIFI || g_rawKept == RawScanMode::WIFI) && WiFi.scanComplete() >= 0;
}

uint8_t DetectionEngine::rawWifiCount() const {
    if (!rawWifiScanDone()) return 0;
    int n = WiFi.scanComplete();
    return n > 0 ? (uint8_t)n : 0;
}

const char* DetectionEngine::rawWifiSsid(uint8_t idx) const {
    // WiFi.SSID() returns a temporary String -- copy into a static
    // buffer rather than returning a pointer into it (same pattern as
    // macFmt() below).
    static char buf[33];
    buf[0] = 0;
    if (idx < rawWifiCount()) {
        String s = WiFi.SSID(idx);
        strncpy(buf, s.c_str(), sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = 0;
        if (buf[0] == 0) strncpy(buf, "(hidden)", sizeof(buf) - 1);
    }
    return buf;
}

int8_t DetectionEngine::rawWifiRssi(uint8_t idx) const {
    return idx < rawWifiCount() ? (int8_t)WiFi.RSSI(idx) : 0;
}

uint8_t DetectionEngine::rawWifiChannel(uint8_t idx) const {
    return idx < rawWifiCount() ? (uint8_t)WiFi.channel(idx) : 0;
}

bool DetectionEngine::rawWifiOpen(uint8_t idx) const {
    return idx < rawWifiCount() && WiFi.encryptionType(idx) == WIFI_AUTH_OPEN;
}

const uint8_t* DetectionEngine::rawWifiBssid(uint8_t idx) const {
    if (!rawWifiScanDone() || idx >= rawWifiCount()) return nullptr;
    return WiFi.BSSID(idx);
}


void DetectionEngine::stopRawScan() {
    if (g_rawMode == RawScanMode::WIFI || g_rawKept == RawScanMode::WIFI) rawScanDelete();
    g_rawKept = RawScanMode::NONE;
    // A sweep that finished has given the radio back already, and a rest or an
    // update may have it since.
    if (g_rawMode != RawScanMode::BLE && g_rawMode != RawScanMode::WIFI) return;
    g_rawMode = RawScanMode::NONE;
    sniffOn();
}

void DetectionEngine::finishRawScan() {
    const bool ble = g_rawMode == RawScanMode::BLE;
    if (!ble && g_rawMode != RawScanMode::WIFI) return;
    if (!(ble ? rawBleScanDone() : rawWifiScanDone())) return;
    g_rawKept = g_rawMode;
    g_rawMode = RawScanMode::NONE;
    sniffOn();
}

uint32_t DetectionEngine::rawScanLeftMs() const {
    if (g_rawMode != RawScanMode::BLE && g_rawMode != RawScanMode::WIFI) return 0;
    // WiFi says when it is done and not before: thirteen channels at 150 ms, and a little.
    const uint32_t whole = g_rawMode == RawScanMode::BLE ? RAW_BLE_SCAN_MS : 2500u;
    const uint32_t gone  = millis() - g_rawStartMs;
    return gone + 500u < whole ? whole - gone : 500u;
}

bool DetectionEngine::detectionPaused() const {
    return g_rawMode == RawScanMode::BLE || g_rawMode == RawScanMode::WIFI;
}

// ---- resting the radios --------------------------------------------------
// The scan stops and starts ON THE HOST TASK, for the reason spelled out above
// scanFlushOnHost(): the host hands its records to the scan callbacks on the
// other core, and a stop() from the loop task once freed one mid-callback.
static struct ble_npl_event s_scanStopEv;
static struct ble_npl_event s_scanStartEv;
static bool                 s_scanEvReady = false;

static void scanStopOnHost(struct ble_npl_event*) {
    NimBLEScan* scan = NimBLEDevice::getScan();
    if (scan && scan->isScanning()) scan->stop();
}

static void scanStartOnHost(struct ble_npl_event*) {
    NimBLEScan* scan = NimBLEDevice::getScan();
    // NONE as before; and a raw scan that took over from a rest straight
    // after the wake (startRawBleScan) wants the continuous scan running too.
    const bool want = g_rawMode == RawScanMode::NONE || g_rawMode == RawScanMode::BLE || g_rawMode == RawScanMode::WIFI;
    if (want && scan && !scan->isScanning()) scan->start(0, false, false);
}



// CHARGE MODE. WiFi is stopped outright -- a started WiFi
// radio draws most of its power just sitting there, and taking it out of
// promiscuous mode alone saves almost nothing. BLE scanning stops too when
// asked, or keeps going in the BLE-always mode, where trackers walking past
// are the catches that cannot wait. Only from NONE: a raw scan owns the radio.
bool DetectionEngine::restRadios(bool bleToo) {
    if (g_rawMode != RawScanMode::NONE) return false;
    if (!s_scanEvReady && bleLive()) {
        ble_npl_event_init(&s_scanStopEv,  scanStopOnHost,  nullptr);
        ble_npl_event_init(&s_scanStartEv, scanStartOnHost, nullptr);
        s_scanEvReady = true;
    }
    g_rawMode = RawScanMode::REST;
    g_restBle = bleToo;
    sniffOff();
    esp_wifi_stop();
    if (bleToo && s_scanEvReady) ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &s_scanStopEv);
    return true;
}

void DetectionEngine::wakeRadios() {
    if (g_rawMode != RawScanMode::REST) return;
    g_rawMode = RawScanMode::NONE;
    esp_wifi_start();
    sniffOn();
    setSniffChannel(_wifiChannel);
    _lastHopMs = millis();                       // the visit starts now, not before the rest
    s_chanFrames[_wifiChannel] = 0;
    if (g_restBle && s_scanEvReady) ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &s_scanStartEv);
    g_restBle = false;
}


bool DetectionEngine::radiosResting() { return g_rawMode == RawScanMode::REST; }

void DetectionEngine::huntBle(const uint8_t* mac, const char* name, uint8_t rawKind) {
    // The scan callback reads these on the other core: the hunt is off while
    // the new target is written, and on only once it is all there, so an
    // advert from the old target cannot stamp the new hunt's last reading.
    _huntKind = WatchKind::NONE;
    std::atomic_signal_fence(std::memory_order_seq_cst);
    huntSwapReset(rawKind);
    _hunt.reset(false, millis());
    memcpy(_huntMac, mac, 6);
    std::atomic_signal_fence(std::memory_order_seq_cst);
    _swapReady = false;    // an offer about the old target, raised mid-switch
    _huntKind = WatchKind::BLE;
    strncpy(_huntLabel, (name && name[0]) ? name : "Unnamed device", sizeof(_huntLabel) - 1);
    _huntLabel[sizeof(_huntLabel) - 1] = 0;
}

void DetectionEngine::huntWifi(const uint8_t* bssid, const char* ssid) {
    _huntKind = WatchKind::NONE;
    std::atomic_signal_fence(std::memory_order_seq_cst);
    huntSwapReset(0);
    _hunt.reset(true, millis());
    // The log usually knows its channel already: start there.
    uint8_t ch = 0;
    {
        LogLock lock;
        for (uint8_t i = 0; i < _logCount && !ch; i++) {
            const Detection* d = logAt(i);
            if (d && memcmp(d->mac, bssid, 6) == 0) ch = d->channel;
        }
    }
    _huntTune.reset(ch, millis());
    memcpy(_huntMac, bssid, 6);
    std::atomic_signal_fence(std::memory_order_seq_cst);
    _huntKind = WatchKind::WIFI;
    strncpy(_huntLabel, (ssid && ssid[0]) ? ssid : "(hidden)", sizeof(_huntLabel) - 1);
    _huntLabel[sizeof(_huntLabel) - 1] = 0;
}

void DetectionEngine::clearHunt() {
    huntSwapReset(0);
    _huntKind = WatchKind::NONE;
    _hunt.reset(false, millis());
}

void DetectionEngine::checkHuntBle(const uint8_t* mac, int8_t rssi) {
    if (_huntKind != WatchKind::BLE) return;
    if (memcmp(mac, _huntMac, 6) != 0) return;
    const uint32_t now = millis();
    _huntSeenMs = now; _huntSeenRssi = rssi;   // for the ID-change watch
    _hunt.push(rssi, now);
}

void DetectionEngine::checkHuntWifi(const uint8_t* mac, int8_t rssi, uint8_t channel) {
    if (_huntKind != WatchKind::WIFI) return;
    if (memcmp(mac, _huntMac, 6) != 0) return;
    const uint32_t now = millis();
    // A strong access point is heard on the channels next door too, weaker
    // than it is. Those readings would drag the gauge down.
    if (_huntTune.heard(channel, rssi, now)) _hunt.push(rssi, now);
}

// Same vendor, ignoring the locally-administered bit. Multi-SSID and
// mesh APs routinely derive per-radio BSSIDs by setting that bit on
// their base MAC (34:12:98 becomes 36:12:98) -- byte 0 differs by 2 and
// a plain memcmp calls that a different manufacturer, which is how the
// first version of this managed to flag an entire mesh network.
static inline bool sameVendor(const uint8_t* a, const uint8_t* b) {
    return ((a[0] & ~0x02) == (b[0] & ~0x02)) && a[1] == b[1] && a[2] == b[2];
}

// See the AP table's comment in detection.h for why the encryption
// mismatch is the actual test and what it trades away.
//
// One inherent limitation worth naming: whichever BSSID is seen first
// becomes the baseline. If a rogue is already up when you arrive, it
// gets recorded as legitimate and the real AP is what trips the alert.
// The pair is still surfaced either way -- the device is telling you
// two boxes claim one name and disagree about security, which is the
// finding; it can't tell you which of them is lying.
bool DetectionEngine::noteApBeacon(const uint8_t* bssid, const char* ssid, bool encrypted) {
    for (uint8_t i = 0; i < _apCount; i++) {
        if (strncmp(_aps[i].ssid, ssid, sizeof(_aps[i].ssid) - 1) != 0) continue;
        // Same SSID, same BSSID -- just this AP beaconing again. Refresh
        // the posture so a legitimate security change re-baselines
        // rather than alerting forever after.
        if (memcmp(_aps[i].bssid, bssid, 6) == 0) {
            _aps[i].encrypted = encrypted;
            return false;
        }
        // Same hardware vendor -- mesh node, or the other band of the
        // same box. Never flagged, whatever else it says.
        if (sameVendor(_aps[i].bssid, bssid)) return false;
        // Different vendor, but both agree on security. Can't tell a
        // rogue from a mixed-vendor network here, so stay quiet.
        if (_aps[i].encrypted == encrypted) return false;
        // Different vendor AND disagreeing about encryption: one of
        // these two is not what it claims to be.
        return true;
    }
    // First sighting of this SSID: record it as the baseline. Round-
    // robin eviction once full, so a busy area can't grow this without
    // bound.
    ApEntry& slot = (_apCount < AP_CAP) ? _aps[_apCount++] : _aps[_apNext];
    if (_apCount >= AP_CAP) _apNext = (uint8_t)((_apNext + 1) % AP_CAP);
    strncpy(slot.ssid, ssid, sizeof(slot.ssid) - 1);
    slot.ssid[sizeof(slot.ssid) - 1] = 0;
    memcpy(slot.bssid, bssid, 6);
    slot.encrypted = encrypted;
    return false;
}

// MY ALERTS by address: the access point tracker remembers which name each
// BSSID beacons, so a frame with no name from that address can be matched
// against the owner's patterns too. -1 when the address is not a known AP or
// its name is not on the list (any more).
int8_t DetectionEngine::mineByBssid(const uint8_t* mac) const {
    if (!MyAlerts::count()) return -1;
    for (uint8_t i = 0; i < _apCount; i++)
        if (memcmp(_aps[i].bssid, mac, 6) == 0) return MyAlerts::match(_aps[i].ssid);
    return -1;
}

// On the WiFi task: a row for the log, named by the serial when the pack had
// one, and what it said about where it and its pilot are. One note at a time;
// a drone repeats itself every second, so one that finds it full loses nothing.
void DetectionEngine::postDrone(const uint8_t* mac, int8_t rssi, uint8_t channel, const RemoteId::Info& heard) {
    if (!__atomic_load_n(&_ridIn.used, __ATOMIC_ACQUIRE)) {
        memcpy(_ridIn.mac, mac, 6);
        _ridIn.info = heard;
        __atomic_store_n(&_ridIn.used, true, __ATOMIC_RELEASE);
    }
    postWiFi(mac, rssi, channel, heard.haveBasic ? heard.serial : "", false, false, true);
}

void DetectionEngine::processWiFiQ() {
    if (__atomic_load_n(&_ridIn.used, __ATOMIC_ACQUIRE)) {
        LogLock lock;
        mergeRemoteId(_ridIn.mac, _ridIn.info);
        __atomic_store_n(&_ridIn.used, false, __ATOMIC_RELEASE);
    }
    while (_wifiQTail != _wifiQHead) {
        LogLock lock;   // per frame, so the host task is never kept waiting long
        WiFiQEntry e;
        {
            // copy out under volatile guard
            noInterrupts();
            e = (const WiFiQEntry&)_wifiQ[_wifiQTail];
            _wifiQTail = (_wifiQTail + 1) % WIFI_Q_CAP;
            interrupts();
        }
        // Checked for every dequeued frame, regardless of what (if
        // anything) it ends up matching below -- a watched AP's own
        // MAC shows up here as addr2 (probe/data) or addr3/BSSID
        // (beacon), same offsets postWiFi() was already called with.
        checkWatchWifi(e.mac, e.rssi);
        checkHuntWifi(e.mac, e.rssi, e.channel);
        // Every beacon tells the places tracker what networks are about (its
        // SSID names the network; a pwnagotchi's or a drone's is not one).
        if (e.ssid[0] && !e.pwnagotchi && !e.drone) Places::noteBssid(e.mac, e.rssi, millis());
        // Every captured frame feeds the spectrum-waterfall's channel
        // activity level, whether or not it ends up matching anything
        // below — this is meant to reflect real ambient RF traffic,
        // not just known-vendor hits.
        if (e.channel >= 1 && e.channel <= 13) {
            int level = ((int)e.rssi + 90) * 100 / 60;
            if (level < 0) level = 0;
            if (level > 100) level = 100;
            if ((uint8_t)level > _channelActivity[e.channel]) _channelActivity[e.channel] = (uint8_t)level;
            _channelLastMs[e.channel] = millis();
        }
        // Evil-twin check runs ahead of the signature lookups and wins
        // over them. "This SSID is beaconing from a second, different-
        // vendor BSSID" is a statement about the *network*, not about
        // whichever radio chip happens to be in this particular box --
        // and a rogue AP built on commodity hardware would otherwise be
        // logged as whatever its OUI matched, or dropped as UNKNOWN,
        // burying the thing actually worth saying. Only beacons carry
        // an SSID (see the promiscuous callback), so this is naturally
        // limited to them.
        DetectionType t = DetectionType::UNKNOWN;
        // Seeded from the type and then overwritten by whichever row
        // actually matched, if that row has its own grade. An OUI hit off a
        // module vendor and an OUI hit off the product's own registration
        // are the same DetectionType and very different claims.
        Confidence conf = Confidence::HIGH_CONF;
        bool matchedBySsid = false;
        // Ahead of everything, including the evil-twin check: a pwnagotchi
        // told us what it is, in its own words, along with how many
        // handshakes it has taken. No inference beats that, and its
        // throwaway SSID must not be fed to the AP tracker as if it were a
        // network somebody might be impersonating.
        bool evilTwin = false;
        // MY ALERTS: the owner's own patterns. The AP tracker still hears every
        // named network first, but the owner's word wins over it (a second
        // "veh912" was an EVIL TWIN, or nothing at all with that type off),
        // and over the signature tables: somebody who typed "veh*" wants to hear about
        // veh912 even when its router's prefix is also in the camera list.
        int8_t mine = -1;
        if (e.pwnagotchi) {
            t = DetectionType::HACKER;
            conf = Confidence::HIGH_CONF;
        } else if (e.drone) {
            // The same claim the Bluetooth form makes, in the same bytes.
            t = DetectionType::DRONE;
            conf = confidenceFor(t);
        } else if ((evilTwin = (e.ssid[0] && noteApBeacon(e.mac, e.ssid, e.encrypted))),
                   e.ssid[0] && (mine = MyAlerts::match(e.ssid)) >= 0) {
            t = DetectionType::MINE;
            conf = Confidence::HIGH_CONF;   // the owner said so, by name
        } else if (evilTwin) {
            t = DetectionType::EVILTWIN;
        } else if (!e.ssid[0] && (mine = mineByBssid(e.mac)) >= 0) {
            // The same access point's other frames -- data, probes -- carry
            // no name, and would otherwise go to the maker tables on its MAC
            // alone. A router whose chip maker is on the Flock list then
            // alerted FLOCK once a minute beside its own MY ALERT (#203). The
            // owner named this box; its traffic is the same box.
            t = DetectionType::MINE;
            conf = Confidence::HIGH_CONF;
        } else {
            // Check OUI first (per DESIGN.md §6.2 precedence); fall back
            // to the SSID prefix (e.g. an Axon/Flock unit in pairing
            // mode, broadcasting from a WiFi module OUI we don't
            // otherwise know) if the OUI itself didn't match anything.
            // A weak prefix (a WiFi module maker's) gives way to the name too:
            // a Flock camera saying "Flock-..." was filed as a guess.
            t = lookupOui(e.mac, &conf);
            if (e.ssid[0] && (t == DetectionType::UNKNOWN || conf == Confidence::LOW_CONF)) {
                const DetectionType byName = lookupSsid(e.ssid);
                matchedBySsid = (byName != DetectionType::UNKNOWN);
                // The SSID tables have no per-row grade, so an SSID match
                // falls back to what the type is worth.
                if (matchedBySsid) { t = byName; conf = confidenceFor(t); }
            }
        }
        if (t == DetectionType::UNKNOWN) continue;
        // Disabled types (Settings > DETECTION FILTER) dropped here too
        // -- same reasoning as postBle()'s guard: the dedupe/merge loop
        // just below can re-activate and re-count an already-logged
        // device without ever reaching pushLog().
        if (!wanted(t, t == DetectionType::LISTENER ? ouiVendor(e.mac) : nullptr)) continue;
        // Try to dedupe / merge. Same reactivation fix as postBle()'s
        // merge branch — a device that went stale and comes back needs
        // active flipped back on and the counter bumped again, or it
        // silently stops being counted after its first sighting.
        bool merged = false;
        for (uint8_t i = 0; i < _logCount; i++) {
            uint8_t slot = (_logHead + LOG_CAP - 1 - i) % LOG_CAP;
            if (memcmp(_log[slot].mac, e.mac, 6) == 0 &&
                _log[slot].type == t) {
                bool reactivating = !_log[slot].active;
                Dex::note(t, e.rssi);
                Regulars::note(e.mac, t);
                _log[slot].hits++;
                {
                    const uint8_t nowAt = (uint8_t)(millis() >> 11);
                    if (_log[slot].prevAt != nowAt) {
                        _log[slot].prevRssi = _log[slot].rssi;
                        _log[slot].prevAt   = nowAt;
                    }
                }
                _log[slot].rssi = e.rssi;
                _log[slot].lastSeen = millis();
                _log[slot].channel = e.channel;
                Trail::noteSighting(_log[slot], e.rssi, millis());
                const bool surer = t != DetectionType::EVILTWIN && MustHear::surer(_log[slot], conf);
                if (surer && matchedBySsid) {
                    strncpy(_log[slot].name, e.ssid, sizeof(_log[slot].name) - 1);
                    if (const char* v = ssidVendorName(e.ssid)) _log[slot].vendor = v;
                }
                if (reactivating) {
                    _log[slot].active = true;
                    _log[slot].restored = 0;
                    _typeCounts[(uint8_t)t]++;
                    MustHear::owe(_log[slot], false);
                }
                if (reactivating || surer) {
                    announce(_log[slot]);          // came back; not new to the log
                    queueBlackBox(_log[slot], true);
                }
                merged = true;
                break;
            }
        }
        if (merged) continue;
        Detection d;
        memset(&d, 0, sizeof(d));
        memcpy(d.mac, e.mac, 6);
        d.rssi    = e.rssi;
        d.channel = e.channel;
        d.type    = t;
        d.conf    = (t == DetectionType::EVILTWIN) ? confidenceFor(t) : conf;
        // Vendor label: from the SSID-prefix table if that's what
        // matched, otherwise from the OUI table. An evil twin gets
        // neither -- what matters is which network is being
        // impersonated, so the SSID goes in as the name.
        if (t == DetectionType::EVILTWIN) {
            d.vendor = "EvilTwin";
            strncpy(d.name, e.ssid, sizeof(d.name) - 1);
        } else if (e.pwnagotchi) {
            d.vendor = "Pwnagotchi";
            strncpy(d.name, e.ssid, sizeof(d.name) - 1);
        } else if (e.drone) {
            d.vendor = "DroneID";
            strncpy(d.name, e.ssid, sizeof(d.name) - 1);   // its serial, when the pack had one
        } else if (mine >= 0) {
            // The owner's label (or their pattern) on the plate, and the
            // network's own name under it: "CITY PD" over "veh912".
            d.vendor = MyAlerts::tag((uint8_t)mine);
            strncpy(d.name, e.ssid, sizeof(d.name) - 1);
        } else if (matchedBySsid) {
            const char* name = ssidVendorName(e.ssid);
            if (name) d.vendor = name;
        } else {
            for (uint16_t k = 0; k < kOuiCount; k++) {
                if (e.mac[0] == kOuiTable[k].b[0] &&
                    e.mac[1] == kOuiTable[k].b[1] &&
                    e.mac[2] == kOuiTable[k].b[2]) {
                    d.vendor = kOuiTable[k].name;
                    break;
                }
            }
        }
        d.firstSeen = d.lastSeen = millis();
        d.hits   = 1;
        d.active = true;
        pushLog(d);
    }
}

void DetectionEngine::pushLog(const Detection& d) {
    LogLock lock;
    if (_logCount == LOG_CAP) MustHear::spare(_log, LOG_CAP, _logHead);   // not a serious one, while there is another
    // A full log overwrites its oldest row. If that device was still being
    // heard, it is still in the room: keep it counted for now (see _outCount).
    if (_logCount == LOG_CAP && _log[_logHead].active) {
        const uint8_t ot = (uint8_t)_log[_logHead].type;
        if (ot < (uint8_t)DetectionType::COUNT) {
            if (_outCount[ot] < 0xFFFF) _outCount[ot]++;
            _outAt[ot] = millis();
            OutSeen& o = _outSeen[_outSeenAt];
            _outSeenAt = (uint8_t)((_outSeenAt + 1) % OUT_SEEN);
            memcpy(o.mac, _log[_logHead].mac, 6);
            o.type = (uint8_t)(ot + 1);
        }
    }
    // A device pushed out a moment ago, back: already counted, in _outCount.
    bool back = false;
    {
        const uint8_t nt = (uint8_t)d.type;
        for (uint8_t k = 0; k < OUT_SEEN; k++) {
            OutSeen& o = _outSeen[k];
            if (o.type != (uint8_t)(nt + 1) || memcmp(o.mac, d.mac, 6) != 0) continue;
            o.type = 0;
            if (_outCount[nt]) { _outCount[nt]--; back = true; }
            break;
        }
    }
    _log[_logHead] = d;
    _log[_logHead].owed = MustHear::PAID;
    _log[_logHead].told = 0;
    MustHear::owe(_log[_logHead], true);
    _log[_logHead].prevRssi = d.rssi;                 // no trend on a first sight
    _log[_logHead].prevAt   = (uint8_t)(millis() >> 11);
    Trail::noteSighting(_log[_logHead], d.rssi, millis());
    if (d.owner) _log[_logHead].ownerMin = (uint16_t)(millis() / 60000u);
    _logHead = (_logHead + 1) % LOG_CAP;
    if (_logCount < LOG_CAP) _logCount++;
    _latest = &_log[(_logHead + LOG_CAP - 1) % LOG_CAP];
    _latestNew = true;      // the one place a row the log never held is made
    _latestSeq = _latestSeq + 1;
    if (!back) _typeCounts[(uint8_t)d.type]++;
    if (d.channel == 0 && (uint8_t)d.type < SpamWatch::TYPES) _newBle[(uint8_t)d.type]++;
    _lifetimeTotal++;
    if ((uint8_t)d.type < (uint8_t)DetectionType::COUNT) _lifetimeByType[(uint8_t)d.type]++;
    // Counted here, on the Bluetooth host task, and written to flash from
    // loop() (see saveLifetime). A flash write stalls both cores for a
    // millisecond and every so often for a sector erase, and two of them
    // per new detection on the task that receives the adverts was what let
    // a bench flood of new trackers back the radio up until the heap went.
    _lifetimeDirty = true;
    Dex::note(d.type, d.rssi);
    const uint8_t next = (uint8_t)((_sdQHead + 1) % SD_Q_CAP);
    if (next != _sdQTail) { _sdQ[_sdQHead] = d; _sdQHead = next; }
    queueBlackBox(d, false);
}

static portMUX_TYPE s_bbMux = portMUX_INITIALIZER_UNLOCKED;


void DetectionEngine::queueBlackBox(const Detection& d, bool again) {
    if (!BlackBox::ready()) return;
    portENTER_CRITICAL(&s_bbMux);
    const uint8_t next = (uint8_t)((_bbQHead + 1) % BB_Q_CAP);
    if (next != _bbQTail) {       // full: a flood loses black box lines, never detections
        BlackBoxQ& q = _bbQ[_bbQHead];
        memcpy(q.mac, d.mac, 6);
        q.type  = d.type;
        q.again = again;
        q.ms    = millis();
        _bbQHead = next;
    } else if (MustHear::is(d)) {   // full, and this one matters: the newest line that matters less gives way
        for (uint8_t k = 1; k < BB_Q_CAP; k++) {
            BlackBoxQ& q = _bbQ[(_bbQHead + BB_Q_CAP - k) % BB_Q_CAP];
            if (MustHear::rank(q.type, Confidence::HIGH_CONF) >= MustHear::rank(d)) continue;
            memcpy(q.mac, d.mac, 6); q.type = d.type; q.again = again; q.ms = millis();
            break;
        }
    }
    portEXIT_CRITICAL(&s_bbMux);
}

// One a pass, and only once it is a second and a half old: the flash write
// stalls both cores, so a burst is spread over the loop instead of landing
// on one frame.
void DetectionEngine::drainBlackBox(uint32_t now) {
    BlackBoxQ q;
    portENTER_CRITICAL(&s_bbMux);
    const bool have = _bbQTail != _bbQHead && now - _bbQ[_bbQTail].ms >= 1500;
    if (have) { q = _bbQ[_bbQTail]; _bbQTail = (uint8_t)((_bbQTail + 1) % BB_Q_CAP); }
    portEXIT_CRITICAL(&s_bbMux);
    if (!have) return;

    // Six in a burst, then one every three seconds. Measured on the bench:
    // a flood of two hundred adverts a second is two thousand first sights a
    // minute, which wrote a record fifteen times a second and erased a sector
    // every four. The ring only holds eighteen hundred sightings, so nothing
    // real is lost by capping it -- and a crowded festival stops wearing the
    // flash out at a hundred times the rate an ordinary day does.
    static const uint8_t  BURST = 6;
    static const uint32_t EVERY = 3000;
    static uint8_t  tokens = BURST;
    static uint32_t filled = 0;
    if (!filled) filled = now;
    while (tokens < BURST && now - filled >= EVERY) { tokens++; filled += EVERY; }
    if (now - filled > EVERY) filled = now;      // long gap: start the clock here
    if (!tokens) return;
    tokens--;
    for (uint8_t i = 0; i < _logCount; i++) {
        const Detection& d = _log[(_logHead + LOG_CAP - 1 - i) % LOG_CAP];
        if (d.type == q.type && memcmp(d.mac, q.mac, 6) == 0) {
            BlackBox::noteDetection(d, q.again);
            return;
        }
    }
    // Gone from the log already -- two hundred newer devices in a second and
    // a half. Nothing left to say about it.
}

// LOG on the console. Here rather than in clock.cpp because the ring is the
// engine's, and g_engine is the only handle on the live one.
void logDump() {
    if (!g_engine) { Serial.println("[log] no engine"); return; }
    const uint8_t n = g_engine->logCount();
    Serial.printf("[log] %u rows, newest first\n", (unsigned)n);
    Serial.println("row,type,mac,rssi,hits,state,when");
    for (uint8_t i = 0; i < n; i++) {
        const Detection* d = g_engine->logAt(i);
        if (!d) break;
        char when[16];
        if (d->restored) Clock::formatEpochStamp(d->firstSeen, when, sizeof when);
        else             Clock::formatStamp(d->firstSeen, when, sizeof when);
        Serial.printf("%u,%s,%02x:%02x:%02x:%02x:%02x:%02x,%d,%u,%s,%s\n",
                      (unsigned)i, detectionTypeName(d->type),
                      d->mac[0], d->mac[1], d->mac[2], d->mac[3], d->mac[4], d->mac[5],
                      (int)d->rssi, (unsigned)d->hits,
                      d->restored ? "KEPT" : (d->active ? "here" : "gone"), when);
    }
}


// The lifetime tally, to flash: at most once a minute while it has changed,
// and straight away when an update or a switch is about to restart the board.
// A minute of counting is what a power cut can lose.
void DetectionEngine::saveLifetime(uint32_t now) {
    // Once a minute, not every five seconds as it used to be. In a busy room
    // the five-second save filled an NVS page every couple of minutes, and each
    // page erase stalls both cores with the flash cache off.
    static const uint32_t LIFETIME_EVERY_MS = 60000;
    if (!_lifetimeDirty) return;
    if (now - _lifetimeSavedMs < LIFETIME_EVERY_MS) return;
    _lifetimeDirty   = false;
    _lifetimeSavedMs = now;
    _prefs.putUInt("total", _lifetimeTotal);
    saveLifetimeByType();
}

static_assert((uint8_t)DetectionType::COUNT <= SpamWatch::TYPES, "SpamWatch is sized for 32 types");

void DetectionEngine::expireStale() {
    LogLock lock;
    uint32_t now = millis();
    // Pushed-out rows leave the counts a minute after the last one of their
    // type went: by then the room has thinned out or they would still be
    // being pushed.
    for (uint8_t t = 0; t < (uint8_t)DetectionType::COUNT; t++) {
        if (!_outCount[t] || (int32_t)(now - _outAt[t]) < (int32_t)STALE_MS) continue;
        _typeCounts[t] = _typeCounts[t] > _outCount[t] ? _typeCounts[t] - _outCount[t] : 0;
        _outCount[t] = 0;
        outSeenClear(t);   // off the count now, so one back later is a new count
    }
    for (uint8_t i = 0; i < _logCount; i++) {
        uint8_t slot = (_logHead + LOG_CAP - 1 - i) % LOG_CAP;
        // Signed: lastSeen is written from the radio tasks and can land a
        // moment after `now` was read.
        if (_log[slot].active && (int32_t)(now - _log[slot].lastSeen) > (int32_t)STALE_MS) {
            _log[slot].active = false;
            // A Bluetooth address heard for a burst and never again is what a
            // fake tag looks like; enough of one type and the type goes quiet.
            {
                const Detection& g = _log[slot];
                if (g.channel == 0 && _spam.noteVanish((uint8_t)g.type, g.lastSeen - g.firstSeen, g.hits, now))
                    Serial.printf("[spam] %s flood: short-lived addresses piling up; one alert, then quiet\n",
                                  detectionTypeName(g.type));
            }
            if (_typeCounts[(uint8_t)_log[slot].type] > 0) {
                _typeCounts[(uint8_t)_log[slot].type]--;
            }
        }
    }
}

const Detection* DetectionEngine::logAt(uint8_t idx) const {
    if (idx >= _logCount) return nullptr;
    uint8_t slot = (_logHead + LOG_CAP - 1 - idx) % LOG_CAP;
    return &_log[slot];
}

// Module-level helpers used by main / UI
static char g_macBuf[20];
const char* macFmt(const uint8_t* mac) {
    formatMac(g_macBuf, sizeof(g_macBuf), mac);
    return g_macBuf;
}
