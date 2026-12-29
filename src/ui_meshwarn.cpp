// SquachWatch-CYD — the SquachMesh consent gate. See include/ui_meshwarn.h.
#include "ui_meshwarn.h"

#if SQUACH_MESH

#include "mesh_ui.h"
#include "theme.h"
#include "settings.h"
#include "detection.h"
#include <Arduino.h>
#include <algorithm>

namespace {

// Written as paragraphs rather than one block so the wrap can breathe, and
// so the order is an argument: what goes out, what anybody can do with it,
// and which half of the feature is harmless.
//
// Every number here is real. 1.5 seconds is ADV_MS in detection.cpp; the
// address is the stable public one (see the note in include/squachmesh.h --
// it stays stable because ignoring a specific peer needs something stable to
// key on); the name and appearance are literally what the payload carries.
// If any of those change, this text is wrong and has to change with them.
//
// Messages added one line, and the rest got shorter to make room for it. A
// message's words are encrypted; the fact of sending one is not -- the frame
// rides in a scan response anyone can see for thirty seconds (SEND_MS in
// meshtalk.cpp). That is a real disclosure and it goes on this screen, not in
// a menu note somebody may never read.
const char* const PARAS[] = {
    "TRANSMIT broadcasts a Bluetooth advert every 1.5 seconds, carrying a fixed address that never changes and your Squachy's name and outfit.",
    "Anyone nearby with a scanner can log that address with a time and a place. Because it never changes, those sightings join up into a record of where you have been.",
    "The same trick this device warns you about.",
    "Messages are encrypted. That you sent one is not.",
    "DETECT only listens. It broadcasts nothing.",
};
const uint8_t PARA_N = sizeof(PARAS) / sizeof(PARAS[0]);

#if !defined(SQW_SMALL)
// The same facts with room for a picture each: what it is, then why.
struct Fact { uint8_t pic; const char *head, *body; };
const Fact FACTS[] = {
    { Theme::BI_SCAN,   "TRANSMIT says you are here", "Every 1.5 seconds: an address that never changes, your Squachy's name and his outfit." },
    { Theme::BI_WARN,   "Anyone near can write it down", "It adds up to a record of where you have been: the very trick this board warns you about." },
    { Theme::BI_BUBBLE, "Words are encrypted. Sending them shows.", nullptr },
    { Theme::BI_CHECK,  "DETECT only listens. It sends nothing.", nullptr },
};
#endif

// The small screens read it a page at a time: whole paragraphs, as many as
// fit above the buttons.
uint8_t s_page = 0;

const int BTN_GAP = 18;
int btnW() { return 92; }
int btnH() { return 22; }

// Buttons sit a fixed distance off the bottom, and both drawing and hit
// testing come through here so they cannot drift apart -- the same reason
// every other two-part control in this codebase shares its geometry.
void buttonGeom(TFT_eSPI& t, int& yesX, int& noX, int& y) {
    const int w = t.width(), h = t.height();
    const int total = btnW() * 2 + BTN_GAP;
    yesX = (w - total) / 2;
    noX  = yesX + btnW() + BTN_GAP;
    // NO first there: it is where the cursor starts.
    if (Theme::compact()) { const int a = yesX; yesX = noX; noX = a; }
    y    = h - btnH() - 4;
}

// Which page paragraph `p` is on, and how many there are.
uint8_t pageOf(TFT_eSPI& t, uint8_t p) {
    const int lineH = t.fontHeight() + 1, room = t.height() - btnH() - 6 - 32;
    int y = 0; uint8_t page = 0;
    char lines[8][48];
    for (uint8_t i = 0; i <= p && i < PARA_N; i++) {
        const int hgt = Theme::wrapText(t, PARAS[i], t.width() - 12, lines, 8) * lineH;
        if (y && y + hgt > room) { page++; y = 0; }
        if (i == p) return page;
        y += hgt + 3;
    }
    return page;
}
uint8_t pages(TFT_eSPI& t) { return (uint8_t)(pageOf(t, PARA_N - 1) + 1); }

void drawPaged(TFT_eSPI& t) {
    const int w = t.width(), h = t.height();
    t.setTextWrap(false);
    t.setTextFont(1);
    t.setTextSize(1);
    const uint8_t n = pages(t);
    if (s_page >= n) s_page = 0;
    int yesX, noX, by;
    buttonGeom(t, yesX, noX, by);
    Theme::textPanel(t, 17, by - 3 - 17);
    char head[28];
    snprintf(head, sizeof head, "SQUACHMESH  %u OF %u", (unsigned)s_page + 1, (unsigned)n);
    Theme::titleStrip(t, head);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor(6, 21);
    t.print("THIS MAKES YOU TRACKABLE");
    int y = 32;
    t.setTextColor(Theme::WHITE, Theme::BG);
    for (uint8_t p = 0; p < PARA_N; p++) {
        if (pageOf(t, p) != s_page) continue;
        char lines[8][48];
        const uint8_t k = Theme::wrapText(t, PARAS[p], w - 12, lines, 8);
        for (uint8_t i = 0; i < k; i++) { t.setCursor(6, y); t.print(lines[i]); y += t.fontHeight() + 1; }
        y += 3;
    }
    const bool last = s_page + 1 >= n;
    if (last) {
        t.setTextColor(Theme::CYAN, Theme::BG);
        t.setCursor(6, by - 14);
        t.print("Turn on SquachMesh?");
    }
    Theme::drawPageButton(t, noX,  by, btnW(), btnH(), "NO", false);
    Theme::drawPageButton(t, yesX, by, btnW(), btnH(), last ? "YES" : "NEXT", false);
    (void)h;
}

} // namespace

