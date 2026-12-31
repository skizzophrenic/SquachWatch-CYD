// SquachWatch-CYD — the SQUAD screen. See include/ui_squad.h.
#include "ui_squad.h"
#include "mesh_ui.h"
#include "cold_ram.h"

#if SQUACH_MESH
#include "theme.h"
#include "squachy.h"
#include "squachmesh.h"
#include "meshtalk.h"
#include "settings.h"
#include "detection.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace MeshUi {
uint16_t face(uint8_t much) { return Theme::blend(Theme::BG, Theme::PURPLE, much); }
#if defined(SQW_SMALL)
int headH() { return 18; }
#else
int headH() { return Theme::large() ? 38 : 28; }
#endif
int header(TFT_eSPI& t, const char* title, const char* sub, uint8_t pic, int to) {
    const int w = t.width(), h = headH();
    int x = 8;
    t.fillRect(0, 0, w, h - 2, face(100));
    for (int i = 0; i < 8; i++)                       // pink into cyan
        t.fillRect(i * w / 8, h - 2, w / 8 + 1, 2, Theme::blend(Theme::VAPOR_PINK, Theme::CYAN, i * 36));
    if (pic != Theme::BI_NONE && h > 20) { Theme::picture(t, pic, x - 1, (h - 15) / 2, 1, Theme::VAPOR_PINK); x += 20; }
    t.setTextWrap(false);
    t.setTextFont(1);
    t.setTextSize(h < 20 ? 1 : 2);
    t.setTextColor(Theme::WHITE);
    t.setCursor(x, (h - t.fontHeight()) / 2);
    t.print(title);
    x += t.textWidth(title) + 8;
    if (sub) {
        textOn(t, h);
        if (x + t.textWidth(sub) > (to ? to : w) - 4) { t.setTextFont(1); }
        if (x + t.textWidth(sub) <= (to ? to : w) - 4) {
            t.setTextColor(Theme::CYAN);
            t.setCursor(x, (h - t.fontHeight()) / 2 + (h > 20 ? 1 : 0));
            t.print(sub);
        }
    }
    t.setTextFont(1); t.setTextSize(1);
    return h;
}
void page(TFT_eSPI& t, uint32_t now, int y0) {
    const int w = t.width(), h = t.height(), d = h - y0;
    t.fillRect(0, y0, w, d, Theme::BG);
#if !defined(SQW_SMALL)
    if (Settings::serious()) return;
    const uint16_t c = face(80);
    for (int i = -6; i <= 6; i++) t.drawLine(w / 2 + i * w / 13, y0, w / 2 + i * w * 2 / 5, h, c);
    for (int k = 0; k < 6; k++) {                      // rows of it, coming this way
        const int f = k * 512 + (int)(now % 4096u) / 8;
        t.drawFastHLine(0, y0 + (int)((int32_t)d * (f >> 4) / 192 * (f >> 4) / 192), w, c);
    }
#endif
}

