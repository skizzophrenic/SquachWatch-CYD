// SquachWatch-CYD — HUNT MODE screen implementation
#include "ui_hunt.h"
#include "ui_notice.h"
#include "plain_words.h"
#include "serious.h"
#if defined(CORES3)
#include "cores3_board.h"
#endif
#include "theme.h"
#include "privacy.h"
#include "settings.h"
#include "sound.h"
#include "squachy.h"
#include "tag_ring.h"
#include <Arduino.h>
#include <stdlib.h>

// -100..-30 dBm covers "barely there" to "right next to it" for both
// BLE and WiFi -- same clamp range ui_watchalert.cpp's sparkline uses,
// so a reading means the same thing on both screens.
static const int RSSI_LO = -100, RSSI_HI = -30;

typedef HuntMeter::State MState;
typedef HuntMeter::Trend MTrend;

static uint32_t s_enterMs = 0, s_lastDrawMs = 0, s_saidAt = 0;
static float    s_shown = RSSI_LO;          // where the pointer is, on its way to the level
static uint32_t s_beatAt = 0, s_heardBeat = 0;   // the edge's glow: the last beat, and the last from a real tick
static uint8_t  s_zone = 0;                 // 0 FAR OFF .. 3 RIGHT HERE
static uint32_t s_caughtAt = 0;
static bool     s_cardDue = false;          // this catch has not had its card yet
static struct { uint32_t secs, best; int8_t from, to; uint8_t turns; bool record; } s_card = {};
static bool     s_caught = false, s_everHot = false, s_stalledFired = false;
static MState   s_wasState = MState::WAITING;
static MTrend   s_wasTrend = MTrend::NONE;
static const uint32_t STALLED_MS = 60000;
static const uint32_t SAY_GAP_MS = 6000;    // warmer, colder, warmer: he gets a breath between
// Nobody touches the board while walking with it. The screen stays lit for
// as long as there is something to follow, and five minutes after.
static const uint32_t HOLD_MS = 300000;
// The tick may go nine times a second; a whole screen edge must not. Well
// under three flashes a second, for people whom faster ones make ill.
static const uint32_t BEAT_MIN_MS = 400;
static const uint32_t CARD_AFTER_MS = 2500;     // CAUGHT! first, then the card

bool uiHuntHasTick() {
#if SQW_SPEAKER || defined(TWATCH_S3)
    return true;
#elif !defined(ESP32)
    static const bool on = getenv("SQUACHSIM_SPEAKER") != nullptr;
    return on;
#else
    return false;
#endif
}

// What the screen is showing, as last drawn: the buttons mean what they say.
enum class View : uint8_t { GAUGE, ASK, CARD };
static View     s_view = View::GAUGE;
static bool     s_turning = false, s_canRing = false;
static uint32_t s_viewAt = 0;
static bool      s_offer = false;                 // a serious catch waits for OPEN
static Detection s_offered{};
void uiHuntSetOffer(const Detection* d) { s_offer = d != nullptr; if (d) s_offered = *d; }
static void show(View v, uint32_t now) { if (v != s_view) { s_view = v; s_viewAt = now; Squachy::standHere(); } }

static_assert(HuntSweep::MAX_MS < HOLD_MS, "the screen must not sleep in the middle of a turn");

// The switch for the tick is a little speaker in the title row, left of
// where a finger aimed at the corner icons lands. The smallest screens have
// no such row, and put it in the bar.
static int tickRight(int w) {
    const int icons = Theme::titleBarRightIconsX(w);
    return icons < w - Theme::TITLE_ICON_W ? icons - 18 : w - 55;
}
// The shared bar is 30 rows on every tall panel: a sliver on a 720-row one.
static bool huge(int w, int h) { return w >= 700 && h >= 700; }
static Theme::ButtonBarGeom huntBar(int w, int h) {
    Theme::ButtonBarGeom g = Theme::computeButtonBar(w, h);
    if (huge(w, h)) { g.h = 72; g.y = h - g.h - 16; }
    return g;
}
uint8_t uiHuntButtons(int w, int h, HuntBtn out[5]) {
    HuntAct a[4]; uint8_t n = 0;
    const bool tick = uiHuntHasTick(), tiny = Theme::compact();
    if (Settings::serious()) {
        const bool ask = s_view == View::ASK;
        a[n++] = ask ? HuntAct::NO : HuntAct::BACK;
        if (s_offer && !ask) a[n++] = HuntAct::OPEN;
        else if (tick && !ask) a[n++] = HuntAct::TICK;
        a[n++] = ask ? HuntAct::YES : HuntAct::STOP;
        const Theme::ButtonBarGeom g = huntBar(w, h);
        const int bw = (w - 4 * (n + 1)) / n;
        for (uint8_t i = 0; i < n; i++) out[i] = { a[i], (int16_t)(4 + i * (bw + 4)), (int16_t)g.y, (int16_t)bw, (int16_t)g.h };
        return n;
    }
    if (s_view == View::ASK)       { a[n++] = HuntAct::NO; a[n++] = HuntAct::YES; }
    else if (s_view == View::CARD) { if (s_canRing) a[n++] = HuntAct::RING; a[n++] = HuntAct::AGAIN; a[n++] = HuntAct::DONE; }
    else {
        a[n++] = HuntAct::BACK;
        if (tick && tiny) a[n++] = HuntAct::TICK;
        a[n++] = s_offer ? HuntAct::OPEN : HuntAct::TURN;
        a[n++] = HuntAct::STOP;
    }
    const Theme::ButtonBarGeom g = huntBar(w, h);
    const int gap = huge(w, h) ? 18 : n > 3 ? 4 : 8, bw = (w - gap * (n + 1)) / n;
    for (uint8_t i = 0; i < n; i++)
        out[i] = { a[i], (int16_t)(gap + i * (bw + gap)), (int16_t)g.y, (int16_t)bw, (int16_t)g.h };
    if (tick && !tiny && s_view == View::GAUGE) out[n++] = { HuntAct::TICK, (int16_t)(tickRight(w) - 44), 0, 44, 40 };
    return n;
}
HuntAct uiHuntHit(int x, int y, int w, int h) {
    if (s_view != View::GAUGE && millis() - s_viewAt < 400) return HuntAct::NONE;   // it came up under the finger
    HuntBtn b[5];
    const uint8_t n = uiHuntButtons(w, h, b);
    for (uint8_t i = 0; i < n; i++)
        if (x >= b[i].x && x <= b[i].x + b[i].w && y >= b[i].y && y <= b[i].y + b[i].h) return b[i].act;
    return HuntAct::NONE;
}
bool uiHuntHitBack(int x, int y, int w, int h) {
    const HuntAct a = uiHuntHit(x, y, w, h);
    return a == HuntAct::BACK || a == HuntAct::NO || a == HuntAct::AGAIN;
}

