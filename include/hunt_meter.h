#pragma once
// SquachWatch-CYD -- what HUNT makes of a target's signal.
//
// Three small pieces with no radio and no screen in them, so test/hunt_meter_test
// can walk a made-up target past them:
//
//   HuntMeter  every reading in, a steady level out: how strong, which way it
//              is going, whether it is still there, and the last minute.
//   HuntSweep  one slow turn on the spot in, the side it is loudest on out.
//   HuntTuner  which WiFi channel to sit on while a hunt is being watched.
#include <stdint.h>
#include <math.h>

// There is no compass on these boards, but whoever holds one is mostly water
// and stands in the way of half the room: with the board held to the chest, a
// target behind reads several dB weaker than one in front. So: turn round once
// at the pace of a hand on the screen, and the time says which way you faced
// for each reading. The best fit of one hump round the circle is the answer,
// not the single loudest reading, which is mostly luck. And when the hump is
// no bigger than the jumpiness of the readings, there is no answer.
class HuntSweep {
public:
    enum class Result : uint8_t { NONE, FOUND, UNCLEAR, TOO_FEW };
    static const uint8_t  BINS   = 24;
    static const uint32_t MIN_MS = 8000, MAX_MS = 24000;   // one turn
    static const uint8_t  WANT   = 12;                     // readings to aim for
    static const uint8_t  NEED   = 6;                      // ...and to say anything at all

    // `gapMs`: how often the target has been heard. A lone tag speaks every
    // two seconds, so it gets a slower turn than a router.
    void start(uint32_t now, uint32_t gapMs) {
        clear();
        _ms = gapMs * WANT;
        if (_ms < MIN_MS) _ms = MIN_MS;
        if (_ms > MAX_MS) _ms = MAX_MS;
        _t0 = now; _on = true;
    }
    void clear() {
        _on = false; _result = Result::NONE; _n = 0; _sq = 0;
        for (uint8_t i = 0; i < BINS; i++) { _sum[i] = 0; _cnt[i] = 0; }
    }
    bool     on() const { return _on; }
    float    frac(uint32_t now) const { const float f = (float)(uint32_t)(now - _t0) / _ms; return f > 1 ? 1 : f; }
    uint32_t leftMs(uint32_t now) const { const uint32_t e = now - _t0; return e >= _ms ? 0 : _ms - e; }
    Result   result() const { return _result; }
    uint16_t angle() const { return _angle; }      // clockwise from where you started, 0..359
    // The average round one slice of the circle, or 0 for nothing heard there.
    int8_t   bin(uint8_t i) const { return i < BINS && _cnt[i] ? (int8_t)(_sum[i] / _cnt[i]) : 0; }

    void add(int8_t rssi, uint32_t at) {
        const int32_t e = (int32_t)(at - _t0);
        if (!_on || e < 0 || (uint32_t)e >= _ms) return;
        const uint8_t b = (uint8_t)((uint32_t)e * BINS / _ms);
        if (_cnt[b] >= 200) return;
        _sum[b] = (int16_t)(_sum[b] + rssi); _cnt[b]++; _n++;
        _sq += (int32_t)rssi * rssi;
    }

    // True once, when the turn is over.
    bool finish(uint32_t now) {
        if (!_on || (uint32_t)(now - _t0) < _ms) return false;
        _on = false;
        solve();
        return true;
    }

private:
    uint32_t _t0 = 0, _ms = MIN_MS;
    int32_t  _sq = 0;
    int16_t  _sum[BINS] = {};
    uint8_t  _cnt[BINS] = {};
    uint16_t _n = 0, _angle = 0;
    bool     _on = false;
    Result   _result = Result::NONE;

