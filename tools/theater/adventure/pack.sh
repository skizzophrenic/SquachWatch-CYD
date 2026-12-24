#!/bin/bash
# pack.sh OUT_BASE: the whole game from the renders in sw_blender/out/dnd
cd "$(dirname "$0")" || exit 1; O="I:/GitHub/SquachWatch-CYD/sw_blender/out/dnd"
python -I make_adventure.py dnd.txt $O/g4 "$1" --squachy $O/sp1 --items $O/it2 --peep $O/k3c/f_0004.png
