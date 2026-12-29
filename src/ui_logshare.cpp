// SquachWatch-CYD -- SHARE LOGS. See include/ui_logshare.h.
#include "ui_logshare.h"
#include "log_share.h"
#if SQW_LOG_SHARE
#include "mesh_ui.h"
#include "theme.h"
#include "privacy.h"
#include <Arduino.h>
#include <stdio.h>

using MeshUi::Rect;

void uiLogShareInit(TFT_eSPI& t) { t.fillRect(0, 0, t.width(), t.height(), Theme::BG); }

void uiLogShareTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), top = MeshUi::headH() + 6, foot = MeshUi::bar(t, 0, 1).y - 6, h = foot - top;
    char pv[40], buf[96];
    const char* ssid = Privacy::name(LogShare::network(), pv, sizeof pv);
    const LogShare::State st = LogShare::state();
    MeshUi::page(t, now, MeshUi::headH());
    MeshUi::header(t, "SHARE LOGS", st == LogShare::State::SERVING ? "ON" : nullptr, Theme::BI_WIFI);
    if (st == LogShare::State::SERVING) {
        // What to type is the page: the address, then the two things it asks
        // for. The rest is small and under it.
        const bool tall = h > w;
        const int gap = 6, rowH = tall ? (h - 4 * gap) / 5 : (h - 2 * gap) * 2 / 5;
        const uint32_t s = LogShare::secondsLeft(now);
        snprintf(buf, sizeof buf, "http://%s", LogShare::address());
        MeshUi::tile(t, { 6, (int16_t)top, (int16_t)(w - 12), (int16_t)rowH }, buf, "OPEN THIS ON THE SAME NETWORK", Theme::CYAN);
        const int cols = tall ? 1 : 2, tw = (w - 12 - (cols - 1) * gap) / cols;
        int y = top + rowH + gap;
        MeshUi::tile(t, { 6, (int16_t)y, (int16_t)tw, (int16_t)rowH }, "squach", "USER", Theme::GREEN);
        if (tall) y += rowH + gap;
        MeshUi::tile(t, { (int16_t)(tall ? 6 : 6 + tw + gap), (int16_t)y, (int16_t)tw, (int16_t)rowH }, LogShare::code(), "CODE", Theme::GREEN);
        y += rowH + gap;
        snprintf(buf, sizeof buf, "Stops in %lu:%02lu, or when you press STOP. Detection is paused.",
                 (unsigned long)(s / 60), (unsigned long)(s % 60));
        MeshUi::words(t, w / 2, y, w - 16, buf, s < 60 ? Theme::AMBER : Theme::W95_FACE, tall ? 5 : 2);
    } else if (st == LogShare::State::FAILED) {
        const int y = MeshUi::words(t, w / 2, top + h / 5, w - 24, LogShare::failText(), Theme::AMBER, 3);
        MeshUi::words(t, w / 2, y + 8, w - 24, "Look at WIFI NETWORKS, then try again.", Theme::WHITE, 4);
    } else {
        static const char* const dots[] = { "", ".", "..", "..." };
        snprintf(buf, sizeof buf, "Joining %s%s", ssid, dots[(now / 400) % 4]);
        const int y = MeshUi::words(t, w / 2, top + h / 5, w - 24, buf, Theme::CYAN, 3);
        MeshUi::words(t, w / 2, y + 8, w - 24, "Detection is paused while your logs are shared.", Theme::WHITE, 4);
    }
    MeshUi::button(t, MeshUi::bar(t, 0, 1), st == LogShare::State::FAILED ? "< BACK" : "STOP");
    Theme::drawToast(t, now);
}

LogShareHit uiLogShareHit(TFT_eSPI& t, int x, int y) {
    return MeshUi::bar(t, 0, 1).has(x, y) ? LogShareHit::STOP : LogShareHit::NONE;
}
#endif  // SQW_LOG_SHARE
