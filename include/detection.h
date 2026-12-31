// SquachWatch-CYD — DetectionEngine public API
#pragma once
#if SQUACH_MESH
#include "squachmesh.h"
#include "goblin.h"
#endif
#include "state.h"
#include "sd_log.h"
#include "remote_id.h"
#include "spam_watch.h"
#include "must_hear.h"
#include "watch_list.h"
#include "steady.h"
#include "hunt_meter.h"
#include "karma.h"
#include <Preferences.h>
#include <cstring>   // memcmp, for the inline isWatched()/isHunted() below

// A single unfiltered BLE sighting from the manual raw scanner (see
// startRawBleScan() below) -- every device seen, not just ones
// matching a known surveillance signature like the log's Detection
// does.
struct RawBleResult {
    uint8_t mac[6];
    int8_t  rssi;
    Steady::Ring past;  // for the NEARBY list's closer/further arrow
    char    name[24];   // empty if the device didn't advertise one
    uint8_t kind;       // RawBleKind: what its advert looks like, for the unnamed ones
};

// What a raw-scan device's advert says it is, when it gives no name (phones
// almost never do: iOS keeps "Dave's iPhone" off the air). A best guess from
// who made the advert and what it is for, so a phone can be picked out of the
// list and HUNTed. Ranked: a later advert only ever raises the guess.
enum RawBleKind : uint8_t {
    RAW_KIND_NONE = 0,
    RAW_KIND_APPLE,      // Apple, nothing more specific
    RAW_KIND_SAMSUNG,    // Samsung's company ID: Galaxy phones, also Buds, tags, TVs
    RAW_KIND_AIRPODS,    // Apple proximity pairing (0x07)
    RAW_KIND_ANDROID,    // Google Nearby / Quick Share (service 0xFEF3)
    RAW_KIND_IPHONE,     // Apple Nearby Info / Handoff (0x10, 0x0C): an iPhone, or an iPad, Mac or Watch in use
};
// In brackets, so Privacy Mode leaves it alone like "(unnamed)": it is ours, not theirs.
inline const char* rawBleKindLabel(uint8_t k) {
    switch (k) {
        case RAW_KIND_IPHONE:  return "(iPhone?)";
        case RAW_KIND_ANDROID: return "(Android?)";
        case RAW_KIND_AIRPODS: return "(AirPods?)";
        case RAW_KIND_SAMSUNG: return "(Samsung?)";
        case RAW_KIND_APPLE:   return "(Apple)";
        default:               return "(unnamed)";
    }
}
// The guess from an advert's raw bytes (length-type-data fields).
inline uint8_t rawBleKindOf(const uint8_t* p, size_t n) {
    uint8_t k = RAW_KIND_NONE;
    auto raise = [&](uint8_t v) { if (v > k) k = v; };
    for (size_t i = 0; i + 1 < n; ) {
        const uint8_t len = p[i];
        if (!len || i + 1 + len > n) break;
        const uint8_t type = p[i + 1];
        const uint8_t* d = p + i + 2;
        const size_t dn = len - 1;
        if (type == 0xFF && dn >= 2) {
            const uint16_t cid = (uint16_t)(d[0] | (d[1] << 8));
            if (cid == 0x004C) {
                raise(RAW_KIND_APPLE);
                for (size_t j = 2; j + 1 < dn; ) {          // Continuity: type, length, data
                    const uint8_t t = d[j], l = d[j + 1];
                    if (t == 0x10 || t == 0x0C) raise(RAW_KIND_IPHONE);
                    else if (t == 0x07)         raise(RAW_KIND_AIRPODS);
                    j += 2 + l;
                }
            } else if (cid == 0x0075) raise(RAW_KIND_SAMSUNG);
        } else if ((type == 0x16 && dn >= 2) || type == 0x02 || type == 0x03) {
            // Service data (its UUID first), or a list of 16-bit service UUIDs.
            for (size_t j = 0; j + 1 < dn; j += 2) {
                if ((uint16_t)(d[j] | (d[j + 1] << 8)) == 0xFEF3) raise(RAW_KIND_ANDROID);
                if (type == 0x16) break;
            }
        }
        i += 1 + len;
    }
    return k;
}

#if SQUACH_MESH
// Phase 0: does advertising cost anything worth caring about?
//
// TWO questions, not one, and the second only turned up on reading
// platformio.ini. The obvious one is duty cycle -- the BLE scan runs at a 99%
// window, so a transmitter has to steal listening time. The one underneath it
// is heap: the broadcaster role was compiled OUT because its overhead made
// the CLEAR screen's frame-buffer realloc on rotate fail, and turning it back
// on may bring that with it.
//
// The measurement counts ADVERTS SEEN, not detections. Detections are rare
// and depend on what happens to walk past; adverts are thousands a minute
// anywhere populated, so the number is stable in seconds rather than hours.
//
// And the two arms ALTERNATE on a short cycle rather than running once each.
// The RF environment changes minute to minute -- a phone goes by, a bus
// passes -- so measuring off for five minutes and then on for five compares
// two environments, not two configurations. Alternating makes drift hit both
// arms equally.
namespace MeshProbe {
    struct Stats {
        uint16_t offRate;      // adverts/sec x10, advertising off
        uint16_t onRate;       // adverts/sec x10, advertising on
        int16_t  deltaPct;     // (on - off) / off, percent
        uint16_t cycles;       // completed on-arms; the sample size
        bool     advOn;        // which arm is running right now
        uint16_t advMs;        // the interval being measured
        uint32_t heapFreeKb;
        uint32_t heapBlockKb;  // largest contiguous -- the rotate-realloc canary
    };
    void  begin();
    void  tick(uint32_t now);
    void  noteAdvert();        // called from the BLE scan callback
    Stats stats();
    // True once the measurement has enough arms and has stopped flipping.
    bool  concluded();
}

// The radio half. Advertises who we are and listens for somebody else doing
// the same. Deliberately separate from the detection pipeline: a peer must
// never become a Detection -- the HACKER work kept bare Espressif out of the
// signature tables precisely so SquachWatches would not flag each other, and
// this would reintroduce that from the other side.
namespace Mesh {
    // Live controller status (not an assumption that start() succeeded).
    // A radio marked ON has started advertising; it is NOT proof the other
    // device has heard or decrypted a particular scan response.
    struct TxStatus {
        bool advertising;
        bool sendingFrame;
        uint32_t starts;
        uint32_t failures;
        uint8_t lastFailure; // 0 none, 1 stop, 2 adv payload, 3 response, 4 mode, 5 start
    };
    TxStatus txStatus();
    void begin();
    void tick(uint32_t now);

