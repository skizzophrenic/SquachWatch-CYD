#include "alley_bg.h"
#if SQW_ART_PACK
#include "alley_cat.h"
#include "developer_animations.h"
#include "alley_scene.h"
#include "companion_options.h"
#include "squachy.h"
#include "theme.h"
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <algorithm>

// Squachy is placed in screen pixels and she in her 320-wide alley; on the
// 3.5in (480x320) the two differ by 1.5x (AlleyBg::toScreen). These bring
// his numbers into hers.
namespace {
bool squachyFootprint(int& center, int& halfWidth, int& top, int& bottom) {
    if (!Squachy::lastFootprint(center, halfWidth, top, bottom)) return false;
    center = AlleyBg::toLogicalX(center); halfWidth = AlleyBg::toLogicalX(halfWidth);
    top = AlleyBg::toLogicalY(top); bottom = AlleyBg::toLogicalY(bottom);
    return true;
}
bool squachyAnchors(int& headX, int& headY, int& handX, int& handY) {
    if (!Squachy::companionAnchors(headX, headY, handX, handY)) return false;
    headX = AlleyBg::toLogicalX(headX); headY = AlleyBg::toLogicalY(headY);
    handX = AlleyBg::toLogicalX(handX); handY = AlleyBg::toLogicalY(handY);
    return true;
}
}  // namespace
#include <cstdlib>
#include <cstring>
#include <cstdio>

namespace {
constexpr int ArtSize = 48;   // her frames, read off the card (AlleyBg)
constexpr uint32_t HoldMs = 330, DoubleTapMs = 360;
constexpr int FirstBoxFrame = 32;

// Her words live on the card now (packs/alleycat/lines.txt, in the pack):
// these are the groups, numbered in tools/make_pack.py's GROUPS order.
namespace Words {
enum : uint8_t {
    Boop, Pet, Nap, Wake, Look, Box, Hiding, Swat, Perch, Held, Notice, Sneak, Shelf,
    Snake, Sniff, Crate, Dumpster, Vent, Door, Hatch, UpperShelf, LowerShelf, Visit
};
}

void copyLine(char* dst, const char* src) {
    strncpy(dst, src, 47);
    dst[47] = 0;
}

int mix(int a, int b, int q) { return a + (b - a) * q / 256; }
int fraction(uint32_t elapsed, uint32_t duration) {
    return duration ? std::min(elapsed, duration) * 256 / duration : 256;
}
int ease(int q) { return q * q * (768 - 2 * q) / 65536; }
struct Animation {
    bool enabled;
    bool loop;
    unsigned count;
    const AlleyAnimations::Frame* frames;

    uint32_t duration() const {
        uint32_t length = 0;
        if (enabled) {
            for (unsigned i = 0; i < count; ++i)
                if (frames[i].visible) length += frames[i].durationMs;
        }
        return length;
    }

    const AlleyAnimations::Frame* at(uint32_t elapsed, uint32_t motionDuration, bool reverse = false) const {
        const uint32_t length = duration();
        if (!length) return nullptr;
        uint32_t phase = 0;
        if (loop) phase = elapsed % length;
        else if (motionDuration)
            phase = std::min(elapsed, motionDuration) * length / motionDuration;
        else phase = elapsed;
        phase = std::min(phase, length - 1);
        for (unsigned step = 0; step < count; ++step) {
            const auto& frame = frames[reverse ? count - 1 - step : step];
            if (!frame.visible) continue;
            if (phase < frame.durationMs) return &frame;
            phase -= frame.durationMs;
        }
        return nullptr;
    }
};

Animation animation(AlleyAnimations::Id id) {
    const auto& data = AlleyAnimations::get(id);
    return {data.enabled, data.loop, data.count, data.frames};
}
Animation animation(unsigned id) {
    return id < AlleyAnimations::ClipCount
        ? animation(static_cast<AlleyAnimations::Id>(id))
        : Animation{false, false, 0, nullptr};
}
Animation enterBoxAnimation() {
    return animation(AlleyAnimations::Id::EnterBox);
}
Animation duckUnderBoxAnimation() {
    return animation(AlleyAnimations::Id::DuckUnderBox);
}
Animation underBoxAnimation() {
    return animation(AlleyAnimations::Id::CrawlUnderBox);
}
Animation flipBoxAnimation() {
    return animation(AlleyAnimations::Id::BoxFlip);
}
uint32_t scaledDuration(uint32_t duration, int speedPercent) {
    return duration ? std::max<uint32_t>(1u, duration * 100u / uint32_t(std::max(1, speedPercent))) : 0;
}
}

void AlleyCat::enter(Pose pose, uint32_t now, uint32_t duration, const char* line) {
    pose_ = pose;
    at_ = now;
    duration_ = scaledDuration(duration, AlleyScene::catSpeedPercent);
    queueLine(line, now);
}

void AlleyCat::queueLine(const char* line, uint32_t now) {
    if (line && (!lastLine_ || now - lastLine_ >= 2600 || contact_ != Contact::None)) {
        holdLine(line);
        lastPhrase_ = line_;
        lineStarted_ = false;
        lineAt_ = now;
    }
}

// A line from group g, off the card, never the same one twice running.
// Null when the pack has no words (one from before them) or the read failed.
const char* AlleyCat::pick(uint8_t g) {
    const uint8_t n = AlleyBg::lineCount(g);
    if (!n) return nullptr;
    uint8_t i = uint8_t(random(n));
    if (n > 1 && g == lastGroup_ && i == lastPick_) i = uint8_t((i + 1) % n);
    if (!AlleyBg::line(g, i, picked_, sizeof picked_)) return nullptr;
    lastGroup_ = g;
    lastPick_ = i;
#ifndef ARDUINO
    if (getenv("SQUACHSIM_ALLEYBOX")) fprintf(stderr, "[alleyword] group %u line %u: %s\n", g, i, picked_);
#endif
    return picked_;
}

const char* AlleyCat::sceneSay(const char* line) {
    if (!line) return nullptr;
    copyLine(sceneText_, line);
    return sceneText_;
}

void AlleyCat::holdLine(const char* line) {
    if (!line) { line_ = nullptr; return; }
    if (line != lineText_) copyLine(lineText_, line);
    line_ = lineText_;
}

void AlleyCat::setBox(BoxState state, uint32_t now, uint32_t duration) {
    box_.state = state;
    box_.start = now;
    box_.duration = scaledDuration(duration, AlleyScene::boxSpeedPercent);
}

void AlleyCat::reset(uint32_t now) {
    *this = AlleyCat{};
    enter(Pose::Sit, now, random(AlleyScene::idleMinMs, AlleyScene::idleMaxMs));
}

#if defined(SQUACH_SIM)
void AlleyCat::debugPlace(int catX, int catY, int boxX, int boxY, uint32_t now, int floor, int verticalOffset) {
    *this = AlleyCat{};
    at_ = now;
    debugPlacement_ = true;
    startPending_ = false;
    debugVerticalOffset_ = verticalOffset;
    floor_ = floor;
    cat_ = {catX, catY};
    groundY_ = fromGroundY_ = toGroundY_ = catY;
    box_.x = box_.from = box_.to = boxX;
    box_.depth = floor - boxY;
    facing_ = facingTo_ = Facing::Right;
    paused_ = true;
    pausedAt_ = now;
}
#endif

void AlleyCat::cancelTouch(uint32_t now) {
    if (pose_ == Pose::Carry) throwCat(now);
    if (boxDragging_) placeBox(now);
    boxTapAt_ = 0;
    shelfBoxTapPending_ = false;
    contact_ = Contact::None;
    down_ = false;
    line_ = nullptr;
}

void AlleyCat::pause(uint32_t now) {
    if (paused_) return;
    cancelTouch(now);
    pausedAt_ = now;
    paused_ = true;
}

void AlleyCat::resume(uint32_t now) {
    if (!paused_) return;
    const auto away = now - pausedAt_;
    at_ += away;
    box_.start += away;
    if (boxDropOffset_) boxDropStarted_ += away;
    if (shelfBoxTapPending_) boxTapAt_ += away;
    flight_.stepped += away;
    if (lastLine_) lastLine_ += away;
    paused_ = false;
}

void AlleyCat::notice(uint32_t now) {
    // Detection dialogue can queue while the companion keeps its pose and trajectory.
    holdLine(pick(Words::Notice));
    lineAt_ = now;
    lineStarted_ = false;
}

int AlleyCat::clampCat(int x) const {
    const int margin = std::min(width_ / 2,
        (catSize_ * depthScale_ / 100 + 1) / 2 + (CompanionOptions::alleyway ? 1 : 3));
    return std::clamp(x, margin, width_ - margin);
}
int AlleyCat::clampBox(int x) const {
    const int margin = std::min((boxSize_ + 1) / 2 + 5, width_ / 2);
    return std::clamp(x, margin, width_ - margin);
}

int AlleyCat::boxDepthY() const {
    if (box_.support < 0) return boxGround();
    const bool inStore = CompanionOptions::inStore;
    return AlleyScene::footY(AlleyScene::anchorAt(unsigned(box_.support), inStore), floor_, inStore);
}

AlleyCat::Point AlleyCat::socket(Target target) const {
    return target == Target::Crown ? crown_ : hand_;
}

bool AlleyCat::fits(Target target) const {
    if (!anchorReady_) return false;
    const auto p = socket(target);
    return (target != Target::Crown || allowCrown_) && p.x >= std::min(catSize_ / 2, 28) + 25 &&
        p.x <= width_ - std::min(catSize_ / 2, 28) - 25 && p.y >= 18 && p.y <= floor_;
}

void AlleyCat::turnTo(Facing facing, uint32_t now) {
    facingTo_ = facing;
    walkingAfterTurn_ = false;
    enter(Pose::Turn, now, AlleyScene::turnMs);
}

int AlleyCat::nearGround() const {
    if (!CompanionOptions::alleyway) return floor_;
    return AlleyScene::alleyY(AlleyScene::groundNearY(CompanionOptions::inStore), floor_);
}

bool AlleyCat::airborne() const {
    return pose_ == Pose::Jump || pose_ == Pose::Fall || pose_ == Pose::Flight;
}

bool AlleyCat::moving() const {
    return airborne() || pose_ == Pose::Walk || pose_ == Pose::Run ||
        pose_ == Pose::Turn || pose_ == Pose::ShelfWalk || pose_ == Pose::DuckUnderBox || pose_ == Pose::Crawl ||
        pose_ == Pose::BoxEnter || pose_ == Pose::Explore || pose_ == Pose::Inspect;
}

int AlleyCat::sizeOnPlatform(int spot, int size) const {
    const auto& platform = AlleyScene::anchorAt(unsigned(spot), CompanionOptions::inStore);
    return std::max(16, size * std::clamp(platform.catScalePercent, 50, 150) / 100);
}