bool uiHuntCaught() { return s_caught; }

bool uiHuntHolds(uint32_t now, const DetectionEngine& eng) {
    const HuntMeter& m = eng.huntMeter();
    if (eng.huntKind() == DetectionEngine::WatchKind::NONE) return false;
    return m.state(now) == MState::WAITING ? now - s_enterMs < HOLD_MS : m.quietMs(now) < HOLD_MS;
}

// A click counter: about one a second and a half at the edge of hearing it,
// nine a second at arm's length, and higher as they quicken.
bool uiHuntTickRate(uint32_t now, const DetectionEngine& eng, uint16_t& everyMs, uint16_t& hz) {
    const HuntMeter& m = eng.huntMeter();
    if (eng.huntSwapOffered() || m.state(now) != MState::LIVE) return false;
    float u = (m.level() + 95) / 50.0f;
    if (u < 0) u = 0;
    if (u > 1) u = 1;
    everyMs = (uint16_t)(1400.0f * powf(110.0f / 1400.0f, u));
    hz      = (uint16_t)(600 + 900 * u);
    return true;
}

void uiHuntBeat(uint32_t now) { s_heardBeat = now; if (now - s_beatAt >= BEAT_MIN_MS) s_beatAt = now; }

void uiHuntInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    s_enterMs      = millis();
    s_lastDrawMs   = 0;
    s_saidAt       = s_enterMs;
    s_shown        = RSSI_LO;
    s_caught       = s_everHot = s_stalledFired = false;
    s_cardDue      = false;
    s_view         = View::GAUGE;
    s_turning      = false;
    s_zone         = 0;
    s_wasState     = MState::WAITING;
    s_wasTrend     = MTrend::NONE;
    Squachy::huntReaction(Squachy::HuntMoment::STARTED);
}

void uiHuntCardDone() { s_cardDue = false; show(View::GAUGE, millis()); }

// What he has to say about it, once per change and never twice in a breath.
static void react(uint32_t now, const HuntMeter& m) {
    using Squachy::HuntMoment;
    const MState st = m.state(now);
    const bool caught = m.caught();
    if (caught && !s_caught) {
        Squachy::huntReaction(HuntMoment::HOT);
        s_everHot = true; s_saidAt = s_caughtAt = now; s_cardDue = true;
    }
    s_caught = caught;
    if (st != s_wasState) {
        if (st == MState::LIVE && s_wasState == MState::WAITING) { Squachy::huntReaction(HuntMoment::FIRST_SIGNAL); s_saidAt = now; }
        if (st == MState::LOST) { Squachy::huntReaction(HuntMoment::LOST); s_saidAt = now; }
        s_wasState = st;
    }
    const MTrend tr = m.trend();
    if (!caught && !m.turning() && tr != s_wasTrend && now - s_saidAt >= SAY_GAP_MS) {
        if (tr == MTrend::WARMER)      { Squachy::huntReaction(HuntMoment::WARMER); s_saidAt = now; }
        else if (tr == MTrend::COLDER) { Squachy::huntReaction(HuntMoment::COLDER); s_saidAt = now; }
        s_wasTrend = tr;
    }
    // A hunt that has dragged on without a catch gets one impatient nudge.
    if (!s_everHot && !s_stalledFired && now - s_enterMs >= STALLED_MS) {
        s_stalledFired = true; s_saidAt = now;
        Squachy::huntReaction(HuntMoment::STALLED);
    }
}

static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static float fracOf(float dbm) {
    const float f = (dbm - RSSI_LO) / (float)(RSSI_HI - RSSI_LO);
    return f < 0 ? 0 : f > 1 ? 1 : f;
}
static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3); }
// Hot and cold as the game has them: ice blue far off, through white and
// yellow, to red in your hand. The same in every theme, or it means nothing.
static uint16_t heat(float f) {
    static const struct { uint8_t at; uint16_t c; } R[] = {
        { 0, rgb(40, 84, 255) }, { 30, rgb(20, 190, 255) }, { 45, rgb(225, 240, 255) },
        { 58, rgb(255, 214, 60) }, { 72, rgb(255, 120, 0) }, { 100, rgb(255, 24, 40) } };
    const float p = f * 100;
    for (uint8_t i = 1; i < sizeof R / sizeof R[0]; i++)
        if (p <= R[i].at) return Theme::blend(R[i - 1].c, R[i].c, (uint16_t)((p - R[i - 1].at) * 256 / (R[i].at - R[i - 1].at)));
    return R[5].c;
}
static const uint16_t WARM = rgb(255, 120, 0), COLD = rgb(20, 190, 255);
static uint16_t dim(uint16_t c, uint16_t k) { return Theme::blend(Theme::BG, c, k); }

// Rough words for how close. A tag deep in a bag reads as further than it is.
static const char* const ZONE[4] = { "FAR OFF", "NEARBY", "CLOSE", "RIGHT HERE" };
static void findZone(const HuntMeter& m) {
    static const uint8_t UNDER[3] = { 29, 14, 2 };        // dB under a catch
    const int at = m.wifi() ? HuntMeter::CAUGHT_WIFI : HuntMeter::CAUGHT_BLE, v = m.level();
    uint8_t z = 0;
    for (uint8_t i = 0; i < 3; i++) if (v >= at - UNDER[i] + (s_zone > i ? -1 : 1)) z = i + 1;   // a little give at each edge
    s_zone = z;
}
static void ago(char* out, size_t n, const char* before, uint32_t ms, const char* after) {
    const uint32_t s = ms / 1000;
    if (s < 100) snprintf(out, n, "%s%us%s", before, (unsigned)s, after);
    else         snprintf(out, n, "%s%um%s", before, (unsigned)((s + 30) / 60), after);
}

