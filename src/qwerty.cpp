// SquachWatch-CYD — the keyboard's arithmetic. See include/qwerty.h.
#include "qwerty.h"

#include <string.h>

namespace Qwerty {

namespace {
#include "keywords.inc"

const int GAP = 2, ROW_GAP = 4;      // between keys, and between rows

inline int iabs(int v) { return v < 0 ? -v : v; }

struct Row {
    Key* out; uint8_t& n; int x, y, h;
    void put(int w, char ch) {
        out[n++] = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, ch };
        x += w + GAP;
    }
    // `count` of them sharing out `all` to the last pixel, so no key is an odd one.
    void put(const char* s, int count, int all) {
        const int x0 = x;
        for (int i = 0; i < count; i++) { x = x0 + i * (all + GAP) / count; put((i + 1) * (all + GAP) / count - i * (all + GAP) / count - GAP, s[i]); }
    }
};

// How far off a key's middle that is. False when it is too far for one press to
// have been that key, however good a word it would make.
bool near(const Key& k, int x, int y, int& ox, int& oy) {
    const int cx = k.x + k.w / 2, cy = k.y + k.h / 2;
    const int flat = k.w > 40 ? k.w / 2 - 20 : 0;      // a wide key is a line, not a point
    ox = iabs(x - cx) - flat;
    if (ox < 0) ox = 0;
    oy = iabs(y - cy);
    return ox <= (k.w / 2 - flat) * 7 / 4 + 4 && oy <= k.h * 7 / 8 + 4;
}
// How far a finger strays, and what a miss of (ox, oy) costs in sixteenths of
// a nat. It is a distance on the glass: the same number of pixels on every
// small panel, whatever its keys, and more of them on the big sharp ones.
int cost(const Key& k, int ox, int oy) {
    const int sx = k.w < 60 ? 8 + k.w / 20 : k.w > 130 ? 20 : 11 + (k.w - 60) / 8, sy = sx * 3 / 4;
    return 8 * ox * ox / (sx * sx) + 8 * oy * oy / (sy * sy);
}
// 16 * -ln(p / 4096)
int rare(uint32_t p) {
    if (!p) p = 1;
    int e = 0;
    uint32_t v = p;
    while (v >= 2) { v >>= 1; e++; }
    const int frac = (int)((p << 4 >> e) - 16);         // how far on to the next power of two
    const int c = (12 * 16 - e * 16 - frac) * 11 / 16;  // sixteenths of a power of two, to nats
    return c < 0 ? 0 : c;
}
int column(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' : 26; }
} // namespace

Key* keyStore() {
    static Key keys[KEY_N];
    return keys;
}

uint8_t layout(Kind kind, int w, int top, int bottom, Key out[KEY_N], bool shift, bool sym) {
    const bool name = kind == Kind::NAME, text = kind == Kind::TEXT;
    const int rows = name ? 4 : 5, m = 2, avail = w - 2 * m;
    const int w1 = (avail - 9 * GAP) / 10, w2 = (avail - 8 * GAP) / 9;
    int h = (bottom - top - (rows - 1) * ROW_GAP) / rows;
    if (h < 18) h = 18;
    uint8_t n = 0;
    Row r = { out, n, 0, bottom - (rows * h + (rows - 1) * ROW_GAP), h };
    // Every row starts at the margin, and its last key ends at the other one.
    auto begin = [&]() { r.x = m; };
    auto end   = [&]() { out[n - 1].w = (int16_t)(m + avail - out[n - 1].x); r.y += h + ROW_GAP; };
    static const char* const ABC[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
    static const char* const MARKS[4] = { "!@#$%^&*()", "-_=+[]{}\\|", ";:'\"<>/~`", "?.,!@-_" };
    const char* const* page = text && sym ? MARKS : ABC;

    if (!name) { begin(); r.put(page[0], 10, avail); end(); }
    begin(); r.put(page[1], 10, avail); end();
    begin(); r.put(page[2], 9, avail);  end();
    // Backspace takes what the letters leave, with a wider gap in front of it.
    begin();
    if (text) {
        const int side = (avail - 7 * w1 - 8 * GAP) / 2;
        r.put(side, sym ? NONE : SHIFT);
        r.put(page[3], 7, 7 * w1 + 6 * GAP);
    } else {
        r.put(page[3], 7, (avail + GAP) * 7 / 9 - GAP);
        if (!name) r.put(w2, '\'');
    }
    r.x += GAP;
    r.put(10, BKSP); end();
    begin();
    if (name) {
        r.put(w2 * 2, SHUF);
        r.put(avail - 4 * w2 - 2 * GAP, ' ');
    } else if (text) {
        r.put(w2 * 7 / 4, SYM);
        r.put(w2, ',');
        r.put(avail - 2 * (w2 * 7 / 4) - 2 * w2 - 4 * GAP, ' ');
        r.put(w2, '.');
    } else {
        r.put(w2, ','); r.put(w2, '.');
        r.put(avail - 5 * w2 - w2 * 3 / 2 - 6 * GAP, ' ');
        r.put(w2, '?'); r.put(w2, '!'); r.put(w2, '-');
    }
    r.put(10, OK); end();

    if (text && !sym && !shift)
        for (uint8_t i = 0; i < n; i++) if (out[i].ch >= 'A' && out[i].ch <= 'Z') out[i].ch |= 0x20;
    return n;
}

int keyAt(const Key* keys, uint8_t n, int x, int y, int reach) {
    int best = -1;
    long bestD = (long)reach * reach + 1;
    for (uint8_t i = 0; i < n; i++) {
        const Key& k = keys[i];
        if (k.ch == NONE) continue;
        const int r = k.x + k.w - 1, b = k.y + k.h - 1;
        const int dx = (x < k.x) ? (k.x - x) : (x > r ? x - r : 0);
        const int dy = (y < k.y) ? (k.y - y) : (y > b ? y - b : 0);
        const long d = (long)dx * dx + (long)dy * dy;
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void Aim::learn(const Key& k, int x, int y) {
    // Quick to pick up at first, then steady. Never more than half a key.
    const int a = n < 12 ? 12 : n < 40 ? n : 40;
    if (n < 40) n++;
    auto step = [&](int16_t& v, int off) {
        const int most = 8 * 128, to = v + (off * 128 - v) / a;
        v = (int16_t)(to > most ? most : to < -most ? -most : to);
    };
    step(dx, x - (k.x + k.w / 2));
    step(dy, y - (k.y + k.h / 2));
}

void Words::think(const Key* keys, uint8_t n, const char* typed) {
    static const uint16_t MASS[4] = { 1400, 500, 200, 27 }; // how much more the first groups are said
    static const uint8_t  LATE[4] = { 0, 14, 28, 57 };      // the same as a cost
    guesses = 0;
    uint32_t next[27] = {}, all = 0;

    // What it costs to have meant each letter by each touch.
    uint8_t miss[LEN][26];
    const uint8_t m = len < LEN ? len : LEN;
    memset(miss, 255, sizeof miss);
    for (uint8_t k = 0; k < n; k++) {
        const char c = (char)(keys[k].ch & ~0x20);
        if (c < 'A' || c > 'Z' || (keys[k].ch & 0x40) == 0) continue;
        for (uint8_t i = 0; i < m; i++) {
            int ox, oy;
            near(keys[k], at[i][0], at[i][1], ox, oy);
            const int v = cost(keys[k], ox, oy) + 8;
            miss[i][c - 'A'] = (uint8_t)(v > 254 ? 254 : v);
        }
    }
    for (uint8_t i = 0; i < m; i++) if (typed[i] >= 'A' && typed[i] <= 'Z') miss[i][typed[i] - 'A'] = 0;

    int  score[GUESSES] = { 170, 170, 170 };                // worse than this is not a guess
    char w[16] = "";
    uint8_t wl = 0;
    bool word = false;
    for (size_t p = 0; p < sizeof WORDS;) {
        const uint8_t head = WORDS[p++];
        wl = head & 15;
        for (bool last = false; !last; p++) {
            last = WORDS[p] & 0x80;
            if (WORDS[p] & 0x7F) w[wl++] = (char)(WORDS[p] & 0x7F);
        }
        const uint8_t tier = (head >> 4) & 3, ap = head >> 6;
        if (wl < m) continue;
        int  s = LATE[tier] + (wl > m ? 6 * (wl - m) : 0);
        const bool same = !memcmp(w, typed, m);
        if (same) { next[wl > m ? w[m] - 'A' : 26] += MASS[tier]; all += MASS[tier]; }
        else for (uint8_t i = 0; i < m && s < score[GUESSES - 1]; i++) s += miss[i][w[i] - 'A'];
        if (same && wl == m && !ap) { word = m > 0; continue; }                   // it is what you have
        if (!m || s >= score[GUESSES - 1]) continue;
        int8_t at_ = GUESSES - 1;
        for (; at_ > 0 && score[at_ - 1] > s; at_--) { score[at_] = score[at_ - 1]; memcpy(guess[at_], guess[at_ - 1], sizeof guess[0]); }
        score[at_] = s;
        const uint8_t cut = (uint8_t)(wl - ap);
        memcpy(guess[at_], w, cut);
        if (ap) guess[at_][cut] = '\'';
        memcpy(guess[at_] + cut + (ap ? 1 : 0), w + cut, ap);
        guess[at_][wl + (ap ? 1 : 0)] = 0;
        if (guesses < GUESSES) guesses++;
    }

    // Already a word: that comes first, and whatever else it might be after it.
    if (word) {
        memmove(guess[1], guess[0], sizeof guess[0] * (GUESSES - 1));
        memcpy(guess[0], typed, m);
        guess[0][m] = 0;
        if (guesses < GUESSES) guesses++;
    }

    // Next letter: three parts what the words say to one part what usually
    // follows the last one, and all of the second when no word fits.
    const uint8_t* row = PAIRS + 14 * (m ? column(typed[m - 1]) : 26);
    static const uint16_t HALF[16] = { 4096, 2484, 1507, 914, 554, 336, 204, 124, 75, 46, 28, 17, 10, 6, 4, 2 };
    for (uint8_t c = 0; c < 27; c++) {
        const uint32_t pair = HALF[(row[c / 2] >> (c & 1 ? 4 : 0)) & 15];
        const uint32_t p = all ? (pair + 3 * (uint32_t)((uint64_t)next[c] * 4096 / all)) / 4 : pair;
        const int v = rare(p);
        unlikely[c] = (uint8_t)(v > 255 ? 255 : v);
    }
}

int meant(const Key* keys, uint8_t n, int x, int y, int reach, const Words& words) {
    const int at = keyAt(keys, n, x, y, reach);
    if (at < 0) return at;
    const Key& k = keys[at];
    // Its rim: the outer third of an ordinary key, and no more than that of a
    // long one, or the ends of the space bar would be up for grabs.
    const int mx = (k.w < k.h ? k.w : k.h) * 5 / 16, my = k.h * 3 / 16;
    if (x >= k.x + mx && x < k.x + k.w - mx && y >= k.y + my && y < k.y + k.h - my) return at;
    int best = at, bestC = 32000;
    for (uint8_t i = 0; i < n; i++) {
        const char ch = keys[i].ch;
        int ox, oy;
        if (ch == NONE || !near(keys[i], x, y, ox, oy)) continue;
        const bool letter = ((ch & ~0x20) >= 'A' && (ch & ~0x20) <= 'Z') || ch == ' ';
        const int un = letter ? words.unlikely[column((char)(ch & ~0x20))]
                     : ch >= '0' && ch <= '9' ? 104 : ch < ' ' ? 51 : 80;
        const int c = cost(keys[i], ox, oy) + un * 13 / 16;
        if (c < bestC) { bestC = c; best = i; }
    }
    return best;
}

void TouchFilter::down(int px, int py) {
    x = (int16_t)px; y = (int16_t)py;
    cn = 0;
}

void TouchFilter::move(int px, int py) {
    if (iabs(px - x) + iabs(py - y) <= JUMP_PX) {
        x = (int16_t)px; y = (int16_t)py;       // an ordinary slide
        cn = 0;
        return;
    }
    // A jump. One on its own is the panel losing contact; a run of them that
    // agree is the finger genuinely being somewhere else -- most likely
    // because the press sample itself was the bad one. Compared sample to
    // sample, so a finger that really is moving still accumulates.
    if (cn && iabs(px - cx) + iabs(py - cy) <= AGREE_PX) {
        cx = (int16_t)px; cy = (int16_t)py;
        if (++cn >= AGREE_N) { x = cx; y = cy; cn = 0; }
    } else {
        cx = (int16_t)px; cy = (int16_t)py;
        cn = 1;
    }
}

} // namespace Qwerty
