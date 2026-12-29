// DSQWatch — a list that turns a page at a press, and moves with a finger.
//
// LOG and SCAN share it. The buttons are the way through that every screen can
// manage: a resistive panel reads a slow drag as a shake and a quick one as
// nothing, so nobody has to drag. A drag still works, by the pixel, and runs on
// a little when it is let go.
//
// Rows are all one height, in sections that each have a heading above them.
// Only arithmetic in here: nothing draws, so test/list_scroll_test.cpp can hold
// it to its word.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>

struct ListScroll {
    static const uint8_t SECS = 28;
    int      rh = 1, hh = 0, body = 1;     // a row, a heading, the window, in pixels
    uint16_t rows = 0;
    uint8_t  secs = 0;                     // headings; 0 is a plain list
    uint16_t at[SECS];                     // the first row under each
    int32_t  top = 0;                      // pixels scrolled off the top

    // ---- where things are ----
    int32_t headY(uint8_t k) const { return (int32_t)at[k] * rh + (int32_t)k * hh; }
    int32_t whole() const { return (int32_t)rows * rh + (int32_t)secs * hh; }
    int32_t most() const { const int32_t m = whole() - body; return m > 0 ? m : 0; }
    // The section holding row i; 0 when there are none.
    uint8_t secOf(uint16_t i) const { uint8_t k = 0; while (k + 1 < secs && at[k + 1] <= i) k++; return k; }
    int32_t rowY(uint16_t i) const { return (int32_t)i * rh + (secs ? (int32_t)(secOf(i) + 1) * hh : 0); }
    // The first row that ends below y (rows when there is none).
    uint16_t firstAt(int32_t y) const {
        uint8_t k = 0;
        while (k + 1 < secs && headY((uint8_t)(k + 1)) <= y) k++;
        const int32_t base = secs ? headY(k) + hh : 0, from = secs ? at[k] : 0;
        const int32_t i = y <= base ? from : from + (y - base) / rh;
        return i > rows ? rows : (uint16_t)i;
    }
    // The row a tap y pixels down the window lands on; -1 on a heading or past the end.
    int rowAt(int y) const {
        if (y < 0 || y >= body) return -1;
        const int32_t c = top + y; const uint16_t i = firstAt(c);
        return i < rows && rowY(i) <= c ? (int)i : -1;
    }
    void clamp() {
        if (top > most()) { top = most(); _vel = 0; }
        if (top < 0)      { top = 0; _vel = 0; }
    }

    // ---- a page at a time ----
    // The page after one that starts at y: whatever was cut off or not there yet
    // comes to the top, with its heading if it is the first under one.
    int32_t pageAfter(int32_t y) const {
        const int32_t end = y + body; uint16_t i = firstAt(end - 1);
        if (i < rows && rowY(i) + rh <= end) i++;
        if (i >= rows) return most();
        int32_t p = rowY(i);
        if (secs && at[secOf(i)] == i) p -= hh;
        if (p <= y) p = y + body;                          // a row taller than the window
        return p < most() ? p : most();
    }
    // How many pages, and which one this is. Remembered until something moves.
    void pages(int& now, int& n) {
        const int32_t sig = rows * 31 + secs * 7 + body;
        if (sig != _pSig || top != _pTop) {
            _pSig = sig; _pTop = top; _pNow = _pN = 1;
            for (int32_t p = 0; p < most() && _pN < 9999; ) { p = pageAfter(p); _pN++; if (p <= top) _pNow = _pN; }
        }
        now = _pNow; n = _pN;
    }
    // +1 the next page, -1 the one before. Round at both ends.
    void page(int dir) {
        _vel = 0; clamp();
        if (dir > 0) { top = top >= most() ? 0 : pageAfter(top); return; }
        if (top <= 0) { top = most(); return; }
        int32_t p = 0, b = 0;                              // the last page that starts above this
        while (p < top) { b = p; p = pageAfter(p); }
        top = b;
    }
    // For keys: the next row that is not all there comes into view.
    void step(int d) {
        _vel = 0; clamp();
        if (d >= 1000)  { top = most(); return; }
        if (d <= -1000) { top = 0; return; }
        for (; d > 0; d--) {
            uint16_t i = firstAt(top + body - 1);
            if (i < rows && rowY(i) + rh <= top + body) i++;
            if (i >= rows) { top = most(); return; }
            top = rowY(i) + rh - body;
            clamp();
        }
        for (; d < 0; d++) {
            uint16_t i = firstAt(top);
            if (i < rows && rowY(i) >= top) { if (!i) { top = 0; return; } i--; }
            int32_t p = rowY(i);
            if (secs && at[secOf(i)] == i) p -= hh;
            top = p; clamp();
        }
    }