// Running text: the body font, doubled on the 720-row panels.
static void textOn(TFT_eSPI& t) {
    Theme::bodyFontOn(t);
    if (imin(t.width(), t.height()) >= 700) t.setTextSize(2);
}
static void textOff(TFT_eSPI& t) { t.setTextSize(1); Theme::bodyFontOff(t); }

// One line in the block font, centred, as big as fits.
static void fitLine(TFT_eSPI& t, const char* s, int cx, int y, int maxW, int size, uint16_t c) {
    t.setTextFont(1);
    for (t.setTextSize(size); size > 1 && t.textWidth(s) > maxW; ) t.setTextSize(--size);
    t.setTextColor(c);
    t.setCursor(cx - t.textWidth(s) / 2, y);
    t.print(s);
    t.setTextSize(1);
}
// ...or from the left, at the size given.
static void leftLine(TFT_eSPI& t, const char* s, int x, int y, int size, uint16_t c) {
    t.setTextFont(1); t.setTextSize(size); t.setTextColor(c); t.setCursor(x, y); t.print(s); t.setTextSize(1);
}

// The arc: a row of lamps, cold round to hot, lit as far as the level. Not a
// compass -- there is no heading in it, only strength. A white pointer inside
// it glides to the level, and a mark outside shows the best of the last minute.
static void drawArc(TFT_eSPI& t, int cx, int cy, int r, int thick, float frac, float best, bool live, bool blink) {
    static const uint8_t N = 24;
    const float step = PI / N, pad = step * 0.12f;
    for (uint8_t i = 0; i < N; i++) {
        const float a = i * step + pad, b = (i + 1) * step - pad, mid = (i + 0.5f) / N;
        uint16_t c = live ? heat(mid) : Theme::W95_SHADOW;
        if (!(live && frac > (float)i / N)) c = dim(c, 56);
        else if (blink) c = Theme::WHITE;
        const float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
        const int ri = r - thick;
        const int x0 = cx - (int)(r * ca),  y0 = cy - (int)(r * sa),  x1 = cx - (int)(r * cb),  y1 = cy - (int)(r * sb);
        const int x2 = cx - (int)(ri * ca), y2 = cy - (int)(ri * sa), x3 = cx - (int)(ri * cb), y3 = cy - (int)(ri * sb);
        t.fillTriangle(x0, y0, x1, y1, x2, y2, c);
        t.fillTriangle(x1, y1, x2, y2, x3, y3, c);
    }
    auto wedge = [&](float f, int tip, int base, float half, uint16_t c) {
        const float a = PI * f;
        t.fillTriangle(cx - (int)(tip * cosf(a)),         cy - (int)(tip * sinf(a)),
                       cx - (int)(base * cosf(a - half)), cy - (int)(base * sinf(a - half)),
                       cx - (int)(base * cosf(a + half)), cy - (int)(base * sinf(a + half)), c);
    };
    if (live) wedge(frac, r - thick - 1, r - thick - 3 - r / 9, 0.055f, Theme::WHITE);
    if (best >= 0) wedge(best, r + 2, r + 4 + r / 16, 0.035f, Theme::CYAN);
}

// The last minute as footprints, newest on the right, higher where it was
// louder, and a flag at the best of it: how long ago you stood there. A second
// it was not heard is a dot along the bottom.
static void drawTrail(TFT_eSPI& t, int x, int y, int w, int h, const HuntMeter& m, uint32_t now) {
    const int tz = h > 100 ? 4 : Theme::large() ? 2 : 1, cs = h > 100 ? 2 : 1, cap = h < 34 ? 0 : 8 * cs + 5, foot = tz + 1;
    t.fillRect(x, y, w, h, dim(Theme::PURPLE, 20));
    t.drawRect(x, y, w, h, Theme::PURPLE);
    const int ih = h - 10 - cap, n = m.histCount(), bi = m.bestIdx();
    auto px = [&](int i) { return x + 5 + (HuntMeter::HIST - n + i) * (w - 14) / (HuntMeter::HIST - 1); };
    auto py = [&](int8_t v) { return y + h - 5 - (int)(fracOf(v) * ih); };
    for (int i = 0; i < n; i++) {
        const int8_t v = m.histAt(i);
        if (!v) { if (i & 1) t.fillRect(px(i), y + h - 4, 2, 1, Theme::W95_SHADOW); continue; }
        t.fillRect(px(i), py(v) + (i & 1 ? -foot : foot - 1), foot + 1, foot, heat(fracOf(v)));
    }
    if (n && m.histAt(n - 1) && now % 800 < 500) t.fillCircle(px(n - 1) + 1, py(m.histAt(n - 1)), tz + 1, Theme::WHITE);
    if (bi >= 0) {
        const int fh = (cap ? 7 : 5) * tz, a = px(bi);
        int b = py(m.histAt(bi)) - foot - 1;
        if (b < y + cap + fh + 1) b = y + cap + fh + 1;     // under the words
        const int d = a + 6 * tz > x + w - 2 ? -1 : 1;      // at the right edge it flies the other way
        t.fillRect(a, b - fh, 1, fh, Theme::WHITE);
        t.fillTriangle(a + d, b - fh, a + d, b - fh / 2, a + d * 5 * tz, b - fh * 3 / 4, Theme::CYAN);
    }
    if (!cap) return;
    leftLine(t, "YOUR TRAIL", x + 5, y + 4, cs, Theme::WHITE);
    if (bi < 0) return;
    char s[24];
    const uint32_t since = m.bestAgoMs(now);
    if (since < 2500) snprintf(s, sizeof s, "BEST: NOW");
    else              ago(s, sizeof s, "BEST ", since, " AGO");
    leftLine(t, s, x + w - 5 - (int)strlen(s) * 6 * cs, y + 4, cs, Theme::CYAN);
}

