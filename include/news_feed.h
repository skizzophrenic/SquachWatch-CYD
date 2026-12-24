// SquachWatch-CYD — real headlines for NEWSROOM.
//
// With NEWS FEED on (SYSTEM page, off from new), the boot check fetches one
// small text file from news.squachwatch.com while it is on the saved WiFi
// anyway: up to a dozen headlines the site has already cleaned up, from
// Hacker News, CISA, EFF and OWASP (tools/news-feed/worker.js). Nothing is
// sent but the request. The show then reads them: the ticker gets a
// HEADLINES section and the anchor reads one on THE WIRE.
//
// Only at boot: on a running classic ESP32, joining WiFi costs Bluetooth
// its heap until the next restart (main.cpp, the boot check). Headlines
// older than a day and a half are dropped, so a board left running for a
// week shows the show's own news rather than last week's.
//
// The file, one headline a line after a header:
//   SWN1 <unix time it was put together>
//   SEC|PATCH NOW: DRUPAL CORE|CISA
// Kinds: SEC, PRIV, TECH, TOOL. Pure C so the host tests run it.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace NewsFeed {

enum class Kind : uint8_t { SEC, PRIV, TECH, TOOL };

constexpr uint8_t MAX = 12;
constexpr uint8_t TEXT_MAX = 60;   // the site cuts to 58

struct Item {
    Kind kind;
    char text[TEXT_MAX + 1];
    char src[8];     // CISA, EFF, HN, OWASP
};

// Reads a fetched file. False when it is not one (a sign-in page, a cut-off
// reply); what was there before is kept. `now` is the clock's unix time, 0
// when unknown; the file's own time is kept for fresh().
bool parse(const char* body, size_t len, uint32_t now);

uint8_t     count();                 // 0 when off, never fetched, or stale
const Item* at(uint8_t i);
uint32_t    builtAt();               // the site's time on the file, 0 when none
// Stale once the file is 36 hours old by the clock; with no clock, fresh.
bool        fresh(uint32_t now);
void        setNow(uint32_t now);    // the clock, for count()'s staleness
void        clear();

const char* kindName(Kind k);        // "SEC" ...
const char* sourceLong(const Item& it);   // "CISA", "EFF", "HACKER NEWS", "OWASP"

}  // namespace NewsFeed