// Is a step's face on, at most `room` rows of it.
static bool step(TFT_eSPI& t, uint8_t lvl, int room) {
#if defined(SQW_SMALL)
    const bool two = false;
#else
    const bool two = lvl == 1 && room >= 17 && Theme::fontDelta(Settings::FontKind::TEXT) >= 0;
#endif
    t.setTextFont(two ? 2 : 1);
    t.setTextSize(lvl > 1 ? lvl : 1);
    return lvl != 1 || two;
}
void textOn(TFT_eSPI& t, int room) { if (!step(t, 1, room)) step(t, 0, room); }
// How many rows it takes at that step, or 0 if it will not go.
static uint8_t lay(TFT_eSPI& t, const char* s, int in, int h, uint8_t lvl, char (*rows)[48]) {
    if (!step(t, lvl, h)) return 0;
    const int lh = t.fontHeight();
    if (lh > h) return 0;
    if (t.textWidth(s) <= in) { snprintf(rows[0], 48, "%s", s); return 1; }
    if (!strchr(s, ' ') || 2 * lh + 2 > h) return 0;
    const uint8_t n = Theme::wrapText(t, s, in, rows, 2);
    size_t got = 0;
    for (uint8_t i = 0; i < n; i++) { if (t.textWidth(rows[i]) > in) return 0; got += strlen(rows[i]) + 1; }
    return got > strlen(s) ? n : 0;
}
uint8_t fit(TFT_eSPI& t, const char* s, int w, int h, uint8_t size) {
    char rows[2][48];
    while (size && !lay(t, s, w - 4, h, size, rows)) size--;
    return size;
}
void key(TFT_eSPI& t, int x, int y, int w, int h, const char* s, bool lit, uint16_t col, uint8_t size, int inset) {
    const uint16_t fill = lit ? (col ? col : Theme::CYAN) : face();
    t.fillRoundRect(x, y, w, h, h < 16 ? 3 : 6, fill);
    if (!s || !*s) return;
    const int in = w - 4 - inset;
    char rows[2][48];
    uint8_t n = 0;
    for (;; size--) { n = lay(t, s, in, h, size, rows); if (n || !size) break; }     // the biggest letters that fit
    const int lh = t.fontHeight();
    if (!n) {                                          // nothing fits: a word to a row, squeezed
        const char* sp = strchr(s, ' ');
        n = sp && 2 * lh + 2 <= h ? 2 : 1;
        if (n == 2) { snprintf(rows[0], sizeof rows[0], "%.*s", (int)(sp - s), s); snprintf(rows[1], sizeof rows[1], "%s", sp + 1); }
        else snprintf(rows[0], sizeof rows[0], "%s", s);
    }
    t.setTextColor(lit ? Theme::labelOn(fill) : col ? col : Theme::WHITE);
    for (uint8_t i = 0; i < n; i++) {
        const char* r = rows[i];
        const int tw = t.textWidth(r), ry = y + (h - n * lh + (size > 1 ? size : 1)) / 2 + i * lh;
        int rx = x + inset + (w - inset - tw) / 2;
        if (tw <= in) { t.setCursor(rx, ry); t.print(r); continue; }
        rx = x + inset + 3 + std::max(0, (in - 5 * (int)strlen(r)) / 2);   // letters touching
        for (const char* k = r; *k; k++, rx += 5) { const char one[2] = { *k, 0 }; t.setCursor(rx, ry); t.print(one); }
    }
    t.setTextFont(1); t.setTextSize(1);
}
int bubble(TFT_eSPI& t, int x, int yb, int maxW, const char* text, bool mine, uint16_t fill, uint8_t rows) {
    char r[7][48];
    const int fh = t.fontHeight(), lh = fh < 12 ? fh + 1 : fh;
    int in = maxW - 12;
    if (in > 47 * t.textWidth("M")) in = 47 * t.textWidth("M");
    const uint8_t n = Theme::wrapText(t, text, in, r, rows);
    int bw = 0;
    for (uint8_t k = 0; k < n; k++) if (t.textWidth(r[k]) > bw) bw = t.textWidth(r[k]);
    bw += 12;
    const int bh = n * lh + 5, bx = mine ? x - bw : x;
    if (yb < 0) yb = bh - yb;
    const int top = yb - bh;
    t.fillRoundRect(bx, top, bw, bh, 6, fill);
    if (mine) t.fillTriangle(bx + bw - 12, yb - 1, bx + bw - 5, yb - 1, bx + bw + 2, yb + 3, fill);
    else      t.fillTriangle(bx + 12, yb - 1, bx + 5, yb - 1, bx - 2, yb + 3, fill);
    t.setTextColor(Theme::labelOn(fill));
    for (uint8_t k = 0; k < n; k++) { t.setCursor(bx + 6, top + 3 + k * lh); t.print(r[k]); }
    return top;
}
int words(TFT_eSPI& t, int cx, int y, int w, const char* s, uint16_t col, uint8_t rows) {
    char r[6][48];
    const int lh = t.fontHeight() + (t.fontHeight() < 12 ? 2 : 0);
    if (w > 47 * t.textWidth("M")) w = 47 * t.textWidth("M");
    const uint8_t n = Theme::wrapText(t, s, w, r, rows > 6 ? 6 : rows);
    t.setTextColor(col);
    for (uint8_t i = 0; i < n; i++, y += lh) { t.setCursor(cx - t.textWidth(r[i]) / 2, y); t.print(r[i]); }
    return y;
}

void empty(TFT_eSPI& t, uint32_t now, const List& l, const char* says, const char* shorter) {
    const int w = t.width(), foot = bar(t, 0, 1).y - 6, room = foot - l.top;
    const bool him = !Settings::serious() && room >= 110, beside = him && w >= 300 && w > t.height();
    const char* s = room >= 110 ? says : shorter;
    const int side = beside ? w * 36 / 100 : 0;
    textOn(t);
    char probe[7][48];
    const int bh = Theme::wrapText(t, s, std::min(w - side - 24, 47 * t.textWidth("M")), probe, 7) * (t.fontHeight() + 1) + 14;
    if (him) {                                             // his hair and a hat stand higher than he does
        const int tall = beside ? room : room - bh;
        stand(t, nullptr, beside ? side / 2 : w / 2, foot, now, std::min(std::min(tall / 86.0f, (beside ? side : w) / 46.0f), 2.6f));
        textOn(t);
    }
    bubble(t, side + 6, -(l.top + 2), w - side - 12, s, false, face(110), 7);
    t.setTextFont(1);
}

