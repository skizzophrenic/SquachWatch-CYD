// SquachWatch-CYD - NEWSROOM: TAKE IT APART.
//
// One gadget a show, drawn as real shapes from a few bytes each: it is opened
// the way the real one is (an AirTag has no screws at all), how the board
// heard it, what each part does, and back together with a screw left over. The gadget is one of tonight's when
// there is a drawing of it. A tap on the words picks the next part.
#pragma once

struct Slab { int8_t rx, ry, h; uint8_t e, c; int8_t x, y, z; };   // a rounded block: half sizes, height, corner (0 round .. 4 square), colour (332), where
struct Part { const char* name; const char* does; uint8_t at, n; };   // its first slab, and how many
struct Kit  { const char* name; const char* size; bool round; Part part[5]; const char* path[3]; const char* listens; const char* sends; uint8_t screws; int8_t at[2]; const char* how; const char* after; };   // screws: how many, and the corner one of them is in; none: it twists open
constexpr uint8_t k332(int r, int g, int b) { return (uint8_t)((r & 0xE0) | ((g >> 3) & 0x1C) | (b >> 6)); }
constexpr uint8_t KB = k332(20, 120, 70), KC = k332(32, 36, 64), KG = k332(224, 170, 64), KS = k332(160, 160, 192), KW = k332(240, 240, 255), KD = k332(40, 44, 64);
const Slab SLABS[] = {
    // AirTag: shell, voice coil, board, battery, back
    { 44, 44, 7, 0, KW, 0, 0, 0 }, { 38, 38, 3, 0, 0xFF, 0, 0, 7 },
    { 15, 15, 5, 0, k332(200, 96, 36), 0, 0, 0 }, { 9, 9, 6, 0, KS, 0, 0, 2 },
    { 37, 37, 4, 0, KB, 0, 0, 0 }, { 8, 6, 3, 4, KC, -16, -10, 4 }, { 6, 6, 3, 4, KC, 14, -14, 4 }, { 9, 5, 3, 4, KC, 12, 14, 4 }, { 5, 5, 3, 4, KG, -14, 14, 4 },
    { 30, 30, 7, 0, KS, 0, 0, 0 }, { 26, 26, 1, 0, KW, 0, 0, 7 },
    { 42, 42, 4, 0, KS, 0, 0, 0 }, { 38, 38, 1, 0, k332(192, 192, 192), 0, 0, 4 },
    // Doorbell: cover, camera, board, battery, plate
    { 50, 26, 6, 2, KD, 0, 0, 0 }, { 13, 13, 2, 0, k332(40, 150, 230), 26, 0, 6 }, { 9, 9, 2, 0, KW, 26, 0, 8 },
    { 15, 15, 6, 0, KD, -22, 0, 0 }, { 11, 11, 3, 0, k332(20, 40, 100), -22, 0, 6 }, { 5, 5, 2, 0, k332(90, 150, 230), -24, -3, 9 },
    { 46, 22, 4, 3, KB, 0, 0, 0 }, { 9, 7, 3, 4, KC, -24, -6, 4 }, { 8, 6, 3, 4, KC, 2, 6, 4 }, { 8, 5, 3, 4, KG, 24, -6, 4 },
    { 40, 20, 10, 3, k332(56, 112, 214), 0, 0, 0 }, { 4, 8, 3, 3, KG, 38, 0, 4 },
    { 50, 26, 4, 2, k332(98, 102, 128), 0, 0, 0 }, { 3, 3, 2, 0, KD, -40, 0, 4 }, { 3, 3, 2, 0, KD, 40, 0, 4 },
    // Flipper: front, board, battery, antennas, back
    { 52, 24, 6, 2, KW, 0, 0, 0 }, { 20, 12, 2, 4, k332(255, 140, 30), -14, 0, 6 }, { 12, 12, 2, 0, k332(255, 140, 30), 26, 0, 6 }, { 5, 5, 2, 0, KW, 26, 0, 8 },
    { 48, 21, 4, 3, KB, 0, 0, 0 }, { 9, 7, 3, 4, KC, -26, -6, 4 }, { 7, 6, 3, 4, KC, -4, 7, 4 }, { 5, 8, 3, 4, KG, 36, 6, 4 },
    { 28, 16, 8, 3, KS, 6, 0, 0 },
    { 42, 19, 2, 3, k332(64, 44, 30), 0, 0, 0 }, { 36, 15, 1, 3, KG, 0, 0, 2 }, { 31, 11, 1, 3, k332(64, 44, 30), 0, 0, 3 },
    { 52, 24, 5, 2, k332(224, 224, 224), 0, 0, 0 }, { 4, 12, 3, 3, k332(96, 32, 40), -50, 0, 1 },
    // Body camera: front, microphones, board, battery, back
    { 38, 30, 8, 2, KD, 0, 0, 0 }, { 12, 12, 4, 0, k332(20, 40, 100), -20, 0, 8 }, { 14, 14, 3, 0, k332(96, 100, 128), 14, 0, 8 }, { 3, 3, 3, 0, k332(240, 30, 40), -20, 20, 8 },
    { 24, 4, 4, 3, k332(96, 100, 128), 0, -14, 0 }, { 24, 4, 4, 3, k332(96, 100, 128), 0, 14, 0 },
    { 34, 26, 4, 3, KB, 0, 0, 0 }, { 8, 7, 3, 4, KC, -16, -10, 4 }, { 9, 6, 3, 4, KC, 8, -10, 4 }, { 6, 6, 3, 4, KG, 16, 12, 4 },
    { 30, 22, 10, 3, k332(64, 66, 90), 0, 0, 0 }, { 20, 2, 1, 3, k332(255, 220, 30), 0, 0, 10 },
    { 38, 30, 5, 2, k332(46, 64, 64), 0, 0, 0 }, { 10, 14, 4, 3, k332(96, 100, 128), 0, 0, -4 },
};
const Kit KITS[4] = {
    { "AIRTAG", "1.26 IN ACROSS", true, {
        { "PLASTIC SHELL", "It is also the speaker. The whole top shakes when it beeps.", 0, 2 },
        { "VOICE COIL", "A magnet and a coil. This is what shakes the shell.", 2, 2 },
        { "CIRCUIT BOARD", "Bluetooth to be found. Ultra wideband to point the way.", 4, 5 },
        { "COIN BATTERY", "About a year. You can swap it with your thumbs.", 9, 2 },
        { "STEEL BACK", "Push down, twist left, and it is open.", 11, 2 } },
      { "The chip wakes up", "The antenna yells", "We hear it" }, "ITS OWNER'S PHONE", "A NEW ID, OFTEN",
      0, { 0, 0 }, "NO SCREWS. PUSH AND TWIST", "Back together. No screws left over. It never had any." },
    { "DOORBELL CAM", "ABOUT 5 IN TALL", false, {
        { "FRONT COVER", "Shiny on purpose. It is meant to be looked at.", 13, 3 },
        { "CAMERA", "Wide enough to get the porch, the walk and some street.", 16, 3 },
        { "WIFI BOARD", "The part your board hears. It talks to the house all day.", 19, 4 },
        { "BATTERY PACK", "Or two old doorbell wires, if you have them.", 23, 2 },
        { "BACK PLATE", "Four long screws hold all of this to a house.", 25, 3 } },
      { "Something moves", "The WiFi wakes up", "We hear it" }, "MOTION, AND YOU", "VIDEO, OVER WIFI",
      2, { 50, 9 }, "2 STAR SCREWS (NEWER: 1)", "One screw left over. The house won't notice." },
    { "FLIPPER ZERO", "4 IN LONG", false, {
        { "FRONT SHELL", "A round pad, a back button and a small orange screen.", 28, 4 },
        { "MAIN BOARD", "Bluetooth, and a radio for garage doors and gates.", 32, 4 },
        { "BATTERY", "Weeks of it, if you leave the games alone.", 36, 1 },
        { "CARD ANTENNAS", "Flat loops, for reading badges and tags.", 37, 3 },
        { "BACK SHELL", "An infrared window, and a dolphin who worries about you.", 40, 2 } },
      { "Bluetooth is on", "It says its name", "We hear it" }, "BADGES AND REMOTES", "ITS NAME, OUT LOUD",
      4, { 44, 16 }, "4 LONG SCREWS IN THE BACK", "One screw left over. The dolphin saw it." },
    { "BODY CAMERA", "3.5 IN TALL", false, {
        { "FRONT AND LENS", "The big round button in the middle starts recording.", 42, 4 },
        { "MICROPHONES", "More than one, so it can hear past the wind.", 46, 2 },
        { "MAIN BOARD", "WiFi, Bluetooth and storage for the whole shift.", 48, 4 },
        { "BATTERY", "Built to last about a full shift.", 52, 2 },
        { "BACK AND CLIP", "Snaps to a vest so it always faces forward.", 54, 2 } },
      { "It's switched on", "It says its maker", "We hear it" }, "THE CAR AND HOLSTER", "A MAKER'S ID",
      6, { 31, 23 }, "6 TINY SCREWS IN THE BACK", "One screw left over. And it's all on video." } };

