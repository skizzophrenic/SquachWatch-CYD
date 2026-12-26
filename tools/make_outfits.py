#!/usr/bin/env python3
"""Build the 3D outfits' art pack (packs/outfits/OUTFITS.PAK).

    python tools/make_outfits.py <renders> [preview.png]

reads   <renders>/w_<name>/f_0000.png .. f_0012.png, 240x320, see-through
        around him, his shades' glass a flat magenta (sw_blender/scenes/dnd/
        wear.py): 0 quiet, 1-3 talking, 4-11 the walk to the right, 12 arms up
writes  packs/outfits/OUTFITS.PAK

Every outfit is cut down to 31 of the screen's own 256 colors (RGB332) and
squeezed (raw deflate). A board unpacks the one he is wearing into its PSRAM
(src/outfit_pack.cpp).

File layout (little-endian). The first 128 bytes are the header every art
pack has (tools/make_pack.py), so the shelf, the cable and the WiFi update
handle this one like any other:

    0   "SQPK"    4 u16 version = 1    6 u16 header size = 128
    20  u16 outfits    23 u8 kind = 2 (3D OUTFITS)
    24  u32 offset of the table    28 u32 CRC-32 of everything after the header
    32  name, 24 bytes    56 credit, 40 bytes
    table, 96 bytes an outfit:
      0  u8 outfit number (OutfitId)   1 u8 flags   2 u16 width   4 u16 height
      6  u16 zero   8 u32 offset   12 u32 squeezed length
      16 u8 colors[32]: RGB332; 0 is clear, 1 his shades' glass, 2 its shine
      48 u8 top[13]: the row his hat's tip is on, each picture
      61 u8 like[13]: the earlier picture this one is stored against (only
         what changed: the bytes are XORed), 255 for none
      74 u8 foot[13]: how far his soles are above the picture's last row
    then the pictures: 13 of width x height bytes, each a color number.
    He stands on the middle column of his picture.
"""
import glob
import os
import struct
import sys
import zlib
from collections import Counter

from PIL import Image

KIND_OUTFITS = 2
FRAMES = 13
ENTRY = 96
# The order of OutfitId in src/squachy.cpp. test/outfit_pack_test.cpp holds the two together.
OUTFITS = ["", "tanooki", "unicorn", "tinfoil", "shadow", "plumber", "tallbro", "space", "blueblur", "captain", "wolfpelt", "chromewing",
           "voideye", "parka", "shark", "yzzerd", "over9000", "shambler", "th30n3", "stripes", "moth", "redwings"]
FILES = {"yzzerd": "wizard"}          # the scene's own name for him
GLASS, SHINE = 1, 2