Rect bar(TFT_eSPI& t, uint8_t i, uint8_t n) { return bar(t.width(), t.height(), i, n); }
Rect bar(int sw, int sh, uint8_t i, uint8_t n) {
#if defined(SQW_SMALL)
    const int bh = 20, y = sh - 21;
#else
    const int bh = Theme::large() ? 44 : 34, y = sh - bh - 5;
#endif
    const int w = sw - 8, gap = 6, a = 4 + i * (w + gap) / n, e = 4 + (i + 1) * (w + gap) / n - gap;
    return { (int16_t)a, (int16_t)y, (int16_t)(e - a), (int16_t)bh };
}
void button(TFT_eSPI& t, const Rect& r, const char* label, bool lit) {
    static const struct { const char* s; uint8_t pic; } W[] = {
        { "SEND", Theme::BI_SEND }, { "TYPE", Theme::BI_TYPE }, { "EDIT", Theme::BI_TYPE }, { "FILL", Theme::BI_PEN }, { "HUNT", Theme::BI_HUNT },
        { "HUNTING", Theme::BI_HUNT }, { "ROLL", Theme::BI_DICE }, { "REROLL", Theme::BI_DICE }, { "RANDOM", Theme::BI_DICE }, { "ENTER", Theme::BI_TYPE },
        { "ADD", Theme::BI_PLUS }, { "MEMBER", Theme::BI_CHECK }, { "USE", Theme::BI_CHECK }, { "ACCEPT", Theme::BI_CHECK }, { "MATCHES", Theme::BI_CHECK },
        { "YES", Theme::BI_CHECK }, { "NOW", Theme::BI_CHECK }, { "GOT IT", Theme::BI_CHECK }, { "SAVE MORE", Theme::BI_BATTERY }, { "STATS", Theme::BI_STAR }, { "NEW", Theme::BI_DICE }, { "NAME", Theme::BI_PEN }, { "DONE", Theme::BI_CHECK }, { "OK", Theme::BI_CHECK }, { "NO", Theme::BI_CROSS }, { "SKIP", Theme::BI_CROSS },
        { "DECLINE", Theme::BI_CROSS }, { "CANCEL", Theme::BI_CROSS }, { "FORGET", Theme::BI_CLEAR }, { "INVITE", Theme::BI_HOME }, { "VISITING", Theme::BI_HOME },
        { "LINES", Theme::BI_LOG }, { "SHOW PHRASE", Theme::BI_LOG }, { "REMOVE", Theme::BI_CLEAR }, { "LABEL", Theme::BI_PEN },
        { "RESCAN", Theme::BI_SCAN }, { "EQUIP", Theme::BI_CHECK }, { "INSTALL", Theme::BI_CHECK }, { "REINSTALL", Theme::BI_CHECK } };
    char s[16]; size_t k = 0;                          // "[ SEND ]" -> "SEND"
    for (const char* p = label; *p && k + 1 < sizeof s; p++) if (*p != '[' && *p != ']' && (*p != ' ' || k)) s[k++] = *p;
    while (k && s[k - 1] == ' ') k--;
    s[k] = 0;
    uint8_t pic = Theme::BI_NONE;
    if (!strncmp(s, "MORE", 4)) pic = Theme::BI_LOG;     // "MORE 1/3"
    for (const auto& e : W) if (!strcmp(e.s, s)) pic = e.pic;
    const uint16_t col = pic == Theme::BI_CROSS ? Theme::VAPOR_PINK : pic == Theme::BI_CHECK || pic == Theme::BI_SEND ? Theme::GREEN
                       : pic == Theme::BI_DICE || pic == Theme::BI_PEN ? Theme::VAPOR_YELLOW : pic == Theme::BI_TYPE ? Theme::VAPOR_PINK : 0;
    Theme::drawPicButton(t, r.x, r.y, r.w, r.h, label, lit, pic, col);
}

