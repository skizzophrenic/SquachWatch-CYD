#!/usr/bin/env python3
"""Packs the big show art into one block, the shelf.

    python tools/gen_art_shelf.py

The classic 4 MB boards keep two programs: SquachWatch, which is nearly full,
and the updater, which has room to spare. The shelf rides in the updater's
flash and SquachWatch reads it there (src/art_shelf.cpp). Every other board
carries it inside SquachWatch, read the same way.

In:   tools/shelf_src/show_fonts.h     (tools/gen_show_fonts.py)
      tools/shelf_src/boot_poses.h     (tools/gen_updater_art.py)
      tools/shelf_src/kittens_front.h
      tools/shelf_src/row_back.h       (movie night's back row; its tables are src/row_art.h)
      tools/shelf_src/movie_lines.inc  (every line of movie night, written by hand)
Out:  include/art_shelf_index.h   where each thing is in the block
      include/show_fonts.h        the faces' tables, by place in the block
      src/art_shelf_data.h        the block itself (only art_shelf.cpp has it)
"""
import os, re, struct

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
SRC = os.path.join(HERE, "shelf_src")


def text(name):
    return open(os.path.join(SRC, name), encoding="utf-8", newline="").read().replace("\r\n", "\n")


def out(path, lines):
    # CRLF, like the rest of the tree's sources.
    open(os.path.join(ROOT, path), "w", encoding="utf-8", newline="").write("\r\n".join(lines) + "\r\n")


def nums(s):
    return [int(x, 0) for x in re.findall(r"-?(?:0x[0-9A-Fa-f]+|\d+)", s)]


