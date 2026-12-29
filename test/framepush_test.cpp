// SquachWatch-CYD — the colours the overlapped frame push puts on the wire.
//
// What this guards: the overlapped push converts 8-bit colour to the panel's
// 16 bits itself, from a table, instead of letting TFT_eSPI do it a pixel at
// a time. A table built from arithmetic that differs by one bit shifts every
// colour on the device slightly; nothing would crash and no screen would look
// obviously wrong, and the only way to notice would be two boards side by
// side. So all 256 of them are checked here rather than by eye.
//
// The reference is derived from what the bits MEAN -- red and green are three
// bits each expanded to five and six, blue is two expanded to five -- rather
// than copied from the same expression the code uses, because a test that
// repeats the code's own arithmetic only proves the file was saved.
#include "test_util.h"
#include "frame_push.h"
#include <cstdint>

// Expand an n-bit field the way a display driver does: shift up and
// replicate the high bits down, so all-ones stays all-ones rather than
// landing just short of full scale.
static uint8_t red5(uint8_t r3)   { return (uint8_t)((r3 << 2) | (r3 >> 1)); }
static uint8_t green6(uint8_t g3) { return (uint8_t)((g3 << 3) | g3); }

// The wire word has the panel's high byte in its LOW half, because the SPI
// hardware sends a word lowest address first. Undo that to read it back as
// an ordinary RGB565 value.
static uint16_t asRgb565(uint16_t wire) {
    return (uint16_t)(((wire & 0xFF) << 8) | (wire >> 8));
}

