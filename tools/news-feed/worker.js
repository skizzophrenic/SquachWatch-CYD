// SquachWatch NEWSROOM headlines -- a Cloudflare Worker at news.squachwatch.com.
//
// NEWSROOM's ticker and news desk can read real headlines. A board never
// talks to a news site itself: it asks this worker for one small text file
// while it checks for updates at boot (plain HTTP, like the update check),
// and this worker does the rest.
//
// Four sources, all public and free to quote as headlines:
//   TECH  Hacker News top stories (the official API)
//   SEC   CISA's Known Exploited Vulnerabilities list (public domain), read
//         from CISA's own GitHub copy; cisa.gov turns automated readers away
//   PRIV  EFF Deeplinks (CC BY)
//   TOOL  new releases of five OWASP projects, from their GitHub release feeds
//
// Every headline is cut down to what a 6x8 pixel font can draw: plain
// letters, capitals, about 58 characters. Anything touching violence,
// tragedy, sex or party politics is dropped, so Squachy's jokes never sit
// next to bad news. The board shows the source beside each line.
//
// GET /feed answers in this shape, about 1 KB:
//   SWN1 1797540000            <- format, and when this was put together
//   SEC|PATCH NOW: BARRACUDA EMAIL SECURITY GATEWAY|CISA
//   PRIV|NEW BILL TARGETS LICENSE PLATE CAMERAS|EFF
// It keeps nothing about who asked: no address, no log, no cookie.
//
// The finished file is kept at the edge for 20 minutes, and a last good
// copy for two days, so a source that is down for a while costs nothing.
// Every source is read only as far as its newest few items, which keeps a
// rebuild well inside the free plan's CPU allowance.

const FORMAT = "SWN1";
const FRESH_S = 20 * 60;           // a rebuilt feed is served this long
const KEEP_S = 2 * 24 * 3600;      // the last good feed, for when every source fails
const UA = "SquachWatch-News/1 (+https://squachwatch.com)";
const MAX_LEN = 58;

const OWASP = [
  ["DependencyTrack/dependency-track", "DEPENDENCY-TRACK"],
  ["juice-shop/juice-shop", "JUICE SHOP"],
  ["coreruleset/coreruleset", "CORE RULE SET"],
  ["owasp-amass/amass", "AMASS"],
  ["OWASP/wrongsecrets", "WRONGSECRETS"],
];

// Whole words. A headline holding any of these is never shown: violence,
// tragedy, sex, and anything political (laws, courts, votes, governments).
const BLOCK = new Set((
  "kill kills killed killing killer murder murdered murders dead death deaths die dies died dying " +
  "shoot shooting shootings shot gun guns gunman bomb bombing bombs war wars warfare invasion genocide " +
  "massacre terror terrorist terrorism suicide overdose abuse abused rape raped assault assaulted " +
  "stabbing stabbed hostage hostages kidnap kidnapped funeral victim victims crash crashed tragedy " +
  "sex sexual porn pornography nude nudes nsfw escort " +
  "trump biden harris vance obama musk netanyahu putin democrat democrats republican republicans gop " +
  "maga election elections ballot ballots campaign impeach impeachment " +
  "gaza israel israeli palestine palestinian ukraine ukrainian russia russian hamas iran " +
  "bill bills law laws legislation legislative lawmaker lawmakers congress congressional senate senator " +
  "senators parliament parliamentary minister ministers president presidential governor government " +
  "governments politics political politician politicians vote votes voted voting voter voters " +
  "court courts judge judges lawsuit regulator regulators supreme " +
  "nazi nazis hitler racist racism slur fuck fucking shit"
).split(" "));

// ---- Text -----------------------------------------------------------------

const ENT = { amp: "&", lt: "<", gt: ">", quot: '"', apos: "'", nbsp: " ", hellip: "...",
  mdash: "-", ndash: "-", lsquo: "'", rsquo: "'", ldquo: '"', rdquo: '"' };