static const char* sideName(int a) {
    static const char* const N[8] = { "STRAIGHT AHEAD", "AHEAD, RIGHT", "TO YOUR RIGHT", "BEHIND, RIGHT",
                                      "BEHIND YOU", "BEHIND, LEFT", "TO YOUR LEFT", "AHEAD, LEFT" };
    return N[((a + 22) % 360) / 45];
}
// The turn: a clock face that fills as you go round, one slice for each way
// you faced, longer where it was louder. Then an arrow, or the reason there
// is none.
static void drawTurn(TFT_eSPI& t, int cx, int cy, int r, int tx, int ty, int tw, const HuntMeter& m, uint32_t now) {
    const HuntSweep& sw = m.sweep();
    const HuntSweep::Result res = m.turnResult(now);
    const bool found = res == HuntSweep::Result::FOUND;
    int lo = 0, hi = -127;
    for (uint8_t i = 0; i < HuntSweep::BINS; i++) if (const int v = sw.bin(i)) { if (v < lo) lo = v; if (v > hi) hi = v; }
    int span = hi - lo; if (span < 6) span = 6;
    auto at = [&](float a, float q, int& X, int& Y) { X = cx + (int)(q * sinf(a)); Y = cy - (int)(q * cosf(a)); };
    const uint8_t lit = m.turning() ? (uint8_t)(sw.frac(now) * HuntSweep::BINS) : HuntSweep::BINS;
    int8_t held = 0;
    for (uint8_t i = 0; i < HuntSweep::BINS; i++) {
        // A tag that speaks every two seconds leaves slices with nothing in
        // them: those take the last one's length, dimmer.
        const int8_t own = i <= lit ? sw.bin(i) : 0;
        if (own) held = own;
        const int8_t v = i <= lit ? held : 0;
        const float k = v ? (float)(v - lo) / span : 0, a = i * 6.2831853f / HuntSweep::BINS, b = (i + 0.84f) * 6.2831853f / HuntSweep::BINS;
        const float r0 = r * 0.32f, r1 = v ? r * (0.55f + 0.45f * k) : r * 0.40f;
        const uint16_t c = v ? dim(heat(found ? k : fracOf(v)), own ? 256 : 120) : dim(Theme::W95_SHADOW, 90);
        int x0, y0, x1, y1, x2, y2, x3, y3;
        at(a, r0, x0, y0); at(a, r1, x1, y1); at(b, r1, x2, y2); at(b, r0, x3, y3);
        t.fillTriangle(x0, y0, x1, y1, x2, y2, c);
        t.fillTriangle(x0, y0, x2, y2, x3, y3, c);
    }
    char big[24] = ""; const char* small = "";
    uint16_t bc = Theme::CYAN;
    if (m.turning()) {
        const float a = sw.frac(now) * 6.2831853f;
        int X, Y; at(a, (float)r, X, Y);
        t.drawLine(cx, cy, X, Y, Theme::WHITE); t.drawLine(cx + 1, cy, X + 1, Y, Theme::WHITE);
        t.fillCircle(X, Y, r > 60 ? 4 : 2, Theme::WHITE);
        small = "Hold it to your chest. Turn right, once round, with the hand.";
    } else if (found) {
        const float a = sw.angle() / 57.29578f;
        int x0, y0, x1, y1, x2, y2, x3, y3;
        at(a, r * 0.98f, x0, y0); at(a + 2.5f, r * 0.34f, x1, y1); at(a + PI, r * 0.10f, x2, y2); at(a - 2.5f, r * 0.34f, x3, y3);
        t.fillTriangle(x0, y0, x1, y1, x2, y2, Theme::WHITE);
        t.fillTriangle(x0, y0, x3, y3, x2, y2, Theme::WHITE);
        snprintf(big, sizeof big, "%s", sideName(sw.angle()));
        small = "Top is where you started. Go now!";
    } else if (res == HuntSweep::Result::UNCLEAR) {
        snprintf(big, sizeof big, "NO CLEAR SIDE"); bc = Theme::AMBER;
        small = "Take a few steps and turn again, slower.";
    } else {
        snprintf(big, sizeof big, "TOO QUIET"); bc = Theme::AMBER;
        small = "Not heard enough to tell. Go back to your best spot first.";
    }
    char lines[5][48];
    textOn(t);
    t.setTextWrap(false);
    const uint8_t n = Theme::wrapText(t, small, tw, lines, 5);
    const int lh = t.fontHeight() + (Theme::compact() ? 1 : 3);
    const int bigSz = Theme::large() && (int)strlen(big) * 12 <= tw ? 2 : 1, bh = big[0] ? 8 * bigSz + 5 : 0;
    int y = ty - (n * lh + bh) / 2;
    if (big[0]) { leftLine(t, big, tx, y, bigSz, bc); y += bh; textOn(t); }
    t.setTextColor(Theme::WHITE);
    for (uint8_t i = 0; i < n; i++, y += lh) { t.setCursor(tx, y); t.print(lines[i]); }
    textOff(t);
}

// Snow where it is cold, embers where it is hot.
static void drawSpecks(TFT_eSPI& t, int x, int y, int w, int h, float f, uint32_t now) {
    const bool cold = f < 0.42f;
    if ((!cold && f < 0.68f) || w < 20 || h < 20) return;
    const int s = Theme::large() ? 3 : 2;
    for (uint8_t i = 0; i < 9; i++) {
        const float u = fmodf(i * 0.618f + (now % 100000) / 1000.0f * (cold ? 0.16f : 0.42f) * (1 + (i % 3) * 0.3f), 1.0f);
        const int px = x + (i * 97) % w + (int)(sinf(now / 500.0f + i) * 3), py = cold ? y + (int)(u * h) : y + h - (int)(u * h);
        t.fillRect(px, py, s, s, cold ? Theme::blend(Theme::CYAN, Theme::WHITE, 150) : Theme::blend(Theme::AMBER, Theme::RED, (uint16_t)(u * 256)));
    }
}