    void solve() {
        _result = Result::TOO_FEW;
        // A third of the circle unheard is a third of it unknown.
        uint8_t gap = 0, most = 0;
        for (uint8_t i = 0; i < 2 * BINS; i++) {
            if (_cnt[i % BINS]) gap = 0;
            else if (++gap > most) most = gap;
        }
        if (_n < NEED || most > BINS / 3) return;
        // Least squares: v = m + a cos + b sin.
        float M[3][4] = {};
        for (uint8_t i = 0; i < BINS; i++) {
            if (!_cnt[i]) continue;
            const float th = (i + 0.5f) * 6.2831853f / BINS, r[3] = { 1.0f, cosf(th), sinf(th) };
            for (uint8_t j = 0; j < 3; j++) {
                for (uint8_t k = 0; k < 3; k++) M[j][k] += _cnt[i] * r[j] * r[k];
                M[j][3] += _sum[i] * r[j];
            }
        }
        const float y[3] = { M[0][3], M[1][3], M[2][3] };
        for (uint8_t j = 0; j < 3; j++) {
            if (fabsf(M[j][j]) < 0.05f) return;
            for (uint8_t i = 0; i < 3; i++) {
                if (i == j) continue;
                const float k = M[i][j] / M[j][j];
                for (uint8_t c = j; c < 4; c++) M[i][c] -= k * M[j][c];
            }
        }
        const float m = M[0][3] / M[0][0], a = M[1][3] / M[1][1], b = M[2][3] / M[2][2];
        const float amp = sqrtf(a * a + b * b);
        // What the hump leaves unexplained is the jumpiness.
        float left = (float)_sq - (m * y[0] + a * y[1] + b * y[2]);
        if (left < 0) left = 0;
        const float jump = sqrtf(left / (_n > 3 ? _n - 3 : 1));
        if (amp < 2.0f || amp < 2.4f * jump * sqrtf(2.0f / _n)) { _result = Result::UNCLEAR; return; }
        float d = atan2f(b, a) * 57.29578f;
        if (d < 0) d += 360;
        _angle = (uint16_t)d % 360;
        _result = Result::FOUND;
    }
};

class HuntMeter {
public:
    enum class State : uint8_t { WAITING, LIVE, QUIET, LOST };
    enum class Trend : uint8_t { NONE, WARMER, COLDER, STEADY };

    static const uint8_t  HIST       = 60;      // one a second, the last minute
    static const uint32_t QUIET_MS   = 7000;    // a lone tag advertises every two seconds: three missed
    static const uint32_t LOST_MS    = 30000;
    static const uint8_t  STEP_MS_4  = 250;     // the trend's own steps, four a second
    static const uint8_t  TREND_BACK = 15;      // ...the last second against three seconds before it
    // Arm's length. A tag's transmitter is a good deal weaker than a router's:
    // two of these boards read about -48 at a metre, a router about -38.
    static const int8_t   CAUGHT_BLE = -48, CAUGHT_WIFI = -38;

    void reset(bool wifi, uint32_t now) {
        _tail = _head;                          // the radio side owns _head
        _wifi = wifi; _any = false; _caught = false;
        _level16 = 0; _reads = 0; _lastMs = 0; _trend = Trend::NONE;
        _stepAt = _secAt = now; _stepN = _histN = 0;
        _gap = 1000; _keepAt = 0; _firstMs = 0; _cold = 0; _turns = 0; _turnAt = 0;
        _sweep.clear();
    }

    // ---- TURN --------------------------------------------------------------
    static const uint32_t ARROW_MS = 7000;      // how long an answer stays up
    void startTurn(uint32_t now) {
        _turnAt = now;
        // Nothing to hear is nothing to turn for: say so now, not in half a minute.
        if (state(now) != State::LIVE) { _sweep.clear(); _noTurn = true; return; }
        _noTurn = false;
        _sweep.start(now, _gap);
    }
    void stopTurn() { _sweep.clear(); _noTurn = false; }
    bool turning() const { return _sweep.on(); }
    // The answer, while it is still worth showing.
    HuntSweep::Result turnResult(uint32_t now) const {
        if (_sweep.on() || (uint32_t)(now - _turnAt) > ARROW_MS) return HuntSweep::Result::NONE;
        return _noTurn ? HuntSweep::Result::TOO_FEW : _sweep.result();
    }
    const HuntSweep& sweep() const { return _sweep; }

    // ---- the story of the hunt, for its ending -----------------------------
    void again(uint32_t now) { if (_any) { _firstMs = now; _cold = level(); } _turns = 0; }
    uint32_t huntedMs(uint32_t now) const { return _any ? now - _firstMs : 0; }
    int8_t   coldest() const { return _cold; }      // the weakest it has been since the start
    uint8_t  turns() const { return _turns; }
    // How long ago the best of the last heard minute was. It holds on to that
    // after the target goes: it is where to walk back to.
    uint32_t bestAgoMs(uint32_t now) const { return _keepAt ? now - _keepAt : 0; }
    bool     wifi() const { return _wifi; }