List list(TFT_eSPI& t, int n, int& scroll, bool tall) {
    const bool small = Theme::compact(), big = Theme::large();
    List l;
    l.gap = small ? 2 : 4;
    l.top = (int16_t)(headH() + (small ? 2 : 5));
    const int room = bar(t, 0, 1).y - (small ? 2 : 5) - l.top + l.gap;
    const int least = tall ? (small ? 22 : big ? 48 : 36) : small ? 16 : big ? 38 : 29;
    l.fit = room / (least + l.gap);
    if (l.fit < 1) l.fit = 1;
    l.rowH = (int16_t)(room / l.fit - l.gap);
    l.n = n;
    l.w = (int16_t)(t.width() - 8 - (n > l.fit ? 8 : 0));
    if (scroll > n - l.fit) scroll = n - l.fit;
    if (scroll < 0) scroll = 0;
    l.first = scroll;
    return l;
}
Rect rowOf(const List& l, int i) {
    return { 4, (int16_t)(l.top + (i - l.first) * (l.rowH + l.gap)), l.w, l.rowH };
}
int rowAt(const List& l, int x, int y) {
    if (y < l.top || x < 0 || x > l.w + 8) return -1;
    const int k = (y - l.top) / (l.rowH + l.gap);
    return k < l.fit && l.first + k < l.n ? l.first + k : -1;
}
void more(const List& l, int& scroll) { scroll = l.first + l.fit >= l.n ? 0 : l.first + l.fit; }
void scrollbar(TFT_eSPI& t, const List& l) {
    if (l.n > l.fit) Theme::drawScrollbar(t, t.width() - 5, l.top, l.fit * (l.rowH + l.gap) - l.gap, l.n, l.fit, l.first);
}
// As much of a line as there is room for.
static void cut(TFT_eSPI& t, int x, int y, const char* s, int w, uint16_t col) {
    char b[64];
    snprintf(b, sizeof b, "%s", s);
    for (size_t n = strlen(b); n && t.textWidth(b) > w; ) b[--n] = 0;
    t.setTextColor(col); t.setCursor(x, y); t.print(b);
}
void card(TFT_eSPI& t, const Rect& r, const char* title, const char* sub, uint16_t subCol,
          uint8_t pic, uint16_t picCol, bool lit, int keep, int lead) {
    const uint16_t fill = lit ? Theme::CYAN : face();
    const bool two = sub && *sub;
    t.fillRoundRect(r.x, r.y, r.w, r.h, r.h < 26 ? 3 : 6, fill);
    int x = r.x + (lead ? lead : r.h < 26 ? 5 : 9);
    if (pic != Theme::BI_NONE && r.h >= 26) {
        const int k = r.h >= 44 ? 2 : 1;
        Theme::picture(t, pic, x, r.y + (r.h - 14 * k) / 2, k, lit ? Theme::BLACK : picCol);
        x += 14 * k + 9;
    }
    const int w = r.x + r.w - 6 - keep - x;
    t.setTextWrap(false);
    textOn(t, two ? r.h / 2 : r.h);
    const int lh = t.fontHeight(), gap = two && lh < 12 ? 2 : 0;
    int y = r.y + (r.h - lh * (two ? 2 : 1) - gap) / 2 + (lh < 12 ? 1 : 0);
    cut(t, x, y, title, w, lit ? Theme::labelOn(fill) : Theme::WHITE);
    if (two) {
        if (t.textWidth(sub) > w) t.setTextFont(1);        // smaller before shorter
        cut(t, x, y + lh + gap + (lh - t.fontHeight()) / 2, sub, w, lit ? Theme::labelOn(fill) : subCol);
    }
    t.setTextFont(1); t.setTextSize(1);
}
void device(TFT_eSPI& t, const Rect& r, DetectionType ty, const char* name, uint16_t col, bool on, bool lit, bool small) {
    const uint16_t fill = lit ? Theme::blend(face(), col, 110) : face(on ? 72 : 36);
    t.fillRoundRect(r.x, r.y, r.w, r.h, 5, fill);
    t.drawRoundRect(r.x, r.y, r.w, r.h, 5, on ? col : face());
    t.setTextWrap(false);
    textOn(t, r.h >= 58 ? 99 : 12);
    if (small || t.textWidth(name) > r.w - 4) t.setTextFont(1);
    int foot = r.y + r.h - t.fontHeight() - 2;
    const int room = foot - r.y - 2;
    if (room < 14) foot = r.y + (r.h - t.fontHeight()) / 2 + 1;        // too low for a picture
    else Theme::drawTypeIcon(t, ty, r.x + r.w / 2, r.y + 3 + room / 2, std::max(4, std::min(room * 3 / 8, r.w / 4)));   // some reach half as wide again
    if (!on && room >= 14) for (int y = r.y + 2; y < foot; y += 2) t.drawFastHLine(r.x + 1, y, r.w - 2, fill);
    cut(t, r.x + (r.w - std::min<int>(t.textWidth(name), r.w - 4)) / 2, foot, name, r.w - 4, on ? Theme::WHITE : Theme::W95_LIGHT);
    t.setTextFont(1); t.setTextSize(1);
}
int tag(TFT_eSPI& t, int right, int cy, const char* s, uint16_t col) {
    if (!s || !*s) return 0;
    textOn(t, Theme::large() ? 99 : 12);
    const int fh = t.fontHeight(), h = fh + (fh < 12 ? 6 : 4), w = t.textWidth(s) + 10;
    t.fillRoundRect(right - w, cy - h / 2, w, h, 4, col);
    t.setTextColor(Theme::labelOn(col));
    t.setCursor(right - w + 5, cy - h / 2 + (h - fh) / 2 + (fh < 12 ? 1 : 0));
    t.print(s);
    t.setTextFont(1); t.setTextSize(1);
    return w;
}
void tile(TFT_eSPI& t, const Rect& r, const char* value, const char* label, uint16_t col, bool big) {
    t.fillRoundRect(r.x, r.y, r.w, r.h, r.h < 26 ? 3 : 6, face());
    char rows[2][48];
    t.setTextWrap(false);
    t.setTextFont(1); t.setTextSize(1);
    if (Theme::large()) textOn(t);
    if (t.textWidth(label) > r.w - 4) t.setTextFont(1);
    const int sh = t.fontHeight(), top = r.y + r.h - sh - (r.h < 26 ? 2 : 4);
    cut(t, r.x + (r.w - std::min<int>(t.textWidth(label), r.w - 4)) / 2, top, label, r.w - 4, Theme::W95_LIGHT);
    uint8_t size = !big ? 1 : Theme::large() ? 3 : 2;
    const int room = top - r.y - 1;
    while (size && lay(t, value, r.w - 6, room, size, rows) != 1) size--;
    if (!size) step(t, 0, room);
    const int y = r.y + 1 + (room - t.fontHeight() + (size > 1 ? size : 0)) / 2;
    cut(t, r.x + (r.w - std::min<int>(t.textWidth(value), r.w - 6)) / 2, y, value, r.w - 6, col);
    t.setTextFont(1); t.setTextSize(1);
}

void stand(TFT_eSPI& t, const SquachMesh::Peer* who, int cx, int baseY, uint32_t now, float scale) {
    if (who) { Squachy::setOutfitPreview((int8_t)who->outfit); Squachy::setShadesPreview((int8_t)who->shade); }
    Squachy::drawWaving(t, cx, baseY, who ? now : now + 700, scale, nullptr, false, 0, false);
    if (who) { Squachy::setShadesPreview(-1); Squachy::setOutfitPreview(-1); }
}
}  // namespace MeshUi

