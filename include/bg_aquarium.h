// SquachWatch-CYD -- the tank behind the AQUARIUM home screen.
//
// A piece of theme.cpp, included once, inside namespace Theme, after bg_kit.h
// and the shark's tap box. The pixel art is made by bake_aqua.py.
//
// Light comes down through blue water onto a reef: coral heads either side,
// kelp, a net of light on the sand, and in the distance something that did not
// get there by water. A chest opens now and then to let its bubbles out.
//
// It keeps two clocks. The light, the weed and the drifting specks move five
// times a second, all in the same frame; whatever swims moves about fifteen
// times a second, all in the same frame. The frames in between change nothing,
// and a row that has not changed is not sent to the glass.
// The art: made by bake_aqua.py; edit that, not these numbers.
static const uint8_t AQ_CHEST[] = {   // 24x9, rows from the root
    35,130,46,130,35,0,35,130,46,130,35,0,67,130,78,130,67,0,67,130,78,130,67,0,67,130,69,132,69,130,
    67,0,65,98,130,101,129,33,130,101,130,98,65,0,67,130,69,129,33,130,69,130,67,0,67,130,69,132,69,130,
    67,0,163,130,174,130,163,0,
};
static const uint8_t AQ_LID[] = {   // 24x7, rows from the root
    35,130,46,130,35,0,35,130,46,130,35,0,67,130,78,130,67,0,67,130,78,130,67,0,1,66,130,78,130,66,
    0,2,65,130,110,130,65,0,3,130,78,130,0,
};
static const uint8_t AQ_ANGEL[] = {   // 25x29, columns from the nose
    14,97,0,13,99,0,13,193,99,0,12,193,225,193,98,0,11,33,195,35,0,10,65,34,193,36,129,0,9,68,
    101,130,0,8,69,101,131,0,7,161,69,101,131,161,0,6,162,37,100,36,167,0,5,162,47,163,0,4,163,68,
    39,132,163,0,3,165,68,102,131,165,0,2,166,68,102,131,166,0,2,167,67,102,130,167,0,2,168,35,100,34,
    169,0,1,169,1,40,169,0,1,164,7,101,7,164,0,162,10,161,99,161,10,162,0,11,167,0,11,168,0,10,
    169,0,9,171,0,8,163,7,163,0,0,
};
static const uint8_t AQ_BUTTER[] = {   // 24x19, columns from the nose
    10,193,0,9,195,0,9,195,0,7,198,0,5,201,0,4,36,193,38,0,4,36,193,38,0,3,34,203,0,3,
    68,102,131,0,2,161,68,102,131,0,1,162,68,101,161,132,0,1,162,68,101,161,132,161,0,1,162,68,102,161,
    131,161,0,1,162,68,102,131,162,0,1,162,68,102,131,162,0,1,163,65,35,101,131,162,0,1,163,65,35,101,
    130,163,0,2,163,35,101,129,162,0,3,163,65,102,0,7,161,99,161,0,7,166,0,6,167,0,5,169,0,0,
};
static const uint8_t AQ_GRAMMA[] = {   // 23x11, columns from the nose
    0,5,98,0,4,65,193,98,0,3,65,193,225,193,97,0,3,65,194,98,0,3,66,100,0,2,67,100,0,2,
    67,100,0,1,33,67,100,0,1,33,67,100,0,1,33,65,129,65,129,97,161,97,0,1,33,132,163,33,0,1,
    34,131,163,33,0,1,34,131,162,34,0,1,34,131,162,34,0,1,35,130,162,34,0,3,33,130,162,0,4,130,
    161,0,4,164,0,3,165,0,2,167,0,2,167,0,0,
};
static const uint8_t AQ_PUFFER[] = {   // 22x17, columns from the nose
    0,7,67,0,6,97,67,161,0,4,65,195,97,164,0,3,66,193,226,193,165,0,2,67,193,225,194,97,165,0,
    2,67,195,98,165,0,2,65,34,98,33,98,165,0,1,66,34,98,33,98,166,0,2,67,101,165,0,2,67,97,
    34,98,129,164,0,1,66,33,65,97,34,98,129,165,0,2,65,33,65,101,130,163,0,3,66,100,162,129,162,0,
    3,66,34,97,33,165,0,4,65,99,34,163,0,5,99,164,0,6,133,0,6,133,0,5,135,0,5,135,0,0,
};
static const uint8_t AQ_MINNOW[] = {   // 9x5, columns from the nose
    2,65,0,1,65,161,97,0,66,33,98,0,66,33,98,0,66,33,97,0,1,65,33,97,0,2,33,0,1,129,
    33,129,0,130,1,130,0,
};
static const uint8_t AQ_SHARK[] = {   // 68x32, columns from the nose
    0,14,97,0,13,99,0,13,99,33,0,12,65,99,33,0,12,65,99,129,33,0,11,66,193,97,130,33,0,11,
    65,195,130,33,0,11,66,193,97,130,33,129,0,10,67,98,130,33,129,0,10,67,98,132,0,10,67,98,132,0,
    9,68,99,132,0,9,68,99,132,0,9,68,99,132,0,9,67,37,131,0,9,68,99,132,0,8,68,36,132,0,
    8,69,99,133,0,8,68,36,130,65,130,0,8,69,98,34,129,66,129,0,8,68,34,97,131,67,0,8,69,98,
    131,68,0,8,69,98,131,69,0,8,69,99,130,70,0,7,70,99,130,71,0,6,71,99,130,73,0,5,72,99,
    131,73,0,4,73,99,133,34,68,34,0,3,74,99,133,41,0,3,74,99,133,3,38,0,2,75,99,133,7,34,
    0,1,76,99,133,0,1,76,98,133,0,1,76,98,133,0,9,68,98,133,0,10,67,99,132,0,10,67,99,132,
    0,10,67,99,131,0,10,67,99,131,0,11,66,99,131,0,11,66,99,130,65,0,11,66,99,130,66,0,11,66,
    99,130,67,0,12,65,99,130,67,0,11,66,99,130,68,0,10,67,99,130,2,66,0,9,68,99,130,0,9,68,
    99,130,0,8,69,99,129,0,13,99,129,0,13,99,129,0,12,65,100,0,11,70,0,10,72,0,9,74,0,9,
    75,0,8,77,0,7,79,0,6,72,4,69,0,5,71,8,68,0,4,71,10,68,0,4,69,14,66,0,3,69,
    0,2,68,0,1,68,0,1,66,0,0,
};
static const uint8_t AQ_BELL[] = {   // 21x13, rows from the root
    0,1,35,1,35,1,35,1,35,1,35,0,53,0,1,52,0,1,70,130,65,130,65,129,70,0,1,69,98,129,
    65,130,65,130,69,0,1,68,101,130,65,129,70,0,2,66,102,73,0,3,65,102,73,0,3,65,102,72,0,5,
    100,72,0,6,73,0,10,65,0,
};
static const uint8_t AQ_BRANCH[] = {   // 34x32, rows from the root
    12,98,65,97,66,98,66,33,0,11,65,97,66,97,67,97,66,34,0,11,98,66,97,66,33,98,66,34,0,10,
    98,66,33,97,66,34,98,66,34,0,9,65,97,66,34,97,66,34,1,97,67,33,0,9,33,67,33,1,97,66,
    34,1,98,66,34,0,8,67,34,2,97,66,34,2,98,66,33,0,7,99,65,34,2,97,66,34,3,98,66,33,
    0,6,98,65,97,65,34,2,97,66,34,2,97,66,97,66,34,0,5,97,66,33,97,66,33,2,67,33,3,97,
    66,33,97,66,33,0,3,65,97,66,34,97,66,33,1,99,65,34,2,97,65,34,65,97,66,33,0,2,99,65,
    34,1,98,65,34,97,65,97,66,33,2,97,65,34,1,99,65,34,0,65,33,66,97,65,34,2,97,65,33,97,
    66,98,66,33,97,66,33,2,97,66,97,66,33,0,97,65,34,97,65,34,1,97,65,97,65,97,65,34,97,66,
    33,98,65,34,1,97,65,33,65,98,65,0,97,65,33,1,97,65,34,1,97,66,97,66,33,2,97,65,97,65,
    33,97,65,33,1,97,65,33,2,65,97,0,130,33,1,98,65,33,97,69,34,2,97,66,34,97,65,34,97,65,
    33,2,65,33,0,130,33,1,98,65,33,97,66,97,65,36,1,98,65,33,65,33,97,65,97,66,34,131,0,1,
    129,1,130,33,129,98,65,98,65,34,65,130,65,97,65,33,66,97,130,33,97,129,33,131,0,3,133,65,97,65,
    97,66,33,131,33,97,129,33,98,131,33,131,0,5,131,97,66,33,97,65,33,1,129,2,134,33,130,1,129,0,
    6,98,65,34,1,97,65,33,3,97,65,129,33,1,130,98,65,34,0,4,65,97,65,97,65,33,2,97,65,33,
    3,97,65,34,2,97,65,33,97,65,34,0,2,65,97,65,34,97,65,33,2,97,66,33,1,65,97,65,34,2,
    97,65,33,1,98,65,33,0,130,65,97,65,33,1,97,65,34,1,98,65,34,97,65,97,65,33,2,97,65,33,
    1,97,65,131,0,130,33,97,65,33,2,65,34,97,65,33,97,65,97,65,33,97,65,33,2,97,65,33,1,130,
    33,130,0,3,130,33,2,97,65,33,97,65,33,97,66,34,1,97,65,33,97,66,33,1,130,33,0,3,130,2,
    97,66,33,97,65,130,66,34,1,98,130,33,130,33,1,129,0,6,132,97,66,130,33,97,34,1,66,130,33,130,
    0,6,133,33,137,33,131,0,9,137,1,130,33,0,0,0,
};
static const uint8_t AQ_TUBES[] = {   // 24x29, rows from the root
    3,97,66,33,1,97,66,33,97,66,33,1,98,66,33,0,3,97,66,33,1,97,66,33,97,66,33,1,98,66,
    33,0,3,97,66,33,1,97,66,33,97,66,33,1,98,66,33,0,3,97,66,34,97,66,34,66,33,1,98,66,
    33,0,3,97,66,34,97,66,34,66,33,1,98,66,33,0,3,97,66,34,97,66,34,66,33,1,98,66,33,0,
    2,98,66,34,97,66,34,66,33,1,98,66,33,0,2,98,66,34,97,66,34,66,33,1,98,66,33,0,2,98,
    66,33,98,66,34,66,33,1,98,66,33,0,2,98,66,33,98,130,34,66,33,1,98,66,33,0,2,98,66,33,
    130,162,130,66,33,1,98,66,33,0,2,98,66,33,130,162,130,66,33,1,98,66,33,0,2,98,66,34,1,130,
    98,66,33,1,98,66,33,0,2,98,66,34,3,98,66,33,1,98,66,33,0,2,98,66,34,3,98,66,33,1,
    98,66,33,0,2,97,132,33,3,98,66,34,98,66,33,0,2,130,162,130,3,98,66,34,98,66,33,0,2,130,
    162,130,3,98,66,34,98,66,33,0,3,132,3,99,66,34,97,131,33,0,10,99,66,34,129,163,130,0,10,99,
    66,34,129,163,129,0,10,99,66,34,1,131,0,10,99,66,34,0,10,99,66,34,0,10,99,66,34,0,10,98,
    131,34,0,10,130,163,130,0,10,130,163,130,0,12,131,0,
};
static const uint8_t AQ_BRAIN[] = {   // 32x18, rows from the root
    66,34,68,34,68,36,66,36,66,35,66,33,0,97,35,71,97,68,33,65,37,67,34,67,33,0,97,65,33,71,
    97,71,36,67,34,68,33,0,1,100,70,35,69,33,68,35,65,35,0,1,100,69,35,74,40,0,1,100,34,68,
    33,68,34,68,36,66,35,0,1,33,98,65,35,99,70,35,67,34,68,34,0,2,33,99,33,65,100,67,97,66,
    35,67,34,67,33,0,2,106,68,98,66,33,68,35,65,33,0,3,101,35,67,34,65,98,71,35,0,3,101,35,
    98,65,34,66,97,71,35,0,4,99,35,100,34,68,34,69,33,0,5,98,33,102,65,98,65,36,68,33,0,6,
    102,33,100,65,34,65,98,66,33,0,7,100,34,100,66,100,34,0,9,97,35,100,65,99,34,0,11,34,99,37,
    0,0,
};
static const uint8_t AQ_FAN[] = {   // 31x31, rows from the root
    13,33,67,33,0,12,34,67,34,0,11,34,69,34,0,10,34,71,34,0,8,35,73,35,0,7,35,66,33,69,
    33,66,35,0,6,35,66,34,70,33,66,35,0,5,36,65,34,71,34,66,35,0,4,36,65,35,65,33,70,34,
    66,36,0,3,36,65,35,66,33,68,33,65,35,65,36,0,3,35,65,36,65,33,67,33,65,33,65,36,65,36,
    0,2,35,66,36,65,33,65,33,65,33,65,34,65,36,65,35,0,2,34,66,36,66,33,65,33,65,33,65,34,
    65,37,65,34,0,2,34,65,37,65,34,65,33,65,33,66,34,65,36,66,33,0,1,34,65,37,66,34,65,33,
    65,34,65,34,65,37,66,33,0,1,33,65,38,65,35,65,33,65,34,65,35,65,37,66,0,1,33,65,37,66,
    34,66,33,65,34,65,35,65,39,0,40,65,35,65,34,65,34,65,36,65,39,0,1,38,66,35,65,34,65,34,
    66,35,66,37,0,1,38,65,36,65,34,65,35,65,36,65,37,0,1,37,66,35,66,34,65,35,65,37,65,36,
    0,2,36,65,36,65,35,65,35,65,37,65,35,0,2,35,65,37,65,35,65,36,65,40,0,2,35,65,37,65,
    35,65,36,65,40,0,3,39,66,35,65,36,65,39,0,3,39,65,36,65,36,66,38,0,4,38,65,36,65,37,
    65,36,0,6,41,65,41,0,7,49,0,9,46,0,14,36,0,
};
static const uint8_t AQ_SAUCER[] = {   // 44x21, rows from the root
    4,46,0,2,53,0,2,66,55,0,2,70,54,0,3,76,50,0,4,80,47,0,5,65,99,80,44,0,7,66,
    100,79,43,0,9,67,101,79,41,0,11,69,102,77,39,0,12,130,70,102,76,37,0,12,131,162,71,102,76,33,
    0,12,131,163,131,72,102,71,0,13,130,163,136,73,99,67,0,13,130,163,140,0,14,130,162,139,0,15,130,161,
    138,0,16,139,0,19,134,0,0,0,
};

