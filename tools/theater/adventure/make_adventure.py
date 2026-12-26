#!/usr/bin/env python3
"""SquachWatch Theater: a point-and-click adventure, packed into one file.

The story is a text file (dnd.txt shows every word of the language); the
pictures are PNG renders. Out comes NAME.sqa, which the board
(src/adventure.h) and the web page (game.js) both play from, byte for byte,
and NAME.map.json: names for the tests, never shipped.

usage: python -I make_adventure.py dnd.txt PICS_DIR OUT_BASE [--squachy DIR] [--items DIR] [--peep PNG] [--q 84]
"""
import argparse, io, json, os, re, struct, sys
from PIL import Image, ImageChops, ImageDraw
ap = argparse.ArgumentParser(); ap.add_argument('story'); ap.add_argument('pics'); ap.add_argument('out')
ap.add_argument('--squachy'); ap.add_argument('--items', nargs='*'); ap.add_argument('--peep'); ap.add_argument('--q', type=int, default=84); a = ap.parse_args()
OPS = {n: i for i, n in enumerate('ret say set clr give drop go reach cheer wait show boot pins ask jmp if call use end card pic mark hint pose'.split())}
W, RH = 320, 184
NAMED = dict(ovation='ball2_10_stage+doug+face_happy+conf+sl_40+kt+mt+rb+vd+tf', close='close_10_face_happy', questions='ball2_10_stage+doug+sl_q', badge='close_10_face_happy+badge',
             one='ball2_10_stage+doug+face_happy+sq+sl_40', walked='ball2_10_stage+doug+face_sad+sl_ice', off='close_10_face_off+off', title='outside_10', dawn='dawn_10', peep='peep')
bad = []
def die(n, m): bad.append(f'line {n}: {m}')
L = [(i + 1, x.rstrip()) for i, x in enumerate(open(a.story, encoding='utf-8')) if x.strip() and not x.startswith('#')]