    // Called from the BLE scan callback with the raw manufacturer-data blob.
    // Returns true if it was one of ours, so the caller can stop looking.
    bool onManufacturerData(const uint8_t* d, size_t len, const uint8_t* mac, uint32_t now);

    // The visitor, or nullptr. Goes stale on its own if the peer walks away.
    const SquachMesh::Peer* peer();
    const uint8_t*          peerMac();
    // A goblin from Network Goblin Scout in range (goblin.h), or nullptr. One
    // at a time, the first heard; stale like a peer. Never a detection.
    const Goblin::Visitor*  goblin();
    // How many SquachWatches have been heard in the last twenty seconds (PEER_STALE_MS) --
    // the visitor and everybody else. For the small "+2" beside him.
    uint8_t                 squadCount(uint32_t now);
    // Every one of them, with what their advert said they look like -- for the
    // SQUAD screen. Sorted by address so the order holds still frame to frame.
    struct SquadMember {
        uint8_t          mac[6];
        SquachMesh::Peer peer;
        uint32_t         seen;
    };
    uint8_t                 squadList(uint32_t now, SquadMember* out, uint8_t cap);
    // What that board looked like the last time its advert was heard, in
    // range or not. False if it has never been heard this boot.
    bool                    peerLook(const uint8_t mac[6], SquachMesh::Peer& out);
    // Make this board the visitor. The one-visitor rule still holds; this only
    // says who wins it. The guest already here leaves on the next advert the
    // chosen one sends, and if the chosen one goes quiet, first-come applies.
    void                    preferPeer(const uint8_t mac[6]);
    bool                    advertising();
    // Our own advert payload, as the radio should send it (src/mesh.cpp).
    size_t                  buildSelf(uint8_t* out);
    // The radio half, called from tick(): detection.cpp on the device,
    // sim/meshsim.cpp in the emulator.
    void                    radioTick(uint32_t now);
}
#endif

// The BLE scan is restarted once a minute, which is what frees NimBLE's record
// of every device that never answered a scan request -- see scanFlushTick() in
// detection.cpp for the leak that closes. These say what each restart gave
// back, so the diagnostics screen can show whether it is doing anything.
struct ScanFlushStats {
    uint32_t count;        // restarts since boot
    uint32_t lastFreed;    // heap bytes the last one gave back
    uint32_t totalFreed;   // ...and all of them together
};
ScanFlushStats scanFlushStats();

// The heap at each step of the radios coming up, for DIAGNOSTICS: a board
// that is short of heap in one place and not another says WHICH radio took
// it only if someone wrote the numbers down on the way. free/largest, bytes.
struct BootHeap {
    uint32_t wifiFree, wifiLargest;   // WiFi sniffing on, Bluetooth not yet
    uint32_t bleFree,  bleLargest;    // the Bluetooth scan just started
};
BootHeap bootHeap();
bool     scanPassiveNow();   // the scan is passive right now (the room, or heap pressure)
uint32_t advertRate();       // adverts/s the radio handed over in the last second
uint32_t wifiFramesSeen();   // frames the WiFi sniffer has been handed since boot
// When each radio last heard anything at all, for the home screen's proof
// that it is listening. 0 = not since the start.
uint32_t wifiHeardAt();
uint32_t bleHeardAt();
#if defined(TWATCH_S3)
// Bluetooth addresses heard that were not heard in the last five to ten
// minutes: something just arrived. The watch opens its WiFi window early on
// one. bleArrivalsRoll() is called from loop() and ages the memory.
uint32_t bleArrivals();
void     bleArrivalsRoll(uint32_t now);
#endif
void     radioReport(bool withScan);   // the RADIO console command
#if SQW_WIFI_5G
bool     wifi5Enabled();                // 5 GHz on, and the radio accepted some channels
void     setWifi5Enabled(bool on);      // takes effect at the next sweep
#endif
extern char g_bootRadioLine[192];     // how the radios started this boot
// HUMAN SENSING on the boards with the extra screens (SENSE_RICH) listens to
// the whole channel while it has the radio, for SCOPE's paths. The detector's
// promiscuous handler stays installed, so it is told to drop what it is fed
// until sensing hands the radio back.
extern volatile bool g_sniffMuted;
uint32_t advertsSeen();      // adverts the radio has handed over since boot, seatbelt or not
const volatile uint32_t* advertKinds();   // [ind, direct, scan, nonconn, other] since boot
// The scan window, a percent of the scan's turn (SCAN_TURN_MS), changed live: WINDOW N on
// the console. For pricing the WiFi/Bluetooth radio-time trade on the bench.
void     setScanWindow(uint8_t w);
// The window the scan runs at when nothing special is going on, and the
// invite boost that lifts it to 99 for a while and puts it back. Two owners
// (the watch's battery setting, the squad invite) with one arbiter, so the
// invite ending never lands the watch back on a window it had moved off.
void     setScanWindowBase(uint8_t w);
void     setScanBoost(bool on);
void     setScanInterval(uint16_t ms, uint8_t window);   // bench: INTERVAL ms window
// SCAN ACTIVE / SCAN PASSIVE / SCAN AUTO on the console: pin the scan mode
// for a bench flood, or hand it back to the room. 0 auto, 1 active, 2 passive.
void     setScanPin(uint8_t pin);
uint32_t advertsDropped();   // adverts the seatbelt refused for want of heap
// LOG on the console: the RAM log as the LOG screen reads it, newest first,
// with KEPT on the rows the black box brought back from an earlier boot.
void     logDump();

