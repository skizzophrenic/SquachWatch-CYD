"""The CYD movie pack, small: every reel of the HD pack at 10 frames a second.

The HD pack's reels are JPEG at 20 frames a second (make_reel_jpeg.py). The
boards without PSRAM show about 10, so this keeps every other frame and
squeezes it harder (--q): about 5 KB a frame against version 3's 15. The
picture sizes stay the same. A black and white film (--grey NAME) gets the
warm projector tint those boards gave it in version 3. A game's .sqg is
written again, since it says where in the file each clip starts.

usage: python -I make_small_pack.py HD_PACK.zip OUT_FOLDER [--q 14] [--grey a_trip_to_the_moon] [--only NAME]
"""
import argparse, os, struct, subprocess, sys, zipfile
from concurrent.futures import ThreadPoolExecutor

ap = argparse.ArgumentParser()
ap.add_argument('zip'); ap.add_argument('out')
ap.add_argument('--q', type=int, default=14); ap.add_argument('--grey', default='a_trip_to_the_moon')
ap.add_argument('--only', default=''); ap.add_argument('--jobs', type=int, default=4)
a = ap.parse_args()
FPS = 10

def split(blob):
    """The JPEGs of an mjpeg stream (FF D9 is only ever a picture's end)."""
    out = []; at = 0
    while at < len(blob):
        e = blob.index(b'\xff\xd9', at) + 2
        if blob[at:at + 2] != b'\xff\xd8': raise ValueError('not a picture at %d' % at)
        out.append(blob[at:e]); at = e
    return out

def reel(name):
    z = zipfile.ZipFile(a.zip); dst = os.path.join(a.out, *name.split('/')); base = os.path.basename(name)[:-4]
    with z.open(name) as f:
        h = f.read(32); fps, w, hh, n = h[5], *struct.unpack('<HH', h[8:12]), struct.unpack('<I', h[12:16])[0]
        if h[4] != 4 or fps % FPS: return f'{name}: not a {FPS}-able JPEG reel'
        step = fps // FPS; pick = []
        for i in range(n):
            s = struct.unpack('<I', f.read(4))[0]; b = f.read(s)
            if i % step == 0: pick.append(b)
    vf = ['-vf', 'format=gray,format=rgb24,colorchannelmixer=gg=0.9375:bb=0.8125,format=yuvj420p'] if base in a.grey.split(',') else []
    body = []
    for k in range(0, len(pick), 1200):
        r = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'mjpeg', '-i', '-', *vf, '-c:v', 'mjpeg', '-threads', '1', '-huffman', 'optimal', '-q:v', str(a.q),
                            '-pix_fmt', 'yuvj420p', '-fps_mode', 'passthrough', '-f', 'mjpeg', '-'], input=b''.join(pick[k:k + 1200]), capture_output=True)
        got = split(r.stdout)
        if r.returncode or len(got) != len(pick[k:k + 1200]): raise SystemExit(f'{name}: {len(got)} of {len(pick[k:k+1200])} frames {r.stderr[-300:]}')
        body += got
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    offs = []; at = 32
    with open(dst, 'wb') as o:
        o.write(struct.pack('<4sBBHHHIIIB7x', b'SQRL', 4, FPS, 2, w, hh, len(body), 0, 32, 0))
        for b in body: offs.append(at); o.write(struct.pack('<I', len(b)) + b); at += 4 + len(b)
    g = name[:-4] + '.sqg'
    if g in z.namelist():
        L = z.read(g).decode().split('\n')
        for i, l in enumerate(L):
            if l.startswith('N '):
                t0, t1 = l.split()[1:3]; k = -(-int(t0) * FPS // 1000)
                if int(t0) % (1000 // FPS): print(f'{g}: a clip starts at {t0} ms, between frames')
                L[i] = f'N {t0} {t1} {k} {offs[k]}'
        open(dst[:-4] + '.sqg', 'w', newline='').write('\n'.join(L))
    big = max(map(len, body))
    return f'{base}: {len(body)} frames, {at / 1e6:.1f} MB, {at / len(body) / 1024:.1f} KB a frame, biggest {big}'

names = zipfile.ZipFile(a.zip).namelist()
reels = [n for n in names if n.endswith('.sqr') and a.only in n]
with ThreadPoolExecutor(a.jobs) as ex:
    for m in ex.map(reel, reels): print(m, flush=True)
if not a.only:
    for n in names:   # the words go as they are: they are by time, not by frame. (Sound stays with the HD pack.)
        if n.startswith('theater/') and n.endswith(('.txt', '.cap')): zipfile.ZipFile(a.zip).extract(n, a.out)
