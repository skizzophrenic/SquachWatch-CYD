// SquachWatch-CYD — LORA, the T-Deck's and the L2 Pro's landing page. See
// include/ui_lorahome.h.
//
// Laid out for 320x240: the title strip, the dish on the left, how well it
// hears and who is nearest on the right with the strip under them, and from
// the tabs down the chats' own list and buttons (ui_lorachat.cpp).
// SQUACH_LORA_FAKE: the PC emulator's one-shot renderer, which drives this
// page off sim/lora_sim.cpp. No board defines it.
#if (SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))) || SQUACH_LORA_FAKE
#include "ui_lorahome.h"
#include "ui_lorachat.h"
#include "mesh_ui.h"
#include "lora_sniffer.h"
#include "lora_profiles.h"
#include "lora_radio.h"
#include "settings.h"
#include "theme.h"
#include "privacy.h"
#include "gnss.h"
#include "row_pen.h"
#include <Arduino.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <esp_heap_caps.h>

namespace {

// ---- the layout ------------------------------------------------------------
const int DISH_CX = 42, DISH_CY = 69, DISH_R = 36;
const int COL_X = 106, COL_W = 210;            // the right column
const int TILE_Y = 31, TILE_H = 24;
const int STRIP_Y = 58, STRIP_H = 46;
const int TABS_H = 18;

// ---- state -----------------------------------------------------------------
uint16_t dim(uint16_t col, uint16_t t) { return Theme::blend(Theme::BG, col, t); }
uint16_t netCol(Lora::Proto p) { return p == Lora::Proto::MESHCORE ? Theme::PINK : Theme::CYAN; }
// The page's LOOK (Settings::loraLook), read once a frame: 0 FANCY, every
// effect; 1 CALM, the same layout with no sparkle; 2 PLAIN, a list of who was
// heard where the dish was; 3 CHATS, no instruments and a tall list.
uint8_t s_look = 0;
int tabsY() { return s_look == 3 ? TILE_Y + TILE_H + 3 : STRIP_Y + STRIP_H + 4; }

// Text in the 6x8 font, size 1: the whole page is drawn in it, like the lab.
void small(TFT_eSPI& t, int x, int y, const char* s, uint16_t col, uint16_t bg = Theme::BG) {
    t.setTextFont(1); t.setTextSize(1);
    t.setTextColor(col, bg);
    t.setCursor(x, y); t.print(s);
}
void smallClip(TFT_eSPI& t, int x, int y, const char* s, uint16_t col, int maxW, uint16_t bg = Theme::BG) {
    char buf[64];
    snprintf(buf, sizeof buf, "%s", s);
    t.setTextFont(1); t.setTextSize(1);
    size_t n = strlen(buf);
    while (n && t.textWidth(buf) > maxW) buf[--n] = '\0';
    small(t, x, y, buf, col, bg);
}

#if defined(ARDUINO_ARCH_ESP32)
// One of the frame's bytes as readPixel() would give it: the library's own sum.
uint16_t from8(uint8_t v) {
    static const uint8_t blue[4] = { 0, 11, 21, 31 };
    return (uint16_t)((v & 0xE0) << 8 | (v & 0xC0) << 5 | (v & 0x1C) << 6 | (v & 0x1C) << 3 | blue[v & 3]);
}
#endif
// Every third row a shade darker over a region: the lab's scanlines, kept
// to the instruments so the text stays crisp. Read-modify-write on the
// sprite, about seven thousand pixels a frame: on a board, byte to byte
// through a table, where two calls a pixel were a fifth of the whole page.
void scanlines(TFT_eSPI& t, int x, int y, int w, int h) {
    RowPen pen(t);
#if defined(ARDUINO_ARCH_ESP32)
    static uint8_t  dark[256];
    static uint32_t darkFor = 0;
    if (pen.fs && darkFor != (0x10000u | Theme::BG)) {
        darkFor = 0x10000u | Theme::BG;
        for (int v = 0; v < 256; v++) {
            const uint16_t c = from8((uint8_t)v);
            dark[v] = c == Theme::BG ? (uint8_t)v : RowPen::c8(Theme::blend(c, Theme::BLACK, 72));
        }
    }
#endif
    for (int yy = y + (3 - (y % 3)) % 3; yy < y + h; yy += 3) {
        if (!pen.row(yy)) continue;
#if defined(ARDUINO_ARCH_ESP32)
        if (pen.p) {
            const int a = x < pen.x0 ? (int)pen.x0 : x, b = x + w > pen.x1 ? (int)pen.x1 : x + w;
            for (int xx = a; xx < b; xx++) pen.p[xx] = dark[pen.p[xx]];
            continue;
        }
#endif
        for (int xx = x; xx < x + w; xx++) {
            const uint16_t c = t.readPixel(xx, yy);
            if (c != Theme::BG) t.drawPixel(xx, yy, Theme::blend(c, Theme::BLACK, 72));
        }
    }
}

// ---- the title strip ---------------------------------------------------------
void drawHeader(TFT_eSPI& t) {
    static const char* const L[5] = { nullptr, "MESHTASTIC", "MESHCORE", "BOTH", "LORAWAN" };
    const uint8_t v = Settings::loraListen();
    char sub[32];
    if (!v || v > 4) snprintf(sub, sizeof sub, "THE RADIO IS OFF");
    else             snprintf(sub, sizeof sub, "%s, %u HEARD", L[v], (unsigned)Lora::nodeCount());
    MeshUi::header(t, "LORA", sub, Theme::BI_BUBBLE, 244);
    MeshUi::button(t, MeshUi::Rect{ 246, 2, 70, 22 }, "SETTINGS");
}

// ---- one snapshot a frame -------------------------------------------------------
// Everything the page shows from the radio lives behind the sniffer's lock,
// and each read gives up after 10-20 ms when the radio task is holding it --
// mid-frame, on a busy band. The page used to read straight through and draw
// whatever came back, so a timed-out read drew a frame with no nodes, no
// spikes or no chats, and the radar flashed (2026-10-16). Now the page takes
// its own copies, the hits every frame and the slower things on their own
// clocks, and keeps the last good copy whenever a read comes back empty
// because it timed out rather than because there is nothing. (The chats keep
// their own, the same way.)
Lora::Hit  s_pHits[Lora::HIT_CAP];
uint8_t    s_pHitN = 0;
const uint8_t SNAP_NODES = 32;                    // plenty for a dish this size
// The big copies, in PSRAM: the T-Deck has 7.8 MB of it free
// and its internal RAM is what the radios and the frame push live on.
struct PageSnap {
    Lora::Nodes::Node nodes[SNAP_NODES], nodesTmp[SNAP_NODES];
    Lora::Packet      pkt;
};
PageSnap*  s_ps = nullptr;
uint8_t    s_pNodeN = 0;
uint32_t   s_pNodesAt = 0;
bool       s_pHavePkt = false;
uint32_t   s_pPktAt = 0;

void refreshSnapshot(uint32_t now, bool force) {
    if (!s_ps) s_ps = (PageSnap*)heap_caps_calloc(1, sizeof(PageSnap), MALLOC_CAP_SPIRAM);
    if (!s_ps) return;
    {   // The hits: the ring only ever grows, so an empty answer after a full
        // one is a timeout.
        Lora::Hit tmp[Lora::HIT_CAP];
        const uint8_t n = Lora::hitTrail(tmp, Lora::HIT_CAP);
        if (n || !s_pHitN) { memcpy(s_pHits, tmp, sizeof(Lora::Hit) * n); s_pHitN = n; }
    }
    if (force || now - s_pNodesAt >= 400) {
        const uint8_t n = Lora::nodeSnapshot(s_ps->nodesTmp, SNAP_NODES);
        if (n || Lora::nodeCount() == 0) {
            memcpy(s_ps->nodes, s_ps->nodesTmp, sizeof(Lora::Nodes::Node) * n);
            s_pNodeN = n; s_pNodesAt = now;
        }
    }
    if (force || now - s_pPktAt >= 200) {
        if (Lora::packetAt(0, s_ps->pkt)) { s_pHavePkt = true; s_pPktAt = now; }
    }
}

// ---- the numbers -------------------------------------------------------------
struct Numbers { int16_t now, floor, peak; int16_t margin; };

Numbers numbers(uint32_t nowMs) {
    Numbers n = {};
    int8_t trail[Lora::TRAIL_CAP];
    const uint16_t tn = Lora::rssiTrail(trail, Lora::TRAIL_CAP);
    n.now = tn ? trail[tn - 1] : -128;
    n.floor = Lora::stats().noiseDbm ? Lora::stats().noiseDbm : -128;
    n.peak = -128;
    const Lora::Hit* hits = s_pHits;
    const uint8_t hn = s_pHitN;
    for (uint8_t i = 0; i < hn; i++) if (nowMs - hits[i].ms < 80000 && hits[i].rssi > n.peak) n.peak = hits[i].rssi;
    // How far the loudest packet of the last 80 s stood above the floor: a
    // link quality. NOW over the floor sits near zero on a quiet band, and a
    // quiet band is not a bad one (the first walk, 2026-10-15).
    n.margin = (n.peak > -128 && n.floor > -128) ? (int16_t)(n.peak - n.floor) : -128;
    return n;
}

// A small dark plate: a word in color, and what goes with it at its right end.
void plate(TFT_eSPI& t, int x, int w, const char* word, uint16_t col, const char* more) {
    t.fillRoundRect(x, TILE_Y, w, TILE_H, 5, MeshUi::face());
    t.setTextFont(1); t.setTextSize(1);
    const int mx = x + w - 5 - t.textWidth(more);
    t.setTextColor(dim(Theme::WHITE, 170));
    t.setCursor(mx, TILE_Y + 9); t.print(more);
    MeshUi::textOn(t, 17);
    char b[32];
    snprintf(b, sizeof b, "%s", word);
    size_t n = strlen(b);
    while (n && t.textWidth(b) > mx - 2 - (x + 5)) b[--n] = '\0';
    t.setTextColor(col);
    t.setCursor(x + 5, TILE_Y + (TILE_H - t.fontHeight()) / 2); t.print(b);
    t.setTextFont(1);
}

// ---- who is about, and where ----------------------------------------------------
struct Blip { float x, y; bool known, direct; Lora::Proto proto; float miles; const char* tag; float bearing; uint64_t id; };
Blip     s_blips[SNAP_NODES];
uint8_t  s_blipN = 0, s_blipUnknown = 0;
int8_t   s_nearest = -1;                         // into s_blips; -1, nobody we can place

const char* compass(float deg) {
    static const char* const N[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    int i = (int)((deg + 22.5f) / 45.0f) % 8; if (i < 0) i += 8;
    return N[i];
}
bool haveFix(uint32_t now) { return Gnss::fix().valid && Gnss::fresh(now); }

void placeNodes(uint32_t now) {
    const Lora::Nodes::Node* nodes = s_ps ? s_ps->nodes : nullptr;
    const uint8_t nn = s_ps ? s_pNodeN : 0;
    const Gnss::Fix& fix = Gnss::fix();
    const bool here = haveFix(now);
    s_blipN = s_blipUnknown = 0; s_nearest = -1;
    for (uint8_t i = 0; i < nn; i++) {
        const Lora::Nodes::Node& n = nodes[i];
        if (n.proto != Lora::Proto::MESHTASTIC && n.proto != Lora::Proto::MESHCORE) continue;
        if (now - n.lastMs > 3600000u) continue;       // an hour: the dish is who is around now
        Blip& b = s_blips[s_blipN];
        b.proto = n.proto; b.direct = n.directPackets > 0; b.tag = n.name[0] ? n.name : n.tag; b.known = false; b.miles = 0; b.bearing = 0;
        b.id = n.id;
        if (here && n.hasPos) {
            const float lat0 = fix.lat7 / 1e7f, lat1 = n.latE7 / 1e7f;
            const float dy = (lat1 - lat0) * 69.0f;                                  // miles per degree
            const float dx = (n.lonE7 - fix.lon7) / 1e7f * 69.0f * cosf(lat0 * 0.0174533f);
            b.miles = sqrtf(dx * dx + dy * dy);
            float deg = atan2f(dx, dy) * 57.29578f; if (deg < 0) deg += 360;
            b.bearing = deg; b.known = true;
            if (s_nearest < 0 || b.miles < s_blips[s_nearest].miles) s_nearest = (int8_t)s_blipN;
        } else s_blipUnknown++;
        s_blipN++;
    }
}

// How well it hears, in a word, and who is nearest.
void drawPlates(TFT_eSPI& t, uint32_t now) {
    const Numbers n = numbers(now);
    const bool wide = s_look == 3;
    const int xa = wide ? 4 : COL_X, wa = wide ? 154 : 103, xb = xa + wa + (wide ? 4 : 3), wb = 316 - xb;
    char m[24] = "";
    if (n.margin > -128) snprintf(m, sizeof m, "%d dBm", (int)n.peak); else if (Settings::loraListen()) snprintf(m, sizeof m, "LISTENING");
    plate(t, xa, wa, !Settings::loraListen() ? "OFF" : n.margin <= -128 ? "QUIET" : n.margin >= 15 ? "STRONG" : n.margin >= 6 ? "FAIR" : "WEAK",
          n.margin <= -128 ? dim(Theme::WHITE, 170) : n.margin >= 15 ? Theme::GREEN : n.margin >= 6 ? Theme::AMBER : Theme::RED, m);
    if (s_nearest >= 0) {
        const Blip& b = s_blips[s_nearest];
        char pv[24];
        if (b.miles < 10) snprintf(m, sizeof m, "%u.%umi %s", (unsigned)b.miles, (unsigned)(b.miles * 10) % 10, compass(b.bearing));
        else              snprintf(m, sizeof m, "%umi %s", (unsigned)b.miles, compass(b.bearing));
        plate(t, xb, wb, Privacy::name(b.tag, pv, sizeof pv), netCol(b.proto), m);
        return;
    }
    // Nobody to place: why. Few say where they are (Meshtastic's default is
    // one position every 15-30 min, and many turn it off).
    const char* why = !s_blipN ? "NOBODY YET" : haveFix(now) ? "NO POSITION YET" : Gnss::good() > 0 ? "GPS SEARCHING" : "GPS NOT HEARD";
    t.fillRoundRect(xb, TILE_Y, wb, TILE_H, 5, MeshUi::face());
    t.setTextFont(1); t.setTextSize(1);
    t.setTextColor(dim(Theme::WHITE, 170));
    t.setCursor(xb + (wb - t.textWidth(why)) / 2, TILE_Y + 9); t.print(why);
}

// ---- the strip ------------------------------------------------------------------
// It reads two rings: the noise samples (one a second, 80 of them) and the
// packet hits (when, how loud, which network): the noise as a line, the hits
// as spikes. (A waterfall under it showed the same seconds as colour until
// 2026-10-16, when it made way for the chats; its colours came back the same
// day as the strip's own background, and the code rain went.)
//
// And four things to keep it alive on a quiet hill, from the Quiet Air Lab
// (2026-10-15) and the owner's notes on the first go:
//   SPECTRUM  behind everything, the old waterfall's field: a grid of cells
//             twinkling in the theme's own colours (Settings > APPEARANCE),
//             drifting left, a little brighter when it is quiet. Each packet
//             leaves heat in its network's colour at its own level, under its
//             spike, that drifts left with it and cools over about twelve
//             seconds. Dim, so the line and the spikes always read over it.
//   PHOSPHOR  the noise is a solid line edge to edge, and a meteor sweeps it
//             from the left: a white-hot head, a tail fading into an
//             afterglow layer, sparks thrown off behind it. Real data, slow
//             glass, a little showing off.
//   GHOST     the newest packet keeps echoing: its spike repeats fainter for
//             two minutes. Real.
const uint32_t QUIET_MS = 8000, GHOST_MS = 120000;
const int GLOW_W = 208, GLOW_H = 44;              // inside the strip's border
// The SPECTRUM's grid: 52 cells of 4 x 2 px fill the 208 x 44 inside, and a
// column every 1.54 s makes 52 columns the strip's own 80 seconds.
const int SP_COLS = 52, SP_ROWS = 22, SP_CW = 4, SP_CH = 2;
const uint32_t SP_COL_MS = 1540;
struct SpecHeat { float heat[SP_COLS][SP_ROWS]; uint8_t kind[SP_COLS][SP_ROWS]; uint8_t glow[SP_COLS][SP_ROWS]; };
SpecHeat* s_spec = nullptr;                       // PSRAM, ~6.9 KB
uint32_t  s_colAt = 0, s_hitSeen = 0;

uint8_t* s_glow = nullptr;                        // PHOSPHOR afterglow, PSRAM
uint32_t s_lastFrame = 0, s_openedAt = 0;
uint16_t s_beamIdx = 0;

int yForDbm(int16_t dbm, int top, int h) {
    // -120 at the bottom, -40 at the top.
    int v = 120 + dbm; if (v < 0) v = 0; if (v > 80) v = 80;
    return top + h - 3 - (v * (h - 6)) / 80;
}
uint8_t kindOf(Lora::Proto p) { return p == Lora::Proto::MESHTASTIC ? 1 : p == Lora::Proto::MESHCORE ? 2 : 3; }
uint16_t kindCol(uint8_t k) { return k == 1 ? Theme::CYAN : k == 2 ? Theme::PINK : Theme::PURPLE; }
uint16_t scale565(uint16_t c, float a) {           // c at brightness a (0..1) over black
    if (a <= 0) return 0; if (a > 1) a = 1;
    return Theme::blend(0x0000, c, (uint16_t)(a * 256));
}

// When the last packet landed, or when the page opened if none has.
uint32_t lastPacketMs(const Lora::Hit* hits, uint8_t hn) {
    uint32_t last = 0;
    for (uint8_t i = 0; i < hn; i++) if (!last || (int32_t)(hits[i].ms - last) > 0) last = hits[i].ms;
    return last ? last : s_openedAt;
}


// A ramp through the theme's own accent colours, so the field follows the
// owner's palette (Settings > APPEARANCE): u 0..1 round the loop, at
// brightness a.
uint16_t themeRamp(float u, float a) {
    const uint16_t stops[6] = { Theme::CYAN, Theme::VAPOR_BLUE, Theme::PURPLE, Theme::VAPOR_PURPLE, Theme::PINK, Theme::VAPOR_PINK };
    u -= floorf(u);
    const float x = u * 6.0f; const int i = (int)x; const float f = x - i;
    const uint16_t c = Theme::blend(stops[i % 6], stops[(i + 1) % 6], (uint16_t)(f * 256));
    return scale565(c, a);
}
// The meteor's sparks: thrown off the head, drifting back and down, fading.
struct Spark { float x, y, vx, vy; int16_t life, full; };
Spark    s_sparks[40];
uint32_t s_sparkSeed = 0x5EED;
float    sparkRand() { s_sparkSeed = s_sparkSeed * 1664525u + 1013904223u; return (s_sparkSeed >> 8) / 16777216.0f; }

// A cheap, steady hash: the same cell twinkles the same way every pass.
uint32_t mix32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
// How lit the sparkle field is: nothing while packets are arriving, then a
// two-second fade in once it has been quiet for QUIET_MS.
float sparkleLevel(uint32_t quiet) { return quiet > QUIET_MS ? fminf(1.0f, (quiet - QUIET_MS) / 2000.0f) : 0.0f; }

// The SPECTRUM row for a level, on the spikes' own -120..-40 scale.
int spRow(int16_t dbm) {
    int v = 120 + dbm; if (v < 0) v = 0; if (v > 79) v = 79;
    return SP_ROWS - 1 - (v * SP_ROWS) / 80;
}
// A packet's heat in one column: hot at its row and a cooler tail below it,
// the shape of its spike.
void heatPacket(int col, int16_t rssi, Lora::Proto p, float scale) {
    if (!s_spec || col < 0 || col >= SP_COLS) return;
    const int row = spRow(rssi);
    const uint8_t k = kindOf(p);
    for (int r = row; r < SP_ROWS; r++) {
        const float h = (r == row ? 1.5f : 0.55f / (float)(r - row)) * scale;
        if (h > s_spec->heat[col][r]) { s_spec->heat[col][r] = h; s_spec->kind[col][r] = k; }
    }
}
// The page opening: the last 80 seconds of packets laid down already cooled
// by their age, so the strip opens with them in it rather than empty.
void heatPrefill(uint32_t now) {
    if (!s_spec) s_spec = (SpecHeat*)heap_caps_calloc(1, sizeof(SpecHeat), MALLOC_CAP_SPIRAM);
    if (!s_spec) return;
    memset(s_spec, 0, sizeof(SpecHeat));
    s_colAt = now; s_hitSeen = 0;
    for (uint8_t i = 0; i < s_pHitN; i++) {
        const Lora::Hit& h = s_pHits[i];
        if (!s_hitSeen || (int32_t)(h.ms - s_hitSeen) > 0) s_hitSeen = h.ms;
        const uint32_t ago = now - h.ms;
        if (ago >= 80000) continue;
        heatPacket(SP_COLS - 1 - (int)(ago / SP_COL_MS), h.rssi, h.proto, expf(-(float)ago / 12000.0f));
    }
}

void drawStrip(TFT_eSPI& t, uint32_t now, const Numbers& n, uint32_t dt) {
    const int x0 = COL_X + 1, w = COL_W - 2;
    t.fillRect(COL_X, STRIP_Y, COL_W, STRIP_H, 0x0000);
    for (int g = 1; g < 4; g++) t.drawFastHLine(x0, STRIP_Y + g * STRIP_H / 4, w, 0x0841);
    const Lora::Hit* hits = s_pHits;
    const uint8_t hn = s_pHitN;
    const uint32_t quiet = now - lastPacketMs(hits, hn);

    // SPECTRUM, behind everything. A new column every 1.54 s; new packets
    // heat the newest one; everything cools.
    if (!s_spec) heatPrefill(now);
    if (s_spec && !s_look) {
        // Back from a quiet look after a long while: more columns owed than
        // the screen has means the whole picture has scrolled off. Start it
        // clean instead of shifting it thousands of times in one frame.
        if (now - s_colAt >= SP_COL_MS * SP_COLS) {
            memset(s_spec->heat, 0, sizeof s_spec->heat);
            memset(s_spec->kind, 0, sizeof s_spec->kind);
            s_colAt = now;
        }
        while (now - s_colAt >= SP_COL_MS) {
            s_colAt += SP_COL_MS;
            memmove(&s_spec->heat[0][0], &s_spec->heat[1][0], sizeof(float) * SP_ROWS * (SP_COLS - 1));
            memmove(&s_spec->kind[0][0], &s_spec->kind[1][0], SP_ROWS * (SP_COLS - 1));
            for (int r = 0; r < SP_ROWS; r++) { s_spec->heat[SP_COLS - 1][r] = 0; s_spec->kind[SP_COLS - 1][r] = 0; }
        }
        for (uint8_t i = 0; i < hn; i++) if ((int32_t)(hits[i].ms - s_hitSeen) > 0) {
            s_hitSeen = hits[i].ms;
            heatPacket(SP_COLS - 1, hits[i].rssi, hits[i].proto, 1.0f);
        }
        const float cool = expf(-(float)dt / 12000.0f);
        for (int c = 0; c < SP_COLS; c++) for (int r = 0; r < SP_ROWS; r++) if (s_spec->kind[c][r]) s_spec->heat[c][r] *= cool;

        // The field: each cell twinkles on its own steady rhythm, about one
        // in four lit at a time, drifting left a column every 0.4 s. A cell
        // the field has moved on from, or that has twinkled down, fades out
        // over about half a second instead of vanishing (asked for
        // 2026-10-16), so the drift leaves a short glow behind it.
        const float spk = (0.6f + 0.4f * sparkleLevel(quiet)) * 0.55f;
        const uint32_t shift = now / 400;
        const uint16_t keep = (uint16_t)(expf(-(float)dt / 450.0f) * 256);
        // Once round a twinkle in 256 steps, the eight speeds' places in it, and
        // the theme's loop of colours in 128: worked out once, not a cell.
        static uint8_t twinkle[256];
        if (!twinkle[64]) for (int i = 0; i < 256; i++) {
            const float tw = sinf(i * 0.0245437f) * 0.5f + 0.5f;
            twinkle[i] = (uint8_t)((0.12f + 0.88f * tw * tw * tw) * 255);
        }
        uint8_t at[8];
        for (int i = 0; i < 8; i++) at[i] = (uint8_t)(uint32_t)fmodf(now * (0.0015f + i * 0.0005f) * 40.743665f, 256.0f);
        uint16_t loop[128];
        for (int i = 0; i < 128; i++) loop[i] = themeRamp(i / 128.0f, 1.0f);
        const uint32_t turn = (uint32_t)(fmodf(now / 9000.0f, 1.0f) * 65536), spk16 = (uint32_t)(spk * 65536 / 255);
        RowPen pen(t), pen2(t);
        for (int r = 0; r < SP_ROWS; r++) {
            const int y = STRIP_Y + 1 + r * SP_CH;
            pen.row(y); pen2.row(y + 1);
            uint32_t u = turn + r * 1180u;
            for (int c = 0; c < SP_COLS; c++, u += 65536 / SP_COLS) {
                uint8_t& g = s_spec->glow[c][r];
                g = (uint8_t)((g * keep) >> 8);
                const uint32_t h = mix32((uint32_t)(c + shift) * 73856093u ^ (uint32_t)r * 19349663u);
                if ((h & 3) == 0) {
                    const uint8_t v = twinkle[(uint8_t)(at[h >> 4 & 7] + (h >> 8 & 255))];
                    if (v > g) g = v;
                }
                if (g < 14) continue;
                const uint16_t col = Theme::blend(0x0000, loop[u >> 9 & 127], (uint16_t)(g * spk16 >> 8));
                pen.run(x0 + c * SP_CW, SP_CW - 1, col); pen2.run(x0 + c * SP_CW, SP_CW - 1, col);
            }
        }
        // The heat, in the network's colour, over the field and under the spikes.
        for (int c = 0; c < SP_COLS; c++) for (int r = 0; r < SP_ROWS; r++) {
            if (!s_spec->kind[c][r]) continue;
            const float h = s_spec->heat[c][r];
            if (h < 0.03f) continue;
            t.fillRect(x0 + c * SP_CW, STRIP_Y + 1 + r * SP_CH, SP_CW - 1, SP_CH,
                       scale565(kindCol(s_spec->kind[c][r]), fminf(1.0f, h) * 0.6f));
        }
    }

    // PHOSPHOR: the afterglow fades, then the beam draws the newest part of
    // the noise into it. Scaled to the ten dB either side of the floor, so
    // the radio's own hiss fills the strip rather than lying flat on the
    // bottom; the packets keep the full -120..-40 scale below.
    if (!s_glow) s_glow = (uint8_t*)heap_caps_calloc(GLOW_W * GLOW_H, 1, MALLOC_CAP_SPIRAM);
    int8_t trail[Lora::TRAIL_CAP];
    const uint16_t tn = Lora::rssiTrail(trail, Lora::TRAIL_CAP);
    if (s_look && tn > 1) {
        const float fl = n.floor > -128 ? (float)n.floor : -110.0f;
        auto gy = [&](int8_t v) { float f = ((float)v - (fl - 10)) / 20.0f; if (f < 0) f = 0; if (f > 1) f = 1; return (int)((1 - f) * (GLOW_H - 3)) + 1; };
        auto gx = [&](uint16_t k) { return (int)((uint32_t)k * (GLOW_W - 1) / (tn - 1)); };
        const uint16_t lineCol = s_look >= 2 ? dim(Theme::WHITE, 150) : scale565(Theme::CYAN, 0.7f);
        for (uint16_t k = 0; k + 1 < tn; k++)
            t.drawLine(x0 + gx(k), STRIP_Y + 1 + gy(trail[k]), x0 + gx(k + 1), STRIP_Y + 1 + gy(trail[k + 1]), lineCol);
    } else if (s_glow) {
        const float keep = expf(-(float)dt / 350.0f);
        const uint16_t k8 = (uint16_t)(keep * 256);
        // Nearly all of it is dark, and dark four at a time.
        for (int i = 0; i < GLOW_W * GLOW_H; i += 4) {
            uint32_t four; memcpy(&four, s_glow + i, 4);
            if (four) for (int k = i; k < i + 4; k++) s_glow[k] = (uint8_t)((s_glow[k] * k8) >> 8);
        }
        const float fl = n.floor > -128 ? (float)n.floor : -110.0f;
        auto gy = [&](int8_t v) { float f = ((float)v - (fl - 10)) / 20.0f; if (f < 0) f = 0; if (f > 1) f = 1; return (int)((1 - f) * (GLOW_H - 3)) + 1; };
        // Edge to edge whatever the trail holds: a page opened a minute after
        // boot has fewer than 80 samples, and they used to start partway in.
        auto gx = [&](uint16_t k) { return tn > 1 ? (int)((uint32_t)k * (GLOW_W - 1) / (tn - 1)) : GLOW_W - 1; };
        auto plot = [&](int x, int y, uint8_t v) { if (x >= 0 && x < GLOW_W && y >= 0 && y < GLOW_H && s_glow[y * GLOW_W + x] < v) s_glow[y * GLOW_W + x] = v; };
        int headX = -1, headY = 0;
        if (tn > 1) {
            const uint16_t idx = (uint16_t)(((now % 1800) * (uint32_t)(tn - 1)) / 1800);
            uint16_t from = s_beamIdx <= idx ? s_beamIdx : 0;
            if (idx - from > 6) from = idx - 6;
            for (uint16_t k = from ? from - 1 : 0; k < idx; k++) {        // Bresenham, segment by segment
                int xa = gx(k), ya = gy(trail[k]); const int xb = gx(k + 1), yb = gy(trail[k + 1]);
                const int dx = abs(xb - xa), dy = -abs(yb - ya), sx = xa < xb ? 1 : -1, sy = ya < yb ? 1 : -1;
                int err = dx + dy;
                for (;;) { plot(xa, ya, 170); if (xa == xb && ya == yb) break; const int e2 = 2 * err; if (e2 >= dy) { err += dy; xa += sx; } if (e2 <= dx) { err += dx; ya += sy; } }
            }
            s_beamIdx = idx;
            // The head, between this sample and the next, so it glides.
            const float p = ((now % 1800) * (float)(tn - 1)) / 1800.0f, fr = p - idx;
            const uint16_t nx = idx + 1 < tn ? idx + 1 : idx;
            headX = (int)(gx(idx) + (gx(nx) - gx(idx)) * fr);
            headY = (int)(gy(trail[idx]) + (gy(trail[nx]) - gy(trail[idx])) * fr);
            for (int dy = -1; dy <= 1; dy++) for (int dx = -2; dx <= 1; dx++) plot(headX + dx, headY + dy, (dx == 0 && dy == 0) ? 255 : 215);
            // Sparks: one or two a frame, thrown back and out from the head.
            int spawn = 1 + (int)(dt / 14);
            for (Spark& sp : s_sparks) {
                if (!spawn) break;
                if (sp.life > 0) continue;
                sp.x = (float)headX; sp.y = (float)headY;
                sp.vx = -(0.015f + sparkRand() * 0.05f);
                sp.vy = (sparkRand() - 0.5f) * 0.06f;
                sp.full = sp.life = (int16_t)(350 + sparkRand() * 550);
                spawn--;
            }
        }
        // The solid line: every sample joined, always there, a dim accent.
        const uint16_t lineCol = scale565(Theme::CYAN, 0.30f);
        for (uint16_t k = 0; k + 1 < tn; k++)
            t.drawLine(x0 + gx(k), STRIP_Y + 1 + gy(trail[k]), x0 + gx(k + 1), STRIP_Y + 1 + gy(trail[k + 1]), lineCol);
        // The tail: the afterglow, white-hot nearest the head, the theme's
        // accent behind it, fading out.
        static uint16_t tail[256];
        static uint32_t tailFor = 0;
        if (tailFor != ((uint32_t)Theme::CYAN << 16 | Theme::WHITE)) {
            tailFor = (uint32_t)Theme::CYAN << 16 | Theme::WHITE;
            const uint16_t hot = Theme::blend(Theme::CYAN, Theme::WHITE, 170);
            for (int v = 0; v < 256; v++)
                tail[v] = v > 200 ? Theme::blend(Theme::CYAN, hot, (uint16_t)((v - 200) * 4.6f)) : scale565(Theme::CYAN, v / 200.0f);
        }
        RowPen pen(t);
        for (int y = 0; y < GLOW_H; y++) {
            if (!pen.row(STRIP_Y + 1 + y)) continue;
            const uint8_t* g = s_glow + y * GLOW_W;
            for (int x = 0; x < GLOW_W; x += 4) {
                uint32_t four; memcpy(&four, g + x, 4);
                if (four) for (int k = x; k < x + 4; k++) if (g[k] > 8) pen.run(x0 + k, 1, tail[g[k]]);
            }
        }
        // The sparks, falling back off the head and cooling from white
        // through the accent to nothing.
        for (Spark& sp : s_sparks) {
            if (sp.life <= 0) continue;
            sp.life -= (int16_t)dt;
            sp.x += sp.vx * dt; sp.y += sp.vy * dt; sp.vy += 0.00012f * dt;
            if (sp.life <= 0 || sp.x < 0 || sp.x >= GLOW_W || sp.y < 0 || sp.y >= GLOW_H) { sp.life = 0; continue; }
            const float lf = (float)sp.life / sp.full;
            const uint16_t c = lf > 0.7f ? Theme::blend(Theme::CYAN, Theme::WHITE, (uint16_t)((lf - 0.7f) * 850))
                                         : themeRamp(0.35f * (1 - lf), lf * 1.3f);
            t.drawPixel(x0 + (int)sp.x, STRIP_Y + 1 + (int)sp.y, c);
            if (lf > 0.75f) t.drawPixel(x0 + (int)sp.x + 1, STRIP_Y + 1 + (int)sp.y, scale565(Theme::CYAN, lf * 0.5f));
        }
        // And the head itself, on top: a small halo and a white core.
        if (headX >= 0) {
            t.fillCircle(x0 + headX, STRIP_Y + 1 + headY, 3, scale565(Theme::CYAN, 0.35f));
            t.fillRect(x0 + headX - 1, STRIP_Y + headY, 2, 2, Theme::WHITE);
        }
    }

    // The packets: a spike each, in its network's colour, on the full scale.
    int16_t peakHold[8] = { -128, -128, -128, -128, -128, -128, -128, -128 };
    for (uint8_t i = 0; i < hn; i++) {
        const uint32_t ago = now - hits[i].ms;
        if (ago > 80000) continue;
        const int x = x0 + w - 1 - (int)(ago * (uint32_t)w / 80000);
        const int y = yForDbm(hits[i].rssi, STRIP_Y, STRIP_H);
        t.fillRect(x - 1, y, 3, STRIP_Y + STRIP_H - 3 - y, netCol(hits[i].proto));
        const int bucket = (int)(ago / 10000); if (bucket < 8 && hits[i].rssi > peakHold[bucket]) peakHold[bucket] = hits[i].rssi;
    }
    // Peak hold: the loudest packet of each ten seconds, in amber.
    for (int b = 7; b >= 0; b--) {
        if (peakHold[b] <= -128) continue;
        const int xa = x0 + w - 1 - (int)((b + 1) * w / 8), xb = x0 + w - 1 - (int)(b * w / 8);
        t.drawFastHLine(xa, yForDbm(peakHold[b], STRIP_Y, STRIP_H), xb - xa, dim(Theme::AMBER, 150));
    }

    // GHOST: the newest packet's spike, echoing leftward every 3.5 s and
    // dimmer each time, for two minutes.
    if (s_pHavePkt && !s_look) {
        const Lora::Packet& pk = s_ps->pkt;
        const uint32_t ago = now - pk.ms;
        if (ago > 1500 && ago < GHOST_MS) {
            const float fade = fmaxf(0.08f, 1.0f - (float)ago / GHOST_MS);
            const float e = (ago % 3500) / 3500.0f;
            const int x = x0 + w - 1 - (int)(e * 60);
            const int y = yForDbm(pk.rssi, STRIP_Y, STRIP_H);
            t.fillRect(x - 1, y, 3, STRIP_Y + STRIP_H - 3 - y, scale565(kindCol(kindOf(pk.proto)), 0.35f * fade * (1 - e)));
        }
    }

    t.drawRect(COL_X, STRIP_Y, COL_W, STRIP_H, 0x2946);
    // No labels on the instruments (asked for 2026-10-15): the picture is the
    // reading, and the numbers that matter are in the tiles above.
}


// ---- the dish ------------------------------------------------------------------
// Where each dot was drawn this frame, for a tap on the dish: the nearest
// Meshtastic dot within a fingertip opens a private conversation with it
// (asked for 2026-10-23). Dots are 9 px across; the reach is wider because a
// finger is.
struct Dot { int16_t x, y; Lora::Proto proto; uint64_t id; };
Dot      s_dots[32];
uint8_t  s_dotN = 0;
const int DOT_REACH = 14;
uint32_t s_tapPeer = 0;
Lora::Proto s_tapProto = Lora::Proto::MESHTASTIC;
// A dot just tapped rings for a moment: on MeshCore, where there are no DMs
// yet, that and a line in the compose box are all a tap does.
int16_t  s_ringX = 0, s_ringY = 0;
uint32_t s_ringAt = 0;

// The ping (asked for 2026-10-16): rings that open out from the middle of
// the dish. A soft sonar pulse once a sweep, in the theme's accent, and a
// bright double ripple in the network's colour whenever a packet lands.
struct Ping { uint32_t at; uint16_t col; bool loud; };
Ping     s_pings[6];
uint8_t  s_pingNext = 0;
uint32_t s_pingSeen = 0, s_pingSweep = 0;
const uint32_t PING_MS = 1400;

void pingStart(uint32_t now, uint16_t col, bool loud) {
    s_pings[s_pingNext] = Ping{ now ? now : 1, col, loud };
    s_pingNext = (uint8_t)((s_pingNext + 1) % 6);
}

void drawPings(TFT_eSPI& t, uint32_t now, int cx, int cy, int R) {
    // New packets, and the start of each sweep.
    const Lora::Hit* hits = s_pHits;
    const uint8_t hn = s_pHitN;
    for (uint8_t i = 0; i < hn; i++) if ((int32_t)(hits[i].ms - s_pingSeen) > 0) {
        s_pingSeen = hits[i].ms;
        if (now - hits[i].ms < 2000) pingStart(now, netCol(hits[i].proto), true);
    }
    if (now / 4000 != s_pingSweep) { s_pingSweep = now / 4000; pingStart(now, Theme::CYAN, false); }
    for (const Ping& p : s_pings) {
        if (!p.at) continue;
        const uint32_t age = now - p.at;
        if (age >= PING_MS) continue;
        const float u = (float)age / PING_MS;
        const float ease = 1.0f - (1.0f - u) * (1.0f - u);          // fast out, slowing at the rim
        const int r = (int)(2 + ease * (R - 3));
        const float a = (1.0f - u) * (p.loud ? 1.0f : 0.35f);
        t.drawCircle(cx, cy, r, scale565(p.col, a));
        if (r > 2) t.drawCircle(cx, cy, r - 1, scale565(p.col, a * 0.45f));      // a soft inner edge
        if (r > 4) t.drawCircle(cx, cy, r - 3, scale565(p.col, a * 0.15f));
        // A loud ping rings twice: a second, thinner ring a beat behind.
        if (p.loud && age > 220) {
            const float u2 = (float)(age - 220) / PING_MS, e2 = 1.0f - (1.0f - u2) * (1.0f - u2);
            const int r2 = (int)(2 + e2 * (R - 3));
            if (r2 < R) t.drawCircle(cx, cy, r2, scale565(p.col, (1.0f - u2) * 0.5f));
        }
    }
}

void drawDish(TFT_eSPI& t, uint32_t now) {
    const int cx = DISH_CX, cy = DISH_CY, R = DISH_R;
    t.fillCircle(cx, cy, R, 0x0041);
    t.drawCircle(cx, cy, R, 0x0C67);
    t.drawCircle(cx, cy, R * 2 / 3, 0x0A45);
    t.drawCircle(cx, cy, R / 3, 0x0A45);
    static int8_t rim[60][2];            // the dotted rim: where a node with no bearing sits
    if (!rim[0][0]) for (int i = 0; i < 60; i++) {
        const float r = i * 6 * 0.0174533f;
        rim[i][0] = (int8_t)lroundf((R - 4) * cosf(r)); rim[i][1] = (int8_t)lroundf((R - 4) * sinf(r));
    }
    for (const auto& p : rim) t.drawPixel(cx + p[0], cy + p[1], 0x4208);
    t.drawFastHLine(cx - R, cy, 2 * R, 0x0A45);
    t.drawFastVLine(cx, cy - R, 2 * R, 0x0A45);
    if (!s_look) drawPings(t, now, cx, cy, R);
    // The sweep: a line going round every four seconds, with a fading trail.
    const float sweep = ((now % 4000) / 4000.0f) * 6.2831853f - 1.5707963f;
    for (int k = s_look ? -1 : 3; k >= 0; k--) {
        const float a = sweep - k * 0.12f;
        t.drawLine(cx, cy, cx + (int)lroundf(R * cosf(a)), cy + (int)lroundf(R * sinf(a)), dim(Theme::CYAN, (uint16_t)(k ? 60 - k * 14 : 180)));
    }
    // The nodes: placed by placeNodes, put on the glass here.
    Blip* const blips = s_blips;
    const uint8_t nb = s_blipN, unknownN = s_blipUnknown;
    for (uint8_t i = 0; i < nb; i++) if (blips[i].known) {
        const float d = (R - 8) * fminf(1.0f, log10f(1.0f + blips[i].miles) / log10f(11.0f));   // 10 miles at the rim
        const float a = (blips[i].bearing - 90) * 0.0174533f;
        blips[i].x = cx + d * cosf(a); blips[i].y = cy + d * sinf(a);
    }
    // The unknown ones round the rim, spaced.
    uint8_t k = 0;
    for (uint8_t i = 0; i < nb; i++) if (!blips[i].known) {
        const float a = 3.5f + (unknownN ? (6.2831853f * k) / unknownN : 0); k++;
        blips[i].x = cx + (R - 4) * cosf(a); blips[i].y = cy + (R - 4) * sinf(a);
    }
    s_dotN = 0;
    for (uint8_t i = 0; i < nb; i++) {
        const Blip& b = blips[i];
        const uint16_t c = netCol(b.proto);
        const int x = (int)lroundf(b.x), y = (int)lroundf(b.y);
        if (s_dotN < sizeof s_dots / sizeof s_dots[0]) s_dots[s_dotN++] = Dot{ (int16_t)x, (int16_t)y, b.proto, b.id };
        if (b.known) {
            t.fillCircle(x, y, 4, dim(c, 60));
            if (b.direct) t.fillCircle(x, y, 2, c); else t.drawCircle(x, y, 2, c);
            // The nearest one's name: a dish this size has room for one.
            if (i == s_nearest) {
                char pv[24];
                const char* nm = Privacy::name(b.tag, pv, sizeof pv);
                t.setTextFont(1); t.setTextSize(1);
                const int tw = t.textWidth(nm);
                int lx = x > cx && x + 5 + tw <= COL_X - 4 ? x + 5 : x - 5 - tw;
                if (lx < 2) lx = x + 5 + tw <= COL_X - 4 ? x + 5 : 2;
                smallClip(t, lx, y - 4, nm, c, COL_X - 4 - lx);
            }
        } else {
            if (b.direct) t.fillCircle(x, y, 1, dim(c, 190)); else t.drawCircle(x, y, 2, dim(c, 150));
        }
    }
    // The ring round a dot just tapped.
    if (s_ringAt && now - s_ringAt < 600) {
        const int r = 5 + (int)((now - s_ringAt) / 60);
        t.drawCircle(s_ringX, s_ringY, r, Theme::VAPOR_YELLOW);
    }
    t.fillCircle(cx, cy, 2, Theme::WHITE);
    small(t, cx - 3, cy - R + 2, "N", dim(Theme::WHITE, 110));
    small(t, cx - R + 2, cy + R - 8, "10mi", dim(Theme::WHITE, 110), 0x0041);
}

// PLAIN's left side: who was heard in the last hour as a list, loudest first:
// the name, then its dBm or RELAY.
void drawNodeList(TFT_eSPI& t, uint32_t now) {
    const Lora::Nodes::Node* nodes = s_ps ? s_ps->nodes : nullptr;
    const uint8_t nn = s_ps ? s_pNodeN : 0;
    uint8_t idx[SNAP_NODES]; uint8_t m = 0;
    for (uint8_t i = 0; i < nn; i++) {
        const Lora::Nodes::Node& n = nodes[i];
        if (n.proto != Lora::Proto::MESHTASTIC && n.proto != Lora::Proto::MESHCORE) continue;
        if (now - n.lastMs > 3600000u) continue;
        idx[m++] = i;
    }
    for (uint8_t i = 1; i < m; i++) for (uint8_t j = i; j > 0 && nodes[idx[j]].rssi > nodes[idx[j - 1]].rssi; j--) { uint8_t q = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = q; }
    const int y0 = TILE_Y, h = STRIP_Y + STRIP_H - TILE_Y;
    t.fillRoundRect(4, y0, 99, h, 5, MeshUi::face());
    const uint16_t bg = MeshUi::face();
    char v[16];
    snprintf(v, sizeof v, "%u AROUND", (unsigned)m);
    small(t, 9, y0 + 4, v, dim(Theme::WHITE, 170), bg);
    for (uint8_t r = 0; r < m && r < 5; r++) {
        const Lora::Nodes::Node& n = nodes[idx[r]];
        char pv[24];
        const int y = y0 + 17 + r * 11;
        smallClip(t, 9, y, Privacy::name(n.name[0] ? n.name : n.tag, pv, sizeof pv), netCol(n.proto), 56, bg);
        if (n.directPackets && n.rssi > -200) snprintf(v, sizeof v, "%d", (int)n.rssi); else snprintf(v, sizeof v, "RELAY");
        small(t, 99 - t.textWidth(v), y, v, dim(Theme::WHITE, 170), bg);
    }
}

}  // namespace

// ---- the API ------------------------------------------------------------------------
void uiLoraHomeSetTab(uint8_t tab) {
    uiLoraChatSelect(0);                  // out of a conversation, if one was open
    uiLoraChatSelect(tab);
}

void uiLoraHomeInit(TFT_eSPI& t) {
    // The tab is the chats' own. One network only: that one's.
    const uint8_t v = Settings::loraListen(), tab = uiLoraChatTab();
    uiLoraHomeSetTab(v == 1 && tab == 1 ? 0 : v == 2 && tab == 0 ? 1 : tab);
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
#if SQUACH_LORA_FAKE
    // The emulator's one-shot renders pick a look with LORALOOK=0..3.
    if (const char* lk = getenv("LORALOOK"))
        for (uint8_t i = 0; i < 4 && Settings::loraLook() != (uint8_t)atoi(lk); i++) Settings::cycleLoraLook();
#endif
    s_look = Settings::loraLook();
    s_openedAt = millis();
    s_lastFrame = 0;
    refreshSnapshot(s_openedAt, true);
    heatPrefill(s_openedAt);
    s_beamIdx = 0;
}

uint32_t uiLoraHomeTappedPeer() { return s_tapPeer; }
Lora::Proto uiLoraHomeTappedProto() { return s_tapProto; }

void uiLoraHomeTick(TFT_eSPI& t, uint32_t now) {
    refreshSnapshot(now, false);
    const uint32_t dt = s_lastFrame ? (now - s_lastFrame > 200 ? 200 : now - s_lastFrame) : 16;
    s_lastFrame = now;
    s_look = Settings::loraLook();
    MeshUi::page(t, now, MeshUi::headH());
    drawHeader(t);
    placeNodes(now);
    drawPlates(t, now);
    if (s_look != 3) {
        drawStrip(t, now, numbers(now), dt);
        if (s_look == 2) drawNodeList(t, now); else drawDish(t, now);
    }
    if (!s_look) {
        scanlines(t, COL_X, STRIP_Y, COL_W, STRIP_H);
        scanlines(t, DISH_CX - DISH_R, DISH_CY - DISH_R, 2 * DISH_R + 1, 2 * DISH_R + 1);
    }
    uiLoraChatBrief(t, now, tabsY(), TABS_H);
}

LoraHomeHit uiLoraHomeHit(TFT_eSPI& t, int x, int y) {
    if (y < MeshUi::headH() + 2) return x >= 236 ? LoraHomeHit::SETTINGS : LoraHomeHit::NONE;
    switch (uiLoraChatHit(t, x, y, tabsY(), TABS_H)) {
        case LoraChatHit::BACK:           return LoraHomeHit::BACK;
        case LoraChatHit::CHANNEL:        return LoraHomeHit::CHANNEL;
        case LoraChatHit::COMPOSE:        return LoraHomeHit::COMPOSE;
        case LoraChatHit::TAB_MESHTASTIC: return LoraHomeHit::TAB_MESHTASTIC;
        case LoraChatHit::TAB_MESHCORE:   return LoraHomeHit::TAB_MESHCORE;
        case LoraChatHit::TAB_DMS:        return LoraHomeHit::TAB_DMS;
        default: break;
    }
    if (y > tabsY() + TABS_H) return y < MeshUi::bar(t, 0, 3).y - 3 ? LoraHomeHit::CHAT : LoraHomeHit::NONE;
    // A dot on the dish: the nearest within reach. PLAIN and CHATS have no
    // dish, and the dots left from FANCY must not catch a tap on the list.
    if (s_look > 1) return LoraHomeHit::NONE;
    const int dx0 = x - DISH_CX, dy0 = y - DISH_CY;
    if (dx0 * dx0 + dy0 * dy0 > (DISH_R + DOT_REACH) * (DISH_R + DOT_REACH)) return LoraHomeHit::NONE;
    int best = -1, bestD = DOT_REACH * DOT_REACH + 1;
    for (uint8_t i = 0; i < s_dotN; i++) {
        const int ddx = x - s_dots[i].x, ddy = y - s_dots[i].y, d = ddx * ddx + ddy * ddy;
        if (d < bestD) { bestD = d; best = i; }
    }
    if (best < 0) return LoraHomeHit::NONE;
    const Dot& d = s_dots[best];
    s_ringX = d.x; s_ringY = d.y; s_ringAt = millis();
    if (d.proto == Lora::Proto::MESHTASTIC && d.id && d.id <= 0xFFFFFFFFull) {
        s_tapPeer = (uint32_t)d.id; s_tapProto = d.proto;
        return LoraHomeHit::RADAR_DOT;
    }
    // A MeshCore dot: its row's id is the key's first eight bytes, the
    // conversation the first four. Only a contact can be messaged.
    const uint32_t peer = (uint32_t)(d.id >> 32);
    if (d.proto == Lora::Proto::MESHCORE && peer && Lora::dmHasKey(Lora::Proto::MESHCORE, peer)) {
        s_tapPeer = peer; s_tapProto = d.proto;
        return LoraHomeHit::RADAR_DOT;
    }
    uiLoraChatSay("NOT A CONTACT YET", millis());
    return LoraHomeHit::NONE;
}

#endif  // (SQUACH_LORA && TDECK_PLUS) || SQUACH_LORA_FAKE
