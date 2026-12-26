// SquachWatch-CYD -- the THE GIBSON background: a piece of theme.cpp, included once, inside namespace Theme.
// The RF spectrum screen, rebuilt as a run down a corridor of mainframe towers
// -- the Gibson from Hackers, which is also what talkingsasquach.com throws up
// when you type "hack the planet" into its terminal.
//
// What makes it cheap at all is that a tower is a BILLBOARD: positioned in 3D
// and scaled by depth, but drawn as an axis-aligned rectangle.
//
// Distant towers are not dimmed: red and green have eight levels here and blue
// four, so anything under roughly 15% brightness is black -- a "subtle" far
// tower is not subtle, it is absent. They go toward the sky's own colour.
//
// The trace across the middle is not decoration: x maps across WiFi channels
// 1-13 and its height is that channel's live activity, so real traffic deforms
// it. The slow wander underneath is what keeps the screen alive when nothing is
// on the air, which is nearly always. It is white because the towers own every
// other bright colour on screen.
static const char GIB_FEED[] = "ACCESS GRANTED\0" "GIBSON MAINFRAME\0" "ELLINGSON MINERAL\0" "ZERO COOL ONLINE\0" "ACID BURN ONLINE\0" "TRACING... FAILED\0"
    "WORM DEPLOYED\0" "UPLINK: ACTIVE\0" "DA VINCI VIRUS\0" "COOKIE: YOURS\0" "GARBAGE FILE LIVE\0" "THE PLAGUE SEEN";
static const uint8_t  GIB_FEED_N = 12;
static const int      GIB_N    = 28;      // towers in the ring, left and right in turn
static const int      GIB_SPAN = 1500 * 16;    // depth the ring wraps over
static const int      GIB_NEAR = 190 * 16;
static const int      GIB_PASS =  30 * 16;
// The towers beside the way through: how far out / 4, how wide, how high / 8,
// which colour. And the skyline: where / 4, how wide, how high / 4, colour, shade.
// No three of a colour together, no two neighbours of a height. Made by gibtab.py.
static const uint8_t GIB_TW[GIB_N][4] = { { 148, 181, 121, 1 }, { 97, 185, 132, 0 }, { 160, 176, 76, 2 }, { 109, 180, 86, 2 }, { 154, 185, 97, 2 },
    { 121, 176, 153, 0 }, { 166, 180, 164, 1 }, { 133, 171, 108, 0 }, { 178, 175, 118, 1 }, { 127, 180, 129, 2 }, { 95, 171, 73, 0 },
    { 139, 175, 83, 2 }, { 89, 179, 94, 1 }, { 151, 170, 150, 1 }, { 101, 175, 160, 1 }, { 164, 166, 104, 2 }, { 113, 170, 115, 2 },
    { 158, 174, 125, 0 }, { 125, 166, 69, 2 }, { 170, 170, 80, 1 }, { 137, 161, 136, 1 }, { 86, 165, 147, 1 }, { 131, 169, 157, 0 }, { 99, 161, 101, 2 },
    { 143, 165, 112, 0 }, { 93, 169, 122, 2 }, { 155, 160, 66, 1 }, { 105, 164, 76, 0 } };
static const uint8_t GIB_CITY[13][5] = { { 2, 46, 124, 0, 1 }, { 20, 36, 234, 0, 0 }, { 32, 53, 135, 1, 0 }, { 53, 49, 250, 2, 0 },
    { 72, 64, 87, 2, 1 }, { 92, 39, 207, 1, 0 }, { 108, 39, 54, 2, 0 }, { 122, 60, 162, 3, 1 }, { 142, 59, 242, 0, 1 }, { 164, 67, 143, 3, 1 },
    { 186, 71, 54, 3, 0 }, { 206, 45, 211, 1, 0 }, { 225, 54, 85, 1, 0 } };
