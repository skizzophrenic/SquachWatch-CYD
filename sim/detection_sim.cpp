#include <cstdlib>
// SquachWatch-CYD PC emulator — stand-in DetectionEngine + SdLog.
//
// This replaces src/detection.cpp and src/sd_log.cpp in the sim build.
// The real ones are ~900 lines wired directly into WiFi.h, esp_wifi.h,
// NimBLEDevice.h, esp_bt.h and SD.h; faithfully stubbing that whole
// surface would be a large side quest on its own, and none of it
// affects what the emulator exists to show -- how the UI *renders*.
//
// So: same class from the same header (every ui_*.cpp still takes the
// real `const DetectionEngine&`, unchanged), backed here by plain
// in-memory data with no radios behind it. Scanning, signature
// matching, watch/hunt alerting and SD logging are all inert. What the
// screens read back -- log entries, per-type counts, lifetime totals,
// watch/hunt labels and RSSI history -- is whatever seed() puts there.
//
// The trade this makes: the emulator will faithfully show you a LOG
// screen full of detections, but it is NOT exercising the real matching
// logic that decides what counts as a detection in the first place.
#include <math.h>
#include "detection.h"
#include "trail.h"
#include <cstring>
#if defined(CYD_GPS)
#include "wardrive.h"
#include "wifi_auth.h"
#include <Arduino.h>
#include <cstdio>
#endif

// ---- SdLog: no card, ever -------------------------------------------
bool SdLog::begin(bool) { _ready = false; return false; }
void SdLog::logEvent(const Detection&) {}
void SdLog::tick() {}
void SdLog::wipe() {}
void SdLog::openDaily() {}
void SdLog::release() {}
bool SdLog::resume() { return _ready; }

// ---- DetectionEngine -------------------------------------------------
#if SQUACH_MESH
// The emulator has no radio, so the probe has nothing to count. Stubs keep
// the diagnostics screen renderable there without an #if around every row.
namespace MeshProbe {
    void  begin() {}
    void  tick(uint32_t) {}
    void  noteAdvert() {}
    Stats stats() { return Stats{}; }
    bool  concluded() { return false; }
}

// Mesh itself is no longer stubbed: src/mesh.cpp is compiled as-is, and
// sim/meshsim.cpp stands in for the radio underneath it.
#endif

bool DetectionEngine::init() { return true; }
// The LOG DUMP console command: no SD log here, so nothing to print.
void logDump() {}
// A hunt with nothing to hear would only ever say it is listening. Somebody
// walks up to the target, past it and away again, and now and then round a
// corner where it cannot be heard at all.
// The still renderer switches the walk off and gives a level and how fast it
// is changing (dB a second) instead; no level, nothing heard.
bool  g_simHuntFeed = true;
float g_simHuntAt = 0, g_simHuntRate = 0;
void DetectionEngine::simHunt() {
    if (_huntKind == WatchKind::NONE) return;
    const uint32_t now = millis();
    static uint32_t last = 0;
    if (g_simHuntFeed && now - last >= 300) {
        last = now;
        const float t = (now % 70000) / 1000.0f;
        const float d = t < 34 ? 34 - t : t - 34;                  // seconds from the target
        if (t < 58) _hunt.push((int8_t)(-41.0f - d * 1.7f + 3.0f * sinf(now / 210.0f) * sinf(now / 77.0f)), now);
    }
    if (!g_simHuntFeed && g_simHuntAt < 0 && now - last >= 300) {
        last = now;
        _hunt.push((int8_t)(g_simHuntAt + 3.0f * sinf(now / 210.0f) * sinf(now / 77.0f)), now);
        g_simHuntAt += g_simHuntRate * 0.3f;
    }
    _hunt.update(now);
}
// Police gear goes quiet a minute after it was last put in, as on the board:
// the strip along the top of the screen ends with SIGNAL GONE.
#define SIM_QUIET() for (uint8_t i = 0; i < _logCount; i++) { \
        Detection& d = _log[(_logHead + LOG_CAP - 1 - i) % LOG_CAP]; \
        if (!d.active || (d.type != DetectionType::AXON && d.type != DetectionType::FLOCK && d.type != DetectionType::ALPR && d.type != DetectionType::RAVEN)) continue; \
        if ((int32_t)(millis() - d.lastSeen) <= (int32_t)STALE_MS) continue; \
        d.active = false; \
        if (_typeCounts[(uint8_t)d.type]) _typeCounts[(uint8_t)d.type]--; }
