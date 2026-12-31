// Quake's mouse pointers (menu/pointers.hpp): the rocket of the status bar's ammunition leant like
// an arrow, a spike (the red counter's slash stood on its head) and the Quake emblem, its nail the
// tip.
//
// ge:summary Quake's mouse pointers: the rocket, the spike and the emblem cut from the status bar
// ge:keywords pointer cursor m_pointer q1 rocket spike emblem quad sb_rocket num_slash sb_quad
// ge:skill ui
// ge:test tests/shooters_edge_menu_pointers_test.cpp
#include <array>

#include "shooters_edge/games/q1/menu/q1_menu_look.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::CellSpan;

constexpr std::array<CellSpan, 13> kRocket{{{6, 12, 13},
                                            {7, 11, 14},
                                            {8, 10, 15},
                                            {9, 10, 15},
                                            {10, 10, 15},
                                            {11, 10, 15},
                                            {12, 10, 15},
                                            {13, 10, 15},
                                            {14, 10, 15},
                                            {15, 10, 15},
                                            {16, 10, 15},
                                            {17, 9, 16},
                                            {18, 9, 16}}};

// The emblem alone, off the damage picture's dark ground.
constexpr std::array<CellSpan, 18> kEmblem{{{3, 5, 6},
                                            {3, 11, 12},
                                            {4, 4, 5},
                                            {4, 12, 13},
                                            {5, 4, 5},
                                            {5, 12, 13},
                                            {6, 3, 5},
                                            {6, 12, 14},
                                            {7, 4, 6},
                                            {7, 7, 10},
                                            {7, 11, 13},
                                            {8, 4, 6},
                                            {8, 8, 9},
                                            {8, 11, 13},
                                            {9, 5, 12},
                                            {10, 7, 10},
                                            {11, 8, 9},
                                            {12, 8, 9}}};

constexpr std::array<PointerRow, 3> kPointers{{
    {.name = "ROCKET",
     .picture = "gfx.wad/sb_rocket",
     .keep = kRocket,
     .tilt = -45,
     .brightness = 1.9},
    {.name = "SPIKE", .picture = "gfx.wad/num_slash", .brightness = 1.5, .flipped = true},
    {.name = "EMBLEM",
     .picture = "gfx.wad/sb_quad",
     .keep = kEmblem,
     .tilt = 135,
     .brightness = 1.25},
}};

}  // namespace

std::span<const PointerRow> q1_pointers() { return kPointers; }

}  // namespace shooters_edge::menu
