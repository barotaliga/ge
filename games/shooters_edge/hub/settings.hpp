// THE HUB'S SETTINGS PAGE, FOR THIS GAME (docs/hub.md, engine/hub/settings_page.hpp): the rows a
// visitor sees, each a setting the page's console knows (client/window/page_settings.hpp) at that
// console's own default, so a default that moves in the game moves on the page; and the lines the
// buttons under a game played in the page send. And the hub's own settings (hub.cfg) for a program
// that only reads them, the player's CLI.
//
// ge:summary Shooter's Edge's rows of the hub's Settings page and its Play buttons' lines
// ge:keywords hub settings page_settings sensitivity m_invert fov hud_style volume addbot ready
// ge:skill net console
// ge:test tests/shooters_edge_page_settings_test.cpp
#pragma once

#include "hub/spec.hpp"

namespace shooters_edge::hub {

void fill_page_settings(ge::hub::HubSpec& s);

// What the hub is and plays: its names, its games and where its masters and servers are looked for.
// All its settings are made from; the hub itself adds its pages, pictures and recordings.
ge::hub::HubSpec plain_spec();
// The same, kept for the process's life, for `secli config --side=hub` (`gamecli::Spec::hub`).
const ge::hub::HubSpec& settings_spec();

}  // namespace shooters_edge::hub
