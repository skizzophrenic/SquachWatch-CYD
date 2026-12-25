# Traditional Chinese chat atlas

The source is [Noto Sans CJK TC Medium, Sans2.004](https://github.com/notofonts/noto-cjk/tree/Sans2.004/Sans/OTF/TraditionalChinese).
The SIL Open Font License is in `OFL.txt`. The atlas contains 28,318 BMP code
points covering Han, Bopomofo, punctuation and full-width text.

Each 16 × 16 cell stores three levels of ink coverage. The 10 px preview
resamples the same cell by area. A byte-oriented rANS stream for each cell
uses the seven preceding pixel positions listed in `symbols()` to choose
the probabilities for the next pixel. Decoding a cell needs only its own
stream and a 32-pixel blank prefix.

## Binary format

All integers are little-endian except the initial rANS state.

- A 16-bit range count precedes triples of 16-bit values giving the first
  code point, last code point (inclusive) and first glyph index.
- The 2,187 contexts each have two byte thresholds for the three ink levels.
- Each group of 16 glyphs has a 32-bit absolute offset in the index. At that
  offset are 16 byte lengths followed by the streams in order. The last group
  uses zero lengths for missing cells.
- Each stream starts with the 16-bit big-endian state. After 256 pixels the
  state must equal 256 and the stream must be exhausted.

## Regeneration

The checked-in atlas uses Pillow 12.1.1 with RAQM and fontTools 4.62.1.
Make sure Pillow can load FriBidi. The basic layout engine changes the six
combining tone marks U+302A through U+302F. Run from the repository root.

```sh
python3 tools/generate_tw_chat_font.py NotoSansCJKtc-Medium.otf assets/chat-font/tw-chat-glyphs.bin
make -C test run-chat_text_test
```

After regenerating either atlas, clean the T-Deck Plus build before compiling.
The assembler's `.incbin` input is outside the normal dependency scan.