    // The radio side: Bluetooth's comes from another task. Only the ring is
    // touched here; everything else belongs to update().
    void push(int8_t rssi, uint32_t now) {
        const uint8_t h = _head, n = (uint8_t)((h + 1) % CAP);
        if (n == _tail) return;                 // full: the screen is behind, and has plenty
        _q[h].rssi = rssi; _q[h].at = now;
        _head = n;
    }

    // The screen side, as often as it likes.
    void update(uint32_t now) {
        while (_tail != _head) {
            const Read r = _q[_tail];
            _tail = (uint8_t)((_tail + 1) % CAP);
            take(r.rssi, r.at);
        }
        if ((uint32_t)(now - _stepAt) > 4000) _stepAt = now - 4000;   // back from another screen
        while ((uint32_t)(now - _stepAt) >= STEP_MS_4) {
            _stepAt += STEP_MS_4;
            if (state(now) == State::LIVE) {
                if (_stepN < TREND_BACK + 1) _step[_stepN++] = level();
                else { for (uint8_t i = 0; i < TREND_BACK; i++) _step[i] = _step[i + 1]; _step[TREND_BACK] = level(); }
                findTrend();
            } else { _stepN = 0; _trend = Trend::NONE; }
        }
        if (_sweep.finish(now)) {
            _turnAt = now;
            if (_turns < 99) _turns++;
            _stepN = 0; _trend = Trend::NONE;   // the turn's ups and downs were not walking
        }
        if ((uint32_t)(now - _secAt) > HIST * 1000UL) { _secAt = now; _histN = 0; }
        while (_any && (uint32_t)(now - _secAt) >= 1000) {
            _secAt += 1000;
            const int8_t v = state(now) == State::LIVE ? level() : 0;
            if (_histN < HIST) _hist[_histN++] = v;
            else { for (uint8_t i = 0; i + 1 < HIST; i++) _hist[i] = _hist[i + 1]; _hist[HIST - 1] = v; }
            if (v) {
                if (v < _cold) _cold = v;
                const int i = bestIdx();
                _keepAt = _secAt - (uint32_t)(_histN - 1 - i) * 1000;
                if (!_keepAt) _keepAt = 1;
            }
        }
        // Two readings at least, so one lucky bounce is not a catch; and it
        // has to fall well back before it can be caught again.
        const int8_t at = _wifi ? CAUGHT_WIFI : CAUGHT_BLE;
        if (state(now) != State::LIVE || level() < at - 8) _caught = false;
        else if (_reads >= 2 && level() >= at) _caught = true;
    }

    State state(uint32_t now) const {
        if (!_any) return State::WAITING;
        const uint32_t q = quietMs(now);
        return q < QUIET_MS ? State::LIVE : q < LOST_MS ? State::QUIET : State::LOST;
    }
    uint32_t quietMs(uint32_t now) const {
        const int32_t d = (int32_t)(now - _lastMs);
        return _any && d > 0 ? (uint32_t)d : 0;
    }
    int8_t  level() const { return (int8_t)((_level16 - 8) / 16); }     // dBm, rounded
    Trend   trend() const { return _trend; }
    bool    caught() const { return _caught; }
    uint8_t histCount() const { return _histN; }
    int8_t  histAt(uint8_t i) const { return i < _histN ? _hist[i] : 0; }   // oldest first; 0 = not heard
    // The strongest of the last minute: where to walk back to. 0 = none yet.
    int8_t best() const { const int i = bestIdx(); return i < 0 ? 0 : _hist[i]; }
    // Which second of the chart that was, the latest if there are several; -1 for none.
    int    bestIdx() const {
        int b = -1;
        for (uint8_t i = 0; i < _histN; i++) if (_hist[i] && (b < 0 || _hist[i] >= _hist[b])) b = i;
        return b;
    }

private:
    struct Read { uint32_t at; int8_t rssi; };
    static const uint8_t CAP = 16;
    Read             _q[CAP] = {};
    volatile uint8_t _head = 0, _tail = 0;
    bool     _wifi = false, _any = false, _caught = false;
    int16_t  _level16 = 0;                      // dBm * 16
    uint8_t  _reads = 0;
    uint32_t _lastMs = 0, _stepAt = 0, _secAt = 0;
    Trend    _trend = Trend::NONE;
    uint8_t  _stepN = 0, _histN = 0;
    int8_t   _step[TREND_BACK + 1] = {};           // oldest first
    int8_t   _hist[HIST] = {};
    HuntSweep _sweep;
    bool     _noTurn = false;
    uint8_t  _turns = 0;
    int8_t   _cold = 0;
    uint16_t _gap = 1000;                       // how often it is heard, smoothed
    uint32_t _turnAt = 0, _firstMs = 0, _keepAt = 0;