class DetectionEngine {
public:
    bool     init();
    void     loop();
    void     clearLog();
    uint8_t  logCount() const { return _logCount; }
    const Detection* logAt(uint8_t idx) const;     // 0 = newest
    const Detection* latest() const { return _latest; }
    // Whether latest() is a row the log had never held, as opposed to a
    // device that went stale and came back -- which the engine announces
    // again (firstSeen is reset in the reactivation branches, so the alert
    // card goes up for it too). A re-sighting is news to the screen, not to
    // the room; the CrowPanel 7's buzzer reads this to tell the two apart.
    // Nothing else can: hits climbs per frame on WiFi, and alerts only
    // moves under AUTO SNOOZE. True to the RAM log only -- a device evicted
    // from the ring and seen again reads as new, as the LOG screen shows it.
    bool latestIsNew() const { return _latestNew; }
    // Bumped every time latest() is pointed at a sighting worth announcing (a
    // new row, a device coming back, a deauth flood). The screens remember
    // the last number they announced, so a catch is announced once, whenever
    // the loop gets to it -- not only if it got there within 200 ms.
    uint32_t latestSeq() const { return _latestSeq; }
    // The most serious catch still owed a card, the oldest of its equals, or
    // null (must_hear.h). It stays owed, whatever screen was up when it was
    // heard, until owedSet() pays it.
    const Detection* owedAlert() const {
        const Detection* best = nullptr;
        for (uint8_t i = _logCount; i > 0; i--) {
            const Detection& d = _log[(_logHead + LOG_CAP - i) % LOG_CAP];
            if (d.owed && !d.restored && (!best || MustHear::rank(d) > MustHear::rank(*best))) best = &d;
        }
        return best;
    }
    uint8_t owedCount() const {
        uint8_t n = 0;
        for (uint8_t i = 0; i < _logCount; i++) { const Detection& d = _log[(_logHead + LOG_CAP - 1 - i) % LOG_CAP]; if (d.owed && !d.restored) n++; }
        return n;
    }
    void owedSet(const uint8_t* mac, DetectionType t, uint8_t v) {
        for (uint8_t i = 0; i < _logCount; i++) {
            Detection& d = _log[(_logHead + LOG_CAP - 1 - i) % LOG_CAP];
            if (d.type == t && memcmp(d.mac, mac, 6) == 0) { d.owed = v; return; }
        }
    }
    // Its card has said NOW SURE; the next one need not.
    void surerSaid(const uint8_t* mac, DetectionType t) {
        for (uint8_t i = 0; i < _logCount; i++)
            if (_log[i].type == t && memcmp(_log[i].mac, mac, 6) == 0) _log[i].told &= (uint8_t)~TOLD_SURER;
    }
    // Its card is going up: true for its first one since the board started, and
    // for the first that says it came along with you.
    bool firstCard(const uint8_t* mac, DetectionType t, bool along) {
        const uint8_t bits = (uint8_t)(along ? TOLD_CARD | TOLD_CARD_ALONG : TOLD_CARD);
        for (uint8_t i = 0; i < _logCount; i++) {
            Detection& d = _log[i];
            if (d.type != t || memcmp(d.mac, mac, 6) != 0) continue;
            const bool first = (d.told & bits) != bits;
            d.told |= bits;
            return first;
        }
        return false;
    }
    uint16_t countByType(DetectionType t) const { return _typeCounts[(uint8_t)t]; }
    // True while devices that were still around are being pushed off the end
    // of the full log (a room busier than LOG_CAP). The counts above keep
    // them for a minute after the last push-out, so the numbers can go past
    // the log's size instead of stopping at it (#201).
    bool logOverflowing() const {
        for (uint8_t i = 0; i < (uint8_t)DetectionType::COUNT; i++) if (_outCount[i]) return true;
        return false;
    }

    // Lifetime total across reboots (persisted to NVS), unlike the
    // live _typeCounts above which decay when a detection goes stale.
    uint32_t lifetimeTotal() const { return _lifetimeTotal; }

    // Lifetime count PER TYPE, surviving reboots -- the live _typeCounts
    // decay as detections go stale, so they cannot answer "how many Flock
    // cameras have I ever logged". This is the number a long-haul reward
    // would be built on. Returns 0 for an out-of-range type.
    uint32_t lifetimeTypeCount(DetectionType t) const {
        return ((uint8_t)t < (uint8_t)DetectionType::COUNT)
               ? _lifetimeByType[(uint8_t)t] : 0u;
    }

    // Settings-menu "reset stats" action: zeroes the persisted lifetime
    // total and the live per-type counters. Does not touch the log
    // itself — that's clearLog()'s job.
    void resetLifetime();

    // Called from the promiscuous WiFi Rx callback (IRAM_ATTR context).
    // Posts a 6-byte MAC + RSSI for later processing in loop(). ssid is
    // optional (nullptr/empty for probe requests and data frames, which
    // don't carry one) — beacon frames pass the AP's SSID so it can be
    // matched against the SSID-prefix table as a fallback when the OUI
    // itself doesn't match anything (e.g. an Axon/Flock unit in pairing
    // mode, running on a WiFi module OUI we don't otherwise recognize).
    // `pwnagotchi` says the SSID field is carrying a pwnagotchi's own name
    // rather than a network name -- see pwnagotchiName(). It travels as a
    // flag instead of being re-derived in processWiFiQ() because the JSON
    // it came from is in the frame, and the frame is gone by then.
    void IRAM_ATTR postWiFi(const uint8_t* mac, int8_t rssi, uint8_t channel,
                            const char* ssid = nullptr, bool encrypted = false,
                            bool pwnagotchi = false, bool drone = false,
                            bool probeResp = false, bool other = false);

    // Called from the promiscuous WiFi Rx callback (IRAM_ATTR context)
    // when a deauthentication management frame is seen. A single
    // frame is completely normal WiFi traffic (a phone disconnecting,
    // an AP restarting) -- it's a BURST that indicates an actual
    // attack, which processDeauthQ() (run from loop()) is what
    // actually decides, via a rolling window + cooldown rather than
    // firing per frame.
    void IRAM_ATTR postDeauth(const uint8_t* mac, int8_t rssi, uint8_t channel, bool bcast = false);

    // Called from the BLE scan callback when a hit is found.
    void postBle(Detection d);

    // ---- Remote ID ---------------------------------------------------
    // Feeds one raw advertisement through the ASTM F3411 decoder. Safe to
    // call for every advert; it returns immediately for anything that is
    // not a Remote ID message.
    //
    // The last three aircraft are kept, by address. A drone sends Basic ID,
    // Location and System as separate adverts, so a record that accumulates
    // is what turns three partial messages into one useful answer. Three,
    // because one drone can talk over WiFi and Bluetooth at once under two
    // addresses, and one record between them never held a whole answer.
    void mergeRemoteId(const uint8_t* mac, const uint8_t* payload, uint16_t len);
    void mergeRemoteId(const uint8_t* mac, const RemoteId::Info& heard);
    // What is known of that aircraft, or nullptr. No mac: the latest one.
    const RemoteId::Info* remoteId(const uint8_t* mac = nullptr) const;
    // The same from the WiFi task, which only leaves a note for the loop.
    void postDrone(const uint8_t* mac, int8_t rssi, uint8_t channel, const RemoteId::Info& heard);

    // Called from the BT Classic inquiry callback when a name match hits.
    void postBtClassic(Detection d);

