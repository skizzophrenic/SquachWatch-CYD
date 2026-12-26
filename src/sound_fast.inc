// SquachWatch-CYD -- the same six ways to make a sound, for a chip with no
// decimal maths of its own (the ESP32-C5): there the plain version took up to
// seven seconds over a three-second chime. Part of sound_kit.cpp.
//
// Whole numbers, and a sine from a table. What moves slowly (a pitch, a fade,
// the shape of a mouth) is worked out once a millisecond and drawn straight in
// between. test/sound_fast_test.cpp holds every sound up against the plain one.
//
// A phase is a uint32_t, one turn of the wave = 2^32. Q24 means 1.0 = 2^24.
static const int   BLK  = 16;                              // samples to a step: 1 ms
static const float TURN = 4294967296.0f;
static const float HZ   = TURN / RATE;                     // Hz to turns a sample

static inline int32_t mulq(int32_t a, int32_t b, int q) { return (int32_t)(((int64_t)a * b) >> q); }

static int32_t s_quarter[129];                             // a quarter of a sine, Q30
static int32_t sineAt(uint32_t i) {
    const uint32_t q = i & 127;
    const int32_t v = (i & 128) ? s_quarter[128 - q] : s_quarter[q];
    return (i & 256) ? -v : v;
}
static int32_t sinQ(uint32_t ph) {                         // Q30
    const int32_t a = sineAt(ph >> 23), b = sineAt((ph >> 23) + 1);
    return a + mulq(b - a, (int32_t)((ph >> 8) & 0x7FFF), 15);
}
static int32_t cosQ(uint32_t ph) { return sinQ(ph + 0x40000000u); }
static void sineReady() {
    if (!s_quarter[128]) for (int i = 0; i <= 128; i++) s_quarter[i] = (int32_t)(sinf(i * TAU_F / 512) * 1073741824.0f);
}
static inline float sine(float turns) { return sinQ((uint32_t)(int64_t)(turns * TURN)) * (1.0f / 1073741824.0f); }

// How loud, sample by sample: exact through the attack, which can be shorter
// than a step. `ring` > 0 is a bell's fade. Q20.
struct Loud {
    const Part& st;
    const int N;
    const float ring, lv;
    float was;
    bool have;
    Loud(const Part& s, int n, float r, float l) : st(s), N(n), ring(r), lv(l * 1048576.0f), was(0), have(false) { sineReady(); }
    float at(int n) const { return (ring > 0 ? envRing(st, n, N, ring) : envLin(st, n, N)) * lv; }
    void step(int n, int m, int32_t* g) {
        if (n < attackFrames(st)) { for (int i = 0; i < m; i++) g[i] = (int32_t)at(n + i); return; }
        if (!have) { was = at(n); have = true; }
        const float to = at(n + m < N ? n + m : N - 1);
        const int32_t a = (int32_t)was, d = (int32_t)to - a;
        for (int i = 0; i < m; i++) g[i] = a + d * i / m;
        was = to;
    }
};
// v is Q30, g is Q20.
static inline void put(float& out, int32_t v, int32_t g) { out += (float)mulq(v, g, 26) * (1.0f / 16777216.0f); }
static inline int32_t noiseQ23(uint32_t& s) { s = s * 1664525u + 1013904223u; return (int32_t)(s >> 8) - 8388608; }

static float toneHz(const Part& st, int n, int N) {
    float f = along(st.p, (float)n / N);
    if (st.k[0] > 0) {
        const float t = (float)n / RATE;
        f *= 1 + st.k[0] * sine(st.k[1] * t) * (st.k[2] > 0 ? expf(-t * 1000 / st.k[2]) : 1);
    }
    return f;
}
static void renderTone(const Part& st, float* out, int N, uint32_t& lcg, float& lp) {
    static const float W[4] = { 0.35f, 0.7f, 0.7f, 0.4f };      // SQ, TRI, SIN, SAW
    const bool noise = st.kind == NOISE;
    Loud loud(st, N, 0, st.lv / 100.0f * (noise ? 0.9f : W[st.wave & 3]));
    int32_t g[BLK], low = (int32_t)(lp * 268435456.0f);         // Q28
    uint32_t ph = 0, fl = 0;
    const uint32_t flInc = (uint32_t)(st.k[3] * HZ);
    const bool still = !(st.k[0] > 0) && pts(st.p) == 1;
    int32_t inc = noise ? 0 : (int32_t)(toneHz(st, 0, N) * HZ);
    for (int n = 0; n < N; n += BLK) {
        const int m = N - n < BLK ? N - n : BLK;
        loud.step(n, m, g);
        const int32_t to = noise || still ? inc : (int32_t)(toneHz(st, n + m, N) * HZ), d = (to - inc) / m;
        for (int i = 0; i < m; i++) {
            int32_t v;
            if (noise) { low += ((noiseQ23(lcg) * 32) - low) >> 2; v = low * 4; }
            else switch (st.wave) {
                case SQ:  v = ph < 0x80000000u ? 1073741824 : -1073741824; break;
                case TRI: v = (int32_t)(ph < 0x80000000u ? ph - 0x40000000u : 0xC0000000u - ph); break;
                case SIN: v = sinQ(ph); break;
                default:  v = (int32_t)(ph >> 1) - 1073741824; break;
            }
            if (flInc) { v = mulq(v, 536870912 + (sinQ(fl) >> 1), 30); fl += flInc; }
            put(out[n + i], v, g[i]);
            ph += (uint32_t)inc; inc += d;
        }
        inc = to;
    }
    if (noise) lp = low * (1.0f / 268435456.0f);
}

