// Quake II's mouse pointers (menu/pointers.hpp): the rocket and the bullet of the status bar's
// ammunition leant like an arrow, and the blaster aimed with its muzzle at what is pointed at.
//
// ge:summary Quake II's mouse pointers: the rocket, the bullet and the blaster cut from its bar
// ge:keywords pointer cursor m_pointer q2 rocket bullet blaster a_rockets a_bullets w_blaster
// ge:skill ui
// ge:test tests/shooters_edge_menu_pointers_test.cpp
#include <array>

#include "shooters_edge/games/q2/menu/q2_menu_look.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::CellSpan;

constexpr std::array<CellSpan, 21> kRocket{
    {{1, 11, 13}, {2, 9, 15},  {3, 9, 15},  {4, 8, 16},  {5, 8, 16},  {6, 8, 16},  {7, 8, 16},
     {8, 8, 16},  {9, 8, 16},  {10, 8, 16}, {11, 8, 16}, {12, 8, 16}, {13, 8, 16}, {14, 8, 16},
     {15, 8, 16}, {16, 8, 16}, {17, 7, 17}, {18, 7, 17}, {19, 6, 18}, {20, 6, 18}, {21, 6, 18}}};
constexpr std::array<CellSpan, 20> kBullet{
    {{2, 12, 14}, {3, 11, 15},  {4, 11, 15}, {5, 11, 15}, {6, 10, 16}, {7, 10, 16}, {8, 10, 16},
     {9, 10, 16}, {10, 10, 16}, {11, 9, 17}, {12, 9, 17}, {13, 9, 17}, {14, 9, 17}, {15, 9, 17},
     {16, 9, 17}, {17, 9, 17},  {18, 9, 17}, {19, 9, 17}, {20, 9, 17}, {21, 9, 17}}};
constexpr std::array<CellSpan, 19> kBlaster{{{5, 4, 6},
                                             {6, 4, 8},
                                             {7, 3, 12},
                                             {7, 17, 19},
                                             {8, 3, 20},
                                             {9, 3, 21},
                                             {10, 3, 21},
                                             {11, 3, 20},
                                             {12, 3, 20},
                                             {13, 3, 20},
                                             {14, 7, 13},
                                             {14, 16, 21},
                                             {15, 7, 12},
                                             {15, 17, 22},
                                             {16, 6, 12},
                                             {16, 18, 21},
                                             {17, 6, 11},
                                             {17, 19, 20},
                                             {18, 6, 11}}};

constexpr std::array<PointerRow, 3> kPointers{{
    {.name = "rocket",
     .picture = "pics/a_rockets.pcx",
     .keep = kRocket,
     .tilt = -45,
     .brightness = 1.4},
    {.name = "bullet",
     .picture = "pics/a_bullets.pcx",
     .keep = kBullet,
     .tilt = -45,
     .brightness = 1.15},
    {.name = "blaster",
     .picture = "pics/w_blaster.pcx",
     .keep = kBlaster,
     .tilt = 45,
     .brightness = 1.2,
     .mirrored = true,
     .tip = ge::ui::CellPoint{20.5, 9}},
}};

}  // namespace

std::span<const PointerRow> q2_pointers() { return kPointers; }

}  // namespace shooters_edge::menu
