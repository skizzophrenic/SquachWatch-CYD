"""A film's soundtrack for SQUACHWATCH THEATER, on the boards with a speaker.

usage: python -I make_sound.py FILM.mp4 OUT.wav [--start S] [--secs S]

Goes in the card's theater folder beside the reel, under the same name
(night.sqr, night.wav). It is an ordinary WAV a PC plays too: mono, 16 kHz,
IMA ADPCM in 512-byte blocks, about half a megabyte a minute. A reel without
one plays silent, and so does any board without a speaker. Needs ffmpeg.

The mix is made for a speaker the size of a coin: nothing under 150 Hz,
which it cannot play and which only eats the volume, and the quiet parts
brought up so talking is heard over the room.
"""
import argparse, os, subprocess, sys
ap = argparse.ArgumentParser()
ap.add_argument('src'); ap.add_argument('out')
ap.add_argument('--start', type=float, default=0)
ap.add_argument('--secs', type=float, default=0)
a = ap.parse_args()
cmd = ['ffmpeg', '-y', '-v', 'error']
if a.start: cmd += ['-ss', str(a.start)]
cmd += ['-i', a.src]
if a.secs: cmd += ['-t', str(a.secs)]
cmd += ['-vn', '-ac', '1',
        '-af', 'highpass=f=150,acompressor=threshold=-26dB:ratio=3:attack=8:release=250:makeup=4,'
               'loudnorm=I=-15:TP=-1.5:LRA=9,aresample=16000',
        '-ar', '16000', '-c:a', 'adpcm_ima_wav', '-block_size', '512', '-map_metadata', '-1', a.out]
if subprocess.run(cmd).returncode: sys.exit('ffmpeg could not make the sound')
print('%s: %.1f MB' % (a.out, os.path.getsize(a.out) / 1e6))