// bpSet and bpRun: b2 is -b0, so three numbers do. Coefficients Q28, sound Q24.
struct Band {
    int32_t b, a1, a2, y1, y2;
    float at;
    Band() : b(0), a1(0), a2(0), y1(0), y2(0), at(-1) {}
    void set(float f, float bw) {
        if (f == at) return;
        at = f;
        if (f > RATE * 0.45f) f = RATE * 0.45f;
        const uint32_t w = (uint32_t)(f * HZ);
        const float half = bw / (2 * f), al = sinQ(w) * (1.0f / 1073741824.0f) * (half < 1 ? half : 1), k = 268435456.0f / (1 + al);
        b  = (int32_t)(al * k);
        a1 = (int32_t)(cosQ(w) * (-2.0f / 1073741824.0f) * k);
        a2 = (int32_t)((1 - al) * k);
    }
    int32_t run(int32_t dx) {                                   // dx: this sample less the one before last
        const int32_t y = (int32_t)(((int64_t)b * dx - (int64_t)a1 * y1 - (int64_t)a2 * y2) >> 28);
        y2 = y1; y1 = y;
        return y;
    }
};

static float voiceHz(const Part& st, int n, int N) {
    const float t = (float)n / RATE;
    float w = 1 + 0.012f * sine(5.2f * t);
    if (st.k[3] != 0) w += st.k[3] * sine(6 * t);
    return along(st.p, (float)n / N) * w;
}
static void renderVoice(const Part& st, float* out, int N) {
    uint32_t r = 777, ph = 0;
    const float sz = st.k[0] > 0 ? st.k[0] : 1.0f;
    const int h0 = (int)(st.k[2] * RATE / 1000), nv = pts(st.v);
    const int32_t breath = (int32_t)(st.k[1] * 0.35f * 16777216.0f);
    static const int32_t FQ[3] = { 1 << 24, (int32_t)(0.55f * 16777216.0f), (int32_t)(0.28f * 16777216.0f) };
    Loud loud(st, N, 0, st.lv / 100.0f * 1.7f);
    Band band[3];
    int32_t g[BLK], prev = 0, jit = 0, x1 = 0, x2 = 0;
    float f = voiceHz(st, 0, N);
    int32_t inc = (int32_t)(f * HZ);
    for (int n = 0; n < N; n += BLK) {
        const int m = N - n < BLK ? N - n : BLK;
        loud.step(n, m, g);
        const float x = (float)n / N * (nv - 1);
        const int i0 = nv < 2 ? 0 : (x >= nv - 1 ? nv - 2 : (int)x);
        const uint16_t* A = VOWEL[st.v[i0]];
        const uint16_t* B = VOWEL[st.v[nv < 2 ? i0 : i0 + 1]];
        for (int k = 0; k < 3; k++) band[k].set((A[k] + (B[k] - A[k]) * (x - i0)) * sz, BANDW[k]);
        const float f1 = voiceHz(st, n + m, N);
        const int32_t to = (int32_t)(f1 * HZ), d = (to - inc) / m;
        const int32_t slope = (int32_t)(RATE / ((f + f1) * 0.5f * 7.85f) * 65536.0f);   // Q16
        f = f1;
        for (int i = 0; i < m; i++) {
            jit += mulq(noiseQ23(r) - jit * 2, 10486, 20);                              // Q23: half the noise, 2% closer each time
            ph += (uint32_t)(inc + mulq(inc, jit, 23) / 100); inc += d;
            int32_t pu = 0;                                                             // Q30
            if (ph < 1717986918u)      pu = 536870912 - (cosQ(ph + (ph >> 2)) >> 1);    // to 0.4: up
            else if (ph < 2405181686u) { const uint32_t c = ph - 1717986918u; pu = cosQ(c + (c >> 1) + (c >> 4)); }   // to 0.56: shut
            int32_t e = mulq(pu - prev, slope, 22);                                     // Q24
            prev = pu;
            int32_t air = breath;
            if (n + i < h0) {                                                           // the h of "hey"
                const int32_t hs = (int32_t)(((int64_t)(h0 - n - i) << 24) / h0);
                e  -= mulq(e, mulq(hs, 14260634, 24), 24);                              // 0.85
                air += mulq(hs, 15099494, 24);                                          // 0.9
            }
            e += mulq(noiseQ23(r), air, 23);
            const int32_t dx = e - x2;
            x2 = x1; x1 = e;
            int32_t y = 0;
            for (int k = 0; k < 3; k++) y += mulq(band[k].run(dx), FQ[k], 24);
            out[n + i] += (float)mulq(y, g[i], 20) * (1.0f / 16777216.0f);
        }
        inc = to;
    }
}

