#!/usr/bin/env python3
"""SquachWatch Theater: a choose-your-path game reel.

Every clip of a story is cut (or drawn, for a title card), the clips are
put back to back into one reel, and a game file beside it says where each
clip is and what happens at its end:

  OUT.sqr   the reel (version 3 for the CYD, version 4 JPEG with --hd)
  OUT.sqg   the game: clips, questions, choices, timers, endings
  OUT.txt   the gang's lines over each clip (the theater's riff file)

The story is a JSON file:
  { "title": "HACK THE PLANET", "year": "1997", "end": "...",
    "clips": [
      { "id": "intro", "card": ["INT. THE VAN", "NIGHT, 1997"], "secs": 6,
        "say": [[0.5, "SQUACHY", "TONIGHT WE HACK THE PLANET."]], "next": "tower" },
      { "id": "brief", "src": "dream.mp4", "from": 208, "secs": 9,
        "ask": "HOW DO WE GET IN?",
        "picks": [["DUMPSTER DIVE", "dumpster"], ["SEND THE EMAIL", "news", "email"]],
        "timer": [6, "traced"] },
      { "id": "traced", "card": ["BUSTED"], "secs": 5, "ending": "TRACED" },
      { "id": "email", ..., "flag": "email" } ] }
The first clip is the start. A pick's third part is a flag it needs (a
word), or {"need": [flags], "give": flag, "heat": n}: shown only with every
needed flag, it gives its flag and moves the heat. A clip can also have
"flag" (set when it plays), "heat" (added when it plays), "check": [n, to]
(heat n or more: off to clip "to" instead), "mash": n (its one choice takes
n taps). A "say" line's fourth part, "flag" or "!flag", shows it only with
or without that flag; {SEEN1}, {SEEN2} and {TAG} in a line are filled in
by the board from what it has seen.

Hidden tap spots: "spots": [[t0, t1, x, y, w, h, flag, name, to], ...] on a
clip: a tap inside the box (film pixels, 280x210) between t0 and t1 (seconds
into the clip) gives the flag quietly, with a FOUND card naming it (name may
be ""); `to` (optional) jumps to that clip as well. Keep boxes in the top 60%:
the back row's heads cover the rest.
Hold to hide: "hold": [t0, t1, fail]: the player keeps a finger on the screen
from t0 to t1 or goes off to clip "fail".
Remembered endings: a need or a "say" flag written "seen:CLIPID" is set at a
run's start when this board has already reached that ending clip; "seen:any"
when it has reached any ending. A second play can open new choices and lines.

"clear": true keeps the back row's heads down for the whole clip, so they
don't cover words in the picture. Title cards and clips filmed from the
show (a "src" under a sim/ folder) get it by themselves; "clear": false
turns it off for one of them.

usage: python -I make_game.py STORY.json OUT_BASE [--hd] [--w 280 --h 210]
"""
import argparse, json, math, os, shutil, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument('story'); ap.add_argument('out')
ap.add_argument('--hd', action='store_true', help='a JPEG reel for the S3 boards (20 fps)')
ap.add_argument('--w', type=int, default=280); ap.add_argument('--h', type=int, default=210)
ap.add_argument('--fps', type=int, default=0)
ap.add_argument('--font', default='C:/Windows/Fonts/consolab.ttf')
a = ap.parse_args()
fps = a.fps or (20 if a.hd else 12)
st = json.load(open(a.story, encoding='utf-8'))
base_dir = os.path.dirname(os.path.abspath(a.story))
clips = st['clips']
ids = {c['id']: i for i, c in enumerate(clips)}
def popt(p):
    """A pick's needs, flag given and heat."""
    o = p[2] if len(p) > 2 else None
    if o is None: return [], None, 0
    if isinstance(o, str): return [o], None, 0
    need = o.get('need', []); need = [need] if isinstance(need, str) else need
    return need, o.get('give'), int(o.get('heat', 0))
flags = {}
def addflag(f):
    if f and f not in flags: flags[f] = len(flags) + 1
for c in clips:
    addflag(c.get('flag'))
    for p in c.get('picks', []): addflag(popt(p)[1])
    for sp in c.get('spots', []): addflag(sp[6])
endorder = [c['id'] for c in clips if c.get('ending')]   # the board numbers endings in clip order
seen = {}                                                # "seen:X" flag -> ending index (-1: any)
for c in clips:
    want = [f for p in c.get('picks', []) for f in popt(p)[0]] + [sy[3].lstrip('!') for sy in c.get('say', []) if len(sy) > 3]
    for f in want:
        if f.startswith('seen:'):
            e = f[5:]
            if e != 'any' and e not in endorder: sys.exit(f'{c["id"]}: {f}: no ending clip called {e}')
            seen[f] = -1 if e == 'any' else endorder.index(e)
            addflag(f)