int AlleyCat::boxSizeAt(int base, int feet, int support) const {
    if (!CompanionOptions::alleyway) return base;
    const bool shop = CompanionOptions::inStore;
    if (support >= 0) {
        const int depth = nearGround();
        return sizeOnPlatform(support, base * AlleyScene::perspective(depth, floor_, shop) / 100);
    }
    const int groundSize = base * AlleyScene::perspective(feet, floor_, shop) / 100;
    if (!boxDragging_) return groundSize;

    // Preview the same perspective used by a perched cat as the box
    // approaches a platform. Outside its footprint, keep floor perspective.
    const int far = AlleyScene::alleyY(AlleyScene::groundFarY(shop), floor_);
    const int near = nearGround();
    int closest = -1;
    int distance = 10000;
    for (unsigned i = 0; i < AlleyScene::anchorCount(shop); ++i) {
        const auto& anchor = AlleyScene::anchorAt(i, shop);
        const int foot = AlleyScene::footY(anchor, floor_, shop);
        if (!anchor.platform || foot >= near || abs(box_.x - anchor.x) > anchor.halfWidth) continue;
        if (abs(feet - foot) < distance) {
            distance = abs(feet - foot);
            closest = int(i);
        }
    }
    if (closest < 0 || feet >= far) return groundSize;
    const int surface = AlleyScene::footY(AlleyScene::anchorAt(unsigned(closest), shop), floor_, shop);
    const int progress = std::clamp((far - feet) * 256 / std::max(1, far - surface), 0, 256);
    return mix(groundSize, boxSizeAt(base, surface, closest), ease(progress));
}

int AlleyCat::platformX(int spot, int x, int size) const {
    const auto& platform = AlleyScene::anchorAt(unsigned(spot), CompanionOptions::inStore);
    const int room = std::max(0, platform.halfWidth - size / 2 - 3);
    return clampCat(std::clamp(x, platform.x - room, platform.x + room));
}

bool AlleyCat::movesBehindSquachy(int targetX) const {
    if (!CompanionOptions::alleyway || CompanionOptions::inStore ||
        !CompanionOptions::squachyVisible()) return false;
    int center = 0, halfWidth = 0, top = 0, bottom = 0;
    if (!squachyFootprint(center, halfWidth, top, bottom)) return false;
    const int clear = halfWidth + visualSize_ / 2;
    // Left-to-right routes cross behind Squachy and right-to-left routes
    // cross in the foreground without changing the requested destination.
    return cat_.x < center - clear && targetX > center + clear &&
        cat_.y > top && cat_.y - visualSize_ < bottom;
}

void AlleyCat::startWalk(uint32_t now) {
    const int speed = run_ ? AlleyScene::runSpeedPercent : AlleyScene::walkSpeedPercent;
    const int distance = std::max(abs(to_.x - from_.x), abs(to_.y - from_.y));
    enter(run_ ? Pose::Run : Pose::Walk, now,
          std::max(240, distance * (run_ ? 13 : 27) * 100 / std::max(1, speed)));
}

void AlleyCat::walkTo(int x, uint32_t now, Target target, bool run, int depthY) {
    walkingAfterTurn_ = true;
    target_ = target;
    run_ = run;
    from_ = cat_;
    fromGroundY_ = groundY_;
    toGroundY_ = depthY < 0 ? nearGround() : depthY;
    if (CompanionOptions::alleyway)
        x = AlleyScene::clampGroundX(x, toGroundY_, floor_,
            catSize_ * AlleyScene::perspective(toGroundY_, floor_, CompanionOptions::inStore) / 100,
            CompanionOptions::inStore);
    to_ = {clampCat(x), toGroundY_};
    behindWalk_ = movesBehindSquachy(to_.x);
    const int dx = to_.x - cat_.x;
    const int dy = to_.y - cat_.y;
    if (dy && (abs(dy) >= abs(dx) || (target == Target::Environment && dy < -15)))
        facingTo_ = dy < 0 ? Facing::Rear : Facing::Front;
    else if (dx)
        facingTo_ = dx < 0 ? Facing::Left : Facing::Right;
    if (facing_ != facingTo_) enter(Pose::Turn, now, AlleyScene::turnMs);
    else startWalk(now);
}

void AlleyCat::approachEnvironment(int spot, uint32_t now) {
    const bool inStore = CompanionOptions::inStore;
    if (spot < 0 || unsigned(spot) >= AlleyScene::anchorCount(inStore)) return;
    const auto& anchor = AlleyScene::anchorAt(unsigned(spot), inStore);
    routeSpot_ = spot;
    const int nearY = nearGround();
    int x = anchor.x;
    if (anchor.platform) {
        const int side = cat_.x <= anchor.x ? -1 : 1;
        x += side * (anchor.halfWidth + visualSize_ / 2 + 3);
    }
    // The alley's far door is approached along the road. The vent, hatch
    // and other walls can be investigated from the foreground.
    int depthY = nearY;
    // Approach the shop shelves from the back of the floor so the jump reads
    // as a climb up toward the products instead of a run from the foreground.
    if (inStore && anchor.platform &&
        (anchor.role == AlleyScene::UpperShelfRole || anchor.role == AlleyScene::LowerShelfRole))
        depthY = AlleyScene::alleyY(AlleyScene::groundFarY(true), floor_);
    if (!inStore && !anchor.platform && anchor.role == AlleyScene::DoorRole)
        depthY = std::clamp(AlleyScene::footY(anchor, floor_, false),
            AlleyScene::alleyY((AlleyScene::groundArea[1] + AlleyScene::groundArea[3]) / 2, floor_), nearY);
    walkTo(x, now, Target::Environment, false, depthY);
}

void AlleyCat::arriveEnvironment(int spot, uint32_t now) {
    const bool inStore = CompanionOptions::inStore;
    if (spot < 0 || unsigned(spot) >= AlleyScene::anchorCount(inStore)) return;
    const auto& anchor = AlleyScene::anchorAt(unsigned(spot), inStore);
    const int foot = AlleyScene::footY(anchor, floor_, inStore);
    if (anchor.platform && foot >= 2 && foot < nearGround()) {
        int landingX = anchor.x;
        if (inStore && (anchor.role == AlleyScene::UpperShelfRole ||
                        anchor.role == AlleyScene::LowerShelfRole)) {
            const int side = cat_.x <= anchor.x ? -1 : 1;
            const int size = std::max(16, catSize_ * depthScale_ / 100);
            landingX = platformX(spot, anchor.x + side * (anchor.halfWidth - size / 2 - 3), size);
        }
        leap({clampCat(landingX), foot}, now, Target::Platform);
    } else {
        facing_ = Facing::Rear;
        enter(Pose::Explore, now, 820);
    }
}

void AlleyCat::inspectBox(uint32_t now) {
    boxApproachX_ = box_.x;
    boxApproachY_ = boxGround();
    target_ = Target::Box;
    const Facing toward = box_.x == cat_.x ? facing_ : box_.x < cat_.x ? Facing::Left : Facing::Right;
    if (facing_ != toward) {
        facingTo_ = toward;
        walkingAfterTurn_ = false;
        enter(Pose::Turn, now, AlleyScene::turnMs);
    } else enter(Pose::Inspect, now, 950, pick(Words::Box));
}

void AlleyCat::startBoxApproach(uint32_t now) {
    const int side = cat_.x <= box_.x ? -1 : 1;
    const int gap = (boxSize_ + visualSize_) / 2 - 4;
    boxApproachX_ = box_.x;
    boxApproachY_ = boxGround();
    int approachY = boxDepthY();
    if (boxSupportSpot() >= 0) {
        const bool shop = CompanionOptions::inStore;
        approachY = shop ? AlleyScene::alleyY(AlleyScene::groundFarY(true), floor_) : nearGround();
    }
    walkTo(box_.x + side * gap, now, Target::Box, false, approachY);
}

void AlleyCat::leaveSupport(uint32_t now) {
    shelfBoxSwipe_ = false;
    const bool inStore = CompanionOptions::inStore;
    int edge = box_.x, width = boxSize_ / 2;
    if (!onBoxTop_ && sceneSpot_ >= 0) {
        const auto& support = AlleyScene::anchorAt(unsigned(sceneSpot_), inStore);
        edge = support.x;
        width = support.halfWidth;
    }
    const int side = edge < width_ / 2 ? 1 : -1;
    int landingX = clampCat(edge + side * (width + catSize_ / 2 + 6));
    int landingY = nearGround();
    if (!onBoxTop_ && sceneSpot_ >= 0 && inStore) {
        const int role = AlleyScene::anchorAt(unsigned(sceneSpot_), true).role;
        if (role == AlleyScene::UpperShelfRole || role == AlleyScene::LowerShelfRole) {
            // Step off the shelf almost vertically, onto the back edge of the
            // shop floor. Using the shelf's full half-width here sent her to
            // its far end (often the front corner of the room) on every exit.
            landingY = AlleyScene::alleyY(AlleyScene::groundFarY(true), floor_);
            const int floorSize = catSize_ * AlleyScene::perspective(landingY, floor_, true) / 100;
            landingX = AlleyScene::clampGroundX(cat_.x, landingY, floor_, floorSize, true);
        }
    }
    if (groundRequestPending_) {
        landingX = queuedGroundX_;
        landingY = queuedGroundY_;
        groundRequestPending_ = false;
    }
    if (CompanionOptions::alleyway) {
        const int floorSize = catSize_ * AlleyScene::perspective(landingY, floor_, inStore) / 100;
        landingX = AlleyScene::clampGroundX(landingX, landingY, floor_, floorSize, inStore);
    }
    sceneSpot_ = routeSpot_ = -1;
    onBoxTop_ = false;
    behindWalk_ = false;
    leap({landingX, landingY}, now, Target::Ground);
}

void AlleyCat::routeAwayFromSquachy(uint32_t now) {
    if (!CompanionOptions::alleyway || CompanionOptions::inStore ||
        !CompanionOptions::squachyVisible() || airborne() || sceneSpot_ >= 0 ||
        onBoxTop_ || pose_ == Pose::Attached || pose_ == Pose::Carry || pose_ == Pose::Concealed) return;
    int center = 0, halfWidth = 0, top = 0, bottom = 0;
    if (!squachyFootprint(center, halfWidth, top, bottom)) return;
    const int clearance = halfWidth + visualSize_ / 2 + 6;
    if (abs(cat_.x - center) >= clearance || cat_.y <= top || cat_.y - visualSize_ >= bottom) return;
    const int side = cat_.x < center ? -1 : 1;
    walkTo(center + side * (clearance + 8), now, Target::Ground);
    behindWalk_ = true;
}

void AlleyCat::returnFromShop(uint32_t now) {
    if (!CompanionOptions::alleyway || CompanionOptions::inStore || paused_) return;
    int dumpster = -1;
    for (unsigned i = 0; i < AlleyScene::anchorCount(false); ++i) {
        if (AlleyScene::anchorAt(i, false).role == AlleyScene::DumpsterRole) {
            dumpster = int(i);
            break;
        }
    }
    if (dumpster < 0) return;

    const int landingY = nearGround();
    const auto& support = AlleyScene::anchorAt(unsigned(dumpster), false);
    const int clear = support.halfWidth + std::max(16, visualSize_) / 2 + 6;
    int landingX = support.x + (cat_.x < support.x ? -clear : clear);
    landingX = AlleyScene::clampGroundX(landingX, landingY, floor_, visualSize_, false);

    // Keep the return jump on the same side of Squachy as its takeoff. The
    // entrance panel is above the dumpster, so this produces a visible drop
    // into the alley without teleporting across Squachy's footprint.
    int center = 0, halfWidth = 0, top = 0, bottom = 0;
    if (CompanionOptions::squachyVisible() &&
        squachyFootprint(center, halfWidth, top, bottom)) {
        const bool verticalOverlap = landingY > top && landingY - visualSize_ < bottom;
        const int margin = halfWidth + visualSize_ / 2 + 8;
        if (verticalOverlap && abs(landingX - center) < margin) {
            const int left = AlleyScene::clampGroundX(center - margin, landingY, floor_, visualSize_, false);
            const int right = AlleyScene::clampGroundX(center + margin, landingY, floor_, visualSize_, false);
            const int takeoffSide = cat_.x < center ? -1 : 1;
            const int preferred = takeoffSide < 0 ? left : right;
            const int alternate = takeoffSide < 0 ? right : left;
            landingX = abs(preferred - center) >= margin ? preferred : alternate;
        }
    }

    shopRoute_ = ShopRoute::None;
    shopExitPending_ = false;
    sceneSpot_ = routeSpot_ = queuedSceneSpot_ = -1;
    onBoxTop_ = behindWalk_ = false;
    groundRequestPending_ = false;
    leap({clampCat(landingX), landingY}, now, Target::Ground);
}

