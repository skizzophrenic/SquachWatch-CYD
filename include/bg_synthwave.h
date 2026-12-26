// SquachWatch-CYD -- the SYNTHWAVE background: a piece of theme.cpp, included once, inside namespace Theme.
// Sky gradient color at a given y, sampled by both drawSunsetSky (to
// paint the sky) and drawSunsetSun (to paint its horizon-cutout
// stripes with the matching sky color instead of a flat erase) so the
// sun reads as sinking INTO the sky rather than punching a hole in it.
//
// Ten flat steps, from the last of the night down to the fire along the horizon.
static uint16_t sunsetSkyColorAt(TFT_eSPI&, int y, int yTop, int yHoriz) {
    static const uint8_t SKY[10] = { C8(0,0,1), C8(1,0,1), C8(2,0,1), C8(3,0,2), C8(4,0,2), C8(5,0,2), C8(6,0,2), C8(6,1,1), C8(7,2,1), C8(7,3,1) };
    const int span = yHoriz - yTop, i = span > 0 ? (y - yTop) * 10 / span : 0;
    return c16(SKY[i < 0 ? 0 : i > 9 ? 9 : i]);
}

void drawSunsetSky(TFT_eSPI& t, uint32_t now, int yTop, int yHoriz) {
    KitPen pen(t);
    for (int y = DrawBand::top(yTop); y < DrawBand::bot(yHoriz); y++) if (pen.row(y)) { const uint16_t c = sunsetSkyColorAt(t, y, yTop, yHoriz); pen.fill(0, pen.w, rep4(c8of(c))); }
    // Every star is where its own number says: nothing to lay out or keep.
    now -= now % 200u;
    for (uint32_t i = 0; i < 18; i++) {
        const uint32_t h = kitHash(i + 3);
        kitTwinkle(pen, now, 2 + (int)(h % (uint32_t)(pen.w - 4)), yTop + (int)((h >> 12) % (uint32_t)((yHoriz - yTop) * 3 / 4 + 1)), (uint8_t)(h >> 24));
    }
}

void drawSunsetSun(TFT_eSPI& t, int cx, int cy, int r, int yTop, int yHoriz) {
    KitPen pen(t);
    // Five discs one inside another, a row at a time; the slits across it are the
    // sky it is drawn on, left as it is. No further than the horizon: the water goes
    // over the rest.
    static const uint8_t DISC[5][2] = { { 0, c8of(0xF98A) }, { 6, c8of(0xFB25) }, { 13, c8of(0xFD22) }, { 20, c8of(0xFEA8) }, { 27, c8of(0xFF92) } };
    for (int y = cy - r; y < yHoriz; y++) {
        const int d = y - cy;
        if ((d >= 4 && d < 40 && (d & 3) < 2) || !pen.row(y)) continue;
        for (int i = 0; i < 5; i++) {
            const int rr = r - DISC[i][0];
            if (rr < 1 || abs(d) > rr) break;
            const int half = isqrtInt(rr * rr + rr - d * d);
            pen.fill(cx - half, half * 2 + 1, rep4(DISC[i][1]));
        }
    }
    t.drawCircle(cx, cy, r, (uint16_t)0xFF5D);
}