if len(flags) > 31: sys.exit('at most 31 flags')
for c in clips:   # every name a clip points at has to exist
    for t in [c.get('next')] + [p[1] for p in c.get('picks', [])] + [(c.get('timer') or [0, None])[1]]:
        if t and t not in ids: sys.exit(f'{c["id"]}: no clip called {t}')
    if c.get('check') and c['check'][1] not in ids: sys.exit(f'{c["id"]}: no clip called {c["check"][1]}')
    for p in c.get('picks', []):
        for f in popt(p)[0]:
            if f not in flags: sys.exit(f'{c["id"]}: nothing gives the flag {f}')
    for sy in c.get('say', []):
        if len(sy) > 3 and sy[3].lstrip('!') not in flags: sys.exit(f'{c["id"]}: nothing gives the flag {sy[3]}')
    if c.get('mash') and len(c.get('picks', [])) != 1: sys.exit(f'{c["id"]}: a mash has one pick')
    if len(c.get('spots', [])) > 3: sys.exit(f'{c["id"]}: at most 3 spots a clip')
    for sp in c.get('spots', []):
        if len(sp) > 8 and sp[8] not in ids: sys.exit(f'{c["id"]}: no clip called {sp[8]}')
        if sp[3] + sp[5] > 210 * 0.62: print(f'warning: {c["id"]}: a spot reaches under the heads')
        if not (0 <= sp[0] < sp[1] <= c['secs']): sys.exit(f'{c["id"]}: a spot is outside the clips time')
    if c.get('hold'):
        h = c['hold']
        if h[2] not in ids: sys.exit(f'{c["id"]}: no clip called {h[2]}')
        if not (0 <= h[0] < h[1] <= c['secs']): sys.exit(f'{c["id"]}: the hold is outside the clip')
    if not (c.get('next') or c.get('picks') or c.get('ending')): sys.exit(f'{c["id"]}: needs next, picks or ending')

def card(path, lines, w, h):
    """A title card: the show's dark purple, a big first line, small ones under."""
    from PIL import Image, ImageDraw, ImageFont
    S = 4
    im = Image.new('RGB', (w * S, h * S), (22, 10, 34))
    d = ImageDraw.Draw(im)
    for y in range(0, h * S, 3 * S): d.line([(0, y), (w * S, y)], fill=(30, 16, 46))   # scan lines
    big = ImageFont.truetype(a.font, 30 * S); small = ImageFont.truetype(a.font, 14 * S)
    rows = [(lines[0], big, (255, 61, 139))] + [(l, small, (241, 239, 255)) for l in lines[1:]]
    tot = sum(f.getbbox(t)[3] + 8 * S for t, f, _ in rows)
    y = (h * S - tot) // 2
    for t, f, col in rows:
        size = f.size
        while d.textlength(t, font=f) > w * S * 0.9 and size > 8 * S:
            size -= S; f = ImageFont.truetype(a.font, size)
        x = (w * S - d.textlength(t, font=f)) // 2
        d.text((x + S * 2, y + S * 2), t, font=f, fill=(0, 0, 0))
        d.text((x, y), t, font=f, fill=col)
        y += f.getbbox(t)[3] + 8 * S
    im.resize((w, h), Image.LANCZOS).save(path)

tmp = tempfile.mkdtemp(prefix='game_')
try:
    lst = []; counts = []
    vf_fit = f'scale={a.w}:{a.h}:force_original_aspect_ratio=increase:flags=lanczos,crop={a.w}:{a.h}'
    for i, c in enumerate(clips):
        n = max(1, round(c['secs'] * fps)); counts.append(n)
        out = os.path.join(tmp, f'c{i:03d}.mp4')
        enc = ['-an', '-frames:v', str(n), '-c:v', 'libx264', '-crf', '12', '-preset', 'fast', '-pix_fmt', 'yuv420p', '-r', str(fps), out]
        if 'card' in c:
            png = os.path.join(tmp, f'c{i:03d}.png'); card(png, c['card'], a.w, a.h)
            cmd = ['ffmpeg', '-v', 'error', '-y', '-loop', '1', '-framerate', str(fps), '-i', png, '-vf', f'fps={fps}'] + enc
        else:
            src = c['src'] if os.path.isabs(c['src']) else os.path.join(base_dir, c['src'])
            vf = (c['crop'] + ',' if c.get('crop') else '') + f'fps={fps},' + vf_fit
            cmd = ['ffmpeg', '-v', 'error', '-y', '-ss', str(c['from']), '-i', src, '-vf', vf] + enc
        subprocess.run(cmd, check=True)
        lst.append(f"file '{out.replace(os.sep, '/')}'")
    open(os.path.join(tmp, 'list.txt'), 'w').write('\n'.join(lst) + '\n')
    allv = os.path.join(tmp, 'all.mp4')
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'concat', '-safe', '0', '-i', os.path.join(tmp, 'list.txt'), '-c', 'copy', allv], check=True)
    reel = a.out + '.sqr'
    if a.hd:
        subprocess.run([sys.executable, '-I', os.path.join(HERE, 'make_reel_jpeg.py'), allv, reel, '--w', str(a.w), '--h', str(a.h), '--fps', str(fps)], check=True)
    else:
        subprocess.run([sys.executable, '-I', os.path.join(HERE, 'make_reel.py'), allv, reel, '--w', str(a.w), '--h', str(a.h), '--fps', str(fps),
                        '--crop', f'{a.w}:{a.h}:0:0', '--color'], check=True)