    // ---- a finger ----
    bool held() const { return _held; }
    bool moving() const { return _held || _vel != 0; }
    void press(int y, uint32_t now) { _held = true; _vel = 0; _y = (int16_t)y; _n = 0; note(y, now); }
    // The list follows two pixels behind, so a finger that shakes does not.
    void drag(int y, uint32_t now) {
        note(y, now);
        const int d = y - _y;
        if (d > 2)       { top -= d - 2; _y = (int16_t)(y - 2); }
        else if (d < -2) { top -= d + 2; _y = (int16_t)(y + 2); }
        clamp();
    }
    // Let go. The last reading is left out: a resistive panel makes one up as
    // the finger comes away. Anything slow just stops.
    void release(uint32_t now) {
        _held = false; _vel = 0;
        if (_n < 3 || now - _s[(_n - 1) & 7].t > 120) return;
        const uint8_t have = _n < 8 ? _n : 8; const Sample& e = _s[(_n - 2) & 7];
        const Sample* b = &e;
        for (uint8_t k = 3; k <= have; k++) { const Sample& s = _s[(_n - k) & 7]; if (e.t - s.t > 130) break; b = &s; }
        if (e.t == b->t) return;
        int32_t v = -((int32_t)e.y - b->y) * 1000 / (int32_t)(e.t - b->t);
        if (v > 4000) v = 4000;
        if (v < -4000) v = -4000;
        if (v > 150 || v < -150) _vel = v;
        _at = now;
    }
    void drop() { _held = false; _vel = 0; }               // forget the finger
    // Once a frame. The second half of a screen drawn in two sees no time pass.
    void tick(uint32_t now) {
        uint32_t dt = now - _at; _at = now;
        if (_held || !_vel) return;
        if (dt > 100) dt = 100;
        top += _vel * (int32_t)dt / 1000;
        _vel -= _vel * (int32_t)dt / 420;
        if (_vel < 40 && _vel > -40) _vel = 0;
        clamp();
    }

private:
    struct Sample { uint32_t t; int16_t y; };
    void note(int y, uint32_t now) { _s[_n & 7] = Sample{ now, (int16_t)y }; _n = _n < 248 ? _n + 1 : 240; }
    Sample   _s[8];
    uint8_t  _n = 0;
    bool     _held = false;
    int16_t  _y = 0;
    int32_t  _vel = 0;                                     // pixels a second
    uint32_t _at = 0;
    int32_t  _pSig = -1, _pTop = -1;
    int16_t  _pNow = 1, _pN = 1;
};

// One finger on a screen with a list: what it turned out to be, told once.
struct ListTouch {
    enum Ev : uint8_t { NONE, TAP, HOLD, AGAIN };          // AGAIN: still held, four times a second
    int      x = 0, y = 0;                                 // where it went down
    // inList: the press began on the list, so moving it is a drag.
    Ev feed(ListScroll& l, bool inList, int px, int py, bool valid, bool down, bool up, uint32_t now) {
        if (down) {
            // A panel that loses a finger for a frame mid-drag: the same drag.
            const bool same = _moved && now - _end < 150;
            _on = true; _moved = same; _stop = !same && l.moving(); _list = inList; _fired = 0;
            x = px; y = py; _t0 = now;
            l.drop();
            if (_list) l.press(py, now);
        }
        if (valid && _on) {
            const int dx = px - x, dy = py - y;
            if (!_moved && !_fired && (dy > 10 || dy < -10 || dx > 16 || dx < -16)) _moved = true;
            if (_moved) { if (_list) l.drag(py, now); return NONE; }
            if (_stop) return NONE;
            const uint32_t held = now - _t0;
            if (!_fired && held >= 500) { _fired = 1; _rep = now; return HOLD; }
            if (_fired && now - _rep >= 250) { _rep = now; return AGAIN; }
        }
        if (up && _on) {
            _on = false; _end = now;
            if (_moved) { if (_list) l.release(now); return NONE; }
            l.drop();
            // A press that only stopped the list, or already did its work.
            if (_stop || _fired) return NONE;
            return TAP;
        }
        return NONE;
    }
    bool down() const { return _on && !_moved && !_stop; }
    void forget() { _on = _moved = false; }
private:
    bool     _on = false, _moved = false, _stop = false, _list = false;
    uint8_t  _fired = 0;
    uint32_t _t0 = 0, _rep = 0, _end = 0;
};