void drawSeagulls(TFT_eSPI& t, uint32_t now, int yTop, int yHoriz) {
    KitPen pen(t);
    struct Bird { int16_t x, y; uint8_t speed; bool dir; };
    static const uint8_t N = 3;
    static Bird birds[N];
    static bool inited = false;
    static uint32_t lastStep = 0;
    int w = t.width();

    if (!inited) {
        for (int i = 0; i < N; i++) {
            birds[i].x     = (int16_t)random(0, w);
            birds[i].y     = (int16_t)(yTop + 4 + random(0, yHoriz - yTop - 12));
            birds[i].speed = (uint8_t)(1 + random(0, 3));
            birds[i].dir   = (random(0, 2) == 0);
        }
        inited = true;
        lastStep = now;
    }

    // Advance roughly every 40ms regardless of how often we're called,
    // so wing-flap speed doesn't depend on the caller's frame rate.
    if (now - lastStep >= 40) {
        lastStep = now;
        for (int i = 0; i < N; i++) {
            if (birds[i].dir) {
                birds[i].x += birds[i].speed;
                if (birds[i].x > w + 12) {
                    birds[i].x = -12;
                    birds[i].y = (int16_t)(yTop + 4 + random(0, yHoriz - yTop - 12));
                }
            } else {
                birds[i].x -= birds[i].speed;
                if (birds[i].x < -12) {
                    birds[i].x = (int16_t)(w + 12);
                    birds[i].y = (int16_t)(yTop + 4 + random(0, yHoriz - yTop - 12));
                }
            }
        }
    }

    uint16_t col = (uint16_t)0x1845;
    for (int i = 0; i < N; i++) {
        int bx = birds[i].x, by = birds[i].y;
        if (bx < -8 || bx > w + 8 || by < yTop || by >= yHoriz) continue;
        kitLine(pen, bx - 5, by - 2, bx, by, c8of(col));
        kitLine(pen, bx, by, bx + 5, by - 2, c8of(col));
    }
}

// Colour of the sun at a normalised radius (0 = core, 1 = rim),
// matching drawSunsetSun's five concentric bands. Split out so the
// water reflection below can shade itself the same way without
// re-drawing circles it would then have to distort.
// In whole numbers, ad out of r: the water's reflection asks once a row, and
// the C5 has no floating point.
static uint16_t sunBandColorAt(int ad, int r) {
    if (ad * 100 > 88 * r) return (uint16_t)0xF98A;
    if (ad * 100 > 72 * r) return (uint16_t)0xFB25;
    if (ad * 100 > 54 * r) return (uint16_t)0xFD22;
    if (ad * 100 > 36 * r) return (uint16_t)0xFEA8;
    return                        (uint16_t)0xFF92;
}
// floor(sqrt(v)) for v >= 0, in whole numbers.

