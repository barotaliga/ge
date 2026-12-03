// Quake III Arena's main menu table (`q3_menu`): its own pages laid over the ones Shooter's Edge
// shares with Quake (q3_pages.cpp says what each holds). The module's menu row hands it to the
// window; a test that opens Quake III Arena's menu directly includes this header.
//
// ge:summary Quake III Arena's main menu table, declared for the module and its tests
// ge:keywords q3-menu quake-iii-arena menu pages
// ge:skill ui
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

// Quake III Arena's pages over Quake's.
const MenuTable& q3_menu();

}  // namespace shooters_edge::menu
