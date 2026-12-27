// SquachWatch-CYD — SAY HI. See include/say_hi.h.
#include "say_hi.h"
#include <Arduino.h>
#include <esp_random.h>
#include <stdio.h>
#include <string.h>

namespace SayHi {
namespace {
uint8_t  s_mac[6] = { 0 };
char     s_who[33] = "";
char     s_text[TEXT_MAX + 1] = "";
uint8_t  s_id[32], s_from[6];
uint32_t s_start = 0, s_last = 0;
bool     s_on = false;
uint16_t s_sent = 0;
// Written by the WiFi task, read by the loop.
volatile bool     s_want = false;
volatile uint16_t s_face = 0;
volatile uint32_t s_heardAt = 0;

const char* const LINE[LINES] = {
    "SQUACHY SAYS HI",
    "BIGFOOT WAS HERE",
    "NICE HANDSHAKES",
    "I CAN SEE YOU TOO",
    "CUTE FACE",
    "CHECK YOUR BATTERY",
};

struct Known { uint16_t key; const char* art; const char* word; };
// pwnagotchi/ui/faces.py, all of them.
const Known FACE[] = {
    { faceKey("( \xe2\x9a\x86_\xe2\x9a\x86)"),                         "( o_o)", "LOOKING AROUND" },
    { faceKey("(\xe2\x98\x89_\xe2\x98\x89 )"),                         "(o_o )", "LOOKING AROUND" },
    { faceKey("( \xe2\x97\x95\xe2\x80\xbf\xe2\x97\x95)"),              "( ^_^)", "LOOKING AROUND" },
    { faceKey("(\xe2\x97\x95\xe2\x80\xbf\xe2\x97\x95 )"),              "(^_^ )", "LOOKING AROUND" },
    { faceKey("(\xe2\x87\x80\xe2\x80\xbf\xe2\x80\xbf\xe2\x86\xbc)"),   "(-__-)", "ASLEEP" },
    { faceKey("(\xe2\x89\x96\xe2\x80\xbf\xe2\x80\xbf\xe2\x89\x96)"),   "(-__-)", "ASLEEP" },
    { faceKey("(\xe2\x97\x95\xe2\x80\xbf\xe2\x80\xbf\xe2\x97\x95)"),   "(o__o)", "AWAKE" },
    { faceKey("(-__-)"),                                               "(-__-)", "BORED" },
    { faceKey("(\xc2\xb0\xe2\x96\x83\xe2\x96\x83\xc2\xb0)"),           "(o==o)", "INTENSE" },
    { faceKey("(\xe2\x8c\x90\xe2\x96\xa0_\xe2\x96\xa0)"),              "(-#_#)", "COOL" },
    { faceKey("(\xe2\x80\xa2\xe2\x80\xbf\xe2\x80\xbf\xe2\x80\xa2)"),   "(^__^)", "HAPPY" },
    { faceKey("(^\xe2\x80\xbf\xe2\x80\xbf^)"),                         "(^__^)", "GRATEFUL" },
    { faceKey("(\xe1\xb5\x94\xe2\x97\xa1\xe2\x97\xa1\xe1\xb5\x94)"),   "(^oo^)", "EXCITED" },
    { faceKey("(\xe2\x98\xbc\xe2\x80\xbf\xe2\x80\xbf\xe2\x98\xbc)"),   "(*__*)", "MOTIVATED" },
    { faceKey("(\xe2\x89\x96__\xe2\x89\x96)"),                         "(=__=)", "FED UP" },
    { faceKey("(\xe2\x9c\x9c\xe2\x80\xbf\xe2\x80\xbf\xe2\x9c\x9c)"),   "(+__+)", "CLEVER" },
    { faceKey("(\xd8\xa8__\xd8\xa8)"),                                 "(;__;)", "LONELY" },
    { faceKey("(\xe2\x95\xa5\xe2\x98\x81\xe2\x95\xa5 )"),              "(T_T )", "SAD" },
    { faceKey("(-_-')"),                                               "(-_-')", "ANGRY" },
    { faceKey("(\xe2\x99\xa5\xe2\x80\xbf\xe2\x80\xbf\xe2\x99\xa5)"),   "(v__v)", "FRIENDLY" },
    { faceKey("(\xe2\x98\x93\xe2\x80\xbf\xe2\x80\xbf\xe2\x98\x93)"),   "(x__x)", "BROKEN" },
    { faceKey("(#__#)"),                                               "(#__#)", "BUSY" },
    { faceKey("(1__0)"),                                               "(1__0)", "UPLOADING" },
    { faceKey("(1__1)"),                                               "(1__1)", "UPLOADING" },
    { faceKey("(0__1)"),                                               "(0__1)", "UPLOADING" },
};
}

Face face(uint16_t key) {
    for (const Known& k : FACE) if (k.key == key) return { k.art, k.word };
    return { "(?__?)", "HARD TO READ" };
}
const char* line(uint8_t i) { return LINE[i < LINES ? i : 0]; }
bool offered(DetectionType t, const char* vendor) {
    return SQW_SAY_HI && t == DetectionType::HACKER && vendor && !strcmp(vendor, "Pwnagotchi");
}

void heard(const uint8_t mac[6], uint16_t f) {
    if (!s_want || memcmp(mac, s_mac, 6)) return;
    if (f) s_face = f;
    const uint32_t now = millis();
    s_heardAt = now ? now : 1;
}
void target(const uint8_t mac[6], const char* name) {
    s_want = false;
    stop();
    memcpy(s_mac, mac, 6);
    snprintf(s_who, sizeof s_who, "%s", name && name[0] ? name : "PWNAGOTCHI");
    s_text[0] = '\0';
    s_face = 0; s_heardAt = 0; s_sent = 0;
    s_want = true;
}
const char* who()       { return s_who; }
uint16_t    theirFace() { return s_face; }
uint32_t    heardAt()   { return s_heardAt; }

bool start(const char* text, uint32_t now) {
    size_t n = 0;
    while (text && *text == ' ') text++;
    for (; text && *text && n < TEXT_MAX; text++) if (*text >= 0x20 && *text <= 0x7E) s_text[n++] = *text;
    while (n && s_text[n - 1] == ' ') n--;
    s_text[n] = '\0';
    if (!n) return false;
    // Somebody new every time: it greets who it has not met, which is what puts
    // the message on its screen, and there is nothing to know this board by.
    esp_fill_random(s_id, sizeof s_id);
    esp_fill_random(s_from, sizeof s_from);
    s_from[0] = (uint8_t)((s_from[0] & 0xFC) | 0x02);
    s_start = now;
    s_last  = now - EVERY_MS;
    s_sent  = 0;
    s_on    = true;
    return true;
}
void stop() { s_on = false; }
bool sending(uint32_t now) {
    if (s_on && now - s_start >= SEND_MS) s_on = false;
    return s_on;
}
const char* text()      { return s_text; }
uint16_t    sentCount() { return s_sent; }
uint8_t secondsLeft(uint32_t now) { return sending(now) ? (uint8_t)((SEND_MS - (now - s_start) + 999) / 1000) : 0; }

uint16_t build(uint8_t* out, size_t cap, const char* text, const uint8_t id[32], const uint8_t from[6], uint16_t seconds) {
    // Beacon, to everyone, from the address every Pwnagotchi sends from, with
    // the sender's own in the third place. Then a time of zero, the interval
    // (100) and the flags pwngrid sends.
    static const uint8_t HEAD[36] = {
        0x80, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xde, 0xad, 0xbe, 0xef, 0xde, 0xad,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x64, 0x00, 0x11, 0x04 };
    char name[2 * TEXT_MAX + 1], hex[65];
    size_t n = 0;
    for (const char* p = text; *p && n + 2 < sizeof name; p++) {
        if (*p == '"' || *p == '\\') name[n++] = '\\';
        name[n++] = *p;
    }
    name[n] = '\0';
    for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", id[i]);
    char js[256];                       // one element holds 255
    const int len = snprintf(js, sizeof js,
        "{\"epoch\":1,\"face\":\"(\xe2\x8c\x90\xe2\x96\xa0_\xe2\x96\xa0)\",\"identity\":\"%s\",\"name\":\"%s\","
        "\"session_id\":\"%02x:%02x:%02x:%02x:%02x:%02x\",\"uptime\":%u,\"version\":\"squachwatch\"}",
        hex, name, from[0], from[1], from[2], from[3], from[4], from[5], (unsigned)seconds);
    if (len <= 0 || len > 255 || sizeof HEAD + 2 + (size_t)len > cap) return 0;
    memcpy(out, HEAD, sizeof HEAD);
    memcpy(out + 16, from, 6);
    out[36] = 222;
    out[37] = (uint8_t)len;
    memcpy(out + 38, js, (size_t)len);
    return (uint16_t)(38 + len);
}
uint16_t due(uint8_t* out, size_t cap, uint32_t now) {
    if (!sending(now) || now - s_last < EVERY_MS) return 0;
    return build(out, cap, s_text, s_id, s_from, (uint16_t)((now - s_start) / 1000));
}
void sent(uint32_t now) { s_last = now; s_sent++; }
}
