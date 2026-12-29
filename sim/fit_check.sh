#!/bin/bash
# DSQWatch
#
# Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
# https://github.com/skizzophrenic/SquachWatch-CYD
# Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

# Does every page fit every screen? Draws each one at eight sizes and lists any
# line of text that runs off the glass. Exit 1 if there is one.
#
#   ./fit_check.sh [squachsim] [WxH ...]
cd "$(dirname "$0")" || exit 2
BIN=${1:-./squachsim}; shift
SIZES=${*:-320x240 240x320 480x320 320x480 240x240 640x360 1280x720 800x480}
PAGES="alert alertkbd clear detfilter diagnostics
hunt ignorelist info log myalerts rawscan
serioustour setclock settings watchlist
zonecard"
# Moving text, which is meant to run off the side.
SKIP='SQUACHWATCH.COM'
one() {
    local H; H=$(mktemp -d)
    HOME=$H SQUACHSIM_CUT=1 SQUACHSIM_EPOCH=1789396740 timeout 30 "$BIN" "$1" "$H/x.png" --size "$2" --frames 3 2>&1 >/dev/null |
        grep -a '^CUT' | grep -avE "$SKIP" | sort -u | sed "s/^/$1 $2 /"
    rm -rf "$H"
}
export -f one; export BIN SKIP
OUT=$(for p in $PAGES; do for z in $SIZES; do echo "$p $z"; done; done | xargs -P "$(nproc)" -L1 bash -c 'one "$0" "$1"' | sort)
if [ -n "$OUT" ]; then echo "$OUT"; echo "NOT EVERYTHING FITS: $(echo "$OUT" | wc -l) lines"; exit 1; fi
echo "every page fits: $(echo $PAGES | wc -w) pages, $(echo $SIZES | wc -w) sizes"
