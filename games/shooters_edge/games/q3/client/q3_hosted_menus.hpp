// A MOD'S OWN MENUS IN THE WINDOW: the hooks Quake III Arena's menu table hands the window's menu
// (menu/hosted_menus.hpp) when the loaded mod folder carries its own `vm/ui.qvm`. The module is
// hosted (q3_ui_host.hpp) at the window's size, told the frame's keys, typed text and pointer, and
// its pages are drawn with the game's pictures and figures (q3_cgame_draw.hpp); the console lines
// it runs go to the player's console as typed, and the keys it binds are the player's binds. The
// packs' own module (in the base folder) is never hosted: without a mod our own pages show.
//
// ge:summary A mod's own Quake III Arena menus in the window, behind the menu's hosted hook
// ge:keywords q3 ui hosted-menus mod-menu window menu-hook ui-host key-mapping pointer
// ge:skill ui quakec shooter
// ge:test tests/shooters_edge_q3_ui_host_test.cpp
#pragma once

#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "shooters_edge/games/q3/server/q3_module_core.hpp"
#include "shooters_edge/menu/hosted_menus.hpp"

namespace shooters_edge::client {

// The hooks; `start` gives null when the mod has no menus of its own.
const menu::HostedMenus& q3_hosted_menus();

// The match in the window, once a frame it is drawn: what its server tells every client (the map,
// the limits, the players), which the mod's in-game pages read. Nothing without such menus.
void q3_hosted_menus_match(const net::Q3GameState& game);

// The mod's menu module while one runs (for vminfo and vmprofile), else null.
server::Q3ModuleCore* q3_hosted_menus_core();

}  // namespace shooters_edge::client