    // A LoRaWAN operator's network (Lora::OpAlert), from loop(). The same
    // merge by address as postBle(), with one difference that is the reason
    // it is separate: postBle() re-announces a row that went stale, and a row
    // goes stale after STALE_MS of silence. That is right for an AirTag, which
    // advertises every two seconds, and wrong for a network whose meters speak
    // every ten minutes -- every frame would be a comeback and every comeback
    // an alert. Here a row comes back quietly unless the operator has been
    // unheard for LORA_GONE_MS, which is long enough to mean you left.
    void postLora(Detection d);
    static const uint32_t LORA_GONE_MS = 60UL * 60UL * 1000UL;
    // ...and how long before its row stops counting as here (expireStale).
    static const uint32_t LORA_STALE_MS = 10UL * 60UL * 1000UL;

    // Called from the BLE scan callback while a raw BLE scan is active
    // (see startRawBleScan()) -- every advertisement, not just known
    // signatures.
    void postRawBle(RawBleResult r);

    // ---- Manual raw scanner (CLEAR screen's SCAN button picker) -----
    // Pauses the continuous signature-matched scan above entirely and
    // dedicates the radio to a single focused sweep -- only one of
    // these (or the continuous scan) is ever active at a time, which
    // is what keeps this from needing its own separate memory budget
    // on top of the continuous scan's already-measured heap usage.
    //
    // BLE stays on the same always-running NimBLE scan (just points its
    // callback at postRawBle() instead of the signature matcher) for a
    // fixed focused dwell; WiFi runs a real one-shot WiFi.scanNetworks()
    // AP sweep instead of the continuous promiscuous-frame sniffer.
    // stopRawScan() ends whichever is active and resumes the continuous
    // scan; safe to call even when neither is running.
    void     startRawBleScan();
    bool     rawBleScanDone() const;
    uint8_t  rawBleCount() const { return _rawBleCount; }
    const RawBleResult* rawBleAt(uint8_t idx) const;   // insertion order, nullptr if idx is out of range

    void     startRawWifiScan();
    bool     rawWifiScanDone() const;
    uint8_t  rawWifiCount() const;
    const char* rawWifiSsid(uint8_t idx) const;        // "" if idx is out of range
    int8_t   rawWifiRssi(uint8_t idx) const;
    uint8_t  rawWifiChannel(uint8_t idx) const;
    bool     rawWifiOpen(uint8_t idx) const;            // true = no encryption
    const uint8_t* rawWifiBssid(uint8_t idx) const;     // nullptr if idx is out of range -- for watchWifi()

    void     stopRawScan();

    // Bluetooth update mode (see ota_ble.h) gets the radio to itself: BLE
    // scanning, WiFi capture and mesh advertising all stop until
    // stopUpdateRadio(). Call startUpdateRadio() BEFORE OtaBle::begin().
    // A boot without the Bluetooth stack (call before init()): HUMAN SENSING
    // on a board with no PSRAM needs its heap (issue #175). bleUp() says
    // whether this boot has the stack.
    static void skipBleThisBoot();
    static bool bleUp();
    // A sweep that has finished: detection starts again and the results stay
    // readable until stopRawScan() or the next sweep.
    void     finishRawScan();
    // How long the sweep running now has left, about; 0 when none is.
    uint32_t rawScanLeftMs() const;
    // Something else has the radio, so nothing is being detected.
    bool     detectionPaused() const;
    void     startUpdateRadio();
    void     stopUpdateRadio();
    // More received packets at once, for a download on a board that keeps to two (detection.cpp). Between
    // startUpdateRadio() and the join; back to two once the download is over and the frame is home.
    void     wifiRoom(bool more);
    static bool wifiRoomy();
    // The watch's duty cycle: WiFi off (and BLE scanning too, if asked)
    // until wakeRadios(). False when something else owns the radio.
    bool     restRadios(bool bleToo);
    void     wakeRadios();
    bool     radiosResting();

    // ---- The watch list ----------------------------------------------
    // Up to eight devices, kept across restarts: watch_list.h has the list
    // and the rules, and this is how the radios feed it. Checked against
    // every advert and WiFi frame already being parsed for the continuous
    // scan, known signature or not: watching works for a completely generic
    // device, since that is the whole point. An AirTag's new address is
    // followed when the log can tell it is the same tag (see postBle).
    enum class WatchKind : uint8_t { NONE, BLE, WIFI };
    // False when all eight places are taken.
    bool watchBle(const uint8_t* mac, const char* name, DetectionType t = DetectionType::UNKNOWN);
    bool watchWifi(const uint8_t* bssid, const char* ssid, DetectionType t = DetectionType::UNKNOWN);
    void unwatch(const uint8_t* mac, bool ble);
    void clearWatch();                               // all of them
    bool watching() const { return WatchList::count() != 0; }
    // Something happened to one of them: it came back, left or moved closer.
    // Once each. That device is then the one watchFocus() and the signal
    // history below are about.
    WatchList::Event watchEvent();
    int  watchFocus() const { return WatchList::find(_watchMac, _watchBle); }   // -1: no longer on the list
    void watchLookAt(uint8_t i);
    const char* watchLabel() const { const int i = watchFocus(); return i < 0 ? "" : WatchList::name((uint8_t)i); }
    // ---- AUTO SNOOZE -----------------------------------------------------
    // How much stronger a device has to come back before it may interrupt
    // again once it has used up its allowance. RSSI wobbles by about five
    // dB sample to sample with nothing moving, so a bare "stronger than last
    // time" is beaten by noise on the first reading and the setting does
    // nothing at all.
    static const int8_t   QUIET_MARGIN_DB = 7;
    // ...and how long a device has to be gone before its allowance is handed
    // back. Without this the bar only ever rises, so the device that once
    // came closest becomes the one you can never hear from again -- which is
    // backwards on a detector.
    static const uint32_t QUIET_DECAY_MS  = 30u * 60u * 1000u;

    // Whether this sighting is allowed to raise the full ALERT screen, and
    // the bookkeeping that goes with it -- call it once, at the moment an
    // alert would be raised, and obey the answer.
    //
    // `afterN` is Settings::autoQuietAfter(); 0 means the feature is off and
    // everything is allowed through. `exempt` is for the devices that must
    // always get through whatever they have cost you -- the one you asked to
    // WATCH, above all.
    //
    // `still` is the watch sitting still (see twatchStill()). A device's
    // allowance normally comes back half an hour after its last alert, which
    // for a Ring camera bobbing in and out all night is five more alerts every
    // half hour. On a still watch it comes back only when the device was
    // really gone for half an hour. Boards with no motion sensor pass false.
    enum class AlertGate : uint8_t {
        ALLOW,        // let it interrupt
        ALLOW_LAST,   // let it interrupt, and this was its last free one
        HOLD,         // it has not come closer; do not interrupt
    };
    // Inline because the emulator swaps src/detection.cpp for a stand-in
    // (sim/detection_sim.cpp) and this is pure arithmetic over the log --
    // one copy here means the emulator gates alerts exactly as the board
    // does, instead of a second implementation drifting from this one.
    // The spam-flood watch: see spam_watch.h. The alert gate in main.cpp asks
    // it; the engine feeds it from expireStale() and a once-a-minute count.
    SpamWatch& spam() { return _spam; }

