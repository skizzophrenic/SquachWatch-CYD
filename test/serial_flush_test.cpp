// serialFlush() must come back whatever is at the other end of the USB port.
// 2026-12-29: both S3 boards stood still in setup() for as long as nobody
// opened the port again, because the library's flush() has no time limit.
#include "serial_flush.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); fails++; } } while (0)

struct Gone    { int availableForWrite() { return 100; } };                              // read once, then closed
struct Full    { int availableForWrite() { return 0; } };
struct Empty   { int asked = 0; int availableForWrite() { asked++; return 256; } };
struct Reader  { int room = 0; int availableForWrite() { return room = room + 8 > 256 ? 256 : room + 8; } };
struct Leaves  { int room = 0; int availableForWrite() { return room < 120 ? room += 8 : room; } };   // closed half way
struct Chatter { int n = 0; int availableForWrite() { return ++n & 1 ? 40 : 90; } };       // another task keeps filling it

template <class P> static uint32_t took(P& p) { const uint32_t t = millis(); flushWhileRead(p); return millis() - t; }

int main() {
    Gone g; Full f; Empty e; Reader r; Leaves l; Chatter c;
    CHECK(took(g) < 200); CHECK(took(f) < 200);
    CHECK(took(e) < 20); CHECK(e.asked == 1);
    took(r); CHECK(r.room == 256);              // somebody is reading: all of it goes
    CHECK(took(l) < 400); CHECK(l.room == 120);
    CHECK(took(c) < 1300);
    // And nothing goes round it.
    for (const char* dir : { "../src", "../include" })
        for (const auto& q : std::filesystem::directory_iterator(dir)) {
            const std::string name = q.path().filename().string();
            if (name == "serial_flush.h" || name == "serial_drain.h" || !q.is_regular_file()) continue;   // the two that know when it is safe
            std::ifstream in(q.path(), std::ios::binary); std::string s;
            while (std::getline(in, s)) {
                const size_t at = s.find("Serial.flush()"), note = s.find("//");
                if (at != std::string::npos && at < note) { printf("%s: a bare Serial.flush(): use serialFlush()\n", name.c_str()); fails++; }
            }
        }
    printf("serial_flush_test: %s\n", fails ? "FAILED" : "ok");
    return fails ? 1 : 0;
}