namespace {

using MeshUi::Rect;
inline bool in(const Rect& r, int x, int y) { return r.has(x, y); }

const uint8_t SQUAD_MAX = MeshTalk::ROSTER_N;
COLD_RAM Mesh::SquadMember s_members[SQUAD_MAX];
COLD_CLEAR(s_members);
bool     s_here[SQUAD_MAX];       // roster mode: in range right now
uint16_t s_met[SQUAD_MAX];        // roster mode: how many times
uint8_t  s_n = 0, s_sel = 0;
bool     s_roster = false;
uint32_t s_sureUntil = 0;         // FORGET asks once; a second tap within this does it
// Who is showing, kept by ADDRESS: the list is re-read every frame and can
// reorder or shrink as boards come and go, and the carousel must not jump to
// somebody else under your finger when it does.
uint8_t  s_selMac[6] = { 0 };
bool     s_haveSel = false;
uint8_t  s_unreadAtOpen = 0;   // how many to mark as new, counted before reading
Rect     s_prev = { 0, 0, 0, 0 }, s_next = { 0, 0, 0, 0 };
Rect     s_invite = { 0, 0, 0, 0 }, s_add = { 0, 0, 0, 0 }, s_back = { 0, 0, 0, 0 };
Rect     s_forget = { 0, 0, 0, 0 }, s_hunt = { 0, 0, 0, 0 };
Rect     s_send = { 0, 0, 0, 0 };
Rect     s_chat = { 0, 0, 0, 0 };

struct Btn { Rect* r; const char* label; bool lit, dead; };
// A row of buttons, sharing the width between them. A dead one only says why.
void buttonRow(TFT_eSPI& t, const Btn* b, uint8_t n, int x, int y, int w, int h) {
    const int gap = 4;
    for (uint8_t i = 0; i < n; i++) {
        const int a = x + i * (w + gap) / n, e = x + (i + 1) * (w + gap) / n - gap;
        const Rect r = { (int16_t)a, (int16_t)y, (int16_t)(e - a), (int16_t)h };
        if (!b[i].dead) *b[i].r = r;
        MeshUi::button(t, r, b[i].label, b[i].lit);
    }
}

// What was said, yours on the right and everybody else's on the left, the
// newest at the bottom. All of it is the way to the message screen.
void chat(TFT_eSPI& t, uint32_t now, int x, int y, int w, int h) {
    s_chat = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h };
    t.fillRoundRect(x, y, w, h, 8, Theme::BG);
    t.drawRoundRect(x, y, w, h, 8, MeshUi::face(110));
    const uint8_t nIn = MeshTalk::inboxCount(), nOut = MeshTalk::sentCount();
    uint8_t in = 0, out = 0;
    int yb = y + h - 7;
    while (in < nIn || out < nOut) {
        const bool mine = in >= nIn || (out < nOut && (int32_t)(MeshTalk::sentAt(out).at - MeshTalk::inboxAt(in).at) > 0);
        const bool newest = in + out == 0, fresh = !mine && in < s_unreadAtOpen;
        const bool going = mine && out == 0 && MeshTalk::sendingMessage(now);
        const MeshTalk::Message& m = mine ? MeshTalk::sentAt(out++) : MeshTalk::inboxAt(in++);
        char probe[4][48], head[40], ago[8];
        MeshUi::textOn(t);
        const int fh = t.fontHeight(), hh = 10;
        const uint8_t n = Theme::wrapText(t, MeshTalk::lineText(m), w - 32, probe, 4);
        // The newest one slides up into place.
        if (newest && now - m.at < 240u) yb += (int)(240u - (now - m.at)) / 8;
        if (yb - n * (fh + 1) - 5 - hh < y + 3) break;
        const uint32_t mins = (now - m.at) / 60000u;
        if (mins) snprintf(ago, sizeof ago, "%lum", (unsigned long)(mins > 999 ? 999 : mins)); else snprintf(ago, sizeof ago, "now");
        if (going)            snprintf(head, sizeof head, "SENDING%.*s", 1 + (int)(now / 350 % 3), "...");
        else if (!mine)       snprintf(head, sizeof head, "%s  %s", m.from, ago);
        else if (!m.unread)   snprintf(head, sizeof head, "%s READ IT  %s", m.from, ago);
        else                  snprintf(head, sizeof head, "YOU  %s", ago);
        // Pink for one that had not been read.
        const uint16_t fill = fresh ? Theme::VAPOR_PINK : mine ? Theme::blend(Theme::BG, Theme::CYAN, 120) : MeshUi::face(110);
        const int top = MeshUi::bubble(t, mine ? x + w - 7 : x + 7, yb, w - 20, MeshTalk::lineText(m), mine, fill, 4);
        t.setTextFont(1);
        t.setTextColor(fresh ? Theme::VAPOR_PINK : mine ? Theme::CYAN : Theme::W95_LIGHT);
        t.setCursor(mine ? x + w - 9 - (going ? 60 : t.textWidth(head)) : x + 9, top - 9);
        t.print(head);
        yb = top - hh - 6;
    }
    if (!nIn && !nOut) {
#if !defined(SQW_SMALL)
        Theme::picture(t, Theme::BI_BUBBLE, x + w / 2 - 14, y + h / 2 - 44, 2, MeshUi::face(170));
#endif
        MeshUi::textOn(t);
        const int ny = MeshUi::words(t, x + w / 2, y + h / 2 - (t.fontHeight() < 12 ? 10 : 8), w - 12, "No messages yet.", Theme::WHITE, 1);
        MeshUi::words(t, x + w / 2, ny + 2, w - 12, "Tap to write one.", Theme::CYAN, 1);
    }
    t.setTextFont(1);
}