static void renderBell(const Part& st, float* out, int N) {
    const float ring = st.k[2] / 1000.0f, ie = ring * (st.k[3] > 0 ? st.k[3] : 0.5f);
    const uint32_t cInc = (uint32_t)(st.p[0] * HZ), mInc = (uint32_t)(st.p[0] * st.k[0] * HZ);
    const float top = st.k[1] / TAU_F * 268435456.0f, fall = expf(-(float)BLK / RATE / ie);
    Loud loud(st, N, ring, st.lv / 100.0f * 0.55f);
    int32_t g[BLK];
    uint32_t c = 0, mo = 0;
    float bright = top;
    for (int n = 0; n < N; n += BLK) {
        const int m = N - n < BLK ? N - n : BLK;
        loud.step(n, m, g);
        int32_t b = (int32_t)bright;                            // turns, Q28
        bright *= fall;
        const int32_t d = ((int32_t)bright - b) / BLK;
        for (int i = 0; i < m; i++) {
            put(out[n + i], sinQ(c + (uint32_t)(((int64_t)b * sinQ(mo)) >> 26)), g[i]);
            c += cInc; mo += mInc; b += d;
        }
    }
}

static void renderAir(const Part& st, float* out, int N) {
    uint32_t r = 4242, fl = 0;
    const float q = st.k[0] > 0 ? st.k[0] : 1.0f;
    const uint32_t flInc = (uint32_t)(st.k[1] * HZ);
    Loud loud(st, N, 0, st.lv / 100.0f * 1.4f);
    Band band;
    int32_t g[BLK], x1 = 0, x2 = 0;
    for (int n = 0; n < N; n += BLK) {
        const int m = N - n < BLK ? N - n : BLK;
        loud.step(n, m, g);
        const float fc = along(st.p, (float)n / N);
        band.set(fc, fc / q);
        for (int i = 0; i < m; i++) {
            const int32_t e = noiseQ23(r) * 2, y = band.run(e - x2);
            x2 = x1; x1 = e;
            int32_t v = mulq(y, g[i], 20);
            if (flInc) { v = mulq(v, 536870912 + (sinQ(fl) >> 1), 30); fl += flInc; }
            out[n + i] += (float)v * (1.0f / 16777216.0f);
        }
    }
}

static void renderPluck(const Part& st, float* out, int N) {
    static int32_t ring[256];                                   // one caller, the sound task; Q24
    int L = (int)((float)RATE / st.p[0] + 0.5f);
    if (L < 2) L = 2;
    if (L > 256) L = 256;
    uint32_t r = 99;
    const int32_t k = (int32_t)(st.k[1] * 1048576.0f), half = (int32_t)(st.k[0] * 0.5f * 1073741824.0f);
    int32_t lp = 0, g[BLK];
    for (int i = 0; i < L; i++) { lp += mulq(noiseQ23(r) * 2 - lp, k, 20); ring[i] = lp; }
    Loud loud(st, N, 0, st.lv / 100.0f * 1.1f);
    for (int n = 0, i = 0; n < N; n += BLK) {
        const int m = N - n < BLK ? N - n : BLK;
        loud.step(n, m, g);
        for (int s = 0; s < m; s++) {
            const int j = i + 1 == L ? 0 : i + 1;
            out[n + s] += (float)mulq(ring[i], g[s], 20) * (1.0f / 16777216.0f);
            ring[i] = mulq(ring[i] + ring[j], half, 30);
            i = j;
        }
    }
}
