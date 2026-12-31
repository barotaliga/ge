// Quake III Arena's main menu table (`q3_menu`): its own pages laid over the ones Shooter's Edge
// shares with Quake (q3_pages.cpp says what each holds). The module's menu row hands it to the
// window; a test that opens Quake III Arena's menu directly includes this header.
//
// ge:summary Quake III Arena's main menu table, declared for the module and its tests
// ge:keywords q3-menu quake-iii-arena menu pages
// ge:skill ui
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/menu/main_menu.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

// Quake III Arena's pages over Quake's.
const MenuTable& q3_menu();
// Its part of the modern menu (q3_modern.cpp).
const ModernParts& q3_modern_parts();

// CINEMATICS' rows lit by the films seen (`videos`, `g_spVideos`): a tier's film once its tier is
// won (`tier1` to `tier7`), the closing film once the final is won (`tier8`); the logo and the
// opening film always.
void q3_fill_cinematics(std::string_view videos, ge::ui::Page& page);

}  // namespace shooters_edge::menu