def un(v):
    return ((v >> 5) * 255 // 7, (v >> 2 & 7) * 255 // 7, (v & 3) * 85)


ALL = [un(v) for v in range(256)]
SKIN = [(182, 109, 0), (219, 146, 85), (255, 182, 85), (255, 219, 85)]     # his face, on the plain one's own yellows
_memo = {}


def lum(c):
    return c[0] * .3 + c[1] * .59 + c[2] * .11


def dist(a, b):
    return sum(w * (u - v) ** 2 for w, u, v in zip((3, 4, 2), a, b)) ** .5


def near(c):
    k = tuple(x >> 2 for x in c)
    if k not in _memo:
        _memo[k] = min(range(256), key=lambda v: dist(ALL[v], c))
    return _memo[k]


def color(r, g, b, skin):
    """a rendered pixel as RGB332, or 'glass' / 'shine' for his shades"""
    if r > 90 and abs(r - b) < 34 and g < r * .48:
        return "glass"
    l = lum((r, g, b))
    if l < 20:
        return 0
    k = 1.16 + (.16 if 30 < l < 120 else 0)
    c = tuple(min(255, int(v * k)) for v in (r, g, b))
    hi, lo = max(c), min(c)
    if skin and c[0] == hi and c[2] == lo and hi - lo > .33 * hi and lum(c) > 118 and 37 < 60 * (c[1] - c[2]) / (hi - lo) < 58:
        return near(min(SKIN, key=lambda p: abs(lum(p) - lum(c) * 1.22)))
    return near(c)


def outfit(path, name):
    files = sorted(glob.glob(os.path.join(path, "f_*.png")))
    assert len(files) == FRAMES, "%s: %d pictures" % (path, len(files))
    F = [Image.open(f).convert("RGBA") for f in files]
    solid = [f.getchannel("A").point(lambda a: 255 if a >= 120 else 0).getbbox() for f in F]
    mid = F[0].width // 2
    half = max(max(mid - b[0], b[2] - mid) for b in solid)
    top, bot = min(b[1] for b in solid), max(b[3] for b in solid)
    W, H = half * 2, bot - top
    cnt, pics = Counter(), []
    for f in F:
        px, g = f.load(), []
        for y in range(top, bot):
            for x in range(mid - half, mid + half):
                r, gr, b, a = px[x, y] if 0 <= x < f.width else (0, 0, 0, 0)
                v = None if a < 120 else color(r, gr, b, name != "voideye")
                if v == "glass" and name in ("voideye", "th30n3"):
                    v = near((r, gr, b))
                g.append(v)
                if v is not None:
                    cnt[v] += 1
        pics.append(g)
    cnt.pop("glass", None)
    keep = [c for c, _ in cnt.most_common(12)]
    while len(keep) < min(29, len(cnt)):       # a lot of it, or like nothing else he has
        rest = [c for c in cnt if c not in keep and cnt[c] > 60] or [c for c in cnt if c not in keep]
        keep.append(max(rest, key=lambda c: cnt[c] ** .4 * min(dist(ALL[c], ALL[d]) for d in keep)))
    num = {c: 3 + (keep.index(c) if c in keep else min(range(len(keep)), key=lambda i: dist(ALL[keep[i]], ALL[c]))) for c in cnt}
    num[None], num["glass"] = 0, GLASS
    raw = bytearray(num[v] for g in pics for v in g)
    # The glass's edge against its own glint comes out pinkish: those are the shine.
    if name not in ("voideye", "th30n3"):
        for i in range(FRAMES):
            for y in range(H):
                at = (i * H + y) * W
                for x in range(1, W - 1):
                    n = raw[at + x]
                    if n > 2 and (raw[at + x - 1] == GLASS or raw[at + x + 1] == GLASS):
                        c = ALL[keep[n - 3]]
                        if c[0] > 120 and c[2] > 120 and c[1] < 200 and c[1] + 30 < min(c[0], c[2]):
                            raw[at + x] = SHINE
    tops = []
    for i in range(FRAMES):
        first = next(k for k in range(H * W) if raw[i * H * W + k])
        tops.append(min(255, first // W))
    # Most poses are most of another one: talking only moves his mouth, and the
    # walk goes back the way it came.
    P = [bytes(raw[i * W * H:(i + 1) * W * H]) for i in range(FRAMES)]
    like, store = [], []
    for i in range(FRAMES):
        best, ref = sum(1 for v in P[i] if v) * .55, 255
        for j in range(i):
            n = sum(1 for a, b in zip(P[i], P[j]) if a != b)
            if n < best:
                best, ref = n, j
        like.append(ref)
        store.append(P[i] if ref == 255 else bytes(a ^ b for a, b in zip(P[i], P[ref])))
    z = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    packed = z.compress(b"".join(store)) + z.flush()
    pal = bytes([0, 0b00000101, 0b01010011] + keep + [0] * (29 - len(keep)))
    return dict(w=W, h=H, feet=[bot - b[3] for b in solid], pal=pal, tops=tops, like=like, raw=bytes(raw), packed=packed)


def main():
    src = sys.argv[1]
    made = []
    for i, name in enumerate(OUTFITS):
        d = os.path.join(src, "w_" + FILES.get(name, name))
        if name and os.path.isdir(d) and len(glob.glob(d + "/f_*.png")) == FRAMES:
            o = outfit(d, name)
            o["id"], o["name"] = i, name
            made.append(o)
            print("%2d %-11s %3dx%-3d %6d -> %5d" % (i, name, o["w"], o["h"], len(o["raw"]), len(o["packed"])))
    table, body, at = b"", b"", 128 + ENTRY * len(made)
    for o in made:
        table += struct.pack("<BBHHHII", o["id"], 0, o["w"], o["h"], 0, at + len(body), len(o["packed"])) + o["pal"] + bytes(o["tops"]) + bytes(o["like"]) + bytes(o["feet"]) + b"\0" * 9
        body += o["packed"]
    assert len(table) == ENTRY * len(made)
    rest = table + body
    head = struct.pack("<4sHH12xHBBII", b"SQPK", 1, 128, len(made), 0, KIND_OUTFITS, 128, zlib.crc32(rest) & 0xFFFFFFFF)
    head += b"3D OUTFITS".ljust(24, b"\0") + b"SQUACHY, DRESSED, IN 3D".ljust(40, b"\0")
    data = head.ljust(128, b"\0") + rest
    os.makedirs("packs/outfits", exist_ok=True)
    with open("packs/outfits/OUTFITS.PAK", "wb") as f:
        f.write(data)
    print("OUTFITS.PAK: %d outfits, %d bytes, the biggest unpacks to %d" % (len(made), len(data), max(len(o["raw"]) for o in made)))
    assert len(data) <= 0x100000 - 4096, "too big for one shelf slot"
    if len(sys.argv) > 2:
        S = Image.new("RGB", (7 * 250, -(-len(made) // 7) * 270), (20, 10, 48))
        for k, o in enumerate(made):
            for q, f in enumerate((1, 6)):
                im = Image.new("RGBA", (o["w"], o["h"]))
                im.putdata([un(o["pal"][v]) + (255,) if v else (0, 0, 0, 0) for v in o["raw"][f * o["w"] * o["h"]:(f + 1) * o["w"] * o["h"]]])
                im = im.resize((o["w"] * 5 // 8, o["h"] * 5 // 8)) if 0 else im
                x = k % 7 * 250 + 125 - o["w"] // 2
                if q == 0:
                    S.paste(im, (x, k // 7 * 270 + 262 - o["h"]), im)
        S.save(sys.argv[2])


if __name__ == "__main__":
    main()
