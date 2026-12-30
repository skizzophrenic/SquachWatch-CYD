// SquachWatch-CYD -- four more backgrounds for the S3 boards:
// WATERFALL, SERVER ROOM, ARCADE and PIPES. See include/extra_backgrounds.h.
//
// Every one is a function of the clock (and, for WATERFALL, a short history of
// the radio), not of how many times it has been called: the 3.5" CYD draws a
// frame in two bands with the same `now`, and anything that stepped per call
// would tear between them. WATERFALL's history is the one piece of state, and
// it moves by the clock too (a row every ROW_MS), so the second band of a
// frame finds the same rows the first did.
#include "extra_backgrounds.h"

#if SQW_BG_PLUS
#include "theme.h"
#include "detection.h"
#include "draw_band.h"
#include <math.h>
#include <string.h>

namespace Theme {

namespace {

uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
uint32_t hash2(uint32_t a, uint32_t b) { return hash32(a * 0x9E3779B1u ^ hash32(b + 0x632BE5ABu)); }

const DetectionEngine* s_eng = nullptr;   // the last engine drawActiveBackground() handed over

// A thick line with flat ends: TFT_eSPI's wide line, or a rectangle when the
// line is level or upright (most of PIPES), which is cheaper and squarer.
void thick(TFT_eSPI& t, int x0, int y0, int x1, int y1, int w, uint16_t c) {
    if (w < 1) w = 1;
    if (y0 == y1) { if (x1 < x0) { int k = x0; x0 = x1; x1 = k; } t.fillRect(x0, y0 - w / 2, x1 - x0 + 1, w, c); return; }
    if (x0 == x1) { if (y1 < y0) { int k = y0; y0 = y1; y1 = k; } t.fillRect(x0 - w / 2, y0, w, y1 - y0 + 1, c); return; }
    t.drawWideLine(x0, y0, x1, y1, w, c);
}

// ---- WATERFALL ---------------------------------------------------------------
// A waterfall of the 2.4 GHz band: channels 1 to 13 across, time running
// down, newest at the top. The rows are the engine's own per-channel WiFi
// activity (what THE GIBSON's packets come from), sampled every ROW_MS, over a
// noise floor and the band's usual chatter, so it is never a still picture.
const uint16_t ROW_MS = 110;
const uint8_t  ROWS   = 96;               // history kept; the screen shows what fits
const uint8_t  CH     = 13;
uint8_t  s_rows[ROWS][CH];
uint32_t s_rowSeq = 0;                    // rows recorded so far (the top row's number)
uint32_t s_rowAt  = 0;

void spectrumStep(uint32_t now) {
    if (s_rowAt && now - s_rowAt < ROW_MS) return;
    uint32_t steps = s_rowAt ? (now - s_rowAt) / ROW_MS : 1;
    if (steps > ROWS) steps = ROWS;
    s_rowAt = s_rowAt ? s_rowAt + steps * ROW_MS : now;
    while (steps--) {
        s_rowSeq++;
        uint8_t* r = s_rows[s_rowSeq % ROWS];
        for (uint8_t c = 0; c < CH; c++) r[c] = s_eng ? s_eng->channelActivity((uint8_t)(c + 1)) : 0;
    }
}

// The band's own chatter: beacons on 1, 6 and 11 most of the time, a burst
// somewhere else now and then. Hashed off the row number, so a row looks the
// same on every pass that draws it.
uint8_t chatter(uint32_t row, uint8_t c) {
    const uint32_t h = hash2(row, c);
    if ((c == 0 || c == 5 || c == 10) && (h & 7u) < 3) return (uint8_t)(70 + (h >> 8) % 60);
    if ((h & 63u) == 0) return (uint8_t)(90 + (h >> 8) % 120);
    return 0;
}

// Energy at a point across the band (0..CH-1 in channel units): every channel
// spreads over about two channels either side, as a 22 MHz WiFi channel does.
uint16_t energyAt(const uint8_t* real, uint32_t row, float f) {
    int best = 0;
    const int c0 = (int)f - 2 < 0 ? 0 : (int)f - 2, c1 = (int)f + 3 > CH - 1 ? CH - 1 : (int)f + 3;
    for (int c = c0; c <= c1; c++) {
        const float d = fabsf(f - (float)c);
        if (d >= 2.2f) continue;
        const float k = 1.0f - d / 2.2f;
        int v = real[c] + chatter(row, (uint8_t)c);
        if (v > 255) v = 255;
        const int e = (int)(v * k * (0.6f + 0.4f * k));
        if (e > best) best = e;
    }
    return (uint16_t)best;
}

uint16_t heat(int v) {
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    const uint16_t deep = blend(BG, (uint16_t)0x0010, 160);
    if (v < 70)  return blend(deep, (uint16_t)0x0119, (uint16_t)(v * 256 / 70));
    if (v < 140) return blend((uint16_t)0x0119, (uint16_t)0x07FF, (uint16_t)((v - 70) * 256 / 70));
    if (v < 200) return blend((uint16_t)0x07FF, (uint16_t)0xFFE0, (uint16_t)((v - 140) * 256 / 60));
    return blend((uint16_t)0xFFE0, (uint16_t)0xF800, (uint16_t)((v - 200) * 256 / 56));
}

void drawSpectrum(TFT_eSPI& t, uint32_t now, int y0, int y1) {
    spectrumStep(now);
    const int w = t.width();
    // No scale or trace on top: the title bar sits over the band's first
    // rows on every screen, and they only ever showed under it.
    const int wfTop = y0;
    const int cw = w / 64 < 3 ? 3 : w / 64;
    const int cols = (w + cw - 1) / cw;
    const int rh = (y1 - wfTop) / 64 < 2 ? 2 : (y1 - wfTop) / 64;
    const float fPerCol = (float)(CH - 1) / (float)(cols - 1 > 0 ? cols - 1 : 1);

    // The waterfall, newest row at the top.
    for (int y = wfTop, k = 0; y < y1; y += rh, k++) {
        const int hh = y + rh > y1 ? y1 - y : rh;
        if (!DrawBand::has(y, y + hh)) continue;
        if (k >= ROWS || (uint32_t)k >= s_rowSeq) { t.fillRect(0, y, w, hh, heat(0)); continue; }
        const uint32_t row = s_rowSeq - (uint32_t)k;
        const uint8_t* real = s_rows[row % ROWS];
        // Runs of the same colour go out as one rectangle.
        int runX = 0;
        uint16_t runC = 0;
        for (int c = 0; c <= cols; c++) {
            uint16_t col = 0;
            if (c < cols) {
                const int v = energyAt(real, row, c * fPerCol) + (int)(hash2(row, (uint32_t)c) & 31u);
                col = heat(v);
            }
            if (c == 0) { runC = col; continue; }
            if (c == cols || col != runC) {
                t.fillRect(runX, y, c * cw - runX, hh, runC);
                runX = c * cw; runC = col;
            }
        }
    }
}

// ---- SERVER ROOM ------------------------------------------------------------
// A row of racks under a cable tray, every unit with its LEDs going: disks
// flicker, switches chatter, a few things just glow. One red light somewhere
// blinks slowly; it moves to another rack every day.
void drawServerRoom(TFT_eSPI& t, uint32_t now, int y0, int y1) {
    const int w = t.width(), h = y1 - y0;
    const uint16_t wall = blend(BG, (uint16_t)0x10A6, 200);
    const int floorY = y0 + h * 84 / 100;
    if (DrawBand::has(y0, floorY)) t.fillRect(0, y0, w, floorY - y0, wall);
    // Raised floor: tiles, a cool light along each seam.
    if (DrawBand::has(floorY, y1)) {
        t.fillRect(0, floorY, w, y1 - floorY, (uint16_t)0x2126);
        const int tile = w / 10 < 16 ? 16 : w / 10;
        for (int x = 0; x < w; x += tile) t.drawFastVLine(x, floorY, y1 - floorY, (uint16_t)0x3A0D);
        for (int y = floorY, s = 4; y < y1; y += s, s += 3) t.drawFastHLine(0, y, w, (uint16_t)0x3A0D);
        t.drawFastHLine(0, floorY, w, blend(CYAN, BG, 150));
    }
    // Racks.
    const int n = w / 62 < 3 ? 3 : w / 62;
    const int gap = 5;
    const int rw = (w - gap * (n + 1)) / n;
    const int top = y0 + h / 10 + 6;
    const int uh = (floorY - top - 8) / 13 < 6 ? 6 : (floorY - top - 8) / 13;
    const uint32_t day = (uint32_t)(now / 86400000u);
    const uint32_t redRack = hash32(day) % (uint32_t)n, redUnit = 2 + (hash32(day + 7) % 9u);
    const int led = uh / 3 < 2 ? 2 : uh / 3;
    for (int r = 0; r < n; r++) {
        const int x = gap + r * (rw + gap);
        if (!DrawBand::has(top, floorY)) break;
        t.fillRect(x, top, rw, floorY - top, (uint16_t)0x18C3);           // frame
        t.fillRect(x + 3, top + 3, rw - 6, floorY - top - 6, (uint16_t)0x0841);
        for (int u = 0; u < 13; u++) {
            const int uy = top + 4 + u * uh;
            if (uy + uh > floorY - 4) break;
            const uint32_t kind = hash2((uint32_t)r, (uint32_t)u) % 5u;
            if (kind == 4) continue;                                      // an empty slot
            const uint16_t face = kind == 2 ? (uint16_t)0x2965 : (uint16_t)0x39E7;
            t.fillRect(x + 5, uy + 1, rw - 10, uh - 2, face);
            if (kind == 0) {
                // Disks: a row of trays, each with its own activity light.
                const int bays = (rw - 14) / (led * 3) > 8 ? 8 : (rw - 14) / (led * 3);
                for (int b = 0; b < bays; b++) {
                    const int bx = x + 7 + b * led * 3;
                    t.drawFastVLine(bx + led * 2, uy + 2, uh - 4, (uint16_t)0x18C3);
                    const bool on = (hash2((uint32_t)(r * 64 + u * 8 + b), now / 90u) & 3u) != 0;
                    t.fillRect(bx, uy + uh / 2 - led / 2, led, led, on ? (uint16_t)0x07E8 : (uint16_t)0x0200);
                }
            } else if (kind == 1) {
                // A switch: two rows of port lights, fast.
                for (int p = x + 8; p < x + rw - 8 - led; p += led + 2)
                    for (int q = 0; q < 2; q++) {
                        const bool on = (hash2((uint32_t)(p * 3 + q + r * 977), now / 60u) & 1u) != 0;
                        t.fillRect(p, uy + 2 + q * (led + 1), led, led, on ? (uint16_t)0xFDA0 : (uint16_t)0x3100);
                    }
            } else {
                // A server: power on, a heartbeat, a status light.
                t.fillRect(x + 8, uy + uh / 2 - led / 2, led, led, (uint16_t)0x07E8);
                const uint32_t per = 400 + hash2((uint32_t)r, (uint32_t)u + 50u) % 900u;
                const bool beat = (now / per) & 1u;
                t.fillRect(x + 8 + led * 2, uy + uh / 2 - led / 2, led, led, beat ? (uint16_t)0x05FF : (uint16_t)0x0109);
                // Vent slots.
                for (int v = x + rw / 2; v < x + rw - 8; v += 4) t.drawFastVLine(v, uy + 2, uh - 4, (uint16_t)0x2104);
            }
            if ((uint32_t)r == redRack && (uint32_t)u == redUnit && ((now / 700u) & 1u))
                t.fillRect(x + rw - 8 - led, uy + uh / 2 - led / 2, led, led, (uint16_t)0xF800);
        }
    }
    // The cable tray along the top, and cables sagging down into the racks.
    if (DrawBand::has(y0, top + 4)) {
        const int trayY = y0 + h / 20 + 2;
        t.fillRect(0, trayY, w, 5, (uint16_t)0x4228);
        t.drawFastHLine(0, trayY + 5, w, (uint16_t)0x2104);
        static const uint16_t CABLE[4] = { 0xFE60, 0x041F, 0xF904, 0x07F0 };
        for (int r = 0; r < n; r++) {
            const int x = gap + r * (rw + gap) + rw / 2;
            for (int k = 0; k < 3; k++) {
                const int xa = x - rw / 4 + k * rw / 4;
                const int sag = 3 + (int)(hash2((uint32_t)r, (uint32_t)k) % 5u);
                for (int s = 0; s < 6; s++) {
                    const float u0 = s / 6.0f, u1 = (s + 1) / 6.0f;
                    const int ya = trayY + 5 + (int)((top - trayY - 5) * u0 + sinf(u0 * 3.1416f) * sag);
                    const int yb = trayY + 5 + (int)((top - trayY - 5) * u1 + sinf(u1 * 3.1416f) * sag);
                    t.drawLine(xa + (int)(u0 * 4), ya, xa + (int)(u1 * 4), yb, CABLE[(r + k) & 3]);
                }
            }
        }
    }
}

// ---- ARCADE -----------------------------------------------------------------
// A row of cabinets under a neon sign, each screen running its attract mode,
// on the kind of carpet only an arcade has.
void attract(TFT_eSPI& t, uint32_t now, int kind, int sx, int sy, int sw, int sh) {
    const int px = sw / 16 < 1 ? 1 : sw / 16;
    if (kind == 0) {
        // A ball and two paddles.
        const uint32_t p = now % 2400u;
        const float u = p / 2400.0f;
        const int bx = sx + 2 + (int)((sw - 4 - px) * (u < 0.5f ? u * 2 : 2 - u * 2));
        const int by = sy + 2 + (int)((sh - 4 - px) * (0.5f + 0.45f * sinf(u * 12.566f)));
        t.fillRect(bx, by, px, px, WHITE);
        t.fillRect(sx + 1, by - px, px, px * 3, WHITE);
        t.fillRect(sx + sw - 1 - px, by - px, px, px * 3, WHITE);
        for (int y = sy + 1; y < sy + sh; y += px * 2) t.fillRect(sx + sw / 2, y, 1, px, (uint16_t)0x8410);
    } else if (kind == 1) {
        // Blocks marching side to side and dropping a row.
        const int step = (int)((now / 300u) % 16u);
        const int dx = (step < 8 ? step : 15 - step) * px / 2;
        const int dy = (int)((now / 4800u) % 3u) * px;
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 5; c++) {
                const uint16_t col = r == 0 ? (uint16_t)0xF81F : r == 1 ? (uint16_t)0x07FF : (uint16_t)0x07E0;
                const bool frame = ((now / 300u) & 1u) != 0;
                const int x = sx + 2 + dx + c * px * 3, y = sy + 2 + dy + r * px * 2;
                if (x + px * 2 > sx + sw) continue;
                t.fillRect(x, y, px * 2, px, col);
                t.fillRect(x + (frame ? 0 : px), y + px, px, px / 2 + 1, col);
            }
        const int sxp = sx + sw / 2 + (int)(sinf(now / 700.0f) * sw / 3);
        t.fillRect(sxp - px, sy + sh - px * 2, px * 3, px, (uint16_t)0x07E0);
    } else {
        // A mouth going round a ring of dots.
        const int cxs = sx + sw / 2, cys = sy + sh / 2;
        const int rx = sw / 2 - px * 2, ry = sh / 2 - px * 2;
        const float a = (now % 4000u) / 4000.0f * 6.2832f;
        for (int k = 0; k < 12; k++) {
            const float b = k / 12.0f * 6.2832f;
            float d = b - a; while (d < 0) d += 6.2832f;
            if (d < 0.25f) continue;                 // eaten
            t.fillRect(cxs + (int)(cosf(b) * rx), cys + (int)(sinf(b) * ry), px, px, (uint16_t)0xFFE0);
        }
        const int mx = cxs + (int)(cosf(a) * rx), my = cys + (int)(sinf(a) * ry);
        t.fillCircle(mx, my, px * 2, (uint16_t)0xFFE0);
        if ((now / 150u) & 1u) t.fillTriangle(mx, my, mx + px * 3, my - px * 2, mx + px * 3, my + px * 2, BLACK);
    }
}

// Where the cabinets were last drawn, for arcadeCabinetAt(): stale after a
// moment, like the other backgrounds' tap targets.
struct CabRect { int16_t x, y, w, h; };
CabRect  s_cab[8];
uint8_t  s_cabN = 0;
uint32_t s_cabAt = 0;

void drawArcade(TFT_eSPI& t, uint32_t now, int y0, int y1) {
    const int w = t.width(), h = y1 - y0;
    const int floorY = y0 + h * 80 / 100;
    if (DrawBand::has(y0, floorY)) {
        t.fillRect(0, y0, w, floorY - y0, blend(BG, (uint16_t)0x2008, 180));
        // The neon sign, buzzing: a letter drops out now and then.
        const char* sign = "ARCADE";
        const int ts = w >= 300 ? 3 : 2;
        t.setTextSize(ts);
        const int tw = 6 * ts * 6, tx = (w - tw) / 2, ty = y0 + 4;
        const uint32_t slot = now / 180u;
        const int dead = (hash32(slot / 6u) % 9u) < 2 ? (int)(hash32(slot) % 6u) : -1;
        for (int i = 0; i < 6; i++) {
            const char ch[2] = { sign[i], 0 };
            const uint16_t c = i == dead ? blend(VAPOR_PINK, BG, 200) : VAPOR_PINK;
            t.setTextColor(blend(c, BG, 140));
            t.setCursor(tx + i * 6 * ts + 1, ty + 1);
            t.print(ch);
            t.setTextColor(i == dead ? c : blend(c, WHITE, 60));
            t.setCursor(tx + i * 6 * ts, ty);
            t.print(ch);
        }
    }
    // Carpet: dark, with the same loud shapes scattered over and over.
    if (DrawBand::has(floorY, y1)) {
        t.fillRect(0, floorY, w, y1 - floorY, (uint16_t)0x1004);
        const int cell = 18;
        for (int y = floorY + 2; y < y1; y += cell)
            for (int x = 0; x < w; x += cell) {
                const uint32_t hsh = hash2((uint32_t)(x / cell), (uint32_t)((y - floorY) / cell));
                const int ox = x + (int)(hsh % 8u), oy = y + (int)((hsh >> 4) % 6u);
                static const uint16_t C[4] = { 0xF81F, 0x07FF, 0xFFE0, 0x87F0 };
                const uint16_t c = C[(hsh >> 8) & 3u];
                switch ((hsh >> 12) % 3u) {
                    case 0: t.drawTriangle(ox, oy + 5, ox + 3, oy, ox + 6, oy + 5, c); break;
                    case 1: t.drawCircle(ox + 3, oy + 3, 2, c); break;
                    default: t.drawLine(ox, oy + 3, ox + 2, oy, c); t.drawLine(ox + 2, oy, ox + 5, oy + 4, c); break;
                }
            }
    }
    // Cabinets standing on the carpet's edge.
    const int n = w / 70 < 3 ? 3 : w / 70;
    const int cwid = w / n - 8;
    const int ctop = y0 + h * 30 / 100;
    s_cabN = 0;
    s_cabAt = now ? now : 1u;
    for (int i = 0; i < n && i < 8; i++)
        s_cab[s_cabN++] = { (int16_t)(i * (w / n) + 4), (int16_t)ctop, (int16_t)cwid, (int16_t)(floorY - ctop) };
    if (!DrawBand::has(ctop, floorY + 2)) return;
    static const uint16_t BODY[4] = { 0x3011, 0x0193, 0x5000, 0x0280 };
    static const uint16_t MARQ[4] = { 0xFFE0, 0xF81F, 0x07FF, 0xFD20 };
    for (int i = 0; i < n; i++) {
        const int x = i * (w / n) + 4;
        const uint16_t body = BODY[i & 3];
        t.fillRect(x, ctop, cwid, floorY - ctop + 2, body);
        t.drawRect(x, ctop, cwid, floorY - ctop + 2, blend(body, WHITE, 60));
        // Marquee, lit.
        const int mh = (floorY - ctop) / 8;
        t.fillRect(x + 3, ctop + 3, cwid - 6, mh, MARQ[i & 3]);
        t.fillRect(x + 6, ctop + 3 + mh / 2 - 1, cwid - 12, 2, blend(MARQ[i & 3], BLACK, 120));
        // Screen, bezel and glow.
        const int sy = ctop + 6 + mh, sh = (floorY - ctop) * 40 / 100;
        t.fillRect(x + 4, sy, cwid - 8, sh, (uint16_t)0x2104);
        t.fillRect(x + 7, sy + 3, cwid - 14, sh - 6, BLACK);
        attract(t, now + (uint32_t)i * 777u, i % 3, x + 7, sy + 3, cwid - 14, sh - 6);
        // Control panel, a stick and two buttons.
        const int py = sy + sh + 3, ph = (floorY - ctop) / 8;
        t.fillRect(x + 2, py, cwid - 4, ph, blend(body, WHITE, 40));
        const int jx = x + cwid / 3, jy = py + ph / 2;
        t.drawLine(jx, jy, jx + (((now / 400u) + i) & 1u ? 2 : -2), jy - ph, BLACK);
        t.fillCircle(jx + (((now / 400u) + i) & 1u ? 2 : -2), jy - ph, 2, (uint16_t)0xF800);
        t.fillCircle(x + cwid * 2 / 3, jy, 2, (uint16_t)0x07FF);
        t.fillCircle(x + cwid * 2 / 3 + 6, jy, 2, (uint16_t)0xFFE0);
        // Coin door.
        t.fillRect(x + cwid / 2 - 4, floorY - (floorY - ctop) / 6, 8, 6, (uint16_t)0x2104);
        t.fillRect(x + cwid / 2 - 1, floorY - (floorY - ctop) / 6 + 1, 2, 4, (uint16_t)0xFD20);
    }
}

// ---- PIPES ------------------------------------------------------------------
// The old screensaver: pipes grow across the screen a joint at a time, turning
// at random, never crossing their own or each other's cells, until the screen
// is full; then a fresh one. Worked out from the clock each frame -- the walk
// for this cycle's seed is replayed up to how far along the cycle is.
void drawPipes(TFT_eSPI& t, uint32_t now, int y0, int y1) {
    const int w = t.width(), h = y1 - y0;
    t.fillRect(0, y0, w, h, blend(BG, BLACK, 160));
    const int cell = w / 14 < 12 ? 12 : w / 14;
    const int cols = w / cell, rows = h / cell;
    if (cols < 3 || rows < 3) return;
    const int ox = (w - cols * cell) / 2 + cell / 2, oy = y0 + (h - rows * cell) / 2 + cell / 2;
    const uint32_t STEP_MS = 90, CYCLE_STEPS = 260, HOLD_MS = 2500;
    const uint32_t cycleMs = STEP_MS * CYCLE_STEPS + HOLD_MS;
    const uint32_t seed = now / cycleMs;
    uint32_t todo = (now % cycleMs) / STEP_MS;
    if (todo > CYCLE_STEPS) todo = CYCLE_STEPS;

    uint8_t used[40 * 40 / 8];
    memset(used, 0, sizeof used);
    const int maxCells = (int)sizeof used * 8;
    if (cols * rows > maxCells) return;
    auto isUsed = [&](int c, int r) { const int i = r * cols + c; return (used[i >> 3] >> (i & 7)) & 1; };
    auto mark   = [&](int c, int r) { const int i = r * cols + c; used[i >> 3] |= (uint8_t)(1u << (i & 7)); };

    static const uint16_t PIPE[6] = { 0xF800, 0x07E0, 0x001F, 0xFFE0, 0xF81F, 0x07FF };
    const int pw = cell * 45 / 100 < 3 ? 3 : cell * 45 / 100;
    const int jr = pw * 65 / 100 + 1;
    uint32_t rng = hash32(seed * 2654435761u + 1u);
    auto rnd = [&]() { rng = hash32(rng + 0x9E3779B9u); return rng; };
    static const int8_t DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };

