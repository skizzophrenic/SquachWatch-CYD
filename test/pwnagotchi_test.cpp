// The pwnagotchi beacon parser.
//
// A pwnagotchi announces itself to other pwnagotchis by putting a JSON
// blob in elements numbered 222 of its own beacon frames, cut at every 255th
// byte. It carries the unit's name, identity, face, settings, uptime and
// handshake count.
//
// The parser runs inside the promiscuous WiFi callback, on every beacon in
// the air, against a buffer an unknown stranger composed. So the cases
// worth writing down are not really "does it find the name" -- they are
// the refusals: a frame that is nearly right, a name that never closes its
// quote, a length that lies, bytes that are not text.
#include "signatures.h"
#include "say_hi.h"
#include "test_util.h"
#include <cstring>
#include <cstdio>

// A beacon is a 24-byte header then 12 bytes of fixed parameters, so the
// information elements -- and anything a pwnagotchi added -- start at 36.
// Everything before that is filled with a recognisable pattern rather than
// left uninitialised.
static uint8_t f[1600];

static uint32_t raw(const char* body, size_t n) {
    memset(f, 0xAA, sizeof(f));
    if (36 + n > sizeof(f)) { fprintf(stderr, "test frame too big\n"); return 0; }
    memcpy(f + 36, body, n);
    return (uint32_t)(36 + n);
}
// The blob as pwngrid sends it: elements of 255 until the last.
static uint32_t build(const char* body, size_t n) {
    char b[1500]; size_t o = 0;
    for (size_t i = 0; i < n || !i; i += 255) {
        const size_t k = n - i < 255 ? n - i : 255;
        b[o++] = (char)222; b[o++] = (char)k;
        memcpy(b + o, body + i, k); o += k;
        if (k < 255) break;
    }
    return raw(b, o);
}

// Length from the literal, not from strlen. A real information element
// starts with a tag and a length byte, and a length byte of 0x00 is
// perfectly legal -- measuring these frames with strlen truncates every
// case with a binary prefix to nothing, which is a good way to write a
// test suite that passes while testing an empty buffer.
#define BEACON(lit) build(lit, sizeof(lit) - 1)
#define RAW(lit)    raw(lit, sizeof(lit) - 1)

// The shape and the length of a real one: every key pwngrid sends, in the
// alphabetical order it sends them, which puts the handshake count past the
// 600th byte of the frame. A short one here is how a parser that stopped at
// 512 passed this test for months and never saw a pwnagotchi.
#define IDENTITY "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90"
#define REAL \
    "{\"epoch\":41,\"face\":\"(\xe2\x97\x95\xe2\x80\xbf\xe2\x80\xbf\xe2\x97\x95)\",\"grid_version\":\"1.10.3\"," \
    "\"identity\":\"" IDENTITY "\"," \
    "\"name\":\"pwnimus\",\"policy\":{\"advertise\":true,\"ap_ttl\":120,\"associate\":true," \
    "\"bored_num_epochs\":15,\"channels\":[],\"deauth\":true,\"excited_num_epochs\":10," \
    "\"hop_recon_time\":10,\"idle_num_epochs\":50,\"max_inactive_scale\":2,\"max_interactions\":3," \
    "\"max_misses_for_recon\":5,\"min_recon_time\":5,\"min_rssi\":-200,\"recon_inactive_multiplier\":2," \
    "\"recon_time\":30,\"sad_num_epochs\":25,\"sta_ttl\":300},\"pwnd_run\":2," \
    "\"pwnd_tot\":137,\"session_id\":\"a2:00:64:e6:0b:8b\",\"timestamp\":1700000000,\"uptime\":90210," \
    "\"version\":\"1.5.5\"}"

