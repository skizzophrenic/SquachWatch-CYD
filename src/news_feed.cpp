// SquachWatch-CYD — real headlines for NEWSROOM. See include/news_feed.h.
#include "news_feed.h"
#include "cold_ram.h"
#include <string.h>
#include <stdlib.h>

namespace NewsFeed {
namespace {

COLD_RAM Item     s_items[MAX];
COLD_CLEAR(s_items);
uint8_t  s_n = 0;
uint32_t s_built = 0;
uint32_t s_now = 0;
constexpr uint32_t STALE_S = 36u * 3600u;

bool kindOf(const char* p, size_t n, Kind& k) {
    if (n == 3 && !memcmp(p, "SEC", 3))  { k = Kind::SEC;  return true; }
    if (n == 4 && !memcmp(p, "PRIV", 4)) { k = Kind::PRIV; return true; }
    if (n == 4 && !memcmp(p, "TECH", 4)) { k = Kind::TECH; return true; }
    if (n == 4 && !memcmp(p, "TOOL", 4)) { k = Kind::TOOL; return true; }
    return false;
}

// What the screen font can draw, and nothing that would split a line.
bool drawable(char c) { return c >= 0x20 && c <= 0x7e && c != '|'; }

}  // namespace

bool parse(const char* body, size_t len, uint32_t now) {
    if (!body || len < 5 || memcmp(body, "SWN1", 4) != 0) return false;
    const char* p = body;
    const char* end = body + len;
    const char* nl = (const char*)memchr(p, '\n', (size_t)(end - p));
    if (!nl) return false;
    // "SWN1 <time>"
    uint32_t built = 0;
    for (const char* q = p + 4; q < nl; q++) {
        if (*q == ' ') continue;
        if (*q < '0' || *q > '9' || built > 429496729u) { built = 0; break; }
        built = built * 10u + (uint32_t)(*q - '0');
    }
    Item got[MAX];
    uint8_t n = 0;
    for (p = nl + 1; p < end && n < MAX; ) {
        const char* e = (const char*)memchr(p, '\n', (size_t)(end - p));
        if (!e) e = end;
        const char* line_end = (e > p && e[-1] == '\r') ? e - 1 : e;
        const char* b1 = (const char*)memchr(p, '|', (size_t)(line_end - p));
        const char* b2 = b1 ? (const char*)memchr(b1 + 1, '|', (size_t)(line_end - b1 - 1)) : nullptr;
        Item it;
        if (b1 && b2 && kindOf(p, (size_t)(b1 - p), it.kind)) {
            size_t tn = (size_t)(b2 - b1 - 1), sn = (size_t)(line_end - b2 - 1);
            bool ok = tn >= 4 && sn >= 2 && sn < sizeof it.src;
            if (tn > TEXT_MAX) tn = TEXT_MAX;
            for (size_t i = 0; ok && i < tn; i++) ok = drawable(b1[1 + i]);
            for (size_t i = 0; ok && i < sn; i++) ok = b2[1 + i] >= 'A' && b2[1 + i] <= 'Z';
            if (ok) {
                memcpy(it.text, b1 + 1, tn); it.text[tn] = '\0';
                memcpy(it.src, b2 + 1, sn);  it.src[sn] = '\0';
                got[n++] = it;
            }
        }
        p = e + 1;
    }
    // A file with nothing usable in it changes nothing: the site having a
    // bad hour should not wipe headlines that are still good.
    if (!n) return false;
    memcpy(s_items, got, sizeof(Item) * n);
    s_n = n;
    s_built = built;
    if (now) s_now = now;
    return true;
}

void setNow(uint32_t now) { s_now = now; }
bool fresh(uint32_t now) { return !now || !s_built || now < s_built || now - s_built < STALE_S; }
uint8_t count() { return fresh(s_now) ? s_n : 0; }
const Item* at(uint8_t i) { return i < count() ? &s_items[i] : nullptr; }
uint32_t builtAt() { return s_built; }
void clear() { s_n = 0; s_built = 0; }

const char* kindName(Kind k) {
    switch (k) {
        case Kind::SEC:  return "SEC";
        case Kind::PRIV: return "PRIV";
        case Kind::TECH: return "TECH";
        default:         return "TOOL";
    }
}
const char* sourceLong(const Item& it) { return strcmp(it.src, "HN") == 0 ? "HACKER NEWS" : it.src; }

}  // namespace NewsFeed