    for (int pipe = 0; todo > 0 && pipe < 8; pipe++) {
        // Find a free start.
        int c = 0, r = 0, tries = 0;
        do { c = (int)(rnd() % (uint32_t)cols); r = (int)(rnd() % (uint32_t)rows); } while (isUsed(c, r) && ++tries < 40);
        if (isUsed(c, r)) break;
        mark(c, r);
        const uint16_t col = PIPE[(seed + (uint32_t)pipe) % 6u];
        const uint16_t dark = blend(col, BLACK, 150), hi = blend(col, WHITE, 120);
        int dir = (int)(rnd() & 3u);
        const int len = 18 + (int)(rnd() % 40u);
        int x = ox + c * cell, y = oy + r * cell;
        t.fillCircle(x, y, jr + 1, dark);
        t.fillCircle(x, y, jr, col);
        for (int s = 0; s < len && todo > 0; s++, todo--) {
            // Mostly straight on; sometimes a turn; never into a used cell.
            int nd = dir;
            if ((rnd() % 100u) < 28u) nd = (dir + ((rnd() & 1u) ? 1 : 3)) & 3;
            int k = 0;
            for (; k < 4; k++) {
                const int d = (nd + k) & 3, nc = c + DX[d], nr = r + DY[d];
                if (nc >= 0 && nr >= 0 && nc < cols && nr < rows && !isUsed(nc, nr)) { nd = d; break; }
            }
            if (k == 4) break;                      // boxed in: this pipe ends
            const bool turn = nd != dir;
            c += DX[nd]; r += DY[nd];
            mark(c, r);
            const int nx = ox + c * cell, ny = oy + r * cell;
            if (DrawBand::has((y < ny ? y : ny) - pw, (y > ny ? y : ny) + pw)) {
                thick(t, x, y, nx, ny, pw + 2, dark);
                thick(t, x, y, nx, ny, pw, col);
                // The shine along the top or left edge of the pipe.
                if (y == ny) thick(t, x, y - pw / 4, nx, ny - pw / 4, pw / 4 < 1 ? 1 : pw / 4, hi);
                else         thick(t, x - pw / 4, y, nx - pw / 4, ny, pw / 4 < 1 ? 1 : pw / 4, hi);
            }
            if (turn) {
                t.fillCircle(x, y, jr + 1, dark);
                t.fillCircle(x, y, jr, col);
                t.fillCircle(x - jr / 3, y - jr / 3, jr / 3 < 1 ? 1 : jr / 3, hi);
            }
            dir = nd; x = nx; y = ny;
        }
        t.fillCircle(x, y, jr + 1, dark);
        t.fillCircle(x, y, jr, col);
    }
}

}  // namespace

void setExtraBackgroundEngine(const DetectionEngine* eng) { s_eng = eng; }

int arcadeCabinetAt(int x, int y, uint32_t now) {
    if (Settings::background() != Settings::Background::ARCADE || !s_cabAt || now - s_cabAt > 500) return -1;
    for (uint8_t i = 0; i < s_cabN; i++) {
        const CabRect& c = s_cab[i];
        if (x >= c.x && x < c.x + c.w && y >= c.y && y < c.y + c.h) return i;
    }
    return -1;
}

bool drawExtraBackground(TFT_eSPI& t, Settings::Background b, uint32_t now, int yStart, int yEnd) {
    switch (b) {
        case Settings::Background::WATERFALL: drawSpectrum(t, now, yStart, yEnd);   return true;
        case Settings::Background::SERVERS:   drawServerRoom(t, now, yStart, yEnd); return true;
        case Settings::Background::ARCADE:    drawArcade(t, now, yStart, yEnd);     return true;
        case Settings::Background::PIPES:     drawPipes(t, now, yStart, yEnd);      return true;
        default: return false;
    }
}

}  // namespace Theme

#endif
