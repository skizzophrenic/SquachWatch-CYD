#pragma once
#include <array>
#include <cstdint>
namespace AlleyLayout {
struct Anchor { int role, x, height, halfWidth, catScalePercent; int tap[4]; bool platform, behind; };
struct Effect { uint8_t type, scene; bool enabled; int x, y, values[10]; };
struct Interaction { uint8_t scene, action; int rect[4]; int anchor; };
inline constexpr int LevelRotation[3] = {0, 0, 0};
inline constexpr bool LevelReverseHorizontal[3] = {false, false, false};
inline constexpr bool LevelReverseVertical[3] = {false, false, false};
inline constexpr unsigned MaxAnchors = 12;
inline constexpr unsigned MaxEffects = 16;
inline constexpr unsigned MaxInteractions = 16;
inline constexpr int CatStartX = 63;
inline constexpr int CatStartY = 192;
inline constexpr int CatBaseSize = 44;
inline constexpr int BoxStartX = 264;
inline constexpr int BoxStartY = 192;
inline constexpr int BoxBaseSize = 44;
inline constexpr int DepthMinimumPercent = 25;
inline constexpr int DepthRangePercent = 100;
inline constexpr int BehindThresholdPercent = 5;
inline constexpr int ShopCatStartX = 46;
inline constexpr int ShopCatStartY = 222;
inline constexpr int ShopBoxStartX = 257;
inline constexpr int ShopBoxStartY = 220;
inline constexpr int ShopDepthMinimumPercent = 60;
inline constexpr int ShopDepthRangePercent = 100;
inline constexpr int Motion[10] = {100, 100, 100, 100, 310, 620, 760, 570, 2600, 5700};
inline constexpr int Behavior[3] = {34, 20, 20};
inline constexpr unsigned AlleyAnchorCount = 4;
inline constexpr unsigned StoreAnchorCount = 2;
inline constexpr std::array<Anchor, MaxAnchors> AlleyAnchors = {{
    {0, 43, 91, 16, 100, {-22, -20, 22, 10}, true, false},
    {1, 252, 73, 24, 100, {-34, -6, 35, 41}, true, true},
    {2, 92, 36, 13, 100, {-13, -37, 13, 5}, true, false},
    {3, 159, 76, 12, 100, {-12, -19, 12, 5}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
}};
inline constexpr std::array<Anchor, MaxAnchors> StoreAnchors = {{
    {5, 170, 98, 99, 72, {-104, -34, 104, 9}, true, true},
    {6, 170, 58, 99, 72, {-105, -28, 105, 6}, true, true},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
    {10, 0, 0, 1, 100, {0, 0, 1, 0}, false, false},
}};
inline constexpr unsigned EffectCount = 6;
inline constexpr std::array<Effect, MaxEffects> Effects = {{
    {1, 0, true, 243, 76, {2, 2, 370, 7, 2, 0, 0, 0, 0, 0}},
    {2, 0, false, 143, 120, {8, 65, 90, 20, 0, 0, 0, 0, 0, 0}},
    {0, 0, true, 54, 28, {9, 83, 83, 4, 0, 0, 0, 0, 0, 0}},
    {3, 0, true, 84, 136, {5, 80, 11, 23, 18, 3, 5, 2, 7, 0}},
    {0, 1, true, 225, 14, {51, 100, 19, 1, 0, 0, 0, 0, 0, 0}},
    {0, 1, true, 80, 18, {28, 120, 8, 3, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {0, 0, false, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
}};
inline constexpr unsigned InteractionCount = 2;
inline constexpr std::array<Interaction, MaxInteractions> Interactions = {{
    {0, 1, {278, 82, 317, 116}, -1},
    {1, 2, {-1, 56, 24, 196}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
    {0, 0, {0, 0, 1, 1}, -1},
}};
inline constexpr int Physics[6] = {970, 330, 19, 28, 100, 24};
inline constexpr int CatScale[3] = {125, 150, 175};
inline constexpr int BoxScale[3] = {100, 125, 150};
inline constexpr int CatHitPadding[4] = {3, 3, 3, 2};
inline constexpr int BoxHitPadding[4] = {2, 0, 1, 2};
inline constexpr int ShelfHitPadding[4] = {16, 29, 16, 0};
inline constexpr int ShelfX[8] = {93, 146, 198, 247, 90, 144, 198, 248};
inline constexpr int ShelfY[8] = {103, 103, 103, 108, 143, 143, 143, 145};
inline constexpr int GroundArea[8] = {148, 120, 169, 120, 307, 192, 17, 192};
inline constexpr int ShopGroundArea[8] = {50, 147, 257, 147, 321, 181, -2, 182};
}