const char* memberName(const SquachMesh::Peer& p) {
    return (p.custom && p.name[0]) ? p.name : Squachy::nicknameAt(p.nick);
}

bool visiting(const uint8_t* mac) {
    return Mesh::peer() && memcmp(Mesh::peerMac(), mac, 6) == 0;
}

void centred(TFT_eSPI& t, const char* s, int cx, int y) {
    t.setCursor(cx - t.textWidth(s) / 2, y);
    t.print(s);
}

void select(uint8_t i) {
    if (s_sel != i) s_sureUntil = 0;
    s_sel = i;
    memcpy(s_selMac, s_members[i].mac, 6);
    s_haveSel = true;
}

// The roster, with whoever is in range marked and wearing what their advert
// says today rather than what it said last time. Those here come first,
// then the rest by how often they have been met, so the order only moves
// when somebody arrives or leaves.
uint8_t rosterList(uint32_t now) {
    Mesh::SquadMember near[8];
    const uint8_t nn = Mesh::squadList(now, near, 8);
    const uint8_t n = MeshTalk::rosterCount();
    for (uint8_t i = 0; i < n; i++) {
        const MeshTalk::Member& m = MeshTalk::rosterAt(i);
        memcpy(s_members[i].mac, m.mac, 6);
        s_members[i].peer = m.look;
        s_members[i].seen = 0;
        s_met[i]  = m.met;
        s_here[i] = false;
        for (uint8_t k = 0; k < nn; k++)
            if (memcmp(near[k].mac, m.mac, 6) == 0) { s_here[i] = true; s_members[i].peer = near[k].peer; break; }
    }
    for (uint8_t i = 1; i < n; i++)
        for (uint8_t j = i; j > 0; j--) {
            const bool before = (s_here[j] && !s_here[j - 1]) ||
                                (s_here[j] == s_here[j - 1] && s_met[j] > s_met[j - 1]);
            if (!before) break;
            Mesh::SquadMember tm = s_members[j]; s_members[j] = s_members[j - 1]; s_members[j - 1] = tm;
            const bool th = s_here[j]; s_here[j] = s_here[j - 1]; s_here[j - 1] = th;
            const uint16_t tk = s_met[j]; s_met[j] = s_met[j - 1]; s_met[j - 1] = tk;
        }
    return n;
}

}  // namespace

const SquachMesh::Peer* MeshUi::lookOf(const uint8_t* mac) {
    if (Mesh::peer() && !memcmp(Mesh::peerMac(), mac, 6)) return Mesh::peer();
    for (uint8_t i = 0; i < MeshTalk::rosterCount(); i++)
        if (!memcmp(MeshTalk::rosterAt(i).mac, mac, 6)) return &MeshTalk::rosterAt(i).look;
    // A stranger in range still has a face. The squad page fills this list
    // again every frame it is up, so it is free to borrow when it is not.
    const uint8_t n = Mesh::squadList(millis(), s_members, SQUAD_MAX);
    for (uint8_t i = 0; i < n; i++) if (!memcmp(s_members[i].mac, mac, 6)) return &s_members[i].peer;
    return nullptr;
}

bool uiSquadRosterMode() { return s_roster; }

void uiSquadInit(TFT_eSPI& t, bool roster, bool keep) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    s_roster   = roster;
    s_sureUntil = 0;
    if (!keep) s_haveSel = false;
    s_unreadAtOpen = 0;
    const MeshTalk::Message& last = MeshTalk::inbox();
    if (last.have && last.unread) s_unreadAtOpen = 1;
    // Opening the inbox is reading it, the same as the message screen.
    MeshTalk::markRead();
}

void uiSquadTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();
    const bool port = h > w;

    s_n = s_roster ? rosterList(now) : Mesh::squadList(now, s_members, SQUAD_MAX);
    if (s_n) {
        int found = -1;
        for (uint8_t i = 0; i < s_n && s_haveSel; i++)
            if (!memcmp(s_members[i].mac, s_selMac, 6)) { found = i; break; }
        // First look: whoever is visiting, so the screen opens on a face
        // already on the main screen.
        if (found < 0 && !s_haveSel)
            for (uint8_t i = 0; i < s_n; i++) if (visiting(s_members[i].mac)) { found = i; break; }
        select(found < 0 ? 0 : (uint8_t)found);
    }

    char cnt[24];
    if (s_roster) {
        uint8_t here = 0;
        for (uint8_t i = 0; i < s_n; i++) if (s_here[i]) here++;
        snprintf(cnt, sizeof cnt, "%u MEMBER%s, %u HERE", (unsigned)s_n, s_n == 1 ? "" : "S", (unsigned)here);
    } else {
        snprintf(cnt, sizeof cnt, "%u IN RANGE", (unsigned)s_n);
    }

    // ---- where it all goes ----------------------------------------------
    const bool big = Theme::large();
