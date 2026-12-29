// SquachWatch-CYD — WHILE YOU WERE BUSY, and the proof that it is listening
#include "ui_busy.h"
#include "cold_ram.h"
#include "ignore_list.h"
#include "mesh_ui.h"
#include "must_hear.h"
#include "plain_words.h"
#include "settings.h"
#include "theme.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {
constexpr uint8_t ROWS = 5;
COLD_RAM Detection s_row[ROWS];
COLD_CLEAR(s_row);
uint8_t   s_n = 0, s_total = 0;

void ago(char* out, size_t n, uint32_t ms) {
    const uint32_t s = ms / 1000;
    if (s < 60)        snprintf(out, n, "%lu s ago", (unsigned long)s);
    else if (s < 3600) snprintf(out, n, "%lu min ago", (unsigned long)(s / 60));
    else               snprintf(out, n, "%lu h ago", (unsigned long)(s / 3600));
}
}  // namespace

uint8_t uiBusyCollect(const DetectionEngine& eng, uint32_t since, uint32_t now) {
    s_n = s_total = 0;
    for (uint8_t i = 0; i < eng.logCount(); i++) {          // newest first
        const Detection* d = eng.logAt(i);
        if (!d || d->restored || (int32_t)(d->firstSeen - since) < 0 || (int32_t)(now - d->firstSeen) < 0) continue;
        if (d->conf < Settings::minConfidence() || IgnoreList::silenced(d->mac)) continue;
        s_total++;
        uint8_t at = s_n;
        while (at > 0 && MustHear::rank(s_row[at - 1]) < MustHear::rank(*d)) at--;
        if (at >= ROWS) continue;
        for (uint8_t k = s_n < ROWS ? s_n : ROWS - 1; k > at; k--) s_row[k] = s_row[k - 1];
        s_row[at] = *d;
        if (s_n < ROWS) s_n++;
    }
    return s_total;
}

void uiBusyTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width();
    const bool small = Theme::compact() || w < 200;
    int none = 0;
    MeshUi::List l = MeshUi::list(t, 1, none, true);
    const int show = s_n < l.fit ? s_n : l.fit, ih = small ? 7 : Theme::large() ? 16 : 12, lead = small ? 26 : ih * 3 + 10;
    l.n = show;
    MeshUi::page(t, now, MeshUi::headH());
    // Him on the left where the panel is wide enough to have a left.
    int x = 0;
    if (w >= 300 && !small && !Settings::serious()) {
        x = w * 26 / 100;
        MeshUi::stand(t, nullptr, x / 2 + 2, MeshUi::bar(t, 0, 2).y - 8, now, (float)x / 78.0f);
    }
    char s[36], a[20];
    snprintf(s, sizeof s, "+%d MORE", s_total - show);
    MeshUi::header(t, w < 262 && MeshUi::headH() > 20 ? "WHILE BUSY" : "WHILE YOU WERE BUSY", s_total > show ? s : nullptr, Theme::BI_WARN);
    for (int i = 0; i < show; i++) {
        const Detection& d = s_row[i];
        MeshUi::Rect r = MeshUi::rowOf(l, i);
        r.x = (int16_t)(r.x + x); r.w = (int16_t)(r.w - x);
        ago(a, sizeof a, now - d.firstSeen);
        snprintf(s, sizeof s, "%s%s", a, now - d.lastSeen < 30000 ? ", still here" : "");
        MeshUi::textOn(t, r.h / 2);
        if (t.textWidth(s) > r.w - lead - 8) snprintf(s, sizeof s, "%s", a);
        const bool fits = t.textWidth(Plain::name(d)) <= r.w - lead - 8;
        MeshUi::card(t, r, fits ? Plain::name(d) : Plain::shortName(d), s, Theme::W95_LIGHT, Theme::BI_NONE, 0, false, 0, lead);
        t.fillRect(r.x, r.y + 5, 3, r.h - 10, MustHear::rank(d) == 2 ? Theme::RED : Theme::colorFor(d.type));
        Theme::drawDetectionIcon(t, d, r.x + lead / 2 + 1, r.y + r.h / 2, ih);
    }
    MeshUi::button(t, MeshUi::bar(t, 0, 2), "GOT IT");
    MeshUi::button(t, MeshUi::bar(t, 1, 2), "LOG");
}

int uiBusyHit(int x, int y, int w, int h) {
    for (uint8_t i = 0; i < 2; i++) if (MeshUi::bar(w, h, i, 2).has(x, y)) return i + 1;
    return 0;
}

void uiBusySeen(DetectionEngine& eng) {
    for (uint8_t i = 0; i < s_n; i++)
        for (uint8_t k = 0; k < eng.logCount(); k++) {
            const Detection* d = eng.logAt(k);
            if (d && d->owed && !d->active && d->type == s_row[i].type && !memcmp(d->mac, s_row[i].mac, 6))
                eng.owedSet(d->mac, d->type, MustHear::PAID);
        }
}

void uiListenRow(TFT_eSPI& t, uint32_t now, uint32_t wifiAt, uint32_t bleAt, int bottom) {
    auto when = [&](char* out, size_t n, const char* what, uint32_t at) {
        const uint32_t s = (now - at) / 1000;
        if (!at)          snprintf(out, n, "%s NOTHING YET", what);
        else if ((int32_t)(now - at) < 1500) snprintf(out, n, "%s NOW", what);
        else if (s < 600) snprintf(out, n, "%s %luS AGO", what, (unsigned long)s);
        else              snprintf(out, n, "%s %luM AGO", what, (unsigned long)(s / 60));
    };
    char a[26], b[26];
    when(a, sizeof a, "WIFI", wifiAt);
    when(b, sizeof b, t.width() < 300 ? "BT" : "BLUETOOTH", bleAt);
    const bool two = t.width() < 260;                       // upright: the times under the word
    const int x = 6, w = t.width() - 12, h = two ? 28 : 18, y = bottom - h;
    t.setTextFont(1);
    t.setTextSize(1);
    t.setTextWrap(false);
    t.fillRect(x, y, w, h, Theme::BG);
    t.drawRect(x, y, w, h, Theme::GREEN);
    t.fillCircle(x + 9, y + 8, (now / 600) & 1 ? 4 : 2, Theme::GREEN);
    t.setTextColor(Theme::GREEN);
    t.setCursor(x + 18, y + 5);
    t.print("LISTENING");
    t.setTextColor(Theme::WHITE);
    const int bw = t.textWidth(a) + 12 + t.textWidth(b);
    const int tx = two ? x + 6 : x + w - 6 - bw, ty = two ? y + 16 : y + 5;
    t.setCursor(tx, ty); t.print(a);
    t.setCursor(tx + t.textWidth(a) + 12, ty); t.print(b);
}
