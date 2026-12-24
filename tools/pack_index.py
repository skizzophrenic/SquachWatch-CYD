#!/usr/bin/env python3
"""Gather every art pack for the flasher site.

    python tools/pack_index.py _site/packs

copies packs/*/*.PAK into the folder and writes packs.json beside them,
which the flasher page's ADD ART PACKS button reads:

    [{"file": "ALLEYCAT.PAK", "name": "ALLEY CAT", "credit": "ART BY ALLEY CAT",
      "size": 210516, "crc": "1a2b3c4d", "body_crc": "6706ac69"}, ...]

crc is the whole file's CRC-32 (what PACK PUT checks it against); body_crc
is the one in the pack's header (what PACK LS reports), so the page can
tell a board that already has this exact pack.

The 3D outfits (kind 2, tools/make_outfits.py) go in a list of their own,
outfits.json: only the boards that show the 3D Squachy want them, and firmware
from before them takes everything packs.json names.
"""
import glob
import json
import os
import shutil
import struct
import sys
import zlib


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "_site/packs"
    os.makedirs(out, exist_ok=True)
    index, outfits = [], []
    for path in sorted(glob.glob("packs/*/*.PAK")):
        data = open(path, "rb").read()
        if data[:4] != b"SQPK" or len(data) < 128:
            print("skipped %s: not a pack" % path)
            continue
        body_crc = struct.unpack_from("<I", data, 28)[0]
        name = data[32:56].split(b"\0")[0].decode("ascii", "replace")
        credit = data[56:96].split(b"\0")[0].decode("ascii", "replace")
        f = os.path.basename(path).upper()
        shutil.copy(path, os.path.join(out, f))
        (outfits if data[23] == 2 else index).append({"file": f, "name": name, "credit": credit, "size": len(data),
                      "crc": "%08x" % (zlib.crc32(data) & 0xFFFFFFFF), "body_crc": "%08x" % body_crc})
        print("%s: %s, %d bytes" % (f, name, len(data)))
    with open(os.path.join(out, "packs.json"), "w") as fp:
        json.dump(index, fp, indent=1)
    with open(os.path.join(out, "outfits.json"), "w") as fp:
        json.dump(outfits, fp, indent=1)


if __name__ == "__main__":
    main()
