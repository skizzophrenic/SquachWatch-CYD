// Local check of worker.js: node tools/news-feed/test.mjs [--live]
// Without --live only the text cleaning is tested; with it the real sources
// are read and the finished feed printed, as a board would get it.
import worker, { fit, blocked } from "./worker.js";

let bad = 0;
function same(got, want, what) {
  if (got !== want) { bad++; console.log(`FAIL ${what}: got ${JSON.stringify(got)}, want ${JSON.stringify(want)}`); }
}

same(fit("Why Did the Cop Search the Flock ALPR Data? &quot;Because.&quot;"),
     'WHY DID THE COP SEARCH THE FLOCK ALPR DATA? "BECAUSE."', "entities");
same(fit("California’s Incarcerated Youth Need Access to Technology and Better Tools"),
     "CALIFORNIA'S INCARCERATED YOUTH NEED ACCESS TO...", "curly quote + cut at a word");
same(fit("Café résumé parser"), "CAFE RESUME PARSER", "accents");
same(fit("A | pipe"), "A / PIPE", "no pipes");
same(fit("short"), null, "too short");
same(blocked("Man killed in crash"), true, "blocked word");
same(blocked("Skilled engineers wanted"), false, "whole words only");
same(fit("New Trump order on chips"), null, "politics");
same(fit("<![CDATA[Brazil Ships Crucial Patch]]>"), "BRAZIL SHIPS CRUCIAL PATCH", "cdata");
same(fit("Bill C-22's passage is a generational mistake"), null, "laws");
same(fit("Supreme Court rules on phone searches"), null, "courts");

const store = new Map();
globalThis.caches = { default: {
  match: async k => store.get(k.url)?.clone(),
  put: async (k, r) => { store.set(k.url, r); },
} };
const ctx = { waitUntil: p => p };

if (process.argv.includes("--live")) {
  const t0 = Date.now();
  const r = await worker.fetch(new Request("http://news.squachwatch.com/feed"), {}, ctx);
  const body = await r.text();
  console.log(`--- ${r.status} ${r.headers.get("X-Feed")} in ${Date.now() - t0} ms, ${body.length} bytes`);
  console.log(body);
  const lines = body.trim().split("\n");
  if (!/^SWN1 \d+$/.test(lines[0])) { bad++; console.log("FAIL header"); }
  for (const l of lines.slice(1)) {
    const p = l.split("|");
    if (p.length !== 3 || !/^(SEC|PRIV|TECH|TOOL)$/.test(p[0]) || p[1].length > 58 || /[^\x20-\x7e]/.test(l)) {
      bad++; console.log(`FAIL line: ${l}`);
    }
  }
  const again = await worker.fetch(new Request("http://news.squachwatch.com/feed"), {}, ctx);
  same(again.headers.get("X-Feed"), "cached", "second ask is cached");
  const miss = await worker.fetch(new Request("http://news.squachwatch.com/nope"), {}, ctx);
  same(miss.status, 404, "other paths");
}
console.log(bad ? `${bad} failed` : "all good");
process.exit(bad ? 1 : 0);