void AlleyCat::leap(Point destination, uint32_t now, Target target, bool falling) {
    from_ = cat_;
    to_ = destination;
    fromGroundY_ = groundY_;
    toGroundY_ = target == Target::Box ? boxDepthY() :
        (target == Target::Ground || target == Target::ShopEntry) ? destination.y : nearGround();
    jumpFromSize_ = visualSize_;
    target_ = target;
    if (abs(to_.x - from_.x) > 3) facing_ = to_.x > from_.x ? Facing::Right : Facing::Left;
    const bool crawl = target == Target::Box && box_.inverted && !falling;
    if (target != Target::Ground) emerging_ = false;
    if (target == Target::Box) {
        boxApproachX_ = box_.x;
        boxApproachY_ = boxGround();
    }
    const auto duckMs = crawl ? duckUnderBoxAnimation().duration() : 0;
    enter(falling ? Pose::Fall : crawl ? Pose::DuckUnderBox : Pose::Jump, now,
          falling ? 380 : crawl ? duckMs ? duckMs : 260u : uint32_t(AlleyScene::jumpMs));
}

void AlleyCat::throwCat(uint32_t now, float vx, float vy) {
    target_ = Target::Ground;
    sceneSpot_ = routeSpot_ = queuedSceneSpot_ = -1;
    onBoxTop_ = behindWalk_ = emerging_ = false;
    if (CompanionOptions::alleyway &&
        cat_.x != AlleyScene::clampGroundX(cat_.x, groundY_, floor_, visualSize_, CompanionOptions::inStore))
        groundY_ = nearGround();
    const int y = std::min(cat_.y, groundY_);
    // A low side flick gets a small paw-height hop so ground contact
    // does not discard all horizontal motion on the first physics step.
    if (y >= groundY_ - 3 && std::abs(vx) > 100 && vy > -105) vy = -105;
    const float throwScale = AlleyScene::throwSpeedPercent / 100.0f;
    flight_.launch(cat_.x, y, vx * throwScale, vy * throwScale, now);
    if (std::abs(vx) > 70) facing_ = vx < 0 ? Facing::Left : Facing::Right;
    enter(Pose::Flight, now, 0);
}

bool AlleyCat::tapEnvironment(int x, int y, uint32_t now) {
    return requestEnvironment(AlleyScene::nearest(x, y, floor_, CompanionOptions::inStore), now);
}

bool AlleyCat::requestEnvironment(int spot, uint32_t now) {
    if (!CompanionOptions::alleyway || spot < 0 ||
        unsigned(spot) >= AlleyScene::anchorCount(CompanionOptions::inStore) ||
        pose_ == Pose::Concealed || pose_ == Pose::Carry) return false;
    groundRequestPending_ = false;
    if (sceneSpot_ == spot || (routeSpot_ == spot && (airborne() || target_ == Target::Environment)))
        return true;
    boxRequested_ = false;
    queuedSceneSpot_ = spot;
    // Change the destination, never the support, while a leap is in progress.
    if (airborne()) return true;
    if (sceneSpot_ >= 0 || onBoxTop_) {
        leaveSupport(now);
    } else if (pose_ == Pose::Attached) {
        leap({cat_.x, nearGround()}, now, Target::Ground);
    } else {
        queuedSceneSpot_ = -1;
        approachEnvironment(spot, now);
    }
    return true;
}

bool AlleyCat::requestShopEntry(int dumpsterSpot, int panelX, int panelY, uint32_t now) {
    if (!CompanionOptions::alleyway || CompanionOptions::inStore ||
        dumpsterSpot < 0 || unsigned(dumpsterSpot) >= AlleyScene::anchorCount(false) ||
        AlleyScene::anchorAt(unsigned(dumpsterSpot), false).role != AlleyScene::DumpsterRole ||
        shopRoute_ != ShopRoute::None) return false;
    shopRoute_ = ShopRoute::Enter;
    shopPanelX_ = panelX;
    shopPanelY_ = panelY;
    if (pose_ == Pose::Concealed) {
        queuedSceneSpot_ = dumpsterSpot;
        leaveBox(now);
        return true;
    }
    if (sceneSpot_ == dumpsterSpot) {
        enter(Pose::Platform, now, 180);
        return true;
    }
    if (!requestEnvironment(dumpsterSpot, now)) {
        shopRoute_ = ShopRoute::None;
        return false;
    }
    return true;
}

bool AlleyCat::requestShopExit(int doorX, uint32_t now) {
    if (!CompanionOptions::alleyway || !CompanionOptions::inStore ||
        shopRoute_ != ShopRoute::None || pose_ == Pose::Carry) return false;
    shopRoute_ = ShopRoute::Exit;
    shopDoorX_ = doorX;
    if (pose_ == Pose::Concealed) {
        leaveBox(now);
        return true;
    }
    if (airborne()) return true;
    if (sceneSpot_ >= 0 || onBoxTop_) leaveSupport(now);
    else if (pose_ == Pose::Attached) leap({cat_.x, nearGround()}, now, Target::Ground);
    else walkTo(shopDoorX_, now, Target::ShopExit);
    return true;
}

void AlleyCat::cancelShopTransition(uint32_t now) {
    if (shopRoute_ == ShopRoute::None) return;
    shopRoute_ = ShopRoute::None;
    shopEntryPending_ = shopExitPending_ = false;
    queuedSceneSpot_ = -1;
    groundRequestPending_ = false;
    routeSpot_ = -1;
    if (pose_ == Pose::Turn || pose_ == Pose::Walk || pose_ == Pose::Run ||
        pose_ == Pose::Jump || pose_ == Pose::Fall || pose_ == Pose::Land) {
        target_ = Target::Ground;
        run_ = walkingAfterTurn_ = behindWalk_ = false;
        from_ = to_ = cat_;
        fromGroundY_ = toGroundY_ = groundY_;
        enter(Pose::Sit, now, random(AlleyScene::idleMinMs, AlleyScene::idleMaxMs));
    }
}

bool AlleyCat::requestGround(int x, int y, uint32_t now) {
    if (!CompanionOptions::alleyway || !CompanionOptions::inStore ||
        pose_ == Pose::Concealed || pose_ == Pose::Carry) return false;
    const int farY = AlleyScene::alleyY(AlleyScene::groundFarY(true), floor_);
    y = std::clamp(y, farY, nearGround());
    x = AlleyScene::clampGroundX(x, y, floor_, catSize_ * AlleyScene::perspective(y, floor_, true) / 100, true);
    queuedGroundX_ = x;
    queuedGroundY_ = y;
    groundRequestPending_ = true;
    queuedSceneSpot_ = -1;
    if (pose_ == Pose::Attached) {
        groundRequestPending_ = false;
        leap({x, y}, now, Target::Ground);
    } else if (airborne()) {
        return true;
    } else if (sceneSpot_ >= 0 || onBoxTop_) {
        leaveSupport(now);
    } else {
        groundRequestPending_ = false;
        walkTo(x, now, Target::Ground, false, y);
    }
    return true;
}

void AlleyCat::shuffle(uint32_t now) {
    box_.from = box_.x;
    const int stride = int(random(42, 87));
    box_.to = clampBox(box_.x + (box_.x < width_ / 2 ? stride : -stride));
    if (boxSupportSpot() >= 0) {
        const auto& support = AlleyScene::anchorAt(unsigned(boxSupportSpot()), CompanionOptions::inStore);
        const int room = std::max(0, support.halfWidth - boxSize_ / 2);
        box_.to = std::clamp(box_.to, support.x - room, support.x + room);

    }
    setBox(BoxState::Shuffling, now, random(1450, 2250));
    sound_ = Reaction::BoxMove;
    if (!snakeAt_ || now - snakeAt_ >= 90000) {
        snakePending_ = true;
        snakeAt_ = now ? now : 1;
    } else if (random(4) == 0) queueLine(pick(Words::Sneak), now);
}

void AlleyCat::leaveBox(uint32_t now) {
    const bool inStore = CompanionOptions::inStore;
    const int sourceGround = boxGround();
    const int sourceDepth = boxDepthY();
    const int support = boxSupportSpot();
    const bool shelf = inStore && support >= 0 &&
        unsigned(support) < AlleyScene::anchorCount(true) &&
        (AlleyScene::anchorAt(unsigned(support), true).role == AlleyScene::UpperShelfRole ||
         AlleyScene::anchorAt(unsigned(support), true).role == AlleyScene::LowerShelfRole);
    const int exitY = nearGround();
    box_.occupied = false;
    setBox(box_.inverted ? BoxState::Inverted : BoxState::Empty, now);
    cat_ = {box_.x, sourceGround - boxSize_ / 3};
    emerging_ = true;
    int side = box_.x < width_ / 2 ? -1 : 1;
    int center = 0, halfWidth = 0, top = 0, bottom = 0;
    const bool hasSquachy = CompanionOptions::squachyVisible() &&
        squachyFootprint(center, halfWidth, top, bottom);
    if (hasSquachy && box_.x > center - halfWidth && box_.x < center + halfWidth)
        side = box_.x < center ? -1 : 1;
    int exitX = box_.x + side * ((boxSize_ + catSize_) / 2 + 7);
    if (hasSquachy) {
        const int clear = halfWidth + catSize_ / 2 + 5;
        exitX = box_.x <= center ? std::min(exitX, center - clear)
                                 : std::max(exitX, center + clear);
    }
    groundY_ = sourceDepth;
    sceneSpot_ = routeSpot_ = -1;
    onBoxTop_ = false;
    visualSize_ = std::min(visualSize_, boxSize_ * 4 / 5);
    if (shelf) {
        routeSpot_ = support;
        shelfBoxSwipe_ = true;
        const int shelfSize = sizeOnPlatform(support, catSize_ *
            AlleyScene::perspective(AlleyScene::alleyY(AlleyScene::groundFarY(true), floor_), floor_, true) / 100);
        int landingX = platformX(support, exitX, shelfSize);
        if (abs(landingX - box_.x) < (boxSize_ + shelfSize) / 2)
            landingX = platformX(support, box_.x - side * ((boxSize_ + shelfSize) / 2 + 4), shelfSize);
        leap({landingX, sourceDepth}, now, Target::Platform);
        return;
    }
    if (CompanionOptions::alleyway) {
        const int floorSize = catSize_ * AlleyScene::perspective(exitY, floor_, inStore) / 100;
        exitX = AlleyScene::clampGroundX(exitX, exitY, floor_, floorSize, inStore);
    }
    leap({clampCat(exitX), exitY}, now, Target::Ground);
}

