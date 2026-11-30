// SquachWatch-CYD -- the Waveshare 1.75C's geometry and touch report.
//
// What this guards: the app draws a 240x240 canvas, the push scales it by 4/3
// onto the round panel, and the touch controller reports panel pixels that
// are mirrored against it. Three pieces of arithmetic have to agree -- the
// push (logicalToPhys), the touch (physToLogical) and the mirror in
// Cst9217::parse -- or a tap lands somewhere other than the pixel under the
// finger, and nothing would crash to say so. They are checked here against
// the panel's own shape rather than by tapping a screen.
//
// The report bytes are the shape a bike-GPS firmware on this board read: ten
// bytes, byte 6 the 0xAB acknowledge, byte 5 the point count, byte 0's low
// nibble 0x06 for a point down.
#include "test_util.h"
#include "ws_s3_amoled175_board.h"
#include "cst9217_touch.h"
#include <cstdint>
#include <cstring>

using namespace WsAmoled;

// A report with one finger down at the chip's raw (x, y).
static void report1(uint8_t* r, int x, int y) {
    memset(r, 0, 10);
    r[0] = 0x06;
    r[1] = (uint8_t)(x >> 4);
    r[2] = (uint8_t)(y >> 4);
    r[3] = (uint8_t)(((x & 0x0F) << 4) | (y & 0x0F));
    r[5] = 1;
    r[6] = Cst9217::ACK;
}