#if defined(SQW_SMALL)
    // 135 rows: Squachy about half size, his buttons under his name.
    const int   top = 20, colW = 152, barH = 20, barY = h - 22, baseY = 62;
    const float scale = 0.7f;
    const bool  under = true, sq = false;
#else
    const bool  sq  = w < 300 && !port;                   // a square watch: his buttons above the bar
    const int   top = big ? 42 : 32, colW = port ? w : big ? 204 : sq ? 108 : 152;
    const int   barH = big ? 48 : 36, barY = h - barH - 2;
    const int   baseY = port ? (big ? 200 : 112) : big ? 214 : sq ? 126 : 156;
    const float scale = port ? (big ? 2.0f : 1.1f) : big ? 2.1f : sq ? 1.1f : 1.5f;
    const bool  under = port || sq;     // held upright there is no width for five along the bottom
#endif
    // He stands in his own scenery; everything else is a dark page.
    Theme::drawActiveBackground(t, now, 0, barY - 3, eng, advance);
    t.fillRect(0, barY - 3, w, h - barY + 3, Theme::BG);
    MeshUi::header(t, s_roster ? "MY SQUAD" : "SQUAD", cnt, Theme::BI_SQUAD);
    const int cx = colW / 2;
    s_prev = s_next = s_invite = s_add = s_forget = s_hunt = s_send = { 0, 0, 0, 0 };
    int chatY = top, chatB = barY - 4;
    Btn   act[3];
    uint8_t acts = 0;
    if (s_n == 0) {
        const bool deaf = !s_roster && !Settings::meshDetect();
        const int ny = under && !port && !sq ? 50 : port ? 74 : (top + barY) / 2 - 20;
        MeshUi::textOn(t);
        const int lh = t.fontHeight() + 2;
        t.fillRoundRect(cx - colW / 2 + 6, ny - 6, colW - 12, lh * 3 + 10, 8, Theme::BG);
        MeshUi::words(t, cx, ny, colW - 20, s_roster ? "Nobody in your squad yet. ADD someone nearby." : deaf ? "DETECT is off, so nobody shows here."
                                                       : "Nobody in range right now.", Theme::WHITE, 3);
        t.setTextFont(1);
        if (port) chatY = big ? 190 : 126;
    } else {
        const Mesh::SquadMember& m = s_members[s_sel];
        Squachy::setOutfitPreview((int8_t)m.peer.outfit);
        Squachy::setShadesPreview((int8_t)m.peer.shade);
        Squachy::setAuraPreview(m.peer.aura ? 1 : 0);
        Squachy::drawWaving(t, cx, baseY, now, scale, nullptr, false, 0, true);
        Squachy::setAuraPreview(-1);
        Squachy::setShadesPreview(-1);
        Squachy::setOutfitPreview(-1);

#if defined(SQW_SMALL)
        t.setTextSize(1);
        const int nameH = 10;
#else
        t.setTextSize(2);
        const int nameH = 18;
#endif
        const int nameW = t.textWidth(memberName(m.peer));
        Theme::bodyFontOn(t);
        const int subH = t.fontHeight();
        char sub[40];
        if (s_roster)
            snprintf(sub, sizeof sub, "%s  MET %ux  %u/%u", Squachy::outfitNameAt(m.peer.outfit),
                     (unsigned)s_met[s_sel], (unsigned)(s_sel + 1), (unsigned)s_n);
        else
            snprintf(sub, sizeof sub, "%s  %u/%u", Squachy::outfitNameAt(m.peer.outfit),
                     (unsigned)(s_sel + 1), (unsigned)s_n);
        // Too long for his side: the costume goes first, he is wearing it.
        if (s_roster && t.textWidth(sub) > colW - 20) snprintf(sub, sizeof sub, "MET %ux  %u/%u", (unsigned)s_met[s_sel], (unsigned)(s_sel + 1), (unsigned)s_n);
        // His name plate.
        const int pw = std::min(colW - 4, std::max(nameW, (int)t.textWidth(sub)) + 16);
        t.fillRoundRect(cx - pw / 2, baseY + 1, pw, nameH + subH + 5, 6, Theme::BG);
        t.setTextColor(Theme::CYAN);
        centred(t, sub, cx, baseY + 4 + nameH);
        Theme::bodyFontOff(t);
        t.setTextSize(nameH > 12 ? 2 : 1);
        t.setTextColor(Theme::WHITE);
        centred(t, memberName(m.peer), cx, baseY + 4);

        if (s_n > 1) {
            // Down his whole side: the arrow is drawn small and pressed big.
            const int ah = baseY - top, am = top + ah * 3 / 5, aw = big ? 14 : 11;
            s_prev = { 0, (int16_t)top, 40, (int16_t)ah };
            s_next = { (int16_t)(colW - 40), (int16_t)top, 40, (int16_t)ah };
            for (int k = 0; k < 2; k++) {
                const int ax = k ? colW - 5 - aw : 5 + aw, d = k ? aw / 2 : -aw / 2;
                t.fillCircle(ax, am, aw, Theme::BG);
                t.fillTriangle(ax - d + (k ? 1 : -1), am - aw / 2, ax - d + (k ? 1 : -1), am + aw / 2, ax + d, am, Theme::CYAN);
            }
        }
        // INVITE brings this Squachy onto the screen, HUNT aims the signal
        // gauge at their board -- a fox hunt, with them as the fox -- and ADD
        // hands them the phrase (FORGET on the roster, which asks once and
        // lasts until they are next heard with it). Each says its state when
        // it cannot be pressed: VISITING, HUNTING, MEMBER, AWAY.
        const bool vis  = visiting(m.mac), here = !s_roster || s_here[s_sel];
        const bool hunt = eng.isHunted(m.mac, true), sure = (int32_t)(s_sureUntil - now) > 0;
        const bool ours = !s_roster && MeshTalk::inSquad(m.mac, now);
        act[acts++] = { &s_invite, !here ? "AWAY" : vis ? "VISITING" : "INVITE", vis || !here, !here };
        act[acts++] = { &s_hunt, hunt ? "HUNTING" : "HUNT", hunt, false };
        act[acts++] = s_roster ? Btn{ &s_forget, sure ? "SURE?" : "FORGET", sure, false } : Btn{ &s_add, ours ? "MEMBER" : "ADD", ours, ours };
        if (under) {
            const int by = sq ? barY - 37 : baseY + 8 + nameH + subH, bh = big ? 42 : port ? 28 : sq ? 34 : 18;
            buttonRow(t, act, acts, 2, by, (sq ? w : colW) - 4, bh);
            if (sq) chatB = by - 4;
            if (port) chatY = by + bh + 5;
            acts = 0;
        }
    }

    // ---- what was said, and the buttons along the bottom -----------------
    const int ix = port ? 4 : colW + 2;
    chat(t, now, ix, chatY, port ? w - 8 : w - ix - 4, chatB - chatY);
    // SEND writes to the squad from here. The in-range page only; the roster
    // is for managing members, not talking to them.
    Btn row[5];
    uint8_t n = 0;
    row[n++] = { &s_back, "[ BACK ]", false, false };
    for (uint8_t i = 0; i < acts; i++) row[n++] = act[i];
    if (!s_roster) row[n++] = { &s_send, "[ SEND ]", false, false };