void AlleyCat::flipBox(uint32_t now) {
    if (box_.state == BoxState::Flipping) return;
    if (onBoxTop_) leaveSupport(now);
    boxRequested_ = !box_.inverted;
    sound_ = Reaction::BoxMove;
    const auto flipMs = flipBoxAnimation().duration();
    setBox(BoxState::Flipping, now, flipMs ? flipMs : uint32_t(AlleyScene::boxFlipMs));
}

void AlleyCat::tapBox(uint32_t now) {
    if (box_.state == BoxState::Flipping) return;
    if (!box_.occupied) {
        boxRequested_ = true;
        queuedSceneSpot_ = -1;
        if (!airborne() && (sceneSpot_ >= 0 || onBoxTop_)) {
            if (sceneSpot_ == boxSupportSpot() && !onBoxTop_) inspectBox(now);
            else leaveSupport(now);
        }
        return;
    }
    if (box_.inverted) {
        if (box_.state == BoxState::Checking) leaveBox(now);
        else setBox(BoxState::Checking, now, 1900);
        sound_ = Reaction::Chirp;
        return;
    }
    // Every ordinary tap while she is inside gets an immediate paw-out
    // reaction, even if the box had been peeking or sleeping.
    sound_ = Reaction::Swat;
    box_.swat = (box_.swat + 1 + random(2)) % 3;
    setBox(BoxState::Swatting, now, random(600, 1000));
    enter(Pose::Concealed, now, 0, pick(Words::Swat));
}

bool AlleyCat::shelfBoxHit(int x, int y) const {
    return CompanionOptions::inStore && boxSupportSpot() >= 0 && boxHit_.contains(x, y);
}

void AlleyCat::dropShelfBox(uint32_t now) {
    const int releaseFoot = boxFoot();
    const int landingY = AlleyScene::alleyY(
        (AlleyScene::groundFarY(true) + AlleyScene::groundNearY(true)) / 2, floor_);
    box_.support = -1;
    box_.depth = floor_ - landingY;
    box_.lift = boxDropOffset_ = landingY - releaseFoot;
    boxDropStarted_ = now;
    shelfBoxFall_ = boxDropOffset_ > 0;
    sound_ = Reaction::BoxMove;
    shelfBoxSwipe_ = false;
    boxRequested_ = false;
    setBox(box_.occupied ? (box_.inverted ? BoxState::Checking : BoxState::Hidden)
                         : (box_.inverted ? BoxState::Inverted : BoxState::Empty),
           now, box_.occupied ? 1400 : 0);
}

void AlleyCat::placeBox(uint32_t now) {
    shelfBoxSwipe_ = false;
    const int releaseFoot = boxFoot();
    box_.support = -1;
    const int snapTolerance = std::max(10, boxSize_ / 4);
    int distance = 10000;
    int landingY = nearGround();
    if (CompanionOptions::alleyway) {
        const bool inStore = CompanionOptions::inStore;
        const int far = AlleyScene::alleyY(AlleyScene::groundFarY(inStore), floor_);
        landingY = std::clamp(releaseFoot, std::min(far, landingY), landingY);
        for (unsigned i = 0; i < AlleyScene::anchorCount(inStore); ++i) {
            const auto& surface = AlleyScene::anchorAt(i, inStore);
            if (!surface.platform || abs(box_.x - surface.x) > surface.halfWidth) continue;
            const int surfaceY = AlleyScene::footY(surface, floor_, inStore);
            const int overShelf = surfaceY - releaseFoot;
            const int offset = abs(overShelf);
            // Shop shelves are about 40 pixels apart. Accept a release
            // halfway above a shelf, with less tolerance below its lip.
            const int aboveTolerance = inStore ? std::max(24, snapTolerance) : snapTolerance;
            if (surfaceY < 2 || surfaceY >= nearGround() || offset >= distance ||
                overShelf > aboveTolerance || overShelf < -snapTolerance) continue;
            box_.support = int(i);
            distance = offset;
            landingY = surfaceY;
        }
    }
    if (box_.support >= 0) {
        const auto& surface = AlleyScene::anchorAt(unsigned(box_.support), CompanionOptions::inStore);
        // Keep the dropped X if its center rests on the surface. A wide box
        // can overhang a little without being pulled across the platform.
        const int boxBase = AlleyScene::boxBaseSize * CompanionOptions::BoxSizes[CompanionOptions::box] / 100;
        const int size = boxSizeAt(boxBase, landingY, box_.support);
        const int margin = std::clamp(size / 4, 1, surface.halfWidth);
        box_.x = std::clamp(box_.x, surface.x - surface.halfWidth + margin,
                            surface.x + surface.halfWidth - margin);
    }
    box_.depth = floor_ - landingY;
    shelfBoxFall_ = false;
    box_.lift = boxDropOffset_ = landingY - releaseFoot;
    boxDropStarted_ = now;
    boxDragging_ = false;
    if (box_.inverted && box_.occupied) setBox(BoxState::Checking, now, 1100);
}

void AlleyCat::advanceBox(uint32_t now) {
    if (shelfBoxTapPending_ && contact_ != Contact::Box && now - boxTapAt_ > DoubleTapMs) {
        shelfBoxTapPending_ = false;
        boxTapAt_ = 0;
        if (CompanionOptions::inStore && boxSupportSpot() >= 0 && !boxDragging_ &&
            box_.state != BoxState::Flipping) dropShelfBox(now);
    }
    if (boxDropOffset_ && !boxDragging_) {
        if (shelfBoxFall_) {
            // In screen pixels, let cardboard accelerate at half the cat's
            // gravity so its descent is readable on either shelf.
            const float seconds = (now - boxDropStarted_) / 1000.0f;
            const float fallen = 0.25f * AlleyScene::gravity * seconds * seconds;
            box_.lift = fallen >= boxDropOffset_ ? 0 : boxDropOffset_ - int(fallen);
        } else {
            const int q = ease(fraction(now - boxDropStarted_, std::clamp(abs(boxDropOffset_) * 3, 100, 300)));
            box_.lift = mix(boxDropOffset_, 0, q);
        }
        if (!box_.lift) {
            boxDropOffset_ = 0;
            shelfBoxFall_ = false;
        }
    }
    if (box_.occupied) cat_ = {box_.x, boxFoot()};
    if (contact_ == Contact::Box && box_.state != BoxState::Flipping) return;
    const uint32_t elapsed = now - box_.start;
    if (box_.state == BoxState::Shuffling) {
        const int q = fraction(elapsed, box_.duration);
        box_.x = mix(box_.from, box_.to, ease(q));
        if (box_.occupied) cat_.x = box_.x;
    }
    if (!box_.duration || elapsed < box_.duration) return;
    switch (box_.state) {
    case BoxState::Flipping:
        box_.inverted = !box_.inverted;
        if (box_.inverted && box_.occupied) shuffle(now);
        else if (!box_.inverted && box_.occupied) leaveBox(now);
        else setBox(box_.inverted ? BoxState::Inverted : BoxState::Empty, now);
        break;
    case BoxState::Peeking:
        if (random(3) == 0) leaveBox(now);
        else setBox(BoxState::Hidden, now, random(2900, 6200));
        break;
    case BoxState::Hidden:
        setBox(random(3) == 0 ? BoxState::Sleeping : BoxState::Peeking, now, random(2400, 6500));
        break;
    case BoxState::Sleeping: setBox(BoxState::Peeking, now, 2300); break;
    case BoxState::Swatting: setBox(BoxState::Hidden, now, random(1900, 3300)); break;
    case BoxState::Shuffling: setBox(BoxState::Checking, now, random(1000, 2100)); break;
    case BoxState::Checking:
        if (random(3) == 0) flipBox(now);
        else shuffle(now);
        break;
    default: break;
    }
}

