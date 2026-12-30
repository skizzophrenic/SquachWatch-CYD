// SquachWatch-CYD: is there a GPS module on one of this board's spare pins?
//
// A plain CYD has no GPS, but its P3 connector brings out GPIO35, and any
// module's TX wired there can be heard. The 3.5" LCDWiki board (E32R35T) has no
// P3: its I2C plug has 3.3V, GND, IO25 and IO32 together, so one cable does,
// and those two are watched as well. So the builds with CYD_GPS_AUTO carry
// the GPS code and keep every GPS row and label hidden until one is
// (gpsHere() below).
//
// The pins are only watched, which costs a digitalRead each a frame. A serial line
// rests high and dips when it talks; an empty pin on these boards rests low.
// Not until it looks like a talker is the serial port opened, because the port
// takes memory for as long as it listens, and on a board starting up that
// broke the largest free piece of memory from 10.7 KB to 8.2 for good
// (measured on a 3.5", 2026-12-30). A board with no module is as it was.
//
// Then it listens, on each pin that looks like one and at each speed modules
// ship with, for two whole sentences with good checksums. A pin that only floats never passes that: the port is
// shut again, and each listen that comes to nothing doubles the wait before
// the next, up to ten minutes. A module plugged in later is found the same way.
//
// The rules are here, with no hardware in them (test/gps_find_test.cpp); the
// port itself is main.cpp's cydGps*.
#pragma once
#include <stdint.h>

#if defined(CYD_GPS_AUTO)
bool gpsHere();                              // main.cpp: one has been heard this boot
#elif defined(CYD_GPS) || defined(TWATCH_S3)
inline bool gpsHere() { return true; }       // a GPS build: its rows are always there
#else
inline bool gpsHere() { return false; }
#endif

struct GpsFind {
    enum class Do : uint8_t { NOTHING, OPEN, CLOSE, FOUND };
    enum class At : uint8_t { WATCHING, LISTENING, HERE };

    static const uint32_t FIRST_MS  = 9000;      // after boot, no listening before the radios have taken their memory
    static const uint32_t LISTEN_MS = 2600;      // a module talks once a second
    static const uint32_t WATCH_MS  = 4000;      // how long the pin is judged over
    static const uint32_t AGAIN_MS  = 30000;     // before the second listen; doubles from there
    static const uint32_t AGAIN_MAX = 600000;
    static const uint8_t  SPEEDS    = 3;
    static const uint8_t  PINS      = 3;         // the most a board has to watch
    static uint32_t speed(uint8_t i) { return i == 0 ? 9600 : i == 1 ? 38400 : 115200; }

    At       at = At::WATCHING;
    uint8_t  tryNo = 0;               // which speed is being listened at
    uint8_t  pin = 0;                 // and on which of the pins
    uint8_t  todo = 0;                // the others that looked like a talker, a bit each
    uint32_t since = 0;               // when this listen, or this spell of watching, began
    uint32_t goodThen = 0;            // good sentences counted when it began
    uint32_t wait = AGAIN_MS, nextAt = FIRST_MS;
    uint16_t highs[PINS] = {}, lows[PINS] = {};

    uint32_t baud() const { return speed(tryNo); }

    // Once a loop. `good`: sentences with a good checksum so far. `high`: the
    // pins, now, a bit each. `mayOpen`: false while there is no memory for the port, or
    // something else needs what there is; a look waits for it.
    Do step(uint32_t now, uint32_t good, uint8_t high, bool mayOpen) {
        switch (at) {
            case At::HERE: return Do::NOTHING;
            case At::LISTENING:
                if (good - goodThen >= 2) { at = At::HERE; return Do::FOUND; }
                if (now - since < LISTEN_MS) return Do::NOTHING;
                if (++tryNo < SPEEDS && mayOpen) { since = now; goodThen = good; return Do::OPEN; }
                if (todo && mayOpen) return listen(now, good);
                tryNo = 0;
                at = At::WATCHING;
                watch(now);
                nextAt = now + wait;
                wait = wait * 2 > AGAIN_MAX ? AGAIN_MAX : wait * 2;
                return Do::CLOSE;
            case At::WATCHING: break;
        }
        for (uint8_t i = 0; i < PINS; i++) { if (high >> i & 1) highs[i]++; else lows[i]++; }
        if (now - since < WATCH_MS) return Do::NOTHING;
        // Resting high, and it dipped: somebody may be talking.
        todo = 0;
        for (uint8_t i = 0; i < PINS; i++) if (lows[i] && highs[i] > lows[i]) todo |= (uint8_t)(1u << i);
        if (todo && (int32_t)(now - nextAt) >= 0 && mayOpen) return listen(now, good);
        watch(now);
        return Do::NOTHING;
    }

private:
    void watch(uint32_t now) {
        since = now;
        for (uint8_t i = 0; i < PINS; i++) highs[i] = lows[i] = 0;
    }
    Do listen(uint32_t now, uint32_t good) {
        for (pin = 0; !(todo >> pin & 1); pin++) { }      // the first still to be tried; todo is never 0 here
        todo &= (uint8_t)~(1u << pin);
        at = At::LISTENING; tryNo = 0; since = now; goodThen = good;
        return Do::OPEN;
    }
};