    // A reading jumps about by 6 dB standing still. Each one moves the level
    // part of the way, further when they come seldom: about a second to
    // follow a real change either way.
    void take(int8_t rssi, uint32_t at) {
        if (rssi >= 0) return;                  // no such reading
        const uint32_t gap = _any ? (uint32_t)(at - _lastMs) : 0;
        if (!_any || gap >= QUIET_MS) {         // first, or back from quiet: start from here
            if (!_any) { _secAt = at; _histN = 0; _firstMs = at; _cold = rssi; }
            _level16 = (int16_t)(rssi * 16); _reads = 0; _stepN = 0; _trend = Trend::NONE;
        } else {
            int32_t a = (int32_t)(gap * 256 / (gap + 900));
            if (a < 38) a = 38;                 // 0.15
            if (a > 154) a = 154;               // 0.60
            _level16 = (int16_t)(_level16 + ((rssi * 16 - _level16) * a) / 256);
        }
        if (_any && gap && gap < QUIET_MS) _gap = (uint16_t)((_gap * 3UL + gap) / 4);
        _sweep.add(rssi, at);
        _any = true; _lastMs = at;
        if (_reads < 255) _reads++;
    }

    void findTrend() {
        if (_stepN < 8) return;                 // two seconds of it, before saying anything
        // A second's worth at each end, not one step: standing still, the
        // level alone still wanders enough to look like walking.
        int d = 0;
        for (uint8_t i = 0; i < 4; i++) d += (int)_step[_stepN - 1 - i] - (int)_step[i];
        d /= 4;
        // Four to start saying it, two to keep saying it: no flicker.
        const bool w = _trend == Trend::WARMER, c = _trend == Trend::COLDER;
        _trend = d >= (w ? 2 : 4) ? Trend::WARMER : d <= (c ? -2 : -4) ? Trend::COLDER : Trend::STEADY;
    }
};

// A sweep of the band hears one access point for a fraction of a second in
// every four. While somebody is walking with the gauge, sit on the target's
// channel and take quick looks at the others in between, so the rest of the
// band is still visited. Silent for a few seconds and the plain sweep is back,
// which is also how a target that changed channel is found.
class HuntTuner {
public:
    static const uint16_t HOME_MS = 1300, AWAY_MS = 130;
    static const uint32_t LOSE_MS = 6000;

    void reset(uint8_t ch = 0, uint32_t now = 0) { _home = ch; _heard = now; _level = -100; _on = false; }
    uint8_t home() const { return _home; }

    // The target was heard. False: on a neighbouring channel, where it reads
    // weaker than it is, so the gauge should not have it.
    bool heard(uint8_t ch, int8_t rssi, uint32_t now) {
        if (!ch) return true;
        if (!_home || (ch != _home && rssi > _level + 6)) { _home = ch; _level = rssi; _heard = now; return true; }
        if (ch != _home) return false;
        _level = (int8_t)((_level * 3 + rssi) / 4);
        _heard = now;
        return true;
    }

    // Somebody was heard talking TO it here: the channel, but not its strength.
    void spokenTo(uint8_t ch, uint32_t now) {
        if (!ch) return;
        if (!_home) { _home = ch; _level = -100; }
        if (ch == _home) _heard = now;
    }

    // Where to go next and for how long. False: no channel to hold, sweep.
    bool next(uint32_t now, uint8_t& ch, uint16_t& ms) {
        if (!_home) return false;
        if ((uint32_t)(now - _heard) > LOSE_MS) { _home = 0; _on = false; return false; }
        _on = !_on;
        if (_on) { ch = _home; ms = HOME_MS; return true; }
        _away = (uint8_t)(_away % 13 + 1);
        if (_away == _home) _away = (uint8_t)(_away % 13 + 1);
        ch = _away; ms = AWAY_MS;
        return true;
    }

private:
    uint8_t  _home = 0, _away = 0;
    int8_t   _level = -100;
    bool     _on = false;
    uint32_t _heard = 0;
};