void AlleyCat::advanceCat(uint32_t now) {
    if (pose_ == Pose::Attached && anchorReady_) cat_ = socket(target_);
    if (pose_ == Pose::Carry || pose_ == Pose::Concealed) return;
    if (onBoxTop_ && boxDragging_) {
        leaveSupport(now);
        return;
    }
    const uint32_t elapsed = now - at_;
    const int q = fraction(elapsed, duration_);
    // An in-progress approach must be re-planned when the box is moved or
    // flipped. Finish the current leap safely before issuing the next route.
    if (target_ == Target::Box && pose_ != Pose::Fall &&
        (abs(box_.x - boxApproachX_) > 5 || abs(boxGround() - boxApproachY_) > 4 ||
         boxDragging_ || box_.state == BoxState::Flipping)) {
        if (sceneSpot_ >= 0) leaveSupport(now);
        else if (cat_.y < groundY_) leap({cat_.x, groundY_}, now, Target::Ground, true);
        else {
            target_ = Target::Ground;
            enter(Pose::Sit, now, 500);
        }
        return;
    }
    switch (pose_) {
    case Pose::Turn:
        if (q == 256) {
            facing_ = facingTo_;
            if (walkingAfterTurn_) startWalk(now);
            else if (target_ == Target::Box && boxRequested_)
                enter(Pose::Inspect, now, 950, pick(Words::Box));
            else enter(Pose::Sit, now, 3100, pick(Words::Look));
        }
        return;
    case Pose::Walk:
    case Pose::Run:
        groundY_ = mix(fromGroundY_, toGroundY_, ease(q));
        cat_ = {mix(from_.x, to_.x, ease(q)), groundY_};
        if (q == 256) {
            if (target_ == Target::Box) {
                const int support = boxSupportSpot();
                if (support >= 0) {
                    const bool inStore = CompanionOptions::inStore;
                    const auto& surface = AlleyScene::anchorAt(unsigned(support), inStore);
                    const int side = cat_.x <= box_.x ? -1 : 1;
                    const int usableWidth = std::max(0, surface.halfWidth - 6);
                    const int landingX = surface.x + side * usableWidth;
                    routeSpot_ = support;
                    leap({clampCat(landingX), AlleyScene::footY(surface, floor_, inStore)},
                         now, Target::Platform);
                } else inspectBox(now);
            } else if (target_ == Target::Environment) {
                arriveEnvironment(routeSpot_, now);
            } else if (target_ == Target::ShopExit) {
                enter(Pose::Land, now, 420);
            } else {
                enter(Pose::Land, now, 280);
            }
        }
        return;
    case Pose::ShelfWalk:
        cat_ = {mix(from_.x, to_.x, ease(q)), to_.y};
        facing_ = facingTo_;
        if (q == 256) enter(Pose::Platform, now, shelfBoxSwipe_ ? 1 : random(2100, 4800));
        return;
    case Pose::Flight: {
        const bool inStore = CompanionOptions::inStore;
        AlleyMotion::Surface surfaces[AlleyLayout::MaxAnchors + 2] = {{0, width_, groundY_}};
        int spots[AlleyLayout::MaxAnchors + 2] = {-1};
        unsigned count = 1;
        if (CompanionOptions::alleyway) {
            for (unsigned i = 0; i < AlleyScene::anchorCount(inStore); ++i) {
                const auto& anchor = AlleyScene::anchorAt(i, inStore);
                const int foot = AlleyScene::footY(anchor, floor_, inStore);
                if (!anchor.platform || foot < 2 || foot >= groundY_) continue;
                spots[count] = int(i);
                surfaces[count++] = {anchor.x - anchor.halfWidth, anchor.x + anchor.halfWidth, foot};
            }
        }
        if (!boxDragging_ && !boxDropOffset_ && box_.state != BoxState::Flipping) {
            spots[count] = -2;
            surfaces[count++] = {box_.x - boxSize_ / 3, box_.x + boxSize_ / 3, boxGround() - boxSize_ / 2};
        }
        const int margin = std::min(visualSize_ / 2 + 2, width_ / 2);
        int contactSurface = -1;
        const int ceiling = std::min(int(std::floor(flight_.y)), visualSize_ / 2);
        const bool landed = flight_.tick(now, margin, width_ - margin, ceiling, surfaces, count,
            AlleyScene::gravity, AlleyScene::bounceThreshold, AlleyScene::bounceResponsePercent,
            AlleyScene::wallBouncePercent, AlleyScene::groundFrictionPercent, &contactSurface);
        cat_ = {int(std::lround(flight_.x)), int(std::lround(flight_.y))};
        if (landed) {
            const int support = contactSurface < 0 ? -1 : spots[contactSurface];
            onBoxTop_ = support == -2;
            sceneSpot_ = support >= 0 ? support : -1;
            sound_ = Reaction::Land;
            jumpFromSize_ = visualSize_;
            enter(Pose::Land, now, flight_.impact > 330 ? 530 : 280);
        }
        return;
    }
    case Pose::Explore: {
        if (q != 256) return;
        if (routeSpot_ < 0 || unsigned(routeSpot_) >= AlleyScene::anchorCount(CompanionOptions::inStore)) {
            enter(Pose::Sit, now, 500);
            return;
        }
        const auto& anchor = AlleyScene::anchorAt(unsigned(routeSpot_), CompanionOptions::inStore);
        uint8_t comment = Words::Sniff;
        switch (anchor.role) {
        case AlleyScene::CrateRole: comment = Words::Crate; break;
        case AlleyScene::DumpsterRole: comment = Words::Dumpster; break;
        case AlleyScene::VentRole: comment = Words::Vent; break;
        case AlleyScene::DoorRole: comment = Words::Door; break;
        case AlleyScene::HatchRole: comment = Words::Hatch; break;
        case AlleyScene::UpperShelfRole: comment = Words::UpperShelf; break;
        case AlleyScene::LowerShelfRole: comment = Words::LowerShelf; break;
        default: break;
        }
        if (!sceneTalkAt_ || now - sceneTalkAt_ >= 17000) {
            sceneLine_ = sceneSay(pick(comment));
            sceneTalkAt_ = now;
        }
        sound_ = Reaction::Ambient;
        enter(Pose::Investigate, now, 1050);
        return;
    }
    case Pose::Investigate:
        if (q == 256) {
            routeSpot_ = -1;
            enter(Pose::Sit, now, random(AlleyScene::idleMinMs, AlleyScene::idleMaxMs));
        }
        return;
    case Pose::Platform:
        if (q == 256) {
            if (shopRoute_ == ShopRoute::Enter && !CompanionOptions::inStore && sceneSpot_ >= 0 &&
                AlleyScene::anchorAt(unsigned(sceneSpot_), false).role == AlleyScene::DumpsterRole) {
                // Release the dumpster's behind-object depth flag as the
                // takeoff begins so the leap into the panel stays visible.
                sceneSpot_ = -1;
                routeSpot_ = -1;
                leap({clampCat(shopPanelX_), shopPanelY_}, now, Target::ShopEntry);
                return;
            }
            // A shelf visit sometimes turns into a curious paw swipe. The
            // store consumes the event and animates the nearest loose item.
            const int role = sceneSpot_ >= 0 ? AlleyScene::anchorAt(sceneSpot_, CompanionOptions::inStore).role : AlleyScene::CustomRole;
            const bool onShelf = role == AlleyScene::UpperShelfRole || role == AlleyScene::LowerShelfRole;
            const bool canSwatBox = CompanionOptions::inStore && onShelf &&
                sceneSpot_ == boxSupportSpot() && !boxDragging_ && !box_.occupied &&
                box_.state != BoxState::Flipping;
            if (canSwatBox && (shelfBoxSwipe_ || random(100) < AlleyScene::shelfKnockChancePercent)) {
                shelfBoxSwipe_ = true;
                const int reach = (visualSize_ + boxSize_) / 2;
                if (abs(cat_.x - box_.x) > reach) {
                    const int side = cat_.x < box_.x ? -1 : 1;
                    const int pawPosition = platformX(sceneSpot_, box_.x + side * (reach - 3), visualSize_);
                    from_ = cat_;
                    to_ = {pawPosition, cat_.y};
                    facingTo_ = pawPosition < cat_.x ? Facing::Left : Facing::Right;
                    enter(Pose::ShelfWalk, now, std::max(240, abs(pawPosition - cat_.x) * 24));
                } else {
                    facing_ = box_.x < cat_.x ? Facing::Left : Facing::Right;
                    enter(Pose::Knock, now, 430);
                }
                return;
            }
            shelfBoxSwipe_ = false;
            if (CompanionOptions::inStore && onShelf &&
                random(100) < AlleyScene::shelfKnockChancePercent) {
                shelfKnockPending_ = true;
                sound_ = Reaction::Boop;
                enter(Pose::Knock, now, 900, pick(Words::Shelf));
                return;
            }
            if (CompanionOptions::inStore && onShelf) {
                if (random(100) < AlleyScene::shelfSleepChancePercent) {
                    enter(Pose::Curl, now, 850);
                    return;
                }
                if (random(3) != 0) {
                    const int pixels = catSize_ * depthScale_ / 100;
                    const auto& shelf = AlleyScene::anchorAt(unsigned(sceneSpot_), true);
                    const int side = cat_.x < shelf.x ? 1 : -1;
                    const int edge = platformX(sceneSpot_, shelf.x + side * shelf.halfWidth, pixels);
                    from_ = cat_;
                    to_ = {edge, cat_.y};
                    facingTo_ = to_.x < cat_.x ? Facing::Left : Facing::Right;
                    enter(Pose::ShelfWalk, now, std::max(650, abs(to_.x - from_.x) * 24));
                    return;
                }
            }
            leaveSupport(now);
        }
        return;
    case Pose::Knock:
        if (shelfBoxSwipe_ && q >= 128) {
            shelfBoxSwipe_ = false;
            if (sceneSpot_ >= 0 && sceneSpot_ == boxSupportSpot() && !boxDragging_ &&
                !box_.occupied && box_.state != BoxState::Flipping &&
                abs(cat_.x - box_.x) <= (visualSize_ + boxSize_) / 2) {
                dropShelfBox(now);
            }
        }
        if (q == 256) enter(Pose::Platform, now, 1000);
        return;
    case Pose::DuckUnderBox:
        if (q == 256) {
            // Hold a visible crouch before the motion starts so the cat
            // clearly ducks down before crawling beneath the overturned box.
            const auto crawlMs = underBoxAnimation().duration();
            enter(Pose::Crawl, now, crawlMs ? crawlMs : uint32_t(AlleyScene::jumpMs));
        }
        return;
    case Pose::BoxEnter: {
        // Give the climb a clear hop over the near flap. The old shallow
        // two-stage lift read as a walk into the box, especially at small
        // perspective sizes. Keep ground depth fixed while the sprite arcs
        // up and then tucks down into the opening.
        constexpr int ArcDenominator = 16384; // max(q * (256 - q)) at q = 128
        const int hopHeight = std::max(18, visualSize_ * 3 / 5);
        const int arcLift = hopHeight * q * (256 - q) / ArcDenominator;
        const int progress = ease(q);
        cat_ = {mix(from_.x, to_.x, progress),
                mix(from_.y, to_.y, progress) - arcLift};
        if (q != 256) return;
        box_.occupied = true;
        boxRequested_ = false;
        enter(Pose::Concealed, now, 0, pick(Words::Hiding));
        setBox(BoxState::Peeking, now, random(2100, 3800));
        return;
    }
    case Pose::Jump:
    case Pose::Fall:
    case Pose::Crawl: {
        auto end = to_;
        if ((target_ == Target::Crown || target_ == Target::Hand) && anchorReady_) end = socket(target_);
        if (target_ == Target::Box) end = {box_.x, boxGround() - (box_.inverted ? 0 : boxSize_ / 3)};
        groundY_ = mix(fromGroundY_, toGroundY_, ease(q));
        cat_.x = mix(from_.x, end.x, q);
        cat_.y = pose_ == Pose::Fall ? mix(from_.y, end.y, q * q / 256)
            : mix(from_.y, end.y, q) - (pose_ == Pose::Jump ? q * (256 - q) / 570 : 0);
        if (q != 256) return;
        emerging_ = false;
        if (target_ == Target::Box && !box_.occupied && box_.state != BoxState::Flipping) {
            sound_ = Reaction::Land;
            box_.occupied = true;
            boxRequested_ = false;
            enter(Pose::Concealed, now, 0, pick(Words::Hiding));
            if (box_.inverted) shuffle(now);
            else setBox(BoxState::Peeking, now, random(2100, 3800));
        } else if (target_ == Target::Platform && routeSpot_ >= 0 &&
                   unsigned(routeSpot_) < AlleyScene::anchorCount(CompanionOptions::inStore)) {
            sceneSpot_ = routeSpot_;
            routeSpot_ = -1;
            sound_ = Reaction::Land;
            if (queuedSceneSpot_ >= 0 || (boxRequested_ && boxSupportSpot() != sceneSpot_))
                leaveSupport(now);
            else if (shopRoute_ == ShopRoute::Exit) leaveSupport(now);
            else if (shelfBoxSwipe_) enter(Pose::Platform, now, 450);
            else if (boxRequested_) inspectBox(now);
            else if (shopRoute_ == ShopRoute::Enter && !CompanionOptions::inStore &&
                     AlleyScene::anchorAt(unsigned(sceneSpot_), false).role == AlleyScene::DumpsterRole)
                enter(Pose::Platform, now, 180);
            else enter(Pose::Platform, now, random(2600, 5200));
        } else if (target_ == Target::ShopEntry) {
            sound_ = Reaction::Land;
            // The takeoff and arc carry the entrance beat; keep the panel
            // landing brief so Alley Cat does not appear to sit at the doorway.
            enter(Pose::Land, now, 90);
        } else if ((target_ == Target::Crown || target_ == Target::Hand) && fits(target_)) {
            sound_ = Reaction::Land;
            enter(Pose::Attached, now, target_ == Target::Crown ? random(30000, 60000) : 4200,
                  target_ == Target::Crown ? pick(Words::Perch) : pick(Words::Held));
        } else if (cat_.y < groundY_) leap({cat_.x, groundY_}, now, Target::Ground, true);
        else {
            sound_ = Reaction::Land;
            enter(Pose::Land, now, 260);
        }
        return;
    }
    case Pose::Attached:
        if (anchorReady_ && elapsed < duration_) return;
        leap({clampCat(cat_.x + (cat_.x < width_ / 2 ? -49 : 49)), nearGround()}, now, Target::Ground);
        return;
    default: break;
    }
    const bool readyForBox = pose_ == Pose::Sit || pose_ == Pose::Groom || pose_ == Pose::Wake ||
        pose_ == Pose::Investigate || (pose_ == Pose::Land && q == 256);
    if (boxRequested_ && !box_.occupied && !boxDragging_ && !boxDropOffset_ && box_.state != BoxState::Flipping &&
        readyForBox && contact_ == Contact::None) {
        if (onBoxTop_ || sceneSpot_ >= 0) {
            if (sceneSpot_ == boxSupportSpot() && !onBoxTop_) inspectBox(now);
            else leaveSupport(now);
        } else startBoxApproach(now);
        return;
    }
    if (elapsed < duration_) return;
    switch (pose_) {
    case Pose::Inspect:
        if (target_ == Target::Box && !box_.inverted) {
            // Save a fixed approach point for the climb over the flap.
            from_ = cat_;
            facing_ = box_.x < cat_.x ? Facing::Left : Facing::Right;
            facingTo_ = facing_;
            to_ = {box_.x, boxGround() - boxSize_ / 5};
            jumpFromSize_ = visualSize_;
            const auto entryMs = enterBoxAnimation().duration();
            enter(Pose::BoxEnter, now, entryMs ? entryMs : uint32_t(AlleyScene::boxEntryMs));
        } else leap({box_.x, boxGround()}, now, Target::Box);
        return;
    case Pose::Curl: sound_ = Reaction::Sleep; enter(Pose::Sleep, now, random(5200, 9300), pick(Words::Nap)); return;
    case Pose::Sleep:
        sound_ = Reaction::Mew;
        enter(Pose::Wake, now, 1150, pick(Words::Wake));
        return;
    case Pose::Pounce:
        walkTo(cat_.x + (facing_ == Facing::Left ? -43 : 43), now, Target::Ground, true);
        return;
    case Pose::Wake:
        if (CompanionOptions::inStore && sceneSpot_ >= 0 && AlleyScene::anchorAt(sceneSpot_, true).platform) {
            enter(Pose::Platform, now, random(2600, 5200));
            return;
        }
        break;
    case Pose::Sit: break;
    case Pose::Land:
        if (target_ == Target::ShopEntry && shopRoute_ == ShopRoute::Enter) {
            shopRoute_ = ShopRoute::None;
            shopEntryPending_ = true;
            target_ = Target::Ground;
            return;
        }
        if (target_ == Target::ShopExit && shopRoute_ == ShopRoute::Exit) {
            shopRoute_ = ShopRoute::None;
            shopExitPending_ = true;
            target_ = Target::Ground;
            return;
        }
        if (shopRoute_ == ShopRoute::Exit) {
            if (sceneSpot_ >= 0 || onBoxTop_) leaveSupport(now);
            else walkTo(shopDoorX_, now, Target::ShopExit);
            return;
        }
        if (groundRequestPending_) {
            if (sceneSpot_ >= 0 || onBoxTop_) {
                leaveSupport(now);
            } else {
                const int x = queuedGroundX_, y = queuedGroundY_;
                groundRequestPending_ = false;
                walkTo(x, now, Target::Ground, false, y);
            }
            return;
        }
        if (queuedSceneSpot_ >= 0) {
            if (sceneSpot_ >= 0 || onBoxTop_) {
                leaveSupport(now);
            } else {
                const int next = queuedSceneSpot_;
                queuedSceneSpot_ = -1;
                approachEnvironment(next, now);
            }
            return;
        }
        if (sceneSpot_ >= 0 || onBoxTop_) {
            enter(Pose::Platform, now, 3100);
            return;
        }
        [[fallthrough]];
    default:
        if ((pose_ == Pose::Boop || pose_ == Pose::Pet) && (sceneSpot_ >= 0 || onBoxTop_))
            enter(Pose::Platform, now, 1800);
        else enter(Pose::Sit, now, random(AlleyScene::idleMinMs, AlleyScene::idleMaxMs));
        behindWalk_ = false;
        return;
    }
    const unsigned availableAnchors = AlleyScene::anchorCount(CompanionOptions::inStore);
    if (CompanionOptions::alleyway && availableAnchors && random(100) < AlleyScene::exploreChancePercent &&
        requestEnvironment(int(random(availableAnchors)), now)) return;
    int choice = random(8);
    if (choice == lastChoice_) choice = (choice + 1) % 8;
    lastChoice_ = choice;
    const int wander = int(random(45, 109)) * (cat_.x < width_ / 2 ? 1 : -1);
    switch (choice) {
    case 0: enter(Pose::Curl, now, 850); break;
    case 1: enter(Pose::Groom, now, 2900); break;
    case 2: if (CompanionOptions::inStore) walkTo(cat_.x + wander, now, Target::Ground);
            else boxRequested_ = true;
            break;
    case 3:
        if (fits(Target::Crown) && abs(cat_.x - crown_.x) < 115) leap(crown_, now, Target::Crown);
        else walkTo(cat_.x + wander, now, Target::Ground);
        break;
    case 4: turnTo(Facing::Rear, now); break;
    case 5: turnTo(Facing::Front, now); break;
    case 6: enter(Pose::Pounce, now, 380); break;
    default: walkTo(cat_.x + wander, now, Target::Ground, random(2)); break;
    }
}