#if defined(SQW_SMALL)
    buttonRow(t, row, 1, 4, barY, 68, barH);
    if (n > 1) buttonRow(t, row + 1, 1, w - 72, barY, 68, barH);
#else
    buttonRow(t, row, n, 4, barY, n > 1 ? w - 8 : w / 2, barH);
#endif
}

SquadHit uiSquadTouch(int x, int y, uint32_t now) {
    if (in(s_back, x, y)) return SquadHit::BACK;
    if (s_send.w && in(s_send, x, y)) return SquadHit::SEND;
    if (s_n > 1 && in(s_prev, x, y)) { select((uint8_t)((s_sel + s_n - 1) % s_n)); return SquadHit::NONE; }
    if (s_n > 1 && in(s_next, x, y)) { select((uint8_t)((s_sel + 1) % s_n)); return SquadHit::NONE; }
    if (s_n && s_invite.w && in(s_invite, x, y) && !visiting(s_members[s_sel].mac)) {
        Mesh::preferPeer(s_members[s_sel].mac);
        return SquadHit::INVITED;
    }
    if (s_n && s_forget.w && in(s_forget, x, y)) {
        if ((int32_t)(s_sureUntil - now) > 0) {
            MeshTalk::rosterForget(s_members[s_sel].mac);
            s_sureUntil = 0;
            s_haveSel   = false;
        } else {
            s_sureUntil = now + 3000;
        }
        return SquadHit::NONE;
    }
    if (s_n && s_add.w && in(s_add, x, y)) return SquadHit::ADD;
    if (s_n && s_hunt.w && in(s_hunt, x, y)) return SquadHit::HUNT;
    if (in(s_chat, x, y)) return SquadHit::REPLY;
    return SquadHit::NONE;
}

const uint8_t* uiSquadSelectedMac()  { return s_n ? s_members[s_sel].mac : nullptr; }
const char*    uiSquadSelectedName() { return s_n ? memberName(s_members[s_sel].peer) : ""; }


uint8_t uiSquadStopRects(int16_t* rx, int16_t* ry, int16_t* rw, int16_t* rh, uint8_t cap) {
    uint8_t n = 0;
    auto add = [&](const Rect& r) { if (r.w > 0 && r.h > 0 && n < cap) { rx[n] = r.x; ry[n] = r.y; rw[n] = r.w; rh[n] = r.h; n++; } };
    add(s_chat);
    add(s_prev); add(s_next); add(s_invite); add(s_add); add(s_forget); add(s_hunt); add(s_send); add(s_back);
    return n;
}

bool uiSquadBackRect(int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    if (s_back.w <= 0) return false;
    x = s_back.x; y = s_back.y; w = s_back.w; h = s_back.h; return true;
}

#endif // SQUACH_MESH