# ---- the bytes: a growing blob, with places to fill in later
B = bytearray(80); fix = []; strs = {}; conds = {}; imgs = []; imgkey = {}
def u8(v): B.append(v)
def u16(v): B.extend(struct.pack('<H', v))
def ref(kind, key, n=0): fix.append((len(B), kind, key, n)); u16(0)
def text(s): ref('s', s)
flags, items, whos, rooms, crew, shows = {}, {}, {}, {}, [], {}
used, setf = set(), set()
def flag(n): used.add(n); return flags.setdefault(n, len(flags))
def cond(toks, n):
    o = []
    for t in toks:
        neg = 0x80 if t[0] == '!' else 0; t = t.lstrip('!')
        if t == 'noitem': o += [4 | neg, 0]
        elif t.startswith('has:'):
            if t[4:] not in items: die(n, 'no item ' + t)
            o += [1 | neg, items.get(t[4:], 0)]
        elif t.startswith('room:'): o += [3 | neg, rkeys.index(t[5:])]
        elif re.fullmatch(r'crew\d', t): o += [2 | neg, int(t[4:])]
        else: o += [neg, flag(t)]
    return bytes([len(o) // 2] + o) if o else b''
def cref(toks, n): ref('c', cond(toks, n))
def image(name, rect=None, n=0):
    name = NAMED.get(name, name); k = (name, rect)
    if k not in imgkey: imgkey[k] = len(imgs); imgs.append(k)
    return imgkey[k]
def split_if(s):
    m = re.match(r'(.*?)(?:\s*\bif\b\s*(.*))?$', s); return m[1].strip(), (m[2] or '').split()
rkeys = [x.split()[1] for _, x in L if x.startswith('room ')]
seats = dict(kt=0, mt=0, rb=0, vd=0, tf=0)

# ---- read the file into blocks
blocks = []; cur = None
for n, x in L:
    if not x[0].isspace(): blocks.append((n, x, [])); cur = blocks[-1][2]
    else: cur.append((n, x.strip()))
top = lambda w: [b for b in blocks if b[1].split()[0] == w]
def quoted(s): return re.findall(r'"((?:[^"])*)"', s)
title = top('title')[0][1][6:]
for n, x, _ in top('who'): p = x.rsplit(' ', 1); whos[p[0][4:]] = (len(whos), int(p[1][1:], 16))
for n, x, _ in top('item'): p = x.split(); items[p[1]] = len(items)
for n, x, _ in top('room'): rooms[x.split()[1]] = len(rooms)
crew = top('crew')[0][1].split()[1:]; [flag(c) for c in crew]
subs = {b[1].split()[1]: b for b in top('sub')}
def lines_ok(s, n): (len(s) > 82 and die(n, f'{len(s)} letters: {s}')); (re.search(r'[^A-Z0-9 .,!?\'$%:@&()/"-]', s.replace('%c','5').replace('%h','5')) and die(n, 'odd letter: ' + s))

codes = []      # (key, lines, room, spot) -> compiled after the tables
def code(body, room):
    """Compile one body. Jumps are patched within it."""
    lab, jumps = {}, []
    def jump(l, n): jumps.append((len(B), l, n)); u16(0)
    i = 0
    while i < len(body):
        n, x = body[i]; i += 1; w = x.split(); o = w[0]
        if x[0] == '"': t = x[1:-1]; lines_ok(t, n); u8(OPS['say']); u8(0); text(t); continue
        m = re.match(r"([A-Z0-9@$ ]+): (.*)", x)
        if m and m[1] in whos: lines_ok(m[2], n); u8(OPS['say']); u8(whos[m[1]][0]); text(m[2]); continue
        if x[0] == '@': lab[x[1:]] = len(B); continue
        if x[0] in '+-' and len(w) == 1:
            f = x[1:]; setf.add(f); u8(OPS['set' if x[0] == '+' else 'clr']); u8(flag(f)); continue
        if o in ('give', 'drop'): u8(OPS[o]); u8(items[w[1]]); continue
        if o == 'go': u8(OPS['go']); u8(rooms[w[1]] if len(w) > 2 else rooms[w[1]]); u16(int(w[2])); continue
        if o in ('reach', 'cheer', 'pins', 'hint', 'ret'): u8(OPS[o]); continue
        if o == 'wait': u8(OPS[o]); u16(int(w[1])); continue
        if o == 'show': u8(OPS['show']); u8(shows.setdefault((room, w[1]), len(shows)) if len(w) > 1 else 255); continue
        if o == 'peep': u8(OPS['pic']); u16(image('peep') + 1); continue
        if o == 'pic': u8(OPS['pic']); u16(image(w[1]) + 1 if len(w) > 1 else 0); continue
        if o == 'boot': u8(OPS['boot']); u8(int(w[1])); u8(int(w[2])); continue
        if o == 'pose': u8(OPS['pose']); u8(len(w) > 1); continue
        if o == 'goto': u8(OPS['jmp']); jump(w[1], n); continue
        if o == 'if':
            c, l = x[3:].split(' -> '); u8(OPS['if']); cref(c.split(), n); jump(l.strip(), n); continue
        if o == 'call': u8(OPS['call']); ref('sub', w[1], n); continue
        if o == 'use': u8(OPS['use']); ref('spot', (room, w[1]), n); continue
        if o == 'end': u8(OPS['end']); u8(int(w[1])); continue
        if o == 'card': q = quoted(x); u8(OPS['card']); [text(t) for t in q]; assert len(q) == 3; continue
        if o == 'mark': u8(OPS['mark']); ref('sub', w[1], n) if len(w) > 1 else u16(0); continue
        if o == 'ask':
            P = []
            while i < len(body) and body[i][1][0] == '>': P.append(body[i]); i += 1
            u8(OPS['ask']); u8(len(P))
            for n, p in P:
                p, c = split_if(p[1:]); t, l = p.split(' -> '); t = t.strip(); (len(t) > 36 and die(n, 'long choice: ' + t)); text(t); cref(c, n); jump(l.strip(), n)
            continue
        die(n, 'what is this: ' + x)
    u8(OPS['ret'])
    for at, l, n in jumps:
        if l not in lab: die(n, 'no label ' + l); continue
        B[at:at + 2] = struct.pack('<H', lab[l])
    unused = set(lab) - {l for _, l, _ in jumps}; [die(body[0][0], 'label never used: ' + l) for l in unused]

at = {}; spotidx = {}; MAP = dict(rooms={}, items=list(items), hints=[], who=list(whos))
def mark(k): at[k] = len(B)
# rooms
R = []
for n, x, body in top('room'):
    key = x.split()[1]; name = quoted(x)[0]; base = x.split(' pic ')[1]; P, SP = [], []; i = 0
    while i < len(body):
        m, y = body[i]; i += 1; w = y.split()
        if w[0] in ('patch', 'show', 'talk', 'blink', 'seats'):
            if w[0] == 'patch':
                r, c = y[6:], []
                m2 = re.match(r'patch if (.*?) (\w+_10\S*)((?: \d+){4})?$', y); assert m2, (m, y)
                rect = tuple(map(int, m2[3].split())) if m2[3] else None; P.append((0, 0, m2[2], rect, m2[1].split(), m))
            elif w[0] == 'seats':
                pre = w[-1]; [P.append((0, 0, pre + ('+' if '+' in pre or pre.count('_') > 1 else '_') + k, 'auto:' + pre, w[1:-1] + [k], m)) for k in crew]
            else:
                nums = [int(v) for v in w[-4:]]; pic = w[-5]; nm = ' '.join(w[1:-5])
                P.append(({'show': 3, 'talk': 1, 'blink': 2}[w[0]], shows.setdefault((key, nm), len(shows)) if w[0] == 'show' else whos[nm][0] if w[0] == 'talk' else 0, pic, tuple(nums), [], m))
        elif w[0] == 'spot':
            y2, c = split_if(y); q = quoted(y2)[0]; nums = list(map(int, y2.rsplit('"', 1)[1].split())); assert len(nums) == 5, (m, y)
            rules = []
            while i < len(body) and body[i][1].split()[0] != 'spot':
                m, y = body[i]; i += 1
                if y[0] == '|': it, rc = split_if(y[1:]); rules.append((it.split('/') if it not in '-*' else it, rc, [], m))
                else: rules[-1][2].append((m, y))
            spotidx[key, w[1]] = len(SP); SP.append((w[1], q, nums, c, rules, m))
    R.append((key, name, base, P, SP)); MAP['rooms'][key] = [s[0] for s in SP]
rectof = {}
def pic(name):
    if name == 'peep':
        i = Image.new('RGB', (W * 2, RH * 2), '#050208'); f = Image.open(a.peep).convert('RGBA'); f = f.resize((400, int(400 * f.height / f.width)), 1); bg = Image.new('RGB', i.size, '#C8703A'); d = ImageDraw.Draw(bg)
        for x in range(0, 640, 48): d.rectangle((x, 0, x + 23, 368), fill='#B05E30')
        bg.paste(f, (120, -6), f); m = Image.new('L', i.size, 0); ImageDraw.Draw(m).ellipse((144, 8, 496, 360), fill=255); i.paste(bg, (0, 0), m); ImageDraw.Draw(i).ellipse((140, 4, 500, 364), outline='#D8A850', width=12); return i.resize((W, RH), 1)
    return Image.open(f'{a.pics}/{name}.png').convert('RGB').resize((W, RH), Image.LANCZOS)
cache = {}
def P_(n):
    if n not in cache: cache[n] = pic(n)
    return cache[n]
def bbox(x, y, t=34):
    d = ImageChops.difference(P_(x), P_(y)).convert('RGB').split(); d = ImageChops.lighter(ImageChops.lighter(d[0], d[1]), d[2]).point(lambda v: 255 if v > t else 0); return d.getbbox()
def snap(b):
    x, y, X, Y = b; w = min(W, -(-(X - x) // 16) * 16); h = min(RH, -(-(Y - y) // 16) * 16); x = max(0, min(W - w, x - (w - (X - x)) // 2)); y = max(0, min(RH - h, y - (h - (Y - y)) // 2)); return x, y, w, h
mark('rooms')
for key, name, base, P, SP in R: text(name); u16(image(base)); ref('at', ('patch', key)); u8(len(P)); u8(len(SP)); ref('at', ('spots', key))
report = []
for key, name, base, P, SP in R:
    mark(('patch', key))
    for kind, arg, img, rect, c, n in P:
        if isinstance(rect, str): rect = snap(bbox(img, rect[5:], 48))
        elif rect:
            x, y, w, h = rect; w2, h2 = -(-w // 16) * 16, min(RH, -(-h // 16) * 16); rect = (max(0, min(x, W - w2)), max(0, min(y, RH - h2)), w2, h2)
            b = bbox(img, base if 'ball2_10_stage' not in img else 'ball2_10_stage+doug')
            if b and (b[0] < rect[0] - 1 or b[1] < rect[1] - 1 or b[2] > rect[0] + rect[2] + 1 or b[3] > rect[1] + rect[3] + 1): report.append(f'  {img}: changes {b}, patch {rect}')
        rectof[img] = rect; u8(kind); u8(arg); u16(image(img, rect)); r = rect or (0, 0, W, RH); u16(r[0]); u16(r[1]); cref(c, n)
    mark(('spots', key))
    for k, (sn, q, nums, c, rules, n) in enumerate(SP): text(q); [u16(v) for v in nums]; cref(c, n); ref('at', ('rules', key, k)); u8(len(rules)); u8(0)
    for k, (sn, q, nums, c, rules, n) in enumerate(SP):
        mark(('rules', key, k))
        for j, (it, rc, body, m) in enumerate(rules):
            I = [items[z] for z in it] if isinstance(it, list) else []
            u8(len(I) if it != '*' else 255); [u8(I[z] if z < len(I) else 0) for z in range(4)]; u8(0); cref(rc, m); ref('at', ('code', key, k, j)); codes.append((('code', key, k, j), body, key))
for k, (n, x, body) in subs.items(): codes.append((('sub', k), body, {'solo': 'ball', 'talk': 'ball'}.get(k, '')))
for k, body, room in codes: mark(k); code(body, room)
mark('items')
for n, x, _ in top('item'): q = quoted(x); text(q[0]); text(q[1]); u8(int(x.split()[2])); u8(0); lines_ok(q[1], n)
mark('who')
for k, (i, c) in whos.items(): text(k); u16((c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31))
mark('mix')
for n, x, _ in top('mix'): w = x.split(); p = w[1].split('+'); u8(items[p[0]]); u8(items[p[1]]); u8(items[w[2]]); u8(0); text(quoted(x)[0])
mark('no'); [text(quoted(x)[0]) for _, x, _ in top('no')]
mark('ends')
for n, x, _ in top('ending'): p = re.match(r'ending (.*?) : (\S+) : (.*)', x); text(p[1]); u16(image(p[2])); text(p[3])
mark('hints')
for n, x, _ in top('hint'):
    p = [z.strip() for z in x.split(' : ')]; assert len(p) == 5, (n, x); cref(split_if(p[0][5:])[1] if ' if' in p[0] else [], n); [(lines_ok(z, n), text(z)) for z in p[2:]]
    st = p[1].split(' > '); MAP['hints'].append(dict(do=st[0].split(), pick=st[1:], at=n))
image('title')
mark('imgs'); imgat = len(B); B.extend(bytes(12 * len(imgs)))
for f in used - setf: bad.append('flag is asked about but never set: ' + f)
for f in setf - used: bad.append('flag never asked about: ' + f)
# strings and conditions, once each
for _, k, v, _ in fix:
    if k == 's' and v not in strs: strs[v] = len(B); B.extend(v.encode('latin-1') + b'\0')
    if k == 'c' and v and v not in conds: conds[v] = len(B); B.extend(v)
strs[title] = strs.get(title, len(B)); B.extend(title.encode() + b'\0')
for p, k, v, n in fix:
    try: x = strs[v] if k == 's' else (conds[v] if v else 0) if k == 'c' else at[('sub', v)] if k == 'sub' else spotidx[v] if k == 'spot' else at[v]
    except KeyError: die(n, f'nothing called {v}'); continue
    B[p:p + 2] = struct.pack('<H', x)
if len(B) > 65535: bad.append('the story is over 64 KB')
if bad: print('\n'.join(bad)); sys.exit(1)
story = len(B)
# pictures
for i, (name, rect) in enumerate(imgs):
    im = P_(name); im = im.crop((rect[0], rect[1], rect[0] + rect[2], rect[1] + rect[3])) if rect else im; f = io.BytesIO(); im.save(f, 'JPEG', quality=a.q, subsampling=2, optimize=True); d = f.getvalue()
    struct.pack_into('<IIHH', B, imgat + 12 * i, len(B), len(d), *im.size); B.extend(d)
pics = len(B)
def sprites(F):   # each frame: rows of (skip, count, count x RGB565), a row ends at 0,0
    at0 = len(B); w, h = F[0].size; B.extend(struct.pack('<HHHH', len(F), w, h, 0) + bytes(4 * len(F)))
    for k, f in enumerate(F):
        struct.pack_into('<I', B, at0 + 8 + 4 * k, len(B)); px = f.load()
        for y in range(h):
            x = 0; last = 0
            while x < w:
                while x < w and px[x, y][3] < 128: x += 1
                s = x
                while x < w and px[x, y][3] >= 128: x += 1
                if x > s: B.extend(bytes((s - last, x - s))); last = x; [B.extend(struct.pack('<H', (px[z, y][0] >> 3) << 11 | (px[z, y][1] >> 2) << 5 | px[z, y][2] >> 3)) for z in range(s, x)]
            B.extend(b'\0\0')
    return at0
cut = lambda f, t: (f.putalpha(f.getchannel('A').point(lambda v: 255 if v > t else 0)), f)[1]
SQ = [cut(Image.open(f'{a.squachy}/f_%04d.png' % i).convert('RGBA').crop((20, 1, 220, 225)).resize((92, 103), Image.LANCZOS).crop((0, 11, 92, 103)), 110) for i in range(16)]
files = [os.path.join(d, f) for d in a.items for f in sorted(os.listdir(d)) if f.endswith('.png')]
IT = [cut(Image.open(f).convert('RGBA').crop((6, 6, 154, 154)).resize((36, 36), Image.LANCZOS), 100) for f in files]
osq = sprites(SQ); oit = sprites(IT)
struct.pack_into('<4s12H', B, 0, b'SQA1', story, len(R), len(items), len(whos), len(top('mix')), len(top('no')), len(top('ending')), len(top('hint')), len(imgs), len(crew), len(flags), strs[title])
struct.pack_into('<10H', B, 28, *[at[k] for k in ('rooms', 'items', 'who', 'mix', 'no', 'ends', 'hints', 'imgs')], at['sub', 'start'], imgkey[NAMED['title'], None])
struct.pack_into('<II', B, 48, osq, oit); B[56:56 + len(crew)] = bytes(flags[c] for c in crew)
open(a.out + '.sqa', 'wb').write(B)
MAP['flags'] = list(flags); json.dump(MAP, open(a.out + '.map.json', 'w'))
print(f'{len(B)} bytes: story {story}, {len(imgs)} pictures {pics - story}, sprites {len(B) - pics}; {len(R)} rooms, {sum(len(r[4]) for r in R)} spots, {len(flags)} flags, {len(strs)} lines')
if report: print('patches that miss some of the change:\n' + '\n'.join(report))