unsigned AlleyCat::animationId() const {
    using Id = AlleyAnimations::Id;
    switch (pose_) {
    case Pose::Sit: return unsigned(Id::Idle);
    case Pose::Turn: return unsigned(Id::Turn);
    case Pose::Walk: return unsigned(Id::Walk);
    case Pose::ShelfWalk: return unsigned(Id::ShelfWalk);
    case Pose::Run: return unsigned(Id::Run);
    case Pose::Jump: return unsigned(target_ == Target::Crown ? Id::JumpToHead : Id::Jump);
    case Pose::Fall: return unsigned(Id::Fall);
    case Pose::Flight: return unsigned(Id::Throw);
    case Pose::DuckUnderBox: return unsigned(Id::DuckUnderBox);
    case Pose::Crawl: return unsigned(Id::CrawlUnderBox);
    case Pose::BoxEnter: return unsigned(Id::EnterBox);
    case Pose::Land: return unsigned(Id::Land);
    case Pose::Explore: return unsigned(Id::Explore);
    case Pose::Investigate: return unsigned(Id::Investigate);
    case Pose::Platform: return unsigned(Id::Perch);
    case Pose::Knock: return unsigned(Id::Knock);
    case Pose::Curl: return unsigned(Id::Curl);
    case Pose::Sleep: return unsigned(Id::Sleep);
    case Pose::Wake: return unsigned(Id::Wake);
    case Pose::Groom: return unsigned(Id::Groom);
    case Pose::Inspect: return unsigned(Id::InspectBox);
    case Pose::Pounce: return unsigned(Id::Pounce);
    case Pose::Boop: return unsigned(Id::Boop);
    case Pose::Pet: return unsigned(Id::Pet);
    case Pose::Carry: return unsigned(Id::Carry);
    case Pose::Attached: return unsigned(target_ == Target::Hand ? Id::Held : Id::RideSquachy);
    case Pose::Concealed: return AlleyAnimations::ClipCount;
    }
    return AlleyAnimations::ClipCount;
}

int AlleyCat::catFrame(uint32_t now) const {
    const uint32_t elapsed = now - at_;
    const bool left = facing_ == Facing::Left;
    const Animation configured = animation(animationId());
    if (configured.enabled) {
        const uint32_t motionDuration = pose_ == Pose::Attached && target_ == Target::Crown && !configured.loop
            ? configured.duration() : duration_;
        if (const auto* frame = configured.at(elapsed, motionDuration)) {
            switch (facing_) {
            case Facing::Left: return frame->leftSprite;
            case Facing::Right: return frame->rightSprite;
            case Facing::Front: return frame->frontSprite;
            case Facing::Rear: return frame->rearSprite;
            }
        }
    }
    switch (pose_) {
    case Pose::Sit:
        if (facing_ == Facing::Rear) return elapsed % 2300 < 1650 ? 18 : 19;
        if (facing_ == Facing::Front) return elapsed % 2800 < 2560 ? 16 : 17;
        return elapsed % 2800 < 2560 ? 8 : 1;
    case Pose::Turn:
        if (elapsed < 85) return facing_ == Facing::Rear ? 19 : facing_ == Facing::Front ? 16 : 8;
        if (elapsed < 185) return facing_ == Facing::Rear || facingTo_ == Facing::Rear ? 19 : 16;
        if (facingTo_ == Facing::Rear) return 18;
        if (facingTo_ == Facing::Front) return 16;
        return facingTo_ == Facing::Left ? 20 : 0;
    case Pose::Walk:
    case Pose::ShelfWalk:
    {
        constexpr int right[] = {48, 49, 50, 51};
        constexpr int leftward[] = {20, 21, 20, 21};
        constexpr int front[] = {52, 53, 54, 55};
        constexpr int rear[] = {56, 57, 58, 59};
        const int step = elapsed / 119 % 4;
        if (facing_ == Facing::Front) return front[step];
        if (facing_ == Facing::Rear) return rear[step];
        return (left ? leftward : right)[step];
    }
    case Pose::Run: return elapsed / 78 % 2 ? 5 : left ? 23 : 4;
    case Pose::Jump: return elapsed < 145 && target_ == Target::Crown ? 28 : elapsed < 430 ? 6 : 30;
    case Pose::Fall: return 30;
    case Pose::Flight: return flight_.vy < -60 ? 6 : 30;
    case Pose::Explore: return elapsed % 400 < 280 ? 18 : 19;
    case Pose::Investigate: return elapsed < 250 ? 27 : elapsed < 760 ? 9 : 14;
    case Pose::Platform: return elapsed > 2700 ? 12 : 8;
    case Pose::Knock: return elapsed < 170 ? 27 : elapsed < 360 ? 9 : elapsed < 530 ? 14 : 9;
    case Pose::Crawl: {
        if (const auto* frame = underBoxAnimation().at(elapsed, duration_))
            return left ? frame->leftSprite : frame->rightSprite;
        return elapsed / 140 % 2 ? 27 : 31;
    }
    case Pose::DuckUnderBox: {
        if (const auto* frame = duckUnderBoxAnimation().at(elapsed, duration_))
            return left ? frame->leftSprite : frame->rightSprite;
        return 31;
    }
    case Pose::BoxEnter: {
        if (const auto* frame = enterBoxAnimation().at(elapsed, duration_))
            return left ? frame->leftSprite : frame->rightSprite;
        return 60 + std::min(3, fraction(elapsed, duration_) / 64);
    }
    case Pose::Land: return elapsed < 135 ? 7 : flight_.impact > 330 && duration_ > 400 && elapsed < 350 ? 24 : 0;
    case Pose::Curl: return elapsed < 260 ? 11 : 12;
    case Pose::Sleep: return elapsed % 2800 < 2630 ? 13 : 12;
    case Pose::Wake: return elapsed < 380 ? 24 : elapsed < 810 ? 25 : 26;
    case Pose::Groom: return elapsed / 240 % 4 < 2 ? 14 : 9;
    case Pose::Inspect: return elapsed < 330 ? 7 : elapsed < 760 ? 27 : 9;
    case Pose::Pounce: return elapsed < 185 ? 27 : 31;
    case Pose::Boop: return elapsed < 130 ? 17 : elapsed < 450 ? 9 : 16;
    case Pose::Pet: return elapsed / 180 % 3 ? 10 : 25;
    case Pose::Carry: return 29;
    case Pose::Attached:
        if (target_ == Target::Hand) return elapsed < 350 ? 29 : elapsed / 510 % 3 ? 12 : 16;
        if (elapsed < 340) return 31;
        if (elapsed < 580) return 8;
        // A quiet perch: hold a seated pose and blink or glance only occasionally.
        if (facing_ == Facing::Front) return elapsed % 12000 < 11400 ? 16 : 17;
        if (facing_ == Facing::Rear) return elapsed % 12000 < 11400 ? 18 : 19;
        return elapsed % 12000 < 11400 ? 8 : 1;
    case Pose::Concealed: return 0;
    }
    return 0;
}

