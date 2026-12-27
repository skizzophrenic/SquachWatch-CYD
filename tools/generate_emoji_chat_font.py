"""Build the T-Deck chat emoji atlas from the monochrome Noto Emoji font.

The source is the SIL OFL 1.1 NotoEmoji[wght].ttf identified in
assets/chat-emoji/README.md. The font is a build input, not firmware content.
"""

import argparse
import hashlib
import struct
from pathlib import Path

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

SIZE = 16
SOURCE_SIZE = 64
INK_SIZE = 15
PIXELS_PER_BYTE = 5
PACKED_BYTES = (SIZE * SIZE + PIXELS_PER_BYTE - 1) // PIXELS_PER_BYTE
SOURCE_SHA256 = "de6c18832938afc99caf132b39d6a30a19bac7f2e812e28db2535b4608d27551"
COVERAGE = [0 if alpha < 48 else 1 if alpha < 176 else 2 for alpha in range(256)]
IGNORED = {0x200D, 0x20E3, 0xFE0E, 0xFE0F}


def arrow() -> Image.Image:
    """A small hand-drawn heavy arrow for U+279C, absent from Noto Emoji."""
    canvas = Image.new("L", (64, 64))
    ImageDraw.Draw(canvas).polygon(
        [(4, 27), (36, 27), (36, 11), (61, 32), (36, 53), (36, 37), (4, 37)],
        fill=255,
    )
    return canvas.resize((SIZE, SIZE), Image.Resampling.LANCZOS)


def middle_dot() -> Image.Image:
    """A centered Latin middle dot used in the SignalTest status message."""
    canvas = Image.new("L", (SIZE, SIZE))
    ImageDraw.Draw(canvas).ellipse((6, 6, 9, 9), fill=255)
    return canvas


def glyph(font: ImageFont.FreeTypeFont, codepoint: int) -> Image.Image | None:
    bounds = font.getbbox(chr(codepoint), anchor="ls")
    if bounds is None or bounds[0] == bounds[2] or bounds[1] == bounds[3]:
        return None
    left, top, right, bottom = bounds
    canvas = Image.new("L", (right - left + 8, bottom - top + 8))
    ImageDraw.Draw(canvas).text((4 - left, 4 - top), chr(codepoint),
                                font=font, fill=255, anchor="ls")
    content = canvas.getbbox()
    if content is None:
        return None
    tight = canvas.crop(content)
    scale = min(INK_SIZE / tight.width, INK_SIZE / tight.height)
    width = max(1, round(tight.width * scale))
    height = max(1, round(tight.height * scale))
    result = Image.new("L", (SIZE, SIZE))
    result.paste(tight.resize((width, height), Image.Resampling.LANCZOS),
                 ((SIZE - width) // 2, (SIZE - height) // 2))
    return result


def pack(image: Image.Image) -> bytes:
    pixels = image.point(COVERAGE).tobytes()
    pixels += bytes(PACKED_BYTES * PIXELS_PER_BYTE - len(pixels))
    return bytes(a + 3 * b + 9 * c + 27 * d + 81 * e
                 for a, b, c, d, e in zip(*[iter(pixels)] * PIXELS_PER_BYTE))


def generate(font_path: Path, output_path: Path) -> None:
    if hashlib.sha256(font_path.read_bytes()).hexdigest() != SOURCE_SHA256:
        raise ValueError("Noto Emoji source version differs from the reviewed font")
    with TTFont(font_path, lazy=True) as source:
        if source["name"].getDebugName(6) != "NotoEmoji-Regular":
            raise ValueError("Expected NotoEmoji[wght].ttf")
        codepoints = set(source.getBestCmap())
    codepoints.update((0x00B7, 0x279C))
    font = ImageFont.truetype(str(font_path), SOURCE_SIZE)
    payload = bytearray()
    for codepoint in sorted(codepoints):
        if codepoint < 128 or codepoint in IGNORED or 0x1F3FB <= codepoint <= 0x1F3FF:
            continue
        if codepoint == 0x00B7:
            image = middle_dot()
        elif codepoint == 0x279C:
            image = arrow()
        else:
            image = glyph(font, codepoint)
        if image is None:
            continue
        packed = pack(image)
        if not any(packed):
            continue
        payload.extend(struct.pack("<I", codepoint))
        payload.extend(packed)
    output_path.write_bytes(payload)
    print(f"Wrote {len(payload) // (4 + PACKED_BYTES)} glyphs, {len(payload)} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.font, args.output)