#if defined(CYD_GPS)
// The emulator has no radio, so these stand in for what the WiFi and
// Bluetooth callbacks would report to wardriving: four networks and two
// tags, once a second of millis().
void DetectionEngine::loop() {
    SIM_QUIET();
    simHunt();
    WatchList::tick(millis());
    static uint32_t last = 0;
    const uint32_t now = millis();
    if (last && now - last < 1000) return;
    last = now ? now : 1;
    static const uint8_t CH[4] = { 1, 6, 11, 6 };
    for (uint8_t i = 0; i < 4; i++) {
        const uint8_t mac[6] = { 0x02, 0x53, 0x51, 0x00, 0x00, (uint8_t)(i + 1) };
        char ssid[12];
        snprintf(ssid, sizeof ssid, "SimNet-%u", (unsigned)(i + 1));
        // Three WPA2 networks and one open one.
        const uint16_t auth = i < 3 ? (uint16_t)(WifiAuth::ESS | WifiAuth::PRIV | WifiAuth::RSN | WifiAuth::PSK | WifiAuth::CCMP)
                                    : (uint16_t)WifiAuth::ESS;
        Wardrive::noteWifi(mac, ssid, auth, CH[i], (int8_t)(-58 - i));
    }
    for (uint8_t i = 0; i < 2; i++) {
        const uint8_t mac[6] = { 0x02, 0x53, 0x51, 0x00, 0x01, (uint8_t)(i + 1) };
        Wardrive::noteBle(mac, "SimTag", (int8_t)(-62 - i), true, 0x004C);
    }
}
#else
void DetectionEngine::loop() { SIM_QUIET(); simHunt(); WatchList::tick(millis()); Places::tick(millis()); }
#endif
// No radio, so nothing to restart and nothing freed.
ScanFlushStats scanFlushStats() { return ScanFlushStats{ 0, 0, 0 }; }
BootHeap bootHeap()             { return BootHeap{ 0, 0, 0, 0 }; }
bool     scanPassiveNow()       { return false; }
uint32_t advertsDropped()       { return 0; }
uint32_t advertRate()           { return 0; }
uint32_t wifiFramesSeen()       { return 0; }
uint32_t wifiHeardAt()          { return millis() | 1u; }
uint32_t bleHeardAt()           { return millis() | 1u; }
bool     DetectionEngine::bleUp() { return true; }
uint32_t advertsSeen()          { return 0; }
static const volatile uint32_t s_kinds0[5] = { 0, 0, 0, 0, 0 };
const volatile uint32_t* advertKinds() { return s_kinds0; }
void     setScanWindow(uint8_t) {}
void     setScanWindowBase(uint8_t) {}
void     setScanBoost(bool) {}
void     setScanInterval(uint16_t, uint8_t) {}
void     setScanPin(uint8_t)    {}

void DetectionEngine::clearLog() {
    _logCount = 0;
    _logHead = 0;
    _latest = nullptr;
    memset(_typeCounts, 0, sizeof(_typeCounts));
}

const Detection* DetectionEngine::logAt(uint8_t idx) const {
    if (idx >= _logCount) return nullptr;
    // Newest first, matching the real ring-buffer walk order the LOG
    // screen's scrolling assumes.
    uint8_t slot = (uint8_t)((_logHead + LOG_CAP - 1 - idx) % LOG_CAP);
    return &_log[slot];
}

