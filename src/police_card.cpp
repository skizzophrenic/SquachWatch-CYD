// SquachWatch-CYD -- the police card (see police_card.h).
#include "police_card.h"
#include "card_text.h"
#include "detection.h"
#include "ignore_list.h"
#include "must_hear.h"
#include "plain_words.h"
#include "regulars.h"
#include "settings.h"
#include "theme.h"
#include "trail.h"
#include <Arduino.h>
#include <algorithm>

namespace {
constexpr uint16_t C(int r, int g, int b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
constexpr uint16_t INK = 0, WHITE = 0xFFFF, REDL = PoliceCard::RED_LAMP, BLUL = PoliceCard::BLUE_LAMP;
// Its colours: navy and white with yellow, or amber on black in SERIOUS MODE.
struct Pal { bool ser; uint16_t bg, slab, a, y, ok, dim; };
Pal pal() {
    if (Settings::serious()) return { true, INK, C(36, 36, 0), C(255, 182, 0), C(255, 218, 85), C(255, 182, 0), C(109, 73, 0) };
    return { false, C(0, 0, 85), C(36, 36, 85), WHITE, C(255, 218, 0), C(73, 255, 85), C(109, 109, 170) };
}

struct Gear { const char* means; const char* look; uint8_t size; int8_t dx, dy; };   // size, dx, dy: its icon, fitted (1/100ths of the box)
const Gear& gear(DetectionType t) {
    static const Gear G[4] = { { "You may be on camera right now.", "ON A VEST, CHEST HIGH", 92, -22, 11 },
                               { "It photographs passing cars.",    "ON A POLE BY THE ROAD", 87, 4, 1 },
                               { "It reads license plates.",        "ON A PATROL CAR OR TRAILER", 93, -3, -9 },
                               { "It listens for loud bangs.",      "HIGH ON A STREET LIGHT", 78, 1, 1 } };
    return G[t == DetectionType::AXON ? 0 : t == DetectionType::FLOCK ? 1 : t == DetectionType::ALPR ? 2 : 3];
}

// ---- lettering (card_text.h) ----------------------------------------------------
inline void tx(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int z, int maxW = 10000) { CardText::small(t, x, y, s, c, z, maxW); }
inline int  tw(const char* s, int z) { return CardText::smallW(s, z); }
inline int  big(TFT_eSPI& t, int x, int y, const char* s, int cap, int maxW, uint16_t c, int at = 0, int outline = 0) { return CardText::big(t, x, y, s, cap, maxW, c, at, outline, INK); }

// ---- pieces -------------------------------------------------------------------
// The lights: red on the left, blue on the right, trading places twice a second
// for as long as the gear is there. So each side comes on once a second, and
// it must never be made faster: three flashes a second is where a picture
// starts to be a danger to somebody with photosensitive epilepsy.
constexpr uint32_t SWAP_MS = 500, STILL = 0xFFFFFFFFu;     // STILL: both lit, for one that has gone
uint16_t lamp(bool left, uint32_t q, const Pal& p) {
    const uint16_t k = p.ser ? p.a : left ? REDL : BLUL;
    return q == STILL || left != (bool)((q / SWAP_MS) & 1) ? k : Theme::blend(k, INK, 170);
}
void lightBar(TFT_eSPI& t, int x, int y, int w, int h, uint32_t q, const Pal& p) {
    for (int i = 0; i < 16; i++) {
        const int a = x + w * i / 16, b = x + w * (i + 1) / 16; const uint16_t c = lamp(i < 8, q, p);
        t.fillRect(a, y, b - a, h, c); t.drawFastHLine(a, y, b - a, Theme::blend(c, WHITE, 140)); t.drawFastVLine(a, y, h, INK);
    }
}
// The same two lights down the sides of the card.
void rails(TFT_eSPI& t, int y, int h, int wide, uint32_t q, const Pal& p) {
    t.fillRect(0, y, wide, h, lamp(true, q, p)); t.fillRect(t.width() - wide, y, wide, h, lamp(false, q, p));
}
void bars(TFT_eSPI& t, int x, int y, int rssi, int z, const Pal& p) {
    const int n = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -77 ? 2 : 1;
    for (int i = 0; i < 4; i++) t.fillRect(x + i * 5 * z, y + (9 - i * 3) * z, 4 * z - (z > 1), (3 + i * 3) * z, i < n ? p.y : p.dim);
}
void icon(TFT_eSPI& t, const Detection& d, int cx, int cy, int r) {
    const Gear& g = gear(d.type);
    Theme::drawTypeIcon(t, d.type, cx + g.dx * r / 100, cy + g.dy * r / 100, r * g.size / 100);
}
// A small picture of where to look, the spot blinking. `k`: a 48x48 drawing's scale.
void lookPic(TFT_eSPI& t, DetectionType ty, int cx, int y, float k, uint32_t now, const Pal& p) {
    const uint16_t c = Theme::blend(p.a, p.slab, 170); int hx = 0, hy = 0;
    auto R = [&](float a, float b, float w, float h, uint16_t q) { t.fillRect(cx + (int)(a * k), y + (int)(b * k), std::max(1, (int)(w * k + 0.5f)), std::max(1, (int)(h * k + 0.5f)), q); };
    auto D = [&](float a, float b, float r, uint16_t q) { t.fillCircle(cx + (int)(a * k), y + (int)(b * k), (int)(r * k + 0.5f), q); };
    R(-24, 46, 48, 1, c);
    if (ty == DetectionType::AXON) { D(0, 6, 6, c); R(-9, 13, 18, 18, c); R(-8, 31, 6, 15, c); R(2, 31, 6, 15, c); R(-14, 14, 4, 16, c); R(10, 14, 4, 16, c); hy = 18; }
    else if (ty == DetectionType::FLOCK) { R(-1, 4, 3, 42, c); R(2, 5, 14, 8, c); R(-16, -1, 16, 5, c); hx = 14; hy = 9; }
    else if (ty == DetectionType::ALPR) {
        R(-22, 28, 44, 10, c); R(-10, 19, 20, 9, c); D(-13, 40, 5, c); D(13, 40, 5, c); R(-4, 14, 9, 4, p.ser ? p.y : (now / 1000) & 1 ? REDL : BLUL); hx = -9; hy = 16;
    } else { R(8, 2, 3, 44, c); R(-12, 2, 22, 3, c); R(-15, 4, 10, 4, c); R(4, 10, 12, 8, c); hx = 10; hy = 13; }
    const bool on = (now / 500) & 1; D(hx, hy, on ? 4 : 2, on ? p.y : p.a);
}
// The picture box: the gear, then where to look for it, three seconds each.
void picture(TFT_eSPI& t, const Detection& d, int x, int y, int w, int h, uint32_t q, uint32_t now, int z, const Pal& p) {
    t.fillRect(x, y, w, h, p.slab);
    if (q % 6000 < 3000) { icon(t, d, x + w / 2, y + h / 2, (w < h ? w : h) * 42 / 100); return; }
    lookPic(t, d.type, x + w / 2, y + 5 * z, (h - 18 * z) / 50.0f, now, p);
    tx(t, x + (w - tw("LOOK HERE", z)) / 2, y + h - 10 * z, "LOOK HERE", p.y, z);
}
// The last minute of signal, oldest on the left.
void graph(TFT_eSPI& t, const AlertSkin::Card& c, int x, int y, int w, int h, uint32_t now, int z, const Pal& p) {
    t.fillRect(x, y, w, h, p.slab);
    const uint16_t under = Theme::blend(p.y, p.slab, 176); int ox = -1, oy = 0; const int n = c.sparkN, N = Detection::SPARK_N;
    auto Y = [&](int v) { v = v < -100 ? -100 : v > -40 ? -40 : v; return y + h - 3 - (v + 100) * (h - 14 * z) / 60; };
    for (int i = 0; i < n; i++) {
        const int gx = x + w - 5 - (n - 1 - i) * (w - 10) / (N - 1), gy = Y(c.spark[i]);
        if (ox >= 0) for (int a = ox; a <= gx; a++) { const int b = oy + (gy - oy) * (a - ox) / (gx > ox ? gx - ox : 1); t.drawFastVLine(a, b, y + h - b, under); t.fillRect(a, b - 1, 1, 1 + z, p.y); }
        ox = gx; oy = gy;
    }
    if (ox >= 0) t.fillCircle(ox, oy, ((now / 500) & 1) ? 3 : 2, p.a);
    tx(t, x + 3, y + 3, "LAST MINUTE", p.dim, z);
}
// SURE, LIKELY or MAYBE as three dots, and why.
void sure(TFT_eSPI& t, const AlertSkin::Card& c, int x, int y, int maxW, int z, const Pal& p) {
    for (int k = 0; k < 3; k++) t.fillCircle(x + (3 + k * 9) * z, y + 3 * z, 3 * z - (z > 1), k <= c.confLevel ? p.ok : p.dim);
    tx(t, x + 30 * z, y, c.match, p.a, z, maxW - 30 * z);
}
// Met before, or come along with you: whichever is worth saying.
const char* seen(const Detection& d, char* b, size_t n) {
    const uint8_t days = Regulars::daysFor(d.mac);
    if (Trail::following(d)) snprintf(b, n, "WITH YOU AT %u STOPS", (unsigned)d.stops);
    else if (days > 1)       snprintf(b, n, "SEEN ON %u DAYS", (unsigned)days);
    else if (days == 1)      snprintf(b, n, "FIRST TIME SEEN");
    else b[0] = 0;
    return b;
}
void button(TFT_eSPI& t, PoliceCard::Button id, const char* s, const Pal& p) {
    int x, y, w, h; if (!PoliceCard::rect(id, t.width(), t.height(), x, y, w, h)) return;
    const bool main = id == PoliceCard::GOT_IT; const int cap = std::min(h * (h < 26 ? 62 : 46) / 100, 34);
    t.fillRect(x, y, w, h, main ? p.a : p.bg); t.drawRect(x, y, w, h, p.a);
    big(t, x + w / 2, y + (h - CardText::bigH(s, cap, w - 8)) / 2, s, cap, w - 8, main ? INK : p.a, 1);
    Theme::hotButton(x, y, w, h, s);
}

// Three cuts: across (320x240 and its multiples), upright (240x320), and the
// small one for everything with less room than either.
enum class Cut : uint8_t { WIDE, TALL, MINI };
Cut cutOf(int w, int h) { return w > h ? (w >= 300 && h >= 220 ? Cut::WIDE : Cut::MINI) : w >= 220 && h >= 300 ? Cut::TALL : Cut::MINI; }

// ---- the ones being kept --------------------------------------------------------
struct Track { uint8_t mac[6]; DetectionType type; uint32_t since, last; int8_t rssi; };
constexpr uint8_t TRACKS = 4;
Track s_tr[TRACKS]; uint8_t s_n = 0;                    // newest first
Track s_gone; uint32_t s_goneAt = 0, s_goneShown = 0, s_stripAt = 0, s_stripDrawn = 0;
int   s_sx = 0, s_sy = 0, s_sw = 0, s_sh = 0;
// One line of it: lights at both ends trading places, and between them the word
// POLICE, what it is and how near.
void band(TFT_eSPI& t, int x, int y, int w, int h, uint32_t q, DetectionType ty, int rssi, uint8_t n, int z, const Pal& p) {
    const int e = w * 17 / 100; char b[40];
    t.fillRect(x, y, w, h, p.bg);
    for (int k = 0; k < 2; k++) {
        const uint16_t c = lamp(!k, q, p); const int a = k ? x + w - e : x;
        t.fillRect(a, y, e, h, c); for (int i = 1; i < 3; i++) t.drawFastVLine(a + e * i / 3, y, h, INK);
        t.drawFastHLine(a, y, e, Theme::blend(c, WHITE, 140));
    }
    t.drawFastHLine(x, y + h, w, INK);
    const int m = x + w / 2, in = w - 2 * e - 8;
    if (n > 1) snprintf(b, sizeof b, "%s +%u, %s", Plain::shortName(ty), (unsigned)(n - 1), Plain::rangeWord(rssi));
    else       snprintf(b, sizeof b, "%s, %s", Plain::shortName(ty), Plain::rangeWord(rssi));
    if (tw(b, z) > in) { if (char* c = strchr(b, ',')) *c = 0; }      // a narrow one: what it is, whole
    if (h < 20 * z) {                              // NEWSROOM and SERIOUS MODE: one line, what is under it needs the room
        char l[52]; snprintf(l, sizeof l, "POLICE: %s", b); const char* s = tw(l, z) <= in ? l : b;
        tx(t, m - std::min(in, tw(s, z)) / 2, y + (h - 7 * z) / 2, s, p.y, z, in);
        return;
    }
    big(t, m, y + 3 * z, n > 1 ? "POLICE GEAR" : "POLICE", 10 * z, in, p.a, 1);
    tx(t, m - std::min(in, tw(b, z)) / 2, y + 16 * z, b, p.y, z, in);
}
void drop(uint8_t i) { for (; i + 1 < s_n; i++) s_tr[i] = s_tr[i + 1]; s_n--; }
void spell(uint32_t ms, char* b, size_t n) {
    const uint32_t m = ms / 60000u;
    if (!m) snprintf(b, n, "%u SECONDS", (unsigned)(ms / 1000 < 2 ? 2 : ms / 1000)); else if (m < 120) snprintf(b, n, m == 1 ? "1 MINUTE" : "%u MINUTES", (unsigned)m); else snprintf(b, n, "%u HOURS", (unsigned)(m / 60));
}
}  // namespace

namespace PoliceCard {
bool is(const Detection& d) {
    switch (d.type) {
        case DetectionType::AXON: case DetectionType::FLOCK: case DetectionType::ALPR: case DetectionType::RAVEN: return MustHear::rank(d.type, d.conf) == 2;
        default: return false;
    }
}

bool rect(Button b, int w, int h, int& x, int& y, int& bw, int& bh) {
    const Cut c = cutOf(w, h);
    if (c == Cut::MINI) {
        if (b == GOT_IT) { bh = std::max(20, h * 17 / 100); bw = w - 8; x = 4; y = h - bh - 3; return true; }
        if (b == QUEUE)  { bw = 46; bh = 12; x = w - bw - 3; y = std::max(9, h * 12 / 100) + 2; return true; }
        return false;
    }
    const bool wide = c == Cut::WIDE; const int dw = wide ? 320 : 240, dh = wide ? 240 : 320;
    auto put = [&](int X, int Y, int WW, int HH) { x = X * w / dw; y = Y * h / dh; bw = (X + WW) * w / dw - x; bh = (Y + HH) * h / dh - y; return true; };
    switch (b) {
        case GOT_IT: case HUNT: case SNOOZE: return wide ? put(10 + b * 102, 204, 96, 31) : put(6 + b * 77, 266, 73, 48);
        case MEANS:  return wide ? put(10, 160, 300, 28) : put(6, 186, 228, 42);
        case QUEUE:  return wide ? put(246, 190, 64, 13) : put(170, 236, 64, 18);
    }
    return false;
}

// The first two and a half seconds: the whole screen, down to the buttons.
static void opening(TFT_eSPI& t, const AlertSkin::Card& c, uint32_t q, int h, const Pal& p) {
    const int w = t.width(), m = w / 2, a = h * 34 / 100, b = h * 15 / 100, s = h * 27 / 100;
    t.fillRect(0, 0, m, h, lamp(true, q, p)); t.fillRect(m, 0, w - m, h, lamp(false, q, p));
    const int o = std::max(1, h / 90), y1 = h * 9 / 100;
    const int n = big(t, m, y1, "POLICE", a, w - 24, WHITE, 1, o);
    big(t, m, y1 + n + h * 6 / 100, "GEAR NEARBY", b, w - 24, WHITE, 1, o);
    t.fillRect(0, h - s, w, s, INK);
    big(t, m, h - s + s * 14 / 100, c.typeLabel, s * 42 / 100, w - 12, p.y, 1);
    big(t, m, h - s + s * 66 / 100, c.range, s * 24 / 100, w - 12, p.ser ? p.a : WHITE, 1);
}

void draw(TFT_eSPI& t, uint32_t now, const Info& in) {
    const Detection& d = *in.d; const AlertSkin::Card& c = *in.c; const Pal p = pal(); const Gear& g = gear(d.type);
    const int w = t.width(), h = t.height(); const uint32_t q = now - in.cardAt, lit = in.live ? q : STILL; const Cut cut = cutOf(w, h);
    const bool wide = cut == Cut::WIDE; char b[48];
    t.fillRect(0, 0, w, h, p.bg);
    if (cut == Cut::MINI) {
        const int lb = std::max(9, h * 12 / 100); int bx, by, bw, bh; rect(GOT_IT, w, h, bx, by, bw, bh);
        lightBar(t, 0, 0, w, lb, lit, p); rails(t, lb, by - lb - 2, 3, lit, p);
        const int top = lb + 4, room = by - top - 3;
        int tx0 = 4, tw0 = w - 8, y = top;
        if (w * 10 > h * 12) { const int a = std::min(room, w * 34 / 100); picture(t, d, 4, top, a, room, q, now, 1, p); tx0 = a + 10; tw0 = w - tx0 - 4; }
        else { const int a = room * 42 / 100; picture(t, d, 4, top, w - 8, a, q, now, 1, p); y += a + 5; }
        const int left = by - 3 - y, mid = tx0 + tw0 / 2, skip = c.queue && tx0 > 10 ? 12 : 0;
        y += skip; const int nh = big(t, mid, y, c.typeShort, std::min(30, (left - skip) * 30 / 100), tw0, p.a, 1);
        const int rh = big(t, mid, y + nh + 5, c.range, std::min(52, (left - skip) * 42 / 100), tw0, p.y, 1);
        const char* tr = in.live ? c.trend : "GONE NOW";
        if (y + nh + rh + 16 < by) tx(t, mid - tw(tr, 1) / 2, y + nh + rh + 9, tr, p.a, 1, tw0);
    } else {
        const int dw = wide ? 320 : 240, dh = wide ? 240 : 320, z = std::max(1, std::min(w * 10 / dw, h * 10 / dh) / 14 + (std::min(w * 10 / dw, h * 10 / dh) >= 14 ? 1 : 0));
        auto X = [&](int v) { return v * w / dw; }; auto Y = [&](int v) { return v * h / dh; };
        const int ts = std::min(2, z);
        lightBar(t, 0, 0, w, Y(35), lit, p); rails(t, Y(35), Y(wide ? 201 : 263) - Y(35), X(4), lit, p);
        big(t, w / 2, Y(6), in.live ? "POLICE GEAR NEARBY" : "POLICE GEAR, EARLIER", Y(22), w - X(16), WHITE, 1, std::max(1, Y(2)));
        uint32_t up = q; for (uint8_t i = 0; i < s_n; i++) if (s_tr[i].type == d.type && !memcmp(s_tr[i].mac, d.mac, 6)) up = now - s_tr[i].since;
        up /= 1000; if (up < 60) snprintf(b, sizeof b, "%u SEC", (unsigned)up); else if (up < 6000) snprintf(b, sizeof b, "%u MIN", (unsigned)(up / 60)); else snprintf(b, sizeof b, "%u HR", (unsigned)(up / 3600));
        if (!in.live) snprintf(b, sizeof b, "GONE");
        const int tr = Trail::trend(d); char sl[28]; seen(d, sl, sizeof sl); int bx, by, bw, bh;
        const char* trend = in.live ? Plain::trendWord(tr, false) : "GONE NOW";
        if (wide) {
            picture(t, d, X(10), Y(41), X(74), Y(72), q, now, ts, p);
            big(t, X(94), Y(43), c.typeLabel, Y(19), X(162), p.a);
            t.fillRect(X(264), Y(41), X(46), Y(18), p.slab); big(t, X(306), Y(44), b, Y(12), X(38), p.y, 2);
            big(t, X(94), Y(69), c.range, Y(29), X(138), p.y);
            bars(t, X(246), Y(72), d.rssi, 2 * ts, p);
            sure(t, c, X(94), Y(105), X(216), ts, p);
            graph(t, c, X(10), Y(117), X(172), Y(39), now, ts, p);
            big(t, X(190), Y(120), trend, Y(15), X(120), p.a);
            tx(t, X(190), Y(144), sl, p.y, ts, X(120));
        } else {
            picture(t, d, X(6), Y(42), X(78), Y(76), q, now, ts, p);
            big(t, X(92), Y(45), c.typeShort, Y(19), X(142), p.a);
            big(t, X(92), Y(71), c.range, Y(26), X(142), p.y);
            bars(t, X(92), Y(104), d.rssi, ts, p); tx(t, X(92) + 26 * ts, Y(107), in.live ? Plain::trendWord(tr, tw("GETTING FARTHER", ts) > X(110)) : trend, p.a, ts, X(110));
            sure(t, c, X(6), Y(124), X(228), ts, p);
            graph(t, c, X(6), Y(136), X(170), Y(45), now, ts, p);
            t.fillRect(X(180), Y(136), X(54), Y(45), p.slab); tx(t, X(207) - tw("FOR", ts) / 2, Y(141), "FOR", p.dim, ts); big(t, X(207), Y(155), b, Y(17), X(46), p.y, 1);
            tx(t, X(6), Y(240), sl, p.y, ts, X(156));
        }
        rect(MEANS, w, h, bx, by, bw, bh); t.fillRect(bx, by, bw, bh, p.slab);
        const char* means = in.live ? g.means : "It has gone quiet, or left.";
        const int mz = bh >= 36 && tw(means, 2) <= bw - 10 && tw(g.look, 2) + tw("INFO", 2) + 18 <= bw ? 2 : 1;
        tx(t, bx + 6, by + bh / 4 - 4 * mz + 1, means, p.a, mz, bw - 10);
        tx(t, bx + 6, by + bh * 3 / 4 - 4 * mz - 1, g.look, p.y, mz, bw - 12 - tw("INFO", mz) - 6);
        tx(t, bx + bw - 5 - tw("INFO", mz), by + bh * 3 / 4 - 4 * mz - 1, "INFO", p.dim, mz);
        if (c.picking) { rect(GOT_IT, w, h, bx, by, bw, bh); const int y = Y(wide ? 116 : 134); t.fillRect(0, y, w, by - 1 - y, INK); }
    }
    if (in.live && !in.byHand && q < OPENING_MS && !c.picking) { int x, y, bw, bh; rect(GOT_IT, w, h, x, y, bw, bh); opening(t, c, q, y - 4, p); }
    button(t, GOT_IT, "GOT IT", p); button(t, HUNT, "HUNT", p); button(t, SNOOZE, "SNOOZE", p);
    int x, y, bw, bh;
    if (c.queue && rect(QUEUE, w, h, x, y, bw, bh)) { t.fillRect(x, y, bw, bh, p.y); snprintf(b, sizeof b, "SKIP +%u", (unsigned)c.queue); tx(t, x + (bw - tw(b, 1)) / 2, y + (bh - 7) / 2, b, INK, 1); }
    if (q < 320 && (in.byHand || !in.live)) { const float k = q / 320.0f, e = 1 - (1 - k) * (1 - k); const int at = (int)(h * e); t.fillRect(0, at, w, h - at, INK); lightBar(t, 0, at > 6 ? at - 6 : 0, w, 6, lit, p); }
}

void note(const Detection& d, uint32_t now) {
    if (!is(d) || d.restored || !d.active) return;
    Track e; memcpy(e.mac, d.mac, 6); e.type = d.type; e.since = now; e.last = now; e.rssi = d.rssi;
    for (uint8_t i = 0; i < s_n; i++) if (s_tr[i].type == d.type && !memcmp(s_tr[i].mac, d.mac, 6)) { e.since = s_tr[i].since; drop(i); break; }
    if (s_n == TRACKS) s_n--;
    for (uint8_t i = s_n; i > 0; i--) s_tr[i] = s_tr[i - 1];
    s_tr[0] = e; s_n++;
}
void track(const DetectionEngine& eng, uint32_t now) {
    if (s_goneAt && (now - s_goneAt > 120000u || (s_goneShown && now - s_goneShown > 5000u))) s_goneAt = 0;
    for (uint8_t i = 0; i < s_n; ) {
        Track& e = s_tr[i]; const Detection* d = nullptr;
        for (uint8_t k = 0; k < eng.logCount() && !d; k++) { const Detection* r = eng.logAt(k); if (r && r->type == e.type && !memcmp(r->mac, e.mac, 6)) d = r; }
        if (d && d->active && !d->restored) {
            if (IgnoreList::silenced(e.mac)) { drop(i); continue; }
            e.rssi = d->rssi; e.last = d->lastSeen; i++; continue;
        }
        if (!IgnoreList::silenced(e.mac)) { s_gone = e; s_goneAt = now ? now : 1; s_goneShown = 0; }
        drop(i);
    }
}
void forget() { s_n = 0; s_goneAt = 0; }
bool stripUp() { return s_n || s_goneAt; }
bool near() { return s_n != 0; }
void strip(TFT_eSPI& t, uint32_t now, bool whole) {
    if (!s_n && !s_goneAt) { s_sw = 0; return; }
    const Pal p = pal(); const int w = t.width(), z = Theme::large() ? 2 : 1, m = whole ? 0 : 30 * z;
    if (now - s_stripDrawn > 700) s_stripAt = now;      // it slides down each time it comes back
    s_stripDrawn = now;
    const int in = now - s_stripAt < 240 ? (int)(now - s_stripAt) : 240; char b[40], sp[16];
    s_sx = m; s_sw = w - 2 * m;
    if (s_goneAt) {
        if (!s_goneShown) s_goneShown = now ? now : 1;
        s_sh = 24 * z; s_sy = -s_sh + s_sh * in / 240;
        const uint16_t g = p.ser ? INK : C(0, 36, 0);
        t.fillRect(s_sx, s_sy, s_sw, s_sh, g); t.drawFastHLine(s_sx, s_sy + s_sh - 1, s_sw, p.ok);
        tx(t, s_sx + 5, s_sy + 3 * z, "SIGNAL GONE", p.ok, z, s_sw - 8);
        const char* nm = Plain::shortName(s_gone.type); spell(s_gone.last - s_gone.since > 0x7FFFFFFFu ? 0 : s_gone.last - s_gone.since, sp, sizeof sp);
        snprintf(b, sizeof b, "%s, HERE FOR %s", nm, sp); if (tw(b, z) > s_sw - 8) snprintf(b, sizeof b, "HERE %s", sp);
        tx(t, s_sx + 5, s_sy + 13 * z, b, p.a, z, s_sw - 8);
        s_sw = 0;                                       // nothing to open: taps go through
        return;
    }
    s_sh = (whole || p.ser ? 17 : 25) * z; s_sy = -s_sh + s_sh * in / 240;
    band(t, s_sx, s_sy, s_sw, s_sh, now - s_stripAt, s_tr[0].type, s_tr[0].rssi, s_n, z, p);
}
void sides(TFT_eSPI& t, uint32_t now) { rails(t, 0, t.height(), Theme::large() ? 10 : 6, now, pal()); }
void over(TFT_eSPI& t, uint32_t now, const Detection& d) {
    const int z = Theme::large() ? 2 : 1;
    band(t, 0, 0, t.width(), 25 * z, now, d.type, d.rssi, 1, z, pal());
}
const uint8_t* stripHit(int x, int y, DetectionType& type) {
    if (millis() - s_stripDrawn > 700 || !s_sw || !s_n || x < s_sx || x >= s_sx + s_sw || y > s_sy + s_sh + 5) return nullptr;
    type = s_tr[0].type; return s_tr[0].mac;
}
}  // namespace PoliceCard
