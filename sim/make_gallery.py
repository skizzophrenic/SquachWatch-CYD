#!/usr/bin/env python3
"""Renders the outfit gallery in the firmware's README.

    python3 make_gallery.py --render-only   # under WSL, after `make`
    python  make_gallery.py --encode-only   # wherever Pillow is installed

Same split as make_demo.py, and for the same reason: the emulator builds
under WSL and Pillow generally is not installed there.

Every costume in the game, drawn by the firmware rather than posed by hand.
That is worth doing precisely because almost no firmware project can: it
needs a renderer that runs without the hardware, which is what sim/ is.

The point is that this cannot go stale quietly. Add a costume and re-run
this, and it appears. Change how one looks and it changes here too. A
hand-assembled sheet of screenshots starts lying the first time somebody
touches drawBody() and never says so.
"""
import os, subprocess, sys, glob, shutil

HERE = os.path.dirname(os.path.abspath(__file__))
OUT  = os.path.join(HERE, "out", "gallery")
PNG  = os.path.join(HERE, "..", "docs", "outfits.png")

# Read straight out of the firmware rather than duplicated here, so a
# renamed or newly added costume cannot silently disagree with its picture.
SRC = os.path.join(HERE, "..", "src", "squachy.cpp")

# SNOWFALL, for contrast rather than for looks. A dark backdrop was the
# obvious pick and it is wrong: SHADOW is a black silhouette and CAPTAIN's
# tricorn is black, so against TERMINAL LOG both of them vanished and the
# two panels showed a pair of floating sunglasses. This has a night sky
# behind his head and a white snow band under his feet, so the dark
# costumes read against the snow and the bright ones read against the sky.
FRAMES = 205                  # past the colors a fresh unlock flashes through
# The ones whose trick happens at another moment.
WHEN  = {"TALL BRO": 285, "BLUE BLUR": 340, "MOTH HOOD": 220}
COLS  = 6
ZOOM  = 1
CROP  = (0, 0, 196, 196)      # the emulator's "solo" screen: him alone, head to toe
PAPER = (34, 24, 54)          # what that screen's flat backdrop is swapped for


def outfit_names():
    txt = open(SRC, encoding="utf-8", errors="replace").read()
    start = txt.index("static const OutfitDef OUTFITS[]")
    body  = txt[start:txt.index("};", start)]
    names = []
    for line in body.splitlines():
        line = line.strip()
        if line.startswith("{ \""):
            names.append(line.split('"')[1])
    return names


def render(names):
    if not os.path.exists(os.path.join(HERE, "squachsim")):
        sys.exit("squachsim not built -- run `make` first")
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT, exist_ok=True)
    for i, name in enumerate(names):
        cmd = ("SQUACHSIM_SOLOSCALE=2.3 SQUACHSIM_SOLOFEET=186 ./squachsim solo %s/o%02d.png "
               "--size 196x196 --outfit %d --frames %d" % (OUT, i, i, WHEN.get(name, FRAMES)))
        print(cmd)
        if subprocess.call(cmd, shell=True, cwd=HERE,
                           stdout=subprocess.DEVNULL) != 0:
            sys.exit("render failed at outfit %d" % i)


def encode(names):
    from PIL import Image, ImageDraw
    shots = sorted(glob.glob(os.path.join(OUT, "o*.png")))
    if len(shots) != len(names):
        sys.exit("have %d frames for %d outfits -- render first"
                 % (len(shots), len(names)))

    cw, ch = (CROP[2] - CROP[0]) * ZOOM, (CROP[3] - CROP[1]) * ZOOM
    label_h = 16
    pad = 6
    rows = (len(names) + COLS - 1) // COLS
    W = COLS * (cw + pad) + pad
    H = rows * (ch + label_h + pad) + pad

    sheet = Image.new("RGB", (W, H), (10, 8, 16))
    d = ImageDraw.Draw(sheet)
    key = Image.open(shots[0]).convert("RGB").getpixel((0, 0))
    for i, (shot, name) in enumerate(zip(shots, names)):
        im = Image.open(shot).convert("RGB").crop(CROP)
        im.putdata([PAPER if p == key else p for p in im.getdata()])
        im = im.resize((cw, ch), Image.NEAREST)
        x = pad + (i % COLS) * (cw + pad)
        y = pad + (i // COLS) * (ch + label_h + pad)
        sheet.paste(im, (x, y))
        # NONE is the only one that is not a costume, so it is labelled for
        # what it actually is rather than by its enum name.
        text = "no outfit" if name == "NONE" else name.lower()
        d.text((x + 2, y + ch + 3), text, fill=(210, 190, 235))

    os.makedirs(os.path.dirname(PNG), exist_ok=True)
    sheet.save(PNG, optimize=True)
    print("%d outfits, %dx%d -> %s (%d KB)"
          % (len(names), W, H, os.path.normpath(PNG),
             os.path.getsize(PNG) // 1024))


if __name__ == "__main__":
    names = outfit_names()
    if "--encode-only" not in sys.argv:
        render(names)
    if "--render-only" not in sys.argv:
        encode(names)
