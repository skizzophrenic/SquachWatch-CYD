// SquachWatch-CYD — the SQUAD UPDATE prompt. See ui_nudge.h.
#if SQUACH_MESH
#include "ui_nudge.h"
#include "mesh_ui.h"
#include "ui_desk.h"
#include "theme.h"
#include "settings.h"
#include "ota_core.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {
char     s_from[13] = "";
char     s_ver[16]  = "";
uint32_t s_until    = 0;

} // namespace

void uiNudgeInit(TFT_eSPI& t, const char* from, const uint8_t ver[3], uint16_t seconds, uint32_t now) {
    snprintf(s_from, sizeof s_from, "%s", from && from[0] ? from : "SOMEONE");
    snprintf(s_ver, sizeof s_ver, "v%u.%u.%u", ver[0], ver[1], ver[2]);
    s_until = now + (uint32_t)seconds * 1000u;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

int uiNudgeSecondsLeft(uint32_t now) {
    const int32_t ms = (int32_t)(s_until - now);
    return ms <= 0 ? 0 : (int)((ms + 999) / 1000);
}

void uiNudgeTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    (void)eng;
    const int w = t.width(), top = MeshUi::headH(), floor = MeshUi::bar(t, 0, 1).y - 5;
    const bool tiny = Theme::compact();
    MeshUi::page(t, now, top);
    MeshUi::header(t, "SQUAD UPDATE", nullptr, Theme::BI_WIFI);
    char line[80];
    MeshUi::textOn(t);
    snprintf(line, sizeof line, "%s says update to %s. This board runs %s.", s_from, s_ver, OtaCore::runningVersion());
    int y = MeshUi::words(t, w / 2, top + (tiny ? 3 : 7), w - 16, line, Theme::WHITE, 3);
    y = MeshUi::words(t, w / 2, y + (tiny ? 0 : 2), w - 16, tiny ? "It joins WiFi, then restarts." : "It joins WiFi, installs and restarts. If that fails, nothing changes.", Theme::CYAN, 3);

    // Him, and the seconds left in glow tubes.
    const int left = uiNudgeSecondsLeft(now), room = floor - y - 6;
    const float k = std::min(std::min(room / 72.0f, w / 220.0f), 2.6f);
    const int half = Settings::serious() ? 0 : (int)(32 * k);
    if (half) MeshUi::stand(t, nullptr, w / 4, floor, now, k);
    char d[4];
    snprintf(d, sizeof d, "%02d", left > 99 ? 99 : left);
    const float z = std::min((room - 14) / 55.0f, w / 200.0f);
    const int cx = half ? w * 2 / 3 : w / 2, ty = floor - (int)(53 * z) - 1;
    MeshUi::textOn(t, room > 70 ? 99 : 0);
    MeshUi::words(t, cx, ty - t.fontHeight() - 3, w / 2, left > 0 ? "UPDATING IN" : "UPDATING", Theme::VAPOR_YELLOW, 1);
    uiDeskTubes(t, cx, ty, z, d, now);
    t.setTextFont(1);
    MeshUi::button(t, MeshUi::bar(t, 0, 2), "NOW");
    MeshUi::button(t, MeshUi::bar(t, 1, 2), "SKIP");
}

NudgeHit uiNudgeHit(TFT_eSPI& t, int x, int y) {
    if (MeshUi::bar(t, 0, 2).has(x, y)) return NudgeHit::NOW;
    if (MeshUi::bar(t, 1, 2).has(x, y)) return NudgeHit::SKIP;
    return NudgeHit::NONE;
}
#endif // SQUACH_MESH