    AlertGate alertGate(const uint8_t* mac, uint8_t afterN, bool exempt, bool still = false) {
    if (afterN == 0 || exempt) return AlertGate::ALLOW;
    const uint32_t now = millis();
    for (uint8_t i = 0; i < _logCount; i++) {
        const uint8_t slot = (_logHead + LOG_CAP - 1 - i) % LOG_CAP;
        if (memcmp(_log[slot].mac, mac, 6) != 0) continue;
        Detection& d = _log[slot];

        const uint16_t nowMin = (uint16_t)(now / 60000u);
        const bool     gone   = (uint16_t)(nowMin - d.askedMin) > QUIET_DECAY_MS / 60000u;
        d.askedMin = nowMin;

        // Gone long enough to have earned a clean slate.
        if (d.alerts && (gone || (!still && (now - d.lastAlertMs) > QUIET_DECAY_MS))) {
            d.alerts   = 0;
            d.quietBar = 0;
        }

        if (d.alerts < afterN) {
            d.alerts++;
            d.lastAlertMs = now;
            // The bar is the strongest it has ever interrupted at, not the
            // last one: five alerts at -80 and one at -60 should leave a
            // device having to beat -60.
            if (d.alerts == 1 || d.rssi > d.quietBar) d.quietBar = d.rssi;
            return (d.alerts == afterN) ? AlertGate::ALLOW_LAST : AlertGate::ALLOW;
        }

        // Out of free ones. It has to come closer than it ever has, by
        // enough that noise cannot do it for it.
        if (d.rssi >= (int)d.quietBar + QUIET_MARGIN_DB) {
            d.quietBar    = d.rssi;      // the new bar to beat
            d.lastAlertMs = now;
            return AlertGate::ALLOW;
        }
        return AlertGate::HOLD;
    }
    return AlertGate::ALLOW;             // not in the log: nothing to go on
    }

    // The kind has to match too: a BLE address and a WiFi BSSID are separate
    // namespaces.
    bool isWatched(const uint8_t* mac, bool ble) const { return WatchList::find(mac, ble) >= 0; }

    // Recent signal-strength history for the current watch target --
    // sampled independently of the alert cooldown above (every ~2s the
    // target is actually seen, not just once per 30s alert), so it
    // fills in fast enough to show a real trend the first time someone
    // looks at the watch-alert screen. Reset whenever the watched
    // target changes. idx 0 = oldest, ascending -- a sparkline reads
    // left-to-right as time moving forward, the opposite convention
    // from logAt()'s newest-first list.
    uint8_t watchRssiCount() const { return _watchRssiCount; }
    int8_t  watchRssiAt(uint8_t idx) const;

    // One of them back as though it had just been heard at this signal, for
    // the console's WATCHTEST.
    void forceWatchHit(const uint8_t* mac, bool ble, int8_t rssi);

    // ---- Hunt target (HUNT MODE's live gauge) -------------------------
    // A second, completely independent slot from the watch target above
    // -- picking HUNT on a device no longer overwrites whatever's being
    // passively WATCHed (or vice versa), so you can leave a watch
    // running in the background and go fox-hunt something else entirely
    // without losing it. Same session-only lifetime, same one-target-
    // at-a-time replacement rule, just its own mac/label and its own meter
    // (hunt_meter.h), which takes every reading rather than one in two seconds.
    // No alert flag/cooldown of its own -- HUNT MODE is a screen you're
    // actively looking at already, so there's nothing to pop up over.
    // rawKind (RawBleKind): what the raw scan took the device for. A phone's
    // kind turns on the ID-change watch below; 0 for everything else.
    void huntBle(const uint8_t* mac, const char* name, uint8_t rawKind = 0);
    void huntWifi(const uint8_t* bssid, const char* ssid);
    void clearHunt();
    // The hunt half of isWatched(), and for the same reason: HUNT was the
    // other one-way door -- clearHunt() had no caller outside the wipe, so a
    // hunt could only be replaced, never ended.
    bool isHunted(const uint8_t* mac, bool ble) const {
        if (_huntKind != (ble ? WatchKind::BLE : WatchKind::WIFI)) return false;
        return memcmp(mac, _huntMac, 6) == 0;
    }
    WatchKind huntKind() const { return _huntKind; }
    const char* huntLabel() const { return _huntLabel; }
    const HuntMeter& huntMeter() const { return _hunt; }
    const uint8_t* huntMac() const { return _huntMac; }
    // HUNT's TURN button: starts the turn, or calls off the one under way.
    void huntTurn(uint32_t now) { if (_hunt.turning()) _hunt.stopTurn(); else _hunt.startTurn(now); }
    void huntAgain(uint32_t now) { _hunt.again(now); }
    // The HUNT screen is up: a WiFi hunt holds its channel (HuntTuner) instead
    // of sweeping the band. Everything else is heard less often meanwhile.
    void setHuntFocus(bool on) { _huntFocus = on; }

    // Called from the BLE scan callback (every advertisement, any
    // mode) -- public for the same reason postBle()/postRawBle() are:
    // the callback lives in a separate class, not a DetectionEngine
    // member.
    void checkWatchBle(const uint8_t* mac, int8_t rssi);
    void checkHuntBle(const uint8_t* mac, int8_t rssi);

