// SquachWatch-CYD — the SQUACHY-DEX screen. See ui_dex.h.
#include "ui_dex.h"
#include "dex.h"
#include "theme.h"
#include "detection.h"
#include "clock.h"
#include "mesh_ui.h"
#include "plain_words.h"
#include <Arduino.h>
#include <string.h>

namespace {

using MeshUi::Rect;
int8_t s_card = -1;   // the entry whose card is up, or -1 for the index

bool caught(const DetectionEngine& eng, DetectionType t) { return eng.lifetimeTypeCount(t) > 0; }

// A card's panels: a step off the page, `edge` round the one with its picture.
uint16_t panelFill() { return MeshUi::face(); }
void panel(TFT_eSPI& t, int x, int y, int w, int h, uint16_t edge = 0) {
    t.fillRoundRect(x, y, w, h, 6, panelFill());
    if (edge) t.drawRoundRect(x, y, w, h, 6, edge);
}

// ---- the index -----------------------------------------------------------
// As many across as leaves them near square, down to the row of buttons.
Rect tileAt(int w, int h, int i) {
    const int cols = h < 200 ? 6 : w > h ? 5 : w < 200 ? 3 : 4, rows = (Dex::ENTRIES + cols - 1) / cols;
    const int gap = h < 200 ? 2 : 4, top = MeshUi::headH() + (h < 200 ? 2 : 5);
    const int cw = (w - 8 + gap) / cols, ch = (MeshUi::bar(w, h, 0, 1).y - (h < 200 ? 1 : 5) - top + gap) / rows;
    return { (int16_t)((w - cols * cw + gap) / 2 + i % cols * cw), (int16_t)(top + i / cols * ch), (int16_t)(cw - gap), (int16_t)(ch - gap) };
}

void starsText(Dex::Rarity r, char* out) {
    const uint8_t n = Dex::stars(r);
    for (uint8_t i = 0; i < 3; i++) out[i] = i < n ? '*' : '.';
    out[3] = 0;
}

void drawIndex(TFT_eSPI& t, int w, int h, const DetectionEngine& eng) {
    char sub[24];
    snprintf(sub, sizeof sub, w < 300 ? "%u OF %u" : "%u OF %u CAUGHT", (unsigned)uiDexCaught(eng), (unsigned)Dex::ENTRIES);
    MeshUi::header(t, "SQUACHY-DEX", sub, Theme::BI_STAR);
    for (uint8_t i = 0; i < Dex::ENTRIES; i++) {
        const Rect r = tileAt(w, h, i);
        const DetectionType type = Dex::typeAt(i);
        const bool have = caught(eng, type);
        MeshUi::device(t, r, type, !have ? "???" : r.w >= 72 ? Plain::shortName(type) : Dex::shortName(type), Theme::colorFor(type), have);
        // How rare it is, one dot to three, in the corner.
        if (have && r.h > 30) for (int k = Dex::stars(Dex::rarity(type)); k-- > 0; ) t.fillRect(r.x + r.w - 7 - k * 5, r.y + 4, 3, 3, Theme::AMBER);
    }
    MeshUi::button(t, MeshUi::bar(t, 0, 1), "< BACK");
}

// ---- a card --------------------------------------------------------------
void drawRow(TFT_eSPI& t, int x, int y, int w, const char* k, const char* v, uint16_t kc, uint16_t vc) {
    t.setTextColor(kc, panelFill());
    t.setCursor(x, y);
    t.print(k);
    t.setTextColor(vc, panelFill());
    t.setCursor(x + w - t.textWidth(v), y);
    t.print(v);
}

// "SEP 03" or "--"; today reads as the time.
void when(uint32_t epoch, char* out, size_t n) {
    if (!epoch) { snprintf(out, n, "--"); return; }
    Clock::formatEpochStamp(epoch, out, n);
    Clock::stampAsSet(out, n);
}

void drawCard(TFT_eSPI& t, int w, int h, const DetectionEngine& eng) {
    const DetectionType type = Dex::typeAt((uint8_t)s_card);
    const bool have = caught(eng, type);
    const uint16_t col  = have ? Theme::colorFor(type) : Theme::W95_SHADOW;
    const uint16_t text = have ? Theme::WHITE : Theme::W95_LIGHT, key = have ? Theme::CYAN : Theme::W95_LIGHT;
    const Rect bar = MeshUi::bar(t, 0, 3);
    const Dex::Record& rec = Dex::record(type);

    // Heading: number, name (or ?????), rarity.
    char head[24], sub[24], st[4];
    starsText(Dex::rarity(type), st);
    snprintf(head, sizeof head, "%02u %s", (unsigned)(s_card + 1), have ? Plain::shortName(type) : "?????");
    snprintf(sub, sizeof sub, "%s %s", st, Dex::rarityName(Dex::rarity(type)));
    MeshUi::header(t, head, sub, Theme::BI_STAR);

    Theme::bodyFontOn(t);
    const int lh = t.fontHeight() + 2;
    const bool wide = w > h;
    const int top = MeshUi::headH() + (Theme::compact() ? 2 : 5);
    const int bottom = bar.y - (Theme::compact() ? 1 : 5);

    // Left (or top): the icon in a box, and the record under it.
    // A third of the width and a bit under a third of the height: 104x74 on
    // the 2.8", 160x99 on the 3.5", so the icon grows with the panel.
    const int boxW = wide ? w / 3 : w - 8;
    // A compact screen (240x135) has 71 rows between the heading and the
    // buttons: a shorter icon box, three of the five records, and the lore
    // cut to what fits beside them.
    const bool tiny = Theme::compact();
    const int boxH = tiny ? 26 : wide ? (h * 31) / 100 : 60;
    const int bx = 4, by = top;
    panel(t, bx, by, boxW, boxH, col);
    const int s = (boxW < boxH ? boxW : boxH) / 2 - 8;
    Theme::drawTypeIcon(t, type, bx + boxW / 2, by + boxH / 2, s);
    if (!have) {
        for (int ly = by + 1; ly < by + boxH - 1; ly += 2) t.drawFastHLine(bx + 1, ly, boxW - 2, panelFill());
        const char* nyc = "NOT CAUGHT";
        t.setTextColor(Theme::VAPOR_PINK, panelFill());
        t.setCursor(bx + (boxW - t.textWidth(nyc)) / 2, by + boxH / 2 - 4);
        t.print(nyc);
    }
    t.setTextColor(Theme::W95_LIGHT, panelFill());
    if (have || !tiny) t.setCursor(bx + boxW - t.textWidth(Dex::kind(type)) - 5, by + boxH - t.fontHeight() - 3);
    if (have || !tiny) t.print(Dex::kind(type));
    if (have && Dex::nemesis(eng) == type) {
        // The type he has caught most: his sworn enemy, stamped on the card.
        t.setTextColor(Theme::RED, panelFill());
        t.setCursor(bx + 5, by + boxH - t.fontHeight() - 3);
        t.print("NEMESIS");
    }

    // The record, in a panel of its own under the icon; and the text column
    // in one beside it (or below, in portrait), sized from what it holds.
    const int recH = (tiny ? 3 : 5) * lh + 6;
    panel(t, bx, by + boxH + 3, boxW, recH);
    int ry = by + boxH + 3 + 4;
    const int rx = bx + 5, rw = boxW - 10;
    char v[16];
    snprintf(v, sizeof v, "%lu", (unsigned long)eng.lifetimeTypeCount(type));
    drawRow(t, rx, ry, rw, "CAUGHT", have ? v : "0", key, text); ry += lh;
    when(rec.firstEpoch, v, sizeof v);
    if (!tiny) { drawRow(t, rx, ry, rw, "FIRST", have ? v : "--", key, text); ry += lh; }
    when(rec.lastEpoch, v, sizeof v);
    drawRow(t, rx, ry, rw, "LAST", have ? v : "--", key, text); ry += lh;
    if (rec.bestRssi > -128) snprintf(v, sizeof v, tiny ? "%d" : "%d dBm", (int)rec.bestRssi); else snprintf(v, sizeof v, "--");
    drawRow(t, rx, ry, rw, "CLOSEST", have ? v : "--", key, text); ry += lh;
    snprintf(v, sizeof v, "%u", (unsigned)rec.night);
    if (!tiny) { drawRow(t, rx, ry, rw, "AT NIGHT", have ? v : "--", key, text); ry += lh; }

    // Right (or below): two panels. The lore (or, uncaught, its blanked
    // shape) in one sized to its lines; where it lives and what Squachy says
    // in a second that takes the rest of the height.
    const int px = wide ? bx + boxW + 4 : 4;
    const int pw = wide ? w - px - 4 : w - 8;
    const int py = wide ? top : ry + 4;
    const int tx = px + 6, tw = pw - 12;
    char lines[8][48];
    uint8_t n;

    // First panel.
    int ty = py + 3;
    if (have) {
        n = Theme::wrapText(t, Dex::lore(type), tw, lines, wide ? 8 : 4);
        if (tiny && n > (bottom - py - 6) / lh) n = (uint8_t)((bottom - py - 6) / lh);
        panel(t, px, py, pw, n * lh + 6);
        t.setTextColor(Theme::WHITE, panelFill());
        for (uint8_t i = 0; i < n && ty + lh <= bottom; i++) { t.setCursor(tx, ty); t.print(lines[i]); ty += lh; }
    } else {
        // Blanked lore: the shape of a paragraph, none of the words.
        n = wide ? 4 : 2;
        panel(t, px, py, pw, n * lh + 6);
        for (uint8_t i = 0; i < n && ty + lh <= bottom; i++) {
            const int len = (i == n - 1 ? tw / 2 : tw) - 6;
            for (int x = tx; x < tx + len; x += 8) t.fillRect(x, ty + 1, 6, 6, Theme::W95_SHADOW);
            ty += lh;
        }
    }

    // Second panel, sized to what it holds: where it lives (or the hint),
    // what Squachy says, and the radio it uses as a tag in the corner.
    const int p2y = py + n * lh + 6 + 3;
    char hab[2][48], say[2][48];
    const uint8_t nh = Theme::wrapText(t, have ? Dex::habitat(type) : Dex::hint(type), tw, hab, 2);
    const uint8_t ns = Theme::wrapText(t, Dex::quip(type), tw, say, 2);
    int p2h = 3 + lh + nh * lh + 3 + lh + ns * lh + 3 + lh + 3;
    if (p2y + p2h > bottom) p2h = bottom - p2y;
    if (p2h >= 2 * lh + 6) {
        panel(t, px, p2y, pw, p2h);
        const int p2b = p2y + p2h;
        ty = p2y + 3;
        t.setTextColor(Theme::CYAN, panelFill()); t.setCursor(tx, ty); t.print(have ? "HABITAT" : "HINT"); ty += lh;
        t.setTextColor(Theme::W95_LIGHT, panelFill());
        for (uint8_t i = 0; i < nh && ty + lh <= p2b; i++) { t.setCursor(tx, ty); t.print(hab[i]); ty += lh; }
        ty += 3;
        if (ty + 2 * lh <= p2b) {
            t.setTextColor(Theme::CYAN, panelFill()); t.setCursor(tx, ty); t.print("SQUACHY SAYS"); ty += lh;
            t.setTextColor(Theme::AMBER, panelFill());
            for (uint8_t i = 0; i < ns && ty + lh <= p2b; i++) { t.setCursor(tx, ty); t.print(say[i]); ty += lh; }
        }
        if (ty + lh <= p2b - 3) {
            t.setTextColor(Theme::VAPOR_PINK, panelFill());
            t.setCursor(tx, p2b - t.fontHeight() - 3);
            t.print(Dex::radio(type));
        }
    }

    Theme::bodyFontOff(t);
    static const char* const B[3] = { "< BACK", "<", ">" };
    for (uint8_t i = 0; i < 3; i++) MeshUi::button(t, MeshUi::bar(t, i, 3), B[i]);
}

}  // namespace

