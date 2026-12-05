# ALLEY CAT

**Pixel art by Alley Cat.** The rainy alley, the cat and her box are all her work, used with her permission. Thank you, Alley Cat.

A background for the 2.8" CYD boards that lives on the SD card instead of in the firmware: a rainy alley at night, and a small black cat who walks about, sits, washes, naps, hunts, pounces, climbs into her box and hides under it. Tap her and she bolts.

## Putting it on a board

1. Copy `ALLEYCAT.PAK` to the SD card, in a folder called `packs` (or straight onto the card; either works).
2. Put the card in the board and switch it on.
3. Settings → BACKGROUND → **ALLEY CAT**.

The board checks the whole file when it starts. If it is not right, the console says why (`[pack] ... cannot be used: ...`) and ALLEY CAT stays out of the list. Take the card out and the board draws DIGITAL RAIN in its place until the card is back.

## Which boards

The classic CYDs: 2.8" (both screen types), 3.2", the 2.4" RL Phantom, the E32R28T and the Freenove 2.8". In landscape only. Not the 3.5", the C5 boards, the AWOK or the S3 boards yet: their cards share the screen's wires or their screens are a different size.

## What is in the file

`ALLEYCAT.PAK` (209 KB) is built from the two pictures here by `tools/make_pack.py`:

- `alley.png`: the alley, 320×192.
- `cat.png`: 64 poses, 48×48 each, 12 to a row.

The tool turns both into the 256 colours the board's screen buffer holds. The alley is dithered, so its dark corners keep their colour. To rebuild after changing a picture:

```
python tools/make_pack.py packs/alleycat
```

The board reads the alley off the card every frame (38 ms on the soak board), so ALLEY CAT runs at about 12 to 15 frames a second, where the drawn backgrounds run at 20 or more.