    // ---- A hunted phone that changed its ID -----------------------------
    // Phones take a new random Bluetooth address every ~15 minutes, and the
    // hunt, which follows one address, goes quiet. Hunting something the raw
    // scan labelled (iPhone?, Android?...), every advert of that same kind is
    // noted with when its address was first heard; once the target has been
    // quiet HUNT_SWAP_QUIET_MS, an address of its kind first heard no earlier
    // than just before the target went quiet, within HUNT_SWAP_DB of its last
    // reading, is offered: "it changed its ID?". A guess, so the HUNT screen
    // asks. Called from the BLE scan callback with the advert's bytes.
    static const uint32_t HUNT_SWAP_QUIET_MS  = 10000;   // ~30 adverts missed
    static const uint32_t HUNT_SWAP_MAX_MS    = 600000;  // after 10 min quiet, stop guessing
    static const uint32_t HUNT_SWAP_OVERLAP_MS = 3000;   // the new address can start a moment before the old stops
    static const int      HUNT_SWAP_DB        = 15;
    static const uint8_t  HUNT_OTHERS_CAP     = 32;
    static const uint32_t HUNT_OTHERS_BUSY_MS = 60000;   // evicting one heard this lately = the table is too small for the room
    void checkHuntSwap(const uint8_t* mac, int8_t rssi, const uint8_t* adv, size_t len, uint32_t now) {
        if (_huntKind != WatchKind::BLE || !_huntBleKind || _swapReady || !adv) return;
        if (memcmp(mac, _huntMac, 6) == 0) return;
        if (rawBleKindOf(adv, len) != _huntBleKind) return;
        int idx = -1, stalest = 0;
        for (uint8_t i = 0; i < _huntOthersN; i++) {
            if (memcmp(_huntOthers[i].mac, mac, 6) == 0) { idx = i; break; }
            if ((int32_t)(_huntOthers[i].last - _huntOthers[stalest].last) < 0) stalest = i;
        }
        if (idx < 0) {
            // Full: the address heard least lately goes, which is an ID a
            // phone has already rotated away from. Phones still in the room
            // keep their entries, so a bystander is never mistaken for new.
            // If even the stalest was heard in the last minute, the room has
            // more of this kind than the table holds and nobody can say who
            // is new: the newcomer is marked unknown and never offered.
            bool unknown = false;
            if (_huntOthersN < HUNT_OTHERS_CAP) idx = _huntOthersN++;
            else { idx = stalest; unknown = (uint32_t)(now - _huntOthers[idx].last) < HUNT_OTHERS_BUSY_MS; }
            memcpy(_huntOthers[idx].mac, mac, 6);
            _huntOthers[idx].first = now;
            _huntOthers[idx].declined = false;
            _huntOthers[idx].unknown = unknown;
        }
        _huntOthers[idx].last = now;
        const HuntOther& o = _huntOthers[idx];
        if (o.declined || o.unknown || !_huntSeenMs) return;
        const uint32_t quiet = now - _huntSeenMs;
        if (quiet < HUNT_SWAP_QUIET_MS || quiet > HUNT_SWAP_MAX_MS) return;
        if ((int32_t)(o.first - (_huntSeenMs - HUNT_SWAP_OVERLAP_MS)) < 0) return;   // was already about
        const int d = (int)rssi - (int)_huntSeenRssi;
        if (d > HUNT_SWAP_DB || d < -HUNT_SWAP_DB) return;
        memcpy(_swapMac, mac, 6);
        _swapRssi = rssi;
        _swapReady = true;
    }
    bool    huntSwapOffered() const { return _swapReady; }
    int8_t  huntSwapRssi() const { return _swapRssi; }
    uint8_t huntBleKind() const { return _huntBleKind; }
    // YES: the hunt follows the new address, keeping its readings.
    void huntSwapAccept(uint32_t now) {
        if (!_swapReady) return;
        memcpy(_huntMac, _swapMac, 6);
        _huntSeenMs = now; _huntSeenRssi = _swapRssi;
        _swapReady = false;
    }
    // NO: that address is not asked about again this hunt.
    void huntSwapDecline() {
        for (uint8_t i = 0; i < _huntOthersN; i++)
            if (memcmp(_huntOthers[i].mac, _swapMac, 6) == 0) _huntOthers[i].declined = true;
        _swapReady = false;
    }
    // The raw scan's guess for a device in its list, 0 if it is not there.
    uint8_t rawBleKindFor(const uint8_t* mac) const {
        for (uint8_t i = 0; i < _rawBleCount; i++)
            if (memcmp(_rawBle[i].mac, mac, 6) == 0) return _rawBle[i].kind;
        return 0;
    }

    // SD log helper accessor.
    SdLog& sd() { return _sd; }

    // Rough per-channel activity level for the spectrum-waterfall
    // background (0..100, quiet..very active) — not a real dBm
    // reading, just how strong/recent the loudest frame seen on that
    // channel during the last hop cycle was, decaying over time.
    // channel is 1..13; anything else returns 0.
    uint8_t channelActivity(uint8_t channel) const {
        return (channel >= 1 && channel <= 13) ? _channelActivity[channel] : 0;
    }

private:
    // Sixty-four, not the two hundred this was. Two hundred rows cost 11.6 KB
    // of the board's static RAM -- by far the largest thing it owned -- and
    // bought history depth the black box now keeps in flash instead: the LOG
    // screen scrolls out of these rows and straight into eighteen hundred
    // sightings on disk (see uiLogRow). Sixty-four is still four screens of
    // rows before the first flash read, and it gave back nearly 8 KB.
    static const uint8_t  LOG_CAP       = 64;
    static const uint8_t  WIFI_Q_CAP    = 8;
    static const uint32_t STALE_MS      = 60000;
    static const uint8_t  RAW_BLE_CAP   = 20;

    // Raw (unfiltered) BLE scan results -- see startRawBleScan(). Not a
    // ring buffer like _log: entries are looked up by MAC and updated
    // in place, so this reads as "everything currently visible" rather
    // than a chronological history.
    RawBleResult _rawBle[RAW_BLE_CAP];
    uint8_t      _rawBleCount = 0;

    struct WiFiQEntry {
        uint8_t mac[6];
        int8_t  rssi;
        uint8_t channel;
        char    ssid[33];  // empty string if none (see postWiFi)
        bool    encrypted; // beacon Privacy bit; meaningless without an ssid
        bool    pwnagotchi;// ssid holds a pwnagotchi's name, not a network's
        bool    drone;     // a Remote ID beacon; ssid holds its serial, or nothing
        bool    probeResp; // a probe response, not a beacon: kept out of the AP table
        bool    other;     // the frame was sent TO this one: rssi is the sender's, not its own
    };

    // WiFi mailbox (filled in IRAM, drained in loop)
    volatile WiFiQEntry _wifiQ[WIFI_Q_CAP];
    volatile uint8_t    _wifiQHead = 0;
    volatile uint8_t    _wifiQTail = 0;