void DetectionEngine::resetLifetime() {
    _lifetimeTotal = 0;
    memset(_typeCounts, 0, sizeof(_typeCounts));
}

void DetectionEngine::pushLog(const Detection& d) {
    if (_logCount == LOG_CAP) MustHear::spare(_log, LOG_CAP, _logHead);
    _log[_logHead] = d;
    _log[_logHead].owed = MustHear::PAID;
    _log[_logHead].told = 0;
    MustHear::owe(_log[_logHead], true);
    Trail::noteSighting(_log[_logHead], d.rssi, millis());
    _latest = &_log[_logHead];
    _latestNew = true;   // the stand-in only ever pushes; nothing here reactivates
    _latestSeq = _latestSeq + 1;
    _logHead = (uint8_t)((_logHead + 1) % LOG_CAP);
    if (_logCount < LOG_CAP) _logCount++;
    if ((uint8_t)d.type < (uint8_t)DetectionType::COUNT) {
        _typeCounts[(uint8_t)d.type]++;
        _lifetimeByType[(uint8_t)d.type]++;   // the DEX and the outfits read this
    }
    _lifetimeTotal++;
}

// Radio-fed entry points: inert here, nothing calls them in the sim.
void DetectionEngine::postWiFi(const uint8_t*, int8_t, uint8_t, const char*, bool, bool, bool) {}
void DetectionEngine::postDeauth(const uint8_t*, int8_t, uint8_t, bool) {}
void DetectionEngine::postBle(Detection d) { pushLog(d); }

// Not a stub. Everything else in this file is inert because it would need
// a radio, but the Remote ID decoder is pure arithmetic over a byte
// buffer -- so the emulator runs the REAL one, and the drone info panel it
// renders is showing genuinely decoded values rather than a mock-up.
void DetectionEngine::mergeRemoteId(const uint8_t* mac, const uint8_t* payload,
                                    uint8_t len) {
    if (!mac || !payload) return;
    if (memcmp(mac, _ridMac, 6) != 0) {
        RemoteId::reset(_rid);
        memcpy(_ridMac, mac, 6);
    }
    RemoteId::merge(payload, len, _rid, millis());
}
void DetectionEngine::postBtClassic(Detection d) { pushLog(d); }
// A LoRaWAN operator (PR #138), on the LoRa builds: main.cpp posts it.
void DetectionEngine::postLora(Detection d) { pushLog(d); }
void DetectionEngine::postRawBle(RawBleResult r) {
    if (_rawBleCount < RAW_BLE_CAP) _rawBle[_rawBleCount++] = r;
}

// Raw scanner: "done" at once, with a room's worth of devices so the list
// and its phone labels can be seen. Each is made from advert bytes of the
// kind the real ones send, through the firmware's own rawBleKindOf().
static RawBleResult simRaw(uint8_t tag, int8_t rssi, const char* name, const uint8_t* adv, size_t n) {
    RawBleResult r;
    memset(&r, 0, sizeof r);
    const uint8_t mac[6] = { 0x5A, 0x11, 0x5C, 0x00, 0x00, tag };
    memcpy(r.mac, mac, 6);
    r.rssi = r.prev = rssi;
    if (name) strncpy(r.name, name, sizeof r.name - 1);
    r.kind = rawBleKindOf(adv, n);
    return r;
}
// SQUACHSIM_SCANMS: how long a sweep takes, for the parts of the real loop that
// wait for one. Without it a sweep is done the moment it starts.
static uint32_t s_sweepAt = 0;
static bool     s_sweeping = false;
static uint32_t sweepMs() { static const char* e = getenv("SQUACHSIM_SCANMS"); return e ? (uint32_t)atoi(e) : 0; }
static bool     sweepDone() { return !sweepMs() || !s_sweepAt || millis() - s_sweepAt >= sweepMs(); }
static void     sweepStart() { s_sweepAt = millis() ? millis() : 1; s_sweeping = sweepMs() != 0; }
// The room: heard one at a time while a sweep is on, all of it once it is over.
static RawBleResult s_room[20];
static uint8_t      s_roomN = 0;
static bool         s_onWifi = false;
struct SimNet { const char* name; int8_t rssi; uint8_t ch; bool open; };
static const SimNet NETS[] = {
    { "Moose Lodge", -51, 6, false }, { "Moose Lodge", -70, 11, false }, { "Library Guest", -63, 1, true }, { "Pretty Fly for a WiFi", -74, 6, false },
    { "Bait Shop", -79, 11, true }, { "(hidden)", -82, 6, false }, { "Printer 4200", -58, 6, false }, { "Moose Lodge", -83, 1, false }, { "Cabin 12", -86, 3, false } };