// ---- SYNTHWAVE ------------------------------------------------------
// The boot splash already composed a sunset sky, a scanline-cut sun,
// gulls and a neon grid -- and then threw it away after three seconds.
// This is that scene promoted to a real background (and now used by the
// splash too), plus the parts that make it read as a *place* rather
// than a backdrop:
//
//   - a reflection in the floor, so the ground is a wet surface rather
//     than a flat plane.
//   - the sun's reflection shimmering with its own travelling gaps and
//     horizontal displacement, so the surface never slides as one
//     rigid sheet.
//   - a two-layer parallax ridgeline for depth at the horizon.
//   - a bloom band where the sun meets the waterline.
//
// Deliberately none of this reads pixels back. A true mirror would
// sample the framebuffer and warp it: ~32,000 readPixel/drawPixel pairs
// per frame, which on this hardware costs more than the entire rest of
// the frame does. Instead the reflection is recomputed from the same
// gradient function and circle equation the sky and sun were drawn
// from, one span per row -- a few hundred draw calls rather than tens
// of thousands, and it looks identical because it is the same maths.
// -DSQW_SYNTH_PROFILE=1 (bench): microseconds per part of the scene, every
// 32 frames on the console. How the water was found to be 70 ms on the C5.
#if SQW_SYNTH_PROFILE
static uint32_t s_sp[8], s_spN = 0, s_spAt = 0;
#define SP_MARK(i) do { const uint32_t _m = micros(); s_sp[i] += _m - s_spAt; s_spAt = _m; } while (0)
#else
#define SP_MARK(i) do {} while (0)
#endif
void drawSynthwave(TFT_eSPI& t, uint32_t now, int yTop, int yBottom,
                   float horizonFrac) {
    now = kitBeat(now);
#if SQW_SYNTH_PROFILE
    s_spAt = micros();
#endif
    const int w = t.width();
    const int band = yBottom - yTop;
    if (band < 48 || w < 32) return;

    if (horizonFrac < 0.15f) horizonFrac = 0.15f;
    if (horizonFrac > 0.85f) horizonFrac = 0.85f;
    const int yHoriz = yTop + (int)(band * horizonFrac);
    const int skyH   = yHoriz - yTop;
    const int seaH   = yBottom - yHoriz;
    if (skyH < 8 || seaH < 8) return;
    KitPen pen(t);

    // ---- sky -------------------------------------------------------
    drawSunsetSky(t, now, yTop, yHoriz);
    SP_MARK(0);
    // ---- sun -------------------------------------------------------
    const int sunR  = (skyH * 4) / 5;
    const int sunCx = w / 2;
    // Sunk further as it grew: at this radius a third of it above the
    // horizon put the top edge off the band entirely.
    const int sunCy = yHoriz - (sunR / 4);
    drawSunsetSun(t, sunCx, sunCy, sunR, yTop, yHoriz);
    SP_MARK(1);

    // ---- ridgeline -------------------------------------------------
    // Two layers, paler and taller behind, darker in front, so the
    // horizon has depth instead of being a bare line. Fixed profiles
    // generated once: a ridgeline that reshuffled every frame would
    // read as noise rather than landscape.
    static const uint8_t NPEAK = 9;
    static const uint8_t PEAK[2][NPEAK] = { { 62, 91, 44, 78, 36, 55, 97, 48, 83 }, { 21, 47, 33, 16, 25, 39, 18, 52, 30 } };      // hundredths of the height
    const int farMax  = skyH / 4;
    const int nearMax = skyH / 6;
    for (uint8_t layer = 0; layer < 2; layer++) {
        const uint8_t* pk = PEAK[layer];
        int      maxH = layer ? nearMax : farMax;
        uint16_t c    = layer ? (uint16_t)0x1824 : (uint16_t)0x3868;
        int step = w / (NPEAK - 1);
        if (step < 1) step = 1;
        // A row at a time: where each slope crosses it, and a run from there.
        // A call for each of the 640 columns took anything from 2 to 10 ms on
        // the CYD, by where the build happened to put the code (2026-12-25).
        for (int r = 1; r <= maxH; r++) {                      // r rows up from the horizon
            const int y = yHoriz - r;
            if (y < DrawBand::top(yTop) || y >= DrawBand::bot(yHoriz) || !pen.row(y)) continue;
            for (uint8_t i = 0; i + 1 < NPEAK; i++) {
                const int h0 = (pk[i] * maxH) / 100, h1 = (pk[i + 1] * maxH) / 100;
                if (h0 < r && h1 < r) continue;
                int a = 0, b = step;                           // the columns of this slope at least r tall
                if (h0 < r)      a = ((r - h0) * step + (h1 - h0) - 1) / (h1 - h0);
                else if (h1 < r) b = ((h0 - r + 1) * step + (h0 - h1) - 1) / (h0 - h1) - 1;
                int x = i * step + a, e = i * step + b + 1;
                if (e > w) e = w;
                if (e > x) pen.fill(x, e - x, rep4(c8of(c)));
            }
        }
    }

    SP_MARK(2);
    // ---- birds -----------------------------------------------------
    // Drawn after the ridgeline so nothing occludes them: they are the
    // nearest thing in the scene. Position is derived straight from
    // `now` rather than integrated frame to frame -- no accumulated
    // state means no drift, and no dt to clamp when the frame rate
    // moves around.
    //
    // The silhouette colour is deliberately close to the darkest part of
    // the sky. Crossing the sun they read as hard cut-outs, which is the
    // shot; out over open sky they nearly vanish, which is both cheaper
    // to look at and roughly what a distant bird actually does.
    {
        static const uint8_t NBIRD = 5;
        static const uint16_t BEAT[NBIRD] = { 22251, 19490, 17339, 15615, 14203 };      // wings: 120, 137, 154... ms a radian
        const uint16_t birdCol = (uint16_t)0x1824;
        const uint32_t span    = (uint32_t)(w + 28);
        for (uint8_t i = 0; i < NBIRD; i++) {
            // 0.009, 0.014 or 0.019 px per ms, in whole numbers: the C5 has
            // no floating-point unit, and a float `now` loses whole
            // milliseconds after four hours up.
            const uint32_t spd = 9 + (uint32_t)(i % 3) * 5;          // px per 1000 ms
            const int   x   = (int)(((uint64_t)kitCalm(now, 2) * spd / 1000 + (uint32_t)i * 63) % span) - 14;
            const uint32_t h = kitHash(i + 60u);
            const int   y   = yTop + 2 + (int)(h % (uint32_t)(skyH * 2 / 3 > 3 ? skyH * 2 / 3 - 2 : 1));
            if (y < yTop + 1 || y >= yHoriz - 1) continue;
            const int   sz  = 3 + (int)((h >> 16) % 3u);
            // Wing beat. Each bird carries its own phase so the flock
            // does not pulse in unison, which reads as one object.
            const int   flap = isin256((uint16_t)((kitCalm(now, 2) * BEAT[i] >> 8) + i * 17731));   // + i x 1.7 rad
            const int   dy   = (flap * sz * 179) / 65536;                                         // x 0.7
            if (x - sz < 0 || x + sz >= w) continue;
            // Two shallow strokes per wing give the gull kink; a single
            // straight V reads as a chevron, not a bird.
            kitLine(pen, x - sz, y - dy, x - sz / 2, y, c8of(birdCol));
            kitLine(pen, x - sz / 2, y, x, y - dy / 2, c8of(birdCol));
            kitLine(pen, x + sz, y - dy, x + sz / 2, y, c8of(birdCol));
            kitLine(pen, x + sz / 2, y, x, y - dy / 2, c8of(birdCol));
        }
    }

    SP_MARK(3);
    // ---- horizon bloom ---------------------------------------------
    for (int dy = -2; dy <= 1; dy++) {
        int y = yHoriz + dy;
        if (y < yTop || y >= yBottom) continue;
        uint8_t a = (dy == -1 || dy == 0) ? 235 : 120;
        pen.line(0, y, w, c8of(blend((uint16_t)0x5847, (uint16_t)0xFCB7, a)));
    }

    // ---- water -----------------------------------------------------
    // Sky and sun, mirrored and foreshortened, in a single pass per row:
    // the surface colour first, then the sun's reflection blended over
    // it where the mirrored row crosses the sun's circle.
    //
    // The sky reflection is not displaced horizontally, because it is a
    // flat horizontal gradient -- sliding it sideways would cost time
    // and show nothing. What reads as a moving surface is a travelling
    // *brightness* ripple, one sinf per row. The sun's reflection does
    // get displaced, because there the shape is visible.
    //
    // All in whole numbers (isin256, turnOf): up to six sines a row, a
    // hundred-odd rows, and on the ESP32-C5 -- no floating-point unit --
    // each sinf() was a hundred microseconds of software arithmetic. The
    // water alone took 70 ms of an 85 ms frame on the Marauder V8
    // (2026-10-12). d, the depth from horizon (0) to viewer (1), is kept as
    // the row offset dy over seaH; each "d x k radians" becomes
    // dy x (k x 65536 / 2 pi) / seaH of a sixteen-bit turn.
    const uint16_t waterBase = (uint16_t)0x0803;
    const uint16_t t210 = turnOf(now, 210.0f), t130 = turnOf(now, 130.0f);
    const uint16_t t190 = turnOf(now, 190.0f), t310 = turnOf(now, 310.0f);
    const uint16_t t260 = turnOf(now, 260.0f), t153 = turnOf(now, 260.0f / 1.7f);
    for (int y = DrawBand::top(yHoriz); y < DrawBand::bot(yBottom); y++) {
        const int dy = y - yHoriz;                            // d = dy / seaH
        const int srcY = yHoriz - (dy * skyH * 82) / (seaH * 100);

        // Two ripple rates so the surface never pulses uniformly.
        const int rip = isin256((uint16_t)((dy * 354633) / seaH - t210))            // d x 34
                      + isin256((uint16_t)((dy * 636253) / seaH + t130)) / 2;       // d x 61
        int dim = 196 - (dy * 118) / seaH + (rip * 17) / 256;
        if (dim < 24)  dim = 24;
        if (dim > 255) dim = 255;
        const uint16_t waterC =
            blend(waterBase, sunsetSkyColorAt(t, srcY, yTop, yHoriz), (uint8_t)dim);
        if (!pen.row(y)) continue;
        pen.fill(0, w, rep4(c8of(waterC)));

        // Sun reflection: same circle equation as the real sun, taken on
        // the mirrored row.
        const int delta = srcY - sunCy;
        if (delta <= -sunR || delta >= sunR) continue;
        const int half = isqrtInt(sunR * sunR - delta * delta);
        if (half <= 0) continue;

        // Two incommensurate rates, not one. A single sine gives gaps at
        // a perfectly fixed pitch, which the eye reads as banding --
        // regular stripes rather than water. Summing a second, unrelated
        // frequency (and a different time rate) means the pattern never
        // repeats over the surface. They also open up toward the viewer,
        // where the water is choppier.
        const int gap = isin256((uint16_t)((dy * 646683) / seaH - t190))                  // d x 62
                      + (isin256((uint16_t)((dy * 239899) / seaH + t310)) * 141) / 256;   // 0.55, d x 23
        if (gap > 13 - (dy * 102) / seaH) continue;                                       // 0.05 - d x 0.40

        const int wob = (isin256((uint16_t)((dy * 114734) / seaH + t260)) * (512 + (dy * 2816) / seaH)     // d x 11, 2 + 11d
                       + isin256((uint16_t)((dy * 281620) / seaH - t153)) * (256 + (dy * 1152) / seaH))    // d x 27, 1 + 4.5d
                        / 65536;

        // Blended over the water colour for this row, not over a flat
        // dark: reflected light sits *in* the surface. Blending the
        // sun's yellows against near-black was turning them olive.
        const uint8_t a = (uint8_t)(228 - (dy * 128) / seaH);
        const uint16_t c = blend(waterC, sunBandColorAt(delta < 0 ? -delta : delta, sunR), a);

        int x0 = sunCx - half + wob;
        int xs = x0 < 0 ? 0 : x0;
        int xe = x0 + half * 2; if (xe > w) xe = w;
        if (xe > xs) pen.fill(xs, xe - xs, rep4(c8of(c)));
    }

    SP_MARK(4);
    // ---- grid ------------------------------------------------------
    // Rungs only. The converging lines to the vanishing point were
    // fighting the reflection: they cut across the sun's bands and
    // reasserted a hard flat plane exactly where the water was doing
    // the work of looking like a surface. The scrolling rungs alone
    // still give the floor motion and depth.
    const uint16_t gridCol = blend(BG, CYAN, 70);
    const uint32_t period = 1100;
    for (uint32_t i = 0; i < 7; i++) {
        const int tt = (int)(((now + i * period / 7) % period) * 1024u / period);         // 0 at the horizon, 1024 at your feet
        const int y = yHoriz + (tt * tt >> 10) * seaH / 1024;
        if (y <= yHoriz || y >= yBottom) continue;
        const uint16_t fade = (uint16_t)(70 + (tt * 185 >> 10));
        pen.line(0, y, w, c8of(blend(BG, gridCol, fade)));
    }
    SP_MARK(5);
#if SQW_SYNTH_PROFILE
    if (++s_spN == 32) {
        Serial.printf("[synth] us/frame: sky+stars %lu  sun %lu  ridge %lu  birds %lu  water %lu  grid %lu  (sun r %d, sky %d, sea %d)\n",
                      s_sp[0] / 32, s_sp[1] / 32, s_sp[2] / 32, s_sp[3] / 32, s_sp[4] / 32, s_sp[5] / 32, sunR, skyH, seaH);
        memset(s_sp, 0, sizeof s_sp); s_spN = 0;
    }
#endif
}
