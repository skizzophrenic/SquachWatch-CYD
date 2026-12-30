#!/usr/bin/env python3
"""Does every screen come out right on the boards that draw it in two halves?

The 3.5" and 4" CYDs have no room for a whole frame. They draw each screen
twice through half of one, the second time with row 0 moved up half a screen.
Code that sets a viewport, or clears one, loses that move, and what it draws
next lands in the wrong half: a menu came out as two copies of its top row.

This draws each screen both ways and compares the bottom halves, byte for byte.
It wants the emulator built like that board:

    make -j8 squachsim EXTRA_CXXFLAGS="-DCYD35=1 -DSQW_AD_LAB=1"
    ./halves_check.py [squachsim] [words]     # words: only what has one in its name
    ./halves_check.py squachsim quick         # the screens, and the NEWSROOM parts that fence things off
"""
import concurrent.futures as cf, os, subprocess, sys, tempfile

BIN = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'squachsim'))
PAGES = '''alert alertkbd ask battery bingo busy clear compose desk detfilter dex diagnostics diary fieldguide holidaycard
hunt ignorelist info invite light log logshare meshmenu meshwarn myalerts nudge outfit phone phrase power rawscan roster
saveask security sensing serioustour settings squad squadupdate storefull sysprops unlock update watchalert watchlist
wifiadd wifinets wifipass zonecard'''.split()

jobs = []                                         # name, arguments, settings, size, warm-up, frames, one in how many
for size in ('480x320', '320x480'):
    jobs += [(p, [p], {}, size, 6, 4, 1) for p in PAGES]
    jobs += [('settings page %d' % i, ['settings'], {'SQUACHSIM_PAGE': str(i)}, size, 6, 2, 1) for i in range(11)]
    jobs.append(('recap', ['recap'], {'SQUACHSIM_DAY': '140', 'SQUACHSIM_T0': '90000000'}, size, 6, 12, 1))
    jobs.append(('MODE menu', ['settings'], {'SQUACHSIM_MODES': '1'}, size, 6, 4, 1))
    jobs += [('home, background %d' % i, ['clear', '--bg', str(i)], {}, size, 20, 3, 1) for i in range(12)]
    jobs += [('menu, costume %d' % i, ['settings', '--outfit', str(i)], {}, size, 6, 3, 1) for i in range(21)]
# The NEWSROOM, a segment at a time (Seg in ui_signal.cpp), looked at every second or so.
MANY = {8: 24, 12: 4, 32: 24, 33: 12, 48: 6, 49: 5}   # the ads, the band, the films, the shorts, the late bumps and bits
for k in range(56):
    for a in range(MANY.get(k, 1)):
        jobs.append(('newsroom %d,%d' % (k, a + (k in (32, 33))), ['signal'], {'SQUACHSIM_SIGSOLO': '%d,%d' % (k, a + (k in (32, 33)))}, '480x320', 1, 1050, 35))

words = sys.argv[2:]
if words == ['quick']:
    jobs = [j for j in jobs if not j[0].startswith('newsroom') or j[0].startswith(('newsroom 12,', 'newsroom 49,'))]
elif words:
    jobs = [j for j in jobs if any(w in j[0] for w in words)]


def draw(job, where, half):
    _, args, env, size, warm, frames, every = job
    home = os.path.join(where, 'half' if half else 'whole')
    os.makedirs(home, exist_ok=True)
    e = dict(os.environ, HOME=home, SQUACHSIM_EPOCH='1789396740', SQUACHSIM_RAWEVERY=str(every), **env)
    if half:
        e['SQUACHSIM_HALF'] = '1'
    raw = os.path.join(home, 'raw')
    subprocess.run([BIN, args[0], os.path.join(home, 'x.png'), *args[1:], '--size', size, '--frames', str(warm), '--sequence', str(frames), '--raw', raw],
                   env=e, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    with open(raw, 'rb') as f:
        return f.read()


def check(job):
    w, h = map(int, job[3].split('x'))
    whole, row = w * h * 3, w * 3
    with tempfile.TemporaryDirectory() as d:
        try:
            a, b = draw(job, d, False), draw(job, d, True)
        except (OSError, subprocess.TimeoutExpired) as e:
            return job, 'did not draw: %s' % e
    if not a or len(a) != len(b):
        return job, 'did not draw'
    bad = []
    for f in range(len(a) // whole):
        x, y = a[f * whole + whole // 2:(f + 1) * whole], b[f * whole:f * whole + whole // 2]
        if x != y:
            rows = [r for r in range(h // 2) if x[r * row:(r + 1) * row] != y[r * row:(r + 1) * row]]
            bad.append((f, len(rows), rows[0] + h // 2))
    if not bad:
        return job, ''
    worst = max(bad, key=lambda q: q[1])
    return job, '%d of %d pictures, worst is picture %d: %d rows, from row %d' % (len(bad), len(a) // whole, worst[0], worst[1], worst[2])


with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
    wrong = [(j, w) for j, w in ex.map(check, jobs) if w]
    wrong = [(j, w) for j, w in ex.map(check, [j for j, _ in wrong]) if w]     # wrong twice, or it was only chance
for j, w in wrong:
    print('BOTTOM HALF WRONG  %-24s %s  %s' % (j[0], j[3], w))
print('%d of %d wrong' % (len(wrong), len(jobs)) if wrong else 'both halves right: %d screens and segments' % len(jobs))
sys.exit(bool(wrong))