static const uint8_t NET_N = sizeof NETS / sizeof *NETS;
static void hearRoom(DetectionEngine& e) {
    const uint32_t gone = millis() - s_sweepAt;
    while (e.rawBleCount() < s_roomN && (s_onWifi || sweepDone() || gone * (s_roomN + 1) >= (uint32_t)(e.rawBleCount() + 1) * sweepMs()))
        e.postRawBle(s_room[e.rawBleCount()]);
}
void DetectionEngine::startRawBleScan() {
    sweepStart();
    s_onWifi = false;
    _rawBleCount = 0;
    static const uint8_t IPHONE[]  = { 0x02, 0x01, 0x1A, 0x0A, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x03, 0x1C, 0x12, 0x34, 0x56 };
    static const uint8_t AIRPODS[] = { 0x0B, 0xFF, 0x4C, 0x00, 0x07, 0x06, 0x01, 0x0E, 0x20, 0x55, 0xAA, 0x01 };
    static const uint8_t ANDROID[] = { 0x02, 0x01, 0x06, 0x03, 0x03, 0xF3, 0xFE, 0x05, 0x16, 0xF3, 0xFE, 0x01, 0x02 };
    static const uint8_t GALAXY[]  = { 0x02, 0x01, 0x06, 0x07, 0xFF, 0x75, 0x00, 0x42, 0x09, 0x01, 0x02 };
    static const uint8_t FINDMY[]  = { 0x05, 0xFF, 0x4C, 0x00, 0x12, 0x00 };
    static const uint8_t PLAIN[]   = { 0x02, 0x01, 0x06 };
    static const struct { int8_t r; const char* n; const uint8_t* a; uint8_t z; } Q[] = {
        { -72, nullptr, ANDROID, sizeof ANDROID }, { -54, nullptr, AIRPODS, sizeof AIRPODS }, { -88, nullptr, PLAIN, sizeof PLAIN },
        { -61, nullptr, IPHONE, sizeof IPHONE }, { -48, "Flip 5", PLAIN, sizeof PLAIN }, { -81, nullptr, FINDMY, sizeof FINDMY },
        { -77, nullptr, GALAXY, sizeof GALAXY }, { -69, "Kitchen TV", PLAIN, sizeof PLAIN }, { -84, nullptr, IPHONE, sizeof IPHONE },
        { -66, "Fitness Band", PLAIN, sizeof PLAIN } };
    s_roomN = 0;
    for (auto& q : Q) { s_room[s_roomN] = simRaw((uint8_t)(1 + s_roomN), q.r, q.n, q.a, q.z); s_roomN++; }
    hearRoom(*this);
}
bool DetectionEngine::rawBleScanDone() const { hearRoom(const_cast<DetectionEngine&>(*this)); return !s_onWifi && sweepDone(); }
const RawBleResult* DetectionEngine::rawBleAt(uint8_t idx) const {
    return idx < _rawBleCount ? &_rawBle[idx] : nullptr;
}
void DetectionEngine::startRawWifiScan() { hearRoom(*this); sweepStart(); s_onWifi = true; }
bool DetectionEngine::rawWifiScanDone() const { return s_onWifi && sweepDone(); }
uint8_t DetectionEngine::rawWifiCount() const { return rawWifiScanDone() ? NET_N : 0; }
const char* DetectionEngine::rawWifiSsid(uint8_t i) const { return i < NET_N ? NETS[i].name : ""; }
int8_t DetectionEngine::rawWifiRssi(uint8_t i) const { return i < NET_N ? NETS[i].rssi : 0; }
uint8_t DetectionEngine::rawWifiChannel(uint8_t i) const { return i < NET_N ? NETS[i].ch : 0; }
bool DetectionEngine::rawWifiOpen(uint8_t i) const { return i < NET_N && NETS[i].open; }
const uint8_t* DetectionEngine::rawWifiBssid(uint8_t i) const { static uint8_t m[6] = { 0x72, 0x11, 0x5C, 0, 0, 0 }; m[5] = i; return i < NET_N ? m : nullptr; }
void DetectionEngine::stopRawScan() { s_sweeping = false; }
void DetectionEngine::finishRawScan() { if (sweepDone()) s_sweeping = false; }
uint32_t DetectionEngine::rawScanLeftMs() const { return s_sweeping && !sweepDone() ? sweepMs() - (millis() - s_sweepAt) : 0; }
bool DetectionEngine::detectionPaused() const { return s_sweeping; }
void DetectionEngine::startUpdateRadio() {}
void DetectionEngine::stopUpdateRadio() {}