static void drawButtons(TFT_eSPI& t, int w, int h) {
    HuntBtn b[5];
    const uint8_t n = uiHuntButtons(w, h, b);
    for (uint8_t i = 0; i < n; i++) {
        const char* s = ""; bool on = false;
        switch (b[i].act) {
            case HuntAct::BACK:  s = !s_turning ? "BACK" : w < 200 ? "END" : "END TURN"; break;
            case HuntAct::TURN:  s = "TURN"; on = s_turning; break;
            case HuntAct::STOP:  s = "STOP"; break;
            case HuntAct::OPEN:  s = w < 200 ? "OPEN" : "OPEN CARD"; on = true; break;
            case HuntAct::RING:  s = w < 200 ? "RING" : "RING IT"; on = true; break;
            case HuntAct::AGAIN: s = "AGAIN"; break;
            case HuntAct::DONE:  s = "DONE"; break;
            case HuntAct::NO:    s = "NO"; break;
            case HuntAct::YES:   s = "YES"; break;
            case HuntAct::TICK:
                on = Settings::huntTick();
#if defined(TWATCH_S3)
                s = "BUZZ";
#else
                s = "CLICKS";       // not TICK: the Cardputer's keys are the first letters, and T is TURN
#endif
                break;
            default: break;
        }
        if (b[i].act != HuntAct::TICK || Theme::compact()) { Theme::drawButton(t, b[i].x, b[i].y, b[i].w, b[i].h, s, on, huge(w, h) ? 3 : 1); continue; }
        // The little speaker in the title row: waves when it is on, crossed
        // out when it is not.
        const int x = b[i].x + b[i].w / 2 - 7, y = 10;
        const uint16_t c = on ? Theme::GREEN : Theme::W95_SHADOW;
        t.fillRect(x, y - 2, 4, 5, c);
        t.fillTriangle(x + 3, y, x + 8, y - 5, x + 8, y + 5, c);
        if (on) { t.fillRect(x + 11, y - 3, 1, 7, c); t.fillRect(x + 14, y - 5, 1, 11, c); }
        else    { t.drawLine(x + 11, y - 2, x + 15, y + 2, c); t.drawLine(x + 11, y + 2, x + 15, y - 2, c); }
    }
}

static void cutTo(TFT_eSPI& t, char* s, int maxW) {
    for (size_t n = strlen(s); n > 4 && t.textWidth(s) > maxW; ) { s[--n] = 0; s[n - 1] = s[n - 2] = '.'; }
}

// Is this one of the trackers the board can ask to beep?
static bool ringable(const DetectionEngine& eng) {
    if (eng.huntKind() != DetectionEngine::WatchKind::BLE) return false;
    for (uint16_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i);
        if (d && memcmp(d->mac, eng.huntMac(), 6) == 0) return TagRing::canRing(d->type);
    }
    return false;
}

// BODY CAMERA NEARBY, over the foot of the screen.
static void drawOffer(TFT_eSPI& t, int bottom) {
    if (!s_offer || s_view != View::GAUGE) return;
    char head[32];
    snprintf(head, sizeof head, t.width() < 200 ? "%s" : "%s NEARBY", Plain::shortName(s_offered));
    Notice::panel(t, bottom, s_offered.type, head,
                  Theme::compact() ? "Your hunt keeps going." : "Your hunt keeps going. The card waits until you open it.",
                  Theme::colorFor(s_offered.type), nullptr);
}

static void huntTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();
    const Theme::ButtonBarGeom bar = huntBar(w, h);
    const HuntMeter& m = eng.huntMeter();
    const MState st = m.state(now);
    const bool live = st == MState::LIVE, tiny = Theme::compact(), large = Theme::large(), wide = !tiny && w >= h;
    const int  tz = tiny || !large ? 1 : (w < h ? w : h) >= 700 ? 3 : 2;       // small text's block size
    t.setTextWrap(false);

#if SQW_SERIOUS
    // The instrument has its own HUNT: the numbers and the graph. No quips, no
    // turn and no ending card, so the buttons are its own too (uiHuntButtons).
    if (Settings::serious()) {
        s_caught  = m.caught();
        s_turning = false;
        show(eng.huntSwapOffered() ? View::ASK : View::GAUGE, now);
        HuntBtn b[5]; const uint8_t n = uiHuntButtons(w, h, b);
        char pn[40]; Serious::Hunt q{};
        q.label = Privacy::name(eng.huntLabel(), pn, sizeof pn); q.swap = eng.huntSwapOffered(); q.swapRssi = eng.huntSwapRssi(); q.caught = s_caught;
        q.back = { b[0].x, b[0].y, b[0].w, b[0].h }; q.stop = { b[n - 1].x, b[n - 1].y, b[n - 1].w, b[n - 1].h };
        Serious::hunt(t, now, eng, q, 22, bar.y - 4);
        if (n == 3 && b[1].act == HuntAct::OPEN) Serious::button(t, b[1].x, b[1].y, b[1].w, b[1].h, w < 200 ? "OPEN" : "OPEN CARD", true);
        else if (n == 3) Serious::button(t, b[1].x, b[1].y, b[1].w, b[1].h, "CLICKS", Settings::huntTick());
        Theme::drawTitleBar(t, "");
        return;
    }