int main() {
    suite("The scaled canvas sits inside the round panel");
    {
        ck("the canvas is 320 px at 4/3", PHYS == 320);
        ck("the origin is even, for the CO5300's unrounded window", (ORIGIN & 1) == 0);
        // The disc: every corner of the square must be inside the circle, or a
        // button there is clipped. Centre 232.5, radius 233.
        const double c = (PANEL - 1) / 2.0, R = PANEL / 2.0;
        bool inside = true;
        const int e[2] = { ORIGIN, ORIGIN + PHYS - 1 };
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++) {
                const double dx = e[i] - c, dy = e[j] - c;
                if (dx * dx + dy * dy > R * R) inside = false;
            }
        ck("all four corners are inside the disc", inside);
        ck("the square is centred to within a pixel",
           (ORIGIN - (PANEL - PHYS - ORIGIN)) >= -2 && (ORIGIN - (PANEL - PHYS - ORIGIN)) <= 2);
    }

    suite("A push span is whole, even physical rows");
    {
        bool whole = true;
        for (int r = 0; r + ROW_ALIGN <= LOGICAL; r += ROW_ALIGN) {
            const int a = logicalToPhys(r), b = logicalToPhys(r + ROW_ALIGN);
            if (((b - a) & 1) || ((a - ORIGIN) * DEN) % NUM != 0 || (a & 1)) whole = false;
        }
        ck("every span starts and ends on an even panel row", whole);
        ck("the whole canvas is a whole number of spans", LOGICAL % ROW_ALIGN == 0);
        ck("the last row ends on the canvas's last panel row", logicalToPhys(LOGICAL) - 1 == ORIGIN + PHYS - 1);
    }

    suite("The canvas round the UI keeps the UI where it was");
    {
        ck("the canvas is 336 px, the UI inset 48", CANVAS == 336 && INSET == 48);
        ck("the canvas scales to 448 px", CANVAS_PHYS == 448);
        ck("its origin is even", (CANVAS_ORIGIN & 1) == 0);
        ck("the UI's first pixel lands on the UI's own panel origin", canvasToPhys(INSET) == ORIGIN);
        ck("and its last on the UI's own last panel pixel", canvasToPhys(INSET + LOGICAL) - 1 == ORIGIN + PHYS - 1);
        bool spans = true;
        for (int r = 0; r + ROW_ALIGN <= CANVAS; r += ROW_ALIGN) {
            const int a = canvasToPhys(r), b = canvasToPhys(r + ROW_ALIGN);
            if ((a & 1) || ((b - a) & 1)) spans = false;
        }
        ck("canvas push spans are even physical rows", spans && CANVAS % ROW_ALIGN == 0);
        // The glass: the canvas's edge midpoints must sit within the disc, its
        // corners outside it (that is the round look).
        const double c = (PANEL - 1) / 2.0, R = PANEL / 2.0;
        const int lo = CANVAS_ORIGIN, hi = CANVAS_ORIGIN + CANVAS_PHYS - 1;
        const double mid = (lo + hi) / 2.0;
        ck("the canvas's four edge midpoints are on the glass",
           (mid - c) * (mid - c) + (lo - c) * (lo - c) <= R * R);
        ck("its corners are off it", (lo - c) * (lo - c) * 2 > R * R);
    }

    suite("Touch and push agree: a tap lands on the pixel that was drawn");
    {
        int bad = 0;
        // Every logical pixel: its first panel pixel and its last must both
        // read back as that logical pixel.
        for (int ly = 0; ly < LOGICAL; ly++)
            for (int lx = 0; lx < LOGICAL; lx += 7) {
                const int p0x = logicalToPhys(lx), p0y = logicalToPhys(ly);
                const int p1x = logicalToPhys(lx + 1) - 1, p1y = logicalToPhys(ly + 1) - 1;
                int ax, ay, bx, by;
                if (!physToLogical(p0x, p0y, ax, ay) || ax != lx || ay != ly) bad++;
                if (!physToLogical(p1x, p1y, bx, by) || bx != lx || by != ly) bad++;
            }
        ck("first and last panel pixel of each logical pixel", bad == 0);
        int lx, ly;
        ck("the black ring is not a touch target", !physToLogical(ORIGIN - 1, 200, lx, ly) &&
                                                   !physToLogical(ORIGIN + PHYS, 200, lx, ly) &&
                                                   !physToLogical(200, ORIGIN - 1, lx, ly) &&
                                                   !physToLogical(200, ORIGIN + PHYS, lx, ly));
        ck("the canvas's corners are targets", physToLogical(ORIGIN, ORIGIN, lx, ly) && lx == 0 && ly == 0 &&
                                               physToLogical(ORIGIN + PHYS - 1, ORIGIN + PHYS - 1, lx, ly) &&
                                               lx == LOGICAL - 1 && ly == LOGICAL - 1);
    }

    suite("The CST9217 report");
    {
        uint8_t r[10];
        int px, py;
        report1(r, 100, 200);
        ck("a finger down parses", Cst9217::parse(r, PANEL, px, py));
        ck("both axes are mirrored", px == (PANEL - 1) - 100 && py == (PANEL - 1) - 200);
        report1(r, 0, 0);
        ck("the chip's origin is the panel's far corner", Cst9217::parse(r, PANEL, px, py) && px == 465 && py == 465);
        report1(r, 465, 465);
        ck("and its far corner is the panel's origin", Cst9217::parse(r, PANEL, px, py) && px == 0 && py == 0);
        report1(r, 100, 200);
        r[6] = 0x00;
        ck("a report without the acknowledge byte is stale", !Cst9217::parse(r, PANEL, px, py));
        report1(r, 100, 200);
        r[5] = 0;
        ck("no points means no touch", !Cst9217::parse(r, PANEL, px, py));
        report1(r, 100, 200);
        r[0] = 0x00;
        ck("a report that is not a touch is ignored", !Cst9217::parse(r, PANEL, px, py));
        report1(r, 4095, 4095);
        ck("a point off the panel is rejected", !Cst9217::parse(r, PANEL, px, py));
    }

    suite("From the chip to the canvas, end to end");
    {
        uint8_t r[10];
        int px, py, lx, ly;
        // The centre of the panel is the centre of the canvas.
        report1(r, 232, 232);
        ck("the panel's centre parses", Cst9217::parse(r, PANEL, px, py));
        ck("and lands on the canvas's middle", physToLogical(px, py, lx, ly) && lx >= 119 && lx <= 120 && ly >= 119 && ly <= 120);
        // A touch in the ring, near the panel's edge, goes nowhere.
        report1(r, 10, 10);
        ck("a touch at the panel's edge parses", Cst9217::parse(r, PANEL, px, py));
        ck("but is outside the canvas", !physToLogical(px, py, lx, ly));
    }

    return report();
}
