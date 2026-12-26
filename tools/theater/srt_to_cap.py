"""Subtitles (.srt) to a SquachWatch Theater caption file (.cap).

usage: python -I srt_to_cap.py IN.srt OUT.cap [--bleep word,word]
One line per subtitle: M:SS.s+D.d WORDS (see make_captions.py). Lines over
two caption rows (about 40 letters each) are left whole: the board wraps.
--bleep swaps each listed word for #$%! (case ignored, whole words only).
"""
import argparse, re
ap = argparse.ArgumentParser()
ap.add_argument('src'); ap.add_argument('out')
ap.add_argument('--bleep', default='')
a = ap.parse_args()
bad = [w.strip() for w in a.bleep.split(',') if w.strip()]
t = open(a.src, 'rb').read().decode('utf-8-sig', 'replace').replace('\r', '')
ts = r'(\d+):(\d+):(\d+)[,.](\d+)'
def sec(m, k): return int(m[k]) * 3600 + int(m[k + 1]) * 60 + int(m[k + 2]) + int(m[k + 3]) / 1000
out = ['# from ' + a.src.replace('\\', '/').split('/')[-1]]
for b in t.strip().split('\n\n'):
    l = [x for x in b.split('\n') if x.strip()]
    i = next((k for k, x in enumerate(l) if '-->' in x), None)
    if i is None: continue
    m = re.match(ts + r'\s*-->\s*' + ts, l[i].strip())
    if not m: continue
    g = m.groups(); s0, s1 = sec(g, 0), sec(g, 4)
    words = ' '.join(x.strip() for x in l[i + 1:])
    words = re.sub(r'<[^>]+>', '', words).replace('"', '').strip()
    for w in bad: words = re.sub(r'(?i)\b' + re.escape(w) + r'\b', '#$%!', words)
    if not words: continue
    out.append('%d:%04.1f+%.1f %s' % (int(s0 // 60), s0 % 60, max(0.8, s1 - s0), words.upper()))
open(a.out, 'w', newline='\n').write('\n'.join(out) + '\n')
print(len(out) - 1, 'captions')