#endif
    if (advance) {
        react(now, m);
        // A quarter of a second to get most of the way there.
        const uint32_t dt = s_lastDrawMs ? now - s_lastDrawMs : 0;
        s_lastDrawMs = now;
        const float to = st == MState::WAITING ? (float)RSSI_LO : (float)m.level();
        float k = dt / 250.0f;
        if (k > 1) k = 1;
        s_shown += (to - s_shown) * k;
        if (st != MState::WAITING) findZone(m);
        s_turning = m.turning();
        // The glow keeps its own time unless a real tick has set it lately.
        uint16_t every = 0, hz = 0;
        if (now - s_heardBeat > 1700 && uiHuntTickRate(now, eng, every, hz)) {
            if (every < BEAT_MIN_MS) every = BEAT_MIN_MS;
            if (now - s_beatAt >= every) s_beatAt = now;
        }
        // The ending: a catch that has lasted, once. It stays until a button
        // or until you walk off, not when the radio goes quiet -- ringing a
        // tag does that.
        if (s_view == View::CARD && live && !m.caught()) { show(View::GAUGE, now); s_cardDue = false; }
        if (!s_caught && s_view != View::CARD) s_cardDue = false;
        if (s_cardDue && !s_turning && now - s_caughtAt >= CARD_AFTER_MS && s_view == View::GAUGE) {
            s_cardDue = false;
            s_card = { (m.huntedMs(now) - (now - s_caughtAt)) / 1000, 0, m.coldest(), m.level(), m.turns(), false };
            if (!s_card.secs || s_card.secs > 0xFFFFFF) s_card.secs = 1;
            // A walk across the desk is not a hunt won.
            if (s_card.to - s_card.from >= 15 && s_card.secs >= 10) s_card.record = Settings::huntBest((uint16_t)(s_card.secs > 65535 ? 65535 : s_card.secs));
            s_card.best = Settings::huntBest();
            s_canRing = ringable(eng);
            // Already beside it when the hunt began: CAUGHT! says it all.
            if (s_card.to - s_card.from >= 10 || s_card.secs >= 10) show(View::CARD, now);
        }
        // A phone that went quiet and a new address of its kind that turned up
        // (DetectionEngine::checkHuntSwap): the gauge and Squachy give way to
        // the question, and the bar's buttons answer it -- NO where BACK is,
        // so a BACK key is the safe answer.
        if (eng.huntSwapOffered())      show(View::ASK, now);
        else if (s_view == View::ASK)   show(View::GAUGE, now);
    }

    t.fillRect(0, 0, w, h, Theme::BG);
    char pv[40], cut[40], line[48];
    snprintf(cut, sizeof cut, "%s", Privacy::name(eng.huntLabel(), pv, sizeof pv));

    if (s_view == View::ASK) {
        Theme::drawTitleBar(t, ">> HUNT MODE <<");
        char l3[32];
        snprintf(line, sizeof line, "A new %s turned up", cut);
        snprintf(l3, sizeof l3, "at %d dBm. Follow it?", (int)eng.huntSwapRssi());
        const char* const say[4] = { "IT WENT QUIET.", "Phones change their ID.", line, l3 };
        textOn(t);
        char rows[8][48];
        uint8_t n = 0;
        for (const char* s : say) if (n < 7) n += Theme::wrapText(t, s, w - 8, rows + n, 2);
        const int lh = t.fontHeight() + (tiny ? 1 : 4);
        int y = 16 + ((bar.y - 4 - 16) - n * lh) / 2;
        for (uint8_t i = 0; i < n; i++, y += lh) {
            t.setTextColor(i == 0 ? Theme::AMBER : Theme::WHITE, Theme::BG);
            t.setCursor((w - t.textWidth(rows[i])) / 2, y);
            t.print(rows[i]);
        }
        textOff(t);
        drawButtons(t, w, h);
        return;
    }

    // ---- the edge -----------------------------------------------------------
    const float f = fracOf(s_shown);
    const uint16_t hot = heat(f);
    const bool card = s_view == View::CARD;
    const int edge = tiny ? 5 : large ? 12 : 8, m0 = edge + 1;
    if (live || card) {
        const uint32_t e = now - s_beatAt;
        const float beat = (e < 340 ? 1 - e / 340.0f * 0.7f : 0.3f) * (0.40f + 0.60f * f);
        // Under the title row where there is one: its icons would cut the top off.
        const int y0 = tiny || card ? 0 : 18;
        for (int i = 0; i < edge; i++) t.drawRect(i, y0 + i, w - 2 * i, h - y0 - 2 * i, dim(hot, (uint16_t)(256 * beat * (edge - i) / edge)));
    }

    // ---- the ending ----------------------------------------------------------
    if (card) {
        const int z = imax(1, imin(h / 60, (w - 2 * m0 - 6) / 60)), bh = 8 * z + (tiny ? 6 : 10), y0 = m0 + bh;
        for (uint8_t i = 0; i < 26; i++) {
            const float u = fmodf(i * 0.37f + (now % 100000) / 2900.0f, 1.0f);
            static const uint16_t* const C[4] = { &Theme::CYAN, &Theme::PINK, &Theme::AMBER, &Theme::GREEN };
            t.fillRect(m0 + (i * 73) % (w - 2 * m0 - 2), y0 + 2 + (int)(u * (bar.y - y0 - 8)), 1 + tz, 1 + tz, *C[i & 3]);
        }
        t.fillRect(m0, m0, w - 2 * m0, bh, hot);
        fitLine(t, "FOUND IT!", w / 2, m0 + (bh - 8 * z) / 2, w - 2 * m0 - 6, z, f > 0.4f && f < 0.7f ? Theme::BLACK : Theme::WHITE);
        const bool side = tiny || wide;
        const uint8_t cz = tz > 2 ? 4 : tz;
        const int bot = bar.y - 4, rowH = tiny ? 13 : 12 * cz + 8, rows = 4 * rowH, nameH = 8 * cz + 6;
        const int colW = side ? w * 34 / 100 : w, sqH = side ? imin(bot - y0 - 14, h * 34 / 100) : imin(bot - y0 - rows - nameH - 12, huge(w, h) ? 290 : h * 38 / 100);   // 290: he grows no taller
        // Upright: him, the name and the numbers, with the spare room shared out between them.
        const int spare = side ? 0 : imax(0, bot - y0 - rows - nameH - sqH) / 3;
        const int sqY = side ? y0 + (bot - y0 - 12 - sqH) / 2 : y0 + spare;
        int x = side ? colW + 2 : (w - 20 * 6 * cz) / 2, y = side ? y0 + (bot - y0 - rows) / 2 + 2 : bot - rows - spare + 4;
        if (x < m0 + 2) x = m0 + 2;
        const uint8_t rz = x + 20 * 6 * cz > w ? 1 : cz;
        char v[3][24];
        snprintf(v[0], sizeof v[0], "%u:%02u", (unsigned)(s_card.secs / 60), (unsigned)(s_card.secs % 60));
        snprintf(v[1], sizeof v[1], "%d to %d", (int)s_card.from, (int)s_card.to);
        snprintf(v[2], sizeof v[2], "%u", (unsigned)s_card.turns);
        static const char* const K[3] = { "TIME", "SIGNAL", "TURNS" };
        t.fillRect(x - 3, y - 3, imin(20 * 6 * rz, w - m0 - x), rows, Theme::BG);          // the confetti goes round it
        for (uint8_t i = 0; i < 3; i++, y += rowH) {
            leftLine(t, K[i], x, y, rz, Theme::W95_LIGHT);
            leftLine(t, v[i], x + 9 * 6 * rz, y, rz, Theme::WHITE);
        }
        if (s_card.record) leftLine(t, "NEW BEST TIME!", x, y, rz, Theme::AMBER);
        else if (s_card.best) {
            snprintf(line, sizeof line, "BEST     %u:%02u", (unsigned)(s_card.best / 60), (unsigned)(s_card.best % 60));
            leftLine(t, line, x, y, rz, Theme::CYAN);
        }
        Squachy::holdBubble(true);
        Squachy::setWalkRoom(0);
        Squachy::tick(t, colW / 2 + (side ? 3 : 0), sqY, sqH, now, advance, 0.6f);
        Squachy::setWalkRoom(-1);
        Squachy::holdBubble(false);
        if (!tiny) {
            textOn(t);
            cutTo(t, cut, colW - 14);
            t.setTextColor(Theme::CYAN);
            t.setCursor(colW / 2 + (side ? 3 : 0) - t.textWidth(cut) / 2, sqY + sqH + 4);
            t.print(cut);
            textOff(t);
        }
        drawButtons(t, w, h);
        return;
    }

    // ---- the title row: what is being hunted ----------------------------------
    const bool thin = !tiny && w < 200;                          // no room for it up there: it goes beside him
    if (!tiny) Theme::drawTitleBar(t, ">> HUNT MODE <<");
    if (!tiny && !thin) {
        const int l = Theme::TITLE_ICON_W + 4, r = uiHuntHasTick() ? tickRight(w) - 34 : Theme::titleBarRightIconsX(w) - 4;
        Theme::bodyFontOn(t);
        cutTo(t, cut, r - l);
        const int tw = t.textWidth(cut);
        int x = (w - tw) / 2;
        if (x + tw > r) x = r - tw;
        t.setTextColor(Theme::VAPOR_PINK);
        t.setCursor(x, (18 - t.fontHeight()) / 2 + 1);
        t.print(cut);
        Theme::bodyFontOff(t);
    }

    // ---- the answer -----------------------------------------------------------
    const HuntSweep::Result res = m.turnResult(now);
    const bool turnUp = s_turning || res != HuntSweep::Result::NONE;
    const char* word = "LISTENING...";
    uint16_t wc = Theme::WHITE;
    if (s_caught && !turnUp) word = "CAUGHT!";
    else if (s_turning) { snprintf(line, sizeof line, "TURN SLOWLY %u", (unsigned)((m.sweep().leftMs(now) + 999) / 1000)); word = line; }
    else if (res == HuntSweep::Result::FOUND) word = "GO THAT WAY";
    else if (turnUp)              { word = "NOT SURE"; wc = Theme::AMBER; }
    else if (st == MState::QUIET) { ago(line, sizeof line, "QUIET FOR ", m.quietMs(now), ""); word = line; wc = Theme::AMBER; }
    else if (st == MState::LOST)  { ago(line, sizeof line, "LOST ", m.quietMs(now), " AGO"); word = line; wc = Theme::RED; }
    else if (live) switch (m.trend()) {
        case MTrend::WARMER: word = "GETTING CLOSER"; wc = WARM; break;
        case MTrend::COLDER: word = "GETTING FARTHER"; wc = COLD; break;
        case MTrend::STEADY: word = "HOLDING STEADY"; break;
        default:             word = "GOT IT"; break;
    }
    // The smallest screens have no title row: when there is nothing to say, the
    // name has this line for two seconds in five.
    if (tiny && !turnUp && !s_caught && (st == MState::WAITING || (live && m.trend() != MTrend::WARMER && m.trend() != MTrend::COLDER)) &&
        (now - s_enterMs) % 5000 >= 3000) word = cut;
    const int top = tiny ? m0 : large ? 22 : 20;
    int z = imin((w - 2 * m0 - 4) / 84, tiny ? 2 : h / 70);
    if (z < 1) z = 1;
    const int bandH = 8 * z + (tiny ? 4 : 10);
    t.fillRect(m0, top, w - 2 * m0, bandH, s_caught && !turnUp ? hot : dim(live && !turnUp ? hot : wc, 60));
    fitLine(t, word, w / 2, top + (bandH - 8 * z + 1) / 2, w - 2 * m0 - 4, z, wc);

    // ---- where the rest goes ----------------------------------------------------
    //   tiny    him in a column on the left, the gauge in the rest, no trail
    //   wide    the gauge on the left, him on the right, the trail across the foot
    //   upright him and his words, the gauge, the trail, one above the other
    const int trailH = tiny ? 0 : wide ? (h >= 300 ? h * 62 / 320 : h >= 200 ? 38 : 28) : (h >= 300 ? h * 44 / 320 : 28);
    const int trailY = bar.y - 4 - trailH;
    const int y0 = top + bandH + (tiny ? 2 : 4), y1 = (tiny ? bar.y : trailY) - 4, H = y1 - y0;
    if (trailH) drawTrail(t, m0, trailY, w - 2 * m0, trailH, m, now);
    const int aL = tiny ? 62 : wide ? m0 : 0, aW = tiny ? w - 62 - m0 : wide ? w * 56 / 100 - m0 : w;
    const int himH = tiny || wide ? 0 : H * 42 / 100;            // upright: his row above the gauge
    const int gT = y0 + himH, gH = y1 - gT;
    const int r = imax(24, imin(gH - 8, aW / 2 - (tiny ? 8 : 12))), thick = r / 6 + 2;
    const int cx = aL + aW / 2, cy = gT + 5 + r + (gH - 6 - r) / 2;

    if (turnUp) {
        const int r = tiny ? H / 2 - 1 : thin ? imin(gH / 2 - 2, w / 2 - 14) : wide ? imin(H / 2 - 2, aW / 2 - 6) : imin(gH / 2 - 2, w * 24 / 100);
        const int cx = tiny ? m0 + r + 6 : thin ? w / 2 : wide ? aL + aW / 2 : m0 + r + 5, cy = gT + gH / 2;
        const int tx = thin ? m0 + 4 : tiny || !wide ? cx + r + 8 : aL + aW + 4;
        drawTurn(t, cx, cy, r, tx, thin ? y0 + himH / 2 : cy, w - m0 - 2 - tx, m, now);
    } else if (st == MState::LOST && m.best() == 0 && !m.bestAgoMs(now)) {
        // never properly heard: nothing to go back to
    } else if (st == MState::LOST) {
        // The gauge has nothing to say now, so its place says what to do.
        const int cx = aL + aW / 2, lh = tiny ? 14 : 14 * tz + 4;
        int y = gT + (gH - 3 * lh) / 2 + 2;
        fitLine(t, "RETRACE YOUR STEPS", cx, y, aW - 8, tiny ? 1 : tz + 1, Theme::CYAN); y += lh + (tiny ? 0 : 4);
        ago(line, sizeof line, "Best spot: ", m.bestAgoMs(now), " ago");
        fitLine(t, line, cx, y, aW - 8, tz, Theme::WHITE); y += lh;
        fitLine(t, "Then press TURN", cx, y, aW - 8, tz, Theme::WHITE);
    } else {
        const int8_t best = m.best();
        drawArc(t, cx, cy, r, thick, f, best ? fracOf(best) : -1.0f, live, s_caught && ((now / 220) & 1));
        if (st == MState::WAITING) fitLine(t, "--", cx, cy - 8 * (tz + 1) - 8, r, tz + 1, Theme::W95_SHADOW);
        else {
            const char* q = ZONE[s_zone];
            const int in = 2 * (r - thick) - 30;
            int qz = tiny ? 1 : tz + 1;
            while (qz > 1 && (int)strlen(q) * 6 * qz > in) qz--;
            const int nz = tz > 1 ? tz - (qz < tz ? 1 : 0) : 1, ny = cy - 8 * nz - 1;
            const uint16_t qc = live ? Theme::blend(hot, Theme::WHITE, 90) : Theme::W95_SHADOW;
            // On a small dial the pointer's tail comes in as far as this:
            // two words that would reach it go one above the other.
            const float tail = r - thick - 3 - r / 9, up = cy - (ny - 8 * qz - 4 * tz);
            const char* gap = strchr(q, ' ');
            if (qz == 1 && gap && tail > up && strlen(q) * 6 + 6 > 2 * sqrtf(tail * tail - up * up)) {
                char a[12];
                snprintf(a, sizeof a, "%.*s", (int)(gap - q), q);
                fitLine(t, a, cx, ny - 8 * qz - 4 * tz - 10, 2 * r, 1, qc);
                q = gap + 1;
            }
            fitLine(t, q, cx, ny - 8 * qz - 4 * tz, 2 * r, qz, qc);
#if defined(CORES3)
            // It has a compass, so the heading goes beside the number.
            static const char* const WAY[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
            const int deg = CoreS3::magneticHeading(now);
            if (deg >= 0) snprintf(line, sizeof line, "%d dBm  %03d %s", (int)m.level(), deg, WAY[((deg + 22) / 45) % 8]);
            else
#endif
            snprintf(line, sizeof line, "%d dBm", (int)m.level());
            fitLine(t, line, cx, ny, 2 * r, nz, live ? Theme::WHITE : Theme::W95_SHADOW);
        }
    }
    drawButtons(t, w, h);

    // ---- him, last ------------------------------------------------------------
    // In his own corner, and his words with him: neither goes over the gauge.
    if (turnUp && (tiny || wide || thin)) return;                        // the turn's words have his place
    const int cX = tiny ? m0 : wide ? aL + aW + 2 : 0, cW = tiny ? 62 - m0 : (wide ? w - m0 : w) - cX;
    if (thin) {
        char rows[4][48];
        const int nx = m0 + 62, nw = w - m0 - nx;
        const uint8_t n = Theme::wrapText(t, Privacy::name(eng.huntLabel(), pv, sizeof pv), nw, rows, 4);
        for (uint8_t i = 0; i < n; i++) fitLine(t, rows[i], nx + nw / 2, y0 + himH / 2 - n * 5 + i * 10 + 4, nw, 1, Theme::VAPOR_PINK);
    }
    if (live && !tiny) drawSpecks(t, cX + 4, y0, cW - (wide ? 6 : 12), wide ? H : himH, f, now);
    int sqH = tiny ? H - 2 : wide ? H * 60 / 100 : himH - 6, sqCx = tiny || wide ? cX + cW / 2 : m0 + 8 + sqH * 36 / 100;
    const int sqTop = tiny || wide ? y1 - sqH - 1 : y0 + 2;
    if (live && f < 0.35f && ((now / 60) & 1)) sqCx++;           // brr
    const bool quiet = tiny || turnUp || (!wide && w < 200);               // no room for words beside him
    if (quiet) Squachy::holdBubble(true);
    // A square panel leaves him a narrow corner, and a clear strip above the
    // gauge: his words take the strip, or the end of them is lost.
    else if (const int over = cy - r - (4 + r / 16) - y0 - 2; wide && w < 300 && over >= 24) Squachy::setBubbleSpan(m0, y0 + 1, w - 2 * m0, over);
    else if (wide) Squachy::setBubbleSpan(cX, y0 + 1, cW, huge(w, h) ? H * 34 / 100 : 0);
    else           Squachy::setBubbleSpan(sqCx + sqH * 36 / 100, y0 + 6, w - m0 - (sqCx + sqH * 36 / 100), huge(w, h) ? himH / 2 : 0);
    Squachy::setBubbleSmall(tz < 3);
    Squachy::setWalkRoom(wide ? 6 : 0);                          // a shuffle on the spot, not a patrol
    Squachy::tick(t, sqCx, sqTop, sqH, now, advance, 0.6f, true);
    Squachy::setWalkRoom(-1);
    Squachy::setBubbleSmall(false);
    Squachy::setBubbleSpan(0, 0, 0);
    if (quiet) Squachy::holdBubble(false);
}

void uiHuntTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    huntTick(t, now, eng, advance);
    drawOffer(t, huntBar(t.width(), t.height()).y - 4);       // over him too, where there is no room beside him
}
