#pragma once
#include "art_shelf_index.h"
// Movie night's back row from behind: the 3D gang, at the screen's own pixels (tools: sw_blender/scenes/dnd/backrow.py).
// Runs of up to 16: high half the run less one, low half the colour. 0 clear, 1 ink, 13-15 the light off the screen.
#ifndef ROW_ART_T
#define ROW_ART_T
struct RowArt { uint8_t w, h, mid; const uint8_t* px; uint32_t at; };      // px, or with none, `at` in the shelf
#endif
constexpr RowArt RA_ROBOT0 = { 62, 62, 31, nullptr, Shelf::RA_ROBOT0 };
constexpr RowArt RA_ROBOT1 = { 61, 62, 26, nullptr, Shelf::RA_ROBOT1 };
constexpr RowArt RA_FEZ0 = { 28, 24, 14, nullptr, Shelf::RA_FEZ0 };
constexpr RowArt RA_VOID0 = { 64, 62, 32, nullptr, Shelf::RA_VOID0 };
constexpr RowArt RA_VOID1 = { 54, 62, 20, nullptr, Shelf::RA_VOID1 };
constexpr RowArt RA_SQUACHY0 = { 58, 64, 29, nullptr, Shelf::RA_SQUACHY0 };
constexpr RowArt RA_SQUACHY1 = { 39, 64, 18, nullptr, Shelf::RA_SQUACHY1 };
constexpr RowArt RA_MEATY0 = { 60, 52, 30, nullptr, Shelf::RA_MEATY0 };
constexpr RowArt RA_MEATY1 = { 57, 51, 28, nullptr, Shelf::RA_MEATY1 };
constexpr RowArt RA_KITTY0 = { 56, 78, 32, nullptr, Shelf::RA_KITTY0 };
constexpr RowArt RA_KITTY1 = { 55, 79, 28, nullptr, Shelf::RA_KITTY1 };
static const uint16_t RA_ROBOT_PAL[13] = { 0, 0, 0x0000, 0x224A, 0x6B75, 0xB5BF, 0x036A, 0x05B5, 0x6FFF, 0x900A, 0, 0, 0 };
static const uint16_t RA_ROBOT_DIM[13] = { 0, 0, 0x0000, 0x212A, 0x4A4A, 0x6B75, 0x024A, 0x036A, 0x2495, 0x6800, 0, 0, 0 };
static const uint16_t RA_FEZ_PAL[13] = { 0, 0, 0x6800, 0xD800, 0xF92A, 0x9360, 0xFEC0, 0, 0, 0, 0, 0, 0 };
static const uint16_t RA_FEZ_DIM[13] = { 0, 0, 0x4800, 0x9000, 0xB000, 0x6A40, 0xB480, 0, 0, 0, 0, 0, 0 };
static const uint16_t RA_VOID_PAL[13] = { 0, 0, 0x0000, 0x200A, 0x212A, 0x4815, 0x693F, 0x925F, 0xB49F, 0, 0, 0, 0 };
static const uint16_t RA_VOID_DIM[13] = { 0, 0, 0x0000, 0x000A, 0x212A, 0x480A, 0x4935, 0x6935, 0x925F, 0, 0, 0, 0 };
static const uint16_t RA_SQUACHY_PAL[13] = { 0, 0, 0x2000, 0x4920, 0x6920, 0x9240, 0xB360, 0xFDB5, 0xFA55, 0, 0, 0, 0 };
static const uint16_t RA_SQUACHY_DIM[13] = { 0, 0, 0x2000, 0x4920, 0x6920, 0x6920, 0x9240, 0xB36A, 0x912A, 0, 0, 0, 0 };
static const uint16_t RA_MEATY_PAL[13] = { 0, 0, 0x0000, 0x4920, 0x9120, 0xB240, 0xDB60, 0xFFFF, 0, 0, 0, 0, 0 };
static const uint16_t RA_MEATY_DIM[13] = { 0, 0, 0x0000, 0x4800, 0x6920, 0x9120, 0xB240, 0x9495, 0, 0, 0, 0, 0 };
static const uint16_t RA_KITTY_PAL[13] = { 0, 0, 0x0000, 0x212A, 0x900A, 0xD815, 0xFA55, 0xFDBF, 0xFFFF, 0x2375, 0x6DBF, 0xFDB5, 0 };
static const uint16_t RA_KITTY_DIM[13] = { 0, 0, 0x0000, 0x212A, 0x480A, 0x900A, 0xB12A, 0x9375, 0xB49F, 0x0255, 0x2375, 0xB36A, 0 };
