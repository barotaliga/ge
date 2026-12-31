// THE HUB'S SETTINGS PAGE, FOR THIS GAME (docs/hub.md, engine/hub/settings_page.hpp): the rows a
// visitor sees, each a setting the page's console knows (client/window/page_settings.hpp) at that
// console's own default, so a default that moves in the game moves on the page; and the lines the
// buttons under a game played in the page send.
//
// ge:summary Shooter's Edge's rows of the hub's Settings page and its Play buttons' lines
// ge:keywords hub settings page_settings sensitivity m_invert fov hud_style volume addbot ready
// ge:skill net console
// ge:test tests/shooters_edge_page_settings_test.cpp
#pragma once

#include "hub/spec.hpp"

namespace shooters_edge::hub {

void fill_page_settings(ge::hub::HubSpec& s);

}  // namespace shooters_edge::hub