def movie_lines():
    """The lines as (two bytes each: when, who), the words in one run, the ids
    they were packed with (checked where they are read), and the most words one
    movie needs at a time: its captions and one set."""
    src = open(os.path.join(ROOT, "src", "ui_signal_movies.h"), encoding="utf-8").read()
    body = re.sub(r"//[^\n]*", "", src[src.index("enum Movie : uint8_t {"):]).split("{", 1)[1].split("}", 1)[0]
    ids, n = {}, 0
    for item in filter(None, (x.strip() for x in body.split(","))):
        name, _, val = (x.strip() for x in item.partition("="))
        if val:
            n = eval(val, {"__builtins__": {}}, dict(ids))
        ids[name] = n
        n += 1
    ids.update({"SB_" + c: i + 1 for i, c in enumerate("YPWGCR")})
    ids.update({"WH_" + c: i for i, c in enumerate(["SQUACHY", "ROBOT", "VOID", "MEATY", "KITTENS"])})
    ids["HA"] = 0x40
    at, words, most, seen = bytearray(), bytearray(), 0, []
    subs = says = sets = 0
    for l in text("movie_lines.inc").split("\n"):
        if not l.strip() or l.startswith("//"):
            continue
        if l == "SET":
            at += bytes([254, 0]); sets += 1; says = 0
            continue
        m = re.match(r"MOVIE\((.*)\)$", l)
        if m:
            i = eval(m[1], {"__builtins__": {}}, ids)
            assert i not in seen, l
            seen.append(i); at += bytes([255, i]); subs = says = sets = 0
            continue
        m = re.match(r'(SUB|SAY)\(\s*(\d+), (.*?), "(.*)"\)$', l)
        assert m, l
        s = m[4].replace('\\"', '"').encode("ascii") + b"\0"
        assert b"\\" not in s and len(s) <= 64 and int(m[2]) // 125 < 254, l
        assert (m[1] == "SUB") == (sets == 0), l
        at += bytes([int(m[2]) // 125, eval(m[3], {"__builtins__": {}}, ids) | (0x80 if m[1] == "SUB" else 0)])
        words += s
        if m[1] == "SUB":
            subs += len(s)
        else:
            says += len(s)
        most = max(most, subs + says)
    return at, words, ids, most


def main():
    blob, where = bytearray(16), {}

    def add(name, data):
        while len(blob) % 4:
            blob.append(0)
        where[name] = len(blob)
        blob.extend(data)

    fonts = text("show_fonts.h")
    for tag, kind, body in re.findall(r"^static const (?:uint8_t|G) (\w+)_(bits|g)\[\d*\] = \{(.*)\};$", fonts, re.M):
        n = nums(body)
        if kind == "bits":
            add(tag + "_bits", bytes(n))
        else:
            assert len(n) % 6 == 0, tag
            add(tag + "_g", b"".join(struct.pack("<BBbbBH", *n[i:i + 6]) for i in range(0, len(n), 6)))
    for t, name, count, body in re.findall(r"^const (uint8_t|uint16_t) (\w+)\[(\d+)\] = \{(.*)\};$", text("boot_poses.h"), re.M):
        n = nums(body)
        assert len(n) == int(count), name
        add(name, bytes(n) if t == "uint8_t" else struct.pack("<%dH" % len(n), *n))
    k = text("kittens_front.h")
    k = k[k.index("KITTENS_FRONT[6480] = {") + len("KITTENS_FRONT[6480] = {"):]
    px = nums(k[:k.index("}")])
    assert len(px) == 6480
    add("KITTENS_FRONT", bytes(px))
    for name, count, body in re.findall(r"^static const uint8_t (RA_\w+)_PX\[(\d+)\] PROGMEM = \{(.*?)\};", text("row_back.h"), re.M | re.S):
        n = nums(body)
        assert len(n) == int(count), name
        add(name, bytes(n))

    at, words, ids, most = movie_lines()
    add("MOVIE_AT", bytes(at))
    add("MOVIE_WORDS", bytes(words))

    while len(blob) % 4:
        blob.append(0)
    h = 0x811C9DC5
    for b in blob[16:]:
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    blob[0:16] = b"SQWSHELF" + struct.pack("<II", h, len(blob))

    head = "// Generated by tools/gen_art_shelf.py -- do not edit."
    out("include/art_shelf_index.h",
        [head, "// Where each thing sits in the shelf (art_shelf.h).", "#pragma once", "#include <stdint.h>", "namespace Shelf {",
         "constexpr uint32_t HASH = 0x%08X, SIZE = %d;" % (h, len(blob))]
        + ["constexpr uint32_t %s = %d;" % kv for kv in where.items()]
        + ["// Movie night's lines: how many, the size of their words, and of the most one movie needs at a time.",
           "constexpr uint32_t MOVIE_LINES = %d, MOVIE_WORDS_LEN = %d, MOVIE_MOST = %d;" % (len(at) // 2, len(words), most),
           "}  // namespace Shelf",
           "// The ids the lines were packed with, for ui_signal_movies.h to check.",
           "#define SHELF_MOVIE_IDS(X) " + " ".join("X(%s, %d)" % kv for kv in ids.items())])
    rows = [", ".join(map(str, blob[i:i + 32])) + "," for i in range(0, len(blob), 32)]
    out("src/art_shelf_data.h", [head, "alignas(16) const uint8_t SHELF[%d] = {" % len(blob)] + rows + ["};"])

    keep = [l for l in fonts.split("\n") if not re.match(r"static const (uint8_t|G) \w+_(bits|g)\[", l)]
    s = "\n".join(keep).replace("tools/gen_show_fonts.py -- do not edit.", "tools/gen_art_shelf.py -- do not edit.")
    a = "const G* g; const uint8_t* bits; };   // n: glyphs from ' '"
    assert a in s
    s = s.replace(a, "uint32_t g, bits; };   // n: glyphs from ' '; g, bits: places in the shelf")
    s = re.sub(r"(\w+_g), (\w+_bits) \}", r"Shelf::\1, Shelf::\2 }", s)
    s = s.replace("#include <stdint.h>\n", "#include <stdint.h>\n#include \"art_shelf_index.h\"\n")
    out("include/show_fonts.h", s.rstrip("\n").split("\n"))
    print("the shelf: %d things, %d bytes" % (len(where), len(blob)))


if __name__ == "__main__":
    main()