int main() {
    suite("Every one of the 256 colours");
    {
        int wrongRed = 0, wrongGreen = 0, wrongBlue = 0;
        // The four blue levels are the library's own, and they are NOT the
        // replication the other two channels get: that would give 0/10/21/31
        // and the driver uses 11 for the second one. Named here so the
        // difference is a decision on the record rather than a typo.
        static const uint8_t BLUE5[4] = { 0, 11, 21, 31 };
        for (int i = 0; i < 256; i++) {
            const uint8_t c = (uint8_t)i;
            const uint16_t px = asRgb565(FramePush::rgb332Wire(c));
            if (((px >> 11) & 0x1F) != red5((uint8_t)((c >> 5) & 0x07)))   wrongRed++;
            if (((px >>  5) & 0x3F) != green6((uint8_t)((c >> 2) & 0x07))) wrongGreen++;
            if (( px        & 0x1F) != BLUE5[c & 0x03])                    wrongBlue++;
        }
        ck("red lands where the bits say",   wrongRed   == 0);
        ck("green lands where the bits say", wrongGreen == 0);
        ck("blue lands where the bits say",  wrongBlue  == 0);
    }

    suite("The ends of the scale");
    // Full scale has to stay full scale. An expansion that only shifts leaves
    // white at 248,252,248 -- a faintly dirty white that survives a look.
    ck("black is black", FramePush::rgb332Wire(0x00) == 0x0000);
    ck("white is white", FramePush::rgb332Wire(0xFF) == 0xFFFF);

    suite("Each channel on its own");
    // A swapped pair of shifts is the likeliest slip and it hides well in
    // the sweep, so the primaries are named.
    ck("full red is red alone",     asRgb565(FramePush::rgb332Wire(0xE0)) == 0xF800);
    ck("full green is green alone", asRgb565(FramePush::rgb332Wire(0x1C)) == 0x07E0);
    ck("full blue is blue alone",   asRgb565(FramePush::rgb332Wire(0x03)) == 0x001F);

    suite("Blue really does only have four steps");
    // The constraint the artwork is drawn around. If this ever reads five,
    // the backgrounds were designed against a screen that does not exist.
    {
        bool seen[32] = { false };
        int distinct = 0;
        for (int i = 0; i < 256; i++) {
            const uint8_t b = (uint8_t)(asRgb565(FramePush::rgb332Wire((uint8_t)i)) & 0x1F);
            if (!seen[b]) { seen[b] = true; distinct++; }
        }
        ck("four distinct blues across all 256 colours", distinct == 4);
    }

    suite("The high byte is in the low half of the word");
    // The words go into the FIFO as-is and the hardware sends the low byte
    // first, so this IS the wire order. Backwards gives a recognisably wrong
    // picture on the board and a right one in the emulator -- worth stating.
    ck("red's bits are in the byte that goes out first",
       (FramePush::rgb332Wire(0xE0) & 0xFF) == 0xF8);

    // ---- the span planner ----
    // What this guards: a span that misses a changed row by one is a stale
    // line on the panel that nothing downstream would ever notice.
    suite("Rows to send: nothing changed, everything changed, one row");
    {
        static bool ch[320];
        FramePush::RowSpan sp[96];
        for (int i = 0; i < 320; i++) ch[i] = false;
        ck("no change, no spans", FramePush::frameSpans(ch, 240, 1, sp, 96) == 0);
        for (int i = 0; i < 240; i++) ch[i] = true;
        int n = FramePush::frameSpans(ch, 240, 1, sp, 96);
        ck("all changed is one span of the whole frame", n == 1 && sp[0].r0 == 0 && sp[0].r1 == 240);
        for (int i = 0; i < 320; i++) ch[i] = false;
        ch[7] = true;
        n = FramePush::frameSpans(ch, 240, 2, sp, 96);
        ck("one row, aligned to pairs, is the pair that holds it", n == 1 && sp[0].r0 == 6 && sp[0].r1 == 8);
        ch[7] = false; ch[239] = true;
        n = FramePush::frameSpans(ch, 240, 2, sp, 96);
        ck("the last row, aligned, stays inside the frame", n == 1 && sp[0].r0 == 238 && sp[0].r1 == 240);
        for (int i = 0; i < 320; i++) ch[i] = (i % 2) == 1;
        n = FramePush::frameSpans(ch, 240, 2, sp, 96);
        ck("alternate rows at pair alignment merge into one span", n == 1 && sp[0].r0 == 0 && sp[0].r1 == 240);
    }

    suite("Rows to send: a thousand random patterns");
    {
        static bool ch[320];
        FramePush::RowSpan sp[96];
        uint32_t seed = 12345;
        int bad = 0;
        for (int t = 0; t < 1000 && bad == 0; t++) {
            const int32_t h = (t & 1) ? 320 : 240;
            const int32_t align = (t & 2) ? 2 : 1;
            const int maxOut = (t % 7 == 0) ? 3 : 96;     // sometimes starve it
            seed = seed * 1664525u + 1013904223u;
            const int density = (int)((seed >> 24) % 100);
            for (int32_t i = 0; i < h; i++) {
                seed = seed * 1664525u + 1013904223u;
                ch[i] = (int)((seed >> 16) % 100) < density;
            }
            const int n = FramePush::frameSpans(ch, h, align, sp, maxOut);
            // every changed row is covered
            for (int32_t i = 0; i < h; i++) {
                if (!ch[i]) continue;
                bool cov = false;
                for (int k = 0; k < n; k++) if (i >= sp[k].r0 && i < sp[k].r1) { cov = true; break; }
                if (!cov) bad++;
            }
            // spans are ordered, disjoint, aligned, in bounds, non-empty
            for (int k = 0; k < n; k++) {
                if (sp[k].r0 < 0 || sp[k].r1 > h || sp[k].r0 >= sp[k].r1) bad++;
                if (sp[k].r0 % align) bad++;
                if (sp[k].r1 % align && sp[k].r1 != h) bad++;
                if (k > 0 && sp[k].r0 < sp[k - 1].r1) bad++;
            }
            if (n > maxOut) bad++;
        }
        ck("every changed row is inside a span, every span is sound", bad == 0);
    }

    // Two pixels changing in the top bytes of two words used to cancel out one
    // time in 256: 260-odd of these 65536 pairs.
    suite("The record of what the panel shows");
    {
        const auto two = [](uint32_t a, uint32_t b) { return FramePush::hashStep(FramePush::hashStep(FramePush::hashStep(2166136261u, a << 24), 0x5A5A5A5Au), b << 24); };
        const uint32_t was = two(0x11, 0x22);
        int same = 0;
        for (uint32_t a = 0; a < 256; a++) for (uint32_t b = 0; b < 256; b++) if ((a != 0x11 || b != 0x22) && two(a, b) == was) same++;
        ck("no pair of changed pixels cancels out", same == 0);
    }

    // ---- the tiles ----
    // A pretend panel fed only what the rectangles say, against the frame it
    // should be showing. A tile missed is a stale square on somebody's screen.
    suite("Tiles to send: two thousand random frames on a pretend panel");
    {
        uint32_t seed = 777;
        const auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
        int missed = 0, twice = 0, loose = 0, windows = 0, most = 0;
        for (int t = 0; t < 2000; t++) {
            const int32_t tw = t % 3 == 0 ? 20 : t % 3 == 1 ? 15 : 30, blocks = t % 3 == 0 ? 30 : t % 3 == 1 ? 40 : 20;
            uint32_t want[40], mask[40]; int sent[40][31] = {};
            const uint32_t density = rnd() % 101;
            for (int32_t b = 0; b < blocks; b++) {
                want[b] = 0;
                for (int32_t x = 0; x < tw; x++) if (rnd() % 100 < density) want[b] |= 1u << x;
                if (t % 5 == 0) want[b] = b % 7 ? (1u << tw) - 1 : 0;      // whole blocks, with gaps
                mask[b] = want[b];
            }
            FramePush::TileRect r; int n = 0;
            for (int32_t at = 0; FramePush::nextTileRect(mask, blocks, at, r); n++) {
                if (r.x0 >= r.x1 || r.y0 >= r.y1 || r.x1 > tw || r.y1 > blocks) { loose++; break; }
                for (int b = r.y0; b < r.y1; b++) for (int x = r.x0; x < r.x1; x++) sent[b][x]++;
            }
            for (int32_t b = 0; b < blocks; b++) for (int32_t x = 0; x < tw; x++) {
                const int w = (want[b] >> x) & 1;
                if (w && !sent[b][x]) missed++;
                if (sent[b][x] > w) twice++;
            }
            windows += n; if (n > most) most = n;
        }
        ck("every changed tile goes out", missed == 0);
        ck("none goes out twice, and none that did not change", twice == 0);
        ck("every rectangle is inside the frame", loose == 0);
        ck("there were rectangles to look at", windows > 2000 && most > 50);
    }
    suite("Tiles to send: the shapes that matter");
    {
        FramePush::TileRect r; int32_t at = 0;
        uint32_t m[30]; for (int i = 0; i < 30; i++) m[i] = 0xFFFFF;
        ck("a whole frame is one window",
           FramePush::nextTileRect(m, 30, at, r) && r.x0 == 0 && r.x1 == 20 && r.y0 == 0 && r.y1 == 30 &&
           !FramePush::nextTileRect(m, 30, at, r));
        for (int i = 0; i < 30; i++) m[i] = 0;
        m[4] = m[5] = 0x38; m[6] = 0x78; at = 0;
        int n = 0; while (FramePush::nextTileRect(m, 30, at, r)) n++;
        ck("a column stops where the row below gets wider, and does not split it", n == 2);
    }

    return report();
}
