// Return to Castle Wolfenstein's mouse pointers (menu/pointers.hpp) beside the one its menus draw:
// the knife, the Luger and the Panzerfaust of the weapon bar, each in its lit picture, the two that
// lie on their side leant so that their muzzles point like an arrow.
//
// ge:summary Return to Castle Wolfenstein's mouse pointers: the knife, the Luger, the Panzerfaust
// ge:keywords pointer cursor m_pointer rtcw knife luger panzerfaust weapon-icon iconw
// ge:skill ui
// ge:test tests/rtcw_look_test.cpp
#include <array>
#include <span>

#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"

namespace shooters_edge::menu {

namespace {

constexpr std::array<PointerRow, 3> kPointers{{
    {.name = "KNIFE", .picture = "icons/iconw_knife_1_select", .brightness = 2.2},
    {.name = "LUGER", .picture = "icons/iconw_luger_1_select", .tilt = 45, .brightness = 2.2},
    {.name = "PANZERFAUST",
     .picture = "icons/iconw_panzerfaust_1_select",
     .tilt = 45,
     .brightness = 1.8},
}};

}  // namespace

std::span<const PointerRow> rtcw_pointers() { return kPointers; }

}  // namespace shooters_edge::menu
