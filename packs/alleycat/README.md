# ALLEY CAT

**Pixel art by Alley Cat.** The rainy alley, the cat, her box and her words are all her work, used with her permission. Thank you, Alley Cat.

A pet for the 2.8" CYD boards that lives on the SD card instead of in the firmware: a small black cat who walks about, sits, washes, naps, hunts, pounces, climbs into her box, hides under it and has a few things to say. Choosing her takes Squachy to her rainy alley at night. Tap her and she bolts.

She is a secret. Find her, and she is yours: Settings → APPEARANCE → PET → **ALLEY CAT**.

## Putting it on a board

Any one of these:

- **The flasher page.** After installing, step 3's **ADD ART PACKS** copies every pack the board is missing onto its card over the USB cable.
- **WiFi.** UPDATE FIRMWARE → UPDATE OVER WIFI fetches any pack the card is missing or has an older copy of, after it checks for new firmware. The screen says what it added on the ART PACKS line.
- **By hand.** Copy `ALLEYCAT.PAK` from the release onto the SD card, in a folder called `packs` (or straight onto the card; either works).

The board checks the whole file when it starts. If it is not right, the console says why (`[pack] ... cannot be used: ...`) and ALLEY CAT stays out of the list. Take the card out and Squachy's pet is VAPOR SHAGGY again, on his old background, until the card is back; she is still your choice.

## Which boards

The classic CYDs: 2.8" (both screen types), 3.2", the 2.4" RL Phantom, the E32R28T and the Freenove 2.8". The T-Deck Plus, the Wio Tracker L2 Pro, the MeowKit, the Freenove S3 2.8", the NM-CYD-C5 and the Marauder V8. The Freenove S3 3.5" shows her alley and her cat at 1.5x, to fill its 480x320 screen. In landscape only. The S3 boards, the NM-CYD-C5 and the Marauder V8 keep the pack in their own flash (no card needed); the classic CYDs read it off the SD card. Not the 3.5" CYDs or the AWOK: no PSRAM, and their screens or cards are not set up for her.

## What is in the file

`ALLEYCAT.PAK` (210 KB) is built by `tools/make_pack.py` from what is here:

- `alley.png`: the alley, 320×192.
- `cat.png`: 64 poses, 48×48 each, 12 to a row.
- `lines.txt`: what she says, a group of lines for each thing she does.

The tool turns the pictures into the 256 colours the board's screen buffer holds. The alley is dithered, so its dark corners keep their colour. To rebuild after changing anything:

```
python tools/make_pack.py packs/alleycat
```

The board reads the alley off the card every frame (38 ms on the soak board), so ALLEY CAT runs at about 12 to 15 frames a second, where the drawn backgrounds run at 20 or more.
