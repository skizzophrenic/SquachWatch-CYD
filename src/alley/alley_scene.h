#pragma once
#include <algorithm>
#include <cstdint>
#include "alley_physics.h"
#include "developer_layout.h"

class TFT_eSPI;

namespace AlleyScene {
enum Role { CrateRole = 0, DumpsterRole = 1, VentRole = 2, DoorRole = 3, HatchRole = 4,
            UpperShelfRole = 5, LowerShelfRole = 6, LeftSideRole = 7, RightSideRole = 8,
            DoorwayRole = 9, CustomRole = 10 };
enum InteractionAction { NoAction = 0, EnterShop = 1, ExitShop = 2, ApproachAnchor = 3 };
using Anchor = AlleyLayout::Anchor;
inline const auto& anchors = AlleyLayout::AlleyAnchors;
inline const auto& storeAnchors = AlleyLayout::StoreAnchors;
inline unsigned alleyAnchorCount = AlleyLayout::AlleyAnchorCount;
inline unsigned storeAnchorCount = AlleyLayout::StoreAnchorCount;
inline const auto& effects = AlleyLayout::Effects;
inline unsigned effectCount = AlleyLayout::EffectCount;
inline const auto& interactions = AlleyLayout::Interactions;
inline unsigned interactionCount = AlleyLayout::InteractionCount;
inline int depthMinimumPercent = AlleyLayout::DepthMinimumPercent, depthRangePercent = AlleyLayout::DepthRangePercent;
inline int shopDepthMinimumPercent = AlleyLayout::ShopDepthMinimumPercent, shopDepthRangePercent = AlleyLayout::ShopDepthRangePercent;
inline int behindThresholdPercent = AlleyLayout::BehindThresholdPercent;
// Ground-plane corners in 320x192 art coordinates: far-left, far-right, near-right, near-left.
inline int groundArea[8] = {AlleyLayout::GroundArea[0], AlleyLayout::GroundArea[1],
                            AlleyLayout::GroundArea[2], AlleyLayout::GroundArea[3],
                            AlleyLayout::GroundArea[4], AlleyLayout::GroundArea[5],
                            AlleyLayout::GroundArea[6], AlleyLayout::GroundArea[7]};
inline int shopGroundArea[8] = {AlleyLayout::ShopGroundArea[0], AlleyLayout::ShopGroundArea[1],
                                AlleyLayout::ShopGroundArea[2], AlleyLayout::ShopGroundArea[3],
                                AlleyLayout::ShopGroundArea[4], AlleyLayout::ShopGroundArea[5],
                                AlleyLayout::ShopGroundArea[6], AlleyLayout::ShopGroundArea[7]};
struct Spawn { int x, y; };
inline Spawn alleyCatSpawn{AlleyLayout::CatStartX, AlleyLayout::CatStartY};
inline Spawn shopCatSpawn{AlleyLayout::ShopCatStartX, AlleyLayout::ShopCatStartY};
inline Spawn boxSpawn{AlleyLayout::BoxStartX, AlleyLayout::BoxStartY};
inline Spawn shopBoxSpawn{AlleyLayout::ShopBoxStartX, AlleyLayout::ShopBoxStartY};
inline int catBaseSize = AlleyLayout::CatBaseSize, boxBaseSize = AlleyLayout::BoxBaseSize;
inline int catHitPadding[4] = {AlleyLayout::CatHitPadding[0], AlleyLayout::CatHitPadding[1], AlleyLayout::CatHitPadding[2], AlleyLayout::CatHitPadding[3]};
inline int boxHitPadding[4] = {AlleyLayout::BoxHitPadding[0], AlleyLayout::BoxHitPadding[1], AlleyLayout::BoxHitPadding[2], AlleyLayout::BoxHitPadding[3]};
inline int shelfX[8] = {AlleyLayout::ShelfX[0], AlleyLayout::ShelfX[1], AlleyLayout::ShelfX[2], AlleyLayout::ShelfX[3], AlleyLayout::ShelfX[4], AlleyLayout::ShelfX[5], AlleyLayout::ShelfX[6], AlleyLayout::ShelfX[7]};
inline int shelfY[8] = {AlleyLayout::ShelfY[0], AlleyLayout::ShelfY[1], AlleyLayout::ShelfY[2], AlleyLayout::ShelfY[3], AlleyLayout::ShelfY[4], AlleyLayout::ShelfY[5], AlleyLayout::ShelfY[6], AlleyLayout::ShelfY[7]};
inline int shelfHitPadding[4] = {AlleyLayout::ShelfHitPadding[0], AlleyLayout::ShelfHitPadding[1], AlleyLayout::ShelfHitPadding[2], AlleyLayout::ShelfHitPadding[3]};
inline int catSpeedPercent = AlleyLayout::Motion[0], boxSpeedPercent = AlleyLayout::Motion[1];
inline int walkSpeedPercent = AlleyLayout::Motion[2], runSpeedPercent = AlleyLayout::Motion[3];
inline int turnMs = AlleyLayout::Motion[4], jumpMs = AlleyLayout::Motion[5];
inline int boxEntryMs = AlleyLayout::Motion[6], boxFlipMs = AlleyLayout::Motion[7];
inline int idleMinMs = AlleyLayout::Motion[8], idleMaxMs = AlleyLayout::Motion[9];
inline int exploreChancePercent = AlleyLayout::Behavior[0];
inline int shelfKnockChancePercent = AlleyLayout::Behavior[1], shelfSleepChancePercent = AlleyLayout::Behavior[2];
inline int gravity = AlleyLayout::Physics[0], bounceThreshold = AlleyLayout::Physics[1];
inline int bounceResponsePercent = AlleyLayout::Physics[2], wallBouncePercent = AlleyLayout::Physics[3];
inline int throwSpeedPercent = AlleyLayout::Physics[4], groundFrictionPercent = AlleyLayout::Physics[5];
inline const Anchor& anchorAt(unsigned index, bool inStore) { return inStore ? storeAnchors[index] : anchors[index]; }
inline unsigned anchorCount(bool inStore) { return inStore ? storeAnchorCount : alleyAnchorCount; }
inline constexpr int ArtHeight = 192;
inline int alleyY(int artY, int floor) { return artY * floor / ArtHeight; }
// Store platform anchors are authored against the shop illustration's original 198px floor.
// The walkable floor extends below that art baseline, but shelf and vent coordinates do not move.
inline constexpr int StoreAnchorFloor = 198;
inline int groundFarY(bool inStore) {
    const int* ground = inStore ? shopGroundArea : groundArea;
    return (ground[1] + ground[3]) / 2;
}
inline int groundNearY(bool inStore) {
    const int* ground = inStore ? shopGroundArea : groundArea;
    return (ground[5] + ground[7]) / 2;
}
inline int footY(const Anchor& anchor, int floor, bool inStore = false) {
    return (inStore ? StoreAnchorFloor : floor) -
           (inStore ? anchor.height : alleyY(anchor.height, floor));
}
struct Rect {
    int left, top, right, bottom;
    bool contains(int x, int y) const {
        return x >= left && x < right && y >= top && y < bottom;
    }
};
inline Rect anchorRect(const Anchor& a, int floor, bool inStore) {
    const int foot = footY(a, floor, inStore);
    auto y = [&](int offset) { return foot + (inStore ? offset : alleyY(offset, floor)); };
    return {a.x + a.tap[0], y(a.tap[1]), a.x + a.tap[2], y(a.tap[3])};
}
inline bool inScene(unsigned scene, bool inStore) { return scene == 2 || scene == unsigned(inStore); }
inline Rect interactionRect(const AlleyLayout::Interaction& box, int floor, bool inStore) {
    auto y = [&](int value) { return inStore && box.scene == 1 ? value : alleyY(value, floor); };
    return {box.rect[0], y(box.rect[1]), box.rect[2], y(box.rect[3])};
}
inline Rect shelfHitRect(int center, int foot) {
    return {center - shelfHitPadding[0], foot - shelfHitPadding[1],
            center + shelfHitPadding[2] + 1, foot + shelfHitPadding[3] + 1};
}
inline int interactionAt(int x, int y, int floor, bool inStore) {
    // Later objects are drawn above earlier ones in the editor.
    for (int i = int(interactionCount) - 1; i >= 0; --i) {
        const auto& box = interactions[i];
        if (box.action != NoAction && inScene(box.scene, inStore) &&
            interactionRect(box, floor, inStore).contains(x, y)) return i;
    }
    return -1;
}
inline int nearest(int x, int y, int floor, bool inStore = false) {
    // Prefer the closest contact point when broad tap areas overlap.
    int closest = -1, best = 0;
    for (unsigned i = 0; i < anchorCount(inStore); ++i) {
        const auto& a = anchorAt(i, inStore);
        if (!anchorRect(a, floor, inStore).contains(x, y)) continue;
        const int dx = x - a.x;
        const int dy = y - footY(a, floor, inStore);
        const int distance = dx * dx + dy * dy;
        if (closest < 0 || distance < best) { closest = int(i); best = distance; }
    }
    return closest;
}
inline int perspective(int feet, int floor, bool inStore = false) {
    if (floor <= 0) return 100;
    const int sceneY = feet * 192 / floor;
    const int* ground = inStore ? shopGroundArea : groundArea;
    const int farY = (ground[1] + ground[3]) / 2;
    const int nearY = (ground[5] + ground[7]) / 2;
    const int minimum = inStore ? shopDepthMinimumPercent : depthMinimumPercent;
    const int rangePercent = inStore ? shopDepthRangePercent : depthRangePercent;
    const int span = std::max(1, nearY - farY);
    const int depth = std::clamp(nearY - sceneY, 0, span);
    const int range = std::max(1, span * rangePercent / 100);
    const int q = std::min(256, depth * 256 / range);
    const int eased = q * q * (768 - 2 * q) / 65536;
    return minimum + (100 - minimum) - eased * (100 - minimum) / 256;
}
inline int clampGroundX(int x, int feet, int floor, int bodyWidth, bool inStore = false) {
    if (floor <= 0) return x;
    const int sceneY = feet * 192 / floor;
    const int* ground = inStore ? shopGroundArea : groundArea;
    auto edgeX = [&](int far, int near) {
        const int startY = ground[far + 1], endY = ground[near + 1];
        const int span = std::max(1, endY - startY);
        const int offset = std::clamp(sceneY - startY, 0, span);
        return ground[far] + (ground[near] - ground[far]) * offset / span;
    };
    const int left = edgeX(0, 6), right = edgeX(2, 4);
    const int inset = std::max(0, bodyWidth / 2);
    const int low = left + inset, high = right - inset;
    return low <= high ? std::clamp(x, low, high) : (left + right) / 2;
}
inline int shelfItemX(int i) { return shelfX[i]; }
inline int shelfItemY(int i) { return shelfY[i]; }
void drawEffects(TFT_eSPI& t, uint32_t now, int floor, bool inStore);
void draw(TFT_eSPI& t, uint32_t now, int bottom);
}
