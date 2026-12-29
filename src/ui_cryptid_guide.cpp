// SquachWatch-CYD — the CRYPTID FIELD GUIDE. See ui_cryptid_guide.h.
#include "ui_cryptid_guide.h"

#include "mesh_ui.h"
#include "pet.h"
#include "squachy.h"
#include "theme.h"
#include <algorithm>
#include <math.h>

using MeshUi::Rect;

static void pine(TFT_eSPI& t, int cx, int base, int h, uint16_t c) {
    const int w = h * 38 / 100;
    for (int j = 0; j < 4; j++) {
        const int top = base - h + j * h / 6, half = w * (j + 2) / 10;
        t.fillTriangle(cx, top, cx - half, top + h / 3, cx + half, top + h / 3, c);
    }
    t.fillRect(cx - h / 30, base - h / 5, h / 15 + 1, h / 5, c);
}
// The woods at night, and whatever is in them: two red eyes between the
// trunks until he has been found, and him in front of the moon after.
static void woods(TFT_eSPI& t, const Rect& r, uint32_t now, bool found) {
    static const uint16_t SKY[5] = { 0x000A, 0x200A, 0x480A, 0x700A, 0x912A };
    const uint16_t far = 0x200A, near = Theme::BLACK;
    const int foot = r.y + r.h, land = r.h / 5, mr = r.h / 6, mx = r.x + r.w * 58 / 100, my = r.y + r.h * 34 / 100;
    for (int i = 0; i < 5; i++) t.fillRect(r.x, r.y + i * r.h / 5, r.w, r.h / 5 + 1, SKY[i]);
    for (int i = 0; i < 11; i++) t.drawPixel(r.x + 3 + (i * 67 + 13) % (r.w - 6), r.y + 3 + (i * 41 + 7) % (r.h / 2), Theme::WHITE);
    t.fillCircle(mx, my, mr + mr / 4, 0x912A);
    t.fillCircle(mx, my, mr, 0xFFF5);
    t.fillCircle(mx - mr / 3, my - mr / 4, mr / 5, 0xDED0);
    t.fillCircle(mx + mr / 3, my + mr / 3, mr / 7, 0xDED0);
    const int fh = r.h * 34 / 100, step = std::max(6, fh * 30 / 100);
    for (int x = r.x + fh / 6; x < r.x + r.w - fh / 6; x += step) pine(t, x, foot - land / 2, fh - (x * 7) % 5 * fh / 30, far);
    t.fillRect(r.x, foot - land, r.w, land, far);
    if (!found && now % 3600 > 180) {                      // they blink
        const int ex = r.x + r.w * 46 / 100, ey = foot - land - r.h / 14, er = std::max(1, r.h / 40);
        for (int k = -1; k <= 1; k += 2) {
            t.fillCircle(ex + k * er * 3, ey, er + 1, 0x7800);
            t.fillCircle(ex + k * er * 3, ey, er, Theme::RED);
        }
    }
    static const uint8_t AT[5][2] = { { 0, 82 }, { 22, 54 }, { 72, 50 }, { 100, 90 }, { 86, 62 } };
    for (const auto& p : AT) {
        const int h = r.h * p[1] / 100, half = h * 19 / 100 + 1;
        pine(t, std::min(std::max(r.x + r.w * p[0] / 100, r.x + half), r.x + r.w - half), foot, h, near);
    }
    t.fillRect(r.x, foot - land / 3, r.w, land / 3, near);
    for (int i = 0; i < 7; i++) {                          // and what the place is named for
        const uint32_t a = now / 8 + i * 700;
        if (a / 90 % 5 == 0) continue;
        const int fx = r.x + 6 + (int)((a / 9 + i * 53) % (r.w - 12)), fy = foot - r.h / 8 - (i * 29) % (r.h / 3) + (int)(4 * sinf(a / 60.0f));
        t.fillRect(fx, fy, r.h > 130 ? 2 : 1, r.h > 130 ? 2 : 1, 0xEFE8);
    }
    if (found) Pet::drawMothman(t, mx - mr / 2, my + mr / 3 + (int)(3 * sinf(now / 500.0f)), std::max(1, r.h / 60), now);
    t.drawRect(r.x, r.y, r.w, r.h, MeshUi::face(150));
}

static int buttons() { return Squachy::mothmanUnlocked() && !Squachy::jailed() ? 2 : 1; }   // no EQUIP while serving time

void uiCryptidGuideDraw(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height(), top = MeshUi::headH(), foot = MeshUi::bar(t, 0, 1).y;
    const bool found = Squachy::mothmanUnlocked(), port = h > w, tiny = Theme::compact();
    const int gap = tiny ? 2 : 5;
    MeshUi::page(t, now, top);
    MeshUi::header(t, "FIELD GUIDE", found ? "1 OF 1 FOUND" : "0 OF 1 FOUND", Theme::BI_HUNT);

    Rect r = { 4, (int16_t)(top + gap), (int16_t)(port ? w - 8 : w * 45 / 100), (int16_t)(foot - top - 2 * gap) };
    if (port) r.h = r.h * 48 / 100;
    woods(t, r, now, found);

    const int x = port ? 4 : r.x + r.w + 4, tw = w - 4 - x, cx = x + tw / 2, end = foot - gap;
    int y = port ? r.y + r.h + gap + 2 : r.y + (tiny ? 0 : 6);
    const int nh = tiny ? 14 : Theme::large() ? 36 : 26;
    MeshUi::key(t, x, y, tw, nh, found ? "MOTHMAN" : "NOT FOUND YET", false, found ? Theme::RED : Theme::W95_LIGHT, 2);
    y += nh + (tiny ? 3 : 8);
    auto say = [&](const char* s, uint16_t c) {
        MeshUi::textOn(t);
        if (y + t.fontHeight() <= end) y = MeshUi::words(t, cx, y, tw - 6, s, c, 3) + (tiny ? 2 : 7);
    };
    say("Lives in FIREFLIES, the background.", Theme::CYAN);
    if (found) {
        say("Tap him to power him up.", Theme::WHITE);
        say("Brought you MOTH HOOD and RED WINGS.", Theme::VAPOR_YELLOW);
    } else say("Red eyes in the trees? Tap them, quick.", Theme::WHITE);
    t.setTextFont(1);
    const int n = buttons();
    MeshUi::button(t, MeshUi::bar(t, 0, n), "< BACK");
    if (n > 1) MeshUi::button(t, MeshUi::bar(t, 1, n), "EQUIP");
}

CryptidHit uiCryptidGuideHit(TFT_eSPI& t, int x, int y) {
    const int n = buttons();
    if (MeshUi::bar(t, 0, n).has(x, y)) return CryptidHit::BACK;
    return n > 1 && MeshUi::bar(t, 1, n).has(x, y) ? CryptidHit::EQUIP : CryptidHit::NONE;
}
