"""SquachWatch Theater reel, version 3 (.sqr): 4-bit pictures, squeezed.

Every pixel is 4 bits (16 shades). Each is predicted from its left, upper and
upper-left neighbours (the LOCO-I "median" predictor), and the difference,
mod 16, is written with a Huffman code made for that frame. Nothing is lost
against plain 4-bit, and a frame is about half the size.

Colour (--color): the 4-bit picture is brightness (Y); the colour is two more
4-bit planes (Cb, Cr) at half width and half height, squeezed the same way
with a code of their own. Rows go Y 2j, Y 2j+1, Cb j, Cr j, so the board can
draw two rows at a time with no frame held in memory.

File: a 32-byte header ('SQRL', 3, fps, flags (1 = colour), w, h, frame
count, 0, data offset 32, chroma step, pad), then each frame as a 4-byte size
and that many bytes: 8 bytes of Y code lengths (two symbols a byte, symbol
2k in the high nibble), 8 more for the colour planes if colour, then the bits
(MSB first), padded to a byte.

usage: python -I make_reel3.py IN.mp4 OUT.sqr [--w 260 --h 200 --fps 12 --crop W:H:X:Y --color] [--check N]
"""
import argparse, heapq, struct, subprocess, sys
import numpy as np

ap = argparse.ArgumentParser()
ap.add_argument('src'); ap.add_argument('out')
ap.add_argument('--w', type=int, default=260); ap.add_argument('--h', type=int, default=200)
ap.add_argument('--fps', type=int, default=12)
ap.add_argument('--crop', default='468:360:6:0')
ap.add_argument('--pre', default='')
ap.add_argument('--color', action='store_true')
ap.add_argument('--step', type=int, default=12, help='chroma step: Cb/Cr = (c - 8) * step')
ap.add_argument('--start', type=float, default=0); ap.add_argument('--secs', type=float, default=0)
ap.add_argument('--check', type=int, default=0, help='decode the first N frames back and compare')
a = ap.parse_args()
assert a.w % 2 == 0 and a.h % 2 == 0

def med(q):
    """MED prediction of each pixel from already-decoded neighbours."""
    h, w = q.shape
    p = np.zeros_like(q)
    A = q[:, :-1]; B = q[:-1, :]
    p[0, 1:] = q[0, :-1]                    # first row: the left one
    p[1:, 0] = q[:-1, 0]                    # first column: the one above
    p[0, 0] = 8
    a_ = q[1:, :-1]; b_ = q[:-1, 1:]; c_ = q[:-1, :-1]
    mx = np.maximum(a_, b_); mn = np.minimum(a_, b_)
    p[1:, 1:] = np.where(c_ >= mx, mn, np.where(c_ <= mn, mx, a_ + b_ - c_))
    return (q - p) % 16

