// SquachWatch-CYD — the engine's side of the watch list.
//
// Apart from detection.cpp so the emulator, which swaps that file for a
// stand-in, runs these as the board does. The list itself is watch_list.cpp.
#include "detection.h"
#include "ignore_list.h"
#include <Arduino.h>

bool DetectionEngine::watchBle(const uint8_t* mac, const char* name, DetectionType t) {
    return WatchList::add(mac, true, (name && name[0]) ? name : "Unnamed device", t, millis()) >= 0;
}
bool DetectionEngine::watchWifi(const uint8_t* bssid, const char* ssid, DetectionType t) {
    return WatchList::add(bssid, false, (ssid && ssid[0]) ? ssid : "(hidden)", t, millis()) >= 0;
}
void DetectionEngine::unwatch(const uint8_t* mac, bool ble) { WatchList::remove(mac, ble); }
void DetectionEngine::clearWatch() { WatchList::clear(); }

// The signal history belongs to one device at a time.
void DetectionEngine::watchLookAt(uint8_t i) {
    const uint8_t* m = WatchList::mac(i);
    if (!m) return;
    if (_watchBle == WatchList::ble(i) && memcmp(_watchMac, m, 6) == 0) return;
    _watchRssiHead = _watchRssiCount = 0;
    _watchRssiLastMs = 0;
    memcpy(_watchMac, m, 6);
    _watchBle = WatchList::ble(i);
    if (WatchList::rssi(i)) recordWatchRssi(WatchList::rssi(i));
}

WatchList::Event DetectionEngine::watchEvent() {
    uint8_t i = 0;
    const WatchList::Event e = WatchList::take(i, millis());
    if (e != WatchList::Event::NONE) watchLookAt(i);
    return e;
}

void DetectionEngine::forceWatchHit(const uint8_t* mac, bool ble, int8_t rssi) {
    const int i = WatchList::find(mac, ble);
    if (i >= 0) WatchList::force((uint8_t)i, rssi, millis());
}

void DetectionEngine::checkWatchBle(const uint8_t* mac, int8_t rssi) {
    WatchList::heard(mac, true, rssi, millis());
    if (_watchBle && memcmp(mac, _watchMac, 6) == 0) recordWatchRssi(rssi);
}
void DetectionEngine::checkWatchWifi(const uint8_t* mac, int8_t rssi) {
    WatchList::heard(mac, false, rssi, millis());
    if (!_watchBle && memcmp(mac, _watchMac, 6) == 0) recordWatchRssi(rssi);
}

// One reading every two seconds: enough of a trend to draw, a minute of it.
void DetectionEngine::recordWatchRssi(int8_t rssi) {
    const uint32_t now = millis();
    if (now - _watchRssiLastMs < WATCH_RSSI_SAMPLE_MS && _watchRssiCount > 0) return;
    _watchRssiLastMs = now;
    _watchRssiHist[_watchRssiHead] = rssi;
    _watchRssiHead = (uint8_t)((_watchRssiHead + 1) % WATCH_RSSI_CAP);
    if (_watchRssiCount < WATCH_RSSI_CAP) _watchRssiCount++;
}
int8_t DetectionEngine::watchRssiAt(uint8_t idx) const {
    if (idx >= _watchRssiCount) return 0;
    // Oldest first: slot 0 until the ring wraps, then the one written next.
    const uint8_t start = (_watchRssiCount < WATCH_RSSI_CAP) ? 0 : _watchRssiHead;
    return _watchRssiHist[(start + idx) % WATCH_RSSI_CAP];
}

void DetectionEngine::noteMoved(const uint8_t* from, const uint8_t* to) {
    const uint8_t next = (uint8_t)((_movedHead + 1) % 4);
    if (next == _movedTail) return;
    memcpy(_moved[_movedHead].from, from, 6);
    memcpy(_moved[_movedHead].to, to, 6);
    _movedHead = next;
}

// An old row that is news again: it came back, or the board is surer of it.
void DetectionEngine::announce(Detection& row) {
    row.firstSeen = millis();
    _latest = &row;
    _latestNew = false;
    _latestSeq = _latestSeq + 1;
}