uint32_t s_apTapAt = 0; uint8_t s_apPart = 0; uint32_t s_apSeen = 0xFFFFFFFF; uint8_t s_apKit = 0; bool s_apParts = false;
constexpr int AP_OPEN = 4300, AP_FLOW = 5700, AP_BACK = APART_MS - 3400;     // it opens up, how we heard it (then the parts), and shut again
inline float ez(float v) { v = v < 0 ? 0 : v > 1 ? 1 : v; return v * v * (3 - 2 * v); }
inline uint16_t of332(uint8_t c) { return rgb((uint8_t)((c >> 5) * 255 / 7), (uint8_t)(((c >> 2) & 7) * 255 / 7), (uint8_t)((c & 3) * 85)); }
// Words wrapped from the left; returns the row under them.
int para(TFT_eSPI& t, int x, int y, const char* s, int w, uint8_t code, uint16_t c, int most = 4) {
    char b[110]; put(b, s); const char* ln[6]; const int n = wrapPx(b, code, w, ln, most > 6 ? 6 : most), lh = sfCap(code) + 4 + TS;
    for (int i = 0; i < n; i++) ft(t, x, y + i * lh, ln[i], c, code);
    return y + n * lh;
}
// Which of the four: one that is here tonight if any is, else they take turns.
uint8_t kitPick() {
    uint8_t have[4], n = 0;
    for (uint8_t i = 0; i < s_guestN; i++) {
        const DetectionType y = s_guest[i].type; const int k = y == DetectionType::AIRTAG ? 0 : y == DetectionType::RING ? 1 : y == DetectionType::HACKER && Theme::gadgetOf(s_guest[i].title) == Theme::gadgetOf("Flipper Zero") ? 2 : y == DetectionType::AXON ? 3 : -1;
        if (k >= 0) have[n++] = (uint8_t)k;
    }
    return n ? have[(s_loop / 4) % n] : (uint8_t)((s_loop / 4) % 4);
}
void segApart(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT, uint8_t arg) {
    if (s_apSeen != s_segStart) { s_apSeen = s_segStart; s_apKit = arg ? (uint8_t)((arg - 1) & 3) : kitPick(); s_apTapAt = 0; }
    const Kit& R = KITS[s_apKit];
    const int B = H - STRIP_H, c = (int)segT, T0 = AP_OPEN, FLOW = AP_FLOW, BACK = AP_BACK; const bool up = W <= H, small = tiny() || W < 200;
    const float out = ez((c - T0) / 1500.0f), back = ez((c - BACK) / 1500.0f), e = out * (1 - back);
    // where the gadget goes, and where the words go
    const float sc = up ? std::min(W / 190.0f, B / (small ? 330.0f : 300.0f)) : std::min(W / 330.0f, B / 218.0f);
    const int mx = up ? W / 2 : (int)(92 * W / 320), my = up ? B * 33 / 100 : B * 52 / 100;
    const int tx = up ? 8 : small ? W * 47 / 100 : W / 2 + 2, ty = up ? B * 60 / 100 : B * (small ? 22 : 17) / 100, tw_ = W - tx - 6;
    // blueprint paper
    const uint16_t paper = rgb(4, 22, 85), line = rgb(20, 50, 130), bold = rgb(36, 72, 170); const int gs = std::max(8, W / 20);
    t.fillRect(0, 0, W, B, paper);
    for (int i = 0; i * gs < W; i++) t.drawFastVLine(i * gs, 0, B, i % 5 ? line : bold);
    for (int i = 0; i * gs < B; i++) t.drawFastHLine(0, i * gs, W, i % 5 ? line : bold);
    // what is on: 0 whole, 1 how we heard it, 2.. a part at a time, then back together
    const int into = c - T0 - 1500; int hot = -1, flow = -1; const int each = (BACK - T0 - 1500 - FLOW) / 5;
    s_apParts = c > T0 + 1500 && c < BACK;                    // open: the words can be tapped
    if (c > T0 + 1500 && c < BACK) {
        if (into < FLOW) flow = into * 3 / FLOW; else hot = std::min(4, (into - FLOW) / each);
        if (s_apTapAt && now - s_apTapAt < 5000) { hot = s_apPart; flow = -1; }
    }
    // the gadget: five parts on one axis, spinning, turned about its own middle
    // (the doorbell opens at its bottom edge; the others from the back, so over they go first)
    const bool edge = s_apKit == 1, twist = !R.screws; const float over = edge ? 0 : ez((c - 1450) / 450.0f) - ez((c - T0 + 350) / 450.0f); const bool flip = over > 0.5f;
    const float X0 = 1.02f + sinf(c / 3100.0f) * 0.08f, X = X0 + (1.5708f - X0) * (1 - fabsf(2 * over - 1)), A = c / 2300.0f, ca = cosf(A), sa = sinf(A), sx = sinf(X), cs = cosf(X), K1 = sc * (1.06f - 0.14f * e);
    int tot = 0; for (const Part& q : R.part) tot += SLABS[q.at].h;
    float z[5], zz = tot / 2.0f;
    for (int i = 0; i < 5; i++) { zz -= SLABS[R.part[i].at].h; z[i] = zz + (2 - i) * 27 * e + (hot == i ? sinf(c / 300.0f) * 2 : 0); }
    const float push = twist ? ez((c - 1950) / 300.0f) - ez((c - 2950) / 200.0f) : 0, turn = twist ? ez((c - 2250) / 700.0f) : 0, lift = twist ? ez((c - 3000) / 500.0f) * 16 * (1 - out) : 0;
    z[4] += push * 2 - lift; z[3] -= lift / 2;
    auto pt = [&](float x, float y, float h, int& ox, int& oy) { const float a = x * ca - y * sa, b = x * sa + y * ca; ox = mx + (int)lroundf(a * K1); oy = my + (int)lroundf((b * cs - h * sx) * K1); };
    for (int j = -(int)(10 * sc); j <= (int)(10 * sc); j += 2) { const int q = (int)(sqrtf(std::max(0.0f, 1 - j * j / (110 * sc * sc))) * 46 * K1); t.drawFastHLine(mx - q, std::min(B - 1, my + (int)(((up ? 78 : 84)) * sc) + j), 2 * q, rgb(2, 10, 50)); }
    const bool xray = c > 300 && c < 1450; const float scan = ez((c - 300) / 900.0f);
    static const uint8_t POW[3] = { 40, 24, 12 };              // corner 2, 3, 4 as a power, in hundredths
    float rim1[4][24][2]; uint8_t rimHas = 0;                  // each kind of outline at size 1, made the first time a slab wants it
    for (int d = 0; d < 5; d++) for (int m = 0; m < R.part[flip ? d : 4 - d].n; m++) {      // the far side first: from below, that is the front
        const int i = flip ? d : 4 - d, n = R.part[i].n, k = flip != (SLABS[R.part[i].at + n - 1].z < 0) ? n - 1 - m : m;
        const Slab& o = SLABS[R.part[i].at + k]; const float oy = flip ? -o.y : o.y, oz = flip ? -(z[i] + o.z + o.h) : z[i] + o.z; const int N = o.rx < 9 || small ? 12 : 24;
        const uint16_t base0 = of332(o.c), base = hot < 0 || hot == i ? base0 : mix565(base0, paper, 0.55f);
        int px[24], py[24], qx[24], qy[24]; float ux[24], uy[24];
        const int rk = o.e >= 2 ? o.e - 1 : 0;
        if (!(rimHas >> rk & 1)) {
            rimHas |= 1 << rk;
            for (int a = 0; a < 24; a++) {
                float cc = cosf(a * 6.28319f / 24), ss = sinf(a * 6.28319f / 24);
                if (rk) { const float p = POW[rk - 1] / 100.0f; cc = copysignf(powf(fabsf(cc), p), cc); ss = copysignf(powf(fabsf(ss), p), ss); }
                rim1[rk][a][0] = cc; rim1[rk][a][1] = ss;
            }
        }
        for (int a = 0; a < N; a++) {
            const float* const u = rim1[rk][a * 24 / N];
            ux[a] = o.rx * u[0]; uy[a] = o.ry * u[1];
            pt(ux[a] + o.x, uy[a] + oy, oz + o.h, px[a], py[a]); pt(ux[a] + o.x, uy[a] + oy, oz, qx[a], qy[a]);
        }
        if (xray && i == 0) {                                  // the scan: only the cover's outline, so the insides show
            const uint16_t w = mix565(base, paper, 0.3f);
            for (int a = 0; a < N; a++) { const int b = (a + 1) % N; t.drawLine(px[a], py[a], px[b], py[b], w); if (a % 6 == 0) t.drawLine(px[a], py[a], qx[a], qy[a], w); }
            continue;
        }
        const uint16_t dark = mix565(base, rgb(0, 0, 20), 0.72f), top = mix565(base, C_WHITE, 0.1f), rim = mix565(base, C_WHITE, hot == i ? 0.9f : 0.45f);
        for (int a = 0; a < N; a++) {
            const int b = (a + 1) % N; const float nx = uy[b] - uy[a], ny = ux[a] - ux[b], l = sqrtf(nx * nx + ny * ny) + 0.001f, wx = (nx * ca - ny * sa) / l, wy = (nx * sa + ny * ca) / l;
            if (wy < -0.12f) continue;                         // round the back
            const float lit = 0.34f + 0.5f * std::max(0.0f, wx * 0.55f + wy * 0.6f) + (wx > 0.7f && wx < 0.88f ? 0.25f : 0);
            const uint16_t q = mix565(dark, top, lit > 1 ? 1 : lit);
            fillTri(t, px[a], py[a], px[b], py[b], qx[b], qy[b], q); fillTri(t, px[a], py[a], qx[b], qy[b], qx[a], qy[a], q);
        }
        for (int a = 1; a + 1 < N; a++) fillTri(t, px[0], py[0], px[a], py[a], px[a + 1], py[a + 1], top);
        if (o.rx > 12) { const int g = (c / 60) % (N * 3); for (int a = 0; a < N; a++) t.drawLine(px[a], py[a], px[(a + 1) % N], py[(a + 1) % N], a == g || a == g - 1 ? C_WHITE : rim); }
    }
    if (xray && scan < 1) { const int y = my - (int)(60 * sc) + (int)(scan * 120 * sc); t.fillRect(mx - (int)(62 * sc), y, (int)(124 * sc), std::max(2, (int)(2 * sc)), C_CYAN); }
    // opening it: the back pushed and turned, or the screws one after another, each to the jar
    const int jw = (int)(70 * K), jh = 8 * TS + 20, jx = up ? W - jw - 6 : W - jw - 8, jy = B - jh - 4; const bool jar = !small && hot < 0 && flow < 0;
    int inJar = c >= T0 + 300 ? R.screws : 0;
    if (twist && flip) {
        const float h = -z[4] + 1; int x, y, x2, y2;
        for (int k = 0; k < 12; k++) { const float a = k * 0.5236f - turn * 0.9f; pt(cosf(a) * 29, sinf(a) * 29, h, x, y); pt(cosf(a) * (k % 4 ? 33 : 36), sinf(a) * (k % 4 ? 33 : 36), h, x2, y2); t.drawLine(x, y, x2, y2, k % 4 ? C_TEXT : C_INK); }      // marks, so the turn shows
        if (c > 1950 && c < 3100) for (int s = 0; s < 2; s++) {                              // which way: to the left
            const float a0 = s * 3.1416f - (c % 700) / 700.0f * 0.5f; const float cy = my - h * sx * K1; int ex = 0, ey = 0;
            for (int q = 0; q <= 8; q++) { const float a = a0 - q * 0.13f; x = mx + (int)(cosf(a) * 56 * K1); y = (int)(cy + sinf(a) * 56 * cs * K1); if (q) { t.drawLine(ex, ey, x, y, C_YEL); t.drawLine(ex, ey + 1, x, y + 1, C_YEL); } x2 = ex; y2 = ey; ex = x; ey = y; }
            const float l = sqrtf((float)((ex - x2) * (ex - x2) + (ey - y2) * (ey - y2))) + 0.01f, vx = (ex - x2) / l * 7 * sc, vy = (ey - y2) / l * 7 * sc;
            fillTri(t, ex + (int)vx, ey + (int)vy, ex - (int)(vy * 0.7f), ey + (int)(vx * 0.7f), ex + (int)(vy * 0.7f), ey - (int)(vx * 0.7f), C_YEL);
        }
    }
    const int step = R.screws ? 1900 / R.screws : 1, fly = 420;
    if (c > 1500 && c < T0 + 300) for (int k = 0; k < R.screws; k++) {
        const int since = c - 1950 - k * step; const float u = since < 0 ? 0 : since > step ? 1 : since / (float)step, f = (since - step) / (float)fly;
        if (f >= 1) { inJar++; continue; }
        if (!edge && !flip) continue;
        const float X1 = k / 2 == 2 ? 0 : k / 2 ? -R.at[0] : R.at[0], Y1 = k & 1 ? -R.at[1] : R.at[1], d = 2 + u * 24;
        auto along = [&](float q, int& ox, int& oy) { if (edge) pt(X1 + q, Y1, 0, ox, oy); else pt(X1, Y1, tot / 2.0f + q, ox, oy); };       // out of the thing, `q` from it
        int x, y, x2, y2; along(d, x, y);
        if (f > 0) { x += (int)((jx + jw / 2 - x) * f); y += (int)((jy - y) * f - sinf(f * 3.14f) * 30 * sc); }
        else { along(-1, x2, y2); t.drawLine(x, y, x2, y2, C_TEXT); t.drawLine(x + 1, y, x2 + 1, y2, C_MUTE); }
        t.fillCircle(x, y, std::max(2, (int)(3 * sc)), of332(KS)); t.drawFastHLine(x - 1, y, 3, C_INK);
        if (since > 0 && since < step) {                       // the driver, on the end of it
            auto rod = [&](float q0, float q1, int w, uint16_t col) {
                int ax, ay, bx, by; along(d + q0, ax, ay); along(d + q1, bx, by);
                const float l = sqrtf((float)((bx - ax) * (bx - ax) + (by - ay) * (by - ay))) + 0.01f; const int nx = (int)lroundf((by - ay) / l * w), ny = (int)lroundf((ax - bx) / l * w);
                fillTri(t, ax + nx, ay + ny, ax - nx, ay - ny, bx + nx, by + ny, col); fillTri(t, ax - nx, ay - ny, bx - nx, by - ny, bx + nx, by + ny, col);
            };
            rod(3, 34, 1 + TS / 2, C_WHITE); rod(32, 60, std::max(3, (int)(6 * sc)), C_ORANGE); rod(34, 58, 1, (c / 60) & 1 ? C_WHITE : C_ORANGE);
        }
    }
    // the words
    const uint8_t body = sfPx(F_ROUND, small ? 9 : TS > 1 ? 15 : 11), head = sfFit(F_SHOUT, "TAKE IT APART", small || up ? W / 2 - 10 : W * 46 / 100, small ? 14 : (int)(20 * K));
    if (W >= 200) ft(t, 8, 5, "TAKE IT APART", C_YEL, head);
    { const uint8_t n = sfFit(F_SHOUT, R.name, W >= 200 ? W / 2 - 14 : W - 16, W >= 200 ? sfCap(head) : 16); ft(t, W - 8 - sfW(R.name, n), 5, R.name, C_CYAN, n); }
    const int lh = 8 * TS + 4; char b[64];
    if (c < T0) {
        if (c > 1500) { const char* s = twist && c > 3150 ? "THEN 3 CLIPS AND SOME GLUE" : R.how; const uint8_t z = tw(t, s, TS) > W - 8 ? 1 : TS; const int w = tw(t, s, z); txt(t, up || small ? (up ? (W - w) / 2 : tx) : std::max(4, std::min(mx - w / 2, tx - w - 4)), up || small ? ty + lh + (up ? 0 : 4) : B - lh, s, C_YEL, z); }
        if (up || small) txt(t, up ? (W - tw(t, R.size, TS)) / 2 : tx, up ? ty : ty + 4, R.size, C_WHITE, TS);
        if (!small && !up) {                                   // a quarter, for scale
            const int r = (int)(19 * sc), qx = tx + r + 4, qy = ty + lh + r + (int)(14 * sc); txt(t, tx, ty + (int)(6 * sc), R.size, C_WHITE, TS);
            t.fillCircle(qx, qy, r, of332(KS)); t.drawCircle(qx, qy, r - 2, C_MUTE); ftC(t, qx, qy - (int)(7 * sc), "25", rgb(90, 94, 120), sfPx(F_SHOUT, (int)(16 * sc)));
            txt(t, qx + r + 6, qy - lh, "A QUARTER", C_TEXT, TS); txt(t, qx + r + 6, qy + 2, R.round ? "FOR SCALE" : "(NOT TO SCALE)", C_TEXT, TS);
            if (R.round) { const int rr = (int)(25 * sc), y2 = qy + r + rr + (int)(8 * sc); t.fillCircle(qx + rr - r, y2, rr, of332(KW)); t.drawCircle(qx + rr - r, y2, rr - 4, C_TEXT); txt(t, qx + r + 18 + rr - r, y2 - 4, "THIS THING", C_TEXT, TS); }
            else para(t, tx, qy + r + (int)(10 * sc), "Smaller than you would think.", tw_, body, C_WHITE);
        }
    }
    auto talk = [&](int y) {                                   // what it listens for, and what it sends
        const int h = 2 * lh + 3; if (y + 2 * h + 3 > B) return;
        for (int i = 0; i < 2; i++) { const int yy = y + i * (h + 3); bar(t, tx, yy, tw_, h, C_INK); bar(t, tx, yy, 3 * TS, h, i ? C_PINK : C_CYAN); txt(t, tx + 8 * TS, yy + 3, i ? "SENDS" : "LISTENS FOR", i ? C_PINK : C_CYAN, TS); txt(t, tx + 8 * TS, yy + 3 + lh, i ? R.sends : R.listens, C_WHITE, TS); }
    };
    if (flow >= 0) {
        const float u = (into % (FLOW / 3)) / (FLOW / 3.0f); int x, y; int bi = 0; for (int i = 0; i < 5; i++) if (strstr(R.part[i].name, "BOARD")) bi = i;
        pt(-16, -8, z[bi] + 8, x, y);
        const uint16_t rc = flow == 0 ? C_YEL : C_CYAN;
        for (int r = 0; r < (flow == 0 ? 1 : 3); r++) { const float q = fmodf(u * 2 + r / 3.0f, 1); t.drawEllipse(x, y, (int)(q * (flow == 1 ? 70 : 110) * sc) + 2, (int)(q * (flow == 1 ? 42 : 66) * sc) + 2, mix565(rc, paper, q)); }
        t.fillCircle(x, y, std::max(2, (int)(3 * sc)), rc);
        const uint8_t hc = sfFit(F_SHOUT, "HOW WE HEARD IT", tw_, small ? 11 : (int)(18 * K)); ft(t, tx, ty, "HOW WE HEARD IT", C_WHITE, hc);
        int yy = ty + sfCap(hc) + (small ? 6 : 8 * TS); const int gap = small ? 3 : 5 * TS, bs = std::min(small ? 13 : sfCap(body) + 8 * TS, (B - yy) / 3 - gap);
        for (int i = 0; i < 3; i++) {
            bar(t, tx, yy, bs, bs, i <= flow ? C_YEL : rgb(30, 60, 140)); snprintf(b, sizeof b, "%d", i + 1); ftC(t, tx + bs / 2, yy + (bs - sfCap(body)) / 2, b, i <= flow ? C_INK : C_WHITE, body);
            const uint16_t pc = i <= flow ? C_WHITE : rgb(120, 150, 210); const uint8_t lc = sfFit(F_ROUND, R.path[i], tw_ - bs - 6, sfCap(body));
            if (sfW(R.path[i], lc) <= tw_ - bs - 6) ft(t, tx + bs + 6, yy + (bs - sfCap(lc)) / 2, R.path[i], pc, lc); else txt(t, tx + bs + 6, yy + (bs - 8) / 2, R.path[i], pc, 1); yy += bs + gap;
        }
        if (!small) talk(yy + 4 * TS);
    }
    if (hot >= 0) {
        const Part& q = R.part[hot]; int x, y; pt(0, 0, z[hot] + 2, x, y); const int pad = 6 * TS;
        const uint8_t hc = sfFit(F_SHOUT, q.name, tw_ - 2 * pad, small ? 13 : (int)(19 * K)); char wb[110]; const char* ln[5]; put(wb, q.does); const int most = std::max(1, (B - ty - 2 * pad - sfCap(hc) - 12 * TS) / (sfCap(body) + 4 + TS)), n = wrapPx(wb, body, tw_ - 2 * pad, ln, std::min(5, most));
        const int ph = pad + sfCap(hc) + 6 * TS + n * (sfCap(body) + 4 + TS) + 8 * TS;
        if (up) t.drawLine(x, y, W / 2, ty, C_YEL); else t.drawLine(x + (int)(SLABS[q.at].rx * K1 * 0.9f), y, tx, ty + ph / 3, C_YEL);
        bar(t, tx, ty, tw_, ph, C_INK); t.drawRect(tx, ty, tw_, ph, C_YEL);
        ft(t, tx + pad, ty + pad, q.name, C_YEL, hc); para(t, tx + pad, ty + pad + sfCap(hc) + 6 * TS, q.does, tw_ - 2 * pad, body, C_WHITE, std::min(5, most));
        for (int i = 0; i < 5; i++) t.fillRect(tx + pad + i * 16 * TS, ty + ph - 6 * TS, 12 * TS, 3 * TS, i == hot ? C_YEL : rgb(50, 80, 160));
        if (!small) { talk(ty + ph + 5 * TS); if (!up && ty + ph + 5 * TS + 4 * lh + 12 < B - lh && c % 5000 < 2600) txt(t, tx, B - lh, "TAP FOR THE NEXT PART", C_GRN, TS); }
    }
    if (jar) {
        t.fillRect(jx, jy, jw, jh, rgb(40, 64, 140)); t.fillRect(jx + 2, jy - 3, jw - 4, 3, C_CYAN);
        const int late = c - (APART_MS - 900);                  // back in they go, all but one
        if (c > BACK) inJar = R.screws ? std::max(1, R.screws - (c - BACK) * R.screws / 1500) : 0;
        for (int i = 0; i < inJar; i++) { const int x = jx + 4 * TS + i * (jw - 6 * TS) / 6, y = jy + jh - 5 * TS - (i & 1) * 2 * TS; t.fillRect(x, y - 2 * TS, 2 * TS, 5 * TS, C_WHITE); t.fillRect(x + 2 * TS, y - TS / 2, 6 * TS, TS + 1, of332(KS)); }
        if (R.screws && late > -900 && (c / 200) & 1) t.drawRect(jx, jy, jw, jh, C_YEL);
        snprintf(b, sizeof b, "SCREWS %d", inJar); bar(t, jx + (jw - tw(t, b, TS)) / 2 - 3, jy + 3, tw(t, b, TS) + 6, 8 * TS + 3, C_INK); txt(t, jx + (jw - tw(t, b, TS)) / 2, jy + 5, b, C_YEL, TS);
    }
    if (c > BACK + 300) {
        if (!up && !small) para(t, tx, ty + (int)(8 * K), "Reassembly is the reverse of whatever just happened.", tw_, body, C_WHITE);
        if (c > BACK + 900) { captionWide(t, "SQUACHY", C_PINK, R.after, up && !small ? ty : -1, up || small ? 0 : W - jw - 22); }
    }
    strip(t, eng, now, "BENCH", "VOIDING WARRANTIES SINCE 1987", C_ORANGE);
}
bool apartTap(int x, int y, uint32_t now) {      // on the words: the next part, or that one again from the top
    if (!s_apParts || y > H - STRIP_H || (W <= H ? y < H / 2 : x < W / 2)) return false;
    const int c = (int)(s_showClock - s_segStart) - AP_OPEN - 1500 - AP_FLOW, each = (AP_BACK - AP_OPEN - 1500 - AP_FLOW) / 5;
    const int cur = s_apTapAt && now - s_apTapAt < 5000 ? s_apPart : c < 0 ? 4 : std::min(4, c / each);
    s_apPart = (uint8_t)((cur + 1) % 5); s_apTapAt = now ? now : 1;
    return true;
}