// Every colour in it, from the palette in use, so it follows the theme and fades
// behind a menu: each mixed from two that come before it, and how far.
enum : uint8_t { G_BG, G_WH, G_CY, G_PU, G_GR, G_PK, G_YE, G_RE, G_OWN,
    G_SHADE = G_OWN, G_EDGE = G_SHADE + 3, G_WIN = G_EDGE + 3, G_NEAR = G_WIN + 3, G_FAR, G_TRACE, G_HAZE, G_STAR, G_DISC, G_CRATER, G_HALO, G_BEAM,
    G_LAMP = G_BEAM + 3, G_CWIN, G_PKT = G_CWIN + 4, G_TRACK = G_PKT + 2, G_MARK, G_NUM, G_NUMHI, G_OFF, G_ALL };
static const uint8_t GIB_MIX[G_ALL - G_OWN][3] = {
    { G_CY, G_BG, 185 }, { G_PU, G_BG, 185 }, { G_GR, G_BG, 185 }, { G_CY, G_WH, 70 }, { G_PU, G_WH, 70 }, { G_GR, G_WH, 70 },
    { G_CY, G_WH, 175 }, { G_PU, G_WH, 175 }, { G_GR, G_WH, 175 }, { G_GR, G_BG, 70 }, { G_GR, G_BG, 175 }, { G_CY, G_WH, 150 },
    { G_BG, G_PU, 110 }, { G_TRACE, G_BG, 130 }, { G_YE, G_WH, 130 }, { G_DISC, G_BG, 60 }, { G_BG, G_DISC, 60 },
    { G_BG, G_CY, 96 }, { G_BG, G_CY, 66 }, { G_BG, G_CY, 44 }, { G_CY, G_WH, 120 }, { G_CY, G_BG, 40 }, { G_YE, G_BG, 28 }, { G_GR, G_BG, 45 }, { G_PK, G_BG, 40 },
    { G_PK, G_WH, 80 }, { G_CY, G_WH, 100 }, { G_CY, G_BG, 180 }, { G_CY, G_WH, 140 }, { G_CY, G_BG, 130 }, { G_CY, G_WH, 160 }, { G_RE, G_BG, 190 } };
namespace bgst_gib {
struct State {
    uint32_t lastMs = 0;
    int      flyZ   = 0;                   // x 16
    uint32_t lockAt = 0, lockFirst = 0, lockMac = 0;
    int8_t   lockIdx  = -1;
    DetectionType lockType = DetectionType::UNKNOWN;
    uint8_t  peak[14] = {0};
    uint32_t peakAt = 0;
};
}  // namespace bgst_gib

// Which windows are lit: a scramble of the building, the column and the row.
static uint32_t gibWindow(int b, int c, int r) { return ((uint32_t)(b + 1) * 2654435761u) ^ ((uint32_t)(c + 1) * 40503u) ^ ((uint32_t)(r + 1) * 2246822519u); }

