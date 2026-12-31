// Quake II's main menu table (`q2_menu`): its own pages laid over the ones Shooter's Edge shares
// with Quake (q2_pages.cpp says what each holds). The module's menu row hands it to the window;
// a test that opens Quake II's menu directly includes this header.
//
// ge:summary Quake II's main menu table, declared for the module and its tests
// ge:keywords q2-menu quake-ii menu pages
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

// Quake II's pages over Quake's, with our own words for an empty slot.
const MenuTable& q2_menu();
// Its part of the modern menu (q2_modern.cpp).
const ModernParts& q2_modern_parts();

}  // namespace shooters_edge::menu