int main() {
    PwnHeard h;
    char* const name = h.name;
    uint32_t len;

    suite("A real advertisement");

    len = BEACON(REAL);
    name[0] = '\0';
    ck("matches", pwnagotchiRead(f, len, h));
    ck("and reads the name back", strcmp(name, "pwnimus") == 0);
    ck("its handshake count is past byte 512, as in a real one", len > 640 && !memmem(f, 512, "pwnd_tot", 8));
    ck("and the face it was making", h.face == SayHi::faceKey("(\xe2\x97\x95\xe2\x80\xbf\xe2\x80\xbf\xe2\x97\x95)") &&
       !strcmp(SayHi::face(h.face).word, "AWAKE"));
    // They all beacon from de:ad:be:ef:de:ad, so two in a room were one row.
    ck("its address comes from its identity", h.mac[0] == 0xa2 && h.mac[1] == 0xb2 && h.mac[5] == 0xf6);

    // The Tab5's radio chip passes on the first 600 bytes and no more.
    ck("the settings will do where the count is cut off", pwnagotchiRead(f, 600, h) && !strcmp(name, "pwnimus"));

    // An ordinary network name first, as an access point would send.
    {
        char b[1500]; const uint32_t n = len - 36;
        memcpy(b, "\x00\x04" "Cafe", 6); memcpy(b + 6, f + 36, n);
        const uint32_t l2 = raw(b, n + 6);
        ck("elements ahead of it are stepped over", pwnagotchiRead(f, l2, h) && !strcmp(name, "pwnimus"));
    }

    suite("Both keys are required");

    // The handshake counter is what makes this a pwnagotchi rather than
    // any other device that happens to put JSON in a beacon.
    len = BEACON("{\"name\":\"pwnimus\",\"uptime\":5}");
    name[0] = '\0';
    ck("a name without pwnd_tot does not match", !pwnagotchiRead(f, len, h));
    ck("...and leaves the buffer alone", name[0] == '\0');

    len = BEACON("{\"pwnd_tot\":137,\"uptime\":5}");
    ck("pwnd_tot without a name does not match", !pwnagotchiRead(f, len, h));

    // An ordinary AP beacon -- the overwhelming majority of what this runs
    // on. Note the leading 0x00: that is the SSID element's tag, and it is
    // why these frames cannot be measured with strlen.
    len = RAW("\x00\x08" "HomeWiFi" "\x01\x04\x82\x84\x8b\x96");
    ck("an ordinary AP beacon does not match", !pwnagotchiRead(f, len, h));

    len = RAW("\x00\x20" "{\"name\":\"x\",\"pwnd_tot\":1,\"a\":12}");
    ck("nor does a network named like one", !pwnagotchiRead(f, len, h));

    suite("Layout is not assumed");

    len = BEACON("{ \"pwnd_tot\" : 3 , \"name\" : \"spaced\" }");
    name[0] = '\0';
    ck("whitespace around the colon is fine", pwnagotchiRead(f, len, h));
    ck("name still read", strcmp(name, "spaced") == 0);

    // Key order varies between pwnagotchi versions.
    len = BEACON("{\"name\":\"first\",\"pwnd_tot\":9}");
    name[0] = '\0';
    ck("name before pwnd_tot is fine", pwnagotchiRead(f, len, h));
    ck("name still read", strcmp(name, "first") == 0);

    suite("Malformed input, which is the point");

    len = BEACON("{\"pwnd_tot\":1,\"name\":\"unterminated");
    name[0] = '\0';
    ck("an unterminated name stays inside the buffer",
       !pwnagotchiRead(f, len, h) || strlen(name) < sizeof(h.name));

    len = BEACON("{\"pwnd_tot\":1,\"name\":\"\"}");
    ck("an empty name is not a match", !pwnagotchiRead(f, len, h));

    // A control character in a string the LOG renders would be somebody
    // else deciding what our screen does.
    len = BEACON("{\"pwnd_tot\":1,\"name\":\"ev\x01il\"}");
    ck("a control character rejects the name",
       !pwnagotchiRead(f, len, h));

    // Longer than the field: truncate, never overflow.
    len = BEACON("{\"pwnd_tot\":1,\"name\":"
                 "\"012345678901234567890123456789012345678901234567890\"}");
    name[0] = '\0';
    ck("an over-long name still matches", pwnagotchiRead(f, len, h));
    ck("...truncated to the buffer", strlen(name) == sizeof(h.name) - 1);

    suite("Lengths and pointers");

    len = BEACON(REAL);
    ck("a length shorter than the header is safe",
       !pwnagotchiRead(f, 20, h));
    ck("a length of exactly the element offset is safe",
       !pwnagotchiRead(f, 36, h));
    // sig_len comes from the driver and is not trusted as an upper bound;
    // the parser caps its own scan. Running clean under a sanitiser is the
    // real assertion here -- the return value is not the interesting part.
    (void)pwnagotchiRead(f, 100000, h);
    ck("an absurd length does not walk off the buffer", true);
    ck("a null frame is safe", !pwnagotchiRead(nullptr, len, h));

    return report();
}