// Where he is, for the tap, and what a tap has done: see backgroundTap().
static int      s_sharkX = -1, s_sharkY = 0, s_sharkHW = 0, s_sharkHH = 0;
static uint32_t s_sharkAt = 0;
static bool     s_sharkTurnWanted = false;
static bool     s_sharkHunting    = false;
static uint32_t s_sharkHuntAt     = 0;
static bool     s_sharkCaught     = false;
static int      s_sharkFxX = 0, s_sharkFxY = 0;
static uint32_t s_sharkBoltAt = 0;
static const uint32_t SHARK_HUNT_MS = 14000;
static void publishShark(int cx, int cy, int hw, int hh, uint32_t now) {
    s_sharkX = cx; s_sharkY = cy; s_sharkHW = hw; s_sharkHH = hh; s_sharkAt = now;
}

namespace bgst_aqua {
struct Fish { int32_t x; int16_t y, v; uint16_t ph; int8_t dir, turn; uint8_t kind, far, dart; };
static const uint8_t N = 7, NS = 28;
struct State {
    uint32_t last = 0, tick = 0, beat = 0, low = 0;
    Fish     fish[N];
    int16_t  sx[NS], sy[NS], svx[NS], svy[NS];     // the shoal: place x 32, speed x 1024
    int32_t  sharkX = 0;
    uint32_t sharkNext = 0;
    int16_t  sharkY = 0;
    int8_t   sharkDir = 1, sharkTurn = 32;
    uint8_t  part = 0;
    bool     sharkOn = false, sharkFast = false, init = false;
};
}  // namespace bgst_aqua

