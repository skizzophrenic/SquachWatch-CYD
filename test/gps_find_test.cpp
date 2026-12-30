// SquachWatch-CYD: finding a GPS module on a plain CYD's spare pin, include/gps_find.h.
//
// What this guards: a CYD with nothing plugged in must stay a CYD with nothing
// plugged in -- no GPS rows out of an empty pin's noise, and the port not held
// open -- while a module is found at any speed it ships with, whether it was
// there at the start or plugged in later.
#include "gps_find.h"
#include "gnss.h"
#include "test_util.h"
#include <initializer_list>
#include <stdio.h>
#include <string.h>

// A module, or an empty pin, and a board whose loop comes round every 40 ms.
struct Bench {
    GpsFind f;
    uint32_t now = 0, good = 0, opens = 0, closes = 0, openMs = 0;
    uint32_t moduleBaud = 0;      // 0: nothing plugged in
    uint32_t openAt = 0;          // the speed the port is open at, 0 shut
    int      noise = 0;           // an empty pin: 0 rests low, 1 rests high, 2 flickers
    bool     memory = true;
    uint32_t foundAt = 0;
    uint8_t  pin = 0, openPin = 0;      // where the module, or the noise, is; the rest rest low
    uint8_t  alsoFlickers = 0;          // these pins flicker as well, a bit each
    unsigned rnd = 7;
    void run(uint32_t ms) {
        for (const uint32_t end = now + ms; now < end; now += 40) {
            rnd = rnd * 1103515245u + 12345u;
            bool high;
            // A module's burst: the first 300 ms of each second, half of it low.
            const bool burst = now % 1000 < 300;
            if (moduleBaud) high = !burst || (rnd >> 16 & 1);
            else            high = noise == 2 ? (rnd >> 16 & 3) != 0 : noise == 1;
            if (moduleBaud && openAt == moduleBaud && openPin == pin && now % 1000 == 280) good += 5;
            uint8_t pins = (uint8_t)((high ? 1u : 0u) << pin);
            if ((rnd >> 20 & 3) != 0) pins |= alsoFlickers;
            if (openAt) openMs += 40;
            switch (f.step(now, good, pins, memory)) {
                case GpsFind::Do::OPEN:  opens++; openAt = f.baud(); openPin = f.pin; break;
                case GpsFind::Do::CLOSE: closes++; openAt = 0; break;
                case GpsFind::Do::FOUND: foundAt = now; break;
                case GpsFind::Do::NOTHING: break;
            }
        }
    }
};

int main() {
    suite("A module that was there from the start");
    for (uint32_t b : { 9600u, 38400u, 115200u }) {
        Bench t; t.moduleBaud = b; t.run(30000);
        char nm[60]; snprintf(nm, sizeof nm, "found at %u baud", (unsigned)b);
        ck(nm, t.f.at == GpsFind::At::HERE);
        ck("and the port is left open at its speed", t.openAt == b);
        ck("not before the radios are up, and within twenty seconds", t.foundAt >= GpsFind::FIRST_MS && t.foundAt < 20000);
        const uint32_t o = t.opens; t.moduleBaud = 0; t.run(600000);
        ck("unplugged, it is not looked for again this boot", t.f.at == GpsFind::At::HERE && t.opens == o);
    }

    suite("Nothing plugged in");
    for (int n : { 0, 1 }) {
        Bench t; t.noise = n; t.run(3600000);
        ck(n ? "a pin resting high is not a GPS" : "a pin resting low is not a GPS", t.f.at != GpsFind::At::HERE);
        ck("and the port is never opened for it", t.opens == 0 && !t.openAt);
    }
    {
        Bench t; t.noise = 2; t.run(3600000);
        ck("a floating pin that flickers is not a GPS", t.f.at != GpsFind::At::HERE);
        ck("the port is only open while listening", !t.openAt || t.f.at == GpsFind::At::LISTENING);
        ck("and that is under a thirtieth of the hour", t.openMs < 3600000 / 30);
    }

    suite("Plugged in later");
    {
        Bench t; t.noise = 0; t.run(300000);
        const uint32_t was = t.now;
        t.moduleBaud = 9600; t.run(60000);
        ck("found", t.f.at == GpsFind::At::HERE);
        ck("within twenty seconds", t.foundAt - was < 20000);
    }

    suite("More than one pin to watch");
    for (uint8_t p : { (uint8_t)1, (uint8_t)2 }) {
        Bench t; t.pin = p; t.moduleBaud = 9600; t.run(30000);
        ck(p == 1 ? "found on the second pin" : "found on the third", t.f.at == GpsFind::At::HERE && t.openPin == p && t.f.pin == p);
        ck("as quickly", t.foundAt < 20000);
    }
    {
        Bench t; t.pin = 2; t.moduleBaud = 115200; t.alsoFlickers = 3; t.run(60000);
        ck("with the other two flickering: found in the first round", t.f.at == GpsFind::At::HERE && t.openPin == 2 && t.foundAt < 40000);
    }
    {
        Bench t; t.noise = 2; t.alsoFlickers = 6; t.run(3600000);
        ck("three flickering pins are not a GPS", t.f.at != GpsFind::At::HERE);
        ck("and the port is open under a tenth of the hour", t.openMs < 3600000 / 10);
    }

    suite("Memory");
    {
        Bench t; t.moduleBaud = 9600; t.memory = false; t.run(120000);
        ck("no port while there is no memory for one", t.opens == 0);
        t.memory = true; t.run(15000);
        ck("and found once there is", t.f.at == GpsFind::At::HERE);
    }
    {
        Bench t; t.noise = 2;
        while (!t.openAt && t.now < 60000) t.run(40);
        ck("listening", t.openAt == 9600);
        t.memory = false; t.run(20000);
        ck("memory gone in the middle of a look: the port is shut, not opened again", !t.openAt);
    }

    suite("The clock coming round");
    {
        Bench t; t.noise = 2; t.now = 0xFFFFFFFFu - 200000u; t.f.nextAt = t.now + GpsFind::FIRST_MS;
        t.moduleBaud = 38400;
        // now wraps inside run()'s loop: step by hand instead.
        for (int i = 0; i < 30000 && t.f.at != GpsFind::At::HERE; i++) {
            const uint32_t n = t.now + (uint32_t)i * 40u;
            const bool talk = i % 25 < 8;
            if (t.openAt == 38400 && i % 25 == 7) t.good += 5;
            const GpsFind::Do d = t.f.step(n, t.good, !talk || (i & 1), i > 6000);
            if (d == GpsFind::Do::OPEN) t.openAt = t.f.baud();
            if (d == GpsFind::Do::CLOSE) t.openAt = 0;
        }
        ck("found across the 49-day wrap", t.f.at == GpsFind::At::HERE);
    }

    suite("What counts as a sentence");
    Gnss::reset();
    for (const char* p = "\x81\x12$GP\xFF,,*00\r\n$$$*ZZ\r\nGGA\r\n"; *p; p++) Gnss::feed(*p, 1000);
    ck("noise with a dollar in it does not", Gnss::good() == 0);
    for (const char* p = "$GPGGA,,,,,,0,,,,,,,,*66\r\n$GPRMC,,V,,,,,,,,,,N*53\r\n"; *p; p++) Gnss::feed(*p, 2000);
    ck("a module with no sky yet does: it is heard indoors", Gnss::good() == 2);
    return report();
}
