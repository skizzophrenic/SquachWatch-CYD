"""Build the antialiased Taiwan chat atlas from Noto Sans CJK TC Medium.

Run with Pillow and fonttools. Pass the OTF from Noto CJK Sans2.004.
"""
import argparse
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont

SIZE = 16
RANGES = (
    (0x2000, 0x206F), (0x3000, 0x303F),  # punctuation
    (0x3100, 0x312F), (0x31A0, 0x31BF),  # Bopomofo
    (0x3400, 0x4DBF), (0x4E00, 0x9FFF),  # BMP Han
    (0xF900, 0xFAFF), (0xFF00, 0xFFEF),  # compatibility and full-width text
)
PIXELS_PER_BYTE = 5  # Five three-level pixels fit in one byte (3**5 = 243).
PACKED_BYTES = (SIZE * SIZE + PIXELS_PER_BYTE - 1) // PIXELS_PER_BYTE
COVERAGE = [0 if alpha < 48 else 1 if alpha < 176 else 2 for alpha in range(256)]


def generate(font_path, output_path):
    with TTFont(font_path, lazy=True) as source:
        if source["name"].getDebugName(6) != "NotoSansCJKtc-Medium":
            raise ValueError("Pass NotoSansCJKtc-Medium.otf from Noto CJK Sans2.004")
        cmap = source.getBestCmap()
    font = ImageFont.truetype(str(font_path), SIZE)
    payload = bytearray()
    for first, last in RANGES:
        for code in range(first, last + 1):
            if code not in cmap:
                continue
            glyph = Image.new("L", (SIZE, SIZE))
            char = chr(code)
            left, top, right, bottom = font.getbbox(char, anchor="ls")
            x = (SIZE - (right - left)) // 2 - left if right - left < SIZE else -left
            baseline = min(14, SIZE - bottom)
            if baseline + top < 0:
                baseline = -top
            ImageDraw.Draw(glyph).text((x, baseline), char, font=font, fill=255, anchor="ls")
            pixels = glyph.point(COVERAGE).tobytes()
            pixels += bytes(PACKED_BYTES * PIXELS_PER_BYTE - len(pixels))
            payload.extend(struct.pack("<H", code))
            for a, b, c, d, e in zip(*[iter(pixels)] * PIXELS_PER_BYTE):
                payload.append(a + 3 * b + 9 * c + 27 * d + 81 * e)
    output_path.write_bytes(payload)
    print(f"Wrote {len(payload) // (2 + PACKED_BYTES)} glyphs, {len(payload)} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.font, args.output)