    // Deauth mailbox (filled in IRAM, drained in loop) -- see
    // postDeauth()/processDeauthQ(). Separate from _wifiQ above since
    // this feeds a rolling burst-window counter, not the OUI/SSID
    // signature matcher.
    // The bar, per SENDER (2026-10-15). It used to be six frames in three
    // seconds from anyone at all, and a house with a good router tripped it
    // on its own: band steering deauths a phone to push it onto 5 GHz, and
    // two or three access points doing that add up to six in no time. A
    // tool does not look like that. aireplay sends 128 a burst, the ESP
    // deauthers and Marauder hundreds a second, nearly all of them to the
    // broadcast address, which a router almost never deauths. So: twelve
    // frames in the window from ONE transmitter, or six of them to
    // broadcast, and disassociation frames count alongside deauths since
    // the same tools send both. The Pwnagotchi's few targeted frames stay
    // under this on purpose; its own beacon is the better tell.
    static const uint8_t  DEAUTH_Q_CAP       = 8;
    static const uint8_t  DEAUTH_THRESHOLD   = 12;     // frames from one sender within...
    static const uint8_t  DEAUTH_BCAST       = 6;      // ...or this many of them to broadcast...
    static const uint32_t DEAUTH_WINDOW_MS   = 3000;   // ...this window...
    static const uint32_t DEAUTH_COOLDOWN_MS = 15000;  // ...then this long before re-firing.
    static const uint8_t  DEAUTH_SENDERS     = 4;      // transmitters tracked at once
    // A "deauth all" tool spoofs each target network as the sender, so with
    // five or more networks on the channel no single slot fills, and slots
    // kept pushing each other out. This many broadcast frames in the window
    // from any mix of senders is a flood too. Routers almost never deauth
    // broadcast, so it is a high bar the home router that tripped the old
    // any-sender rule does not come near.
    static const uint8_t  DEAUTH_BCAST_ALL   = 24;
    struct DeauthQEntry {
        uint8_t mac[6];
        int8_t  rssi;
        uint8_t channel;
        bool    bcast;      // addressed to ff:ff:ff:ff:ff:ff
    };
    struct DeauthSender {
        uint8_t  mac[6];
        uint32_t winStart;
        uint8_t  count, bcastCount;
    };
    // ---- Evil-twin / rogue-AP tracking --------------------------
    // First BSSID seen beaconing each SSID, with the security posture it
    // advertised. A later beacon for that SSID from different hardware
    // *and* disagreeing about encryption is flagged EVILTWIN.
    //
    // The encryption mismatch is the real test, and it exists because
    // the obvious one doesn't work. "Same SSID, different BSSID" is not
    // a rogue -- it is also every mesh network and every dual-band AP,
    // and confirmed on a real mesh here it fires constantly. Even "same
    // SSID, different OUI" over-fires, because vendors ship across
    // several OUI blocks.
    //
    // What a mesh never does is disagree with itself about security:
    // every node on one SSID advertises the same Privacy bit. An evil
    // twin usually must disagree -- cloning a WPA network without the
    // key gets an attacker nothing, so the practical attack is an open
    // twin of an encrypted network, which is exactly what a captive
    // "evil portal" is.
    //
    // The cost, stated plainly: an attacker who advertises matching
    // encryption walks past this. That attacker also can't complete a
    // handshake, so it's a much rarer attack than the one this catches.
    //
    // Fixed table, oldest-evicted -- an unbounded map of every SSID in
    // range is exactly the kind of growth that crashed the BLE path.
    static const uint8_t  AP_CAP = 24;
    struct ApEntry {
        char    ssid[33];
        uint8_t bssid[6];
        bool    encrypted;
    };
    ApEntry  _aps[AP_CAP];
    uint8_t  _apCount = 0;
    uint8_t  _apNext  = 0;          // round-robin eviction cursor
    // Returns true if this beacon looks like an evil twin of an SSID
    // already on file. Records the SSID on first sighting.
    bool noteApBeacon(const uint8_t* bssid, const char* ssid, bool encrypted);

    // One radio going by many network names: karma.h.
    Karma _karma;

    volatile DeauthQEntry _deauthQ[DEAUTH_Q_CAP];
    volatile uint8_t      _deauthQHead = 0;
    volatile uint8_t      _deauthQTail = 0;
    DeauthSender _deauthSenders[DEAUTH_SENDERS] = {};
    uint32_t _deauthLastFireMs = 0;     // 0 = never fired
    uint32_t _deauthAllStart = 0;       // the any-sender broadcast window
    uint8_t  _deauthAllBcast = 0;

    // The watched device the signal history is about.
    uint8_t   _watchMac[6] = {0};
    bool      _watchBle    = true;
    // An AirTag that changed its address: what the owner said about it goes
    // with it (WATCH, IGNORE, SNOOZE). Noted on the Bluetooth task, done from
    // loop(), because it writes to flash.
    struct Moved { uint8_t from[6], to[6]; };
    Moved             _moved[4];
    volatile uint8_t  _movedHead = 0, _movedTail = 0;
    void noteMoved(const uint8_t* from, const uint8_t* to);
    void announce(Detection& row);                          // an old row that is news again
    void checkWatchWifi(const uint8_t* mac, int8_t rssi, bool own);   // called from processWiFiQ()

    // Watch RSSI history ring buffer -- see watchRssiCount()/watchRssiAt()
    // above. 40 samples at the ~2s sample throttle is a bit over a
    // minute of trend, plenty for "closer or farther" at a glance;
    // costs 40 bytes of RAM.
    static const uint8_t  WATCH_RSSI_CAP       = 40;
    static const uint32_t WATCH_RSSI_SAMPLE_MS = 2000;
    int8_t   _watchRssiHist[WATCH_RSSI_CAP] = {0};
    uint8_t  _watchRssiHead  = 0;
    uint8_t  _watchRssiCount = 0;
    uint32_t _watchRssiLastMs = 0;
    void recordWatchRssi(int8_t rssi);

    // Hunt target -- see the public huntBle()/huntWifi() section above.
    // Deliberately a whole separate mac/label/history from the watch
    // fields above rather than reusing them, so HUNT and WATCH can
    // point at two different devices at once. checkHuntWifi() is called
    // from processWiFiQ() the same way checkWatchWifi() is.
    WatchKind _huntKind = WatchKind::NONE;
    uint8_t   _huntMac[6] = {0};
    char      _huntLabel[24] = "";
#if !defined(ESP32)
    void simHunt();          // sim/detection_sim.cpp: a target to walk towards
#endif
    HuntMeter _hunt;
    HuntTuner _huntTune;
    bool      _huntFocus = false;
    // The ID-change watch (checkHuntSwap). _huntSeenMs/_huntSeenRssi are the
    // target's last advert.
    uint8_t   _huntBleKind = 0;
    volatile uint32_t _huntSeenMs = 0;
    int8_t    _huntSeenRssi = 0;
    struct HuntOther { uint8_t mac[6]; bool declined; bool unknown; uint32_t first; uint32_t last; };
    HuntOther _huntOthers[HUNT_OTHERS_CAP];
    uint8_t   _huntOthersN = 0;
    uint8_t   _swapMac[6] = {0};
    int8_t    _swapRssi = 0;
    volatile bool _swapReady = false;
    void huntSwapReset(uint8_t kind) {
        _huntBleKind = kind; _huntSeenMs = 0; _huntSeenRssi = 0;
        _huntOthersN = 0; _swapReady = false;
    }
    void checkHuntWifi(const uint8_t* mac, int8_t rssi, uint8_t channel, bool own);