void drawGibson(TFT_eSPI& t, uint32_t now, int yStart, int yEnd,
                const DetectionEngine& eng) {
    now = kitBeat(now);
    bgst_gib::State& S = bgState<bgst_gib::State>(BGS_GIBSON);
    // CLEAR paints its counter block on top of this band afterwards, so all of
    // it is laid out against where the text begins. The band is still FILLED to
    // yEnd so nothing shows through beside the counters.
    const int w = t.width(), yBot = (s_bgTextTop > yStart + 40 && s_bgTextTop <= yEnd) ? s_bgTextTop : yEnd, bandH = yBot - yStart;
    if (bandH < 48) return;
    uint16_t C[G_ALL] = { BG, WHITE, CYAN, VAPOR_PURPLE, GREEN, VAPOR_PINK, VAPOR_YELLOW, RED };
    kitMix(C + G_OWN, C, GIB_MIX, G_ALL - G_OWN);
    const int hz = yStart + bandH * 52 / 100, floorH = yBot - 1 - hz, skyH = hz - yStart;   // the vanishing point
    // The walls keep their size against the band and the panel: x 3.04, x 256.
    const int xK = w * 778 / 256, hK = bandH * 778 / 256;

    uint32_t dt = S.lastMs ? now - S.lastMs : 16u;
    if (dt > 100u) dt = 100u;
    S.lastMs = now;
    S.flyZ = (S.flyZ + (int)dt * 16 / 5) % GIB_SPAN;              // a little over three units a frame
    int zs[GIB_N], far = 0;                                       // how far off each tower is; they stand evenly, so past the farthest they come in turn
    for (int i = 0; i < GIB_N; i++) {
        zs[i] = (i * (GIB_SPAN / 16) / GIB_N * 16 - S.flyZ + GIB_SPAN) % GIB_SPAN + GIB_PASS;
        if (zs[i] > zs[far]) far = i;
    }
    const auto groundY = [&](int z) { return hz + (floorH * 3496 + z / 2) / z; };

    // ---- a catch: one tower lights up and is held -------------------------------
    static const uint32_t LOCK_MS = 4200;
    const Detection* const d = eng.logCount() ? eng.logAt(0) : nullptr;
    if (d && !d->restored) {                                      // not one read back from the log at start
        const uint32_t mac4 = ((uint32_t)d->mac[2] << 24) | ((uint32_t)d->mac[3] << 16) | ((uint32_t)d->mac[4] <<  8) |  (uint32_t)d->mac[5];
        if (mac4 != S.lockMac || d->firstSeen != S.lockFirst) {
            S.lockMac = mac4; S.lockFirst = d->firstSeen; S.lockType = d->type;
            S.lockAt = now ? now : 1u;
            // Chosen once, so that it stays on one building: not the nearest, which
            // is gone inside a second, but one that will be near, and still in front,
            // when the lock runs out.
            S.lockIdx = 0;
            for (int i = 1; i < GIB_N; i++) if (abs(zs[i] - 954 * 16) < abs(zs[S.lockIdx] - 954 * 16)) S.lockIdx = (int8_t)i;
        }
    }
    const bool     locked  = S.lockAt && (now - S.lockAt) < LOCK_MS;
    const int      lockK   = locked ? (int)((now - S.lockAt) * 256u / LOCK_MS) : 256, lockA = 256 - lockK * 179 / 256;
    const uint16_t lockCol = colorFor(S.lockType);

    // ---- the sky ------------------------------------------------------------------
    t.fillRect(0, yStart, w, yEnd - yStart, C[G_BG]);
    KitPen pen(t);
    pen.clip(yStart, yBot);
    const uint8_t trace8 = c8of(C[G_TRACE]);
    const uint8_t HAZE[3] = { c8of(C[G_BG]), blend8(C[G_BG], C[G_PU], 70), blend8(C[G_BG], C[G_PU], 140) };
    kitSky(pen, hz - bandH / 4, hz, HAZE, 3);      // the glow it all stands in
    for (int i = 0; i < 44; i++) {
        const uint32_t r = (uint32_t)(i + 7) * 1103515245u, k = r & 7u;
        if (k == 7u && ((now / (700u + ((r >> 5) % 900u))) & 1u) == 0u) continue;
        pen.put((int)((r >> 8) % (uint32_t)w), yStart + 1 + (int)((r >> 17) % (uint32_t)(skyH - 3)), c8of(C[k > 5u ? G_TRACE : G_STAR]));
    }
    // Two searchlights, each three fans inside one another, cut off at the top.
    const int mr = skyH / 5, mx = w * 3 / 4 + 6, my = yStart + skyH / 3;     // the moon, behind the light
    bool lit = false;
    for (int L = 0; L < 2; L++) {
        const int bx = L ? w * 3 / 4 : w / 5, by = hz - skyH * 3 / 10;
        const int a  = (L ? 22947 : 9909) + kitSway(turnOf(now, 1900.0f) + L * 21904, 5737);
        int sm = 38;                                              // the steepest edge says how long they can be
        for (int k = -1; k <= 1; k++) { const int s = isin256((uint16_t)(a + k * 1721)); if (s > sm) sm = s; }
        int len = skyH * 8 / 5;
        if (len > (by - yStart - 1) * 256 / sm) len = (by - yStart - 1) * 256 / sm;
        if (len < 8) continue;
        // Is the moon in it? How far along the light it is, and how far off to the side.
        const int s = isin256((uint16_t)a), c = icos256((uint16_t)a), along = ((mx - bx) * c + (by - my) * s) >> 8, off = abs((mx - bx) * s - (by - my) * c) >> 8;
        if (along > -mr && off < mr + 5 + along * 44 / 256) lit = true;
        for (int q = 2; q >= 0; q--) {
            const int a0 = a - 574 * (q + 1), a1 = a + 574 * (q + 1);
            kitTri(pen, bx, by, bx + kitSway(a0 + 0x4000, len), by - kitSway(a0, len), bx + kitSway(a1 + 0x4000, len), by - kitSway(a1, len), c8of(C[G_BEAM + q]));
        }
        pen.box(bx - 1, by - 1, 3, 3, c8of(C[G_LAMP]));
    }
    // The moon, behind the light: painted plain, then again, tinted, as far as each
    // of the fans was found to reach on that row.
    if (mr >= 6) {
        static const uint8_t TINT[4] = { 96, 66, 44, 0 };
        uint8_t col[4][3], under[3];
        for (int l = 0; l < 4; l++) for (int k = 0; k < 3; k++) col[l][k] = blend8(C[k == 0 ? G_HALO : k == 1 ? G_DISC : G_CRATER], C[G_CY], TINT[l]);
        for (int l = 0; l < 3; l++) under[l] = c8of(C[G_BEAM + l]);
        const int R = mr + 2;
        const int SX[5] = { 0, 0, mr / 3, -(mr / 3), mr / 5 }, SY[5] = { 0, 0, -(mr / 3), mr / 5, mr / 2 }, SR[5] = { R, mr, mr / 4, mr / 3, mr / 5 };
        for (int dy = -R; dy <= R; dy++) {
            if (!pen.row(my + dy)) continue;
            int half[5], from[4], to[4];
            for (int k = 0; k < 5; k++) { const int d = dy - SY[k], q = SR[k] * SR[k] + SR[k] - d * d; half[k] = q < 0 ? -1 : isqrtInt(q); }
            for (int l = 0; l < 4; l++) { from[l] = l < 3 ? w : mx - half[0]; to[l] = l < 3 ? -1 : mx + half[0]; }
            if (lit) for (int x = from[3]; x <= to[3]; x++) {
                const uint8_t u = pen.p ? pen.p[x] : c8of(t.readPixel(x, my + dy));
                for (int l = 0; l < 3; l++) if (u == under[l]) { if (x < from[l]) from[l] = x; to[l] = x; }
            }
            for (int l = 3; l >= 0; l--)
                for (int k = 0; k < 5; k++) {
                    int a = mx + SX[k] - half[k], b = mx + SX[k] + half[k];
                    if (a < from[l]) a = from[l];
                    if (b > to[l])   b = to[l];
                    if (half[k] >= 0 && b >= a) pen.fill(a, b - a + 1, rep4(col[l][k < 2 ? k : 2]));
                }
        }
    }
    // ---- the skyline --------------------------------------------------------------
    static const uint8_t DIM[4][2] = { {135,178}, {100,142}, {150,190}, {140,182} };
    int budget = 140;
    for (int b = 0; b < (int)(sizeof GIB_CITY / sizeof GIB_CITY[0]); b++) {
        const uint8_t* const q = GIB_CITY[b];
        const int bx = q[0] * 4 * w / 1000, wd = q[1] * w / 1000, bh = q[2] * 4 * (skyH - 10) / 1000, by = hz - bh, ch = q[3];
        if (wd < 5 || bh < 7) continue;
        pen.box(bx, by, wd, bh, blend8(C[G_CY + ch], C[G_BG], DIM[ch][q[4]]));
        pen.line(bx, by, wd, blend8(C[G_CY + ch], C[G_BG], 70));
        if (q[2] > 155) pen.box(bx + wd / 2 - 1, by - 3, 3, 3, c8of(C[(now + (uint32_t)b * 130u) % 1500u < 480u ? G_RE : G_OFF]));   // the lamp on a tall one
        const uint8_t on = c8of(C[G_CWIN + ch]), hot = blend8(C[G_CWIN + ch], C[G_WH], 130);
        for (int c = 0; c < (wd - 3) / 5; c++)
            for (int r = 0; r < (bh - 4) / 7 && budget; r++) {
                const uint32_t h = gibWindow(b, c, r), k = h & 7u;
                if (k < 3u) continue;
                if (k > 5u) {                                     // somebody comes and goes
                    const uint32_t per = 2400u + ((h >> 5) % 6000u), e = (now + ((h >> 12) % per)) / per;
                    if (((h ^ (e * 2654435761u)) & 3u) == 0u) continue;
                }
                pen.box(bx + 2 + c * 5, by + 4 + r * 7, 2, 3, k == 5u ? hot : on);
                budget--;
            }
    }

    // ---- the floor ------------------------------------------------------------------
    KitPen all(t);                                                // it goes on under the text
    const int spacing = GIB_SPAN / 17 + 1, fan = w * 127 >> 10;
    for (int k = 1, last = 30000; k <= 24; k++) {
        const int z = k * spacing - S.flyZ % spacing, gy = groundY(z);
        if (z < GIB_PASS || gy > yEnd - 1) continue;
        if (gy < hz + 3 || gy >= last - 1) break;
        last = gy;
        all.line(0, gy, w, c8of(C[z > GIB_NEAR * 4 ? G_FAR : G_NEAR]));
    }
    for (int g = -5; g <= 5; g++) {
        kitLine(all, w / 2, hz, w / 2 + g * fan * (yEnd - 1 - hz) / floorH, yEnd - 1, c8of(C[G_FAR]));
    }
    // What is on the air runs down the lines, a line a channel or so.
    for (int g = -5; g <= 5; g++) {
        const uint32_t act = eng.channelActivity((uint8_t)(1 + ((g + 5) * 12) / 10)), n = 1 + act / 40, per = 2300u - act * 14u;
        if (act < 12) continue;
        for (uint32_t k = 0; k < n; k++) {
            const uint32_t ph = ((now % per) * 65536u / per + k * 65536u / n) & 65535u;
            const int gy = groundY(960 + (int)(19200u * (65536u - ph) >> 16));
            if (gy > yEnd - 3 || gy < hz + 2) continue;
            const int lane = (gy - hz) * 256 / floorH, sz = lane > 141 ? 4 : lane > 64 ? 3 : 2;
            all.box(w / 2 + (g * fan * lane >> 8) - sz / 2, gy - sz / 2, sz, sz, c8of(C[G_PKT + (k & 1u)]));
        }
    }

    // ---- the thirteen channels down the side ------------------------------------------
    const int rowH = (bandH - 6) / 13;
    if (rowH >= 5) {
        const int barW = w >= 240 ? 11 : 8, barX = w - barW - 2, rh = rowH - 2;
        const bool fall = now - S.peakAt > 90u;
        if (fall) S.peakAt = now;
        t.setTextSize(1);
        for (int c = 1; c <= 13; c++) {
            const int a = eng.channelActivity((uint8_t)c), ry = yStart + 3 + (c - 1) * rowH;
            if (fall && S.peak[c]) S.peak[c]--;
            if (a > S.peak[c]) S.peak[c] = (uint8_t)a;
            pen.box(barX, ry, barW, rh, c8of(C[G_TRACK]));
            pen.box(barX, ry, a * barW / 100, rh, c8of(a > 72 ? RED : a > 42 ? AMBER : GREEN));
            const int pw = S.peak[c] * barW / 100;
            if (pw > 1) pen.tall(barX + pw - 1, ry, rh, c8of(C[G_MARK]));
            t.setTextColor(C[a > 42 ? G_NUMHI : G_NUM]);
            t.setCursor(barX - (c < 10 ? 8 : 14), ry + (rh - 8) / 2 + 1);
            const char no[3] = { (char)(c < 10 ? '0' + c : '1'), (char)(c < 10 ? 0 : '0' + c - 10), 0 };
            t.print(no);
        }
    }

    // ---- towers, far to near ------------------------------------------------------------
    int ringX = w / 2;
    budget = 200;                                                 // one very near tower can ask for more than this
    for (int n = 0; n < GIB_N; n++) {
        const int i = (far + GIB_N - n) % GIB_N, z = zs[i], h = GIB_TW[i][3];
        int iw = (GIB_TW[i][1] * xK + z / 2) / z, ih = (GIB_TW[i][2] * 8 * hK + z / 2) / z;
        if (iw < 1) iw = 1;
        if (ih < 1) ih = 1;
        const int sxc = w / 2 + ((i & 1) ? 4 : -4) * GIB_TW[i][0] * xK / z, x0 = sxc - iw / 2, y0 = groundY(z) - ih;
        if (x0 >= w || x0 + iw <= 0) continue;
        uint16_t face = C[G_CY + h], shade = C[G_SHADE + h], edge = C[G_EDGE + h];
        if (locked && S.lockIdx == i) {                           // the catch, in its own colour, in a frame of four corners
            ringX = sxc;
            pen.box(x0, y0, iw, ih, blend8(C[G_BG], blend(lockCol, C[G_WH], 40), 150 + (105 * lockA >> 8)));
            const int cx0 = x0 < 0 ? 0 : x0, cx1 = x0 + iw > w ? w : x0 + iw, cy0 = y0 < yStart ? yStart : y0, cy1 = y0 + ih > yBot ? yBot : y0 + ih;
            const int L = cx1 - cx0 < 26 ? (cx1 - cx0) / 2 + 1 : 12;
            for (int k = 0; k < 2; k++) {
                pen.tall(k ? x0 + iw - 1 : x0, y0, ih, trace8);
                const int cx = k ? cx1 + 2 : cx0 - 3;
                for (int j = 0; j < 2; j++) {
                    const int cy = j ? cy1 + 2 : cy0 - 3;
                    pen.line(k ? cx - L : cx, cy, L, trace8);
                    pen.tall(cx, j ? cy - L : cy, L, trace8);
                }
            }
            pen.line(x0, y0, iw, trace8);
            continue;
        }
        const bool block = z > GIB_NEAR * 26 / 5;                 // so far off that it is one block and its top edge
        const int  hz2 = block ? 150 : z > GIB_NEAR * 7 / 5 ? (z - GIB_NEAR * 7 / 5) * 140 / (GIB_NEAR * 4) : 0;
        if (hz2) { shade = blend(shade, C[G_HAZE], hz2); face = blend(face, C[G_HAZE], block ? 120 : hz2); edge = blend(edge, C[G_HAZE], hz2); }
        if (block) { pen.box(x0, y0, iw, ih, c8of(shade)); pen.line(x0, y0, iw, c8of(face)); continue; }
        // Two tones, lit from the left, and lit edges.
        int litW = (iw * 148 + 128) >> 8;
        if (litW < 1) litW = 1;
        pen.box(x0, y0, litW, ih, c8of(face));
        pen.box(x0 + litW, y0, iw - litW, ih, c8of(shade));
        for (int k = z < GIB_NEAR * 4 ? 1 : 0; k >= 0; k--) {     // a glow round a near one
            const uint8_t e = k ? blend8(edge, C[G_BG], 150) : c8of(edge);
            pen.tall(x0 - k, y0, ih, e); pen.tall(x0 + iw - 1 + k, y0, ih, e); pen.line(x0, y0 - k, iw, e);
        }
        if (z >= GIB_NEAR * 17 / 5 || iw < 9 || ih < 16) continue;
        const uint8_t wcol = c8of(C[G_WIN + h]), wlit = blend8(C[G_WIN + h], C[G_WH], 165);
        const int cols = (iw - 3) / 4 > 5 ? 5 : (iw - 3) / 4;
        for (int r = yStart > y0 + 4 ? (yStart - y0 - 4) / 5 : 0; budget; r++) {      // from the first one in sight
            const int wy = y0 + 4 + r * 5;
            if (wy + 2 > yBot || wy > y0 + ih - 4) break;
            if (wy < yStart) continue;
            for (int c = 0; c < cols && budget; c++) {
                const uint32_t q = gibWindow(i, c, r), kind = q & 7u;
                if (!kind) continue;
                uint32_t per = 180u + ((q >> 3) % 820u);
                if (locked) per = per / 3u + 45u;                 // all of it hurries
                if (kind >= 3u && !((now / per) & 1u)) continue;
                pen.box(x0 + 2 + c * 4, wy, 2, 2, ((q >> 20) & 7u) ? wcol : wlit);
                budget--;
            }
        }
    }

    // ---- the instrument ---------------------------------------------------------------
    // In whole numbers, x 256 throughout: two or three sines for every other column.
    const int      mid = yStart + bandH * 56 / 100, lim = bandH * 6144 / 100;            // x 256: bandH x 0.24
    const uint8_t  line8 = locked ? blend8(C[G_TRACE], lockCol, 90 * lockA >> 8) : trace8;
    const uint16_t t300 = turnOf(now, 300.0f), t190 = turnOf(now, 190.0f), t38 = turnOf(now, 38.0f);
    int prevY = mid;
    for (int x = 0; x < w; x += 2) {
        const int at = 256 + x * (12 * 256) / (w - 1), c0 = at >> 8, fr = at & 255;       // x 256: channel 1..13 across the width
        int act = (eng.channelActivity((uint8_t)c0) * (256 - fr) + eng.channelActivity((uint8_t)(c0 < 13 ? c0 + 1 : 13)) * fr) / 100;
        if (act > 256) act = 256;
        int32_t v = (kitSway(x * 647 + t300, lim) * 15 + kitSway(x * 1784 - t190, lim) * 10) / 100 - act * lim * 85 / 25600;
        if (locked) {                                             // it rings where the catch is
            const int d = x - ringX;
            int32_t bell = 65536 / (256 + d * d * 282 / 1000);
            bell = bell * bell / 256;
            v += kitSway(d * 4381 - t38, lim * 17 / 10 * bell / 256) * (256 - lockK) / 256;
        }
        const int y = mid + (v > lim ? lim : v < -lim ? -lim : v) / 256, a = y < prevY ? y : prevY;
        pen.box(x, a, 2, abs(y - prevY) + 2, line8);
        prevY = y;
    }

    // ---- the feed --------------------------------------------------------------------
    t.setTextSize(1);
    for (uint32_t i = 0; i < 3; i++) {
        const int fy = yBot - 9 - (int)i * 9;
        if (fy < hz + 2) break;
        const bool hit = i == 0 && locked;
        t.setTextColor(hit ? lockCol : blend(C[G_BG], C[G_GR], (uint16_t)(256 - i * 60)));
        t.setCursor(3, fy);
        t.print("> ");
        t.print(hit ? Plain::shortName(S.lockType) : kitNth(GIB_FEED, (now / 620u + GIB_FEED_N - i) % GIB_FEED_N));
        t.print(hit ? " :: LOCKED" : "_");
    }
    // Clear of the settings icon, which owns this corner and is drawn after this:
    // it blanks its box at the top left. Behind a menu there is nothing to dodge.
    t.setTextColor(C[G_EDGE], C[G_BG]);
    t.setCursor(yStart + 1 < ICON_BOX_H ? SETTINGS_ICON_W + 3 : 3, yStart + 1);
    t.print("GIBSON // 2.4GHz");
}
