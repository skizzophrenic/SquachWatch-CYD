#!/usr/bin/env python3
"""Copy an art pack onto a board's SD card over the USB cable.

    python tools/put_pack.py COM12 packs/alleycat/ALLEYCAT.PAK
    python tools/put_pack.py COM12 --ls

The same thing the flasher page's ADD ART PACKS button does (protocol in
include/art_packs.h). Confirm the port first: python tools/flash_known.py
COM12 --check.
"""
import os
import sys
import time
import zlib

import serial

BLOCK = 256


class Console:
    def __init__(self, port):
        self.s = serial.Serial()
        self.s.port, self.s.baudrate, self.s.timeout = port, 2000000, 0.05
        self.s.dtr = self.s.rts = False   # both low: the board keeps running
        self.s.open()
        self.buf = b""

    def send(self, text):
        self.s.write(text.encode())
        self.s.flush()

    def wait(self, *marks, secs=5.0):
        """Read until one of marks shows up; returns (mark, text before it)."""
        end = time.time() + secs
        while time.time() < end:
            # Whatever is there, or the first byte to come: a plain read(4096)
            # sits out its whole timeout for every short answer.
            self.buf += self.s.read(self.s.in_waiting or 1)
            for m in marks:
                i = self.buf.find(m.encode())
                if i >= 0:
                    before = self.buf[:i]
                    self.buf = self.buf[i + len(m):]
                    return m, before.decode("ascii", "replace")
        return None, ""


def ls(c):
    for _ in range(10):   # the board may still be booting: ask until it answers
        c.send("\nPACK LS\n")
        m, text = c.wait("[pack] ls end", secs=2)
        if m:
            return [l.split("[pack] ", 1)[1] for l in text.splitlines() if "[pack] " in l]
    sys.exit("no answer from the board (wrong port, or it is locked?)")


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    c = Console(sys.argv[1])
    have = ls(c)
    if sys.argv[2] == "--ls":
        print("\n".join(have) or "(no packs)")
        return
    path = sys.argv[2]
    data = open(path, "rb").read()
    name = os.path.splitext(os.path.basename(path))[0].upper()
    crc = zlib.crc32(data) & 0xFFFFFFFF
    c.send("PACK PUT %s %d %08x\n" % (name, len(data), crc))
    m, text = c.wait("[pack] put ready", "[pack] put failed", secs=5)
    if m != "[pack] put ready":
        sys.exit("the board refused: " + (c.wait("\n", secs=1)[1].strip() if m else "no answer"))
    t0 = time.time()
    for off in range(0, len(data), BLOCK):
        c.s.write(data[off:off + BLOCK])
        m, text = c.wait("[pk]", "[pack] put failed", secs=5)
        if m != "[pk]":
            sys.exit("stopped at %d of %d bytes: %s" % (off, len(data), (text + c.buf.decode("ascii", "replace"))[-300:]))
        if off % (BLOCK * 64) == 0:
            print("\r%3d%%" % (off * 100 // len(data)), end="", flush=True)
    m, _ = c.wait("[pack] put done", "[pack] put failed", secs=10)
    rest = c.wait("\n", secs=1)[1].strip()
    print("\r%s %s (%d bytes in %.1f s)" % ("DONE" if m == "[pack] put done" else "FAILED", rest, len(data), time.time() - t0))


if __name__ == "__main__":
    main()
