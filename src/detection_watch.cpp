// SquachWatch-CYD — the engine's side of the watch list, and of the drones.
//
// Apart from detection.cpp so the emulator, which swaps that file for a
// stand-in, runs these as the board does. The list itself is watch_list.cpp.
#include "detection.h"
#include "ignore_list.h"
#include <Arduino.h>
#include <string.h>

// ---- the drones' Remote ID ---------------------------------------------------
DetectionEngine::RidRec& DetectionEngine::ridFor(const uint8_t* mac) {
    uint8_t pick = 0;
    for (uint8_t i = 0; i < RID_N; i++) {
        if (_rid[i].used && memcmp(_rid[i].mac, mac, 6) == 0) { _rid[i].at = millis(); return _rid[i]; }
        // Otherwise an empty place, or the one quiet the longest. The first
        // of two empty ones wins, so a lone drone is always the first record.
        if (_rid[pick].used && (!_rid[i].used || (int32_t)(_rid[i].at - _rid[pick].at) < 0)) pick = i;
    }
    RidRec& r = _rid[pick];
    r.used = false;                 // nobody reads it as the old aircraft meanwhile
    RemoteId::reset(r.info);
    memcpy(r.mac, mac, 6);
    r.at = millis();
    r.used = true;
    return r;
}

void DetectionEngine::mergeRemoteId(const uint8_t* mac, const uint8_t* payload, uint16_t len) {
    RemoteId::Info heard;           // decoded first: an advert that is not a drone's takes no place
    if (mac && payload && RemoteId::merge(payload, len, heard, millis())) mergeRemoteId(mac, heard);
}

void DetectionEngine::mergeRemoteId(const uint8_t* mac, const RemoteId::Info& heard) {
    if (!mac) return;
    RidRec& r = ridFor(mac);
    RemoteId::absorb(r.info, heard);
    r.info.at = r.at;
}

const RemoteId::Info* DetectionEngine::remoteId(const uint8_t* mac) const {
    const RidRec* best = nullptr;
    for (const RidRec& r : _rid) {
        if (!r.used || (mac && memcmp(r.mac, mac, 6) != 0)) continue;
        if (!best || (int32_t)(r.at - best->at) > 0) best = &r;
    }
    return best ? &best->info : nullptr;
}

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
void DetectionEngine::checkWatchWifi(const uint8_t* mac, int8_t rssi, bool own) {
    WatchList::heard(mac, false, rssi, millis(), own);
    if (own && !_watchBle && memcmp(mac, _watchMac, 6) == 0) recordWatchRssi(rssi);
}

// One reading every two seconds, the strongest of them: enough of a trend to
// draw, a minute of it.
void DetectionEngine::recordWatchRssi(int8_t rssi) {
    const uint32_t now = millis();
    if (now - _watchRssiLastMs < WATCH_RSSI_SAMPLE_MS && _watchRssiCount > 0) {
        int8_t& last = _watchRssiHist[(_watchRssiHead + WATCH_RSSI_CAP - 1) % WATCH_RSSI_CAP];
        if (rssi > last) last = rssi;
        return;
    }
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