// ---- hunt (the watch list is src/detection_watch.cpp, the firmware's own) ----
void DetectionEngine::huntBle(const uint8_t* mac, const char* name, uint8_t rawKind) {
    huntSwapReset(rawKind);
    _huntKind = WatchKind::BLE;
    if (mac) memcpy(_huntMac, mac, 6);
    snprintf(_huntLabel, sizeof(_huntLabel), "%s", name ? name : "");
    _hunt.reset(false, millis());
}
void DetectionEngine::huntWifi(const uint8_t* bssid, const char* ssid) {
    huntSwapReset(0);
    _huntKind = WatchKind::WIFI;
    if (bssid) memcpy(_huntMac, bssid, 6);
    snprintf(_huntLabel, sizeof(_huntLabel), "%s", ssid ? ssid : "");
    _hunt.reset(true, millis());
}
void DetectionEngine::clearHunt() { huntSwapReset(0); _huntKind = WatchKind::NONE; _huntLabel[0] = 0; _hunt.reset(false, millis()); }
// The emulator has no radio, but a test can hand this samples by hand -- the
// hunt screen's CAUGHT state is checked that way (main_sim.cpp, "hunt" --pose 1).
void DetectionEngine::checkHuntBle(const uint8_t* mac, int8_t rssi) {
    if (_huntKind != WatchKind::BLE || memcmp(mac, _huntMac, 6) != 0) return;
    _huntSeenMs = millis(); _huntSeenRssi = rssi;
    _hunt.push(rssi, millis());
    _hunt.update(millis());
}
void DetectionEngine::checkHuntWifi(const uint8_t*, int8_t, uint8_t) {}
// ---- housekeeping the real engine runs from loop() -------------------
void DetectionEngine::processWiFiQ() {}
void DetectionEngine::processDeauthQ() {}
void DetectionEngine::expireStale() {}
void DetectionEngine::hopChannel() {}
void DetectionEngine::decayChannelActivity() {}

// The radios' rest, which the T-Deck build's LoRa duty cycle asks for (and
// the watch's). Nothing here to rest: they report awake.
bool DetectionEngine::restRadios(bool) { return false; }
void DetectionEngine::wakeRadios() {}
bool DetectionEngine::radiosResting() { return false; }

// The watch build's boot report and its count of new Bluetooth arrivals
// (detection.cpp has the real ones; no radios here, so none arrive).
char g_bootRadioLine[192] = "";
uint32_t bleArrivals() { return 0; }
void bleArrivalsRoll(uint32_t) {}
