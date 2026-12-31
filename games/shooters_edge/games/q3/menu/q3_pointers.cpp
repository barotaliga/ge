// Quake III Arena's mouse pointers (menu/pointers.hpp): the rocket and the lightning bolt of its
// weapon bar with the point turned to what is pointed at, and the Quad Damage's sign, which clicks
// with its middle. `m_pointer` 0 is the red cross its look draws.
//
// ge:summary Quake III Arena's mouse pointers: the rocket, the bolt and the quad's sign, its icons
// ge:keywords pointer cursor m_pointer q3 rocket lightning quad iconw_rocket iconw_lightning
// ge:skill ui
// ge:test tests/shooters_edge_menu_pointers_test.cpp
#include <array>

#include "shooters_edge/games/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace {

constexpr std::array<PointerRow, 3> kPointers{{
    {.name = "ROCKET", .picture = "icons/iconw_rocket.tga", .mirrored = true, .flipped = true},
    {.name = "LIGHTNING", .picture = "icons/iconw_lightning.tga", .flipped = true},
    {.name = "QUAD", .picture = "icons/quad.tga", .tip = ge::ui::CellPoint{16, 16}},
}};

}  // namespace

std::span<const PointerRow> q3_pointers() { return kPointers; }

}  // namespace shooters_edge::menu
