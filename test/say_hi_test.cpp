// SAY HI's beacon, held to the rules of the thing that has to accept it:
// pwngrid, which every Pwnagotchi runs (evilsocket/pwngrid, wifi/ and mesh/).
//   - its filter: a beacon, from de:ad:be:ef:de:ad
//   - the elements numbered 222, joined, are one JSON object
//   - "identity" is 64 hex digits
// And to our own: the message as typed, nothing a Pwnagotchi would be counted
// by, a minute and no more, and never the same sender twice.
#include "say_hi.h"
#include "signatures.h"
#include "test_util.h"
#include <Arduino.h>
#include <cstring>
#include <string>

static std::string blob(const uint8_t* f, uint16_t n) {
    std::string s; uint32_t p = 36;
    while (p + 2 <= n) { if (f[p] != 222 || p + 2u + f[p + 1] > n) return ""; s.append((const char*)f + p + 2, f[p + 1]); p += 2u + f[p + 1]; }
    return p == n ? s : "";
}
// Enough of a JSON reader to know a broken one: strings, numbers, one level.
static bool wellFormed(const std::string& s) {
    size_t i = 0;
    const auto str = [&]() { if (i >= s.size() || s[i] != '"') return false; for (i++; i < s.size() && s[i] != '"'; i++) { if ((uint8_t)s[i] < 0x20) return false; if (s[i] == '\\') i++; } return i++ < s.size(); };
    if (s.empty() || s[i++] != '{') return false;
    for (;;) {
        if (!str() || i >= s.size() || s[i++] != ':') return false;
        if (i < s.size() && s[i] == '"') { if (!str()) return false; }
        else { const size_t a = i; while (i < s.size() && s[i] >= '0' && s[i] <= '9') i++; if (i == a) return false; }
        if (i >= s.size()) return false;
        if (s[i] == '}') return i + 1 == s.size();
        if (s[i++] != ',') return false;
    }
}
static std::string value(const std::string& s, const char* key) {
    const std::string k = std::string("\"") + key + "\":\"";
    size_t a = s.find(k); if (a == std::string::npos) return "";
    std::string v;
    for (a += k.size(); a < s.size() && s[a] != '"'; a++) { if (s[a] == '\\') a++; v += s[a]; }
    return v;
}

int main() {
    uint8_t f[SayHi::FRAME_MAX], id[32], from[6] = { 0x02, 1, 2, 3, 4, 5 };
    for (int i = 0; i < 32; i++) id[i] = (uint8_t)(i * 37 + 5);

    suite("What pwngrid asks of a beacon");
    uint16_t n = SayHi::build(f, sizeof f, "BIGFOOT WAS HERE", id, from, 12);
    static const uint8_t DEAD[6] = { 0xde, 0xad, 0xbe, 0xef, 0xde, 0xad }, ALL[6] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    ck("it fits", n > 38 && n <= SayHi::FRAME_MAX);
    ck("a beacon", f[0] == 0x80 && f[1] == 0);
    ck("to everyone", !memcmp(f + 4, ALL, 6));
    ck("from the address they all use", !memcmp(f + 10, DEAD, 6));
    ck("with the sender's own after it", !memcmp(f + 16, from, 6));
    std::string s = blob(f, n);
    ck("the elements add up to the frame", !s.empty());
    ck("one JSON object", wellFormed(s));
    const std::string who = value(s, "identity");
    ck("an identity of 64 hex digits", who.size() == 64 && who.find_first_not_of("0123456789abcdef") == std::string::npos);
    ck("the message is the name", value(s, "name") == "BIGFOOT WAS HERE");

    suite("What it must not be");
    PwnHeard h;
    ck("another SquachWatch does not take it for one of them", !pwnagotchiRead(f, n, h));
    ck("no handshake count, no settings", s.find("pwnd_") == std::string::npos && s.find("policy") == std::string::npos);

    suite("Anything that can be typed");
    n = SayHi::build(f, sizeof f, "\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"", id, from, 65535);
    s = blob(f, n);
    ck("quotes and slashes, all 24 of them, are still JSON", n && wellFormed(s));
    ck("...and come back as typed", value(s, "name") == "\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"");
    ck("too small a buffer is no frame", SayHi::build(f, 100, "HI", id, from, 1) == 0);
    for (uint8_t i = 0; i < SayHi::LINES; i++)
        ck(SayHi::line(i), strlen(SayHi::line(i)) <= 18 && SayHi::build(f, sizeof f, SayHi::line(i), id, from, 1));

    suite("A minute, and then quiet");
    const uint8_t mac[6] = { 2, 9, 9, 9, 9, 9 }, other[6] = { 2, 8, 8, 8, 8, 8 };
    SayHi::target(mac, "pwnimus");
    ck("nothing goes out unasked", !SayHi::sending(1000) && !SayHi::due(f, sizeof f, 1000));
    ck("spaces are not a message", !SayHi::start("   ", 1000) && !SayHi::due(f, sizeof f, 1000));
    ck("a message starts", SayHi::start("  HI THERE  ", 1000) && !strcmp(SayHi::text(), "HI THERE"));
    ck("the first is due at once", SayHi::due(f, sizeof f, 1000) > 0);
    ck("one that could not go is still due", SayHi::due(f, sizeof f, 1001) > 0);
    SayHi::sent(1001);
    ck("then not before its time", !SayHi::due(f, sizeof f, 1001 + SayHi::EVERY_MS - 1) && SayHi::due(f, sizeof f, 1001 + SayHi::EVERY_MS));
    ck("still going at 59 s", SayHi::sending(60000) && SayHi::secondsLeft(60000) == 1);
    ck("over at 60", !SayHi::sending(61000) && !SayHi::due(f, sizeof f, 61000) && !SayHi::sending(61500));
    SayHi::start("ONE", 70000); SayHi::due(f, sizeof f, 70000); const std::string a = value(blob(f, SayHi::due(f, sizeof f, 70000)), "identity");
    SayHi::stop();
    ck("STOP stops it", !SayHi::sending(70001) && !SayHi::due(f, sizeof f, 70500));
    SayHi::start("TWO", 80000); const std::string b = value(blob(f, SayHi::due(f, sizeof f, 80000)), "identity");
    ck("a new sender every time", a.size() == 64 && b.size() == 64 && a != b);
    ck("across the clock's wrap", SayHi::start("WRAP", 0xFFFFF000u) && SayHi::sending(0x100u) && !SayHi::sending(0xFFFFF000u + SayHi::SEND_MS));

    suite("Its face");
    SayHi::target(mac, "");
    ck("one with no name still has something to be called", SayHi::who()[0]);
    ck("not heard yet", !SayHi::heardAt() && !SayHi::theirFace());
    SayHi::heard(other, SayHi::faceKey("(-__-)"));
    ck("another one's face is not its face", !SayHi::heardAt());
    SayHi::heard(mac, SayHi::faceKey("(-__-)"));
    ck("its own is", SayHi::heardAt() && !strcmp(SayHi::face(SayHi::theirFace()).word, "BORED"));
    ck("one we have never seen is said to be so", !strcmp(SayHi::face(0x1234).word, "HARD TO READ"));

    suite("Who gets the button");
    ck("a Pwnagotchi", SayHi::offered(DetectionType::HACKER, "Pwnagotchi"));
    ck("not a Flipper", !SayHi::offered(DetectionType::HACKER, "Flipper"));
    ck("not something with no maker", !SayHi::offered(DetectionType::HACKER, nullptr));
    return report();
}
