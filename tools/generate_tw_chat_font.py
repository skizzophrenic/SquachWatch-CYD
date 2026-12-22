"""Build the antialiased Taiwan chat atlas from Noto Sans CJK TC Medium.

Run with Pillow and fonttools. Pass the OTF from Noto CJK Sans2.004.
"""
import argparse
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, features
from fontTools.ttLib import TTFont

SIZE = 16
RANGES = (
    (0x2000, 0x206F), (0x3000, 0x303F),  # punctuation
    (0x3100, 0x312F), (0x31A0, 0x31BF),  # Bopomofo
    (0x3400, 0x4DBF), (0x4E00, 0x9FFF),  # BMP Han
    (0xF900, 0xFAFF), (0xFF00, 0xFFEF),  # compatibility and full-width text
)
COVERAGE = [0 if alpha < 48 else 1 if alpha < 176 else 2 for alpha in range(256)]


# Byte rANS conditioned on seven previously drawn pixels. A glyph
# starts with a blank history, so a lookup only decodes the requested cell.
CONTEXTS = 3 ** 7


def symbols(pixels):
    p = bytes(32) + pixels
    for i in range(32, len(p)):
        near = p[i-16] * 9 + p[i-1] * 3 + p[i-17]
        far = p[i-15] * 27 + p[i-32] * 9 + p[i-2] * 3 + p[i-31]
        yield near * 81 + far, p[i]


def encode(pixels, model):
    state = 256
    stream = bytearray()
    for context, level in reversed(list(symbols(pixels))):
        bounds = model[context]
        start = bounds[level]
        freq = bounds[level + 1] - start
        if state >= freq * 256:
            stream.append(state & 255)
            state >>= 8
        state = (state // freq) * 256 + state % freq + start
    return struct.pack(">H", state) + stream[::-1]


def pack(glyphs):
    counts = [[0, 0, 0] for _ in range(CONTEXTS)]
    ranges = []
    for index, (code, pixels) in enumerate(glyphs):
        if ranges and code == ranges[-1][1] + 1:
            ranges[-1][1] = code
        else:
            ranges.append([code, code, index])
        for context, level in symbols(pixels):
            counts[context][level] += 1

    result = bytearray(struct.pack("<H", len(ranges)))
    for entry in ranges:
        result.extend(struct.pack("<HHH", *entry))
    model = []
    for a, b, c in counts:
        total = max(1, a + b + c)
        # Reserve one slot per level. Each frequency is positive.
        low = 1 + round(253 * a / total)
        high = 2 + round(253 * (a + b) / total)
        model.append((0, low, high, 256))
        result.extend((low, high))

    # Each group has a 32-bit absolute pointer, then 16 byte lengths
    # followed by the independent glyph streams.
    first = len(result)
    result.extend(bytes(4 * ((len(glyphs) + 15) // 16)))
    for i in range(0, len(glyphs), 16):
        struct.pack_into("<I", result, first + i // 16 * 4, len(result))
        group = [encode(p, model) for _, p in glyphs[i:i+16]]
        result.extend(bytes(map(len, group)).ljust(16, b"\0"))
        result.extend(b"".join(group))
    return result


def generate(font_path, output_path):
    with TTFont(font_path, lazy=True) as source:
        if source["name"].getDebugName(6) != "NotoSansCJKtc-Medium":
            raise ValueError("Pass NotoSansCJKtc-Medium.otf from Noto CJK Sans2.004")
        cmap = source.getBestCmap()
    # BASIC renders the combining tone marks U+302A..U+302F differently.
    if not features.check("raqm"):
        raise RuntimeError("Enable Pillow RAQM support with FriBidi to reproduce the tone marks")
    font = ImageFont.truetype(str(font_path), SIZE, layout_engine=ImageFont.Layout.RAQM)
    glyphs = []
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
            glyphs.append((code, glyph.point(COVERAGE).tobytes()))
    payload = pack(glyphs)
    output_path.write_bytes(payload)
    print(f"Wrote {len(glyphs)} glyphs, {len(payload)} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.font, args.output)