function decode(s) {
  return s
    .replace(/<!\[CDATA\[([\s\S]*?)\]\]>/g, "$1")
    .replace(/<[^>]*>/g, "")
    .replace(/&#x([0-9a-f]+);/gi, (_, h) => String.fromCodePoint(parseInt(h, 16)))
    .replace(/&#(\d+);/g, (_, d) => String.fromCodePoint(parseInt(d, 10)))
    .replace(/&([a-z]+);/gi, (m, n) => ENT[n.toLowerCase()] ?? m)
    // one more pass: feeds that escape their entities twice ("&amp;quot;")
    .replace(/&([a-z]+);/gi, (m, n) => ENT[n.toLowerCase()] ?? m);
}

// The screen font's letters: printable ASCII. Curly quotes and dashes become
// their plain forms, accents lose them, anything else goes.
function plain(s) {
  return s
    .replace(/[\u2018\u2019\u201a\u2032]/g, "'")
    .replace(/[\u201c\u201d\u201e\u2033]/g, '"')
    .replace(/[\u2010-\u2015\u2212]/g, "-")
    .replace(/\u2026/g, "...")
    .normalize("NFKD").replace(/[\u0300-\u036f]/g, "")
    .replace(/[^\x20-\x7e]/g, "")
    .replace(/\|/g, "/")
    .replace(/\s+/g, " ")
    .trim();
}

function blocked(s) {
  for (const w of s.toLowerCase().split(/[^a-z]+/)) if (w && BLOCK.has(w)) return true;
  return false;
}

// Capitals, cut at a word to fit; null when nothing worth showing is left.
function fit(raw) {
  const s = plain(decode(raw));
  if (s.length < 8 || blocked(s)) return null;
  let t = s.toUpperCase();
  if (t.length > MAX_LEN) {
    t = t.slice(0, MAX_LEN - 3);
    const sp = t.lastIndexOf(" ");
    if (sp > MAX_LEN / 2) t = t.slice(0, sp);
    t = t.replace(/[\s,;:.\-]+$/, "") + "...";
  }
  return t;
}

// ---- Reading the sources ----------------------------------------------------

// The first `max` bytes of a reply, then the rest is left unread.
async function head(url, max, extra = {}) {
  const r = await fetch(url, { headers: { "User-Agent": UA, ...extra }, cf: { cacheTtl: 300 } });
  if (!r.ok && r.status !== 206) throw new Error(`${url}: HTTP ${r.status}`);
  const reader = r.body.getReader();
  const dec = new TextDecoder();
  let out = "";
  while (out.length < max) {
    const { done, value } = await reader.read();
    if (done) break;
    out += dec.decode(value, { stream: true });
  }
  reader.cancel().catch(() => {});
  return out;
}

const DAY = 24 * 3600 * 1000;

async function hackerNews() {
  const ids = JSON.parse(await head("https://hacker-news.firebaseio.com/v0/topstories.json", 8000)
    .then(t => t.slice(0, t.lastIndexOf(",")) + "]")
    .catch(() => "[]"));
  const items = await Promise.allSettled(ids.slice(0, 12).map(id =>
    fetch(`https://hacker-news.firebaseio.com/v0/item/${id}.json`, { headers: { "User-Agent": UA } }).then(r => r.json())));
  const out = [];
  for (const it of items) {
    const v = it.status === "fulfilled" ? it.value : null;
    if (!v || v.type !== "story" || !v.title || v.dead || v.deleted) continue;
    if (/^(ask|tell|show|launch) hn\b/i.test(v.title)) continue;
    const t = fit(v.title);
    if (t) out.push(["TECH", t, "HN"]);
  }
  return out;
}

async function cisa() {
  // Newest first; the first 16 KB hold the latest ten or so.
  const t = await head("https://raw.githubusercontent.com/cisagov/kev-data/main/known_exploited_vulnerabilities.json",
                       16000, { Range: "bytes=0-16383" });
  const re = /"vendorProject":\s*"((?:[^"\\]|\\.)*)",\s*"product":\s*"((?:[^"\\]|\\.)*)"[\s\S]*?"dateAdded":\s*"(\d{4}-\d\d-\d\d)"/g;
  const out = [], seen = new Set();
  for (let m; (m = re.exec(t)) && out.length < 4;) {
    if (Date.now() - Date.parse(m[3]) > 14 * DAY) break;
    let vendor = m[1].replace(/\s+(inc|corp|corporation|networks|technologies|systems|software)\.?$/i, "");
    let product = m[2].replace(/\s*\([^)]*\)/g, "");
    if (product.toLowerCase().startsWith(vendor.toLowerCase())) product = product.slice(vendor.length).trim();
    const name = /^multiple products?$/i.test(product) ? `several ${vendor} products` : `${vendor} ${product}`.trim();
    if (seen.has(name)) continue;
    seen.add(name);
    const h = fit(`Patch now: ${name}`);
    if (h) out.push(["SEC", h, "CISA"]);
  }
  return out;
}

async function eff() {
  const t = await head("https://www.eff.org/rss/updates.xml", 60000);
  const out = [];
  for (const m of t.matchAll(/<item>[\s\S]*?<title>([\s\S]*?)<\/title>[\s\S]*?<pubDate>([^<]*)<\/pubDate>/g)) {
    if (out.length >= 4) break;
    if (Date.now() - Date.parse(m[2]) > 10 * DAY) continue;
    const h = fit(m[1]);
    if (h) out.push(["PRIV", h, "EFF"]);
  }
  return out;
}

async function owasp() {
  const got = await Promise.allSettled(OWASP.map(async ([repo, name]) => {
    const t = await head(`https://github.com/${repo}/releases.atom`, 12000);
    const e = /<entry>[\s\S]*?<updated>([^<]*)<\/updated>[\s\S]*?<title>([\s\S]*?)<\/title>/.exec(t);
    if (!e || Date.now() - Date.parse(e[1]) > 30 * DAY) return null;
    const ver = plain(decode(e[2])).split(/[\s:]/)[0];
    if (!ver || ver.length > 14) return null;
    const h = fit(`OWASP ${name} ${ver} is out`);
    return h ? ["TOOL", h, "OWASP", Date.parse(e[1])] : null;
  }));
  return got.map(g => g.status === "fulfilled" ? g.value : null).filter(Boolean)
    .sort((a, b) => b[3] - a[3]).slice(0, 3).map(([t, h, s]) => [t, h, s]);
}

// Up to 12 lines, the four kinds taking turns.
async function build() {
  const parts = await Promise.allSettled([cisa(), eff(), hackerNews(), owasp()]);
  const lists = parts.map(p => (p.status === "fulfilled" ? p.value : []));
  const caps = [3, 3, 4, 2];
  const out = [];
  for (let round = 0; out.length < 12; round++) {
    let any = false;
    lists.forEach((l, i) => {
      if (round < caps[i] && round < l.length && out.length < 12) { out.push(l[round]); any = true; }
    });
    if (!any) break;
  }
  return out;
}

function text(lines, when) {
  return [`${FORMAT} ${when}`, ...lines.map(l => l.join("|"))].join("\n") + "\n";
}

function reply(body, extra = {}) {
  return new Response(body, {
    headers: {
      "Content-Type": "text/plain; charset=us-ascii",
      "Cache-Control": `public, max-age=${FRESH_S}`,
      "Access-Control-Allow-Origin": "*",
      ...extra,
    },
  });
}

export default {
  async fetch(request, env, ctx) {
    const url = new URL(request.url);
    if (request.method !== "GET" && request.method !== "HEAD") return new Response("GET only\n", { status: 405 });
    if (url.pathname !== "/feed" && url.pathname !== "/feed.txt") {
      return new Response("SquachWatch NEWSROOM headlines: GET /feed\n", { status: 404 });
    }
    const cache = caches.default;
    const freshKey = new Request(`${url.origin}/feed?fresh`);
    const keepKey = new Request(`${url.origin}/feed?keep`);
    const hit = await cache.match(freshKey);
    if (hit) return reply(await hit.text(), { "X-Feed": "cached" });

    let lines = [];
    try { lines = await build(); } catch (_) { lines = []; }
    if (!lines.length) {
      const old = await cache.match(keepKey);
      if (old) return reply(await old.text(), { "X-Feed": "last-good" });
      return reply(text([], Math.floor(Date.now() / 1000)), { "X-Feed": "empty" });
    }
    const body = text(lines, Math.floor(Date.now() / 1000));
    ctx.waitUntil(Promise.all([
      cache.put(freshKey, new Response(body, { headers: { "Cache-Control": `max-age=${FRESH_S}` } })),
      cache.put(keepKey, new Response(body, { headers: { "Cache-Control": `max-age=${KEEP_S}` } })),
    ]));
    return reply(body, { "X-Feed": "built" });
  },
};

// For the local test (tools/news-feed/test.mjs).
export { fit, plain, decode, blocked, build };
