#!/bin/bash
# DSQWatch
#
# Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
# https://github.com/skizzophrenic/SquachWatch-CYD
# Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

# Render every screen the emulator knows, at a given size, into a given folder.
#   ./render_all.sh out/before 480x320
# Used to diff a UI change across all of them at once instead of by eye.
cd "$(dirname "$0")"
DEST="${1:-out/shots}"
SIZE="${2:-480x320}"
mkdir -p "$DEST"
# Pin the clock, or anything showing a time renders differently every run
# and a comparison between two folders is all noise.
export SQUACH_EPOCH="${SQUACH_EPOCH:-1789396740}"
SCREENS="clear log alert settings detfilter hunt rawscan colorcheck boot alertkbd setclock"
ok=0; bad=0
for s in $SCREENS; do
  if ./squachsim "$s" "$DEST/$s.png" --frames 40 --size "$SIZE" >/dev/null 2>&1; then
    ok=$((ok+1))
  else
    echo "FAILED: $s"; bad=$((bad+1))
  fi
done
echo "$ok rendered into $DEST at $SIZE, $bad failed"
