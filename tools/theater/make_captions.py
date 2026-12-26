"""Captions for a SquachWatch Theater film: <name>.cap from a speech-to-text
word list (faster-whisper's words: [[start, end, word], ...] in a JSON file).

Lines of up to --max letters, broken at pauses and sentence ends, each on
screen long enough to read and never into the next. The same rules as the
Atom Dialogue Lab page. Card format, one a line: "M:SS.s+D.d WORDS".

usage: python -I make_captions.py words.json out.cap [--max 40]
"""
import argparse, json, re

ap = argparse.ArgumentParser()
ap.add_argument('words'); ap.add_argument('out'); ap.add_argument('--max', type=int, default=40)
ap.add_argument('--length', type=float, default=1e9, help="the film's length in seconds")
a = ap.parse_args()
src = json.load(open(a.words))
words = [w for seg in src for w in seg['words']] if src and isinstance(src[0], dict) else src
caps, cur = [], None
for s, e, w in words:
    w = w.strip().upper()
    if not w: continue
    if cur:
        sentence = re.search(r'[.!?]$', cur['text']) and len(cur['text']) > a.max * 0.45
        if len(cur['text'] + ' ' + w) > a.max or s - cur['end'] > 0.7 or sentence:
            caps.append(cur); cur = None
    if not cur: cur = {'start': s, 'end': e, 'text': w}
    else: cur['text'] += ' ' + w; cur['end'] = e
if cur: caps.append(cur)
with open(a.out, 'w', encoding='utf-8', newline='\n') as f:
    f.write('# SQUACHWATCH THEATER captions: M:SS.s+seconds WORDS\n')
    for i, c in enumerate(caps):
        nxt = caps[i + 1]['start'] - 0.05 if i + 1 < len(caps) else a.length
        end = min(nxt, max(c['end'] + 0.35, c['start'] + 1.0))
        m, sec = divmod(c['start'], 60)
        f.write(f"{int(m)}:{sec:04.1f}+{end - c['start']:.1f} {c['text']}\n")
print(len(caps), 'captions')