// Colours a creature of its own loses to the water between it and the glass.
static void aquaHaze(uint8_t* out, const uint8_t* in, int k) {
    for (int i = 1; i < 8; i++) out[i] = c8of(blend(c16(in[i]), c16(C8(0,3,3)), (uint16_t)k));
}

// The shoal: apart when too close, along with the rest, back to the middle, and
// away from him. A third of them think at a time.
KIT_PART aquaShoal(bgst_aqua::State& S, int w, int top, int low, int part, int dt) {
    using bgst_aqua::NS;
    for (int i = 0; i < NS; i++) {
        int vx = S.svx[i], vy = S.svy[i];
        if (i % 3 == part) {
            int32_t cx = 0, cy = 0, ax = 0, ay = 0, n = 0;
            for (int j = 0; j < NS; j++) {
                const int dx = S.sx[j] - S.sx[i], dy = S.sy[j] - S.sy[i], d2 = dx * dx + dy * dy;
                if (j == i || d2 > (30 * 30 << 10)) continue;
                n++; cx += dx; cy += dy; ax += S.svx[j]; ay += S.svy[j];
                if (d2 < (9 * 9 << 10) && d2 > 500) { vx -= dx * 90000 / d2; vy -= dy * 60000 / d2; }
            }
            if (n) { vx += cx * 3 / n / 16 + (ax / n - vx) / 6; vy += cy * 5 / n / 16 + (ay / n - vy) / 6; }
            if (S.sx[i] < 12 * 32) vx += 190;
            if (S.sx[i] > (w - 12) * 32) vx -= 190;
            if (S.sy[i] < top * 32) vy += 150;
            if (S.sy[i] > low * 32) vy -= 150;
            if (S.sharkOn) {
                const int dx = (S.sx[i] - (S.sharkX >> 3)) / 4, dy = (S.sy[i] - S.sharkY * 32) / 4, d2 = dx * dx + dy * dy;   // x 8
                if (d2 < 74 * 74 * 64 && d2 > 64) { vx += dx * 260000 / d2; vy += dy * 260000 / d2; }
            }
            const int mx = vx < 0 ? -vx : vx, my = vy < 0 ? -vy : vy, sp = (mx > my ? mx + my * 3 / 8 : my + mx * 3 / 8) + 1, cap = S.sharkOn ? 2900 : 1150;
            const int to = sp > cap ? cap : sp < 420 ? 420 : sp;
            vx = vx * to / sp; vy = vy * to / sp;
            if (!S.sharkOn && vy > mx / 2) vy = mx / 2;
            if (!S.sharkOn && vy < -mx / 2) vy = -mx / 2;
            S.svx[i] = (int16_t)vx; S.svy[i] = (int16_t)vy;
        }
        S.sx[i] = (int16_t)(S.sx[i] + vx * dt / (50 * 32)); S.sy[i] = (int16_t)(S.sy[i] + vy * dt / (50 * 32));
    }
}

