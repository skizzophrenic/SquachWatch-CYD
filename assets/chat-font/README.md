The bitmap atlas is derived from Noto Sans CJK TC Medium, version Sans2.004.
It covers the font's BMP Han characters and the included Chinese punctuation
and Bopomofo ranges. The SIL Open Font License is in OFL.txt.

Each record has a little-endian BMP code point followed by 52 bytes of
row-major 16 × 16 coverage. Each byte packs five base-3 values, least
significant first, for clear, half-coverage, and solid pixels. The 10 px
preview area-resamples that coverage with additional intermediate shades.

Regenerate it with the upstream NotoSansCJKtc-Medium.otf and
tools/generate_tw_chat_font.py.

Source: https://github.com/notofonts/noto-cjk/tree/Sans2.004/Sans/OTF/TraditionalChinese