int AlleyCat::boxFrame(uint32_t now) const {
    const uint32_t elapsed = now - box_.start;
    int frame = 0;
    switch (box_.state) {
    case BoxState::Empty: break;
    case BoxState::Peeking: frame = elapsed < 140 ? 1 : elapsed < 310 ? 2 : 7; break;
    case BoxState::Hidden: frame = elapsed < 160 ? 1 : 0; break;
    case BoxState::Sleeping: frame = 6; break;
    case BoxState::Swatting: frame = elapsed < 100 ? 1 : elapsed + 150 < box_.duration ? 3 + box_.swat : 2; break;
    case BoxState::Flipping: {
        if (const auto* frame = flipBoxAnimation().at(elapsed, box_.duration, box_.inverted))
            return frame->rightSprite;
        constexpr int flip[] = {0, 8, 9, 10, 11};
        const unsigned step = std::min<uint32_t>(4u, elapsed * 5 / std::max<uint32_t>(1u, box_.duration));
        frame = flip[box_.inverted ? 4 - step : step];
        break;
    }
    case BoxState::Inverted: frame = 11; break;
    case BoxState::Shuffling: frame = elapsed / 115 % 2 ? 12 : 13; break;
    case BoxState::Checking: frame = elapsed < 210 ? 11 : box_.to < box_.from ? 15 : 14; break;
    }
    return FirstBoxFrame + frame;
}

// Her frames come off the card (AlleyBg::paint): the same scaling and the
// same rule -- the lowest pixel that survives the scaling stands on feet.y.
AlleyCat::Hit AlleyCat::paint(TFT_eSPI& t, int frame, Point feet, int size, bool mirror) {
    Hit h{};
    if (frame < 0) return h;
    AlleyBg::paint(t, uint8_t(frame), feet.x, feet.y, size, mirror, 0, t.height(),
                   h.left, h.top, h.right, h.bottom);
    return h;
}

void AlleyCat::drawSpeech(TFT_eSPI& t, uint32_t now) {
    if (sceneLine_ && now - sceneTalkAt_ > 12000) sceneLine_ = nullptr;
    if (!CompanionOptions::inStore && sceneLine_ && Squachy::tryCompanionLine(sceneLine_, now)) sceneLine_ = nullptr;
    if (snakePending_ && now - snakeAt_ > 15000) snakePending_ = false;
    if (snakePending_ && !Squachy::speechActive(now) &&
        Squachy::tryCompanionLine(pick(Words::Snake), now)) snakePending_ = false;
    if (!line_) return;
    if (lineStarted_ && now - lineAt_ >= CompanionOptions::dialogueMs(2900)) {
        line_ = nullptr;
        return;
    }
    if (Squachy::speechActive(now)) {
        if (!lineStarted_ && now - lineAt_ > 6800) line_ = nullptr;
        return;
    }
    const bool inBox = pose_ == Pose::Concealed;
    // Her words are screen text: placed above her head in screen pixels.
    const int y = AlleyBg::toScreen(cat_.y - (inBox ? boxSize_ : visualSize_)) - Theme::bubbleTextH() - 9;
    if (y < AlleyBg::toScreen(ceiling_) || y >= AlleyBg::toScreen(floor_)) return;
    if (!lineStarted_) {
        lineStarted_ = true;
        lineAt_ = lastLine_ = now;
    }
    Theme::bubbleFontOn(t);
    t.setTextSize(1);
    const int w = t.textWidth(line_) + 10;
    const int h = Theme::bubbleTextH() + 6;
    const int x = std::clamp(AlleyBg::toScreenX(cat_.x) - w / 2, 2, t.width() - w - 2);
    t.fillRoundRect(x, y, w, h, 3, Theme::BG);
    t.drawRoundRect(x, y, w, h, 3, Theme::VAPOR_PINK);
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor(x + 5, y + 3 + Theme::bubbleAscent());
    t.print(line_);
    Theme::bubbleFontOff(t);
}

void AlleyCat::refreshAnchors(bool perchAllowed) {
    anchorReady_ = perchAllowed && CompanionOptions::squachyVisible() && squachyAnchors(crown_.x, crown_.y, hand_.x, hand_.y);
    crown_.y += 8;
    hand_.y += catSize_ / 3;
    allowCrown_ = perchAllowed;
}

void AlleyCat::prepare(TFT_eSPI& t, uint32_t now, int ceiling, int floor, bool perchAllowed) {
    preparedBehind_ = false;
    width_ = AlleyBg::toLogicalX(t.width());   // 320 on both screens she fits
    ceiling_ = ceiling;
    const int floorDelta = floor - floor_;
    floor_ = floor;
    const bool inStore = CompanionOptions::inStore;
    catSize_ = AlleyScene::catBaseSize * CompanionOptions::CatSizes[CompanionOptions::cat] / 100;
    const int boxBase = AlleyScene::boxBaseSize * CompanionOptions::BoxSizes[CompanionOptions::box] / 100;
    auto perspective = [&](int y) {
        return CompanionOptions::alleyway ? AlleyScene::perspective(y, floor_, inStore) : 100;
    };
#if defined(SQUACH_SIM)
    if (debugPlacement_) {
        depthScale_ = perspective(groundY_);
        boxSize_ = boxSizeAt(boxBase, boxDragging_ ? boxFoot() : boxDepthY(), boxDragging_ ? -1 : boxSupportSpot());
        return;
    }
#endif
    if (startPending_) {
        const int farY = AlleyScene::alleyY(AlleyScene::groundFarY(inStore), floor_);
        groundY_ = inStore ? std::clamp(AlleyScene::shopCatSpawn.y, farY, nearGround()) :
            std::clamp(AlleyScene::alleyY(AlleyScene::alleyCatSpawn.y, floor_), farY, nearGround());
        const int x = inStore ? AlleyScene::shopCatSpawn.x : AlleyScene::alleyCatSpawn.x;
        depthScale_ = perspective(groundY_);
        cat_ = {clampCat(x), groundY_};
        if (CompanionOptions::alleyway)
            cat_.x = AlleyScene::clampGroundX(cat_.x, groundY_, floor_, catSize_ * depthScale_ / 100, inStore);
        else if (inStore)
            cat_.y = std::clamp(AlleyScene::shopCatSpawn.y, 0, groundY_);
        from_ = to_ = cat_;
        fromGroundY_ = toGroundY_ = groundY_;
        const auto boxStart = inStore ? AlleyScene::shopBoxSpawn : AlleyScene::boxSpawn;
        const int boxY = inStore ? boxStart.y : AlleyScene::alleyY(boxStart.y, floor_);
        box_.x = box_.from = box_.to = boxStart.x;
        box_.depth = floor_ - std::clamp(boxY, farY, nearGround());
        startPending_ = false;
    } else if (floorDelta) {
        // The status band can change the available height. Translate both
        // endpoints together so the current route retains its progress.
        cat_.y += floorDelta;
        from_.y += floorDelta;
        to_.y += floorDelta;
        groundY_ += floorDelta;
        fromGroundY_ += floorDelta;
        toGroundY_ += floorDelta;
        flight_.y += floorDelta;
        boxApproachY_ += floorDelta;
    }
    if (!CompanionOptions::alleyway) {
        box_.depth = 0;
        if (pose_ == Pose::Explore) throwCat(now);
        sceneSpot_ = routeSpot_ = -1;
        sceneLine_ = nullptr;
        sceneSeen_ = false;
    } else if (!sceneSeen_) {
        sceneSeen_ = true;
        sceneTalkAt_ = now;
        sceneLine_ = sceneSay(pick(Words::Visit));
    }
    if (box_.support >= 0) {
        const auto& surface = AlleyScene::anchorAt(unsigned(box_.support), inStore);
        box_.depth = floor_ - AlleyScene::footY(surface, floor_, inStore);
    }
    boxSize_ = boxSizeAt(boxBase, boxDragging_ ? boxFoot() : boxDepthY(), boxDragging_ ? -1 : boxSupportSpot());
    refreshAnchors(perchAllowed);
    box_.x = clampBox(box_.x);
    if (CompanionOptions::alleyway && box_.support < 0 && !boxDragging_)
        box_.x = AlleyScene::clampGroundX(box_.x, boxDepthY(), floor_, boxSize_, inStore);
    advanceBox(now);
    advanceCat(now);
    if (onBoxTop_ && !boxDragging_) cat_.y = boxFoot() - boxSize_ / 2;
    if (sceneSpot_ >= 0 && pose_ != Pose::BoxEnter && pose_ != Pose::Crawl && pose_ != Pose::Concealed)
        cat_.y = AlleyScene::footY(AlleyScene::anchorAt(unsigned(sceneSpot_), inStore), floor_, inStore);
    depthScale_ = perspective(groundY_);
    if (target_ == Target::ShopEntry &&
        (pose_ == Pose::Jump || pose_ == Pose::Fall || pose_ == Pose::Land))
        depthScale_ = std::max(depthScale_, 82);
    const bool entering = target_ == Target::Box &&
        (pose_ == Pose::Jump || pose_ == Pose::Fall || pose_ == Pose::Crawl ||
         // Keep the cat in front through the hop's apex. Hiding it at the
         // midpoint made the entry look like a walk straight into the box.
         // Occlude it only as it descends through the opening.
         (pose_ == Pose::BoxEnter && fraction(now - at_, duration_) >= 192));
    const bool deeperThanBox = !inStore && sceneSpot_ < 0 && !onBoxTop_ &&
        pose_ != Pose::Attached && pose_ != Pose::Carry && groundY_ + 4 < boxDepthY();
    catBehindBox_ = entering || deeperThanBox;
}

void AlleyCat::paintCat(TFT_eSPI& t, uint32_t now) {
    catHit_ = catSprite_ = {};
    if (pose_ != Pose::Concealed) {
        const int frame = catFrame(now);
        const Animation activeAnimation = animation(animationId());
        const auto* timelineFrame = activeAnimation.at(now - at_, duration_);
        // Ease to the visible aperture near the end of an entry, then use
        // the integrated head/paw art at the independent box scale.
        int size = catSize_ * depthScale_ / 100;
        if (target_ == Target::Box && (pose_ == Pose::BoxEnter || pose_ == Pose::Crawl)) {
            const int q = std::max(0, fraction(now - at_, duration_) - 128) * 2;
            size = mix(size, std::min(size, boxSize_ * 4 / 5), ease(q));
        }
        int support = sceneSpot_;
        if (pose_ == Pose::Jump && target_ == Target::Platform) support = routeSpot_;
        if (support >= 0) size = sizeOnPlatform(support, size);
        if (pose_ == Pose::Jump || pose_ == Pose::Fall || (pose_ == Pose::Land && support >= 0))
            size = mix(jumpFromSize_, size, ease(fraction(now - at_, duration_)));
        if (target_ == Target::ShopEntry &&
            (pose_ == Pose::Jump || pose_ == Pose::Fall || pose_ == Pose::Land))
            size = std::max(size, jumpFromSize_ * 82 / 100);
        if (pose_ == Pose::Attached && target_ == Target::Crown)
            size = std::min(size, std::max(26, cat_.y + 9));
        visualSize_ = size;
        Point feet = cat_;
#if defined(SQUACH_SIM)
        feet.y -= debugVerticalOffset_;
#endif
        if (timelineFrame) {
            feet.x += timelineFrame->offsetX;
            feet.y += timelineFrame->offsetY;
        }
        bool mirror = false;
        if (timelineFrame) {
            switch (facing_) {
            case Facing::Left: mirror = timelineFrame->mirrorLeft; break;
            case Facing::Right: mirror = timelineFrame->mirrorRight; break;
            case Facing::Front: mirror = timelineFrame->mirrorFront; break;
            case Facing::Rear: mirror = timelineFrame->mirrorRear; break;
            }
        } else {
            const bool dedicatedLeft = frame == 20 || frame == 21 || frame == 23;
            const bool turnRight = pose_ == Pose::Turn && frame == 0;
            const bool mirrorClimb = pose_ == Pose::BoxEnter && frame >= 60;
            const bool mirrorUnderBox = (pose_ == Pose::DuckUnderBox || pose_ == Pose::Crawl) &&
                (frame == 27 || frame == 31);
            mirror = facing_ == Facing::Left && !dedicatedLeft && !turnRight &&
                (mirrorClimb || mirrorUnderBox);
        }
        catSprite_ = paint(t, frame, feet, size, mirror);
        const auto* pad = AlleyScene::catHitPadding;
        catHit_ = {catSprite_.left - pad[0], catSprite_.top - pad[1],
                   catSprite_.right + pad[2], catSprite_.bottom + pad[3]};
    }
}

