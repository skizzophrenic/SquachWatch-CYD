The 16 × 16 monochrome chat emoji atlas is derived from Google Noto Emoji.
The SIL Open Font License and copyright notice are in `OFL.txt`. The reviewed
source is `NotoEmoji[wght].ttf` from
https://github.com/google/fonts/tree/main/ofl/notoemoji at SHA-256
`de6c18832938afc99caf132b39d6a30a19bac7f2e812e28db2535b4608d27551`.
The U+279C heavy arrow and U+00B7 middle dot are drawn by the local generator
because they are absent from that font.

The binary holds sorted little-endian 32-bit code points and 52 bytes of
row-major 16 × 16 three-level coverage per record. The optional T-Deck Plus chat build
embeds this atlas and leaves the source TTF out of the firmware. Regeneration requires Pillow and
fontTools. The checked-in asset was reproduced with Pillow 12.1.1 and
fontTools 4.62.1. Regenerate with:

```sh
python3 tools/generate_emoji_chat_font.py NotoEmoji-wght.ttf assets/chat-emoji/emoji-chat-glyphs.bin
```

After regeneration, clean the `tdeck-plus` PlatformIO build before compiling:
the assembler's `.incbin` input is not tracked as a source dependency.

The atlas covers the source font's single-codepoint glyphs. Variation
selectors and joiners do not draw an extra box. Joined emoji sequences use
their component glyphs; color and skin-tone variations are not rendered.
