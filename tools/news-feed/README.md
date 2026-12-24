# NEWSROOM headlines: the news worker

`worker.js` is the Cloudflare Worker behind **news.squachwatch.com**. With
**NEWS FEED** on (Settings > SYSTEM, off from new), a board fetches
`GET /feed` once while its boot check is on the saved WiFi anyway, and
NEWSROOM reads the headlines: a HEADLINES section in the bottom ticker, and
THE WIRE, where tonight's anchor reads one off the teletype.

It reads four public sources and keeps only the newest few of each:

| Kind | Source | Kept |
|---|---|---|
| SEC | CISA's Known Exploited Vulnerabilities list, from CISA's own GitHub copy (cisa.gov turns automated readers away) | last 14 days, up to 3 |
| PRIV | EFF Deeplinks RSS | last 10 days, up to 3 |
| TECH | Hacker News top stories (official API); no Ask/Show/Tell/Launch HN | up to 4 |
| TOOL | GitHub releases of OWASP Dependency-Track, Juice Shop, Core Rule Set, Amass, WrongSecrets | last 30 days, up to 2 |

Every headline is cut to what the screen font draws: capitals, plain ASCII,
about 58 characters. Anything with a word from the block list (violence,
tragedy, sex, party politics, slurs) is dropped. The board shows the source
beside each line.

The answer is plain text, about 1 KB, served over plain HTTP like the update
check (a board has no room for a secure connection at boot):

```
SWN1 1797543201
SEC|PATCH NOW: DRUPAL CORE|CISA
PRIV|BRAZIL PASSES CRUCIAL LAW STEPPING UP DIGITAL COMPETITION|EFF
```

It keeps nothing about who asked. A built feed is kept at the edge for 20
minutes and a last good copy for two days, so a source being down costs
nothing. No KV, no database, no secrets.

## Putting it live (once)

1. Cloudflare dashboard > *Workers & Pages* > *Create* > *Create Worker*.
   Name it `squachwatch-news`, *Deploy* the starter, then *Edit code*.
2. Select all, paste the whole of `worker.js` from this folder, *Deploy*.
3. *Domains* > *Add Domain* > squachwatch.com, subdomain `news`. Then switch
   the workers.dev address off (it shows the account name), and under
   *Settings* > *Observability* switch **Logs** off, so no visit is kept.
4. Check it: http://news.squachwatch.com/feed (plain http) should show
   `SWN1` and about a dozen lines. The counter already answers plain HTTP,
   so the zone allows it; if this one redirects to https, boards cannot read
   it.

Live since 2026-12-17 as the `squachwatch-news` worker. The code is plain
ASCII (special characters written as `\u` escapes) so it pastes into the
dashboard editor unchanged.

## Testing it here

```
node tools/news-feed/test.mjs          # the text cleaning
node tools/news-feed/test.mjs --live   # reads the real sources, prints the feed
```

## Changing it

- The block list is `BLOCK` near the top: whole words, lower case.
- The OWASP projects are `OWASP`: a GitHub repo and the name to show.
- A board accepts kinds SEC, PRIV, TECH and TOOL, a source in capitals up to
  7 letters, and up to 12 lines (`include/news_feed.h`). Anything else is
  skipped, line by line.
