#if (defined(TDECK_PLUS) && SQW_CHAT_FONTS) || defined(SQW_CHAT_TEXT_TEST)
#include "chat_text.h"

#include <stddef.h>
#include <stdint.h>

extern "C" const uint8_t sqw_tw_chat_font_start[];
extern "C" const uint8_t sqw_tw_chat_font_end[];
extern "C" const uint8_t sqw_emoji_chat_font_start[];
extern "C" const uint8_t sqw_emoji_chat_font_end[];

namespace ChatText {
namespace {

struct EmojiGlyph {
    uint32_t codepoint;
    uint8_t packed[(FULL_GLYPH * FULL_GLYPH + 4) / 5];
};
static_assert(sizeof(EmojiGlyph) == 56, "The emoji bitmap layout must match the generator");

struct Character {
    uint32_t codepoint;
    const char* next;
};

Character decode(const char* text) {
    const uint8_t first = static_cast<uint8_t>(*text);
    if (first < 0x80) return {first, text + 1};

    uint32_t codepoint;
    uint8_t bytes;
    if (first >= 0xc2 && first <= 0xdf) {
        codepoint = first & 0x1f;
        bytes = 2;
    } else if (first >= 0xe0 && first <= 0xef) {
        codepoint = first & 0x0f;
        bytes = 3;
    } else if (first >= 0xf0 && first <= 0xf4) {
        codepoint = first & 0x07;
        bytes = 4;
    } else {
        return {0xfffd, text + 1};
    }

    for (uint8_t i = 1; i < bytes; ++i) {
        const uint8_t next = static_cast<uint8_t>(text[i]);
        if ((next & 0xc0) != 0x80) return {0xfffd, text + 1};
        codepoint = (codepoint << 6) | (next & 0x3f);
    }
    if ((bytes == 3 && codepoint < 0x800) || (bytes == 4 && codepoint < 0x10000) ||
        (codepoint >= 0xd800 && codepoint <= 0xdfff) || codepoint > 0x10ffff) {
        return {0xfffd, text + 1};
    }
    return {codepoint, text + bytes};
}

uint16_t read16(const uint8_t* p) {
    return p[0] | (uint16_t(p[1]) << 8);
}

struct Cell {
    uint8_t samples[32 + FULL_GLYPH * FULL_GLYPH] = {};
    uint8_t* pixels() { return samples + 32; }
};

// See tools/generate_tw_chat_font.py. Ranges map BMP code points to dense
// indices. Each group of 16 starts with the byte lengths of its glyphs.
bool decodeCjk(uint32_t codepoint, Cell& cell) {
    const uint8_t* data = sqw_tw_chat_font_start;
    const size_t size = uintptr_t(sqw_tw_chat_font_end) - uintptr_t(data);
    if (size < 2) return false;
    const size_t count = read16(data);
    const size_t table = 2 + 6 * count;
    constexpr size_t modelBytes = 2 * 2187;  // two thresholds per 3^7 contexts
    if (size < table + modelBytes) return false;
    const uint8_t* model = data + table;
    size_t i = 0;
    while (i < count && codepoint > read16(data + 2 + i * 6 + 2)) ++i;
    if (i == count) return false;
    const uint8_t* range = data + 2 + i * 6;
    if (codepoint < read16(range)) return false;
    const size_t index = read16(range + 4) + codepoint - read16(range);
    const size_t pos = table + modelBytes + 4 * (index / 16);
    if (pos + 4 > size) return false;
    const uint32_t block = read16(data + pos) | (uint32_t(read16(data + pos + 2)) << 16);
    if (block > size - 16) return false;
    size_t offset = block + 16;
    for (size_t j = 0; j < index % 16; ++j) offset += data[block + j];
    const size_t len = data[block + index % 16];
    if (len < 2 || offset + len > size) return false;

    // Byte rANS. The 32 zero samples before pixels supply the initial
    // history. Each step consumes at most one byte and emits one level.
    const uint8_t* src = data + offset;
    const uint8_t* end = src + len;
    unsigned state = (unsigned(src[0]) << 8) | src[1];
    src += 2;
    for (int k = 0; k < FULL_GLYPH * FULL_GLYPH; ++k) {
        uint8_t* p = cell.pixels() + k;
        const int nearPixels = p[-16] * 9 + p[-1] * 3 + p[-17];
        const int farPixels = p[-15] * 27 + p[-32] * 9 + p[-2] * 3 + p[-31];
        const uint8_t* bounds = model + 2 * (nearPixels * 81 + farPixels);
        const unsigned slot = state & 255;
        const unsigned low = bounds[0], high = bounds[1];
        const unsigned start = slot < low ? 0 : slot < high ? low : high;
        const unsigned stop = slot < low ? low : slot < high ? high : 256;
        *p = slot < low ? 0 : slot < high ? 1 : 2;
        state = (stop - start) * (state >> 8) + slot - start;
        if (state < 256) {
            if (src == end) return false;
            state = (state << 8) | *src++;
        }
    }
    return state == 256 && src == end;
}

const uint8_t* findEmoji(uint32_t codepoint) {
    const auto* glyphs = reinterpret_cast<const EmojiGlyph*>(sqw_emoji_chat_font_start);
    const uintptr_t size = reinterpret_cast<uintptr_t>(sqw_emoji_chat_font_end) -
                           reinterpret_cast<uintptr_t>(sqw_emoji_chat_font_start);
    size_t first = 0;
    size_t last = size / sizeof(EmojiGlyph);
    while (first < last) {
        const size_t middle = first + (last - first) / 2;
        if (glyphs[middle].codepoint == codepoint) return glyphs[middle].packed;
        if (glyphs[middle].codepoint < codepoint) first = middle + 1;
        else last = middle;
    }
    return nullptr;
}

char latin(uint32_t codepoint) {
    return codepoint < 32 || codepoint == 127 ? ' ' : static_cast<char>(codepoint);
}

int advance(TFT_eSPI& target, uint32_t codepoint, int size) {
    if (codepoint == 0x200d || codepoint == 0x20e3 || codepoint == 0xfe0e ||
        codepoint == 0xfe0f || (codepoint >= 0x1f3fb && codepoint <= 0x1f3ff)) return 0;
    if (codepoint >= 128) return size == COMPACT_GLYPH ? COMPACT_ADVANCE : size;
    const char ascii[]{latin(codepoint), '\0'};
    return target.textWidth(ascii);
}

// The 16-to-10 resize uses a common grid where each source pixel covers
// five units and each output pixel covers eight.
struct SampleSpan {
    uint8_t first;
    uint8_t weights[3];
};

static_assert(FULL_GLYPH == 16 && COMPACT_GLYPH == 10, "The weights match the 16-to-10 resize");
constexpr SampleSpan compactSpans[COMPACT_GLYPH] = {
    { 0, {5, 3, 0}}, { 1, {2, 5, 1}}, { 3, {4, 4, 0}}, { 4, {1, 5, 2}}, { 6, {3, 5, 0}},
    { 8, {5, 3, 0}}, { 9, {2, 5, 1}}, {11, {4, 4, 0}}, {12, {1, 5, 2}}, {14, {3, 5, 0}},
};

// RGB565 shade at quarter coverage. Chat is drawn into an RGB332 sprite.
uint16_t shade(uint16_t fg, uint16_t bg, unsigned quarters) {
    const unsigned r = ((fg >> 11) * quarters + (bg >> 11) * (4 - quarters)) / 4;
    const unsigned g = (((fg >> 5) & 63) * quarters + ((bg >> 5) & 63) * (4 - quarters)) / 4;
    const unsigned b = ((fg & 31) * quarters + (bg & 31) * (4 - quarters)) / 4;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

void drawCompactGlyph(TFT_eSPI& target, const uint8_t* pixels, int x, int y,
                      const uint16_t* palette) {
    // A zero row pads the last vertical span. The last horizontal span
    // gives its third sample zero weight.
    uint8_t horizontal[FULL_GLYPH + 1][COMPACT_GLYPH] = {};
    for (int row = 0; row < FULL_GLYPH; ++row) {
        const uint8_t* source = pixels + row * FULL_GLYPH;
        for (int col = 0; col < COMPACT_GLYPH; ++col) {
            const auto& span = compactSpans[col];
            int coverage = source[span.first] * span.weights[0] +
                           source[span.first + 1] * span.weights[1];
            if (span.weights[2]) coverage += source[span.first + 2] * span.weights[2];
            horizontal[row][col] = static_cast<uint8_t>(coverage);
        }
    }
    for (int row = 0; row < COMPACT_GLYPH; ++row) {
        const auto& span = compactSpans[row];
        const auto* samples = horizontal + span.first;
        for (int col = 0; col < COMPACT_GLYPH; ++col) {
            const int coverage = samples[0][col] * span.weights[0] +
                                 samples[1][col] * span.weights[1] +
                                 samples[2][col] * span.weights[2];
            const int level = (coverage + 16) / 32;
            if (level) target.drawPixel(x + col, y + row, palette[level]);
        }
    }
}

void drawGlyph(TFT_eSPI& target, uint32_t codepoint, int x, int y,
               int size, const uint16_t* palette) {
    Cell cell;
    uint8_t* pixels = cell.pixels();
    if (codepoint > 0xffff || !decodeCjk(codepoint, cell)) {
        const uint8_t* packed = findEmoji(codepoint);
        if (!packed) {
            target.drawRect(x + 2, y + 2, size - 4, size - 4, palette[4]);
            return;
        }
        // The emoji atlas packs five base-3 pixels per byte.
        for (int i = 0; i < FULL_GLYPH * FULL_GLYPH; i += 5) {
            uint8_t value = packed[i / 5];
            for (int j = 0; j < 5 && i + j < FULL_GLYPH * FULL_GLYPH; ++j) {
                pixels[i + j] = value % 3;
                value /= 3;
            }
        }
    }
    if (size == COMPACT_GLYPH) {
        drawCompactGlyph(target, pixels, x, y, palette);
        return;
    }
    for (int iy = 0; iy < size; ++iy) {
        const uint8_t* row = pixels + (iy * FULL_GLYPH / size) * FULL_GLYPH;
        int start = 0;
        uint8_t previous = 0;
        for (int ix = 0; ix <= size; ++ix) {
            const uint8_t level = ix < size ? row[ix * FULL_GLYPH / size] : 0;
            if (level != previous) {
                if (previous) target.drawFastHLine(x + start, y + iy, ix - start, palette[previous * 2]);
                start = ix;
                previous = level;
            }
        }
    }
}

int drawRange(TFT_eSPI& target, const char* p, const char* end, int x, int y,
              int width, uint16_t color, uint16_t background, int size, int ascent) {
    const int right = x + width;
    const bool compact = size == COMPACT_GLYPH;
    const uint16_t palette[] = { background, shade(color, background, 1), shade(color, background, 2),
                                 shade(color, background, 3), color };
    target.setTextColor(color, background);
    while (p != end && *p) {
        const Character c = decode(p);
        const int step = advance(target, c.codepoint, size);
        if (x + step > right) break;
        if (!step) { p = c.next; continue; }
        if (c.codepoint < 128) {
            target.setCursor(x, y + ascent + (compact ? 1 : 0));
            target.write(static_cast<uint8_t>(latin(c.codepoint)));
        } else {
            drawGlyph(target, c.codepoint, x, y + (compact ? 1 : 0), size, palette);
        }
        x += step;
        p = c.next;
    }
    target.setCursor(x, y + ascent);
    return x;
}

} // namespace

bool needsFallback(const char* text) {
    for (; *text; ++text) if (static_cast<uint8_t>(*text) >= 128) return true;
    return false;
}

int drawClipped(TFT_eSPI& target, const char* text, int x, int y, int width,
                uint16_t color, uint16_t background, int glyphSize, int ascent) {
    return drawRange(target, text, nullptr, x, y, width, color, background, glyphSize, ascent);
}

int drawWrapped(TFT_eSPI& target, const char* text, int x, int y, int width,
                int lineHeight, int limitY, uint16_t color, uint16_t background,
                int ascent, bool draw) {
    const char* p = text;
    int lines = 0;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        const char* end = p;
        const char* wordBreak = nullptr;
        int used = 0;
        while (*end && *end != '\n') {
            const Character c = decode(end);
            const int step = advance(target, c.codepoint, FULL_GLYPH);
            if (used + step > width) {
                if (wordBreak && wordBreak > p) end = wordBreak;
                break;
            }
            used += step;
            if (c.codepoint == ' ') wordBreak = end;
            end = c.next;
        }
        if (draw && y + (lines + 1) * lineHeight <= limitY) {
            drawRange(target, p, end, x, y + lines * lineHeight, width, color,
                      background, FULL_GLYPH, ascent);
        }
        ++lines;
        if (*end == '\n') p = end + 1;
        else p = end == p ? decode(p).next : end;
    }
    return lines ? lines : 1;
}

} // namespace ChatText
#endif
