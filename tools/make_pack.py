#!/usr/bin/env python3
"""Build an SD-card art pack (.PAK) for the 2.8in CYDs from two PNGs.

    python tools/make_pack.py packs/alleycat

reads   <dir>/alley.png   the background, 320x192, any colours
        <dir>/cat.png     the critter: 48x48 frames in rows of 12, transparent
                          where there is no cat
writes  <dir>/ALLEYCAT.PAK

The board's screen buffer holds 8-bit colour (RGB332: 3 bits red, 3 green,
2 blue), so everything is converted here, once, on the PC:

- The background is Floyd-Steinberg dithered to those 256 colours. Straight
  rounding turned the dark alley muddy and green; dithered, it reads as the
  painting it is.
- The frames are rounded to the nearest of the same 256 colours, with one
  colour kept back (KEY) to mean "no cat here".

File layout (little-endian), read by src/alley_bg.cpp:

    0   "SQPK"                       magic
    4   u16 version = 1
    6   u16 header size = 128
    8   u16 background width, u16 height
    12  u32 offset of the background (rows of width bytes, top first)
    16  u16 frame width, u16 frame height
    20  u16 frame count
    22  u8  key colour, u8 kind (1 = ALLEY CAT)
    24  u32 offset of the frames (each frame width*height bytes)
    28  u32 CRC-32 of everything after the header
    32  name, 24 bytes, NUL-padded
    56  credit, 40 bytes, NUL-padded
    96  u32 offset of the words (0 = none: an older pack, she says nothing)
    100 u32 length of the words
    104 reserved, zero, to 128

The words come from <dir>/lines.txt, in groups the board knows by number
(GROUPS below; src/alley/alley_cat.cpp's Words, same order):

    u8  group count
    per group:  u8 line count, u16 index of its first line
    per line:   u16 offset of its text, from the start of the words
    the lines, each ending in a NUL

Pixel art and words by Alley Cat. Used with her permission.
"""
import os
import struct
import sys
import zlib

from PIL import Image

BG_W, BG_H = 320, 192
FR = 48
COLS = 12
KIND_ALLEY = 1
NAME = b"ALLEY CAT"
CREDIT = b"ART BY ALLEY CAT"

# The board asks for these by position: never reorder, only add at the end.
GROUPS = ["boop", "pet", "nap", "wake", "look", "box", "hiding", "swat", "perch",
          "held", "notice", "sneak", "shelf", "snake", "sniff", "crate", "dumpster",
          "vent", "door", "hatch", "upper shelf", "lower shelf", "visit"]
LINE_MAX = 47   # the board reads each into 48 bytes


def words(path):
    """lines.txt -> the words block (layout in the docstring)."""
    groups, cur = {}, None
    with open(path, encoding="utf-8") as f:
        for n, raw in enumerate(f, 1):
            s = raw.strip()
            if not s or s.startswith("#"):
                continue
            if s.startswith("[") and s.endswith("]"):
                cur = s[1:-1].strip().lower()
                if cur not in GROUPS:
                    sys.exit("lines.txt:%d: no group called [%s]" % (n, cur))
                groups.setdefault(cur, [])
                continue
            if cur is None:
                sys.exit("lines.txt:%d: a line before any [group]" % n)
            b = s.encode("ascii", "replace")
            if len(b) > LINE_MAX:
                sys.exit("lines.txt:%d: %d characters, %d at most" % (n, len(b), LINE_MAX))
            groups[cur].append(b)
    missing = [g for g in GROUPS if not groups.get(g)]
    if missing:
        sys.exit("lines.txt: no lines for " + ", ".join("[%s]" % g for g in missing))
    table, lines = b"", []
    for g in GROUPS:
        if len(groups[g]) > 255:
            sys.exit("lines.txt: [%s] has more than 255 lines" % g)
        table += struct.pack("<BH", len(groups[g]), len(lines))
        lines += groups[g]
    head = 1 + len(table) + 2 * len(lines)
    offs, text = b"", b""
    for b in lines:
        offs += struct.pack("<H", head + len(text))
        text += b + b"\0"
    if head + len(text) > 0xFFFF:
        sys.exit("lines.txt: too many words")
    return struct.pack("<B", len(GROUPS)) + table + offs + text, len(lines)


def rgb_of_332(v):
    """The colour the panel shows for an 8-bit value: TFT_eSPI's own expansion
    (3 bits -> 5 or 6 by repeating the top bits), then to 8 bits a channel."""
    r3, g3, b2 = (v >> 5) & 7, (v >> 2) & 7, v & 3
    r5 = (r3 << 2) | (r3 >> 1)
    g6 = (g3 << 3) | g3
    b5 = (b2 << 3) | (b2 << 1) | (b2 >> 1)
    return ((r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2))


def palette_image(exclude=None):
    pal = []
    for v in range(256):
        pal += list(rgb_of_332(v if v != exclude else 0))
    p = Image.new("P", (1, 1))
    p.putpalette(pal)
    return p


def main():
    d = sys.argv[1] if len(sys.argv) > 1 else "packs/alleycat"
    bg = Image.open(os.path.join(d, "alley.png")).convert("RGB")
    if bg.size != (BG_W, BG_H):
        sys.exit("alley.png must be %dx%d, is %dx%d" % (BG_W, BG_H, *bg.size))
    bg_bytes = bytes(bg.quantize(palette=palette_image(), dither=Image.Dither.FLOYDSTEINBERG).tobytes())

    sheet = Image.open(os.path.join(d, "cat.png")).convert("RGBA")
    cols, rows = sheet.width // FR, sheet.height // FR
    if cols != COLS:
        sys.exit("cat.png must be %d frames wide" % COLS)

    # The key: a loud magenta no cat is ever drawn in. Frames are rounded
    # against a palette with that slot repointed at black, so no pixel can
    # land on it by accident.
    KEY = 0xE3
    pal = palette_image(exclude=KEY)
    frames = []
    for i in range(cols * rows):
        fx, fy = (i % COLS) * FR, (i // COLS) * FR
        f = sheet.crop((fx, fy, fx + FR, fy + FR))
        if f.getchannel("A").getbbox() is None:
            break  # the sheet's last row is not full; stop at the first empty frame
        rgb = Image.new("RGB", f.size, (0, 0, 0))
        rgb.paste(f, (0, 0), f)
        q = rgb.quantize(palette=pal, dither=Image.Dither.NONE).tobytes()
        a = f.getchannel("A").tobytes()
        frames.append(bytes(q[k] if a[k] >= 128 else KEY for k in range(FR * FR)))

    said, said_count = words(os.path.join(d, "lines.txt"))

    HEAD = 128
    bg_off = HEAD
    fr_off = bg_off + len(bg_bytes)
    tx_off = fr_off + len(frames) * FR * FR
    body = bg_bytes + b"".join(frames) + said
    crc = zlib.crc32(body) & 0xFFFFFFFF
    head = struct.pack("<4sHHHHIHHHBBII24s40sII", b"SQPK", 1, HEAD, BG_W, BG_H, bg_off,
                       FR, FR, len(frames), KEY, KIND_ALLEY, fr_off, crc, NAME, CREDIT,
                       tx_off, len(said))
    head += b"\0" * (HEAD - len(head))
    out = os.path.join(d, "ALLEYCAT.PAK")
    with open(out, "wb") as f:
        f.write(head + body)
    print("%s: %d bytes, background %dx%d, %d frames, %d lines (%d bytes), crc %08x"
          % (out, HEAD + len(body), BG_W, BG_H, len(frames), said_count, len(said), crc))


if __name__ == "__main__":
    main()