finally:
    shutil.rmtree(tmp, ignore_errors=True)

# where each frame is in the reel
data = open(reel, 'rb').read()
nfr = struct.unpack_from('<I', data, 12)[0]; off = struct.unpack_from('<I', data, 20)[0]
offs = []
for _ in range(nfr):
    offs.append(off); off += 4 + struct.unpack_from('<I', data, off)[0]
if nfr != sum(counts): sys.exit(f'the reel has {nfr} frames, the clips {sum(counts)}: a clip came out short')

g = [f'# GAME: {st["title"]}'] + [f'R {e} {flags[f]}' for f, e in seen.items()]
riffs = [f'# TITLE: {st["title"]}', f'# YEAR: {st.get("year", "")}', f'# END: {st.get("end", "THANKS FOR PLAYING.")}']
f0 = 0
for i, c in enumerate(clips):
    n = counts[i]
    start = math.ceil(f0 * 1000 / fps); end = (f0 + n) * 1000 // fps
    g.append(f'N {start} {end} {f0} {offs[f0]}')
    if c.get('flag'): g.append(f'F {flags[c["flag"]]}')
    if c.get('heat'): g.append(f'H {int(c["heat"])}')
    if c.get('check'): g.append(f'C {int(c["check"][0])} {ids[c["check"][1]]}')
    if c.get('mash'): g.append(f'M {int(c["mash"])}')
    if c.get('ask'): g.append(f'A {c["ask"]}')
    for p in c.get('picks', []):
        need, give, heat = popt(p)
        mask = sum(1 << flags[f] for f in need)
        g.append(f'P {ids[p[1]]} {mask} {flags[give] if give else 0} {heat} {p[0]}')
    if c.get('timer'): g.append(f'T {c["timer"][0]} {ids[c["timer"][1]]}')
    for sp in c.get('spots', []):
        g.append(f'S {int(sp[0] * 1000)} {int(sp[1] * 1000)} {sp[2]} {sp[3]} {sp[4]} {sp[5]} {flags[sp[6]]} {ids[sp[8]] if len(sp) > 8 else -1} {sp[7]}'.rstrip())
    if c.get('hold'): g.append(f'D {int(c["hold"][0] * 1000)} {int(c["hold"][1] * 1000)} {ids[c["hold"][2]]}')
    if c.get('next'): g.append(f'X {ids[c["next"]]}')
    if c.get('ending'): g.append(f'E {c["ending"]}')
    if c.get('clear', 'card' in c or '/sim/' in '/' + c.get('src', '').replace('\\', '/')):   # words in the picture: the heads duck
        riffs.append(f'# CLEAR: {start // 60000}:{start // 1000 % 60:02d}.{start // 100 % 10} {end // 60000}:{end // 1000 % 60:02d}.{end // 100 % 10}')
    for sy in c.get('say', []):
        t, who, words = sy[:3]
        cond = ''
        if len(sy) > 3: cond = ('!' if sy[3].startswith('!') else '?') + str(flags[sy[3].lstrip('!')]) + ' '
        ms = start + int(t * 1000)
        riffs.append(f'{ms // 60000}:{ms // 1000 % 60:02d}.{ms // 100 % 10} {who} {cond}{words}')
    f0 += n
open(a.out + '.sqg', 'w', newline='\n').write('\n'.join(g) + '\n')
open(a.out + '.txt', 'w', newline='\n').write('\n'.join(riffs) + '\n')
print(f'{a.out}: {len(clips)} clips, {nfr} frames ({nfr / fps:.0f} s), reel {os.path.getsize(reel)} bytes, {len(flags)} flags')