void drawAquarium(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    using namespace bgst_aqua;
    State& S = bgState<State>(BGS_AQUARIUM);
    KitPen pen(t);
    const int w = pen.w;
    // Everything stands on the band the text leaves, not on the glass: see s_bgFloor.
    const int yBot  = (s_bgTextTop > yStart + 40 && s_bgTextTop <= yEnd) ? s_bgTextTop : yEnd;
    const int bandH = yBot - yStart;
    if (bandH < 50) return;
    const int big = w > 600 ? 512 : bandH < 130 ? 176 : 256;      // how large the art is drawn, x 256
    const int sand = yBot - bandH * 23 / 100, topY = yStart + bandH * 26 / 100;

    // ---- who is where ------------------------------------------------------
    const bool bolting = s_sharkBoltAt && now - s_sharkBoltAt < 1200u;
    if (!S.init) {
        S.init = true; S.tick = S.beat = S.low = now; S.last = now - 1;
        S.sharkNext = now + (uint32_t)random(6000, 16000);
        for (int i = 0; i < N; i++) {
            Fish& f = S.fish[i];
            f.x = (int32_t)(w * (2 * i + 1) / (2 * N)) << 8; f.y = (int16_t)(topY + random(0, sand - topY - 12)); f.v = (int16_t)random(8, 23);
            f.dir = random(0, 2) ? 1 : -1; f.turn = (int8_t)(f.dir * 32); f.kind = (uint8_t)(i & 3); f.far = i < 3; f.ph = 0; f.dart = 0;
        }
        const int cx = w * 24 / 100, cy = topY + (sand - topY) / 3;
        for (int i = 0; i < NS; i++) {
            S.sx[i] = (int16_t)((cx + random(-34, 35)) * 32); S.sy[i] = (int16_t)((cy + random(-14, 15)) * 32); S.svx[i] = (int16_t)random(500, 900); S.svy[i] = 0;
        }
    }
    const bool step = now != S.last;                              // once a frame, however many bands it is drawn in
    S.last = now;
    if (step && now - S.tick >= (S.sharkOn && (S.sharkFast || bolting) ? 1u : 62u)) {
        const int dt = now - S.tick > 200u ? 200 : (int)(now - S.tick);
        S.tick = now;
        for (int i = 0; i < N; i++) {
            Fish& f = S.fish[i];
            const int k = f.turn + (f.dir > 0 ? dt / 9 : -(dt / 9));
            f.turn = (int8_t)(k > 32 ? 32 : k < -32 ? -32 : k);
            const int go = f.v * (S.sharkOn ? 11 : 5) * (f.dart ? 3 : 1) * f.turn * dt / (f.far ? 1250 : 625);   // v pixels a second, x 256
            f.x += go; f.ph = (uint16_t)(f.ph + (go < 0 ? -go : go) * 26 + dt * 12);
            if (f.dart) f.dart--;
            const int fx = (int)(f.x >> 8);
            if ((fx < -30 && f.dir < 0) || (fx > w + 30 && f.dir > 0)) {      // out of sight: the next one to come in is another fish
                f.dir = (int8_t)-f.dir; f.turn = (int8_t)(f.dir * 32); f.kind = (uint8_t)random(0, 4);
                f.y = (int16_t)(topY + random(0, sand - topY - 12)); f.v = (int16_t)random(8, 23);
            } else if (!S.sharkOn && fx > 30 && fx < w - 30 && random(0, 14000) < dt) f.dir = (int8_t)-f.dir;
        }
        if (++S.part > 2) S.part = 0;
        if (!S.part) S.beat = now; else if (S.part == 1) S.low = now;      // the light from above, and what sways below, in turn
        aquaShoal(S, w, topY, sand - 10, S.part, dt);

        // The shark: mostly elsewhere, then one crossing. Touched, he turns and
        // comes back at you, and keeps coming back for a while; caught, he bolts.
        if (!S.sharkOn && due(now, S.sharkNext)) {
            S.sharkOn = true; S.sharkFast = false; s_sharkHunting = false;
            S.sharkDir = random(0, 2) ? 1 : -1; S.sharkTurn = (int8_t)(S.sharkDir * 32);
            S.sharkX = (S.sharkDir > 0 ? -60 : w + 60) * 256;
            S.sharkY = (int16_t)(topY + random(0, sand - topY - 24));
        }
        if (S.sharkOn) {
            if (s_sharkTurnWanted) { s_sharkTurnWanted = false; S.sharkDir = (int8_t)-S.sharkDir; S.sharkFast = true; }
            const int k = S.sharkTurn + S.sharkDir * (dt / 4 + 1);
            S.sharkTurn = (int8_t)(k > 32 ? 32 : k < -32 ? -32 : k);
            S.sharkX += (bolting ? 140 : S.sharkFast ? 68 : 36) * S.sharkTurn * dt / 125;      // pixels a second
            const int sx = (int)(S.sharkX >> 8);
            for (int i = 0; i < N; i++) {                         // a near miss sends a fish off, fast
                Fish& f = S.fish[i];
                const int dx = (int)(f.x >> 8) - sx - S.sharkDir * 26, dy = f.y - S.sharkY;
                if (dx * dx + dy * dy < 400 && !f.dart) { f.dart = 14; f.dir = S.sharkDir; }
            }
            if ((sx < -64 && S.sharkDir < 0) || (sx > w + 64 && S.sharkDir > 0)) {
                if (s_sharkHunting && now - s_sharkHuntAt < SHARK_HUNT_MS) S.sharkDir = (int8_t)-S.sharkDir;
                else { S.sharkOn = S.sharkFast = false; s_sharkHunting = false; s_sharkX = -1; S.sharkNext = now + (uint32_t)random(10000, 25000); }
            }
        }
    }
    const uint32_t bt = S.beat, low = S.low, tt = S.tick;

    // ---- the water ---------------------------------------------------------
    static const uint8_t WATER[7] = { C8(0,5,3), C8(0,4,3), C8(0,3,3), C8(0,2,3), C8(0,2,2), C8(0,1,2), C8(1,2,2) };
    kitSky(pen, yStart, sand, WATER, 7);

    // ---- the light ---------------------------------------------------------
    for (int i = 0; i < 4; i++) {
        const uint32_t h = kitHash(i + 40);
        const int x0 = w * (i * 28 + 4) / 100 - 20 + (kitSway(bt * (3 + (h & 3)) + h, 14)), wide = 9 + (h >> 8 & 7), deep = bandH * (46 + (h >> 12 & 15)) / 100;
        for (int d = 0; d < deep; d++) {
            const int x = x0 + d * 5 / 16, n = wide + d / 6;
            pen.wash(x, yStart + d, n, C8(1,6,3), 1);              // a beam, and a brighter one down its middle
            if (d < deep * 2 / 3) pen.wash(x + n / 3, yStart + d, n / 3, C8(3,7,3), 1);
        }
    }
    for (int x = 0; x < w; x += 4) {                              // the surface, from below
        const int y = yStart + 2 + ((isin256((uint16_t)(x * 574 + bt * 11)) * 3 + isin256((uint16_t)(x * 198 - bt * 7)) * 2) >> 9);
        if (pen.row(y)) pen.fill(x, 4, rep4(C8(5,7,3)));
        if (pen.row(y + 1)) pen.fill(x, 4, rep4(C8(1,6,3)));
    }

    // ---- the reef a long way off -------------------------------------------
    {
        uint32_t far1[8], far2[8];
        for (int d = 0; d < 8; d++) { far1[d] = rep4(d < 2 ? C8(0,2,2) : C8(0,1,2)); far2[d] = rep4(d < 3 ? C8(0,1,2) : C8(0,1,1)); }
        for (int x = 0; x < w; x += 4) {
            const int a = sand - bandH * 12 / 100 - (kitWave(x + 90, 700) * 9 + kitWave(x, 1900) * 4) * bandH / 206 / 256;
            const int b = sand - 6 - (kitWave(x + 300, 520) * 8 + kitWave(x, 2700) * 3) / 256;
            pen.column(x & ~3, a, far1 + 0, 8, sand - a); pen.column(x & ~3, b, far2, 8, sand - b);
        }
    }
    static const uint8_t SAUCER[8] = { 0, C8(0,1,1), C8(1,2,2), C8(2,4,3), C8(0,3,2), C8(1,5,3) };
    const int ux = w * 79 / 100, uy = sand - bandH * 9 / 100;
    kitWarp(pen, AQ_SAUCER, ux - 22 * big / 256, uy, 21, -big, big, SAUCER, true, 0, 0, 0);
    for (int i = 0; i < 4; i++) {                                 // somebody left the lights on
        const int x = ux + ((i * 10 - 15) * big >> 8), y = uy - ((8 + i * 2) * big >> 8);
        for (int k = 0; k < 2; k++) if (pen.row(y + k)) pen.fill(x, 2, rep4((bt / 190 & 3) == (uint32_t)i ? C8(4,7,2) : C8(0,4,2)));
    }

    // ---- specks ------------------------------------------------------------
    for (int i = 0; i < 34; i++) {                                // what sinks through a sea, always
        const uint32_t h = kitHash(i + 300);
        const int y = yStart + 8 + (int)((h + bt / (110 + (h >> 20 & 63))) % (uint32_t)(sand - yStart - 8));
        if (pen.row(y)) pen.dot((int)((h >> 9) % (uint32_t)w) + (isin256((uint16_t)(bt * 9 + h)) >> 7), i & 1 ? C8(2,5,3) : C8(1,4,3));
    }

    // ---- the sand ----------------------------------------------------------
    static const uint8_t SAND[5] = { C8(1,2,2), C8(2,3,2), C8(3,4,2), C8(4,5,2), C8(5,5,2) };
    kitSky(pen, sand, yEnd, SAND, 5);
    // Light from the surface on it: a few long ripples, wider and further apart as
    // they come nearer, that break and join as the water moves.
    for (int j = 0; j < 6; j++) {
        const int y = sand + 5 + (yEnd - sand) * (j * j + j) / 34, amp = 2 + j, thick = 1 + j / 3;
        for (int x = 0; x < w; x += 4) {
            if (isin256((uint16_t)(x * (420 - j * 35) - low * 3 + j * 11000)) < -40) continue;
            pen.box(x, y + (isin256((uint16_t)(x * (1000 - j * 110) + low * (j & 1 ? 9 : -7) + j * 21000)) * amp >> 8), 4, thick, j < 2 ? C8(3,5,3) : C8(5,6,3));
        }
    }

    // ---- the shoal, and those far off ---------------------------------------
    static const uint8_t KIND[4][8] = { { 0, C8(1,0,1), C8(7,7,2), C8(6,6,2), C8(4,5,2), C8(5,6,3), C8(7,7,3), 0 }, { 0, C8(1,0,1), C8(7,7,1), C8(7,6,0), C8(6,4,0), C8(7,5,0), C8(7,7,3), 0 },
                                        { 0, C8(2,0,2), C8(6,2,3), C8(4,1,3), C8(7,7,1), C8(7,5,0), C8(7,7,3), 0 }, { 0, C8(2,2,0), C8(6,6,1), C8(4,5,1), C8(6,5,1), C8(7,7,3), C8(7,7,3), 0 } };
    static const uint8_t* const ART[4] = { AQ_ANGEL, AQ_BUTTER, AQ_GRAMMA, AQ_PUFFER };
    static const uint8_t SIZE[4][2] = { { 25, 29 }, { 24, 19 }, { 23, 11 }, { 22, 17 } };
    const auto swim = [&](const Fish& f) {
        uint8_t pal[8];
        aquaHaze(pal, KIND[f.kind], f.far ? 150 : 24);
        const int s = f.far ? big * 11 / 16 : big, bob = isin256((uint16_t)(tt * 14 + f.x / 8)) / 128;
        kitWarp(pen, ART[f.kind], (int)(f.x >> 8) + SIZE[f.kind][0] * s * f.turn / (512 * 32), f.y + bob - (SIZE[f.kind][1] * s >> 9), SIZE[f.kind][0], -f.turn * s / 32, s, pal, false, f.ph, -2300, 22);
    };
    for (int i = 0; i < N; i++) if (S.fish[i].far) swim(S.fish[i]);
    static const uint8_t MIN[8] = { 0, C8(3,7,3), C8(0,2,3), C8(6,3,2), C8(6,4,2), 0 };
    for (int i = 0; i < NS; i++) {
        const int d = S.svx[i] < 0 ? -1 : 1;
        kitWarp(pen, AQ_MINNOW, S.sx[i] / 32 + d * 4, S.sy[i] / 32 - 2, 9, -d * big, big, MIN, false, (int)(tt * 90) + i * 9000, 0, 40);
    }

    // ---- the reef ------------------------------------------------------------
    // A bank of rock either side, highest at the glass, with what grows on it.
    const int wide = w * 38 / 100;
    const auto bank = [&](int x) {                                // its top, x pixels in from the side of the glass
        const int u = (wide - x) * 256 / wide;
        return yEnd - (u * u >> 8) * (yEnd - yBot + bandH * 20 / 100) / 256 - (kitWave(x, 2600) * u >> 14);
    };
    {
        uint32_t rock[12];
        for (int d = 0; d < 12; d++) rock[d] = rep4(d < 1 ? C8(2,4,3) : d < 3 ? C8(1,3,2) : d < 7 ? C8(1,2,2) : C8(1,1,1));
        for (int x = 0; x < wide; x += 4) { const int top = bank(x); pen.column(x, top, rock, 12, yEnd - top); pen.column((w - 4 - x) & ~3, top, rock, 12, yEnd - top); }
    }
    // Kelp: a stem that leans further the higher it gets, a leaf to either side in turn.
    static const uint8_t LEAF[8] = { 1, 4, 6, 7, 6, 5, 3, 2 };
    for (int i = 0; i < 6; i++) {
        const int in = 5 + (i >> 1) * 13, x0 = (i & 1) ? w - in : in, tall = bandH * (58 - (i * 11 % 5) * 5) / 100, root = bank(in) + 6;
        for (int k = 0; k < tall; k++) {
            if (!pen.row(root - k)) continue;
            const int x = x0 + (isin256((uint16_t)(k * 420 + i * 9000 - low * 13)) * k >> 12), l = LEAF[k & 7] * (tall - k > 24 ? 24 : tall - k) / 24;
            pen.fill((k & 8) ? x + 1 : x - l, l + 1, rep4((k & 7) < 4 ? C8(1,3,1) : C8(2,5,1)));
            pen.fill(x, 2, rep4(C8(3,4,0)));
        }
    }
    static const uint8_t PINK[8] = { 0, C8(4,0,1), C8(7,2,1), C8(7,4,2), C8(7,6,3) }, TUBE[8] = { 0, C8(2,0,2), C8(4,1,3), C8(5,3,3), C8(7,5,3), C8(1,0,1) },
                         BRAIN[8] = { 0, C8(1,3,1), C8(3,5,1), C8(6,7,1) }, FAN[8] = { 0, C8(5,1,2), C8(7,3,2) };
    const auto grow = [&](const uint8_t* a, int x, int lines, int wd, const uint8_t* pal, int lean) {       // x: its middle, below zero from the right
        const int in = x < 0 ? -x : x;
        kitWarp(pen, a, (x < 0 ? w - in : in) - (wd * big >> 9), bank(in) + 5, lines, -big, big, pal, true, (int)(low * 8), 300, lean);
    };
    const int q = big / 8;                                        // places along the bank, x 32
    grow(AQ_FAN, -(24 * q >> 5), 31, 31, FAN, 14);
    grow(AQ_TUBES, 13 * q >> 5, 29, 24, TUBE, 0);
    grow(AQ_BRANCH, 44 * q >> 5, 32, 34, PINK, 0);
    grow(AQ_BRAIN, -(58 * q >> 5), 18, 32, BRAIN, 0);

    // ---- the chest ---------------------------------------------------------------
    // Shut most of the time. Every eleven seconds the lid lifts and lets some air out.
    static const uint8_t WOOD[8] = { 0, C8(1,1,0), C8(4,2,0), C8(6,3,1), C8(6,5,0), C8(7,7,1) };
    const int hx = w * 67 / 100, hy = sand + (yBot - sand) * 5 / 8;
    int up = (int)(low % 11000u) / 90; up = up < 6 ? up : up < 30 ? 6 : up < 36 ? 36 - up : 0;
    pen.wash(hx - (13 * big >> 8), hy + 1, 26 * big >> 8, C8(0,1,1), 2);
    kitWarp(pen, AQ_CHEST, hx - (12 * big >> 8), hy, 9, -big, big, WOOD, true, 0, 0, 0);
    kitWarp(pen, AQ_LID, hx - (12 * big >> 8), hy - ((9 + up) * big >> 8), 7, -big, big, WOOD, true, 0, 0, 0);

    // ---- bubbles --------------------------------------------------------------------
    const uint16_t bub = VAPOR_BLUE;
    for (int i = 0; i < 10; i++) {
        const uint32_t h = kitHash(i + 7);
        const int from = i < 4 ? hy - 14 : bank(20 + (int)(h & 31)) - 12, rise = from - yStart, per = i < 4 ? 11000 : 7000 + (int)(h >> 8 & 2047);
        const int age = (int)((tt - (i < 4 ? 500 + i * 330 : (h >> 4 & 8191))) % per) * 45 / 1000;      // pixels up so far
        if (age > rise) continue;
        const int x = (i < 4 ? hx + (int)(h & 7) - 4 : (i & 1) ? w - 20 - (int)(h & 31) : 20 + (int)(h & 31)) + (kitSway(age * 900 + h, 3)), r = 1 + age * 5 / (rise * 2 + 1) * big / 256;
        t.drawCircle(x, from - age, r, bub);
        if (pen.row(from - age - r / 2)) pen.dot(x - r / 2, C8(7,7,3));
    }

    // ---- the shark -------------------------------------------------------------
    if (S.sharkOn) {
        static const uint8_t SH[8] = { 0, C8(0,1,1), C8(2,3,2), C8(3,4,2), C8(6,7,3), C8(4,5,3), C8(7,1,0), C8(0,0,1) };
        const int sx = (int)(S.sharkX >> 8), sy = S.sharkY + isin256(turnOf(tt, 900.0f)) / 64;
        for (int k = -3; k <= 3; k++) pen.wash(sx - 26 + k * k, sand + 12 + k, 52 - 2 * k * k, C8(0,1,1), 2);      // his shadow
        kitWarp(pen, AQ_SHARK, sx + (34 * S.sharkTurn * big >> 13), sy - (15 * big >> 8), 68, -S.sharkTurn * big / 32, big, SH, false, (int)(tt * 55), -1500, 14);
        publishShark(sx, sy, 28 * big / 256, 10 * big / 256, now);
        if (bolting) {
            const uint32_t age = now - s_sharkBoltAt;
            const int r = (int)(age * 9 / 100);
            if (r < 80) { const uint16_t c = blend(BG, WHITE, (uint16_t)(220 - (age >> 2))); t.drawCircle(s_sharkFxX, s_sharkFxY, r, c); t.drawCircle(s_sharkFxX, s_sharkFxY, r / 2, c); }
        }
    }

    // ---- the jellyfish ----------------------------------------------------------
    {
        static const uint8_t JEL[8] = { 0, C8(6,4,3), C8(4,2,3), C8(6,6,3), C8(7,3,2) };
        const int beat = isin256((uint16_t)(bt * 30)), wd = big * (256 - beat / 9) >> 8, ht = big * (230 + beat / 8) >> 8;
        const int jx = (int)((bt / 150 + w * 82 / 100) % (uint32_t)(w + 50)) - 25, jy = topY + (sand - topY) * 28 / 100 + (kitSway(bt * 5, 7));
        for (int i = 0; i < 5; i++)
            for (int k = 0; k < (14 + (i & 1) * 7) * big >> 8; k++)
                pen.wash(jx + ((i - 2) * 4 * wd >> 8) + (isin256((uint16_t)(k * 2600 + i * 5000 - bt * 30)) * (k + 6) >> 11), jy + k, 2, i & 1 ? C8(7,3,3) : C8(5,3,3), 3 - k / 9);
        kitWarp(pen, AQ_BELL, jx - (21 * wd >> 9), jy, 13, -ht, wd, JEL, true, 0, 0, 0);
    }

    // ---- the near ones -----------------------------------------------------------
    for (int i = 0; i < N; i++) if (!S.fish[i].far) swim(S.fish[i]);
    kitDim(pen, yStart, yEnd);
}
