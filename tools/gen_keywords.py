#!/usr/bin/env python3
"""Writes src/keywords.inc: the on-screen keyboard's words and letter pairs.

    python tools/gen_keywords.py

WORDS comes from tools/keywords.txt, in alphabetical order with each word
giving only what it does not share with the one before. PAIRS is how unlikely
one letter is after another, counted from this project's own README and docs.
Read by src/qwerty.cpp.
"""
import collections, glob, math, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AL = "ABCDEFGHIJKLMNOPQRSTUVWXYZ "


def words():
    tiers, cur = [], []
    for line in open(os.path.join(ROOT, "tools", "keywords.txt"), encoding="utf-8"):
        line = line.strip()
        if line.startswith("#"):
            continue
        if line:
            cur += line.split()
        elif cur:
            tiers.append(cur)
            cur = []
    if cur:
        tiers.append(cur)
    assert len(tiers) == 4, len(tiers)
    out = {}
    for i, t in enumerate(tiers):
        for w in t:
            assert re.fullmatch(r"[A-Z]+('[A-Z]{1,2})?", w) and len(w) <= 12, w
            assert w not in out, w
            out[w] = i
    return sorted((w.replace("'", ""), len(w) - w.index("'") - 1 if "'" in w else 0, t) for w, t in out.items())


def pack(ws):
    """A byte of (letters shared with the last word | group << 4 | letters after
    the apostrophe << 6), then the rest of the word, the last letter with its
    top bit set. 0x80 alone when there is no rest."""
    out, last = [], ""
    for w, ap, t in ws:
        n = 0
        while n < min(len(w), len(last), 15) and w[n] == last[n]:
            n += 1
        out.append(n | t << 4 | ap << 6)
        rest = [ord(c) for c in w[n:]]
        if rest:
            rest[-1] |= 0x80
        out += rest or [0x80]
        last = w
    return out


def pairs():
    txt = " ".join(open(p, encoding="utf-8", errors="replace").read()
                   for p in [os.path.join(ROOT, "README.md")] + sorted(glob.glob(os.path.join(ROOT, "docs", "*.md"))))
    txt = re.sub(r"https?://\S+|`[^`]*`|<[^>]*>|'", "", txt).upper()
    txt = re.sub(r"[^A-Z]+", " ", txt)
    n = collections.defaultdict(collections.Counter)
    for a, b in zip(txt, txt[1:]):
        n[a][b] += 1
    out = []
    for a in AL:
        tot = sum(n[a].values())
        q = [max(0, min(15, round(-2 * math.log((n[a][b] + 0.5) / (tot + 14))))) for b in AL]
        out += [q[i] | (q[i + 1] if i + 1 < len(q) else 0) << 4 for i in range(0, len(q), 2)]
    return out


def dump(name, data):
    rows = [", ".join(str(v) for v in data[i:i + 28]) for i in range(0, len(data), 28)]
    return "static const uint8_t %s[%d] = {\n    %s\n};\n" % (name, len(data), ",\n    ".join(rows))


ws = words()
w, p = pack(ws), pairs()
with open(os.path.join(ROOT, "src", "keywords.inc"), "w", encoding="utf-8", newline="\r\n") as f:
    f.write("// Written by tools/gen_keywords.py from tools/keywords.txt. Do not edit.\n// %d words.\n" % len(ws))
    f.write(dump("WORDS", w))
    f.write("// [letter][next letter], A..Z then space, half nats, two to a byte, 14 bytes a row.\n")
    f.write(dump("PAIRS", p))
print("%d words, %d + %d bytes" % (len(ws), len(w), len(p)))
