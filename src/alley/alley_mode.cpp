// ALLEY CAT mode -- see alley_mode.h. Adapted from Alley Cat's src/alley/mode.cpp
// (MeowKit): the alley half of it, without the shop, the sounds or the splash.
#include "alley_mode.h"
#include "alley_bg.h"

#if SQW_ART_PACK
#include "alley_cat.h"
#include "alley_scene.h"
#include "companion_options.h"
#include "settings.h"
#include <esp_heap_caps.h>
#include "squachy.h"
#include "theme.h"
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <algorithm>
#include <new>
#include <stdlib.h>

namespace AlleyMode {
namespace {

struct Runtime {
    AlleyCat cat;
    int  floor = 188, startX = 0, startY = 0;   // in her 320-wide numbers
    int  screenW = 320, screenH = 240;
    bool clear = true, gestureMoved = false, wasDown = false;
    bool ignoreHeld = false, chromeGesture = false;
    int  environmentCapture = -1;
};
Runtime* s_rt = nullptr;

// Her lamp glow, the flickering sign and the steam off the vent: the alley's
// effects from her layout (alley_scene.cpp's drawEffects, alley scene only).
// Her numbers to the screen's (1.5x on the 3.5in): a line one of her pixels
// tall, and a box.
void hline(TFT_eSPI& t, int x, int y, int w, uint16_t c) {
    const int sx = AlleyBg::toScreenX(x), sy = AlleyBg::toScreenY(y);
    t.fillRect(sx, sy, std::max(1, AlleyBg::toScreenX(x + w) - sx), std::max(1, AlleyBg::toScreenY(y + 1) - sy), c);
}
void box(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c) {
    const int sx = AlleyBg::toScreenX(x), sy = AlleyBg::toScreenY(y);
    t.fillRect(sx, sy, std::max(1, AlleyBg::toScreenX(x + w) - sx), std::max(1, AlleyBg::toScreenY(y + h) - sy), c);
}

void drawEffects(TFT_eSPI& t, uint32_t now, int floor) {
    if (floor <= 0) return;
    for (unsigned i = 0; i < AlleyScene::effectCount && i < AlleyLayout::MaxEffects; ++i) {
        const auto& e = AlleyScene::effects[i];
        if (!e.enabled || !AlleyScene::inScene(e.scene, false)) continue;
        auto screenY = [&](int value) { return AlleyScene::alleyY(value, floor); };
        const int x = e.x, y = screenY(e.y);
        const int* p = e.values;
        switch (e.type) {
        case 0: {  // lamp glow cycle
            const int cycle = std::max(1, p[2]), on = std::clamp(p[3], 0, cycle);
            if ((now / std::max(1, p[1]) % cycle) < (uint32_t)on)
                hline(t, x, y, std::max(1, p[0]), 0x46d6);
            break;
        }
        case 1: {  // accent light
            const int cycle = std::max(1, p[3]), on = std::clamp(p[4], 0, cycle);
            if ((now / std::max(1, p[2]) % cycle) < (uint32_t)on)
                box(t, x, y, std::max(1, p[0]), std::max(1, screenY(p[1])), 0x6fbb);
            break;
        }
        case 2: {  // moving beam
            const int cycle = std::max(1, p[2]);
            const int phase = int(now / std::max(1, p[1]) % cycle);
            if (phase < p[3]) hline(t, x + phase, y, std::max(1, p[0]), 0x9339);
            break;
        }
        case 3: {  // rising steam puffs
            const int count = std::clamp(p[0], 0, 10);
            for (int puff = 0; puff < count; ++puff) {
                const int period = std::max(1, p[1] + puff * p[2]);
                const int rise = std::max(1, p[3]);
                const int lift = int((now / period + puff * 7) % rise);
                if (lift < p[4])
                    hline(t, x + puff * p[5] + lift / std::max(1, p[6]), y - screenY(lift),
                                    std::max(1, p[7] + lift / std::max(1, p[8])),
                                    lift < p[4] * 2 / 3 ? 0x7c35 : 0x4a8f);
            }
            break;
        }
        case 4: {  // expanding water ripple
            const int cycle = std::max(1, p[1]);
            const int radius = int(now / std::max(1, p[0]) % cycle);
            if (radius <= p[2]) hline(t, x - radius, y, 2 * radius + 1, 0x544f);
            break;
        }
        default: break;
        }
    }
}

bool enter(uint32_t now) {
    if (s_rt) return true;
    s_rt = new (std::nothrow) Runtime;
    if (!s_rt) {
        Serial.println("[alley] not enough memory for the cat");
        return false;
    }
    CompanionOptions::alleyway = true;
    CompanionOptions::inStore = false;
    s_rt->cat.reset(now);
    Serial.printf("[alley] on (heap %u)\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    return true;
}

void leave() {
    if (!s_rt) return;
    delete s_rt;
    s_rt = nullptr;
    CompanionOptions::alleyway = false;
    Serial.println("[alley] off");
}

// Registered with Settings at start-up: it asks this whenever it is asked
// for the background, so her alley is the background wherever she is out.
void putAway() {
    Squachy::putAlleyCatAway();
    Serial.println("[alley] put away");
#if defined(SQW_SMALL)
    Theme::showToast("THE CAT WENT HOME", PET_WHERE, Theme::AMBER, 4000);
#else
    Theme::showToast("THE CAT WENT HOME", PET_WHERE " > PET", Theme::AMBER, 4000);
#endif
}
struct Register {
    Register() { Settings::setAlleyModeProvider(&wanted, &putAway); }
} s_register;

}  // namespace

bool wanted() {
    return Squachy::petChoice() == Squachy::PetId::ALLEY_CAT && Settings::alleyUnlocked() &&
           AlleyBg::ready() && !Settings::boringMode();
}

bool enabled() { return s_rt != nullptr; }

bool backdrop(TFT_eSPI& t, uint32_t now, int ceiling, int floor, bool advance) {
    if (!wanted()) { leave(); return false; }
    // Her alley is a 320x240 picture with her spots (crate, door, dumpster)
    // at fixed places in it, so upright she cannot be laid out. Say so, once
    // each time she is asked for upright, rather than showing the rain and
    // leaving the user to guess (#211). Sideways on the 3.5in (480x320) she
    // is drawn at 1.5x: her code keeps her numbers, AlleyBg scales them.
    static bool s_toldUpright = false;
    if (!AlleyBg::fits(t.width(), t.height())) {
        leave();
        if (!s_toldUpright) {
            s_toldUpright = true;
            Serial.println("[alley] needs the screen sideways; not shown upright");
            Theme::showToast("ALLEY CAT", "Turn the screen sideways to see her", Theme::AMBER, 4000);
        }
        return false;
    }
    s_toldUpright = false;
    if (!enter(now)) return false;
    s_rt->screenW = t.width();
    s_rt->screenH = t.height();
    if (!AlleyBg::drawScene(t, 0, t.height(), floor)) { AlleyBg::endFrame(); return false; }
    // From here on her numbers: drawScene set the scale for this screen.
    s_rt->floor = AlleyBg::toLogical(floor);
    drawEffects(t, now, s_rt->floor);
    if (advance) s_rt->cat.drawBehind(t, now, AlleyBg::toLogical(ceiling) + 32, s_rt->floor, true);
    return true;
}

void overlay(TFT_eSPI& t, uint32_t now, int ceiling, int floor) {
    if (!s_rt) return;
    s_rt->cat.draw(t, now, AlleyBg::toLogical(ceiling) + 32, AlleyBg::toLogical(floor), true);
    AlleyBg::endFrame();
#ifndef ARDUINO
    // Emulator only, and off unless asked: where her feet are, to aim a --tap.
    if (getenv("SQUACHSIM_ALLEYBOX"))
        fprintf(stderr, "[alleybox] now=%u feet %d,%d\n", (unsigned)now, s_rt->cat.x(), s_rt->cat.y());
#endif
}

bool captures(bool down, int x, int y, uint32_t now, bool blockNew) {
    if (!s_rt || !s_rt->clear) return false;
    Runtime& r = *s_rt;
    if (r.ignoreHeld) {
        if (!down) r.ignoreHeld = false;
        return false;
    }
    // The buttons are tested where the finger is; she is told in her numbers.
    const int sx = x, sy = y;
    x = AlleyBg::toLogicalX(x);
    y = AlleyBg::toLogicalY(y);
    const bool began = down && !r.wasDown;
    const bool released = !down && r.wasDown;
    r.wasDown = down;
    if (began) {
        r.startX = x;
        r.startY = y;
        r.gestureMoved = false;
        r.environmentCapture = -1;
        const int w = r.screenW, h = r.screenH;
        r.chromeGesture = blockNew || Theme::settingsButtonHit(sx, sy) || Theme::rotateButtonHit(sx, sy, w) ||
                          Theme::lockButtonHit(sx, sy, w) ||
                          Theme::hitTestButtonBar(sx, sy, w, h) != ButtonId::NONE;
    }
    if (r.chromeGesture) {
        if (released) r.chromeGesture = false;
        return false;
    }
    if (down && (abs(x - r.startX) > 10 || abs(y - r.startY) > 10)) r.gestureMoved = true;
    if (r.environmentCapture >= 0) {
        if (released) {
            if (!r.gestureMoved) r.cat.requestEnvironment(r.environmentCapture, now);
            r.environmentCapture = -1;
        }
        return true;
    }
    AlleyCat::Reaction cue{};
    if (r.cat.touch(down, x, y, now, cue)) return true;
    if (began) {
        // The screen edges are the way out (edgeTap), so nothing back there takes them.
        if (sx < r.screenW / 10 || sx >= r.screenW - r.screenW / 10) return false;
        // A tap on the crate, the dumpster, the vent or the door: she goes there.
        r.environmentCapture = AlleyScene::nearest(x, y, r.floor, false);
        if (r.environmentCapture >= 0) return true;
    }
    return false;
}

bool edgeTap(uint32_t now) {
    static uint32_t s_asked = 0;
    if (!wanted()) return false;
    if (s_asked && now - s_asked < 5000) { s_asked = 0; return false; }
    s_asked = now ? now : 1;
    Theme::showToast("LEAVE THE ALLEY?", "Tap the edge again", Theme::AMBER, 4000);
    return true;
}

void page(bool clear, uint32_t now) {
    if (!s_rt || s_rt->clear == clear) return;
    Runtime& r = *s_rt;
    r.clear = clear;
    r.wasDown = r.chromeGesture = false;
    r.ignoreHeld = true;
    r.environmentCapture = -1;
    if (!clear) r.cat.pause(now);
    else        r.cat.resume(now);
}

void notifyDetection(uint32_t now) {
    if (s_rt) s_rt->cat.notice(now);
}

void release() { leave(); }

}  // namespace AlleyMode

#else  // no card pack on this board

namespace AlleyMode {
bool wanted() { return false; }
bool enabled() { return false; }
bool backdrop(TFT_eSPI&, uint32_t, int, int, bool) { return false; }
void overlay(TFT_eSPI&, uint32_t, int, int) {}
bool captures(bool, int, int, uint32_t, bool) { return false; }
bool edgeTap(uint32_t) { return false; }
void page(bool, uint32_t) {}
void notifyDetection(uint32_t) {}
void release() {}
}

#endif