def lengths(counts):
    c = counts.astype(np.int64).copy()
    while True:
        hp = [(int(v), s, [s]) for s, v in enumerate(c) if v]
        L = [0] * 16
        if len(hp) == 1: L[hp[0][2][0]] = 1; return L
        heapq.heapify(hp); k = 16
        while len(hp) > 1:
            c1, _, s1 = heapq.heappop(hp); c2, _, s2 = heapq.heappop(hp)
            for s in s1 + s2: L[s] += 1
            heapq.heappush(hp, (c1 + c2, k, s1 + s2)); k += 1
        if max(L) <= 15: return L
        c = np.where(c > 0, c // 2 + 1, 0)

def canon(L):
    code = 0; codes = [0] * 16
    for ln in range(1, 16):
        for s in range(16):
            if L[s] == ln: codes[s] = code; code += 1
        code <<= 1
    return codes

def pack_lengths(L): return bytes((L[2 * k] << 4) | L[2 * k + 1] for k in range(8))

def bits_of(sym, L, codes):
    Ls = np.array(L, np.int64)[sym]; Cs = np.array(codes, np.int64)[sym]
    left = (Cs << (16 - Ls)).astype('>u2')
    b = np.unpackbits(left.view(np.uint8)).reshape(-1, 16)
    return b[np.arange(16)[None, :] < Ls[:, None]]

vf = f"crop={a.crop},fps={a.fps},{a.pre}scale={a.w}:{a.h}:flags=lanczos"
fmt = 'rgb24' if a.color else 'gray'
cmd = ['ffmpeg', '-v', 'error']
if a.start: cmd += ['-ss', str(a.start)]
cmd += ['-i', a.src]
if a.secs: cmd += ['-t', str(a.secs)]
cmd += ['-an', '-vf', vf, '-f', 'rawvideo', '-pix_fmt', fmt, '-']
proc = subprocess.Popen(cmd, stdout=subprocess.PIPE)
ch = 3 if a.color else 1
fs = a.w * a.h * ch
q4 = lambda v: np.clip((v.astype(np.int32) * 15 + 127) // 255, 0, 15).astype(np.int16)

out = open(a.out, 'wb')
out.write(struct.pack('<4sBBHHHIIIB7x', b'SQRL', 3, a.fps, 1 if a.color else 0, a.w, a.h, 0, 0, 32, a.step))
n = 0; total = 0; checks = []
while True:
    buf = proc.stdout.read(fs)
    if len(buf) < fs: break
    f = np.frombuffer(buf, np.uint8).reshape(a.h, a.w, ch).astype(np.float32)
    if a.color:
        R, G, B = f[..., 0], f[..., 1], f[..., 2]
        Y = 0.299 * R + 0.587 * G + 0.114 * B
        Cb = -0.168736 * R - 0.331264 * G + 0.5 * B
        Cr = 0.5 * R - 0.418688 * G - 0.081312 * B
        Yq = q4(np.round(Y))
        sub = lambda c: c.reshape(a.h // 2, 2, a.w // 2, 2).mean(axis=(1, 3))
        Uq = np.clip(np.round(sub(Cb) / a.step) + 8, 0, 15).astype(np.int16)
        Vq = np.clip(np.round(sub(Cr) / a.step) + 8, 0, 15).astype(np.int16)
        ry, ru, rv = med(Yq), med(Uq), med(Vq)
        Ly = lengths(np.bincount(ry.ravel(), minlength=16))
        Lc = lengths(np.bincount(np.concatenate([ru.ravel(), rv.ravel()]), minlength=16))
        cy, cc = canon(Ly), canon(Lc)
        parts = []
        for j in range(a.h // 2):
            parts.append(bits_of(ry[2 * j], Ly, cy)); parts.append(bits_of(ry[2 * j + 1], Ly, cy))
            parts.append(bits_of(ru[j], Lc, cc)); parts.append(bits_of(rv[j], Lc, cc))
        body = pack_lengths(Ly) + pack_lengths(Lc) + np.packbits(np.concatenate(parts)).tobytes()
        if n < a.check: checks.append((body, Yq, Uq, Vq))
    else:
        Yq = q4(f[..., 0])
        ry = med(Yq)
        Ly = lengths(np.bincount(ry.ravel(), minlength=16)); cy = canon(Ly)
        body = pack_lengths(Ly) + np.packbits(bits_of(ry.ravel(), Ly, cy)).tobytes()
        if n < a.check: checks.append((body, Yq, None, None))
    out.write(struct.pack('<I', len(body))); out.write(body)
    n += 1; total += 4 + len(body)
out.seek(12); out.write(struct.pack('<I', n)); out.close()
print(f"frames {n}  {n / a.fps / 60:.1f} min  {(32 + total) / 1e6:.1f} MB  avg {total / max(n, 1) / 1024:.1f} KB/frame  {total / max(n, 1) * a.fps / 1024:.0f} KB/s  {'colour' if a.color else 'grey'}")

# ---- a reference decoder, as the board does it, for --check ----
def unL(b): return [v for x in b for v in (x >> 4, x & 15)]
class Bits:
    def __init__(s, b): s.b = b; s.i = 0
    def bit(s):
        v = (s.b[s.i >> 3] >> (7 - (s.i & 7))) & 1; s.i += 1; return v
class Huff:
    def __init__(s, L):
        s.count = [0] * 16; s.first = [0] * 16; s.off = [0] * 16; s.sym = []
        for ln in range(1, 16):
            for v in range(16):
                if L[v] == ln: s.sym.append(v)
        for v in range(16):
            if L[v]: s.count[L[v]] += 1
        code = 0; o = 0
        for ln in range(1, 16):
            s.first[ln] = code; s.off[ln] = o; o += s.count[ln]; code = (code + s.count[ln]) << 1
    def get(s, r):
        code = 0
        for ln in range(1, 16):
            code = (code << 1) | r.bit()
            if code - s.first[ln] < s.count[ln] and code >= s.first[ln]: return s.sym[s.off[ln] + code - s.first[ln]]
        raise ValueError('bad code')
def unrow(hf, r, prev, w, first):
    row = [0] * w
    for x in range(w):
        if first: p = 8 if x == 0 else row[x - 1]
        elif x == 0: p = prev[0]
        else:
            A, B, C = row[x - 1], prev[x], prev[x - 1]
            p = min(A, B) if C >= max(A, B) else max(A, B) if C <= min(A, B) else A + B - C
        row[x] = (p + hf.get(r)) % 16
    return row
for k, (body, Yq, Uq, Vq) in enumerate(checks):
    hy = Huff(unL(body[:8]))
    if Uq is None:
        r = Bits(body[8:]); prev = None; ok = True
        for y in range(a.h):
            row = unrow(hy, r, prev, a.w, y == 0); ok &= row == list(Yq[y]); prev = row
    else:
        hc = Huff(unL(body[8:16])); r = Bits(body[16:]); py = pu = pv = None; ok = True
        for j in range(a.h // 2):
            r0 = unrow(hy, r, py, a.w, j == 0); r1 = unrow(hy, r, r0, a.w, False)
            u = unrow(hc, r, pu, a.w // 2, j == 0); v = unrow(hc, r, pv, a.w // 2, j == 0)
            ok &= r0 == list(Yq[2 * j]) and r1 == list(Yq[2 * j + 1]) and u == list(Uq[j]) and v == list(Vq[j])
            py, pu, pv = r1, u, v
    print('check frame', k, 'OK' if ok else 'MISMATCH')