void AlleyCat::paintBox(TFT_eSPI& t, uint32_t now) {
    Point feet{box_.x, boxFoot()};
    bool mirrorBox = false;
    if (box_.state == BoxState::Flipping) {
        if (const auto* frame = flipBoxAnimation().at(now - box_.start, box_.duration, box_.inverted)) {
            feet.x += frame->offsetX;
            feet.y += frame->offsetY;
            mirrorBox = frame->mirrorRight;
        }
    }
    const Hit art = boxSprite_ = paint(t, boxFrame(now), feet, boxSize_, mirrorBox);
    // Use the painted silhouette as the anchor. The atlas has transparent
    // padding above the cardboard, so expanding from boxFoot-boxSize
    // creates a large invisible target in the air above the visible box.
    boxHit_ = {art.left - AlleyScene::boxHitPadding[0], art.top - AlleyScene::boxHitPadding[1],
               art.right + AlleyScene::boxHitPadding[2], art.bottom + AlleyScene::boxHitPadding[3]};
}

void AlleyCat::drawBehind(TFT_eSPI& t, uint32_t now, int ceiling, int floor, bool perchAllowed) {
    if (paused_) now = pausedAt_;
    prepare(t, now, ceiling, floor, perchAllowed);
    preparedAt_ = now;
    prepared_ = true;
    const bool inStore = CompanionOptions::inStore;
    // Feet farther up the road belong behind Squachy during the approach,
    // while she waits there, and on the way back. Sprite height and jumping
    // do not change that draw order, and his head/hand attachments stay above him.
    const int nearEdge = nearGround();
    const int farEdge = AlleyScene::alleyY((AlleyScene::groundArea[1] + AlleyScene::groundArea[3]) / 2, floor_);
    const int behindEdge = nearEdge - (nearEdge - farEdge) * AlleyScene::behindThresholdPercent / 100;
    preparedBoxBehind_ = !inStore && CompanionOptions::alleyway &&
        CompanionOptions::squachyVisible() && box_.support < 0 && !boxDragging_ &&
        boxDepthY() < behindEdge;
    const bool inRoadDepth = !inStore && CompanionOptions::squachyVisible() &&
        groundY_ < behindEdge && pose_ != Pose::Carry && pose_ != Pose::Attached &&
        target_ != Target::Crown && target_ != Target::Hand;
    preparedBehind_ = inRoadDepth ||
        (behindWalk_ && (pose_ == Pose::Walk || pose_ == Pose::Run || pose_ == Pose::Turn));
    int support = sceneSpot_;
    if (support < 0 && pose_ == Pose::Jump && target_ == Target::Platform) support = routeSpot_;
    if (support >= 0) {
        const auto& anchor = AlleyScene::anchorAt(unsigned(support), CompanionOptions::inStore);
        preparedBehind_ |= anchor.behind && cat_.y <= AlleyScene::footY(anchor, floor_, inStore) + 8;
    }
    const bool shelfBox = inStore && boxSupportSpot() >= 0 && !boxDragging_ && box_.inverted && box_.occupied;
    if (preparedBoxBehind_) paintBox(t, now);
    if (shelfBox && !catBehindBox_) paintBox(t, now);
    if (preparedBehind_) paintCat(t, now);
    if (shelfBox && catBehindBox_) paintBox(t, now);
}

void AlleyCat::draw(TFT_eSPI& t, uint32_t now, int ceiling, int floor, bool perchAllowed) {
    if (paused_) now = pausedAt_;
    const bool prepared = CompanionOptions::alleyway && prepared_ && preparedAt_ == now;
    prepared_ = false;
    if (!prepared) {
        preparedBoxBehind_ = false;
        prepare(t, now, ceiling, floor, perchAllowed);
    }
    else {
        refreshAnchors(perchAllowed);
        if (pose_ == Pose::Attached && anchorReady_) cat_ = socket(target_);
    }
    const bool shelfBoxPainted = prepared && CompanionOptions::inStore &&
                                 boxSupportSpot() >= 0 && !boxDragging_ && box_.inverted && box_.occupied;
    if (!shelfBoxPainted && !preparedBoxBehind_ && !catBehindBox_) paintBox(t, now);
    if (!prepared || !preparedBehind_) paintCat(t, now);
    if (!shelfBoxPainted && !preparedBoxBehind_ && catBehindBox_) paintBox(t, now);
    drawSpeech(t, now);
}

bool AlleyCat::touch(bool down, int x, int y, uint32_t now, Reaction& reaction) {
    if (down && !down_) {
        const bool squachyOccludes = !CompanionOptions::inStore && preparedBehind_ &&
            CompanionOptions::squachyVisible() && Squachy::hitTest(AlleyBg::toScreenX(x), AlleyBg::toScreenY(y));
        const bool hitCat = catHit_.contains(x, y) && !squachyOccludes;
        const bool hitBox = boxHit_.contains(x, y);
        contact_ = hitBox && (shelfBoxHit(x, y) || !hitCat || catBehindBox_ || y >= boxFoot() - boxSize_ * 3 / 4) ? Contact::Box
                   : hitCat ? Contact::Cat : Contact::None;
        if (contact_ == Contact::Box) {
            boxGrabX_ = box_.x - x;
            boxGrabY_ = boxFoot() - y;
            if (box_.state == BoxState::Shuffling) setBox(BoxState::Checking, now, 1900);
        }
        pressAt_ = {x, y};
        grab_ = {cat_.x - x, cat_.y - y};
        pressedAt_ = now;
        gestureDone_ = moved_ = false;
    }
    down_ = down;
    if (contact_ == Contact::None) return false;
    if (contact_ == Contact::Cat && pose_ == Pose::Concealed) {
        contact_ = Contact::None;
        return true;
    }
    if (down) {
        const int dx = abs(x - pressAt_.x), dy = y - pressAt_.y;
        if (contact_ == Contact::Box && !boxDragging_ && now - pressedAt_ < HoldMs &&
            !gestureDone_ && dy <= -16 && dx <= -dy &&
            box_.occupied && !box_.inverted && box_.state != BoxState::Flipping) {
            leaveBox(now);
            gestureDone_ = true;
        }
        const bool still = dx <= 9 && abs(dy) <= 9;
        if (!still) moved_ = true;
        if (contact_ == Contact::Box) {
            // Hold, then move to drag. A stationary hold is reserved for the
            // deliberate flip gesture and is resolved when the finger lifts.
            if (!gestureDone_ && (moved_ || (CompanionOptions::inStore && boxSupportSpot() >= 0)) && now - pressedAt_ >= HoldMs && box_.state != BoxState::Flipping) {
                boxDragging_ = true;
                boxDropOffset_ = 0;
                boxTapAt_ = 0;
                shelfBoxTapPending_ = false;
                gestureDone_ = true;
                sound_ = Reaction::BoxMove;
            }
            if (boxDragging_) {
                box_.x = clampBox(x + boxGrabX_);
                const int feet = std::clamp(y + boxGrabY_, std::min(boxSize_ / 4, floor_), floor_);
                box_.lift = boxGround() - feet;
            }
        } else if (pose_ == Pose::Carry) {
            cat_.x = clampCat(x + grab_.x);
            cat_.y = std::clamp(y + grab_.y, 0, floor_);
            flick_.sample(cat_.x, cat_.y, now);
        } else if (!gestureDone_) {
            if (!moved_ && now - pressedAt_ >= HoldMs) {
                enter(Pose::Carry, now, 0, pick(Words::Held));
                grab_ = {cat_.x - x, cat_.y - y};
                sceneSpot_ = routeSpot_ = queuedSceneSpot_ = -1;
                onBoxTop_ = boxRequested_ = behindWalk_ = false;
                flick_.reset(cat_.x, cat_.y, now);
                gestureDone_ = true;
            } else if (dy >= 11 && dx <= dy) {
                if (pose_ == Pose::Attached) {
                    holdLine(pick(Words::Pet));
                    lineStarted_ = false;
                    lineAt_ = now;
                } else if (moving())
                    queueLine(pick(Words::Pet), now);
                else enter(Pose::Pet, now, 980, pick(Words::Pet));
                reaction = Reaction::Pet;
                gestureDone_ = true;
            }
        }
        return true;
    }
    if (contact_ == Contact::Box) {
        if (boxDragging_) {
            placeBox(now);
        } else if (!gestureDone_ && !moved_) {
            const uint32_t secondTapAt = shelfBoxTapPending_ ? pressedAt_ : now;
            if (boxTapAt_ && secondTapAt - boxTapAt_ <= DoubleTapMs) {
                boxTapAt_ = 0;
                shelfBoxTapPending_ = false;
                flipBox(now);
            } else {
                shelfBoxTapPending_ = CompanionOptions::inStore && boxSupportSpot() >= 0;
                if (!shelfBoxTapPending_) tapBox(now);
                boxTapAt_ = now ? now : 1;
            }
        }
    } else if (pose_ == Pose::Carry) {
        const float vx = flick_.releaseX(now), vy = flick_.releaseY(now);
        const bool thrown = std::abs(vx) > 125 || std::abs(vy) > 125;
        if (!thrown && fits(Target::Crown) && abs(cat_.x - crown_.x) < 29 && abs(cat_.y - crown_.y) < 28) {
            leap(crown_, now, Target::Crown, true);
        } else if (!thrown && !box_.occupied && abs(cat_.x - box_.x) < boxSize_ / 3 &&
                   abs(cat_.y - boxGround()) <= boxSize_) {
            leap({box_.x, boxGround()}, now, Target::Box, true);
        } else if (!thrown && fits(Target::Hand) && abs(cat_.x - hand_.x) < 19 && abs(cat_.y - hand_.y) < 21) {
            leap(hand_, now, Target::Hand, true);
        } else {
            throwCat(now, vx, vy);
            if (thrown) reaction = Reaction::Chirp;
        }
    } else if (!gestureDone_ && !moved_) {
        if (pose_ == Pose::Attached) {
            holdLine(pick(Words::Boop));
            lineAt_ = now;
            lineStarted_ = false;
        } else if (moving())
            queueLine(pick(Words::Boop), now);
        else enter(Pose::Boop, now, 840, pick(Words::Boop));
        reaction = Reaction::Mew;
    }
    contact_ = Contact::None;
    return true;
}
#endif