void uiMeshWarnInit(TFT_eSPI& t) {
    s_page = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiMeshWarnTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    if (Theme::compact()) {
        Theme::Palette saved = Theme::dimPaletteForOverlay(150);
        Theme::drawActiveBackground(t, now, 0, t.height(), eng, advance);
        Theme::restorePalette(saved);
        Theme::dimRegion(t, 0, 0, t.width(), t.height(), 110);
        drawPaged(t);
        return;
    }
#if !defined(SQW_SMALL)
    const int w = t.width(), top = MeshUi::headH(), by = MeshUi::bar(t, 0, 1).y;
    const bool big = Theme::large();
    MeshUi::page(t, now, top);
    MeshUi::header(t, "SQUACHMESH", nullptr, Theme::BI_SQUAD);
    // What it comes down to, on a strip of its own.
    const int sh = big ? 30 : 20;
    t.fillRect(0, top, w, sh, Theme::AMBER);
    t.setTextColor(Theme::BLACK);
    t.setTextFont(1); t.setTextSize(2);
    if (t.textWidth("THIS MAKES YOU TRACKABLE") > w - 8) MeshUi::textOn(t);
    t.setCursor((w - t.textWidth("THIS MAKES YOU TRACKABLE")) / 2, top + (sh - t.fontHeight()) / 2 + 1);
    t.print("THIS MAKES YOU TRACKABLE");

    const int y = top + sh + 4, room = by - 4 - y;
    // The biggest letters that leave all four facts on the page. step 3: big
    // headline over font 2; 2: font 2 over font 2; 1: font 2 over the small
    // face; 0: the small face for both, for 240x240.
    auto letters = [&](int step, bool head) {
        t.setTextFont(step >= 2 || (step == 1 && head) ? 2 : 1);
        t.setTextSize(step == 3 && head ? 2 : 1);
    };
    int gap = 3;
    for (int step = big ? 3 : 1, draw = 0; step >= 0; ) {
        const int is = step >= 2 ? 2 : 1, tx = 14 + 14 * is, tw = w - tx - 10;
        int yy = y;
        for (const Fact& f : FACTS) {
            char hr[2][48], r[6][48];
            const int y0 = yy;
            letters(step, true);
            const int fh1 = t.fontHeight() + (step ? 0 : 1);
            const uint8_t hn = Theme::wrapText(t, f.head, tw - 4, hr, 2);
            const int hh = hn * fh1;
            letters(step, false);
            const int m = std::min(47 * t.textWidth("M"), tw), lh = t.fontHeight() + (step >= 2 ? 0 : 1);
            const uint8_t n = f.body ? Theme::wrapText(t, f.body, m, r, 6) : 0;
            const int fh = std::max(2 + hh + n * lh + (n ? 4 : 3), 14 * is + 2);
            if (draw) {
                t.fillRoundRect(4, y0, w - 8, fh, 6, MeshUi::face());
                Theme::picture(t, f.pic, 12, y0 + (fh - 14 * is) / 2, is, f.pic == Theme::BI_CHECK ? Theme::GREEN : f.pic == Theme::BI_WARN ? Theme::AMBER : Theme::CYAN);
                const int ty = y0 + (fh - hh - n * lh) / 2;
                t.setTextColor(Theme::W95_LIGHT);
                for (uint8_t i = 0; i < n; i++) { t.setCursor(tx + 6, ty + hh + i * lh); t.print(r[i]); }
                letters(step, true);
                t.setTextColor(step ? Theme::WHITE : Theme::VAPOR_YELLOW);
                for (uint8_t i = 0; i < hn; i++) { t.setCursor(tx + 6, ty + i * fh1); t.print(hr[i]); }
            }
            yy += fh + gap;
        }
        if (draw) break;
        const int left = room - (yy - gap - y);
        if (left >= 0 || !step) { gap += std::max(0, std::min(left / 4, 16)); draw = 1; }
        else step--;
    }
    t.setTextFont(1);
    t.setTextSize(1);
    // NO is not the quiet one. A consent dialog whose decline is styled as
    // the lesser option is doing the opposite of what it is for, so both are
    // the same size and neither is preselected.
    MeshUi::button(t, MeshUi::bar(t, 0, 2), "NO");
    MeshUi::button(t, MeshUi::bar(t, 1, 2), "YES");
#endif
}

bool uiMeshWarnNext(TFT_eSPI& t) {
    if (!Theme::compact() || s_page + 1 >= pages(t)) return false;
    s_page++;
    return true;
}

MeshWarnHit uiMeshWarnHitTest(TFT_eSPI& t, int x, int y) {
    if (!Theme::compact()) return MeshUi::bar(t, 0, 2).has(x, y) ? MeshWarnHit::NO : MeshUi::bar(t, 1, 2).has(x, y) ? MeshWarnHit::YES : MeshWarnHit::NONE;
    int yesX, noX, by;
    buttonGeom(t, yesX, noX, by);
    const int SLOP = 0;
    if (y < by - SLOP || y > by + btnH() + SLOP) return MeshWarnHit::NONE;
    if (x >= yesX - SLOP && x <= yesX + btnW() + SLOP) return MeshWarnHit::YES;
    if (x >= noX  - SLOP && x <= noX  + btnW() + SLOP) return MeshWarnHit::NO;
    return MeshWarnHit::NONE;
}

#endif // SQUACH_MESH