    // The aircraft heard lately, and one note from the WiFi task: written
    // there while empty, read and emptied by the loop.
    static const uint8_t RID_N = 3;
    struct RidRec { uint8_t mac[6]; bool used; uint32_t at; RemoteId::Info info; };
    RidRec        _rid[RID_N] = {};
    RidRec        _ridIn = {};
    RidRec&       ridFor(const uint8_t* mac);

    // Detection log
    Detection  _log[LOG_CAP];
    uint8_t    _logCount = 0;            // number of valid entries (<= LOG_CAP)
    uint8_t    _logHead  = 0;            // next slot to write
    Detection* _latest   = nullptr;      // pointer into _log or null
    bool       _latestNew = false;       // _latest is a fresh row, not a reactivation
    volatile uint32_t _latestSeq = 0;   // see latestSeq(); written on the radio tasks
    DetectionType _lastAlertType = DetectionType::UNKNOWN;

    // Live counters (one per DetectionType)
    uint16_t _typeCounts[(uint8_t)DetectionType::COUNT] = {0};
    // Still-active rows pushed off the end of the full log, by type, and when
    // the last one went. They stay in _typeCounts until a minute passes with
    // no more push-outs of that type; then they come off together. Before
    // this they never came off at all, and the home counters only climbed.
    uint16_t _outCount[(uint8_t)DetectionType::COUNT] = {0};
    uint32_t _outAt[(uint8_t)DetectionType::COUNT]    = {0};
    // Who was pushed out, the last 32: one of them heard again makes a new
    // row, and without this it was counted a second time, so a busy room's
    // tile climbed into the thousands. Back, it moves from _outCount to its
    // row and the count stays put. type is the type + 1, 0 for an empty entry.
    struct OutSeen { uint8_t mac[6]; uint8_t type; };
    static const uint8_t OUT_SEEN = 32;
    OutSeen  _outSeen[OUT_SEEN] = {};
    uint8_t  _outSeenAt = 0;
    void     outSeenClear(int type);   // -1: all
    // The last AirTag fold (postBle), kept 30 s in case it was wrong: the
    // old address heard again means that tag never left, so its row gets
    // its address back and the newcomer gets a row and an alert of its own.
    Detection _foldNew = {};
    uint8_t   _foldOld[6] = {0};
    int16_t   _foldSlot = -1;
    uint32_t  _foldAt = 0;

    SdLog       _sd;
    Preferences _prefs;
    uint32_t    _lifetimeTotal = 0;
    // Persisted as ONE blob rather than a key per type. NVS allocates in
    // 32-byte entries, so 14 separate uint32 keys would burn 14 entries
    // where the whole array fits in three, and it means one write per
    // detection instead of one per type.
    uint32_t    _lifetimeByType[(uint8_t)DetectionType::COUNT] = {0};
    bool        _lifetimeDirty   = false;   // counted since the last write
    // Detections waiting for their SD line: first sights and returns (see
    // queueSd). They are queued on the Bluetooth host task as well as in
    // loop(), and an SD append (open, write, close) does not belong on the
    // host task any more than the flash writes did; loop() writes them, all
    // that are waiting each pass, through one open of the file. One a pass
    // with room for eight could not keep up with a burst on the 3.5", whose
    // loop runs nine to fourteen times a second. A burst past the queue
    // still loses log lines, never detections, and _sdDropped counts them.
#if defined(BOARD_HAS_PSRAM) || defined(TAB5)
    static const uint8_t SD_Q_CAP = 24;
#else
    static const uint8_t SD_Q_CAP = 12;    // a CYD: every row waiting is memory it does not have to spare
#endif
    Detection        _sdQ[SD_Q_CAP];
    volatile uint8_t _sdQHead = 0, _sdQTail = 0;
    volatile uint16_t _sdDropped = 0;

    // Sightings owed to the black box. Not the Detection itself: the entry
    // is read back from the log when it is written, a second and a half
    // later, so the name an active scan's reply brings is on it. Filled from
    // the host task and loop() both, so under a lock; drained by loop().
    struct BlackBoxQ { uint8_t mac[6]; DetectionType type; bool again; uint32_t ms; };
    static const uint8_t BB_Q_CAP = 16;
    BlackBoxQ _bbQ[BB_Q_CAP];
    uint8_t   _bbQHead = 0, _bbQTail = 0;
    void queueBlackBox(const Detection& d, bool again);
    void queueSd(const Detection& d);
    void drainBlackBox(uint32_t now);
    uint32_t    _lifetimeSavedMs = 0;
    void        saveLifetime(uint32_t now); // from loop()
    void        saveLifetimeByType();

    // Promiscuous mode only ever receives on whatever channel the
    // radio is currently tuned to — without actively hopping, the
    // sniffer stays parked on one channel and misses anything
    // transmitting on the other 12. See hopChannel().
    uint8_t     _wifiChannel = 1;
    uint32_t    _lastHopMs   = 0;
    uint16_t    _dwellMs     = 300;   // how long this channel gets, set on arrival
    SpamWatch   _spam;
    uint16_t    _newBle[SpamWatch::TYPES] = {0};   // new Bluetooth rows by type, counted in pushLog

    // Index 1..13; 0 is unused. Fed from every captured mgmt/data
    // frame in processWiFiQ() (not just ones that match a known
    // signature) so it reflects real ambient channel activity, then
    // decayed over time in loop().
    uint8_t     _channelActivity[14] = {0};
    uint32_t    _channelLastMs[14]   = {0};

    void pushLog(const Detection& d);
    void processWiFiQ();
    int8_t mineByBssid(const uint8_t* mac) const;   // MY ALERTS slot for a known AP's address, or -1
    void processDeauthQ();
    void expireStale();
    void resumeAgeing();     // give active rows back the time the radios were away
    void hopChannel();
#if SQW_WIFI_5G
    bool start5(uint32_t now);
    bool hop5(uint32_t now);
#endif
    void decayChannelActivity();
};
