#!/usr/bin/env python3
"""SquachWatch Theater: a JPEG reel (version 4) for the S3 boards.

Same 32-byte header as make_reel.py's version 3 ('SQRL', 4, fps, flags 2 =
JPEG, w, h, frame count, 0, data offset 32, 0), then each frame as its size
(4 bytes) and one baseline JPEG. The S3 boards decode it with JPEGDEC.

usage: python -I make_reel_jpeg.py SOURCE OUT.sqr --w 320 --h 192 [--fps 20]
       [--crop W:H:X:Y] [--q 8] [--start S] [--dur S]
"""
import argparse, os, shutil, struct, subprocess, sys, tempfile

ap = argparse.ArgumentParser()
ap.add_argument('src'); ap.add_argument('out')
ap.add_argument('--w', type=int, required=True); ap.add_argument('--h', type=int, required=True)
ap.add_argument('--fps', type=int, default=20)   # S3 standard: every frame on time (2026-12-19)
ap.add_argument('--crop', default='')
ap.add_argument('--q', type=int, default=8, help='ffmpeg -q:v, 2 (best) .. 31')
ap.add_argument('--start', type=float, default=0); ap.add_argument('--dur', type=float, default=0)
ap.add_argument('--ffmpeg', default='ffmpeg')
a = ap.parse_args()
if a.w % 2 or a.h % 2: sys.exit('w and h must be even')

vf = []
if a.crop: vf.append('crop=' + a.crop)
vf += [f'scale={a.w}:{a.h}:flags=lanczos', f'fps={a.fps}', 'format=yuvj420p']
tmp = tempfile.mkdtemp(prefix='reelj_')
try:
    cmd = [a.ffmpeg, '-v', 'error', '-y']
    if a.start: cmd += ['-ss', str(a.start)]
    cmd += ['-i', a.src]
    if a.dur: cmd += ['-t', str(a.dur)]
    cmd += ['-an', '-vf', ','.join(vf), '-c:v', 'mjpeg', '-q:v', str(a.q), os.path.join(tmp, 'f%06d.jpg')]
    subprocess.run(cmd, check=True)
    names = sorted(n for n in os.listdir(tmp) if n.endswith('.jpg'))
    if not names: sys.exit('no frames')
    big = 0
    with open(a.out, 'wb') as out:
        out.write(struct.pack('<4sBBHHHIIIB7x', b'SQRL', 4, a.fps, 2, a.w, a.h, len(names), 0, 32, 0))
        for n in names:
            body = open(os.path.join(tmp, n), 'rb').read()
            big = max(big, len(body))
            out.write(struct.pack('<I', len(body))); out.write(body)
    sz = os.path.getsize(a.out)
    print(f'{a.out}: {a.w}x{a.h} JPEG q{a.q}, {len(names)} frames at {a.fps} fps, {sz} bytes '
          f'({sz * a.fps // len(names) // 1024} KB/s, biggest frame {big})')
finally:
    shutil.rmtree(tmp, ignore_errors=True)