void uiDexInit(TFT_eSPI& t) {
    s_card = -1;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiDexOpenCard(uint8_t entry) { s_card = entry < Dex::ENTRIES ? (int8_t)entry : -1; }

uint8_t uiDexCaught(const DetectionEngine& eng) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < Dex::ENTRIES; i++) if (caught(eng, Dex::typeAt(i))) n++;
    return n;
}

void uiDexTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool) {
    MeshUi::page(t, now, MeshUi::headH());
    if (s_card < 0) drawIndex(t, t.width(), t.height(), eng);
    else            drawCard(t, t.width(), t.height(), eng);
}

uint8_t uiDexStops(int screenW, int screenH, int16_t* xs, int16_t* ys, uint8_t cap) {
    uint8_t n = 0;
    auto add = [&](int x, int y) { if (n < cap) { xs[n] = (int16_t)x; ys[n] = (int16_t)y; n++; } };
    if (s_card < 0) for (int i = 0; i < Dex::ENTRIES; i++) { const Rect r = tileAt(screenW, screenH, i); add(r.x + r.w / 2, r.y + r.h / 2); }
    // On a card: the next one, the last one, and back to the index.
    for (int i = s_card < 0 ? 0 : 2; i >= 0; i--) { const Rect r = MeshUi::bar(screenW, screenH, (uint8_t)i, s_card < 0 ? 1 : 3); add(r.x + r.w / 2, r.y + r.h / 2); }
    return n;
}

DexTap uiDexHitTest(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    if (s_card < 0) {
        if (MeshUi::bar(t, 0, 1).has(x, y)) return DexTap::BACK;
        for (int i = 0; i < Dex::ENTRIES; i++) if (tileAt(screenW, screenH, i).has(x, y)) { s_card = (int8_t)i; return DexTap::HANDLED; }
        return DexTap::NONE;
    }
    if (MeshUi::bar(t, 0, 3).has(x, y)) { s_card = -1; return DexTap::HANDLED; }
    const int by = MeshUi::bar(t, 1, 3).has(x, y) ? Dex::ENTRIES - 1 : MeshUi::bar(t, 2, 3).has(x, y) ? 1 : 0;
    if (!by) return DexTap::NONE;
    s_card = (int8_t)((s_card + by) % Dex::ENTRIES);
    return DexTap::HANDLED;
}
